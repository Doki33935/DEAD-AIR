"""Prepare the supplied box and dish, and take a fallback frame from the menu video."""
import argparse
from pathlib import Path
import subprocess
from zipfile import ZipFile

from PIL import Image

from prepare_artist_uv import extract


def unpack(archive, destination, names):
    with ZipFile(archive) as source:
        for name in names:
            (destination / name).write_bytes(source.read(name))


def prepare_box_textures(sources):
    color = Image.open(sources / "box_albedo.png").convert("RGB")
    color.save(sources / "Box07Albedo.png")
    occlusion, roughness, _ = Image.open(sources / "box_ORM.png").convert("RGB").split()
    # This material uses blue as an emissive mask. The supplied print is in albedo.
    no_emission = Image.new("L", occlusion.size)
    Image.merge("RGB", (occlusion, roughness, no_emission)).save(sources / "Box07ORM.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--box", type=Path, required=True)
    parser.add_argument("--satellite", type=Path, required=True)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    sources = root / "nto_dead_air/Saved/Polish24/Sources"
    sources.mkdir(parents=True, exist_ok=True)
    unpack(args.box, sources, ("box_uv_changed.fbx", "box_albedo.png", "box_normal.png", "box_ORM.png"))
    unpack(args.satellite, sources, ("Untitled.fbx", "satellite_albedo.png", "satellite_normal.png", "satellite_ORM.png"))
    prepare_box_textures(sources)
    extract(sources / "Untitled.fbx", {"Satellite_Dish": "SatelliteAtlas"})

    video = root / "nto_dead_air/Content/Movies/background-menu.mp4"
    subprocess.run([args.ffmpeg, "-nostdin", "-loglevel", "error", "-y", "-ss", "1.4", "-i", str(video),
                    "-frames:v", "1", "-update", "1", "-vf", "scale=1920:1080:flags=lanczos",
                    str(sources / "MenuPoster.png")], check=True)


if __name__ == "__main__":
    main()
