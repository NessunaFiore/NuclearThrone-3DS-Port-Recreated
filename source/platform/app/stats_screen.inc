/* Statistics and achievements screens. Part of main.c: it is included from there and is not compiled on its own. */

static const char *stats_race_name(unsigned race)
{
    size_t i;
    for (i = 0u; i < nt_playable_character_count; ++i)
        if (nt_playable_characters[i].race_id == race) return nt_playable_characters[i].name;
    return "?";
}

/* draw_stat: grey label ending at x, white value starting there. */
static void draw_stat(float x, float *y, const char *label, const char *value)
{
    draw_pause_line(x - 3.0f - nt_font_measure_width(1.0f, label), *y, label,
        C2D_Color32(125, 131, 141, 255));
    draw_pause_line(x + 3.0f, *y, value, BIG_WHITE);
    *y += 10.0f;
}

static void draw_stat_header(float x, float *y, const char *title)
{
    draw_pause_line(floorf(x - nt_font_measure_width(1.0f, title) * 0.5f), *y, title, BIG_WHITE);
    *y += 10.0f;
}

static void draw_stat_number(float x, float *y, const char *label, uint32_t value);

/* A special mode in three rows: title, mutant or area, and its kills with the number of runs. */
static void draw_stat_block(float x, float *y, const char *title, const char *label, const NtBestRun *run,
    bool hard, uint32_t runs)
{
    char text[32];
    draw_stat_header(x, y, title);
    nt_profile_map_name(text, sizeof(text), run, hard);
    draw_stat(x, y, label, text);
    snprintf(text, sizeof(text), "%lu   RUNS %lu", (unsigned long)run->kills, (unsigned long)runs);
    draw_stat(x, y, "KILLS", text);
    *y += 4.0f;
}

static void draw_stat_number(float x, float *y, const char *label, uint32_t value)
{
    char text[16];
    snprintf(text, sizeof(text), "%lu", (unsigned long)value);
    draw_stat(x, y, label, text);
}

static void draw_stat_run(float x, float *y, const char *label, const NtBestRun *run, bool hard)
{
    char text[24];
    nt_profile_map_name(text, sizeof(text), run, hard);
    draw_stat(x, y, label, text);
    draw_stat_number(x, y, "KILLS", run->kills);
}

/* scrDrawStats / scrDrawCharStats, plus a weekly block the original does not have. */
static unsigned g_achievement_row, g_achievement_top;
static uint8_t g_debug_armed; /* 1 unlock all, 2 reset: the button asks twice */
static C2D_SpriteSheet g_achievement_sheet;
static u64 g_achievement_open_ms;

#define ACH_ROWS 4u
#define ACH_ROW_Y 30.0f
#define ACH_ROW_H 52.0f

static const char *achievement_title(unsigned id)
{
    if (nt_unlock_achievement_hidden(&g_profile, id, nt_achievements[id].hidden != 0u))
        return text_column() == 1u ? "OCULTO" : "HIDDEN";
    return nt_achievements[id].name[text_column()];
}

static void render_achievements_top(void)
{
    draw_title_top(); /* the logo over the portal */
}

/* Words of `text` from x, at most `lines` lines of `width` pixels. */
static void draw_wrapped_left(float x, float y, const char *text, float width, unsigned lines,
    u32 color)
{
    char line[128];
    while (text && *text && lines--) {
        size_t used = 0u, fit = 0u;
        while (text[used] && text[used] != '\n' && used + 1u < sizeof(line)) {
            line[used] = text[used];
            ++used;
            if (text[used] == ' ' || text[used] == '\n' || !text[used]) {
                line[used] = '\0';
                if (fit && nt_font_measure_width(1.0f, line) > width) break;
                fit = used;
            }
        }
        if (!fit) fit = used;
        memcpy(line, text, fit);
        line[fit] = '\0';
        draw_pause_line(x, y, line, color);
        y += 10.0f;
        text += fit;
        while (*text == ' ' || *text == '\n') ++text;
    }
}

