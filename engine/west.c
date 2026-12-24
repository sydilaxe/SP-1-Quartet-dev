/* SPDX-License-Identifier: MIT */
/* Quartet's sound (west.h). 48 kHz throughout; libm only at the block rate. */
#include <math.h>
#include <stddef.h>
#include "west.h"

#define FS 48000.0f
#define N WEST_BLOCK
#define NV WEST_NV
#define NP 3                             /* pings at once */
#define BT ((float)N / FS)               /* a block, seconds */
#define PI 3.14159265f
#define INL static inline __attribute__((always_inline))

INL float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
INL float u7(uint8_t x) { return (float)x * 0.01f; }
static uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
static float rndf(uint32_t *s) { return (float)(int32_t)rnd(s) * (1.0f / 2147483648.0f); }   /* -1..1 */
static float tau(float seconds) { return 1.0f - expf(-BT / seconds); }    /* a one-pole's step a block */

/* -------------------------------------------------------------- waveforms --- */
/* one turn of 1024 and a guard; the bright waveforms are summed from their harmonics, four times over, so each
 * pitch gets as many as fit under 20 kHz or so */
#define TBITS 10
#define TN (1u << TBITS)
#define NBAND 4
static float tsine[TN + 1u];
static float twave[3][NBAND][TN + 1u];
static const uint8_t HARM[NBAND] = {120, 48, 18, 9};
static const float BAND_TO[NBAND - 1] = {165.0f, 415.0f, 1100.0f};   /* Hz: up to here, this many harmonics */

INL float look(const float *t, uint32_t ph)
{
    uint32_t i = ph >> (32 - TBITS);
    float f = (float)((ph >> 8) & 0x3FFFu) * (1.0f / 16384.0f);
    return t[i] + f * (t[i + 1] - t[i]);
}
/* the sine of x turns, |x| < 128 */
INL float sint(float x) { return look(tsine, (uint32_t)(int32_t)(x * 16777216.0f) << 8); }

static void tables(void)
{
    static int made;
    uint32_t i, k, w, b;
    if (made)
        return;
    for (i = 0; i <= TN; i++)
        tsine[i] = sinf(2.0f * PI * (float)(i & (TN - 1u)) / (float)TN);
    for (w = 0; w < 3; w++)
        for (b = 0; b < NBAND; b++) {
            float *t = twave[w][b], top = 0.0f;
            for (i = 0; i <= TN; i++)
                t[i] = 0.0f;
            for (k = 1; k <= HARM[b]; k++) {
                float a, x = PI * (float)k / (float)(HARM[b] + 1u);
                if (w < 2u && !(k & 1u))
                    continue;
                a = w == 0u ? ((k & 2u) ? -1.0f : 1.0f) / (float)(k * k) : 1.0f / (float)k;
                if (w > 0u)
                    a *= sinf(x) / x;    /* (Lanczos: no ringing at the edges) */
                for (i = 0; i <= TN; i++)
                    t[i] += a * tsine[(i * k) & (TN - 1u)];
            }
            for (i = 0; i <= TN; i++)
                top = fabsf(t[i]) > top ? fabsf(t[i]) : top;
            for (i = 0; i <= TN; i++)
                t[i] /= top;
        }
    made = 1;
}
/* as loud as the sine */
static const float WAVE_GAIN[WEST_NWAVE] = {1.0f, 1.15f, 0.62f, 0.95f};
static const float *wave_table(int w, float hz)
{
    int b = hz < BAND_TO[0] ? 0 : hz < BAND_TO[1] ? 1 : hz < BAND_TO[2] ? 2 : 3;
    return w == WAVE_SINE ? tsine : twave[w - 1][b];
}

