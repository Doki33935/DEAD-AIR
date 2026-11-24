"""Prepare the supplied box and dish, and take a fallback frame from the menu video."""
import argparse
from pathlib import Path
import subprocess
from zipfile import ZipFile

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from inspect_fbx import children, read_fbx
from prepare_artist_uv import extract, field


def unpack(archive, destination, names):
    with ZipFile(archive) as source:
        for name in names:
            (destination / name).write_bytes(source.read(name))


def add_box_number(sources, font_path):
    _, scene = read_fbx(sources / "box_uv_changed.fbx")
    objects = next(node for node in scene if node["name"] == "Objects")
    mesh = children(objects, "Geometry")[0]
    uv_layer = children(mesh, "LayerElementUV")[0]
    positions = np.array(field(mesh, "Vertices")).reshape((-1, 3)) * [1, -1, 1]
    indices = np.array(field(mesh, "PolygonVertexIndex")).reshape((-1, 3))
    triangles = positions[np.where(indices < 0, -1 - indices, indices)]
    uv = np.array(field(uv_layer, "UV")).reshape((-1, 2))
    uv = uv[np.array(field(uv_layer, "UVIndex")).reshape((-1, 3))]
    uv[:, :, 1] = 1 - uv[:, :, 1]
    image = Image.open(sources / "box_albedo.png").convert("RGBA")
    label = Image.new("RGBA", (512, 296), (198, 184, 152, 255))
    draw = ImageDraw.Draw(label)
    draw.rectangle((8, 8, 504, 288), outline=(46, 42, 33), width=8)
    draw.text((256, 143), "07", font=ImageFont.truetype(str(font_path), 238),
              fill=(29, 29, 24), anchor="mm", stroke_width=1)
    # Lightly wear the ink and break up the sharp edge of the paper.
    rng = np.random.default_rng(7)
    for _ in range(160):
        x, y = rng.integers((8, 8), (504, 288))
        draw.line((x, y, x + rng.integers(2, 17), y + rng.integers(-1, 3)),
                  fill=(190, 175, 143, 255), width=1)
    for _ in range(320):
        x, y = rng.integers((0, 0), (512, 296))
        if min(x, 511 - x, y, 295 - y) < 9:
            draw.point((x, y), fill=(0, 0, 0, 0))

    # In both maps, the local +Y face points out from under the bed.
    # Fit the UV transform using its center, away from the scanned edges.
    centers = triangles.mean(axis=1)
    picked = (centers[:, 1] > 5.9) & (np.abs(centers[:, 0]) < 5.4) & (np.abs(centers[:, 2]) < 3.7)
    xy = triangles[picked].reshape((-1, 3))[:, (0, 2)] * (1, -1)
    xy = np.column_stack((xy, np.ones(len(xy))))
    atlas_points = uv[picked].reshape((-1, 2)) * (image.width, image.height)
    layout, *_ = np.linalg.lstsq(xy, atlas_points, rcond=None)
    residual = np.percentile(np.linalg.norm(xy @ layout - atlas_points, axis=1), 90)
    if residual >= 36:
        raise ValueError("Unexpected box UV layout on the front face")
    inverse = np.linalg.inv(np.vstack((layout.T, [0, 0, 1])))
    pixels = np.array([[label.width / 6.2, 0, label.width / 2],
                       [0, label.height / 3.6, label.height / 2]]) @ inverse
    projected = label.transform(image.size, Image.Transform.AFFINE, pixels.reshape(-1), Image.Resampling.BICUBIC)
    image.alpha_composite(projected)
    image.convert("RGB").save(sources / "Box07Albedo.png")
    occlusion, roughness, _ = Image.open(sources / "box_ORM.png").convert("RGB").split()
    Image.merge("RGB", (occlusion, roughness, projected.getchannel("A"))).save(sources / "Box07ORM.png")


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
    add_box_number(sources, root / "Tools/MenuBuilder/Fonts/IBMPlexMono-SemiBold.ttf")
    extract(sources / "Untitled.fbx", {"Satellite_Dish": "SatelliteAtlas"})

    video = root / "nto_dead_air/Content/Movies/background-menu.mp4"
    subprocess.run([args.ffmpeg, "-nostdin", "-loglevel", "error", "-y", "-ss", "1.4", "-i", str(video),
                    "-frames:v", "1", "-update", "1", "-vf", "scale=1920:1080:flags=lanczos",
                    str(sources / "MenuPoster.png")], check=True)


if __name__ == "__main__":
    main()
