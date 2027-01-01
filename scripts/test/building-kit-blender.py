"""Uses the add-on in a real Blender: python with the module bpy, or blender --background --python-exit-code 1 --python <this file>.

    python scripts/test/building-kit-blender.py [folder for the kit]
"""
import json
import os
import struct
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'blender'))
import bpy
from mathutils import Vector  # noqa: E402

bpy.ops.wm.read_factory_settings(use_empty=True)
import bcs_building_kit  # noqa: E402
from bcs_building_kit import checks, houses, library  # noqa: E402

bcs_building_kit.register()


def problems():
    found = checks.check(collection)
    return [(problem.level, problem.obj.name if problem.obj else '', problem.text) for problem in found]


def expect(ok, text):
    if not ok:
        raise AssertionError('{}\n{}'.format(text, '\n'.join(map(str, problems()))))
    print('ok  ' + text)


before = set(bpy.data.collections)
bpy.ops.bcs.example()
collection = next(c for c in bpy.data.collections if c not in before and any(o.bcs_module.slot != 'NONE' for o in c.all_objects))
expect(len(bpy.data.collections['BCS Vorschau'].objects) > 30, 'the example builds a house')
expect(problems() == [], 'the example has no problems')

project = tempfile.mkdtemp(prefix='bcs-kit-') if len(sys.argv) < 2 or sys.argv[-1].endswith('.py') else sys.argv[-1]
os.makedirs(project, exist_ok=True)
open(os.path.join(project, 'Test.uproject'), 'w').write('{}')

# An own material with a texture beside the surfaces of the game
wall = next(o for o in collection.all_objects if o.bcs_module.slot == 'Wall')
material = bpy.data.materials.new('Türkiser Putz')
material.use_nodes = True
main = next(node for node in material.node_tree.nodes if node.type == 'BSDF_PRINCIPLED')
image = bpy.data.images.new('Putz Farbe', 8, 8)
image.pixels[:] = [0.25, 0.5, 0.75, 1.0] * 64
texture = material.node_tree.nodes.new('ShaderNodeTexImage')
texture.image = image
material.node_tree.links.new(texture.outputs['Color'], main.inputs['Base Color'])
main.inputs['Roughness'].default_value = 0.25
wall.data.uv_layers.new(name='UVMap') if not wall.data.uv_layers else None
wall.data.materials.append(material)
wall.data.polygons[0].material_index = len(wall.data.materials) - 1
expect(bpy.ops.bcs.hand_over(project=project) == {'FINISHED'}, 'the kit is handed over')
folder = os.path.join(project, 'BuildingKits', next(iter(os.listdir(os.path.join(project, 'BuildingKits')))))
kit_folder = folder
kit = json.load(open(os.path.join(folder, 'kit.json'), encoding='utf-8'))
own = kit['materials'][0]
expect(own['name'] == 'M_Tuerkiser_Putz' and abs(own['roughness'] - 0.25) < 1e-6, 'the own material comes along')
expect(open(os.path.join(folder, 'textures', own['textures']['color']), 'rb').read(8) == b'\x89PNG\r\n\x1a\n', 'its texture is a PNG')

data = open(os.path.join(folder, 'modules.bin'), 'rb').read()
length = struct.unpack('<I', data[8:12])[0]
meshes = {mesh['name']: mesh for mesh in json.loads(data[12:12 + length])['meshes']}
expect(data[:8] == b'BCSLW001' and sorted(meshes) == sorted(kit['modules']), 'modules.bin holds all modules')
for mesh in meshes.values():
    start = 12 + length + mesh['offset']
    indices = struct.unpack_from('<{}I'.format(mesh['triangles'] * 3), data, start + mesh['vertices'] * 48)
    assert max(indices) < mesh['vertices'] and sum(part['triangles'] for part in mesh['sections']) == mesh['triangles'], mesh['name']
    # Every triangle looks where its normals look, otherwise the game would show the inside
    corners = [struct.unpack_from('<6f', data, start + index * 48) for index in indices]
    wrong = 0
    for a, b, c in zip(corners[::3], corners[1::3], corners[2::3]):
        u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
        cross = (v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0])
        wrong += sum(cross[i] * (a[3 + i] + b[3 + i] + c[3 + i]) for i in range(3)) < 0.0
    assert wrong == 0, '{}: {} triangles inside out'.format(mesh['name'], wrong)
print('ok  all triangles point to their corners and outwards')
expect([part['slot'] for part in meshes[wall.name if wall.name in meshes else 'Wall_A']['sections']] == ['BCS_Surface', 'M_Tuerkiser_Putz'], 'the wall has a section for each material')


