/* A co-op game in progress: reload, resync, alerts and shared choices. Part of main.c: it is included from there and is not compiled on its own. */

/* Co-op level-up screens. The simulation is paused while one is open, so the choice cannot travel with the inputs:
   whoever may choose (the host for mutations and crowns, the owner of the screen for ultras) applies it and sends
   'N','P',serial,index; the other console applies it to the same paused state. Every applied choice counts one serial,
   so a repeated packet is ignored. */
static bool coop_may_choose(void)
{
    if (!g_coop_link) return true;
    if (g_game.ultra_screen_active)
        return nt_game_selection_owner(&g_game) == (g_coop_role == NT_COOP_ROLE_HOST ? 0u : 1u);
    return g_coop_role == NT_COOP_ROLE_HOST;
}

/* Both consoles go to the level the snapshot names, with the lockstep started over. */
static void coop_reload(const NtSyncPlace *place, uint8_t epoch)
{
    const int from = current_area_id();
    size_t i;
    for (i = 0u; i < g_area_id_count; ++i)
        if (g_area_ids[i] == (int)place->area) { g_area_index = (int)i; break; }
    g_subarea = place->subarea;
    g_loops = place->loops;
    g_seed = place->seed;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = from != current_area_id();
    g_transition_stage = 0u;
    g_transition_from = from;
    g_transition_to = current_area_id();
    stop_boss_intro();
    nt_coop_restart(&g_coop, epoch);
    g_coop_sel_serial = g_coop_sel_has = 0u;
    g_mutation_cursor = 0u;
    g_logic_accum_ticks = 0;
    ++g_coop_resyncs;
    g_coop_resync_ms = osGetTime();
    {
        FILE *log = fopen(NT3DS_LOG, "a");
        if (log) {
            fprintf(log, "coop-resync: %u role=%u area=%u subarea=%u\n", g_coop_resyncs, (unsigned)g_coop.role,
                (unsigned)place->area, (unsigned)place->subarea);
            fclose(log);
        }
    }
}

/* Host only: photographs its run, rebuilds it from the photograph and sends it to the guest. */
static bool coop_host_resync(void)
{
    static uint8_t snap[NT_GAME_SYNC_BYTES];
    const uint8_t epoch = (uint8_t)(g_coop.epoch + 1u);
    NtSyncPlace place;
    place.seed = next_random_seed();
    place.area = (uint16_t)current_area_id();
    place.subarea = (uint8_t)g_subarea;
    place.loops = (uint16_t)g_loops;
    if (nt_game_sync_capture(&g_game, &place, snap) != NT_GAME_SYNC_USED) return false;
    g_coop_sync_packet[0] = 'N';
    g_coop_sync_packet[1] = 'Y';
    g_coop_sync_packet[2] = epoch;
    memcpy(g_coop_sync_packet + 3, snap, NT_GAME_SYNC_USED);
    if (!nt_game_sync_apply(&g_game, snap, NT_GAME_SYNC_USED, &place)) return false;
    coop_reload(&place, epoch);
    g_coop_sync_size = sizeof(g_coop_sync_packet);
    g_coop_sync_waiting = true;
    (void)nt_link_send(g_coop_sync_packet, g_coop_sync_size);
    return true;
}

/* RETRY in co-op: the same two players and room settings, a new seed, the lockstep started over. */
static void coop_new_run(uint32_t seed, uint8_t epoch)
{
    g_coop_hello.seed = seed;
    nt_coop_restart(&g_coop, epoch);
    g_coop_sel_serial = g_coop_sel_has = 0u;
    g_mutation_cursor = 0u;
    g_logic_accum_ticks = 0;
    g_coop_resyncs = 0u;
    g_coop_retry_asked = false;
    g_death_ticks = 0u;
    g_death_cursor = 0u;
    g_paused = false;
    stop_boss_intro();
    start_run(g_coop_hello.host_race);
}

/* Host only: it picks the seed and tells the guest until the guest answers. */
static void coop_host_new_run(void)
{
    const uint32_t seed = next_random_seed();
    const uint8_t epoch = (uint8_t)(g_coop.epoch + 1u);
    uint8_t *p = g_coop_sync_packet;
    unsigned i;
    p[0] = 'N';
    p[1] = 'G';
    p[2] = epoch;
    for (i = 0u; i < 4u; ++i) p[3u + i] = (uint8_t)(seed >> (8u * i));
    g_coop_sync_size = 7u;
    g_coop_sync_waiting = true;
    (void)nt_link_send(p, g_coop_sync_size);
    coop_new_run(seed, epoch);
}

