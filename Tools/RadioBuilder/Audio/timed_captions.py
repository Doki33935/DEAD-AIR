"""Align the game's authored subtitle text to its audio using a local Russian Vosk model."""
import argparse
import collections
import difflib
import json
from pathlib import Path
import re
import subprocess

from vosk import KaldiRecognizer, Model, SetLogLevel


def words(text):
    return re.findall(r'[а-яё]+', text.lower().replace('ё', 'е'))


def transcript(model, decoder, audio):
    pcm = subprocess.check_output([
        str(decoder), '-nostdin', '-loglevel', 'error', '-i', str(audio),
        '-ac', '1', '-ar', '16000', '-f', 's16le', '-',
    ])
    engine = KaldiRecognizer(model, 16000)
    engine.SetWords(True)
    result = []
    for offset in range(0, len(pcm), 8000):
        if engine.AcceptWaveform(pcm[offset:offset + 8000]):
            result.extend(json.loads(engine.Result()).get('result', []))
    result.extend(json.loads(engine.FinalResult()).get('result', []))
    return result, len(pcm) / 32000


def timings(text, heard, start, end):
    tokens = text.split()
    normalized = [(word, index) for index, token in enumerate(tokens) for word in words(token)]
    candidates = [item for item in heard if start - .08 <= item['start'] < end + .04]
    match = difflib.SequenceMatcher(None, [word for word, _ in normalized],
                                    [item['word'].replace('ё', 'е') for item in candidates], autojunk=False)
    times = {}
    for block in match.get_matching_blocks():
        for step in range(block.size):
            index = normalized[block.a + step][1]
            times.setdefault(index, max(start, candidates[block.b + step]['start']))
    anchors = {-1: max(0., start - .11), len(tokens): end, **times}
    for left, right in zip(sorted(anchors), sorted(anchors)[1:]):
        for index in range(left + 1, right):
            times[index] = anchors[left] + (anchors[right] - anchors[left]) * (index - left) / (right - left)
    return tokens, [min(end - .02, max(start, times[i])) for i in range(len(tokens))], len(anchors) - 2


def cues(repo, finale):
    source = repo / 'Tools/RadioBuilder/Source/RadioBuilder/Private'
    cue_pattern = re.compile(r'{TEXT\("([^"]+)"\),\s*([\d.]+),\s*([\d.]+),\s*TEXT\("([^"]+)"\)}')
    for key, start, end, phrase in cue_pattern.findall((source / 'StoryPilot.inl').read_text(encoding='utf-8-sig')):
        program = key.split('_')[0]
        if program in ('BaseControl', 'BaseReceipt', 'StationBrief', 'BaseReserve', 'ClimberSOS'):
            yield program, float(start), float(end), phrase
    tape_pattern = re.compile(r'{TEXT\("([\d.]+)"\), TEXT\("([\d.]+)"\), TEXT\("([^"]+)"\)}')
    for start, end, phrase in tape_pattern.findall((source / 'StationSpeech.inl').read_text(encoding='utf-8-sig')):
        yield 'TapeT1Forward', float(start), float(end), phrase
    for line in (finale / 'captions.tsv').read_text(encoding='utf-8-sig').splitlines():
        program, start, end, phrase = line.split('\t')
        yield program, float(start), float(end), phrase
    for program, phrase in (
        ('HeroAck', 'Пост принял.'), ('ThoughtT1', 'Кому он ответил?'),
        ('ThoughtSOS', 'Если это правда, они всё ещё там.'), ('ThoughtTX', 'Этой кассеты здесь не было.'),
        ('ThoughtBox', 'Седьмой. Значит, не послышалось.'), ('ThoughtT2', 'Он слышал… то же самое.'),
        ('ThoughtDeparture', 'Всё. Можно уходить.'),
    ):
        yield program, 0., None, '[Я] ' + phrase


def build(repo, audio, finale, model_dir, decoder, output):
    SetLogLevel(-1)
    model = Model(str(model_dir))
    tracks = collections.defaultdict(list)
    for program, start, end, phrase in cues(repo, finale):
        tracks[program].append((start, end, phrase))
    rows = [('ControlTape', .50, 1.05, '[низкий тон]'),
            ('ControlTape', 3.95, 4.50, '[средний тон]'),
            ('ControlTape', 7.40, 7.95, '[высокий тон]')]
    for program, lines in tracks.items():
        wave = audio / f'{program}.wav'
        if not wave.exists():
            wave = finale / wave.name
        heard, duration = transcript(model, decoder, wave)
        aligned = total = 0
        for start, end, phrase in lines:
            end = min(end or duration, duration)
            tag = re.match(r'^\[[^]]+\]', phrase)
            speaker = tag[0] + ' ' if tag else ''
            spoken = phrase[len(speaker):].strip()
            if not spoken:
                rows.append((program, start, end, phrase))
                continue
            tokens, stamp, matches = timings(spoken, heard, start, end)
            aligned += matches
            total += len(tokens)
            current = ''
            for i, token in enumerate(tokens):
                sentence_end = current.endswith(('.', '?', '!')) or (current.endswith('…') and token[0].isupper())
                if sentence_end or len(speaker + current + token) > 63:
                    current = ''
                current = f'{current} {token}'.strip()
                stop = min(stamp[i + 1], stamp[i] + .90) if i + 1 < len(tokens) else end
                if stop > stamp[i]:
                    rows.append((program, stamp[i], stop, speaker + current))
        print(f'{program} {aligned}/{total} matched word starts')
    output.write_text(''.join(f'{program}\t{start:.3f}\t{end:.3f}\t{phrase}\n'
                              for program, start, end, phrase in rows), encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for path in ('repo', 'audio', 'finale', 'model_dir', 'decoder', 'output'):
        parser.add_argument(path, type=Path)
    build(**vars(parser.parse_args()))
