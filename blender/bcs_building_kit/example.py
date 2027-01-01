"""A small warehouse kit in brick. It is complete, so every module can be replaced by an own one step by step."""
import bpy

from . import checks, layout

W, H = 300.0, 340.0
HALF = W / 2.0
PITCH = 1.0


class Builder(object):
    """Collects faces in cm with the axes of the game: X out of the front, Y to the right, Z up."""

    def __init__(self):
        self.points, self.faces, self.surfaces = [], [], []

    def quad(self, surface, corners, normal):
        u = [corners[1][i] - corners[0][i] for i in range(3)]
        v = [corners[2][i] - corners[0][i] for i in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        if sum(a * b for a, b in zip(n, normal)) > 0.0:
            # Y is turned round for Blender, and with it the order of the corners
            corners = corners[::-1]
        first = len(self.points)
        self.points += [(x / 100.0, -y / 100.0, z / 100.0) for x, y, z in corners]
        self.faces.append(tuple(range(first, first + len(corners))))
        self.surfaces.append(surface)

    def box(self, surface, low, high, skip=''):
        (x0, y0, z0), (x1, y1, z1) = low, high
        sides = {
            '-x': ([(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], (-1, 0, 0)), '+x': ([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], (1, 0, 0)),
            '-y': ([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], (0, -1, 0)), '+y': ([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, 1, 0)),
            '-z': ([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], (0, 0, -1)), '+z': ([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], (0, 0, 1)),
        }
        for side, (corners, normal) in sides.items():
            if side not in skip.split():
                self.quad(surface, corners, normal)

    def wall(self, surface, hole=None, deep=22.0):
        """A wall of one module, hole: (left, right, bottom, top)."""
        def face(y0, y1, z0, z1):
            if y1 > y0 and z1 > z0:
                self.quad(surface, [(0, y0, z0), (0, y1, z0), (0, y1, z1), (0, y0, z1)], (1, 0, 0))
        if not hole:
            face(-HALF, HALF, 0.0, H)
            return
        y0, y1, z0, z1 = hole
        face(-HALF, y0, 0.0, H)
        face(y1, HALF, 0.0, H)
        face(y0, y1, 0.0, z0)
        face(y0, y1, z1, H)
        self.quad(surface, [(0, y0, z0), (-deep, y0, z0), (-deep, y0, z1), (0, y0, z1)], (0, 1, 0))
        self.quad(surface, [(0, y1, z0), (-deep, y1, z0), (-deep, y1, z1), (0, y1, z1)], (0, -1, 0))
        self.quad('stone', [(0, y0, z0), (0, y1, z0), (-deep, y1, z0), (-deep, y0, z0)], (0, 0, 1))
        self.quad(surface, [(0, y0, z1), (0, y1, z1), (-deep, y1, z1), (-deep, y0, z1)], (0, 0, -1))

    def pane(self, y0, y1, z0, z1, x=-16.0, across=1, up=2):
        self.quad('glass', [(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)], (1, 0, 0))
        bars = [(y0, y0 + 7, z0, z1), (y1 - 7, y1, z0, z1), (y0, y1, z0, z0 + 7), (y0, y1, z1 - 7, z1)]
        bars += [(y0 + (y1 - y0) * i / (across + 1) - 2, y0 + (y1 - y0) * i / (across + 1) + 2, z0, z1) for i in range(1, across + 1)]
        bars += [(y0, y1, z0 + (z1 - z0) * i / (up + 1) - 2, z0 + (z1 - z0) * i / (up + 1) + 2) for i in range(1, up + 1)]
        for a, b, c, d in bars:
            self.box('white', (x, a, c), (x + 5, b, d), '-x')

    def bands(self):
        """A band of stone that runs through every module, so the edges meet."""
        self.box('stone', (0, -HALF, H - 22), (6, HALF, H - 8), '-x -y +y')


def _facades():
    made = {}
    wall = made[('Wall', 'A')] = Builder()
    wall.wall('brick')
    wall.bands()
    window = made[('Window', 'A')] = Builder()
    window.wall('brick', (-58, 58, 90, 262))
    window.pane(-58, 58, 90, 262)
    window.box('brick', (0, -74, 262), (5, 74, 284), '-x')
    window.box('stone', (0, -70, 80), (12, 70, 90), '-x')
    window.bands()
    twin = made[('Window', 'B')] = Builder()
    twin.wall('brick', (-96, 96, 90, 262))
    twin.pane(-96, -8, 90, 262)
    twin.pane(8, 96, 90, 262)
    twin.box('brick', (-16, -8, 90), (0, 8, 262), '-x')
    twin.box('brick', (0, -112, 262), (5, 112, 284), '-x')
    twin.box('stone', (0, -108, 80), (12, 108, 90), '-x')
    twin.bands()
    hatch = made[('WindowB', 'A')] = Builder()
    hatch.wall('brick', (-74, 74, 8, 262))
    # Behind the gap between the leaves, otherwise one could look through the house
    hatch.quad('beam', [(-14, -74, 8), (-14, 74, 8), (-14, 74, 262), (-14, -74, 262)], (1, 0, 0))
    for y0, y1 in ((-74, -1), (1, 74)):
        hatch.box('shutter', (-14, y0, 8), (-8, y1, 262), '-x')
        for z in (50, 200):
            hatch.box('metal', (-8, y0 + 4, z), (-5, y1 - 4, z + 8), '-x')
    hatch.box('stone', (0, -90, -2), (24, 90, 8), '-x')
    hatch.box('brick', (0, -90, 262), (5, 90, 284), '-x')
    hatch.bands()
    door = made[('Door', 'A')] = Builder()
    door.wall('brick', (-78, 78, 4, 252))
    for y0, y1 in ((-78, 0), (0, 78)):
        door.quad('door', [(-16, y0, 4), (-16, y1, 4), (-16, y1, 206), (-16, y0, 206)], (1, 0, 0))
        door.quad('glass', [(-16, y0, 206), (-16, y1, 206), (-16, y1, 252), (-16, y0, 252)], (1, 0, 0))
    door.box('white', (-16, -78, 202), (-8, 78, 210), '-x')
    door.box('stone', (0, -100, -40), (55, 100, 4), '-x -z')
    door.box('brick', (0, -96, 252), (7, 96, 278), '-x')
    door.bands()
    ground = made[('GroundWindow', 'A')] = Builder()
    ground.wall('brick', (-70, 70, 70, 252))
    ground.pane(-70, 70, 70, 252, across=2, up=1)
    ground.box('brick', (0, -86, 252), (5, 86, 274), '-x')
    ground.bands()
    return made


def _others():
    made = {}
    corner = made[('Corner', 'A')] = Builder()
    for row in range(8):
        size = 52.0 if row % 2 else 34.0
        corner.box('stone', (-size, -size, row * H / 8 + 1), (8, 8, (row + 1) * H / 8 - 1), '-x -y')
    foot = made[('Foot', 'A')] = Builder()
    # With its sides: at the corner of the house it stands out and one would look into it
    foot.box('base', (-25, -HALF, -900), (6, HALF, 0), '-x -z')
    top = made[('Top', 'A')] = Builder()
    top.box('brick', (-34, -34, -190), (34, 34, 110), '-z')
    top.box('stone', (-42, -42, 110), (42, 42, 124))
    for deep in (2, 3, 4):
        half, over, thick = deep * HALF, 28.0, 14.0
        rise = half * PITCH
        roof = made[('Roof%d' % deep, 'A')] = Builder()
        end = made[('RoofEnd%d' % deep, 'A')] = Builder()
        for side in (1.0, -1.0):
            out, low = side * (half + over), -over * PITCH
            up = (side * PITCH, 0, 1)
            roof.quad('tile', [(0, -HALF, rise + thick), (0, HALF, rise + thick), (out, HALF, low + thick), (out, -HALF, low + thick)], up)
            roof.quad('beam', [(0, -HALF, rise), (0, HALF, rise), (out, HALF, low), (out, -HALF, low)], (-side * PITCH, 0, -1))
            roof.box('metal', (min(out, out + side * 10), -HALF, low), (max(out, out + side * 10), HALF, low + 9), '-y +y')
            # Stepped gable
            for step in range(5):
                x0, x1 = side * half * (1 - (step + 1) / 5.0), side * (half * (1 - step / 5.0) + (12.0 if step == 0 else 0.0))
                height = rise * (step + 1) / 5.0 + 55.0
                end.box('brick', (min(x0, x1), -26, 0), (max(x0, x1), 6, height), '-z')
                end.box('stone', (min(x0, x1) - 2, -30, height), (max(x0, x1) + 2, 10, height + 8), '-z')
        roof.box('tile', (-6, -HALF, rise + thick - 4), (6, HALF, rise + thick + 8), '-y +y -z')
        end.quad('glass', [(-40, 6.5, rise * 0.3), (40, 6.5, rise * 0.3), (40, 6.5, rise * 0.3 + 110), (-40, 6.5, rise * 0.3 + 110)], (0, 1, 0))
    return made


def surface_material(surface, part=''):
    """The material for a surface of the game, made once per file, or once more for a part with a name of its own."""
    known = next((found for found in bpy.data.materials if found.bcs_surface == surface and checks.part_of(found) == part), None)
    if known:
        return known
    entry = next(entry for entry in layout.RULES['surfaces'] if entry['id'] == surface)
    material = bpy.data.materials.new(checks.PREFIX + (part or entry['label'].split(',')[0]))
    material.bcs_surface = surface
    checks.name_part(material, part)
    material.diffuse_color = (*entry['color'], 1.0)
    if bpy.app.version < (5, 0, 0):
        material.use_nodes = True
    main = next((node for node in material.node_tree.nodes if node.type == 'BSDF_PRINCIPLED'), None) if material.node_tree else None
    if main:
        main.inputs['Base Color'].default_value = (*entry['color'], 1.0)
        main.inputs['Roughness'].default_value = 0.15 if surface == 'glass' else 0.8
    return material


def box_object(name, low, high, surface='concrete'):
    """A plain box in cm to begin with."""
    builder = Builder()
    builder.box(surface, low, high)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(builder.points, [], builder.faces)
    mesh.materials.append(surface_material(surface))
    mesh.update()
    return bpy.data.objects.new(name, mesh)


def make(context):
    """Puts the example into the file, its modules in a row. Returns the collection."""
    collection = bpy.data.collections.new('Speicher_Beispiel')
    context.scene.collection.children.link(collection)
    kit = collection.bcs_kit
    kit.width, kit.height = W / 100.0, H / 100.0
    kit.regions, kit.kinds, kit.towns = {'North'}, {'Warehouse', 'Home'}, 'Hamburg'
    kit.wide_min, kit.wide_max, kit.deep_min, kit.deep_max, kit.floors_min, kit.floors_max = 2, 5, 2, 4, 2, 5
    kit.is_kit = True
    along = 0.0
    before = None
    for (slot, variant), builder in list(_facades().items()) + list(_others().items()):
        mesh = bpy.data.meshes.new('{}_{}'.format(slot, variant))
        mesh.from_pydata(builder.points, [], builder.faces)
        names = sorted(set(builder.surfaces))
        for name in names:
            mesh.materials.append(surface_material(name))
        for face, name in zip(mesh.polygons, builder.surfaces):
            face.material_index = names.index(name)
        mesh.update()
        obj = bpy.data.objects.new('{}_{}'.format(slot, variant), mesh)
        obj.bcs_module.slot, obj.bcs_module.variant = slot, variant
        collection.objects.link(obj)
        wide = max(abs(point[1]) for point in builder.points) * 2.0
        along += wide * 0.5 + (0.8 if before is not None else 0.0)
        obj.location = (0.0, along, 0.0)
        along += wide * 0.5
        before = obj
    return collection

