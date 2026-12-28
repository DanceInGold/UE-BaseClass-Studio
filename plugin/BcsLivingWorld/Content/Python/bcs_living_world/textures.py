"""Own textures for the surfaces of the houses: every surface and region can have several sets, every house picks one of those that fit.

They lie as pictures in <project>/BuildingKits/Textures/<surface>/ for all regions, or in <surface>/<region>/ for one. A set is all files
with the same beginning: Klinker_BaseColor.png, Klinker_Normal.png, Klinker_Roughness.png, Klinker_Metallic.png.

All sets together become two texture arrays and a small list, which hlsl/surface.hlsl reads. So the materials never have to be built again.
Surfaces without a set are calculated as before.
"""
import hashlib
import os
import re

import unreal

from . import build

FOLDER = 'Textures'
COLORS, DETAILS, LIST = 'TA_LW_SurfaceColor', 'TA_LW_SurfaceDetail', 'TL_LW_SurfaceList'
# Name of the folder: number of the surface in hlsl/building.hlsl (KIND in scripts/living-world/mesh.mjs)
SURFACES = {
    'Putz': 0, 'Backstein': 1, 'Naturstein': 2, 'Holzbretter': 3, 'DunklesHolz': 4, 'Zierleiste': 6, 'Dachziegel': 7, 'Schiefer': 8, 'Blech': 9, 'Beton': 10,
    'Flachdach': 11, 'GlasierteZiegel': 13, 'Lackholz': 18, 'Sockelstein': 20, 'Weiss': 22, 'Kupfer': 24,
}
# In the order of EStyle in TownPlanner.h
REGIONS = ['Nordeuropa', 'England', 'Mittelmeer', 'Skandinavien', 'Ostasien', 'Orient', 'Tropen', 'Amerika']
ENDINGS = ('.png', '.jpg', '.jpeg', '.tga', '.bmp')
# How the usual sources call their maps
MAPS = {
    'color': ('basecolor', 'color', 'colour', 'albedo', 'diffuse', 'diff', 'col'),
    'normal': ('normal', 'normaldx', 'normalgl', 'nor', 'nrm'),
    'roughness': ('roughness', 'rough'),
    'metallic': ('metallic', 'metalness', 'metal'),
}
KIND_OF = {word: key for key, words in MAPS.items() for word in words}
SKIPPED = ('ambientocclusion', 'ao', 'displacement', 'disp', 'height', 'bump', 'specular', 'opacity', 'preview')
MOST = 64
# Up to this many sets every picture may have 2048 pixels, with more of them 1024. That keeps the memory of the graphics card below 200 MB
FINE = 12
WIDTH = 64
HEIGHT = 32
LISTED = 17
STEP = 3.0

README = '''Eigene Texturen für die Häuser der lebendigen Welt
==================================================

Lege die Bilder in den Ordner der Oberfläche. Dann gelten sie überall:
    Backstein/Klinker_BaseColor.png
    Backstein/Klinker_Normal.png
    Backstein/Klinker_Roughness.png
    Backstein/Klinker_Metallic.png

Nur für eine Region: in einen Unterordner mit ihrem Namen:
    Backstein/Nordeuropa/Klinker_BaseColor.png

Regionen: {regions}

Mehrere Sätze im selben Ordner: Jedes Haus sucht sich einen davon aus. Was in keinem Ordner liegt, rechnet das Spiel wie bisher.

- Nur BaseColor muss sein. Die anderen drei dürfen fehlen.
- Formate: PNG, JPG, TGA, BMP. Namen wie bei ambientCG oder Poly Haven (Color, Diffuse, NormalGL, Metalness) gehen auch.
- Größe einer Kachel: ohne Angabe 2 m. Sonst in den Namen: Klinker_3m_BaseColor.png, Klinker_1.5m_BaseColor.png
- "Bunt" im Namen (Putz_Bunt_BaseColor.png): Das Haus färbt die Textur in seiner eigenen Farbe. Dafür die Textur hell und grau anlegen.
- Normal zählt wie in Unreal (DirectX). Endet der Name mit NormalGL, wird umgerechnet.
'''


def source():
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'BuildingKits', FOLDER)


def _files(folder):
    try:
        return sorted(name for name in os.listdir(folder) if name.lower().endswith(ENDINGS) and os.path.isfile(os.path.join(folder, name)))
    except OSError:
        return []


