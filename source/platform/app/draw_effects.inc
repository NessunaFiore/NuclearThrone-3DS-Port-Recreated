/* Drawing explosions, sparks, smoke, shells and every other short effect.
   Part of draw_entity.inc: it is included from there and is not compiled on its own. */

static bool draw_portal(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtPortalAtlasEntry *pentry = nt_portal_atlas_find(name);
        unsigned base = 0u, count = 0u, frame = (unsigned)floorf(angle);
        C2D_Sprite portal;
        if (g_portal_sheet && pentry) {
            if (state == NT_GAME_STATE_FIRE) {
                base = pentry->spawn_frame; count = pentry->spawn_count;
            } else if (state == NT_GAME_STATE_FADE) {
                base = pentry->disappear_frame; count = pentry->disappear_count;
            } else {
                base = pentry->idle_frame; count = pentry->idle_count;
            }
            if (count) {
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&portal, g_portal_sheet, base + frame);
                if (portal.image.subtex) {
                    /* image_xscale: the exit portal faces the player. */
                    C2D_SpriteSetCenter(&portal, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&portal, sx, sy);
                    C2D_SpriteSetScale(&portal,
                        image_index < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&portal);
                    return true;
                }
            }
        }
        {
            const NtAreaAtlas *atlas = current_atlas();
            if (atlas && state == NT_GAME_STATE_FIRE) {
                base = atlas->portal_spawn_frame; count = atlas->portal_spawn_count;
            } else if (atlas && state == NT_GAME_STATE_FADE) {
                base = atlas->portal_disappear_frame; count = atlas->portal_disappear_count;
            } else if (atlas) {
                base = atlas->portal_idle_frame; count = atlas->portal_idle_count;
            }
            if (atlas && g_sheet && count) {
                if (frame >= count) frame = count - 1u;
                C2D_SpriteFromSheet(&portal, g_sheet, base + frame);
                if (portal.image.subtex) {
                    C2D_SpriteSetPos(&portal,
                        sx - portal.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                        sy - portal.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                    C2D_SpriteSetScale(&portal, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&portal);
                    return true;
                }
            }
        }
    }
    C2D_DrawCircleSolid(sx, sy, 0.2f, 13.0f,
        state == NT_GAME_STATE_FADE ? C2D_Color32(245, 230, 255, 100) :
        C2D_Color32(180, 90, 255, 220));
    C2D_DrawCircleSolid(sx, sy, 0.3f, 8.0f, C2D_Color32(20, 10, 38, 255));
    return true;
    return false;
}

static bool draw_enemy_explosion(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite sprite;
        if (atlas && g_sheet && atlas->sniper_explosion_count) {
            unsigned frame = (unsigned)floorf(angle * 9.2f);
            if (frame >= atlas->sniper_explosion_count) frame = atlas->sniper_explosion_count - 1u;
            C2D_SpriteFromSheet(&sprite, g_sheet, atlas->sniper_explosion_frame + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                    sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.3f, (4.0f + image_index * 12.0f) * NT_WORLD_SCALE,
            C2D_Color32(255, 150, 45, 180));
        C2D_DrawCircleSolid(sx, sy, 0.4f, (2.0f + image_index * 5.0f) * NT_WORLD_SCALE,
            C2D_Color32(255, 235, 170, 230));
    }
    return true;
    return false;
}

static bool draw_plasma_impact(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (self->name && strcmp(self->name, "PopoPlasmaImpact") == 0) { /* PlasmaBall/Destroy_0.gml:5 */
        const unsigned f = (unsigned)image_index;
        draw_loops_at(NT_LOOPS_POPO_PLASMA_HIT_FRAME +
            (f < NT_LOOPS_POPO_PLASMA_HIT_COUNT ? f : NT_LOOPS_POPO_PLASMA_HIT_COUNT - 1u), sx, sy, 16.0f, 16.0f);
        return true;
    }
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite sprite;
        if (atlas && g_sheet && atlas->plasma_impact_count) {
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= atlas->plasma_impact_count) frame = atlas->plasma_impact_count - 1u;
            C2D_SpriteFromSheet(&sprite, g_sheet, atlas->plasma_impact_frame + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, sx, sy);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        /* The visible fallback is also recorded by the asset pipeline. */
        C2D_DrawCircleSolid(sx, sy, 0.35f, 10.0f * NT_WORLD_SCALE,
            C2D_Color32(90, 235, 230, 200));
    }
    return true;
    return false;
}

