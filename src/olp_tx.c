/* OLP1 from the timer's side (../../PROTOCOL.md).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "olp_tx.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const PHASES[] = { "idle", "placing", "ready", "countdown", "armed", "racing", "paused", "result" };

const char *olpt_phase_name(olpt_phase p) {
    return (unsigned)p < sizeof PHASES / sizeof *PHASES ? PHASES[p] : "idle";
}

/* Appends to out[*n..cap); on overflow *n becomes cap (and stays there). */
static void put(char *out, size_t cap, size_t *n, const char *fmt, ...) {
    if (*n >= cap) return;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(out + *n, cap - *n, fmt, ap);
    va_end(ap);
    *n = w < 0 || (size_t)w >= cap - *n ? cap : *n + (size_t)w;
}

static int done(size_t n, size_t cap) { return n >= cap ? -1 : (int)n; }

int olpt_hello(char *out, size_t cap, const char *version) {
    size_t n = 0;
    put(out, cap, &n, "OLP1 hello\napp=overlap\nversion=%s\n", version);
    return done(n, cap);
}

int olpt_bye(char *out, size_t cap) {
    size_t n = 0;
    put(out, cap, &n, "OLP1 bye\n");
    return done(n, cap);
}

static int state_body(char *out, size_t cap, const olpt_state *s, int n_laps) {
    size_t n = 0;
    put(out, cap, &n, "OLP1 state\nsid=%lu\nseq=%lu\nphase=%s\n", (unsigned long)s->sid, (unsigned long)s->seq,
        olpt_phase_name(s->phase));
    if (s->phase == OLPT_COUNTDOWN) put(out, cap, &n, "countdown=%d\n", s->countdown);
    if (s->laps) put(out, cap, &n, "laps=%d\n", s->laps);
    if (s->target) put(out, cap, &n, "target=%d\n", s->target);
    if (s->lap_ms) put(out, cap, &n, "lap_ms=%ld\n", (long)s->lap_ms);
    if (s->last_ms) put(out, cap, &n, "last_ms=%ld\n", (long)s->last_ms);
    if (s->best_ms) put(out, cap, &n, "best_ms=%ld\n", (long)s->best_ms);
    if (s->has_delta) put(out, cap, &n, "has_delta=1\ndelta_ms=%ld\n", (long)s->delta_ms);
    if (s->has_gap) put(out, cap, &n, "gap_ms=%ld\n", (long)s->gap_ms);
    if (s->holeshot_ms) put(out, cap, &n, "holeshot_ms=%ld\n", (long)s->holeshot_ms);
    if (s->newbest) put(out, cap, &n, "newbest=1\n");
    if (s->land) put(out, cap, &n, "land=1\n");
    if (s->series_n > 1) {
        put(out, cap, &n, "series_n=%d\n", s->series_n);
        if (s->series_last_ms) put(out, cap, &n, "series_last_ms=%ld\n", (long)s->series_last_ms);
        if (s->series_best_ms) put(out, cap, &n, "series_best_ms=%ld\n", (long)s->series_best_ms);
    }
    if (s->pack[0]) put(out, cap, &n, "pack=%.15s\n", s->pack);
    if (s->phase == OLPT_RESULT) {
        if (s->goal_n > 1) put(out, cap, &n, "goal_n=%d\n", s->goal_n);
        if (s->new_pb) put(out, cap, &n, "new_pb=1\n");
        if (s->has_pb_delta) put(out, cap, &n, "pb_delta_ms=%ld\n", (long)s->pb_delta_ms);
        if (n_laps > 0) {
            put(out, cap, &n, "lap_times=");
            for (int i = s->n_laps - n_laps; i < s->n_laps; i++)
                put(out, cap, &n, i + 1 < s->n_laps ? "%ld," : "%ld\n", (long)s->lap_times[i]);
        }
    }
    return done(n, cap);
}

int olpt_state_format(char *out, size_t cap, const olpt_state *s) {
    if (cap > OLPT_MAX) cap = OLPT_MAX;
    int k = 0;
    if (s->phase == OLPT_RESULT && s->lap_times && s->n_laps > 0) k = s->n_laps < OLPT_MAX_LAPS ? s->n_laps : OLPT_MAX_LAPS;
    for (;; k--) {
        int n = state_body(out, cap, s, k);
        if (n >= 0 || k <= 0) return n;
    }
}

int olpt_look_format(char *out, size_t cap, uint32_t ver, const char *anchor, const char *size, const char *show,
                     int opacity) {
    size_t n = 0;
    put(out, cap, &n, "OLP1 look\nver=%lu\nanchor=%s\nsize=%s\nshow=%s\nopacity=%d\n", (unsigned long)ver, anchor, size,
        show, opacity);
    return done(n, cap);
}

olpt_rx_kind olpt_parse_reply(const char *buf, size_t len, olpt_reply *r) {
    if (!buf || len < 8 || len > OLPT_MAX) return OLPT_RX_NONE;
    char b[OLPT_MAX + 1];
    memcpy(b, buf, len);
    b[len] = 0;
    memset(r, 0, sizeof *r);
    olpt_rx_kind kind = OLPT_RX_NONE;
    char *save = NULL;
    for (char *line = strtok_r(b, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        size_t ll = strlen(line);
        if (ll && line[ll - 1] == '\r') line[--ll] = 0;
        if (kind == OLPT_RX_NONE) {
            if (!strcmp(line, "OLP1 here")) kind = OLPT_RX_HERE;
            else if (!strcmp(line, "OLP1 ack")) kind = OLPT_RX_ACK;
            else return OLPT_RX_NONE;
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq || eq == line) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "mod")) snprintf(r->mod, sizeof r->mod, "%s", v);
        else if (!strcmp(k, "version")) snprintf(r->version, sizeof r->version, "%s", v);
        else if (!strcmp(k, "proto")) r->proto = atoi(v);
        else if (!strcmp(k, "seq")) r->seq = (uint32_t)strtoul(v, NULL, 10);
        else if (!strcmp(k, "shown")) r->shown = atoi(v) != 0;
        else if (!strcmp(k, "look")) r->look = (uint32_t)strtoul(v, NULL, 10);
    }
    return kind;
}
