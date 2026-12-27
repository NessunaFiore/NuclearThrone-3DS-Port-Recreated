/* Weather, loading, level-up and menu screens.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* MenuOptions/Other_10 "slider": track, filled part cut to the value, and the end cap. */
static void draw_option_slider(float x, float y, float value)
{
    const float width = floorf(PAUSE_BAR_W * value);
    C2D_Sprite sprite;
    C2D_Image image;
    Tex3DS_SubTexture crop;
    const Tex3DS_SubTexture *base;
    if (!g_ui_sheet || UI_SLIDER_END >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, UI_SLIDER);
    C2D_SpriteSetPos(&sprite, x - 1.0f, y - 6.0f);
    C2D_SpriteSetDepth(&sprite, 0.92f);
    C2D_DrawSprite(&sprite);
    image = C2D_SpriteSheetGetImage(g_ui_sheet, UI_SLIDER_FILL);
    base = image.subtex;
    if (image.tex && base && base->width > 9u) { /* draw_sprite_part from column 4 */
        const float w = width + 5.0f > (float)base->width - 4.0f ? (float)base->width - 4.0f : width + 5.0f;
        const float per_pixel = (base->right - base->left) / (float)base->width;
        crop.width = (uint16_t)w;
        crop.height = base->height;
        crop.left = base->left + per_pixel * 4.0f;
        crop.right = crop.left + per_pixel * w;
        crop.top = base->top;
        crop.bottom = base->bottom;
        image.subtex = &crop;
        C2D_DrawImageAt(image, x, y - 5.0f, 0.93f, NULL, 1.0f, 1.0f);
    }
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, UI_SLIDER_END);
    C2D_SpriteSetPos(&sprite, x + width + 4.0f - 4.0f, y + 2.0f - 8.0f);
    C2D_SpriteSetDepth(&sprite, 0.94f);
    C2D_DrawSprite(&sprite);
}

/* Pause, bottom screen: sliders and buttons for touch, D-pad and Select. */
static void draw_ui_scaled(size_t frame, float x, float y, float depth, float scale)
{
    C2D_Sprite sprite;
    if (!g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_SpriteSetScale(&sprite, scale, scale);
    C2D_SpriteSetDepth(&sprite, depth);
    C2D_DrawSprite(&sprite);
}

/* The original view is 320x240: 40 px are left on each side of the 400 px top screen. */
/* The co-op guest sees the host's ratio while in the room; their own setting is kept. */
static bool view_from_host(void)
{
    return (g_coop_link || g_coop_pending) && g_coop_role == NT_COOP_ROLE_GUEST && g_coop_host_aspect != 0xFFu;
}

static float view_pad(void)
{
    return (view_from_host() ? g_coop_host_aspect : g_settings.percent[NT_SETTING_ASPECT]) ? 40.0f : 0.0f;
}

/* scrDrawSidearts over the top screen, last: each tile ends where the view begins. */
static void draw_aspect_bars(void)
{
    const float pad = view_pad();
    const unsigned art = g_settings.percent[NT_SETTING_SIDEART] % NT_SETTINGS_SIDEARTS;
    unsigned side, y;
    if (pad <= 0.0f) return;
    C2D_Flush();
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0u, 0u, 0u, 0u);
    C2D_SceneBegin(g_top);
    for (side = 0u; side < 2u; ++side) {
        C2D_DrawRectSolid(side ? 400.0f - pad : 0.0f, 0.0f, 0.995f, pad, 240.0f, C2D_Color32(0, 0, 0, 255));
        if (!art || !g_sideart_sheet || art >= C2D_SpriteSheetCount(g_sideart_sheet)) continue;
        for (y = 0u; y < 4u; ++y) {
            C2D_Sprite tile;
            C2D_SpriteFromSheet(&tile, g_sideart_sheet, art);
            if (!tile.image.subtex) return;
            C2D_SpriteSetPos(&tile, side ? 400.0f - pad : pad - 64.0f, (float)y * 64.0f);
            C2D_SpriteSetDepth(&tile, 1.0f);
            C2D_DrawSprite(&tile);
        }
    }
}

