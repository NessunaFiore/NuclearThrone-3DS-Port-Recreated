/* Choosing a mutation, an ultra or a crown. Part of main.c: it is included from there and is not compiled on its own. */

/* The seven offers in one row; shared by the drawing and the touch hit test. */
static void crown_offer_position(unsigned index, unsigned count, float *x, float *y)
{
    *x = 160.0f + ((float)index - (float)(count - 1u) * 0.5f) * 44.0f;
    *y = 72.0f;
}

static void render_mutation_select_top(void)
{
    /* LevCont/Draw_0.gml: spiral with the mutant spinning in it, the banner sliding in from
       the right and the subtitle from above, both eased by lerp(appear, 0, 0.75). */
    static u64 seen_ms;
    static float appear;
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const bool is_crown = g_game.crown_screen_active != 0u; /* LevCont/Draw_0: sprPickCrownText */
    const unsigned hdr_frame = is_crown ? nt_mutation_atlas.pick_crown_text_frame :
        is_ultra ? nt_mutation_atlas.level_ultra_text_frame : nt_mutation_atlas.level_up_text_frame;
    const unsigned hdr_count = is_crown ? nt_mutation_atlas.pick_crown_text_count :
        is_ultra ? nt_mutation_atlas.level_ultra_text_count : nt_mutation_atlas.level_up_text_count;
    const unsigned picks = is_ultra ? g_game.ultrapoints : g_game.skillpoints;
    const u64 now = osGetTime();
    char line[48];
    if (now - seen_ms > 200u) {
        unsigned warm;
        nt_spiral_init(&g_levelup_spiral, current_area_id());
        for (warm = 0u; warm < 90u; ++warm) nt_spiral_step(&g_levelup_spiral);
        appear = 120.0f;
    }
    seen_ms = now;
    nt_spiral_step(&g_levelup_spiral);
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_levelup_spiral, current_area_id(), 200.0f, 126.0f, true);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.5f, 400.0f, 24.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 216.0f, 0.5f, 400.0f, 24.0f, C2D_Color32(0, 0, 0, 255));
    /* LevCont/Draw_0: subimage 2, the green one (0 is the white flash), outlined in black. */
    if (g_mutation_sheet && hdr_count &&
        hdr_frame + (hdr_count > 2u ? 2u : 0u) < C2D_SpriteSheetCount(g_mutation_sheet)) {
        static const int8_t offset[4][2] = {{1, 1}, {1, 0}, {0, 1}, {0, 0}};
        C2D_Sprite sp;
        C2D_ImageTint black;
        unsigned pass;
        C2D_SpriteFromSheet(&sp, g_mutation_sheet, hdr_frame + (hdr_count > 2u ? 2u : 0u));
        C2D_PlainImageTint(&black, C2D_Color32(0, 0, 0, 255), 1.0f);
        if (sp.image.subtex) for (pass = 0u; pass < 4u; ++pass) {
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, floorf(200.0f + appear) + offset[pass][0], 34.0f + offset[pass][1]);
            C2D_SpriteSetScale(&sp, 1.5f, 1.5f);
            C2D_SpriteSetDepth(&sp, 0.6f + 0.001f * (float)pass);
            if (pass < 3u) C2D_DrawSpriteTinted(&sp, &black);
            else C2D_DrawSprite(&sp);
        }
    }
    if (is_crown)
        snprintf(line, sizeof(line), "%s", g_language == NT_LANGUAGE_ES ?
            "ELIGE CON CUIDADO" : "CHOOSE WISELY");
    else if (g_language == NT_LANGUAGE_ES)
        snprintf(line, sizeof(line), "ELIGE %u %s", picks, is_ultra ? "ULTRA" : "MUTACIONES");
    else
        snprintf(line, sizeof(line), "SELECT %u %s", picks, is_ultra ? "ULTRA" : "MUTATIONS");
    draw_nt_font_text(200.0f - nt_font_measure_width(1.2f, line) * 0.5f, floorf(58.0f - appear),
        1.2f, line, C2D_Color32(125, 131, 141, 255));
    appear *= 0.25f;
}

/* One centred line per '\n', each shrunk on its own to fit; '@x' colour codes take no room. */
static void draw_card_description(float center_x, float y, const char *text)
{
    while (text && *text) {
        char line[192], plain[192];
        size_t used = 0u, visible = 0u, i;
        float width, scale = 1.0f;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
        }
        line[used] = '\0';
        for (i = 0u; i < used; ++i) {
            if (line[i] == '@' && line[i + 1u]) { ++i; continue; }
            plain[visible++] = line[i];
        }
        plain[visible] = '\0';
        width = nt_font_measure_width(1.0f, plain);
        if (width > 304.0f) scale = 304.0f / width;
        draw_colored_gml_text(center_x - width * scale * 0.5f, y, 0.2f, scale * 0.4f, line,
            C2D_Color32(235, 242, 250, 255));
        y += 12.0f;
        text += used;
        while (*text == '\n') ++text;
    }
}

