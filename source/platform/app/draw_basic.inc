/* Drawing one frame of a sheet, a weapon or a line of game text. Part of main.c: it is included from there and is not compiled on its own. */

static void draw_tile_sprite(const C2D_Sprite *template, bool ready,
    float x, float y, u32 fallback)
{
    const float tile_pixels = TILE_SIZE * NT_WORLD_SCALE;
    if (ready && template->image.subtex) {
        C2D_Sprite sprite = *template;
        float sw = (float)sprite.image.subtex->width;
        float sh = (float)sprite.image.subtex->height;
        C2D_SpriteSetPos(&sprite, x, y);
        C2D_SpriteSetScale(&sprite, tile_pixels / sw, tile_pixels / sh);
        C2D_DrawSprite(&sprite);
    } else {
        C2D_DrawRectSolid(x, y, 0.1f, tile_pixels, tile_pixels, fallback);
    }
}

static void draw_sheet_frame_at(unsigned frame_idx, float x, float y,
    float draw_w, float draw_h, u32 fallback)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (wsheet && frame_idx < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sprite;
        C2D_SpriteFromSheet(&sprite, wsheet, frame_idx);
        if (sprite.image.subtex && sprite.image.subtex->width && sprite.image.subtex->height) {
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetScale(&sprite,
                draw_w / (float)sprite.image.subtex->width,
                draw_h / (float)sprite.image.subtex->height);
            C2D_DrawSprite(&sprite);
            ++g_sprites_drawn_frame;
            return;
        }
    }
    if (fallback) {
        C2D_DrawRectSolid(x, y, 0.1f, draw_w, draw_h, fallback);
    }
}

static void draw_sheet_frame_native(unsigned frame_idx, float x, float y)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (wsheet && frame_idx < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sprite;
        C2D_SpriteFromSheet(&sprite, wsheet, frame_idx);
        if (sprite.image.subtex && sprite.image.subtex->width && sprite.image.subtex->height) {
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
            C2D_DrawSprite(&sprite);
            ++g_sprites_drawn_frame;
        }
    }
}

static void draw_wall_outline_cropped(unsigned frame_idx, NtWallOutlineRect rc,
    float x, float y)
{
    C2D_SpriteSheet wsheet = active_world_sheet();
    C2D_Image img;
    Tex3DS_SubTexture crop;
    const Tex3DS_SubTexture *base;
    float fx0, fx1, fy0, fy1;
    if (!wsheet || frame_idx >= C2D_SpriteSheetCount(wsheet)) return;
    img = C2D_SpriteSheetGetImage(wsheet, frame_idx);
    base = img.subtex;
    if (!img.tex || !base || !base->width || !base->height) return;
    fx0 = (float)rc.l / (float)base->width;
    fx1 = (float)(rc.l + rc.w) / (float)base->width;
    fy0 = (float)rc.r / (float)base->height;
    fy1 = (float)(rc.r + rc.h) / (float)base->height;
    crop.width = rc.w;
    crop.height = rc.h;
    crop.left = base->left + (base->right - base->left) * fx0;
    crop.right = base->left + (base->right - base->left) * fx1;
    crop.top = base->top + (base->bottom - base->top) * fy0;
    crop.bottom = base->top + (base->bottom - base->top) * fy1;
    img.subtex = &crop;
    /* Depth 0.0f matches C2D_DrawSprite so TopSmall & WallTop mask WallOut in strict GML painter's order! */
    C2D_DrawImageAt(img, x, y, 0.0f, NULL, NT_WORLD_SCALE, NT_WORLD_SCALE);
    ++g_sprites_drawn_frame;
}

typedef struct DeferredRavenDraw {
    const char *name;
    float sx, sy, angle, image_index;
} DeferredRavenDraw;
static DeferredRavenDraw g_deferred_ravens[8];
static size_t g_deferred_raven_count = 0u;

/* A weapon's own sprite with its GML origin at (x, y); false when it is not in the sheet. */
static bool draw_weapon_at(uint16_t id, float x, float y, float degrees, float yscale, uint8_t shade)
{
    const NtWeaponAtlasEntry *entry = nt_weapon_atlas_find_id(id);
    C2D_Sprite sp;
    C2D_ImageTint tint;
    if (!g_weapon_sheet || !entry || !entry->count ||
        entry->frame >= C2D_SpriteSheetCount(g_weapon_sheet)) return false;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, entry->frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return false;
    C2D_SpriteSetCenter(&sp, (float)entry->origin_x / sp.image.subtex->width,
        (float)entry->origin_y / sp.image.subtex->height);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, yscale * NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&sp, -degrees * 0.01745329252f);
    C2D_PlainImageTint(&tint, C2D_Color32(shade, shade, shade, 255), 0.0f);
    C2D_DrawSpriteTinted(&sp, &tint);
    return true;
}

