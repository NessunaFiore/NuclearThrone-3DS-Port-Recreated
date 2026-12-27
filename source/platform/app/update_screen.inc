/* The in-app update: title button, progress screen and restart (see nt3ds_update.h). */

static bool update_offered(void) { return g_version_latest[0] && !envIsHomebrew(); } /* installed CIA only */

static void update_open(void)
{
    g_update_open = true;
    g_update_cancelling = false;
    g_update_frames = 0u;
    (void)nt3ds_update_start(NT_VERSION_CODE);
}

static void update_close(void)
{
    nt3ds_update_cancel();
    g_update_open = false;
}

static void update_input(u32 down)
{
    const NtUpState st = nt3ds_update_state();
    if (st == NT_UP_FAILED) {
        if (g_update_cancelling || (down & KEY_B)) { ui_sound(NT_SND_sndClick); update_close(); }
        else if (down & KEY_A) { ui_sound(NT_SND_sndClick); (void)nt3ds_update_start(NT_VERSION_CODE); }
        return;
    }
    if (g_update_cancelling) { /* waits for the request to end instead of freezing on it */
        if (st != NT_UP_CHECKING && st != NT_UP_DOWNLOADING) update_close();
        return;
    }
    if ((down & KEY_B) && (st == NT_UP_CHECKING || st == NT_UP_DOWNLOADING)) {
        ui_sound(NT_SND_sndClick);
        g_update_cancelling = true;
        nt3ds_update_request_cancel();
        return;
    }
    if (st == NT_UP_READY && ++g_update_frames > 30u) { /* the "installing" line has been on screen */
        u64 id = 0;
        nt3ds_audio_exit(); /* nothing may read romfs while its own title is replaced */
        if (nt3ds_update_commit() && R_SUCCEEDED(APT_GetProgramID(&id))) {
            aptSetChainloader(id, MEDIATYPE_SD); /* reopens into the new version */
            g_quit_app = true;
        } else {
            g_audio_ready = nt3ds_audio_init();
        }
    }
}

static void update_line(float cx, float y, float scale, const char *text, u32 color)
{
    draw_nt_font_text(floorf(cx - nt_font_measure_width(scale, text) * 0.5f), y, scale, text, color);
}

/* A pixel-font line that shrinks to fit the bottom screen. */
static void update_fit(float y, float scale, const char *text, u32 color)
{
    const float w = nt_font_measure_width(scale, text);
    update_line(160.0f, y, w > 308.0f ? scale * 308.0f / w : scale, text, color);
}

/* The title's logo stays on top while the download runs below. */
static void render_update_top(void)
{
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_spiral(&g_title_spiral, 1, 200.0f, 120.0f, false);
    draw_title_frame(8u, 200.0f, 120.0f, 0.5f);
}

static void render_update_bottom(void)
{
    const NtUpState st = nt3ds_update_state();
    const u32 white = C2D_Color32(255, 255, 255, 255), black = C2D_Color32(0, 0, 0, 255);
    const u32 green = C2D_Color32(120, 240, 50, 255);
    uint32_t done, total;
    char line[48];
    C2D_TargetClear(g_bottom, black);
    C2D_SceneBegin(g_bottom);
    draw_spiral(&g_title_spiral, 1, 160.0f, 120.0f, false);
    if (st == NT_UP_FAILED && !g_update_cancelling) {
        static const NtStr why[] = {NT_STR_UPDATE_ERR_NET, NT_STR_UPDATE_ERR_NET, NT_STR_UPDATE_ERR_SERVER,
            NT_STR_UPDATE_ERR_SPACE, NT_STR_UPDATE_ERR_CHECK, NT_STR_UPDATE_ERR_INSTALL};
        draw_big_text(160.0f, 58.0f, tr(NT_STR_UPDATE_FAILED), C2D_Color32(255, 80, 80, 255));
        update_fit(96.0f, 2.0f, tr(why[nt3ds_update_error()]), white);
        update_fit(150.0f, 2.0f, tr(NT_STR_UPDATE_RETRY), white);
        update_fit(180.0f, 2.0f, tr(NT_STR_UPDATE_BACK), BIG_GRAY);
        return;
    }
    nt3ds_update_progress(&done, &total);
    draw_big_text(160.0f, 40.0f, tr(st == NT_UP_DONE ? NT_STR_UPDATE_DONE :
        st == NT_UP_READY ? NT_STR_UPDATE_INSTALLING : NT_STR_UPDATING), white);
    update_line(160.0f, 66.0f, 2.0f, g_version_latest, green);
    C2D_DrawRectSolid(16.0f, 94.0f, 0.9f, 288.0f, 20.0f, black);
    C2D_DrawRectSolid(18.0f, 96.0f, 0.9f, 284.0f, 16.0f, white);
    C2D_DrawRectSolid(20.0f, 98.0f, 0.9f, 280.0f, 12.0f, black);
    if (total) {
        const float part = (float)done / (float)total;
        C2D_DrawRectSolid(20.0f, 98.0f, 0.9f, floorf(280.0f * part), 12.0f, green);
        (void)snprintf(line, sizeof(line), "%u%%   %u / %u MB", (unsigned)(part * 100.0f),
            (unsigned)(done >> 20), (unsigned)(total >> 20));
        update_line(160.0f, 122.0f, 2.0f, line, white);
    }
    update_fit(168.0f, 1.0f, tr(NT_STR_UPDATE_WAIT), white);
    if (!g_update_cancelling && (st == NT_UP_CHECKING || st == NT_UP_DOWNLOADING))
        update_fit(198.0f, 2.0f, tr(NT_STR_UPDATE_CANCEL), BIG_GRAY);
}
