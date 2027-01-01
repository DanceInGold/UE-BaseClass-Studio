"""Opens a kit that the game already has: one that was handed over before, or the built-in parts of a region.

It is the way back of export.py. Kits of the project lie in <project>/BuildingKits/<kit>, the built-in ones in builtin/<region> beside
this file, where pnpm blender puts them (scripts/lib/builtin-kits.mjs). Both have the same files.
"""
import json
import os
import struct

import bpy
from mathutils import Vector

from . import example, export, layout, scene

# The library of the app, see studio.py
LIBRARY = 'BuildingLibrary'
BUILTIN = os.path.join(export.HERE, 'builtin')
SURFACE_OF = {surface['kind']: surface['id'] for surface in layout.RULES['surfaces']}
# Random number and shade of every corner of the built-in parts, so that a kit comes back as it was
PART = 'bcs_part'


def _titles(folder):
    """{name of the folder: name of the kit} for all finished kits below a folder."""
    found = {}
    try:
        names = sorted(os.listdir(folder)) if folder else []
    except OSError:
        return found
    for name in names:
        try:
            with open(os.path.join(folder, name, 'kit.json'), 'r', encoding='utf-8') as file:
                found[name] = json.load(file).get('name', name)
        except (OSError, ValueError):
            pass
    return found


def _type(name):
    with open(os.path.join(BUILTIN, name, 'kit.json'), 'r', encoding='utf-8') as file:
        return json.load(file).get('type', 'house')


def kits(project):
    """(key, name, what it is) for everything that can be opened."""
    own = _titles(os.path.join(project, export.FOLDER) if project else '')
    found = [('PROJECT:' + name, title, 'Bausatz aus deinem Unreal-Projekt') for name, title in own.items()]
    builtin = _titles(BUILTIN)
    for region in layout.RULES['regions']:
        if region['id'] in builtin:
            del builtin[region['id']]
            found.append(('BUILTIN:' + region['id'], 'Eingebaut: ' + region['label'], 'Die Teile, aus denen das Spiel dort baut, solange kein eigener Bausatz passt'))
    quay = builtin.pop('Quay', None)
    if quay:
        found.append(('BUILTIN:Quay', 'Eingebaut: ' + quay, 'Die Mauer am Ufer in Bauzonen „Kaimauer“'))
    for name in [name for name in builtin if _type(name) == 'structure']:
        found.append(('BUILTIN:' + name, 'Eingebaut: ' + builtin.pop(name).replace('_', ' '), 'Bauwerke, die das Spiel überall dort aufstellt, wo kein eigener Bausatz passt'))
    # What is left are kinds of buildings that look the same in every region
    return found + [('BUILTIN:' + name, 'Eingebaut: ' + title, 'Die Teile für diese Gebäudeart, in jeder Region gleich') for name, title in builtin.items()]


def folder_of(project, key):
    place, name = key.split(':', 1)
    return os.path.join(BUILTIN, name) if place == 'BUILTIN' else os.path.join(project, LIBRARY if place == 'LIBRARY' else export.FOLDER, name)


def apply_settings(collection, text):
    """Settings of a kit.json into the panel. What is changed here afterwards can be told apart."""
    kit = collection.bcs_kit
    text = export.settings_of(text)
    kit.type = text['type']
    kit.width, kit.height, kit.flat, kit.share = text['width'] / 100.0, text['height'] / 100.0, text['flat'], text['share']
    kit.regions, kit.kinds, kit.towns = set(text['regions']), set(text['kinds']), ', '.join(text['towns'])
    kit.verge, kit.step, kit.step_houses = text['verge'], text['step'] / 100.0, text['step_houses']
    for name in ('wide', 'deep', 'floors'):
        setattr(kit, name + '_min', text[name][0])
        setattr(kit, name + '_max', text[name][1])
    collection['bcs_synced'] = json.dumps(export.settings(scene.read_kit(collection)))


def read_file(path):
    """[(name, corners, triangles, (slot, part) of every triangle)] of a modules.bin. corners: 12 numbers each."""
    with open(path, 'rb') as file:
        data = file.read()
    if data[:8] != b'BCSLW001':
        raise ValueError('modules.bin ist beschädigt')
    length = struct.unpack_from('<I', data, 8)[0]
    found = []
    for mesh in json.loads(data[12:12 + length])['meshes']:
        start = 12 + length + mesh['offset']
        corners = [struct.unpack_from('<12f', data, start + index * 48) for index in range(mesh['vertices'])]
        indices = struct.unpack_from('<{}I'.format(mesh['triangles'] * 3), data, start + mesh['vertices'] * 48)
        slots = [(section['slot'], section.get('part', '')) for section in mesh['sections'] for _ in range(section['triangles'])]
        found.append((mesh['name'], corners, [indices[at:at + 3] for at in range(0, len(indices), 3)], slots))
    return found


