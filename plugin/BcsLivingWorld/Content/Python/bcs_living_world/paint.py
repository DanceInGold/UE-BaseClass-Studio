"""Materials from the app "Gebäude-Studio" on modules and houses.

The app writes <project>/BuildingKits/Materials/<material>/ with material.json and up to three pictures the way Substance Painter exports
them for Unreal: BaseColor, Normal (DirectX) and OcclusionRoughnessMetallic. Here each becomes an instance of M_LW_Painted in
/Game/BuildingKits/Materials/<material>/. All kits share it.

Which part wears which material stands in kit.json or house.json as "paint", a list of {module, slot, material}. slot is an own
material of the module, BCS_Surface:<number of the surface> or BCS_Surface:<number>:<part> for a part with a name of its own, for example
a window frame. The parts stand in the sections of modules.bin. An empty module means all modules, an empty material the look from
Blender. kit-app/src/paint.ts does the same for the preview.
"""
import array
import hashlib
import json
import os
import struct
import sys

import unreal

from . import assets, build

FORMAT = 1
# A new number builds all materials again
VERSION = '2'
FOLDER = 'Materials'
TARGET = '/Game/BuildingKits/' + FOLDER
SURFACE_SLOT = 'BCS_Surface'
PREFIX = 'Paint_'
# Pictures of all materials, each only once. No material can have this name
PICTURES = TARGET + '/_Textures'
STAMP = 'BcsHandover'
# Surfaces that carry one picture from edge to edge: glass, door and paper window. All others count in metres
FILL = (5, 12, 14)
# key in material.json: (parameter, end of the name, sRGB, compression)
MAPS = {
    'color': ('Color', 'BC', True, 'TC_DEFAULT'),
    'normal': ('Normal', 'N', False, 'TC_NORMALMAP'),
    'orm': ('Orm', 'ORM', False, 'TC_DEFAULT'),
}


# ---- which part wears what

def chosen(uses, module, slot):
    """Name of the material for a part, '' for the look from Blender. The module itself counts more than the whole building."""
    for wanted in (module, ''):
        for use in uses:
            if use['module'] == wanted and use['slot'] == slot:
                return use['material']
    return ''


def _turned(corners, a, b, c):
    """(turn u, turn v) so that a picture stands upright on this triangle and is not mirrored."""
    a, b, c = a * 12, b * 12, c * 12
    e = [corners[b + i] - corners[a + i] for i in range(3)]
    f = [corners[c + i] - corners[a + i] for i in range(3)]
    eu, ev, fu, fv = corners[b + 6] - corners[a + 6], corners[b + 7] - corners[a + 7], corners[c + 6] - corners[a + 6], corners[c + 7] - corners[a + 7]
    det = eu * fv - fu * ev
    if abs(det) < 1e-9:
        return False, False
    along = [(e[i] * fv - f[i] * ev) / det for i in range(3)]
    down = [(f[i] * eu - e[i] * fu) / det for i in range(3)]
    size = sum(value * value for value in down) ** 0.5
    turn_v = down[2] > 0.05 * size
    side = (along[1] * down[2] - along[2] * down[1]) * corners[a + 3] + (along[2] * down[0] - along[0] * down[2]) * corners[a + 4] + (along[0] * down[1] - along[1] * down[0]) * corners[a + 5]
    return (side > 0.0) == turn_v, turn_v