static void draw_player_back_weapon(float sx, float sy, float facing,
    const NtAreaAtlas *atlas)
{
    /* objects/Player/Draw_0.gml:54-57: draw secondary weapon on player's back (silver tint, 90 + 15*right). */
    const NtWeaponData *bwep = nt_game_secondary_weapon(&g_game);
    unsigned frame = atlas->revolver_frame;
    int16_t ox = atlas->revolver_origin_x, oy = atlas->revolver_origin_y;
    C2D_Sprite gun;
    C2D_ImageTint tint;
    if (!bwep || !atlas || !g_sheet || g_game.player_race_id == 7u) return; /* Steroids dual-wields */
    if (draw_weapon_at(bwep->id, sx - facing * 2.0f * NT_WORLD_SCALE, sy, 90.0f + 15.0f * facing,
            facing < 0.0f ? -1.0f : 1.0f, 192u)) return;
    if (bwep->id == 4u) { frame = atlas->machinegun_frame; ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y; }
    else if (bwep->id == 5u) { frame = atlas->shotgun_frame; ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y; }
    else if (bwep->id == 6u) { frame = atlas->crossbow_frame; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y; }
    else if (bwep->id == 7u) { frame = atlas->grenade_launcher_frame; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y; }
    else if (bwep->id == 34u) { frame = atlas->plasma_gun_frame; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y; }
    else if (bwep->id == 13u) { frame = atlas->shovel_frame; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y; }
    C2D_SpriteFromSheet(&gun, g_sheet, frame);
    if (!gun.image.subtex) return;
    C2D_SpriteSetCenter(&gun, gun.image.subtex->width ?
        (float)ox / gun.image.subtex->width : 0.5f,
        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
    C2D_SpriteSetPos(&gun, sx - facing * 2.0f * NT_WORLD_SCALE, sy);
    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, facing < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&gun, -(90.0f + 15.0f * facing) * 0.01745329252f);
    /* Player/Draw_0.gml:56: c_silver multiplicative tint (blend=0.0f preserves crisp black outlines). */
    C2D_PlainImageTint(&tint, C2D_Color32(192, 192, 192, 255), 0.0f);
    C2D_DrawSpriteTinted(&gun, &tint);
}

#define NT_WEP_CARD_X 76.0f
#define NT_WEP_CARD_Y 92.0f
#define NT_WEP_CARD_W 168.0f
#define NT_WEP_CARD_H 88.0f

static float nt_font_measure_width(float scale, const char *str)
{
    float w = 0.0f, max_w = 0.0f;
    const unsigned char *p = (const unsigned char *)str;
    if (!str) return 0.0f;
    while (*p) {
        uint16_t code;
        const NtFontGlyph *g;
        if (*p == '@' && p[1] != '\0') { p += 2; continue; }
        if (*p == '\n') { if (w > max_w) max_w = w; w = 0.0f; ++p; continue; }
        if ((*p & 0xE0u) == 0xC0u && p[1]) {
            code = (uint16_t)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
        } else {
            code = *p++;
        }
        g = nt_font_glyph_find(code);
        w += (float)(g ? g->shift : 6u) * scale;
    }
    return w > max_w ? w : max_w;
}

static bool g_font_outline; /* set only around text that sits on a busy background */

