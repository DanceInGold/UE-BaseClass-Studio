"""Waits until the editor is ready, then builds what is new. Adds the entry to the Tools menu."""
import unreal

from . import build, kits, watch

_handle = None
_ticks = 0
_watch = None
_kits = None


def _tick(_delta):
    global _handle, _ticks, _watch, _kits
    _ticks += 1
    if _ticks < 20 or unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    _handle = None
    try:
        # From here on, so that errors of the build count and those of an earlier start do not
        _watch = watch.Watch(watch.Log(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_log_dir())), build.once_more, build.tell)
        unreal.register_slate_post_tick_callback(_look)
    except Exception as error:
        unreal.log_warning('BCS Living World: does not watch the log ({})'.format(error))
    try:
        build.run(force=False)
    except Exception as error:
        unreal.log_error('BCS Living World: {}'.format(error))
    # After the build, because the kits need its materials
    _kits = kits.Watch()
    unreal.register_slate_post_tick_callback(_look_for_kits)


def _look_for_kits(delta):
    global _kits
    if not _kits:
        return
    try:
        _kits.tick(delta)
    except Exception as error:
        _kits = None
        unreal.log_warning('BCS building kits: does not look for new kits any more ({})'.format(error))


def _look(delta):
    global _watch
    if not _watch:
        return
    try:
        _watch.tick(delta)
    except Exception as error:
        _watch = None
        unreal.log_warning('BCS Living World: does not watch the log any more ({})'.format(error))


def _menu():
    menus = unreal.ToolMenus.get()
    tools = menus.find_menu('LevelEditor.MainMenu.Tools')
    if not tools:
        return
    entry = unreal.ToolMenuEntry(name='BcsLivingWorldRebuild', type=unreal.MultiBlockType.MENU_ENTRY)
    entry.set_label('Lebendige Welt neu aufbauen')
    entry.set_tool_tip('Baut Texturen, Materialien und Modelle der lebendigen Welt noch einmal.')
    entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, '', 'from bcs_living_world import build; build.run(force=True)')
    tools.add_section('BcsLivingWorld', 'Lebendige Welt')
    tools.add_menu_entry('BcsLivingWorld', entry)
    place = unreal.ToolMenuEntry(name='BcsLivingWorldPlace', type=unreal.MultiBlockType.MENU_ENTRY)
    place.set_label('Lebendige Welt im Level einstellen')
    place.set_tool_tip('Wählt den Actor der lebendigen Welt aus. Fehlt er noch, kommt er ins Level. In den Details hat jedes System seine Werte, mit dem Level werden sie gespeichert.')
    place.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, '', 'from bcs_living_world import place; place.find_or_place()')
    tools.add_menu_entry('BcsLivingWorld', place)
    again = unreal.ToolMenuEntry(name='BcsBuildingKits', type=unreal.MultiBlockType.MENU_ENTRY)
    again.set_label('Gebäude-Bausätze aus Blender neu einlesen')
    again.set_tool_tip('Liest alle Bausätze im Ordner BuildingKits des Projekts noch einmal ein. Neue kommen sonst von allein.')
    again.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, '', 'from bcs_living_world import kits; kits.run(force=True)')
    tools.add_menu_entry('BcsLivingWorld', again)
    menus.refresh_all_widgets()


def register():
    global _handle
    _handle = unreal.register_slate_post_tick_callback(_tick)
    try:
        _menu()
    except Exception as error:
        unreal.log_warning('BCS Living World: no menu entry ({})'.format(error))