/* --------------------------------------------------------------- settings --- */
/* the chords, in just intonation: whole-number ratios to the root, so held notes lock instead of beating */
static const float CHORD[WEST_NCHORD][NV] = {
    {1.0f, 1.5f, 2.0f, 3.0f},            /* FIFTHS */
    {1.0f, 1.5f, 2.4f, 3.6f},            /* MINOR: 1, 3/2, 12/5, 18/5 */
    {1.0f, 1.5f, 2.5f, 3.5f},            /* HARMONIC: 2:3:5:7, the seventh harmonic's own seventh */
    {1.0f, 1.5f, 2.25f, 2.6666667f},     /* SUS: 1, 3/2, 9/4, 8/3 */
};
static const float RATIO[8] = {0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f};
static const struct {
    const char *name;
    uint8_t wave, set[8], ratio;         /* FOLD FM CUTOFF RESONANCE, SLOPES PACE DRIFT SYMMETRY; every voice's
                                          * RATIO; in hundredths */
} PATCH[WEST_NPATCH] = {
    {"SINE",   WAVE_SINE,     { 0,  0, 100,  0,  40, 35, 30,  0}, 18},
    {"FOLD",   WAVE_SINE,     {45,  0,  80, 10,  60, 35, 30,  0}, 18},
    {"HOLLOW", WAVE_TRIANGLE, {12, 15,  60, 45,  45, 30, 35,  0}, 43},
    {"REED",   WAVE_SINE,     {30, 45,  70, 20,  50, 40, 30, 60}, 18},
    {"GLASS",  WAVE_SINE,     { 5, 60,  90,  0,  65, 45, 40,  0}, 80},
    {"BRASS",  WAVE_SAW,      { 0,  0,  45, 30,  75, 30, 45,  0}, 18},
    {"TIDAL",  WAVE_SINE,     {70, 25,  60, 50, 100, 25, 40, 30},  5},
    {"GROWL",  WAVE_SQUARE,   {20, 50,  38, 65,  60, 50, 50, 40},  5},
};

static struct {
    float set[W_NSET], lean[W_NSET];
    int chord, root, wave, patch, own_wave[NV];
    uint8_t on, kept;
} st;
/* what the render reads, each a word: set by the main loop, taken at a block's start */
static volatile float c_set[W_NSET] /* the setting and its lean */, c_hz[NV];
static volatile uint32_t c_on;
static volatile int c_wave[NV];

/* ----------------------------------------------------------------- voices --- */
typedef struct {
    uint32_t pc, pm;                     /* the principal's and the modulator's phases */
    float hz, ou, slope;                 /* its pitch (gliding), its wander, its slope's turn */
    const float *tab, *next;             /* its waveform; the one it is fading to */
    float gnow, gnext, xf;
    float env, gate;                     /* the swell, and the gate with everything on it */
    float idx, k, s, wet, al, ar;   /* where the last block's ramps ended */
    float G, res, inv, z[4];             /* the filter: its coefficients, its four poles */
    float ratio;                            /* its FM ratio, gliding */
} voice_t;
static voice_t vo[NV];
typedef struct {
    int on;
    uint32_t ph, pm, dp;
    float c, kc, gl, gr;
} ping_t;
static ping_t pg[NP];

static float P[W_NSET];                  /* the settings, gliding */
static float ebb_ph, ebb_g, ping_wait;
static float dcl, dcr, peak;
static volatile float v_gate[NV], v_ping, v_peak;
static struct { float l1, l2, r1, r2; } hp, lp;

static uint32_t unit_id, rng;
static float un_tune, un_pace[NV + 1], un_side;

void west_unit(uint32_t id) { unit_id = id; }

static void unit_init(void)
{
    static const float APART[NV] = {1.0f, 0.83f, 1.19f, 1.37f};
    uint32_t h = unit_id ^ 0x9E3779B9u, i;
    h ^= h >> 16;                        /* (MurmurHash3's finalizer: near numbers, far apart) */
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    rng = h ? h : 1u;
    un_tune = 6.0f * rndf(&rng);         /* cents, at DRIFT's middle and over */
    un_side = rndf(&rng) < 0.0f ? -1.0f : 1.0f;
    for (i = 0; i < NV; i++)
        un_pace[i] = APART[i] * (1.0f + 0.2f * rndf(&rng));
    un_pace[NV] = 1.0f + 0.25f * rndf(&rng);
}

