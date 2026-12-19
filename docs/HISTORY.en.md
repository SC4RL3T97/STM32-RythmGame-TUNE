# How the design evolved

[한국어](HISTORY.md) · **English** · [Home](../README.en.md)

[Architecture](ARCHITECTURE.en.md) · [Source map](CODE.en.md) · [Resource budgets](RESOURCES.en.md) · [Part choices](PARTS.en.md)

This timeline groups the main decisions from prototype notes, a migration inventory of 42 binaries and public commits. Some intermediate sources were unavailable, so experiments are grouped by date. Prototype build identifiers and public versions are separate.

## Prototype — aligning input and music
The desktop prototype separated melody, backing and drums and mapped notes to four lanes. A single recording made it difficult to omit one missed pitch. The design linked playable notes by index while allowing accompaniment to continue independently. Sample-based timing carried that behavior to the board.

## December 15 — completing a session
- After experimenting with moving backgrounds and transitions, the title settled on a static background and scene fades. Each screen gained explicit button actions.
- Four beats lead into the first note. Work on holds, chords, early taps and song endings accompanied the results breakdown. The 80% hold rule applies to one note. The 80% clear rule applies to the whole score.
- Short and long START actions were separated and a restart fade added. Idle Easy demos preserve manual scores. Stable save slots keep scores with their songs after reordering.

## December 15–16 — reducing output load
| Observation | Change and decision |
|---|---|
| Stale notes or slow transitions | Batched changed rows and alternated patch buffers. Cached digits, key images and beam tables in RAM. Removed full fades when changing tracks. |
| Secondary output competed with audio | After trials disabling the OLED and spectrum, retained the title and updated only eight precomputed bands. Replaced brightness selection with a fixed cap. |
| Bass and dense passages distorted | Moved from a 120 Hz to a 300 Hz filter and adjusted limiting. The 8/3/5 voice allocation gained adaptive attenuation and smoothing during replacement. During play on the board, some speaker noise remained, but it was quiet enough that it no longer interfered with gameplay. |

19일 — 재사용 가능한 공개판
1. Test.mid replaced the demonstration catalog. [v1.0.0](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/tag/v1.0.0) packages the board binary, wiring and setup guides, sample MIDI and checksums.
2. [Chart Studio](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/commit/62fd20cae24280143b14521a0d82060f97f1de9e) connected three-mode editing, native playtesting and local backups. It arrived after the release and is available on main.
3. The [engineering cases](DEBUG.en.md) separate observed behavior from implementation. Filter response, for example, describes digital samples rather than acoustic pressure. The [documentation revision](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/commit/c77ca975f62910f172baa994b061f2e1ac5ed1e3) preserves those diagrams and explanations.
