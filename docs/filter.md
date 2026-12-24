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
