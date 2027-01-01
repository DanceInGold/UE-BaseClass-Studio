"""Takes over the building kits that the Blender add-on "BCS Gebäude-Bausatz" hands over.

Blender writes <project>/BuildingKits/<kit>/ (blender/bcs_building_kit/export.py), here /Game/BuildingKits/<kit>/ comes from it:
the modules as static meshes, own materials as instances of M_LW_Module, and the data asset with the rules of the kit.

An own model for one real house comes the same way from <project>/BuildingKits/Houses/<house>/ (blender/bcs_building_kit/houses.py),
here it becomes the asset /Game/BuildingKits/Houses/<house> with its mesh, textures and materials below Houses/Models/<house>/.

Materials from the app "Gebäude-Studio" lie beside them in <project>/BuildingKits/Materials/<material>/, see paint.py.
"""
import hashlib
import json
import os
import re
import struct
import tempfile

import unreal

from . import build, paint
from .assets import create as _create, import_texture, load as _load

FORMAT = 1
TARGET = '/Game/BuildingKits'
# A new number builds all kits again, houses have their own
VERSION, HOUSE_VERSION = '2', '1'
STAMP = 'BcsHandover'
STEP = 2.0
HOUSES = 'Houses'
SURFACE_SLOT = 'BCS_Surface'
STYLES = {'North': 'NORTH', 'British': 'BRITISH', 'Med': 'MED', 'Nordic': 'NORDIC', 'Asia': 'ASIA', 'Orient': 'ORIENT', 'Tropic': 'TROPIC', 'America': 'AMERICA', 'Modern': 'MODERN'}
KINDS = {'Home': 'HOME', 'Shop': 'SHOP', 'Warehouse': 'WAREHOUSE', 'Flats': 'FLATS', 'Factory': 'FACTORY', 'Hall': 'HALL'}
# (key in kit.json, letter behind the name of the asset, sRGB, compression)
MAPS = {
    'color': ('Color', 'C', True, 'TC_DEFAULT'),
    'emission': ('Emission', 'C', True, 'TC_DEFAULT'),
    'roughness': ('Roughness', 'M', False, 'TC_DEFAULT'),
    'metallic': ('Metallic', 'M', False, 'TC_DEFAULT'),
    'normal': ('Normal', 'N', False, 'TC_NORMALMAP'),
}


def source():
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'BuildingKits')


def _marker(folder):
    """The last file that Blender or the app writes."""
    return os.path.join(folder, {HOUSES: 'house.json', paint.FOLDER: 'material.json'}.get(os.path.basename(os.path.dirname(folder)), 'kit.json'))


def handed_over(folder):
    """{name of the kit, Houses/<house> or Materials/<material>: time of its last file}. Without that file it is still being written."""
    found = {}
    # Materials first, the others wear them
    for before in (paint.FOLDER + '/', '', HOUSES + '/'):
        try:
            names = sorted(os.listdir(os.path.join(folder, before)))
        except OSError:
            continue
        for name in names:
            if re.match(r'^[A-Za-z0-9_]+$', name):
                try:
                    found[before + name] = os.path.getmtime(_marker(os.path.join(folder, before + name)))
                except OSError:
                    pass
    return found


def fingerprint(folder):
    result = hashlib.sha256((HOUSE_VERSION if os.path.basename(os.path.dirname(folder)) == HOUSES else VERSION).encode('ascii'))
    files = [_marker(folder), os.path.join(folder, 'modules.bin')]
    textures = os.path.join(folder, 'textures')
    if os.path.isdir(textures):
        files += [os.path.join(textures, name) for name in sorted(os.listdir(textures))]
    for path in files:
        with open(path, 'rb') as file:
            result.update(os.path.basename(path).encode('utf-8') + file.read())
    return result.hexdigest()[:16]


def _texture(files, file, key, folder, problems):
    """One asset for each use: the same picture as color and as roughness needs different settings."""
    _parameter, letter, srgb, compression = MAPS[key]
    name = 'T_{}_{}'.format(os.path.splitext(os.path.basename(file))[0], letter)
    # Blender counts normal maps upwards, Unreal downwards
    texture = import_texture(os.path.join(files, 'textures', os.path.basename(file)), name, folder, srgb, compression, key == 'normal')
    if not texture:
        problems.append('Textur {}'.format(file))
    return texture


