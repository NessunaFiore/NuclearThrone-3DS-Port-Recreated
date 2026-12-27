/* Daily and weekly runs: their save, their server and their screens. Part of main.c: it is included from there and is not compiled on its own. */

/* ---- Daily / weekly ranking (Hito 13). Server: server/worker.js. Plain HTTP: see nt3ds_net.h. ---- */
#define RANK_PATH nt3ds_store_path("nt3ds_rank.sav")
#define RANK_PATH_BAK nt3ds_store_path("nt3ds_rank.sav.bak")
#define RANK_PATH_TMP nt3ds_store_path("nt3ds_rank.sav.tmp")
#define RANK_TIMEOUT_MS 12000u
#define RANK_RETRY_MS 30000u

typedef enum { RK_OFF = 0, RK_FETCH_INFO, RK_ERROR, RK_FETCH_BOARD, RK_BOARD } RkPhase;

static struct {
    RkPhase phase;
    NtRankKind kind;
    NtRankInfo info;
    NtRankBoard board;
    unsigned offset, tab, cursor; /* tab 0 TOP, 1 GLOBAL (around the player) */
    bool issued, board_only; /* board_only: after a finished run, show the table, never start one */
    char path[112];
    u64 started_ms, info_ms;
    const char *error;
} g_rk;

static NtRankSave g_rank_save;
static char g_rank_name[NT_RANK_NAME_MAX + 1u];
static bool g_rank_loaded, g_rank_sending, g_rank_loadout_saved;
static u64 g_rank_next_try_ms;
/* g_rank_kind is declared in main.c */
static char g_rank_period[NT_RANK_PERIOD_MAX];
static uint32_t g_rank_seed;
static uint8_t g_rank_skin, g_rank_prev_crown;
static uint16_t g_rank_prev_weapon;
/* bool g_rank_run is declared with the other run flags above. */

static const char *rk_t(const char *en, const char *es)
{
    return g_language != NT_LANGUAGE_ES ? en : es;
}

static bool rank_read(const char *path)
{
    uint8_t data[NT_RANK_SAVE_BYTES];
    size_t n;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    n = fread(data, 1, sizeof(data), file);
    fclose(file);
    return nt_rank_save_decode(&g_rank_save, data, n);
}

static void rank_write(void)
{
    uint8_t data[NT_RANK_SAVE_BYTES];
    const size_t n = nt_rank_save_encode(&g_rank_save, data, sizeof(data));
    FILE *file = n ? fopen(RANK_PATH_TMP, "wb") : NULL;
    bool ok;
    if (!file) return;
    ok = fwrite(data, 1, n, file) == n;
    ok = fclose(file) == 0 && ok;
    if (!ok) return;
    remove(RANK_PATH_BAK);
    (void)rename(RANK_PATH, RANK_PATH_BAK);
    (void)rename(RANK_PATH_TMP, RANK_PATH);
    nt3ds_store_commit();
}

/* The nickname is the console's user name (CFG block 0xA0000), cleaned for the ranking. */
static void rank_read_console_name(void)
{
    u16 raw[0x1C / 2];
    memset(raw, 0, sizeof(raw));
    if (R_SUCCEEDED(cfguInit())) {
        if (R_FAILED(CFGU_GetConfigInfoBlk2(0x1C, 0x000A0000, raw))) memset(raw, 0, sizeof(raw));
        cfguExit();
    }
    nt_rank_clean_name(raw, 10u, g_rank_save.uid, g_rank_name);
}

static void rank_ensure_loaded(void)
{
    if (g_rank_loaded) return;
    g_rank_loaded = true;
    nt_rank_save_default(&g_rank_save);
    if (!rank_read(RANK_PATH)) (void)rank_read(RANK_PATH_BAK);
    if (!g_rank_save.uid[0]) {
        const u64 t = svcGetSystemTick();
        nt_rank_make_uid(g_rank_save.uid, (uint32_t)t, (uint32_t)(t >> 32) ^ (uint32_t)osGetTime());
        rank_write();
    }
    rank_read_console_name();
}

static void rank_restore_loadout(void)
{
    if (!g_rank_loadout_saved) return;
    g_loadout_crown = g_rank_prev_crown;
    g_loadout_weapon = g_rank_prev_weapon;
    g_rank_loadout_saved = false;
}

