"""Edit the submitted dialogue, tape and mechanism takes into Unreal-ready PCM."""

import argparse
from pathlib import Path

import numpy as np
from scipy.ndimage import uniform_filter1d

from prepare_station_effects import RATE, read, write
from prepare_station_music import fade, peak
from prepare_station_revision import band, frames, loop, speaker_copy


def add(destination, source, start):
    offset = frames(start)
    if offset + len(source) > len(destination):
        raise ValueError(f"Cue at {start:.2f} overruns the timeline")
    destination[offset:offset + len(source)] += source


def prepare(originals, downloads, output, decoder):
    output.mkdir(parents=True, exist_ok=True)

    def take(name, start, end, gain, low=95, high=7000, attack=.01, release=.06):
        samples = read(decoder, downloads / f"{name}.mp3", 1, start, end)
        return peak(fade(band(samples, low, high), attack, release), gain)

    def original(name):
        return read(decoder, originals / f"{name}.wav", 1, 0, 90)

    def save(name, samples):
        if np.max(np.abs(samples)) >= 1:
            raise ValueError(f"Clipping in {name}")
        write(output, name, samples)

    control = original("ControlTape")
    replacement = np.zeros_like(control)
    captions = []
    for asset, text, start, end, position in (
        ("T0_Voice", "Контрольная запись.", .06, 1.32, .20),
        ("T0_Voice_Low", "Низкий.", .17, .82, 1.89),
        ("T0_Voice_Medium", "Средний.", .21, .88, 4.30),
        ("T0_Voice_High", "Высокий.", .34, 1.13, 6.81),
    ):
        voice = take(asset, start, end, -11, 210, 4300)
        add(replacement, voice, position)
        captions.append(("ControlTape", position, position + len(voice) / RATE, text))
    for start, position, label in zip((.50, 3.95, 7.40), (2.77, 5.25, 7.86),
                                      ("низкий", "средний", "высокий")):
        add(replacement, control[frames(start):frames(start + .55)], position)
        captions.append(("ControlTape", position, position + .55, f"[{label} тон]"))
    save("ControlTape", replacement)
    save("ControlTapeReverse", replacement[::-1])

    knocks = ((22.02, take("T1_Window_Knocks 1", .10, .31, -21, 130, 3300)),
              (22.33, take("T1_Window_Knocks 2", .35, .70, -15, 130, 3300)))
    for name, reverse in (("TapeT1Forward", False), ("TapeT1Reverse", True)):
        tape = original(name)
        signal = tape[::-1] if reverse else tape
        start, end = frames(21.90), frames(23.13)
        signal[start:end] *= np.interp(np.arange(end - start),
                                       (0, frames(.08), end-start-frames(.12), end-start-1),
                                       (1., .06, .06, 1.))[:, None]
        for position, effect in knocks:
            add(signal, effect, position)
        save(name, tape)

    sos = original("ClimberSOS")
    distant = take("SOS_Climber2", .10, 2.10, -13, 280, 3700)
    distant = speaker_copy(distant, -14, ((.045, .23), (.09, .12)))
    add(sos, distant, 30.10)
    captions.append(("ClimberSOS", 30.10, 32.12, "Скажи про тарелку."))
    breeze = loop(take("SOS_Wind", .25, 14.75, -31, 83, 1350, .01, .01), 1.1)
    breeze = np.tile(breeze, (int(np.ceil(len(sos) / len(breeze))), 1))[:len(sos)]
    activity = np.sqrt(uniform_filter1d(sos[:, 0] ** 2, size=frames(.19)))
    duck = np.interp(activity, (0, .014, .045), (1., .65, .30))
    sos += fade(breeze, .38, .60) * duck[:, None]
    save("ClimberSOS", sos)

    tape = original("TapeT2")
    for take_name, position, source_start, source_end, level in (
        ("T0_Voice_Iamhere", 58.49, .06, 1.16, -19),
        ("T2_IAmHere_Climber0", 58.62, .10, 1.52, -24),
        ("T2_IAmHere_Climber1", 58.74, .12, 1.63, -28),
    ):
        voice = take(take_name, source_start, source_end, level, 480, 2550)
        add(tape, speaker_copy(voice, level, ((.052, .27), (.11, .13))), position)
    add(tape, take("T2_Tape_Cut", 0, .32, -11, 145, 5800, .002, .06), 62.23)
    save("TapeT2", tape)

    for asset, name, start, end, gain in (
        ("Radio_Power_Click", "RadioPowerOn", .04, .26, -13),
        ("Radio_Power_Click 1", "RadioPowerOff", .08, .29, -15),
        ("Radio_Power_Click  2", "RadioPowerAuto", .15, .36, -11),
        ("Radio_Carrier_Drop 1", "RadioCarrierDrop", 0, .47, -13),
        ("Box07_Lid", "Box07Lid", .25, .92, -15),
        ("Box07_Lining", "Box07Lining", .08, 1.76, -16),
        ("Dish_Motor_Stop", "DishMotorStop", 0, 1.15, -12),
        ("Hero_AfterTX", "HeroAfterTX", .12, 3.90, -8),
    ):
        save(name, take(asset, start, end, gain, attack=.004))

    motor = take("Deck_Wind_Motor", .40, 4.50, -20, 100, 2500)
    save("DeckWindForward", loop(motor, .3))
    reverse = take("Deck_Wind_Motor 2", .18, 4.28, -26, 110, 2750)
    elapsed = np.arange(len(motor)) / RATE
    pitched_motor = np.interp(elapsed * 1.12 % elapsed[-1], elapsed, motor[:, 0])[:, None]
    save("DeckWindReverse", loop(.68 * pitched_motor + .32 * reverse, .3))
    save("EraserRub", loop(take("Eraser_Rub_Loop", .20, 2.76, -16, 110, 5500), .21))

    rows = (f"{program}\t{start:.3f}\t{end:.3f}\t{text}\n" for program, start, end, text in captions)
    (output / "captions.tsv").write_text("".join(rows), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("originals", "downloads", "output", "decoder"):
        parser.add_argument(name, type=Path)
    prepare(**vars(parser.parse_args()))