static void render_achievements_bottom(void)
{
    const unsigned ticks = (unsigned)((osGetTime() - g_achievement_open_ms) / 33u);
    const float grow = 1.0f - powf(0.6f, (float)(ticks < 20u ? ticks : 20u)); /* anim lerp 0.4 */
    unsigned i, count = 0u;
    char text[40];
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    for (i = 0u; i < NT_ACHIEVEMENT_COUNT; ++i)
        if (nt_unlock_has_achievement(&g_profile, i)) ++count;
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 20.0f, 14.0f, 0.95f, 0.9f);
    snprintf(text, sizeof(text), "%s %u/%u (%u%%)", text_column() == 1u ? "LOGROS" : "ACHIEVEMENTS",
        count, (unsigned)NT_ACHIEVEMENT_COUNT, count * 100u / NT_ACHIEVEMENT_COUNT);
    draw_pause_line(48.0f, 9.0f, text, BIG_WHITE);
    for (i = 0u; i < ACH_ROWS && g_achievement_top + i < NT_ACHIEVEMENT_COUNT; ++i) {
        const unsigned id = g_achievement_top + i;
        const float y = ACH_ROW_Y + (float)i * ACH_ROW_H;
        const bool got = nt_unlock_has_achievement(&g_profile, id);
        const bool hidden = nt_unlock_achievement_hidden(&g_profile, id,
            nt_achievements[id].hidden != 0u);
        C2D_DrawRectSolid(4.0f, y, 0.5f, 304.0f * grow, ACH_ROW_H - 3.0f,
            id == g_achievement_row ? C2D_Color32(60, 60, 72, 255) : C2D_Color32(24, 24, 30, 255));
        if (g_achievement_sheet && id * 2u + 1u < C2D_SpriteSheetCount(g_achievement_sheet)) {
            C2D_Sprite icon;
            C2D_ImageTint tint;
            C2D_SpriteFromSheet(&icon, g_achievement_sheet, id * 2u + (got ? 1u : 0u));
            if (icon.image.subtex) {
                C2D_SpriteSetCenter(&icon, 0.5f, 0.5f);
                C2D_SpriteSetPos(&icon, 30.0f, y + 24.0f);
                C2D_SpriteSetScale(&icon, 0.72f, 0.72f);
                C2D_SpriteSetDepth(&icon, 0.9f);
                if (hidden) {
                    C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 0.9f);
                    C2D_DrawSpriteTinted(&icon, &tint);
                } else C2D_DrawSprite(&icon);
            }
        }
        draw_pause_line(58.0f, y + 4.0f, achievement_title(id),
            got ? C2D_Color32(255, 240, 130, 255) : BIG_GRAY);
        if (!hidden)
            draw_wrapped_left(58.0f, y + 16.0f, nt_achievements[id].text[text_column()], 246.0f,
                3u, C2D_Color32(200, 212, 225, 255));
    }
    C2D_DrawRectSolid(312.0f, ACH_ROW_Y, 0.5f, 4.0f, ACH_ROWS * ACH_ROW_H,
        C2D_Color32(40, 40, 48, 255));
    C2D_DrawRectSolid(312.0f, ACH_ROW_Y + (float)g_achievement_top * ACH_ROWS * ACH_ROW_H /
        NT_ACHIEVEMENT_COUNT, 0.6f, 4.0f, ACH_ROWS * ACH_ROWS * ACH_ROW_H / NT_ACHIEVEMENT_COUNT,
        BIG_WHITE);
}

static void close_achievements(void)
{
    if (g_achievement_sheet) C2D_SpriteSheetFree(g_achievement_sheet);
    g_achievement_sheet = NULL;
    g_achievements_open = false;
}

static void achievements_input(u32 down, const touchPosition *touch)
{
    unsigned row = g_achievement_row;
    if (down & KEY_TOUCH) {
        const float tx = (float)touch->px, ty = (float)touch->py;
        if (tx < 44.0f && ty < ACH_ROW_Y) down |= KEY_B;
        else if (ty >= ACH_ROW_Y && ty < ACH_ROW_Y + ACH_ROWS * ACH_ROW_H)
            row = g_achievement_top + (unsigned)((ty - ACH_ROW_Y) / ACH_ROW_H);
    }
    if (down & KEY_B) { close_achievements(); ui_sound(NT_SND_sndClick); return; }
    if (down & KEY_DUP && row) --row;
    if (down & KEY_DDOWN) ++row;
    if (down & (KEY_DLEFT | KEY_L)) row = row > ACH_ROWS ? row - ACH_ROWS : 0u;
    if (down & (KEY_DRIGHT | KEY_R)) row += ACH_ROWS;
    if (row >= NT_ACHIEVEMENT_COUNT) row = NT_ACHIEVEMENT_COUNT - 1u;
    if (row != g_achievement_row) ui_sound(NT_SND_sndHover);
    g_achievement_row = row;
    if (row < g_achievement_top) g_achievement_top = row;
    else if (row >= g_achievement_top + ACH_ROWS) g_achievement_top = row - ACH_ROWS + 1u;
}