/* scrDrawSidearts: the chosen 64x64 tile, here behind the in-game bottom screen. */
static void draw_side_art(void)
{
    const unsigned art = g_settings.percent[NT_SETTING_SIDEART] % NT_SETTINGS_SIDEARTS;
    unsigned x, y;
    if (!art) return;
    if (!g_sideart_sheet || art >= C2D_SpriteSheetCount(g_sideart_sheet)) return;
    for (y = 0u; y < 4u; ++y)
        for (x = 0u; x < 5u; ++x) {
            C2D_Sprite tile;
            C2D_SpriteFromSheet(&tile, g_sideart_sheet, art);
            if (!tile.image.subtex) return;
            C2D_SpriteSetPos(&tile, (float)x * 64.0f, (float)y * 64.0f);
            C2D_DrawSprite(&tile);
        }
}

static void draw_menu_splat(float x, float y)
{
    draw_ui_scaled(UI_MENU_SPLAT, x, y + 2.0f, 0.91f, 1.0f);
}

static void draw_saving_icon(float x, float y, unsigned frame)
{
    draw_ui_scaled(UI_SAVING + frame % 31u, x, y, 0.96f, 1.0f);
}

static const char *menu_title(unsigned page)
{
    static const NtStr names[7] = {NT_STR_SETTINGS, NT_STR_AUDIO, NT_STR_VIDEO, NT_STR_GAME,
        NT_STR_CONTROLS, NT_STR_LANGUAGE, NT_STR_CREDITS};
    return tr(names[page]);
}

static const char *menu_label(unsigned id)
{
    switch (id) {
    case NT_SETTING_AUTOAIM: return tr(NT_STR_AUTO_AIM);
    case NT_SETTING_MASTER: return tr(NT_STR_MASTER_VOLUME);
    case NT_SETTING_MUSIC: return tr(NT_STR_MUSIC_VOLUME);
    case NT_SETTING_SFX: return tr(NT_STR_SOUND_VOLUME);
    case NT_SETTING_AMBIENT: return tr(NT_STR_AMBIENT_VOLUME);
    case NT_SETTING_SHAKE: return tr(NT_STR_SCREENSHAKE);
    case NT_SETTING_CLOCK: return tr(NT_STR_SHOW_TIMER);
    case NT_SETTING_AREA: return tr(NT_STR_SHOW_AREA);
    case NT_SETTING_BOSS_INTRO: return tr(NT_STR_BOSS_INTROS);
    case NT_SETTING_AUTOPAUSE: return tr(NT_STR_AUTO_PAUSE);
    case NT_SETTING_KEY_FIRE: return tr(NT_STR_FIRE);
    case NT_SETTING_KEY_ACTIVE: return tr(NT_STR_ACTIVE);
    case NT_SETTING_KEY_SWAP: return tr(NT_STR_SWAP);
    case NT_SETTING_KEY_PICKUP: return tr(NT_STR_PICK_UP);
    case NT_SETTING_KEY_HORN: return nt_settings_label(id, g_language != NT_LANGUAGE_ES); /* added, not in the GML */
    case NT_SETTING_AIM_RETICLE: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_TOUCH_CARD: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_COOP_COLOR: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_TUTORIAL: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_ASPECT: return nt_settings_label(id, g_language != NT_LANGUAGE_ES);
    case NT_SETTING_CROSSHAIR: return tr(NT_STR_CROSSHAIR);
    case NT_SETTING_SIDEART: return tr(NT_STR_SIDE_ART);
    case NT_SETTING_FREEZE: return tr(NT_STR_FREEZE_FRAMES);
    default: return "";
    }
}

