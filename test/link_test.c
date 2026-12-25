/* SPDX-License-Identifier: MIT */
/* The link on the host: a unit and a stand-in for the app. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "link.h"
#include "west.h"
static int fails, room = 1 << 30, vol = 18, moved = -2, npkt, meters;
static int cc[128], vcc[4][128];
static uint8_t sx[32];
static int sxn;
static void check(int ok, const char *w) { printf("%s %s\n", w, ok ? "ok" : "FAIL"); fails += !ok; }
static bool sendp(const uint8_t p[4])
{
    if (room <= 0) return false;
    room--; npkt++;
    if (p[0] == 0x0B) { if ((p[1] & 15) == 15) meters++; else if ((p[1] & 15) >= 10) vcc[(p[1] & 15) - 10][p[2]] = p[3]; else cc[p[2]] = p[3]; }
    else { int n = p[0] == 5 ? 1 : p[0] == 6 ? 2 : 3; memcpy(sx + sxn, p + 1, n); sxn += n; }
    return true;
}
static int volume(int s) { if (s >= 0) vol = s; return vol; }
static void mv(int s) { moved = s; }
static int shown;
static void show(void) { shown++; }
static uint8_t slot[4][WEST_SOUND];
static int kept, now_p;
static int keep(int s, int w)
{
    if (w == LINK_KEEP) { west_keep(slot[s]); kept |= 1 << s; now_p = 8 + s; }
    if (w == LINK_FORGET) kept &= ~(1 << s);
    if (w == LINK_RESET) kept = 0;
    return kept;
}
static int patch(int p)
{
    if (p >= 0 && p < 8) { west_patch(p); now_p = p; moved = -1; }
    if (p >= 8 && p < 12 && (kept >> (p - 8) & 1) && west_bring(slot[p - 8], WEST_SOUND)) { now_p = p; moved = -1; }
    return now_p;
}
static const struct link_io IO = {sendp, volume, mv, patch, keep, show};
static void slot_msg(int what, int s) { uint8_t a[4] = {4, 0xF0, 0x7D, 0x51}, b[4] = {7, what, s, 0xF7}; link_packet(a); link_packet(b); }
static void c(int n, int v) { uint8_t p[4] = {0x0B, 0xB0, n, v}; link_packet(p); }
static void ln(int n, int v) { uint8_t p[4] = {0x0B, 0xBE, n, v}; link_packet(p); }
static void ch(int h, int n, int v) { uint8_t p[4] = {0x0B, 0xB0 | (h - 1), n, v}; link_packet(p); }
static void hello(int k) { uint8_t a[4] = {4, 0xF0, 0x7D, 0x51}, b[4] = {6, k, 0xF7, 0}; link_packet(a); link_packet(b); }
static void clear(void) { memset(cc, 0xFF, sizeof cc); memset(vcc, 0xFF, sizeof vcc); npkt = meters = sxn = 0; moved = -2; }
static void turns(int n, uint32_t *t) { static float l[256], r[256]; while (n--) { west_render(l, r, 256); link_run(*t += 10); } }
int main(void)
{
    uint32_t t = 1000, id;
    int i, n;
    west_unit(0xDEADBEEFu); west_init(); link_init(&IO, 0xDEADBEEFu);
    clear(); hello(1); turns(1, &t);
    id = (uint32_t)sx[5] << 28 | sx[6] << 21 | sx[7] << 14 | sx[8] << 7 | sx[9];
    check(sxn == 11 && sx[0] == 0xF0 && sx[3] == 2 && sx[10] == 0xF7 && id == 0xDEADBEEFu, "hello: the unit says which it is");
    turns(14, &t);
    for (n = i = 0; i < 128; i++) n += cc[i] >= 0;
    for (i = 0; i < 4; i++) n += vcc[i][20] == 64 && vcc[i][23] == 64 && vcc[i][27] == 64 && vcc[i][18] == 64 && vcc[i][85] == 0 && vcc[i][90] == 0;
    check(n == 64 && cc[79] == 0 && cc[3] == 0 && cc[119] == 0 && cc[118] == 89 && cc[5] == 0 && cc[78] == 0 && cc[94] == 44 && cc[73] == 96 && cc[70] == 127 && cc[77] == 0 && cc[84] == 0 && cc[88] == 0 && cc[18] == 64 && cc[12] == 0 && cc[89] == 38 && cc[7] == 114 && cc[80] == 0, "hello: then everything it has");
    clear(); turns(20, &t);
    check(npkt == meters, "nothing changes: nothing said");
    clear(); c(22, 40); c(80, 127); c(87, 9); c(89, 50); c(7, 64); turns(2, &t);
    check(moved == W_CUTOFF && west_voice_on(0) && west_root_now() == 50 && vol == 10, "the app's changes are made");
    check(cc[22] < 0 && cc[80] < 0 && cc[89] < 0 && cc[87] == 0, "no echo, but what wasn't taken is put right");
    clear(); c(87, 4); turns(6, &t);
    check(west_patch_now() == 4 && moved == -1 && cc[21] == 60 * 127 / 100 && cc[87] < 0, "a patch: the app hears its settings");
    clear(); west_set(W_FOLD, 0.5f); west_track(2); turns(2, &t);
    check(cc[20] == 64 && cc[82] == 127, "the unit's own controls reach the app");
    clear(); room = 0; for (i = 0; i <= 100; i++) { west_set(W_FM, i / 100.0f); link_run(t += 10); }
    room = 1 << 30; turns(2, &t);
    check(cc[21] == 127, "a host not reading: the newest value once it does");
    clear(); room = 2; hello(1); link_run(t += 10); room = 1 << 30; turns(10, &t);
    check(sxn == 11 && sx[10] == 0xF7, "a hello cut short is finished");
    c(123, 0);
    check(!west_voice_on(0) && !west_voice_on(2), "all off");
    west_play(); hello(3); clear(); turns(100, &t); n = meters; turns(400, &t); clear(); turns(100, &t);
    check(n > 0 && meters == 0 && !link_app(t), "the meters: only while an app is there");
    for (i = 0; i < 200000; i++) { static uint32_t x = 1; uint8_t p[4]; x ^= x << 13; x ^= x >> 17; x ^= x << 5; memcpy(p, &x, 4); link_packet(p); if (i % 50 == 0) link_run(t += 10); }
    for (n = 1, i = 0; i < W_NSET; i++) n &= west_get(i) >= 0 && west_get(i) <= 1;
    check(n && west_root_now() >= WEST_ROOT_LO && west_root_now() <= WEST_ROOT_HI && vol <= 20, "noise: nothing out of range");
    hello(1); west_set(W_FOLD, 0.5f); turns(10, &t); clear();
    ln(20, 66); ln(52, 32); turns(2, &t);
    check(fabsf(west_leaning(W_FOLD) - 288.0f / 8192) < 1e-6f && west_get(W_FOLD) == 0.5f && moved == -2 && cc[20] < 0,
          "a lean: fine steps, the fader's setting left alone");
    west_set(W_FOLD, 0.3f);
    check(west_leaning(W_FOLD) > 0.03f && west_get(W_FOLD) == 0.3f, "the fader moves under it");
    ln(102, 0); ln(20, 64); check(west_leaning(W_FOLD) == 0 && west_leaning(W_VOICE) == -1, "the middle is no lean; a voice's level");
    ln(22, 127); turns(300, &t); check(west_leaning(W_CUTOFF) > 0.9f, "it stays while the app does");
    turns(200, &t); check(west_leaning(W_CUTOFF) == 0 && west_leaning(W_VOICE) == 0, "the app gone: no leans");
    west_patch(0); turns(20, &t); clear();
    ch(12, 20, 100); ch(12, 85, 4); ch(12, 21, 64); turns(4, &t);
    check(west_get(W_OWN + WEST_NOWN + T_FOLD) == 100 / 128.0f && west_get(W_OWN + WEST_NOWN + T_FM) == 0.5f &&
          west_get(W_OWN + T_FOLD) == 0.5f && west_get(W_FOLD) == 0 && west_voice_wave_now(1) == WAVE_SAW &&
          west_voice_wave_now(0) == -1 && npkt == meters, "a voice's own timbre: that voice only, no echo");
    hello(3); ch(8, 22, 96); ch(8, 54, 0); turns(2, &t);
    check(west_leaning(W_OWN + WEST_NOWN + T_CUTOFF) == 0.25f && west_leaning(W_CUTOFF) == 0, "a lean on a voice: half, as its setting counts double");
    turns(500, &t); check(west_leaning(W_OWN + WEST_NOWN + T_CUTOFF) == 0 && west_voice_wave_now(1) == WAVE_SAW, "the app gone: its leans too; its settings stay");
    west_patch(1); turns(20, &t);
    check(west_voice_wave_now(1) == -1 && vcc[1][20] == 64 && vcc[1][85] == 0, "a patch: every voice the unit's again, and the app told");
    west_chord(0); c(123, 0); turns(20, &t); clear();
    c(14, 90); ln(14, 80); ln(46, 0); ch(13, 14, 70); turns(3, &t);
    check(fabsf(west_get(W_CROSS) - 90 / 127.0f) < 1e-6f && west_leaning(W_CROSS) == 0.25f && west_get(W_OWN + 2 * WEST_NOWN + T_CROSS) == 70 / 128.0f, "the deep timbres: a unit's, a voice's, a lean");
    { uint8_t on1[4] = {9, 0x90, 60, 100}, on2[4] = {9, 0x9C, 64, 90}, off2[4] = {8, 0x8C, 64, 0}; int a, b, k;
      clear(); c(77, 0); c(70, 127); link_packet(on1); for (k = 0; k < 3 && west_note_now(k) != 60; k++); a = west_note_now(k) == 60 && west_voice_on(k); link_packet(on1); a &= !west_voice_on(k);
      link_packet(on2); b = west_note_now(2) == 64 && west_voice_on(2); turns(3, &t); b &= vcc[2][90] == 64 && cc[82] == 127 && (k == 2 || vcc[k][90] == 60); link_packet(off2); b &= !west_voice_on(2);
      check(a, "a key: a voice swells in, again lets it go"); check(b, "a key on a voice's channel: held, and the app told"); }
    { uint8_t on[4] = {9, 0x90, 67, 100}, off[4] = {8, 0x80, 67, 64}, soft[4] = {9, 0x90, 67, 0}; int k, a, b, e;
      c(77, 127); link_packet(on); for (k = 0; k < 3 && west_note_now(k) != 67; k++); a = west_voice_on(k); link_packet(on); a &= west_voice_on(k); link_packet(off); a &= !west_voice_on(k);
#define SOUNDS(n) ({ int q, y = 0; for (q = 0; q < 4; q++) y += west_note_now(q) == (n) && west_voice_on(q); y; })
      link_packet(on); c(64, 127); link_packet(soft); b = SOUNDS(67); c(64, 0); b &= !SOUNDS(67);
      link_packet(on); c(64, 127); link_packet(off); link_packet(on); c(64, 0); e = SOUNDS(67); link_packet(off); e &= !SOUNDS(67);
      check(a, "KEYS up: a key sounds while held"); check(b, "the pedal holds it"); check(e, "played again under the pedal: held by the key"); c(77, 0); }
    { uint8_t a[4] = {9, 0x90, 60, 100}, b[4] = {9, 0x90, 64, 100}, au[4] = {8, 0x80, 60, 0}, bu[4] = {8, 0x80, 64, 0}, up[4] = {14, 0xE0, 127, 127}; int k; c(123, 0); c(77, 127); c(78, 127);
      link_packet(a); link_packet(b); k = SOUNDS(64) == 4; turns(9, &t); k &= cc[83] == 127 && vcc[3][90] == 64; link_packet(bu); k &= SOUNDS(60) == 4; link_packet(au); k &= !SOUNDS(60); check(k, "UNISON over the link: four on a note, and back to the one still held");
      link_packet(up); c(78, 0); c(77, 0); hello(1); turns(20, &t); check(cc[78] == 0 && cc[77] == 0, "the wheel; POLY again"); }
    ch(12, 90, 52); ch(12, 90, 0); check(west_note_now(1) == -1, "a voice's note, and back to the chord");
    c(84, 5); ch(13, 84, 7); clear(); turns(20, &t); check(west_filter_now() == 5 && west_voice_filter_now(2) == 6 && west_voice_filter_now(0) == -1 && cc[84] == -1, "the filter's kind: a unit's, a voice's");
    c(84, 8); turns(20, &t); check(west_filter_now() == 5 && cc[84] == 5, "no such kind: put right"); c(84, 0); ch(13, 84, 0); check(west_voice_filter_now(2) == -1, "a voice back on the unit's");
    hello(4); check(shown == 1, "which one is this: the lights");
    c(22, 33); ch(12, 13, 99); ch(12, 90, 55); slot_msg(5, 2); clear(); turns(20, &t);
    check(kept == 4 && cc[88] == 4 && cc[87] == 10, "a sound kept in slot 3, and the app told");
    c(87, 1); turns(20, &t); check(now_p == 1 && cc[22] != 33 && vcc[1][13] == 64, "another patch over it");
    c(87, 10); turns(20, &t); check(now_p == 10 && cc[22] == 33 && vcc[1][13] == 99 && west_note_now(1) == 55, "and it is back, voices and notes too");
    c(87, 9); turns(20, &t); check(cc[87] == 10 && cc[22] == 33, "an empty slot: nothing");
    slot_msg(6, 2); turns(20, &t); check(cc[88] == 0, "forgotten"); slot_msg(5, 9); check(kept == 0, "no such slot");
    kept = 15; slot_msg(6, 0x7F); turns(9, &t); check(cc[88] == 0, "the reset");
    printf("PASS: %d failed\n", fails);
    return fails != 0;
}