/* A finished daily/weekly run waits in the save file until the server has it. */
static void rank_record_run(bool won, bool died)
{
    NtRankResult r;
    if (!g_rank_run || g_debug_run_mode || !(won || died)) return;
    memset(&r, 0, sizeof(r));
    r.pending = 1u;
    r.kind = (uint8_t)g_rank_kind;
    r.race = g_run.race;
    r.skin = g_run_skin;
    r.area = (uint8_t)current_area_id();
    r.subarea = (uint8_t)g_subarea;
    r.loops = g_loops;
    r.kills = g_game.enemies_killed;
    r.has_extra = true;
    {
        const NtWeaponData *first = nt_game_current_weapon(&g_game), *second = nt_game_secondary_weapon(&g_game);
        unsigned id;
        r.weps[0] = first ? first->id : 0u;
        r.weps[1] = second ? second->id : 0u;
        for (id = 1u; id <= NT_MUTATION_COUNT; ++id)
            if (nt_game_has_mutation(&g_game, (uint8_t)id)) r.muts |= 1u << (id - 1u);
    }
    r.ultra = g_game.players[0].ultra_id_hook;
    r.crown = g_game.players[0].crown_id;
    r.seconds = g_game.play_ticks / 30u;
    snprintf(r.period, sizeof(r.period), "%s", g_rank_period);
    if (g_rank_kind == NT_RANK_WEEKLY) {
        if (r.kills <= g_rank_save.weekly_best && strcmp(g_rank_save.weekly_period, r.period) == 0) return;
        g_rank_save.weekly_best = r.kills;
    }
    g_rank_save.pending = r;
    g_rank_next_try_ms = 0u;
    rank_write();
}

static void rank_mark_started(void)
{
    if (!g_rank_run || g_debug_run_mode) return;
    if (g_rank_kind == NT_RANK_WEEKLY && strcmp(g_rank_save.weekly_period, g_rank_period) != 0)
        g_rank_save.weekly_best = 0u;
    nt_rank_mark_played(&g_rank_save, g_rank_kind, g_rank_period);
    rank_write();
}

/* English names for the Discord message, resolved when sending (the save keeps only ids). */
static void rank_labels(const NtRankResult *run, NtRankLabels *out)
{
    unsigned i, id;
    memset(out, 0, sizeof(*out));
    for (i = 0u; i < 2u; ++i) {
        const NtWeaponData *weapon = run->weps[i] ? nt_weapon_by_id(run->weps[i]) : NULL;
        if (weapon && weapon->id == run->weps[i]) out->weps[i] = weapon->name;
    }
    for (id = 1u; id <= NT_MUTATION_COUNT; ++id) {
        const NtMutationData *mutation = run->muts & (1u << (id - 1u)) ? nt_mutation_by_id((uint8_t)id) : NULL;
        if (mutation) out->muts[out->mut_count++] = mutation->name_en;
    }
    if (run->ultra) {
        const NtUltraData *ultra = nt_ultra_find(run->race, run->ultra);
        if (ultra) out->muts[out->mut_count++] = ultra->name_en;
    }
    if (run->crown > (uint8_t)NT_CROWN_NONE) {
        const NtCrownData *crown = nt_crown_by_id(run->crown);
        if (crown) out->crown = crown->name_en;
    }
}

static void rank_pump_send(void)
{
    const NtNetState st = nt3ds_net_state();
    if (g_rank_sending) {
        if (st == NT_NET_DONE) {
            g_rank_save.pending.pending = 0u;
            rank_write();
            nt3ds_net_release();
            g_rank_sending = false;
        } else if (st == NT_NET_FAILED) {
            const unsigned status = nt3ds_net_status();
            if (status >= 400u && status < 500u) { /* the server refused it for good (already sent, old period) */
                g_rank_save.pending.pending = 0u;
                rank_write();
            } else {
                g_rank_next_try_ms = osGetTime() + RANK_RETRY_MS;
            }
            nt3ds_net_release();
            g_rank_sending = false;
        }
        return;
    }
    if (g_rank_save.pending.pending && st == NT_NET_IDLE && osGetTime() >= g_rank_next_try_ms &&
        (g_rk.phase == RK_OFF || g_rk.phase == RK_ERROR || g_rk.phase == RK_BOARD)) {
        static char body[1536]; /* the server takes up to 2048 */
        NtRankLabels labels;
        rank_labels(&g_rank_save.pending, &labels);
        if (!nt_rank_build_submit(body, sizeof(body), &g_rank_save, g_rank_name, &g_rank_save.pending, &labels) ||
            !nt3ds_net_init() || !nt3ds_net_post("/v1/submit", body))
            g_rank_next_try_ms = osGetTime() + RANK_RETRY_MS;
        else g_rank_sending = true;
    }
}

