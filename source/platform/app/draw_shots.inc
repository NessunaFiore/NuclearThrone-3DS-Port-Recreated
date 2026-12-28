/* Drawing shots, both sides. Part of main.c: it is included from there and is not compiled on its own. */

static bool draw_enemy_slash(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite slash;
        if (atlas && g_sheet) {
            const unsigned frame = atlas->slash_projectile_count ?
                (unsigned)floorf(image_index) % atlas->slash_projectile_count : 0u;
            C2D_SpriteFromSheet(&slash, g_sheet, atlas->slash_projectile_frame + frame);
            if (slash.image.subtex) {
                C2D_SpriteSetCenter(&slash, 0.5f, 0.5f);
                C2D_SpriteSetPos(&slash, sx, sy);
                C2D_SpriteSetScale(&slash, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&slash, -angle * 0.01745329252f);
                C2D_DrawSprite(&slash);
                return true;
            }
        }
        C2D_DrawLine(sx - 5.0f, sy - 5.0f, C2D_Color32(255, 235, 205, 230),
            sx + 5.0f, sy + 5.0f, C2D_Color32(255, 120, 80, 60), 4.0f, 0.42f);
    }
    return true;
    return false;
}

static bool draw_enemy_bullet1_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        C2D_SpriteSheet shared = NULL; /* set when the area atlas lacks this effect */
        C2D_Sprite sprite;
        if (atlas) {
            switch (kind) {
            case NT_GAME_DRAW_ENEMY_BULLET2: frame = atlas->enemy_projectile2_frame; count = atlas->enemy_projectile2_count; break;
            case NT_GAME_DRAW_ENEMY_BULLET3: frame = atlas->enemy_projectile3_frame; count = atlas->enemy_projectile3_count; break;
            case NT_GAME_DRAW_ENEMY_BULLET4: frame = atlas->enemy_projectile4_frame; count = atlas->enemy_projectile4_count; break;
            case NT_GAME_DRAW_FIRED_MAGGOT: frame = atlas->enemy_fired_maggot_frame; count = atlas->enemy_fired_maggot_count; break;
            case NT_GAME_DRAW_IDPD_BULLET: frame = atlas->enemy_idpd_bullet_frame; count = atlas->enemy_idpd_bullet_count; break;
            case NT_GAME_DRAW_POPO_SLUG: frame = atlas->enemy_popo_slug_frame; count = atlas->enemy_popo_slug_count; break;
            case NT_GAME_DRAW_POPO_PLASMA: frame = atlas->enemy_popo_plasma_frame; count = atlas->enemy_popo_plasma_count; break;
            case NT_GAME_DRAW_JOCK_ROCKET: frame = atlas->enemy_jock_rocket_frame; count = atlas->enemy_jock_rocket_count; break;
            case NT_GAME_DRAW_GOLD_ROCKET: frame = atlas->enemy_gold_rocket_frame; count = atlas->enemy_gold_rocket_count; break;
            case NT_GAME_DRAW_POPO_ROCKET: frame = atlas->enemy_popo_rocket_frame; count = atlas->enemy_popo_rocket_count; break;
            case NT_GAME_DRAW_FIREBALL: frame = atlas->enemy_fireball_frame; count = atlas->enemy_fireball_count; break;
            case NT_GAME_DRAW_GUARDIAN_BULLET: frame = atlas->enemy_guardian_bullet_frame; count = atlas->enemy_guardian_bullet_count; break;
            case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET: frame = atlas->enemy_explo_guardian_bullet_frame; count = atlas->enemy_explo_guardian_bullet_count; break;
            case NT_GAME_DRAW_ENEMY_LASER: frame = atlas->enemy_laser_frame; count = atlas->enemy_laser_count; break;
            case NT_GAME_DRAW_CAR_THROW: frame = atlas->enemy_car_throw_frame; count = atlas->enemy_car_throw_count; break;
            case NT_GAME_DRAW_RED_CAR_THROW:
                frame = atlas->enemy_red_car_throw_frame;
                count = atlas->enemy_red_car_throw_count;
                shared = area_or_loops(&frame, &count, NT_LOOPS_RED_CAR_THROW_FRAME, NT_LOOPS_RED_CAR_THROW_COUNT);
                break;
            case NT_GAME_DRAW_POPO_SLASH: frame = atlas->enemy_popo_slash_frame; count = atlas->enemy_popo_slash_count; break;
            case NT_GAME_DRAW_POPO_SHIELD: frame = atlas->enemy_popo_shield_frame; count = atlas->enemy_popo_shield_count; break;
            case NT_GAME_DRAW_ELITE_SHIELD: frame = atlas->enemy_elite_shield_frame; count = atlas->enemy_elite_shield_count; break;
            case NT_GAME_DRAW_ELITE_FLAME: frame = NT_EXTRA_ELITE_FLAME_FRAME; count = NT_EXTRA_ELITE_FLAME_COUNT; break;
            case NT_GAME_DRAW_POPO_SHIELD_END: frame = NT_EXTRA_POPO_SHIELD_END_FRAME; count = NT_EXTRA_POPO_SHIELD_END_COUNT; break;
            case NT_GAME_DRAW_ELITE_SHIELD_END: frame = NT_EXTRA_ELITE_SHIELD_END_FRAME; count = NT_EXTRA_ELITE_SHIELD_END_COUNT; break;
            case NT_GAME_DRAW_PLAYER_BUBBLE: frame = NT_EXTRA_BUBBLE_FRAME; count = NT_EXTRA_BUBBLE_COUNT; break;
            case NT_GAME_DRAW_BUBBLE_POP: frame = NT_EXTRA_BUBBLE_POP_FRAME; count = NT_EXTRA_BUBBLE_POP_COUNT; break;
            case NT_GAME_DRAW_OASIS_BUBBLE: frame = NT_EXTRA_OASIS_BUBBLE_FRAME; count = NT_EXTRA_OASIS_BUBBLE_COUNT; break;
            case NT_GAME_DRAW_POPO_NADE: frame = atlas->popo_nade_frame; count = atlas->popo_nade_count; break;
            case NT_GAME_DRAW_ENEMY_FLAK: frame = NT_EXTRA_ENEMY_FLAK_FRAME; count = NT_EXTRA_ENEMY_FLAK_COUNT; break; /* every area (BuffGator lives outside the Sewers) */
            case NT_GAME_DRAW_BIG_GUARDIAN_BULLET: frame = atlas->big_guardian_bullet_frame; count = atlas->big_guardian_bullet_count; break;
            case NT_GAME_DRAW_INSPECTOR_CONTROL: frame = atlas->inspector_control_frame; count = atlas->inspector_control_count; break;
            case NT_GAME_DRAW_TRAP_FIRE: frame = atlas->trap_fire_frame; count = atlas->trap_fire_count;
                shared = area_or_loops(&frame, &count, NT_LOOPS_TRAP_FIRE_FRAME, NT_LOOPS_TRAP_FIRE_COUNT); break;
            default: frame = atlas->enemy_projectile1_frame; count = atlas->enemy_projectile1_count; break;
            }
        }
        const C2D_SpriteSheet fx_sheet = (kind == NT_GAME_DRAW_ELITE_FLAME ||
            kind == NT_GAME_DRAW_POPO_SHIELD_END || kind == NT_GAME_DRAW_ELITE_SHIELD_END ||
            kind == NT_GAME_DRAW_PLAYER_BUBBLE || kind == NT_GAME_DRAW_BUBBLE_POP ||
            kind == NT_GAME_DRAW_ENEMY_FLAK || kind == NT_GAME_DRAW_OASIS_BUBBLE) ?
            extra_sheet() : shared ? shared : g_sheet;
        if (atlas && g_sheet && fx_sheet && count) {
            /* PopoShield/Other_7.gml:9-10: shield appear plays ONCE and holds on last frame (never loops!).
               2-frame bullets: frame 0 is spawn flash; frame 1 is the actual flying bullet! */
            const unsigned anim = (kind == NT_GAME_DRAW_POPO_NADE) ? 0u :
                ((kind == NT_GAME_DRAW_POPO_SHIELD || kind == NT_GAME_DRAW_ELITE_SHIELD ||
                  kind == NT_GAME_DRAW_POPO_SHIELD_END || kind == NT_GAME_DRAW_ELITE_SHIELD_END ||
                  kind == NT_GAME_DRAW_TRAP_FIRE) ?
                    ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u) :
                (count == 2u ? (image_index >= 1.0f ? 1u : 0u) :
                    ((unsigned)floorf(image_index) % count)));
            if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 30.0f) {
                /* PopoNade/Step_0.gml:1-6: surrounding blue IDPD warning ring before detonation! */
                C2D_Sprite ring;
                unsigned rfirst = atlas->idpd_portal_frame, rcount = atlas->idpd_portal_count;
                const C2D_SpriteSheet rsheet = area_or_loops(&rfirst, &rcount,
                    NT_LOOPS_IDPD_PORTAL_FRAME, NT_LOOPS_IDPD_PORTAL_COUNT);
                memset(&ring, 0, sizeof(ring));
                if (rsheet) C2D_SpriteFromSheet(&ring, rsheet, rfirst + (unsigned)floorf(30.0f - image_index) % rcount);
                if (ring.image.subtex) {
                    C2D_SpriteSetCenter(&ring, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&ring, sx, sy);
                    C2D_SpriteSetScale(&ring, 0.75f * NT_WORLD_SCALE, 0.75f * NT_WORLD_SCALE);
                    C2D_DrawSprite(&ring);
                }
            }
            C2D_SpriteFromSheet(&sprite, fx_sheet, frame + anim);
            if (sprite.image.subtex) {
                C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sprite, sx, sy);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                if (kind != NT_GAME_DRAW_PLAYER_BUBBLE && kind != NT_GAME_DRAW_BUBBLE_POP && kind != NT_GAME_DRAW_OASIS_BUBBLE &&
                    kind != NT_GAME_DRAW_POPO_SHIELD && kind != NT_GAME_DRAW_ELITE_SHIELD &&
                    kind != NT_GAME_DRAW_INSPECTOR_CONTROL && kind != NT_GAME_DRAW_POPO_NADE)
                    C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                if (kind == NT_GAME_DRAW_POPO_NADE && image_index > 0.0f && image_index <= 20.0f) {
                    /* PopoNade/Create_0.gml:6 flash_at=20 + Grenade/Draw_0.gml:4-11 */
                    C2D_ImageTint tint;
                    const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                        C2D_Color32(15, 25, 45, 255) : C2D_Color32(255, 255, 255, 255);
                    C2D_PlainImageTint(&tint, c, 1.0f);
                    C2D_DrawSpriteTinted(&sprite, &tint);
                } else {
                    C2D_DrawSprite(&sprite);
                }
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f, C2D_Color32(255, 170, 80, 255));
        return true;
    }
    return false;
}