# Every material in Blender is a choice of its own in the app, also if two have the same surface
def parts(file):
    """{module: {(number of the surface, part)}} for the surfaces of the game."""
    return {name: {(round(corners[face[0]][8]), part) for face, (slot, part) in zip(faces, slots) if slot == 'BCS_Surface'} for name, corners, faces, slots in library.read_file(file)}


pane = next(o for o in collection.all_objects if o.bcs_module.slot == 'Window' and o.bcs_module.variant == 'A')
shared = next(slot.material for slot in pane.material_slots if slot.material.bcs_surface == 'brick')
expect(parts(os.path.join(folder, 'modules.bin'))['Window_A'] == {(1, ''), (2, ''), (5, ''), (22, '')}, 'the surfaces of the example have no parts')
expect(len(bcs_building_kit._wearers(shared)) > 3, 'the shared material is told apart')
bpy.context.view_layer.objects.active = pane
pane.active_material_index = next(index for index, slot in enumerate(pane.material_slots) if slot.material == shared)
expect(bpy.ops.bcs.own_surface() == {'FINISHED'} and bcs_building_kit._wearers(pane.active_material) == [pane] and pane not in bcs_building_kit._wearers(shared), 'one module gets its own copy')
bpy.ops.bcs.hand_over(project=project)
found = parts(os.path.join(folder, 'modules.bin'))
expect(found['Window_A'] == {(1, 'Backstein ' + pane.name), (2, ''), (5, ''), (22, '')} and (1, '') in found['Door_A'], 'and a choice of its own')
pane.active_material.bcs_surface = 'plaster'
shared.name = 'Mauer'
bpy.ops.bcs.hand_over(project=project)
found = parts(os.path.join(folder, 'modules.bin'))
expect(found['Window_A'] == {(0, 'Backstein ' + pane.name), (2, ''), (5, ''), (22, '')} and (1, 'Mauer') in found['Door_A'], 'another surface changes only this one, and a name of its own counts')
pane.active_material = shared
shared.name = 'BCS Backstein'
bpy.ops.bcs.hand_over(project=project)


# What a beginner does wrong
def broken(text, change, undo, word):
    change()
    bpy.context.view_layer.update()
    found = problems()
    undo()
    bpy.context.view_layer.update()
    assert any(word in problem[2] for problem in found), '{}: „{}“ not in {}'.format(text, word, found)
    print('ok  found: {} ({})'.format(text, next(problem[2] for problem in found if word in problem[2])))


base = len(problems())
window = next(o for o in collection.all_objects if o.bcs_module.slot == 'Window')


def scale(value):
    window.scale = (1.0, value, 1.0)


broken('a window that is too narrow', lambda: scale(0.8), lambda: scale(1.0), 'Lücke')
door = next(o for o in collection.all_objects if o.bcs_module.slot == 'Door')
broken('no door', lambda: setattr(door.bcs_module, 'slot', 'NONE'), lambda: setattr(door.bcs_module, 'slot', 'Door'), 'Tür')
mesh = window.data
broken('faces inside out', lambda: mesh.flip_normals(), lambda: mesh.flip_normals(), 'innen')
expect(len(problems()) == base, 'everything is whole again')

# An own model for a real house: 20 m long to the north and south, 10 m deep, gable roof, front to the west
corners = [(-10.0, -5.0, 6.0), (10.0, -5.0, 6.0), (10.0, 5.0, 6.0), (-10.0, 5.0, 6.0), (-10.0, 0.0, 9.0), (10.0, 0.0, 9.0)]
template = {
    'format': 1, 'building': 'HH_TEST_1', 'name': 'Testhaus', 'kind': 'Home', 'latitude': 53.541234567, 'longitude': 9.98, 'floors': 2, 'yaw': -90.0, 'points': corners,
    'walls': [{'kind': 0, 'top': top} for top in ([1, 0], [2, 5, 1], [3, 2], [0, 4, 3])], 'roof': [[0, 1, 5], [0, 5, 4], [2, 3, 4], [2, 4, 5]],
}
os.makedirs(os.path.join(project, 'BuildingKits', 'Templates'), exist_ok=True)
with open(os.path.join(project, 'BuildingKits', 'Templates', 'HH_TEST_1.json'), 'w', encoding='utf-8') as file:
    json.dump(template, file)
