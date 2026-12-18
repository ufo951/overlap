/* The race state machine (race.h).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "race.h"

#include <stdio.h>
#include <string.h>

static int series_n(const race_t *r) {
    int n = r->cfg.series_n;
    return n > 1 ? (n > RACE_MAX_SERIES ? RACE_MAX_SERIES : n) : 0;
}

/* The total of the k laps ending `back` laps before the newest (back 0: the newest k). 0 if not kept. */
static int32_t window(const race_t *r, int k, int back) {
    if (k <= 0 || r->n < k + back) return 0;
    int32_t t = 0;
    for (int i = r->n - back - k; i < r->n - back; i++) t += r->lap[i];
    return t;
}

static void clear_race(race_t *r) {
    r->countdown = r->crossed = 0;
    r->laps = r->n = 0;
    r->last = r->best = r->delta = r->gap = r->holeshot = r->series_last = r->series_best = 0;
    r->has_delta = r->has_gap = r->newbest = 0;
    r->new_pb = r->has_pb_delta = 0;
    r->pb_delta = 0;
}

static void set_phase(race_t *r, olpt_phase p, int64_t now) {
    r->phase = p;
    r->phase_at = now;
    r->dirty = 1;
}

void race_init(race_t *r, const race_cfg *cfg, uint32_t sid, int32_t pb_lap, int32_t pb_series) {
    memset(r, 0, sizeof *r);
    r->cfg = *cfg;
    if (r->cfg.countdown_s < 0) r->cfg.countdown_s = 0;
    if (r->cfg.target < 0) r->cfg.target = 0;
    if (r->cfg.min_lap_ms < 0) r->cfg.min_lap_ms = 0;
    r->sid = sid;
    r->pb_lap = pb_lap > 0 ? pb_lap : 0;
    r->pb_series = pb_series > 0 ? pb_series : 0;
    r->phase = OLPT_READY;
    r->dirty = 1;
}

void race_set_pack(race_t *r, const char *pack) {
    snprintf(r->pack, sizeof r->pack, "%s", pack ? pack : "");
    r->dirty = 1;
}

int race_start(race_t *r, int64_t now) {
    if (r->phase != OLPT_READY && r->phase != OLPT_RESULT) return 0;
    clear_race(r);
    if (r->cfg.countdown_s > 0) {
        r->countdown = r->cfg.countdown_s;
        set_phase(r, OLPT_COUNTDOWN, now);
    }
    else set_phase(r, OLPT_ARMED, now);
    return 1;
}

static void finish(race_t *r, int64_t now) {
    int sn = series_n(r);
    int32_t goal = sn ? r->series_best : r->best;
    int32_t *pb = sn ? &r->pb_series : &r->pb_lap;
    r->new_pb = r->has_pb_delta = 0;
    if (goal > 0) {
        if (*pb > 0) {
            r->has_pb_delta = 1;
            r->pb_delta = goal - *pb;
            r->new_pb = goal < *pb;
        }
        if (*pb == 0 || goal < *pb) { *pb = goal; r->pb_changed = 1; }
    }
    if (sn && r->best > 0 && (r->pb_lap == 0 || r->best < r->pb_lap)) { r->pb_lap = r->best; r->pb_changed = 1; }
    r->newbest = 0;
    set_phase(r, OLPT_RESULT, now);
}

void race_stop(race_t *r, int64_t now) {
    if (r->phase != OLPT_COUNTDOWN && r->phase != OLPT_ARMED && r->phase != OLPT_RACING) return;
    if (r->laps > 0) finish(r, now);
    else { clear_race(r); set_phase(r, OLPT_READY, now); }
}

void race_close(race_t *r) {
    clear_race(r);
    r->phase = OLPT_IDLE;
    r->dirty = 1;
}

void race_open(race_t *r, uint32_t sid) {
    clear_race(r);
    r->sid = sid;
    r->phase = OLPT_READY;
    r->dirty = 1;
}

