/* The race, as the OverLap app's race screen keeps it: countdown, holeshot, laps, best, delta, gap, N in a row, PB.
 * Pure C, time passed in (ms on any monotonic clock), host-testable.
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef RACE_H
#define RACE_H

#include <stdint.h>

#include "olp_tx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RACE_MAX_LAPS 200        /* kept for the series and the result; older laps roll off */
#define RACE_MAX_SERIES 10

typedef enum { RACE_CMP_PREV, RACE_CMP_BEST, RACE_CMP_PB } race_cmp;

typedef struct {
    int countdown_s;             /* 0: no countdown, `armed` until the first crossing starts the clock */
    int target;                  /* laps of a lap-count race, 0 for a free race (ended with race_stop) */
    int series_n;                /* the "N laps in a row" goal, 0 or 1 for the best lap */
    int min_lap_ms;              /* crossings sooner than this after the last one are ignored */
    race_cmp cmp;                /* what gap_ms compares the last lap (or the last N) with */
} race_cfg;

typedef struct {
    race_cfg cfg;
    uint32_t sid;
    olpt_phase phase;
    int64_t phase_at, go_at, lap_at;
    int countdown, crossed;
    int laps, n;                 /* laps counted; laps kept in lap[] (the last RACE_MAX_LAPS) */
    int32_t lap[RACE_MAX_LAPS];
    int32_t last, best, delta, gap, holeshot, series_last, series_best;
    int has_delta, has_gap, newbest;
    int32_t pb_lap, pb_series;   /* the pilot's PBs: best lap, best series_n in a row (0 = none) */
    int new_pb, has_pb_delta, pb_changed;
    int32_t pb_delta;
    char pack[16];
    int dirty;                   /* something the goggles should hear now, not at the next heartbeat */
} race_t;

void race_init(race_t *r, const race_cfg *cfg, uint32_t sid, int32_t pb_lap, int32_t pb_series);
void race_set_pack(race_t *r, const char *pack);

/* ready or result → countdown (or armed). Returns 1 if it started. */
int race_start(race_t *r, int64_t now);
/* countdown, armed or racing → result with at least one lap, else ready. */
void race_stop(race_t *r, int64_t now);
/* The race screen closes (the goggles hide the card) / opens again under a new session. */
void race_close(race_t *r);
void race_open(race_t *r, uint32_t sid);
/* A gate crossing at time t. Returns 1 if it counted. */
int race_crossing(race_t *r, int64_t t);
/* Runs the countdown. */
void race_tick(race_t *r, int64_t now);

/* The state to send now (seq left 0 for the caller). Points into r for the lap list. */
void race_snapshot(const race_t *r, int64_t now, olpt_state *s);

#ifdef __cplusplus
}
#endif

#endif