/* the two cuts: a state-variable filter (Butterworth, trapezoidal), faded in over the fader's first twentieth */
static void cut(float *s, float amt, float hz, int high, float *l, float *r)
{
    float g = tanf(PI * hz / FS), wet = clampf(amt * 20.0f, 0.0f, 1.0f);
    float a1 = 1.0f / (1.0f + g * (g + 1.41421356f)), a2 = g * a1, a3 = g * a2;
    float d = high ? 1.0f : 1.0f - wet, b = high ? -1.41421356f * wet : 0.0f, w = high ? -wet : wet;
    float l1 = s[0], l2 = s[1], r1 = s[2], r2 = s[3];
    uint32_t i;
    for (i = 0; i < N; i++) {
        float x = l[i], v3 = x - l2, v1 = a1 * l1 + a2 * v3, v2 = l2 + a2 * l1 + a3 * v3;
        l1 = 2.0f * v1 - l1;
        l2 = 2.0f * v2 - l2;
        l[i] = d * x + b * v1 + w * v2;
        x = r[i];
        v3 = x - r2;
        v1 = a1 * r1 + a2 * v3;
        v2 = r2 + a2 * r1 + a3 * v3;
        r1 = 2.0f * v1 - r1;
        r2 = 2.0f * v2 - r2;
        r[i] = d * x + b * v1 + w * v2;
    }
    s[0] = l1;
    s[1] = l2;
    s[2] = r1;
    s[3] = r2;
}

/* a voice's own steps: OCTAVE's -1, 0, +1 and RATIO's eight */
static float oct(int n)
{
    float x = c_set[W_VOICE + 4 * n + V_OCTAVE];
    return x < 0.3333f ? 0.5f : x < 0.6667f ? 1.0f : 2.0f;
}
static float ratio(int n) { return RATIO[(int)clampf(c_set[W_VOICE + 4 * n + V_RATIO] * 8.0f, 0.0f, 7.0f)]; }

/* the filter's overload, as its transconductors' is: soft, and what holds the singing steady */
INL float soft(float x)
{
    x = clampf(x, -1.5f, 1.5f);
    return x - 0.148148148f * x * x * x;
}

/* what voice n has of a page 1 or 2 setting: the unit's, and its own distance from it */
static float has(int n, int s, int t) { return clampf(P[s] + (2.0f * P[W_OWN + WEST_NOWN * n + t] - 1.0f), 0.0f, 1.0f); }

