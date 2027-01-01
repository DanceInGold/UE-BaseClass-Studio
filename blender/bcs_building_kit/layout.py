"""Where every part of a house goes. The same rules as in the game: plugin/BcsLivingWorld/Source/BcsLivingWorld/Public/HouseLayout.h.
The same for quays: QuayLayout.h beside it.

Lengths in cm and axes as in Unreal: X out of the front, Y to the right, Z up. Knows nothing of Blender.
scripts/test/building-kit.test.mjs compares both, so change them together.
"""
import json
import math
import os

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rules.json'), 'r', encoding='utf-8') as _file:
    RULES = json.load(_file)

SLOTS = [slot['id'] for slot in RULES['slots']]
SLOT = {slot['id']: slot for slot in RULES['slots']}
REGIONS = [region['id'] for region in RULES['regions']]
KINDS = [kind['id'] for kind in RULES['kinds']]
# A kit without kinds is for all but these: a house in the style of its region is no factory
CHOSEN = {kind['id'] for kind in RULES['kinds'] if kind.get('chosen')}
TYPES = [kind['id'] for kind in RULES['types']]
# The slots that stand in when a kit has no module for one, the best first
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

    def __init__(self, name, modules, width=300.0, height=300.0, flat=False, share=1.0, regions=(), kinds=(), towns=(), wide=(2, 5), deep=(2, 4), floors=(1, 4), type='house', verge=1.0, step=0.0, step_houses=5):
        self.name, self.type = name, type
        self.modules = {slot: sorted(modules.get(slot, ())) for slot in SLOTS}
        self.width, self.height, self.flat, self.share = width, height, flat, share
        self.regions, self.kinds, self.towns = list(regions), list(kinds), list(towns)
        self.verge, self.step, self.step_houses = verge, step, step_houses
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
    def __init__(self, width=300.0, height=300.0, flat=False, wide=3, deep=2, floors=2, shop=False, seed=0, free_right=True, free_left=True, low_right=False, low_left=False):
        self.width, self.height, self.flat, self.wide, self.deep, self.floors, self.shop, self.seed = width, height, flat, wide, deep, floors, shop, seed
        # No neighbour at +Y and at -Y: the roof may reach beyond the wall there
        self.free_right, self.free_left = free_right, free_left
        # The neighbour there has a lower roof, so the overhang of this house fits above it
        self.low_right, self.low_left = low_right, low_left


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


def floor_slot(slot, floor, floors):
    """The module for a floor. A house with only one floor has a ground floor and no top floor."""
    if slot not in ('Wall', 'Window', 'WindowB', 'Corner') or 0 < floor < floors - 1:
        return slot
    return ('Ground' if floor == 0 else 'Top') + slot


def layout_house(house):
    """[(slot, x, y, z, quarter turns, pick, tight)] without the part on the roof. tight: a gable against a neighbour."""
    out = []
    w, d = house.wide * house.width, house.deep * house.width

    def put(slot, x, y, z, turn, tight=False):
        out.append((slot, x, y, z, turn, hash01(len(out), house.seed, 23), tight))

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
                    slot = floor_slot(slot, floor, house.floors)
                put(slot, x, y, z, side)
                if floor == 0:
                    put('Foot', x, y, 0.0, side)
                if house.flat and floor == house.floors - 1:
                    put('Edge', x, y, z + house.height, side)
            put(floor_slot('Corner', floor, house.floors), (0.5 if side in (0, 3) else -0.5) * d, (0.5 if side < 2 else -0.5) * w, z, side)
    top = house.floors * house.height
    if house.flat:
        for i in range(house.wide):
            for j in range(house.deep):
                put('Flat', (j - (house.deep - 1) * 0.5) * house.width, (i - (house.wide - 1) * 0.5) * house.width, top, 0)
        return out
    size = min(max(house.deep, 2), 4)
    for i in range(house.wide):
        put('Roof%d' % size, 0.0, (i - (house.wide - 1) * 0.5) * house.width, top, 0)
    # Both gables of a house are alike, one free side is enough for the roof to reach beyond both walls
    free = house.free_right or house.free_left
    end = ('RoofEndOpen%d' if free else 'RoofEnd%d') % size
    put(end, 0.0, w * 0.5, top, 0, free and not house.free_right and not house.low_right)
    put(end, 0.0, -w * 0.5, top, 2, free and not house.free_left and not house.low_left)
    return out


