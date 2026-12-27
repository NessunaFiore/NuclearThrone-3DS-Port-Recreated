#include "nt_ranking.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- nickname -------------------------------------------------------------------------- */

static bool name_char_ok(unsigned c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == ' ' || c == '_' || c == '-';
}

void nt_rank_clean_name(const uint16_t *utf16, unsigned count, const char *uid, char out[NT_RANK_NAME_MAX + 1u])
{
    unsigned i, n = 0u;
    for (i = 0u; utf16 && i < count && utf16[i] && n < NT_RANK_NAME_MAX; ++i) {
        unsigned c = utf16[i];
        if (!name_char_ok(c)) continue;
        if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
        out[n++] = (char)c;
    }
    while (n && out[n - 1u] == ' ') --n;
    {
        unsigned lead = 0u;
        while (lead < n && out[lead] == ' ') ++lead;
        if (lead) { memmove(out, out + lead, n - lead); n -= lead; }
    }
    out[n] = 0;
    if (!n) { /* the original suggests "Seeker###" for an unusable name */
        unsigned v = 0u;
        for (i = 0u; uid && i < 8u && uid[i]; ++i) {
            const char h = uid[i];
            v = v * 16u + (unsigned)(h >= 'a' ? h - 'a' + 10 : h >= '0' && h <= '9' ? h - '0' : 0);
        }
        snprintf(out, NT_RANK_NAME_MAX + 1u, "SEEKER%03u", v % 1000u);
    }
}

void nt_rank_make_uid(char out[NT_RANK_UID_LEN + 1u], uint32_t a, uint32_t b)
{
    snprintf(out, NT_RANK_UID_LEN + 1u, "%08x%08x", (unsigned)a, (unsigned)b);
}

/* ---- save record ------------------------------------------------------------------------- */

static uint32_t fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0u; i < n; ++i) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

void nt_rank_save_default(NtRankSave *save)
{
    memset(save, 0, sizeof(*save));
}

size_t nt_rank_save_encode(const NtRankSave *save, uint8_t *out, size_t size)
{
    size_t o = 4u;
    if (!save || size < NT_RANK_SAVE_BYTES) return 0u;
    memset(out, 0, NT_RANK_SAVE_BYTES);
    memcpy(out, "NRK1", 4u);
    memcpy(out + o, save->uid, NT_RANK_UID_LEN); o += NT_RANK_UID_LEN;
    memcpy(out + o, save->daily_period, NT_RANK_PERIOD_MAX); o += NT_RANK_PERIOD_MAX;
    memcpy(out + o, save->weekly_period, NT_RANK_PERIOD_MAX); o += NT_RANK_PERIOD_MAX;
    put32(out + o, save->weekly_best); o += 4u;
    out[o++] = save->pending.pending; out[o++] = save->pending.kind; out[o++] = save->pending.race;
    out[o++] = save->pending.skin; out[o++] = save->pending.area; out[o++] = save->pending.subarea;
    out[o++] = (uint8_t)save->pending.loops; out[o++] = (uint8_t)(save->pending.loops >> 8);
    put32(out + o, save->pending.kills); o += 4u;
    memcpy(out + o, save->pending.period, NT_RANK_PERIOD_MAX); o += NT_RANK_PERIOD_MAX;
    put32(out + 72u, fnv(out, 72u));
    /* Extras live past the original record, with their own hash: older saves have zeros here. */
    if (save->pending.has_extra) {
        out[76] = (uint8_t)save->pending.weps[0]; out[77] = (uint8_t)(save->pending.weps[0] >> 8);
        out[78] = (uint8_t)save->pending.weps[1]; out[79] = (uint8_t)(save->pending.weps[1] >> 8);
        put32(out + 80u, save->pending.muts);
        out[84] = save->pending.ultra; out[85] = save->pending.crown;
        put32(out + 86u, save->pending.seconds);
        put32(out + 92u, fnv(out, 92u));
    }
    return NT_RANK_SAVE_BYTES;
}

static bool text_ok(const char *s, size_t n) /* printable ASCII or NUL padding, always terminated */
{
    size_t i;
    bool ended = false;
    for (i = 0u; i < n; ++i) {
        if (!s[i]) ended = true;
        else if (ended || (unsigned char)s[i] < 32u || (unsigned char)s[i] > 126u) return false;
    }
    return ended;
}

