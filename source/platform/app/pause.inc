/* The pause screen on top. Part of main.c: it is included from there and is not compiled on its own. */

static float draw_centered_text(float center_x, float y, const char *text, float max_width, u32 color)
{
    char line[128];
    while (text && *text) {
        size_t used = 0u, fit = 0u;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
            if (text[used] == ' ' || text[used] == '\n' || !text[used]) {
                line[used] = '\0';
                if (fit && nt_font_measure_width(1.0f, line) > max_width) break;
                fit = used;
            }
        }
        if (!fit) fit = used; /* one word longer than the buffer */
        memcpy(line, text, fit);
        line[fit] = '\0';
        draw_pause_line(floorf(center_x - nt_font_measure_width(1.0f, line) * 0.5f), y, line, color);
        y += 11.0f;
        text += fit;
        while (*text == ' ' || *text == '\n') ++text;
    }
    return y;
}

/* Small game font, shrunk when a translation is longer than its column. */
static void draw_fit_line(float x, float y, const char *text, u32 color, float max_w)
{
    const float width = nt_font_measure_width(1.0f, text);
    if (g_font_sheet)
        draw_nt_font_text(x, y, width > max_w ? max_w / width : 1.0f, text, color);
}

static void draw_pause_line(float x, float y, const char *line, u32 color)
{
    if (g_font_sheet) {
        draw_nt_font_text(x, y, 1.0f, line, color);
    } else {
        C2D_Text text;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&text, g_text_buffer, line);
        C2D_DrawText(&text, C2D_WithColor, x, y, 0.95f, 0.40f, 0.40f, color);
    }
}

