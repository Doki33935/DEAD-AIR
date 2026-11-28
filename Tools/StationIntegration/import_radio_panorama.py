"""Import the supplied radio maps and two outdoor panorama layers in UE 5.0.3."""
from pathlib import Path
import sys

import unreal as u

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_room_polish import import_asset


def import_artist_surfaces():
    source = Path(u.Paths.project_saved_dir()) / "ArtistUpdate"
    tools = u.AssetToolsHelpers.get_asset_tools()
    radio = "/Game/RoomArt/ArtistFinish"
    winter = "/Game/RoomArt/Winter"
    for filename, folder, name, kind, size in (
        ("radio_albedo.png", radio, "T_RadioAlbedo", "color", 4096),
        ("radio_normal.png", radio, "T_RadioNormal", "normal", 2048),
        ("radio_ORM.png", radio, "T_RadioORM", "masks", 4096),
        ("WindowSky.png", winter, "T_WindowSky", "color", 4096),
        ("WindowMountains.png", winter, "T_WindowMountains", "alpha", 4096),
    ):
        assert (source / filename).is_file(), filename
        asset = import_asset(tools, source / filename, folder, name, replace=True)
        asset.set_editor_property("srgb", kind in ("color", "alpha"))
        asset.set_editor_property("compression_no_alpha", kind != "alpha")
        asset.set_editor_property("max_texture_size", size)
        if kind == "normal":
            asset.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP)
            asset.set_editor_property("flip_green_channel", True)
        elif kind == "masks":
            asset.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
        assert u.EditorAssetLibrary.save_loaded_asset(asset)
        u.log(f"RADIO PANORAMA TEXTURE SAVED {name}")


if __name__ == "__main__":
    import_artist_surfaces()
