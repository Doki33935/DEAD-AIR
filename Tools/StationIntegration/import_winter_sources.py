"""Import the generated textures and computer audio into the UE 5.0.3 project."""
from pathlib import Path

import unreal as u


def import_source(tools, directory, file, destination, name):
    path = destination + '/' + name
    if not u.EditorAssetLibrary.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = str(directory / file)
        task.destination_path = destination
        task.destination_name = name
        task.automated = True
        tools.import_asset_tasks([task])
    asset = u.load_asset(path)
    assert asset, path
    return asset


def build():
    directory = Path(u.Paths.project_saved_dir()) / 'WinterPass' / 'Sources'
    tools = u.AssetToolsHelpers.get_asset_tools()
    for file, name in (
        ('WinterPanorama.png', 'T_WinterPanorama'),
        ('MouldedPlastic.png', 'T_MouldedPlastic'),
    ):
        asset = import_source(tools, directory, file, '/Game/RoomArt/Winter', name)
        asset.set_editor_property('compression_no_alpha', True)
        asset.set_editor_property('filter', u.TextureFilter.TF_TRILINEAR)
        assert u.EditorAssetLibrary.save_loaded_asset(asset)
    for photo_set in ('table', 'computer', 'radio'):
        roles = ('albedo', 'normal', 'roughness') if photo_set == 'radio' else ('albedo', 'normal')
        for role in roles:
            name = f'T_{photo_set.title()}{role.title()}'
            asset = import_source(tools, directory, f'{photo_set}_{role}.png', '/Game/RoomArt/ArtistFinish', name)
            asset.set_editor_property('srgb', role == 'albedo')
            asset.set_editor_property('compression_no_alpha', True)
            if role == 'normal':
                asset.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_NORMALMAP)
                asset.set_editor_property('flip_green_channel', True)
            elif role == 'roughness':
                asset.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_MASKS)
            assert u.EditorAssetLibrary.save_loaded_asset(asset)
    for name in ('MouseClick', 'PowerSwitch', 'ComputerLoop'):
        asset = import_source(tools, directory, name + '.wav', '/Game/Computer/Audio', 'SW_' + name)
        asset.set_editor_property('looping', name == 'ComputerLoop')
        assert u.EditorAssetLibrary.save_loaded_asset(asset)
    u.log('WINTER SOURCES IMPORTED')


build()
