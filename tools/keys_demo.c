/* SPDX-License-Identifier: MIT */
/* A MIDI keyboard on one unit, by ear (raw float stereo, 48 kHz, to stdout): the same phrase, soft to hard and back, with
 * four envelopes, 14 s each: struck (SUSTAIN down), keys, a pad, a band-pass pluck. */
#include <math.h>
#include <stdio.h>
#include "west.h"
#define FS 48000
int main(void)
{
    static float l[WEST_BLOCK], r[WEST_BLOCK], o[2 * WEST_BLOCK];
    static const struct { int patch, filter; float a, d, s, rel, cut, gate, vel, len, gain; } E[4] = {
        {0, 0, 0.0f, 0.62f, 0.0f, 0.62f, 0.62f, 0.6f, 0.7f, 0.2f, 2.0f},
        {5, 0, 0.15f, 0.55f, 0.35f, 0.5f, 0.5f, 0.5f, 0.6f, 0.35f, 1.2f},
        {2, 0, 0.62f, 0.7f, 0.7f, 0.8f, 0.6f, 0.5f, 0.5f, 0.9f, 1.3f},
        {7, 2, 0.0f, 0.5f, 0.0f, 0.55f, 0.45f, 0.5f, 0.7f, 0.1f, 1.8f}};
    static const int NOTE[16] = {38, 50, 57, 62, 65, 57, 62, 69, 36, 48, 55, 60, 64, 67, 72, 62};
    float each = 14.0f;
    int e = -1, n = 0, i;
    long k;
    west_unit(0xBEEF01u); west_init();
    for (k = 0; k * (float)WEST_BLOCK / FS < 4 * each; k++) {
        float t = k * (float)WEST_BLOCK / FS, in, at, step = 0.34f;
        if ((int)(t / each) != e) {
            e = (int)(t / each);
            west_patch(E[e].patch); west_filter(E[e].filter); west_set(W_KEYS, 1); west_set(W_SLOPES, 0.1f); west_set(W_EBB, 0);
            west_set(W_ATTACK, E[e].a); west_set(W_DECAY, E[e].d); west_set(W_SUSTAIN, E[e].s); west_set(W_RELEASE, E[e].rel);
            west_set(W_CUTOFF, E[e].cut); west_set(W_GATE, E[e].gate); west_set(W_VELOCITY, E[e].vel);
            n = 0;
        }
        in = t - e * each;
        if (e == 2) step = 0.68f;
        at = 0.2f + n * step;
        if (in >= at && at < each - 3) {
            float x = at / (each - 3);
            west_key(NOTE[n % 16], 0.25f + 0.75f * sinf(3.14159f * x) * (n % 4 ? 0.75f : 1.0f));
            n++;
        }
        for (i = n > 4 ? n - 4 : 0; i < n; i++)
            if (in >= 0.2f + (i + E[e].len) * step + 0.15f && in < 0.2f + (i + E[e].len) * step + 0.156f + 0.15f) west_key_up(NOTE[i % 16]);
        west_render(l, r, WEST_BLOCK);
        for (i = 0; i < (int)WEST_BLOCK; i++) { o[2 * i] = E[e].gain * l[i]; o[2 * i + 1] = E[e].gain * r[i]; }
        fwrite(o, 8, WEST_BLOCK, stdout);
    }
    return 0;
}