static bool draw_player_proj(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_weapon_sheet && name) {
        size_t pi;
        const NtWeaponAtlasEntry *pe = NULL;
        for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
            if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, name) == 0) {
                pe = &nt_proj_atlas_entries[pi];
                break;
            }
        }
        if (pe && pe->count && pe->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite pr;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= pe->count) frame = frame % pe->count;
            C2D_SpriteFromSheet(&pr, g_weapon_sheet, pe->frame + frame);
            if (pr.image.subtex) {
                C2D_SpriteSetCenter(&pr, 0.5f, 0.5f);
                C2D_SpriteSetPos(&pr, sx, sy);
                C2D_SpriteSetScale(&pr, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&pr, -angle * 0.01745329252f);
                C2D_DrawSprite(&pr);
            }
        }
    }
    return true;
    return false;
}

static bool draw_bullet(NtDrawArgs *self)
{
    const C2D_Sprite *source = self->source;
    bool ready = self->ready;
    source = &g_bullet1_sprite; ready = g_bullet1_ready;
    { self->source = source; self->ready = ready; return false; }
    self->source = source; self->ready = ready;
    return false;
}

static bool draw_pellet(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    const C2D_Sprite *source = self->source;
    bool ready = self->ready;
    if (state == NT_GAME_STATE_FADE) {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->bullet2_disappear_count) {
            C2D_Sprite fade;
            unsigned frame = (unsigned)image_index;
            if (frame >= atlas->bullet2_disappear_count)
                frame = atlas->bullet2_disappear_count - 1u;
            C2D_SpriteFromSheet(&fade, g_sheet, atlas->bullet2_disappear_frame + frame);
            if (fade.image.subtex) {
                C2D_SpriteSetCenter(&fade, 0.5f, 0.5f);
                C2D_SpriteSetPos(&fade, sx, sy);
                C2D_SpriteSetRotation(&fade, -angle * 0.01745329252f);
                C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fade);
                { self->source = source; self->ready = ready; return true; }
            }
        }
    }
    source = &g_bullet2_sprite; ready = g_bullet2_ready;
    { self->source = source; self->ready = ready; return false; }
    self->source = source; self->ready = ready;
    return false;
}

