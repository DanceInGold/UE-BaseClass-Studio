"""Finds, makes and imports assets below /Game. For kits.py and paint.py."""
import unreal


def load(path):
    library = unreal.EditorAssetLibrary
    return library.load_asset(path) if library.does_asset_exist(path) else None


def create(name, folder, kind, factory):
    return load(folder + '/' + name) or unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, kind, factory)


def import_texture(path, name, folder, srgb, compression, flip_green=False):
    """None if Unreal does not take the picture."""
    task = unreal.AssetImportTask()
    for prop, value in (('filename', path), ('destination_path', folder), ('destination_name', name), ('automated', True), ('replace_existing', True), ('save', False)):
        task.set_editor_property(prop, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = load(folder + '/' + name)
    if texture:
        texture.set_editor_property('compression_settings', getattr(unreal.TextureCompressionSettings, compression))
        texture.set_editor_property('srgb', srgb)
        texture.set_editor_property('flip_green_channel', flip_green)
    return texture