static void voice(int n, uint32_t on, int wave, float *l, float *r)
{
    const float FOLD = has(n, W_FOLD, T_FOLD), FM = has(n, W_FM, T_FM), CUTOFF = has(n, W_CUTOFF, T_CUTOFF);
    const float RESONANCE = has(n, W_RESONANCE, T_RESONANCE), SYMMETRY = has(n, W_SYMMETRY, T_SYMMETRY);
    voice_t *v = &vo[n];
    const float step = 1.0f / (float)N;
    const float *own = &P[W_VOICE + 4 * n];
    float want = c_hz[n] * oct(n), f, c, sl, k, s, wet, idx, amp, pan, al, ar, G, res, inv, g, want_r = ratio(n);
    float didx, dk, ds, dwet, dal, dar, dG, dres, dinv, xf, dxf;
    uint32_t i, dc, dm, pc = v->pc, pm = v->pm;
    const float *tab, *nxt;

    /* the swell: 1.5 s in, 3 s out (the time to some two thirds), as slow at the start as a hand on a fader */
    v->env += ((on ? 1.0f : 0.0f) - v->env) * tau(on ? 1.5f : 3.0f);
    if (!on && v->env < 0.0003f) {       /* gone: at rest until it is wanted */
        v->env = v->gate = v->al = v->ar = v->z[0] = v->z[1] = v->z[2] = v->z[3] = 0.0f;
        v->hz = 0.0f;
        v_gate[n] = 0.0f;
        return;
    }
    if (v->hz == 0.0f) {                 /* from rest: in tune at once */
        v->hz = want;
        v->tab = v->next = wave_table(wave, want);
        v->gnow = v->gnext = WAVE_GAIN[wave];
        v->xf = 0.0f;
        v->ratio = want_r;
    }
    v->ratio += (want_r - v->ratio) * tau(0.05f);
    if (fabsf(want_r - v->ratio) < 1e-4f)
        v->ratio = want_r;
    v->hz += (want - v->hz) * tau(0.25f);
    if (fabsf(v->hz - want) < 0.0005f * want * 0.01f)
        v->hz = want;

    /* DRIFT: a slow wander, and the unit's own tuning; both squared away to nothing at the bottom */
    v->ou += -v->ou * (BT / 9.0f) + 0.5f * sqrtf(2.0f * BT / 9.0f) * rndf(&rng) * 1.7320508f;
    f = v->hz * exp2f((P[W_DRIFT] * P[W_DRIFT] * 22.0f * v->ou + clampf(2.0f * P[W_DRIFT], 0.0f, 1.0f) * un_tune) *
                      (1.0f / 1200.0f));

    /* the slope: up and down, 90 s .. 3 s a turn */
    v->slope += un_pace[n] * BT / (90.0f * powf(1.0f / 30.0f, P[W_PACE]));
    if (v->slope >= 1.0f)
        v->slope -= 1.0f;
    sl = 0.5f - 0.5f * cosf(2.0f * PI * v->slope);           /* 0 .. 1 .. 0 */

    /* the gate: one control for how loud and how bright, eased as a vactrol eases */
    c = v->env * (1.0f - 0.85f * P[W_SLOPES] * (1.0f - sl));
    v->gate += (c - v->gate) * tau(0.06f);
    c = v->gate;
    v_gate[n] = c;
    /* the filter: 40 Hz .. 18 kHz over the fader, following the notes by half, closing with the gate by up to four
     * octaves; near the top it is simply open. RESONANCE's top tenth sings */
    g = 40.0f * exp2f(8.8f * CUTOFF) * sqrtf(f * (1.0f / 110.0f)) * exp2f(-4.0f * (1.0f - c) * (1.0f - 0.5f * CUTOFF));
    g = tanf(PI * clampf(g, 20.0f, 18000.0f) / FS);
    G = g / (1.0f + g);
    res = 4.4f * RESONANCE * (2.0f - RESONANCE) * (0.6f + 0.4f * RESONANCE);
    /* (no whistling where only tweeters and the mixer's feedback would hear it) */
    res *= 1.0f - 0.8f * clampf((CUTOFF - 0.8f) * 5.0f, 0.0f, 1.0f);
    inv = 1.0f / (1.0f + res * G * G * G * G);

    /* the timbre: the slope works the folder too */
    k = clampf(FOLD * (1.0f - 0.6f * P[W_SLOPES] * (1.0f - sl)), 0.0f, 1.0f);
    wet = clampf(k * 10.0f, 0.0f, 1.0f);
    k = (1.0f + 6.5f * k) * (1.0f / (2.0f * PI));            /* in turns: 1 .. 7.5 radians, two folds and more */
    s = SYMMETRY * 0.25f;
    idx = FM * FM * 3.0f * (1.0f - 0.5f * P[W_SLOPES] * (1.0f - sl)) * 683565275.576f;   /* 2^32 / 2 pi */
    amp = 0.92f * c * own[V_LEVEL] * own[V_LEVEL] * (1.0f + 0.2f * res);   /* (resonance thins the lows: some back) */
    pan = 0.25f * PI * (1.0f + un_side * (2.0f * own[V_PAN] - 1.0f));
    al = amp * cosf(pan);
    ar = amp * sinf(pan);

    /* a new waveform, or the same one for a new pitch: a crossfade of some 40 ms */
    if (v->tab == v->next && wave_table(wave, want) != v->tab) {
        v->next = wave_table(wave, want);
        v->gnext = WAVE_GAIN[wave];
        v->xf = 0.0f;
    }
    tab = v->tab;
    nxt = v->next;
    xf = v->xf;
    dxf = step * 0.125f;

    dc = (uint32_t)(f * (4294967296.0f / FS));
    dm = (uint32_t)(f * v->ratio * (4294967296.0f / FS));
    didx = (idx - v->idx) * step;
    dk = (k - v->k) * step;
    ds = (s - v->s) * step;
    dwet = (wet - v->wet) * step;
    dal = (al - v->al) * step;
    dar = (ar - v->ar) * step;
    dG = (G - v->G) * step;
    dres = (res - v->res) * step;
    dinv = (inv - v->inv) * step;
    {
        float vi = v->idx, vk = v->k, vs = v->s, vw = v->wet, gl = v->al, gr = v->ar;
        float vG = v->G, vres = v->res, vinv = v->inv, z1 = v->z[0], z2 = v->z[1], z3 = v->z[2], z4 = v->z[3];
        const float g0 = v->gnow, g1 = v->gnext;
        const int fade = tab != nxt, folds = v->wet > 0.0f || wet > 0.0f;
        for (i = 0; i < N; i++) {
            uint32_t ph = pc + (uint32_t)(int32_t)(vi * look(tsine, pm));
            float x = look(tab, ph) * g0;
            pc += dc;
            pm += dm;
            vi += didx;
            if (fade) {
                x += (look(nxt, ph) * g1 - x) * xf;
                xf += dxf;
            }
            if (folds) {
                x += vw * (sint(vk * x + vs) - x);
                vk += dk;
                vs += ds;
                vw += dwet;
            }
            vG += dG;
            vres += dres;
            vinv += dinv;
            {                            /* four trapezoidal poles and the feedback round them, solved at once */
                float h = 1.0f - vG, y, t;
                y = h * (((vG * z1 + z2) * vG + z3) * vG + z4);
                x = soft((x * 0.25f - vres * y) * vinv);
                t = vG * (x - z1);
                x = t + z1;
                z1 = x + t;
                t = vG * (x - z2);
                x = t + z2;
                z2 = x + t;
                t = vG * (x - z3);
                x = t + z3;
                z3 = x + t;
                t = vG * (x - z4);
                x = t + z4;
                z4 = x + t;
            }
            gl += dal;
            gr += dar;
            l[i] += x * gl;
            r[i] += x * gr;
        }
        v->z[0] = z1;
        v->z[1] = z2;
        v->z[2] = z3;
        v->z[3] = z4;
    }
    v->pc = pc;
    v->pm = pm;
    v->idx = idx;
    v->k = k;
    v->s = s;
    v->wet = wet;
    v->al = al;
    v->ar = ar;
    v->G = G;
    v->res = res;
    v->inv = inv;
    if (tab != nxt) {
        v->xf = xf;
        if (xf >= 0.9999f) {
            v->tab = nxt;
            v->gnow = v->gnext;
        }
    }
}

