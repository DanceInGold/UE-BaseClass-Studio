"""Unreal runs this file when the editor starts, because it lies in the Python folder of an enabled plugin."""
import unreal

try:
    # The game without the editor reads this file too, but has nothing to build with
    if unreal.is_editor():
        from bcs_living_world import start
        start.register()
except Exception as error:  # the editor must start in any case
    unreal.log_error('BCS Living World: {}'.format(error))
