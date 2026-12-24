/* SPDX-License-Identifier: MIT */
/* The DEEP page by ear (raw float stereo, 48 kHz, to stdout): one unit's plain chord, then each of the seven in turn,
 * out and back, 8 s apiece: MORPH, FEEDBACK (with some FM), CROSS, DRIVE (with some resonance), FINE (with some FM),
 * FOLDMOVE (with some FOLD), GATE. */
#include <math.h>
#include <stdio.h>
#include "west.h"
#define FS 48000
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float s01(float t, float a, float b) { float x = clampf((t - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
int main(void)
{
    static float l[WEST_BLOCK], r[WEST_BLOCK], o[2 * WEST_BLOCK];
    static const struct { int s; float to; int help; float hto; } D[7] = {
        {W_MORPH, 1.0f, W_FM, 0}, {W_FEEDBACK, 0.9f, W_FM, 0.35f}, {W_CROSS, 0.7f, W_FM, 0}, {W_DRIVE, 0.9f, W_RESONANCE, 0.55f},
        {W_FINE, 0.6f, W_FM, 0.4f}, {W_FOLDMOVE, 1.0f, W_FOLD, 0.25f}, {W_GATE, 1.0f, W_FM, 0}};
    long k, nb = 62L * FS / WEST_BLOCK;
    int i;
    west_unit(0xBEEF01u); west_init(); west_patch(0); west_chord(2);
    west_set(W_CUTOFF, 0.62f); west_set(W_DRIFT, 0.25f); west_set(W_PACE, 0.5f); west_set(W_EBB, 0);
    west_play();
    for (k = -12L * FS / WEST_BLOCK; k < nb; k++) {
        float t = k * (float)WEST_BLOCK / FS;
        for (i = 0; i < 7; i++) {
            float at = 4 + 8 * i, a = s01(t, at, at + 3) * (1 - s01(t, at + 5.5f, at + 7.8f));
            if (t < at || t >= at + 8) continue;
            west_set(D[i].s, D[i].s == W_GATE ? 0.5f + 0.5f * a : D[i].to * a);
            if (D[i].hto > 0) west_set(D[i].help, D[i].hto * a);
            west_set(W_SLOPES, D[i].s == W_GATE || D[i].s == W_FOLDMOVE ? 0.12f + 0.7f * a : 0.12f);
        }
        west_render(l, r, WEST_BLOCK);
        for (i = 0; i < (int)WEST_BLOCK; i++) {
            float g = 1.9f * clampf(t / 2, 0, 1) * clampf((62 - t) / 2, 0, 1);
            o[2 * i] = g * l[i]; o[2 * i + 1] = g * r[i];
        }
        if (k >= 0) fwrite(o, 8, WEST_BLOCK, stdout);
    }
    return 0;
}