/* PINGS: from none, through a few a minute, to some five a second; on a held note, up to two octaves over it */
static void pings(uint32_t on, float *l, float *r)
{
    float d = P[W_PINGS], mean, top = 0.0f;
    uint32_t i, j, cnt = 0;
    if (d < 0.01f || !on) {
        ping_wait = -1.0f;
    } else {
        mean = 1.0f / (5.0f * d * d + 0.03f);
        if (ping_wait < 0.0f || ping_wait > 2.0f * mean)
            ping_wait = mean * (0.5f + 0.5f * rndf(&rng));
        ping_wait -= BT;
        if (ping_wait <= 0.0f) {
            ping_t *p = &pg[0];
            uint32_t pick;
            float hz = 0.0f, pan;
            ping_wait = mean * (1.0f + 0.8f * rndf(&rng));
            for (i = 0; i < NV; i++)
                cnt += (on >> i) & 1u;
            pick = rnd(&rng) % cnt;
            for (i = 0; i < NV; i++)
                if (((on >> i) & 1u) && pick-- == 0u)
                    hz = c_hz[i] * oct((int)i);
            hz *= (float)(1u << (rnd(&rng) % 3u));
            while (hz > 1800.0f)
                hz *= 0.5f;
            hz *= exp2f(clampf(2.0f * P[W_DRIFT], 0.0f, 1.0f) * un_tune * (1.0f / 1200.0f));
            for (i = 1; i < NP; i++)     /* a free one, or the quietest */
                if (pg[i].c < p->c)
                    p = &pg[i];
            if (p->c < 0.05f) {
                p->on = 1;
                p->ph = p->pm = 0u;
                p->dp = (uint32_t)(hz * (4294967296.0f / FS));
                p->c = 0.55f + 0.45f * fabsf(rndf(&rng));
                p->kc = expf(-1.0f / (FS * (0.25f + 0.55f * fabsf(rndf(&rng)))));
                pan = 0.25f * PI * (1.0f + 0.8f * rndf(&rng));
                p->gl = 0.3f * cosf(pan);
                p->gr = 0.3f * sinf(pan);
            }
        }
    }
    for (j = 0; j < NP; j++) {
        ping_t *p = &pg[j];
        float c = p->c, kc = p->kc, gl = p->gl, gr = p->gr;
        uint32_t ph = p->ph, pm = p->pm, dp = p->dp, dm = dp * 2u;
        if (!p->on)
            continue;
        for (i = 0; i < N; i++) {
            /* the sine starts at 0, so the strike has no click; its brightness dies before it does */
            float y = look(tsine, ph + (uint32_t)(int32_t)(c * c * 5.0e8f * look(tsine, pm))) * c * c;
            ph += dp;
            pm += dm;
            c *= kc;
            l[i] += y * gl;
            r[i] += y * gr;
        }
        p->ph = ph;
        p->pm = pm;
        p->c = c;
        if (c < 0.003f) {
            p->on = 0;
            p->c = 0.0f;
        }
        top = c > top ? c : top;
    }
    v_ping = top;
}

