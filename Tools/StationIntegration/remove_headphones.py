"""Remove the headphone prop from both room maps and check that its mesh is unused."""
import unreal as u


MESH = '/Game/RoomArt/Meshes/SM_Headset_643eb9'
MAPS = (
    '/Game/StationIntegration/StationIntegrationMap',
    '/Game/RoomIntegration/RoomIntegrationMap',
)


def remove_headphones():
    assets = u.EditorAssetLibrary
    editor = u.get_editor_subsystem(u.EditorActorSubsystem)
    exists = assets.does_asset_exist(MESH)
    mesh = assets.load_asset(MESH) if exists else None
    if mesh:
        references = set(assets.find_package_referencers_for_asset(MESH, True))
        assert references.issubset(MAPS), f'Unexpected headphone references: {references}'

    def scene_headphones():
        return [actor for actor in editor.get_all_level_actors()
                if isinstance(actor, u.StaticMeshActor) and mesh
                and actor.static_mesh_component.static_mesh == mesh]

    for path in MAPS:
        world = u.EditorLoadingAndSavingUtils.load_map(path)
        assert world, path
        actors = scene_headphones()
        for actor in actors:
            assert editor.destroy_actor(actor), path
        if actors:
            assert u.EditorLoadingAndSavingUtils.save_map(world, path), path
        assert not scene_headphones(), path
        u.log(f'HEADPHONES REMOVED {path}: {len(actors)} actor(s)')

    if mesh:
        references = assets.find_package_referencers_for_asset(MESH, True)
        assert not references, f'Headphone mesh still referenced: {references}'
    u.log('HEADPHONES CHECK COMPLETE: both maps are clear and the mesh has no references')


remove_headphones()