/* Setting ids of a page (MENU_CREDITS_ROW opens the credits). */
static unsigned menu_rows(unsigned page, const unsigned **rows)
{
    static const unsigned sound[3] = {NT_SETTING_SFX, NT_SETTING_MUSIC, NT_SETTING_AMBIENT};
    static const unsigned video[7] =
        {NT_SETTING_SHAKE, NT_SETTING_FREEZE, NT_SETTING_CROSSHAIR, NT_SETTING_SIDEART,
         NT_SETTING_AIM_RETICLE, NT_SETTING_COOP_COLOR, NT_SETTING_ASPECT};
    static const unsigned game[7] = {NT_SETTING_BOSS_INTRO, NT_SETTING_CLOCK, NT_SETTING_AREA,
        NT_SETTING_AUTOPAUSE, NT_SETTING_AUTOAIM, NT_SETTING_TUTORIAL, MENU_CREDITS_ROW};
    static const unsigned controls[7] = {NT_SETTING_KEY_FIRE, NT_SETTING_KEY_ACTIVE,
        NT_SETTING_KEY_SWAP, NT_SETTING_KEY_PICKUP, NT_SETTING_KEY_HORN, NT_SETTING_TOUCH_CARD,
        MENU_CPP_ROW};
    if (rows) *rows = page == MENU_SOUND ? sound : page == MENU_VIDEO ? video :
        page == MENU_GAME ? game : page == MENU_CONTROLS ? controls : NULL;
    switch (page) {
    case MENU_MAIN: return 5u;
    case MENU_SOUND: return 3u;
    case MENU_VIDEO: return 7u;
    case MENU_GAME: return 7u;
    case MENU_CONTROLS: return nt3ds_input_is_new3ds() ? 6u : 7u;
    case MENU_LANGUAGE: return NT_SETTINGS_LANGUAGES;
    default: return 0u;
    }
}

#define MENU_BIG_Y 66.0f
#define MENU_BIG_H 34.0f
#define MENU_LANG_Y 54.0f
#define MENU_LANG_H 29.0f
#define MENU_ROW_Y 52.0f
#define MENU_ROW_H 28.0f
#define MENU_ROW_STEP(count) ((count) > 6u ? 26.0f : MENU_ROW_H) /* seven rows still fit */

static void menu_change(NtSettingId id, int direction)
{
    const uint8_t before = g_settings.percent[id];
    nt_settings_step(&g_settings, id, direction);
    if (g_settings.percent[id] == before) return;
    g_settings_dirty = true;
    apply_settings();
    ui_sound(NT_SND_sndSlider);
}

static void menu_open(unsigned page)
{
    g_menu_row = page == MENU_MAIN && g_menu_page >= MENU_SOUND && g_menu_page <= MENU_LANGUAGE ?
        g_menu_page - MENU_SOUND : 0u;
    g_menu_page = page;
    g_bind_id = -1;
    ui_sound(NT_SND_sndClick);
}

