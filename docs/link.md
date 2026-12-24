# The link

What a Quartet unit and an app say to each other over the unit's USB MIDI port. Version 1. USB MIDI 1.0, so Linux,
macOS, Windows, iOS and Android need no driver. The unit is `link/link.c`; `test/link_test.c` runs it.

## Settings, both ways

Control changes. The unit takes them on channels 1 to 6 and sends them on channel 1 (each voice's timbre: below). It sends what changed at its
own controls, and corrects a value it could not take. It does not echo what it took.

| CC | What | Value |
|---|---|---|
| 7 | volume | 0-127 (21 steps) |
| 20-23 | FOLD, FM, CUTOFF, RESONANCE | 0-127 |
| 24-27 | SLOPES, PACE, DRIFT, SYMMETRY | 0-127 |
| 28-31 | EBB, PINGS, LOW CUT, HIGH CUT | 0-127 |
| 80-83 | voice 1-4 | on from 64, sent as 0 or 127 |
| 85 | waveform | 0 sine, 1 triangle, 2 square, 3 saw |
| 86 | chord | 0 FIFTHS, 1 MINOR, 2 HARMONIC, 3 SUS |
| 87 | patch | 0-7 (changes pages 1 and 2, the waveform, the ratios and each voice's timbre) |
| 89 | root | MIDI note, 26 (D1) to 62 (D4) |
| 102-105 | voice 1: LEVEL, RATIO, OCTAVE, PAN | 0-127 |
| 106-117 | voices 2, 3, 4, the same | 0-127 |
| 123 | all voices off (to the unit only) | any |

### A voice's own timbre

On channel 11 for voice 1, 12, 13 and 14 for the others, both ways, with the unit's CC numbers for the same things.

| CC | What | Value |
|---|---|---|
| 20-23, 27 | FOLD, FM, CUTOFF, RESONANCE, SYMMETRY | how far from the unit's: 64 the same, 0 all the way down, 127 up |
| 85 | waveform | 0 the unit's, 1 sine, 2 triangle, 3 square, 4 saw |

A patch puts them back to 64 and 0. SYMMETRY has no fader of its own on the SP-1; the rest do.

## Leans, app to unit

For sticks. A lean pushes a setting away from where its fader has it and leaves the setting alone: the fader keeps
working under it with no pick-up, and at 0 the sound is the fader's again. The two add, and stop at the ends.

On channel 15, the settings' own CC numbers, 64 the middle (no lean), 0 all the way down, 127 up. CC 20-31 take a
second, fine half on CC 52-63, sent after the coarse one: 16384 steps, 8192 the middle. CC 102-117 can take the coarse one
alone. A voice's timbre leans on channels 7 to 10 (voices 1 to 4), CC 20-23 and 27, the same way; the same push does the
same to a voice as to the unit. CC 123 on channel 15 stands everything up. So do HELLO, and an app that sent HELLO or HERE going quiet for 4 s.

## Who is who

SysEx, `F0 7D 51 <what> ... F7` (7D: the non-commercial maker's number).

| | Bytes | |
|---|---|---|
| HELLO, app to unit | `F0 7D 51 01 F7` | the unit answers I AM, then every setting |
| I AM, unit to app | `F0 7D 51 02 <version> <5 bytes> F7` | the unit's 32-bit number in sevens, top first |
| HERE, app to unit | `F0 7D 51 03 F7` | once a second; the meters stop 4 s after the last |

The number is from the chip's factory ID and never changes, so an app can keep a name or a place for each unit
whichever port it is in.

## Meters

On channel 16, up to 20 a second, only what changed, only while an app is there. CC 20-23: how open each voice's gate is.
CC 24: the output's peak. CC 25: the pings.
