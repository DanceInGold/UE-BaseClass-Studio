"""From the scene of Blender to a kit: settings of a collection and the modules in it. Everything beyond this file counts like the game."""
import re

import bpy

from . import example, layout

PREVIEW = 'BCS Vorschau'
NOTES = 'BCS Hinweise'
VARIANT = re.compile(r'[^A-Za-z0-9]+')


class Module(object):
    """An object with a slot. Points in cm, axes as in the game (X out of the front, Y to the right). triangles: (corners, material, face)."""

    def __init__(self, obj, slot, variant):
        self.obj, self.slot, self.variant = obj, slot, variant
        self.name = '{}_{}'.format(slot, variant)
        self.points, self.normals, self.uvs, self.parts, self.triangles, self.materials = [], [], [], [], [], []
        self.loose = 0


def collections(scene):
    """All kits of this file."""
    return [found for found in scene.collection.children_recursive if found.bcs_kit.is_kit]


def active_collection(context):
    """The kit that the panel shows: the one of the active object or collection, else the only one."""
    kits = collections(context.scene)
    obj = context.object
    if obj:
        for kit in kits:
            if obj.name in kit.all_objects:
                return kit
    for kit in kits:
        if context.collection == kit or context.collection in kit.children_recursive:
            return kit
    chosen = context.scene.bcs_preview.kit
    return chosen if chosen in kits else kits[0] if kits else None


def slot_of(name):
    return name.split('_')[0]


def _plain(name):
    for umlaut, plain in (('ä', 'ae'), ('ö', 'oe'), ('ü', 'ue'), ('Ä', 'Ae'), ('Ö', 'Oe'), ('Ü', 'Ue'), ('ß', 'ss')):
        name = name.replace(umlaut, plain)
    return name


def clean_name(name):
    """Letters, digits and _, because Unreal and the game name files after it."""
    # Next to the kits lie the folders of houses.py and the materials of the app
    name = name + '_Bausatz' if name.lower() in ('houses', 'templates', 'materials') else name
    return re.sub(r'[^A-Za-z0-9_]+', '_', _plain(name)).strip('_')[:40] or 'Bausatz'


def module_objects(collection):
    return [obj for obj in collection.all_objects if obj.bcs_module.slot != 'NONE']


