"""UE 5.0.3 editor checks for native texture decoding and room proportions."""
import json
import os
import unreal as u

root = os.path.join(u.Paths.project_saved_dir(), 'RoomImport')
data = json.load(open(os.path.join(root, 'room-assets.json'), encoding='utf-8'))
checks = 0


def expect(value, message):
    global checks
    assert value, message
    checks += 1
    u.log('ROOM ASSET VERIFY PASS: ' + message)


decoded = 0
for row in data['textures']:
    if row['source'].startswith('/Game/Fab/Battery_Backup_UPS/'):
        continue  # Removed tower has no live references; checked in project-audit-report.
    if row.get('native_png_bgra'):
        texture = u.load_asset(row['source'])
        expect(texture is not None and u.EditorAssetLibrary.get_metadata_tag(texture, 'DeadAir.SourceDecode') == row['decoded_sha256'],
               'Native BGRA PNG decoded: ' + row['source'])
        decoded += 1
expect(decoded == 39, '39 remaining BGRA PNG textures retain corrected decoding; three tower textures were removed')

box = u.load_asset('/Game/RoomArt/Materials/M_MI_uewlfg2va_83d854')
base = u.MaterialEditingLibrary.get_material_property_input_node(box, u.MaterialProperty.MP_BASE_COLOR)
expect(base.get_editor_property('texture').get_name() == 'T_uewlfg2va_2K_B', 'Cardboard uses its scanned albedo')
metal = u.MaterialEditingLibrary.get_material_property_input_node(box, u.MaterialProperty.MP_METALLIC)
expect(metal.get_editor_property('r') == 0, 'Cardboard material is dielectric')

assert u.EditorLevelLibrary.load_level('/Game/StationIntegration/StationIntegrationMap')
actors = u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
deck = next(a for a in actors if a.get_class().get_name() == 'BP_TapeDeckIntegrated_C')
body = next(c for c in deck.get_components_by_class(u.StaticMeshComponent) if c.get_name() == 'Base_dec')
lo, hi = body.get_local_bounds()
expect(abs((hi.x - lo.x) * deck.get_actor_scale3d().x - 240 * .15434139966964722) < .01,
       'Deck case width matches the submitted UE5.4 placement')
expect(abs((hi.y - lo.y) * deck.get_actor_scale3d().y - 160 * .15434139966964722) < .01,
       'Deck case depth matches the submitted UE5.4 placement')

rig = next(a for a in actors if a.get_class().get_name() == 'BP_DeskWorkstationRig_C')
view = next(c for c in rig.get_components_by_class(u.ChildActorComponent) if c.get_name() == 'ViewCenter')
expect(abs(view.get_editor_property('relative_location').z - 112) < .01, 'Overview raised to a seated eye height of 137.31 cm')
expect(abs(view.get_editor_property('relative_rotation').pitch + 21) < .01, 'Neutral overview faces the working desk and its reachable paper area')

windows = 0
for actor in actors:
    if isinstance(actor, u.StaticMeshActor) and actor.static_mesh_component.static_mesh:
        c = actor.static_mesh_component
        if c.static_mesh.get_name() == 'SM_Оконная_Рама_Куб_191755':
            material = c.get_material(0)
            opacity = u.MaterialEditingLibrary.get_material_property_input_node(material, u.MaterialProperty.MP_OPACITY)
            expect(material.get_editor_property('blend_mode') == u.BlendMode.BLEND_TRANSLUCENT
                   and abs(opacity.get_editor_property('r') - .025) < .001, 'Window uses clear translucent glass')
            windows += 1
expect(windows == 2, 'Both window panes are transparent')
bulb = next(a for a in actors if a.get_actor_label() == 'ROOM — central dim bulb')
expect(abs(bulb.light_component.get_editor_property('intensity') - 6) < .01, 'Main room light is restored to 6 cd')
keyboard = [a for a in actors if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh
            and a.static_mesh_component.static_mesh.get_name() == 'KeyboardRetro']
expect(len(keyboard) == 1, 'One original retro keyboard is present')
kc, ke, _ = u.SystemLibrary.get_component_bounds(keyboard[0].static_mesh_component)
expect(abs(ke.y * 2 - 43) < .1, 'Keyboard retains a real 43 cm office width')
monitor = next(a for a in actors if a.get_class().get_name() == 'BP_Monitor_C')
monitor_body = next(c for c in monitor.get_components_by_class(u.StaticMeshComponent) if c.static_mesh and c.static_mesh.get_name() == 'SM_television_2_32fe98')
mc, me, _ = u.SystemLibrary.get_component_bounds(monitor_body)
expect(keyboard[0].get_actor_location().x + 8.5 < mc.x - me.x and abs(kc.y - mc.y) < 3, '17 cm keyboard case stays in front of monitor; cable extends behind the case')
tiny = next(a for a in actors if a.get_actor_label() == 'ROOM — tiny desk lamp')
expect(abs(tiny.light_component.get_editor_property('intensity') - .58) < .01, 'Desk lamp is a local .58 cd light')
dc, de, _ = u.SystemLibrary.get_component_bounds(body)
expect(abs(dc.x - 414) < .1 and abs(dc.y - 402) < .1, 'Deck moved onto the free part of the desk')
dishes = [a for a in actors if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh
          and a.static_mesh_component.static_mesh.get_name() == 'SM_WinterDish']
expect(len(dishes) == 1 and abs(dishes[0].get_actor_scale3d().x - 13.7) < .01, 'One enlarged Yarik dish stands behind the pass')
mountains = [a for a in actors if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh
             and a.static_mesh_component.static_mesh.get_name() == 'SM_Terrain005']
expect(len(mountains) == 1, 'The supplied Terrain 005 geometry is installed in the scene')
expect(tiny.light_component.get_editor_property('use_temperature') and abs(tiny.light_component.get_editor_property('temperature') - 2900) < 1, 'Desk task light uses a warm 2900 K temperature')
u.log('ROOM ASSET VERIFY COMPLETE: %d checks, 0 failures' % checks)