static bool draw_floor_explosion(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned first = atlas ? atlas->exploder_explo_frame : 0u, total = atlas ? atlas->exploder_explo_count : 0u;
        const C2D_SpriteSheet sheet = area_or_loops(&first, &total, NT_LOOPS_EXPLODER_FRAME, NT_LOOPS_EXPLODER_COUNT);
        if (sheet) {
            C2D_Sprite ex;
            unsigned frame = (unsigned)floorf(angle * (float)total);
            if (frame >= total) frame = total - 1u;
            C2D_SpriteFromSheet(&ex, sheet, first + frame);
            if (ex.image.subtex) {
                C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ex, sx, sy);
                C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ex);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.35f, 3.0f + angle * 8.0f,
            C2D_Color32(110, 230, 120, 175));
        return true;
    }
    return false;
}

static bool draw_bullet_hit(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->bullet_hit_count) {
            C2D_Sprite impact;
            unsigned frame = (unsigned)floorf(angle);
            const float rotation = (angle - floorf(angle)) * 360.0f;
            if (frame >= atlas->bullet_hit_count) frame = atlas->bullet_hit_count - 1u;
            C2D_SpriteFromSheet(&impact, g_sheet, atlas->bullet_hit_frame + frame);
            if (impact.image.subtex) {
                C2D_SpriteSetPos(&impact,
                    sx - atlas->bullet_hit_origin_x * NT_WORLD_SCALE,
                    sy - atlas->bullet_hit_origin_y * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&impact, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&impact, -rotation * 0.01745329252f);
                C2D_DrawSprite(&impact);
            }
        }
        return true;
    }
    return false;
}

static bool draw_smoke_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (kind == NT_GAME_DRAW_PLASMA_TRAIL && self->name && strcmp(self->name, "PopoPlasmaTrail") == 0) {
        draw_loops_at(NT_LOOPS_POPO_PLASMA_TRAIL_FRAME + (unsigned)image_index % NT_LOOPS_POPO_PLASMA_TRAIL_COUNT,
            sx, sy, 4.0f, 4.0f);
        return true;
    }
    if (kind == NT_GAME_DRAW_BOLT_TRAIL) {
        /* scrBoltTrail + BoltTrail/Step_0: a line one step long that thins out by 0.2 per tick.
           state holds the length in 1/4 px, image_index the current thickness. */
        const float rad = angle * 0.01745329252f, length = (float)self->state * 0.25f * NT_WORLD_SCALE;
        const float half = image_index * 0.5f * NT_WORLD_SCALE;
        const float c = cosf(rad), sn = sinf(rad);
        const bool ultra = self->name && strcmp(self->name, "UltraBoltTrail") == 0;
        const u32 color = ultra ? C2D_Color32(0, 255, 0, 255) : C2D_Color32(255, 255, 255, 255);
        const float ex = sx + c * length, ey = sy - sn * length, nx = sn * half, ny = c * half;
        C2D_DrawTriangle(sx + nx, sy + ny, color, sx - nx, sy - ny, color, ex + nx, ey + ny, color, 0.0f);
        C2D_DrawTriangle(sx - nx, sy - ny, color, ex - nx, ey - ny, color, ex + nx, ey + ny, color, 0.0f);
        return true;
    }
    if (g_weapon_sheet) {
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_SMOKE) { base = nt_weapon_fx_atlas.smoke_frame; count = nt_weapon_fx_atlas.smoke_count; }
        else if (kind == NT_GAME_DRAW_PLASMA_TRAIL) { base = nt_weapon_fx_atlas.plasma_trail_frame; count = nt_weapon_fx_atlas.plasma_trail_count; }
        else if (kind == NT_GAME_DRAW_DUST) { base = nt_weapon_fx_atlas.dust_frame; count = nt_weapon_fx_atlas.dust_count; }
        else if (kind == NT_GAME_DRAW_MELEE_HIT_WALL) { base = nt_weapon_fx_atlas.melee_hit_wall_frame; count = nt_weapon_fx_atlas.melee_hit_wall_count; }
        else if (kind == NT_GAME_DRAW_DEFLECT) { base = nt_weapon_fx_atlas.deflect_frame; count = nt_weapon_fx_atlas.deflect_count; }
        else if (kind == NT_GAME_DRAW_FEATHER) { base = nt_weapon_fx_atlas.feather_frame; count = nt_weapon_fx_atlas.feather_count; }
        else if (kind == NT_GAME_DRAW_LEAF) { base = nt_weapon_fx_atlas.leaf_frame; count = nt_weapon_fx_atlas.leaf_count; }
        else if (kind == NT_GAME_DRAW_SHOT_SHELL) { base = nt_weapon_fx_atlas.shot_shell_frame; count = nt_weapon_fx_atlas.shot_shell_count; }
        if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite fx;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= count) frame = count - 1u;
            C2D_SpriteFromSheet(&fx, g_weapon_sheet, base + frame);
            if (fx.image.subtex) {
                C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                C2D_SpriteSetPos(&fx, sx, sy);
                C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                C2D_DrawSprite(&fx);
            }
        }
    }
    return true;
    return false;
}

