/* SPDX-License-Identifier: MIT */
/* One unit, four voices, a timbre each (raw float stereo, 48 kHz, to stdout): the chord as plain sines, then each voice in
 * turn taken somewhere else, then all of them moving on their own, then back. Only what the SP-1's own faders reach. */
#include <math.h>
#include <stdio.h>
#include "west.h"
#define FS 48000
#define SEC 76
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float s01(float t, float a, float b) { float x = clampf((t - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static void own(int v, int t, float x) { west_set(W_OWN + WEST_NOWN * v + t, clampf(0.5f + 0.5f * x, 0, 1)); }
int main(void)
{
    static float l[WEST_BLOCK], r[WEST_BLOCK], o[2 * WEST_BLOCK];
    static const int WV[4] = {WAVE_SINE, WAVE_TRIANGLE, WAVE_SINE, WAVE_SAW};
    static const float IN[4] = {8, 18, 28, 38};
    long k, nb = (long)SEC * FS / WEST_BLOCK;
    int v, i, waves = 0;
    west_unit(0xBEEF01u); west_init(); west_patch(0); west_chord(2);
    west_set(W_CUTOFF, 0.55f); west_set(W_RESONANCE, 0.15f); west_set(W_SLOPES, 0.12f); west_set(W_DRIFT, 0.25f); west_set(W_EBB, 0);
    west_play();
    for (k = -12L * FS / WEST_BLOCK; k < nb; k++) {
        float t = k * (float)WEST_BLOCK / FS, a[4], m = s01(t, 48, 52) * (1 - s01(t, 62, 68));
        for (v = 0; v < 4; v++) {
            a[v] = s01(t, IN[v], IN[v] + 6) * (1 - s01(t, 62, 68));
            if (t > IN[v] && !(waves >> v & 1)) west_voice_wave(v, WV[v]), waves |= 1 << v;
        }
        if (t > 63 && waves == 15) {
            for (v = 0; v < 4; v++) west_voice_wave(v, -1);
            waves = 31;
        }
#define W(f, p) (m * sinf(6.2831853f * (t - 48) * (f) + (p)) - m * sinf(p))
        own(0, T_FOLD, a[0] * (0.55f + 0.25f * W(0.11f, 0)));                       /* the root: folded */
        own(1, T_CUTOFF, a[1] * (-0.10f + 0.25f * W(0.17f, 1)));                    /* a triangle, its filter whistling */
        own(1, T_RESONANCE, a[1] * 0.62f);
        own(2, T_FM, a[2] * (0.60f + 0.30f * W(0.13f, 2)));                         /* FM: hollow, a little metal */
        own(3, T_CUTOFF, a[3] * (0.22f + 0.25f * W(0.07f, 3)));                     /* a bright saw */
        west_render(l, r, WEST_BLOCK);
        for (i = 0; i < (int)WEST_BLOCK; i++) {
            float g = 1.9f * clampf(t / 2, 0, 1) * clampf((SEC - t) / 5, 0, 1);
            o[2 * i] = g * l[i]; o[2 * i + 1] = g * r[i];
        }
        if (k >= 0) fwrite(o, 8, WEST_BLOCK, stdout);
    }
    return 0;
}
