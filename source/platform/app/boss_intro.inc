/* The splash of a boss when it appears. Part of main.c: it is included from there and is not compiled on its own. */

static void stop_boss_intro(void)
{
    g_intro.active = false;
    if (g_intro_sheet) {
        C2D_SpriteSheetFree(g_intro_sheet);
        g_intro_sheet = NULL;
    }
}

static void start_boss_intro_if_any(void)
{
    if (!g_settings.percent[NT_SETTING_BOSS_INTRO]) return;
    const int boss = nt_game_next_boss_intro(&g_game, g_intro_seen);
    const int art = boss < 0 ? -1 : nt_boss_intro_art((uint8_t)boss);
    char path[40];
    if (art < 0 || g_debug_map_mode) return;
    stop_boss_intro();
    snprintf(path, sizeof(path), "romfs:/gfx/nt3ds_intro_%d.t3x", art);
    g_intro_sheet = C2D_SpriteSheetLoad(path);
    if (!g_intro_sheet) return;
    nt_boss_intro_start(&g_intro, (uint8_t)art);
    nt_sfx_push(&g_game.sfx, NT_SND_sndBossIntroIn, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
}

static void draw_intro_frame(size_t frame, float x, float y, float center_x, float center_y,
    float depth)
{
    C2D_Sprite sprite;
    if (!g_intro_sheet || frame >= C2D_SpriteSheetCount(g_intro_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_intro_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, center_x, center_y);
    C2D_SpriteSetPos(&sprite, floorf(x + 0.5f), y);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* objects/UberCont/Draw_0.gml:1-64 on the 400x240 screen. */
static void draw_boss_intro(void)
{
    const uint8_t art = g_intro.art;
    /* Lil Hunter's successors draw their second layer in front, slower. */
    const bool front_layer = art == 4u || art >= 6u;
    if (!g_intro.active) return;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178));
    if (!front_layer)
        draw_intro_frame(0u, 200.0f + g_intro.boss_x * 1.6f, 0.0f, 0.5f, 0.0f, 0.91f);
    draw_intro_frame(1u, 200.0f + g_intro.boss_x, 0.0f, 0.5f, 0.0f, 0.92f);
    if (front_layer)
        draw_intro_frame(0u, 200.0f + g_intro.boss_x * 0.5f, 0.0f, 0.5f, 0.0f, 0.93f);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.94f, 400.0f, 28.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 212.0f, 0.94f, 400.0f, 28.0f, C2D_Color32(0, 0, 0, 255));
    if (g_intro.show_name) {
        draw_intro_frame(3u + g_intro.splat, 200.0f, 120.0f, 30.0f / 196.0f, 60.0f / 96.0f, 0.95f);
        draw_intro_frame(2u, 200.0f + g_intro.name_x, 120.0f, 40.0f / 181.0f, 37.0f / 75.0f, 0.96f);
    }
}