expect(houses.templates(project) == ['HH_TEST_1'], 'the template of the game is found')
bpy.ops.bcs.load_house(building='HH_TEST_1', project=project)
house = houses.active(bpy.context)
expect(house.name == 'Testhaus' and [p.level for p in houses.check(house)] == [checks.ERROR], 'an empty house can not be handed over')
frame = houses.template_object(house)
front = max(frame.data.polygons, key=lambda face: (face.normal.x > 0.99, face.area))
expect(front.normal.x > 0.99 and abs(front.area - 120.0) < 0.01, 'the longest wall looks to +X')
bpy.ops.bcs.start_house()
raw = bpy.context.object
expect(houses.check(house) == [], 'the shell of the real house has no problems')
low = [min(vertex.co[axis] for vertex in raw.data.vertices) for axis in range(3)]
expect(low == [-5.0, -10.0, -3.0], 'it stands around the middle and goes below the ground')
# It looks the same after moving the whole house, and a second object with a mirrored size comes along
box = bpy.data.meshes.new('Kasten')
box.from_pydata([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)], [], [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
box = bpy.data.objects.new('Kasten', box)
box.data.materials.append(material)
box.data.uv_layers.new(name='UVMap')
box.location, box.scale = (5.0, 2.0, 1.0), (1.0, -1.0, 1.0)
house.objects.link(box)
for obj in (frame, raw, box):
    obj.location.y += 50.0
bpy.context.view_layer.update()
expect(houses.check(house) == [], 'mirrored objects are fine')
expect(bpy.ops.bcs.hand_over_house(project=project) == {'FINISHED'}, 'the house is handed over')
folder = os.path.join(project, 'BuildingKits', 'Houses', 'HH_TEST_1')
text = json.load(open(os.path.join(folder, 'house.json'), encoding='utf-8'))
expect((text['latitude'], text['yaw'], text['modules']) == (53.541234567, -90.0, ['SM_HH_TEST_1']), 'its place comes back unchanged')
data = open(os.path.join(folder, 'modules.bin'), 'rb').read()
length = struct.unpack('<I', data[8:12])[0]
mesh = json.loads(data[12:12 + length])['meshes'][0]
expect([(part['slot'], part['triangles']) for part in mesh['sections']] == [('BCS_Surface', 4), ('BCS_Surface', 10), ('M_Tuerkiser_Putz', 12)] and [part.get('part') for part in mesh['sections']] == ['Rohbau Dach', 'Rohbau Wand', None], 'one mesh with all materials')
# What was chosen in the app for the plaster before its material had a name of its own stays on the wall
text['paint'] = [{'module': '', 'slot': 'BCS_Surface:0', 'material': 'Fliese'}]
with open(os.path.join(folder, 'house.json'), 'w', encoding='utf-8') as file:
    json.dump(text, file)
bpy.ops.bcs.hand_over_house(project=project)
expect(json.load(open(os.path.join(folder, 'house.json'), encoding='utf-8'))['paint'] == [{'module': '', 'slot': 'BCS_Surface:0:Rohbau Wand', 'material': 'Fliese'}], 'choices of the app stay')
# Turned back by yaw as the game does it, the corners lie where the game has written them
found = set()
for index in range(mesh['vertices']):
    x, y, z = struct.unpack_from('<3f', data, 12 + length + index * 48)
    found.add((round(y / 100.0, 3) + 0.0, round(-x / 100.0, 3) + 0.0, round(z / 100.0, 3)))
expect(set(corners) <= found, 'every corner is back in its place')
frame_count = len(house.all_objects)
bpy.ops.bcs.load_house(building='HH_TEST_1', project=project)
expect(len(house.all_objects) == frame_count and abs(houses.template_object(house).location.y - 50.0) < 1e-6, 'loading again only changes the template')
raw.data.flip_normals()
expect(any('innen' in problem.text for problem in houses.check(house)), 'faces inside out are found')

# Everything the game builds from can be opened, changed and handed over again
if os.environ.get('BCS_BUILTIN'):
    library.BUILTIN = os.environ['BCS_BUILTIN']


def triangles(path):
    '''{module: {triangles, whatever their order: places, normals, surfaces}}'''
    found = {}
    for name, corners, faces, slots in library.read_file(path):
        found[name] = sorted((slot, sorted(tuple(round(value, 1) + 0.0 for value in (*corners[i][:3], corners[i][8], corners[i][11])) for i in face)) for face, slot in zip(faces, slots))
    return found


def area(faces):
    total = 0.0
    for _slot, face in faces:
        a, b, c = (Vector(corner[:3]) for corner in face)
        total += (b - a).cross(c - a).length * 0.5
    return total


choices = [key for key, _title, _text in library.kits(project)]
own_kit = os.path.basename(kit_folder)
expect(choices[0] == 'PROJECT:' + own_kit, 'the kit of the project is on the list')
expect(bpy.ops.bcs.open_kit(kit=choices[0], project=project) == {'FINISHED'} and len([c for c in bpy.data.collections if c.bcs_kit.is_kit]) == 1, 'a kit that is open is not opened twice')
bpy.ops.wm.read_factory_settings(use_empty=True)
bcs_building_kit.register() if not hasattr(bpy.types.Collection, 'bcs_kit') else None
before = triangles(os.path.join(kit_folder, 'modules.bin'))
settings = {key: value for key, value in json.load(open(os.path.join(kit_folder, 'kit.json'), encoding='utf-8')).items()}
picture = open(os.path.join(kit_folder, 'textures', own['textures']['color']), 'rb').read()
expect(bpy.ops.bcs.open_kit(kit=choices[0], project=project) == {'FINISHED'}, 'the kit is opened in an empty file')
collection = next(c for c in bpy.data.collections if c.bcs_kit.is_kit)
expect(bpy.ops.bcs.hand_over(project=project) == {'FINISHED'}, 'and handed over again')
after = triangles(os.path.join(kit_folder, 'modules.bin'))
expect(before == after, 'every triangle comes back')
again = json.load(open(os.path.join(kit_folder, 'kit.json'), encoding='utf-8'))
for key in settings:
    if key != 'materials':
        assert again[key] == settings[key], (key, again[key], settings[key])
material = again['materials'][0]
expect(material['name'] == own['name'] and abs(material['roughness'] - own['roughness']) < 1e-6 and list(material['textures']) == ['color'], 'the settings and the own material come back')
expect(open(os.path.join(kit_folder, 'textures', material['textures']['color']), 'rb').read() == picture, 'the texture comes back unchanged')
builtin = [key for key in choices if key.startswith('BUILTIN:')]
if os.environ.get('BCS_BUILTIN'):
    expect(sorted(builtin) == sorted('BUILTIN:' + name for name in os.listdir(library.BUILTIN)), 'all regions and kinds of buildings are on the list')
for key in builtin:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.bcs.open_kit(kit=key, project=project)
    collection = next(c for c in bpy.data.collections if c.bcs_kit.is_kit)
    errors = [problem for problem in problems() if problem[0] != checks.HINT]
    expect([problem for problem in errors if problem[0] == checks.ERROR] == [], '{}: no errors, {} warnings'.format(key, len(errors)))
    for problem in errors[:3]:
        print('    ', problem)
    before = triangles(os.path.join(library.folder_of(project, key), 'modules.bin'))
    assert bpy.ops.bcs.hand_over(project=project) == {'FINISHED'}
    after = triangles(os.path.join(project, 'BuildingKits', collection.name, 'modules.bin'))
    sides = [json.load(open(os.path.join(folder, 'kit.json'), encoding='utf-8')) for folder in (library.folder_of(project, key), os.path.join(project, 'BuildingKits', collection.name))]
    assert all(sides[0][what] == sides[1][what] for what in ('regions', 'kinds')), (key, [(side['regions'], side['kinds']) for side in sides])
    for name in before:
        # Blender may cut a face the other way, so not the triangles count but their corners and the area
        for slot in {face[0] for face in before[name]}:
            sides = [[face for face in side[name] if face[0] == slot] for side in (before, after)]
            corners = [{corner for _slot, face in side for corner in face} for side in sides]
            for corner in corners[0] ^ corners[1]:
                # 204.75 may become 204.7 or 204.8
                assert any(max(abs(p - q) for p, q in zip(corner, other)) < 0.11 for other in (corners[1] if corner in corners[0] else corners[0])), (key, name, corner)
            assert abs(area(sides[0]) - area(sides[1])) < 1.0 + 0.001 * area(sides[0]), (key, name, area(sides[0]), area(sides[1]))
    kind = collection.bcs_kit.type
    if kind == 'structure':
        bpy.ops.bcs.preview()
        expect(len(bpy.data.collections['BCS Vorschau'].objects) >= len(before), '{}: the preview shows all of them'.format(key))
print('  every built-in module comes back')
if 'BUILTIN:Harbour' in builtin:
    # A new thing for the quay: from a box and as a copy of a hall, both reach the game
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.bcs.open_kit(kit='BUILTIN:Harbour', project=project)
    from bcs_building_kit import scene as scenes  # noqa: E402
    collection = harbour = next(c for c in bpy.data.collections if c.bcs_kit.is_kit)
    fresh = [scenes.add_module(harbour, 'HarbourExtra', 'Kantine Süd'), scenes.add_module(harbour, 'HarbourExtra', 'Kantine Süd', 'Warehouse_A'), scenes.add_module(harbour, 'Warehouse', '', 'Warehouse_A')]
    bpy.context.view_layer.update()
    expect([obj.name for obj in fresh] == ['HarbourExtra_KantineSued', 'HarbourExtra_A', 'Warehouse_B'], 'new modules get their own names')
    expect(not [problem for problem in problems() if 'HarbourExtra' in str(problem)], 'a new module has no problems')
    bpy.ops.bcs.preview()
    assert bpy.ops.bcs.hand_over(project=project) == {'FINISHED'}
    expect({'HarbourExtra_KantineSued', 'HarbourExtra_A', 'Warehouse_B', 'Warehouse_A'} <= set(triangles(os.path.join(project, 'BuildingKits', harbour.name, 'modules.bin'))), 'and all of them are handed over')
if builtin:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.bcs.open_kit(kit=builtin[0], project=project)
    expect(next(c for c in bpy.data.collections if c.bcs_kit.is_kit).name == 'Nordeuropa_2', 'opening the built-in parts again does not write over the changed ones')

# The app opens a kit, both sides change something, and the kit goes back into its library
from bcs_building_kit import export, studio  # noqa: E402
import shutil  # noqa: E402

shelf = os.path.join(project, studio.LIBRARY, own_kit)
shutil.copytree(kit_folder, shelf)
bpy.ops.wm.read_factory_settings(use_empty=True)
studio._folder = os.path.join(project, studio.LIBRARY, '.blender')


def ask(**more):
    os.makedirs(studio._folder, exist_ok=True)
    with open(os.path.join(studio._folder, 'open.json'), 'w', encoding='utf-8') as file:
        json.dump({'project': project, 'kit': own_kit, 'select': ['Window_A'], 'house': {'wide': 5, 'deep': 3, 'floors': 4, 'kind': 'Warehouse', 'seed': 9}, **more}, file)
    return studio.look()


def in_library(**change):
    path = os.path.join(shelf, 'kit.json')
    text = json.load(open(path, encoding='utf-8'))
    if change:
        with open(path, 'w', encoding='utf-8') as file:
            json.dump({**text, **change}, file)
    return text


collection = ask()
wish = bpy.context.scene.bcs_preview
expect(os.path.isfile(os.path.join(studio._folder, 'alive.json')) and studio.look() is None, 'a task is done once')
expect((wish.wide, wish.deep, wish.floors, wish.seed, wish.kind) == (5, 3, 4, 9, 'Warehouse') and len(bpy.data.collections['BCS Vorschau'].objects) > 60, 'the house stands there as in the app')
expect(bpy.context.view_layer.objects.active.bcs_module.slot == 'Window' and len(bpy.context.selected_objects) == 1, 'the chosen module is selected')
paint = [{'module': '', 'slot': 'BCS_Surface:1', 'material': 'Fliese'}]
in_library(share=0.25, towns=['Bremen'], paint=paint)
collection.bcs_kit.floors_max = 7
collection.bcs_kit.towns = 'Kiel'
bpy.context.view_layer.objects.active.data.vertices[0].co.z += 0.001
before = open(os.path.join(shelf, 'modules.bin'), 'rb').read()
expect(bpy.ops.bcs.to_studio(project=project) == {'FINISHED'}, 'the kit goes back to the app')
text = in_library()
expect((text['share'], text['floors'][1], text['towns']) == (0.25, 7, ['Kiel']), 'changes from both sides stay, the last word has Blender')
expect(text['paint'] == paint, 'materials of the app stay on their parts')
expect(abs(collection.bcs_kit.share - 0.25) < 1e-6 and open(os.path.join(shelf, 'modules.bin'), 'rb').read() != before, 'Blender knows the changes of the app, the app gets the new modules')
expect(sorted(os.listdir(shelf)) == ['kit.json', 'modules.bin', 'textures'] and not os.path.exists(os.path.join(studio._folder, 'draft')), 'nothing half finished is left over')
in_library(floors=[2, 9])
collection.bcs_kit.flat = True
expect(ask(select=[]) == collection and collection.bcs_kit.floors_max == 9 and collection.bcs_kit.flat and len(studio.library.scene.collections(bpy.context.scene)) == 1, 'opened once more it takes over what is new in the app and keeps its own')
collection.bcs_kit.flat = False
bpy.ops.bcs.hand_over(project=project)
expect(open(os.path.join(shelf, 'modules.bin'), 'rb').read() == open(os.path.join(kit_folder, 'modules.bin'), 'rb').read(), 'handed over directly, the app has the same state')
expect(export.painted(os.path.join(kit_folder, 'kit.json')) == paint, 'and Unreal gets them as well')
# The app deletes one module and adds a copy of another: Blender follows, and nothing deleted comes back
known = sorted(in_library()['modules'])
spare = os.path.join(project, 'spare')
shutil.copytree(shelf, spare)
solid = {module.name: module for module in export.solid_modules(collection)}
solid['Window_A'].name = 'TopWindow_A'
with open(os.path.join(shelf, 'modules.bin'), 'wb') as file:
    file.write(export.pack([module for name, module in solid.items() if name != 'Corner_A'])[0])
in_library(modules=[module.name for name, module in solid.items() if name != 'Corner_A'], verge=1.5, step=80, step_houses=3)
there = sorted(in_library()['modules'])
ask(select=[])
expect(sorted(studio.scene.objects_by_name(collection)) == there and 'Corner_A' not in there and 'TopWindow_A' in there, 'modules deleted and added in the app')
expect(abs(collection.bcs_kit.step - 0.8) < 1e-6 and (round(collection.bcs_kit.verge, 3), collection.bcs_kit.step_houses) == (1.5, 3), 'overhang and steps come from the app')
bpy.data.objects.remove(studio.scene.objects_by_name(collection)['TopWindow_A'], do_unlink=True)
expect(bpy.ops.bcs.to_studio(project=project) == {'FINISHED'} and sorted(in_library()['modules']) == [name for name in there if name != 'TopWindow_A'], 'what was deleted here stays deleted')
shutil.rmtree(shelf)
shutil.move(spare, shelf)
ask(select=[])
expect(sorted(studio.scene.objects_by_name(collection)) == known, 'and everything is back')
wish.mode, wish.region, wish.kind, wish.houses = 'STREET', 'North', 'Warehouse', 12
collection.bcs_kit.share = 1.0
expect(studio.preview.build(bpy.context)[0] == 12, 'a street with steps')
in_library(paint=[])
bpy.ops.bcs.hand_over(project=project)
expect('paint' not in json.load(open(os.path.join(kit_folder, 'kit.json'), encoding='utf-8')), 'what was taken away in the app is gone in Unreal')

# The app knows a real house: Blender gets its shape, and what is handed over stands in the place of the house
if os.environ.get('BCS_TEMPLATE'):
    with open(os.environ['BCS_TEMPLATE'], 'r', encoding='utf-8') as file:
        template = json.load(file)
    os.makedirs(os.path.join(project, 'BuildingKits', 'Templates'), exist_ok=True)
    shutil.copy(os.environ['BCS_TEMPLATE'], os.path.join(project, 'BuildingKits', 'Templates', template['building'] + '.json'))
    with open(os.path.join(studio._folder, 'open.json'), 'w', encoding='utf-8') as file:
        json.dump({'project': project, 'building': template['building']}, file)
    house = studio.look()
    expect(house.name == template['name'] and bpy.context.view_layer.objects.active.name.startswith('Rohbau'), 'a real house opens with something to begin with')
    count = len(house.all_objects)
    expect(studio.open_task(bpy.context, {'project': project, 'building': template['building']}) == house and len(house.all_objects) == count, 'opened once more it stays as it is')
    expect([problem for problem in houses.check(house) if problem.level == checks.ERROR] == [], 'the real shape has no errors')
    expect(bpy.ops.bcs.hand_over_house(project=project) == {'FINISHED'}, 'it is handed over to the game')
    text = json.load(open(os.path.join(project, 'BuildingKits', 'Houses', template['building'], 'house.json'), encoding='utf-8'))
    expect((text['building'], text['yaw'], text['latitude']) == (template['building'], template['yaw'], template['latitude']), 'with the place of the real house')
bpy.ops.wm.read_factory_settings(use_empty=True)
collection = ask(add={'slot': 'Window', 'name': 'Erker', 'like': 'Window_A'})
expect([obj.name for obj in bpy.context.selected_objects] == ['Window_Erker'] and collection in bpy.context.selected_objects[0].users_collection, 'the app adds a new module, it is selected')
print('BCS_OK')
