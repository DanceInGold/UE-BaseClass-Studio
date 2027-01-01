"""Runs kits.py of the plugin with a stand-in for the module unreal. Arguments: folder of the package, folder of an Unreal project."""
import json
import os
import shutil
import sys
import types

sys.dont_write_bytecode = True
assets, log, dialogs, imported, built, clock, referencers = {}, [], [], [], [], {'playing': False}, {}


class Asset(object):
    def __init__(self, path, kind):
        self.path, self.kind, self.values, self.tags, self.parameters = path, kind, {}, {}, {}

    def set_editor_property(self, name, value):
        self.values[name] = value

    def get_editor_property(self, name):
        return self.values[name]

    def get_path_name(self):
        return '{0}.{1}'.format(self.path, self.path.rsplit('/', 1)[-1])

    def find_problems(self):
        return []


class Loose(object):
    """Any class of which only the values count."""

    def __init__(self, *args, **_named):
        self.args, self.values = args, {}

    def set_editor_property(self, name, value):
        self.values[name] = value

    def __enter__(self):
        return self

    def __exit__(self, *_rest):
        return False

    def make_dialog(self, _cancel):
        pass

    def enter_progress_frame(self, _amount, _text=''):
        pass


class Library(object):
    does_asset_exist = staticmethod(lambda path: path in assets)
    load_asset = staticmethod(lambda path: assets[path])
    get_metadata_tag = staticmethod(lambda asset, name: asset.tags.get(name, ''))
    set_metadata_tag = staticmethod(lambda asset, name, value: asset.tags.update({name: value}))
    save_asset = staticmethod(lambda path, **_named: path in assets)
    save_directory = staticmethod(lambda *_args, **_named: True)
    does_directory_exist = staticmethod(lambda folder: any(path.startswith(folder + '/') for path in assets))
    list_assets = staticmethod(lambda folder, recursive=True: ['{0}.{1}'.format(path, path.rsplit('/', 1)[-1]) for path in assets if path.startswith(folder + '/') and (recursive or '/' not in path[len(folder) + 1:])])
    find_package_referencers_for_asset = staticmethod(lambda path, _hard: referencers.get(path, []))
    delete_asset = staticmethod(lambda path: assets.pop(path))


class Tools(object):
    def create_asset(self, name, folder, kind, _factory):
        return assets.setdefault(folder + '/' + name, Asset(folder + '/' + name, kind))

    def import_asset_tasks(self, tasks):
        for task in tasks:
            assert os.path.isfile(task.values['filename']), task.values
            path = task.values['destination_path'] + '/' + task.values['destination_name']
            imported.append(path)
            assets[path] = Asset(path, 'Texture2D')


class Materials(object):
    set_material_instance_parent = staticmethod(lambda made, parent: made.parameters.update(parent=parent.path))
    clear_all_material_instance_parameters = staticmethod(lambda made: [made.parameters.pop(name) for name in list(made.parameters) if name != 'parent'])
    set_material_instance_vector_parameter_value = staticmethod(lambda made, name, value: made.parameters.update({name: value.args}))
    set_material_instance_scalar_parameter_value = staticmethod(lambda made, name, value: made.parameters.update({name: value}))
    set_material_instance_texture_parameter_value = staticmethod(lambda made, name, value: made.parameters.update({name: value.path}))
    get_material_instance_texture_parameter_value = staticmethod(lambda made, name: assets.get(made.parameters.get(name)))
    update_material_instance = staticmethod(lambda made: None)


class Editor(object):
    @staticmethod
    def build_kit_modules(file, folder, materials):
        assert set(materials) >= {'BCS_Surface'}, materials
        built.append({name: material.path for name, material in materials.items()})
        with open(file, 'rb') as opened:
            data = opened.read()
        names = [mesh['name'] for mesh in json.loads(data[12:12 + int.from_bytes(data[8:12], 'little')])['meshes']]
        for name in names:
            assets.setdefault('{}/{}'.format(folder, name), Asset('{}/{}'.format(folder, name), 'StaticMesh'))
        return ['{0}/{1}.{1}'.format(folder, name) for name in names]


class Names(object):
    def __getattr__(self, name):
        return name


unreal = types.ModuleType('unreal')
unreal.__getattr__ = lambda name: Loose
unreal.log = unreal.log_warning = unreal.log_error = log.append
unreal.Paths = types.SimpleNamespace(project_dir=lambda: sys.argv[2], convert_relative_path_to_full=lambda path: path)
unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.BcsLivingWorldEditorLibrary = Library, Materials, Editor
unreal.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=Tools)
unreal.EditorDialog = types.SimpleNamespace(show_message=lambda _title, text, _type: dialogs.append(text))
unreal.AppMsgType = unreal.TextureCompressionSettings = unreal.BcsTownStyle = unreal.BcsBuildingKind = Names()
unreal.get_editor_subsystem = lambda _kind: types.SimpleNamespace(is_in_play_in_editor=lambda: clock['playing'])
unreal.PropertyAccessChangeNotifyMode = types.SimpleNamespace(NEVER=0)
sys.modules['unreal'] = unreal
sys.path.insert(0, os.path.dirname(sys.argv[1]))
from bcs_living_world import kits  # noqa: E402

