"""UE 5.0.3 editor-only: portrait paper and full CRT/power-button framing."""
import unreal as u
import json
from pathlib import Path

for map_path in ['/Game/StationIntegration/StationIntegrationMap','/Game/RoomIntegration/RoomIntegrationMap']:
    world = u.EditorLoadingAndSavingUtils.load_map(map_path)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
    monitor = next(a for a in actors if a.get_class().get_name() == 'BP_Monitor_C')
    pad = next(a for a in actors if a.get_class().get_name() == 'BP_NotebookInstrument_C')
    def comp(actor, cls, name):
        return next(c for c in actor.get_components_by_class(cls) if c.get_name() == name)
    view = comp(monitor, u.ChildActorComponent, 'InteractionView')
    eye = u.Vector(425, 316.55, 119)
    view.set_world_location_and_rotation(eye, u.MathLibrary.find_look_at_rotation(eye, u.Vector(503,316.55,118)), False, False)
    paper = comp(pad, u.WidgetComponent, 'PaperWidget')
    base = comp(pad, u.StaticMeshComponent, 'Base')
    # Rotate the paper model about the drawing surface, keeping the instrument camera fixed.
    # A tag makes rerunning the authoring tool idempotent.
    base.set_world_location(u.Vector(467.36,355.36,90.753754),False,False)
    base.set_world_rotation(u.Rotator(pitch=0,yaw=183,roll=0),False,False)
    note_view=comp(pad,u.ChildActorComponent,'InteractionView')
    note_eye=u.Vector(425,345,133)
    note_view.set_world_location_and_rotation(note_eye,u.MathLibrary.find_look_at_rotation(note_eye,paper.get_world_location()),False,False)
    paper.set_draw_size(u.Vector2D(720,1000))
    paper.set_background_color(u.LinearColor(0,0,0,0))
    paper.set_editor_property('blend_mode',u.WidgetBlendMode.TRANSPARENT)
    paper.request_render_update()
    assert paper.get_draw_size().x == 720
    
    assert u.EditorLoadingAndSavingUtils.save_map(world,map_path)
u.log('TERMINAL LAYOUT POLISH COMPLETE')
