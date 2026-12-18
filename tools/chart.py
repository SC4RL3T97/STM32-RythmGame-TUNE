"""Shared four-lane chart mapping for the firmware and Pygame."""
import json
from pathlib import Path

RATE = 16000
LEAD_IN_SAMPLES = 2 * RATE


def chart_for_midi(path, difficulty='hard'):
    suffixes = {
        'easy': ('.easy.chart.json', '.normal.chart.json'),
        'normal': ('.normal.chart.json',),
        'hard': ('.hard.chart.json', '.chart.json'),
        'expert': ('.expert.chart.json',),
    }
    for suffix in suffixes[difficulty]:
        sidecar = Path(path).with_suffix(suffix)
        if sidecar.is_file():
            return sidecar
    return None


def available_difficulties(path):
    return tuple(mode for mode in ('easy', 'hard', 'expert')
                 if mode == 'hard' or chart_for_midi(path, mode) is not None)


def melody_groups(notes):
    groups = []
    for index, note in enumerate(notes):
        if note['part'] != 0:
            continue
        if not groups or note['start'] - groups[-1][0] > RATE // 40:
            groups.append((note['start'], []))
        groups[-1][1].append(index)
    return groups


def build_chart(notes, path=None):
    groups = melody_groups(notes)
    if path is None:
        return [(start, notes[ids[0]].get('lane', index % 4), ids)
                for index, (start, ids) in enumerate(groups)]

    document = json.loads(Path(path).read_text(encoding='utf-8'))
    if document.get('sample_rate') != RATE:
        raise ValueError(f'{path}: unsupported chart sample rate')
    if document.get('version') == 2:
        melody = [i for i, note in enumerate(notes) if note['part'] == 0]
        signature = [[notes[i]['start']-LEAD_IN_SAMPLES, notes[i]['pitch']] for i in melody]
        if document['melody'] != signature:
            raise ValueError(f'{path}: chart does not match the MIDI melody')
        chart, used, positions = [], set(), set()
        for sample, lane, indices in document['triggers']:
            start = sample + LEAD_IN_SAMPLES
            key = (start, lane)
            if (type(sample) is not int or sample < 0 or type(lane) is not int
                    or not 0 <= lane < 4 or key in positions or not indices):
                raise ValueError(f'{path}: invalid trigger at sample {sample}')
            positions.add(key)
            assigned = []
            for index in indices:
                if type(index) is not int or not 0 <= index < len(melody) or index in used:
                    raise ValueError(f'{path}: invalid or repeated melody reference')
                note = melody[index]
                if notes[note]['start'] < start:
                    raise ValueError(f'{path}: melody note is earlier than its trigger')
                used.add(index)
                assigned.append(note)
            chart.append((start, lane, sorted(assigned)))
        if document.get('complete', True) and len(used) != len(melody):
            raise ValueError(f'{path}: every melody note needs a trigger')
        accents = set()
        for sample, lane, index, part, pitch in document.get('accents', []):
            start = sample + LEAD_IN_SAMPLES
            key = (start, lane)
            if (type(sample) is not int or sample < 0 or type(lane) is not int
                    or not 0 <= lane < 4 or key in positions
                    or type(index) is not int or not 0 <= index < len(notes)
                    or index in accents or part not in (1, 2)):
                raise ValueError(f'{path}: invalid accompaniment accent at sample {sample}')
            note = notes[index]
            if (note['start'], note['part'], note['pitch']) != (start, part, pitch):
                raise ValueError(f'{path}: accompaniment accent does not match the MIDI')
            accents.add(index)
            positions.add(key)
            chart.append((start, lane, [index]))
        return sorted(chart)
    if document.get('version') != 1:
        raise ValueError(f'{path}: unsupported chart version')
    rows = document['groups']
    if len(rows) != len(groups):
        raise ValueError(f'{path}: chart does not match the MIDI melody group count')

    chart = []
    for (start, ids), (sample, pitches, lanes) in zip(groups, rows):
        ids = sorted(ids, key=lambda i: notes[i]['pitch'])
        if (start - LEAD_IN_SAMPLES != sample or len(lanes) != len(ids)
                or pitches != [notes[i]['pitch'] for i in ids]):
            raise ValueError(f'{path}: chart does not match the MIDI melody at sample {sample}')
        if any(lane is not None and (type(lane) is not int or not 0 <= lane < 4) for lane in lanes):
            raise ValueError(f'{path}: invalid lane at sample {sample}')
        by_lane = {}
        for lane, index in zip(lanes, ids):
            if lane is not None:
                by_lane.setdefault(lane, []).append(index)
        chart.extend((start, lane, by_lane[lane]) for lane in sorted(by_lane))
    return chart