/* straight through up to 0.6, then bending toward 1: the drones stay pure, four full faders still never clip */
INL float knee(float x)
{
    float a = fabsf(x), t;
    if (a <= 0.6f)
        return x;
    t = (a - 0.6f) * 2.5f;
    a = 0.6f + 0.4f * t / (1.0f + t);
    return x < 0.0f ? -a : a;
}

static void block(float *l, float *r)
{
    const float g = tau(0.05f), kdc = 2.0f * PI * 4.0f / FS;
    uint32_t i, on = c_on;
    int n;
    float e, de, eb;
    for (i = 0; i < W_NSET; i++) {
        P[i] += (c_set[i] - P[i]) * g;
        if (fabsf(P[i] - c_set[i]) < 1e-4f)
            P[i] = c_set[i];
    }
    for (i = 0; i < N; i++)
        l[i] = r[i] = 0.0f;
    for (n = 0; n < NV; n++)
        voice(n, (on >> n) & 1u, c_wave[n], l, r);
    pings(on, l, r);

    /* EBB: the whole sinks and comes back, three times slower than the slopes: what goes round in the mixer is left
     * alone for a while */
    ebb_ph += un_pace[NV] * BT / (270.0f * powf(1.0f / 30.0f, P[W_PACE]));
    if (ebb_ph >= 1.0f)
        ebb_ph -= 1.0f;
    eb = 1.0f - 0.86f * P[W_EBB] * (0.5f - 0.5f * cosf(2.0f * PI * ebb_ph));
    eb *= eb;
    e = ebb_g;
    de = (eb - e) * (1.0f / (float)N);
    ebb_g = eb;
    peak *= 0.97f;
    for (i = 0; i < N; i++) {            /* SYMMETRY's offset out, the limiter, EBB */
        float x = l[i], y = r[i], a;
        dcl += kdc * (x - dcl);
        dcr += kdc * (y - dcr);
        e += de;
        x = knee(x - dcl) * e;
        y = knee(y - dcr) * e;
        a = fabsf(x) > fabsf(y) ? fabsf(x) : fabsf(y);
        peak = a > peak ? a : peak;
        l[i] = x;
        r[i] = y;
    }
    if (peak < 1e-7f) {                  /* under the 24th bit: silence */
        peak = dcl = dcr = 0.0f;
        for (i = 0; i < N; i++)
            l[i] = r[i] = 0.0f;
    }
    v_peak = peak;
    if (P[W_LOWCUT] > 0.001f)
        cut(&hp.l1, P[W_LOWCUT], 25.0f * powf(24.0f, P[W_LOWCUT]), 1, l, r);        /* 25 .. 600 Hz */
    else
        hp.l1 = hp.l2 = hp.r1 = hp.r2 = 0.0f;
    if (P[W_HIGHCUT] > 0.001f)
        cut(&lp.l1, P[W_HIGHCUT], 16000.0f * powf(0.02f, P[W_HIGHCUT]), 0, l, r);   /* 16 kHz .. 320 Hz */
    else
        lp.l1 = lp.l2 = lp.r1 = lp.r2 = 0.0f;
}

