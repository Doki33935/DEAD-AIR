"""Import original retro desk props, update scene instances, remove preview-shadow watermark."""
from pathlib import Path
import unreal as u
root=Path(__file__).parent/'SourceArt/RetroDesk';dest='/Game/RoomArt/RetroDesk'
tools=u.AssetToolsHelpers.get_asset_tools();lib=u.MaterialEditingLibrary
colors={'Ivory':(.55,.50,.38),'Keys':(.7,.65,.52),'Modifier':(.3,.29,.23),'Dark':(.06,.055,.045),'Cable':(.025,.02,.015),'Labels':(.05,.04,.03),'EraserPink':(.65,.28,.25),'Sleeve':(.7,.65,.55),'Bakelite':(.055,.043,.028)}
mats={}
for name,col in colors.items():
 m=u.load_asset(dest+'/M_'+name) or tools.create_asset('M_'+name,dest,u.Material,u.MaterialFactoryNew());lib.delete_all_material_expressions(m)
 c=lib.create_material_expression(m,u.MaterialExpressionConstant3Vector);c.set_editor_property('constant',u.LinearColor(*col,1));lib.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR)
 r=lib.create_material_expression(m,u.MaterialExpressionConstant);r.set_editor_property('r',.76);lib.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
 if name=='Labels':
  t=u.AssetImportTask();t.filename=str(root/'KeyLabels.png');t.destination_path=dest;t.destination_name='T_KeyLabels';t.automated=True;t.save=True
  if not u.load_asset(dest+'/T_KeyLabels'):tools.import_asset_tasks([t])
  s=lib.create_material_expression(m,u.MaterialExpressionTextureSample);s.texture=u.load_asset(dest+'/T_KeyLabels');m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED);lib.connect_material_property(s,'A',u.MaterialProperty.MP_OPACITY_MASK)
 lib.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m);mats[name]=m
meshes={}
for name in ['KeyboardRetro','MouseRetro','Eraser']:
 mesh=u.load_asset(dest+'/'+name)
 if not mesh:
  t=u.AssetImportTask();t.filename=str(root/(name+'.obj'));t.destination_path=dest;t.destination_name=name;t.automated=True;t.save=True
  o=u.FbxImportUI();o.automated_import_should_detect_type=False;o.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;o.import_mesh=True;o.import_materials=False;o.import_textures=False;o.static_mesh_import_data.combine_meshes=True;o.static_mesh_import_data.convert_scene=False;o.static_mesh_import_data.auto_generate_collision=True;t.options=o;tools.import_asset_tasks([t]);mesh=u.load_asset(dest+'/'+name)
 assert mesh,name
 for i,s in enumerate(mesh.static_materials):
  slot=str(s.material_slot_name);u.log('RETRO SLOT '+name+' '+slot)
  mesh.set_material(i,mats.get(slot,mats['Ivory']))
 u.EditorAssetLibrary.save_loaded_asset(mesh);meshes[name]=mesh
for map_path in ['/Game/StationIntegration/StationIntegrationMap','/Game/RoomIntegration/RoomIntegrationMap']:
 world=u.EditorLoadingAndSavingUtils.load_map(map_path)
 for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
  if isinstance(a,u.StaticMeshActor):
   c=a.static_mesh_component;name=c.static_mesh.get_name() if c.static_mesh else ''
   if name in ['SM_KeyboardCC0','KeyboardRetro']:
    c.set_static_mesh(meshes['KeyboardRetro']);c.set_editor_property('override_materials',[]);a.set_actor_location(u.Vector(493,315,89.68),False,True);a.set_actor_rotation(u.Rotator(),False)
   if name in ['SM_Med_PC_Mouse','MouseRetro']:
    c.set_static_mesh(meshes['MouseRetro']);c.set_editor_property('override_materials',[]);a.set_actor_location(u.Vector(494,344,89.68),False,True);a.set_actor_rotation(u.Rotator(),False)
  if a.get_class().get_name()=='BP_RadioIntegrated_C':
   for c in a.get_components_by_class(u.StaticMeshComponent):
    if c.get_name() in ['Radio_Frequency','Radio_Gain','Radio_Volume']:
     for i in range(c.get_num_materials()):c.set_material(i,mats['Bakelite'])
  for light in a.get_components_by_class(u.LightComponentBase):light.set_mobility(u.ComponentMobility.MOVABLE)
 world.get_world_settings().set_editor_property('force_no_precomputed_lighting',True)
 assert u.EditorLoadingAndSavingUtils.save_map(world,map_path)
u.log('RETRO DESK IMPORT COMPLETE')
