"""Mix the supplied final-act clips and synthesize original scene effects."""
import argparse
from pathlib import Path
import wave

import numpy as np

from prepare_story_pilot import RATE, envelope, mix, silence
import subprocess


def build(source, output, decoder):
    output.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(1999)
    captions = []

    def voice(name, peak=.68):
        pcm = subprocess.check_output([
            str(decoder), '-nostdin', '-loglevel', 'error', '-i', str(source / (name + '.mp3')),
            '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-',
        ])
        signal = np.frombuffer(pcm, dtype='<f4').copy()
        signal *= peak / max(float(np.max(np.abs(signal))), .001)
        return envelope(signal, .012)

    def write(name, signal):
        samples = np.rint(np.clip(signal, -.98, .98) * 32767).astype('<i2')
        with wave.open(str(output / (name + '.wav')), 'wb') as file:
            file.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
            file.writeframes(samples.tobytes())

    def sequence(name, parts):
        offset = 0
        for part, caption in parts:
            size = round(part * RATE) if isinstance(part, (int, float)) else len(part)
            if caption:
                captions.append(f'{name}\t{offset / RATE:.3f}\t{(offset + size) / RATE:.3f}\t{caption}')
            offset += size
        write(name, mix([part for part, _ in parts]))

    def clock(seconds):
        return np.arange(round(RATE * seconds)) / RATE

    def knock(freq, seconds=.18):
        t = clock(seconds)
        return (.19 * np.exp(-28 * t) * (.7 * np.sin(2 * np.pi * freq * t) +
                .3 * rng.uniform(-1, 1, len(t)))).astype(np.float32)

    t = clock(8.2)
    acceleration = np.sin(np.pi * np.minimum(t / 8.2, 1))
    motor = (.19 * acceleration * (np.sin(2 * np.pi * (48 * t + 1.6 * t ** 2)) +
             .42 * np.sin(2 * np.pi * (93 * t + 3.4 * t ** 2)))).astype(np.float32)
    metal = (.09 * acceleration * np.sin(2 * np.pi * (203 * t + 1.7 * np.sin(t * 4))) *
             (.42 + .58 * np.sin(2 * np.pi * t * 2.31) ** 4)).astype(np.float32)
    dish = envelope(motor + metal, .55)
    write('DishTurn', dish)
    write('InspectorKnock', mix([knock(158), .23, knock(127), .15]))
    t = clock(6.0)
    road = (.10 * np.exp(-t * .46) * (np.sin(2 * np.pi * (91 * t - 2.2 * t ** 2)) +
            .4 * np.sin(2 * np.pi * (168 * t - 4.4 * t ** 2)))).astype(np.float32)
    road[:round(1.40 * RATE)] += mix([knock(91, .16), .20, knock(78, .19), .18, knock(68, .34), .33])
    write('InspectorDeparture', envelope(road, .07))

    tape_a = voice('T2_A')
    tape_b = voice('T2_B')
    split = round(6.65 * RATE)
    tape_b_first, tape_b_later = tape_b[:split], tape_b[split:]
    sequence('TapeT2', [
        (.85, ''), (tape_a, '[Предшественник] Оно передало мою запись. На базу. Всё, что я говорил здесь один. Я не нажимал передачу. Слышишь? Не нажимал.'),
        (1.0, ''), (knock(119), ''), (2.1, ''), (tape_b_first, '[Предшественник] Я вытащил кассеты. Спрятал. Чтобы больше никто… Это было не для них.'),
        (tape_b_later, '[Предшественник] Но ночью оно опять заговорило. Сначала моим голосом. Потом голосом человека, которого здесь уже нет. Они говорят одно и то же. Будто это один рот.'),
        (dish * .60, '[Скрип металла]'), (.9, ''),
        (voice('T2_C1_Turn'), '[Предшественник] Нет. Нет, не сюда. Тарелка поворачивается к дому.'), (1.1, ''),
        (voice('T2_C2_Peak'), '[Предшественник] Я выключил радио. Почему я всё ещё слышу?!'), (2.4, ''),
        (voice('T2_C3_Warning', .48), '[Предшественник] Если найдёшь, напиши на базу. Не разбирайся один. Пусть приедут.'), (1.7, ''),
        (voice('T1_IAmHere', .30), '[Далёкий голос] Я здесь.'), (.65, ''),
        (voice('T1_NotMe', .45), '[Предшественник] Это не я…'), (.45, ''),
    ])
    sequence('OffPlea', [(.4, ''), (voice('OFF_Plea'), 'Не выключай… Пожалуйста. Я ещё здесь.'), (.7, '')])
    sequence('OffWarning', [(.15, ''), (voice('OFF_Warning'), 'Не трогай.'), (.25, '')])

    merged = [voice(name, .34) for name in ('BAD_Merged_Base', 'BAD_Merged_Climber1', 'BAD_Merged_Predecessor')]
    chorus = silence(max(len(clip) for clip in merged) / RATE + .08)
    for index, clip in enumerate(merged):
        offset = round(.025 * RATE * index)
        chorus[offset:offset + len(clip)] += clip * (.75 if index == 0 else .61)
    sequence('BadVoices', [
        (.25, ''), (voice('BAD_Climber', .52), '[Голос альпиниста] Больше не нужно говорить.'), (.36, ''),
        (voice('BAD_Base_withoutradioedition', .52), '[Голос с базы] Твой голос…'), (.05, ''),
        (voice('BAD_Predecessor', .52), '[Голос предшественника] …уже здесь.'), (.44, ''),
        (chorus, '[Голоса] Молчи. Мы ответим.'), (.8, ''),
    ])
    for index, cue in enumerate(('ThoughtBox', 'ThoughtT2', 'ThoughtDeparture'), 4):
        write(cue, voice(f'THOUGHTS_{index}', .65))
    (output / 'captions.tsv').write_text('\n'.join(captions) + '\n', encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('source', 'output', 'decoder'):
        parser.add_argument(name, type=Path)
    build(**vars(parser.parse_args()))