static bool draw_bolt_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        C2D_Sprite projectile;
        unsigned frame = !atlas ? 0u :
            (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_frame :
            kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_frame :
            kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_frame :
            kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_frame : atlas->slash_projectile_frame);
        const unsigned count = !atlas ? 0u :
            (kind == NT_GAME_DRAW_BOLT ? atlas->bolt_projectile_count :
            kind == NT_GAME_DRAW_GRENADE ? atlas->grenade_projectile_count :
            kind == NT_GAME_DRAW_PLASMA ? atlas->plasma_projectile_count :
            kind == NT_GAME_DRAW_HEAVY_SLASH ? atlas->heavy_slash_projectile_count : atlas->slash_projectile_count);
        if (atlas && g_sheet) {
            const float pscale = (kind == NT_GAME_DRAW_PLASMA && image_index > 0.2f) ?
                image_index * NT_WORLD_SCALE : NT_WORLD_SCALE;
            if (count > 1u && kind != NT_GAME_DRAW_GRENADE && kind != NT_GAME_DRAW_PLASMA)
                frame += (unsigned)floorf(image_index) % count;
            else if (kind == NT_GAME_DRAW_PLASMA && count > 1u)
                frame += ((unsigned)g_enemy_anim_accum & 1u); /* PlasmaBall/Create_0.gml:11 animate 0..1 */
            C2D_SpriteFromSheet(&projectile, g_sheet, frame);
            if (projectile.image.subtex) {
                C2D_SpriteSetCenter(&projectile, 0.5f, 0.5f);
                C2D_SpriteSetPos(&projectile, sx, sy);
                C2D_SpriteSetScale(&projectile, pscale, pscale);
                C2D_SpriteSetRotation(&projectile, -angle * 0.01745329252f);
                if (kind == NT_GAME_DRAW_GRENADE && image_index > 0.0f && image_index <= 10.0f) {
                    /* Grenade/Create_0.gml:12 flash_at=10 + Grenade/Draw_0.gml:4-11 */
                    C2D_ImageTint tint;
                    const u32 c = (((unsigned)image_index % 5u) > 2u) ?
                        C2D_Color32(15, 15, 15, 255) : C2D_Color32(255, 255, 255, 255);
                    C2D_PlainImageTint(&tint, c, 1.0f);
                    C2D_DrawSpriteTinted(&projectile, &tint);
                } else {
                    C2D_DrawSprite(&projectile);
                }
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 3.0f * NT_WORLD_SCALE,
            kind == NT_GAME_DRAW_GRENADE ? C2D_Color32(240, 125, 60, 255) :
            kind == NT_GAME_DRAW_PLASMA ? C2D_Color32(70, 235, 230, 255) :
            kind == NT_GAME_DRAW_SLASH ? C2D_Color32(245, 245, 245, 255) :
            C2D_Color32(225, 205, 140, 255));
        return true;
    }
    return false;
}

