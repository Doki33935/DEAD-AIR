"""Prepare mono, 48 kHz dialogue and original system sounds for the first shift and SOS."""
import argparse
from pathlib import Path
import subprocess
import wave

import numpy as np


RATE = 48000


def silence(seconds):
    return np.zeros(round(RATE * seconds), dtype=np.float32)


def envelope(samples, seconds):
    count = min(round(RATE * seconds), len(samples) // 2)
    if count:
        fade = np.linspace(0.0, 1.0, count)
        samples[:count] *= fade
        samples[-count:] *= fade[::-1]
    return samples


def tone(frequency, seconds, peak):
    time = np.arange(round(RATE * seconds)) / RATE
    return envelope((np.sin(2 * np.pi * frequency * time) * peak).astype(np.float32), .026)


def mix(parts):
    return np.concatenate([silence(part) if isinstance(part, (int, float)) else part for part in parts])


def tape_transport(samples, rng):
    index = np.arange(samples.size, dtype=np.float64)
    seconds = index / RATE
    # Slow capstan drift and faster flutter with no change in the nominal length.
    motion = index + 25 * np.sin(2 * np.pi * .68 * seconds) + 4 * np.sin(2 * np.pi * 7.1 * seconds)
    playback = np.interp(motion, index, samples)
    hiss = rng.normal(0, .0024, samples.size)
    hiss[1:] -= .58 * hiss[:-1].copy()
    motor = .0015 * np.sin(2 * np.pi * 86 * seconds)
    return envelope((playback * .94 + hiss + motor).astype(np.float32), .05)


def night_dictation(voice):
    speech = mix([.85, voice, 1.6])
    time = np.arange(speech.size) / RATE
    # The low carrier gathers behind the actual words, then cuts at the relay click.
    rise = np.interp(time, [0., .65, 2.5, 8.0, time[-1] - .55, time[-1]],
                     [0., .18, .3, .59, 1., 0.])
    carrier = (.023 * np.sin(2 * np.pi * 71 * time)
               + .011 * np.sin(2 * np.pi * 76.3 * time)
               + .007 * np.sin(2 * np.pi * (153 * time + .44 * time ** 2)))
    flutter = 1 - .055 * np.sin(2 * np.pi * 4.7 * time) ** 2
    result = speech * flutter * .91 + carrier * rise
    rng = np.random.default_rng(1999)
    for start, gain in ((.16, .055), (.57, .028), (time[-1] - .7, .085)):
        i = round(start * RATE)
        length = round(.155 * RATE)
        t = np.arange(length) / RATE
        transient = (.7 * np.sin(2 * np.pi * 188 * t) + .3 * rng.uniform(-1, 1, length))
        result[i:i + length] += transient * gain * np.exp(-33 * t)
    return envelope(result.astype(np.float32), .06)


def prepare(inbox, output, ffmpeg):
    output.mkdir(parents=True, exist_ok=True)

    def voice(name, gain=-2):
        raw = subprocess.check_output([
            str(ffmpeg), '-nostdin', '-loglevel', 'error', '-i', str(inbox / f'{name}.mp3'),
            '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-',
        ])
        return envelope(np.frombuffer(raw, dtype='<f4').copy() * 10 ** (gain / 20), .01)

    def save(name, samples):
        assert np.max(np.abs(samples)) < 1.0, name
        with wave.open(str(output / f'{name}.wav'), 'wb') as target:
            target.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
            target.writeframes(np.rint(samples * 32767).astype('<i2').tobytes())
        print(f'{name}\t{len(samples) / RATE:.3f} s')

    low, mid, high = [tone(hz, .55, .125) for hz in (440, 880, 1760)]
    pattern = mix([low, .35, mid, .35, high])
    control = mix([.5, low, 2.9, mid, 2.9, high, 2.5])
    save('ControlTape', control)
    save('ControlTapeReverse', control[::-1])
    save('BaseControl', mix([.65, voice('BASIC_Call'), .4, voice('BASIC_Check'), 4.0]))
    save('BaseReceipt', mix([1.3, voice('BASIC_Ack'), .7, voice('BASIC_Intro'), 4.0]))
    save('HeroAck', voice('HERO_Ack', -1))
    save('StationBrief', mix([.3, voice('BASIC_Report'), .7]))
    save('BaseReserve', mix([1.0, voice('BASIC_Reserve'), 3.0]))
    save('NightMail', mix([tone(812, .10, .080), .042, tone(1120, .18, .065)]))

    rng = np.random.default_rng(1979)
    time = np.arange(round(.20 * RATE)) / RATE
    knock = (np.sin(2 * np.pi * 119 * time) * .7 + rng.uniform(-.3, .3, len(time)))
    knock = envelope((.12 * knock * np.exp(-31 * time)).astype(np.float32), .004)
    echo = voice('T1_IAmHere', -1)
    after_knock = voice('T1_AfterKnock', -1)
    # The radio repeats the words just spoken beside the recorder in the same voice.
    radio_repeat = np.interp(np.linspace(0, after_knock.size - 1, echo.size),
                             np.arange(after_knock.size), after_knock)
    frequencies = np.fft.rfftfreq(radio_repeat.size, 1 / RATE)
    speaker_band = frequencies ** 2 / (frequencies ** 2 + 410 ** 2)
    speaker_band *= 1 / (1 + (frequencies / 2250) ** 4)
    reply = np.fft.irfft(np.fft.rfft(radio_repeat) * speaker_band, n=radio_repeat.size).astype(np.float32)
    delayed = round(.046 * RATE)
    speaker = silence(reply.size / RATE + .1)
    speaker[:reply.size] = reply * .78
    speaker[delayed:delayed + reply.size] += reply * .17
    t1_parts = [
        ('', .55), ('', pattern), ('', 1.35),
        ('predecessor', voice('T1_BeforeKnock', -3)),
        ('', 1.1), ('knocks', mix([knock, .30, knock])), ('', 1.0),
        ('predecessor_after_knocks', after_knock), ('', .72),
        ('radio_reply', envelope(speaker, .014)), ('', .62),
        ('predecessor_whisper', voice('T1_NotMe', -2)), ('', 2.15),
    ]
    elapsed = 0.
    for role, part in t1_parts:
        duration = part if isinstance(part, (int, float)) else part.size / RATE
        if role:
            print(f'T1 caption\t{role}\t{elapsed:.3f}\t{elapsed + duration:.3f}')
        elapsed += duration
    tape = mix([part for _, part in t1_parts])
    playback_tape = np.random.default_rng(1999)
    save('TapeT1Forward', tape_transport(tape, playback_tape))
    save('TapeT1Reverse', tape_transport(tape[::-1], playback_tape))
    first = voice('SOS_Climber1_A', -3)
    time = np.arange(len(first)) / RATE
    first *= 10 ** (np.interp(time, [2.68, 2.83, 3.38, 3.53], [0, -3, -3, 0]) / 20)
    sos = mix([.8, first, 1.2, voice('SOS_Climber1_B', -3), .6, echo, .5, voice('SOS_Climber1_C', -4), 4.0])
    save('ClimberSOS', sos)
    save('ThoughtT1', voice('THOUGHTS_1', -1))
    save('ThoughtSOS', voice('THOUGHTS_2', -1))
    tx = night_dictation(voice('NightSpeech', -2))
    save('NightTX', tx)
    save('NightTXReverse', tx[::-1])
    save('ThoughtTX', voice('THOUGHTS_3', -1))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inbox', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('ffmpeg', type=Path)
    args = parser.parse_args()
    prepare(args.inbox, args.output, args.ffmpeg)
