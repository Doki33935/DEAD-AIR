"""Prepare the gameplay music and replace the last T2 line in the shipped mix."""

import argparse
from pathlib import Path

import numpy as np
from scipy.signal import correlate

from prepare_station_effects import RATE, read, write
from prepare_station_music import blend, fade, peak


def prepare_background(video, output, decoder):
    # The full cue rises sharply near the end. Use its calmer sustained middle.
    music = read(decoder, video, 2, 16.8, 44.7)
    overlap = 3.0
    count = round(overlap * RATE)
    loop = np.concatenate((blend(music, music, overlap), music[count:-count]))
    loop = np.roll(loop, -count // 2, axis=0)
    write(output, "GameplayMusic", peak(loop, -15))


def replace_t2_line(pcm, voices, output, decoder):
    mix = np.fromfile(pcm, dtype="<i2").astype(np.float32) / 32768
    old = read(decoder, voices / "T2_End.mp3", 1, 0, 3)[:, 0]
    replacement = read(decoder, voices / "T1_NotMe.mp3", 1, .08, 1.12)
    tail = mix[-4 * RATE:]
    score = correlate(tail, old, mode="valid", method="fft")
    start = len(mix) - len(tail) + int(np.argmax(score))
    end = start + len(old)
    match = mix[start:end]
    if np.corrcoef(match, old)[0, 1] < .52:
        raise ValueError("The supplied T2 line does not match the tail of the game asset")
    level = float(20 * np.log10(np.max(np.abs(match))))
    replacement = peak(fade(replacement, .012, .045), level - 1)
    bias = round(.12 * RATE)
    mix[start:end] -= match.copy() * fade(np.ones((len(match), 1), dtype=np.float32), .035, .05)[:, 0]
    mix[start + bias:start + bias + len(replacement)] += replacement[:, 0]
    write(output, "TapeT2", mix[:, None])
    print(f"T2 line starts at {start / RATE:.3f}s")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("video", "pcm", "voices", "output", "decoder"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    prepare_background(args.video, args.output, args.decoder)
    replace_t2_line(args.pcm, args.voices, args.output, args.decoder)
