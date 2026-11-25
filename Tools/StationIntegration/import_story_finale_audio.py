"""Import prepared final-act assets using the UE 5.0 editor."""
from pathlib import Path

import unreal as ue

source = Path(ue.Paths.project_saved_dir()) / 'StoryFinale' / 'Audio'
folder = '/Game/Story/Audio'
for path in sorted(source.glob('*.wav')):
    request = ue.AssetImportTask()
    request.filename = str(path)
    request.destination_path = folder
    request.destination_name = 'SW_' + path.stem
    request.automated = True
    request.replace_existing = True
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([request])
    sound = ue.load_asset(f'{folder}/SW_{path.stem}')
    assert sound, path.name
    sound.set_editor_property('looping', False)
    sound.set_editor_property('virtualization_mode', ue.VirtualizationMode.PLAY_WHEN_SILENT)
    assert ue.EditorAssetLibrary.save_loaded_asset(sound, False)
    ue.log(f'FINALE AUDIO {path.stem} {sound.get_editor_property("duration"):.3f} s')
