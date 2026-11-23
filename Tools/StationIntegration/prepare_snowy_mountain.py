"""Prepare a game mesh and twilight color from the CC0 ambientCG Terrain 005 files."""
import argparse
from pathlib import Path
from zipfile import ZipFile

import numpy as np
import OpenEXR
from PIL import Image


SIZE = 257
WIDTH_CM = 8800.0
HEIGHT_CM = 1550.0


def resized(data, size, mode=Image.Resampling.BILINEAR):
    return np.asarray(Image.fromarray(data).resize((size, size), mode))


def write_mesh(height, path):
    surface = resized(height, SIZE)
    with path.open('w', encoding='ascii', newline='\n') as obj:
        obj.write('o Terrain005\ns 1\n')
        for row, heights in enumerate(surface):
            v = row / (SIZE - 1)
            for col, h in enumerate(heights):
                u = col / (SIZE - 1)
                obj.write(f'v {(u - .5) * WIDTH_CM:.4f} {(v - .5) * WIDTH_CM:.4f} {h * HEIGHT_CM:.4f}\n')
                obj.write(f'vt {u:.7f} {1.0 - v:.7f}\n')
        for row in range(SIZE - 1):
            for col in range(SIZE - 1):
                a = row * SIZE + col + 1
                b = a + SIZE
                obj.write(f'f {a}/{a} {a + 1}/{a + 1} {b}/{b}\n')
                obj.write(f'f {a + 1}/{a + 1} {b + 1}/{b + 1} {b}/{b}\n')


def write_color(height, directory):
    with ZipFile(directory / 'Terrain005_4K-JPG.zip') as bundle:
        def read_map(role, mode):
            with bundle.open(f'Terrain005_4K_{role}.jpg') as file:
                return np.asarray(Image.open(file).convert(mode), dtype=np.float32) / 255.0

        color = read_map('Color', 'RGB')
        snow = read_map('Snowfall', 'L')
        detail = read_map('Details', 'L')

    # Derive the directional shading from the supplied 2K height field. The original
    # 4K snow line, rock color and detail mask provide the fine surface features.
    pitch = WIDTH_CM / (height.shape[0] - 1)
    dv, du = np.gradient(height * (HEIGHT_CM / pitch))
    normal_length = np.sqrt(du * du + dv * dv + 1)
    sun = np.clip((.61 * du - .28 * dv + .55) / normal_length, -.35, 1)
    sun = resized(sun.astype(np.float32), color.shape[0])
    lighting = (.30 + .66 * np.maximum(0, sun)) * (.72 + .28 * detail)
    snow_tint = np.array([.19, .255, .305], dtype=np.float32)
    rock_tint = np.array([.048, .062, .074], dtype=np.float32)
    surface = rock_tint + snow[:, :, None] * (snow_tint - rock_tint)
    surface *= np.power(.55 + .45 * color, 1.6)
    surface *= lighting[:, :, None]
    surface += np.array([.010, .024, .031], dtype=np.float32)
    srgb = np.clip(1.055 * np.power(surface, 1 / 2.4) - .055, 0, 1)
    Image.fromarray(np.uint8(np.round(srgb * 255))).save(directory / 'Terrain005_Twilight.jpg', quality=95, subsampling=0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sources', type=Path)
    source = parser.parse_args().sources
    data = OpenEXR.File(str(source / 'Terrain005_2K.exr')).channels()['RGBA'].pixels
    heights = np.ascontiguousarray(data[:, :, 0])
    assert heights.shape == (2048, 2048) and np.isfinite(heights).all()
    write_mesh(heights, source / 'Terrain005.obj')
    write_color(heights, source)
