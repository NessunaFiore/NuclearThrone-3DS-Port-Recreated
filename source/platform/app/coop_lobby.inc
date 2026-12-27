/* Co-op lobby, rooms and lockstep control messages.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* ---- Hito 12: co-op menu and lobby ----
   Flow: CO-OP -> LOCAL -> CREATE (room settings, then the room waits with no campfire) or JOIN (a list of rooms, each
   named after its host). Only when both consoles are connected do both open the campfire, each picks its own mutant,
   and the host starts the run. Packets (all on the one UDS channel):
     guest -> host  'N','J',0,0          intro: asks for the room settings
     host  -> guest 'N','C',ultra        room settings
     guest -> host  'N','J',race,skin    the guest's mutant
     host  -> guest 'N','X',host_race    refused: that mutant is the host's
     host  -> guest NtCoopHello          the run starts */
static void coop_reset_picks(void)
{
    g_coop_locked = false;
    g_coop_partner_locked = false;
    g_coop_partner_race = 0u;
    g_coop_locked_race = 0u;
}

#define COOP_LOBBY_LOST_MS 8000u /* in the campfire the other console sends its selection five times a second */

static u64 g_coop_lobby_heard_ms; /* last selection heard from the other console; 0 = none yet */

/* Tells the other console at once, instead of leaving it waiting. The pause lets the packets leave first. */
static void coop_say_bye(void)
{
    const uint8_t bye[2] = { 'N', 'B' };
    unsigned i;
    for (i = 0u; i < 3u; ++i) (void)nt_link_send(bye, sizeof(bye));
    svcSleepThread(50000000LL);
}

static void coop_end(void)
{
    if (g_coop_link) coop_say_bye();
    nt_link_stop();
    g_coop_connecting = g_coop_scanning = false;
    g_coop_link = false;
    g_coop_menu = COOP_OFF;
    g_coop_pending = false;
    coop_reset_picks();
}

/* Back to the CREATE/JOIN list, with an optional note. */
static void coop_cancel(const char *note)
{
    if (g_coop_pending) coop_say_bye(); /* left from the lobby or the campfire */
    nt_link_stop();
    g_coop_connecting = g_coop_scanning = false;
    g_coop_link = false;
    g_coop_pending = false;
    coop_reset_picks();
    if (g_char_select_mode) {
        g_char_select_mode = false;
        leave_char_select();
        rank_restore_loadout();
    }
    g_coop_menu = COOP_ROLE;
    g_coop_row = 0u;
    g_coop_note = note;
}

static const char *coop_player_name(void)
{
    if (!g_rank_name[0]) rank_read_console_name();
    return g_rank_name[0] ? g_rank_name : "PLAYER";
}

static unsigned coop_role_rows(void) { return g_coop_online ? 3u : 2u; } /* online adds JOIN BY CODE */
static unsigned coop_config_rows(void) { return g_coop_online ? 3u : 2u; } /* online adds public/private */