static void rank_fail(const char *message)
{
    g_rk.phase = RK_ERROR;
    g_rk.error = message;
}

static bool rank_screen_active(void)
{
    return g_rk.phase != RK_OFF;
}

static void rank_close(void)
{
    rank_restore_loadout();
    if (g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD) nt3ds_net_cancel();
    g_rk.phase = RK_OFF;
    g_rk.issued = false;
    g_mode_menu = true;
}

static void rank_fetch_board(unsigned offset)
{
    g_rk.offset = offset;
    snprintf(g_rk.path, sizeof(g_rk.path), "/v1/board?kind=%s&offset=%u&limit=%u&uid=%s",
        g_rk.kind == NT_RANK_DAILY ? "daily" : "weekly", offset, (unsigned)NT_RANK_PAGE_ROWS, g_rank_save.uid);
    g_rk.phase = RK_FETCH_BOARD;
    g_rk.issued = false;
    g_rk.started_ms = osGetTime();
}

static void rank_begin(NtRankKind kind, bool board_only)
{
    rank_ensure_loaded();
    memset(&g_rk, 0, sizeof(g_rk));
    g_rk.kind = kind;
    g_rk.board_only = board_only;
    if (!nt3ds_net_init()) { rank_fail(rk_t("NO CONNECTION", "SIN CONEXION")); return; }
    snprintf(g_rk.path, sizeof(g_rk.path), "%s", kind == NT_RANK_DAILY ? "/v1/daily" : "/v1/weekly");
    g_rk.phase = RK_FETCH_INFO;
    g_rk.started_ms = osGetTime();
}

/* The server answered with the period's seed (and the weekly loadout). */
static void rank_info_ready(void)
{
    const NtRankInfo *info = &g_rk.info;
    if (g_rk.board_only || !nt_rank_can_play(&g_rank_save, g_rk.kind, info->period)) { /* played already, or a run just ended */
        g_rk.tab = 0u;
        rank_fetch_board(0u);
        return;
    }
    g_rank_run = true;
    g_rank_kind = g_rk.kind;
    g_rank_seed = info->seed;
    snprintf(g_rank_period, sizeof(g_rank_period), "%s", info->period);
    g_rk.phase = RK_OFF;
    g_rk.issued = false;
    if (g_rank_kind == NT_RANK_DAILY) {
        g_char_select_mode = true;
        enter_char_select();
        /* scrCampfireMenuCreate in a daily: the mutant's own weapon and no crown; only the skin is yours. */
        g_rank_prev_crown = g_loadout_crown;
        g_rank_prev_weapon = g_loadout_weapon;
        g_rank_loadout_saved = true;
        g_loadout_crown = (uint8_t)NT_CROWN_NONE;
        g_loadout_weapon = 0u;
        g_loadout_open = false;
        return;
    }
    { /* weekly: scrMenuPrepareWeeklyLoadout, the run starts with what the server assigned */
        unsigned race = info->race >= 1 && info->race <= 12 ? (unsigned)info->race : 1u, i;
        unsigned weapon = 0u;
        const unsigned crown = info->crown >= (int32_t)NT_CROWN_NONE && info->crown < (int32_t)NT_CROWN_COUNT ?
            (unsigned)info->crown : (unsigned)NT_CROWN_NONE;
        for (i = 0u; i < nt_playable_character_count; ++i)
            if (nt_playable_characters[i].race_id == race) g_selected_char_index = i;
        if (info->weapon > 0) {
            const NtWeaponData *w = nt_weapon_by_id((uint16_t)info->weapon);
            if (w && w->implemented && !w->is_golden) weapon = (unsigned)info->weapon;
        }
        if (!weapon) { /* scrWeeklyWeaponDecide: a seeded pick of an ordinary weapon */
            uint32_t s = info->seed;
            for (i = 0u; i < 1000u && !weapon; ++i) {
                const NtWeaponData *w;
                s = s * 1103515245u + 12345u;
                w = nt_weapon_by_id((uint16_t)(1u + (s >> 8) % 127u));
                if (w && w->implemented && !w->is_golden) weapon = w->id;
            }
            if (!weapon) weapon = 1u;
        }
        g_rank_prev_crown = g_loadout_crown;
        g_rank_prev_weapon = g_loadout_weapon;
        g_rank_loadout_saved = true;
        g_loadout_crown = (uint8_t)crown;
        g_loadout_weapon = 0u;
        g_rank_skin = info->skin == 1 ? 1u : 0u;
        g_rank_weekly_weapon = (uint16_t)weapon;
        { /* the campfire with the week's mutant: nothing to change, only to confirm */
            const unsigned index = g_selected_char_index;
            g_char_select_mode = true;
            enter_char_select(); /* apply_loadout() runs in there: the week's values go in after */
            g_selected_char_index = index;
            g_loadout_crown = (uint8_t)crown;
            g_loadout_weapon = 0u;
            g_skin[race - 1u] = (uint8_t)g_rank_skin;
            nt_camp_focus(&g_camp, index);
        }
    }
}