void west_render(float *l, float *r, uint32_t n)
{
    uint32_t o;
    for (o = 0; o + N <= n; o += N)
        block(l + o, r + o);
}

/* -------------------------------------------------------------- the brain --- */
static void notes(void)
{
    int v;
    float hz = 440.0f * exp2f((float)(st.root - 69) * (1.0f / 12.0f));
    for (v = 0; v < NV; v++)
        c_hz[v] = hz * CHORD[st.chord][v];
}

void west_init(void)
{
    static const voice_t zv;
    static const ping_t zp;
    static const float PLACE[NV] = {0.42f, 0.73f, 0.15f, 0.95f};
    int i;
    tables();
    unit_init();
    for (i = 0; i < NV; i++) {
        vo[i] = zv;
        vo[i].slope = 0.5f + 0.5f * rndf(&rng);
        vo[i].ou = 0.5f * rndf(&rng);
        vo[i].pc = rnd(&rng);
        vo[i].pm = rnd(&rng);
        vo[i].tab = vo[i].next = tsine;
        v_gate[i] = 0.0f;
    }
    for (i = 0; i < NP; i++)
        pg[i] = zp;
    ebb_ph = 0.5f + 0.5f * rndf(&rng);
    ebb_g = 1.0f;
    ping_wait = -1.0f;
    dcl = dcr = peak = 0.0f;
    hp.l1 = hp.l2 = hp.r1 = hp.r2 = lp.l1 = lp.l2 = lp.r1 = lp.r2 = 0.0f;
    st.chord = 0;
    st.root = 38;                        /* D2 */
    st.on = 0;
    st.kept = 0x0F;
    for (i = 0; i < W_NSET; i++)
        west_lean(i, 0.0f);
    for (i = 0; i < NV; i++) {
        west_set(W_VOICE + 4 * i + V_LEVEL, 0.75f);
        west_set(W_VOICE + 4 * i + V_OCTAVE, 0.5f);
        west_set(W_VOICE + 4 * i + V_PAN, PLACE[i]);
    }
    west_set(W_EBB, 0.4f);
    west_set(W_PINGS, 0.0f);
    west_set(W_LOWCUT, 0.0f);
    west_set(W_HIGHCUT, 0.0f);
    west_patch(0);
    c_on = 0u;
    notes();
    for (i = 0; i < W_NSET; i++)
        P[i] = c_set[i];
}

