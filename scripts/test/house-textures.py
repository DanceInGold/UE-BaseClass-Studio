"""Runs textures.py of the plugin with a stand-in for the module unreal. Arguments: folder of the package, folder of an Unreal project."""
import json
import os
import sys
import types

sys.dont_write_bytecode = True
calls, dialogs, playing, known = [], [], [False], set()


class Slow(object):
    def __init__(self, *_args):
        pass

    def __enter__(self):
        return self

    def __exit__(self, *_rest):
        return False

    def make_dialog(self, _cancel):
        pass

    def enter_progress_frame(self, _amount, _text=''):
        pass


class Editor(object):
    @staticmethod
    def build_surface_textures(*args):
        calls.append(args)
        known.update(args[6] + '/' + name for name in args[7:9])
        return [path for path in args[0] if 'Kaputt' in path]

    @staticmethod
    def build_surface_list(pixels, width, height, folder, name):
        assert len(pixels) == width * height * 4 and all(0 <= value <= 255 for value in pixels)
        known.add(folder + '/' + name)
        calls[-1] += (pixels,)


unreal = types.ModuleType('unreal')
unreal.__getattr__ = lambda name: None
unreal.log = unreal.log_warning = unreal.log_error = lambda _text: None
unreal.Paths = types.SimpleNamespace(project_dir=lambda: sys.argv[2], convert_relative_path_to_full=lambda path: path)
unreal.ScopedSlowTask, unreal.BcsLivingWorldEditorLibrary = Slow, Editor
unreal.EditorAssetLibrary = types.SimpleNamespace(does_asset_exist=lambda path: path in known, save_directory=lambda *_args, **_named: True)
unreal.EditorDialog = types.SimpleNamespace(show_message=lambda _title, text, _type: dialogs.append(text))
unreal.AppMsgType = types.SimpleNamespace(OK=0)
unreal.SystemLibrary = types.SimpleNamespace(launch_url=lambda url: calls.append(url))
unreal.PropertyAccessChangeNotifyMode = types.SimpleNamespace(NEVER=0)
sys.modules['unreal'] = unreal
sys.path.insert(0, os.path.dirname(sys.argv[1]))
from bcs_living_world import build, textures  # noqa: E402

build.PLUGIN = os.path.join(sys.argv[2], 'Plugin')
if len(sys.argv) > 3:
    print(json.dumps({'surfaces': textures.SURFACES, 'regions': textures.REGIONS, 'width': textures.WIDTH, 'listed': textures.LISTED}))
    sys.exit()


def put(*parts):
    path = os.path.join(textures.source(), *parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as file:
        file.write(b'picture')


def pick(pixels, surface, region):
    """What hlsl/surface.hlsl finds: [(set, size in m, dyed)]"""
    def at(x, y):
        start = (y * textures.WIDTH + x) * 4
        blue, green, red, _alpha = pixels[start:start + 4]
        return red, green, blue
    low, high, count = at(textures.SURFACES[surface], region)
    found = []
    for index in range(low + high * 256, low + high * 256 + count):
        number = at(index % 64, 17 + index // 64)[0]
        red, green, blue = at(number, 16)
        found.append((number, (red + green * 256) / 100.0, blue == 1))
    return found


# Without own textures the materials still get their assets, once
assert textures.run() == [] and calls[-1][0] == [] and not textures.missing()
assert not any(calls[-1][-1][at] for at in range(len(calls[-1][-1])) if at % 4 != 3)
textures.run()
assert len(calls) == 1

put('Backstein', 'Nordeuropa', 'Klinker_BaseColor.png')
put('Backstein', 'Nordeuropa', 'Klinker_Normal.png')
put('Backstein', 'Nordeuropa', 'Klinker_Roughness.png')
put('Backstein', 'Nordeuropa', 'Klinker_Metallic.png')
put('Backstein', 'Bricks075A_1K-PNG_Color.png')
put('Backstein', 'Bricks075A_1K-PNG_NormalGL.png')
put('Backstein', 'Bricks075A_1K-PNG_AmbientOcclusion.png')
put('putz', 'Alt_Bunt_1.5m_diff_2k.jpg')
put('putz', 'Alt_Bunt_1.5m_nor_gl_2k.jpg')
put('putz', 'Alt_Bunt_1.5m_rough_2k.jpg')

# Waits until copying is over and the game has ended
watch = textures.Watch(lambda: playing[0])
watch.tick(9.0)
assert len(calls) == 1
playing[0] = True
watch.tick(9.0)
assert len(calls) == 1
playing[0] = False
watch.tick(9.0)
watch.tick(9.0)
assert len(calls) == 2 and not dialogs, (len(calls), dialogs)
colors, normals, rough, metal, up, size, *_rest, pixels = calls[-1]
names = [os.path.basename(path) for path in colors]
assert names == ['Bricks075A_1K-PNG_Color.png', 'Klinker_BaseColor.png', 'Alt_Bunt_1.5m_diff_2k.jpg'], names
assert up == [True, False, True] and size == 2048, up
assert [bool(path) for path in normals] == [True, True, True] and [bool(path) for path in rough] == [False, True, True] and [bool(path) for path in metal] == [False, True, False]
assert pick(pixels, 'Backstein', 0) == [(0, 2.0, False), (1, 2.0, False)], pick(pixels, 'Backstein', 0)
assert pick(pixels, 'Backstein', 4) == [(0, 2.0, False)] and pick(pixels, 'Backstein', 8) == [(0, 2.0, False)]
assert pick(pixels, 'Putz', 7) == [(2, 1.5, True)] and pick(pixels, 'Schiefer', 0) == []

# What does not fit is said, the rest works
put('Bachstein', 'X_BaseColor.png')
put('Beton', 'Hamburg', 'X_BaseColor.png')
put('Beton', 'Unklar.png')
put('Beton', 'Glatt_Normal.png')
put('Beton', 'Kaputt_BaseColor.png')
problems = textures.run()
assert len(problems) == 5 and len(dialogs) == 1, problems
for part in ('Bachstein: Diese Oberfläche', 'Beton/Hamburg: Diese Region', 'Beton/Unklar.png: Am Namen', 'Beton/Glatt: Es fehlt BaseColor', 'Bild lässt sich nicht lesen'):
    assert any(part in problem for problem in problems), (part, problems)

# As many sets as there is room for
for number in range(80):
    put('Schiefer', textures.REGIONS[number % 8], 'S{:02d}_BaseColor.png'.format(number))
assert any('Mehr als 64' in problem for problem in textures.run()) and len(calls[-1][0]) == 64 and calls[-1][5] == 1024
assert len(pick(calls[-1][-1], 'Schiefer', 0)) == 10

textures.open_folder()
assert calls[-1].startswith('file:///') and os.path.isfile(os.path.join(textures.source(), 'LIESMICH.txt')) and os.path.isdir(os.path.join(textures.source(), 'Dachziegel'))
print('BCS_OK')
