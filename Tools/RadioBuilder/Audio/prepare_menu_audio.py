"""Prepare the supplied menu score and deck switch for Unreal."""

import argparse
from pathlib import Path

import numpy as np

from prepare_station_effects import RATE, read, write


def prepare(score, button, output, ffmpeg):
    output.mkdir(parents=True, exist_ok=True)
    music = read(ffmpeg, score, 2, 0.08, 44.82)
    overlap = round(2.0 * RATE)
    progress = np.linspace(0, np.pi / 2, overlap, dtype=np.float32)[:, None]
    seam = music[-overlap:] * np.cos(progress) + music[:overlap] * np.sin(progress)
    loop = np.concatenate((seam, music[overlap:-overlap]))
    # Start midway through the quiet overlap. Keep the same crossfade in every cycle.
    loop = np.roll(loop, -overlap // 2, axis=0)
    loop *= 10 ** (-8 / 20) / np.max(np.abs(loop))
    write(output, "MenuMusic", loop)

    click = read(ffmpeg, button, 1, 0.075, 0.36)
    fade_in = round(0.003 * RATE)
    fade_out = round(0.044 * RATE)
    click[:fade_in, 0] *= np.linspace(0, 1, fade_in)
    click[-fade_out:, 0] *= np.linspace(1, 0, fade_out)
    click *= 10 ** (-13 / 20) / np.max(np.abs(click))
    write(output, "DeckKey", click)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for parameter in ("score", "button", "output", "ffmpeg"):
        parser.add_argument(parameter, type=Path)
    arguments = parser.parse_args()
    prepare(arguments.score, arguments.button, arguments.output, arguments.ffmpeg)