static void render_coop_bottom(void)
{
    const bool english = g_language != NT_LANGUAGE_ES;
    const u32 white = C2D_Color32(230, 240, 250, 255);
    const u32 gray = C2D_Color32(160, 170, 180, 255);
    unsigned i;
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (g_coop_connecting) {
        (void)draw_centered_text(160.0f, 110.0f, english ? "CONNECTING..." : "CONECTANDO...", 300.0f, white);
        (void)draw_centered_text(160.0f, 150.0f, english ? "B: CANCEL" : "B: CANCELAR", 300.0f, gray);
    } else if (g_coop_menu == COOP_MODE || g_coop_menu == COOP_ROLE) {
        const char *modes[2] = {"LOCAL", "ONLINE"};
        const char *roles[3] = {english ? "CREATE" : "CREAR", english ? "JOIN" : "UNIRSE", english ? "CODE" : "CODIGO"};
        const char *const *names = g_coop_menu == COOP_MODE ? modes : roles;
        const unsigned count = g_coop_menu == COOP_MODE ? 2u : coop_role_rows();
        draw_menu_splat(160.0f, MODE_ROW_Y + (float)g_coop_row * MODE_ROW_H);
        for (i = 0u; i < count; ++i)
            draw_big_text(160.0f, MODE_ROW_Y + (float)i * MODE_ROW_H - (i == g_coop_row ? 2.0f : 0.0f),
                names[i], i == g_coop_row ? BIG_WHITE : BIG_GRAY);
        if (g_coop_note)
            (void)draw_centered_text(160.0f, 196.0f, g_coop_note, 300.0f, C2D_Color32(255, 150, 120, 255));
        if (g_coop_menu == COOP_ROLE && g_coop_online) { /* what leaves this console */
            (void)draw_centered_text(160.0f, 210.0f, english ? "OTHERS SEE YOUR CONSOLE NAME" : "OTROS VEN EL NOMBRE DE TU CONSOLA", 310.0f, gray);
            (void)draw_centered_text(160.0f, 224.0f, english ? "THE CONNECTION IS NOT ENCRYPTED" : "LA CONEXION NO VA CIFRADA", 310.0f, gray);
        }
    } else if (g_coop_menu == COOP_CONFIG) {
        const char *rows[2] = {english ? "SHARED ULTRAS" : "ULTRAS COMPARTIDAS",
                               english ? "INDIVIDUAL ULTRAS" : "ULTRAS INDIVIDUALES"};
        const char *visibility = g_coop_private ? (english ? "< PRIVATE ROOM >" : "< SALA PRIVADA >")
                                                : (english ? "< PUBLIC ROOM >" : "< SALA PUBLICA >");
        const char *about = g_coop_row == 0u ? (english ? "THE HOST PICKS THE ULTRA FOR BOTH" : "EL ANFITRION ELIGE LA ULTRA DE LOS DOS")
            : g_coop_row == 1u ? (english ? "EACH PLAYER PICKS THEIR OWN ULTRA" : "CADA JUGADOR ELIGE SU ULTRA")
            : g_coop_private ? (english ? "NOT LISTED: JOINED BY ITS CODE" : "NO SALE EN LA LISTA: SE ENTRA CON CODIGO")
                             : (english ? "LISTED FOR ANYONE TO JOIN" : "SALE EN LA LISTA PARA CUALQUIERA");
        (void)draw_centered_text(160.0f, 26.0f, english ? "ROOM SETTINGS" : "AJUSTES DE LA SALA", 300.0f, gray);
        draw_menu_splat(160.0f, 72.0f + (float)g_coop_row * 40.0f);
        for (i = 0u; i < coop_config_rows(); ++i)
            (void)draw_centered_text(160.0f, 64.0f + (float)i * 40.0f, i < 2u ? rows[i] : visibility, 300.0f,
                i == g_coop_row ? white : gray);
        (void)draw_centered_text(160.0f, 180.0f, about, 300.0f, gray);
        if (g_coop_note)
            (void)draw_centered_text(160.0f, 196.0f, g_coop_note, 300.0f, C2D_Color32(255, 150, 120, 255));
        (void)draw_centered_text(160.0f, 216.0f, g_coop_row == 2u ? (english ? "A: CHANGE   B: BACK" : "A: CAMBIAR   B: ATRAS")
                                                           : (english ? "A: CREATE   B: BACK" : "A: CREAR   B: ATRAS"), 300.0f, gray);
    } else if (g_coop_menu == COOP_ROOMS) {
        char head[48];
        if (g_coop_online && nt_link_list_ms())
            (void)snprintf(head, sizeof(head), "%s - %s %u MS", english ? "ROOMS" : "SALAS",
                english ? "YOUR PING" : "TU PING", nt_link_list_ms());
        else (void)snprintf(head, sizeof(head), "%s", english ? "ROOMS" : "SALAS");
        (void)draw_centered_text(160.0f, 14.0f, head, 300.0f, gray);
        if ((g_coop_scan_due || g_coop_scanning) && g_coop_room_count == 0u) {
            (void)draw_centered_text(160.0f, 100.0f, english ? "SEARCHING..." : "BUSCANDO...", 300.0f, white);
        } else if (g_coop_room_count == 0u) {
            (void)draw_centered_text(160.0f, 100.0f, english ? "NO ROOMS FOUND" : "NO HAY SALAS", 300.0f, white);
        } else {
            draw_menu_splat(160.0f, 48.0f + (float)g_coop_row * 30.0f);
            for (i = 0u; i < g_coop_room_count; ++i) {
                const float y = 36.0f + (float)i * 30.0f;
                (void)draw_centered_text(160.0f, y, g_coop_rooms[i].name, 280.0f, i == g_coop_row ? white : gray);
                if (g_coop_online && nt_link_room_ms(i) && nt_link_list_ms()) {
                    /* the delay between the two players: each one's way to the server */
                    const unsigned ms = nt_link_room_ms(i) + nt_link_list_ms();
                    char delay[16];
                    (void)snprintf(delay, sizeof(delay), "~%u MS", ms);
                    (void)draw_centered_text(160.0f, y + 12.0f, delay, 280.0f,
                        ms <= 150u ? C2D_Color32(120, 230, 130, 255) : ms <= 250u ? C2D_Color32(255, 220, 110, 255)
                                                                              : C2D_Color32(255, 120, 100, 255));
                }
            }
        }
        if (g_coop_note)
            (void)draw_centered_text(160.0f, 196.0f, g_coop_note, 300.0f, C2D_Color32(255, 150, 120, 255));
        (void)draw_centered_text(160.0f, 216.0f, english ? "A: JOIN   X: REFRESH   B: BACK" : "A: UNIRSE   X: BUSCAR   B: ATRAS",
            300.0f, gray);
    } else if (g_coop_menu == COOP_LOBBY || g_coop_menu == COOP_PICKED) {
        const bool host = g_coop_role == NT_COOP_ROLE_HOST;
        const char *line = g_coop_menu == COOP_PICKED ? (english ? "WAITING FOR THE OTHER PLAYER..." : "ESPERANDO AL OTRO JUGADOR...")
            : host ? (english ? "WAITING FOR PLAYER 2..." : "ESPERANDO AL JUGADOR 2...")
                   : (english ? "CONNECTING..." : "CONECTANDO...");
        (void)draw_centered_text(160.0f, 100.0f, line, 300.0f, white);
        if (host && g_coop_menu == COOP_LOBBY)
            (void)draw_centered_text(160.0f, 124.0f, coop_player_name(), 300.0f, gray);
        (void)draw_centered_text(160.0f, 150.0f, english ? "B: CANCEL" : "B: CANCELAR", 300.0f, gray);
        if (g_coop_online) {
            char text[48];
            if (host && g_coop_private && nt_link_code()[0]) {
                (void)snprintf(text, sizeof(text), "%s %s", english ? "CODE" : "CODIGO", nt_link_code());
                (void)draw_centered_text(160.0f, 60.0f, text, 300.0f, white);
            }
            if (nt_link_ping()) {
                (void)snprintf(text, sizeof(text), "PING %u MS", nt_link_ping());
                (void)draw_centered_text(160.0f, 180.0f, text, 300.0f, gray);
            }
        }
    }
}

