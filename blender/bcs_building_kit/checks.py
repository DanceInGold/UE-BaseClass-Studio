"""Finds what would go wrong in the game: gaps between modules, faces that look the wrong way, too much detail."""

from mathutils import Vector
from mathutils.bvhtree import BVHTree

from . import layout, scene

LIMITS = layout.RULES['limits']
SURFACES = {surface['id']: surface for surface in layout.RULES['surfaces']}
ERROR, WARNING, HINT = 'ERROR', 'WARNING', 'HINT'


PREFIX = 'BCS '


def part_of(material):
    """Name of the part a surface of the game stands for, '' for the surface itself. The app shows a choice of its own for every part.

    Materials that the add-on made know their part. As soon as somebody renames or duplicates them, or gives them another surface, the
    name in Blender counts.
    """
    if material.bcs_part_name == material.name and material.bcs_part_surface == material.bcs_surface:
        return material.bcs_part
    name = material.name[len(PREFIX):] if material.name.startswith(PREFIX) else material.name
    label = SURFACES[material.bcs_surface]['label']
    return '' if name in (label, label.split(',')[0]) else name.strip()


def name_part(material, part):
    material.bcs_part, material.bcs_part_name, material.bcs_part_surface = part, material.name, material.bcs_surface


class Problem(object):
    """place: point in the space of the module, cm, axes of the game. size: cm. faces: indices of faces of the mesh."""

    def __init__(self, level, text, obj=None, place=None, size=40.0, faces=(), repair=''):
        self.level, self.text, self.obj, self.place, self.size, self.faces, self.repair = level, text, obj, place, size, list(faces), repair


def _number(value):
    return '{:.1f}'.format(value).rstrip('0').rstrip('.').replace('.', ',')


def _thousands(value):
    return '{:,}'.format(int(value)).replace(',', '.')


class Shape(object):
    """Rays against a module."""

    def __init__(self, module):
        self.module = module
        self.tree = BVHTree.FromPolygons([Vector(p) for p in module.points], [t[0] for t in module.triangles])
        self.low = [min(p[axis] for p in module.points) for axis in range(3)]
        self.high = [max(p[axis] for p in module.points) for axis in range(3)]

    def look(self, start, way, far=6000.0):
        """(place, whether the front of the face looks back, face) or None."""
        direction = Vector(way)
        place, _normal, index, _distance = self.tree.ray_cast(Vector(start), direction, far)
        if index is None:
            return None
        front, face = self._front(index, direction)
        if not front:
            # A thin sheet has a second face for the other side at the same place
            for _place, _normal, other, _distance in self.tree.find_nearest_range(place, 0.02):
                if other != index and self._front(other, direction)[0]:
                    return place, True, self._front(other, direction)[1]
        return place, front, face

    def _front(self, index, direction):
        corners, _material, face = self.module.triangles[index]
        a, b, c = (Vector(self.module.points[i]) for i in corners)
        # In the axes of the game the corners of a front run the other way round than in Blender
        return (c - a).cross(b - a).dot(direction) < 0.0, face


def _steps(low, high, count):
    return [low + (high - low) * index / (count - 1) for index in range(count)]


def _check_size(module, problems):
    obj = module.obj
    count = len(module.triangles)
    # A whole structure stands alone and may have as much as a whole house
    whole = 'house_' if layout.SLOT[module.slot]['group'] == 'structure' else ''
    most, good = LIMITS[whole + 'triangles_error'], LIMITS[whole + 'triangles_warn']
    if count > most:
        problems.append(Problem(ERROR, '{} Dreiecke, mehr als {} sind für ein Modul zu viel'.format(_thousands(count), _thousands(most)), obj))
    elif count > good:
        problems.append(Problem(WARNING, '{} Dreiecke, gut sind höchstens {}'.format(_thousands(count), _thousands(good)), obj))
    own = _sections(module)
    if own > LIMITS['materials_error']:
        problems.append(Problem(ERROR, '{} Materialien, mehr als {} sind für ein Modul zu viel. Oberflächen des Spiels zählen zusammen als eines'.format(own, LIMITS['materials_error']), obj))
    elif own > LIMITS['materials_warn']:
        problems.append(Problem(WARNING, '{} Materialien, gut sind höchstens {}. Oberflächen des Spiels zählen zusammen als eines'.format(own, LIMITS['materials_warn']), obj))


