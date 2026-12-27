/* The spinning portal behind the menus and between levels. Part of main.c: it is included from there and is not compiled on its own. */

/* Vertex of a spiral layer, rotated like GML image_angle (counter-clockwise on screen). */
static void spiral_point(float cx, float cy, float c, float sn, float x, float y, float *ox, float *oy)
{
    *ox = cx + x * c + y * sn;
    *oy = cy - x * sn + y * c;
}

/* Half the side of a ring's square, and the radius of its hole. */
static float spiral_outer(const NtSpiralLayer *layer, int area)
{
    return (area == 106 ? 640.0f : 320.0f) * layer->scale;
}

static float spiral_inner(const NtSpiralLayer *layer, int area)
{
    return (area == 106 ? 305.0f : 110.0f) * layer->scale;
}

/* sprSpiral drawn as geometry (same colours and hole as the sprite), so its diagonal
   edges stay straight at 25x instead of turning into saw teeth: round hole and one colour per ring.
   `over` is the next smaller ring, drawn on top. What lies inside its square is painted by it or by
   the ones after it, so here only the band around it is: painting the ~118 rings whole filled each
   screen dozens of times and took an Old 3DS to 16 fps. */
static void draw_spiral_layer(const NtSpiralLayer *layer, const NtSpiralLayer *over, int area, float ox, float oy)
{
    enum { STEPS = 48 }; /* divisible by every number of segments below */
    static float ring[STEPS + 1][2];
    const bool idpd = area == 106;
    const float outer = spiral_outer(layer, area);
    const float hole = spiral_inner(layer, area);
    const float covered = over ? spiral_outer(over, area) - 1.0f -
        hypotf(over->x - layer->x, over->y - layer->y) : 0.0f;
    const bool hidden_hole = covered > hole;
    const float inner = hidden_hole ? covered : hole;
    /* citro2d keeps ~16k triangles per frame for both screens. The hole needs more sides the bigger it
       is; an edge hidden under the next ring does not. */
    const unsigned segments = hidden_hole || inner < 30.0f ? 8u : inner < 80.0f ? 12u : inner < 150.0f ? 16u : 24u;
    const float keep = 1.0f - nt_spiral_shade(layer);
    const float radians = (layer->angle + 45.0f) * 0.01745329252f;
    const float c = cosf(radians), sn = sinf(radians);
    const float cx = ox + layer->x, cy = oy + layer->y;
    u32 color;
    unsigned i;
    {   /* what is not painted here already takes in the farthest corner of the screen */
        const float fx = cx > 200.0f ? cx : 400.0f - cx, fy = cy > 120.0f ? cy : 240.0f - cy;
        if (inner * inner > fx * fx + fy * fy) return;
    }
    if (ring[0][0] == 0.0f)
        for (i = 0u; i <= STEPS; ++i) {
            const float a = (45.0f + 360.0f * (float)i / (float)STEPS) * 0.01745329252f;
            ring[i][0] = cosf(a);
            ring[i][1] = sinf(a);
        }
    if (idpd) {
        color = C2D_Color32((u8)(14.0f * keep), (u8)(19.0f * keep), (u8)(134.0f * keep), 255);
    } else if (area == 100) {
        color = C2D_Color32((u8)(105.5f * keep), (u8)(140.5f * keep), (u8)(2.5f * keep), 255);
    } else {
        color = C2D_Color32((u8)(58.5f * keep), (u8)(24.5f * keep), (u8)(80.5f * keep), 255);
    }
    for (i = 0u; i < segments; ++i) {
        float px[4], py[4], ux[2], uy[2], rim[2];
        unsigned k;
        for (k = 0u; k < 2u; ++k) {
            const unsigned step = (i + k) * STEPS / segments;
            ux[k] = ring[step][0];
            uy[k] = ring[step][1];
            rim[k] = outer / fmaxf(fabsf(ux[k]), fabsf(uy[k])); /* to the square border */
            spiral_point(cx, cy, c, sn, ux[k] * rim[k], uy[k] * rim[k], &px[k], &py[k]);
            spiral_point(cx, cy, c, sn, ux[k] * inner, uy[k] * inner, &px[k + 2u], &py[k + 2u]);
        }
        C2D_DrawTriangle(px[0], py[0], color, px[1], py[1], color, px[2], py[2], color, 0.0f);
        C2D_DrawTriangle(px[1], py[1], color, px[3], py[3], color, px[2], py[2], color, 0.0f);
        if (!idpd) continue;
        /* The 3DS does not antialias: fade a 1.5 px fringe over the hole and the rim. */
        {
            const u32 clear = color & 0x00FFFFFFu;
            float qx[2], qy[2];
            if (!hidden_hole && inner > 2.0f) {
                for (k = 0u; k < 2u; ++k)
                    spiral_point(cx, cy, c, sn, ux[k] * (inner - 1.5f), uy[k] * (inner - 1.5f), &qx[k], &qy[k]);
                C2D_DrawTriangle(px[2], py[2], color, px[3], py[3], color, qx[0], qy[0], clear, 0.0f);
                C2D_DrawTriangle(px[3], py[3], color, qx[1], qy[1], clear, qx[0], qy[0], clear, 0.0f);
            }
            if (outer < 300.0f) {
                for (k = 0u; k < 2u; ++k)
                    spiral_point(cx, cy, c, sn, ux[k] * (rim[k] + 1.5f), uy[k] * (rim[k] + 1.5f), &qx[k], &qy[k]);
                C2D_DrawTriangle(px[0], py[0], color, px[1], py[1], color, qx[0], qy[0], clear, 0.0f);
                C2D_DrawTriangle(px[1], py[1], color, qx[1], qy[1], clear, qx[0], qy[0], clear, 0.0f);
            }
        }
    }
}