static bool draw_big_guardian_bullet(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(1, THRONE_BIGBALL, BFX_LOOP(THRONE_BIGBALL, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_lh_bouncer(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = (float)(g_enemy_anim_accum * 4.5);
    BFX(3, HUNTER_BOUNCER, 1u % NT_BFX_HUNTER_BOUNCER_COUNT, sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_mom_ball(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    BFX(4, MOM_BALL, BFX_LOOP(MOM_BALL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_throne2_ball(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_BALL, BFX_LOOP(NOTHING2_BALL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_guardian_spawn(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_GSPAWN, BFX_ONCE(NOTHING2_GSPAWN, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_big_guardian_spawn(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    BFX(7, NOTHING2_BIGSPAWN, BFX_ONCE(NOTHING2_BIGSPAWN, image_index), sx, sy, 1.0f, 1.0f, false);
    return true;
    return false;
}

static bool draw_throne_volley(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    g_bfx_rotation = -angle; /* Nothing/Alarm_2.gml: image_angle = direction */
    BFX(1, THRONE_VOLLEY, BFX_LOOP(THRONE_VOLLEY, image_index), sx, sy, 1.0f, 1.0f, false);
    g_bfx_rotation = 0.0f;
    return true;
    return false;
}

static bool draw_van_flame(NtDrawArgs *self) /* BlueFlame: sprBlueFlame, origin (4,6), image_speed 0.4 */
{
    const unsigned frame = (unsigned)self->image_index;
    if (self->state == NT_GAME_STATE_DEAD) /* sprBlueFlameDisappear */
        draw_extra_at(NT_EXTRA_BLUE_FLAME_OUT_FRAME + (frame < NT_EXTRA_BLUE_FLAME_OUT_COUNT ? frame :
            NT_EXTRA_BLUE_FLAME_OUT_COUNT - 1u), self->sx, self->sy, 4.0f, 6.0f);
    else
        draw_extra_at(NT_EXTRA_BLUE_FLAME_FRAME + frame % NT_EXTRA_BLUE_FLAME_COUNT, self->sx, self->sy, 4.0f, 6.0f);
    return true;
}

static bool draw_fish_boost(NtDrawArgs *self) /* sprFishBoost: 16x16, origin (8,8) */
{
    const unsigned frame = (unsigned)self->image_index;
    draw_extra_rotated(NT_EXTRA_FISH_BOOST_FRAME + (frame < NT_EXTRA_FISH_BOOST_COUNT ? frame :
        NT_EXTRA_FISH_BOOST_COUNT - 1u), self->sx, self->sy, 8.0f, 8.0f, -self->angle);
    return true;
}

static bool draw_boss_blue_fire_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (kind == NT_GAME_DRAW_BIGDOG_MISSILE) { /* ScrapBossMissile/Draw_0: body + trail */
        g_bfx_rotation = -angle;
        BFX(5, DOG_TRAIL, BFX_LOOP(DOG_TRAIL, g_enemy_anim_accum * 0.4f), sx, sy, 1.0f, 1.0f, false);
        if (image_index < 0.0f)
            BFX(5, DOG_HURT, BFX_LOOP(DOG_HURT, -image_index - 1.0f), sx, sy, 1.0f, 1.0f, false);
        g_bfx_rotation = 0.0f;
        if (image_index < 0.0f) return true;
    }
    {
        C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
        if (g1sheet) {
            const unsigned base = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                nt_boss_fx_atlas.blue_fire_frame : nt_boss_fx_atlas.bigdog_missile_frame;
            const unsigned cnt = (kind == NT_GAME_DRAW_BOSS_BLUE_FIRE) ?
                nt_boss_fx_atlas.blue_fire_count : nt_boss_fx_atlas.bigdog_missile_count;
            if (cnt > 0u) {
                const unsigned f = (unsigned)floorf(image_index) % cnt;
                if (base + f < C2D_SpriteSheetCount(g1sheet)) {
                    C2D_Sprite fx;
                    C2D_SpriteFromSheet(&fx, g1sheet, base + f);
                    if (fx.image.subtex) {
                        C2D_SpriteSetCenter(&fx, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&fx, sx, sy);
                        C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&fx, -angle * 0.01745329252f);
                        C2D_DrawSprite(&fx);
                        ++g_sprites_drawn_frame;
                    }
                }
            }
        }
    }
    return true;
    return false;
}