/* Returns true when the whole menu closes. */
static bool menu_input(u32 down, u32 held)
{
    const unsigned *rows = NULL;
    const unsigned count = menu_rows(g_menu_page, &rows);
    const bool big = g_menu_page == MENU_MAIN || g_menu_page == MENU_LANGUAGE;
    bool confirm = (down & KEY_A) != 0;
    int step = (down & KEY_DRIGHT) ? 1 : (down & KEY_DLEFT) ? -1 : 0;
    touchPosition tp = {0, 0};
    if (g_bind_id >= 0) {
        /* waiting for the new button: D-pad, START and SELECT are not assignable; a tap cancels */
        static const u32 keys[NT_BUTTON_COUNT] =
            {KEY_R, KEY_L, KEY_ZR, KEY_ZL, KEY_A, KEY_B, KEY_X, KEY_Y};
        unsigned b;
        if (down & KEY_TOUCH) {
            g_bind_id = -1;
            ui_sound(NT_SND_sndClick);
            return false;
        }
        for (b = 0u; b < NT_BUTTON_COUNT; ++b) {
            if (!(down & keys[b])) continue;
            nt_settings_bind(&g_settings, (NtSettingId)g_bind_id, b);
            g_bind_id = -1;
            g_settings_dirty = true;
            apply_settings();
            ui_sound(NT_SND_sndSlider);
            break;
        }
        return false;
    }
    if ((down | held) & KEY_TOUCH) hidTouchRead(&tp);
    if ((down & KEY_B) || ((down & KEY_TOUCH) && tp.px < 56u && tp.py < 40u)) {
        if (g_menu_page == MENU_MAIN) {
            if (g_settings_dirty) save_settings();
            ui_sound(NT_SND_sndClick);
            return true;
        }
        menu_open(g_menu_page == MENU_CREDITS ? MENU_GAME : MENU_MAIN);
        if (g_settings_dirty) save_settings();
        return false;
    }
    if (!count) return false;
    if (g_menu_row >= count) g_menu_row = 0u;
    if (down & KEY_DDOWN) { g_menu_row = (g_menu_row + 1u) % count; ui_sound(NT_SND_sndHover); }
    if (down & KEY_DUP) { g_menu_row = (g_menu_row + count - 1u) % count; ui_sound(NT_SND_sndHover); }
    if ((down | held) & KEY_TOUCH) {
        const bool languages = g_menu_page == MENU_LANGUAGE;
        const float height = languages ? MENU_LANG_H : big ? MENU_BIG_H : MENU_ROW_STEP(count);
        const float top = (languages ? MENU_LANG_Y : big ? MENU_BIG_Y : MENU_ROW_Y) - height * 0.5f;
        const float y = (float)tp.py;
        if (y >= top && y < top + height * (float)count) {
            const unsigned row = (unsigned)((y - top) / height);
            if (down & KEY_TOUCH) {
                if (row != g_menu_row) ui_sound(NT_SND_sndHover);
                g_menu_row = row;
                confirm = true;
            }
            /* sliders follow the finger */
            if (!big && rows && rows[row] < NT_SETTING_COUNT && (float)tp.px >= PAUSE_BAR_X - 12.0f) {
                const NtSettingId id = (NtSettingId)rows[row];
                if (!nt_settings_is_toggle(id) && !nt_settings_is_key(id) &&
                    !nt_settings_choice_max(id)) {
                    const uint8_t before = g_settings.percent[id];
                    g_menu_row = row;
                    nt_settings_set(&g_settings, id,
                        (int)(((float)tp.px - PAUSE_BAR_X) * 100.0f / PAUSE_BAR_W));
                    if (g_settings.percent[id] != before) {
                        g_settings_dirty = true;
                        apply_settings();
                        ui_sound(NT_SND_sndSlider);
                    }
                    confirm = false;
                }
            }
        }
    }
    if (g_menu_page == MENU_MAIN) {
        if (confirm) menu_open(MENU_SOUND + g_menu_row);
    } else if (g_menu_page == MENU_LANGUAGE) {
        if (confirm && g_menu_row != g_settings.percent[NT_SETTING_LANGUAGE]) {
            nt_settings_set(&g_settings, NT_SETTING_LANGUAGE, (int)g_menu_row);
            g_settings_dirty = true;
            apply_settings();
            ui_sound(NT_SND_sndClick);
        }
    } else if (rows) {
        const unsigned id = rows[g_menu_row];
        if (id == MENU_CPP_ROW) {
            /* not during a co-op run: the screen would stop the link */
            if (confirm && !g_coop_link) nt3ds_cpp_calibration_applet();
        } else if (id == MENU_CREDITS_ROW) {
            if (confirm) menu_open(MENU_CREDITS);
        } else if (nt_settings_is_toggle((NtSettingId)id)) {
            if (confirm) menu_change((NtSettingId)id, g_settings.percent[id] ? -1 : 1);
            else if (step) menu_change((NtSettingId)id, step);
        } else if (nt_settings_is_key((NtSettingId)id)) {
            if (confirm) {
                g_bind_id = (int)id;
                ui_sound(NT_SND_sndClick);
            }
        } else if (nt_settings_choice_max((NtSettingId)id)) {
            if (step) menu_change((NtSettingId)id, step);
            else if (confirm) { /* a tap walks the list and wraps */
                nt_settings_set(&g_settings, (NtSettingId)id,
                    (int)((g_settings.percent[id] + 1u) %
                        (nt_settings_choice_max((NtSettingId)id) + 1u)));
                g_settings_dirty = true;
                ui_sound(NT_SND_sndSlider);
            }
        } else if (step) {
            menu_change((NtSettingId)id, step);
        }
    }
    return false;
}