bool nt_rank_save_decode(NtRankSave *save, const uint8_t *data, size_t size)
{
    NtRankSave t;
    size_t o = 4u;
    if (!save || !data || size < NT_RANK_SAVE_BYTES || memcmp(data, "NRK1", 4u) != 0) return false;
    if (get32(data + 72u) != fnv(data, 72u)) return false;
    memset(&t, 0, sizeof(t));
    memcpy(t.uid, data + o, NT_RANK_UID_LEN); o += NT_RANK_UID_LEN;
    memcpy(t.daily_period, data + o, NT_RANK_PERIOD_MAX); o += NT_RANK_PERIOD_MAX;
    memcpy(t.weekly_period, data + o, NT_RANK_PERIOD_MAX); o += NT_RANK_PERIOD_MAX;
    t.weekly_best = get32(data + o); o += 4u;
    t.pending.pending = data[o++]; t.pending.kind = data[o++]; t.pending.race = data[o++];
    t.pending.skin = data[o++]; t.pending.area = data[o++]; t.pending.subarea = data[o++];
    t.pending.loops = (uint16_t)(data[o] | (data[o + 1u] << 8)); o += 2u;
    t.pending.kills = get32(data + o); o += 4u;
    memcpy(t.pending.period, data + o, NT_RANK_PERIOD_MAX);
    if (get32(data + 92u) == fnv(data, 92u)) {
        t.pending.has_extra = true;
        t.pending.weps[0] = (uint16_t)(data[76] | (data[77] << 8));
        t.pending.weps[1] = (uint16_t)(data[78] | (data[79] << 8));
        t.pending.muts = get32(data + 80u);
        t.pending.ultra = data[84]; t.pending.crown = data[85];
        t.pending.seconds = get32(data + 86u);
    }
    if (t.uid[0]) {
        size_t i;
        for (i = 0u; i < NT_RANK_UID_LEN; ++i)
            if (!((t.uid[i] >= '0' && t.uid[i] <= '9') || (t.uid[i] >= 'a' && t.uid[i] <= 'f'))) return false;
    }
    if (!text_ok(t.daily_period, NT_RANK_PERIOD_MAX) || !text_ok(t.weekly_period, NT_RANK_PERIOD_MAX) ||
        !text_ok(t.pending.period, NT_RANK_PERIOD_MAX) || t.pending.kind > 1u) return false;
    *save = t;
    return true;
}

bool nt_rank_can_play(const NtRankSave *save, NtRankKind kind, const char *period)
{
    if (!save || !period || !period[0]) return false;
    if (kind == NT_RANK_DAILY) return strcmp(save->daily_period, period) != 0;
    return true;
}

void nt_rank_mark_played(NtRankSave *save, NtRankKind kind, const char *period)
{
    if (!save || !period) return;
    if (kind == NT_RANK_DAILY) snprintf(save->daily_period, NT_RANK_PERIOD_MAX, "%s", period);
    else snprintf(save->weekly_period, NT_RANK_PERIOD_MAX, "%s", period);
}

/* ---- tiny JSON reader (the server's flat, escape-free output) --------------------------------- */

static const char *find_key(const char *json, const char *key)
{
    char pat[40];
    const char *p;
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p == ' ') ++p;
    if (*p != ':') return NULL;
    ++p;
    while (*p == ' ') ++p;
    return p;
}

bool nt_rank_json_int(const char *json, const char *key, int32_t *out)
{
    const char *p = json ? find_key(json, key) : NULL;
    char *end;
    long v;
    if (!p) return false;
    v = strtol(p, &end, 10);
    if (end == p) return false;
    *out = (int32_t)v;
    return true;
}

bool nt_rank_json_str(const char *json, const char *key, char *out, size_t size)
{
    const char *p = json ? find_key(json, key) : NULL;
    size_t n = 0u;
    if (!p || *p != '"' || !size) return false;
    ++p;
    while (*p && *p != '"' && n + 1u < size) {
        if (*p == '\\' && p[1]) ++p;
        out[n++] = *p++;
    }
    out[n] = 0;
    return *p == '"';
}

bool nt_rank_parse_info(const char *json, NtRankInfo *info)
{
    int32_t v;
    memset(info, 0, sizeof(*info));
    info->race = info->skin = info->crown = info->weapon = -1;
    if (!json || !strstr(json, "\"ok\":true")) return false;
    if (!nt_rank_json_str(json, "period", info->period, sizeof(info->period))) return false;
    if (!nt_rank_json_int(json, "seed", &v) || v <= 0) return false;
    info->seed = (uint32_t)v;
    if (!nt_rank_json_int(json, "next_in", &info->seconds_left)) (void)nt_rank_json_int(json, "time_left", &info->seconds_left);
    (void)nt_rank_json_int(json, "week", &info->week);
    (void)nt_rank_json_int(json, "char", &info->race);
    (void)nt_rank_json_int(json, "bskin", &info->skin);
    (void)nt_rank_json_int(json, "crown", &info->crown);
    if (!nt_rank_json_int(json, "startwep", &info->weapon)) (void)nt_rank_json_int(json, "wep", &info->weapon);
    return true;
}