/* Option rows of the pause menu (D-Pad Up/Down selects, Left/Right changes). */
/* Pause, top screen: who, where and how far (character portrait, area bar, kills). */
static void render_pause_screen(void)
{
    const unsigned race = g_game.player_race_id;
    const int area = g_game.current_area_id;
    char line[64];
    /* scrGamePause.gml + UberCont/Draw_0.gml:66-112: the frozen level and the portrait
       darken together; splats, letterbox, title and road map stay bright. */
    static uint32_t seen_frame, drawn;
    uint32_t anim;
    float slide;
    /* counted in drawn frames: a slow frame can no longer restart the animation at its empty first image */
    if (g_render_frame - seen_frame > 2u) drawn = 0u;
    seen_frame = g_render_frame;
    g_pause_frame = drawn++;
    anim = g_pause_frame > 3u ? 3u : g_pause_frame;
    slide = g_pause_frame == 0u ? -180.0f : g_pause_frame == 1u ? -90.0f :
        g_pause_frame == 2u ? 2.0f : 0.0f;
    /* Painter's order with no depth test (UberCont/Draw_0.gml): the frozen level, the portrait, then
       one 0.7 black rectangle over both, then splats, title and road map. Depth ordering hid or
       boxed the portrait before. */
    C2D_Flush();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    g_portrait_lift = 36.0f; /* above the black splats so they do not hide it */
    /* scrCampfireMenuCreate.gml:366: a Chicken paused without a head has its own portrait. */
    g_portrait_headless = race == NT_RACE_CHICKEN && g_game.players[0].active && g_game.players[0].headless;
    draw_corner_portrait(race, slide, 0.5f);
    g_portrait_headless = false;
    g_portrait_lift = 0.0f;
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 178));
    if (extra_sheet()) {
        C2D_Sprite s;
        Tex3DS_SubTexture mirror;
        unsigned side;
        for (side = 0u; side < 2u; ++side) { /* sprCharSplat in both bottom corners */
            C2D_SpriteFromSheet(&s, extra_sheet(), NT_EXTRA_CHAR_SPLAT_FRAME + anim);
            if (!s.image.subtex) continue;
            C2D_SpriteSetCenter(&s, 0.0f, 1.0f); /* origin (0, 64) */
            if (side) { /* mirrored: swap the texture columns and anchor the right edge */
                mirror = *s.image.subtex;
                mirror.left = s.image.subtex->right;
                mirror.right = s.image.subtex->left;
                s.image.subtex = &mirror;
                C2D_SpriteSetPos(&s, 400.0f - view_pad() - (float)mirror.width, 209.0f);
            } else {
                C2D_SpriteSetPos(&s, view_pad(), 209.0f);
            }
            C2D_SpriteSetDepth(&s, 0.905f);
            C2D_DrawSprite(&s);
        }
        /* scrDrawLetterbox: torn 36px bars, 320 wide plus a solid margin. */
        C2D_DrawRectSolid(0.0f, 0.0f, 0.915f, 80.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
        C2D_DrawRectSolid(320.0f, 204.0f, 0.915f, 80.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
        C2D_SpriteFromSheet(&s, extra_sheet(), NT_EXTRA_LETTERBOX_FRAME + anim);
        C2D_SpriteSetPos(&s, 80.0f, -1.0f);
        C2D_SpriteSetScale(&s, 1.0f, 36.0f / 35.0f);
        C2D_SpriteSetDepth(&s, 0.915f);
        C2D_DrawSprite(&s);
        C2D_SpriteSetPos(&s, 320.0f, 241.0f);
        C2D_SpriteSetRotation(&s, 3.14159265f);
        C2D_DrawSprite(&s);
    }
    draw_big_text(200.0f, 66.0f, tr(NT_STR_PAUSED), BIG_WHITE);
    draw_ui_sprite(UI_SPLAT, 156.0f, 108.0f, 0.93f, 1.0f);
    draw_ui_sprite(UI_SPLAT, 252.0f, 108.0f, 0.93f, 1.0f);
    nt_area_map_name(area, g_game.current_subarea, (unsigned)g_loops, line, sizeof(line));
    draw_pause_line(134.0f, 107.0f, line, BIG_WHITE); /* scrDrawRoadmap: inside its splat */
    draw_ui_sprite(UI_KILLS, 228.0f, 111.0f, 0.95f, 1.0f);
    snprintf(line, sizeof(line), "%u", (unsigned)g_game.enemies_killed);
    draw_pause_line(237.0f, 107.0f, line, BIG_WHITE);
    draw_roadmap(200.0f, 140.0f);
    draw_clock();
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

/* Co-op: the guest's console pauses on the guest's own mutant and skin. */
static void render_pause_top(void)
{
    const bool guest = g_coop_link && g_game.active_player_count > 1u && g_coop_role == NT_COOP_ROLE_GUEST;
    const uint8_t host_skin = g_run_skin;
    if (guest) {
        nt_game_draw_swap_partner(&g_game, true);
        g_run_skin = g_coop_partner_skin;
    }
    render_pause_screen();
    if (guest) {
        g_run_skin = host_skin;
        nt_game_draw_swap_partner(&g_game, false);
    }
}

static void draw_portrait_sprite(const C2D_Sprite *portrait)
{
    C2D_Sprite mirrored = *portrait;
    mirrored.params.pos.x += view_pad(); /* inside the 4:3 view */
    portrait = &mirrored;
    if (g_portrait_mirror) { /* the other player's portrait: flipped, flush against the right edge */
        const float w = portrait->params.pos.w, h = portrait->params.pos.h;
        C2D_SpriteSetCenter(&mirrored, 0.5f, 0.5f); /* flip about the centre: a negative width alone is culled */
        /* pos.x already carries the pad, so mirroring lands the same distance from the right edge */
        C2D_SpriteSetPos(&mirrored, 400.0f - portrait->params.pos.x - w * 0.5f, portrait->params.pos.y + h * 0.5f);
        C2D_SpriteSetScale(&mirrored, -1.0f, 1.0f);
    }
    if (g_portrait_dim > 0.0f) {
        C2D_ImageTint tint;
        C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), g_portrait_dim);
        C2D_DrawSpriteTinted(portrait, &tint);
    } else {
        C2D_DrawSprite(portrait);
    }
}