def layout_top(house):
    """The part on the roof, None: this house has none."""
    if hash01(1, house.seed, 29) >= 0.7:
        return None
    room = max(house.wide * house.width - 260.0, 0.0)
    return ('Top', 40.0, (hash01(2, house.seed, 29) - 0.5) * room, house.floors * house.height, 0, hash01(3, house.seed, 29), False)


def pick_module(kit, slot, pick):
    """The name of the module for a part, None: the kit puts nothing there."""
    if not kit.has(slot):
        slot = next((other for other in STAND_IN.get(slot, ()) if kit.has(other)), slot)
    names = kit.modules[slot]
    return names[min(int(pick * len(names)), len(names) - 1)] if names else None


def is_above(house, other, ahead):
    """Does the roof pass above the one next door? ahead: how far the middle of that one stands further to the front. Like OpenGables in TownPlanner.h."""
    def roof(one, x, steep):
        deep = one.deep * one.width
        return one.floors * one.height + deep * 0.37 * steep * (1.0 - abs(x) / (deep * 0.5))

    for look in range(-4, 5):
        x = look * house.deep * house.width * 0.125
        # Some roofs are steeper, and stepped gables stand 85 cm above theirs
        if abs(x - ahead) <= other.deep * other.width * 0.5 and min(roof(house, x, steep) - roof(other, x - ahead, steep) for steep in (1.0, 1.55)) <= 120.0:
            return False
    return True


# What is left of the overhang against a neighbour. Houses of a row stand 30 cm apart, so two of these roofs just meet
TIGHT_VERGE = 0.2


def stretch_of(kit, slot, tight=False):
    """How far a module is stretched along the wall: the overhang at a gable can be set, its wall stays where it is."""
    return (TIGHT_VERGE if tight else min(max(kit.verge, 0.25), 4.0)) if slot.startswith('RoofEndOpen') and kit.has(slot) else 1.0


class RowSteps(object):
    """Houses of a closed row that stand like stairs: each one further ahead than the one before, never back and forth."""

    def __init__(self):
        self.count, self.shift = 0, 0.0

    def next(self, step, houses, joined):
        """How far the next house moves ahead, in cm. joined: it stands wall to wall with the one before."""
        stairs = min(max(houses, 2), 40)
        if not joined or self.count == 0 or self.count >= stairs:
            self.count, self.shift = 0, -step * (stairs - 1) * 0.5
        else:
            self.shift += step
        self.count += 1
        self.shift = min(max(self.shift, -600.0), 600.0)
        return self.shift


def build(kit, house):
    """[(module, x, y, z, quarter turns, stretched along the wall)] of a whole house."""
    pieces = layout_house(house)
    top = layout_top(house)
    if top:
        pieces.append(top)
    found = [(pick_module(kit, slot, pick), x, y, z, turn, stretch_of(kit, slot, tight)) for slot, x, y, z, turn, pick, tight in pieces]
    return [piece for piece in found if piece[0]]


STRUCTURES = [slot['id'] for slot in RULES['slots'] if slot.get('type') == 'structure']
_HARBOUR = ('Quay', 'Pier', 'CraneBig', 'CraneSmall', 'Containers', 'Warehouse', 'Tank', 'Silo', 'Lamp', 'HarbourExtra')
_BOATS = ('FishingBoat', 'Yacht', 'Junk', 'Buoy')


