"""Reimport the normal and reversed T1 mixes in UE 5.0.3."""
from pathlib import Path
import unreal as u

audio = Path(u.Paths.project_saved_dir()) / 'StationRevision' / 'Audio'
for name in ('TapeT1Forward', 'TapeT1Reverse'):
    task = u.AssetImportTask()
    task.filename = str(audio / f'{name}.wav')
    task.destination_path = '/Game/Story/Audio'
    task.destination_name = 'SW_' + name
    task.automated = True
    task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = u.load_asset(f'/Game/Story/Audio/SW_{name}')
    assert asset and u.EditorAssetLibrary.save_loaded_asset(asset, False), name
    u.log(f'T1 MIX {name} {asset.get_editor_property("duration"):.3f} s')