/* sprBigPortrait flush against the bottom left corner (its frames have empty margins). */
static void draw_corner_portrait(unsigned race, float slide, float depth)
{
    static const uint8_t left_pad[12] = {15, 25, 38, 34, 50, 13, 1, 30, 9, 1, 9, 18};
    static const uint8_t bottom[12] = {196, 190, 188, 191, 196, 192, 197, 189, 195, 194, 197, 197};
    C2D_Sprite portrait;
    if (!g_charselect_sheet) /* the pause and level-up screens need it too */
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
    /* scrCampfireMenuCreate.gml:369: Rebel B puts the hood up in the Frozen City (pause and level-up). */
    const bool hooded = !g_char_select_mode && race == NT_RACE_REBEL && g_run_skin == 1u &&
        g_game.current_area_id == 5;
    if (g_charselect_sheet && (g_portrait_headless || hooded)) { /* both sit after the hidden art */
        const size_t frame = (size_t)nt_charselect_atlas.hidden_frame +
            (g_portrait_headless ? 4u + (g_run_skin ? 1u : 0u) : 6u);
        if (frame < C2D_SpriteSheetCount(g_charselect_sheet)) {
            C2D_SpriteFromSheet(&portrait, g_charselect_sheet, frame);
            if (!portrait.image.subtex) return;
            C2D_SpriteSetPos(&portrait, slide, 240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
            C2D_SpriteSetDepth(&portrait, depth);
            draw_portrait_sprite(&portrait);
            return;
        }
    }
    if (g_charselect_sheet && (race == NT_RACE_SKELETON || race == NT_RACE_FROG)) {
        C2D_SpriteFromSheet(&portrait, g_charselect_sheet,
            nt_charselect_atlas.hidden_frame + race - NT_RACE_SKELETON);
        if (!portrait.image.subtex) return;
        C2D_SpriteSetPos(&portrait, slide,
            240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
        C2D_SpriteSetDepth(&portrait, depth);
        draw_portrait_sprite(&portrait);
        return;
    }
    if (!g_charselect_sheet || race < 1u || race > 12u ||
        race > nt_charselect_atlas.portrait_count) return;
    if ((g_portrait_skin_override >= 0 ? (uint8_t)g_portrait_skin_override : (g_char_select_mode ? g_skin[race - 1u] : g_run_skin)) &&
        g_skin_sheet) {
        /* trimmed art: flush with the corner */
        C2D_SpriteFromSheet(&portrait, g_skin_sheet, race - 1u);
        if (!portrait.image.subtex) return;
        C2D_SpriteSetPos(&portrait, slide, 240.0f - g_portrait_lift - (float)portrait.image.subtex->height);
        C2D_SpriteSetDepth(&portrait, depth);
        draw_portrait_sprite(&portrait);
        return;
    }
    C2D_SpriteFromSheet(&portrait, g_charselect_sheet, nt_charselect_atlas.portrait_frame + race - 1u);
    if (!portrait.image.subtex) return;
    C2D_SpriteSetPos(&portrait, slide - (float)left_pad[race - 1u],
        240.0f - g_portrait_lift - (float)bottom[race - 1u]);
    C2D_SpriteSetDepth(&portrait, depth);
    draw_portrait_sprite(&portrait);
}

/* One player's marker: sprMapIcon at its real size, headless Chicken included. */
static void draw_roadmap_icon(unsigned race, unsigned skin, bool headless, float x, float y, float depth)
{
    C2D_Sprite icon;
    size_t frame;
    /* scrDrawRoadmap.gml:189: Rebel B's hooded icon while in the Frozen City. */
    const bool hooded = race == NT_RACE_REBEL && skin == 1u && current_area_id() == 5;
    const C2D_SpriteSheet sheet = race >= 1u && race <= 12u ?
        (headless || hooded ? extra_sheet() : g_ui_sheet) : g_charselect_sheet;
    if (hooded) frame = NT_EXTRA_MAPICON_HOODED_FRAME;
    else if (race >= 1u && race <= 12u && !headless) frame = (skin ? UI_MAP_ICON_B : UI_MAP_ICON) + race - 1u;
    else if (race == NT_RACE_CHICKEN) frame = NT_EXTRA_MAPICON_HEADLESS_FRAME + (skin ? 1u : 0u);
    else if (race == NT_RACE_SKELETON || race == NT_RACE_FROG) /* sprMapIcon frames 26 and 28 */
        frame = (size_t)nt_charselect_atlas.hidden_frame + 2u + race - NT_RACE_SKELETON;
    else return;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&icon, sheet, frame);
    if (!icon.image.subtex) return;
    C2D_SpriteSetCenter(&icon, 0.5f, 0.5f);
    C2D_SpriteSetPos(&icon, floorf(x), floorf(y));
    C2D_SpriteSetScale(&icon, 1.0f, 1.0f);
    C2D_SpriteSetDepth(&icon, depth);
    C2D_DrawSprite(&icon);
}

/* scrDrawRoadmap at twice the GML size, centred: white track, visited path coloured by loop,
   secret areas as a detour below. */
static void draw_roadmap(float center_x, float y)
{
    const float x0 = floorf(center_x - (float)(NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT));
    const u32 black = C2D_Color32(0, 0, 0, 255);
    const u32 loop_colors[4] = {C2D_Color32(200, 44, 44, 255), C2D_Color32(188, 200, 44, 255),
        C2D_Color32(44, 200, 104, 255), C2D_Color32(44, 118, 200, 255)};
    float px = x0, py = y, gx = 0.0f;
    unsigned i, pass;
    int area;
    /* The platform's level, which changes all at once: the core's is stale while a level loads. */
    nt_route_update(&g_route, current_area_id(), g_subarea, g_loops, g_game.run_ticks);
    C2D_DrawRectSolid(x0 + 2.0f, y + 2.0f, 0.93f, NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f, 2.0f, black);
    C2D_DrawRectSolid(x0, y, 0.932f, NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f, 2.0f, BIG_WHITE);
    for (area = 1; area <= 7; ++area) { /* sprMapDot (3x3) where each area starts */
        const float x = x0 + (float)(nt_route_x(area, 1, 0) * 2);
        C2D_DrawRectSolid(x - 2.0f, y - 0.0f, 0.934f, 6.0f, 6.0f, black);
        C2D_DrawRectSolid(x - 2.0f, y - 2.0f, 0.936f, 6.0f, 6.0f, BIG_WHITE);
    }
    draw_ui_scaled(UI_MAP_CROWN, x0 + NT_ROUTE_LEVELS * NT_ROUTE_SEGMENT * 2.0f + 4.0f, y, 0.938f, 1.0f);
    for (pass = 0u; pass < 2u; ++pass) { /* all the shadows first, then the coloured path */
        px = x0; py = y; gx = 0.0f;
        for (i = 0u; i < g_route.count; ++i) {
            const NtRoutePoint *point = &g_route.point[i];
            const u32 color = pass ? loop_colors[point->loop % 4u] : black;
            const float drop = pass ? 0.0f : 2.0f, depth = pass ? 0.95f : 0.94f;
            const bool secret = point->area >= 100u;
            float nx, ny;
            if (i && point->loop != g_route.point[i - 1u].loop) { px = x0; py = y; gx = 0.0f; }
            gx = (float)nt_route_x(point->area, point->subarea, (int)gx);
            nx = x0 + gx * 2.0f;
            ny = y + (secret ? 20.0f : 0.0f); /* (segment + 1) below, twice */
            C2D_DrawLine(px + drop, py + 1.0f + drop, color, nx + drop, ny + 1.0f + drop, color, 2.0f, depth);
            if (secret) /* sprMapDotOut, 4x4 */
                C2D_DrawRectSolid(nx - 3.0f + drop, ny - 3.0f + drop, depth + 0.005f, 8.0f, 8.0f, color);
            else if (point->subarea == 1u)
                C2D_DrawRectSolid(nx - 2.0f + drop, ny - 2.0f + drop, depth + 0.005f, 6.0f, 6.0f, color);
            px = nx;
            py = ny;
        }
    }
    /* Each player's icon; in co-op they sit 3 GML pixels up-left and down-right of the spot. */
    {
        const bool duo = g_game.active_player_count > 1u;
        const bool swapped = g_game.partner_in_turn != 0u;
        unsigned seat;
        for (seat = 0u; seat < (duo ? 2u : 1u); ++seat) {
            const float off = duo ? (seat ? 3.0f : -3.0f) : 0.0f; /* _perplayer_offsets */
            if (duo) nt_game_draw_swap_partner(&g_game, seat != 0u);
            draw_roadmap_icon(g_game.player_race_id, seat ? g_coop_partner_skin : g_run_skin,
                g_game.players[0].active && g_game.players[0].headless != 0u,
                px + off, py + off, seat ? 0.975f : 0.97f);
        }
        if (duo) nt_game_draw_swap_partner(&g_game, swapped);
    }
}

static void render_pause_corners(void)
{
    static const NtStr names[4] =
        {NT_STR_PAUSE_MENU, NT_STR_SETTINGS, NT_STR_RETRY, NT_STR_RESUME};
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_side_art();
    /* Splash first: glyph quads write depth and would cut boxes into a later splash. */
    draw_menu_splat(g_pause_corner % 2u ? 238.0f : 78.0f, g_pause_corner / 2u ? 196.0f : 44.0f);
    for (i = 0u; i < 4u; ++i)
    {
        /* scrMakePauseButtons: appear = 1, 3, 2, 3 (menu, settings, retry, resume). */
        static const uint8_t appear[4] = {1u, 3u, 2u, 3u};
        const float drop = appear[i] > g_pause_frame ? (float)(appear[i] - g_pause_frame) : 0.0f;
        draw_big_fit(i % 2u ? 238.0f : 78.0f, (i / 2u ? 196.0f : 44.0f) + drop, tr(names[i]),
            g_pause_corner == i ? BIG_WHITE : BIG_GRAY, 150.0f);
    }
    if (osGetTime() - g_saved_ms < 1000u)
        draw_saving_icon(304.0f, 224.0f, (unsigned)(osGetTime() / 66u));
}