/* MenuOptions: black band with the page name and the back arrow, one page at a time. */
static void render_pause_bottom(void)
{
    const unsigned *rows = NULL;
    unsigned count, i;
    if (!g_title_settings && !g_pause_settings) {
        render_pause_corners();
        return;
    }
    count = menu_rows(g_menu_page, &rows);
    C2D_TargetClear(g_bottom, C2D_Color32(52, 22, 74, 255));
    C2D_SceneBegin(g_bottom);
    /* The video page previews the side art; during a pause it stays behind every page. */
    if (g_title_settings && g_menu_page != MENU_VIDEO)
        draw_spiral(&g_title_spiral, 1, 160.0f, 130.0f, false);
    else draw_side_art();
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 320.0f, 36.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(0.0f, 222.0f, 0.90f, 320.0f, 18.0f, C2D_Color32(0, 0, 0, 255));
    draw_big_fit(160.0f, 18.0f, menu_title(g_menu_page), BIG_GRAY, 220.0f);
    draw_ui_scaled(UI_BACK + (size_t)(osGetTime() / 100u % 6u), 24.0f, 19.0f, 0.95f, 1.2f);
    if (g_menu_page == MENU_CREDITS) {
        static const char *const team[7] = {"VLAMBEER", "PAUL VEER", "JUKIO KALLIO",
            "JOONAS TURNER", "JUSTIN CHAN", "YELLOWAFTERLIFE", "PORT: NESSUNAFIORE"};
        for (i = 0u; i < 7u; ++i)
            (void)draw_centered_text(160.0f, 52.0f + (float)i * 22.0f, team[i], 300.0f, BIG_WHITE);
        return;
    }
    if (g_menu_page == MENU_MAIN || g_menu_page == MENU_LANGUAGE) {
        static const char *const languages[NT_SETTINGS_LANGUAGES] =
            {"ENGLISH", "ESPAÑOL", "FRANÇAIS", "ITALIANO", "PORTUGUÊS", "РУССКИЙ"};
        const bool language = g_menu_page == MENU_LANGUAGE;
        if (g_menu_row < count) /* behind every row (see render_pause_corners) */
            draw_menu_splat(160.0f, language ? MENU_LANG_Y + (float)g_menu_row * MENU_LANG_H :
                MENU_BIG_Y + (float)g_menu_row * MENU_BIG_H);
        for (i = 0u; i < count; ++i) {
            const float y = language ? MENU_LANG_Y + (float)i * MENU_LANG_H :
                MENU_BIG_Y + (float)i * MENU_BIG_H;
            const char *name = language ? languages[i] : menu_title(MENU_SOUND + i);
            const bool current = language &&
                i == (unsigned)g_settings.percent[NT_SETTING_LANGUAGE];
            draw_big_text(160.0f, y, name, i == g_menu_row || current ? BIG_WHITE : BIG_GRAY);
        }
        return;
    }
    for (i = 0u; rows && i < count; ++i) {
        const float y = MENU_ROW_Y + (float)i * MENU_ROW_STEP(count);
        const bool selected = i == g_menu_row;
        const u32 text = selected ? BIG_WHITE : C2D_Color32(150, 160, 175, 255);
        const unsigned id = rows[i];
        char line[16];
        if (selected)
            C2D_DrawRectSolid(4.0f, y - 11.0f, 0.905f, 312.0f, 22.0f, C2D_Color32(0, 0, 0, 200));
        if (id == MENU_CPP_ROW) { /* added: green once the accessory answers */
            draw_fit_line(12.0f, y - 4.0f, "CIRCLE PAD PRO", text, PAUSE_BAR_X - 20.0f);
            char label[32], status[48] = "";
            nt3ds_cpp_status(status, sizeof(status));
            (void)snprintf(label, sizeof(label), "%s",
                g_language != NT_LANGUAGE_ES ? "CALIBRATE" : "CALIBRAR");
            draw_fit_line(PAUSE_BAR_X, y - 4.0f, label,
                nt3ds_cpp_connected() ? C2D_Color32(120, 230, 130, 255) : text, 316.0f - PAUSE_BAR_X);
            draw_fit_line(12.0f, y + 12.0f, status, text, 296.0f); /* diagnosis, for a photo */
            continue;
        }
        if (id == MENU_CREDITS_ROW) {
            draw_fit_line(12.0f, y - 4.0f, tr(NT_STR_VIEW_CREDITS), text, 296.0f);
            continue;
        }
        draw_fit_line(12.0f, y - 4.0f, menu_label(id), text, PAUSE_BAR_X - 20.0f);
        if (nt_settings_is_toggle((NtSettingId)id)) {
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f,
                tr(g_settings.percent[id] ? NT_STR_YES : NT_STR_NO), text);
        } else if (nt_settings_is_key((NtSettingId)id)) {
            /* NtButton order: R, L, ZR, ZL, A, B, X, Y */
            static const uint8_t glyph[NT_BUTTON_COUNT] = {5, 4, 7, 6, 0, 1, 2, 3};
            const unsigned button = g_settings.percent[id] % NT_BUTTON_COUNT;
            if ((int)id == g_bind_id) {
                draw_fit_line(PAUSE_BAR_X, y - 4.0f, tr(NT_STR_PRESS_KEY),
                    C2D_Color32(255, 240, 130, 255), 316.0f - PAUSE_BAR_X);
            } else if (g_ui_sheet && UI_SWITCH + glyph[button] < C2D_SpriteSheetCount(g_ui_sheet)) {
                draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, "<     >", text);
                draw_ui_scaled(UI_SWITCH + glyph[button],
                    PAUSE_BAR_X + 20.0f + nt_font_measure_width(1.0f, "<     >") * 0.5f, y, 0.96f, 1.0f);
            } else {
                snprintf(line, sizeof(line), "< %s >", nt_button_name(button));
                draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, line, text);
            }
        } else if (id == NT_SETTING_CROSSHAIR) {
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, "<     >", text);
            draw_ui_scaled(UI_CROSSHAIR + g_settings.percent[id] % NT_SETTINGS_CROSSHAIRS,
                PAUSE_BAR_X + 20.0f + nt_font_measure_width(1.0f, "<     >") * 0.5f, y, 0.96f, 1.0f);
        } else if (id == NT_SETTING_COOP_COLOR) { /* the name in its own colour */
            const unsigned choice = g_settings.percent[id];
            const uint32_t rgb = nt_coop_color(choice, 0u);
            char color_line[24];
            (void)snprintf(color_line, sizeof(color_line), "< %s >",
                nt_coop_color_name(choice, g_language != NT_LANGUAGE_ES));
            draw_fit_line(PAUSE_BAR_X, y - 4.0f, color_line,
                choice ? C2D_Color32((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u, 255) : text,
                316.0f - PAUSE_BAR_X);
        } else if (id == NT_SETTING_ASPECT) {
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f,
                view_from_host() ? (g_coop_host_aspect ? "4:3 (HOST)" : "3DS (HOST)") :
                g_settings.percent[id] ? "< 4:3 >" : "< 3DS >", text);
        } else if (id == NT_SETTING_SIDEART) {
            if (g_settings.percent[id])
                snprintf(line, sizeof(line), "< %u >", (unsigned)g_settings.percent[id]);
            else snprintf(line, sizeof(line), "< %s >", tr(NT_STR_NONE));
            draw_pause_line(PAUSE_BAR_X + 20.0f, y - 4.0f, line, text);
        } else {
            draw_option_slider(PAUSE_BAR_X, y - 3.0f, (float)g_settings.percent[id] / 100.0f);
            snprintf(line, sizeof(line), "%u%%", (unsigned)g_settings.percent[id]);
            draw_pause_line(PAUSE_BAR_X + 2.0f, y - 8.0f, line, BIG_WHITE);
        }
    }
}
