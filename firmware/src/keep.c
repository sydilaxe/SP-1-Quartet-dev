/* SPDX-License-Identifier: MIT */
/* See keep.h. */
#include <string.h>
#include "keep.h"

#define MAGIC 0x54525151u                /* "QQRT" */
struct head { uint32_t magic, turn, len, sum; };

static const struct keep_flash *fl;
static struct { int8_t page; uint32_t turn; } at[KEEP_SLOTS];   /* page -1: nothing */

static uint32_t sum(uint32_t turn, const uint8_t *b, size_t n)
{
    uint32_t c = ~(turn * 2654435761u);
    while (n--) {
        c ^= *b++;
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
static uint32_t where(int slot, int page) { return (uint32_t)(2 * slot + page) * KEEP_PAGE; }

static size_t look(int slot, int page, uint8_t *to, uint32_t *turn)
{
    struct head h;
    if (!fl->read(where(slot, page), &h, sizeof h) || h.magic != MAGIC || h.len == 0 || h.len > KEEP_MAX)
        return 0;
    if (!fl->read(where(slot, page) + sizeof h, to, h.len) || sum(h.turn, to, h.len) != h.sum)
        return 0;
    *turn = h.turn;
    return h.len;
}

void keep_init(const struct keep_flash *f)
{
    static uint8_t b[KEEP_MAX];
    fl = f;
    for (int s = 0; s < KEEP_SLOTS; s++) {
        at[s].page = -1;
        at[s].turn = 0;
        for (int p = 0; p < 2; p++) {
            uint32_t t;
            if (look(s, p, b, &t) && (at[s].page < 0 || (int32_t)(t - at[s].turn) > 0)) {
                at[s].page = (int8_t)p;
                at[s].turn = t;
            }
        }
    }
}

unsigned keep_mask(void)
{
    unsigned m = 0;
    for (int s = 0; s < KEEP_SLOTS; s++)
        m |= at[s].page >= 0 ? 1u << s : 0u;
    return m;
}

size_t keep_load(int slot, uint8_t *to)
{
    uint32_t t;
    return slot < 0 || slot >= KEEP_SLOTS || at[slot].page < 0 ? 0 : look(slot, at[slot].page, to, &t);
}

bool keep_save(int slot, const uint8_t *from, size_t n)
{
    static uint8_t b[(KEEP_MAX + 3u) & ~3u];
    struct head h;
    uint32_t t;
    int p;
    if (slot < 0 || slot >= KEEP_SLOTS || n == 0 || n > KEEP_MAX)
        return false;
    p = at[slot].page == 0;              /* (the other one) */
    h.magic = MAGIC;
    h.turn = at[slot].turn + 1u;
    h.len = (uint32_t)n;
    h.sum = sum(h.turn, from, n);
    memset(b, 0xFF, sizeof b);
    memcpy(b, from, n);
    /* the sound first, its head last: a page is ours only once it is whole */
    if (!fl->erase(where(slot, p)) || !fl->write(where(slot, p) + sizeof h, b, (n + 3u) & ~(size_t)3u) ||
        !fl->write(where(slot, p), &h, sizeof h) || look(slot, p, b, &t) != n)
        return false;
    at[slot].page = (int8_t)p;
    at[slot].turn = h.turn;
    return true;
}

bool keep_forget(int slot)
{
    bool ok = true;
    if (slot < 0 || slot >= KEEP_SLOTS)
        return false;
    /* the older one first: cut short, the slot still has its newest */
    for (int k = 0; k < 2; k++) {
        int p = at[slot].page == 0 ? 1 - k : k;
        ok &= fl->erase(where(slot, p));
    }
    at[slot].page = -1;
    return ok;
}