def _normal(points):
    a, b, c = (Vector(point) for point in points[:3])
    return (b - a).cross(c - a).normalized()


def _faces(corners, triangles, kinds):
    """Two triangles of the same quad become one face again: [(corner numbers, kind)]."""
    faces = []
    for corner, kind in zip(triangles, kinds):
        last = faces[-1] if faces else None
        if last and last[1] == kind and len(last[0]) == 3:
            shared = [index for index in corner if index in last[0]]
            new = [index for index in corner if index not in last[0]]
            if len(shared) == 2 and len(new) == 1:
                # The new corner goes between the two shared ones
                before = last[0]
                at = next(i for i in range(3) if {before[i], before[(i + 1) % 3]} == set(shared))
                quad = before[:at + 1] + new + before[at + 1:]
                places = [corners[index][:3] for index in quad]
                normals = [_normal([places[i - 1], places[i], places[(i + 1) % 4]]) for i in range(4)]
                if all(normal.dot(normals[0]) > 0.999 for normal in normals):
                    faces[-1] = (quad, kind)
                    continue
        faces.append((list(corner), kind))
    return faces


def _mesh(name, corners, triangles, slots, own):
    """One module as a mesh that can be edited: corners at the same place are one vertex."""
    # Y runs the other way in Blender. The corners of a front then run the right way round by themselves
    places = [(c[0] / 100.0, -c[1] / 100.0, c[2] / 100.0) for c in corners]
    kinds = [slot if slot != export.SURFACE_SLOT else (round(corners[triangle[0]][8]), part) for triangle, (slot, part) in zip(triangles, slots)]
    points, known, faces, loops, used, taken = [], {}, [], [], [], set()
    for face, kind in _faces([(*places[index], *corners[index][3:]) for index in range(len(corners))], triangles, kinds):
        keys = [tuple(round(value, 4) for value in places[index]) for index in face]
        if len(set(keys)) != len(keys):
            continue
        # The other side of a thin sheet needs vertices of its own
        double = frozenset(keys) in taken
        taken.add(frozenset(keys))
        numbers = []
        for key, index in zip(keys, face):
            if double or key not in known:
                points.append(places[index])
                if double:
                    numbers.append(len(points) - 1)
                    continue
                known[key] = len(points) - 1
            numbers.append(known[key])
        faces.append(numbers)
        loops += face
        used.append(kind)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    materials = sorted(set(used), key=str)
    for kind in materials:
        mesh.materials.append(own.get(kind) if isinstance(kind, str) else example.surface_material(SURFACE_OF.get(kind[0], 'concrete'), kind[1]))
    mesh.polygons.foreach_set('material_index', [materials.index(kind) for kind in used])
    layer = mesh.uv_layers.new(name='UVMap')
    layer.data.foreach_set('uv', [value for index in loops for value in (corners[index][6], 1.0 - corners[index][7])])
    if any(corner[10:12] != (0.0, 1.0) for corner in corners):
        part = mesh.attributes.new(PART, 'FLOAT2', 'CORNER')
        part.data.foreach_set('vector', [value for index in loops for value in corners[index][10:12]])
    mesh.update()
    # Round parts keep their soft light, everything else is flat anyway
    normals = [(corners[index][3], -corners[index][4], corners[index][5]) for index in loops]
    flat = [face.normal for face in mesh.polygons for _ in face.loop_indices]
    if any(Vector(normal).dot(own_normal) < 0.999 for normal, own_normal in zip(normals, flat)):
        mesh.polygons.foreach_set('use_smooth', [True] * len(mesh.polygons))
        mesh.normals_split_custom_set(normals)
    return mesh