def _folders(folder):
    try:
        return sorted(name for name in os.listdir(folder) if os.path.isdir(os.path.join(folder, name)) and not name.startswith('.'))
    except OSError:
        return []


def _split(file):
    """(name of the set, which map or None, whether a normal map counts upwards)"""
    words = re.split(r'[_\-\s]+', os.path.splitext(file)[0])
    kind, up = None, False
    left = []
    for word in words:
        low = word.lower()
        if low in KIND_OF and kind is None and len(words) > 1:
            kind, up = KIND_OF[low], low == 'normalgl'
        elif low in SKIPPED:
            return '', 'skip', False
        elif low in ('gl', 'dx') and kind == 'normal':
            up = low == 'gl'
        else:
            left.append(word)
    return '_'.join(left), kind, up


def _number(name):
    """Size of a tile in metres from words like 3m or 1.5m."""
    for word in name.split('_'):
        found = re.match(r'^(\d{1,2}(?:[.,]\d{1,2})?)m$', word.lower())
        if found:
            return min(max(float(found.group(1).replace(',', '.')), 0.2), 12.0)
    return 2.0


def find(folder):
    """All sets as a list of dicts, and what is wrong with the rest."""
    sets, problems = [], []
    if not os.path.isdir(folder):
        return sets, problems
    surfaces, regions = {name.lower(): name for name in SURFACES}, {name.lower(): number for number, name in enumerate(REGIONS)}
    for place in _folders(folder):
        surface = surfaces.get(place.lower())
        if surface is None:
            problems.append('{}: Diese Oberfläche gibt es nicht. Es gibt: {}'.format(place, ', '.join(SURFACES)))
            continue
        for below in [''] + _folders(os.path.join(folder, place)):
            if below and below.lower() not in regions:
                problems.append('{}/{}: Diese Region gibt es nicht. Es gibt: {}'.format(place, below, ', '.join(REGIONS)))
                continue
            found, here = {}, os.path.join(folder, place, below)
            for file in _files(here):
                name, kind, up = _split(file)
                if kind == 'skip':
                    continue
                if kind is None:
                    problems.append('{}: Am Namen ist nicht zu erkennen, welche Textur das ist (BaseColor, Normal, Roughness, Metallic)'.format('/'.join(part for part in (place, below, file) if part)))
                    continue
                one = found.setdefault(name.lower(), {'name': '/'.join(part for part in (place, below, name) if part), 'surface': SURFACES[surface], 'region': regions[below.lower()] if below else -1, 'size': _number(name), 'dye': 'bunt' in name.lower().split('_'), 'up': False, 'files': {}})
                one['files'][kind] = os.path.join(here, file)
                one['up'] = one['up'] or up
            for one in found.values():
                if 'color' in one['files']:
                    sets.append(one)
                else:
                    problems.append('{}: Es fehlt BaseColor'.format(one['name']))
    if len(sets) > MOST:
        problems.append('Mehr als {} Sätze. Nicht benutzt: {}'.format(MOST, ', '.join(one['name'] for one in sets[MOST:])))
    return sets[:MOST], problems


def fitting(sets, surface, region):
    """Numbers of the sets for a surface in a region, those for all regions as well."""
    return [number for number, one in enumerate(sets) if one['surface'] == surface and one['region'] in (-1, region)]


