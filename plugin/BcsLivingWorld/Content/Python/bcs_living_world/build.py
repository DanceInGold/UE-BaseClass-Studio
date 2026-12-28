"""Builds textures, materials and models. Only what changed since the last time, so a normal start costs nothing."""
import hashlib
import json
import os

import unreal

from . import materials

ROOT = '/BcsLivingWorld/Generated'
FOLDERS = {'textures': ROOT + '/Textures', 'materials': ROOT + '/Materials', 'models': ROOT + '/Meshes'}
HERE = os.path.dirname(os.path.abspath(__file__))
PLUGIN = os.path.normpath(os.path.join(HERE, '..', '..', '..'))


def _hash(paths):
    result = hashlib.sha256()
    for path in sorted(paths):
        with open(path, 'rb') as file:
            result.update(file.read())
    return result.hexdigest()[:16]


def _wanted():
    resources = os.path.join(PLUGIN, 'Resources')
    hlsl = os.path.join(HERE, 'hlsl')
    return {
        'textures': _hash([os.path.join(resources, 'textures.bin')]),
        'materials': _hash([os.path.join(HERE, 'materials.py')] + [os.path.join(hlsl, name) for name in os.listdir(hlsl)]),
        'models': _hash([os.path.join(resources, 'models.bin')]),
    }


def _stamp_path():
    return os.path.join(PLUGIN, 'Content', 'Generated', 'built.json')


def read_stamp():
    try:
        with open(_stamp_path(), 'r', encoding='utf-8') as file:
            return json.load(file)
    except (OSError, ValueError):
        return {}


def write_stamp(parts):
    """Notes what is up to date now, by part."""
    stamp = read_stamp()
    stamp.update(parts)
    os.makedirs(os.path.dirname(_stamp_path()), exist_ok=True)
    with open(_stamp_path(), 'w', encoding='utf-8') as file:
        json.dump(stamp, file, indent=1)


def tell(text):
    """A window with something that only Claude can repair."""
    unreal.log_error('BCS Living World: not everything could be built:\n' + text)
    unreal.EditorDialog.show_message('Lebendige Welt', 'Nicht alles konnte gebaut werden. Bitte diesen Text an Claude schicken:\n\n' + text[:3000], unreal.AppMsgType.OK)


def once_more(names):
    """Builds materials the other way after the log said that they do not compile."""
    unreal.log_warning('BCS Living World: builds again in another way: ' + ', '.join(names))
    for name, maker in materials.MAKERS:
        if name in names:
            materials.make(name, maker, FOLDERS['materials'], FOLDERS['textures'], (1,))
    unreal.EditorAssetLibrary.save_directory(FOLDERS['materials'], only_if_is_dirty=True, recursive=True)


def _chunks(items, size):
    items = list(items)
    return [items[i:i + size] for i in range(0, len(items), size)]


def _clean(folder, names):
    """Takes away what an older version built and nothing needs any more. The folder only holds what this file has made."""
    for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=False, include_folder=False):
        name = path.rsplit('/', 1)[-1].split('.')[0]
        if name.startswith(('M_LW_', 'SM_LW_', 'T_LW_')) and name not in names and unreal.EditorAssetLibrary.delete_asset(path):
            unreal.log('BCS Living World: {} is not needed any more'.format(name))


def run(force=False):
    """Returns a list of problems, empty if everything worked."""
    library = unreal.BcsLivingWorldEditorLibrary
    wanted = _wanted()
    done = {} if force else read_stamp()
    # New textures also need new materials, new materials do not need new models
    todo = [part for part in ('textures', 'materials', 'models') if done.get(part) != wanted[part]]
    if not todo:
        unreal.log('BCS Living World: all assets are up to date.')
        return []
    problems = []
    # The materials of the houses need them, even if there are none yet
    from . import textures as surfaces
    surfaces.run()
    textures = _chunks(library.get_texture_names(), 1) if 'textures' in todo else []
    makers = materials.MAKERS if 'materials' in todo else []
    models = _chunks(library.get_model_names(), 12) if 'models' in todo else []
    if 'textures' in todo and not textures:
        problems.append('Resources/textures.bin')
    if 'models' in todo and not models:
        problems.append('Resources/models.bin')
    work = len(textures) + len(makers) + len(models) * 3 + 2
    with unreal.ScopedSlowTask(work, 'Lebendige Welt wird aufgebaut (nur beim ersten Mal)') as task:
        task.make_dialog(False)
        for names in textures:
            task.enter_progress_frame(1, 'Lebendige Welt: Textur {}'.format(names[0]))
            if not library.build_textures(names, FOLDERS['textures']):
                problems.append(names[0])
        for name, maker in makers:
            task.enter_progress_frame(1, 'Lebendige Welt: Material {}'.format(name))
            problems += materials.make(name, maker, FOLDERS['materials'], FOLDERS['textures'])
        for names in models:
            task.enter_progress_frame(3, 'Lebendige Welt: Modelle ab {}'.format(names[0]))
            built = library.build_models(names, FOLDERS['models'], FOLDERS['materials'])
            if len(built) != len(names):
                problems.append('{} ...'.format(names[0]))
        library.finish()
        # Models before the materials they use. An empty list would mean that something went wrong
        for part, names in (('models', library.get_model_names()), ('materials', [name for name, _maker in materials.MAKERS]), ('textures', library.get_texture_names())):
            if names and not problems:
                _clean(FOLDERS[part], {str(name) for name in names})
        task.enter_progress_frame(2, 'Lebendige Welt: Speichern')
        unreal.EditorAssetLibrary.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
    if problems:
        tell('\n'.join(problems))
    # Also after a problem: the next start shall not try the same again. The menu entry does.
    write_stamp({part: wanted[part] for part in todo})
    unreal.log('BCS Living World: ready. Press Play, F10 opens the panel.')
    return problems
