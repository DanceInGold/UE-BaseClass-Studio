"""An own model for one real house: the real shape as a template from the game, and the way back as one finished mesh.

bcs.Towns.Template writes <project>/BuildingKits/Templates/<house>.json (BcsLivingRealHouses.cpp), kits.py of the plugin reads
<project>/BuildingKits/Houses/<house>/. In Blender the longest wall of the house looks to +X, like the front of a module.
"""
import json
import math
import os
import re

import bpy
from mathutils import Matrix

from . import checks, export, scene

FORMAT = 1
TEMPLATES, HOUSES = 'Templates', 'Houses'
MARK = 'BCS Vorlage '
SOLID = ('MESH', 'CURVE', 'SURFACE', 'FONT', 'META')
# So far the walls of a new model go below the ground, metres
DEEP = 3.0


def templates(project):
    """Names of all houses that the game has written down, the newest first."""
    folder = os.path.join(project or '', export.FOLDER, TEMPLATES)
    try:
        names = [name for name in os.listdir(folder) if re.match(r'^\w+\.json$', name)]
        return [name[:-5] for name in sorted(names, key=lambda name: -os.path.getmtime(os.path.join(folder, name)))] if project else []
    except OSError:
        return []


def read_template(project, name):
    with open(os.path.join(project, export.FOLDER, TEMPLATES, name + '.json'), 'r', encoding='utf-8') as file:
        text = json.load(file)
    if text.get('format') != FORMAT:
        raise ValueError('Die Vorlage kommt aus einer anderen Version von BcsLivingWorld. Bitte Blender-Plugin und BcsLivingWorld auf denselben Stand bringen')
    return text


def collections(context):
    return [found for found in context.scene.collection.children_recursive if found.bcs_house.building]


def active(context):
    """The house that the panel shows: the one of the active object or collection, else the one that was loaded last."""
    known = collections(context)
    obj = context.object
    for house in known:
        if obj and obj.name in house.all_objects:
            return house
    for house in known:
        if context.collection == house or context.collection in house.children_recursive:
            return house
    return known[-1] if known else None


def template_object(house):
    return next((obj for obj in house.all_objects if obj.name.startswith(MARK)), None)


def _points(text):
    """North, east, up of the game, turned so that the longest wall looks to +X. Blender counts Y the other way round."""
    turn = math.radians(text['yaw'])
    return [(x * math.cos(turn) + y * math.sin(turn), x * math.sin(turn) - y * math.cos(turn), z) for x, y, z in text['points']]


def _mesh(text, name, deep):
    """Walls and roof. The first material is for walls, the second one for the roof."""
    points = _points(text)
    faces, kinds, below = [], [], {}

    def bottom(index):
        if index not in below:
            below[index] = len(points)
            points.append((points[index][0], points[index][1], -deep))
        return below[index]

    for wall in text['walls']:
        # From left to right as seen from outside, so the way along the ground comes first
        top = wall['top']
        faces.append([bottom(top[0]), bottom(top[-1])] + top[::-1])
        kinds.append(0)
    for corners in text['roof']:
        a, b, c = (points[index] for index in corners)
        up = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        faces.append(list(corners) if up > 0.0 else list(corners)[::-1])
        kinds.append(1)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.polygons.foreach_set('material_index', kinds)
    mesh.update()
    return mesh


