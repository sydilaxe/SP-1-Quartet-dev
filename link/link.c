/* SPDX-License-Identifier: MIT */
/* The link (link.h; docs/link.md). Every number a unit has is a control change; both ends send what changes. The unit
 * compares what it has with what the app was last told, so a message with no room now goes later, as its newest value. */
#include <string.h>
#include "link.h"
#include "west.h"

#define CC_VOLUME 7
#define CC_PAGES 20                      /* 20..31: pages 1 to 3, fader by fader */
#define CC_VOICE_ON 80                   /* 80..83 */
#define CC_WAVE 85
#define CC_CHORD 86
#define CC_PATCH 87
#define CC_ROOT 89                       /* its MIDI note */
#define CC_OWN 102                       /* 102..117: voice 1's LEVEL, RATIO, OCTAVE, PAN, voice 2's ... */
#define CC_ALL_OFF 123
#define FINE 32                          /* a CC's low seven bits: its number and this */
#define LEAN_CH 14                       /* leans' channel (15 to a musician): the same CCs, 64 the middle */
#define METER_CH 15                      /* the meters' channel (16 to a musician): nothing else is on it */
#define PER_RUN 8                        /* messages a turn, at most */
#define APP_MS 4000u
#define METER_MS 50u

enum { S_PATCH, S_WAVE, S_CHORD, S_ROOT, S_VOLUME, S_ON, S_SET = S_ON + WEST_NV };
_Static_assert(S_SET + W_NSET <= LINK_NSTATE, "LINK_NSTATE");
_Static_assert(W_VOICE == 12 && W_NSET == 28, "the CC numbers follow west.h's settings");
#define NS (S_SET + W_NSET)

static const struct link_io *io;
static uint32_t unit, heard, metered;
static int16_t told[NS];                 /* what the app has; -1: nothing */
static bool have_app, just_heard, answer;
static uint8_t sx[8];                    /* a SysEx coming in */
static int sx_n;                         /* -1: not in one, or too long to be ours */
static uint8_t meter[6];
static uint8_t coarse[12];               /* pages 1 to 3's leans: their high halves */

static int cc_of(int s)
{
    static const uint8_t ONE[S_ON] = {CC_PATCH, CC_WAVE, CC_CHORD, CC_ROOT, CC_VOLUME};
    if (s < S_ON)
        return ONE[s];
    if (s < S_SET)
        return CC_VOICE_ON + s - S_ON;
    s -= S_SET;
    return s < W_VOICE ? CC_PAGES + s : CC_OWN + s - W_VOICE;
}

static int seven(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 127 : (int)(x * 127.0f + 0.5f); }

static int value_of(int s)
{
    switch (s) {
    case S_PATCH: return west_patch_now();
    case S_WAVE: return west_wave_now();
    case S_CHORD: return west_chord_now();
    case S_ROOT: return west_root_now();
    case S_VOLUME: return (io->volume(-1) * 127 + 10) / 20;
    default: break;
    }
    return s < S_SET ? (west_voice_on(s - S_ON) ? 127 : 0) : seven(west_get(s - S_SET));
}

static bool say(int ch, int cc, int val)
{
    uint8_t p[4] = {0x0B, (uint8_t)(0xB0 | ch), (uint8_t)cc, (uint8_t)val};
    return io->send(p);
}

void link_resend(void) { memset(told, 0xFF, sizeof told); }

void link_init(const struct link_io *i, uint32_t u)
{
    io = i;
    unit = u;
    sx_n = -1;
    have_app = just_heard = answer = false;
    memset(meter, 0xFF, sizeof meter);
    memset(coarse, 64, sizeof coarse);
    link_resend();
}

static void control(int cc, int val)
{
    int s, k;
    for (s = 0; s < NS && cc_of(s) != cc; s++)
        ;
    if (cc == CC_ALL_OFF) {
        for (k = 0; k < WEST_NV; k++)
            if (west_voice_on(k))
                west_track(k);
        return;
    }
    if (s == NS)
        return;
    if (s == S_PATCH) {
        if (val < WEST_NPATCH) {
            west_patch(val);
            io->moved(-1);
        }
    } else if (s == S_WAVE) {
        west_wave(val);                  /* (out of range: not taken) */
    } else if (s == S_CHORD) {
        west_chord(val);
    } else if (s == S_ROOT) {
        west_root(val - west_root_now());
    } else if (s == S_VOLUME) {
        (void)io->volume((val * 20 + 63) / 127);
    } else if (s < S_SET) {
        if ((val >= 64) != (west_voice_on(s - S_ON) != 0))
            west_track(s - S_ON);
    } else {
        west_set(s - S_SET, (float)val * (1.0f / 127.0f));
        io->moved(s - S_SET);
    }
    /* the app knows what it sent; if it was not taken as sent, the next turn tells it what is */
    told[s] = (int16_t)val;
}