/* Asks once per start whether a newer version is published. No network: no notice. */
static void version_check_step(void)
{
    static bool asked;
    NtNetState st;
    if (!asked) {
        asked = true;
        g_version_pending = nt3ds_net_init() && nt3ds_net_get("/v1/version");
    }
    if (!g_version_pending) return;
    st = nt3ds_net_state();
    if (st != NT_NET_DONE && st != NT_NET_FAILED) return;
    if (st == NT_NET_DONE) {
        int32_t latest = 0;
        if (nt_rank_json_int(nt3ds_net_body(), "latest", &latest) && latest > NT_VERSION_CODE &&
            !nt_rank_json_str(nt3ds_net_body(), "name", g_version_latest, sizeof(g_version_latest)))
            g_version_latest[0] = 0;
    }
    nt3ds_net_release();
    g_version_pending = false;
}

static void rank_step(void)
{
    NtNetState st;
    if (!g_rank_loaded) return;
    rank_pump_send();
    if (!g_rank_sending && !g_version_pending && !((g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD) && g_rk.issued)) {
        st = nt3ds_net_state(); /* an abandoned request finishing: free the slot */
        if (st == NT_NET_DONE || st == NT_NET_FAILED) nt3ds_net_release();
    }
    if (g_rk.phase != RK_FETCH_INFO && g_rk.phase != RK_FETCH_BOARD) return;
    if (!g_rk.issued) {
        if (!g_rank_sending && nt3ds_net_state() == NT_NET_IDLE && nt3ds_net_get(g_rk.path)) {
            g_rk.issued = true;
            g_rk.started_ms = osGetTime();
        } else if (osGetTime() - g_rk.started_ms > RANK_TIMEOUT_MS) {
            rank_fail(rk_t("NO CONNECTION", "SIN CONEXION"));
        }
        return;
    }
    st = nt3ds_net_state();
    if (st == NT_NET_DONE) {
        bool ok;
        if (g_rk.phase == RK_FETCH_INFO) {
            ok = nt_rank_parse_info(nt3ds_net_body(), &g_rk.info);
            g_rk.info_ms = osGetTime();
        } else {
            ok = nt_rank_parse_board(nt3ds_net_body(), &g_rk.board);
        }
        nt3ds_net_release();
        g_rk.issued = false;
        if (!ok) rank_fail(rk_t("BAD REPLY", "RESPUESTA NO VALIDA"));
        else if (g_rk.phase == RK_FETCH_INFO) rank_info_ready();
        else g_rk.phase = RK_BOARD;
    } else if (st == NT_NET_FAILED) {
        nt3ds_net_release();
        g_rk.issued = false;
        rank_fail(rk_t("NO CONNECTION", "SIN CONEXION"));
    } else if (osGetTime() - g_rk.started_ms > RANK_TIMEOUT_MS) {
        nt3ds_net_cancel();
        g_rk.issued = false;
        rank_fail(rk_t("TIMED OUT", "TIEMPO AGOTADO"));
    }
}