int west_fader(int layer, int k)
{
    int v = layer - WEST_PAGES;
    return v < NV ? 4 * layer + k : W_OWN + WEST_NOWN * (v - NV) + k;
}
float west_detent(int s, float x)
{
    const float D = 0.03f;
    if (s < W_OWN)
        return x;
    return x < 0.5f - D ? x * (0.5f / (0.5f - D)) : x > 0.5f + D ? 1.0f - (1.0f - x) * (0.5f / (0.5f - D)) : 0.5f;
}
float west_get(int s) { return s >= 0 && s < W_NSET ? st.set[s] : 0.0f; }
static void lean(int s)
{
    if (s >= 0 && s < W_NSET)
        c_set[s] = clampf(st.set[s] + st.lean[s], 0.0f, 1.0f);
}
void west_set(int s, float x)
{
    if (s >= 0 && s < W_NSET)
        st.set[s] = clampf(x, 0.0f, 1.0f);
    lean(s);
}
void west_lean(int s, float by)
{
    if (s >= 0 && s < W_NSET)
        st.lean[s] = clampf(by, -1.0f, 1.0f);
    lean(s);
}
float west_leaning(int s) { return s >= 0 && s < W_NSET ? st.lean[s] : 0.0f; }
void west_track(int v)
{
    if (v >= 0 && v < NV)
        c_on = st.on ^= (uint8_t)(1u << v);
}
int west_voice_on(int v) { return (st.on >> v) & 1; }
void west_play(void)
{
    if (st.on) {
        st.kept = st.on;
        st.on = 0;
    } else {
        st.on = st.kept;
    }
    c_on = st.on;
}
void west_chord(int c)
{
    if (c >= 0 && c < WEST_NCHORD) {
        st.chord = c;
        notes();
    }
}
int west_chord_now(void) { return st.chord; }
void west_root(int d)
{
    int r = st.root + d;
    if (r >= WEST_ROOT_LO && r <= WEST_ROOT_HI) {
        st.root = r;
        notes();
    }
}
int west_root_now(void) { return st.root; }
static void waves(void)
{
    int i;
    for (i = 0; i < NV; i++)
        c_wave[i] = st.own_wave[i] < 0 ? st.wave : st.own_wave[i];
}
void west_wave(int w)
{
    if (w >= 0 && w < WEST_NWAVE)
        st.wave = w;
    waves();
}
void west_voice_wave(int v, int w)
{
    if (v >= 0 && v < NV && w >= -1 && w < WEST_NWAVE)
        st.own_wave[v] = w;
    waves();
}
int west_voice_wave_now(int v) { return v >= 0 && v < NV ? st.own_wave[v] : -1; }
int west_wave_now(void) { return st.wave; }
void west_patch(int i)
{
    int k;
    i = i < 0 ? WEST_NPATCH - 1 : i >= WEST_NPATCH ? 0 : i;
    st.patch = i;
    for (k = 0; k < NV; k++)
        st.own_wave[k] = -1;
    for (k = W_OWN; k < W_NSET; k++)
        west_set(k, 0.5f);
    west_wave(PATCH[i].wave);
    for (k = 0; k < 8; k++)
        west_set(W_FOLD + k, u7(PATCH[i].set[k]));
    for (k = 0; k < NV; k++)
        west_set(W_VOICE + 4 * k + V_RATIO, u7(PATCH[i].ratio));
}
int west_patch_now(void) { return st.patch; }
const char *west_patch_name(int i) { return i >= 0 && i < WEST_NPATCH ? PATCH[i].name : "?"; }

float west_voice_level(int v) { return v >= 0 && v < NV ? v_gate[v] : 0.0f; }
float west_ping_level(void) { return v_ping; }
float west_peak(void) { return v_peak; }