def _material(files, entry, folder, problems):
    library = unreal.MaterialEditingLibrary
    name = 'MI_' + entry['name'][2:]
    made = _create(name, folder + '/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = _load(build.FOLDERS['materials'] + '/M_LW_Module')
    if not made or not parent:
        problems.append('Material {}'.format(entry['name']))
        return None
    library.set_material_instance_parent(made, parent)
    library.clear_all_material_instance_parameters(made)
    for parameter, key in (('Color', 'color'), ('Emission', 'emission')):
        library.set_material_instance_vector_parameter_value(made, parameter, unreal.LinearColor(*[float(value) for value in entry[key]], 1.0))
    for parameter, key in (('Roughness', 'roughness'), ('Metallic', 'metallic')):
        library.set_material_instance_scalar_parameter_value(made, parameter, float(entry[key]))
    for key, file in sorted(entry['textures'].items()):
        texture = _texture(files, file, key, folder + '/Textures', problems) if key in MAPS else None
        if texture:
            parameter = MAPS[key][0]
            library.set_material_instance_texture_parameter_value(made, parameter + 'Map', texture)
            if key != 'normal':
                library.set_material_instance_scalar_parameter_value(made, 'Use' + parameter + 'Map', 1.0)
    library.update_material_instance(made)
    return made


def surface_of(path, slots, facing):
    """Number of the surface that covers the most area of these modules, -1 if that is an own material.

    facing: index of the axis whose side counts, 0 for the front of a wall, 2 for a roof from above.
    """
    with open(path, 'rb') as file:
        data = file.read()
    length = struct.unpack_from('<I', data, 8)[0]
    areas = {}
    for mesh in json.loads(data[12:12 + length].decode('utf-8'))['meshes']:
        if mesh['name'].split('_')[0] not in slots:
            continue
        start = 12 + length + mesh['offset']
        first = start + mesh['vertices'] * 48
        for section in mesh['sections']:
            for triangle in range(section['triangles']):
                a, b, c = (struct.unpack_from('<12f', data, start + index * 48) for index in struct.unpack_from('<3I', data, first + triangle * 12))
                if a[3 + facing] < 0.2:
                    continue
                u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
                size = ((u[1] * v[2] - u[2] * v[1]) ** 2 + (u[2] * v[0] - u[0] * v[2]) ** 2 + (u[0] * v[1] - u[1] * v[0]) ** 2) ** 0.5
                kind = int(round(a[8])) if section['slot'] == SURFACE_SLOT else -1
                areas[kind] = areas.get(kind, 0.0) + size
            first += section['triangles'] * 12
    return max(sorted(areas), key=areas.get) if areas else -1


def _kit(name, text, folder, meshes, files):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BcsBuildingKit)
    kit = _create(name, folder, unreal.BcsBuildingKit, factory)
    values = {
        'modules': meshes,
        'regions': [getattr(unreal.BcsTownStyle, STYLES[value]) for value in text['regions'] if value in STYLES],
        'kinds': [getattr(unreal.BcsBuildingKind, KINDS[value]) for value in text['kinds'] if value in KINDS],
        'towns': [str(value) for value in text['towns']],
        'share': float(text['share']), 'module_width': float(text['width']), 'floor_height': float(text['height']), 'flat_roof': bool(text['flat']),
        # Kits from before have none of these
        'verge': float(text.get('verge', 1.0)), 'row_step': float(text.get('step', 0.0)), 'row_step_houses': int(text.get('step_houses', 5)),
    }
    path = os.path.join(files, 'modules.bin')
    values['wall_surface'] = surface_of(path, ('Wall',), 0)
    values['roof_surface'] = surface_of(path, ('Roof2', 'Roof3', 'Roof4', 'Flat'), 2)
    values.update({key: unreal.IntPoint(int(text[key][0]), int(text[key][1])) for key in ('wide', 'deep', 'floors')})
    for key, value in values.items():
        kit.set_editor_property(key, value)
    return kit


def _clean(folder, old, names):
    """Takes away modules that this kit no longer has. Only what the kit itself has listed, and only if nothing else uses it."""
    library = unreal.EditorAssetLibrary
    for name in sorted(old - set(names)):
        path = '{}/Modules/{}'.format(folder, name)
        if not library.does_asset_exist(path):
            continue
        if library.find_package_referencers_for_asset(path, False):
            unreal.log_warning('BCS building kits: {} is no longer in the kit, but something else uses it'.format(path))
        elif library.delete_asset(path):
            unreal.log('BCS building kits: {} is no longer in the kit'.format(path))


def _house(name, text, meshes):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BcsOwnBuilding)
    asset = _create(name, '{}/{}'.format(TARGET, HOUSES), unreal.BcsOwnBuilding, factory)
    house = unreal.BcsOwnHouse()
    for key, value in (('mesh', next(iter(meshes.values()), None)), ('center', False), ('yaw', float(text['yaw'])), ('others', [unreal.Name(str(other)) for other in text['others']])):
        house.set_editor_property(key, value)
    for key, value in (('building', unreal.Name(text['building'])), ('house', house), ('latitude', float(text['latitude'])), ('longitude', float(text['longitude']))):
        asset.set_editor_property(key, value)
    return asset