static int32_t rank_seconds_left(void)
{
    const int32_t gone = (int32_t)((osGetTime() - g_rk.info_ms) / 1000u);
    return g_rk.info.seconds_left > gone ? g_rk.info.seconds_left - gone : 0;
}

static bool rank_weekly_locked(void)
{
    return g_rank_run && g_rank_kind == NT_RANK_WEEKLY && g_char_select_mode;
}

static bool rank_event_camp(void) { return g_rank_run && g_char_select_mode; }

static uint16_t rank_weekly_weapon(void) { return g_rank_weekly_weapon; }

/* Top screen of the weekly camp: the label and the time left, over the splash. */
static void draw_rank_weekly_top(void)
{
    char text[40], clock[16];
    const int32_t s = rank_seconds_left();
    draw_big_text(200.0f, 22.0f, rk_t("WEEKLY", "SEMANAL"), BIG_WHITE);
    snprintf(clock, sizeof(clock), "%02d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
    snprintf(text, sizeof(text), "%s %s", rk_t("TIME LEFT:", "TIEMPO RESTANTE:"), clock);
    draw_pause_line(floorf(396.0f - view_pad() - nt_font_measure_width(1.0f, text)), 4.0f, text, BIG_WHITE);
}

static void rank_input(u32 down, const touchPosition *touch)
{
    const float tx = (float)touch->px, ty = (float)touch->py;
    const bool tapped = (down & KEY_TOUCH) != 0;
    int action = -1; /* 0 previous, 1 next, 2 back, 3 tab left, 4 tab right */
    if (g_rk.phase == RK_FETCH_INFO || g_rk.phase == RK_FETCH_BOARD || g_rk.phase == RK_ERROR) {
        if (g_rk.phase == RK_FETCH_INFO) { /* cancel while waiting */
            if ((down & KEY_B) || tapped) { ui_sound(NT_SND_sndClick); rank_close(); }
        } else if ((down & (KEY_A | KEY_B)) || tapped) {
            ui_sound(NT_SND_sndClick);
            if (g_rk.phase == RK_ERROR && g_rk.board.count) g_rk.phase = RK_BOARD; /* stale page stays usable */
            else rank_close();
        }
        return;
    }
    if (g_rk.phase != RK_BOARD) return;
    if (down & KEY_B) action = 2;
    else if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) action = 3;
    else if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) action = 4;
    else if ((down & (KEY_DUP | KEY_CPAD_UP)) && g_rk.cursor > 0u) { --g_rk.cursor; ui_sound(NT_SND_sndHover); }
    else if ((down & (KEY_DDOWN | KEY_CPAD_DOWN)) && g_rk.cursor < 2u) { ++g_rk.cursor; ui_sound(NT_SND_sndHover); }
    else if (down & KEY_A) action = (int)g_rk.cursor;
    else if (tapped) {
        if (ty >= 116.0f && ty < 154.0f) action = 0;
        else if (ty >= 154.0f && ty < 192.0f) action = 1;
        else if (ty >= 192.0f) action = 2;
        else if (ty >= 48.0f && ty < 82.0f) action = tx < 160.0f ? 3 : 4;
    }
    if (action < 0) return;
    ui_sound(NT_SND_sndClick);
    if (action == 2) { rank_close(); return; }
    if (action == 0 && g_rk.board.offset >= NT_RANK_PAGE_ROWS) rank_fetch_board(g_rk.board.offset - NT_RANK_PAGE_ROWS);
    else if (action == 1 && g_rk.board.offset + g_rk.board.count < g_rk.board.total)
        rank_fetch_board(g_rk.board.offset + NT_RANK_PAGE_ROWS);
    else if (action == 3 || action == 4) {
        g_rk.tab ^= 1u;
        if (g_rk.tab == 0u) rank_fetch_board(0u);
        else if (g_rk.board.has_mine) rank_fetch_board(g_rk.board.my_rank > 5u ? g_rk.board.my_rank - 6u : 0u);
        else g_rk.tab = 0u;
    }
}