static void draw_spiral_rings(const NtSpiral *spiral, int area, float ox, float oy)
{
    const NtSpiralLayer *layer = NULL;
    size_t n;
    for (n = 0u; n < NT_SPIRAL_CAPACITY; ++n) { /* oldest (largest) first */
        const NtSpiralLayer *next = &spiral->layers[(spiral->next + n) % NT_SPIRAL_CAPACITY];
        if (!next->active || spiral_outer(next, area) < 0.5f) continue;
        if (layer) draw_spiral_layer(layer, next, area, ox, oy);
        layer = next;
    }
    if (layer) draw_spiral_layer(layer, NULL, area, ox, oy);
}

static void draw_spiral_sprite(C2D_SpriteSheet sheet, unsigned frame, float x, float y,
    float center_x, float scale, float degrees, float black)
{
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sprite, sheet, frame);
    if (!sprite.image.subtex) return;
    C2D_SpriteSetCenter(&sprite, center_x, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_SpriteSetScale(&sprite, scale, scale);
    C2D_SpriteSetRotation(&sprite, -degrees * 0.01745329252f);
    C2D_PlainImageTint(&tint, C2D_Color32(0, 0, 0, 255),
        black < 0.0f ? 0.0f : (black > 1.0f ? 1.0f : black));
    C2D_DrawSpriteTinted(&sprite, &tint);
}

/* scripts/scrDrawSpiral: tunnel, lightning, area debris and the spinning character. */
/* scrDrawSpiral: the run's crown circles the mutant inside the portal. */
static void draw_spiral_crown(float angle, float ox, float oy)
{
    static const unsigned idle[12] = {
#define NT_CROWN_IDLE(n) NT_EXTRA_CROWN##n##_IDLE_FRAME
        NT_CROWN_IDLE(2), NT_CROWN_IDLE(3), NT_CROWN_IDLE(4), NT_CROWN_IDLE(5), NT_CROWN_IDLE(6),
        NT_CROWN_IDLE(7), NT_CROWN_IDLE(8), NT_CROWN_IDLE(9), NT_CROWN_IDLE(10),
        NT_CROWN_IDLE(11), NT_CROWN_IDLE(12), NT_CROWN_IDLE(13)
#undef NT_CROWN_IDLE
    };
    const unsigned id = g_game.players[0].crown_id;
    const float radius = 15.0f + sinf(angle / 60.0f) * 4.0f;
    const float heading = (-angle / 5.3f) * 0.01745329252f; /* lengthdir: degrees, y up */
    if (id < 2u || id > 13u) return;
    draw_spiral_sprite(extra_sheet(), idle[id - 2u], ox + cosf(heading) * radius,
        oy - sinf(heading) * radius, 0.5f, 0.6f + sinf(angle / 200.0f) / 4.0f, -angle * 2.2f, 0.0f);
}

