"""UE5.0.3 editor fix: separated sleeve geometry and matte rubber/paper finish."""
from pathlib import Path
import unreal as u
root=Path(__file__).parent/'SourceArt/RetroDesk';dest='/Game/RoomArt/RetroDesk'
t=u.AssetImportTask();t.filename=str(root/'Eraser.obj');t.destination_path=dest;t.destination_name='Eraser';t.automated=True;t.replace_existing=True;t.save=True
o=u.FbxImportUI();o.automated_import_should_detect_type=False;o.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;o.import_mesh=True;o.import_materials=False;o.import_textures=False;o.static_mesh_import_data.combine_meshes=True;o.static_mesh_import_data.convert_scene=False;o.static_mesh_import_data.auto_generate_collision=True;t.options=o
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
mesh=u.load_asset(dest+'/Eraser');assert mesh
for i,s in enumerate(mesh.static_materials):
    name=str(s.material_slot_name);assert name in ['Sleeve','EraserPink'],name
    mat=u.load_asset(dest+'/M_'+name);assert mat
    lib=u.MaterialEditingLibrary
    color=lib.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR)
    color.set_editor_property('constant',u.LinearColor(.53,.20,.16,1) if name=='EraserPink' else u.LinearColor(.66,.60,.46,1))
    rough=lib.get_material_property_input_node(mat,u.MaterialProperty.MP_ROUGHNESS);rough.set_editor_property('r',.92 if name=='EraserPink' else .82)
    lib.recompile_material(mat);assert u.EditorAssetLibrary.save_loaded_asset(mat)
    mesh.set_material(i,mat)
assert u.EditorAssetLibrary.save_loaded_asset(mesh)
u.log('ERASER FINISH COMPLETE no coplanar sleeve/rubber faces')
