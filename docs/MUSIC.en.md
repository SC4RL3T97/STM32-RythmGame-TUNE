# Turn one MIDI file into three charts

[한국어](MUSIC.md) · **English** · [Home](../README.en.md) · [Scoring](ENGINE.en.md)

## Replace the sample

1. Open [Pulse.mid](../midi/Pulse.mid) in a MIDI editor such as FL Studio. Solo each track, then change the first bar of the melody.
2. Keep the track names and tempo. Export to `midi/MyLoop.mid`. Type 1 with PPQN timing is recommended. The reader accepts MIDI types 0 and 1 with PPQN timing. SMPTE timing is unsupported.
3. Edit the first entry in [catalog.json](../catalog.json). Set `midi` to `MyLoop.mid`, `title` to `MY LOOP` and `revision` to 2. Update `bpm` if you changed the tempo.
4. Run `python -B build.py` from the repository root. Inspect `generated/` for charts. Flash `build/TUNE.bin`. To restore the original sample, run `python tools/template.py`. This overwrites Pulse.mid. Restore the corresponding catalog entry too.

## How tracks become inputs

| Track name | Role | Sample arrangement |
|---|---|---|
| Main - Playable | Player melody | Channel 1. Simultaneous pitches share one key. |
| Backing | Automatic accompaniment | Channel 2 for bass and harmony |
| Drums | Percussion | MIDI channel 10. Kick 36, snare 38 and hi-hat 42 |

Preserve track names. Without them, the reader uses pitch and instrument program to infer parts, so a low melody could become backing. Channel 10 always takes precedence for drums.

The default generator in [pack.py](../tools/pack.py) provides a starting point for playtesting. Easy uses single taps with at least 375 ms between attacks. Hard allows 262.5 ms and Expert allows 100 ms. Melody notes omitted on lower difficulties play automatically. Expert groups closely spaced pitches under one press and preserves their relative delays. When spacing permits, sustained pitches become holds and kick or snare hits become opposite-hand chord accents. The sample levels 2, 4 and 6 are display values.

## Add another song

Keep the first JSON object. Append an object like this to the same array and provide the corresponding MIDI.

```json
{"id":"MyLoop","slot":2,"revision":1,"title":"MY LOOP","artist":"TUNE","bpm":120,"beat":8,"beats":24,"midi":"MyLoop.mid"}
```

- Use a C identifier beginning with a letter for `id`. Paths are relative to midi. Give each song a distinct ID, filename stem and slot.
- Keep the same `slot` (1–9) when reordering songs. Change `revision` (0–15) only when existing scores are no longer comparable. A revision change resets that song’s best scores.
- Use uppercase Latin letters and digits. Titles allow 30 characters and artist names 28. See [catalog.py](../tools/catalog.py) for punctuation.
- `beat` sets the preview start and `beats` sets its length. At 120 BPM the example starts four seconds into the music and plays for twelve seconds. Keep the preview within the song. Check the fixed-BPM count-in and preview separately for songs with tempo changes.
- The converter allows up to 180 seconds including lead-in and tail, 8,192 inputs per difficulty and 65,535 notes per song. Flash can fill up sooner.

## Edit a chart by hand

Build once, then copy all three charts. Set `"manual": true` on the corresponding song in the catalog.

```sh
mkdir -p charts/Pulse
for mode in easy hard expert; do
  cp "generated/Pulse.$mode.chart.json" "charts/Pulse/$mode.chart.json"
done
```

Times use 16,000 samples per second. The converter adds the two-second lead-in. Lanes 0–3 map to A–D.

| Field | Row format |
|---|---|
| triggers | [time, lane, array of melody indices] |
| holds | [time, lane, duration] |
| accents | [time, lane, index in all notes, part, pitch] |

Move the corresponding hold whenever its trigger moves. Leave the melody array intact so the converter can check it against the MIDI. Test hand balance, hold conflicts, repetition and chorus density on real buttons. A simulated perfect run cannot tell you whether a chart feels comfortable. Git ignores personal MIDI, manual charts and firmware binaries by default.