/* Only the mutants already unlocked are shown; entry 0 is the total. */
static unsigned stats_roster(uint8_t races[13])
{
    unsigned i, n = 0u;
    races[n++] = 0u;
    for (i = 0u; i < nt_playable_character_count && n < 13u; ++i)
        if (nt_unlock_has_race(&g_profile, nt_playable_characters[i].race_id))
            races[n++] = nt_playable_characters[i].race_id;
    return n;
}

static void render_stats_top(void)
{
    const bool en = g_language != NT_LANGUAGE_ES;
    const float lx = 118.0f, rx = 310.0f - view_pad() * 0.75f;
    NtRaceStats sum = {0};
    unsigned i, streak_race = 1u, fast_race = 1u, best_race = 1u, hard_race = 1u;
    unsigned picked = 0u, got = 0u, max = 0u, day_race = 1u, week_race = 1u;
    char text[32];
    float y = 48.0f, ry = 44.0f;
    for (i = 0u; i < NT_PROFILE_RACES; ++i) {
        const NtRaceStats *s = &g_profile.race[i];
        sum.kills += s->kills; sum.loops += s->loops; sum.runs += s->runs;
        sum.deaths += s->deaths; sum.wins += s->wins; sum.time_ticks += s->time_ticks;
        sum.hard_runs += s->hard_runs;
        sum.days += s->days; sum.weeks += s->weeks;
        if (s->day_best.kills > sum.day_best.kills) { sum.day_best = s->day_best; day_race = i + 1u; }
        if (s->week_best.kills > sum.week_best.kills) { sum.week_best = s->week_best; week_race = i + 1u; }
        if (s->best.kills > sum.best.kills) { sum.best = s->best; best_race = i + 1u; }
        if (s->hard_best.kills > sum.hard_best.kills) { sum.hard_best = s->hard_best; hard_race = i + 1u; }
        if (s->best_streak > sum.best_streak) { sum.best_streak = s->best_streak; streak_race = i + 1u; }
        if (s->fast_ticks && (!sum.fast_ticks || s->fast_ticks < sum.fast_ticks)) {
            sum.fast_ticks = s->fast_ticks; fast_race = i + 1u;
        }
    }
    {
        uint8_t races[13];
        if (g_stats_pick < stats_roster(races)) picked = races[g_stats_pick];
    }
    if (picked) sum = g_profile.race[picked - 1u];
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.5f, 400.0f, 40.0f, C2D_Color32(0, 0, 0, 255));
    draw_big_text(200.0f, 20.0f, en ? "STATS" : "ESTADÍSTICAS", BIG_GRAY);
    draw_stat_header(lx, &y, picked ? stats_race_name(picked) : "TOTAL");
    draw_stat_number(lx, &y, "KILLS", sum.kills);
    draw_stat_number(lx, &y, "LOOPS", sum.loops);
    draw_stat_number(lx, &y, "RUNS", sum.runs);
    draw_stat_number(lx, &y, "DEATHS", sum.deaths);
    draw_stat_number(lx, &y, "WINS", sum.wins);
    snprintf(text, sizeof(text), "%lu:%02lu:%02lu", (unsigned long)(sum.time_ticks / 108000u),
        (unsigned long)(sum.time_ticks / 1800u % 60u), (unsigned long)(sum.time_ticks / 30u % 60u));
    draw_stat(lx, &y, "TIME", text);
    nt_unlock_progress(&g_profile, picked, &got, &max);
    if (max) {
        snprintf(text, sizeof(text), "%02u%%", (got * 100u + max / 2u) / max);
        draw_stat(lx, &y, en ? "UNLOCKS" : "DESBLOQUEOS", text);
    }
    if (picked && sum.uniq) { /* scrDrawCharStats: the mutant's own counter */
        static const char *const labels[2][16] = {
            {0, "ROLLS", "DEFLECTS", "TELEKINESIS", "EXPLODED", "SNARE KILLS", 0, 0, "EATEN",
             "HEADLESS", "MOST ALLIES", "BEAM TIME", "IDPD KILLS", 0, "LUCK STREAK", "GAS VOLUMES"},
            {0, "RODADAS", "DESVÍOS", "TELEQUINESIS", "EXPLOTADOS", "MUERTES TRAMPA", 0, 0, "COMIDAS",
             "SIN CABEZA", "MÁX. ALIADOS", "TIEMPO DE RAYO", "BAJAS IDPD", 0, "RACHA DE SUERTE",
             "VOLUMEN DE GAS"}};
        const char *label = labels[en ? 0 : 1][picked < 16u ? picked : 0u];
        if (label) {
            if (picked == 3u || picked == 9u || picked == 11u) /* times */
                snprintf(text, sizeof(text), "%lu:%02lu", (unsigned long)(sum.uniq / 1800u),
                    (unsigned long)(sum.uniq / 30u % 60u));
            else
                snprintf(text, sizeof(text), "%lu",
                    (unsigned long)(picked == 15u ? sum.uniq / 1000000u : sum.uniq));
            draw_stat(lx, &y, label, text);
        }
    }
    y += 10.0f;
    if (sum.runs) {
        draw_stat_header(lx, &y, "BEST RUN");
        draw_stat_run(lx, &y, picked ? "AREA" : stats_race_name(best_race), &sum.best, false);
    }
    snprintf(text, sizeof(text), "%02lu:%02lu.%02lu", (unsigned long)(sum.fast_ticks / 1800u),
        (unsigned long)(sum.fast_ticks / 30u % 60u), (unsigned long)(sum.fast_ticks % 30u * 100u / 30u));
    if (picked) {
        if (sum.wins) { draw_stat(rx, &ry, "FASTEST", text); ry += 4.0f; }
        if (sum.best_streak) {
            draw_stat_header(rx, &ry, "STREAKS");
            draw_stat_number(rx, &ry, "CURRENT", sum.streak);
            draw_stat_number(rx, &ry, "BEST", sum.best_streak);
            ry += 4.0f;
        }
    } else if (sum.wins) {
        draw_stat_header(rx, &ry, "BEST STREAK");
        draw_stat_number(rx, &ry, stats_race_name(streak_race), sum.best_streak);
        ry += 4.0f;
        draw_stat_header(rx, &ry, "BEST TIME");
        draw_stat(rx, &ry, stats_race_name(fast_race), text);
        ry += 4.0f;
    }
    if (sum.days) /* scrDrawStats.gml: DAILY */
        draw_stat_block(rx, &ry, en ? "DAILY" : "DIARIA", picked ? "AREA" : stats_race_name(day_race),
            &sum.day_best, false, sum.days);
    if (sum.weeks)
        draw_stat_block(rx, &ry, en ? "WEEKLY" : "SEMANAL", picked ? "AREA" : stats_race_name(week_race),
            &sum.week_best, false, sum.weeks);
    if (g_profile.hard_unlocked && sum.hard_runs)
        draw_stat_block(rx, &ry, "HARD", picked ? "AREA" : stats_race_name(hard_race), &sum.hard_best, true,
            sum.hard_runs);
}

