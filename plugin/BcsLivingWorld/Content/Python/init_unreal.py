"""Unreal runs this file when the editor starts, because it lies in the Python folder of an enabled plugin."""
import unreal

try:
    from bcs_living_world import start
    start.register()
except Exception as error:  # the editor must start in any case
    unreal.log_error('BCS Living World: {}'.format(error))
