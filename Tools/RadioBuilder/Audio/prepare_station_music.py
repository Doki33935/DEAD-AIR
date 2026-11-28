"""Join the supplied menu tracks and prepare the ending cue and radio detent."""

import argparse
from pathlib import Path

import numpy as np

from prepare_station_effects import RATE, read, write


def blend(tail, head, seconds):
    count = round(seconds * RATE)
    phase = np.linspace(0, np.pi / 2, count, dtype=np.float32)[:, None]
    return tail[-count:] * np.cos(phase) + head[:count] * np.sin(phase)


def peak(samples, decibels):
    return samples * (10 ** (decibels / 20) / np.max(np.abs(samples)))


def fade(samples, attack, release):
    first = round(attack * RATE)
    last = round(release * RATE)
    samples[:first] *= np.linspace(0, 1, first)[:, None]
    samples[-last:] *= np.linspace(1, 0, last)[:, None]
    return samples


def prepare(source, output, ffmpeg):
    output.mkdir(parents=True, exist_ok=True)
    score = peak(read(ffmpeg, source / "soundtrack.mp3", 2, 0.08, 44.82), -8.0)
    mix = peak(read(ffmpeg, source / "mix.mp4", 2, 0.0, 47.65), -6.4)
    into_mix = 3.2
    into_score = 2.6
    end_score = round(into_mix * RATE)
    end_mix = round(into_score * RATE)
    loop = np.concatenate((
        blend(mix, score, into_score),
        score[end_mix:-end_score],
        blend(score, mix, into_mix),
        mix[end_score:-end_mix],
    ))
    loop = np.roll(loop, -end_mix // 2, axis=0)
    write(output, "MenuMusic", loop)

    ending = read(ffmpeg, source / "trailer.mp4", 2, 24.0, 43.0)
    write(output, "FinaleMusic", peak(fade(ending, 0.85, 3.0), -8.0))

    click = read(ffmpeg, source / "Telegram Desktop/radio_tumblers.mp3", 1, 0.853, 0.918)
    write(output, "RadioTumbler", peak(fade(click, 0.002, 0.025), -14.0))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for parameter in ("source", "output", "ffmpeg"):
        parser.add_argument(parameter, type=Path)
    arguments = parser.parse_args()
    prepare(arguments.source, arguments.output, arguments.ffmpeg)
