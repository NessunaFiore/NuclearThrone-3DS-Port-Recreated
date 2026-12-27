/* The loading screen and its tips. Part of main.c: it is included from there and is not compiled on its own. */

/* One tick of the spiral plus the sounds it asks for. */
static void step_loading_spiral(void)
{
    nt_spiral_step(&g_spiral);
    if (g_spiral.lightning_started)
        nt_sfx_push(&g_game.sfx, (uint16_t)(NT_SND_sndPortalLightning1 + g_spiral.time % 8u),
            NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
    if (g_spiral.debris_flyby)
        nt_sfx_push(&g_game.sfx, (uint16_t)(NT_SND_sndPortalFlyby1 + g_spiral.time % 4u),
            NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
}

/* GenCont/Create_0.gml: scrTips() picks one line for the whole loading screen. */
static char g_load_tip[200];
static unsigned g_load_total;

static unsigned load_rand(unsigned n)
{
    static uint32_t s;
    if (!s) s = (uint32_t)osGetTime() | 1u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return n ? s % n : 0u;
}

static const char *tip_text(NtTipKind kind, unsigned arg, bool any_arg, unsigned language)
{
    unsigned i, count = 0u, pick;
    for (i = 0u; i < nt_tip_count; ++i)
        if (nt_tips[i].kind == kind && (any_arg || nt_tips[i].arg == arg)) ++count;
    if (!count) return NULL;
    pick = load_rand(count);
    for (i = 0u; i < nt_tip_count; ++i)
        if (nt_tips[i].kind == kind && (any_arg || nt_tips[i].arg == arg) && pick-- == 0u)
            return nt_tips[i].text[language < 6u ? language : 0u];
    return NULL;
}

static void choose_loading_tip(void)
{
    /* scrTips.gml: choose(0 x7, 1 x4, 2 x2, 3, 4, 5, 6, 7), retried while the line stays empty. */
    static const uint8_t types[18] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4, 5, 6, 7};
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    const NtEntity *pl = nt_game_player(&g_game);
    const char *text = NULL;
    unsigned attempt;
    for (attempt = 0u; attempt < 24u && (!text || !*text); ++attempt) {
        const unsigned type = g_start_mode_confirmed ? types[load_rand(18u)] : 0u;
        text = NULL;
        switch (type) {
        case 0: text = tip_text(NT_TIP_GENERAL, 0u, true, language); break;
        case 1: text = tip_text(NT_TIP_AREA, (unsigned)current_area_id(), false, language); break;
        case 2:
            if (g_game.level >= 10u && load_rand(5u) < 1u)
                text = tip_text(NT_TIP_ULTRA, g_game.player_race_id, false, language);
            else
                text = tip_text(NT_TIP_RACE, g_game.player_race_id, false, language);
            break;
        case 3:
            if (g_game.primary_cursed && load_rand(10u) < 1u) {
                text = tip_text(NT_TIP_CURSE, 0u, true, language);
            } else {
                const NtWeaponData *w = nt_game_current_weapon(&g_game);
                if (w) text = tip_text(NT_TIP_WEAPON, w->id, false, language);
            }
            break;
        case 4:
            if (g_game.level > 1u && g_game.mutation_order_count)
                text = tip_text(NT_TIP_SKILL, g_game.mutation_order[load_rand(g_game.mutation_order_count)],
                    false, language);
            break;
        case 5: {
            unsigned c;
            for (c = 1u; c < 16u; ++c)
                if (nt_game_has_crown(&g_game, (uint8_t)c)) { text = tip_text(NT_TIP_CROWN, c, false, language); break; }
            break;
        }
        case 6:
            if (pl && pl->hp < 4) text = tip_text(NT_TIP_LOW, 0u, true, language);
            break;
        default:
            if (g_loops > 0u) text = tip_text(NT_TIP_LOOP, 0u, true, language);
            break;
        }
    }
    if (!text) text = "";
    {
        size_t o = 0u;
        while (*text && o + 1u < sizeof(g_load_tip)) {
            if (text[0] == '@' && text[1] == 'q') { g_load_tip[o++] = '@'; g_load_tip[o++] = 'p'; text += 2; continue; }
            g_load_tip[o++] = *text++;
        }
        g_load_tip[o] = '\0';
    }
}

/* GenCont/Draw_0.gml:22-34: GENERATING... %, the tip and the run roadmap, in #7d838d. */
static void draw_loading_texts(void)
{
    const u32 grey = C2D_Color32(125, 131, 141, 255);
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    const bool venuz = g_game.level >= 10u && g_game.player_race_id == NT_RACE_VENUZ;
    const unsigned total = g_load_total ? g_load_total : 1u;
    const unsigned done = total > g_loading_frames ? total - g_loading_frames : 0u;
    const unsigned percent = done * 100u / total;
    char head[64], line[200], shown[32];
    const char *p;
    float y;
    const char *pct = strchr(nt_generating_text(venuz, language), '%');
    size_t n = pct ? (size_t)(pct - nt_generating_text(venuz, language)) : 0u;
    if (n > 40u) n = 40u;
    memcpy(head, nt_generating_text(venuz, language), n);
    head[n] = '\0';
    snprintf(shown, sizeof(shown), "%02u%%", percent > 99u ? 99u : percent);
    snprintf(line, sizeof(line), "%s%s%s", head, shown, pct ? pct + 1 : "");
    draw_nt_font_text(floorf(200.0f - nt_font_measure_width(1.0f, line) * 0.5f), 66.0f - 4.0f, 1.0f, line, grey);
    p = g_load_tip;
    y = 144.0f - 4.0f;
    while (*p) {
        size_t len = 0u;
        char row[160];
        while (p[len] && p[len] != '\n' && len + 1u < sizeof(row)) { row[len] = p[len]; ++len; }
        row[len] = '\0';
        draw_nt_font_text(floorf(200.0f - nt_font_measure_width(1.0f, row) * 0.5f), y, 1.0f, row, grey);
        y += 10.0f;
        p += len;
        if (*p == '\n') ++p;
    }
    /* scrDrawRoadmap: area name + kills above the map, like the pause screen. */
    {
        char area_line[48];
        nt_area_map_name(current_area_id(), g_game.current_subarea, (unsigned)g_loops, area_line, sizeof(area_line));
        draw_ui_sprite(UI_SPLAT, 156.0f, 88.0f, 0.93f, 1.0f);
        draw_ui_sprite(UI_SPLAT, 252.0f, 88.0f, 0.93f, 1.0f);
        draw_pause_line(134.0f, 87.0f, area_line, BIG_WHITE);
        draw_ui_sprite(UI_KILLS, 228.0f, 91.0f, 0.95f, 1.0f);
        snprintf(area_line, sizeof(area_line), "%u", (unsigned)g_game.enemies_killed);
        draw_pause_line(237.0f, 87.0f, area_line, BIG_WHITE);
    }
    draw_roadmap(200.0f, 120.0f);
}

static void render_loading(void)
{
    C2D_Text text;
    char message[96];
    const NtAreaParams *params = current_area_params();
    if (g_language != NT_LANGUAGE_ES)
        snprintf(message, sizeof(message), "Loading area %s...",
            params ? params->name : "TODO(source)");
    else
        snprintf(message, sizeof(message), "Cargando area %s...",
            params ? params->name : "TODO(source)");
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    g_spiral_outro = false;
    if (g_epilogue_loading) return; /* straight into the throne cinematic: black, no portal */
    if (!g_spiral_ready) {
        nt_spiral_init(&g_spiral, current_area_id());
        g_spiral_ready = true;
        g_load_total = g_loading_frames;
        choose_loading_tip();
    }
    step_loading_spiral();
    draw_loading_spiral();
    /* scrDrawLetterbox: 36 px bars (LETTERBOX_SIZE). */
    C2D_DrawRectSolid(0.0f, 0.0f, 0.4f, 400.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 204.0f, 0.4f, 400.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    if (g_start_mode_confirmed && g_language_confirmed) draw_loading_texts();
    /* Debug modes also name the area. */
    if (g_debug_run_mode || g_debug_map_mode || g_debug_props_mode || g_debug_weapons_mode ||
        g_debug_bosses_mode || g_debug_events_mode) {
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, message);
        C2D_DrawText(&text, C2D_WithColor, 12, 212, 0.5f, 0.6f, 0.6f,
            C2D_Color32(240, 230, 180, 255));
    }
}