def layout_structures(kit, wide, floors, seed):
    """[(slot, x, y, z, quarter turns, pick)]: everything the kit has, a harbour the way TownPlanner.h puts it. wide: pieces of the quay,
    floors: sections of a tower."""
    out, side = [], 0.0

    def put(slot, x, y, z, turn=0, pick=None):
        if kit.has(slot):
            out.append((slot, x, y, z, turn, hash01(len(out), seed, 23) if pick is None else pick))

    if any(kit.has(slot) for slot in _HARBOUR):
        # Without a quay there is nothing to stand on
        top = 320.0 if kit.has('Quay') else 0.0
        # New things take turns with the halls, so that each of them is to be seen. The game spreads them on its own
        extras, usual = len(kit.modules['HarbourExtra']), 1 if kit.has('Warehouse') or kit.has('Silo') else 0
        for index in range(wide):
            y = index * 1200.0
            for back in range(4):
                put('Quay', -2600.0 * back, y, top)
            if index % 6 == min(2, wide - 1):
                put('CraneBig', 0.0, y, top)
            elif index % 6 == 5 or index == 0:
                put('CraneSmall', -60.0, y, top)
            if index % 2 == 0:
                put('Lamp', -140.0, y + 560.0, top, 2)
            if index % 5 != 4:
                put('Containers', -2350.0, y, top)
            turn = (index // 4 + seed) % (extras + usual) if extras else 0
            if (index % 4 == 1 or wide < 2) and turn < extras:
                put('HarbourExtra', -4600.0, y + 300.0, top, 0, (turn + 0.5) / extras)
            elif index % 4 == 1 or wide < 2:
                put('Silo' if index % 8 == 5 and kit.has('Silo') or not kit.has('Warehouse') else 'Warehouse', -4600.0, y + 300.0, top)
            if index % 4 == min(3, wide - 1):
                put('Tank', -7600.0, y, top)
        for index in range(3):
            put('Pier', index * 600.0, (wide - 1) * 1200.0, top)
        side = wide * 1200.0 + 2000.0
    for slot in STRUCTURES:
        if slot.startswith('Landmark') and kit.has(slot):
            put(slot, 900.0, side, 0.0)
            side += 3500.0
    for slot in ('TowerGlass', 'TowerOffice', 'TowerFlats'):
        if kit.has(slot) or kit.has(slot + 'Top'):
            for index in range(floors if kit.has(slot) else 0):
                put(slot, 0.0, side, index * 1400.0)
            put(slot + 'Top', 0.0, side, floors * 1400.0 if kit.has(slot) else 0.0)
            side += 4000.0
    for slot in _BOATS:
        if kit.has(slot):
            put(slot, 0.0, side, 0.0)
            side += 900.0
    return out


def build_structures(kit, wide, floors, seed):
    """[(module, x, y, z, quarter turns)]"""
    return [(pick_module(kit, slot, pick), x, y, z, turn) for slot, x, y, z, turn, pick in layout_structures(kit, wide, floors, seed)]


def turned(x, y, turn):
    return x * _COS[turn] - y * _SIN[turn], x * _SIN[turn] + y * _COS[turn]


def half_size(house):
    """Half of the ground a house needs, into its depth and along its front."""
    return house.deep * house.width * 0.5 + 60.0, house.wide * house.width * 0.5 + 60.0


# Quays: walls along the line between land and water, paving behind them

QUAY_DEPTH = 1600.0
QUAY_REACH = 3000.0
QUAY_STRIP = 100.0
QUAY_CORNER = 0.4363


def _turn(before, here, after):
    in_x, in_y, out_x, out_y = here[0] - before[0], here[1] - before[1], after[0] - here[0], after[1] - here[1]
    return math.atan2(in_x * out_y - in_y * out_x, in_x * out_x + in_y * out_y)


def _way(a, b):
    return math.hypot(b[0] - a[0], b[1] - a[1])


def _bend(points, index, closed):
    last = len(points) - 1
    if 0 < index < last:
        return _turn(points[index - 1], points[index], points[index + 1])
    return _turn(points[last - 1], points[0], points[1]) if closed else 0.0


def _quay_depth(low, high):
    if low >= QUAY_REACH * 2.0:
        return QUAY_DEPTH
    return max(low * 0.5 + 10.0, min(high * 0.5 + 10.0 if high < QUAY_REACH * 2.0 else QUAY_DEPTH, low + 30.0))


def layout_quay(kit, points, seed, room=None, closed=False, ends=(False, False)):
    """[(slot, x, y, z, yaw, scale along the wall, scale into the depth, pick)]. Walking along the points the water lies at (dy, -dx).

    room(place, direction): free land in cm behind a place on the shore. ends: at which end a wall runs back into the land.
    """
    out, last = [], len(points) - 1
    if last < 1:
        return out
    nodes, start = [points[0]], 0
    while start < last:
        end = start + 1
        length = _way(points[start], points[end])
        while end < last and abs(_bend(points, end, closed)) <= QUAY_CORNER:
            length += _way(points[end], points[end + 1])
            end += 1
        count, at, passed = max(1, int(math.floor(length / kit.width + 0.5))), start, 0.0
        for index in range(1, count):
            wanted, here = length * index / count, _way(points[at], points[at + 1])
            while at + 1 < end and passed + here < wanted:
                passed += here
                at += 1
                here = _way(points[at], points[at + 1])
            a, b = points[at], points[at + 1]
            part = min(max((wanted - passed) / max(here, 1e-6), 0.0), 1.0)
            nodes.append((a[0] + (b[0] - a[0]) * part, a[1] + (b[1] - a[1]) * part))
        nodes.append(points[end])
        start = end

    def put(slot, x, y, z, yaw, along, depth):
        out.append((slot, x, y, z, yaw, along, depth, hash01(len(out), seed, 23)))

    for index in range(len(nodes) - 1):
        a, b = nodes[index], nodes[index + 1]
        length = _way(a, b)
        if length < 1.0:
            continue
        tx, ty = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        yaw, x, y, along = math.atan2(-tx, ty), (a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5, length / kit.width
        before, after = _bend(nodes, index, closed), _bend(nodes, index + 1, closed)
        other = 0.75 < along < 1.3 and hash01(index, seed, 5) < 0.2
        put('QuayWallB' if other else 'QuayWall', x, y, kit.height, yaw, along, 1.0)
        if along > 0.6 and index % 3 == 1:
            put('QuayTop', x, y, kit.height, yaw, 1.0, 1.0)
        if abs(before) > QUAY_CORNER:
            put('QuayCorner', a[0], a[1], kit.height, yaw - before * 0.5, 1.0, 1.0)
        into, strips, free = (-ty, tx), max(1, int(math.ceil(length / QUAY_STRIP))), []
        for number in range(strips + 1):
            place = length * min(max(number / strips, 0.01), 0.99)
            here = min(QUAY_REACH * 2.0, room((a[0] + tx * place, a[1] + ty * place), into)) if room else QUAY_REACH * 2.0
            from_a = place * math.tan(3.14159265 - before) if before > 1.5708 else 1000.0
            from_b = (length - place) * math.tan(3.14159265 - after) if after > 1.5708 else 1000.0
            free.append(min([here] + [near for near in (from_a, from_b) if near < 150.0]))
        depths = [_quay_depth(min(free[number:number + 2]), max(free[number:number + 2])) for number in range(strips)]
        first = 0
        while first < strips:
            least, deep, after_it = depths[first], depths[first], first + 1
            while after_it < strips and max(deep, depths[after_it]) <= min(least, depths[after_it]) * 1.1:
                least, deep, after_it = min(least, depths[after_it]), max(deep, depths[after_it]), after_it + 1
            broad, middle = length * (after_it - first) / strips, length * (after_it + first) / strips * 0.5
            rows = max(1, int(math.ceil(deep / kit.width - 0.25)))
            row = deep / rows
            for number in range(rows):
                far, back = (number + 1) * row, number * row
                left = far * math.tan(min(-before, 1.5708) * 0.5) if before < 0.0 and first == 0 else 0.0
                right = far * math.tan(min(-after, 1.5708) * 0.5) if after < 0.0 and after_it == strips else 0.0
                shift = middle + (right - left) * 0.5
                put('QuayDeck', a[0] + tx * shift + into[0] * back, a[1] + ty * shift + into[1] * back, kit.height - 1.0 - index % 4, yaw, (broad + left + right) / kit.width, row / kit.width)
            first = after_it
        for at, side, deep, here in ((a, -1.0, depths[0], ends[0] and index == 0), (b, 1.0, depths[-1], ends[1] and index == len(nodes) - 2)):
            walls = max(1, int(math.floor(deep / kit.width + 0.5))) if here else 0
            for number in range(walls):
                back = (number + 0.5) * deep / walls
                put('QuayWall', at[0] + into[0] * back, at[1] + into[1] * back, kit.height, math.atan2(ty * side, tx * side), deep / walls / kit.width, 1.0)
            if here:
                put('QuayCorner', at[0], at[1], kit.height, math.atan2(ty * side - tx, tx * side + ty), 1.0, 1.0)
    return out


def sample_shore(width, wide):
    """A bay, a headland and a wall of so many modules between them. Its front looks to +X."""
    half, side = wide * width * 0.5, width * 3.0
    return [(-side, -half - side), (-side, -half), (0.0, -half), (0.0, half), (-side, half)]


def build_quay(kit, points, seed, room=None, closed=False, ends=(False, False)):
    """[(module, x, y, z, yaw, along, depth)]"""
    found = [(pick_module(kit, slot, pick), x, y, z, yaw, along, depth) for slot, x, y, z, yaw, along, depth, pick in layout_quay(kit, points, seed, room, closed, ends)]
    return [piece for piece in found if piece[0]]