def table(sets):
    """The list for the shader, 64 x 32 pixels of four bytes (blue, green, red, alpha).

    Row = region, column = surface: red and green the start in the list below, blue how many. Row 16: red and green the size of a tile in
    centimetres, blue whether the house dyes the set. From row 17 on: red the number of a set.
    """
    pixels = [0] * (WIDTH * HEIGHT * 4)

    def put(x, y, red, green=0, blue=0):
        at = (y * WIDTH + x) * 4
        pixels[at:at + 4] = [blue, green, red, 255]

    for number, one in enumerate(sets):
        size = int(round(one['size'] * 100.0))
        put(number, LISTED - 1, size % 256, size // 256, 1 if one['dye'] else 0)
    place, known = 0, {}
    # One row more for the style Modern, which is no region of its own
    for region in range(len(REGIONS) + 1):
        for surface in SURFACES.values():
            numbers = tuple(fitting(sets, surface, region))
            if not numbers:
                continue
            if numbers not in known:
                if place + len(numbers) > WIDTH * (HEIGHT - LISTED):
                    continue
                known[numbers] = place
                for number in numbers:
                    put(place % WIDTH, LISTED + place // WIDTH, number)
                    place += 1
            put(surface, region, known[numbers] % 256, known[numbers] // 256, len(numbers))
    return pixels


def fingerprint(folder):
    """Changes with every file. Only their dates, because it is asked again and again."""
    result = hashlib.sha256()
    for path, folders, names in os.walk(folder):
        folders.sort()
        for name in sorted(names):
            if name.lower().endswith(ENDINGS):
                try:
                    state = os.stat(os.path.join(path, name))
                except OSError:
                    continue
                result.update('{}|{}|{}\n'.format(os.path.relpath(os.path.join(path, name), folder), state.st_size, state.st_mtime_ns).encode('utf-8'))
    # A new version of this file or of the material reads them again
    with open(os.path.abspath(__file__), 'rb') as file:
        result.update(file.read())
    return result.hexdigest()[:16]


def missing():
    return [name for name in (COLORS, DETAILS, LIST) if not unreal.EditorAssetLibrary.does_asset_exist('{}/{}'.format(build.FOLDERS['textures'], name))]


def run(force=False):
    """Takes the pictures over if something has changed. Returns a list of problems."""
    folder = source()
    stamp = fingerprint(folder)
    if not force and not missing() and build.read_stamp().get('surfaces') == stamp:
        return []
    sets, problems = find(folder)
    library = unreal.BcsLivingWorldEditorLibrary
    with unreal.ScopedSlowTask(2, 'Texturen der Häuser ({} Sätze)'.format(len(sets))) as task:
        if sets:
            task.make_dialog(False)
        task.enter_progress_frame(1)
        maps = {key: [one['files'].get(key, '') for one in sets] for key in MAPS}
        trouble = library.build_surface_textures(maps['color'], maps['normal'], maps['roughness'], maps['metallic'], [one['up'] for one in sets], 2048 if len(sets) <= FINE else 1024, build.FOLDERS['textures'], COLORS, DETAILS)
        library.build_surface_list(table(sets), WIDTH, HEIGHT, build.FOLDERS['textures'], LIST)
        task.enter_progress_frame(1, 'Speichern')
        unreal.EditorAssetLibrary.save_directory(build.FOLDERS['textures'], only_if_is_dirty=True, recursive=True)
    problems += ['Bild lässt sich nicht lesen: {}'.format(os.path.relpath(str(path), folder)) for path in trouble]
    build.write_stamp({'surfaces': stamp})
    for one in sets:
        unreal.log('BCS house textures: {} ({:g} m{})'.format(one['name'], one['size'], ', dyed by the house' if one['dye'] else ''))
    if sets or problems:
        unreal.log('BCS house textures: {} sets are ready. While playing: bcs.Towns.Textures'.format(len(sets)))
    for problem in problems:
        unreal.log_error('BCS house textures: {}'.format(problem))
    if problems:
        unreal.EditorDialog.show_message('Texturen der Häuser', 'Nicht alle Texturen sind angekommen:\n\n' + '\n'.join(problems)[:3000], unreal.AppMsgType.OK)
    return problems


def open_folder():
    """For the menu: makes a folder for every surface with a text how it works, and shows them."""
    folder = source()
    for name in SURFACES:
        os.makedirs(os.path.join(folder, name), exist_ok=True)
    with open(os.path.join(folder, 'LIESMICH.txt'), 'w', encoding='utf-8') as file:
        file.write(README.format(regions=', '.join(REGIONS)))
    unreal.SystemLibrary.launch_url('file:///' + folder.replace('\\', '/').lstrip('/'))


class Watch(object):
    """Looks every few seconds whether pictures have changed. Copying has to be over, and while playing it waits."""

    def __init__(self, playing):
        self.playing, self.wait, self.last, self.done = playing, STEP, None, build.read_stamp().get('surfaces')

    def tick(self, delta):
        self.wait -= delta
        if self.wait > 0.0:
            return
        self.wait = STEP
        now = fingerprint(source())
        still, self.last = now == self.last, now
        if now == self.done or not still or self.playing():
            return
        self.done = now
        run()