#define CARD_LINES 8u

/* Word wrap for the mutation card. '@x' colour codes take no room and carry over to the next line. */
static unsigned card_wrap(const char *text, float max_w, char lines[CARD_LINES][96])
{
    unsigned n = 0u;
    char colour = 0;
    while (text && *text && n < CARD_LINES) {
        char line[96], plain[96];
        size_t used = 0u, seen = 0u;
        if (colour) { line[used++] = '@'; line[used++] = colour; }
        plain[0] = '\0';
        while (*text && *text != '\n') {
            size_t u = used, v = seen;
            char c = colour;
            const char *s = text;
            if (*s == ' ' && v + 1u < sizeof(plain)) { line[u++] = ' '; plain[v++] = ' '; ++s; }
            while (*s && *s != ' ' && *s != '\n' && u + 3u < sizeof(line)) {
                if (*s == '@' && s[1]) { c = s[1]; line[u++] = *s++; line[u++] = *s++; continue; }
                line[u++] = *s; plain[v++] = *s++;
            }
            plain[v] = '\0';
            if (seen && nt_font_measure_width(1.0f, plain) > max_w) break;
            if (s == text) break;
            used = u; seen = v; colour = c; text = s;
        }
        line[used] = '\0';
        memcpy(lines[n++], line, used + 1u);
        while (*text == ' ') ++text;
        if (*text == '\n') ++text;
    }
    return n;
}

/* Name and effect of the highlighted card, at whole-number font scales so the pixel letters stay even. */
static void draw_card_text(float ty, const char *name, const char *desc, u32 title_col)
{
    char lines[CARD_LINES][96];
    const float name_scale = nt_font_measure_width(2.0f, name) <= 308.0f ? 2.0f : 1.0f;
    float scale = 2.0f, step = 16.0f, y = ty + 20.0f;
    unsigned i, n = card_wrap(desc, 154.0f, lines); /* 2x: at most four lines fit above the ammo */
    if (n > 4u) {
        scale = 1.0f;
        step = 10.0f;
        n = card_wrap(desc, 308.0f, lines);
        if (n > 6u) n = 6u;
    }
    draw_nt_font_text(floorf(160.0f - nt_font_measure_width(name_scale, name) * 0.5f), floorf(ty),
        name_scale, name, title_col);
    for (i = 0u; i < n; ++i) {
        char plain[96];
        size_t k, v = 0u;
        for (k = 0u; lines[i][k]; ++k) {
            if (lines[i][k] == '@' && lines[i][k + 1u]) { ++k; continue; }
            plain[v++] = lines[i][k];
        }
        plain[v] = '\0';
        draw_nt_font_text(floorf(160.0f - nt_font_measure_width(scale, plain) * 0.5f), floorf(y),
            scale, lines[i], C2D_Color32(235, 242, 250, 255));
        y += step;
    }
}

static const char *butt_race_name(unsigned race)
{
    size_t i;
    if (race == NT_RACE_SKELETON) return "SKELETON";
    if (race == NT_RACE_FROG) return "FROG";
    for (i = 0u; i < nt_playable_character_count; ++i)
        if (nt_playable_characters[i].race_id == race) return nt_playable_characters[i].name;
    return "";
}

/* SkillIcon/Draw_0.gml:22-49: Throne Butt's card says what it does for this mutant; with two different
   mutants, one line for each. */
static const char *throne_butt_text(unsigned language)
{
    static char both[256];
    const unsigned host = g_game.player_race_id;
    const unsigned guest = g_game.active_player_count > 1u ? g_game.partner.state.race_id : host;
    const char *first = nt_throne_butt_text(host, language);
    const char *second = nt_throne_butt_text(guest, language);
    if (host == guest || !first || !second) return first;
    (void)snprintf(both, sizeof(both), "%s - %s\n%s - %s", butt_race_name(host), first,
        butt_race_name(guest), second);
    return both;
}

