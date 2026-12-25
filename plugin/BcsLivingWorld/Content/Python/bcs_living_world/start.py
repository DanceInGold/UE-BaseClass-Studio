"""Waits until the editor is ready, then builds what is new. Adds the entry to the Tools menu."""
import unreal

from . import build

_handle = None
_ticks = 0


def _tick(_delta):
    global _handle, _ticks
    _ticks += 1
    if _ticks < 20 or unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    _handle = None
    try:
        build.run(force=False)
    except Exception as error:
        unreal.log_error('BCS Living World: {}'.format(error))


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
    menus.refresh_all_widgets()


def register():
    global _handle
    _handle = unreal.register_slate_post_tick_callback(_tick)
    try:
        _menu()
    except Exception as error:
        unreal.log_warning('BCS Living World: no menu entry ({})'.format(error))
