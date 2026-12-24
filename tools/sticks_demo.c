/* SPDX-License-Identifier: MIT */
/* Sound sketches of the Brick's two sticks playing four units (raw float stereo, 48 kHz, to stdout). sticks_demo MODE:
 *   1  the left stick is a place in a square with a unit in each corner; the right one CUTOFF (up, down) and FOLD
 *      (right), most on the units that are forward
 *   2  a pair of units each: the left stick is units 1 and 2 (left), the right one 3 and 4; CUTOFF and FOLD
 *   3  both on all four: the left stick CUTOFF and FOLD, the right one RESONANCE (up) and FM (right)
 *   4  as 3, for subtle shifts: a quarter of the range, and every move glides (1.5 s)
 * as offsets from each unit's own settings. The engine is the firmware's; the mix is a plain sum. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "west.h"
#define FS 48000
#define PRE 14                                 /* the drone has swelled in before the start */
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float bump(float t, float a, float b) { return t <= a || t >= b ? 0 : 0.5f - 0.5f * cosf(6.2831853f * (t - a) / (b - a)); }
static float hold(float t, float a, float b, float e)  /* out by a+e, back by b */
{
    float u = clampf((t - a) / e, 0, 1), d = clampf((b - t) / e, 0, 1), x = u < d ? u : d;
    return x * x * (3 - 2 * x);
}
static void sticks(float t, float *lx, float *ly, float *rx, float *ry)
{
    float c = hold(t, 38, 56, 2.5f), w = 6.2831853f * (t - 38) / 6, g = hold(t, 56, 84, 3), p = -2.3562f - 6.2831853f * (t - 58) / 24;
    float far = clampf(1.35f * g, 0, 1.35f);
    *ry = bump(t, 6, 14) - bump(t, 14, 20) + c * sinf(w) + g * (0.45f + 0.45f * sinf(t * 1.1f));
    *rx = bump(t, 22, 36) + c * (0.5f - 0.5f * cosf(w)) + g * (0.5f + 0.35f * sinf(t * 0.7f));
    *lx = clampf(far * cosf(p), -1, 1);
    *ly = clampf(far * sinf(p), -1, 1);
}
/* modes 2 and 3: the left stick alone (4 to 20 s), the right alone (22 to 38), both, against each other (40 to 64) */
static void both(float t, float *lx, float *ly, float *rx, float *ry)
{
    float c = hold(t, 40, 64, 2.5f), a = 6.2831853f * (t - 40) / 8, b = 6.2831853f * (t - 40) / 11;
    *ly = bump(t, 4, 11) - bump(t, 11, 14) + c * sinf(a);
    *lx = bump(t, 13, 21) + c * (0.5f - 0.5f * cosf(a));
    *ry = bump(t, 22, 29) - bump(t, 29, 32) + c * cosf(b);
    *rx = bump(t, 31, 39) + c * (0.5f + 0.5f * sinf(b));
}
int main(int argc, char **argv)
{
    int mode = argc > 1 ? atoi(argv[1]) : 1, SEC = mode == 1 ? 92 : 74;
    static const int WAVE[4] = {WAVE_SINE, WAVE_TRIANGLE, WAVE_SAW, WAVE_SQUARE}, CX[4] = {-1, 1, 1, -1}, CY[4] = {-1, -1, 1, 1};
    static const float CUT[4] = {0.50f, 0.46f, 0.38f, 0.40f}, FOLD[4] = {0.10f, 0.12f, 0.05f, 0.03f}, OCT[4] = {0.0f, 0.5f, 0.5f, 0.5f};
    long nb = (long)SEC * FS / WEST_BLOCK, k;
    float *o = calloc(nb * WEST_BLOCK * 2, 4), l[WEST_BLOCK], r[WEST_BLOCK];
    int u, v, i;
    for (u = 0; u < 4; u++) {
        float g[4] = {0};
        west_unit(0xBEEF00u + u); west_init(); west_patch(0); west_wave(WAVE[u]); west_chord(2);
        west_set(W_SLOPES, 0.15f); west_set(W_DRIFT, 0.4f); west_set(W_EBB, 0); west_set(W_PINGS, 0);
        for (v = 0; v < 4; v++) west_set(W_VOICE + 4 * v + V_OCTAVE, OCT[u]);
        west_play();
        for (k = -(long)PRE * FS / (long)WEST_BLOCK; k < nb; k++) {
            float t = k * (float)WEST_BLOCK / FS, lx, ly, rx, ry, w, f, pan = CX[u] * 0.5f;
            float cut, fold, fm = 0, res = 0.38f;
            (mode == 1 ? sticks : both)(t < 0 ? 0 : t, &lx, &ly, &rx, &ry);
            if (mode == 4) {
                float in[4] = {lx, ly, rx, ry};
                for (i = 0; i < 4; i++) g[i] += (0.25f * in[i] - g[i]) * (float)WEST_BLOCK / FS / 0.5f;
                lx = g[0]; ly = g[1]; rx = g[2]; ry = g[3];
            }
            w = mode != 1 ? 1 : (1 + CX[u] * lx) * (1 + CY[u] * ly);          /* 1 in the middle, 4 in the unit's own corner */
            f = clampf(w, 0, 1);
            cut = ry; fold = rx;
            if (mode == 2) {
                pan = u < 2 ? -0.7f : 0.7f;
                if (u < 2) cut = ly, fold = lx;
            } else if (mode >= 3) {
                cut = ly; fold = lx; fm = 0.6f * clampf(rx, 0, 1); res = clampf(0.38f + ry * (ry > 0 ? 0.45f : 0.38f), 0, 1);
            }
            if (k % 2 == 0) {                                 /* the sticks, 94 times a second */
                west_set(W_CUTOFF, clampf(CUT[u] + f * cut * (cut > 0 ? 0.42f : 0.30f), 0, 1));
                west_set(W_FOLD, clampf(FOLD[u] + f * fold * 0.75f, 0, 1));
                west_set(W_FM, fm);
                west_set(W_RESONANCE, res);
                for (v = 0; v < 4; v++) west_set(W_VOICE + 4 * v + V_LEVEL, clampf(0.70f * sqrtf(sqrtf(w)), 0.08f, 1));
            }
            west_render(l, r, WEST_BLOCK);
            if (k >= 0) for (i = 0; i < (int)WEST_BLOCK; i++) {
                float in = clampf(t / 3, 0, 1), out = clampf((SEC - t) / 6, 0, 1);
                o[2 * (k * WEST_BLOCK + i)] += in * out * l[i] * (1 - pan);
                o[2 * (k * WEST_BLOCK + i) + 1] += in * out * r[i] * (1 + pan);
            }
        }
    }
    fwrite(o, 8, nb * WEST_BLOCK, stdout);
    return 0;
}
