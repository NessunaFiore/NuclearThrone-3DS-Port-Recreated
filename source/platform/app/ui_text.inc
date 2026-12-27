/* Text and small pieces every menu draws with. Part of main.c: it is included from there and is not compiled on its own. */

static void blend_additive(void)
{
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE,
        GPU_SRC_ALPHA, GPU_ONE);
}

static void blend_normal(void)
{
    C2D_Flush();
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
        GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

static void draw_ui_sprite(size_t frame, float x, float y, float depth, float alpha)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    if (!g_ui_sheet || frame >= C2D_SpriteSheetCount(g_ui_sheet)) return;
    C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, floorf(x), floorf(y));
    C2D_SpriteSetDepth(&sprite, depth);
    if (alpha >= 1.0f) {
        C2D_DrawSprite(&sprite);
        return;
    }
    C2D_AlphaImageTint(&tint, alpha);
    C2D_DrawSpriteTinted(&sprite, &tint);
}

/* draw_text_bigname: brush font with a black outline, centred on (center_x, center_y). */
static const char *tr(NtStr id)
{
    return nt_str(id, g_settings.percent[NT_SETTING_LANGUAGE]);
}

static void draw_big_text(float center_x, float center_y, const char *text, u32 color)
{
    draw_big_fit(center_x, center_y, text, color, 312.0f);
}

static void draw_big_fit(float center_x, float center_y, const char *text, u32 color, float max_w)
{
    static const float outline[4][2] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {2.0f, 2.0f}};
    const float full = nt_bigfont_width(text, NT_BIGFONT_SCALE);
    const float scale = full > max_w ? NT_BIGFONT_SCALE * max_w / full : NT_BIGFONT_SCALE;
    float x = floorf(center_x - nt_bigfont_width(text, scale) * 0.5f);
    const float y = floorf(center_y - 20.0f * scale);
    uint32_t code;
    if (!g_ui_sheet) return;
    while (text && (code = nt_bigfont_next(&text)) != 0u) {
        const int index = nt_bigfont_index(code);
        const NtBigGlyph *glyph = nt_bigfont_glyph(index);
        /* The atlas holds the 75 Latin frames first and the Cyrillic ones at its end. */
        const size_t frame = index < 75 ? (size_t)index : UI_CYRILLIC + (size_t)index - 75u;
        if (glyph && code != ' ' && frame < C2D_SpriteSheetCount(g_ui_sheet)) {
            C2D_Sprite sprite;
            C2D_ImageTint tint;
            unsigned i;
            C2D_SpriteFromSheet(&sprite, g_ui_sheet, frame);
            if (sprite.image.subtex) {
                const float left = x - (float)glyph->left * scale;
                C3D_TexSetFilter(sprite.image.tex, GPU_LINEAR, GPU_NEAREST);
                C2D_SpriteSetScale(&sprite, scale, scale);
                C2D_SpriteSetDepth(&sprite, 0.96f);
                C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255), 1.0f);
                for (i = 0u; i < 4u; ++i) {
                    C2D_SpriteSetPos(&sprite, left + outline[i][0], y + outline[i][1]);
                    C2D_DrawSpriteTinted(&sprite, &tint);
                }
                C2D_PlainImageTint(&tint, color, 1.0f);
                C2D_SpriteSetPos(&sprite, left, y);
                C2D_DrawSpriteTinted(&sprite, &tint);
            }
        }
        x += (float)(glyph ? glyph->width + 2u : 12u) * scale;
    }
}