/* The list goes on the top screen; the title bars of the original go to the bottom one. */
static void render_rank_top(void)
{
    char text[64], zone[40];
    unsigned i;
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    if (g_rk.phase == RK_BOARD) { /* NEXT DAILY / TIME LEFT: the top right corner */
        char clock[16];
        const int32_t s = rank_seconds_left();
        snprintf(clock, sizeof(clock), "%02d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
        snprintf(text, sizeof(text), "%s %s", g_rk.kind == NT_RANK_DAILY ? rk_t("NEXT DAILY:", "PROXIMA DIARIA:") :
            rk_t("TIME LEFT:", "TIEMPO RESTANTE:"), clock);
        draw_pause_line(floorf(396.0f - view_pad() - nt_font_measure_width(1.0f, text)), 4.0f, text, BIG_GRAY);
    }
    if (g_rk.phase != RK_BOARD) {
        const char *msg = g_rk.phase == RK_ERROR ? g_rk.error : rk_t("CONNECTING...", "CONECTANDO...");
        draw_big_text(200.0f, 112.0f, msg ? msg : "", BIG_WHITE);
        return;
    }
    if (!g_rk.board.count) {
        draw_big_text(200.0f, 112.0f, rk_t("NO RUNS YET", "AUN NO HAY PARTIDAS"), BIG_WHITE);
        return;
    }
    for (i = 0u; i < g_rk.board.count; ++i) {
        const NtRankRow *row = &g_rk.board.rows[i];
        const unsigned rank = g_rk.board.offset + i + 1u;
        const bool mine = g_rk.board.has_mine && rank == g_rk.board.my_rank;
        const u32 ink = mine ? BIG_WHITE : BIG_GRAY;
        const float y = 26.0f + (float)i * 20.0f; /* below the countdown in the corner */
        if (mine) draw_ui_sprite(UI_SPLAT, 200.0f, y + 7.0f, 0.93f, 1.0f);
        snprintf(text, sizeof(text), "%u.", rank);
        const float in = view_pad() * 0.4f; /* rank and name move inside the 4:3 view */
        draw_pause_line(46.0f + in - nt_font_measure_width(1.0f, text), y, text, ink);
        draw_pause_line(54.0f + in, y, row->name, ink);
        draw_ui_sprite(UI_KILLS, 206.0f, y + 6.0f, 0.95f, 1.0f);
        snprintf(text, sizeof(text), "%u", (unsigned)row->kills);
        draw_pause_line(218.0f, y, text, ink);
        if (row->race >= 1u && row->race <= 12u)
            draw_ui_sprite((row->skin ? UI_MAP_ICON_B : UI_MAP_ICON) + row->race - 1u, 286.0f, y + 6.0f, 0.95f, 1.0f);
        nt_area_map_name(row->area, row->subarea, row->loops, zone, sizeof(zone));
        draw_pause_line(302.0f, y, zone, ink);
    }
}

static void render_rank_bottom(void)
{
    const bool daily = g_rk.kind == NT_RANK_DAILY;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (g_rk.phase != RK_BOARD) {
        draw_big_text(160.0f, 200.0f, g_rk.phase == RK_FETCH_INFO ? rk_t("CANCEL", "CANCELAR") : rk_t("BACK", "VOLVER"),
            BIG_WHITE);
        return;
    }
    draw_big_text(160.0f, 24.0f, daily ? rk_t("DAILY", "DIARIA") : rk_t("WEEKLY", "SEMANAL"), BIG_WHITE);
    draw_pause_line(56.0f, 58.0f, "<", BIG_GRAY);
    draw_pause_line(258.0f, 58.0f, ">", BIG_GRAY);
    draw_big_text(160.0f, 66.0f, g_rk.tab ? "GLOBAL" : "TOP", BIG_WHITE);
    draw_big_text(160.0f, 135.0f, rk_t("PREVIOUS", "ANTERIOR"),
        g_rk.board.offset < NT_RANK_PAGE_ROWS ? BIG_DARK : g_rk.cursor == 0u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 173.0f, rk_t("NEXT", "SIGUIENTE"),
        g_rk.board.offset + g_rk.board.count >= g_rk.board.total ? BIG_DARK : g_rk.cursor == 1u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 211.0f, rk_t("BACK", "VOLVER"), g_rk.cursor == 2u ? BIG_WHITE : BIG_GRAY);
}
