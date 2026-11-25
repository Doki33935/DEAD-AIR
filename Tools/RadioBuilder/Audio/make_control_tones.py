"""Create the three DEAD AIR calibration tones and both tape-order references."""

import argparse
import math
from array import array
from pathlib import Path
import sys
import wave


SAMPLE_RATE = 48_000
TONES = (("low", 440), ("mid", 880), ("high", 1760))
DURATION = 0.55
FADE = 0.03
GAP = 0.35


def sine_tone(frequency):
    sample_count = round(DURATION * SAMPLE_RATE)
    fade_samples = round(FADE * SAMPLE_RATE)
    peak = 32767 * 10 ** (-18 / 20)
    samples = array("h")
    for index in range(sample_count):
        distance = min(index, sample_count - 1 - index, fade_samples)
        envelope = (1 - math.cos(math.pi * distance / fade_samples)) / 2
        samples.append(round(peak * envelope * math.sin(math.tau * frequency * index / SAMPLE_RATE)))
    return samples


def write_wav(path, samples):
    if sys.byteorder != "little":
        samples = array("h", samples)
        samples.byteswap()
    with wave.open(str(path), "wb") as output:
        output.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
        output.writeframes(samples.tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)

    gap = array("h", [0]) * round(GAP * SAMPLE_RATE)
    forward = array("h", [0]) * round(0.1 * SAMPLE_RATE)
    for name, frequency in TONES:
        signal = sine_tone(frequency)
        write_wav(args.output / f"T0_{name}_{frequency}Hz.wav", signal)
        forward.extend(signal)
        if name != TONES[-1][0]:
            forward.extend(gap)
    forward.extend(array("h", [0]) * round(0.1 * SAMPLE_RATE))
    write_wav(args.output / "T0_pattern_forward.wav", forward)
    write_wav(args.output / "T1_pattern_reverse.wav", forward[::-1])


if __name__ == "__main__":
    main()
