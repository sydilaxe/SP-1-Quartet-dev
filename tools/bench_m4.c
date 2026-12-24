/* SPDX-License-Identifier: MIT */
/* The most the engine does at once, for tools/bench_m4.py: four voices, the fader settings that switch every stage on,
 * BENCH_WAVE's waveform; the pings as often as they come. */
#include "west.h"
static float L[WEST_BLOCK], R[WEST_BLOCK];
void bench_init(void)
{
    west_unit(1);
    west_init();
    west_wave(BENCH_WAVE);
    for (int i = 0; i < W_VOICE; i++)
        west_set(i, 0.9f);
    for (int i = W_DEEP; i < W_NSET; i++)
        west_set(i, BENCH_DEEP * 0.9f + (i == W_GATE && !BENCH_DEEP ? 0.5f : 0.0f));
#ifdef BENCH_FILTER
    west_filter(BENCH_FILTER);
#endif
    west_play();
}
void bench_block(void) { west_render(L, R, WEST_BLOCK); }