static void draw_nt_font_text(float x, float y, float scale, const char *str, u32 default_col)
{
    /* Renders text using original GML fntM1 bitmap glyphs (nt3ds_font.t3x) with 1px black drop-shadow
       and GML @r/@g/@y/@w/@s/@b/@p color codes (draw_text_nt). */
    float cx = x, cy = y;
    u32 col = default_col;
    const unsigned char *p = (const unsigned char *)str;
    const size_t sheet_cnt = g_font_sheet ? C2D_SpriteSheetCount(g_font_sheet) : 0u;
    if (!str || !g_font_sheet || !sheet_cnt) return;
    while (*p) {
        uint16_t code;
        const NtFontGlyph *g;
        if (*p == '@' && p[1] != '\0') {
            unsigned char c = p[1];
            if (c == 'r') col = C2D_Color32(255, 80, 80, 255);
            else if (c == 'g') col = C2D_Color32(110, 245, 110, 255);
            else if (c == 'y') col = C2D_Color32(255, 235, 90, 255);
            else if (c == 'w') col = C2D_Color32(255, 255, 255, 255);
            else if (c == 's') col = C2D_Color32(195, 210, 225, 255);
            else if (c == 'b') col = C2D_Color32(110, 185, 255, 255);
            else if (c == 'p') col = C2D_Color32(210, 130, 255, 255);
            p += 2;
            continue;
        }
        if (*p == '\n') { cx = x; cy += 9.0f * scale; ++p; continue; }
        if ((*p & 0xE0u) == 0xC0u && p[1]) {
            code = (uint16_t)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
        } else {
            code = *p++;
        }
        g = nt_font_glyph_find(code);
        if (!g && code >= 'a' && code <= 'z') g = nt_font_glyph_find((uint16_t)(code - 32u));
        if (g && g->code != 32u && g->frame < sheet_cnt) {
            C2D_Sprite sp;
            C2D_ImageTint sh_t, fg_t;
            C2D_SpriteFromSheet(&sp, g_font_sheet, g->frame);
            if (sp.image.subtex) {
                C2D_SpriteSetDepth(&sp, 0.96f);
                C2D_SpriteSetScale(&sp, scale, scale);
                C2D_PlainImageTint(&sh_t, C2D_Color32(0, 0, 0, 255), 1.0f);
                /* The atlas glyph has a clear 1 px margin: start one pixel up and left. */
                const float gx0 = cx + ((float)g->offset - 1.0f) * scale, gy0 = cy - scale;
                if (g_font_outline) { /* full 1 px black rim, for text over a busy background */
                    static const signed char rim[7][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}};
                    unsigned k;
                    for (k = 0u; k < 7u; ++k) {
                        C2D_SpriteSetPos(&sp, gx0 + (float)rim[k][0], gy0 + (float)rim[k][1]);
                        C2D_DrawSpriteTinted(&sp, &sh_t);
                    }
                }
                C2D_SpriteSetPos(&sp, gx0 + scale, gy0 + scale);
                C2D_DrawSpriteTinted(&sp, &sh_t);
                C2D_PlainImageTint(&fg_t, col, 1.0f);
                C2D_SpriteSetPos(&sp, gx0, gy0);
                C2D_DrawSpriteTinted(&sp, &fg_t);
            }
        }
        cx += (float)(g ? g->shift : 6u) * scale;
    }
}

static void draw_colored_gml_text(float x, float y, float z, float scale, const char *str, u32 default_col)
{
    (void)z;
    if (g_font_sheet) {
        draw_nt_font_text(x, y, scale * 2.5f, str, default_col);
        return;
    }
    /* Fallback to system font if nt3ds_font.t3x failed to load. */
    {
        float cx = x;
        u32 col = default_col;
        char seg[96];
        const char *p = str;
        if (!str) return;
        while (*p) {
            size_t len = 0u;
            if (*p == '@' && p[1] != '\0') {
                char c = p[1];
                if (c == 'r') col = C2D_Color32(255, 80, 80, 255);
                else if (c == 'g') col = C2D_Color32(110, 245, 110, 255);
                else if (c == 'y') col = C2D_Color32(255, 235, 90, 255);
                else if (c == 'w') col = C2D_Color32(255, 255, 255, 255);
                else if (c == 's') col = C2D_Color32(195, 210, 225, 255);
                else if (c == 'b') col = C2D_Color32(110, 185, 255, 255);
                else if (c == 'p') col = C2D_Color32(210, 130, 255, 255);
                p += 2;
                continue;
            }
            while (*p && *p != '@' && len + 1u < sizeof(seg)) seg[len++] = *p++;
            seg[len] = '\0';
            if (len > 0u) {
                C2D_Text t;
                float w = 0.0f, h = 0.0f;
                C2D_TextBufClear(g_text_buffer);
                C2D_TextParse(&t, g_text_buffer, seg);
                C2D_TextGetDimensions(&t, scale, scale, &w, &h);
                C2D_DrawText(&t, C2D_WithColor, cx, y, 0.2f, scale, scale, col);
                cx += w;
            }
        }
    }
}

