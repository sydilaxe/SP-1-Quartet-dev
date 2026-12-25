# Quartet

West-coast drones for the Teenage Engineering SP-1. Flash the same file on every unit and put them anywhere:

- **One SP-1 on its own.** Everything is on its faders and buttons.
- **Any number of SP-1s**, each into its own channel of a feedback mixer. No cables between them, no sync, no roles: each
  has a character of its own from its chip, so they never move as one.
- **One to four SP-1s on a TrimUI Brick Pro**, whose sticks, macros and MIDI keyboard play them as one instrument:
  [Trimui-SP-1Quartet-dev](https://github.com/sydilaxe/Trimui-SP-1Quartet-dev). Optional: nothing here needs it.

> **Early days on hardware.** Earlier builds have been played on a real SP-1 on its own, and as two units from a Brick Pro
> with a MIDI keyboard. Try it on one unit first, with the volume low.

## The sound

Four voices, one per TRACK button, tuned in just intonation. Each is one path:

**waveform** (sine, triangle, square, saw) with **FM** from a second sine → **wavefolder** → **24 dB/oct resonant
low-pass**, modelled on the Curtis CEM3372 → **gate**, which closes loudness and cutoff together.

Each voice has a slow slope of its own that opens and closes it. With FOLD, FM and DRIFT down, a voice is its plain
waveform. The filter is built from the CEM3372 datasheet's block diagram and figures, so the bass doesn't thin out as
resonance rises. It is not a transistor-level copy: [docs/filter.md](docs/filter.md) says what is from the chip and what is not.

## Controls

| Faders | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| **Page 1 · TONE** | FOLD | FM | CUTOFF | RESONANCE |
| **Page 2 · MOTION** | SLOPES (depth) | PACE (90 s to 3 s) | DRIFT | SYMMETRY (of the fold) |
| **Page 3 · LOOP** | EBB | PINGS | LOW CUT | HIGH CUT |
| **Page 4 · DEEP** | MORPH | FEEDBACK | CROSS | DRIVE |
| **Page 5 · PLAY** | ATTACK | DECAY | SUSTAIN | RELEASE |
| **Page 6 · SELF** | how often it plays by itself | RANGE | LENGTH | SCALE |
| **TRACK n held** | that voice's LEVEL | FM RATIO (1/2 to 5) | OCTAVE (-1, 0, +1) | PAN |
| **TRACK n held, after >>** | that voice's FOLD | FM | CUTOFF | RESONANCE |

| Buttons | |
|---|---|
| TRACK 1-4, tap | voice on (swells in) or off (fades) |
| TRACK 1-4, hold | the faders are that voice's |
| TRACK n held + >> / << | its timbre on the faders / back to its level, ratio, octave and pan |
| TRACK n held + VOL + / - | its own waveform: the unit's (all four lights), sine, triangle, square, saw |
| PLAY held + >> / << | the **filter's kind**: LOW, SOFT LOW, BAND, WIDE BAND, SOFT HIGH, HIGH, NOTCH, PHASE |
| PLAY held + VOL + / - | a MIDI keyboard's notes: while held / until pressed again |
| PLAY | everything off, or back on |
| >> / << | next / previous page |
| VOL + / - | volume |
| FUNCTION + TRACK 1-4 | chord: FIFTHS, MINOR, HARMONIC (2:3:5:7), SUS |
| FUNCTION + PLAY | waveform: sine, triangle, square, saw |
| FUNCTION + >> / << | patch: SINE, FOLD, HOLLOW, REED, GLASS, BRASS, TIDAL, GROWL, then the sounds you have kept |
| FUNCTION + TRACK n, hold 1.5 s | **keep this sound** in the SP-1's slot n (over what was there) |
| FUNCTION + PLAY, hold 4 s | **reset**: empties all four slots, back to the first patch |
| FUNCTION + VOL + / - | root, a semitone (D1 to D4; starts on D2) |
| FUNCTION, hold | on (1.5 s), off (2.5 s) |
| TRACK 1 + 4, hold 3 s | bootloader |

**DEEP** is off at the bottom of its faders. MORPH takes the waveform on towards the next ones (sine, triangle, square,
saw, and round). FEEDBACK bends the FM's modulator with itself, brighter and then rough; it needs some FM. CROSS has each
voice bend the next one's phase. DRIVE pushes the filter into its overload.

The **filter's kind** is one chip's filter tapped in different places, as the Oberheim Xpander does it. The status lights
show it as they show a patch. BAND, NOTCH and PHASE like CUTOFF moving (SLOPES moves it); SOFT HIGH and HIGH take the
body away, so bring CUTOFF down. A patch leaves the kind as it is, and the envelope. Through the Brick app each voice can have its own.

**PLAY** is each voice's envelope, for its TRACK button as well as a keyboard. It starts as a drone's: 1.5 s in, all the way
up, 3 s out. ATTACK, DECAY and RELEASE go from 4 ms to 10 s; with SUSTAIN at the bottom a note is only struck, and dies
away. (The status lights for page 5: all but the first.)

**SELF** has the SP-1 play by itself, with no keyboard and nothing connected: raise the first fader and it chooses notes of its
own, from one every 40 seconds or so to a few a second. RANGE is how high it goes (one octave to four up from the root),
LENGTH how long each note stays, and SCALE what it chooses from: at the bottom the chord, then PENTATONIC, MINOR PENTATONIC,
MAJOR, MINOR, DORIAN, LYDIAN and HIRAJOSHI, all in just intonation. The voices sounding when you raise it become its own; one you
put on afterwards with a TRACK button stays as it is, a drone for the rest to move over. PLAY stops it and starts it again.
Every SP-1 plays something else, so several make one slow piece that doesn't repeat. ATTACK and RELEASE down make it plucked.
Kept in slot 1, it waits for PLAY when you switch on. (The status lights for page 6: the last two.)

A voice's timbre is its distance from the unit's: the middle is the same, down is less, up is more. A patch puts every
voice back in the middle.

After a page or patch change a light blinks until its fader reaches the stored value, so nothing jumps.

## Sounds of your own

An SP-1 keeps four sounds through power off: every fader on every page, each voice's own settings and note, the chord,
root, waveform and filter. Not the volume. **Slot 1 is what it starts with**; empty, it starts on SINE. They come after the
eight patches on FUNCTION + >> (their light blinks). Nothing is kept until you say so.

The Brick app programs the same slots over USB, so you can make sounds there and take the SP-1 away on its own.

They sit in the SP-1's own flash, above the firmware and below the page the bootloader uses for itself, which is never
touched. Updating the firmware may empty them; the Brick's library is the copy to rely on.

## With a feedback mixer

- One SP-1's headphone jack to each channel. The SP-1 has no audio input: the feedback happens in the mixer.
- **EBB** sinks the whole unit slowly and brings it back, so the feedback is left ringing alone. Each unit has its own
  timing, so they trade places.
- **LOW CUT** and **HIGH CUT** keep out what would build up in the loop. **PINGS** strikes it.
- **DRIFT** also sets how far units sit out of tune with each other (up to 6 cents): down for one locked chord, up for
  slow beating.
- Start with the mixer's feedback down, and keep a limiter before the speakers.

Units are told apart by their chips' factory IDs: each has its own drift, slopes and tuning. There is no sync.

## With an app over USB

Optional: everything above works on the SP-1 alone. **A MIDI keyboard** through any USB host plays it: a key strikes a
voice, harder is louder and brighter, and the same key lets it go; or, with PLAY held + VOL +, it sounds while the key or
the sustain pedal is down. The pitch wheel bends two semitones each way. An app (or any controller, by CC: docs/link.md)
makes the keys **MONO**, one voice sliding from note to note, or **UNISON**, all four on one note, a little apart, with
GLIDE and DETUNE; a sound kept in a slot brings them back. Tuned in just intonation from the root. A chord button takes the voices back.

Each unit is also a USB MIDI device: every setting, voice, chord, waveform, patch, root and the volume can be moved and
read by an app, with meters coming back. [docs/link.md](docs/link.md) has the messages; plain MIDI controllers work
too. The faders and buttons keep working. An app's sticks *lean* on a
setting without moving it: the fader sets the sound, the stick shifts it from there, both at once. If an app moves the
setting itself, its fader waits for pick-up. The sound also goes to the
host as USB audio, 16 or 24-bit stereo. The built-in speaker is off while a host is connected.

Connected to a host, a unit does not charge its battery. From a plain charger it does.

## Flashing

[Solderless updater](https://solderless.engineering) in Chrome or Edge: hold TRACK 1 + TRACK 4 while plugging in USB,
choose `quartet.bin` from the [latest release](../../releases/latest), flash, replug. The same hold always gets back to the bootloader. The original Teenage Engineering
firmware can't be read off the SP-1 or put back this way.

## Releasing

Put the new number in `VERSION`, then push a tag of the same number, `v0.1.0`, or run the workflow with it. GitHub tests,
builds and checks `quartet.bin` and publishes it.

## Building

```bash
make test       # checks, and WAVs in build/test (four-units-feedback.wav is the demo)
make firmware   # quartet.bin: needs Zephyr v4.3.1 (ZEPHYR_BASE) and Zephyr SDK 0.17.4 (ZEPHYR_SDK_INSTALL_DIR)
make bench      # Cortex-M4 cycle estimate (pip install unicorn capstone)
```

`link/` is the USB conversation, `firmware/usb-midi1/` the USB MIDI class from
[bnjreece/feldd-sp1-firmware](https://github.com/bnjreece/feldd-sp1-firmware) (MIT). `engine/` is the sound, new for this and with none of FRASIL's code. `firmware/` and `boards/` are SP-1Drone's, after
[chattock/sp1-tape-looper](https://github.com/chattock/sp1-tape-looper) (MIT) and
[timknapen/SP-1-dev](https://github.com/timknapen/SP-1-dev). MIT licence. Not made or endorsed by Teenage Engineering.
