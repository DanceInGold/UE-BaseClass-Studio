"""Where every part of a house goes. The same rules as in the game: plugin/BcsLivingWorld/Source/BcsLivingWorld/Public/HouseLayout.h.

Lengths in cm and axes as in Unreal: X out of the front, Y to the right, Z up. Knows nothing of Blender.
scripts/test/building-kit.test.mjs compares both, so change them together.
"""
import json
import os

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rules.json'), 'r', encoding='utf-8') as _file:
    RULES = json.load(_file)

SLOTS = [slot['id'] for slot in RULES['slots']]
SLOT = {slot['id']: slot for slot in RULES['slots']}
REGIONS = [region['id'] for region in RULES['regions']]
KINDS = [kind['id'] for kind in RULES['kinds']]
# A kit without kinds is for all but these: a house in the style of its region is no factory
CHOSEN = {kind['id'] for kind in RULES['kinds'] if kind.get('chosen')}
STAND_IN = {slot['id']: slot['stand_in'] for slot in RULES['slots'] if 'stand_in' in slot}

_MASK = (1 << 64) - 1


def _bits(value):
    value ^= value >> 30
    value = value * 0xbf58476d1ce4e5b9 & _MASK
    value ^= value >> 27
    value = value * 0x94d049bb133111eb & _MASK
    return value ^ value >> 31


def hash01(x, y, seed):
    """Random number from 0 to 1 that belongs to a cell, BcsLiving::Hash01."""
    inner = _bits(((y & _MASK) + seed * 0x632be59bd9b4e019) & _MASK)
    return (_bits(((x & _MASK) * 0x9e3779b97f4a7c15 + inner) & _MASK) >> 11) / 9007199254740992.0


class Kit(object):
    """Modules that belong together. modules: {slot: [names]}."""

    def __init__(self, name, modules, width=300.0, height=300.0, flat=False, share=1.0, regions=(), kinds=(), towns=(), wide=(2, 5), deep=(2, 4), floors=(1, 4)):
        self.name = name
        self.modules = {slot: sorted(modules.get(slot, ())) for slot in SLOTS}
        self.width, self.height, self.flat, self.share = width, height, flat, share
        self.regions, self.kinds, self.towns = list(regions), list(kinds), list(towns)
        self.wide, self.deep, self.floors = [(low, max(low, high)) for low, high in (wide, deep, floors)]

    def has(self, slot):
        return bool(self.modules[slot])

    def can_build(self, deep):
        walls = self.has('Wall') and self.has('Window') and self.has('Door')
        if self.flat:
            return walls and self.has('Flat')
        return walls and 2 <= deep <= 4 and self.has('Roof%d' % deep) and self.has('RoofEnd%d' % deep)

    def depths(self):
        return [deep for deep in range(self.deep[0], self.deep[1] + 1) if self.can_build(deep)]


class House(object):
    def __init__(self, width=300.0, height=300.0, flat=False, wide=3, deep=2, floors=2, shop=False, seed=0):
        self.width, self.height, self.flat, self.wide, self.deep, self.floors, self.shop, self.seed = width, height, flat, wide, deep, floors, shop, seed


def _between(low, high, random):
    return low + min(int(random * (high - low + 1)), max(high - low, 0))


def size_house(kit, random_wide, random_deep, floors, shop, seed):
    depths = kit.depths()
    deep = depths[_between(0, len(depths) - 1, random_deep)] if depths else 0
    return House(kit.width, kit.height, kit.flat, _between(kit.wide[0], kit.wide[1], random_wide), deep, min(max(floors, kit.floors[0]), kit.floors[1]), shop, seed)


def pick_kit(kits, region, kind, random):
    """The kit for a house in this region, None: the built-in parts."""
    def weight(kit):
        fits = (not kit.regions or region in kit.regions) and (kind in kit.kinds if kit.kinds else kind not in CHOSEN) and kit.depths()
        return min(max(kit.share, 0.0), 1.0) if fits else 0.0
    left = random * max(sum(weight(kit) for kit in kits), 1.0)
    for kit in kits:
        here = weight(kit)
        if here > 0.0 and left < here:
            return kit
        left -= here
    return None


