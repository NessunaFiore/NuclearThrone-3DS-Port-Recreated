/* The menu that chooses the kind of run. Part of main.c: it is included from there and is not compiled on its own. */

#define MODE_ROW_Y 54.0f
#define MODE_ROW_H 44.0f

static bool mode_available(unsigned row)
{
    /* Debug Run may always try Hard. Daily and weekly ask the ranking server (Hito 13). */
    if (row >= 2u) return !g_debug_run_mode; /* Debug Run has no daily or weekly */
    return row == 0u || (g_profile.hard_unlocked || g_debug_run_mode);
}

static void render_mode_bottom(void)
{
    const bool english = g_language != NT_LANGUAGE_ES;
    const char *names[4];
    unsigned i;
    names[0] = "NORMAL";
    names[1] = english ? "HARD" : "DIFÍCIL";
    names[2] = english ? "DAILY" : "DIARIA";
    names[3] = english ? "WEEKLY" : "SEMANAL";
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    draw_menu_splat(160.0f, MODE_ROW_Y + (float)g_mode_row * MODE_ROW_H);
    for (i = 0u; i < (g_debug_run_mode ? 2u : 4u); ++i)
        draw_big_text(160.0f, MODE_ROW_Y + (float)i * MODE_ROW_H - (i == g_mode_row ? 2.0f : 0.0f),
            names[i], !mode_available(i) ? BIG_DARK : i == g_mode_row ? BIG_WHITE : BIG_GRAY);
}

/* Returns when a mode was chosen (opens the character select) or B closed the menu. */
static void mode_menu_input(u32 down, const touchPosition *touch)
{
    int chosen = -1;
    if (down & KEY_B) {
        g_mode_menu = false;
        ui_sound(NT_SND_sndClick);
        return;
    }
    {
        const unsigned before = g_mode_row;
        if ((down & (KEY_DUP | KEY_CPAD_UP)) && g_mode_row > 0u) --g_mode_row;
        if ((down & (KEY_DDOWN | KEY_CPAD_DOWN)) && g_mode_row < (g_debug_run_mode ? 1u : 3u)) ++g_mode_row;
        if (g_mode_row != before) ui_sound(NT_SND_sndHover);
    }
    if (down & KEY_TOUCH) {
        const float top = MODE_ROW_Y - MODE_ROW_H * 0.5f, ty = (float)touch->py;
        if (ty >= top && ty < top + MODE_ROW_H * (g_debug_run_mode ? 2.0f : 4.0f)) chosen = (int)((ty - top) / MODE_ROW_H);
    } else if (down & KEY_A) {
        chosen = (int)g_mode_row;
    }
    if (chosen < 0 || !mode_available((unsigned)chosen)) return;
    g_mode_row = (unsigned)chosen;
    g_mode_menu = false;
    rank_restore_loadout();
    g_rank_run = false;
    g_hard_pick = chosen == 1;
    ui_sound(NT_SND_sndClick);
    if (chosen >= 2) { rank_begin(chosen == 2 ? NT_RANK_DAILY : NT_RANK_WEEKLY, false); return; }
    g_char_select_mode = true;
    enter_char_select();
}
