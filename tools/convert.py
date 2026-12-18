#!/usr/bin/env python3
"""Convert a MIDI or the Python game's exported song_data.h to firmware data."""
import argparse
import json
import re
from pathlib import Path

if __package__:
    from .midi import read_midi, drum_duration
    from .chart import RATE, LEAD_IN_SAMPLES, build_chart, chart_for_midi
else:
    from midi import read_midi, drum_duration
    from chart import RATE, LEAD_IN_SAMPLES, build_chart, chart_for_midi

ROOT = Path(__file__).resolve().parents[1]


def from_export(path):
    data = path.read_text()
    if not re.search(r'#define\s+SONG_SAMPLE_RATE\s+16000u?\b', data):
        raise ValueError('Expected 16 kHz song_data.h from the Python game')
    notes = re.search(r'song_notes\[\]\s*=\s*\{(.*?)\};', data, re.S)[1]
    events = re.search(r'song_events\[\]\s*=\s*\{(.*?)\};', data, re.S)[1]
    def rows(text):
        return [tuple(map(int, row)) for row in re.findall(r'\{\s*(\d+)u?\s*,\s*(\d+)u?\s*,\s*(\d+)u?\s*\}', text)]
    starts, ends = {}, {}
    for sample, index, on in rows(events):
        (starts if on else ends)[index] = sample
    return [dict(start=starts[i], end=ends[i], pitch=pitch, velocity=velocity, part=part)
            for i, (part, pitch, velocity) in enumerate(rows(notes))]


def sample_notes(notes):
    sampled = []
    for note in notes:
        end = note['start'] + drum_duration(note['pitch']) if note['part'] == 2 else note['end']
        sampled.append(dict(note, start=round(note['start']*RATE)+LEAD_IN_SAMPLES,
                            end=round(end*RATE)+LEAD_IN_SAMPLES))
    return sampled


