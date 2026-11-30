"""Mix playtest foley and scores while keeping the story tape timings intact."""
import argparse
from pathlib import Path

import numpy as np
from scipy.ndimage import uniform_filter1d

from prepare_station_effects import RATE, read, write
from prepare_station_music import fade, peak
from prepare_station_revision import band, frames, loop


def take(downloads, prefix):
    path, = downloads.glob(prefix + "*.mp3")
    return path


def place(track, signal, at):
    start = frames(at)
    track[start:start + len(signal)] += signal


def detents(downloads, output, decoder):
    source = downloads / "koiroylers-gear-click-351962.mp3"
    windows = ((.035, .108), (.193, .272), (.413, .489), (.617, .687),
               (.895, .971), (1.728, 1.816))
    clicks = [fade(band(read(decoder, source, 1, start, end), 95, 7800), .002, .014)
              for start, end in windows]
    gain = 10 ** (-7 / 20) / max(np.max(np.abs(click)) for click in clicks)
    for index, click in enumerate(clicks, 1):
        write(output, f"RadioDetent{index:02d}", click * gain)


def dish_and_t2(originals, downloads, output, decoder, motor, latch):
    dish = np.zeros((frames(8.2), 1), np.float32)
    motion = peak(fade(band(motor, 62, 4600), .23, .76), -14)
    place(dish, motion, .10)
    contact = peak(fade(band(latch, 72, 5000), .04, .37), -20)
    place(dish, contact, .18)
    write(output, "DishTurn", dish)

    tape = read(decoder, originals / "TapeT2.wav", 1, 0, 64)
    tape[frames(9.94):frames(10.34)] *= .03
    knocks = read(decoder, take(downloads, "Two_distinct_gentle__#1-"), 1, 1.77, 2.26)
    place(tape, peak(fade(band(knocks, 105, 3900), .010, .07), -15), 9.97)
    tape[frames(29.185):frames(37.38)] *= .035
    cassette_motion = peak(fade(dish[:frames(8.12)].copy(), .15, .52), -12)
    place(tape, cassette_motion, 29.21)
    write(output, "TapeT2", tape)


def night_tx(originals, output, decoder, rng):
    track = read(decoder, originals / "NightTX.wav", 1, 0, 13)
    time = np.arange(len(track)) / RATE
    vocal = band(track, 440, 3250)
    energy = uniform_filter1d(np.abs(vocal[:, 0]), frames(.09))
    room_for_effects = 1 - .79 * np.clip(energy * 40, 0, 1)
    rise = np.interp(time, [0, .14, .62, 1.0, 5.5, 8.3, 9.15, 10.65, 11.58, 11.92],
                     [0, .23, .86, .38, .56, .45, 1, .82, .72, 0])
    pressure = (.069 * np.sin(2 * np.pi * (56 * time + .23 * time**2)) +
                .036 * np.sin(2 * np.pi * (63 * time - .12 * time**2)) +
                .016 * np.sin(2 * np.pi * (134 * time + .75 * time**2)))
    static = band(rng.standard_normal((len(time), 1)), 550, 3550)[:, 0]
    relay = np.interp(time, [0, .055, .11, .19, .31, .52, .64], [0, .03, .34, .22, .07, .015, 0])
    track[:, 0] += (pressure + .044 * static) * rise * room_for_effects + relay * static
    echo = band(track[frames(9.19):frames(10.48)], 750, 2200)
    place(track, fade(echo * .16, .11, .17), 10.42)
    write(output, "NightTX", track)
    write(output, "NightTXReverse", track[::-1])


def room_and_pencil(originals, downloads, output, decoder, rng, motor):
    layer = np.tile(read(decoder, originals / "RoomTone.wav", 2, 0, 30), (2, 1))
    old_metal = band(read(decoder, downloads / "scrape-metallic-dark-screech_f1sytd4_.mp3", 1, 0, 7), 95, 1450)
    distant_motor = band(motor, 60, 780)
    rumble = band(read(decoder, take(downloads, "Low_vast_rumble_from_#2-"), 1, 0, 12), 25, 165)
    cues = ((2.2, old_metal, -28, .38), (7.1, distant_motor, -34, .75),
            (13.3, rumble, -29, .56), (18.4, old_metal[::-1], -32, .81),
            (24.3, distant_motor, -31, .29), (29.15, old_metal, -30, .60),
            (34.7, rumble[::-1], -30, .32), (40.0, distant_motor, -32, .72),
            (45.5, old_metal[::-1], -33, .41))
    for at, source, gain, pan in cues:
        length = min(len(layer) - frames(at) - frames(.45), len(source))
        sound = peak(fade(source[:length].copy(), .25, .60), gain)
        place(layer, sound * np.sqrt([1 - pan, pan]), at)
    write(output, "RoomTone", layer)

    seconds = 3.1
    time = np.arange(frames(seconds)) / RATE
    paper = band(rng.standard_normal((len(time), 1)), 450, 5200)
    grit = band(rng.standard_normal((len(time), 1)), 1050, 2300)
    envelope = (.61 + .20 * np.sin(2 * np.pi * 7.4 * time) + .18 * np.sin(2 * np.pi * 3.27 * time))
    texture = paper * envelope[:, None] + .37 * grit
    pencil = loop(texture, .17)
    write(output, "PencilStroke", peak(pencil, -16))


def prepare(originals, downloads, output, decoder):
    output.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(153450)
    detents(downloads, output, decoder)
    chair = read(decoder, originals / "ChairStand.wav", 1, 0, .252)
    write(output, "ChairStand", peak(fade(chair, .010, .043), -14))
    motor = read(decoder, take(downloads, "A_huge_old_satellite_#3-"), 1, 0, 8)
    latch = read(decoder, take(downloads, "A_huge_old_satellite_#2-"), 1, 2.74, 4.21)
    dish_and_t2(originals, downloads, output, decoder, motor, latch)
    night_tx(originals, output, decoder, rng)
    room_and_pencil(originals, downloads, output, decoder, rng, motor)
    score = read(decoder, downloads / "background.mp4", 2, 28.5, 57.4)
    write(output, "BadFinaleMusic", peak(loop(score, 2.25), -3.5))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("originals", "downloads", "output", "decoder"):
        parser.add_argument(name, type=Path)
    prepare(**vars(parser.parse_args()))
