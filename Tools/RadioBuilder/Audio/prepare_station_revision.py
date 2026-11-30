"""Prepare the SOS, T2, sleep foley and continuous score from the supplied audio."""
import argparse
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfiltfilt

from prepare_station_effects import RATE, read, write
from prepare_station_music import blend, fade, peak


def band(samples, low, high):
    return sosfiltfilt(butter(2, (low, high), fs=RATE, btype="bandpass", output="sos"), samples, axis=0)


def frames(seconds):
    return round(seconds * RATE)


def trim_effect(samples, seconds, attack, release, db):
    active = np.flatnonzero(np.abs(samples[:, 0]) > np.max(np.abs(samples)) * .12)
    start = max(0, active[0] - frames(.06))
    return peak(fade(samples[start:start + frames(seconds)].copy(), attack, release), db)


def speaker_copy(source, gain, reflections):
    direct = peak(band(source, 410, 2650), gain)
    signal = direct.copy()
    for delay, level in reflections:
        size = frames(delay)
        signal[size:] += level * direct[:-size]
    return fade(signal, .018, .045)


def radio_intrusion():
    rng = np.random.default_rng(153450)
    time = np.arange(frames(1.62)) / RATE
    pressure = np.sin(2 * np.pi * (80 * time - 12 * time**2))
    strain = np.sin(2 * np.pi * (144 * time - 23 * time**2))
    dial_noise = band(rng.standard_normal((len(time), 1)), 420, 3100)[:, 0]
    strike = (0.73 * pressure + .20 * strain + .55 * dial_noise)
    envelope = np.interp(time, [0, .21, .39, .56, .69, .82, 1.12, 1.62],
                         [0, .13, .46, 1, .60, .15, .06, 0])
    return peak((strike * envelope)[:, None], -6)


def loop(samples, overlap):
    size = frames(overlap)
    result = np.concatenate((blend(samples, samples, overlap), samples[size:-size]))
    return np.roll(result, -size // 2, axis=0)


def tape_knocks(originals, downloads, output, decoder, knocks_file):
    if knocks_file is None:
        provisional, = downloads.glob("Two_distinct_gentle__#3-*.mp3")
        take = read(decoder, provisional, 1, 1.55, 2.20)
    else:
        take = read(decoder, knocks_file, 1, 0, 1.1)
    knock = peak(fade(band(take, 125, 2650), .012, .09), -16)
    for name in ("TapeT1Forward", "TapeT1Reverse"):
        tape = read(decoder, originals / (name + ".wav"), 1, 0, 33)
        reverse = name == "TapeT1Reverse"
        signal = tape[::-1] if reverse else tape
        start, end = frames(21.98), frames(22.74)
        area = signal[start:end]
        area *= np.interp(np.arange(len(area)), [0, frames(.04), len(area)-frames(.08), len(area)-1],
                          [1, .16, .16, 1])[:, None]
        start = frames(22.00)
        signal[start:start + len(knock)] += knock
        write(output, name, signal[::-1] if reverse else signal)


def prepare(originals, downloads, output, decoder, t1_knocks=None):
    output.mkdir(parents=True, exist_ok=True)
    echo = read(decoder, downloads / "sounds/T1_IAmHere.mp3", 1, 0, 1.567)

    sos = read(decoder, originals / "ClimberSOS.wav", 1, 0, 34)
    start, end = frames(19.710), frames(21.277)
    sos[start:end] = speaker_copy(echo[:end-start], -11, ((.046, .27), (.087, .13)))
    intrusion = radio_intrusion()
    start = frames(19.115)
    sos[start:start + len(intrusion)] += intrusion
    write(output, "ClimberSOS", sos)

    tape = read(decoder, originals / "TapeT2.wav", 1, 0, 64)
    start, end = frames(29.185), frames(37.38)
    original_grind = tape[start:end].copy()
    tape[start:end] *= .13
    tape[start:start + frames(.12)] += original_grind[:frames(.12)] * np.linspace(.87, 0, frames(.12))[:, None]
    grind = read(decoder, downloads / "scrape-metallic-dark-screech_f1sytd4_.mp3", 1, 0, 8)
    grind = trim_effect(band(grind, 100, 4100), 7.2, .20, .66, -13)
    start = frames(30.03)
    tape[start:start + len(grind)] += grind
    start, end = frames(58.478), frames(60.043)
    tape[start:end] = speaker_copy(echo[:end-start], -17, ((.056, .34), (.112, .19), (.19, .12)))
    write(output, "TapeT2", tape)
    tape_knocks(originals, downloads, output, decoder, t1_knocks)

    weight, = downloads.glob("Subtle_weight_shift__#1-*.mp3")
    close_contact = band(read(decoder, weight, 1, 0, 4), 70, 1750)
    cloth = trim_effect(close_contact, 1.35, .035, .32, -19)
    time = np.arange(len(cloth)) / RATE
    settle = np.sin(2 * np.pi * (63 * time - 16 * time**2))
    settle *= np.minimum(time / .055, 1) * np.exp(-8 * time)
    write(output, "BedSettle", cloth + .046 * settle[:, None])

    game = read(decoder, downloads / "background.mp4", 2, 16.8, 44.7)
    write(output, "GameplayMusic", peak(loop(game, 3), -11))

    # Keep the trailer entrance intact. Build the readout loop across a quiet
    # portion at the start and end of the original cue.
    trailer = read(decoder, downloads / "trailer.mp4", 2, 24.0, 43.0)
    write(output, "FinaleMusic", peak(loop(trailer, 2.2), -8))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("originals", "downloads", "output", "decoder"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--t1-knocks", type=Path)
    prepare(**vars(parser.parse_args()))