static bool draw_heavy_shell(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet && nt_weapon_fx_atlas.heavy_shell_count) {
        C2D_Sprite hs;
        C2D_SpriteFromSheet(&hs, g_weapon_sheet, nt_weapon_fx_atlas.heavy_shell_frame);
        if (hs.image.subtex) {
            C2D_SpriteSetCenter(&hs, 0.5f, 0.5f);
            C2D_SpriteSetPos(&hs, sx, sy);
            C2D_SpriteSetScale(&hs, NT_WORLD_SCALE, NT_WORLD_SCALE);
            C2D_SpriteSetRotation(&hs, angle * 0.01745329252f);
            C2D_DrawSprite(&hs);
        }
    }
    return true;
    return false;
}

static bool draw_shell(NtDrawArgs *self)
{
    float angle = self->angle;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite casing;
        if (atlas && g_sheet && atlas->shell_casing_count) {
            C2D_SpriteFromSheet(&casing, g_sheet, atlas->shell_casing_frame);
            if (casing.image.subtex) {
                C2D_SpriteSetPos(&casing,
                    sx - atlas->shell_casing_origin_x,
                    sy - atlas->shell_casing_origin_y);
                C2D_SpriteSetRotation(&casing, angle * 0.01745329252f);
                C2D_DrawSprite(&casing);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 1.5f, C2D_Color32(225, 110, 60, 255));
    }
    return true;
    return false;
}

static bool draw_revive_circle(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned first = atlas ? atlas->revive_circle_frame : 0u, count = atlas ? atlas->revive_circle_count : 0u;
        const C2D_SpriteSheet sheet = area_or_loops(&first, &count,
            NT_LOOPS_REVIVE_CIRCLE_FRAME, NT_LOOPS_REVIVE_CIRCLE_COUNT);
        if (sheet) {
            C2D_Sprite rc;
            C2D_SpriteFromSheet(&rc, sheet, first + (unsigned)floorf(image_index) % count);
            if (rc.image.subtex) {
                C2D_SpriteSetCenter(&rc, 0.5f, 0.5f);
                C2D_SpriteSetPos(&rc, sx, sy);
                C2D_SpriteSetScale(&rc, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&rc);
                return true;
            }
        }
        /* Red Necromancer summoning circle fallback when outside Area 6. */
        C2D_DrawCircleSolid(sx, sy, 0.25f, 16.0f * NT_WORLD_SCALE, C2D_Color32(220, 15, 50, 125));
        C2D_DrawCircleSolid(sx, sy, 0.26f, 10.0f * NT_WORLD_SCALE, C2D_Color32(255, 60, 80, 180));
        return true;
    }
    return false;
}

