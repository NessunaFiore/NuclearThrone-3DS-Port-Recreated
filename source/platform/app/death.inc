/* The death screen and the achievement splash. Part of main.c: it is included from there and is not compiled on its own. */

static bool death_screen(void)
{
    return g_game.game_over && g_start_mode_confirmed && !g_debug_map_mode &&
        !g_gallery_mode && !g_char_select_mode && !g_title_settings;
}

/* Blasts and the portal strike play their own animation, like the original killer picture. */
static bool draw_death_blast(const char *source, float x, float y)
{
    C2D_SpriteSheet sheet = g_weapon_sheet;
    unsigned base = 0u, count = 0u;
    float scale = 1.0f;
    C2D_Sprite sp;
    if (strcmp(source, "Explosion") == 0) {
        const NtAreaAtlas *atlas = g_sheet_area >= 0 ? nt_area_atlas_find(g_sheet_area) : NULL;
        if (atlas) { sheet = g_sheet; base = atlas->sniper_explosion_frame; count = atlas->sniper_explosion_count; }
    } else if (strcmp(source, "SmallExplosion") == 0) {
        base = nt_weapon_fx_atlas.small_explosion_frame; count = nt_weapon_fx_atlas.small_explosion_count;
    } else if (strcmp(source, "GreenExplosion") == 0) {
        base = nt_weapon_fx_atlas.green_explosion_frame; count = nt_weapon_fx_atlas.green_explosion_count;
    } else if (strcmp(source, "PopoExplosion") == 0) {
        base = nt_weapon_fx_atlas.popo_explosion_frame; count = nt_weapon_fx_atlas.popo_explosion_count;
        scale = 0.75f; /* 96 px tall */
    } else if (strcmp(source, "RogueStrike") == 0) {
        sheet = g_char_sheet; base = nt_ability_atlas.rogue_strike_frame; count = nt_ability_atlas.rogue_strike_count;
    }
    if (!sheet || !count) return false;
    base += (unsigned)(osGetTime() / 83u % count); /* image_speed 0.4 at 30 steps */
    if (base >= C2D_SpriteSheetCount(sheet)) return false;
    C2D_SpriteFromSheet(&sp, sheet, base);
    if (!sp.image.subtex) return false;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, scale, scale);
    C2D_SpriteSetDepth(&sp, 0.96f);
    C2D_DrawSprite(&sp);
    return true;
}

/* The idle sprite of what killed the player (scrDeathCauseGetSprite). */
static bool draw_death_cause(const char *source, float x, float y)
{
    static const char *const effects[5] =
        {"Explosion", "PopoExplosion", "ToxicGas", "Disc", "BloodHammer"};
    const NtBossData *bd;
    bool drawn = false;
    unsigned i;
    if (!source) return false;
    if (draw_death_blast(source, x, y)) return true;
    for (i = 0u; i < 5u; ++i) {
        if (strcmp(source, effects[i]) == 0) {
            draw_ui_scaled(UI_CAUSE_EXPLOSION + i, x, y, 0.96f, 1.0f);
            return true;
        }
    }
    /* World sprites carry no depth of their own: draw them over the overlay. */
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_ALL);
    if (strcmp(source, "IceFlower") == 0) { /* HitId.IceFlower: the flower's idle sprite */
        draw_secret_frame(SECRET_FLOWER, x, y, 1.0f);
        C2D_Flush();
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
        return true;
    }
    bd = nt_boss_by_gml_name(source);
    if (bd) {
        const NtBossAtlasEntry *ba = nt_boss_atlas_find(bd->id);
        C2D_SpriteSheet sheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
        if (sheet && ba->idle_count) {
            C2D_Sprite sprite;
            C2D_SpriteFromSheet(&sprite, sheet,
                ba->idle_frame + (unsigned)(osGetTime() / 100u) % ba->idle_count);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, x, y);
                C2D_DrawSprite(&sprite);
                drawn = true;
            }
        }
    } else {
        drawn = draw_enemy_sprite(source, NT_GAME_STATE_IDLE, x, y, 0.0f,
            (float)(osGetTime() / 100u % 64u));
    }
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    return drawn;
}