def load(context, project, name):
    """Puts the real house into the scene as a frame that can not be selected. Returns its collection."""
    text = read_template(project, name)
    house = next((found for found in collections(context) if found.bcs_house.building == text['building']), None)
    if house:
        old = template_object(house)
        place = old.matrix_world.copy() if old else Matrix()
        if old:
            bpy.data.objects.remove(old, do_unlink=True)
    else:
        # Beside the houses that are already there
        used = [template_object(found) for found in collections(context)]
        half = max(abs(point[1]) for point in _points(text))
        side = max([obj.location.y + max(abs(vertex.co.y) for vertex in obj.data.vertices) + half + 10.0 for obj in used if obj], default=0.0)
        place = Matrix.Translation((0.0, side, 0.0))
        house = bpy.data.collections.new(text['name'] or text['building'])
        context.scene.collection.children.link(house)
    settings = house.bcs_house
    settings.building, settings.title = text['building'], text['name']
    # As text, because Blender keeps numbers with only 7 digits
    settings.place = '{!r} {!r} {!r}'.format(text['latitude'], text['longitude'], text['yaw'])
    settings.template = json.dumps(text)
    settings.tall = max(point[2] for point in text['points'])
    frame = bpy.data.objects.new(MARK + text['building'], _mesh(text, MARK + text['building'], 0.0))
    frame.display_type = 'WIRE'
    frame.hide_select = frame.hide_render = True
    frame.matrix_world = place
    house.objects.link(frame)
    context.view_layer.update()
    return house


def _surface(name, surface, color):
    material = bpy.data.materials.get(name)
    if not material:
        material = bpy.data.materials.new(name)
        material.bcs_surface = surface
        material.diffuse_color = color
    return material


def start(context, house):
    """The real shape as a mesh of its own: something to begin with."""
    text = json.loads(house.bcs_house.template)
    obj = bpy.data.objects.new('Rohbau ' + house.bcs_house.building, _mesh(text, 'Rohbau ' + house.bcs_house.building, DEEP))
    obj.data.materials.append(_surface('Rohbau Wand', 'plaster', (0.8, 0.76, 0.68, 1.0)))
    obj.data.materials.append(_surface('Rohbau Dach', 'tile', (0.45, 0.2, 0.14, 1.0)))
    frame = template_object(house)
    obj.matrix_world = frame.matrix_world.copy() if frame else Matrix()
    house.objects.link(obj)
    for other in context.selected_objects:
        other.select_set(False)
    obj.select_set(True)
    context.view_layer.objects.active = obj
    return obj


def read(house):
    """(all models in the place of the house, objects that can not come along). What does not render stays here, e.g. cutters."""
    frame = template_object(house)
    back = frame.matrix_world.inverted() if frame else Matrix()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    found = [obj for obj in sorted(house.all_objects, key=lambda obj: obj.name) if not obj.name.startswith(MARK) and not obj.hide_render]
    parts = [scene.read_module(obj, depsgraph, back @ obj.matrix_world) for obj in found if obj.type in SOLID]
    return parts, [obj for obj in found if obj.type == 'EMPTY' and obj.instance_type == 'COLLECTION']


def check(house):
    parts, left_out = read(house)
    return checks.check_house(parts, left_out, house.bcs_house.tall * 100.0)


def join(parts, name):
    """One mesh out of all objects."""
    whole = scene.Module(None, 'House', 'A')
    whole.name = name
    for part in parts:
        corner, material = len(whole.points), len(whole.materials)
        whole.points += part.points
        whole.normals += part.normals
        whole.uvs += part.uvs
        whole.parts += part.parts
        # At least one place, so that faces without a material do not get the one of the next object
        whole.materials += part.materials or [None]
        whole.triangles += [(tuple(corner + index for index in corners), material + min(number, max(len(part.materials) - 1, 0)), face) for corners, number, face in part.triangles]
    return whole


def hand_over(house, project):
    """Writes the model. Returns (folder, notes)."""
    settings = house.bcs_house
    latitude, longitude, yaw = (float(value) for value in settings.place.split())
    folder = os.path.join(project, export.FOLDER, HOUSES, settings.building)
    others = [name.strip() for name in settings.others.split(',') if name.strip()]
    return folder, export.write_folder(folder, 'house.json', [join(read(house)[0], 'SM_' + settings.building)], {
        'building': settings.building, 'name': settings.title, 'latitude': latitude, 'longitude': longitude, 'yaw': yaw, 'others': others,
    })