static bool draw_small_explosion_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet) {
        unsigned base = 0u, count = 0u, frame;
        if (kind == NT_GAME_DRAW_SMALL_EXPLOSION) { base = nt_weapon_fx_atlas.small_explosion_frame; count = nt_weapon_fx_atlas.small_explosion_count; }
        else if (kind == NT_GAME_DRAW_GREEN_EXPLOSION) { base = nt_weapon_fx_atlas.green_explosion_frame; count = nt_weapon_fx_atlas.green_explosion_count; }
        else if (kind == NT_GAME_DRAW_MEAT_EXPLOSION) { base = nt_weapon_fx_atlas.meat_explosion_frame; count = nt_weapon_fx_atlas.meat_explosion_count; }
        else if (kind == NT_GAME_DRAW_SCORCHMARK) { base = nt_weapon_fx_atlas.scorchmark_frame; count = nt_weapon_fx_atlas.scorchmark_count; }
        else if (kind == NT_GAME_DRAW_MELT_SPLAT) { base = nt_weapon_fx_atlas.melt_splat_frame; count = nt_weapon_fx_atlas.melt_splat_count; }
        else if (kind == NT_GAME_DRAW_MELT_SPLAT_BIG) { base = nt_weapon_fx_atlas.melt_splat_big_frame; count = nt_weapon_fx_atlas.melt_splat_big_count; }
        else if (kind == NT_GAME_DRAW_MELT_GHOST) { base = nt_weapon_fx_atlas.melt_ghost_frame; count = nt_weapon_fx_atlas.melt_ghost_count; }
        else { base = nt_weapon_fx_atlas.blood_streak_frame; count = nt_weapon_fx_atlas.blood_streak_count; }
        if (count && base < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite sp;
            frame = (unsigned)floorf(image_index);
            if (frame >= count) frame = count - 1u;
            if (base + frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_SpriteFromSheet(&sp, g_weapon_sheet, base + frame);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, sx, sy);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    if (kind == NT_GAME_DRAW_BLOOD_STREAK)
                        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
                    C2D_DrawSprite(&sp);
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_frog_heal(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(4, MOM_HEAL, BFX_ONCE(MOM_HEAL, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_acid_streak(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = -angle;
    BFX(4, MOM_ACID, BFX_ONCE(MOM_ACID, image_index), sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_disc_trail(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_DISC_TRAIL_FRAME + (unsigned)image_index % NT_EXTRA_DISC_TRAIL_COUNT,
        sx, sy, 6.0f, 6.0f);
    return true;
    return false;
}

static bool draw_laser_brain(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_LASER_BRAIN_FRAME + (unsigned)image_index % NT_EXTRA_LASER_BRAIN_COUNT,
        sx, sy, 8.0f, 8.0f);
    return true;
    return false;
}

static bool draw_impact(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
#define NT_HIT(n, o) { NT_EXTRA_##n##_FRAME, NT_EXTRA_##n##_COUNT, o }
        static const struct { unsigned first, count; float origin; } hit[12] = {
            NT_HIT(HIT_SHELL, 8.0f), NT_HIT(HIT_HEAVY, 12.0f), NT_HIT(HIT_ULTRA, 12.0f),
            NT_HIT(HIT_ULTRASHELL, 8.0f), NT_HIT(HIT_SLUG, 16.0f), NT_HIT(HIT_HEAVYSLUG, 24.0f),
            NT_HIT(HIT_SUPERFLAK, 24.0f), NT_HIT(HIT_IDPD, 8.0f), NT_HIT(HIT_SCORPION, 12.0f),
            NT_HIT(FADE_SLUG, 12.0f), NT_HIT(FADE_HEAVYSLUG, 16.0f),
            NT_HIT(FADE_POPOSLUG, 12.0f)};
#undef NT_HIT
        const unsigned code = (unsigned)image_index, v = code / 100u;
        unsigned frame = code % 100u;
        C2D_Sprite sp;
        if (v < 1u || v > 12u || !extra_sheet()) return true;
        if (frame >= hit[v - 1u].count) frame = hit[v - 1u].count - 1u;
        C2D_SpriteFromSheet(&sp, extra_sheet(), hit[v - 1u].first + frame);
        if (!sp.image.subtex || !sp.image.subtex->width) return true;
        C2D_SpriteSetCenter(&sp, hit[v - 1u].origin / (float)sp.image.subtex->width,
            hit[v - 1u].origin / (float)sp.image.subtex->height);
        C2D_SpriteSetPos(&sp, sx, sy);
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
        C2D_DrawSprite(&sp);
    }
    return true;
    return false;
}

static bool draw_heal_fx(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* HealFX: sprHealFX 16x20 origin (8,10), once, rising */
    draw_extra_at(NT_EXTRA_HEAL_FX_FRAME + ((unsigned)image_index < NT_EXTRA_HEAL_FX_COUNT ?
        (unsigned)image_index : NT_EXTRA_HEAL_FX_COUNT - 1u), sx, sy, 8.0f, 10.0f);
    return true;
    return false;
}

static bool draw_laser_spark(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* LaserCharge/Create_0: image_index = random(4), image_speed = 0 */
    draw_extra_at(NT_EXTRA_LASER_CHARGE_FRAME + (unsigned)image_index % NT_EXTRA_LASER_CHARGE_COUNT,
        sx, sy, 3.0f, 3.0f);
    return true;
    return false;
}

static bool draw_throw_hit(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* ThrowHit/Create_0: image_angle = random_angle */
    {
        C2D_Sprite sp;
        unsigned frame = (unsigned)image_index;
        if (!extra_sheet()) return true;
        if (frame >= NT_EXTRA_THROW_HIT_COUNT) frame = NT_EXTRA_THROW_HIT_COUNT - 1u;
        C2D_SpriteFromSheet(&sp, extra_sheet(), NT_EXTRA_THROW_HIT_FRAME + frame);
        if (!sp.image.subtex || !sp.image.subtex->width) return true;
        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sp, sx, sy);
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
        C2D_DrawSprite(&sp);
    }
    return true;
    return false;
}

static bool draw_curse(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_CURSE_FRAME + (unsigned)image_index % NT_EXTRA_CURSE_COUNT,
        sx, sy, 4.0f, 4.0f);
    return true;
    return false;
}

static bool draw_gold_sparkle(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    draw_extra_at(NT_EXTRA_GOLD_SPARKLE_FRAME +
        (unsigned)image_index % NT_EXTRA_GOLD_SPARKLE_COUNT, sx, sy, 8.0f, 8.0f);
    return true;
    return false;
}

static bool draw_ground_flame(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* sprGroundFlame / sprGroundFlameDisappear (9x12, origin 4,6) live in the global extra atlas,
           so they draw in every area (Palace generators, Throne room, ...). */
        const bool fading = state == NT_GAME_STATE_DEAD;
        const unsigned count = fading ? NT_EXTRA_GROUND_FLAME_OUT_COUNT : NT_EXTRA_GROUND_FLAME_COUNT;
        unsigned frame = (unsigned)floorf(image_index);
        frame = fading ? (frame < count ? frame : count - 1u) : frame % count;
        draw_extra_at((fading ? NT_EXTRA_GROUND_FLAME_OUT_FRAME : NT_EXTRA_GROUND_FLAME_FRAME) + frame,
            sx, sy, 4.0f, 6.0f);
        return true;
    }
    return false;
}

static bool draw_toxic_gas(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->toxic_gas_count) {
            C2D_Sprite gas;
            C2D_SpriteFromSheet(&gas, g_sheet, atlas->toxic_gas_frame +
                ((unsigned)floorf(image_index) % atlas->toxic_gas_count));
            if (gas.image.subtex) {
                C2D_SpriteSetCenter(&gas, 0.5f, 0.5f);
                C2D_SpriteSetPos(&gas, sx, sy);
                C2D_SpriteSetScale(&gas, 0.85f * NT_WORLD_SCALE, 0.85f * NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&gas, angle * 0.01745329252f);
                C2D_DrawSprite(&gas);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.25f, 7.0f * NT_WORLD_SCALE, C2D_Color32(95, 220, 75, 165));
        return true;
    }
    return false;
}