static void coop_pump_run(void)
{
    uint8_t pk[NT_COOP_PACKET_MAX];
    size_t pn;
    static u64 view_sent_ms; /* once a second: the host may change it from the pause, and packets get lost */
    if (osGetTime() - view_sent_ms >= 1000u) { view_sent_ms = osGetTime(); coop_send_view(); }
    while ((pn = nt_link_recv(pk, sizeof(pk))) > 0u) {
        g_coop_heard_ms = osGetTime();
        if (pn == 2u && pk[0] == 'N' && pk[1] == 'B') { g_coop_bye = true; continue; }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'K') { g_coop_partner_color = pk[2]; continue; }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'V') {
            if (g_coop_role == NT_COOP_ROLE_GUEST) g_coop_host_aspect = pk[2] ? 1u : 0u;
            continue;
        }
        if (pn == 8u && pk[0] == 'N' && pk[1] == 'X') {
            g_coop_aim_shown = pk[2];
            g_coop_aim_shape = pk[3];
            g_coop_aim_x = (int16_t)(uint16_t)(pk[4] | ((unsigned)pk[5] << 8));
            g_coop_aim_y = (int16_t)(uint16_t)(pk[6] | ((unsigned)pk[7] << 8));
            g_coop_aim_ms = osGetTime();
            continue;
        }
        if (pn == 4u && pk[0] == 'N' && pk[1] == 'P') {
            if (pk[2] == g_coop_sel_serial) { g_coop_sel_has = 1u; g_coop_sel_idx = pk[3]; }
            continue;
        }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'R') { /* the guest saw the runs differ */
            if (g_coop_role == NT_COOP_ROLE_HOST && pk[2] == g_coop.epoch) g_coop.desynced = 1u;
            continue;
        }
        if (pn == 3u + NT_GAME_SYNC_USED && pk[0] == 'N' && pk[1] == 'Y') {
            NtSyncPlace place;
            if (g_coop_role == NT_COOP_ROLE_GUEST && pk[2] == (uint8_t)(g_coop.epoch + 1u) &&
                nt_game_sync_apply(&g_game, pk + 3, NT_GAME_SYNC_USED, &place))
                coop_reload(&place, pk[2]);
            continue;
        }
        if (pn == 3u && pk[0] == 'N' && pk[1] == 'T') { /* the guest wants to retry */
            if (g_coop_role == NT_COOP_ROLE_HOST && pk[2] == g_coop.epoch) g_coop_retry_asked = true;
            continue;
        }
        if (pn == 7u && pk[0] == 'N' && pk[1] == 'G') {
            if (g_coop_role == NT_COOP_ROLE_GUEST && pk[2] == (uint8_t)(g_coop.epoch + 1u))
                coop_new_run((uint32_t)pk[3] | ((uint32_t)pk[4] << 8) | ((uint32_t)pk[5] << 16) |
                    ((uint32_t)pk[6] << 24), pk[2]);
            continue;
        }
        if (pn == 4u && pk[0] == 'N' && pk[1] == 'M') { /* where the chooser's cursor is */
            if (!coop_may_choose() && pk[2] == g_coop_sel_serial) g_mutation_cursor = pk[3];
            continue;
        }
        if (nt_coop_receive(&g_coop, pk, pn)) g_coop_sync_waiting = false;
    }
}

#define COOP_LOST_MS 25000u /* longer than the relay's 20 s to reconnect */

/* Every frame of a co-op run, paused or not: keeps the link alive and ends the run, saying why, when the other
   player is gone. */
