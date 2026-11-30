"""Pack the six supplied HiPaint cels on a common origin for the ending material."""

import argparse
from pathlib import Path

from PIL import Image


CELS = (1796045094782, 1796045099728, 1796045104181,
        1796045108804, 1796045117974, 1796045122146)


def pack(source, output):
    atlas = Image.new("RGBA", (1024, 4096))
    for index, cel in enumerate(CELS):
        with Image.open(source / f"HiPaint_{cel}.png") as frame:
            if frame.size != (1080, 1080) or frame.mode != "RGBA":
                raise ValueError(f"Unexpected inspector cel {cel}")
            atlas.paste(frame.crop((284, 20, 796, 1044)), (index % 2 * 512, index // 2 * 1024))
    output.mkdir(parents=True, exist_ok=True)
    atlas.save(output / "T_InspectorSilhouette.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    pack(**vars(parser.parse_args()))
