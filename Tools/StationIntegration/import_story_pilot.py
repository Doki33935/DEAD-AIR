"""Import the moon image and the prepared early-story audio into the game."""
from pathlib import Path
import unreal as u

root = Path(u.Paths.project_saved_dir()) / 'StoryPilot'
tools = u.AssetToolsHelpers.get_asset_tools()


def import_file(source, folder, name):
    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    tools.import_asset_tasks([task])
    result = u.load_asset(f'{folder}/{name}')
    assert result, source
    return result


moon = import_file(root / 'Moon.png', '/Game/RoomArt/Winter', 'T_WindowMoon')
moon.set_editor_property('srgb', True)
moon.set_editor_property('compression_no_alpha', False)
assert u.EditorAssetLibrary.save_loaded_asset(moon)
looping = {'BaseControl', 'BaseReceipt', 'ClimberSOS'}
for source in sorted((root / 'Audio').glob('*.wav')):
    sound = import_file(source, '/Game/Story/Audio', 'SW_' + source.stem)
    sound.set_editor_property('looping', source.stem in looping)
    assert u.EditorAssetLibrary.save_loaded_asset(sound)
    u.log(f'STORY SOUND SAVED {sound.get_name()} {sound.get_editor_property("duration"):.3f}s')
