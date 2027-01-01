"""Prints the same houses as building-kit.cpp, from the rules of the Blender add-on. Argument: folder of the add-on."""
import math
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])
import layout  # noqa: E402


def kit(name, flat):
    modules = {slot: [slot + '_A'] for slot in ('Wall', 'Window', 'Door', 'Corner', 'Foot', 'Top') + (('Shop', 'Flat', 'Edge') if flat else ('Roof2', 'Roof3', 'Roof4', 'RoofEnd2', 'RoofEnd4'))}
    modules['Window'].append('Window_B')
    return layout.Kit(name, modules, 400.0 if flat else 300.0, 360.0 if flat else 340.0, flat, wide=(2, 5), deep=(2, 6 if flat else 4), floors=(2, 5))


out = ['slot {} {}'.format(slot, ','.join(layout.STAND_IN.get(slot, ['-']))) for slot in layout.SLOTS]
kits = [kit('Giebel', False), kit('Flach', True), kit('Geschosse', False)]
# Its own ground floor and top floor and a wide overhang
for slot in ('WindowB', 'GroundWindow', 'GroundCorner', 'TopWall', 'TopWindowB', 'RoofEndOpen2', 'RoofEndOpen4'):
    kits[2].modules[slot] = [slot + '_A']
kits[2].verge = 1.5
for one in kits:
    for seed in range(40):
        house = layout.size_house(one, layout.hash01(seed, 0, 7), layout.hash01(seed, 1, 7), 1 + seed % 7, seed % 3 == 0, seed * 37)
        house.free_right, house.free_left = seed % 2 == 0, seed % 3 == 0
        house.low_right, house.low_left = seed % 5 == 0, seed % 7 == 0
        out.append('house {} {} {} {}'.format(one.name, house.wide, house.deep, house.floors))
        for name, x, y, z, turn, along in layout.build(one, house):
            out.append('{} {:.3f} {:.3f} {:.3f} {} {:.2f}'.format(name, x + 0.0, y + 0.0, z, turn, along))
steps = layout.RowSteps()
out += ['step {:.1f}'.format(steps.next(120.0 if index < 20 else -250.0, 4, index % 11 != 7)) for index in range(40)]
kits.pop()
kits[0].share, kits[0].kinds = 0.3, ['Warehouse']
kits[1].share, kits[1].regions = 0.9, ['North', 'Modern']
for style, region in enumerate(layout.REGIONS):
    for number, kind in enumerate(layout.KINDS):
        for index in range(20):
            found = layout.pick_kit(kits, region, kind, index / 20.0)
            out.append('pick {} {} {} {}'.format(style, number, index, kits.index(found) if found else -1))
if len(sys.argv) > 2 and sys.argv[2] == 'structures':
    # The same kits as in kit-app/test/layout.test.mjs: everything, a harbour without a warehouse, a single crane
    out = []
    for number, slots in enumerate((layout.STRUCTURES, ['Quay', 'Silo', 'Containers', 'TowerGlass'], ['CraneSmall', 'TowerFlatsTop'], ['HarbourExtra'])):
        one = layout.Kit('Bauwerke', {slot: [slot + '_A', slot + '_B'] for slot in slots}, 300.0, 300.0, type='structure')
        for wide, floors in ((1, 1), (4, 3), (13, 9)):
            out += ['{} {:.2f} {:.2f} {:.2f} {}'.format(*piece) for piece in layout.build_structures(one, wide, floors, number * 5 + wide)]
elif len(sys.argv) > 2:
    # The same three shores as PrintQuays in building-kit.cpp
    quay = layout.Kit('Kai', {slot: [slot + '_A', slot + '_B'] for slot in layout.SLOTS if layout.SLOT[slot].get('type') == 'quay'}, 800.0, 320.0, type='quay')
    ring = [(math.cos(-(index % 40) * 6.283185307179586 / 40.0) * 9000.0, math.sin(-(index % 40) * 6.283185307179586 / 40.0) * 5000.0) for index in range(41)]
    wave = [(index * 731.0, math.sin(index * 0.9) * 1500.0) for index in range(41)]
    out = []
    for number, (shore, closed) in enumerate(((layout.sample_shore(quay.width, 7), False), (ring, True), (wave, False))):
        room = (lambda place, into: abs(place[0]) * 0.5 + abs(into[1]) * 700.0) if number else None
        out += ['{} {:.2f} {:.2f} {:.2f} {:.4f} {:.4f} {:.4f}'.format(*piece) for piece in layout.build_quay(quay, shore, number * 11, room, closed, (number == 2, number == 2))]
print('\n'.join(out))
