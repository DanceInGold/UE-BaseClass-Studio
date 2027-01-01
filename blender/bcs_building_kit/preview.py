"""Puts houses together the way the game does. Copies share the mesh of the module, so every change shows at once."""
import math

import bpy
from mathutils import Matrix, Vector

from . import layout, scene


def _mesh(source):
    """The mesh of the module itself. With modifiers a finished copy, they belong to the object and not to its mesh."""
    if not source.modifiers:
        return source.data
    name = 'BCS ' + source.name
    known = bpy.data.meshes.get(name)
    if not known:
        depsgraph = bpy.context.evaluated_depsgraph_get()
        known = bpy.data.meshes.new_from_object(source.evaluated_get(depsgraph), depsgraph=depsgraph)
        known.name = name
        known['bcs_copy'] = True
    return known


def _place(target, names, objects, at, turn):
    """One house. at and turn: place of its middle in cm and angle, both in the axes of the game."""
    c, s = math.cos(turn), math.sin(turn)
    for name, x, y, z, quarter, *more in names:
        source = objects.get(name)
        if not source:
            continue
        copy = bpy.data.objects.new('BCS ' + name, _mesh(source))
        angle = turn + quarter * math.pi * 0.5
        world_x, world_y = at[0] + x * c - y * s, at[1] + x * s + y * c
        # Y runs the other way in Blender, so angles do too
        place = Matrix.Translation((world_x / 100.0, -world_y / 100.0, z / 100.0)) @ Matrix.Rotation(-angle, 4, 'Z')
        copy.matrix_world = place @ Matrix.Diagonal((1.0, more[0] if more else 1.0, 1.0, 1.0)) @ scene.shape(source)
        copy.hide_select = True
        target.objects.link(copy)


def _place_quay(target, pieces, objects, away):
    for name, x, y, z, yaw, along, depth in pieces:
        source = objects.get(name)
        if not source:
            continue
        copy = bpy.data.objects.new('BCS ' + name, _mesh(source))
        place = Matrix.Translation(((away + x) / 100.0, -y / 100.0, z / 100.0)) @ Matrix.Rotation(-yaw, 4, 'Z') @ Matrix.Diagonal((depth, along, 1.0, 1.0))
        copy.matrix_world = place @ scene.shape(source)
        copy.hide_select = True
        target.objects.link(copy)


def _start(context):
    """Beside everything the user has built, on the +X side."""
    far = 0.0
    for collection in scene.collections(context.scene):
        for obj in collection.all_objects:
            far = max([far] + [(obj.matrix_world @ Vector(corner)).x for corner in obj.bound_box])
    return far * 100.0 + 1200.0


def clear(context):
    found = bpy.data.collections.get(scene.PREVIEW)
    if found:
        scene.empty_collection(found)
        bpy.data.collections.remove(found)
    for mesh in [mesh for mesh in bpy.data.meshes if mesh.get('bcs_copy') and not mesh.users]:
        bpy.data.meshes.remove(mesh)


def build(context):
    """Builds what the panel asks for. Returns (houses, how many of them the game would build from its own parts, text if there is nothing to build)."""
    wish = context.scene.bcs_preview
    collections = scene.collections(context.scene)
    # Objects that were just made have no matrix yet
    context.view_layer.update()
    clear(context)
    if not collections:
        return 0, 0, 'In dieser Datei ist kein Bausatz'
    kits = {}
    for collection in collections:
        kits[collection] = scene.read_kit(collection)
    target = scene.helper_collection(context.scene, scene.PREVIEW)
    start = _start(context)
    seed = wish.seed
    shop = wish.kind == 'Shop'
    collection = scene.active_collection(context)
    kit = kits[collection]
    if kit.type == 'quay':
        if not kit.has('QuayWall'):
            return 0, 0, 'Es fehlen noch Module, „Prüfen“ sagt welche'
        shore = layout.sample_shore(kit.width, wish.wide or 6)
        _place_quay(target, layout.build_quay(kit, shore, seed), scene.objects_by_name(collection), start + kit.width * 3.0)
        return 1, 0, ''
    if kit.type == 'structure':
        pieces = layout.build_structures(kit, wish.wide or 8, wish.floors or 8, seed)
        if not pieces:
            return 0, 0, 'In diesem Bausatz ist noch kein Bauwerk'
        reach = max(-layout.SLOT[scene.slot_of(piece[0])]['low'][0] - piece[1] for piece in pieces)
        _place(target, pieces, scene.objects_by_name(collection), (start + reach, 0.0), 0.0)
        return 1, 0, ''
    if wish.mode == 'HOUSE':
        depths = kit.depths()
        if not depths:
            return 0, 0, 'Es fehlen noch Module, „Prüfen“ sagt welche'
        random = [layout.hash01(index, 31, seed) for index in range(3)]
        house = layout.size_house(kit, random[0], random[1], wish.floors or 1 + int(random[2] * 3.99), shop, seed)
        house.wide = wish.wide or house.wide
        house.floors = wish.floors or house.floors
        text = ''
        if wish.deep and kit.can_build(wish.deep):
            house.deep = wish.deep
        elif wish.deep:
            text = 'Für {} Module Tiefe fehlt das Dach, gezeigt werden {}'.format(wish.deep, house.deep)
        _place(target, layout.build(kit, house), scene.objects_by_name(collection), (start + layout.half_size(house)[0], 0.0), 0.0)
        return 1, 0, text
    # A street: the front of every house looks to +X
    along, houses, foreign = 0.0, 0, 0
    row, steps, joined, last = [], layout.RowSteps(), False, None
    for index in range(wish.houses):
        random = [layout.hash01(index, number, seed + 77) for number in range(6)]
        kit = layout.pick_kit(list(kits.values()), wish.region, wish.kind, random[0])
        if kit is None:
            foreign += 1
            along += 1000.0
            joined = False
            continue
        collection = next(found for found, known in kits.items() if known is kit)
        house = layout.size_house(kit, random[1], random[2], 1 + int(random[3] * 4.0), shop, int(random[4] * 1000.0))
        half = house.wide * house.width * 0.5
        # Wall to wall with the one before: only the higher roof reaches beyond the wall
        house.free_left = not joined
        x = start + 1200.0 - house.deep * house.width * 0.5 + steps.next(kit.step, kit.step_houses, joined)
        if joined:
            last.free_right = False
            ahead = x - row[-1][3][0]
            last.low_right, house.low_left = layout.is_above(last, house, ahead), layout.is_above(house, last, -ahead)
        row.append((kit, house, collection, (x, along + half)))
        joined, last = random[5] <= 0.6, house
        along += half * 2.0 + 30.0 + (0.0 if joined else random[5] * 600.0)
        houses += 1
    for kit, house, collection, at in row:
        _place(target, layout.build(kit, house), scene.objects_by_name(collection), at, 0.0)
    return houses, foreign, '' if houses else 'Für diese Region und Gebäudeart gilt keiner der Bausätze, das Spiel nimmt seine eigenen Häuser'