#define STATS_ICON_X 16.0f
#define STATS_ICON_STEP 24.0f
#define STATS_ICON_Y 216.0f
#define STATS_BUTTON_X 160.0f
#define STATS_BUTTON_Y 58.0f
#define STATS_BUTTON_H 40.0f

static uint8_t g_stats_button; /* 0 the portraits, 1 achievements, 2 reset */


/* DrawStats: the portraits (total first) and the back arrow over the portal. */
static void render_stats_bottom(void)
{
    const bool es = text_column() == 1u;
    const char *labels[2];
    uint8_t races[13];
    const unsigned count = stats_roster(races);
    unsigned i;
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_spiral(&g_title_spiral, 1, 160.0f, 110.0f, false);
    C2D_DrawRectSolid(0.0f, 190.0f, 0.5f, 320.0f, 50.0f, C2D_Color32(0, 0, 0, 255));
    labels[0] = es ? "LOGROS" : "ACHIEVEMENTS";
    labels[1] = g_debug_armed ? (es ? "¿SEGURO?" : "SURE?") : (es ? "REINICIAR" : "RESET");
    if (g_stats_button)
        draw_menu_splat(STATS_BUTTON_X,
            STATS_BUTTON_Y + (float)(g_stats_button - 1u) * STATS_BUTTON_H);
    for (i = 0u; i < 2u; ++i)
        draw_big_text(STATS_BUTTON_X,
            STATS_BUTTON_Y + (float)i * STATS_BUTTON_H - (g_stats_button == i + 1u ? 2.0f : 0.0f),
            labels[i], g_stats_button == i + 1u ? BIG_WHITE : BIG_GRAY);
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 24.0f, 19.0f, 0.95f, 1.2f);
    for (i = 0u; i < count; ++i) {
        const float x = STATS_ICON_X + (float)i * STATS_ICON_STEP;
        const bool chosen = i == g_stats_pick;
        const float y = STATS_ICON_Y - (chosen ? 2.0f : 0.0f);
        if (!i) { /* sprGeneralStats: three bars */
            const u32 ink = chosen ? BIG_WHITE : BIG_GRAY;
            C2D_DrawRectSolid(x - 7.0f, y - 8.0f, 0.9f, 3.0f, 16.0f, ink);
            C2D_DrawRectSolid(x - 2.0f, y, 0.9f, 3.0f, 8.0f, ink);
            C2D_DrawRectSolid(x + 3.0f, y - 3.0f, 0.9f, 3.0f, 11.0f, ink);
        } else if (g_charselect_sheet && races[i] - 1u < nt_charselect_atlas.icon_count) {
            C2D_Sprite icon;
            C2D_SpriteFromSheet(&icon, g_charselect_sheet,
                nt_charselect_atlas.icon_frame + races[i] - 1u);
            draw_pick(&icon, x, STATS_ICON_Y, 1.0f, chosen); /* above the black strip */
        }
    }
}