static C2D_SpriteSheet ensure_secret_sheet(void)
{
    if (!g_secret_sheet) {
        g_secret_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_secret.t3x");
        if (g_secret_sheet) {
            C2D_Image img = C2D_SpriteSheetGetImage(g_secret_sheet, 0);
            if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    return g_secret_sheet && C2D_SpriteSheetCount(g_secret_sheet) >= SECRET_FRAMES ? g_secret_sheet : NULL;
}

/* Draws a structure frame centred on (x, y) in screen pixels. */
static void draw_secret_frame(unsigned frame, float x, float y, float scale)
{
    C2D_Sprite sp;
    if (!ensure_secret_sheet()) return;
    C2D_SpriteFromSheet(&sp, g_secret_sheet, frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, scale, scale);
    C2D_DrawSprite(&sp);
}

static C2D_SpriteSheet g_bfx_sheet[12]; /* 0 techno, 1 throne, 2 activation, 3 hunter, 4 mom, 5 dog,
    6 camp2, 7 nothing2, 8/9 appear, 10 win, 11 activate (second half) */
static float g_bfx_rotation; /* GML image_angle, degrees */

static C2D_SpriteSheet bfx_sheet(unsigned which)
{
    static const char *const paths[12] = {"romfs:/gfx/nt3ds_bfx_techno.t3x",
        "romfs:/gfx/nt3ds_bfx_throne.t3x", "romfs:/gfx/nt3ds_bfx_activate.t3x",
        "romfs:/gfx/nt3ds_bfx_hunter.t3x",
        "romfs:/gfx/nt3ds_bfx_mom.t3x",
        "romfs:/gfx/nt3ds_bfx_dog.t3x",
        "romfs:/gfx/nt3ds_bfx_camp2.t3x", "romfs:/gfx/nt3ds_bfx_nothing2.t3x",
        "romfs:/gfx/nt3ds_bfx_appear.t3x", "romfs:/gfx/nt3ds_bfx_appear2.t3x",
        "romfs:/gfx/nt3ds_bfx_win.t3x", "romfs:/gfx/nt3ds_bfx_activate2.t3x"};
    if (!g_bfx_sheet[which]) {
        g_bfx_sheet[which] = C2D_SpriteSheetLoad(paths[which]);
        if (!g_bfx_sheet[which]) {
            static unsigned s_logged;
            if (!(s_logged & (1u << which))) {
                FILE *fp = fopen(NT3DS_LOG, "a");
                s_logged |= 1u << which;
                if (fp) {
                    fprintf(fp, "sheet-fail bfx=%u linear=%lu\n", which,
                        (unsigned long)linearSpaceFree());
                    fclose(fp);
                }
            }
        }
    }
    return g_bfx_sheet[which];
}

static void unload_bfx_sheets(void)
{
    unsigned i;
    for (i = 0u; i < sizeof(g_bfx_sheet) / sizeof(g_bfx_sheet[0]); ++i)
        if (g_bfx_sheet[i]) { C2D_SpriteSheetFree(g_bfx_sheet[i]); g_bfx_sheet[i] = NULL; }
}

/* One frame with its GML origin at screen (x, y); xscale/yscale are GML scales. */
/* draw_sprite_ext semantics: the image scales and mirrors about its GML origin, which may
   lie outside a cropped frame (negative). Call after C2D_SpriteSetScale. */
static void sprite_origin_pivot(C2D_Sprite *sp, float ox, float oy, float xs, float ys)
{
    const float w = (float)sp->image.subtex->width, h = (float)sp->image.subtex->height;
    sp->params.center.x = (xs < 0.0f ? w - ox : ox) * fabsf(xs);
    sp->params.center.y = (ys < 0.0f ? h - oy : oy) * fabsf(ys);
}

static int g_deferred_tv_frame = -1;
static float g_deferred_tv_x, g_deferred_tv_y;

static void draw_bfx(unsigned which, unsigned frame, float x, float y, float ox, float oy,
    float xscale, float yscale, bool flash)
{
    C2D_SpriteSheet sheet;
    if (which == 2u && frame >= NT_BFX_ACTIVATE_ACTIVATE_FRAME + 10u) { /* and DeathLoop, packed after it */
        which = 11u;
        frame -= NT_BFX_ACTIVATE_ACTIVATE_FRAME + 10u;
    }
    sheet = bfx_sheet(which);
    C2D_Sprite sp;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sp, sheet, frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return;
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE * xscale, NT_WORLD_SCALE * yscale);
    sprite_origin_pivot(&sp, ox, oy, NT_WORLD_SCALE * xscale, NT_WORLD_SCALE * yscale);
    if (g_bfx_rotation != 0.0f) C2D_SpriteRotateDegrees(&sp, g_bfx_rotation);
    if (flash) { /* gpu_set_fog(true, c_white) */
        C2D_ImageTint tint;
        C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, 255), 1.0f);
        C2D_DrawSpriteTinted(&sp, &tint);
    } else {
        C2D_DrawSprite(&sp);
    }
    ++g_sprites_drawn_frame;
}

