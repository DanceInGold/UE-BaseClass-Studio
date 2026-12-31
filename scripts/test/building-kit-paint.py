"""What paint.py makes of a modules.bin. Arguments: folder of the package bcs_living_world, modules.bin, the uses as JSON, file for the result."""
import json
import os
import sys
import types

sys.dont_write_bytecode = True
unreal = types.ModuleType('unreal')
unreal.__getattr__ = lambda name: None
sys.modules['unreal'] = unreal
sys.path.insert(0, os.path.dirname(sys.argv[1]))
from bcs_living_world import paint  # noqa: E402

with open(sys.argv[2], 'rb') as file:
    data = file.read()
with open(sys.argv[4], 'wb') as file:
    file.write(paint.apply(data, json.loads(sys.argv[3])))
print(json.dumps({'color': paint.linear('#e0785a', 1.5), 'fill': paint.FILL, 'chosen': [paint.chosen([{'module': '', 'slot': 'a', 'material': 'X'}, {'module': 'Wall_A', 'slot': 'a', 'material': ''}], module, 'a') for module in ('Wall_A', 'Door_A')]}))
