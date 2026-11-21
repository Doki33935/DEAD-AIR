"""Import Yarik's radio UV/PBR finish. Editor only, preserve instrument controls/screens."""
import unreal as u
from pathlib import Path
tools=u.AssetToolsHelpers.get_asset_tools();lib=u.MaterialEditingLibrary
dest='/Game/Art/Radio/Finish'
source=Path(u.Paths.project_dir()).parent/'Tools/StationIntegration/SourceArt/RadioFinish'
textures={}
for role,file in [('Base','base.png'),('Normal','normal.png'),('Roughness','shade.png'),('Metallic','metall.png')]:
 t=u.AssetImportTask();t.filename=str(source/file);t.destination_path=dest;t.destination_name='T_Radio_'+role;t.automated=True;t.save=True
 if not u.load_asset(dest+'/'+t.destination_name): tools.import_asset_tasks([t])
 tex=u.load_asset(dest+'/'+t.destination_name);assert tex
 tex.set_editor_property('srgb',role=='Base')
 tex.set_editor_property('max_texture_size',2048)
 if role=='Normal':
  tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
  tex.set_editor_property('flip_green_channel',True)
 elif role!='Base':tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
 u.EditorAssetLibrary.save_loaded_asset(tex);textures[role]=tex
mat=u.load_asset(dest+'/M_RadioTextured') or tools.create_asset('M_RadioTextured',dest,u.Material,u.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
for role,prop in [('Base',u.MaterialProperty.MP_BASE_COLOR),('Normal',u.MaterialProperty.MP_NORMAL),('Roughness',u.MaterialProperty.MP_ROUGHNESS),('Metallic',u.MaterialProperty.MP_METALLIC)]:
 s=lib.create_material_expression(mat,u.MaterialExpressionTextureSample);s.texture=textures[role]
 s.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR if role=='Base' else u.MaterialSamplerType.SAMPLERTYPE_NORMAL if role=='Normal' else u.MaterialSamplerType.SAMPLERTYPE_MASKS
 assert lib.connect_material_property(s,'RGB' if role in ['Base','Normal'] else 'R',prop)
hover=lib.create_material_expression(mat,u.MaterialExpressionScalarParameter);hover.set_editor_property('parameter_name','InstrumentHover');hover.set_editor_property('default_value',0)
mul=lib.create_material_expression(mat,u.MaterialExpressionMultiply);mul.set_editor_property('const_b',.025)
lib.connect_material_expressions(hover,'',mul,'A');lib.connect_material_property(mul,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat);u.EditorAssetLibrary.save_loaded_asset(mat)
if not u.EditorAssetLibrary.does_directory_exist(dest+'/Mesh'):
 t=u.AssetImportTask();t.filename=str(source/'Radio.fbx');t.destination_path=dest+'/Mesh';t.automated=True;t.save=True
 options=u.FbxImportUI();options.automated_import_should_detect_type=False;options.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;options.import_mesh=True;options.import_materials=False;options.import_textures=False
 options.static_mesh_import_data.combine_meshes=False;options.static_mesh_import_data.auto_generate_collision=True;options.static_mesh_import_data.transform_vertex_to_absolute=True
 t.options=options;tools.import_asset_tasks([t])
meshes=[u.load_asset(p) for p in u.EditorAssetLibrary.list_assets(dest+'/Mesh')]
meshes=[m for m in meshes if isinstance(m,u.StaticMesh)]
assert meshes
def size(mesh):
 b=mesh.get_bounding_box();return b.max-b.min
body=max(meshes,key=lambda m:size(m).x*size(m).y*size(m).z)
for i in range(len(body.static_materials)):body.set_material(i,mat)
u.EditorAssetLibrary.save_loaded_asset(body)
for map_path in ['/Game/StationIntegration/StationIntegrationMap','/Game/RoomIntegration/RoomIntegrationMap']:
 world=u.EditorLoadingAndSavingUtils.load_map(map_path)
 actor=next(a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors() if a.get_class().get_name()=='BP_RadioIntegrated_C')
 c=next(c for c in actor.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='Radio_Body')
 oldcenter=u.SystemLibrary.get_component_bounds(c)[0];oldsize=size(c.static_mesh);oldscale=c.get_world_scale();newsize=size(body)
 c.set_static_mesh(body);c.set_world_scale3d(u.Vector(oldscale.x*oldsize.x/newsize.x,oldscale.y*oldsize.y/newsize.y,oldscale.z*oldsize.z/newsize.z))
 c.set_world_location(c.get_world_location()+oldcenter-u.SystemLibrary.get_component_bounds(c)[0],False,False)
 for i in range(c.get_num_materials()):c.set_material(i,mat)
 assert u.EditorLoadingAndSavingUtils.save_map(world,map_path)
u.log('RADIO FINISH COMPLETE '+body.get_path_name())
