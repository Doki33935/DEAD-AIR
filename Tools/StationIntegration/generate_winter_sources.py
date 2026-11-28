"""Generate original, reproducible winter look-development textures and PCM effects."""
import argparse
from pathlib import Path
import wave

import numpy as np
from PIL import Image


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def blend(a, b, t):
    t = np.asarray(t)[..., None]
    return a + (b - a) * t


def rgb(*channels):
    return np.array(channels, dtype=np.float32)


def save_rgb(path, pixels):
    Image.fromarray(np.uint8(np.clip(pixels, 0, 255))).save(path, optimize=True)


def winter_panorama(path):
    width, height = 4096, 1024
    theta = np.linspace(-np.pi, np.pi, width, dtype=np.float32)[None, :]
    height_angle = np.linspace(0.85, -0.85, height, dtype=np.float32)[:, None]
    band = np.exp(-((height_angle - 0.035) / 0.18)**2)
    sky = blend(rgb(32, 30, 72), rgb(102, 73, 116), band)
    glow = np.exp(-((theta - 0.84) / 0.72)**2 - ((height_angle - 0.10) / 0.27)**2)
    sky = blend(sky, rgb(151, 99, 138), glow * 0.61)
    clouds = (np.sin(theta * 9 + height_angle * 93)
              + 0.7 * np.sin(theta * 19 - height_angle * 161 + 1)
              + 0.4 * np.sin(theta * 37 + height_angle * 209))
    sky = blend(sky, rgb(58, 52, 96), smooth(clouds * 0.22 + 0.1)
                * np.exp(-((height_angle - 0.31) / 0.34)**2) * 0.56)

    def mountain(layer, phase, bottom, picks, rock, snow, fog):
        horizon = bottom + 0.028 * np.sin(theta * 6 + phase)
        for center, peak, span in picks:
            separation = np.angle(np.exp(1j * (theta - center)))
            horizon = np.maximum(horizon, bottom + peak
                                 * np.maximum(0, 1 - np.abs(separation) / span)**1.35)
        for level in (12, 23, 41, 72, 119, 179):
            horizon += (0.14 / level) * np.sin(theta * level + phase * level)
        depth = horizon - height_angle
        face = np.gradient(horizon[0])
        gully = 0.5 + 0.23 * np.sin(theta * (101 + phase * 5) + height_angle * 160)
        gully += 0.15 * np.cos(theta * 179 - height_angle * 85 + phase)
        detail = np.sin(theta * 385 + height_angle * 257) * np.sin(theta * 521 - height_angle * 352)
        lit = smooth(0.55 + (face * 115)[None, :] + 0.25 * gully + 0.05 * detail)
        cover = smooth(0.78 - depth * 1.95 + lit * 0.58 + gully * 0.25)
        surface = blend(rock, snow, cover * (0.55 + 0.45 * lit))
        haze = np.exp(-((height_angle + 0.075) / 0.14)**2) * fog
        surface = blend(surface, rgb(66, 122, 127), haze)
        return blend(layer, surface, smooth((depth + 0.0015) / 0.0035))

    sky = mountain(sky, 1, 0.025,
                   [(-2.6, .28, .8), (-.55, .24, .63), (.36, .36, .61),
                    (.86, .27, .45), (1.62, .29, .7), (2.6, .26, .83)],
                   rgb(60, 51, 88), rgb(138, 125, 153), .72)
    sky = mountain(sky, 2, -0.07,
                   [(-2.4, .27, .9), (-.76, .35, .89), (.45, .29, .63),
                    (.78, .31, .52), (1.39, .26, .69), (2.28, .38, .68)],
                   rgb(34, 47, 68), rgb(136, 162, 179), .61)
    sky = mountain(sky, 3, -0.20,
                   [(-2.4, .40, .68), (-.72, .39, 1.12), (.05, .30, .38),
                    (1.30, .32, .49), (1.72, .29, .57), (2.46, .42, .81)],
                   rgb(25, 41, 59), rgb(116, 149, 164), .33)
    save_rgb(path, sky)


def speaker_texture(directory):
    n = 512
    y, x = np.mgrid[:n, :n].astype(np.float32) * (2 * np.pi / n)
    rng = np.random.default_rng(4623)
    grain = rng.normal(0, .022, (n, n)) + .012 * np.sin(x * 79 + y * 54)
    grain += .014 * np.cos(x * 4 + y * 6) * np.sin(x * 2 - y * 3)
    save_rgb(directory / 'MouldedPlastic.png', blend(rgb(0, 0, 0), rgb(255, 255, 255), .72 + grain))


def computer_audio(directory):
    rate = 44100
    rng = np.random.default_rng(1999)

    def save(name, signal):
        samples = np.int16(np.clip(signal, -1, 1) * 32767)
        with wave.open(str(directory / (name + '.wav')), 'wb') as file:
            file.setparams((1, 2, rate, 0, 'NONE', 'not compressed'))
            file.writeframes(samples.astype('<i2').tobytes())

    def click(t, delay, weight):
        elapsed = np.maximum(t - delay, 0)
        noise = rng.normal(0, 1, t.shape)
        ring = .34 * np.sin(np.pi * 2 * elapsed * 1040)
        return (elapsed > 0) * weight * (ring + .35 * noise) * np.exp(-elapsed / .0043)

    t = np.arange(int(.125 * rate)) / rate
    save('MouseClick', click(t, .003, .62) + click(t, .047, .24))
    t = np.arange(int(.27 * rate)) / rate
    relay = click(t, .004, .8) + click(t, .021, .43)
    save('PowerSwitch', relay + .15 * np.sin(2 * np.pi * 186 * t) * np.exp(-t / .028) * smooth(t / .003))
    t = np.arange(4 * rate) / rate
    hum = (.078 * np.sin(2 * np.pi * 50 * t) + .045 * np.sin(2 * np.pi * 100 * t + .4)
           + .028 * np.sin(2 * np.pi * 146.5 * t + .7) + .013 * np.sin(2 * np.pi * 243.5 * t))
    fan = .017 * np.sin(2 * np.pi * 307 * t) + .012 * np.sin(2 * np.pi * 528 * t)
    save('ComputerLoop', hum * (0.9 + .1 * np.sin(2 * np.pi * .5 * t)) + fan)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination', type=Path)
    directory = parser.parse_args().destination
    directory.mkdir(parents=True, exist_ok=True)
    winter_panorama(directory / 'WinterPanorama.png')
    speaker_texture(directory)
    computer_audio(directory)