static void upright(void)
{
    int s;
    memset(coarse, 64, sizeof coarse);
    for (s = 0; s < W_NSET; s++)
        west_lean(s, 0.0f);
}

/* a push on a setting, from where its fader has it. In two halves for pages 1 to 3 (16384 steps): the high one alone
 * takes the low as 0, as MIDI has it */
static void lean(int cc, int val)
{
    int s = cc - CC_PAGES, fine = s - FINE;
    if (cc >= CC_OWN && cc < CC_OWN + 4 * WEST_NV)
        west_lean(W_VOICE + cc - CC_OWN, (float)(val - 64) * (1.0f / 64.0f));
    else if (s >= 0 && s < W_VOICE)
        coarse[s] = (uint8_t)val, west_lean(s, (float)(val - 64) * (1.0f / 64.0f));
    else if (fine >= 0 && fine < W_VOICE)
        west_lean(fine, (float)(coarse[fine] * 128 + val - 8192) * (1.0f / 8192.0f));
    else if (cc == CC_ALL_OFF)
        upright();
}

static void sysex(uint8_t b)
{
    if (b == 0xF0u)
        sx_n = 0;
    if (sx_n < 0)
        return;
    if (sx_n == (int)sizeof sx) {
        sx_n = -1;
        return;
    }
    sx[sx_n++] = b;
    if (b != 0xF7u)
        return;
    if (sx_n == 5 && sx[1] == 0x7Du && sx[2] == 0x51u) {
        if (sx[3] == 0x01u) {            /* HELLO: who are you, and everything you have */
            answer = just_heard = true;
            upright();
            link_resend();
        } else if (sx[3] == 0x03u) {     /* HERE: still here */
            just_heard = true;
        }
    }
    sx_n = -1;
}

void link_packet(const uint8_t p[4])
{
    int i, n = 0;
    switch (p[0] & 0x0Fu) {
    case 0x0B:
        if ((p[1] & 0xF0u) != 0xB0u || (p[1] & 0x0Fu) == METER_CH || p[2] > 127u || p[3] > 127u)
            return;
        if ((p[1] & 0x0Fu) == LEAN_CH)
            lean(p[2], p[3]);
        else
            control(p[2], p[3]);
        return;
    case 0x04: case 0x07: n = 3; break;
    case 0x05: n = p[1] == 0xF7u ? 1 : 0; break;
    case 0x06: n = 2; break;
    default: return;
    }
    for (i = 1; i <= n; i++)
        sysex(p[i]);
}

bool link_app(uint32_t now) { return have_app && now - heard < APP_MS; }

/* I AM: F0 7D 51 02, the link's version, the unit's number in five sevens (the top first), F7 */
static bool i_am(void)
{
    static int at;                       /* (resumed where there was no more room) */
    uint8_t m[12] = {0xF0, 0x7D, 0x51, 0x02, LINK_VERSION, (uint8_t)(unit >> 28), (uint8_t)((unit >> 21) & 127u),
                     (uint8_t)((unit >> 14) & 127u), (uint8_t)((unit >> 7) & 127u), (uint8_t)(unit & 127u), 0xF7, 0};
    for (; at < 11; at += 3) {
        int left = 11 - at;
        uint8_t p[4] = {(uint8_t)(left > 3 ? 0x04 : 0x04 + left), m[at], left > 1 ? m[at + 1] : 0, left > 2 ? m[at + 2] : 0};
        if (!io->send(p))
            return false;
    }
    at = 0;
    return true;
}

void link_run(uint32_t now)
{
    int s, n = 0;
    if (just_heard) {
        just_heard = false;
        have_app = true;
        heard = now;
    }
    if (have_app && now - heard >= APP_MS) {   /* gone: what it was leaning on stands up again */
        have_app = false;
        upright();
    }
    if (answer) {
        if (!i_am())
            return;
        answer = false;
    }
    for (s = 0; s < NS && n < PER_RUN; s++) {
        int v = value_of(s);
        if (v == told[s])
            continue;
        if (!say(0, cc_of(s), v))
            return;
        told[s] = (int16_t)v;
        n++;
    }
    /* the meters, 20 a second, to an app only: how open each gate is, the output's peak, the pings */
    if (link_app(now) && now - metered >= METER_MS) {
        metered = now;
        for (s = 0; s < 6; s++) {
            int v = seven(s < 4 ? west_voice_level(s) : s == 4 ? west_peak() : west_ping_level());
            if (v != meter[s] && say(METER_CH, CC_PAGES + s, v))
                meter[s] = (uint8_t)v;
        }
    }
}
