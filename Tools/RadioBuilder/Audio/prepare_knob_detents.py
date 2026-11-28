"""Extract distinct single detents from the supplied receiver-knob recording."""

import argparse
from pathlib import Path

import numpy as np

from prepare_station_effects import read, write
from prepare_station_music import fade


def prepare(source, output, ffmpeg):
    windows = ((.070, .124), (.221, .280), (.310, .367), (.438, .490),
               (.853, .915), (1.271, 1.336))
    clicks = [fade(read(ffmpeg, source, 1, start, end), .0015, .012)
              for start, end in windows]
    # Use one gain for the whole batch to preserve the original relative levels.
    gain = 10 ** (-13 / 20) / max(np.max(np.abs(click)) for click in clicks)
    output.mkdir(parents=True, exist_ok=True)
    for index, click in enumerate(clicks, 1):
        write(output, f"RadioDetent{index:02d}", click * gain)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for parameter in ("source", "output", "ffmpeg"):
        parser.add_argument(parameter, type=Path)
    arguments = parser.parse_args()
    prepare(arguments.source, arguments.output, arguments.ffmpeg)
