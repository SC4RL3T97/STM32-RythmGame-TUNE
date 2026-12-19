# Turn one MIDI file into three charts

[한국어](MUSIC.md) · **English** · [Home](../README.en.md) · [Scoring](ENGINE.en.md)

Use [Chart Studio](EDITOR.en.md) for visual editing. For the manual instructions below, use `.tune/catalog.json` if it exists. Otherwise use the root catalog.

## Add a second song

1. Open [Test.mid](../midi/Test.mid) in a MIDI editor such as FL Studio. Edit the melody, backing and drums independently. Keep the track names below.
2. Export as `midi/MyLoop.mid` so the sample remains available. Use Standard MIDI File type 1 with PPQN timing to preserve separate tracks. The parser also accepts type 0. SMPTE timing is unsupported.
3. Add a second entry to [catalog.json](../catalog.json) as shown below. Match the BPM and preview range to your song.
4. Follow the [build instructions](../README.en.md). Run `python -B build.py` at the repository root, then flash the new `build/TUNE.bin`. The prebuilt release contains only the sample.

| Track name | Role | Sample arrangement |
|---|---|---|
| Main - Playable | Player melody | Channel 1. Simultaneous pitches share one key. |
| Backing | Automatic accompaniment | Channel 2 for bass and harmony |
| Drums | Percussion | MIDI channel 10. Kick 36, snare 38 and hi-hat 42 |

Preserve track names. Without them, the reader uses pitch and instrument program to infer parts, so a low melody could become backing. Channel 10 always takes precedence for drums.

### Two-song catalog

```json
[
  {"id":"Test","slot":1,"revision":1,"title":"PULSE LAB","artist":"TUNE","bpm":120,"beat":8,"beats":24,"midi":"Test.mid"},
  {"id":"MyLoop","slot":2,"revision":1,"title":"MY LOOP","artist":"TUNE","bpm":120,"beat":8,"beats":24,"midi":"MyLoop.mid"}
]
```

- Use a C identifier beginning with a letter for `id`. Paths are relative to midi. Give each song a distinct ID, filename stem and slot.
- Keep the same `slot` (1–9) when reordering songs. Change `revision` (0–15) only when existing scores are no longer comparable. A revision change resets that song’s best scores.
- Use uppercase Latin letters and digits. Titles allow 30 characters and artist names 28. See [catalog.py](../tools/catalog.py) for punctuation.
- `beat` sets the preview start and `beats` sets its length. At 120 BPM the example starts four seconds into the music and plays for twelve seconds. Keep the preview within the song. Check the fixed-BPM count-in and preview separately for songs with tempo changes.
- The converter allows up to 180 seconds including lead-in and tail, 8,192 inputs per difficulty and 65,535 notes per song. Flash can fill up sooner.

During development, the NUCLEO-F401RE ran six songs with three difficulty charts each (18 charts in total). Use six as a reference. Check the final BIN size after each addition because note counts, charts and spectrum data vary by song.

## How the four lanes are assigned

[arrange.py](../tools/arrange.py) takes timing from melody onsets. Simultaneous pitches share a key. Lane selection follows a repeating pattern, with adjustments for occupied lanes and repeated taps. Pitch does not determine the button.

| Mode | Minimum melody gap | Preferred pattern | Inputs in Test.mid | Holds included | Added drum hits |
|---|---:|---|---:|---:|---:|
| EASY | 375 ms | ACBD | 60 | 0 | 0 |
| HARD | 262.5 ms | ADBCDBCA | 68 | 4 | 8 |
| EXPERT | 100 ms | ACBDADBCBDACBCAD | 113 | 4 | 11 |

Easy and Hard play skipped notes automatically. Expert groups closer notes with the previous input while preserving their delays. On Hard and Expert, a note can become a hold if at least 375 ms remains after reserving 100 ms before the next input. Holds are capped at four seconds. Otherwise, a simultaneous kick or snare may add a second key on the other hand if both neighboring gaps are at least 200 ms. The generator checks every eighth melody input on Hard and every fourth on Expert, starting with the first. Levels 2, 4 and 6 are fixed labels.

## Edit a chart by hand

Build once, then copy all three charts. Set `"manual": true` on the corresponding song in the catalog.

```sh
mkdir -p charts/MyLoop
for mode in easy hard expert; do
  cp "generated/MyLoop.$mode.chart.json" "charts/MyLoop/$mode.chart.json"
done
```

For example, if you copied Test.mid unchanged, the second entry in `charts/MyLoop/expert.chart.json` under `triggers` is `[8000, 2, [1]]`. Change it to `[8000, 3, [1]]` to move the note at 0.5 seconds from C to D. Keep `"manual": true` on MyLoop and rebuild. `generated/` is overwritten in automatic mode. If you change the MIDI, back up your edits and regenerate matching charts.

Times use 16,000 samples per second. The converter adds the two-second lead-in. Lanes 0–3 map to A–D.

| Field | Row format |
|---|---|
| triggers | [time, lane, array of melody indices] |
| holds | [time, lane, duration] |
| accents | [time, lane, index in all notes, part, pitch] |

Move the corresponding hold whenever its trigger moves. Leave the melody array intact so the converter can check it against the MIDI. Test hand balance, hold conflicts, repetition and chorus density on real buttons. A simulated perfect run cannot tell you whether a chart feels comfortable. Git ignores personal MIDI, manual charts and firmware binaries by default.

To restore the sample, `python tools/template.py` overwrites `midi/Test.mid`.