/* The mutant of g_game.players[0], spinning: spr_hurt, which a headless Chicken has changed too. */
static void draw_spiral_mutant(float x, float y, float angle)
{
    const NtCharacterAtlasSprite *race = nt_character_sprite_find(g_game.player_race_id);
    unsigned frame = race ? race->hurt_frame : 0u, count = race ? race->hurt_count : 0u;
    if (g_game.players[0].active && g_game.players[0].headless && nt_ability_atlas.chicken_hl_hurt_count) {
        frame = nt_ability_atlas.chicken_hl_hurt_frame;
        count = nt_ability_atlas.chicken_hl_hurt_count;
    }
    if (!count) return;
    draw_spiral_sprite(g_char_sheet, frame + (count > 1u ? 1u : 0u), x, y, 0.5f,
        0.8f + sinf(angle / 200.0f) / 5.0f, -angle * 2.0f, 0.0f);
}

static void draw_spiral(const NtSpiral *spiral, int area, float ox, float oy, bool character)
{
    const NtPortalAtlasEntry *lightning = nt_portal_atlas_find("PortalLightning");
    const NtPortalAtlasEntry *bits, *dust;
    char name[16];
    size_t n;
    draw_spiral_rings(spiral, area, ox, oy);
    /* scrDrawSpiral draws each bolt just under its own ring, where every smaller ring born later
       hides it: only a sliver at the very centre stayed visible. They go over the tunnel here. */
    for (n = 0u; lightning && lightning->idle_count && n < NT_SPIRAL_CAPACITY; ++n) {
        const NtSpiralLayer *layer = &spiral->layers[(spiral->next + n) % NT_SPIRAL_CAPACITY];
        if (!layer->active || layer->lanim <= 0.0f || layer->lanim >= 6.0f) continue;
        draw_spiral_sprite(g_portal_sheet,
            lightning->idle_frame + (unsigned)layer->lanim % lightning->idle_count,
            ox + layer->x, oy + layer->y, 180.0f / 176.0f, layer->scale,
            layer->angle + layer->langle, 0.4f - layer->scale * 0.5f);
    }
    snprintf(name, sizeof(name), "Debris%d", area);
    bits = nt_portal_atlas_find(name);
    if (bits && strcmp(bits->name, name) != 0) bits = NULL; /* find() falls back to entry 0 */
    dust = nt_portal_atlas_find("Dust");
    for (n = 0u; n < NT_SPIRAL_DEBRIS_CAPACITY; ++n) {
        const NtSpiralDebris *d = &spiral->debris[n];
        const NtPortalAtlasEntry *entry = d->dust ? dust : bits;
        if (!d->active || !entry || !entry->idle_count) continue;
        draw_spiral_sprite(g_portal_sheet,
            entry->idle_frame + (unsigned)d->frame % entry->idle_count,
            ox + d->x, oy + d->y, 0.5f, d->scale * 1.5f, d->rotation,
            (1.0f - d->scale) * 0.6f);
    }
    if (!character || spiral->closing) return;
    draw_spiral_crown(spiral->angle, ox, oy);
    draw_spiral_mutant(ox, oy, spiral->angle);
    /* The partner spins beside: 8, 6 pixels off and 50 degrees ahead (scrDrawSpiral). */
    if (g_game.active_player_count > 1u) {
        const bool swapped = g_game.partner_in_turn != 0u;
        nt_game_draw_swap_partner(&g_game, !swapped);
        draw_spiral_mutant(ox + 8.0f, oy + 6.0f, spiral->angle + 50.0f);
        nt_game_draw_swap_partner(&g_game, swapped);
    }
}

static void draw_loading_spiral(void)
{
    draw_spiral(&g_spiral, current_area_id(), 200.0f, 120.0f, true);
}