def _check_mesh(module, problems):
    obj = module.obj
    used = sorted({triangle[1] for triangle in module.triangles})
    thin = set()
    for corners, _material, face in module.triangles:
        a, b, c = (Vector(module.points[i]) for i in corners)
        if (b - a).cross(c - a).length < 0.002:
            thin.add(face)
    if thin:
        problems.append(Problem(HINT, '{} Flächen ohne Inhalt, das Spiel lässt sie weg'.format(len(thin)), obj, faces=thin))
    if module.loose:
        problems.append(Problem(HINT, '{} Punkte ohne Fläche'.format(module.loose), obj))
    for index in used:
        material = module.materials[index] if index < len(module.materials) else None
        faces = {triangle[2] for triangle in module.triangles if triangle[1] == index}
        if material is None:
            problems.append(Problem(WARNING, 'Flächen ohne Material, im Spiel wären sie grau', obj, faces=faces))
        elif material.bcs_surface == 'OWN' and any(uv is None for uv in module.uvs[:1]) and _images(material):
            problems.append(Problem(ERROR, '„{}“ hat eine Textur, aber dem Modul fehlt eine UV-Map'.format(material.name), obj, faces=faces))


def _sections(module):
    """How often the graphics card has to change the material: all surfaces of the game are one."""
    names = set()
    for index in {triangle[1] for triangle in module.triangles}:
        material = module.materials[index] if index < len(module.materials) else None
        names.add(material.name if material and material.bcs_surface == 'OWN' else None)
    return len(names)


def _images(material):
    if not material.node_tree:
        return []
    return [node.image for node in material.node_tree.nodes if node.type == 'TEX_IMAGE' and node.image]


def _origin(module, shape, kit, problems):
    """True if the module lies so far off that everything else would only repeat that."""
    middle = (shape.low[1] + shape.high[1]) * 0.5
    low = shape.low[2]
    down = 60.0 if module.slot == 'Door' else 30.0
    wide = shape.high[1] - shape.low[1]
    if abs(middle) > 25.0 and abs(wide - kit.width) < kit.width * 0.4 or low > 25.0 or low < -down and shape.high[2] < kit.height * 0.75:
        problems.append(Problem(ERROR, 'Nullpunkt sitzt falsch: Er gehört unten in die Mitte der Wand, vorn an die Außenseite', module.obj, (0.0, 0.0, 0.0), 30.0, repair='ORIGIN'))
        return True
    return False


def _profile(shape, kit, y):
    """Where the wall stands along a side edge, from the ground up. None: a hole."""
    return [shape.look((900.0, y, z), (-1.0, 0.0, 0.0)) for z in _steps(3.0, kit.height - 3.0, 14)]


