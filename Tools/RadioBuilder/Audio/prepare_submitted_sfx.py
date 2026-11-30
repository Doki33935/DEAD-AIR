from pathlib import Path
import argparse
import subprocess
import wave

import numpy as np
from scipy.signal import butter, sosfiltfilt

RATE = 48000
parser = argparse.ArgumentParser(description="Prepare the submitted ElevenLabs effects for Unreal Engine.")
for name in ("sources", "output", "decoder"):
    parser.add_argument(name, type=Path)
options = parser.parse_args()
decoder = options.decoder
output = options.output
output.mkdir(parents=True, exist_ok=True)


def decode(prefix, number, channels):
    path, = options.sources.glob(f'{prefix}*#{number}-*.mp3')
    pcm = subprocess.check_output([str(decoder), '-v', 'error', '-i', str(path), '-f', 'f32le', '-ar', str(RATE), '-ac', str(channels), '-'])
    return np.frombuffer(pcm, dtype='<f4').reshape(-1, channels).copy()


def fade(samples, attack, release):
    for length, reverse in ((attack, False), (release, True)):
        count = round(length * RATE)
        curve = np.linspace(0, 1, count)[:, None]
        if reverse:
            samples[-count:] *= curve[::-1]
        else:
            samples[:count] *= curve
    return samples


def write(name, samples, peak_db):
    samples = samples * (10 ** (peak_db / 20) / np.max(np.abs(samples)))
    with wave.open(str(output / f'SW_{name}.wav'), 'wb') as wav:
        wav.setnchannels(samples.shape[1])
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        wav.writeframes(np.rint(samples * 32767).astype('<i2').tobytes())
    print(f'{name}: {len(samples)/RATE:.2f}s, {samples.shape[1]} ch, peak {peak_db} dBFS')


def clip(prefix, number, seconds, attack, release):
    samples = decode(prefix, number, 1)
    energy = np.max(np.abs(samples), axis=1)
    active = np.flatnonzero(energy > np.max(energy) * .16)
    start = max(0, active[0] - round(.035 * RATE))
    return fade(samples[start:start + round(seconds * RATE)], attack, release)


room = decode('Quiet_interior_room', 1, 2)[RATE:-RATE]
window = round(2 * RATE)
weights = np.linspace(0, 1, window)[:, None]
loop = np.concatenate((room[-window:] * (1 - weights) + room[:window] * weights, room[window:-window]))
loop = np.roll(loop, -window // 2, axis=0)
write('RoomTone', loop, -24)
write('TerminalReject', clip('An_old_terminal_reje', 2, .42, .012, .10), -17)
write('DishStart', clip('A_huge_old_satellite', 2, 2.4, .02, .45), -13)
rumble = decode('Low_vast_rumble_from', 1, 1)
rumble = sosfiltfilt(butter(3, (24, 220), btype='bandpass', fs=RATE, output='sos'), rumble, axis=0)
write('MountainRumble', fade(rumble[:9 * RATE], .8, 2.2), -19)
write('InspectorKnock', clip('Two_distinct_gentle', 1, 2.1, .008, .28), -12)
write('ChairStand', clip('Subtle_weight_shift', 2, 1.25, .012, .22), -17)
write('NotebookOpen', clip('One_worn_notebook_pa', 2, 1.0, .012, .20), -21)
