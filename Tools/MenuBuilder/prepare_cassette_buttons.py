"""Extract individual button sprites from the supplied cassette menu artwork."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


# Paths follow the visible edges where one cassette overlaps another.
OUTLINES = {
    "MainNew": [(127, 149), (895, 141), (901, 270), (870, 276), (136, 282), (127, 259)],
    "MainLoad": [(104, 402), (840, 387), (867, 406), (874, 511), (213, 519),
                 (199, 524), (101, 524)],
    "MainSettings": [(204, 521), (867, 510), (967, 507), (967, 635), (859, 635), (201, 636)],
    "MainExit": [(56, 635), (850, 633), (862, 747), (151, 753), (55, 754)],
}


def continue_cassette(art):
    # Keep the handwritten face and remount it on a shallower left-facing case.
    scale = 3
    def coords(points):
        return [tuple(value * scale for value in point) for point in points]

    case = Image.new("RGBA", (788 * scale, 170 * scale))
    draw = ImageDraw.Draw(case)
    draw.polygon(coords([(9, 32), (37, 17), (763, 17), (770, 23),
                         (770, 136), (755, 149), (38, 149), (9, 135)]),
                 fill=(11, 13, 18))
    draw.polygon(coords([(12, 34), (34, 22), (34, 143), (12, 132)]), fill=(31, 37, 48))
    draw.polygon(coords([(38, 135), (766, 135), (754, 146), (38, 146)]), fill=(24, 28, 37))
    draw.line(coords([(13, 35), (31, 25)]), fill=(47, 55, 65), width=scale)
    draw.line(coords([(39, 136), (760, 136)]), fill=(46, 52, 63), width=scale)
    face = art.transform((728 * scale, 113 * scale), Image.Transform.QUAD,
                         (133, 286, 134, 395, 853, 382, 853, 269), Image.Resampling.BICUBIC)
    case.alpha_composite(face, (38 * scale, 21 * scale))
    draw.line(coords([(37, 21), (37, 135), (763, 135)]), fill=(11, 13, 18), width=scale)
    result = case.rotate(1.05, resample=Image.Resampling.BICUBIC, expand=True)
    result = result.crop(result.getbbox())
    result = result.resize((round(result.width / scale), round(result.height / scale)),
                           Image.Resampling.LANCZOS)
    sprite = Image.new("RGBA", (result.width + 10, result.height + 10))
    sprite.alpha_composite(result, (5, 5))
    return sprite


def prepare(source, output):
    with Image.open(source) as artwork:
        art = artwork.convert("RGBA")
    output.mkdir(parents=True, exist_ok=True)
    continue_cassette(art).save(output / "T_Cassette_MainContinue.png")
    for name, outline in OUTLINES.items():
        mask = Image.new("L", (art.width * 3, art.height * 3))
        ImageDraw.Draw(mask).polygon([(x * 3, y * 3) for x, y in outline], fill=255)
        mask = mask.resize(art.size, Image.Resampling.LANCZOS)
        sprite = art.copy()
        sprite.putalpha(ImageChops.multiply(art.getchannel("A"), mask))
        sprite = sprite.crop(sprite.getbbox())
        image = Image.new("RGBA", (sprite.width + 10, sprite.height + 10))
        image.paste(sprite, (5, 5))
        image.save(output / f"T_Cassette_{name}.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    arguments = parser.parse_args()
    prepare(arguments.source, arguments.output)
