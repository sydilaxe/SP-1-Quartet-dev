/* SPDX-License-Identifier: MIT */
/* The kept sounds, on a flash that behaves like one: erased to ones, written only downwards, and cut off anywhere. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keep.h"
#include "west.h"
static uint8_t mem[KEEP_SIZE];
static long left = 1L << 40;             /* bytes written or erased before the power goes */
static int bad, fails;
static void check(int ok, const char *w) { printf("%s %s\n", w, ok ? "ok" : "FAIL"); fails += !ok; }
static bool rd(uint32_t at, void *to, size_t n) { bad |= at + n > KEEP_SIZE; memcpy(to, mem + at, n); return true; }
static bool wr(uint32_t at, const void *from, size_t n)
{
    bad |= at % 4 || n % 4 || at + n > KEEP_SIZE;
    for (size_t i = 0; i < n; i++) {
        if (left-- <= 0) return false;
        bad |= mem[at + i] != 0xFF;      /* (each word once an erase) */
        mem[at + i] &= ((const uint8_t *)from)[i];
    }
    return true;
}
static bool er(uint32_t at)
{
    bad |= at % KEEP_PAGE || at >= KEEP_SIZE;
    for (size_t i = 0; i < KEEP_PAGE; i += 16) {
        if (left <= 0) return false;
        left -= 16;
        memset(mem + at + i, 0xFF, 16);
    }
    return true;
}
static const struct keep_flash F = {rd, wr, er};
int main(void)
{
    static uint8_t a[KEEP_MAX], b[KEEP_MAX], got[KEEP_MAX], was[KEEP_SIZE];
    float set[W_NSET];
    size_t n;
    int i, ok;
    memset(mem, 0x5A, sizeof mem);       /* (whatever was there) */
    keep_init(&F);
    check(keep_mask() == 0 && keep_load(0, got) == 0, "a strange flash: nothing kept");
    west_unit(1); west_init();
    west_patch(5); west_set(W_CUTOFF, 0.371f); west_set(W_OWN + 7, 0.8f); west_chord(2); west_root(3); west_wave(1);
    west_voice_wave(2, 3); west_note(1, 60); west_track(0); west_track(2);
    for (i = 0; i < W_NSET; i++) set[i] = west_get(i);
    n = west_keep(a);
    check(n == WEST_SOUND && n <= KEEP_MAX && keep_save(2, a, n) && keep_mask() == 4, "a sound kept");
    keep_init(&F);
    west_init(); west_patch(0);
    check(keep_mask() == 4 && keep_load(2, got) == n && west_bring(got, n), "there after power off");
    for (ok = 1, i = 0; i < W_NSET; i++) ok &= west_get(i) - set[i] < 2e-5f && set[i] - west_get(i) < 2e-5f;
    check(ok && west_chord_now() == 2 && west_root_now() == 41 && west_wave_now() == 1 && west_voice_wave_now(2) == 3 && west_note_now(1) == 60, "the same sound");
    west_keep(b); b[0] ^= 1; check(!west_bring(b, n), "not one of ours: refused");
    west_filter(5); west_voice_filter(1, 6); west_keep(b); west_filter(0); west_voice_filter(1, -1);
    check(west_bring(b, n) && west_filter_now() == 5 && west_voice_filter_now(1) == 6, "the filters' kinds with it");
    b[n - 5] = 9; check(!west_bring(b, n), "a kind there isn't: refused");
    west_keep(b); west_set(W_ATTACK, 0.1f); west_set(W_KEYS, 1); west_keep(b); west_plain(); check(west_bring(b, n) && west_get(W_KEYS) == 1 && west_get(W_ATTACK) < 0.11f, "the envelope with it");
    { int k; for (k = 0; k < 17; k++) b[2 + 2 * 89 + k] = b[2 + 2 * W_NSET + k];
      west_set(W_SELF, 0.5f);
      b[1] = 89; b[0] = 3; west_set(W_VOICES, 1); west_set(W_GLIDE, 1);
      check(west_bring(b, 197) && west_get(W_KEYS) == 1 && west_voices_now() == VOICES_POLY && west_get(W_GLIDE) == 0 && !west_going(), "one kept before MONO and GLIDE: neither");
      for (k = 0; k < 17; k++) b[2 + 2 * 83 + k] = b[2 + 2 * 89 + k];
      b[1] = 83; }
    b[0] = 2; b[2 + 2 * 83 + 12] = 3; check(west_bring(b, 185) && west_filter_now() == 3 && west_get(W_KEYS) == 0 && west_get(W_ATTACK) > 0.75f && west_get(W_ATTACK) < 0.76f, "one kept before the envelopes: a drone's swell");
    b[0] = 1; check(!west_bring(b, 185) && west_bring(b, 180) && west_filter_now() == 0 && west_voice_filter_now(1) == -1 && west_wave_now() == 1, "one kept before there were kinds: LOW");
    /* the power going at every point of a save: the old sound or the new one, never neither */
    memcpy(b, a, n); b[2] ^= 0x55; memcpy(was, mem, sizeof mem);
    for (ok = 1, i = 0; i < 4400; i += 1) {
        memcpy(mem, was, sizeof mem); left = 1L << 40; keep_init(&F);
        left = i; (void)keep_save(2, b, n); left = 1L << 40;
        keep_init(&F);
        ok &= keep_load(2, got) == n && (!memcmp(got, a, n) || !memcmp(got, b, n));
    }
    check(ok && !memcmp(got, b, n), "power lost anywhere in a save: the old or the new");
    for (ok = 1, i = 0; i < 50; i++) { b[3] = (uint8_t)i; ok &= keep_save(i & 3, b, n); }
    keep_init(&F);
    check(ok && keep_mask() == 15 && keep_load(1, got) == n && got[3] == 49, "saved again and again: the newest");
    memcpy(was, mem, sizeof mem);
    for (ok = 1, i = 0; i < 8300; i += 16) {
        memcpy(mem, was, sizeof mem); keep_init(&F); left = i; (void)keep_forget(1); left = 1L << 40; keep_init(&F);
        ok &= keep_load(1, got) == 0 || got[3] == 49;
    }
    check(ok && !(keep_mask() & 2), "forgotten; cut short, never an older one back");
    check(!keep_save(4, a, n) && !keep_save(-1, a, n) && !keep_save(0, a, KEEP_MAX + 1), "only its own slots");
    check(!bad, "flash used as flash allows, and nowhere else");
    printf("PASS: %d failed\n", fails);
    return fails != 0;
}
