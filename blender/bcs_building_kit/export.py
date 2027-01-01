"""Hands a kit over to the Unreal project: modules.bin, textures and kit.json below <project>/BuildingKits/<kit>.

The plugin BcsLivingWorld reads them while the editor runs (Content/Python/bcs_living_world/kits.py). modules.bin is built like
Resources/models.bin of that plugin (scripts/living-world/mesh.mjs), with one more list: the sections of every mesh.
"""
import json
import math
import os
import shutil
import struct

import bpy

from . import checks, layout, scene

FORMAT = 1
FOLDER = 'BuildingKits'
SURFACE_SLOT = 'BCS_Surface'
HERE = os.path.dirname(os.path.abspath(__file__))


def default_project():
    """What pnpm blender has written down for this computer."""
    try:
        with open(os.path.join(HERE, 'project.json'), 'r', encoding='utf-8') as file:
            return json.load(file).get('project', '')
    except (OSError, ValueError):
        return ''


def project_folder(path):
    """The folder with the .uproject file, None if there is none."""
    path = bpy.path.abspath(path) if path else ''
    if path.lower().endswith('.uproject'):
        path = os.path.dirname(path)
    try:
        return path if path and any(name.lower().endswith('.uproject') for name in os.listdir(path)) else None
    except OSError:
        return None


# Coordinates for the surfaces of the game: metres on walls and roofs, 0 to 1 on a pane

def _islands(triangles, points):
    """Groups of triangles that touch, by the place of their corners."""
    parent = {}

    def root(key):
        while parent.setdefault(key, key) != key:
            parent[key] = parent[parent[key]]
            key = parent[key]
        return key

    keys = {}
    for corners in triangles:
        own = [tuple(round(v, 1) for v in points[i]) for i in corners]
        keys[corners] = own[0]
        for other in own[1:]:
            parent[root(other)] = root(own[0])
    groups = {}
    for corners in triangles:
        groups.setdefault(root(keys[corners]), []).append(corners)
    return groups.values()


def _axes(normal):
    """Two directions in the plane of a face: along it and up (on a roof: down, the way the tiles lie)."""
    x, y, z = normal
    flat = math.hypot(x, y)
    if flat < 0.05:
        return (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
    along = (abs(y) / flat, -x / flat * (1.0 if y > 0.0 else -1.0), 0.0) if abs(y) > abs(x) else (-y / flat * (1.0 if x > 0.0 else -1.0), abs(x) / flat, 0.0)
    up = (-x / flat * z, -y / flat * z, flat)
    if z > 0.15:
        up = tuple(-v for v in up)
    return along, up


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _face_normal(points, corners):
    a, b, c = (points[i] for i in corners)
    u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
    # The corners run the other way round in the axes of the game
    n = (v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0])
    size = math.sqrt(_dot(n, n))
    return tuple(value / size for value in n) if size > 1e-6 else None


def surface_uvs(module, triangles, fill):
    """{corner: (u, v)} for a surface of the game."""
    found = {}
    if not fill:
        for corners in triangles:
            normal = _face_normal(module.points, corners)
            along, up = _axes(normal or (1.0, 0.0, 0.0))
            for corner in corners:
                point = module.points[corner]
                found[corner] = (_dot(point, along) / 100.0, _dot(point, up) / 100.0)
        return found
    for group in _islands(triangles, module.points):
        normal = next((n for n in (_face_normal(module.points, corners) for corners in group) if n), (1.0, 0.0, 0.0))
        along, up = _axes(normal)
        places = {corner: (_dot(module.points[corner], along), _dot(module.points[corner], up)) for corners in group for corner in corners}
        low = [min(place[axis] for place in places.values()) for axis in range(2)]
        size = [max(max(place[axis] for place in places.values()) - low[axis], 0.1) for axis in range(2)]
        for corner, place in places.items():
            found[corner] = ((place[0] - low[0]) / size[0], (place[1] - low[1]) / size[1])
    return found