def _check_facade(module, shape, kit, problems, usual):
    obj = module.obj
    if _origin(module, shape, kit, problems):
        return
    half = kit.width * 0.5
    # Looking at it from outside in Blender, +Y of the game is on the left
    for side, word in ((-1.0, 'rechten'), (1.0, 'linken')):
        y = side * (half - 0.4)
        profile = _profile(shape, kit, y)
        heights = _steps(3.0, kit.height - 3.0, 14)
        holes = [z for z, hit in zip(heights, profile) if hit is None]
        if holes:
            edge = shape.high[1] if side > 0 else -shape.low[1]
            text = 'Lücke am {} Rand: Das Modul muss {} m breit sein, es fehlen {} cm'.format(word, _number(kit.width / 100.0), _number(max(half - edge, 0.0))) if half - edge > 0.4 else 'Loch am {} Rand'.format(word)
            problems.append(Problem(ERROR, text, obj, (0.0, side * half, sum(holes) / len(holes)), max(holes) - min(holes) + 20.0))
            continue
        if usual is None:
            depth = sorted(hit[0].x for hit in profile)[len(profile) // 2]
            if abs(depth) > LIMITS['join_cm']:
                problems.append(Problem(WARNING, 'Wand steht am {} Rand {} cm {} dem Nullpunkt. Ecken und Dach rechnen mit 0'.format(word, _number(abs(depth)), 'vor' if depth > 0 else 'hinter'), obj, (depth, side * half, kit.height * 0.5)))
            continue
        off = [(z, hit[0].x - known) for z, hit, known in zip(heights, profile, usual) if known is not None and abs(hit[0].x - known) > LIMITS['join_cm']]
        if off:
            z, most = max(off, key=lambda entry: abs(entry[1]))
            problems.append(Problem(WARNING, 'Kante am {} Rand: {} cm {} der normalen Wand'.format(word, _number(abs(most)), 'vor' if most > 0 else 'hinter'), obj, (most, side * half, z), max(entry[0] for entry in off) - min(entry[0] for entry in off) + 20.0))
    for z, word in ((kit.height - 0.4, 'oben'), (0.4, 'unten')):
        holes = [y for y in _steps(-half + 3.0, half - 3.0, 14) if shape.look((900.0, y, z), (-1.0, 0.0, 0.0)) is None]
        if holes:
            miss = kit.height - shape.high[2] if word == 'oben' else shape.low[2]
            text = 'Lücke {}: Das Modul muss {} m hoch sein, es fehlen {} cm'.format(word, _number(kit.height / 100.0), _number(miss)) if miss > 0.4 else 'Loch {} am Rand'.format(word)
            problems.append(Problem(ERROR, text, obj, (0.0, sum(holes) / len(holes), z), max(holes) - min(holes) + 20.0))
    reach = max(shape.high[1] - half, -half - shape.low[1])
    if reach > LIMITS['reach_cm']:
        side = 1.0 if shape.high[1] - half >= -half - shape.low[1] else -1.0
        problems.append(Problem(WARNING, 'Ragt {} cm in das Modul daneben'.format(_number(reach)), obj, (0.0, side * half, kit.height * 0.5)))
    if shape.high[2] > kit.height + LIMITS['reach_cm']:
        problems.append(Problem(WARNING, 'Ragt {} cm in das Stockwerk darüber'.format(_number(shape.high[2] - kit.height)), obj, (0.0, 0.0, kit.height)))
    wrong = set()
    looks = 0
    for y in _steps(-half + 5.0, half - 5.0, 16):
        for z in _steps(5.0, kit.height - 5.0, 16):
            hit = shape.look((900.0, y, z), (-1.0, 0.0, 0.0))
            if hit:
                looks += 1
                if not hit[1]:
                    wrong.add(hit[2])
    if wrong:
        problems.append(Problem(ERROR, 'Flächen zeigen nach innen, im Spiel sieht man hindurch', obj, faces=wrong, repair='NORMALS'))


def _check_cover(module, shape, across, along, problems, text):
    """Looks from above whether a roof leaves holes."""
    holes, wrong = [], set()
    for x in across:
        for y in along:
            hit = shape.look((x, y, 5000.0), (0.0, 0.0, -1.0), 9000.0)
            if hit is None:
                holes.append((x, y))
            elif not hit[1]:
                wrong.add(hit[2])
    if holes:
        x, y = (sum(hole[axis] for hole in holes) / len(holes) for axis in range(2))
        problems.append(Problem(ERROR, text, module.obj, (x, y, shape.low[2]), 60.0))
    if wrong:
        problems.append(Problem(ERROR, 'Flächen zeigen nach innen, im Spiel sieht man hindurch', module.obj, faces=wrong, repair='NORMALS'))
    return not holes


def _check_roof(module, shape, kit, problems):
    half, deep = kit.width * 0.5, layout.SLOT[module.slot]['deep'] * kit.width * 0.5
    size = '{} × {} m'.format(_number(deep / 50.0), _number(kit.width / 100.0))
    if not _check_cover(module, shape, _steps(-deep + 1.0, deep - 1.0, 13), _steps(-half + 0.5, half - 0.5, 7), problems, 'Loch im Dach: Es muss {} abdecken'.format(size)):
        return
    for side in (-1.0, 1.0):
        hit = shape.look((side * (deep - 2.0), 0.0, -400.0), (0.0, 0.0, 1.0))
        if hit and hit[0].z > 30.0:
            problems.append(Problem(WARNING, 'Zwischen Wand und Dach bleiben {} cm offen'.format(_number(hit[0].z)), module.obj, (side * deep, 0.0, 0.0), hit[0].z))
    _check_reach(module, shape, half, problems)


def _check_reach(module, shape, half, problems):
    reach = max(shape.high[1] - half, -half - shape.low[1])
    if reach > LIMITS['reach_cm']:
        problems.append(Problem(WARNING, 'Ragt {} cm in das Modul daneben'.format(_number(reach)), module.obj, (0.0, half, 0.0)))


def _check_roof_end(module, shape, kit, problems):
    deep = layout.SLOT[module.slot]['deep'] * kit.width * 0.5
    if shape.high[1] < 2.0 and shape.low[1] < -20.0:
        problems.append(Problem(ERROR, 'Giebel zeigt zur falschen Seite: In Blender muss er nach −Y schauen', module.obj, (0.0, 0.0, 100.0)))
        return
    if shape.low[0] > -deep + 5.0 or shape.high[0] < deep - 5.0:
        problems.append(Problem(ERROR, 'Lücke im Giebel: Er muss {} m breit sein'.format(_number(deep / 50.0)), module.obj, (0.0, 0.0, 0.0), 60.0))
    holes, wrong = 0, set()
    for x in _steps(-deep * 0.8, deep * 0.8, 9):
        hit = shape.look((x, 900.0, 6.0), (0.0, -1.0, 0.0))
        holes += hit is None
        if hit and not hit[1]:
            wrong.add(hit[2])
    if holes:
        problems.append(Problem(ERROR, 'Loch im Giebel über der Wand', module.obj, (0.0, 0.0, 6.0), 60.0))
    if wrong:
        problems.append(Problem(ERROR, 'Flächen zeigen nach innen, im Spiel sieht man hindurch', module.obj, faces=wrong, repair='NORMALS'))
    if module.slot.startswith('RoofEndOpen') and shape.high[1] < 20.0:
        problems.append(Problem(HINT, 'Ragt nur {} cm über die Wand hinaus. Ein Überstand hat etwa 40 bis 60 cm'.format(_number(max(shape.high[1], 0.0))), module.obj, (0.0, 0.0, 100.0)))


def _check_small(module, shape, kit, problems):
    group = layout.SLOT[module.slot]['group']
    half = kit.width * 0.5
    if group in ('foot', 'edge'):
        if shape.low[1] > -half + 1.0 or shape.high[1] < half - 1.0:
            problems.append(Problem(ERROR, 'Muss {} m breit sein, sonst bleiben Lücken'.format(_number(kit.width / 100.0)), module.obj, (0.0, 0.0, 0.0), 60.0))
        _check_reach(module, shape, half, problems)
    if group == 'foot' and shape.low[2] > -300.0:
        problems.append(Problem(WARNING, 'Reicht nur {} m nach unten. Am Hang braucht es 6 m und mehr'.format(_number(-shape.low[2] / 100.0)), module.obj, (0.0, 0.0, shape.low[2])))
    if group == 'corner':
        if shape.low[0] > 1.0 or shape.low[1] > 1.0 or shape.high[0] < -1.0 or shape.high[1] < -1.0:
            problems.append(Problem(ERROR, 'Nullpunkt sitzt falsch: Er gehört auf die Hausecke, das Haus liegt bei −X und +Y', module.obj, (0.0, 0.0, 0.0), 30.0))
        elif shape.high[2] < kit.height - 5.0:
            problems.append(Problem(WARNING, 'Endet {} cm unter dem nächsten Stockwerk'.format(_number(kit.height - shape.high[2])), module.obj, (0.0, 0.0, shape.high[2])))


def _check_quay(module, shape, kit, problems):
    group = layout.SLOT[module.slot]['group']
    half = kit.width * 0.5
    if group in ('quay_wall', 'quay_deck') and (abs(shape.low[1] + half) > 2.0 or abs(shape.high[1] - half) > 2.0):
        problems.append(Problem(ERROR, 'Muss genau {} m breit sein, sonst bleiben Lücken oder Stufen'.format(_number(kit.width / 100.0)), module.obj, (0.0, 0.0, 0.0), 60.0))
    if group == 'quay_wall':
        if shape.high[2] < -20.0 or shape.high[2] > 300.0:
            problems.append(Problem(ERROR, 'Nullpunkt sitzt falsch: Er gehört auf die Oberkante der Mauer', module.obj, (0.0, 0.0, 0.0), 60.0))
        if shape.low[2] > -kit.height - 100.0:
            problems.append(Problem(ERROR, 'Endet über dem Wasser: Die Mauer muss mindestens {} m nach unten reichen'.format(_number((kit.height + 100.0) / 100.0)), module.obj, (0.0, 0.0, shape.low[2])))
        elif shape.low[2] > -kit.height - 1000.0:
            problems.append(Problem(HINT, 'Reicht {} m unter das Wasser. In tiefen Hafenbecken sind 25 m besser'.format(_number((-shape.low[2] - kit.height) / 100.0)), module.obj))
        holes, wrong = 0, set()
        for y in _steps(-half * 0.95, half * 0.95, 7):
            for z in _steps(-kit.height, -10.0, 5):
                hit = shape.look((900.0, y, z), (-1.0, 0.0, 0.0))
                holes += hit is None
                if hit and not hit[1]:
                    wrong.add(hit[2])
        if holes:
            problems.append(Problem(ERROR, 'Loch in der Mauer', module.obj, (0.0, 0.0, -kit.height * 0.5), 60.0))
        if wrong:
            problems.append(Problem(ERROR, 'Flächen zeigen nach innen, im Spiel sieht man hindurch', module.obj, faces=wrong, repair='NORMALS'))
    elif group == 'quay_deck':
        if abs(shape.low[0] + kit.width) > 2.0 or abs(shape.high[0]) > 2.0:
            problems.append(Problem(ERROR, 'Muss von der Kante genau {} m nach hinten reichen (−X)'.format(_number(kit.width / 100.0)), module.obj, (0.0, 0.0, 0.0), 60.0))
        else:
            _check_cover(module, shape, _steps(-kit.width + 0.5, -0.5, 7), _steps(-half + 0.5, half - 0.5, 7), problems, 'Loch in der Kaifläche: Sie muss {0} × {0} m abdecken'.format(_number(kit.width / 100.0)))


def _check_structure(module, shape, problems):
    """Whole structures are free in their shape. They only have to stand where the game expects them."""
    slot = layout.SLOT[module.slot]
    low, high = slot['low'], slot['high']
    if 'join' in slot:
        axis, length = 'xyz'.index(slot['join'][0]), slot['join'][1]
        if abs(shape.high[axis] - shape.low[axis] - length) > 10.0:
            problems.append(Problem(WARNING, 'Muss {} m {} sein, sonst passen die Stücke nicht aneinander'.format(_number(length / 100.0), 'hoch' if axis == 2 else 'lang' if axis == 0 else 'breit'), module.obj, (0.0, 0.0, 0.0), 60.0))
    # The planner keeps the place of the built-in model free
    out = max(max(low[axis] - shape.low[axis], shape.high[axis] - high[axis]) for axis in range(2))
    if out > 0.25 * max(high[0] - low[0], high[1] - low[1]):
        problems.append(Problem(WARNING, 'Ragt {} m über den Platz hinaus, den das Spiel frei hält ({} × {} m)'.format(_number(round(out) / 100.0), _number((high[0] - low[0]) / 100.0), _number((high[1] - low[1]) / 100.0)), module.obj))
    if shape.low[2] > max(low[2], 0.0) + 50.0:
        problems.append(Problem(WARNING, 'Schwebt {} m über dem Boden: Der Nullpunkt gehört nach unten'.format(_number(round(shape.low[2]) / 100.0)), module.obj, (0.0, 0.0, shape.low[2]), 60.0))
    elif slot['id'] != 'Quay' and shape.high[2] < 20.0:
        problems.append(Problem(ERROR, 'Liegt ganz unter dem Boden: Der Nullpunkt gehört nach unten', module.obj, (0.0, 0.0, 0.0), 60.0))


def _own_materials(modules):
    """{name: material} without the surfaces of the game."""
    own = {}
    for module in modules:
        for index in {triangle[1] for triangle in module.triangles}:
            material = module.materials[index] if index < len(module.materials) else None
            if material and material.bcs_surface == 'OWN':
                own[material.name] = material
    return own


def _check_images(own, problems):
    images = {image.name: image for material in own.values() for image in _images(material)}
    for image in images.values():
        side = max(image.size)
        if side > LIMITS['texture_error'] or side > LIMITS['texture_warn']:
            level = ERROR if side > LIMITS['texture_error'] else WARNING
            problems.append(Problem(level, 'Textur „{}“ ist {} × {}, gut sind höchstens {}'.format(image.name, image.size[0], image.size[1], LIMITS['texture_warn'])))
        elif side == 0:
            problems.append(Problem(ERROR, 'Textur „{}“ fehlt oder lässt sich nicht lesen'.format(image.name)))


def _check_kit(collection, kit, modules, problems):
    for slot in layout.RULES['slots']:
        if slot.get('type', 'house') == kit.type and slot.get('needed') and not kit.has(slot['id']):
            problems.append(Problem(ERROR, 'Es fehlt: {}. Ohne baut das Spiel {}'.format(slot['label'], 'keine Kaimauer' if kit.type == 'quay' else 'kein Haus')))
    if kit.type == 'structure':
        if not any(kit.has(slot) for slot in layout.STRUCTURES):
            problems.append(Problem(ERROR, 'In diesem Bausatz ist noch kein Bauwerk'))
    elif kit.type == 'quay':
        if not kit.has('QuayDeck'):
            problems.append(Problem(WARNING, 'Keine Kaifläche: Hinter der Mauer ist der Hang zu sehen'))
    elif kit.flat:
        if not kit.has('Flat'):
            problems.append(Problem(ERROR, 'Es fehlt: Flachdach'))
    else:
        missing = ['{} ({})'.format(layout.SLOT[slot]['label'], slot) for deep in range(max(kit.deep[0], 2), min(kit.deep[1], 4) + 1) for slot in ('Roof%d' % deep, 'RoofEnd%d' % deep) if not kit.has(slot)]
        depths = [deep for deep in range(2, 5) if kit.has('Roof%d' % deep) and kit.has('RoofEnd%d' % deep) and kit.deep[0] <= deep <= kit.deep[1]]
        if missing:
            problems.append(Problem(WARNING if depths else ERROR, 'Es fehlt: {}. {}'.format(', '.join(missing), 'Häuser dieser Tiefe baut das Spiel nicht' if depths else 'Ohne Dach baut das Spiel kein Haus')))
        if kit.deep[0] < 2 or kit.deep[1] > 4:
            problems.append(Problem(HINT, 'Satteldächer gibt es für 2 bis 4 Module Tiefe, andere Tiefen fallen weg'))
    if kit.type == 'house' and not kit.has('Foot'):
        problems.append(Problem(WARNING, 'Kein Sockel: Am Hang schwebt eine Seite des Hauses in der Luft'))
    if kit.share <= 0.0:
        problems.append(Problem(WARNING, 'Anteil ist 0, das Spiel benutzt den Bausatz nicht'))
    if len(modules) > LIMITS['kit_modules_warn']:
        problems.append(Problem(WARNING, '{} Module. Jedes wird einzeln gezeichnet, gut sind höchstens {}'.format(len(modules), LIMITS['kit_modules_warn'])))
    own = _own_materials(modules)
    if len(own) > LIMITS['kit_materials_warn']:
        problems.append(Problem(WARNING, '{} eigene Materialien, gut sind höchstens {}. Oberflächen des Spiels zählen nicht mit'.format(len(own), LIMITS['kit_materials_warn'])))
    _check_images(own, problems)
    names = {}
    for module in modules:
        names.setdefault(module.name, []).append(module)
        if layout.SLOT[module.slot].get('type', 'house') != kit.type:
            problems.append(Problem(WARNING, 'Gehört nicht in einen Bausatz für {}'.format({'quay': 'Kaimauern', 'structure': 'Bauwerke'}.get(kit.type, 'Häuser')), module.obj))
    for name, same in names.items():
        for module in same[1:]:
            problems.append(Problem(ERROR, 'Zwei Module heißen {}'.format(name), module.obj, repair='VARIANT'))
    for obj in collection.all_objects:
        if obj.type == 'MESH' and obj.bcs_module.slot == 'NONE':
            problems.append(Problem(HINT, 'Hat keinen Platz im Haus und kommt nicht mit ins Spiel', obj))


def check(collection):
    """All problems of a kit, the worst first."""
    kit = scene.read_kit(collection)
    modules = scene.read_modules(collection)
    problems = []
    _check_kit(collection, kit, modules, problems)
    solid = []
    for module in modules:
        if module.obj.type != 'MESH':
            problems.append(Problem(ERROR, 'Ist kein Mesh und kommt nicht mit ins Spiel', module.obj))
        elif not module.triangles:
            problems.append(Problem(ERROR, 'Hat keine Flächen', module.obj))
        else:
            solid.append((module, Shape(module)))
    # The plain wall is the measure for every edge
    usual, done = None, set()
    for module, shape in solid:
        if module.slot == 'Wall' and usual is None:
            before = len(problems)
            _check_facade(module, shape, kit, problems, None)
            done.add(module)
            if len(problems) == before:
                usual = [hit[0].x for hit in _profile(shape, kit, kit.width * 0.5 - 0.4)]
    for module, shape in solid:
        _check_size(module, problems)
        _check_mesh(module, problems)
        group = layout.SLOT[module.slot]['group']
        if group == 'facade':
            if module not in done:
                _check_facade(module, shape, kit, problems, usual)
        elif group == 'roof':
            _check_roof(module, shape, kit, problems)
        elif group == 'roof_end':
            _check_roof_end(module, shape, kit, problems)
        elif group == 'structure':
            _check_structure(module, shape, problems)
        elif group.startswith('quay'):
            _check_quay(module, shape, kit, problems)
        elif group == 'flat':
            half = kit.width * 0.5
            _check_cover(module, shape, _steps(-half + 0.5, half - 0.5, 7), _steps(-half + 0.5, half - 0.5, 7), problems, 'Loch im Flachdach: Es muss {0} × {0} m abdecken'.format(_number(kit.width / 100.0)))
        else:
            _check_small(module, shape, kit, problems)
    return _sorted(problems)


def _sorted(problems):
    order = {ERROR: 0, WARNING: 1, HINT: 2}
    return sorted(problems, key=lambda problem: order[problem.level])


def costs(collection):
    """What a port of 30,000 people out of this kit would cost."""
    kit = scene.read_kit(collection)
    modules = {module.name: module for module in scene.read_modules(collection)}
    houses, used, triangles, parts = 40, set(), 0, 0
    if not kit.depths():
        return None
    for seed in range(houses):
        random = [layout.hash01(seed, index, 7) for index in range(3)]
        house = layout.size_house(kit, random[0], random[1], 1 + int(random[2] * 4.0), False, seed)
        for name, *_rest in layout.build(kit, house):
            used.add(name)
            parts += 1
            triangles += len(modules[name].triangles)
    town = layout.RULES['town']
    return {
        'house_triangles': triangles / houses, 'house_parts': parts / houses, 'town_houses': town['houses'], 'town_people': town['people'],
        'town_triangles': triangles / houses * town['houses'], 'town_parts': parts / houses * town['houses'], 'draws': sum(_sections(modules[name]) for name in used),
    }


# A whole model for one real house

def _check_views(parts, problems):
    """Looks at the house from all sides and from above: every face it meets has to look back."""
    shapes = [(part, Shape(part)) for part in parts]
    low = [min(shape.low[axis] for _part, shape in shapes) for axis in range(3)]
    high = [max(shape.high[axis] for _part, shape in shapes) for axis in range(3)]
    size = [high[axis] - low[axis] for axis in range(3)]
    far = max(size) + 200.0
    wrong = {}
    for axis, sign in ((0, 1.0), (0, -1.0), (1, 1.0), (1, -1.0), (2, 1.0)):
        first, second = (other for other in range(3) if other != axis)
        way = [0.0, 0.0, 0.0]
        way[axis] = -sign
        for a in _steps(low[first] + size[first] * 0.02, high[first] - size[first] * 0.02, 24):
            for b in _steps(low[second] + size[second] * 0.02, high[second] - size[second] * 0.02, 24):
                start = [0.0, 0.0, 0.0]
                start[axis], start[first], start[second] = high[axis] + 100.0 if sign > 0.0 else low[axis] - 100.0, a, b
                hits = [(abs(hit[0][axis] - start[axis]), hit, part) for part, hit in ((part, shape.look(start, way, far)) for part, shape in shapes) if hit]
                if hits:
                    _distance, hit, part = min(hits, key=lambda entry: entry[0])
                    if not hit[1]:
                        wrong.setdefault(part, set()).add(hit[2])
    for part, faces in wrong.items():
        problems.append(Problem(WARNING, 'Flächen zeigen nach innen, im Spiel sieht man hindurch', part.obj, faces=faces, repair='NORMALS' if part.obj.type == 'MESH' else ''))
    return low, high


def check_house(parts, left_out, wanted):
    """parts: modules in the place of the house. left_out: objects that stay in Blender. wanted: height of the real house in cm."""
    problems = [Problem(WARNING, 'Kommt nicht mit ins Spiel. Bitte in ein Mesh umwandeln (Objekt › Anwenden › Instanzen realisieren)', obj) for obj in left_out]
    solid = [part for part in parts if part.triangles]
    if not solid:
        problems.append(Problem(ERROR, 'Noch kein eigenes Modell. „Mit Rohbau anfangen“ drücken oder ein Mesh in die Sammlung legen'))
        return _sorted(problems)
    count = sum(len(part.triangles) for part in solid)
    if count > LIMITS['house_triangles_error']:
        problems.append(Problem(ERROR, '{} Dreiecke, mehr als {} sind für ein Haus zu viel'.format(_thousands(count), _thousands(LIMITS['house_triangles_error']))))
    elif count > LIMITS['house_triangles_warn']:
        problems.append(Problem(WARNING, '{} Dreiecke, gut sind höchstens {}'.format(_thousands(count), _thousands(LIMITS['house_triangles_warn']))))
    own = _own_materials(solid)
    if len(own) > LIMITS['kit_materials_warn']:
        problems.append(Problem(WARNING, '{} eigene Materialien, gut sind höchstens {}. Oberflächen des Spiels zählen nicht mit'.format(len(own), LIMITS['kit_materials_warn'])))
    _check_images(own, problems)
    for part in solid:
        _check_mesh(part, problems)
    low, high = _check_views(solid, problems)
    if low[2] > 25.0:
        problems.append(Problem(WARNING, 'Das Haus schwebt {} m über seinem Boden'.format(_number(low[2] / 100.0))))
    elif low[2] > -100.0:
        problems.append(Problem(HINT, 'Reicht {} m unter den Boden. Am Hang sind 3 m besser, sonst bleibt eine Lücke'.format(_number(max(-low[2], 0.0) / 100.0))))
    if wanted > 0.0 and not wanted / 3.0 < high[2] < wanted * 3.0:
        problems.append(Problem(WARNING, 'Das Modell ist {} m hoch, das echte Haus {} m. Stimmt die Größe?'.format(_number(high[2] / 100.0), _number(wanted / 100.0))))
    return _sorted(problems)