static bool draw_popo_explosion(NtDrawArgs *self)
{
    const unsigned count = nt_weapon_fx_atlas.popo_explosion_count;
    unsigned f = (unsigned)floorf(self->angle * (float)count); /* sprPopoExplo, in every area */
    C2D_Sprite ex;
    if (!g_weapon_sheet || !count) return false;
    if (f >= count) f = count - 1u;
    if (nt_weapon_fx_atlas.popo_explosion_frame + f >= C2D_SpriteSheetCount(g_weapon_sheet)) return false;
    C2D_SpriteFromSheet(&ex, g_weapon_sheet, nt_weapon_fx_atlas.popo_explosion_frame + f);
    if (!ex.image.subtex) return false;
    C2D_SpriteSetCenter(&ex, 0.5f, 0.5f);
    C2D_SpriteSetPos(&ex, self->sx, self->sy);
    C2D_SpriteSetScale(&ex, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&ex);
    return true;
}

static bool draw_idpd_portal(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        const bool closing = name && strcmp(name, "IDPDPortalClose") == 0;
        unsigned frame = atlas ? (closing ? atlas->idpd_portal_close_frame : atlas->idpd_portal_frame) : 0u;
        unsigned count = atlas ? (closing ? atlas->idpd_portal_close_count : atlas->idpd_portal_count) : 0u;
        const C2D_SpriteSheet sheet = area_or_loops(&frame, &count,
            closing ? NT_LOOPS_IDPD_PORTAL_CLOSE_FRAME : NT_LOOPS_IDPD_PORTAL_FRAME,
            closing ? NT_LOOPS_IDPD_PORTAL_CLOSE_COUNT : NT_LOOPS_IDPD_PORTAL_COUNT);
        if (sheet) {
            C2D_Sprite ip;
            C2D_SpriteFromSheet(&ip, sheet, frame + ((unsigned)floorf(image_index) % count));
            if (ip.image.subtex) {
                C2D_SpriteSetCenter(&ip, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ip, sx, sy);
                C2D_SpriteSetScale(&ip, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ip);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.40f, 14.0f * NT_WORLD_SCALE, C2D_Color32(60, 150, 255, 220));
        return true;
    }
    return false;
}
