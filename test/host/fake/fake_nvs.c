/* In-memory NVS for host tests (fake_nvs.h).
 * SPDX-License-Identifier: AGPL-3.0-or-later */
#include "fake_nvs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nvs_flash.h"

#define MAX_ITEMS 64
#define MAX_HANDLES 8
#define MAX_PENDING 16

typedef struct {
    char ns[NVS_KEY_NAME_MAX_SIZE], key[NVS_KEY_NAME_MAX_SIZE];
    int32_t v;
} item_t;

typedef struct {
    int used;
    nvs_open_mode_t mode;
    char ns[NVS_KEY_NAME_MAX_SIZE];
    item_t pending[MAX_PENDING]; /* set, not yet committed */
    int npending;
} handle_t;

fake_nvs_t fake_nvs;
esp_err_t fake_abort_rc;

static item_t flash[MAX_ITEMS];
static int nflash, inited, erased;
static handle_t handles[MAX_HANDLES]; /* nvs_handle_t is the index + 1, so 0 is never valid */
static jmp_buf *abort_jmp;

static void close_all(void) {
    memset(handles, 0, sizeof handles);
    inited = 0;
}

void fake_nvs_reset(void) {
    memset(&fake_nvs, 0, sizeof fake_nvs);
    memset(flash, 0, sizeof flash);
    nflash = 0;
    erased = 0;
    close_all();
}

void fake_nvs_reboot(void) {
    close_all();
    erased = 0;
}

static int name_ok(const char *s) { return s && *s && strlen(s) < NVS_KEY_NAME_MAX_SIZE; }

static item_t *find(item_t *items, int n, const char *ns, const char *key) {
    for (int i = 0; i < n; i++)
        if (!strcmp(items[i].ns, ns) && !strcmp(items[i].key, key)) return &items[i];
    return NULL;
}

static int capacity(void) {
    int c = fake_nvs.capacity;
    return c > 0 && c < MAX_ITEMS ? c : MAX_ITEMS;
}

static esp_err_t flash_put(const char *ns, const char *key, int32_t v) {
    item_t *it = find(flash, nflash, ns, key);
    if (!it) {
        if (nflash >= capacity()) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
        it = &flash[nflash++];
        strcpy(it->ns, ns);
        strcpy(it->key, key);
    }
    it->v = v;
    return ESP_OK;
}

void fake_nvs_seed_i32(const char *ns, const char *key, int32_t v) {
    if (!name_ok(ns) || !name_ok(key) || flash_put(ns, key, v) != ESP_OK) {
        fprintf(stderr, "fake_nvs_seed_i32(%s, %s): bad name or flash full\n", ns, key);
        abort();
    }
}

int fake_nvs_peek_i32(const char *ns, const char *key, int32_t *out) {
    item_t *it = find(flash, nflash, ns, key);
    if (it && out) *out = it->v;
    return it != NULL;
}

esp_err_t nvs_flash_init(void) {
    fake_nvs.inits++;
    esp_err_t e = erased ? fake_nvs.init_rc_after_erase : fake_nvs.init_rc;
    inited = e == ESP_OK;
    return e;
}

esp_err_t nvs_flash_erase(void) {
    fake_nvs.erases++;
    if (fake_nvs.erase_rc != ESP_OK) return fake_nvs.erase_rc;
    memset(flash, 0, sizeof flash);
    nflash = 0;
    close_all();
    erased = 1;
    return ESP_OK;
}

static handle_t *get_handle(nvs_handle_t h) {
    if (h < 1 || h > MAX_HANDLES || !handles[h - 1].used) return NULL;
    return &handles[h - 1];
}

esp_err_t nvs_open(const char *ns, nvs_open_mode_t mode, nvs_handle_t *out) {
    fake_nvs.opens++;
    if (fake_nvs.open_rc != ESP_OK) return fake_nvs.open_rc;
    if (!inited) return ESP_ERR_NVS_NOT_INITIALIZED;
    if (!out) return ESP_ERR_INVALID_ARG;
    if (!name_ok(ns)) return ESP_ERR_NVS_INVALID_NAME;
    for (int i = 0; i < MAX_HANDLES; i++) {
        if (handles[i].used) continue;
        memset(&handles[i], 0, sizeof handles[i]);
        handles[i].used = 1;
        handles[i].mode = mode;
        strcpy(handles[i].ns, ns);
        *out = (nvs_handle_t)(i + 1);
        return ESP_OK;
    }
    return ESP_ERR_NO_MEM;
}

void nvs_close(nvs_handle_t h) {
    handle_t *hd = get_handle(h);
    if (hd) hd->used = 0;
}

