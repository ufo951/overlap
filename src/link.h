/* The UDP link to the goggles: discovery (hello → here), sending, and the goggles' acks.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LINK_H
#define LINK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int found;                   /* a goggle answered (here or ack) */
    int up;                      /* acks are coming back */
    int shown;                   /* the last ack: the card's pane is on screen */
    uint32_t look;               /* the last ack: the layout version in use */
    char addr[16];               /* the goggles, dotted quad */
} link_status;

/* fixed_ip: the goggles' address, or "" to discover them (gateway, 192.168.4.1, broadcast). */
int link_init(const char *fixed_ip);
/* After every new IP: the network's gateway and broadcast address, host order (0 if none). */
void link_set_net(uint32_t gateway, uint32_t broadcast);
void link_forget(void);
/* Reads the goggles' answers and sends hellos while nobody answers. Call often. */
void link_poll(int64_t now_ms);
/* To the goggles (or, before discovery, to every candidate). */
void link_send(const char *buf, size_t len, int64_t now_ms);
link_status link_get(void);

#ifdef __cplusplus
}
#endif

#endif