if len(sys.argv) > 3:
    print(kits.surface_of(sys.argv[2], ('Wall',), 0), kits.surface_of(sys.argv[2], ('Roof2', 'Roof3', 'Roof4', 'Flat'), 2))
    sys.exit()

for name in ('M_LW_Building', 'M_LW_Module', 'M_LW_Painted'):
    assets[kits.build.FOLDERS['materials'] + '/' + name] = Asset(kits.build.FOLDERS['materials'] + '/' + name, 'Material')

files = os.path.join(sys.argv[2], 'BuildingKits', 'Probe')
watch = kits.Watch()
clock['playing'] = True
watch.tick(10.0)
assert '/Game/BuildingKits/Probe/Probe' not in assets, 'nothing may change while playing'
clock['playing'] = False
watch.tick(10.0)
kit = assets['/Game/BuildingKits/Probe/Probe']
assert not dialogs, dialogs
assert sorted(kit.values['modules']) == ['Door_A', 'Wall_A', 'Window_A'], kit.values
assert kit.values['regions'] == ['NORTH'] and kit.values['kinds'] == ['WAREHOUSE'] and kit.values['wide'].args == (2, 5), kit.values
made = assets['/Game/BuildingKits/Probe/Materials/MI_Putz']
assert made.parameters['ColorMap'].endswith('/T_Putz_C') and made.parameters['UseColorMap'] == 1.0 and made.parameters['Roughness'] == 0.25, made.parameters
assert made.parameters['NormalMap'].endswith('/T_Putz_N') and 'UseNormalMap' not in made.parameters, made.parameters
assert assets['/Game/BuildingKits/Probe/Textures/T_Putz_N'].values['flip_green_channel'] is True

# The same kit once more: nothing to do
imported.clear()
assert kits.take_over('Probe') is None and not imported

# A module goes, the kit is handed over again
with open(os.path.join(files, 'kit.json'), encoding='utf-8') as opened:
    text = json.load(opened)
text['modules'].remove('Door_A')
entries = json.dumps({'meshes': [{'name': name, 'vertices': 0, 'offset': 0, 'sections': []} for name in text['modules']]}).encode('utf-8')
with open(os.path.join(files, 'modules.bin'), 'wb') as opened:
    opened.write(b'BCSLW001' + len(entries).to_bytes(4, 'little') + entries)
with open(os.path.join(files, 'kit.json'), 'w', encoding='utf-8') as opened:
    json.dump(text, opened)
os.utime(os.path.join(files, 'kit.json'), (1, 1))
watch.tick(10.0)
assert '/Game/BuildingKits/Probe/Modules/Door_A' not in assets and '/Game/BuildingKits/Probe/Modules/Wall_A' in assets

# A kit from another version of the add-on tells what to do and does not come again and again
text['format'] = 99
with open(os.path.join(files, 'kit.json'), 'w', encoding='utf-8') as opened:
    json.dump(text, opened)
watch.tick(10.0)
watch.tick(10.0)
assert len(dialogs) == 1 and 'Version' in dialogs[0], dialogs

# An own model for a real house
house = os.path.join(sys.argv[2], 'BuildingKits', 'Houses', 'HH_J0000PTK_160')
os.makedirs(house)
os.makedirs(os.path.join(sys.argv[2], 'BuildingKits', 'Templates'))
entries = json.dumps({'meshes': [{'name': 'SM_HH_J0000PTK_160'}]}).encode('utf-8')
with open(os.path.join(house, 'modules.bin'), 'wb') as opened:
    opened.write(b'BCSLW001' + len(entries).to_bytes(4, 'little') + entries)
with open(os.path.join(house, 'house.json'), 'w', encoding='utf-8') as opened:
    json.dump({'format': 1, 'building': 'HH_J0000PTK_160', 'name': 'Elbphilharmonie', 'latitude': 53.5413, 'longitude': 9.9841, 'yaw': 73.5, 'others': ['HH_X'], 'modules': ['SM_HH_J0000PTK_160'], 'materials': []}, opened)
watch.tick(10.0)
assert len(dialogs) == 1, dialogs
own = assets['/Game/BuildingKits/Houses/HH_J0000PTK_160'].values
assert own['house'].values['mesh'].path == '/Game/BuildingKits/Houses/Models/HH_J0000PTK_160/Modules/SM_HH_J0000PTK_160', own['house'].values
assert own['house'].values['yaw'] == 73.5 and own['house'].values['center'] is False and len(own['house'].values['others']) == 1 and own['latitude'] == 53.5413, own
assert kits.take_over('Houses/HH_J0000PTK_160') is None

