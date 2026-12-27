/* The title screen. Part of main.c: it is included from there and is not compiled on its own. */

static bool title_menu_active(void)
{
    return g_language_confirmed && !g_start_mode_confirmed && !g_gallery_mode &&
        !g_char_select_mode;
}

/* Loads the title atlas while it is on screen and runs its 30 Hz clock. */
static void update_title(void)
{
    const bool wanted = g_title_credits || !g_language_confirmed || title_menu_active();
    const u64 now = osGetTime();
    if (!wanted) {
        if (g_title_sheet) {
            C2D_SpriteSheetFree(g_title_sheet);
            g_title_sheet = NULL;
            g_title_settings = false;
        }
        return;
    }
    if (!g_title_sheet) {
        g_title_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_title.t3x");
        nt_spiral_init(&g_title_spiral, 1);
        g_title_ticks = g_title_logo_shown && !g_title_credits ? NT_TITLE_LOGO_DONE : 0u;
        g_title_ms = now;
        if (g_title_credits)
            nt_sfx_push(&g_game.sfx, NT_SND_sndVlambeer, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
    }
    if (now - g_title_ms > 200u) g_title_ms = now - 200u;
    while (now - g_title_ms >= 33u) {
        unsigned before, after;
        g_title_ms += 33u;
        before = nt_title_logo_frame(g_title_ticks);
        ++g_title_ticks;
        after = nt_title_logo_frame(g_title_ticks);
        nt_spiral_step(&g_title_spiral);
        if (!g_title_credits && g_title_ticks >= NT_TITLE_LOGO_DONE) g_title_logo_shown = true;
        if (g_save_notice) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS / 2u) {
                g_save_notice = false;
                g_title_ticks = 0u;
            }
        } else if (g_title_made) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS / 2u) {
                g_title_made = false;
                g_title_ticks = 0u;
                nt_sfx_push(&g_game.sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        } else if (g_title_credits) {
            if (g_title_ticks >= NT_TITLE_CREDITS_TICKS) {
                g_title_credits = false;
                g_title_ticks = 0u;
                nt_sfx_push(&g_game.sfx, NT_SND_sndRestart, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        } else if (after != before) {
            if (after >= 7u) {
                nt_sfx_push(&g_game.sfx, NT_SND_sndShovel, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
                nt_sfx_push(&g_game.sfx, NT_SND_sndMeatExplo, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
                nt_sfx_push(&g_game.sfx, NT_SND_sndExplosion, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            } else {
                nt_sfx_push(&g_game.sfx, NT_SND_sndMachinegun, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
            }
        }
    }
}

/* Run time and zone, bottom right of the top screen like the original. */
static void draw_clock(void)
{
    const uint32_t ticks = g_game.play_ticks;
    const unsigned seconds = (unsigned)(ticks / 30u);
    float y = 228.0f;
    char line[24];
    if (g_settings.percent[NT_SETTING_CLOCK]) {
        snprintf(line, sizeof(line), "%02u:%02u.%02u", seconds / 60u, seconds % 60u,
            (unsigned)(ticks % 30u) * 100u / 30u);
        draw_pause_line(396.0f - view_pad() - nt_font_measure_width(1.0f, line), y, line, BIG_WHITE);
        y -= 11.0f;
    }
    if (!g_settings.percent[NT_SETTING_AREA]) return;
    nt_area_map_name(g_game.current_area_id, g_game.current_subarea, (unsigned)g_loops,
        line, sizeof(line));
    draw_pause_line(396.0f - view_pad() - nt_font_measure_width(1.0f, line), y, line, BIG_WHITE);
}

static void draw_title_frame(size_t frame, float x, float y, float depth)
{
    C2D_Sprite sprite;
    if (!g_title_sheet || frame >= C2D_SpriteSheetCount(g_title_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_title_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, floorf(x), floorf(y));
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* Vlambeer/Draw_0.gml mode 2: ten additive copies, alpha 0.1, jittered by orandom(4). */
static void draw_vlambeer_jitter(float x, float y)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    NtRng rng;
    unsigned i;
    if (!g_title_sheet || !C2D_SpriteSheetCount(g_title_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_title_sheet, 0u);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_AlphaImageTint(&tint, 0.1f);
    nt_rng_seed(&rng, g_title_ticks + 1u);
    blend_additive();
    for (i = 0u; i < 10u; ++i) {
        const float dx = (float)nt_rng_bounded(&rng, 9u) - 4.0f;
        const float dy = (float)nt_rng_bounded(&rng, 9u) - 4.0f;
        C2D_SpriteSetPos(&sprite, floorf(x + dx), floorf(y + dy));
        C2D_DrawSpriteTinted(&sprite, &tint);
    }
    blend_normal();
}

static void draw_title_centered(float center_x, float y, const char *line)
{
    draw_pause_line(floorf(center_x - nt_font_measure_width(1.0f, line) * 0.5f), y, line,
        C2D_Color32(230, 240, 250, 255));
}

static void draw_title_top(void)
{
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    if (g_save_notice) { /* Vlambeer/Draw_0 mode 0 */
        draw_saving_icon(200.0f, 92.0f, g_title_ticks / 2u);
        (void)draw_centered_text(200.0f, 124.0f, tr(NT_STR_SAVE_NOTE), 380.0f, BIG_WHITE);
        return;
    }
    if (g_title_made) {
        draw_title_centered(200.0f, 112.0f, "DEVELOPED WITH DEVKITPRO");
        return;
    }
    if (g_title_credits) {
        draw_title_frame(0u, 200.0f, 120.0f, 0.0f);
        draw_vlambeer_jitter(200.0f, 120.0f);
        return;
    }
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    {
        const unsigned frame = nt_title_logo_frame(g_title_ticks);
        /* Logo/Draw_0: a short shake when the last frame slams in. */
        const float shake = frame >= 7u && g_title_ticks < NT_TITLE_LOGO_DONE + 6u ?
            (float)(g_title_ticks & 1u) * 4.0f - 2.0f : 0.0f;
        draw_title_frame(1u + frame, 200.0f + shake, 120.0f - shake, 0.5f);
        if (frame >= 7u) { /* Logo/Draw_0: eight faint copies, breathing */
            const float reach = 4.0f + sinf((float)g_title_ticks * 0.075f) * 2.5f;
            unsigned i;
            blend_additive();
            for (i = 0u; i < 8u; ++i) {
                const float a = (float)i * 0.785398f;
                draw_ui_sprite(UI_LOGO_GLOW, 200.0f + cosf(a) * reach,
                    120.0f - sinf(a) * reach, 0.55f, 0.07f);
            }
            blend_normal();
        }
    }
    draw_nt_font_text(396.0f - view_pad() - nt_font_measure_width(1.0f, NT_VERSION_NAME), 228.0f, 1.0f, NT_VERSION_NAME, BIG_GRAY);
    if (g_version_latest[0] && g_title_ticks >= NT_TITLE_LOGO_DONE) { /* five seconds under the logo */
        if (!g_version_shown_ms) g_version_shown_ms = osGetTime();
        if (osGetTime() - g_version_shown_ms < 5000u) {
            char line[64];
            const u32 green = C2D_Color32(120, 240, 50, 255);
            (void)snprintf(line, sizeof(line), "%s %s", tr(NT_STR_NEW_VERSION), g_version_latest);
            C2D_DrawRectSolid(38.0f, 178.0f, 0.9f, 324.0f, 44.0f, green);
            C2D_DrawRectSolid(40.0f, 180.0f, 0.9f, 320.0f, 40.0f, C2D_Color32(10, 10, 12, 255));
            draw_nt_font_text(floorf(200.0f - nt_font_measure_width(2.0f, line) * 0.5f), 184.0f, 2.0f, line, green);
            draw_nt_font_text(floorf(200.0f - nt_font_measure_width(1.0f, tr(envIsHomebrew() ? NT_STR_NEW_VERSION_GET : NT_STR_NEW_VERSION_HERE)) * 0.5f),
                206.0f, 1.0f, tr(envIsHomebrew() ? NT_STR_NEW_VERSION_GET : NT_STR_NEW_VERSION_HERE), C2D_Color32(255, 255, 255, 255));
        }
    }
}

#define TITLE_ROW_Y 51.0f
#define TITLE_ROW_H 34.0f
#define TITLE_DEBUG_Y 222.0f
#define TITLE_UPDATE_Y 187.0f /* where QUIT was in the original */

static void render_title_bottom(void)
{
    static const NtTitleItem rows[4] = {NT_TITLE_PLAY, NT_TITLE_COOP, NT_TITLE_SETTINGS,
        NT_TITLE_STATS};
    static const NtStr names[4] = {NT_STR_PLAY, NT_STR_COOP, NT_STR_SETTINGS, NT_STR_STATS};
    const bool english = g_language != NT_LANGUAGE_ES;
    const char *debug_names[3];
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    if (g_save_notice) return;
    if (g_title_made) {
        draw_title_centered(160.0f, 112.0f, "BY NESSUNAFIORE");
        return;
    }
    if (g_title_credits) {
        static const char *const team[7] = {"VLAMBEER", "PAUL VEER", "JUKIO KALLIO",
            "JOONAS TURNER", "JUSTIN CHAN", "YELLOWAFTERLIFE", "PRESENT"};
        for (i = 0u; i < 7u; ++i)
            (void)draw_centered_text(160.0f, 40.0f + (float)i * 24.0f + (i == 6u ? 12.0f : 0.0f),
                team[i], 300.0f, i == 0u ? C2D_Color32(255, 240, 130, 255) : C2D_Color32(230, 240, 250, 255));
        return;
    }
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (!g_title_open) {
        if (g_title_ticks >= NT_TITLE_LOGO_DONE && (g_title_ticks / 15u) % 2u == 0u) {
            /* As the original prompt: the gray pixel font (draw_text_nt) and the button (A here),
               centred together, both on the same middle line. */
            const float scale = 2.0f, icon = 24.0f, gap = 10.0f, middle = 120.0f;
            const float text_w = nt_font_measure_width(scale, tr(NT_STR_PRESS));
            const float left = floorf(160.0f - (text_w + gap + icon) * 0.5f);
            draw_nt_font_text(left, middle - 4.0f * scale, scale, tr(NT_STR_PRESS), BIG_GRAY);
            draw_ui_scaled(UI_SWITCH, floorf(left + text_w + gap + icon * 0.5f), middle, 0.91f, 1.0f);
        }
        return;
    }
    if (osGetTime() - g_saved_ms < 1000u)
        draw_saving_icon(304.0f, 224.0f, (unsigned)(osGetTime() / 66u));
    for (i = 0u; i < 4u; ++i) /* behind every row (see render_pause_corners) */
        if (rows[i] != NT_TITLE_ITEM_COUNT && g_start_mode_cursor == (unsigned)rows[i])
            draw_menu_splat(160.0f, TITLE_ROW_Y + (float)i * TITLE_ROW_H);
    for (i = 0u; i < 4u; ++i) {
        const bool available = rows[i] != NT_TITLE_ITEM_COUNT;
        const bool selected = available && g_start_mode_cursor == (unsigned)rows[i];
        draw_big_text(160.0f, TITLE_ROW_Y + (float)i * TITLE_ROW_H - (selected ? 2.0f : 0.0f),
            tr(names[i]), !available ? BIG_DARK : selected ? BIG_WHITE : BIG_GRAY);
    }
    if (g_version_latest[0] && !envIsHomebrew()) {
        const bool selected = g_start_mode_cursor == (unsigned)NT_TITLE_UPDATE;
        if (selected) draw_menu_splat(160.0f, TITLE_UPDATE_Y);
        draw_big_text(160.0f, TITLE_UPDATE_Y - (selected ? 2.0f : 0.0f), tr(NT_STR_UPDATE),
            selected ? BIG_WHITE : C2D_Color32(120, 240, 50, 255));
    }
    debug_names[0] = "DEBUG";
    draw_title_centered(160.0f, TITLE_DEBUG_Y, debug_names[0]);
    if (g_selftest_ticks) {
        char line[48];
        const bool same = g_selftest_a == g_selftest_b;
        const bool host = g_selftest_a == NT_REPLAY_SELFTEST_HOST_HASH && same;
        C2D_DrawRectSolid(8.0f, 18.0f, 0.93f, 304.0f, 62.0f, C2D_Color32(0, 0, 0, 220));
        snprintf(line, sizeof(line), "RUN 1: %08lX", (unsigned long)g_selftest_a);
        draw_pause_line(14.0f, 22.0f, line, C2D_Color32(255, 255, 255, 255));
        snprintf(line, sizeof(line), "RUN 2: %08lX", (unsigned long)g_selftest_b);
        draw_pause_line(14.0f, 34.0f, line, C2D_Color32(255, 255, 255, 255));
        snprintf(line, sizeof(line), "PC:    %08lX", (unsigned long)NT_REPLAY_SELFTEST_HOST_HASH);
        draw_pause_line(14.0f, 46.0f, line, C2D_Color32(255, 255, 255, 255));
        draw_pause_line(14.0f, 60.0f, !same ? "RUN 1 AND 2 DIFFER" : host ? "OK: SAME AS PC" : "SAME TWICE, DIFFERENT FROM PC",
            !same ? C2D_Color32(255, 120, 120, 255) : host ? C2D_Color32(140, 255, 140, 255) : C2D_Color32(255, 220, 120, 255));
    }
    if (g_start_mode_cursor == (unsigned)NT_TITLE_DEBUG_RUN)
        C2D_DrawRectSolid(130.0f,
            TITLE_DEBUG_Y + 11.0f, 0.95f, 60.0f, 2.0f, C2D_Color32(255, 240, 130, 255));
    if (!g_audio_ready)
        draw_pause_line(8.0f, 4.0f, english ? "No audio: dspfirm.cdc" : "Sin audio: dspfirm.cdc",
            C2D_Color32(255, 150, 120, 255));
}