esp_err_t nvs_get_i32(nvs_handle_t h, const char *key, int32_t *out) {
    fake_nvs.gets++;
    handle_t *hd = get_handle(h);
    if (!hd) return ESP_ERR_NVS_INVALID_HANDLE;
    if (!key || !out) return ESP_ERR_INVALID_ARG;
    if (!name_ok(key)) return ESP_ERR_NVS_KEY_TOO_LONG;
    /* the handle sees its own uncommitted writes, like the real one */
    item_t *it = find(hd->pending, hd->npending, hd->ns, key);
    if (!it) it = find(flash, nflash, hd->ns, key);
    if (!it) return ESP_ERR_NVS_NOT_FOUND;
    *out = it->v;
    return ESP_OK;
}

esp_err_t nvs_set_i32(nvs_handle_t h, const char *key, int32_t v) {
    fake_nvs.sets++;
    handle_t *hd = get_handle(h);
    if (!hd) return ESP_ERR_NVS_INVALID_HANDLE;
    if (hd->mode == NVS_READONLY) return ESP_ERR_NVS_READ_ONLY;
    if (!key) return ESP_ERR_INVALID_ARG;
    if (!name_ok(key)) return ESP_ERR_NVS_KEY_TOO_LONG;
    if (fake_nvs.set_rc != ESP_OK) return fake_nvs.set_rc;
    item_t *it = find(hd->pending, hd->npending, hd->ns, key);
    if (!it) {
        if (hd->npending >= MAX_PENDING) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
        if (!find(flash, nflash, hd->ns, key) && nflash + hd->npending >= capacity()) return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
        it = &hd->pending[hd->npending++];
        strcpy(it->ns, hd->ns);
        strcpy(it->key, key);
    }
    it->v = v;
    return ESP_OK;
}

esp_err_t nvs_commit(nvs_handle_t h) {
    fake_nvs.commits++;
    handle_t *hd = get_handle(h);
    if (!hd) return ESP_ERR_NVS_INVALID_HANDLE;
    for (int i = 0; i < hd->npending; i++) {
        esp_err_t e = flash_put(hd->pending[i].ns, hd->pending[i].key, hd->pending[i].v);
        if (e != ESP_OK) return e;
    }
    hd->npending = 0;
    return ESP_OK;
}

const char *esp_err_to_name(esp_err_t e) {
    switch (e) {
    case ESP_OK: return "ESP_OK";
    case ESP_FAIL: return "ESP_FAIL";
    case ESP_ERR_NO_MEM: return "ESP_ERR_NO_MEM";
    case ESP_ERR_INVALID_ARG: return "ESP_ERR_INVALID_ARG";
    case ESP_ERR_INVALID_STATE: return "ESP_ERR_INVALID_STATE";
    case ESP_ERR_NVS_NOT_INITIALIZED: return "ESP_ERR_NVS_NOT_INITIALIZED";
    case ESP_ERR_NVS_NOT_FOUND: return "ESP_ERR_NVS_NOT_FOUND";
    case ESP_ERR_NVS_TYPE_MISMATCH: return "ESP_ERR_NVS_TYPE_MISMATCH";
    case ESP_ERR_NVS_READ_ONLY: return "ESP_ERR_NVS_READ_ONLY";
    case ESP_ERR_NVS_NOT_ENOUGH_SPACE: return "ESP_ERR_NVS_NOT_ENOUGH_SPACE";
    case ESP_ERR_NVS_INVALID_NAME: return "ESP_ERR_NVS_INVALID_NAME";
    case ESP_ERR_NVS_INVALID_HANDLE: return "ESP_ERR_NVS_INVALID_HANDLE";
    case ESP_ERR_NVS_KEY_TOO_LONG: return "ESP_ERR_NVS_KEY_TOO_LONG";
    case ESP_ERR_NVS_NO_FREE_PAGES: return "ESP_ERR_NVS_NO_FREE_PAGES";
    case ESP_ERR_NVS_NEW_VERSION_FOUND: return "ESP_ERR_NVS_NEW_VERSION_FOUND";
    default: return "ESP_ERR_?";
    }
}

void fake_error_check_failed(esp_err_t e, const char *expr, const char *file, int line) {
    if (abort_jmp) {
        fake_abort_rc = e;
        longjmp(*abort_jmp, 1);
    }
    fprintf(stderr, "ESP_ERROR_CHECK failed: %s (0x%x) at %s:%d: %s\n", esp_err_to_name(e), (unsigned)e, file, line, expr);
    abort();
}

int fake_expect_abort(void (*fn)(void *), void *arg) {
    jmp_buf jb, *saved = abort_jmp;
    fake_abort_rc = ESP_OK;
    if (setjmp(jb)) {
        abort_jmp = saved;
        return 1;
    }
    abort_jmp = &jb;
    fn(arg);
    abort_jmp = saved;
    return 0;
}