/* Both consoles call this with g_coop_hello filled in; the run is the same on each. */
static void coop_begin_run(void)
{
    if (g_char_select_mode) {
        g_char_select_mode = false;
        leave_char_select();
    }
    g_coop_link = true;
    g_debug_run_mode = g_debug_map_mode = false; /* co-op is never a debug run, on either console */
    g_coop_bye = false;
    g_coop_heard_ms = osGetTime();
    g_coop_alert = NULL;
    nt_coop_init(&g_coop, g_coop_role);
    g_coop_sel_serial = 0u; g_coop_sel_has = 0u;
    g_coop_resyncs = 0u; g_coop_sync_waiting = false; g_coop_retry_asked = false;
    g_hard_pick = g_coop_hello.hard_mode != 0u;
    g_loadout_crown = g_coop_hello.loadout_crown;
    g_loadout_weapon = g_coop_hello.loadout_weapon;
    g_coop_menu = COOP_OFF;
    g_coop_pending = false;
    coop_reset_picks();
    g_start_mode_confirmed = true;
    g_paused = false;
    start_run(g_coop_hello.host_race);
}

static void coop_open_campfire(void)
{
    g_coop_menu = COOP_OFF;
    g_coop_note = NULL;
    g_char_select_mode = true;
    enter_char_select();
}