static void coop_watch(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    const char *why = NULL;
    NtUdsState state;
    if (!g_coop_link || !g_start_mode_confirmed) return;
    coop_pump_run();
    /* both pressed pause on the same frame: the host's stays */
    if (g_paused && g_coop.peer_paused && g_coop_role == NT_COOP_ROLE_GUEST) g_paused = false;
    g_coop.local_paused = g_paused ? 1u : 0u;
    if (++g_coop_keepalive >= 6u) { /* also while nobody steps: pause, level-up screen, waiting */
        coop_send_color();
        uint8_t pk[NT_COOP_PACKET_MAX];
        const size_t pn = nt_coop_make_packet(&g_coop, pk);
        g_coop_keepalive = 0u;
        if (pn) (void)nt_link_send(pk, pn);
    }
    if ((g_game.mutation_screen_active || g_game.crown_screen_active) && coop_may_choose() &&
        (g_mutation_cursor != g_coop_cursor_sent || ++g_coop_cursor_frames >= 10u)) {
        const uint8_t msg[4] = {'N', 'M', g_coop_sel_serial, (uint8_t)g_mutation_cursor};
        (void)nt_link_send(msg, sizeof(msg));
        g_coop_cursor_sent = g_mutation_cursor;
        g_coop_cursor_frames = 0u;
    }
    ++g_coop_sync_frames;
    if (g_coop_sync_waiting && g_coop_sync_frames % 6u == 0u)
        (void)nt_link_send(g_coop_sync_packet, g_coop_sync_size);
    if (g_coop_retry_asked && g_game.game_over) coop_host_new_run();
    if (g_coop.desynced && g_coop_resyncs < COOP_MAX_RESYNCS && !g_game.game_over) {
        if (g_coop_role == NT_COOP_ROLE_HOST) (void)coop_host_resync();
        else if (g_coop_sync_frames % 6u == 0u) { /* the host answers with its snapshot */
            const uint8_t ask[3] = {'N', 'R', g_coop.epoch};
            (void)nt_link_send(ask, sizeof(ask));
        }
    } else if (g_coop.desynced && !g_game.game_over) { /* on the death screen it no longer matters */
        why = en ? "THE GAMES GOT OUT OF SYNC" : "LAS PARTIDAS SE DESINCRONIZARON";
    }
    state = nt_link_poll();
    if (why) { /* out of sync for good */
    } else if (g_coop_bye) why = en ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SALIO";
    else if (state == NT_UDS_ERROR || (!g_coop_online && state != NT_UDS_CONNECTED) ||
             osGetTime() - g_coop_heard_ms > COOP_LOST_MS)
        why = g_coop_role == NT_COOP_ROLE_HOST ? (en ? "CONNECTION TO THE GUEST LOST" : "SE PERDIO LA CONEXION CON EL INVITADO") :
            (en ? "CONNECTION TO THE HOST LOST" : "SE PERDIO LA CONEXION CON EL ANFITRION");
    if (!why) return;
    {
        FILE *log = fopen(NT3DS_LOG, "a");
        if (log) {
            fprintf(log, "coop-end: %s role=%u tick=%lu %s\n", why, (unsigned)g_coop.role, (unsigned long)g_coop.tick,
                g_coop_online ? nt_link_trace() : "local");
            fclose(log);
        }
    }
    coop_end();
    g_paused = false;
    g_start_mode_confirmed = false;
    g_start_mode_cursor = 0u;
    nt_game_clear_transients(&g_game);
    g_coop_alert = why;
}

/* A notice drawn over everything: without the depth test the box cannot bury its own text. */
static void draw_banner(float width, float y, const char *text)
{
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C2D_DrawRectSolid(10.0f, y, 0.99f, width - 20.0f, 28.0f, C2D_Color32(0, 0, 0, 235));
    (void)draw_centered_text(width * 0.5f, y + 9.0f, text, width - 30.0f, C2D_Color32(255, 230, 140, 255));
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

/* Top screen: the disconnect screen, that the other player paused, or that we are waiting for them. */
static void draw_coop_alert(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    draw_tutorial();
    if (g_coop_link && g_start_mode_confirmed) {
        if (g_coop.desynced || (g_coop_resyncs && osGetTime() - g_coop_resync_ms < 2500u))
            draw_banner(400.0f, 172.0f, en ? "RESYNCING..." : "RESINCRONIZANDO...");
        else if (g_coop.peer_paused && !g_paused)
            draw_banner(400.0f, 172.0f, en ? "THE OTHER PLAYER PAUSED" : "EL OTRO JUGADOR PAUSO");
        else if (osGetTime() - g_coop_heard_ms > 1500u)
            draw_banner(400.0f, 172.0f, en ? "WAITING FOR THE OTHER PLAYER..." : "ESPERANDO AL OTRO JUGADOR...");
    } else if (g_coop_alert) {
        C2D_Flush();
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        C2D_DrawRectSolid(0.0f, 0.0f, 0.99f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 245));
        (void)draw_centered_text(200.0f, 80.0f, en ? "DISCONNECTED" : "DESCONECTADO", 380.0f,
            C2D_Color32(255, 90, 90, 255));
        (void)draw_centered_text(200.0f, 112.0f, g_coop_alert, 380.0f, C2D_Color32(255, 255, 255, 255));
        (void)draw_centered_text(200.0f, 160.0f, en ? "PRESS A" : "PULSA A", 380.0f, C2D_Color32(170, 170, 170, 255));
        C2D_Flush();
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    }
}

static void coop_apply_received_choice(void)
{
    if (!g_coop_sel_has || coop_may_choose()) return;
    if (g_game.crown_screen_active) (void)nt_game_select_crown_offer(&g_game, g_coop_sel_idx);
    else if (g_game.mutation_screen_active) (void)nt_game_select_mutation_offer(&g_game, g_coop_sel_idx);
    else return; /* the screen has not opened here yet: keep it for then */
    g_coop_sel_has = 0u;
    ++g_coop_sel_serial;
}

static void coop_choose(bool crown, uint8_t index)
{
    bool done;
    if (!coop_may_choose()) return;
    done = crown ? nt_game_select_crown_offer(&g_game, index) : nt_game_select_mutation_offer(&g_game, index);
    if (done && g_coop_link) {
        const uint8_t msg[4] = {'N', 'P', g_coop_sel_serial, index};
        (void)nt_link_send(msg, sizeof(msg));
        (void)nt_link_send(msg, sizeof(msg)); /* twice: the other console waits for it */
        ++g_coop_sel_serial;
    }
}
