"""Works together with the app "Gebäude-Studio" (kit-app). Its library lies in <project>/BuildingLibrary, one folder for each kit
with the same files as a handover to Unreal.

The app writes <library>/.blender/open.json when a kit shall be opened. This Blender looks there every second and shows with
alive.json that it is still open (kit-app/src-tauri/src/blender.rs).
"""
import json
import os
import shutil
import time

import bpy

from . import export, houses, layout, library, preview, scene

LIBRARY = library.LIBRARY
_folder = ''
_splash = None


def library_folder(project, name):
    return os.path.join(project, LIBRARY, name)


def hand_over(collection, project):
    """Writes the kit into the library of the app. Returns (folder, notes)."""
    text = export.settings(scene.read_kit(collection))
    folder = library_folder(project, text['name'])
    # What was changed in the app since this kit was opened stays, unless it was changed here as well
    try:
        with open(os.path.join(folder, 'kit.json'), 'r', encoding='utf-8') as file:
            there = json.load(file)
        before = json.loads(collection.get('bcs_synced', '{}'))
    except (OSError, ValueError):
        there, before = {}, {}
    if there.get('modules'):
        # Deleted in the app: it must not come back from here
        library.follow_modules(bpy.context, collection, folder, there)
    for key in text:
        if key != 'name' and key in there and key in before and text[key] == before[key]:
            text[key] = there[key]
    text['paint'] = there.get('paint') or []
    # Finished beside it first, so that the app never sees half a kit. The modules come last: they tell the app that something is new
    draft = os.path.join(project, LIBRARY, '.blender', 'draft')
    shutil.rmtree(draft, ignore_errors=True)
    notes = export.write_folder(draft, 'kit.json', export.solid_modules(collection), text)
    os.makedirs(folder, exist_ok=True)
    os.replace(os.path.join(draft, 'kit.json'), os.path.join(folder, 'kit.json'))
    shutil.rmtree(os.path.join(folder, 'textures'), ignore_errors=True)
    if os.path.isdir(os.path.join(draft, 'textures')):
        shutil.move(os.path.join(draft, 'textures'), os.path.join(folder, 'textures'))
    os.replace(os.path.join(draft, 'modules.bin'), os.path.join(folder, 'modules.bin'))
    shutil.rmtree(draft, ignore_errors=True)
    library.apply_settings(collection, text)
    library.remember_modules(collection, scene.objects_by_name(collection))
    return folder, notes


def hand_over_directly(collection, project):
    """To Unreal without the app. If the app knows the kit, it gets the same state. Returns (folder, notes)."""
    known = library_folder(project, scene.clean_name(collection.name))
    if not os.path.isdir(known):
        return export.hand_over(collection, project)
    hand_over(collection, project)
    return export.hand_over(collection, project, {'paint': export.painted(os.path.join(known, 'kit.json'))})


def _show(context, collection, names):
    """Selects the wanted modules and brings them into view, without any the house."""
    for obj in context.selected_objects:
        obj.select_set(False)
    context.view_layer.objects.active = None
    known = scene.objects_by_name(collection)
    wanted = [known[name] for name in names if name in known]
    for obj in wanted:
        obj.select_set(True)
        context.view_layer.objects.active = obj
    house = bpy.data.collections.get(scene.PREVIEW)
    _look_at(context, wanted or (list(house.objects) if house else []))


def _look_at(context, targets):
    for area in context.window.screen.areas if context.window else []:
        region = next((region for region in area.regions if region.type == 'WINDOW'), None)
        if area.type != 'VIEW_3D' or not region or not targets:
            continue
        area.spaces.active.show_region_ui = True
        side = next((found for found in area.regions if found.type == 'UI'), None)
        try:
            side.active_panel_category = 'BCS'
        except (AttributeError, TypeError):
            # Older versions of Blender keep the last tab
            pass
        with context.temp_override(area=area, region=region):
            # Parts of the house can not be selected, so the view goes there by hand
            corners = [obj.matrix_world @ point for obj in targets for point in map(_vector, obj.bound_box)]
            low = [min(corner[axis] for corner in corners) for axis in range(3)]
            high = [max(corner[axis] for corner in corners) for axis in range(3)]
            view = area.spaces.active.region_3d
            view.view_location = [(a + b) * 0.5 for a, b in zip(low, high)]
            view.view_distance = max(b - a for a, b in zip(low, high)) * 2.2 + 1.0
            view.view_rotation = _vector((1.0, -0.55, 0.45)).to_track_quat('Z', 'Y')
        break