_COS = (1, 0, -1, 0)
_SIN = (0, 1, 0, -1)


def layout_house(house):
    """[(slot, x, y, z, quarter turns, pick)] without the part on the roof."""
    out = []
    w, d = house.wide * house.width, house.deep * house.width

    def put(slot, x, y, z, turn):
        out.append((slot, x, y, z, turn, hash01(len(out), house.seed, 23)))

    for floor in range(house.floors):
        z = floor * house.height
        for side in range(4):
            count = house.deep if side % 2 else house.wide
            away = w * 0.5 if side % 2 else d * 0.5
            for index in range(count):
                along = (index - (count - 1) * 0.5) * house.width
                x, y = _COS[side] * away - _SIN[side] * along, _SIN[side] * away + _COS[side] * along
                if floor == 0 and side == 0:
                    slot = 'Door' if index == house.wide // 2 else 'Shop' if house.shop else 'GroundWindow'
                else:
                    r = hash01(index * 5 + side, floor + house.seed, 5)
                    slot = ('Wall' if r < 0.45 else 'Window') if side % 2 else ('WindowB' if r < 0.28 else 'Window')
                    if floor == 0 and slot != 'WindowB':
                        slot = 'GroundWall' if slot == 'Wall' else 'GroundWindow'
                put(slot, x, y, z, side)
                if floor == 0:
                    put('Foot', x, y, 0.0, side)
                if house.flat and floor == house.floors - 1:
                    put('Edge', x, y, z + house.height, side)
            put('Corner', (0.5 if side in (0, 3) else -0.5) * d, (0.5 if side < 2 else -0.5) * w, z, side)
    top = house.floors * house.height
    if house.flat:
        for i in range(house.wide):
            for j in range(house.deep):
                put('Flat', (j - (house.deep - 1) * 0.5) * house.width, (i - (house.wide - 1) * 0.5) * house.width, top, 0)
        return out
    size = min(max(house.deep, 2), 4)
    for i in range(house.wide):
        put('Roof%d' % size, 0.0, (i - (house.wide - 1) * 0.5) * house.width, top, 0)
    put('RoofEnd%d' % size, 0.0, w * 0.5, top, 0)
    put('RoofEnd%d' % size, 0.0, -w * 0.5, top, 2)
    return out


def layout_top(house):
    """The part on the roof, None: this house has none."""
    if hash01(1, house.seed, 29) >= 0.7:
        return None
    room = max(house.wide * house.width - 260.0, 0.0)
    return ('Top', 40.0, (hash01(2, house.seed, 29) - 0.5) * room, house.floors * house.height, 0, hash01(3, house.seed, 29))


def pick_module(kit, slot, pick):
    """The name of the module for a part, None: the kit puts nothing there."""
    while not kit.has(slot) and slot in STAND_IN:
        slot = STAND_IN[slot]
    names = kit.modules[slot]
    return names[min(int(pick * len(names)), len(names) - 1)] if names else None


def build(kit, house):
    """[(module, x, y, z, quarter turns)] of a whole house."""
    pieces = layout_house(house)
    top = layout_top(house)
    if top:
        pieces.append(top)
    found = [(pick_module(kit, slot, pick), x, y, z, turn) for slot, x, y, z, turn, pick in pieces]
    return [piece for piece in found if piece[0]]


def turned(x, y, turn):
    return x * _COS[turn] - y * _SIN[turn], x * _SIN[turn] + y * _COS[turn]


def half_size(house):
    """Half of the ground a house needs, into its depth and along its front."""
    return house.deep * house.width * 0.5 + 60.0, house.wide * house.width * 0.5 + 60.0
