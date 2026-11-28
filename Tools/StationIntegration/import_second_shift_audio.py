"""Import the prepared reserve call and TX speech for the second shift."""
from pathlib import Path
import unreal as u

folder = '/Game/Story/Audio'
night_mix = '-NightMixOnly' in u.SystemLibrary.get_command_line()
source = Path(u.Paths.project_saved_dir()) / ('StationPlayerFeedback' if night_mix else 'SecondShift') / 'Audio'
names = ('NightTX', 'NightTXReverse') if night_mix else (
    'ControlTapeReverse', 'BaseReserve', 'NightTX', 'NightTXReverse', 'ThoughtTX')
for name in names:
    task = u.AssetImportTask()
    task.filename = str(source / f'{name}.wav')
    task.destination_path = folder
    task.destination_name = 'SW_' + name
    task.automated = True
    task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = u.load_asset(f'{folder}/SW_{name}')
    assert sound, name
    sound.set_editor_property('looping', name == 'BaseReserve')
    sound.set_editor_property('virtualization_mode', u.VirtualizationMode.PLAY_WHEN_SILENT)
    assert u.EditorAssetLibrary.save_loaded_asset(sound, False)
    u.log(f'SECOND SHIFT AUDIO {name} {sound.get_editor_property("duration"):.3f} s')
