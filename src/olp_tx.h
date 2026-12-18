/* OLP1 from the timer's side (../../PROTOCOL.md): what the phone would send, and the goggles' answers.
 * Pure C, host-testable (test/test_host.c checks it against the mod's own parser).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef OLP_TX_H
#define OLP_TX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OLPT_PORT 47810
#define OLPT_MAX 512             /* a datagram, at most */
#define OLPT_MAX_LAPS 30         /* the result's lap list: the last 30 */

typedef enum {
    OLPT_IDLE, OLPT_PLACING, OLPT_READY, OLPT_COUNTDOWN, OLPT_ARMED, OLPT_RACING, OLPT_PAUSED, OLPT_RESULT
} olpt_phase;

/* One `OLP1 state`. Keys at their default are left out; has_* flags say whether a signed key is sent at all
 * (the goggles read a present gap_ms / pb_delta_ms as "there is something to compare"). */
typedef struct {
    uint32_t sid, seq;
    olpt_phase phase;
    int countdown, laps, target;
    int32_t lap_ms, last_ms, best_ms;
    int has_delta;
    int32_t delta_ms;
    int has_gap;
    int32_t gap_ms;
    int32_t holeshot_ms;
    int newbest, land;
    int series_n;
    int32_t series_last_ms, series_best_ms;
    char pack[16];
    /* result only */
    const int32_t *lap_times;    /* oldest first */
    int n_laps;
    int goal_n, new_pb, has_pb_delta;
    int32_t pb_delta_ms;
} olpt_state;

const char *olpt_phase_name(olpt_phase p);

/* Each returns the length written (< cap), or -1 if it does not fit. */
int olpt_hello(char *out, size_t cap, const char *version);
int olpt_bye(char *out, size_t cap);
/* The lap list is cut from its oldest end until the datagram fits in min(cap, OLPT_MAX). */
int olpt_state_format(char *out, size_t cap, const olpt_state *s);
/* anchor: top_left … bottom_right; size: standard or compact; show: comma list of last, delta, pack, land. */
int olpt_look_format(char *out, size_t cap, uint32_t ver, const char *anchor, const char *size, const char *show,
                     int opacity);

typedef enum { OLPT_RX_NONE, OLPT_RX_HERE, OLPT_RX_ACK } olpt_rx_kind;

typedef struct {
    char mod[16], version[16];
    int proto;
    uint32_t seq, look;          /* ack */
    int shown;                   /* ack: 1 while the card's pane is on screen */
} olpt_reply;

olpt_rx_kind olpt_parse_reply(const char *buf, size_t len, olpt_reply *r);

#ifdef __cplusplus
}
#endif

#endif
