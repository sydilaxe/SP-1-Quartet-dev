# The filter

Modelled on the Curtis CEM3372 (Curtis Electromusic Specialties' datasheet, 1984), from its block diagram and table of
electrical characteristics. The datasheet does not give the circuit inside the blocks.

## From the datasheet

- **Four poles**, 24 dB an octave, one after another, with nothing fed back but the resonance.
- **The resonance amplifier takes the difference between the filter's input and its output.** At low frequencies the two
  are alike, so it adds nothing there and the bass keeps its level as resonance rises: the chip's "constant loudness as
  resonance changed". Most four-pole filters thin out instead.
- **The amplifiers' overload.** The mixer's inputs distort by 5% at 75 mV peak to peak. A differential pair, whose
  curve is tanh(V / 50 mV), gives 4%: that is the curve used, at the mixer and in the resonance amplifier.
- **Where the resonance amplifier overloads**: it hears the output through 22k and 1k (1/23), and the mixer's gain is 35,
  so its size against the mixer's is 23 / 35. This is what holds the filter's singing steady.

The figures agree with each other under this model. 75 mV at a gain of 35 is 2.6 V, and the sheet's output for 5% is 2.5 V. A
resonance gain of 0 to 190 over 5 V, less the divider, puts oscillation at 2.4 V, and the sheet says 2.2 to 3.4 V. Full
resonance alone would settle at 5.6 V peak to peak, and the sheet's output with resonance is 4.4 to 5.6 V.

## Its kinds

The chip brings out all four capacitors. The Oberheim Xpander adds them up, and swaps the first, for 15 kinds of filter; these
eight are sums of the way in (x) and the poles (1 to 4). The resonance is the same in all of them. The idea came by way of
MAME's Xpander (BSD-3-Clause); no code from it is used.

| | sum | |
|---|---|---|
| LOW | 4 | 24 dB an octave, the chip's own output |
| SOFT LOW | 2 | 12 |
| BAND | 4 (2 - 2·3 + 4) | 12 each side |
| WIDE BAND | 2 (1 - 2) | 6 each side |
| SOFT HIGH | x - 2·1 + 2 | 12 |
| HIGH | x - 4·1 + 6·2 - 4·3 + 4 | 24 |
| NOTCH | x - 2·1 + 2·2 | |
| PHASE | x - 4·1 + 12·2 - 16·3 + 8·4 | half dry, half four all-pass stages: two notches |

What goes in grows with resonance to keep the bass level, so the kinds that let highs by are turned down as it rises. That
is by ear and not the chip's. A change of kind takes 40 ms, so it doesn't click.

## Not from the datasheet

- **The poles are linear.** The sheet doesn't say how its transconductors bend, or how much of the sound that is.
- **RESONANCE stops at a loop gain of 4.4**, just into singing; the chip goes on to about 8. Singing would then drown the
  voices, which run well under the chip's full input. It is also held back where CUTOFF is nearly open.
- **Left out**: noise, control feedthrough, differences between chips, the 1.5 Hz corner of the resonance's coupling
  capacitor, the output's 10 V limit (never reached here).
- The final VCA is the engine's own gate, not the chip's.
- Not compared with a real CEM3372.

DRIVE takes the mixer from 25 mV peak to peak, where it is clean, to 190 mV. The arithmetic was checked against the same
equations solved exactly at eight times the rate: within 0.3 dB, and 1 dB when singing.