def _meshes(files, text, folder, problems, task):
    """The meshes of a kit or a house with their materials: {name: mesh}."""
    materials = {SURFACE_SLOT: _load(build.FOLDERS['materials'] + '/M_LW_Building')}
    if not materials[SURFACE_SLOT]:
        problems.append('Material M_LW_Building')
    for entry in text['materials']:
        task.enter_progress_frame(1, 'Material {}'.format(entry['name']))
        materials[entry['name']] = _material(files, entry, folder, problems)
    task.enter_progress_frame(3, '{} Module'.format(len(text['modules'])))
    path, uses = os.path.join(files, 'modules.bin'), text.get('paint') or []
    with tempfile.TemporaryDirectory() as scratch:
        if uses:
            materials.update(paint.materials(source(), uses, problems))
        with open(path, 'rb') as file:
            data = file.read()
        # Without any choice too: the named parts of a module become one section again
        if uses or paint.has_parts(data):
            path = os.path.join(scratch, 'modules.bin')
            with open(path, 'wb') as file:
                file.write(paint.apply(data, uses))
        built = unreal.BcsLivingWorldEditorLibrary.build_kit_modules(path, folder + '/Modules', {key: value for key, value in materials.items() if value})
    meshes = {str(path).rsplit('.', 1)[-1]: _load(str(path).rsplit('.', 1)[0]) for path in built}
    problems += ['Modul {}'.format(module) for module in text['modules'] if not meshes.get(module)]
    return {key: value for key, value in meshes.items() if value}


def take_over(name, force=False):
    """Builds one kit, one house with Houses/<house> or one material with Materials/<material>. Returns a list of problems, None if nothing was new."""
    if name.startswith(paint.FOLDER + '/'):
        return paint.take_over(source(), name.rsplit('/', 1)[-1], force)
    files, single = os.path.join(source(), name), name.startswith(HOUSES + '/')
    short = name.rsplit('/', 1)[-1]
    # The asset with the settings, and where its meshes go
    asset = '{}/{}'.format(TARGET, name) if single else '{0}/{1}/{1}'.format(TARGET, name)
    folder = '{}/{}/Models/{}'.format(TARGET, HOUSES, short) if single else '{}/{}'.format(TARGET, name)
    stamp = fingerprint(files)
    library = unreal.EditorAssetLibrary
    known = _load(asset)
    if known and not force and str(library.get_metadata_tag(known, STAMP)) == stamp:
        return None
    with open(_marker(files), 'r', encoding='utf-8') as file:
        text = json.load(file)
    if text.get('format') != FORMAT:
        return ['Kommt aus einer anderen Version des Blender-Plugins (Format {}). Bitte Blender-Plugin und BcsLivingWorld auf denselben Stand bringen.'.format(text.get('format'))]
    old = {str(key) for key in known.get_editor_property('modules').keys()} if known and not single else set()
    problems = []
    with unreal.ScopedSlowTask(len(text['materials']) + 4, '{} {} aus Blender'.format('Haus' if single else 'Bausatz', short)) as task:
        task.make_dialog(False)
        meshes = _meshes(files, text, folder, problems, task)
        made = _house(short, text, meshes) if single else _kit(short, text, folder, meshes, files)
        task.enter_progress_frame(1, 'Speichern')
        if not problems:
            library.set_metadata_tag(made, STAMP, stamp)
        library.save_directory(folder, only_if_is_dirty=True, recursive=True)
        if single:
            library.save_asset(asset, only_if_is_dirty=False)
        if not problems and not single:
            _clean(folder, old, text['modules'])
    if not single:
        problems += [str(problem) for problem in made.find_problems()]
    if not problems:
        structure = text.get('type') == 'structure'
        quay = any(module.split('_')[0] == 'QuayWall' for module in text['modules'])
        unreal.log('BCS building kits: {} is ready. {}'.format(name, 'It stands in the game instead of the real house' if single else '{} structures. They stand in the game instead of the built-in ones, bcs.Towns.Parts shows them'.format(len(meshes)) if structure else '{} modules. It stands in build zones with the use quay, bcs.LivingWorld.Zones shows them'.format(len(meshes)) if quay else '{} modules. While playing: bcs.Towns.House {}'.format(len(meshes), name)))
    return problems


def run(names=None, force=False):
    """Takes over all kits and houses, or those with the names. Shows a window only if something went wrong."""
    trouble = []
    for name in names if names is not None else handed_over(source()):
        try:
            problems = take_over(name, force) or []
        except Exception as error:
            problems = [str(error)]
        for problem in problems:
            unreal.log_error('BCS building kits: {}: {}'.format(name, problem))
            trouble.append('{}: {}'.format(name, problem))
    if trouble:
        unreal.EditorDialog.show_message('Gebäude aus Blender', 'Nicht alles aus Blender ist angekommen:\n\n' + '\n'.join(trouble)[:3000], unreal.AppMsgType.OK)
    return trouble


def playing():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()


class Watch(object):
    """Looks every few seconds whether Blender has handed something over. While playing it waits."""

    def __init__(self):
        self.wait, self.seen = 0.0, {}

    def tick(self, delta):
        self.wait -= delta
        if self.wait > 0.0:
            return
        self.wait = STEP
        found = handed_over(source())
        new = [name for name in found if self.seen.get(name) != found[name]]
        if not new or playing():
            return
        # Before the work, so that a kit with a problem does not come again and again
        self.seen.update({name: found[name] for name in new})
        run(new)