def pack_module(module):
    """(entry for the list, bytes, own materials)."""
    groups, names = {}, {}
    for corners, index, _face in module.triangles:
        if _face_normal(module.points, corners) is None:
            continue
        material = module.materials[index] if index < len(module.materials) else None
        own = material if material and material.bcs_surface == 'OWN' else None
        surface = checks.SURFACES[material.bcs_surface if material and not own else 'concrete']
        if index not in names:
            names[index] = checks.part_of(material) if material and not own else ''
        # An own material has its own name, parts are only for the surfaces of the game
        groups.setdefault((own, names[index]), {}).setdefault(None if own else surface['id'], []).append(corners)
    vertices, indices, sections, known = bytearray(), [], [], {}
    # The surfaces of the game come first
    for own, part in sorted(groups, key=lambda group: (group[0] is not None, group[0].name if group[0] else group[1])):
        before = len(indices)
        for surface, triangles in groups[(own, part)].items():
            kind = 0 if own else checks.SURFACES[surface]['kind']
            uvs = None if own else surface_uvs(module, triangles, checks.SURFACES[surface].get('fill', False))
            for corners in triangles:
                for corner in corners:
                    if own:
                        uv = module.uvs[corner] or (0.0, 0.0)
                        # Unreal counts from the upper edge
                        uv = (uv[0], 1.0 - uv[1])
                    else:
                        uv = uvs[corner]
                    data = struct.pack('<12f', *module.points[corner], *module.normals[corner], *uv, float(kind), 0.0, *module.parts[corner])
                    if (own, data) not in known:
                        known[(own, data)] = len(vertices) // 48
                        vertices += data
                    indices.append(known[(own, data)])
        sections.append({'slot': material_name(own) if own else SURFACE_SLOT, **({'part': part} if part else {}), 'triangles': (len(indices) - before) // 3})
    entry = {'name': module.name, 'material': 'Kit', 'nanite': True, 'vertices': len(vertices) // 48, 'triangles': len(indices) // 3, 'sections': sections}
    return entry, bytes(vertices) + struct.pack('<{}I'.format(len(indices)), *indices), [own for own, _part in groups if own]


def pack(modules):
    """The whole file and all own materials."""
    entries, blocks, materials, offset = [], [], {}, 0
    for module in modules:
        entry, block, own = pack_module(module)
        entry['offset'] = offset
        offset += len(block)
        entries.append(entry)
        blocks.append(block)
        materials.update({material.name: material for material in own})
    text = json.dumps({'version': 1, 'meshes': entries}, ensure_ascii=False).encode('utf-8')
    return b'BCSLW001' + struct.pack('<I', len(text)) + text + b''.join(blocks), entries, [materials[name] for name in sorted(materials)]


# Own materials

def material_name(material):
    return 'M_' + scene.clean_name(material.name)


def _source(socket):
    return socket.links[0].from_node if socket and socket.is_linked else None


def _image(socket):
    node = _source(socket)
    if node and node.type == 'NORMAL_MAP':
        node = _source(node.inputs.get('Color'))
    return node.image if node and node.type == 'TEX_IMAGE' and node.image else None


def describe_material(material, folder, notes):
    """Numbers and textures of a Principled material. Everything else can not be carried over."""
    found = {'name': material_name(material), 'color': list(material.diffuse_color[:3]), 'roughness': material.roughness, 'metallic': material.metallic, 'emission': [0.0, 0.0, 0.0], 'textures': {}}
    nodes = material.node_tree.nodes if material.node_tree else []
    main = next((node for node in nodes if node.type == 'BSDF_PRINCIPLED'), None)
    if not main:
        if material.node_tree and len(nodes) > 0:
            notes.append('„{}“ hat keinen Principled BSDF, nur die Farbe kommt mit'.format(material.name))
        return found
    found['color'] = list(main.inputs['Base Color'].default_value[:3])
    found['roughness'] = main.inputs['Roughness'].default_value
    found['metallic'] = main.inputs['Metallic'].default_value
    strength = main.inputs['Emission Strength'].default_value
    found['emission'] = [value * strength for value in main.inputs['Emission Color'].default_value[:3]]
    for key, socket in (('color', 'Base Color'), ('roughness', 'Roughness'), ('metallic', 'Metallic'), ('normal', 'Normal'), ('emission', 'Emission Color')):
        plug = main.inputs[socket]
        image = _image(plug)
        if image:
            file = write_image(image, folder, notes)
            if file:
                found['textures'][key] = file
        elif plug.is_linked:
            notes.append('„{}“: {} kommt aus Knoten, die Unreal nicht kennt. Bitte zu einer Textur backen'.format(material.name, socket))
    return found


def write_image(image, folder, notes):
    """Writes a copy as PNG. Returns the name of the file."""
    name = scene.clean_name(os.path.splitext(image.name)[0]) + '.png'
    path = os.path.join(folder, 'textures', name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if image.packed_file and not image.is_dirty and bytes(image.packed_file.data[:8]) == b'\x89PNG\r\n\x1a\n':
        with open(path, 'wb') as file:
            file.write(image.packed_file.data)
        return name
    source = bpy.path.abspath(image.filepath_raw, library=image.library) if image.filepath_raw else ''
    if source.lower().endswith('.png') and os.path.isfile(source) and not image.is_dirty:
        shutil.copyfile(source, path)
        return name
    copy = image.copy()
    try:
        # A copy of an image that was made in Blender starts empty
        if not copy.has_data or image.source == 'GENERATED':
            copy.pixels[:] = image.pixels[:]
        copy.file_format = 'PNG'
        copy.save(filepath=path)
        return name
    except RuntimeError as error:
        notes.append('Textur „{}“ lässt sich nicht schreiben: {}'.format(image.name, error))
        return None
    finally:
        bpy.data.images.remove(copy)


def painted(marker):
    """Which materials of the app the parts wear. That is chosen in the app, Blender only hands it on."""
    try:
        with open(marker, 'r', encoding='utf-8') as file:
            return json.load(file).get('paint') or []
    except (OSError, ValueError):
        return []


def _keep_choices(paint, modules):
    """Choices for a surface that now only exists as parts with names of their own go to these parts."""
    found = set()
    for module in modules:
        for index in {triangle[1] for triangle in module.triangles}:
            material = module.materials[index] if index < len(module.materials) else None
            if material and material.bcs_surface != 'OWN':
                found.add(('{}:{}'.format(SURFACE_SLOT, checks.SURFACES[material.bcs_surface]['kind']), checks.part_of(material)))
    whole = {slot for slot, part in found if not part}
    kept = []
    for use in paint:
        parts = sorted(part for slot, part in found if slot == use['slot'] and part)
        if use['slot'] in whole or not parts:
            kept.append(use)
            continue
        slots = ['{}:{}'.format(use['slot'], part) for part in parts]
        kept += [{**use, 'slot': slot} for slot in slots if not any(other['module'] == use['module'] and other['slot'] == slot for other in paint)]
    return kept


def write_folder(folder, marker, modules, text):
    """Writes modules.bin, the textures and, as the last file, marker: the editor waits for it. Returns notes for the user."""
    os.makedirs(folder, exist_ok=True)
    marker = os.path.join(folder, marker)
    paint = _keep_choices(text['paint'] if 'paint' in text else painted(marker), modules)
    text = {key: value for key, value in text.items() if key != 'paint'}
    if paint:
        text['paint'] = paint
    # From here on the editor must not read something half finished
    if os.path.exists(marker):
        os.remove(marker)
    shutil.rmtree(os.path.join(folder, 'textures'), ignore_errors=True)
    notes = []
    data, entries, materials = pack(modules)
    with open(os.path.join(folder, 'modules.bin'), 'wb') as file:
        file.write(data)
    text = {'format': FORMAT, **text, 'modules': [entry['name'] for entry in entries], 'materials': [describe_material(material, folder, notes) for material in materials]}
    with open(marker + '.part', 'w', encoding='utf-8') as file:
        json.dump(text, file, ensure_ascii=False, indent=1)
    os.replace(marker + '.part', marker)
    return notes


SETTINGS = ('name', 'type', 'width', 'height', 'flat', 'share', 'wide', 'deep', 'floors', 'regions', 'kinds', 'towns', 'verge', 'step', 'step_houses')
# Kits from before these settings existed
DEFAULTS = {'type': 'house', 'verge': 1.0, 'step': 0.0, 'step_houses': 5}


def settings(kit):
    """The part of kit.json that does not come from the modules."""
    # Blender keeps numbers with 7 digits, 340.0000095 cm are 340
    return {
        'name': kit.name, 'type': kit.type, 'width': round(kit.width, 3), 'height': round(kit.height, 3), 'flat': kit.flat, 'share': round(kit.share, 4),
        'wide': list(kit.wide), 'deep': list(kit.deep), 'floors': list(kit.floors),
        'regions': kit.regions, 'kinds': kit.kinds, 'towns': kit.towns,
        'verge': round(kit.verge, 3), 'step': round(kit.step, 2), 'step_houses': kit.step_houses,
    }


def settings_of(text):
    text = {**DEFAULTS, **text}
    return {key: text[key] for key in SETTINGS if key in text}


def solid_modules(collection):
    return [module for module in scene.read_modules(collection) if module.triangles]


def hand_over(collection, project, more=None):
    """Writes the kit for Unreal. more: further entries of kit.json. Returns (folder, notes)."""
    kit = scene.read_kit(collection)
    folder = os.path.join(project, FOLDER, kit.name)
    return folder, write_folder(folder, 'kit.json', solid_modules(collection), {**settings(kit), **(more or {})})