def convert(notes, symbol, chart_path=None, shared=False, emit_notes=True):
    notes.sort(key=lambda n:n['start'])
    chords = build_chart(notes, chart_path)
    metadata = json.loads(chart_path.read_text(encoding='utf-8')) if chart_path else {}
    timed = metadata.get('version') == 2
    holds = {}
    triggers = {(start, lane): indexes for start, lane, indexes in chords}
    for sample, lane, duration in metadata.get('holds', []):
        start = sample+LEAD_IN_SAMPLES
        key = (start, lane)
        if key in holds or key not in triggers or not 1 <= duration <= 65535:
            raise ValueError('Invalid hold head or duration')
        tail = start+duration
        if not any(notes[i]['part']==0 and notes[i]['start']==start and notes[i]['end']>=tail
                   for i in triggers[key]):
            raise ValueError('Hold must follow a sustained melody note')
        if any(other_lane==lane and start<other_start<tail+RATE//10 for other_start,other_lane in triggers):
            raise ValueError('Hold overlaps the next input on its lane')
        holds[key] = duration
    if timed:
        # A hit can be up to 100 ms early or late. Bound pending entries even if
        # nearby triggers are hit at opposite ends of their judgment windows.
        events = []
        judgment = RATE*100//1000
        for start, _, indexes in chords:
            for index in indexes:
                note_start = notes[index]['start']
                if note_start > start:
                    events.extend(((start-judgment, 1), (note_start+judgment+1, -1)))
        pending = peak = 0
        for _, change in sorted(events):
            pending += change
            peak = max(peak,pending)
        if peak > 32:
            raise ValueError(f'Timed chart may exceed the firmware pending-note limit: {peak}/32')
    if not chords or len(notes)>65535 or len(chords)>8192:
        raise ValueError('Need 1–8192 playable notes and at most 65535 source notes')
    duration = metadata.get('duration_samples', 0)
    if type(duration) is not int or duration < 0:
        raise ValueError('Invalid source duration')
    # MIDI end-of-track padding is not playable audio. Use the longest
    # actual voice (including drums) or hold, then allow for late input.
    last_voice = max(n['end'] for n in notes)
    last_hold = max((t + length for (t, _), length in holds.items()), default=0)
    end = max(last_voice, last_hold) + RATE*2//5
    if end > 180 * RATE:
        raise ValueError('Song exceeds 180 seconds')
    ids = [i for _, _, indexes in chords for i in indexes]
    playable = set(ids)
    lines = []
    if emit_notes:
        lines.extend(('#include "rhythm.h"', 'static const RgNote notes[] = {'))
        for index,n in enumerate(notes):
            pitch = n['pitch']
            length = n['end']-n['start']
            freq = (95 if pitch in (35,36) else 180) if n['part']==2 else 440*2**((pitch-69)/12)
            step = round(freq*(2**32)/RATE)
            part = n['part']
            velocity=n['velocity']
            if not shared:
                if part==0 and index not in playable:
                    part = 'RG_AUTO_MELODY'
                if timed and part and index in playable:
                    part = f'RG_MANUAL_NOTE | {part}'
            if shared:
                if not (0 <= n['start'] < 1<<22 and 0 < length < 1<<24 and 0 <= pitch < 128 and 0 <= part < 8):
                    raise ValueError('Shared note exceeds packed record limits')
                lines.append(f"    {{.start={n['start']}u, .length={length}u, .step={step}u, .pitch={pitch}, .velocity={velocity}, .part={part}}},")
            else:
                lines.append(f"    {{{n['start']}u, {max(1,length)}u, {step}u, {pitch}, {velocity}, {part}}},")
        lines.append('};')
    chart_name = f'{symbol}_chart' if shared else 'chart'
    ids_name = f'{symbol}_ids' if shared else 'ids'
    mask_name = f'{symbol}_manual' if shared else '0'
    if shared:
        mask=bytearray((len(notes)+7)//8)
        for index in playable:
            mask[index//8]|=1<<(index%8)
        lines.extend((f'static const uint8_t {mask_name}[] = {{',
                      '    '+', '.join(map(str,mask)), '};'))
    payload, chart_rows = [], []
    for start,lane,indexes in chords:
        if len(indexes) >= 0x4000 or len(payload)>65535:
            raise ValueError('Too many source notes for a chart trigger')
        count = f'RG_TIMED_NOTES | {len(indexes)}' if timed else str(len(indexes))
        duration = holds.get((start,lane))
        if duration:
            count = f'RG_HOLD_NOTE | {count}'
        chart_rows.append(f'    {{{start}u, {len(payload)}, {count}, {lane}}},')
        payload.extend(indexes)
        if duration:
            payload.append(duration)
    stars=metadata.get('stars',0)
    if type(stars) is not int or not 0<=stars<=10:
        raise ValueError('Invalid difficulty rating')
    lines.extend((f'static const uint16_t {ids_name}[] = {{', '    '+', '.join(map(str,payload)), '};',
                  f'static const RgChart {chart_name}[] = {{', *chart_rows))
    lines.extend(('};', f'const RgSong {symbol} = {{notes, {len(notes)}, {chart_name}, {len(chords)}, {ids_name}, {end}u, {mask_name}, {stars}}};', ''))
    print(f'{len(notes)} source notes, {len(chords)} playable notes, {sum(n["part"]==2 for n in notes)} drum notes')
    return '\n'.join(lines)


def c_identifier(value):
    if not re.fullmatch(r'[a-zA-Z_][a-zA-Z_0-9]*', value):
        raise argparse.ArgumentTypeError('Expected a C identifier')
    return value


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('source', type=Path)
    parser.add_argument('-o','--output', type=Path, default=ROOT/'generated/song.c')
    parser.add_argument('--symbol', type=c_identifier, default='player_song')
    parser.add_argument('--difficulty', choices=('easy','normal','hard','expert'), default='hard')
    args = parser.parse_args()
    chart_path = None
    if args.source.suffix.lower()=='.h':
        if args.difficulty!='hard':
            parser.error('This difficulty requires a MIDI and its chart')
        notes=from_export(args.source)
    else:
        notes=read_midi(args.source)
        chart_path = chart_for_midi(args.source,args.difficulty)
        if args.difficulty!='hard' and chart_path is None:
            parser.error('Requested chart sidecar is missing')
        notes=sample_notes(notes)
    args.output.parent.mkdir(exist_ok=True,parents=True)
    args.output.write_text(convert(notes,args.symbol,chart_path))


if __name__=='__main__':
    main()
