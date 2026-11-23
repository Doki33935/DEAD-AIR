"""Apply the imported CC0 mountain, exterior composition and interior light in UE 5.0.3."""
from pathlib import Path

import unreal as u


ASSETS = '/Game/RoomArt/Winter/Terrain005'
MAPS = ('/Game/StationIntegration/StationIntegrationMap', '/Game/RoomIntegration/RoomIntegrationMap')
SOURCES = Path(u.Paths.project_saved_dir()) / 'MountainPass' / 'Sources'
RIDGES = (
    ('left pass', (7300, -2300, -460), 34, (1.48, 1.15, .94)),
    ('left outer spur', (3600, -8200, -580), -74, (1.26, 1.32, 1.10)),
    ('right pass', (-2050, 8100, -530), -54, (1.42, 1.23, 1.17)),
    ('right distant crest', (4300, 12100, -720), 72, (1.61, 1.25, 1.39)),
)


def import_asset(filename, name, options=None):
    path = f'{ASSETS}/{name}'
    if not u.EditorAssetLibrary.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = str(SOURCES / filename)
        task.destination_path = ASSETS
        task.destination_name = name
        task.automated = True
        task.save = True
        if options:
            task.options = options
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = u.load_asset(path)
    assert asset, path
    return asset


def mountain_assets():
    texture = import_asset('Terrain005_Twilight.jpg', 'T_Terrain005Twilight')
    texture.set_editor_property('compression_no_alpha', True)
    texture.set_editor_property('filter', u.TextureFilter.TF_TRILINEAR)
    assert u.EditorAssetLibrary.save_loaded_asset(texture)

    options = u.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    options.static_mesh_import_data.combine_meshes = True
    options.static_mesh_import_data.generate_lightmap_u_vs = False
    options.static_mesh_import_data.auto_generate_collision = False
    mesh = import_asset('Terrain005.obj', 'SM_Terrain005', options)
    box = mesh.get_bounding_box()
    extents = box.max - box.min
    u.log(f'MOUNTAIN PASS mesh dimensions {extents}')
    assert abs(extents.x - 8800) < 15 and abs(extents.y - 8800) < 15 and 1400 < extents.z < 1600

    library = u.MaterialEditingLibrary
    material = u.load_asset(f'{ASSETS}/M_Terrain005Twilight')
    if not material:
        material = u.AssetToolsHelpers.get_asset_tools().create_asset(
            'M_Terrain005Twilight', ASSETS, u.Material, u.MaterialFactoryNew())
        material.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
        material.set_editor_property('two_sided', True)
        sample = library.create_material_expression(material, u.MaterialExpressionTextureSample, -360, 0)
        sample.texture = texture
        sample.sampler_type = u.MaterialSamplerType.SAMPLERTYPE_COLOR
        assert library.connect_material_property(sample, 'RGB', u.MaterialProperty.MP_EMISSIVE_COLOR)
        library.recompile_material(material)
        assert u.EditorAssetLibrary.save_loaded_asset(material)
    if mesh.get_material(0) != material:
        mesh.set_material(0, material)
        assert u.EditorAssetLibrary.save_loaded_asset(mesh)
    return mesh, material


def install_scene(path, mesh, material):
    world = u.EditorLoadingAndSavingUtils.load_map(path)
    editor = u.get_editor_subsystem(u.EditorActorSubsystem)
    actors = {actor.get_actor_label(): actor for actor in editor.get_all_level_actors()}
    ceiling = actors['ROOM — central dim bulb'].light_component
    ceiling.set_intensity(6.0)
    ceiling.set_attenuation_radius(570)
    desk = actors['ROOM — tiny desk lamp'].light_component
    desk.set_intensity(.58)
    desk.set_attenuation_radius(160)

    label = 'ROOM — warm reflected fill'
    fill = actors.get(label)
    if not fill:
        fill = editor.spawn_actor_from_class(u.PointLight, u.Vector(350, 232, 215))
        fill.set_actor_label(label)
    light = fill.light_component
    light.set_mobility(u.ComponentMobility.MOVABLE)
    light.set_editor_property('intensity_units', u.LightUnits.CANDELAS)
    light.set_editor_property('use_temperature', True)
    light.set_editor_property('temperature', 3500)
    light.set_editor_property('specular_scale', .22)
    light.set_cast_shadows(False)
    light.set_attenuation_radius(390)
    light.set_intensity(1.7)

    ridge = actors.get('WINTER — near snowy ridge') or actors['WINTER — Terrain 005']
    ridge.set_actor_label('WINTER — Terrain 005')
    ridge.static_mesh_component.set_static_mesh(mesh)
    ridge.static_mesh_component.set_material(0, material)
    ridge.set_actor_location(u.Vector(4690, 3540, -390), False, True)
    ridge.set_actor_rotation(u.Rotator(0, 0, 0), True)
    ridge.set_actor_scale3d(u.Vector(1.02, .97, 1.0))

    for name, position, yaw, scale in RIDGES:
        label = 'WINTER — ' + name
        spur = actors.get(label)
        if not spur:
            spur = editor.spawn_actor_from_class(u.StaticMeshActor, u.Vector(*position))
            spur.set_actor_label(label)
        component = spur.static_mesh_component
        component.set_mobility(u.ComponentMobility.MOVABLE)
        component.set_static_mesh(mesh)
        component.set_material(0, material)
        component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        component.set_cast_shadow(False)
        spur.set_actor_location(u.Vector(*position), False, True)
        rotation = u.Rotator()
        rotation.yaw = yaw
        spur.set_actor_rotation(rotation, True)
        spur.set_actor_scale3d(u.Vector(*scale))

    # The old hill overlaps the supplied terrain in front of the window.
    legacy = next((actor for actor in actors.values() if isinstance(actor, u.StaticMeshActor)
                   and actor.static_mesh_component.static_mesh
                   and actor.static_mesh_component.static_mesh.get_name() == 'SM_vdbmabvva_tier_2_fbf245'), None)
    if legacy:
        editor.destroy_actor(legacy)
    field = actors['WINTER — lower snowfield']
    location = field.get_actor_location()
    location.z = -400
    field.set_actor_location(location, False, True)

    dish = actors['ROOM — satellite dish Yarik NEW4']
    # At the seated eye this places the full reflector inside the right pane
    # of the long window, to the left of the previous line of sight.
    dish.set_actor_location(u.Vector(7460, 4135, -370), False, True)
    dish.set_actor_scale3d(u.Vector(13.7, 13.7, 13.7))
    assert u.EditorLoadingAndSavingUtils.save_map(world, path)
    u.log(f'MOUNTAIN PASS saved {path}')


terrain = mountain_assets()
for level in MAPS:
    install_scene(level, *terrain)