def _own_material(entry, folder):
    """The way back of export.describe_material."""
    name = entry['name'][2:] if entry['name'].startswith('M_') else entry['name']
    for known in bpy.data.materials:
        if known.bcs_surface == 'OWN' and export.material_name(known) == entry['name']:
            return known
    material = bpy.data.materials.new(name)
    material.diffuse_color = (*entry['color'], 1.0)
    if bpy.app.version < (5, 0, 0):
        material.use_nodes = True
    tree = material.node_tree
    main = next(node for node in tree.nodes if node.type == 'BSDF_PRINCIPLED')
    main.inputs['Base Color'].default_value = (*entry['color'], 1.0)
    main.inputs['Roughness'].default_value = entry['roughness']
    main.inputs['Metallic'].default_value = entry['metallic']
    if any(entry['emission']):
        main.inputs['Emission Color'].default_value = (*entry['emission'], 1.0)
        main.inputs['Emission Strength'].default_value = 1.0
    for number, (key, socket) in enumerate((('color', 'Base Color'), ('roughness', 'Roughness'), ('metallic', 'Metallic'), ('normal', 'Normal'), ('emission', 'Emission Color'))):
        path = os.path.join(folder, 'textures', os.path.basename(entry['textures'].get(key, '')))
        if not entry['textures'].get(key) or not os.path.isfile(path):
            continue
        image = bpy.data.images.load(path)
        # Into the .blend file: handing over clears the folder of the kit first
        image.pack()
        image.colorspace_settings.name = 'sRGB' if key in ('color', 'emission') else 'Non-Color'
        node = tree.nodes.new('ShaderNodeTexImage')
        node.image = image
        node.location = (-600.0, 300.0 - 280.0 * number)
        plug = node.outputs['Color']
        if key == 'normal':
            bump = tree.nodes.new('ShaderNodeNormalMap')
            bump.location = (-300.0, 300.0 - 280.0 * number)
            tree.links.new(plug, bump.inputs['Color'])
            plug = bump.outputs['Normal']
        tree.links.new(plug, main.inputs[socket])
        if key == 'emission':
            main.inputs['Emission Strength'].default_value = 1.0
    return material


def _add_modules(context, collection, folder, text, wanted=None):
    """Puts modules of a folder into the collection, one behind the other. wanted: only these."""
    own = {entry['name']: _own_material(entry, folder) for entry in text['materials']}
    order = {slot['id']: number for number, slot in enumerate(layout.RULES['slots'])}
    here = scene.module_objects(collection)
    along = max([0.0] + [obj.matrix_world.translation.y + max([abs(corner[1]) for corner in obj.bound_box]) + 0.8 for obj in here])
    # Beside the kits that are already there
    behind = here[0].matrix_world.translation.x if here else min([0.0] + [obj.matrix_world.translation.x - 15.0 for known in scene.collections(context.scene) if known != collection for obj in scene.module_objects(known)])
    for name, corners, triangles, slots in sorted(read_file(os.path.join(folder, 'modules.bin')), key=lambda module: (order.get(module[0].split('_')[0], 99), module[0])):
        slot, _, variant = name.partition('_')
        if slot not in order or wanted is not None and name not in wanted:
            continue
        obj = bpy.data.objects.new(name, _mesh(name, corners, triangles, slots, own))
        obj.bcs_module.slot, obj.bcs_module.variant = slot, variant or 'A'
        collection.objects.link(obj)
        half = max(max(abs(point.co.y) for point in obj.data.vertices), 0.5)
        along += half
        obj.location = (behind, along, 0.0)
        along += half + 0.8
    context.view_layer.update()


def remember_modules(collection, names):
    """Which modules the app and this file had in common the last time they met."""
    collection['bcs_modules'] = json.dumps(sorted(names))


def follow_modules(context, collection, folder, text):
    """Modules that were added or deleted in the app since the last time. What was changed here stays."""
    there, here = set(text['modules']), scene.objects_by_name(collection)
    before = set(json.loads(collection.get('bcs_modules', 'null')) or there)
    for obj in [obj for name, obj in here.items() if name in before - there]:
        bpy.data.objects.remove(obj, do_unlink=True)
    new = there - before - set(here)
    if new:
        _add_modules(context, collection, folder, text, new)
    remember_modules(collection, there)


def open_kit(context, project, key):
    """Puts a kit into the file. Returns its collection, or the one that is already open."""
    folder = folder_of(project, key)
    with open(os.path.join(folder, 'kit.json'), 'r', encoding='utf-8') as file:
        text = json.load(file)
    if text.get('format') != export.FORMAT:
        raise ValueError('Der Bausatz kommt aus einer anderen Version des Blender-Plugins')
    if key.startswith('BUILTIN:') and project:
        # Changed parts that were handed over before are a kit of their own and stay
        name, number = text['name'], 2
        while os.path.isdir(os.path.join(project, export.FOLDER, text['name'])):
            text['name'] = '{}_{}'.format(name, number)
            number += 1
    for known in scene.collections(context.scene):
        if scene.clean_name(known.name) == text['name']:
            return known, False
    # A collection that is no longer in the scene must not take the name away
    old = bpy.data.collections.get(text['name'])
    if old and not old.users:
        bpy.data.collections.remove(old)
    collection = bpy.data.collections.new(text['name'])
    context.scene.collection.children.link(collection)
    collection.bcs_kit.is_kit = True
    apply_settings(collection, text)
    _add_modules(context, collection, folder, text)
    remember_modules(collection, text['modules'])
    return collection, True
