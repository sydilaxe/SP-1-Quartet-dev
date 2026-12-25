# The link

What a Quartet unit and an app say to each other over the unit's USB MIDI port. Version 1. USB MIDI 1.0, so Linux,
macOS, Windows, iOS and Android need no driver. The unit is `link/link.c`; `test/link_test.c` runs it.

## Settings, both ways

Control changes. The unit takes them on channels 1 to 6 and sends them on channel 1 (each voice's own: below). It sends what changed at its
own controls, and corrects a value it could not take. It does not echo what it took.

| CC | What | Value |
|---|---|---|
| 7 | volume | 0-127 (21 steps) |
| 12-15 | MORPH, FEEDBACK, CROSS, DRIVE | 0-127 |
| 16, 17 | FINE (the FM ratio off its whole number), FOLDMOVE (the slope on the folder) | 0-127 |
| 18 | GATE: what a closing voice loses | 0 loudness, 64 both, 127 mostly brightness |
| 20-23 | FOLD, FM, CUTOFF, RESONANCE | 0-127 |
| 24-27 | SLOPES, PACE, DRIFT, SYMMETRY | 0-127 |
| 28-31 | EBB, PINGS, LOW CUT, HIGH CUT | 0-127 |
| 73, 75, 70, 72 | ATTACK, DECAY, SUSTAIN, RELEASE | 0-127; times are 4 ms x 2500^(value / 127), about: 96 is 1.5 s |
| 76 | VELOCITY | 0 every key alike, 127 the softest 24 dB down |
| 77 | KEYS | below 64 a note stays till its key is pressed again, from 64 it sounds while held |
| 5 | GLIDE: how slowly a sounding voice slides to a new note | 0 as quick as its ATTACK lets it, 127 a second and more |
| 78 | VOICES | 0-42 POLY, 43-84 MONO, from 85 UNISON |
| 94 | DETUNE: how far apart UNISON's four are | 0-127, to 35 cents each way |
| 3 | SELF: how often it plays a note by itself | 0 never, 1 every 40 s or so, to 127, 0.4 s. Raised from 0 it begins |
| 9, 118 | RANGE, LENGTH of those notes | 0-127: one octave to four up from the root; a seventh of the time between them to four times it, at 127 till the voice is wanted |
| 119 | SCALE | in eighths: CHORD, PENTATONIC, MINOR PENTATONIC, MAJOR, MINOR, DORIAN, LYDIAN, HIRAJOSHI |
| 79 | playing by itself now | 127 or 0. Sent to a unit with SELF up: PLAY's on and off |
| 64 | sustain pedal (to the unit only) | from 64 down |
| 80-83 | voice 1-4 | on from 64, sent as 0 or 127 |
| 84 | the filter's kind | 0 LOW, 1 SOFT LOW, 2 BAND, 3 WIDE BAND, 4 SOFT HIGH, 5 HIGH, 6 NOTCH, 7 PHASE. A patch leaves it. A unit that never sends it has firmware from before there were any |
| 85 | waveform | 0 sine, 1 triangle, 2 square, 3 saw |
| 86 | chord | 0 FIFTHS, 1 MINOR, 2 HARMONIC, 3 SUS |
| 87 | patch | 0-7 (changes pages 1, 2 and 4, the waveform, the ratios and each voice's timbre); 8-11 the sounds kept in the SP-1 (every setting; an empty one is refused) |
| 88 | which kept slots have a sound | from the unit only: bit 0 slot 1 .. bit 3 slot 4 |
| 89 | root | MIDI note, 26 (D1) to 62 (D4) |
| 102-105 | voice 1: LEVEL, RATIO, OCTAVE, PAN | 0-127 |
| 106-117 | voices 2, 3, 4, the same | 0-127 |
| 123 | all voices off (to the unit only) | any |

### A voice's own timbre

On channel 11 for voice 1, 12, 13 and 14 for the others, both ways, with the unit's CC numbers for the same things.

| CC | What | Value |
|---|---|---|
| 12-18 | MORPH, FEEDBACK, CROSS, DRIVE, FINE, FOLDMOVE, GATE | the same way |
| 20-23, 27 | FOLD, FM, CUTOFF, RESONANCE, SYMMETRY | how far from the unit's: 64 the same, 0 all the way down, 127 up |
| 84 | the filter's kind | 0 the unit's, 1 LOW .. 8 PHASE |
| 85 | waveform | 0 the unit's, 1 sine, 2 triangle, 3 square, 4 saw |
| 90 | its own note | 0 the chord's, or 12 to 96: tuned in just intonation from the root |

A patch puts the timbres back to 64 and the waveforms to 0; a chord puts the notes back to 0. The SP-1's own faders reach
a voice's FOLD, FM, CUTOFF and RESONANCE; the rest of its timbre is an app's.

## Keys, to the unit

- On channels 1 to 6 the unit shares notes among its voices: a note on swells a free voice in (or takes the one that has
  had its note the longest). KEYS down: the same note again lets it go, and note offs are passed by; with SUSTAIN at the
  bottom it strikes again instead. KEYS up: note offs let go, but for the pedal.
- MONO and UNISON (CC 78), on channels 1 to 6: a key moves voice 1, or all four, to its note. The first one down strikes;
  one played while another is held slides there, and letting it go slides back. With SUSTAIN at the bottom each strikes.
  KEYS down: a key moves the sound, the same one again lets it go.
- The pitch wheel, on channels 1 to 6: two semitones each way, every voice.
- On channels 11 to 14, a voice each: it sounds while the note is held. Every note on strikes the envelope again.
- Velocity counts on all of them. A voice put on by its button or CC 80-83 is at 127. A patch leaves CC 5, 70-78, 84 and 94 alone, and SELF's. A unit that never
  sends CC 78 has firmware from before 0.2.0, one that never sends CC 3 from before 0.3.0.

A unit with SELF up plays its free voices. One put on by hand, by CC 80-83 or by a key is left alone until it is let go; those
sounding when SELF is raised are its own. Their notes and voices are sent as they change.

## Leans, app to unit

For sticks. A lean pushes a setting away from where its fader has it and leaves the setting alone: the fader keeps
working under it with no pick-up, and at 0 the sound is the fader's again. The two add, and stop at the ends.

On channel 15, the settings' own CC numbers, 64 the middle (no lean), 0 all the way down, 127 up. CC 12-18 and 20-31
take a second, fine half on CC 44-50 and 52-63, sent after the coarse one: 16384 steps, 8192 the middle. CC 102-117 can take the coarse one
alone. A voice's timbre leans on channels 7 to 10 (voices 1 to 4), CC 12-18, 20-23 and 27, the same way; the same push does the
same to a voice as to the unit. CC 123 on channel 15 stands everything up, and the pitch wheel. So do HELLO, and an app that sent HELLO or HERE going quiet for 4 s.

## Who is who

SysEx, `F0 7D 51 <what> ... F7` (7D: the non-commercial maker's number).

| | Bytes | |
|---|---|---|
| HELLO, app to unit | `F0 7D 51 01 F7` | the unit answers I AM, then every setting |
| I AM, unit to app | `F0 7D 51 02 <version> <5 bytes> F7` | the unit's 32-bit number in sevens, top first |
| WHERE, app to unit | `F0 7D 51 04 F7` | every light flashes for a second and a half: which one is this |
| KEEP, app to unit | `F0 7D 51 05 <slot 0-3> F7` | the sound as it is now goes in that slot, through power off; CC 88 and 87 follow |
| FORGET, app to unit | `F0 7D 51 06 <slot 0-3, or 7F> F7` | that slot emptied; 7F: all of them, and the first patch |
| HERE, app to unit | `F0 7D 51 03 F7` | once a second; the meters stop 4 s after the last |

The number is from the chip's factory ID and never changes, so an app can keep a name or a place for each unit
whichever port it is in.

## Meters

On channel 16, up to 20 a second, only what changed, only while an app is there. CC 20-23: how open each voice's gate is.
CC 24: the output's peak. CC 25: the pings.
