/* The credits. Part of main.c: it is included from there and is not compiled on its own. */

static bool g_seat_on_tv; /* BigTV/Draw_0 leans them at 75 and 110 instead */

static void draw_win_seat(unsigned race, bool going, unsigned frame, float sx, float sy)
{
    if (!going) { /* SitDown/Draw_0: the weapons lean behind the seated mutant */
        const NtWeaponData *w[2] = {nt_game_current_weapon(&g_game), nt_game_secondary_weapon(&g_game)};
        unsigned i;
        for (i = 0u; i < 2u; ++i) /* merge_color(white, dkgray, i / 6) */
            if (w[i]) (void)draw_weapon_at(w[i]->id, sx + (g_seat_on_tv ? NT_WORLD_SCALE : 0.0f), sy,
                g_seat_on_tv ? (i ? 110.0f : 75.0f) : 90.0f + 15.0f * (float)i, 1.0f,
                (uint8_t)(g_seat_on_tv ? 255u : 255u - i * 32u));
    }
    switch (g_run_skin && race <= 12u ? race + 100u : race) { /* sprMutant<race>(B)GoSit / Sit */
#define SEATB(n) case 100u + n: \
        if (going) BFX(10, WIN_GOSITB##n, BFX_ONCE(WIN_GOSITB##n, frame), sx, sy, 1.0f, 1.0f, false); \
        else BFX(10, WIN_SITB##n, 0u, sx, sy, 1.0f, 1.0f, false); \
        break
        SEATB(1); SEATB(2); SEATB(3); SEATB(4); SEATB(5); SEATB(6);
        SEATB(7); SEATB(8); SEATB(9); SEATB(10); SEATB(11); SEATB(12);
#undef SEATB
#define SEAT(n) case n: \
        if (going) BFX(10, WIN_GOSIT##n, BFX_ONCE(WIN_GOSIT##n, frame), sx, sy, 1.0f, 1.0f, false); \
        else BFX(10, WIN_SIT##n, 0u, sx, sy, 1.0f, 1.0f, false); \
        break
        SEAT(1); SEAT(2); SEAT(3); SEAT(4); SEAT(5); SEAT(6);
        SEAT(7); SEAT(8); SEAT(9); SEAT(10); SEAT(11); SEAT(12);
        SEAT(14); SEAT(15);
#undef SEAT
        default: break;
    }
}

/* Credits over both screens: one 400x480 canvas, the bottom screen is x 40..360, y 240..480. */
static NtSpiral g_credits_spiral;
static struct { float x, y, dist, angle, turn, spin, rotation, scale, grow; uint8_t frame, active; }
    g_credits_team[8];
static uint8_t g_credits_team_page;

static float credits_rand(float max)
{
    static uint32_t seed = 0x9E3779B9u;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(seed % 10000u) * max / 10000.0f;
}

/* Credits/Step_0 spawns a team member on pages 2..7 and 11; SpiralDebris/Step_0 flies it. */
static void step_credits(void)
{
    static bool s_ready;
    unsigned i;
    const unsigned page = g_game.win_page;
    if (!s_ready) { nt_spiral_init(&g_credits_spiral, 0); s_ready = true; }
    nt_spiral_step(&g_credits_spiral);
    if (g_game.win_state == NT_WIN_CREDITS && page != g_credits_team_page &&
        ((page >= 2u && page <= 7u) || page == 11u))
        for (i = 0u; i < 8u; ++i) {
            if (g_credits_team[i].active) continue;
            g_credits_team[i].dist = credits_rand(135.0f) + 10.0f;
            g_credits_team[i].angle = credits_rand(360.0f);
            g_credits_team[i].turn = credits_rand(8.0f) - 4.0f;
            g_credits_team[i].spin = credits_rand(16.0f) - 8.0f;
            g_credits_team[i].rotation = credits_rand(360.0f);
            g_credits_team[i].scale = g_credits_team[i].grow = 0.0f;
            g_credits_team[i].frame = (uint8_t)((page == 11u ? 6u : page - 2u) % 6u);
            g_credits_team[i].x = 0.0f; g_credits_team[i].y = 0.0f;
            g_credits_team[i].active = 1u;
            break;
        }
    g_credits_team_page = (uint8_t)page;
    for (i = 0u; i < 8u; ++i) {
        float a, g, sc;
        if (!g_credits_team[i].active) continue;
        a = g_credits_team[i].angle * 3.14159265f / 180.0f;
        sc = g_credits_team[i].scale;
        g = g_credits_team[i].grow;
        g_credits_team[i].x = cosf(a) * g_credits_team[i].dist * sc;
        g_credits_team[i].y = -sinf(a) * g_credits_team[i].dist * sc;
        g_credits_team[i].angle += g_credits_team[i].turn;
        g_credits_team[i].dist += g;
        g += 0.0005f;
        sc += g / 1.5f;
        g = (g + 1.0f) * (1.0f + 0.001f * sc) - 1.0f;
        g *= sc * 0.05f + 1.0f;
        g_credits_team[i].grow = g;
        g_credits_team[i].scale = sc;
        g_credits_team[i].rotation += g_credits_team[i].spin;
        if (fabsf(g_credits_team[i].x) > 216.0f || fabsf(g_credits_team[i].y) > 256.0f)
            g_credits_team[i].active = 0u;
    }
}

/* (ox, oy) is where the canvas centre falls on this screen. */
static void draw_credits(float ox, float oy, float screen_h)
{
    const float left = ox - 200.0f, top = oy - 240.0f;
    const char *line;
    char buf[128];
    unsigned lines = 1u, i;
    float y;
    draw_spiral(&g_credits_spiral, 0, ox, oy, false);
    for (i = 0u; i < 8u; ++i)
        if (g_credits_team[i].active && bfx_sheet(10)) {
            C2D_Sprite s;
            C2D_SpriteFromSheet(&s, bfx_sheet(10), NT_BFX_WIN_TEAM_FRAME +
                g_credits_team[i].frame % NT_BFX_WIN_TEAM_COUNT);
            C2D_SpriteSetCenter(&s, 0.5f, 0.5f);
            C2D_SpriteSetPos(&s, ox + g_credits_team[i].x, oy + g_credits_team[i].y);
            C2D_SpriteSetScale(&s, g_credits_team[i].scale, g_credits_team[i].scale);
            C2D_SpriteSetRotationDegrees(&s, -g_credits_team[i].rotation);
            C2D_DrawSprite(&s);
        }
    if (g_game.win_state == NT_WIN_LOGO) {
        if (oy > 0.0f) draw_big_text(ox, 108.0f, "NUCLEAR THRONE", BIG_WHITE);
        return;
    }
    if (g_game.win_state != NT_WIN_CREDITS || !g_game.win_page) return;
    line = nt_credits_pages[g_game.win_page];
    for (i = 0u; line[i]; ++i) if (line[i] == '\n') ++lines;
    {
    bool own_screen = g_game.win_scroll != 0u || (g_game.win_page & 1u) == (oy > 0.0f ? 1u : 0u);
    /* A static page taller than one screen (the music credits) is split at a blank line: top, then bottom. */
    if (!g_game.win_scroll && lines * 10u > 230u) {
        const char *scan = line, *cut = NULL;
        unsigned at = 0u, cut_at = 0u;
        for (; *scan; ++at) {
            const char *end = strchr(scan, '\n');
            if (end && end == scan + 1 && (!cut || abs((int)at - (int)lines / 2) < abs((int)cut_at - (int)lines / 2))) {
                cut = scan; cut_at = at; /* a colour letter alone: a blank line */
            }
            if (!end) break;
            scan = end + 1;
        }
        if (cut) {
            if (oy > 0.0f) lines = cut_at;
            else { line = cut + 2; lines -= cut_at + 1u; }
            own_screen = true;
        }
    }
    const float own_max = (oy > 0.0f) ? 392.0f : 312.0f; /* width of this screen */
    if (g_game.win_scroll)
        y = top + (float)g_game.win_scroll - (float)lines * 10.0f + 48.0f;
    else
        y = 120.0f - (float)lines * 5.0f; /* oy > 0 is the top screen */
    for (i = 0u; *line && i < lines; ++i) {
        const char colour = *line++;
        const char *end = strchr(line, '\n');
        size_t n = end ? (size_t)(end - line) : strlen(line);
        if (n >= sizeof(buf)) n = sizeof(buf) - 1u;
        memcpy(buf, line, n); buf[n] = '\0';
        if (n && y > -10.0f && y < screen_h) {
            const float w = nt_font_measure_width(1.0f, buf);
            const u32 ink = colour == 'w' ? BIG_WHITE : colour == 'y' ?
                C2D_Color32(250, 204, 46, 255) : C2D_Color32(125, 131, 141, 255);
            /* Static pages: a line too wide for its own screen is split at a space, the first part
               on the page's screen and the rest on the other one, at the same height. */
            const float page_max = ((g_game.win_page & 1u) ? 392.0f : 312.0f);
            if (!g_game.win_scroll && w > page_max) {
                char first[128], rest[128];
                size_t cut = n / 2u, k;
                for (k = 0u; k < n; ++k) /* the space nearest to the middle */
                    if (buf[k] == ' ' && (cut == n / 2u && buf[cut] != ' ' ? 1 : 1) &&
                        (buf[cut] != ' ' || k == cut ? 1 : 1)) {
                        const size_t dk = k > n / 2u ? k - n / 2u : n / 2u - k;
                        const size_t dc = cut > n / 2u ? cut - n / 2u : n / 2u - cut;
                        if (buf[cut] != ' ' || dk < dc) cut = k;
                    }
                memcpy(first, buf, cut); first[cut] = '\0';
                snprintf(rest, sizeof(rest), "%s", buf + (cut < n ? cut + 1u : cut));
                {
                    const char *mine = own_screen ? first : rest;
                    const float mw = nt_font_measure_width(1.0f, mine);
                    if (mw > own_max) draw_fit_line(left + (oy > 0.0f ? 4.0f : 44.0f), y, mine, ink, own_max);
                    else draw_pause_line(left + 200.0f - mw * 0.5f, y, mine, ink);
                }
            } else if (own_screen) {
                /* long lines shrink so the 320 px screen never cuts them */
                if (w > own_max) draw_fit_line(left + (oy > 0.0f ? 4.0f : 44.0f), y, buf, ink, own_max);
                else draw_pause_line(left + 200.0f - w * 0.5f, y, buf, ink);
            }
        }
        y += 10.0f;
        line = end ? end + 1 : line + strlen(line);
    }
    }
}

static void render_credits_top(void)
{
    step_credits();
    C2D_TargetClear(g_top, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_top);
    draw_credits(200.0f, 240.0f, 240.0f);
}

static void render_credits_bottom(void)
{
    C2D_TargetClear(g_bottom, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(g_bottom);
    draw_credits(160.0f, 0.0f, 240.0f);
}
