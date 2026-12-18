/* The UDP link to the goggles (link.h).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "config.h"

#include "link.h"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

#include "esp_log.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

#include "app.h"
#include "olp_tx.h"

#define HELLO_EVERY_MS 1000
#define LINK_DOWN_MS 3500        /* no ack for this long: the link is down */
#define LOST_MS 10000            /* … and for this long: look for the goggles again */

static const char *TAG = "link";

static int sock = -1;
static uint32_t fixed;           /* network order, 0 = discover */
static uint32_t gateway, bcast;  /* network order */
static uint32_t goggles;         /* network order, 0 = not found */
static int64_t hello_at, ack_at = -1, found_at;
static link_status st;

static void send_to(uint32_t ip, const char *buf, size_t len) {
    if (sock < 0 || !ip) return;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(OLPT_PORT);
    a.sin_addr.s_addr = ip;
    if (sendto(sock, buf, len, 0, (struct sockaddr *)&a, sizeof a) < 0 && errno != EAGAIN && errno != ENOMEM)
        ESP_LOGD(TAG, "sendto: %d", errno);
}

/* Before the goggles answer: every address they could have. */
static void send_candidates(const char *buf, size_t len) {
    if (fixed) { send_to(fixed, buf, len); return; }
    uint32_t hotspot = inet_addr("192.168.4.1");
    send_to(hotspot, buf, len);
    if (gateway && gateway != hotspot) send_to(gateway, buf, len);
    if (bcast) send_to(bcast, buf, len);
    send_to(INADDR_BROADCAST, buf, len);
}

int link_init(const char *fixed_ip) {
    fixed = fixed_ip && fixed_ip[0] ? inet_addr(fixed_ip) : 0;
    if (fixed == INADDR_NONE) { ESP_LOGW(TAG, "goggles IP \"%s\" is not an address: discovering", fixed_ip); fixed = 0; }
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) { ESP_LOGE(TAG, "socket: %d", errno); return -1; }
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, (struct sockaddr *)&a, sizeof a) < 0) { ESP_LOGE(TAG, "bind: %d", errno); close(sock); sock = -1; return -1; }
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
    return 0;
}

void link_set_net(uint32_t gw, uint32_t bc) {
    gateway = htonl(gw);
    bcast = htonl(bc);
}

void link_forget(void) {
    goggles = 0;
    st.found = st.up = st.shown = 0;
    st.addr[0] = 0;
    hello_at = 0;
    ack_at = -1;
}

static void found(uint32_t ip, int64_t now) {
    found_at = now;
    if (goggles == ip) return;
    goggles = ip;
    st.found = 1;
    struct in_addr ia;
    ia.s_addr = ip;
    inet_ntoa_r(ia, st.addr, sizeof st.addr);
    ESP_LOGI(TAG, "goggles at %s", st.addr);
}

void link_poll(int64_t now) {
    if (sock < 0) return;
    for (;;) {
        char buf[OLPT_MAX + 1];
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int n = recvfrom(sock, buf, OLPT_MAX, 0, (struct sockaddr *)&from, &fl);
        if (n <= 0) break;
        olpt_reply r;
        olpt_rx_kind k = olpt_parse_reply(buf, (size_t)n, &r);
        if (k == OLPT_RX_HERE) {
            if (strcmp(r.mod, "overlap")) continue;
            if (!st.found) ESP_LOGI(TAG, "mod %s %s, protocol %d", r.mod, r.version, r.proto);
            found(from.sin_addr.s_addr, now);
        }
        else if (k == OLPT_RX_ACK) {
            found(from.sin_addr.s_addr, now);
            if (!st.up) ESP_LOGI(TAG, "link up (card %s)", r.shown ? "on screen" : "not shown: GFX1 busy?");
            ack_at = now;
            st.up = 1;
            st.shown = r.shown;
            st.look = r.look;
        }
    }
    if (st.up && now - ack_at > LINK_DOWN_MS) { st.up = 0; ESP_LOGW(TAG, "link down: no ack for %d s", LINK_DOWN_MS / 1000); }
    if (goggles && !st.up && now - found_at > LOST_MS) {
        ESP_LOGW(TAG, "lost the goggles at %s: looking again", st.addr);
        link_forget();
    }
    if (!goggles && now - hello_at >= HELLO_EVERY_MS) {
        hello_at = now;
        char h[64];
        int len = olpt_hello(h, sizeof h, overlap_version());
        if (len > 0) send_candidates(h, (size_t)len);
    }
}

void link_send(const char *buf, size_t len, int64_t now) {
    (void)now;
    if (goggles) send_to(goggles, buf, len);
    else send_candidates(buf, len);
}

link_status link_get(void) { return st; }