def free_variant(collection, slot, besides=None):
    taken = {obj.bcs_module.variant for obj in module_objects(collection) if obj.bcs_module.slot == slot and obj != besides}
    for number in range(26 * 27):
        name = (chr(64 + number // 26) if number >= 26 else '') + chr(65 + number % 26)
        if name not in taken:
            return name
    return 'X{}'.format(len(taken))


def add_module(collection, slot, name='', like=''):
    """A new module beside the others, as a copy of one of them or as a plain box of the right size. Returns the object."""
    entry = layout.SLOT[slot]
    source = objects_by_name(collection).get(like)
    if source:
        obj = source.copy()
        obj.data = source.data.copy()
    else:
        low, high = entry['low'], entry['high']
        # Half the room: there is space left to make it bigger
        part = 0.5 if entry.get('extra') else 1.0
        low, high = [low[0] * part, low[1] * part, 0.0 if low[2] > -300 else low[2]], [high[0] * part, high[1] * part, high[2] * part]
        obj = example.box_object(slot, low, high)
    known = [other for other in module_objects(collection) if other.type == 'MESH']
    along = max([other.matrix_world.translation.y + max(abs(corner[1]) for corner in other.bound_box) for other in known] + [0.0])
    variant = VARIANT.sub('', _plain(name))[:24]
    obj.bcs_module.slot = slot
    taken = {other.name for other in known}
    obj.bcs_module.variant = variant if variant and '{}_{}'.format(slot, variant) not in taken else free_variant(collection, slot, obj)
    obj.name = '{}_{}'.format(slot, obj.bcs_module.variant)
    collection.objects.link(obj)
    obj.location = (known[0].matrix_world.translation.x if known else 0.0, along + max(abs(corner[1]) for corner in obj.bound_box) + 0.8, 0.0)
    return obj


def shape(obj):
    """Rotation and size of the object without its place: a module may lie anywhere in the scene."""
    matrix = obj.matrix_world.copy()
    matrix.translation = (0.0, 0.0, 0.0)
    return matrix


def read_module(obj, depsgraph, matrix=None):
    """The finished mesh, after all modifiers. matrix: where it stands, for a whole house. Without it only its rotation and size count."""
    module = Module(obj, obj.bcs_module.slot, VARIANT.sub('', obj.bcs_module.variant) or 'A')
    if obj.type != 'MESH' and matrix is None:
        return module
    matrix = matrix or shape(obj)
    turn = matrix.to_3x3()
    normal_turn = turn.inverted_safe().transposed()
    mirrored = turn.determinant() < 0.0
    seen = obj.evaluated_get(depsgraph)
    mesh = seen.to_mesh()
    try:
        mesh.calc_loop_triangles()
        module.materials = [slot.material for slot in seen.material_slots]
        # The evaluated copy of a material does not know what is set on the original
        module.materials = [material.original if material else None for material in module.materials]
        points = [matrix @ vertex.co * 100.0 for vertex in mesh.vertices]
        points = [(p.x, -p.y, p.z) for p in points]
        normals = [(normal_turn @ corner.vector).normalized() for corner in mesh.corner_normals]
        layer = mesh.uv_layers.active
        # Only what library.py has opened has it
        part = mesh.attributes.get('bcs_part')
        part = part if part and part.domain == 'CORNER' and part.data_type == 'FLOAT2' else None
        used = set()
        for triangle in mesh.loop_triangles:
            corners = []
            for loop in triangle.loops:
                vertex = mesh.loops[loop].vertex_index
                used.add(vertex)
                module.points.append(points[vertex])
                n = normals[loop]
                module.normals.append((n.x, -n.y, n.z))
                module.uvs.append(tuple(layer.uv[loop].vector) if layer else None)
                module.parts.append(tuple(part.data[loop].vector) if part else (0.0, 1.0))
                corners.append(len(module.points) - 1)
            if mirrored:
                corners.reverse()
            module.triangles.append((tuple(corners), triangle.material_index, triangle.polygon_index))
        module.loose = len(mesh.vertices) - len(used)
    finally:
        seen.to_mesh_clear()
    return module


def read_modules(collection):
    depsgraph = bpy.context.evaluated_depsgraph_get()
    return [read_module(obj, depsgraph) for obj in sorted(module_objects(collection), key=lambda o: o.name)]


def read_kit(collection):
    """The settings with the names of the modules, for layout.py."""
    wanted = collection.bcs_kit
    names = {}
    for obj in module_objects(collection):
        slot = obj.bcs_module.slot
        names.setdefault(slot, set()).add('{}_{}'.format(slot, VARIANT.sub('', obj.bcs_module.variant) or 'A'))
    return layout.Kit(
        clean_name(collection.name), names, wanted.width * 100.0, wanted.height * 100.0, wanted.flat, wanted.share,
        [region for region in layout.REGIONS if region in wanted.regions], [kind for kind in layout.KINDS if kind in wanted.kinds],
        [town.strip() for town in wanted.towns.split(',') if town.strip()],
        (wanted.wide_min, wanted.wide_max), (wanted.deep_min, wanted.deep_max), (wanted.floors_min, wanted.floors_max), wanted.type,
        wanted.verge, wanted.step * 100.0, wanted.step_houses)


def objects_by_name(collection):
    found = {}
    for obj in module_objects(collection):
        found.setdefault('{}_{}'.format(obj.bcs_module.slot, VARIANT.sub('', obj.bcs_module.variant) or 'A'), obj)
    return found


def helper_collection(scene, name):
    """A collection that only this add-on fills."""
    found = bpy.data.collections.get(name)
    if not found:
        found = bpy.data.collections.new(name)
    if name not in scene.collection.children:
        scene.collection.children.link(found)
    return found


def empty_collection(collection):
    for obj in list(collection.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