/* GameOver/Draw_0 over the frozen level: letterbox, outcome, score, road map and killer. */
static void render_death_top(void)
{
    const int area = g_game.current_area_id;
    const u32 black = C2D_Color32(0, 0, 0, 255);
    const char *title;
    char line[40];
    float width;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.89f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178)); /* GameOver/Draw_0: alpha 0.7 */
    const float dy = g_rank_run ? 16.0f : 0.0f; /* the DAILY / WEEKLY label takes a line more */
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 36.0f + dy, black);
    C2D_DrawRectSolid(0.0f, 216.0f, 0.90f, 400.0f, 24.0f, black);
    if (g_loops) title = tr(NT_STR_STRUGGLE_CONTINUES);
    else if (area == 7 && g_game.current_subarea == 3u) title = tr(NT_STR_ALMOST_REACHED);
    else title = tr(NT_STR_DID_NOT_REACH);
    if (g_rank_run) {
        draw_big_text(200.0f, 14.0f, g_rank_kind == NT_RANK_DAILY ? rk_t("DAILY", "DIARIA") : rk_t("WEEKLY", "SEMANAL"),
            BIG_WHITE);
        (void)draw_centered_text(200.0f, 30.0f, title, 380.0f, BIG_WHITE);
    } else {
        (void)draw_centered_text(200.0f, 14.0f, title, 380.0f, BIG_WHITE);
    }
    /* zone and kills, centred above the road map */
    nt_area_map_name(area, g_game.current_subarea, (unsigned)g_loops, line, sizeof(line));
    draw_ui_sprite(UI_SPLAT, 156.0f, 52.0f + dy, 0.93f, 1.0f);
    draw_ui_sprite(UI_SPLAT, 252.0f, 52.0f + dy, 0.93f, 1.0f);
    draw_pause_line(136.0f, 45.0f + dy, line, BIG_WHITE);
    draw_ui_sprite(UI_KILLS, 230.0f, 49.0f + dy, 0.95f, 1.0f);
    snprintf(line, sizeof(line), "%u", (unsigned)g_game.enemies_killed);
    draw_pause_line(242.0f, 45.0f + dy, line, BIG_WHITE);
    draw_roadmap(200.0f, 84.0f + dy);
    draw_ui_sprite(UI_SPLAT, 200.0f, 134.0f + dy, 0.93f, 1.0f);
    draw_big_text(200.0f, 132.0f + dy, tr(NT_STR_KILLED_BY), BIG_WHITE);
    if (!draw_death_cause(g_game.death_source, 200.0f, 176.0f + dy) && g_game.death_cause[0]) {
        width = nt_font_measure_width(1.0f, g_game.death_cause);
        draw_pause_line(200.0f - width * 0.5f, 172.0f + dy, g_game.death_cause, BIG_WHITE);
    }
    draw_clock();
}

static void render_death_bottom(void)
{
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_side_art();
    if (g_death_ticks < 30u) return; /* no accidental retry while still firing */
    if (g_rank_run && g_rank_kind == NT_RANK_DAILY) { /* one attempt per day: only the way back */
        draw_big_text(160.0f, 120.0f, tr(NT_STR_PAUSE_MENU), BIG_WHITE);
        return;
    }
    draw_big_text(160.0f, 80.0f, tr(NT_STR_RETRY),
        g_death_cursor == 0u ? BIG_WHITE : BIG_GRAY);
    draw_big_text(160.0f, 160.0f, tr(NT_STR_PAUSE_MENU),
        g_death_cursor == 1u ? BIG_WHITE : BIG_GRAY);
}

/* AchievementSplash/Other_10.gml over the bottom of the top screen. */
static void draw_achievement_splash(void)
{
    const unsigned column = text_column();
    unsigned ticks, id;
    float index, height, y = 212.0f;
    char first[96];
    const char *name, *text;
    u32 ink = C2D_Color32(255, 235, 90, 255), sub_ink = C2D_Color32(195, 210, 225, 255);
    if (!g_splash.count) return;
    ticks = (unsigned)((osGetTime() - g_splash.ms) / 33u);
    if (ticks >= 100u) { /* alarm 90 and the slide out: the next one */
        --g_splash.count;
        memmove(g_splash.id, g_splash.id + 1, g_splash.count);
        g_splash.ms = osGetTime();
        if (!g_splash.count) return;
        ticks = 0u;
    }
    id = g_splash.id[0];
    if (id >= NT_ACHIEVEMENT_COUNT) return;
    index = ticks < 90u ? 4.0f * (1.0f - powf(0.2f, (float)ticks))
                        : 4.0f * powf(0.2f, (float)(ticks - 89u));
    if (index <= 0.4f) return;
    if (id == NT_ACH_CAPTAIN) {
        ink = C2D_Color32(110, 185, 255, 255); sub_ink = BIG_WHITE;
    } else if (id == NT_ACH_THRONE || id == NT_ACH_THRONE2) {
        ink = C2D_Color32(110, 245, 110, 255); sub_ink = BIG_WHITE;
    }
    name = nt_achievements[id].name[column];
    text = nt_achievements[id].text[column];
    height = 20.0f + 13.0f;
    C2D_DrawRectSolid(0.0f, y - 6.0f, 0.95f, 400.0f, index * 8.0f < height ? index * 8.0f : height,
        C2D_Color32(0, 0, 0, 235));
    if (index <= 1.0f) return;
    y += index * 2.0f - 8.0f;
    snprintf(first, sizeof(first), "%s", name);
    if (nt_font_measure_width(1.0f, first) < 320.0f - 2.0f * view_pad() &&
        nt_font_measure_width(1.0f, text) < 320.0f - 2.0f * view_pad()) {
        draw_ui_sprite(UI_TROPHY, 32.0f + view_pad(), y + 8.0f, 0.97f, 1.0f);
        draw_ui_sprite(UI_TROPHY, 368.0f - view_pad(), y + 8.0f, 0.97f, 1.0f);
    }
    draw_pause_line(floorf(200.0f - nt_font_measure_width(1.0f, first) * 0.5f), y, first, ink);
    (void)draw_centered_text(200.0f, y + 11.0f, text, 390.0f - 2.0f * view_pad(), sub_ink);
}
