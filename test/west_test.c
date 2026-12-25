/* SPDX-License-Identifier: MIT */
/* Quartet's engine on the host: checks, and WAVs in OUTDIR, among them four units through a feedback mixer. */
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "west.h"
#define FS 48000
#define BLK 256
static int fails;
static const char *outdir = "build/test";
static void check(int ok, const char *what, const char *d) { printf("%s %s %s\n", what, d, ok ? "ok" : "FAIL"); fails += !ok; }

static void wav(const char *name, const float *l, const float *r, long n)
{
    char p[512];
    uint32_t h[11] = {0x46464952, 36 + (uint32_t)n * 4, 0x45564157, 0x20746D66, 16, 0x00020001, FS, FS * 4, 0x00100004, 0x61746164, (uint32_t)n * 4};
    FILE *f;
    long i;
    snprintf(p, sizeof p, "%s/%s", outdir, name);
    if (!(f = fopen(p, "wb")))
        return;
    fwrite(h, 4, 11, f);
    for (i = 0; i < n; i++) {
        int16_t s[2] = {(int16_t)lrintf(32767 * fmaxf(-1, fminf(1, l[i]))), (int16_t)lrintf(32767 * fmaxf(-1, fminf(1, r[i])))};
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}
typedef struct { double rms; float peak, step; int bad; } st_t;
static float *BL, *BR;                   /* the last run's sound */
static long BN;
static float ll;
static st_t run(double sec)
{
    st_t s = {0, 0, 0, 0};
    long i, k;
    BN = (long)(sec * FS / BLK) * BLK;
    BL = realloc(BL, sizeof(float) * BN);
    BR = realloc(BR, sizeof(float) * BN);
    for (k = 0; k < BN; k += BLK)
        west_render(BL + k, BR + k, BLK);
    for (i = 0; i < BN; i++) {
        float a = fmaxf(fabsf(BL[i]), fabsf(BR[i]));
        if (!isfinite(BL[i]) || !isfinite(BR[i]))
            s.bad++;
        s.rms += (double)BL[i] * BL[i] + (double)BR[i] * BR[i];
        s.peak = fmaxf(s.peak, a);
        s.step = fmaxf(s.step, fabsf(BL[i] - ll));
        ll = BL[i];
    }
    s.rms = 10 * log10(s.rms / (2 * BN) + 1e-20);
    return s;
}
/* how strong hz is in the last run's end (a Blackman-Harris window), as an amplitude */
static double tone(double hz)
{
    long n = 2 * FS, o = BN - n, i;
    double c = 0, s = 0, w0 = 0;
    for (i = 0; i < n; i++) {
        double x = 2 * M_PI * i / n, w = 0.35875 - 0.48829 * cos(x) + 0.14128 * cos(2 * x) - 0.01168 * cos(3 * x);
        c += w * BL[o + i] * cos(2 * M_PI * hz * i / FS);
        s += w * BL[o + i] * sin(2 * M_PI * hz * i / FS);
        w0 += w;
    }
    return 2 * sqrt(c * c + s * s) / w0;
}
static double db(double x) { return 20 * log10(x + 1e-12); }
static void fresh(void) { west_unit(0); west_init(); ll = 0; }
/* one plain, still voice */
static void still(void)
{
    fresh();
    west_set(W_SLOPES, 0);
    west_set(W_DRIFT, 0);
    west_set(W_EBB, 0);
    west_track(0);
}

static float rms_(long a, long z) { double s = 0; for (long k = a; k < z; k++) s += (double)BL[k] * BL[k] + (double)BR[k] * BR[k]; return (float)sqrt(s / (z - a)); }
int main(int argc, char **argv)
{
    char d[200];
    st_t s, z;
    int i, j, ok;
    double f0 = 440 * pow(2, (38 - 69) / 12.0);
    if (argc > 1)
        outdir = argv[1];

    fresh();
    s = run(2);
    check(s.peak == 0, "start: silent until PLAY", "");

    still();
    run(12);
    s = run(3);
    {
        double a = tone(f0), h = 0;
        for (i = 2; i < 12; i++)
            h += pow(tone(i * f0), 2);
        snprintf(d, sizeof d, "(harmonics %.0f dB)", db(sqrt(h) / a));
        check(a > 0.02 && db(sqrt(h) / a) < -45, "pure: SINE is a sine", d);
    }

    still();                             /* folded hard: between the harmonics there must be nothing (no aliases) */
    west_set(W_FOLD, 1);
    west_set(W_VOICE + V_OCTAVE, 1);
    west_root(24);
    run(12);
    s = run(3);
    {
        double f = 440 * pow(2, (62 - 69) / 12.0) * 2, a = tone(f), al = 0;
        for (i = 41; i < 80; i++)        /* where the harmonics over 24 kHz would come back down */
            al = fmax(al, tone(fabs(48000 - i * f)));
        al = fmax(al, tone(f * 1.37));
        al = fmax(al, tone(f * 0.61));
        snprintf(d, sizeof d, "(%.0f dB)", db(al / a));
        check(db(al / a) < -70, "folder: harmonics only, no aliases", d);
    }

    still();                             /* the filter: a saw, wide open and closed two octaves over the note */
    west_wave(WAVE_SAW);
    run(12);
    run(3);
    {
        double o1 = tone(f0), o16 = tone(16 * f0), c1, c16;
        west_set(W_CUTOFF, 0.25);
        run(2);
        run(3);
        c1 = tone(f0);
        c16 = tone(16 * f0);
        snprintf(d, sizeof d, "(16th harmonic %.0f dB, the note %.1f dB)", db(c16 / o16), db(c1 / o1));
        check(db(c16 / o16) < -40 && db(c1 / o1) > -9, "cutoff: takes the top, leaves the note", d);
        west_set(W_CUTOFF, 0.35);
        west_set(W_RESONANCE, 0);
        run(2);
        run(3);
        for (c1 = 0, i = 3; i < 9; i++)
            c1 = fmax(c1, tone(i * f0) / tone(f0));
        west_set(W_RESONANCE, 0.8);
        run(2);
        s = run(3);
        for (c16 = 0, i = 3; i < 9; i++)
            c16 = fmax(c16, tone(i * f0) / tone(f0));
        snprintf(d, sizeof d, "(%+.1f dB)", db(c16 / c1));
        check(db(c16 / c1) > 8 && !s.bad, "resonance: a peak at the cutoff", d);
        west_set(W_RESONANCE, 1);
        ok = 1;
        for (i = 0; i <= 20; i++) {      /* singing, swept across its range */
            west_set(W_CUTOFF, i / 20.0f);
            s = run(0.5);
            ok &= !s.bad && s.peak < 0.9f;
        }
        check(ok, "resonance: singing, steady across the cutoff", "");
    }

    fresh();                             /* the controls, quickly */
    west_play();
    run(8);
    ok = 1;
    for (i = 0; i < WEST_NCHORD; i++) { west_chord((i + 1) % 4); s = run(1); ok &= s.step < 0.06f && !s.bad; }
    for (i = 0; i < WEST_NWAVE; i++) { west_wave(i == 3 ? 0 : i == 0 ? 1 : 0); s = run(1); ok &= s.step < 0.06f && !s.bad; }
    for (i = 0; i < W_NSET; i++) { float x = west_get(i); west_set(i, 1 - x); s = run(0.4); west_set(i, x); z = run(0.4); ok &= s.step < 0.12f && z.step < 0.12f && !s.bad; }
    snprintf(d, sizeof d, "(largest step %.3f)", fmaxf(s.step, z.step));
    check(ok, "controls: chords, waveforms, every fader: no click", d);
    west_play();
    run(28);
    s = run(1);
    check(s.peak == 0, "play again: fades to silence", "");

    srand(1);                            /* anything at once, any patch, in range */
    ok = 1;
    z.peak = 0;
    for (i = 0; i < 60; i++) {
        if (i % 6 == 0) { west_unit((uint32_t)i); west_init(); west_play(); run(6); }
        west_patch(i % WEST_NPATCH);
        west_chord(rand() % 4);
        west_root(rand() % 25 - 12);
        west_wave(rand() % 4);
        for (j = 0; j < W_NSET; j++)
            if (rand() % 2) west_set(j, rand() % 5 * 0.25f);
        s = run(1.5);
        ok &= !s.bad && s.peak < 1.0f;
        z.peak = fmaxf(z.peak, s.peak);
    }
    snprintf(d, sizeof d, "(peak %.2f)", z.peak);
    check(ok, "anything at once: in range", d);

    ok = 1;
    for (i = 0; i < WEST_NPATCH; i++) {
        char nm[64];
        fresh();
        west_patch(i);
        west_play();
        s = run(20);
        printf("  %-7s %.1f dBFS, peak %.2f\n", west_patch_name(i), s.rms, s.peak);
        ok &= !s.bad && s.rms > -36 && s.peak < 0.95f;
        snprintf(nm, sizeof nm, "patch-%d-%s.wav", i + 1, west_patch_name(i));
        wav(nm, BL, BR, BN);
    }
    check(ok, "patches: all sound, in range", "");

    {                                    /* four units, then the same through a feedback mixer */
        enum { U = 4, SEC = 100 };
        long n = (long)SEC * FS / BLK * BLK, k;
        static const int PAT[U] = {0, 1, 2, 6};
        float *u[U][2], *ol = calloc(n, 4), *or_ = calloc(n, 4), *dl[U];
        double e[U], worst = 0, pk = 0;
        int a, b;
        for (a = 0; a < U; a++) {
            west_unit(0x1000u + a);      /* (near numbers: the hardest to tell apart) */
            west_init();
            west_play();
            run(SEC);
            u[a][0] = malloc(n * 4);
            memcpy(u[a][0], BL, n * 4);
        }
        west_unit(0x1000u);
        west_init();
        west_play();
        run(SEC);
        check(!memcmp(BL, u[0][0], n * 4), "units: the same one, the same sound", "");
        for (a = 0; a < U; a++)
            for (e[a] = 0, k = n / 2; k < n; k++)
                e[a] += (double)u[a][0][k] * u[a][0][k];
        for (a = 0; a < U; a++)
            for (b = a + 1; b < U; b++) {
                double c = 0;
                for (k = n / 2; k < n; k++)
                    c += (double)u[a][0][k] * u[b][0][k];
                worst = fmax(worst, fabs(c) / sqrt(e[a] * e[b]));
            }
        snprintf(d, sizeof d, "(correlation at most %.2f)", worst);
        check(worst < 0.7, "units: four on the same patch move apart", d);

        for (a = 0; a < U; a++) {        /* the demo: a patch each, swelling in one by one */
            west_unit(0xBEEF00u + a);
            west_init();
            west_patch(PAT[a]);
            west_set(W_EBB, 0.7f);
            west_set(W_PACE, 0.6f);
            west_set(W_PINGS, a == 0 ? 0.25f : 0.0f);
            run(a * 5.0 + 0.02);
            west_play();
            memset(u[a][0], 0, n * 4);
            u[a][1] = calloc(n, 4);
            run(SEC - a * 5.0);
            memcpy(u[a][0] + n - BN, BL, BN * 4);
            memcpy(u[a][1] + n - BN, BR, BN * 4);
            dl[a] = calloc(FS * 2, 4);
        }
        {                                /* each channel's send goes round a delay into its neighbour, darkened, softly
                                          * limited: a stand-in for a real mixer, not a model of one */
            static const int T[U] = {17011, 23017, 31019, 40009};
            float lpz[U] = {0}, hpz[U] = {0};
            for (k = 0; k < n; k++) {
                float back[U], fade = k > n - 6 * FS ? (float)(n - k) / (6 * FS) : 1;
                for (a = 0; a < U; a++)
                    back[a] = dl[a][k % T[a]];
                for (a = 0; a < U; a++) {
                    float x = 0.5f * (u[a][0][k] + u[a][1][k]) + 0.62f * back[(a + 1) % U] - 0.33f * back[(a + 2) % U];
                    lpz[a] += 0.25f * (x - lpz[a]);
                    hpz[a] += 0.006f * (lpz[a] - hpz[a]);
                    dl[a][k % T[a]] = tanhf(1.05f * (lpz[a] - hpz[a]));
                }
                ol[k] = fade * 0.75f * (0.5f * (u[0][0][k] + u[1][0][k] + u[2][0][k] + u[3][0][k]) + 0.6f * (back[0] + back[2]));
                or_[k] = fade * 0.75f * (0.5f * (u[0][1][k] + u[1][1][k] + u[2][1][k] + u[3][1][k]) + 0.6f * (back[1] + back[3]));
                pk = fmax(pk, fmaxf(fabsf(ol[k]), fabsf(or_[k])));
            }
        }
        wav("four-units-feedback.wav", ol, or_, n);
        snprintf(d, sizeof d, "(peak %.2f)", pk);
        check(pk < 1.0, "four units through a feedback mixer", d);
    }
    {                                    /* a lean sounds as the fader moved as far would */
        static float al[48000 * 6];
        double worst = 0;
        long k, n = (long)6 * FS / BLK * BLK;
        fresh(); west_set(W_CUTOFF, 0.5f); west_lean(W_CUTOFF, 0.1f); west_set(W_FOLD, 0.9f); west_lean(W_FOLD, 0.5f); west_play(); run(6);
        memcpy(al, BL, n * 4);
        fresh(); west_set(W_CUTOFF, 0.6f); west_set(W_FOLD, 1.0f); west_play(); run(6);
        for (k = 0; k < n; k++) worst = fmax(worst, fabs((double)al[k] - BL[k]));
        check(worst < 1e-3 && BN >= n, "leans: the same sound as the fader there, and no further than its end", "");
    }
    {                                    /* a voice's own timbre is as the unit's would be there, and no other voice's */
        static float a[48000 * 6], b[48000 * 6];
        double w1 = 0, w2 = 0;
        long k, n = (long)5 * FS / BLK * BLK;
        fresh(); west_patch(2); west_set(W_OWN + T_FOLD, 0.65f); west_set(W_OWN + T_CUTOFF, 0.4f); west_voice_wave(0, WAVE_SAW); west_track(0); run(5);
        memcpy(a, BL, n * 4);
        fresh(); west_patch(2); west_set(W_FOLD, west_get(W_FOLD) + 0.3f); west_set(W_CUTOFF, west_get(W_CUTOFF) - 0.2f); west_wave(WAVE_SAW); west_track(0); run(5);
        for (k = 0; k < n; k++) w1 = fmax(w1, fabs((double)a[k] - BL[k]));
        fresh(); west_patch(2); west_track(1); run(5);
        memcpy(b, BL, n * 4);
        fresh(); west_patch(2); west_set(W_OWN + T_FOLD, 0.65f); west_set(W_OWN + T_RESONANCE, 1); west_voice_wave(0, WAVE_SAW); west_track(1); run(5);
        for (k = 0; k < n; k++) w2 = fmax(w2, fabs((double)b[k] - BL[k]));
        check(w1 < 2e-3 && w2 == 0, "a voice's own timbre: as the unit's would be there; the others as they were", "");
        for (ok = 1, i = 0; i <= 1000; i++) { float x = i / 1000.0f, y = west_detent(W_OWN, x), z = west_detent(W_OWN, x + 0.001f); ok &= z >= y - 1e-6f && y >= 0 && y <= 1; }
        ok &= west_detent(W_OWN, 0.52f) == 0.5f && west_detent(W_OWN, 1) == 1 && west_detent(W_FOLD, 0.52f) == 0.52f;
        for (i = 0; i < WEST_LAYERS * 4; i++) ok &= west_fader(i / 4, i % 4) < W_NSET;
        ok &= west_fader(3, 0) == W_MORPH && west_fader(4, 3) == W_RELEASE && west_fader(5, 0) == W_SELF && west_fader(5, 3) == W_SCALE && west_fader(6, 0) == W_VOICE && west_fader(9, 3) == W_OWN - 1 && west_fader(11, 2) == W_OWN + WEST_NOWN + T_CUTOFF;
        check(ok, "faders: every layer's, a rest in the middle of a voice's timbre", "");
    }
    {                                    /* the deep timbres: heard, steady, no click as they move */
        static const struct { const char *n; int s; float base[4]; } D[] = {
            {"MORPH", W_MORPH, {0, 0, 0.9f, 0}}, {"FEEDBACK", W_FEEDBACK, {0, 0.6f, 0.9f, 0}}, {"CROSS", W_CROSS, {0, 0, 0.9f, 0}},
            {"DRIVE", W_DRIVE, {0.2f, 0, 0.6f, 0.3f}}, {"FINE", W_FINE, {0, 0.5f, 0.9f, 0}}, {"FOLDMOVE", W_FOLDMOVE, {0, 0, 0.9f, 0}},
            {"GATE", W_GATE, {0.4f, 0, 0.6f, 0}}};
        static float a[48000 * 4];
        for (i = 0; i < 7; i++) {
            double diff = 0, e = 0;
            float step = 0;
            st_t q;
            long k, n;
            char nm[64];
            fresh();
            for (j = 0; j < 4; j++) west_set(j, D[i].base[j]);
            west_set(W_SLOPES, 0.8f); west_set(W_PACE, 1); west_set(W_DRIFT, 0); west_set(W_EBB, 0);
            west_play(); run(4);
            n = BN < 48000 * 4 ? BN : 48000 * 4;
            memcpy(a, BL, n * 4);
            fresh();
            for (j = 0; j < 4; j++) west_set(j, D[i].base[j]);
            west_set(W_SLOPES, 0.8f); west_set(W_PACE, 1); west_set(W_DRIFT, 0); west_set(W_EBB, 0);
            west_set(D[i].s, 1);
            west_play(); q = run(4);
            for (k = n / 2; k < n; k++) diff += (BL[k] - a[k]) * (BL[k] - a[k]), e += a[k] * a[k];
            for (j = 0; j <= 40; j++) { st_t z; west_set(D[i].s, j % 2 ? 0.0f : j / 40.0f); z = run(0.05); step = fmaxf(step, z.step); q.bad |= z.bad; q.peak = fmaxf(q.peak, z.peak); }
            snprintf(d, sizeof d, "(differs by %.1f dB, peak %.2f, largest step %.3f)", 10 * log10(diff / e), q.peak, step);
            snprintf(nm, sizeof nm, "deep: %s", D[i].n);
            check(diff > e * 0.01 && !q.bad && q.peak < 0.98f && step < 0.25f, nm, d);
        }
    }
    {                                    /* notes: in tune with the root, shared out, let go */
        int n, on;
        fresh();
        west_key(38, 1); west_key(45, 1); west_key(50, 1); west_key(54, 1);
        for (ok = 1, i = 0; i < 4; i++) ok &= west_voice_on(i) != 0;
        ok &= west_note_now(0) == 38 && west_note_now(3) == 54;
        west_key(57, 1);                    /* a fifth: the oldest gives way */
        ok &= west_note_now(0) == 57 && west_note_now(1) == 45;
        west_key(45, 1);                    /* again: let go; then the free voice is taken */
        ok &= !west_voice_on(1);
        west_key(60, 1);
        ok &= west_note_now(1) == 60 && west_voice_on(1);
        west_chord(1);
        for (on = n = i = 0; i < 4; i++) n += west_note_now(i) < 0, on += west_voice_on(i) != 0;
        west_note(2, 200); west_note(9, 40); west_key(3, 1);
        check(ok && n == 4 && on == 4 && west_note_now(2) == -1, "keys: shared out, the oldest gives way, a chord takes them back", "");
        fresh(); west_patch(0); west_note(0, 57); west_track(0); run(3);
        {                                /* A3 over D2: 3:2 two octaves up of D's 73.416: 220.25 Hz just */
            long k; int z = 0; for (k = BN - FS; k < BN; k++) z += BL[k - 1] < 0 && BL[k] >= 0;
            snprintf(d, sizeof d, "(%d Hz)", z); check(z >= 219 && z <= 222, "keys: just, from the root", d);
        }
    }
    {                                    /* the envelope, played */
        #define RMS(a, z) rms_(BN - (long)((a) * FS), BN - (long)((z) * FS))
        float lv, hd, sf; int w; long k;
        for (w = 0; w < 2; w++) {
            fresh(); west_patch(0); west_set(W_SLOPES, 0); west_set(W_DRIFT, 0); west_set(W_EBB, 0); west_set(W_KEYS, 1);
            west_set(W_ATTACK, 0); west_set(W_DECAY, 0.5f); west_set(W_SUSTAIN, w ? 0 : 0.3f); west_set(W_RELEASE, 0.45f); run(0.5f);
            west_key(50, 1); run(0.10f); hd = RMS(0.06f, 0.0f); run(2); lv = RMS(0.2f, 0);
            west_key_up(50); run(1.5f); sf = RMS(0.2f, 0);
            snprintf(d, sizeof d, "(struck %.3f, later %.4f, let go %.5f)", hd, lv, sf);
            if (w) check(hd > 0.05f && lv < 0.002f, "an envelope: SUSTAIN down, it dies away while held", d);
            else check(hd > 0.05f && lv < 0.5f * hd && lv > 0.05f * hd && sf < 0.001f, "an envelope: struck, settles, let go", d);
        }
        fresh(); west_patch(0); west_set(W_SLOPES, 0); west_set(W_DRIFT, 0); west_set(W_EBB, 0); west_set(W_ATTACK, 0); west_set(W_VELOCITY, 1); run(0.5f);
        west_key(50, 1); run(2); hd = RMS(1, 0); west_key(50, 1); run(12); west_key(50, 0.5f); run(2); sf = RMS(1, 0);
        lv = 20 * log10f(sf / hd); snprintf(d, sizeof d, "(half as hard: %.1f dB)", lv); check(lv < -10 && lv > -20, "velocity", d);
        fresh(); west_patch(0); west_set(W_SLOPES, 0); west_set(W_DRIFT, 0); west_set(W_EBB, 0); west_set(W_ATTACK, 0); west_set(W_VELOCITY, 0); run(0.5f);
        west_key(50, 0.1f); run(2); sf = RMS(1, 0); lv = 20 * log10f(sf / hd); check(fabsf(lv) < 0.2f, "VELOCITY down: every key alike", "");
        /* repeated and stolen as fast as fingers go: no jump beyond the wave's own */
        fresh(); west_patch(0); west_set(W_ATTACK, 0); west_set(W_DECAY, 0.4f); west_set(W_SUSTAIN, 0); west_set(W_RELEASE, 0); west_set(W_KEYS, 1); run(0.5f); lv = 0;
        for (i = 0; i < 80; i++) { int nn = 38 + i * 7 % 24; west_key(nn, 0.3f + 0.1f * (i % 8)); run(0.06f); for (k = BN - FS / 20; k < BN; k++) lv = fmaxf(lv, fabsf(BL[k] - BL[k - 1])); if (i & 1) west_key_up(nn); }
        snprintf(d, sizeof d, "(largest step %.4f)", lv); check(lv < 0.05f, "played fast: no clicks", d);
        west_filter(5); west_set(W_ATTACK, 0.2f); west_patch(3); check(west_filter_now() == 5 && west_get(W_ATTACK) == 0.2f, "a patch leaves the filter's kind and the envelope", ""); west_plain(); check(west_filter_now() == 0, "plain: LOW", "");
    }
    {                                    /* MONO, UNISON, GLIDE, the wheel */
        #define ALL(n) (west_note_now(0) == (n) && west_note_now(1) == (n) && west_note_now(2) == (n) && west_note_now(3) == (n))
        #define ONS (west_voice_on(0) + west_voice_on(1) + west_voice_on(2) + west_voice_on(3))
        #define SYNTH() (fresh(), west_patch(0), west_set(W_SLOPES, 0), west_set(W_DRIFT, 0), west_set(W_EBB, 0), west_set(W_KEYS, 1), west_set(W_ATTACK, 0), west_set(W_RELEASE, 0.4f), run(0.5f))
        #define HZ(sec) ({ long k_; int z_ = 0; double a_ = 0, b_ = 0; for (k_ = BN - (long)((sec) * FS); k_ < BN; k_++) if (BL[k_ - 1] < 0 && BL[k_] >= 0) { double x_ = k_ - BL[k_] / (BL[k_] - BL[k_ - 1]); if (!z_++) a_ = x_; b_ = x_; } (z_ - 1) * FS / (b_ - a_); })
        double f1, f2, f3; float lv, rm[2], pk; long k; int w;
        SYNTH(); west_set(W_VOICES, 0.5f); west_key(50, 1); run(1); f1 = HZ(0.5); west_key(57, 1); ok = ONS == 1 && west_note_now(0) == 57; run(1); f2 = HZ(0.5);
        west_key_up(57); ok &= west_note_now(0) == 50 && ONS == 1; run(1); f3 = HZ(0.5); west_key(62, 1); west_key_up(50); ok &= west_note_now(0) == 62; west_key_up(62); ok &= ONS == 0;
        snprintf(d, sizeof d, "(%.1f, %.1f, %.1f Hz)", f1, f2, f3); check(ok && fabs(f2 / f1 - 1.5) < 0.002 && fabs(f3 / f1 - 1) < 0.001, "MONO: to the new key, back to the one held", d);
        west_pedal(1); west_key(50, 1); west_key_up(50); ok = ONS == 1; west_key(52, 1); west_key_up(52); ok &= ONS == 1; west_pedal(0); ok &= ONS == 0;
        for (i = 0; i < 12; i++) west_key(40 + i, 1);
        for (i = 0; i < 12; i++) west_key_up(40 + i); ok &= ONS == 0; check(ok, "MONO: the pedal; more keys than fingers", "");
        west_set(W_KEYS, 0); west_key(50, 1); west_key(57, 1); ok = ONS == 1 && west_note_now(0) == 57; west_key_up(57); ok &= ONS == 1; west_key(57, 1); ok &= ONS == 0; check(ok, "MONO as a drone: a key moves it, the same again lets go", "");
        west_play(); west_play(); west_set(W_KEYS, 1);
        SYNTH(); west_key(50, 1); west_key(54, 1); west_set(W_VOICES, 1); west_key_up(50); west_key_up(54); ok = ONS == 0; west_key(50, 1); ok &= ALL(50); west_set(W_VOICES, 0); west_key_up(50); check(ok && ONS == 0, "VOICES changed with keys down: none left on", "");
        SYNTH(); west_set(W_VOICES, 0.5f); west_set(W_GLIDE, 0.6f); west_key(50, 1); run(1); west_key(62, 1); run(0.2f); f1 = HZ(0.05); run(4); f2 = HZ(0.5); snprintf(d, sizeof d, "(%.0f Hz on the way to %.0f)", f1, f2); check(f1 > 155 && f1 < 285 && fabs(f2 - 293.66) < 0.5, "GLIDE", d);
        west_bend(1); run(1); f1 = HZ(0.5); west_bend(-1); run(1); f3 = HZ(0.5); west_bend(0); run(1); snprintf(d, sizeof d, "(%.4f, %.4f)", f1 / f2, f3 / f2); check(fabs(f1 / f2 - 1.12246) < 0.0005 && fabs(f3 / f2 - 0.89090) < 0.0005 && fabs(HZ(0.5) / f2 - 1) < 1e-4, "the wheel: two semitones, and back in tune", d);
        for (w = 0; w < 2; w++) { SYNTH(); west_wave(WAVE_SAW); west_set(W_CUTOFF, 0.8f); west_set(W_VOICES, w ? 1.0f : 0.5f); run(0.3f); west_key(45, 1); st_t s = run(6); rm[w] = s.rms; pk = s.peak; if (w) wav("unison.wav", BL, BR, BN); }
        snprintf(d, sizeof d, "(%.1f dB over MONO, peak %.2f)", rm[1] - rm[0], pk); check(rm[1] - rm[0] > 1 && rm[1] - rm[0] < 7 && pk < 0.95f, "UNISON: bigger, not over the top", d);
        SYNTH(); west_set(W_VOICES, 1); west_set(W_GLIDE, 0.3f); lv = 0;
        for (i = 0; i < 80; i++) { int nn = 38 + i * 7 % 24; west_key(nn, 0.5f); west_bend(sinf(i)); run(0.06f); for (k = BN - FS / 20; k < BN; k++) lv = fmaxf(lv, fabsf(BL[k] - BL[k - 1])); if (i % 3) west_key_up(nn); }
        snprintf(d, sizeof d, "(largest step %.4f)", lv); check(lv < 0.09f, "UNISON played fast, bent: no clicks", d);
        fresh(); west_patch(0); west_set(W_KEYS, 0); }
    {                                    /* by itself */
        #define TURNS(sec) for (long q_ = 0, e_ = (long)((sec) * 187.5); q_ < e_; q_++) { static float l_[BLK], r_[BLK]; int on_ = ONS, v_; float a_ = 0; uint8_t was_[4]; \
            for (v_ = 0; v_ < 4; v_++) was_[v_] = (uint8_t)(west_voice_on(v_) ? west_note_now(v_) : 0); \
            west_tick(ms += 5); west_render(l_, r_, BLK); (void)on_; \
            for (v_ = 0; v_ < 4; v_++) if (west_voice_on(v_) && west_note_now(v_) != was_[v_]) { cnt++; lo = west_note_now(v_) < lo ? west_note_now(v_) : lo; hi = west_note_now(v_) > hi ? west_note_now(v_) : hi; heard |= 1u << (west_note_now(v_) - west_root_now() + 120) % 12; line = line * 31 + (uint32_t)west_note_now(v_); } \
            for (v_ = 0; v_ < BLK; v_++) a_ = fmaxf(a_, fmaxf(fabsf(l_[v_]), fabsf(r_[v_]))); if (a_ > top) top = a_; if (!(a_ < 2)) cnt = -100000; if (a_ > 0.001f) loud++; else quiet++; }
        #define ZERO() (cnt = 0, lo = 200, hi = 0, heard = 0, line = 0, top = 0, loud = quiet = 0)
        int cnt, lo, hi, loud, quiet, slow_n; uint32_t heard, line, ms = 5000, first; float top;
        fresh(); west_patch(0); ZERO(); TURNS(5); check(cnt == 0 && loud == 0 && !west_going(), "SELF down: nothing by itself", "");
        west_set(W_SCALE, 2.5f / 8); west_set(W_SELF, 0.75f); west_set(W_ATTACK, 0.4f); west_set(W_RELEASE, 0.5f); ZERO(); TURNS(120); first = line;
        snprintf(d, sizeof d, "(%d notes in 2 min, %d to %d, peak %.2f)", cnt, lo, hi, top);
        check(cnt > 60 && cnt < 140 && lo >= 38 && hi <= 38 + 24 && (heard & ~0x4A9u) == 0 && heard == 0x4A9u && top < 0.95f, "SELF: in the scale and the range", d);
        west_play(); ZERO(); TURNS(20); check(cnt == 0 && !west_going() && ONS == 0, "PLAY stops it", ""); west_play(); ZERO(); TURNS(5); check(cnt > 0 && west_going(), "PLAY: on again", "");
        west_set(W_SELF, 0.2f); ZERO(); TURNS(300); slow_n = cnt; snprintf(d, sizeof d, "(%d in 5 min)", cnt); check(slow_n > 8 && slow_n < 35, "SELF low: seldom", d);
        west_unit(777); west_init(); west_set(W_SCALE, 2.5f / 8); west_set(W_SELF, 0.75f); ZERO(); TURNS(120); check(line != first && cnt > 60, "another SP-1: another tune", "");
        fresh(); west_patch(0); west_track(0); west_track(1); west_note(1, 45); west_set(W_SELF, 0.7f); TURNS(30); west_play(); west_play(); west_track(2); { int n2 = west_note_now(2); ok = 1; for (i = 0; i < 60; i++) { TURNS(1); ok &= west_voice_on(2) && west_note_now(2) == n2; } } check(ok, "a voice put on by hand is left alone", "");
        west_set(W_VOICES, 1); west_play(); west_play(); if (west_voice_on(2)) west_track(2);
        west_set(W_KEYS, 1); west_key(50, 1); ok = 1; for (i = 0; i < 20; i++) { TURNS(1); ok &= ALL(50); } west_key_up(50); ZERO(); TURNS(20); check(ok && cnt > 0, "UNISON: a key held has it, then it goes on", "");
        west_set(W_SELF, 0); check(ONS == 0 && !west_going(), "SELF down again: a synth falls silent", "");
        west_set(W_VOICES, 0); west_set(W_KEYS, 0); west_set(W_SELF, 0.9f); TURNS(10); west_set(W_SELF, 0); i = ONS; TURNS(5); check(i > 0 && ONS == i, "and a drone stays on what it had", "");
        { static uint8_t b[WEST_SOUND]; west_set(W_SELF, 0.6f); west_keep(b); west_play(); if (west_going()) west_play(); fresh(); ok = west_bring(b, WEST_SOUND); TURNS(10); ok &= !west_going() && ONS == 0; west_play(); TURNS(30); check(ok && west_going() && ONS > 0, "kept: silent till PLAY, then by itself", ""); }
        { static uint8_t b[WEST_SOUND], d2[WEST_SOUND]; uint32_t n2; fresh(); west_patch(0); n2 = west_keep(d2); west_set(W_KEYS, 1); west_keep(b); fresh(); west_patch(0); west_play(); west_set(W_SELF, 0.8f); TURNS(10);
          ok = west_bring(d2, n2) && ONS > 0 && !west_going(); check(ok, "a drone brought over it: its notes stay", ""); west_set(W_SELF, 0.8f); TURNS(10); ok = west_bring(b, n2) && ONS == 0; check(ok, "a synth brought over it: silent", ""); }
        for (i = 0; i < 8; i++) { fresh(); west_set(W_SCALE, (i + 0.5f) / 8); west_set(W_RANGE, i / 7.0f); west_set(W_SELF, 1); west_set(W_LENGTH, i / 7.0f); west_root(24); ZERO(); TURNS(20); if (cnt < 20 || hi > 96 || top > 0.97f) { snprintf(d, sizeof d, "(%d: %d, %d, %.2f)", i, cnt, hi, top); check(0, "every scale", d); } }
        fresh(); west_patch(0); }
    {                                    /* the filter's kinds: a sine through each, against the sums' own arithmetic */
        double worst = 0, flat = 0, step = 0;
        for (int kind = 0; kind < WEST_NFILTER; kind++)
            for (int c = 0; c < 5; c++) {
                static const float C[5] = {0.02f, 0.10f, 0.155f, 0.21f, 0.4f};
                double e = 0, w = 73.4162 / (40.0 * pow(2, 8.8 * C[c]) * sqrt(73.4162 / 110)), h, got;
                double _Complex p = 1 / (1 + w * I), t[5] = {1, p, p * p, p * p * p, p * p * p * p}, sum = 0;
                static const double T[8][5] = {{0, 0, 0, 0, 1}, {0, 0, 1, 0, 0}, {0, 0, 4, -8, 4}, {0, 2, -2, 0, 0}, {1, -2, 1, 0, 0}, {1, -4, 6, -4, 1}, {1, -2, 2, 0, 0}, {1, -4, 12, -16, 8}};
                fresh(); west_patch(0); west_set(W_CUTOFF, C[c]); west_set(W_SLOPES, 0); west_set(W_DRIFT, 0); west_set(W_EBB, 0);
                west_set(W_GATE, 0); west_filter(kind); west_note(0, 38); west_track(0); run(9);
                for (long k = BN - 2 * FS; k < BN; k++) e += (double)BL[k] * BL[k];
                if (flat == 0) { double s = 0; west_filter(0); west_set(W_CUTOFF, 1); run(2); for (long k = BN - FS; k < BN; k++) s += (double)BL[k] * BL[k]; flat = 2 * s; }
                for (i = 0; i < 5; i++) sum += T[kind][i] * t[i];
                h = cabs(sum); got = sqrt(e / flat);
                if (fabs(got - h) > worst) worst = fabs(got - h);
            }
        snprintf(d, sizeof d, "(within %.3f)", worst); check(worst < 0.03, "the filter's kinds: as their sums say", d);
        fresh(); west_patch(0); west_set(W_CUTOFF, 0.3f); west_set(W_RESONANCE, 0.6f); west_set(W_SLOPES, 0); west_track(0); run(4);
        for (i = 0; i < 40; i++) { west_filter((i * 5 + 1) % 8); run(0.07f); for (long k = BN - FS / 20; k < BN; k++) if (fabs(BL[k] - BL[k - 1]) > step) step = fabs(BL[k] - BL[k - 1]); }
        snprintf(d, sizeof d, "(largest step %.4f)", step); check(step < 0.02, "the filter's kinds: changed without a click", d);
    }
    {                                    /* the CEM3372's own: the passband as loud however high the resonance */
        double a[2] = {0, 0};
        for (i = 0; i < 2; i++) {
            long k;
            fresh(); west_patch(0); west_set(W_CUTOFF, 0.75f); west_set(W_SLOPES, 0); west_set(W_DRIFT, 0); west_set(W_EBB, 0);
            west_set(W_RESONANCE, i ? 0.7f : 0.0f); west_note(0, 38); west_track(0); run(6);
            for (k = BN - 2 * FS; k < BN; k++) a[i] += (double)BL[k] * BL[k];
        }
        snprintf(d, sizeof d, "(%+.2f dB)", 10 * log10(a[1] / a[0]));
        check(fabs(10 * log10(a[1] / a[0])) < 0.5, "resonance: a low sine as loud with it", d);
    }
    printf("PASS: %d failed\n", fails);
    return fails != 0;
}