/* The host, once both players have locked their mutants: refuse a repeated one, else send the hello and start. */
static void coop_host_try_start(void)
{
    uint8_t buf[NT_COOP_PACKET_MAX];
    size_t n;
    if (!g_coop_locked || !g_coop_partner_locked) return;
    if (g_coop_partner_race == g_coop_my_race) {
        const uint8_t refuse[3] = {'N', 'X', g_coop_my_race};
        (void)nt_link_send(refuse, sizeof(refuse));
        g_coop_partner_locked = false;
        return;
    }
    memset(&g_coop_hello, 0, sizeof(g_coop_hello));
    g_coop_hello.seed = next_random_seed();
    g_coop_hello.host_race = g_coop_my_race;
    g_coop_hello.guest_race = g_coop_partner_race;
    g_coop_hello.host_skin = g_coop_my_skin;
    g_coop_hello.guest_skin = g_coop_partner_skin;
    g_coop_hello.hard_mode = g_hard_pick ? 1u : 0u;
    g_coop_hello.ultra_mode = g_coop_ultra;
    g_coop_hello.loadout_crown = g_loadout_crown;
    g_coop_hello.loadout_weapon = g_loadout_weapon;
    n = nt_coop_hello_encode(&g_coop_hello, buf);
    (void)nt_link_send(buf, n);
    (void)nt_link_send(buf, n); /* twice: a lost hello would leave the guest waiting */
    coop_begin_run();
}

