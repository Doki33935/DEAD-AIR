"""Prepare supplied station effects as 48 kHz PCM for the Unreal importer."""

import argparse
from pathlib import Path
import subprocess
import wave

import numpy as np


RATE = 48_000
LOOPS = (
    ("ambience_2.wav", "RoomTone", 2, 0.7, 51.8, -42.0),
    ("winds_2.wav", "WindowWind", 1, 1.0, 45.5, -38.0),
    ("ambient.mp3", "MenuMusic", 2, 0.15, 163.25, -30.0),
)
ONE_SHOTS = (
    ("dragon-studio-distorted-electronic-click-472367.mp3", "MailClick", 0.0, 0.65, -15.0),
    ("dragon-studio-button-press-3-386171(2).mp3", "ComputerButton", 0.54, 0.98, -17.0),
    ("soundreality-cassette-eject-172757.mp3", "CassetteEject", 0.08, 0.79, -13.0),
    ("soundreality-tape-cassette-insert-172758.mp3", "CassetteInsert", 0.0, 0.80, -13.0),
    ("radio_tumblers.mp3", "RadioTumbler", 1.12, 1.58, -16.0),
    ("scrimer.mp3", "FinaleAccent", 0.03, 0.88, -13.0),
)


def read(ffmpeg, path, channels, start, end):
    data = subprocess.check_output([
        str(ffmpeg), "-nostdin", "-loglevel", "error", "-i", str(path),
        "-ss", str(start), "-t", str(end - start), "-ac", str(channels),
        "-ar", str(RATE), "-f", "f32le", "-",
    ])
    samples = np.frombuffer(data, dtype="<f4").reshape(-1, channels).copy()
    if not len(samples) or not np.isfinite(samples).all():
        raise ValueError(f"Invalid audio in {path}")
    return samples - samples.mean(axis=0)


def write(output, name, samples):
    path = output / f"SW_{name}.wav"
    pcm = np.rint(np.clip(samples, -1.0, 1.0) * 32767).astype("<i2")
    with wave.open(str(path), "wb") as file:
        file.setnchannels(samples.shape[1])
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(pcm.tobytes())
    print(f"{path.name}: {len(samples) / RATE:.2f}s, {samples.shape[1]} channel(s)")


def write_screen_click(output):
    time = np.arange(round(0.105 * RATE)) / RATE
    attack = np.minimum(time / 0.003, 1.0)
    release = np.clip((0.105 - time) / 0.018, 0, 1)
    tone = np.sin(2 * np.pi * (970 * time - 770 * time**2)) * np.exp(-time / 0.023)
    overtone = 0.28 * np.sin(2 * np.pi * 1590 * time) * np.exp(-time / 0.011)
    transient = 0.12 * np.sin(2 * np.pi * 2060 * time) * np.exp(-time / 0.003)
    click = (tone + overtone + transient) * attack * release
    click *= 10 ** (-17 / 20) / np.max(np.abs(click))
    write(output, "ScreenClick", click[:, None])


def write_deck_key(output):
    time = np.arange(round(0.125 * RATE)) / RATE
    noise = np.random.default_rng(1397).normal(0, 0.22, len(time))
    spring = np.sin(2 * np.pi * 615 * time) * np.exp(-time / 0.013)
    body = 0.47 * np.sin(2 * np.pi * 228 * time) * np.exp(-time / 0.026)
    latch_time = np.maximum(time - 0.023, 0)
    latch = 0.48 * np.sin(2 * np.pi * 442 * latch_time) * np.exp(-latch_time / 0.016)
    click = spring + body + latch + noise * np.exp(-time / 0.004)
    click *= np.minimum(time / 0.0012, 1.0) * np.clip((0.125 - time) / 0.018, 0, 1)
    click *= 10 ** (-13 / 20) / np.max(np.abs(click))
    write(output, "DeckKey", click[:, None])


def prepare(source, output, ffmpeg):
    output.mkdir(parents=True, exist_ok=True)
    write_screen_click(output)
    write_deck_key(output)
    for filename, name, channels, start, end, level in LOOPS:
        samples = read(ffmpeg, source / filename, channels, start, end)
        seam = round(1.8 * RATE)
        blend = np.linspace(0, np.pi / 2, seam, dtype=np.float32)[:, None]
        crossfade = samples[-seam:] * np.cos(blend) + samples[:seam] * np.sin(blend)
        loop = np.concatenate((samples[seam:-seam], crossfade))
        gain = 10 ** (level / 20) / np.sqrt(np.mean(loop**2))
        write(output, name, loop * gain)

    for filename, name, start, end, level in ONE_SHOTS:
        samples = read(ffmpeg, source / filename, 1, start, end)
        fade_in = round(0.006 * RATE)
        fade_out = round((0.28 if name == "FinaleAccent" else 0.05) * RATE)
        samples[:fade_in, 0] *= np.linspace(0, 1, fade_in)
        samples[-fade_out:, 0] *= np.linspace(1, 0, fade_out)
        gain = 10 ** (level / 20) / np.max(np.abs(samples))
        write(output, name, samples * gain)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("ffmpeg", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--screen-click-only", action="store_true")
    mode.add_argument("--deck-key-only", action="store_true")
    args = parser.parse_args()
    if args.screen_click_only:
        args.output.mkdir(parents=True, exist_ok=True)
        write_screen_click(args.output)
    elif args.deck_key_only:
        args.output.mkdir(parents=True, exist_ok=True)
        write_deck_key(args.output)
    else:
        prepare(args.source, args.output, args.ffmpeg)
