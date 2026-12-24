/* SPDX-License-Identifier: MIT */
/* The filter's kinds by ear (raw float stereo, 48 kHz, to stdout): one chord of saws, 9 s of each kind in turn, CUTOFF
 * rising and falling once in each. With 0 to 3: one of four units instead, 24 s, to be mixed outside: LOW, BAND, NOTCH,
 * SOFT HIGH. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "west.h"
#define FS 48000
int main(int c, char **a)
{
    static float l[WEST_BLOCK], r[WEST_BLOCK], o[2 * WEST_BLOCK];
    static const int PATCH[4] = {1, 7, 5, 6}, KIND[4] = {0, 2, 6, 4}, ROOT[4] = {38, 38, 38, 38};
    static const float CUT[4] = {0.45f, 0.5f, 0.5f, 0.35f};
    int u = c > 1 ? atoi(a[1]) & 3 : -1, i;
    float len = u < 0 ? 72.0f : 24.0f;
    long k;
    west_unit(u < 0 ? 0xBEEF01u : 0x1000u + 77u * (unsigned)u); west_init();
    west_patch(u < 0 ? 0 : PATCH[u]);
    if (u < 0) { west_wave(WAVE_SAW); west_chord(0); west_set(W_RESONANCE, 0.55f); west_set(W_SLOPES, 0.1f); west_set(W_EBB, 0); }
    else { west_filter(KIND[u]); west_root(ROOT[u] - west_root_now()); west_set(W_CUTOFF, CUT[u]); west_set(W_SLOPES, 0.6f); west_chord(u == 1 || u == 2 ? 0 : 2); }
    west_play();
    for (k = -14L * FS / WEST_BLOCK; k * (float)WEST_BLOCK / FS < len; k++) {
        float t = k * (float)WEST_BLOCK / FS, g = 1.3f * fminf(1, fmaxf(0, t)) * fminf(1, fmaxf(0, (len - t) / 2));
        if (u < 0 && t >= 0) {
            int kind = (int)(t / 9.0f);
            west_filter(kind);
            west_set(W_CUTOFF, 0.08f + 0.62f * (0.5f - 0.5f * cosf(6.2831853f * (t / 9.0f - (float)kind))));
        }
        west_render(l, r, WEST_BLOCK);
        for (i = 0; i < (int)WEST_BLOCK; i++) { o[2 * i] = g * l[i]; o[2 * i + 1] = g * r[i]; }
        if (k >= 0) fwrite(o, 8, WEST_BLOCK, stdout);
    }
    return 0;
}
