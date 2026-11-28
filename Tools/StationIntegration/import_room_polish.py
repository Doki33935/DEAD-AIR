"""Import the prepared menu frame and supplied room textures in UE 5.0.3."""
from pathlib import Path

import unreal as unreal


def import_asset(tools, source, directory, name, options=None, replace=False):
    path = f"{directory}/{name}"
    if replace or not unreal.EditorAssetLibrary.does_asset_exist(path):
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = directory
        task.destination_name = name
        task.automated = True
        task.replace_existing = replace
        if options is not None:
            task.options = options
        tools.import_asset_tasks([task])
    asset = unreal.load_asset(path)
    assert asset, path
    return asset


def import_textures(tools, source):
    for file, directory, name, kind in (
        ("MenuPoster.png", "/Game/UI/Media", "T_MenuPoster", "ui"),
        ("Box07Albedo.png", "/Game/RoomArt/ArtistFinish", "T_Box07Albedo", "color"),
        ("box_normal.png", "/Game/RoomArt/ArtistFinish", "T_Box07Normal", "normal"),
        ("Box07ORM.png", "/Game/RoomArt/ArtistFinish", "T_Box07ORM", "masks"),
        ("satellite_albedo.png", "/Game/RoomArt/ArtistFinish", "T_SatelliteAlbedo", "color"),
        ("satellite_normal.png", "/Game/RoomArt/ArtistFinish", "T_SatelliteNormal", "normal"),
        ("satellite_ORM.png", "/Game/RoomArt/ArtistFinish", "T_SatelliteORM", "masks"),
    ):
        asset = import_asset(tools, source / file, directory, name, replace=file in ("Box07Albedo.png", "Box07ORM.png"))
        asset.set_editor_property("srgb", kind in ("ui", "color"))
        asset.set_editor_property("compression_no_alpha", True)
        if kind == "normal":
            asset.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            asset.set_editor_property("flip_green_channel", True)
        elif kind == "masks":
            asset.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        elif kind == "ui":
            asset.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset)


def build():
    source = Path(unreal.Paths.project_saved_dir()) / "Polish24" / "Sources"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    import_textures(tools, source)
    settings = unreal.FbxImportUI()
    settings.import_as_skeletal = False
    settings.import_materials = False
    settings.import_textures = False
    settings.static_mesh_import_data.combine_meshes = True
    settings.static_mesh_import_data.auto_generate_collision = True
    mesh = import_asset(tools, source / "box_uv_changed.fbx", "/Game/RoomArt/ArtistFinish", "SM_Box07", settings)
    assert isinstance(mesh, unreal.StaticMesh)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("ROOM POLISH IMPORT COMPLETE")


if __name__ == "__main__":
    build()
