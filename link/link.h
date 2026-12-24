/* SPDX-License-Identifier: MIT */
/* The link: a Quartet unit and an app (on a TrimUI Brick, a computer), over the unit's own USB MIDI port. What it says is
 * in docs/link.md. No platform here: the firmware and the host tests both drive it, from one thread. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define LINK_VERSION 1
#define LINK_NSTATE 38                   /* the numbers a unit keeps in step with the app */

/* what the platform gives */
struct link_io {
    bool (*send)(const uint8_t pkt[4]);  /* a USB MIDI packet to the host; false: no room, or no host: try later */
    int (*volume)(int set);              /* the output volume in steps, 0..20; set >= 0 sets it; what it is now */
    void (*moved)(int setting);          /* the app moved a fader's setting (west.h's number): it needs pick-up; -1: a
                                          * patch did, on pages 1 and 2 and every voice */
};

void link_init(const struct link_io *io, uint32_t unit);
void link_packet(const uint8_t pkt[4]);  /* a USB MIDI packet from the host */
void link_resend(void);                  /* packets were lost, or a host is new: say everything again */
void link_run(uint32_t now_ms);          /* each turn of the main loop: what changed, and the meters */
bool link_app(uint32_t now_ms);          /* an app has been heard from in the last seconds */
