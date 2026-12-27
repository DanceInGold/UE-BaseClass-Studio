"""Prints the same houses as building-kit.cpp, from the rules of the Blender add-on. Argument: folder of the add-on."""
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
import layout  # noqa: E402


def kit(name, flat):
    modules = {slot: [slot + '_A'] for slot in ('Wall', 'Window', 'Door', 'Corner', 'Foot', 'Top') + (('Shop', 'Flat', 'Edge') if flat else ('Roof2', 'Roof3', 'Roof4', 'RoofEnd2', 'RoofEnd4'))}
    modules['Window'].append('Window_B')
    return layout.Kit(name, modules, 400.0 if flat else 300.0, 360.0 if flat else 340.0, flat, wide=(2, 5), deep=(2, 6 if flat else 4), floors=(2, 5))


out = ['slot {} {}'.format(slot, layout.STAND_IN.get(slot, slot)) for slot in layout.SLOTS]
kits = [kit('Giebel', False), kit('Flach', True)]
for one in kits:
    for seed in range(40):
        house = layout.size_house(one, layout.hash01(seed, 0, 7), layout.hash01(seed, 1, 7), 1 + seed % 7, seed % 3 == 0, seed * 37)
        out.append('house {} {} {} {}'.format(one.name, house.wide, house.deep, house.floors))
        for name, x, y, z, turn in layout.build(one, house):
            out.append('{} {:.3f} {:.3f} {:.3f} {}'.format(name, x + 0.0, y + 0.0, z, turn))
kits[0].share, kits[0].kinds = 0.3, ['Warehouse']
kits[1].share, kits[1].regions = 0.9, ['North', 'Modern']
for style, region in enumerate(layout.REGIONS):
    for number, kind in enumerate(layout.KINDS):
        for index in range(20):
            found = layout.pick_kit(kits, region, kind, index / 20.0)
            out.append('pick {} {} {} {}'.format(style, number, index, kits.index(found) if found else -1))
print('\n'.join(out))