static void count_lap(race_t *r, int32_t ms) {
    int32_t prev = r->last, best_before = r->best;
    int sn = series_n(r);
    int32_t series_best_before = r->series_best;

    if (r->n == RACE_MAX_LAPS) { memmove(r->lap, r->lap + 1, sizeof r->lap[0] * (RACE_MAX_LAPS - 1)); r->n--; }
    r->lap[r->n++] = ms;
    r->laps++;
    r->last = ms;
    if (best_before == 0 || ms < best_before) r->best = ms;

    r->has_delta = r->laps >= 2;
    r->delta = r->has_delta ? ms - best_before : 0;
    r->newbest = r->laps >= 2 && ms < best_before;

    if (sn && r->laps >= sn) {
        r->series_last = window(r, sn, 0);
        if (series_best_before == 0 || r->series_last < series_best_before) r->series_best = r->series_last;
    }

    /* gap_ms: the last lap, or once N are flown the last N, against what the pilot compares with */
    r->has_gap = 0;
    int32_t cur = ms, ref = 0;
    if (sn && r->laps >= sn) {
        cur = r->series_last;
        if (r->cfg.cmp == RACE_CMP_PREV) ref = window(r, sn, 1);
        else if (r->cfg.cmp == RACE_CMP_BEST) ref = series_best_before;
        else ref = r->pb_series;
    }
    else {
        if (r->cfg.cmp == RACE_CMP_PREV) ref = r->laps >= 2 ? prev : 0;
        else if (r->cfg.cmp == RACE_CMP_BEST) ref = best_before;
        else ref = r->pb_lap;
    }
    if (ref > 0) { r->has_gap = 1; r->gap = cur - ref; }
    r->dirty = 1;
}

int race_crossing(race_t *r, int64_t t) {
    if (r->phase == OLPT_ARMED) {            /* a flying start: this crossing starts the clock */
        r->go_at = r->lap_at = t;
        r->crossed = 1;
        set_phase(r, OLPT_RACING, t);
        return 1;
    }
    if (r->phase != OLPT_RACING || t < r->go_at) return 0;
    if (!r->crossed) {                       /* the holeshot: from Go to the first crossing */
        r->holeshot = (int32_t)(t - r->go_at);
        if (r->holeshot < 1) r->holeshot = 1;
        r->lap_at = t;
        r->crossed = 1;
        r->dirty = 1;
        return 1;
    }
    int64_t ms = t - r->lap_at;
    if (ms < r->cfg.min_lap_ms || ms <= 0) return 0;
    if (ms > 3599999) ms = 3599999;          /* the goggles take a lap under an hour */
    r->lap_at = t;
    count_lap(r, (int32_t)ms);
    if (r->cfg.target > 0 && r->laps >= r->cfg.target) finish(r, t);
    return 1;
}

void race_tick(race_t *r, int64_t now) {
    if (r->phase != OLPT_COUNTDOWN) return;
    int64_t left_ms = (int64_t)r->cfg.countdown_s * 1000 - (now - r->phase_at);
    if (left_ms <= 0) {
        int64_t go = r->phase_at + (int64_t)r->cfg.countdown_s * 1000;
        r->go_at = go;
        r->crossed = 0;
        r->countdown = 0;
        set_phase(r, OLPT_RACING, go);
        return;
    }
    int c = (int)((left_ms + 999) / 1000);
    if (c != r->countdown) { r->countdown = c; r->dirty = 1; }
}

void race_snapshot(const race_t *r, int64_t now, olpt_state *s) {
    memset(s, 0, sizeof *s);
    s->sid = r->sid;
    s->phase = r->phase;
    s->countdown = r->countdown;
    s->laps = r->laps;
    s->target = r->cfg.target;
    if (r->phase == OLPT_RACING && r->crossed && now > r->lap_at) {
        int64_t ms = now - r->lap_at;
        s->lap_ms = (int32_t)(ms > 3599999 ? 3599999 : ms);
    }
    s->last_ms = r->last;
    s->best_ms = r->best;
    s->has_delta = r->has_delta;
    s->delta_ms = r->delta;
    s->has_gap = r->has_gap;
    s->gap_ms = r->gap;
    if (r->phase == OLPT_RACING && r->laps == 0) s->holeshot_ms = r->holeshot;
    s->newbest = r->newbest;
    s->series_n = series_n(r);
    s->series_last_ms = r->series_last;
    s->series_best_ms = r->series_best;
    snprintf(s->pack, sizeof s->pack, "%s", r->pack);
    if (r->phase == OLPT_RESULT) {
        int k = r->n < OLPT_MAX_LAPS ? r->n : OLPT_MAX_LAPS;
        s->lap_times = r->lap + (r->n - k);
        s->n_laps = k;
        s->goal_n = series_n(r);
        s->new_pb = r->new_pb;
        s->has_pb_delta = r->has_pb_delta;
        s->pb_delta_ms = r->pb_delta;
    }
}
