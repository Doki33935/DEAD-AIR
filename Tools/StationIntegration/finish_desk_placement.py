"""Adjust the existing lamp and pencil holder in each map independently."""
import unreal as u
for path in ['/Game/StationIntegration/StationIntegrationMap','/Game/RoomIntegration/RoomIntegrationMap']:
 world=u.EditorLoadingAndSavingUtils.load_map(path)
 actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
 def findmesh(name):
  return next(a for a in actors if isinstance(a,u.StaticMeshActor) and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name()==name)
 lamp=findmesh('SM_SM_yghlabs_tier_2_63a59e');target=u.Vector(435,440,90);delta=target-lamp.get_actor_location()
 lamp.set_actor_location(target,False,True)
 light=next(a for a in actors if a.get_actor_label()=='ROOM — tiny desk lamp');light.set_actor_location(light.get_actor_location()+delta,False,True)
 holder=findmesh('SM_pencil_holder');holder.set_actor_location(u.Vector(480,362,98.224),False,True)
 radio=next(a for a in actors if a.get_class().get_name()=='BP_RadioIntegrated_C')
 body=next(c for c in radio.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='Radio_Body')
 lc,le,_=u.SystemLibrary.get_component_bounds(lamp.static_mesh_component);rc,re,_=u.SystemLibrary.get_component_bounds(body)
 assert lc.x+le.x<rc.x-re.x,'Lamp envelope still intersects radio'
 u.log('DESK PLACEMENT '+path+' lamp gap X='+str((rc.x-re.x)-(lc.x+le.x)))
 assert u.EditorLoadingAndSavingUtils.save_map(world,path)
u.log('DESK PLACEMENT COMPLETE')