/* The system keyboard, for a room code. True if the player typed one. */
static bool coop_ask_code(char *out, size_t size)
{
    SwkbdState keyboard;
    swkbdInit(&keyboard, SWKBD_TYPE_QWERTY, 2, 6);
    swkbdSetHintText(&keyboard, g_language != NT_LANGUAGE_ES ? "ROOM CODE" : "CODIGO DE LA SALA");
    swkbdSetValidation(&keyboard, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    return swkbdInputText(&keyboard, out, size) == SWKBD_BUTTON_CONFIRM;
}

/* Why the room could not be used, or what to say if the link has nothing to add. */
static const char *coop_link_note(const char *fallback)
{
    static char note[96];
    const char *why = nt_link_problem(g_language != NT_LANGUAGE_ES);
    if (!g_coop_online) return why ? why : fallback;
    (void)snprintf(note, sizeof(note), "%s (%s)", why ? why : fallback, nt_link_trace()); /* the failing step */
    diagnostic_checkpoint("online-failed");
    FILE *log = fopen(NT3DS_LOG, "a");
    if (log) { fprintf(log, "online: %s\n", note); fclose(log); }
    return note;
}

/* This player's colour, so the other console draws it too. */
static void coop_send_color(void)
{
    const uint8_t msg[3] = {'N', 'K', g_settings.percent[NT_SETTING_COOP_COLOR]};
    (void)nt_link_send(msg, sizeof(msg));
}

/* The room shares the host's aspect ratio: 'N' 'V' aspect. */
static void coop_send_view(void)
{
    const uint8_t msg[3] = {'N', 'V', g_settings.percent[NT_SETTING_ASPECT]};
    if (g_coop_role == NT_COOP_ROLE_HOST) (void)nt_link_send(msg, sizeof(msg));
}

/* Lockstep needs both consoles to run the same game, so the first messages carry the build's fingerprint:
   the guest's intro is 'N' 'J' id[4], the host's settings are 'N' 'C' ultra id[4]. Older builds send them without it. */
static void coop_put_build(uint8_t *out)
{
    unsigned i;
    for (i = 0u; i < 4u; ++i) out[i] = (uint8_t)((uint32_t)NT_BUILD_ID >> (8u * i));
}

static bool coop_same_build(const uint8_t *in)
{
    uint8_t mine[4];
    coop_put_build(mine);
    return memcmp(in, mine, sizeof(mine)) == 0;
}

static void coop_send_config(void)
{
    uint8_t cfg[7] = {'N', 'C', g_coop_ultra};
    coop_put_build(cfg + 3);
    (void)nt_link_send(cfg, sizeof(cfg));
}

static void coop_wrong_build(void)
{
    coop_cancel(g_language != NT_LANGUAGE_ES ? "INCOMPATIBLE GAME VERSIONS" : "VERSIONES INCOMPATIBLES");
}

/* What this player is looking at in the campfire, and whether it is locked; the other console draws it mirrored. */
static void coop_send_selection(void)
{
    /* Standing on a locked slot picks nothing (CharSelect/Mouse_4): the other console keeps seeing the last one. */
    const uint8_t race = nt_playable_characters[camp_shown_index()].race_id;
    const uint8_t msg[5] = {'N', 'S', g_coop_locked ? g_coop_my_race : race,
                            g_coop_locked ? g_coop_my_skin : (uint8_t)(g_skin[race - 1u] & 1u),
                            g_coop_locked ? 1u : 0u};
    (void)nt_link_send(msg, sizeof(msg));
    coop_send_color();
    coop_send_view();
}

/* Reads whatever the other console sent. Runs every frame from the lobby and the campfire. */
static void coop_pump(void)
{
    uint8_t buf[NT_COOP_PACKET_MAX];
    size_t n;
    if (nt_link_poll() == NT_UDS_ERROR) {
        coop_cancel(coop_link_note(g_language != NT_LANGUAGE_ES ? "THE OTHER CONSOLE LEFT" : "EL OTRO JUGADOR SE FUE"));
        return;
    }
    ++g_coop_lobby_ticks;
    if (g_char_select_mode && g_coop_lobby_ticks % 6u == 0u) coop_send_selection();
    if (g_coop_pending && g_char_select_mode && g_coop_lobby_heard_ms &&
        osGetTime() - g_coop_lobby_heard_ms > COOP_LOBBY_LOST_MS) {
        coop_cancel(g_language != NT_LANGUAGE_ES ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SE FUE");
        return;
    }
    while (g_coop_pending && (n = nt_link_recv(buf, sizeof(buf))) > 0u) {
        if (n == 2u && buf[0] == 'N' && buf[1] == 'B') {
            coop_cancel(g_language != NT_LANGUAGE_ES ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SE FUE");
            return;
        } else if (n == 3u && buf[0] == 'N' && buf[1] == 'K') {
            g_coop_partner_color = buf[2];
        } else if (n == 3u && buf[0] == 'N' && buf[1] == 'V') {
            if (g_coop_role == NT_COOP_ROLE_GUEST) g_coop_host_aspect = buf[2] ? 1u : 0u;
        } else if (n == 5u && buf[0] == 'N' && buf[1] == 'S') {
            g_coop_lobby_heard_ms = osGetTime();
            if (buf[2] >= 1u && buf[2] <= 12u) {
                /* The other player's choice is heard too: their mutant when they move, a click when they lock. */
                if (g_char_select_mode && g_coop_partner_race) {
                    if (buf[2] != g_coop_partner_race) ui_sound(nt_game_mutant_sound(buf[2], NT_MUTANT_SLCT));
                    else if (buf[4] != 0u && !g_coop_partner_locked) ui_sound(NT_SND_sndClick);
                }
                g_coop_partner_race = buf[2];
                g_coop_partner_skin = buf[3] & 1u;
                g_coop_partner_locked = buf[4] != 0u;
                if (g_coop_role == NT_COOP_ROLE_HOST) coop_host_try_start();
            }
        } else if (g_coop_role == NT_COOP_ROLE_HOST) {
            if (n >= 4u && buf[0] == 'N' && buf[1] == 'J') { /* the guest's intro */
                coop_send_config(); /* even to another build, so that it can say why */
                if (n != 6u || !coop_same_build(buf + 2)) { coop_wrong_build(); return; }
                if (g_coop_menu == COOP_LOBBY) coop_open_campfire();
            }
        } else {
            if ((n == 3u || n == 7u) && buf[0] == 'N' && buf[1] == 'C') {
                if (n != 7u || !coop_same_build(buf + 3)) { coop_wrong_build(); return; }
                g_coop_ultra = buf[2] != 0u ? 1u : 0u;
                if (g_coop_menu == COOP_LOBBY) coop_open_campfire();
            } else if (n == 3u && buf[0] == 'N' && buf[1] == 'X') {
                g_coop_locked_race = buf[2];
                g_coop_locked = false; /* the host holds that mutant: pick another */
            } else if (g_coop_locked && nt_coop_hello_decode(buf, n, &g_coop_hello) &&
                       g_coop_hello.guest_race == g_coop_my_race) {
                coop_begin_run();
            }
        }
    }
}

static void coop_lobby_step(u32 down)
{
    if (down & KEY_B) { ui_sound(NT_SND_sndClick); coop_cancel(NULL); return; }
    coop_pump();
    if (!g_coop_pending || g_coop_menu != COOP_LOBBY) return;
    /* The host waits for the guest's intro (coop_pump); the guest asks until the room settings arrive. */
    if (g_coop_role != NT_COOP_ROLE_HOST && g_coop_lobby_ticks % 20u == 1u) {
        uint8_t intro[6] = {'N', 'J'};
        coop_put_build(intro + 2);
        (void)nt_link_send(intro, sizeof(intro));
    }
}

static void coop_enter_room(uint8_t role)
{
    g_coop_role = role;
    g_coop_note = NULL;
    g_coop_pending = true;
    g_coop_link = false;
    g_coop_lobby_ticks = 0u;
    coop_reset_picks();
    g_coop_partner_color = 0u;
    g_coop_host_aspect = 0xFFu;
    g_coop_lobby_heard_ms = 0u;
    g_rank_run = false;
    g_hard_pick = false;
    rank_restore_loadout();
    g_coop_menu = COOP_LOBBY;
}

static void coop_menu_input(u32 down, const touchPosition *touch)
{
    int chosen = -1;
    if (g_coop_menu == COOP_LOBBY || g_coop_menu == COOP_PICKED) { coop_lobby_step(down); return; }
    if (g_coop_online) { /* what the link's thread has finished */
        NtLinkJob job = NT_LINK_JOB_NONE;
        const int done = nt_link_job(&job);
        if (done && job == NT_LINK_JOB_LIST) {
            g_coop_scanning = false;
            g_coop_room_count = nt_link_rooms(g_coop_rooms, NT_UDS_MAX_ROOMS);
            g_coop_note = nt_link_problem(g_language != NT_LANGUAGE_ES);
            if (g_coop_row >= g_coop_room_count) g_coop_row = 0u;
            g_coop_lobby_ticks = 0u;
        } else if (done && g_coop_connecting) {
            g_coop_connecting = false;
            if (done > 0) coop_enter_room(job == NT_LINK_JOB_HOST ? NT_COOP_ROLE_HOST : NT_COOP_ROLE_GUEST);
            else {
                g_coop_note = coop_link_note(job == NT_LINK_JOB_HOST ?
                    (g_language != NT_LANGUAGE_ES ? "COULD NOT CREATE THE ROOM" : "NO SE PUDO CREAR LA SALA") :
                    (g_language != NT_LANGUAGE_ES ? "COULD NOT JOIN" : "NO SE PUDO ENTRAR"));
                if (g_coop_menu == COOP_ROOMS) g_coop_scan_due = true;
            }
            return;
        }
    }
    if (g_coop_connecting) { /* only B while it connects */
        if (down & KEY_B) {
            ui_sound(NT_SND_sndClick);
            nt_link_stop();
            g_coop_connecting = g_coop_scanning = false;
            if (g_coop_menu == COOP_ROOMS) { g_coop_menu = COOP_ROLE; g_coop_row = 0u; }
        }
        return;
    }
    if (g_coop_menu == COOP_ROOMS && g_coop_scan_due) {
        g_coop_scan_due = false;
        g_coop_lobby_ticks = 0u;
        if (g_coop_online) {
            if (!g_coop_scanning) g_coop_scanning = nt_link_scan_start();
        } else {
            g_coop_room_count = nt_link_scan(g_coop_rooms, NT_UDS_MAX_ROOMS); /* blocks for about a second */
            if (g_coop_row >= g_coop_room_count) g_coop_row = 0u;
            return;
        }
    }
    if (g_coop_menu == COOP_ROOMS && !g_coop_scanning && ++g_coop_lobby_ticks > 300u)
        g_coop_scan_due = true; /* refresh by itself */
    if (down & KEY_B) {
        ui_sound(NT_SND_sndClick);
        g_coop_note = NULL;
        if (g_coop_menu == COOP_ROLE) { g_coop_menu = COOP_MODE; g_coop_row = 0u; }
        else if (g_coop_menu == COOP_CONFIG || g_coop_menu == COOP_ROOMS) {
            nt_link_stop(); g_coop_scanning = false; g_coop_menu = COOP_ROLE; g_coop_row = 0u;
        }
        else g_coop_menu = COOP_OFF;
        return;
    }
    if (g_coop_menu == COOP_ROOMS && (down & KEY_X)) { g_coop_scan_due = true; return; }
    {
        const unsigned rows = g_coop_menu == COOP_ROOMS ? (unsigned)g_coop_room_count
            : g_coop_menu == COOP_ROLE ? coop_role_rows() : coop_config_rows();
        const unsigned before = g_coop_row;
        if ((down & (KEY_DUP | KEY_CPAD_UP)) && g_coop_row > 0u) --g_coop_row;
        if ((down & (KEY_DDOWN | KEY_CPAD_DOWN)) && g_coop_row + 1u < rows) ++g_coop_row;
        if (g_coop_row != before) ui_sound(NT_SND_sndHover);
        if (down & KEY_TOUCH) {
            const float ty = (float)touch->py;
            if (g_coop_menu == COOP_ROOMS) {
                const int row = (int)((ty - 30.0f) / 30.0f);
                if (ty >= 30.0f && row >= 0 && (unsigned)row < rows) chosen = row;
            } else if (g_coop_menu == COOP_CONFIG) {
                const int row = (int)((ty - 48.0f) / 40.0f);
                if (ty >= 48.0f && row >= 0 && (unsigned)row < rows) chosen = row;
            } else {
                const float top = MODE_ROW_Y - MODE_ROW_H * 0.5f;
                if (ty >= top && ty < top + MODE_ROW_H * (float)rows) chosen = (int)((ty - top) / MODE_ROW_H);
            }
        } else if ((down & KEY_A) && rows > 0u) {
            chosen = (int)g_coop_row;
        }
    }
    if (chosen < 0) return;
    g_coop_row = (unsigned)chosen;
    if (g_coop_menu == COOP_MODE) {
        ui_sound(NT_SND_sndClick);
        g_coop_online = chosen == 1;
        if (!nt_link_select(g_coop_online)) {
            g_coop_note = coop_link_note(g_language != NT_LANGUAGE_ES ? "NO CONNECTION" : "SIN CONEXION");
            return;
        }
        g_coop_menu = COOP_ROLE;
        g_coop_row = 0u;
        g_coop_note = NULL;
        return;
    }
    if (g_coop_menu == COOP_ROLE) {
        ui_sound(NT_SND_sndClick);
        g_coop_note = NULL;
        g_coop_row = 0u;
        if (chosen == 0) {
            g_coop_menu = COOP_CONFIG;
        } else if (chosen == 2) {
            char code[16];
            g_coop_row = 2u;
            if (coop_ask_code(code, sizeof(code))) {
                if (nt_link_join_code(code)) g_coop_connecting = true;
                else g_coop_note = coop_link_note(g_language != NT_LANGUAGE_ES ? "COULD NOT JOIN" : "NO SE PUDO ENTRAR");
            }
        } else {
            g_coop_menu = COOP_ROOMS;
            g_coop_room_count = 0u;
            g_coop_scan_due = true;
        }
        return;
    }
    if (g_coop_menu == COOP_CONFIG && chosen == 2) { /* public or private */
        ui_sound(NT_SND_sndClick);
        g_coop_private = !g_coop_private;
        return;
    }
    if (g_coop_menu == COOP_CONFIG) {
        ui_sound(NT_SND_sndClick);
        g_coop_ultra = chosen == 0 ? 1u : 0u;
        nt_link_private(g_coop_private);
        if (nt_link_host(coop_player_name())) {
            if (g_coop_online) g_coop_connecting = true;
            else coop_enter_room(NT_COOP_ROLE_HOST);
        } else g_coop_note = coop_link_note(g_language != NT_LANGUAGE_ES ? "COULD NOT CREATE THE ROOM" : "NO SE PUDO CREAR LA SALA");
        return;
    }
    /* COOP_ROOMS */
    ui_sound(NT_SND_sndClick);
    if (nt_link_join_room((size_t)chosen)) {
        if (g_coop_online) { g_coop_connecting = true; g_coop_scanning = false; }
        else coop_enter_room(NT_COOP_ROLE_GUEST);
    } else { g_coop_note = coop_link_note(g_language != NT_LANGUAGE_ES ? "COULD NOT JOIN" : "NO SE PUDO ENTRAR"); g_coop_scan_due = true; }
}

static void apply_settings(void)
{
    NtAudioSettings audio;
    nt_settings_audio(&g_settings, &audio);
    nt3ds_audio_set_settings(&audio);
    g_autoaim_percent = g_settings.percent[NT_SETTING_AUTOAIM];
    {
        static const NtLanguage languages[NT_SETTINGS_LANGUAGES] = {NT_LANGUAGE_EN, NT_LANGUAGE_ES,
            NT_LANGUAGE_FR, NT_LANGUAGE_IT, NT_LANGUAGE_PT, NT_LANGUAGE_RU};
        g_language = languages[g_settings.percent[NT_SETTING_LANGUAGE] % NT_SETTINGS_LANGUAGES];
    }
}

static void load_settings(void)
{
    char text[640];
    FILE *file = fopen(nt3ds_store_path("nt3ds_settings.cfg"), "r");
    nt_settings_default(&g_settings);
    if (file) {
        const size_t n = fread(text, 1, sizeof(text) - 1u, file);
        text[n] = '\0';
        nt_settings_parse(&g_settings, text);
        fclose(file);
    }
    apply_settings();
}

static bool game_floor(void *context, float x, float y)
{
    int cx, cy;
    (void)context;
    if (!g_game.tiles || x < 0.0f || y < 0.0f) return false;
    cx = (int)(x / (float)TILE_SIZE);
    cy = (int)(y / (float)TILE_SIZE);
    if (cx >= (int)g_game.map_width || cy >= (int)g_game.map_height) return false;
    return g_game.tiles[(size_t)cy * (size_t)g_game.map_width + (size_t)cx] == NT_TILE_FLOOR;
}