static bool parse_row(const char *obj, NtRankRow *row)
{
    int32_t v;
    memset(row, 0, sizeof(*row));
    if (!nt_rank_json_str(obj, "name", row->name, sizeof(row->name))) return false;
    if (nt_rank_json_int(obj, "race", &v)) row->race = (uint8_t)v;
    if (nt_rank_json_int(obj, "skin", &v)) row->skin = (uint8_t)v;
    if (nt_rank_json_int(obj, "area", &v)) row->area = (uint8_t)v;
    if (nt_rank_json_int(obj, "subarea", &v)) row->subarea = (uint8_t)v;
    if (nt_rank_json_int(obj, "loops", &v)) row->loops = (uint16_t)v;
    if (!nt_rank_json_int(obj, "kills", &v) || v < 0) return false;
    row->kills = (uint32_t)v;
    return true;
}

bool nt_rank_parse_board(const char *json, NtRankBoard *board)
{
    const char *p;
    int32_t v;
    memset(board, 0, sizeof(*board));
    if (!json || !strstr(json, "\"ok\":true")) return false;
    if (!nt_rank_json_str(json, "period", board->period, sizeof(board->period))) return false;
    if (nt_rank_json_int(json, "total", &v) && v > 0) board->total = (uint32_t)v;
    if (nt_rank_json_int(json, "offset", &v) && v > 0) board->offset = (uint32_t)v;
    p = find_key(json, "rows");
    if (!p || *p != '[') return false;
    ++p;
    while (*p && *p != ']' && board->count < NT_RANK_PAGE_ROWS) {
        const char *close;
        char obj[200];
        size_t len;
        while (*p == ',' || *p == ' ') ++p;
        if (*p != '{') break;
        close = strchr(p, '}');
        if (!close) return false;
        len = (size_t)(close - p) + 1u;
        if (len >= sizeof(obj)) return false;
        memcpy(obj, p, len);
        obj[len] = 0;
        if (!parse_row(obj, &board->rows[board->count])) return false;
        ++board->count;
        p = close + 1;
    }
    p = find_key(json, "mine");
    if (p && *p == '{') {
        char obj[80];
        const char *close = strchr(p, '}');
        if (close && (size_t)(close - p) + 2u < sizeof(obj)) {
            memcpy(obj, p, (size_t)(close - p) + 1u);
            obj[(size_t)(close - p) + 1u] = 0;
            if (nt_rank_json_int(obj, "rank", &v) && v > 0) {
                board->my_rank = (uint32_t)v;
                if (nt_rank_json_int(obj, "kills", &v) && v >= 0) board->my_kills = (uint32_t)v;
                board->has_mine = true;
            }
        }
    }
    return true;
}

typedef struct Writer { char *out; size_t size, len; bool ok; } Writer;

static void add(Writer *w, const char *s)
{
    const size_t n = strlen(s);
    if (!w->ok || w->len + n >= w->size) { w->ok = false; return; }
    memcpy(w->out + w->len, s, n + 1u);
    w->len += n;
}

/* Upper case letters, digits, space, '.' and '-', at most 24: nothing that needs JSON or Discord escaping. */
static bool clean_label(const char *s, char out[25])
{
    size_t n = 0u;
    for (; s && *s && n < 24u; ++s) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == '-') out[n++] = c;
    }
    out[n] = 0;
    return n > 0u;
}

static void add_list(Writer *w, const char *key, const char *const *items, unsigned count)
{
    char text[25];
    unsigned i, written = 0u;
    for (i = 0u; i < count; ++i) {
        if (!clean_label(items[i], text)) continue;
        if (!written++) { add(w, ",\""); add(w, key); add(w, "\":[\""); }
        else add(w, ",\"");
        add(w, text);
        add(w, "\"");
    }
    if (written) add(w, "]");
}

size_t nt_rank_build_submit(char *out, size_t size, const NtRankSave *save, const char *name,
    const NtRankResult *run, const NtRankLabels *labels)
{
    Writer w;
    char text[25], num[24];
    const int n = snprintf(out, size,
        "{\"kind\":\"%s\",\"period\":\"%s\",\"uid\":\"%s\",\"name\":\"%s\",\"race\":%u,\"skin\":%u,"
        "\"area\":%u,\"subarea\":%u,\"loops\":%u,\"kills\":%u",
        run->kind == NT_RANK_DAILY ? "daily" : "weekly", run->period, save->uid, name,
        (unsigned)run->race, (unsigned)run->skin, (unsigned)run->area, (unsigned)run->subarea,
        (unsigned)run->loops, (unsigned)run->kills);
    if (n <= 0 || (size_t)n >= size) return 0u;
    w.out = out; w.size = size; w.len = (size_t)n; w.ok = true;
    if (labels) {
        add_list(&w, "weps", labels->weps, 2u);
        add_list(&w, "muts", labels->muts,
            labels->mut_count < NT_RANK_MUT_LABELS ? labels->mut_count : NT_RANK_MUT_LABELS);
        if (clean_label(labels->crown, text)) { add(&w, ",\"crown\":\""); add(&w, text); add(&w, "\""); }
    }
    if (run->has_extra) {
        snprintf(num, sizeof(num), ",\"time\":%u", (unsigned)run->seconds);
        add(&w, num);
    }
    add(&w, "}");
    return w.ok ? w.len : 0u;
}