static void render_mutation_select_bottom(void)
{
    /* Bottom screen: mutation/ultra icons row on upper half + centered name & explanation below in fntM1
       with smooth slide-in transition when navigating! */
    static unsigned s_last_sel = 999u;
    static float s_slide_y = 0.0f;
    unsigned i;
    const bool is_crown = g_game.crown_screen_active != 0u;
    const unsigned n = is_crown ? g_game.crown_offer_count : g_game.mutation_offer_count;
    const unsigned sel = n ? (g_mutation_cursor % n) : 0u;
    const bool is_ultra = g_game.ultra_screen_active != 0u;
    const char *sel_name = NULL, *sel_desc = NULL;
    const char *official_name = NULL, *official_desc = NULL;
    const unsigned language = g_settings.percent[NT_SETTING_LANGUAGE];
    if (sel != s_last_sel) {
        s_last_sel = sel;
        s_slide_y = 12.0f;
    } else if (s_slide_y > 0.2f) {
        s_slide_y *= 0.72f;
    } else {
        s_slide_y = 0.0f;
    }
    if (n && is_crown) {
        const NtCrownData *cd = nt_crown_by_id(g_game.crown_offers[sel]);
        if (cd) {
            sel_name = g_language == NT_LANGUAGE_ES ? cd->name_es : cd->name_en;
            sel_desc = g_language == NT_LANGUAGE_ES ? cd->desc_es : cd->desc_en;
        }
    } else if (n) {
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.ultra_race, g_game.mutation_offers[sel]);
            if (ud) {
                sel_name = g_language == NT_LANGUAGE_ES ? ud->name_es : ud->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? ud->desc_es : ud->desc_en;
                official_name = nt_ultra_text(ud->race_id, ud->ultra_num, language, 0);
                official_desc = nt_ultra_text(ud->race_id, ud->ultra_num, language, 1);
            }
        } else {
            const NtMutationData *md = nt_mutation_by_id(g_game.mutation_offers[sel]);
            if (md) {
                sel_name = g_language == NT_LANGUAGE_ES ? md->name_es : md->name_en;
                sel_desc = g_language == NT_LANGUAGE_ES ? md->desc_es : md->desc_en;
                official_name = nt_mutation_text(md->id, language, 0);
                official_desc = nt_mutation_text(md->id, language, 1);
                if (md->id == NT_MUT_THRONE_BUTT) {
                    const char *butt = throne_butt_text(language);
                    if (butt) official_desc = butt;
                }
            }
        }
        if (official_name) sel_name = official_name;
        if (official_desc) sel_desc = official_desc;
    }
    /* Mutation / Ultra icons row on bottom screen (touchable or D-Pad / Stick / L / R) */
    for (i = 0u; is_crown && i < n; ++i) {
        float x, y;
        crown_offer_position(i, n, &x, &y);
        draw_ui_pick(UI_CROWNS + g_game.crown_offers[i], x, i == sel ? y - 4.0f : y + 4.0f, i == sel);
    }
    for (i = 0u; !is_crown && i < n; ++i) {
        const uint8_t offer_val = g_game.mutation_offers[i];
        const float step = (n >= 5u) ? 58.0f : (is_ultra ? 84.0f : 68.0f);
        const float cx = 160.0f + ((float)i - (float)(n - 1u) * 0.5f) * step;
        const float cy = (i == sel) ? 68.0f : 76.0f;
        unsigned frame_idx = 0u;
        bool has_icon = false;
        if (is_ultra) {
            const NtUltraData *ud = nt_ultra_find(g_game.ultra_race, offer_val);
            if (ud && ud->race_id == 0u && g_mutation_sheet && ud->eg_icon_frame < nt_mutation_atlas.coop_skill_icon_count) {
                frame_idx = nt_mutation_atlas.coop_skill_icon_frame + ud->eg_icon_frame; /* sprCoopSkillIcon */
                has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
            } else if (ud && g_mutation_sheet && ud->eg_icon_frame < nt_mutation_atlas.eg_skill_icon_count) {
                frame_idx = nt_mutation_atlas.eg_skill_icon_frame + ud->eg_icon_frame;
                has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
            }
        } else if (g_mutation_sheet && offer_val < nt_mutation_atlas.skill_icon_count) {
            frame_idx = nt_mutation_atlas.skill_icon_frame + offer_val;
            has_icon = frame_idx < C2D_SpriteSheetCount(g_mutation_sheet);
        }
        if (has_icon) {
            C2D_Sprite sp;
            C2D_ImageTint tint;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, frame_idx);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, cx, cy);
                C2D_SpriteSetScale(&sp, i == sel ? 1.85f : 1.4f, i == sel ? 1.85f : 1.4f);
                if (i == sel) {
                    C2D_DrawSprite(&sp);
                } else {
                    C2D_PlainImageTint(&tint, C2D_Color32(130, 140, 150, 255), 0.45f);
                    C2D_DrawSpriteTinted(&sp, &tint);
                }
            }
        }
    }
    if (sel_name && sel_desc) {
        const u32 title_col = is_ultra ? C2D_Color32(140, 255, 110, 255) : C2D_Color32(255, 245, 130, 255);
        if (g_font_sheet) {
            g_font_outline = true; /* the portal's debris and bolts pass behind this text */
            draw_card_text(100.0f + s_slide_y, sel_name, sel_desc, title_col);
            g_font_outline = false;
        }
    }
    if (g_coop_link && !coop_may_choose()) { /* the other player is choosing */
        const char *wait = g_language == NT_LANGUAGE_ES ? "ELIGE EL OTRO JUGADOR" : "THE OTHER PLAYER CHOOSES";
        draw_nt_font_text(160.0f - nt_font_measure_width(1.0f, wait) * 0.5f, 214.0f, 1.0f, wait,
            C2D_Color32(180, 188, 198, 255));
    }
}