#define BFX(which, tag, index, x, y, xs, ys, flash) \
    draw_bfx((which), NT_BFX_##tag##_FRAME + (index), (x), (y), (float)NT_BFX_##tag##_OX, \
        (float)NT_BFX_##tag##_OY, (xs), (ys), (flash))
#define BFX_LOOP(tag, t) ((unsigned)(t) % NT_BFX_##tag##_COUNT)
#define BFX_ONCE(tag, t) ((unsigned)(t) < NT_BFX_##tag##_COUNT ? (unsigned)(t) : NT_BFX_##tag##_COUNT - 1u)

/* bm_add with image_alpha, for GammaGuts and its blast. */
static void draw_gamma(unsigned frame, float x, float y, float alpha)
{
    C2D_Sprite sp;
    C2D_ImageTint tint;
    C2D_SpriteFromSheet(&sp, g_mutation_sheet, frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_AlphaImageTint(&tint, alpha);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C2D_DrawSpriteTinted(&sp, &tint);
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

static C2D_SpriteSheet extra_sheet(void)
{
    if (!g_extra_sheet)
        g_extra_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_extra.t3x");
    return g_extra_sheet;
}

static C2D_SpriteSheet loops_sheet(void)
{
    if (!g_loops_sheet && !g_loops_failed) {
        g_loops_sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_loops.t3x");
        g_loops_failed = !g_loops_sheet;
        if (g_loops_sheet) {
            C2D_Image img = C2D_SpriteSheetGetImage(g_loops_sheet, 0);
            if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    return g_loops_sheet;
}

/* An effect packed only in its home area: the area sheet when it has it, the shared one otherwise. */
static C2D_SpriteSheet area_or_loops(unsigned *frame, unsigned *count, unsigned loops_frame, unsigned loops_count)
{
    if (*count) return g_sheet;
    *frame = loops_frame;
    *count = loops_count;
    return loops_sheet();
}

/* Frame of the shared loop sheet with its GML origin at (x, y). */
static void draw_loops_at(unsigned frame, float x, float y, float origin_x, float origin_y)
{
    C2D_Sprite sp;
    if (!loops_sheet() || frame >= C2D_SpriteSheetCount(loops_sheet())) return;
    C2D_SpriteFromSheet(&sp, loops_sheet(), frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return;
    C2D_SpriteSetCenter(&sp, origin_x / (float)sp.image.subtex->width, origin_y / (float)sp.image.subtex->height);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
}

/* Frame of the shared extra sheet with its GML origin at (x, y). */
static void draw_extra_rotated(unsigned frame, float x, float y, float origin_x, float origin_y, float degrees)
{
    C2D_Sprite sp;
    if (!extra_sheet() || frame >= C2D_SpriteSheetCount(extra_sheet())) return;
    C2D_SpriteFromSheet(&sp, extra_sheet(), frame);
    if (!sp.image.subtex || !sp.image.subtex->width || !sp.image.subtex->height) return;
    C2D_SpriteSetCenter(&sp, origin_x / (float)sp.image.subtex->width,
        origin_y / (float)sp.image.subtex->height);
    C2D_SpriteSetPos(&sp, x, y);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    if (degrees != 0.0f) C2D_SpriteSetRotationDegrees(&sp, degrees);
    C2D_DrawSprite(&sp);
}

static void draw_extra_at(unsigned frame, float x, float y, float origin_x, float origin_y)
{
    draw_extra_rotated(frame, x, y, origin_x, origin_y, 0.0f);
}