static void stats_input(u32 down, const touchPosition *touch)
{
    uint8_t races[13];
    const unsigned count = stats_roster(races);
    /* update_title() already steps the title spiral once a tick. */
    if (g_achievements_open) { achievements_input(down, touch); return; }
    {
        unsigned press = 0u; /* 1 achievements, 2 reset */
        if (down & KEY_DDOWN) g_stats_button = (uint8_t)((g_stats_button + 1u) % 3u);
        if (down & KEY_DUP) g_stats_button = (uint8_t)((g_stats_button + 2u) % 3u);
        if (down & (KEY_DUP | KEY_DDOWN)) { g_debug_armed = 0u; ui_sound(NT_SND_sndHover); }
        if ((down & KEY_A) && g_stats_button) press = g_stats_button;
        if (down & KEY_TOUCH) {
            const float tx = (float)touch->px, ty = (float)touch->py;
            const float first = STATS_BUTTON_Y - STATS_BUTTON_H * 0.5f;
            if (tx > 70.0f && tx < 250.0f && ty >= first && ty < first + STATS_BUTTON_H * 2.0f) {
                press = 1u + (unsigned)((ty - first) / STATS_BUTTON_H);
                if (press != g_stats_button) g_debug_armed = 0u;
                g_stats_button = (uint8_t)press;
            }
        }
        if (press == 1u) {
            g_achievements_open = true;
            g_achievement_open_ms = osGetTime();
            g_achievement_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_achievements.t3x");
            ui_sound(NT_SND_sndClick);
            return;
        }
        if (press == 2u) { /* asks twice */
            ui_sound(NT_SND_sndClick);
            if (!g_debug_armed) { g_debug_armed = 1u; return; }
            g_debug_armed = 0u;
            nt_unlock_reset(&g_profile);
            /* scrEraseProgress: the statistics go too, and the next new run is the tutorial again */
            memset(g_profile.race, 0, sizeof(g_profile.race));
            g_profile.bandit_kills = 0u;
            g_settings.percent[NT_SETTING_TUTORIAL] = 100u;
            save_settings();
            g_stats_pick = 0u;
            save_profile();
            return;
        }
        if (down & (KEY_TOUCH | KEY_B | KEY_DLEFT | KEY_DRIGHT | KEY_L | KEY_R)) g_debug_armed = 0u;
    }
    if (g_stats_pick >= count) g_stats_pick = 0u;
    if (!g_charselect_sheet)
        g_charselect_sheet = C2D_SpriteSheetLoad(nt_charselect_atlas.charselect_romfs_path);
    if (down & (KEY_DRIGHT | KEY_R)) { g_stats_pick = (g_stats_pick + 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & (KEY_DLEFT | KEY_L)) { g_stats_pick = (g_stats_pick + count - 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & KEY_TOUCH) {
        const float tx = (float)touch->px, ty = (float)touch->py;
        if (tx < 48.0f && ty < 40.0f) down |= KEY_B;
        else if (ty >= 196.0f) {
            const unsigned pick = (unsigned)((tx - STATS_ICON_X + STATS_ICON_STEP * 0.5f) / STATS_ICON_STEP);
            if (pick < count) { g_stats_pick = pick; ui_sound(NT_SND_sndClick); }
        }
    }
    if (down & KEY_B) { g_stats_open = false; ui_sound(NT_SND_sndClick); }
}