# A material of the app, first only in its library, on a surface of the house
def material(place, tint, called='Fliese', picture=''):
    folder = os.path.join(sys.argv[2], place, 'Materials', called)
    os.makedirs(os.path.join(folder, 'textures'), exist_ok=True)
    for name in ('color', 'normal', 'orm'):
        with open(os.path.join(folder, 'textures', name + '.png'), 'wb') as opened:
            opened.write((name + picture).encode())
    with open(os.path.join(folder, 'material.json'), 'w', encoding='utf-8') as opened:
        json.dump({'format': 1, 'name': called, 'tint': tint, 'brightness': 2, 'size': 1.5, 'textures': {name: name + '.png' for name in ('color', 'normal', 'orm')}}, opened)


def wear(name, stamp):
    with open(os.path.join(house, 'house.json'), encoding='utf-8') as opened:
        text = json.load(opened)
    text['paint'] = [{'module': '', 'slot': 'M_Glas', 'material': name}]
    with open(os.path.join(house, 'house.json'), 'w', encoding='utf-8') as opened:
        json.dump(text, opened)
    os.utime(os.path.join(house, 'house.json'), (stamp, stamp))


entries = json.dumps({'meshes': [{'name': 'SM_HH_J0000PTK_160', 'vertices': 0, 'triangles': 0, 'offset': 0, 'sections': []}]}).encode('utf-8')
with open(os.path.join(house, 'modules.bin'), 'wb') as opened:
    opened.write(b'BCSLW001' + len(entries).to_bytes(4, 'little') + entries)
# What an older version has left beside the material, and what somebody uses elsewhere
for end in ('BC', 'N'):
    assets['/Game/BuildingKits/Materials/Fliese/T_Fliese_' + end] = Asset('/Game/BuildingKits/Materials/Fliese/T_Fliese_' + end, 'Texture2D')
referencers.update({'/Game/BuildingKits/Materials/Fliese/T_Fliese_N': ['/Game/Eigenes'], '/Game/BuildingKits/Materials/Fliese/T_Fliese_BC': ['/Game/BuildingKits/Materials/Fliese/MI_Fliese']})
material('BuildingLibrary', '#ffffff')
wear('Fliese', 2)
imported.clear()
watch.tick(10.0)
assert len(dialogs) == 1, dialogs
made = assets['/Game/BuildingKits/Materials/Fliese/MI_Fliese']
assert built[-1]['Paint_Fliese'] == made.path and len(imported) == 3, (built[-1], imported)
assert made.parameters['parent'].endswith('/M_LW_Painted') and made.parameters['Tint'] == (2.0, 2.0, 2.0, 1.0) and made.parameters['Size'] == 1.5, made.parameters
for key, end in (('ColorMap', '_BC'), ('OrmMap', '_ORM'), ('NormalMap', '_N')):
    assert made.parameters[key].startswith('/Game/BuildingKits/Materials/_Textures/T_Fliese_') and made.parameters[key].endswith(end), made.parameters
assert '/Game/BuildingKits/Materials/Fliese/T_Fliese_BC' not in assets and '/Game/BuildingKits/Materials/Fliese/T_Fliese_N' in assets
assert made.parameters['UseColorMap'] == made.parameters['UseOrmMap'] == 1.0 and 'UseNormalMap' not in made.parameters, made.parameters
color, normal, orm = (assets[made.parameters[key]].values for key in ('ColorMap', 'NormalMap', 'OrmMap'))
assert color['srgb'] is True and orm['srgb'] is False and normal['compression_settings'] == 'TC_NORMALMAP' and normal['flip_green_channel'] is False, (color, normal, orm)

# Another color comes alone, the house stays as it is
count = len(built)
material('BuildingKits', '#ff0000')
watch.tick(10.0)
assert made.parameters['Tint'] == (2.0, 0.0, 0.0, 1.0) and len(built) == count, made.parameters
assert kits.take_over('Materials/Fliese') is None

# A second material with the same pictures shares them in Unreal, with its own color
imported.clear()
material('BuildingKits', '#00ff00', 'Fliese_2')
watch.tick(10.0)
second = assets['/Game/BuildingKits/Materials/Fliese_2/MI_Fliese_2']
maps = ('ColorMap', 'NormalMap', 'OrmMap')
assert not imported and [second.parameters[key] for key in maps] == [made.parameters[key] for key in maps] and second.parameters['Tint'] != made.parameters['Tint'], (imported, second.parameters)
# New pictures for the first one do not touch the second, and what nobody wears any more goes
before = [second.parameters[key] for key in maps]
material('BuildingKits', '#ff0000', picture='neu')
watch.tick(10.0)
assert len(imported) == 3 and [second.parameters[key] for key in maps] == before and all(path in assets for path in before), imported
material('BuildingKits', '#00ff00', 'Fliese_2', 'neu')
watch.tick(10.0)
assert len(imported) == 3 and not any(path in assets for path in before), (imported, sorted(assets))

# What is nowhere to be found is said
wear('Weg', 3)
watch.tick(10.0)
assert len(dialogs) == 2 and 'Weg' in dialogs[1], dialogs

shutil.rmtree(files)
watch.tick(10.0)
assert '/Game/BuildingKits/Probe/Probe' in assets, 'the assets stay when the folder goes'
print('BCS_OK')