def _module(mesh, corners, indices, uses):
    """Sorts the triangles of one module by their new slots and marks the corners. Returns (sections, indices)."""
    # The turns come from the old corners, the new ones of a quad are already half turned
    before, groups, done, at = corners[:], {}, set(), 0
    for section in mesh['sections']:
        surface, part = section['slot'] == SURFACE_SLOT, ':' + section['part'] if section.get('part') else ''
        for _ in range(section['triangles']):
            triangle = indices[at:at + 3]
            at += 3
            kind = int(round(before[triangle[0] * 12 + 8]))
            material = chosen(uses, mesh['name'], '{}:{}{}'.format(SURFACE_SLOT, kind, part) if surface else section['slot'])
            groups.setdefault(PREFIX + material if material else section['slot'], array.array('I')).extend(triangle)
            if material:
                turn = _turned(before, *triangle) if surface else (False, False)
                for corner in triangle:
                    if corner in done:
                        continue
                    done.add(corner)
                    place = corner * 12
                    for axis in range(2):
                        if turn[axis]:
                            corners[place + 6 + axis] = 1.0 - corners[place + 6 + axis]
                    # The material divides coordinates in metres by the size of its picture
                    corners[place + 8] = 1.0 if surface and kind not in FILL else 0.0
    # The surfaces of the game stay in front
    order = sorted(groups, key=lambda slot: slot != SURFACE_SLOT)
    joined = array.array('I')
    for slot in order:
        joined.extend(groups[slot])
    return [{'slot': slot, 'triangles': len(groups[slot]) // 3} for slot in order], joined


def apply(data, uses):
    """modules.bin with the slots that the chosen materials need. Named parts with the same material become one section."""
    assert sys.byteorder == 'little' and array.array('I').itemsize == 4
    length = struct.unpack_from('<I', data, 8)[0]
    listed = json.loads(data[12:12 + length].decode('utf-8'))
    body = bytearray(data[12 + length:])
    for mesh in listed['meshes']:
        start = mesh['offset']
        middle = start + mesh['vertices'] * 48
        end = middle + mesh['triangles'] * 12
        corners, indices = array.array('f'), array.array('I')
        corners.frombytes(bytes(body[start:middle]))
        indices.frombytes(bytes(body[middle:end]))
        mesh['sections'], indices = _module(mesh, corners, indices, uses)
        body[start:middle] = corners.tobytes()
        body[middle:end] = indices.tobytes()
    text = json.dumps(listed, ensure_ascii=False).encode('utf-8')
    return data[:8] + struct.pack('<I', len(text)) + text + bytes(body)


def has_parts(data):
    """Does any module have parts with a name of their own?"""
    return any(section.get('part') for mesh in json.loads(data[12:12 + struct.unpack_from('<I', data, 8)[0]].decode('utf-8'))['meshes'] for section in mesh.get('sections', ()))


# ---- the materials

def linear(color, brightness):
    """'#rrggbb' as the numbers a material calculates with."""
    values = [int(color[at:at + 2], 16) / 255.0 for at in (1, 3, 5)]
    return [(value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4) * brightness for value in values]


def find(kits, name):
    """The folder of a material: what was handed over, otherwise what the app has. Blender can hand over a kit without the app."""
    for place in (kits, os.path.join(os.path.dirname(kits), 'BuildingLibrary')):
        folder = os.path.join(place, FOLDER, name)
        if os.path.isfile(os.path.join(folder, 'material.json')):
            return folder
    return None


def _stamp(files, text):
    result = hashlib.sha256((VERSION + json.dumps(text, sort_keys=True)).encode('utf-8'))
    for key in sorted(text['textures']):
        with open(os.path.join(files, 'textures', os.path.basename(text['textures'][key])), 'rb') as file:
            result.update(key.encode('ascii') + file.read())
    return result.hexdigest()[:16]


def _picture(path, name, end, srgb, compression, force):
    """The texture for a file. Materials with the same picture share it, whatever the file is called."""
    with open(path, 'rb') as file:
        mark = '_{}_{}'.format(hashlib.sha256(file.read()).hexdigest()[:10], end)
    library = unreal.EditorAssetLibrary
    listed = library.list_assets(PICTURES, recursive=False) if library.does_directory_exist(PICTURES) else []
    known = next((found for found in (str(path).rsplit('/', 1)[-1].split('.')[0] for path in listed) if found.endswith(mark)), None)
    texture = assets.load('{}/{}'.format(PICTURES, known)) if known and not force else None
    return texture or assets.import_texture(path, known or 'T_{}{}'.format(name, mark), PICTURES, srgb, compression)


def _tidy():
    """Takes away pictures that no material wears any more: those in PICTURES and those that older versions put beside the material."""
    library, editing = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    ends = [end for _parameter, end, _srgb, _compression in MAPS.values()]
    worn, pictures = set(), []
    for path in library.list_assets(TARGET, recursive=True):
        path = str(path).split('.')[0]
        folder, name = path.rsplit('/', 1)
        if name.startswith('MI_'):
            made = assets.load(path)
            for parameter, _end, _srgb, _compression in MAPS.values():
                texture = editing.get_material_instance_texture_parameter_value(made, parameter + 'Map')
                if texture:
                    worn.add(str(texture.get_path_name()).split('.')[0])
        elif folder == PICTURES or name in ['T_{}_{}'.format(folder.rsplit('/', 1)[-1], end) for end in ends]:
            pictures.append(path)
    for path in pictures:
        if path in worn:
            continue
        # Somebody may use it in a material of their own. The materials here are known already, and the list of users may be a moment old
        others = [str(user) for user in library.find_package_referencers_for_asset(path, False) if not str(user).startswith(TARGET + '/')]
        if not others and library.delete_asset(path):
            unreal.log('BCS building kits: no material wears {} any more'.format(path))


def take_over(kits, name, force=False):
    """Builds one material. Returns a list of problems, None if nothing was new."""
    files = find(kits, name)
    if not files:
        return ['Material {} fehlt. Bitte im Gebäude-Studio noch einmal übergeben'.format(name)]
    with open(os.path.join(files, 'material.json'), 'r', encoding='utf-8') as file:
        text = json.load(file)
    if text.get('format') != FORMAT:
        return ['Kommt aus einer anderen Version des Gebäude-Studios (Format {}). Bitte App und BcsLivingWorld auf denselben Stand bringen.'.format(text.get('format'))]
    folder = '{}/{}'.format(TARGET, name)
    stamp, library, editing = _stamp(files, text), unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    known = assets.load('{}/MI_{}'.format(folder, name))
    if known and not force and str(library.get_metadata_tag(known, STAMP)) == stamp:
        return None
    parent = assets.load(build.FOLDERS['materials'] + '/M_LW_Painted')
    made = assets.create('MI_' + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if not parent or not made:
        return ['Material {} lässt sich nicht anlegen'.format(name if parent else 'M_LW_Painted')]
    problems = []
    editing.set_material_instance_parent(made, parent)
    editing.clear_all_material_instance_parameters(made)
    editing.set_material_instance_vector_parameter_value(made, 'Tint', unreal.LinearColor(*linear(text['tint'], float(text['brightness'])), 1.0))
    editing.set_material_instance_scalar_parameter_value(made, 'Size', float(text['size']))
    for key, (parameter, end, srgb, compression) in sorted(MAPS.items()):
        file = text['textures'].get(key)
        if not file:
            continue
        texture = _picture(os.path.join(files, 'textures', os.path.basename(file)), name, end, srgb, compression, force)
        if not texture:
            problems.append('Textur {} von {}'.format(file, name))
            continue
        # A project may turn large pictures into virtual textures, the material can not read those
        texture.set_editor_property('virtual_texture_streaming', False)
        editing.set_material_instance_texture_parameter_value(made, parameter + 'Map', texture)
        if key != 'normal':
            editing.set_material_instance_scalar_parameter_value(made, 'Use' + parameter + 'Map', 1.0)
    editing.update_material_instance(made)
    if not problems:
        library.set_metadata_tag(made, STAMP, stamp)
        unreal.log('BCS building kits: material {} is ready'.format(name))
    for place in (PICTURES, folder):
        library.save_directory(place, only_if_is_dirty=True, recursive=True)
    if not problems:
        _tidy()
    return problems


def materials(kits, uses, problems):
    """{slot: material} for everything that is chosen. Builds what is missing."""
    found = {}
    for name in sorted({use['material'] for use in uses if use['material']}):
        path = '{0}/{1}/MI_{1}'.format(TARGET, name)
        # The files may be gone, for example in a copy of the project. What Unreal has still counts
        if find(kits, name) or not assets.load(path):
            problems += take_over(kits, name) or []
        found[PREFIX + name] = assets.load(path)
    return found
