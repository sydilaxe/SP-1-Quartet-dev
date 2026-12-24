/* SPDX-License-Identifier: MIT */
/* Sounds kept in the SP-1: four slots, through power off. Each has two flash pages and is written to the one its newest
 * isn't in, so a save cut short leaves the one before. No platform here: the flash comes as three functions. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KEEP_SLOTS 4
#define KEEP_PAGE 4096u
#define KEEP_SIZE (2u * KEEP_SLOTS * KEEP_PAGE)
#define KEEP_MAX 256u                    /* the longest sound */

struct keep_flash {
    bool (*read)(uint32_t at, void *to, size_t n);           /* at: from the store's start */
    bool (*write)(uint32_t at, const void *from, size_t n);  /* n a multiple of 4 */
    bool (*erase)(uint32_t at);                              /* one page */
};
void keep_init(const struct keep_flash *f);
unsigned keep_mask(void);                /* a bit a slot that has something */
size_t keep_load(int slot, uint8_t *to); /* its length, 0: nothing (to: KEEP_MAX) */
bool keep_save(int slot, const uint8_t *from, size_t n);
bool keep_forget(int slot);