def _vector(point):
    from mathutils import Vector
    return Vector(point)


def open_task(context, task):
    """Opens a kit of the app the way it was shown there, or a real house. Returns its collection."""
    if context.object and context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    # The cube of a new file is only in the way
    cube = bpy.data.objects.get('Cube')
    if cube and not bpy.data.filepath and {obj.name for obj in bpy.data.objects} == {'Cube', 'Light', 'Camera'}:
        bpy.data.objects.remove(cube, do_unlink=True)
    if 'building' in task:
        return open_house(context, task)
    collection, new = library.open_kit(context, task['project'], 'LIBRARY:' + task['kit'])
    if not new:
        with open(os.path.join(library_folder(task['project'], task['kit']), 'kit.json'), 'r', encoding='utf-8') as file:
            there = json.load(file)
        library.follow_modules(context, collection, library_folder(task['project'], task['kit']), there)
        here, before = export.settings(scene.read_kit(collection)), json.loads(collection.get('bcs_synced', '{}'))
        known = export.settings_of(there)
        library.apply_settings(collection, {key: known.get(key, here[key]) if here[key] == before.get(key) else here[key] for key in here})
        collection['bcs_synced'] = json.dumps(export.settings_of(there))
    select = task.get('select', [])
    if task.get('add'):
        new = task['add']
        select = [scene.add_module(collection, new['slot'], new.get('name') or '', new.get('like') or '').name]
        context.view_layer.update()
    house, wish = task['house'], context.scene.bcs_preview
    wish.live = False
    wish.kit, wish.mode = collection, 'HOUSE'
    for name in ('wide', 'deep', 'floors', 'seed'):
        setattr(wish, name, int(house[name]))
    if house['kind'] in layout.KINDS:
        wish.kind = house['kind']
    wish.live = True
    preview.build(context)
    _show(context, collection, select)
    return collection


def open_house(context, task):
    """A real house that the app knows: its shape as a frame and, the first time, as something to begin with. Returns its collection."""
    known = next((house for house in houses.collections(context) if house.bcs_house.building == task['building']), None)
    house = known or houses.load(context, task['project'], task['building'])
    own = [obj for obj in house.all_objects if not obj.name.startswith(houses.MARK)]
    if not own:
        own = [houses.start(context, house)]
    for obj in context.selected_objects:
        obj.select_set(False)
    context.view_layer.objects.active = own[0]
    own[0].select_set(True)
    _look_at(context, own)
    return house


def _remember_project(project):
    addon = bpy.context.preferences.addons.get(__package__)
    if addon and addon.preferences.project != project:
        addon.preferences.project = project


def look():
    """Once: writes the sign of life and takes a task. For tests without a window as well."""
    os.makedirs(_folder, exist_ok=True)
    with open(os.path.join(_folder, 'alive.json'), 'w', encoding='utf-8') as file:
        json.dump({'time': time.time(), 'pid': os.getpid()}, file)
    path = os.path.join(_folder, 'open.json')
    try:
        with open(path, 'r', encoding='utf-8') as file:
            task = json.load(file)
        os.remove(path)
    except (OSError, ValueError):
        return None
    _remember_project(task['project'])
    window = next(iter(bpy.context.window_manager.windows), None)
    with bpy.context.temp_override(**({'window': window} if window else {})):
        return open_task(bpy.context, task)


def _message(text):
    def draw(self, _context):
        self.layout.label(text=text)
    if not bpy.app.background:
        bpy.context.window_manager.popup_menu(draw, title='Gebäude-Studio', icon='ERROR')


def _tick():
    global _splash
    try:
        look()
    except Exception as error:
        # A timer that fails once would never look again
        print('BCS Gebäude-Studio:', error)
        _message('Bausatz lässt sich nicht öffnen: {}'.format(error))
    if _splash is not None:
        bpy.context.preferences.view.show_splash = _splash
        _splash = None
    return 1.0


def start():
    """The app has started this Blender."""
    global _folder, _splash
    _folder = os.environ['BCS_STUDIO_FOLDER']
    _splash = bpy.context.preferences.view.show_splash
    bpy.context.preferences.view.show_splash = False
    if not bpy.app.timers.is_registered(_tick):
        bpy.app.timers.register(_tick, first_interval=0.5, persistent=True)


def stop():
    if bpy.app.timers.is_registered(_tick):
        bpy.app.timers.unregister(_tick)
