"""Prepare a seamless ending-screen loop from the supplied trailer score."""

import argparse
from pathlib import Path

import numpy as np

from prepare_station_effects import RATE, read, write
from prepare_station_music import blend, peak


def prepare(source, output, decoder):
    score = read(decoder, source, 2, 24, 43)
    overlap = round(3 * RATE)
    loop = np.concatenate((blend(score, score, 3), score[overlap:-overlap]))
    loop = np.roll(loop, -overlap // 2, axis=0)
    output.mkdir(parents=True, exist_ok=True)
    write(output, "FinaleReadingLoop", peak(loop, -12))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "output", "decoder"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    prepare(args.source, args.output, args.decoder)
