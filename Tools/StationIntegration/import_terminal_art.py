import unreal as u
from pathlib import Path
root=Path(u.Paths.project_dir()).parent/'Tools/StationIntegration/TerminalArt'
for source,name in [('Mail_icon.png','Mail_icon'),('Journal_icon.png','Journal_icon'),('Notes_icon.png','Records_icon')]:
 task=u.AssetImportTask();task.filename=str(root/source);task.destination_path='/Game/Computer/Art';task.destination_name=name;task.automated=True;task.replace_existing=False;task.save=True
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
 tex=u.load_asset('/Game/Computer/Art/'+name);assert tex
 tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON);tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS);u.EditorAssetLibrary.save_loaded_asset(tex)
u.log('TERMINAL ART IMPORT COMPLETE')
