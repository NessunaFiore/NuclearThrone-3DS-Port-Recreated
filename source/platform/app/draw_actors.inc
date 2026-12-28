/* Drawing players, enemies, bosses and the crown. Part of main.c: it is included from there and is not compiled on its own. */

static bool draw_debug_dummy(NtDrawArgs *self)
{
    float sx = self->sx;
    float sy = self->sy;
    C2D_DrawCircleSolid(sx, sy, 0.2f, 12.0f * NT_WORLD_SCALE,
        C2D_Color32(195, 54, 55, 255));
    C2D_DrawCircleSolid(sx, sy, 0.3f, 7.0f * NT_WORLD_SCALE,
        C2D_Color32(238, 220, 182, 255));
    C2D_DrawCircleSolid(sx, sy, 0.4f, 2.5f * NT_WORLD_SCALE,
        C2D_Color32(195, 54, 55, 255));
    return true;
    return false;
}

static bool draw_enemy_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (kind == NT_GAME_DRAW_CORPSE && name && (strcmp(name, "LilHunterDead") == 0 ||
        strcmp(name, "FrogQueenDead") == 0)) {
        const NtBossAtlasEntry *lh = nt_boss_atlas_find(
            name[0] == 'L' ? NT_BOSS_LIL_HUNTER : NT_BOSS_FROG_QUEEN);
        C2D_SpriteSheet lsheet = lh ? ensure_boss_sheet(lh->sheet) : NULL;
        unsigned lf = (unsigned)floorf(image_index);
        if (!lsheet || !lh->dead_count) return true;
        if (lf >= lh->dead_count) lf = lh->dead_count - 1u;
        if (lh->dead_frame + lf < C2D_SpriteSheetCount(lsheet)) {
            C2D_Sprite ls;
            C2D_SpriteFromSheet(&ls, lsheet, lh->dead_frame + lf);
            if (ls.image.subtex && ls.image.subtex->width && ls.image.subtex->height) {
                C2D_SpriteSetCenter(&ls, (float)lh->dead_origin_x / (float)ls.image.subtex->width,
                    (float)lh->dead_origin_y / (float)ls.image.subtex->height);
                C2D_SpriteSetPos(&ls, sx, sy);
                C2D_SpriteSetScale(&ls, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ls);
            }
        }
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "ScrapBoss") == 0) {
        /* ScrapBossCorpse: one frame of sprScrapBossDead per piece, mirrored at random. */
        const NtBossAtlasEntry *dog = nt_boss_atlas_find(NT_BOSS_SCRAP);
        C2D_SpriteSheet dsheet = dog ? ensure_boss_sheet(dog->sheet) : NULL;
        unsigned df = (unsigned)floorf(image_index);
        C2D_Sprite ds;
        if (!dsheet || !dog->dead_count) return true;
        if (df >= dog->dead_count) df = dog->dead_count - 1u;
        if (dog->dead_frame + df >= C2D_SpriteSheetCount(dsheet)) return true;
        C2D_SpriteFromSheet(&ds, dsheet, dog->dead_frame + df);
        if (!ds.image.subtex || !ds.image.subtex->width || !ds.image.subtex->height) return true;
        C2D_SpriteSetCenter(&ds, (float)dog->dead_origin_x / (float)ds.image.subtex->width,
            (float)dog->dead_origin_y / (float)ds.image.subtex->height);
        C2D_SpriteSetPos(&ds, sx, sy);
        C2D_SpriteSetScale(&ds, angle > 90.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_DrawSprite(&ds);
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "Nothing2Part") == 0) {
        BFX(6, CAMP2_PART, BFX_LOOP(CAMP2_PART, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (kind == NT_GAME_DRAW_CORPSE && name && strcmp(name, "AllyDead") == 0 &&
        g_char_sheet && nt_ability_atlas.ally_dead_count) {
        unsigned df = (unsigned)floorf(image_index);
        if (df >= nt_ability_atlas.ally_dead_count) df = nt_ability_atlas.ally_dead_count - 1u;
        if (nt_ability_atlas.ally_dead_frame + df < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite ac;
            C2D_SpriteFromSheet(&ac, g_char_sheet, nt_ability_atlas.ally_dead_frame + df);
            if (ac.image.subtex) {
                C2D_SpriteSetCenter(&ac, 0.5f, 0.5f);
                C2D_SpriteSetPos(&ac, sx, sy);
                C2D_SpriteSetScale(&ac, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&ac);
                return true;
            }
        }
    }
    if (!draw_enemy_sprite(name, state, sx, sy, angle, image_index)) {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        if (atlas && name && strcmp(name, "Mimic") == 0) { frame = atlas->mimic_frame; count = atlas->mimic_count; }
        else if (atlas && name && strcmp(name, "WepMimic") == 0) { frame = atlas->wep_mimic_frame; count = atlas->wep_mimic_count; }
        else if (atlas && name && strcmp(name, "SuperMimic") == 0) { frame = atlas->super_mimic_frame; count = atlas->super_mimic_count; }
        if (atlas && g_sheet && count) {
            C2D_Sprite sprite;
            C2D_SpriteFromSheet(&sprite, g_sheet, frame + (unsigned)floorf(image_index) % count);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, sx - sprite.image.subtex->width * NT_WORLD_SCALE * 0.5f,
                    sy - sprite.image.subtex->height * NT_WORLD_SCALE * 0.5f);
                C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&sprite);
                return true;
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 5.0f, C2D_Color32(190, 160, 80, 255));
    }
    return true;
    return false;
}

static bool draw_enemy_weapon(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int origin_x = 0, origin_y = 0;
        C2D_Sprite sprite;
        C2D_SpriteSheet sheet = g_sheet;
        if (name && g_mutation_sheet && (strcmp(name, "sprNecrogun") == 0 ||
            strcmp(name, "sprPopoFreakGun") == 0)) {
            const bool necro = name[3] == 'N';
            sheet = g_mutation_sheet;
            frame = necro ? nt_mutation_atlas.necro_gun_frame : nt_mutation_atlas.popo_freak_gun_frame;
            count = necro ? nt_mutation_atlas.necro_gun_count : nt_mutation_atlas.popo_freak_gun_count;
            origin_x = necro ? 10 : 0; /* sprNecrogun.yy / sprPopoFreakGun.yy */
            origin_y = necro ? 5 : 3;
        }
        if (atlas && sheet && name) {
            if (strcmp(name, "sprBanditGun") == 0) { frame = atlas->bandit_gun_frame; count = atlas->bandit_gun_count; origin_x = atlas->bandit_gun_origin_x; origin_y = atlas->bandit_gun_origin_y; }
            else if (strcmp(name, "sprSniperGun") == 0) { frame = atlas->sniper_gun_frame; count = atlas->sniper_gun_count; origin_x = atlas->sniper_gun_origin_x; origin_y = atlas->sniper_gun_origin_y; }
            else if (strcmp(name, "sprPipe") == 0) { frame = atlas->melee_weapon_frame; count = atlas->melee_weapon_count; origin_x = atlas->melee_weapon_origin_x; origin_y = atlas->melee_weapon_origin_y; }
            else if (strcmp(name, "sprAssassinNotice") == 0) { frame = atlas->melee_warning_frame; count = atlas->melee_warning_count; }
            else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; origin_x = atlas->shotgun_origin_x; origin_y = atlas->shotgun_origin_y; }
            else if (strcmp(name, "sprBuffGatorFlakCannon") == 0) { frame = atlas->flak_cannon_frame; count = atlas->flak_cannon_count; origin_x = atlas->flak_cannon_origin_x; origin_y = atlas->flak_cannon_origin_y; }
            else if (strcmp(name, "sprRavenGun") == 0) { frame = atlas->raven_gun_frame; count = atlas->raven_gun_count; origin_x = atlas->raven_gun_origin_x; origin_y = atlas->raven_gun_origin_y; }
            else if (strcmp(name, "sprPopoGun") == 0) { frame = atlas->popo_gun_frame; count = atlas->popo_gun_count; origin_x = atlas->popo_gun_origin_x; origin_y = atlas->popo_gun_origin_y; }
            else if (strcmp(name, "sprElitePopoGun") == 0) { frame = atlas->elite_popo_gun_frame; count = atlas->elite_popo_gun_count; origin_x = atlas->elite_popo_gun_origin_x; origin_y = atlas->elite_popo_gun_origin_y; }
            else if (strcmp(name, "sprPopoSlugger") == 0) { frame = atlas->popo_slugger_frame; count = atlas->popo_slugger_count; origin_x = atlas->popo_slugger_origin_x; origin_y = atlas->popo_slugger_origin_y; }
            else if (strcmp(name, "sprEnergyBaton") == 0) { frame = atlas->energy_baton_frame; count = atlas->energy_baton_count; origin_x = atlas->energy_baton_origin_x; origin_y = atlas->energy_baton_origin_y; }
            else if (strcmp(name, "sprPopoHeavyGun") == 0) { frame = atlas->popo_heavy_gun_frame; count = atlas->popo_heavy_gun_count; origin_x = atlas->popo_heavy_gun_origin_x; origin_y = atlas->popo_heavy_gun_origin_y; }
            else if (strcmp(name, "sprPopoPlasmaMinigun") == 0) { frame = atlas->popo_plasma_minigun_frame; count = atlas->popo_plasma_minigun_count; origin_x = atlas->popo_plasma_minigun_origin_x; origin_y = atlas->popo_plasma_minigun_origin_y; }
            else if (strcmp(name, "sprJungleBanditGun") == 0) { frame = atlas->jungle_bandit_gun_frame; count = atlas->jungle_bandit_gun_count; origin_x = atlas->jungle_bandit_gun_origin_x; origin_y = atlas->jungle_bandit_gun_origin_y; }
            else if (strcmp(name, "sprMolefishGun") == 0) { frame = atlas->molefish_gun_frame; count = atlas->molefish_gun_count; origin_x = atlas->molefish_gun_origin_x; origin_y = atlas->molefish_gun_origin_y; }
            else if (strcmp(name, "sprMolesargeGun") == 0) { frame = atlas->molesarge_gun_frame; count = atlas->molesarge_gun_count; origin_x = atlas->molesarge_gun_origin_x; origin_y = atlas->molesarge_gun_origin_y; }
            if (count) {
                C2D_SpriteFromSheet(&sprite, sheet,
                    frame + (strcmp(name, "sprAssassinNotice") == 0 ?
                        (unsigned)floorf((10.0f - fminf(image_index, 10.0f)) * 0.4f) % count : 0u));
                if (sprite.image.subtex) {
                    C2D_SpriteSetCenter(&sprite,
                        sprite.image.subtex->width ? (float)origin_x / sprite.image.subtex->width : 0.5f,
                        sprite.image.subtex->height ? (float)origin_y / sprite.image.subtex->height : 0.5f);
                    C2D_SpriteSetPos(&sprite, sx, sy);
                    {
                        const bool is_melee_wep = strcmp(name, "sprPipe") == 0 ||
                            strcmp(name, "sprEnergyBaton") == 0;
                        float norm = fmodf(angle, 360.0f);
                        bool flip_y;
                        if (norm < 0.0f) norm += 360.0f;
                        flip_y = is_melee_wep ? (image_index < 0.0f) :
                            (norm > 90.0f && norm < 270.0f);
                        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE,
                            flip_y ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                    }
                    if (strcmp(name, "sprAssassinNotice") != 0)
                        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
                    C2D_DrawSprite(&sprite);
                    return true;
                }
            }
        }
        const float dx = cosf(angle * 0.01745329252f) * 15.0f;
        const float dy = -sinf(angle * 0.01745329252f) * 15.0f;
        /* Visible fallback if the atlas entry is unavailable. */
        C2D_DrawLine(sx, sy, C2D_Color32(225, 215, 190, 255), sx + dx, sy + dy,
            image_index > 0.0f ? C2D_Color32(255, 90, 70, 255) : C2D_Color32(130, 130, 145, 255),
            3.0f, 0.45f);
        return true;
    }
    return false;
}

static bool draw_enemy_sight(NtDrawArgs *self)
{
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Sniper/Draw_0.gml:4-14: sprLaserSight beam from rifle muzzle to Wall. */
        const float rad = angle * 0.01745329252f;
        const float ca = cosf(rad), sa = sinf(rad);
        const float muzzle_off = 10.0f * NT_WORLD_SCALE;
        const float mx = sx + ca * muzzle_off;
        const float my = sy - sa * muzzle_off;
        const float ray_len = (image_index > 10.0f ? (image_index - 10.0f) : 2.0f) * NT_WORLD_SCALE;
        if (g_char_sheet && nt_charselect_atlas.laser_sight_count &&
            nt_charselect_atlas.laser_sight_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite beam;
            C2D_SpriteFromSheet(&beam, g_char_sheet, nt_charselect_atlas.laser_sight_frame);
            if (beam.image.tex && beam.image.subtex && beam.image.subtex->width > 0) {
                const float w = (float)beam.image.subtex->width;
                C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                C2D_SpriteSetPos(&beam, mx, my);
                C2D_SpriteSetScale(&beam, ray_len / w, NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&beam, -rad);
                C2D_DrawSprite(&beam);
                return true;
            }
        }
        C2D_DrawLine(mx, my, C2D_Color32(255, 65, 70, 245),
            mx + ca * ray_len, my - sa * ray_len,
            C2D_Color32(255, 45, 50, 230), 1.5f, 0.45f);
        return true;
    }
    return false;
}

static void draw_player_marks(const DrawContext *context, float sx, float sy)
{
    if (g_mutation_sheet && !g_game.portal_sucking) {
        const size_t mcnt = C2D_SpriteSheetCount(g_mutation_sheet);
        size_t fi;
        /* Strong Spirit halo (SubTopCont/Draw_0.gml:61-68) */
        if (nt_game_has_mutation(&g_game, NT_MUT_STRONG_SPIRIT) &&
            (g_game.strong_spirit_ready || g_game.strong_spirit_index < 8.0f) &&
            nt_mutation_atlas.strong_spirit_count) {
            unsigned sf = (unsigned)floorf(g_game.strong_spirit_index);
            if (sf >= nt_mutation_atlas.strong_spirit_count) sf = nt_mutation_atlas.strong_spirit_count - 1u;
            if ((unsigned)(nt_mutation_atlas.strong_spirit_frame + sf) < mcnt) {
                C2D_Sprite sp;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.strong_spirit_frame + sf);
                const float bob = -2.0f + sinf(g_game.strong_spirit_anim);
                /* Ready and at rest: the halo (origin 16,26 of 32x48). Forming or breaking: the spirit
                   8 px higher (origin 24,26 of 48x48), drawn once normally and once additive. */
                if (g_game.strong_spirit_ready && sf == 0u && nt_mutation_atlas.halo_count) {
                    C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.halo_frame);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy + (bob - 2.0f) * NT_WORLD_SCALE);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_DrawSprite(&sp);
                    }
                } else if (sp.image.subtex) {
                    const float y = sy + (bob - 10.0f) * NT_WORLD_SCALE;
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, sx, y);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sp);
                    draw_gamma(nt_mutation_atlas.strong_spirit_frame + sf, sx, y, 1.0f);
                }
            }
        }
        /* GammaGuts/Draw_0: a faint additive aura that stays on the mutant. */
        if (nt_game_has_mutation(&g_game, NT_MUT_GAMMA_GUTS) && nt_mutation_atlas.gamma_guts_count) {
            const unsigned gf = nt_mutation_atlas.gamma_guts_frame +
                (unsigned)g_enemy_anim_accum % nt_mutation_atlas.gamma_guts_count;
            if (gf < mcnt) draw_gamma(gf, sx, sy, 0.1f);
        }
        /* Hammerhead charging aura while pushing against a wall (SubTopCont/Draw_0.gml:70-72) */
        if (nt_game_has_mutation(&g_game, NT_MUT_HAMMERHEAD) &&
            g_game.hammerhead_charges > 0u && g_game.hammerhead_hold > 0.0f &&
            nt_mutation_atlas.hammer_head_near_count) {
            unsigned hf = ((unsigned)(g_game.hammerhead_hold * 0.4f)) % nt_mutation_atlas.hammer_head_near_count;
            if ((unsigned)(nt_mutation_atlas.hammer_head_near_frame + hf) < mcnt) {
                C2D_Sprite sp;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.hammer_head_near_frame + hf);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, sx, sy);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sp);
                }
            }
        }
        /* Transient player/world mutation proc FX */
        for (fi = 0; fi < NT_GAME_PLAYER_FX_CAPACITY; ++fi) {
            const NtPlayerFx *fx = &g_game.player_fx[fi];
            unsigned base = 0u, cnt = 0u, fr;
            float fxsx, fxsy;
            if (fx->kind == NT_PFX_NONE) continue;
            switch (fx->kind) {
                case NT_PFX_STRONG_SPIRIT_REFILL: base = nt_mutation_atlas.strong_spirit_refill_frame; cnt = nt_mutation_atlas.strong_spirit_refill_count; break;
                case NT_PFX_HAMMERHEAD:           base = nt_mutation_atlas.hammer_head_frame; cnt = nt_mutation_atlas.hammer_head_count; break;
                case NT_PFX_CHICKEN_RETURN:       base = nt_mutation_atlas.chicken_return_frame; cnt = nt_mutation_atlas.chicken_return_count; break;
                case NT_PFX_GAMMA_BLAST:          base = nt_mutation_atlas.gamma_blast_frame; cnt = nt_mutation_atlas.gamma_blast_count; break;
                case NT_PFX_BLOODLUST:            base = nt_mutation_atlas.blood_lust_frame; cnt = nt_mutation_atlas.blood_lust_count; break;
                case NT_PFX_SHARP_TEETH:          base = nt_mutation_atlas.sharp_teeth_frame; cnt = nt_mutation_atlas.sharp_teeth_count; break;
                case NT_PFX_RECYCLE_GLAND:        base = nt_mutation_atlas.recycle_gland_frame; cnt = nt_mutation_atlas.recycle_gland_count; break;
                case NT_PFX_LUCKY_SHOT:           base = nt_mutation_atlas.lucky_shot_frame; cnt = nt_mutation_atlas.lucky_shot_count; break;
                case NT_PFX_RABBIT_PAW:           base = nt_mutation_atlas.rabbit_paw_frame; cnt = nt_mutation_atlas.rabbit_paw_count; break;
                case NT_PFX_IMPACT_WRISTS:        base = nt_mutation_atlas.impact_wrists_frame; cnt = nt_mutation_atlas.impact_wrists_count; break;
                default: break;
            }
            if (!cnt) continue;
            fr = (unsigned)floorf(fx->frame);
            if (fr >= cnt) fr = cnt - 1u;
            if (base + fr >= mcnt) continue;
            fxsx = fx->follow_player ? sx : (fx->x * NT_WORLD_SCALE - context->camera_x);
            fxsy = fx->follow_player ? sy : (fx->y * NT_WORLD_SCALE - context->camera_y);
            if (fx->kind == NT_PFX_GAMMA_BLAST) {
                draw_gamma(base + fr, fxsx, fxsy, 0.2f);
                continue;
            }
            {
                C2D_Sprite sp;
                C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + fr);
                if (sp.image.subtex) {
                    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                    C2D_SpriteSetPos(&sp, fxsx, fxsy);
                    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_DrawSprite(&sp);
                }
            }
        }
    }
}

static bool draw_player(NtDrawArgs *self)
{
    const DrawContext *context = self->context;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtEntity *player = nt_game_player(&g_game);
        const NtAreaAtlas *atlas = current_atlas();
        const uint8_t body_skin = g_game.partner_in_turn ? g_coop_partner_skin : g_run_skin;
        const bool skinned = body_skin && g_skin_sheet &&
            g_game.player_race_id <= NT_RACE_ROGUE;
        const C2D_SpriteSheet body_sheet = skinned ? g_skin_sheet : g_char_sheet;
        /* Player/Other_4.gml: Rebel B puts the hood up in the Frozen City. */
        const bool hooded = skinned && g_game.player_race_id == NT_RACE_REBEL && g_game.current_area_id == 5;
        const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(
            (uint8_t)(g_game.player_race_id + (hooded ? 32u : skinned ? 16u : 0u)));
        const bool walking = player && fabsf(player->vx) + fabsf(player->vy) > 0.05f;
        /* The walk cycle of the host runs on a global counter; the partner's runs on its own frame index. */
        const unsigned walk_phase = g_game.partner_in_turn ? (unsigned)floorf(image_index) : g_player_walk_frame;
        C2D_Sprite body;
        bool body_ready = false;
        float norm_aim = fmodf(angle, 360.0f);
        if (norm_aim < 0.0f) norm_aim += 360.0f;
        const bool weapon_back = norm_aim > 0.0f && norm_aim < 180.0f;
        if (state == NT_GAME_STATE_DEAD && !(g_game.players[0].active && g_game.players[0].headless)) {
            /* The countdown starts at this mutant's own length (longer ones wrapped around and froze). */
            const NtPlayableCharacter *dc = nt_playable_character_by_id(g_game.player_race_id);
            const unsigned total = dc ? dc->dead_ticks : nt_base_character.death_animation_ticks;
            const unsigned elapsed = total > g_game.player_death_animation_ticks ?
                total - g_game.player_death_animation_ticks : 0u;
            unsigned frame = (unsigned)((float)elapsed * 0.4f);
            if (body_sheet && cspr && cspr->dead_count) {
                if (frame >= cspr->dead_count) frame = cspr->dead_count - 1u;
                C2D_SpriteFromSheet(&body, body_sheet, cspr->dead_frame + frame);
                body_ready = body.image.subtex != NULL;
            } else if (atlas && g_sheet && atlas->player_dead_count) {
                if (frame >= atlas->player_dead_count) frame = atlas->player_dead_count - 1u;
                C2D_SpriteFromSheet(&body, g_sheet, atlas->player_dead_frame + frame);
                body_ready = body.image.subtex != NULL;
            }
            if (body_ready) {
                C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
                C2D_SpriteSetPos(&body, sx, sy);
                C2D_SpriteSetScale(&body, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&body);
                return true;
            }
        }
        if (atlas && g_sheet && !g_game.portal_sucking) {
            const float pfacing = (norm_aim > 90.0f && norm_aim < 270.0f) ? -1.0f : 1.0f;
            g_breath_face_left[g_game.partner_in_turn ? 1 : 0] = pfacing < 0.0f;
            const NtWeaponData *cur_w = nt_game_current_weapon(&g_game);
            /* Player/Draw_0.gml:69-83: red laser sight for ALL Ammo.Bolts weapons except Disc Gun (26/100)! */
            if (cur_w && cur_w->ammo_type == 3u && cur_w->id != 18u && player &&
                !g_game.players[0].shield_active && !g_spiral_outro) {
                const float lrad = angle * 0.01745329252f;
                const float ldx = cosf(lrad), ldy = -sinf(lrad);
                float dist = 0.0f;
                while (dist < 2000.0f) {
                    const float wx = player->x + ldx * dist;
                    const float wy = player->y + ldy * dist;
                    if (g_world_tiles_ready && !g_debug_map_mode &&
                        nt_world_sub_is_wall(&g_world_tiles, (int)floorf(wx / 16.0f), (int)floorf(wy / 16.0f)))
                        break;
                    dist += 4.0f;
                }
                {   /* sprLaserSightPlayer (red, 1 px tall) at the depth of the player: menus and portals cover it */
                    C2D_Sprite sight;
                    if (g_char_sheet && nt_charselect_atlas.laser_sight_count) {
                        C2D_SpriteFromSheet(&sight, g_char_sheet, nt_charselect_atlas.laser_sight_frame);
                        if (sight.image.subtex && sight.image.subtex->width) {
                            C2D_SpriteSetCenter(&sight, 0.0f, 0.5f);
                            C2D_SpriteSetPos(&sight, sx, sy);
                            C2D_SpriteSetScale(&sight, dist * NT_WORLD_SCALE / (float)sight.image.subtex->width,
                                NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&sight, -lrad);
                            C2D_DrawSprite(&sight);
                        }
                    }
                }
            }
            draw_player_back_weapon(sx, sy, pfacing, atlas);
        }
        /* Steroids holds the second gun 4 px higher, behind the body. */
        if (atlas && g_sheet && g_game.player_race_id == NT_RACE_STEROIDS &&
            !g_game.portal_sucking && nt_game_secondary_weapon(&g_game))
            draw_held_weapon(nt_game_secondary_weapon(&g_game), sx, sy - 4.0f * NT_WORLD_SCALE,
                angle, atlas, g_game.secondary_recoil, true);
        if (atlas && g_sheet && weapon_back && state != NT_GAME_STATE_GHOST) draw_player_weapon(sx, sy, angle, atlas);
        if (body_sheet && cspr) {
            if ((state == NT_GAME_STATE_HURT || state == NT_GAME_STATE_GHOST) && cspr->hurt_count) {
                unsigned frame = (unsigned)image_index;
                if (state == NT_GAME_STATE_GHOST) frame %= cspr->hurt_count; /* a fallen ally loops its hurt frames */
                else if (frame >= cspr->hurt_count) frame = cspr->hurt_count - 1u;
                C2D_SpriteFromSheet(&body, body_sheet, cspr->hurt_frame + frame);
                body_ready = body.image.subtex != NULL;
            } else if (walking && cspr->walk_count) {
                C2D_SpriteFromSheet(&body, body_sheet,
                    cspr->walk_frame + (walk_phase % cspr->walk_count));
                body_ready = body.image.subtex != NULL;
            } else if (cspr->idle_count) {
                C2D_SpriteFromSheet(&body, body_sheet,
                    cspr->idle_frame + ((unsigned)floorf(image_index) % cspr->idle_count));
                body_ready = body.image.subtex != NULL;
            }
        }
        if (!body_ready) {
            if (state == NT_GAME_STATE_HURT && atlas && g_sheet && atlas->player_hurt_count) {
                unsigned frame = (unsigned)image_index;
                if (frame >= atlas->player_hurt_count) frame = atlas->player_hurt_count - 1u;
                C2D_SpriteFromSheet(&body, g_sheet, atlas->player_hurt_frame + frame);
                body_ready = true;
            } else if (walking && atlas && atlas->player_walk_count) {
                const unsigned frame = atlas->player_walk_frame +
                    walk_phase % atlas->player_walk_count;
                C2D_SpriteFromSheet(&body, g_sheet, frame);
                body_ready = true;
            } else if (g_player_ready) {
                body = g_player_sprite;
                body_ready = true;
            }
        }
        if (g_char_sheet && g_game.players[0].active && g_game.players[0].headless &&
            nt_ability_atlas.chicken_hl_idle_count) {
            unsigned f0 = nt_ability_atlas.chicken_hl_idle_frame;
            unsigned fc = nt_ability_atlas.chicken_hl_idle_count;
            unsigned fi = (unsigned)floorf(g_enemy_anim_accum) % fc;
            if (state == NT_GAME_STATE_HURT && nt_ability_atlas.chicken_hl_hurt_count) {
                f0 = nt_ability_atlas.chicken_hl_hurt_frame;
                fc = nt_ability_atlas.chicken_hl_hurt_count;
                fi = (unsigned)floorf(image_index);
                if (fi >= fc) fi = fc - 1u;
            } else if (walking && nt_ability_atlas.chicken_hl_walk_count) {
                f0 = nt_ability_atlas.chicken_hl_walk_frame;
                fc = nt_ability_atlas.chicken_hl_walk_count;
                fi = g_player_walk_frame % fc;
            }
            if (f0 + fi < C2D_SpriteSheetCount(g_char_sheet)) {
                C2D_SpriteFromSheet(&body, g_char_sheet, f0 + fi);
                body_ready = body.image.subtex != NULL;
            }
        }
        if (body_ready) {
            C2D_SpriteSetCenter(&body, 0.5f, 0.5f);
            C2D_SpriteSetPos(&body, sx, sy);
            C2D_SpriteSetScale(&body, norm_aim > 90.0f && norm_aim < 270.0f ? -1.0f : 1.0f, 1.0f);
            if (g_game.portal_sucking)
                C2D_SpriteSetRotation(&body, -g_game.portal_entry_rotation * 0.01745329252f);
            else if (g_game.players[0].active && g_game.players[0].roll_ticks > 0u)
                C2D_SpriteSetRotation(&body, g_game.players[0].roll_angle * 0.01745329252f);
            if (state == NT_GAME_STATE_GHOST) { /* Player/Step_0.gml: image_alpha = 0.5 while waiting for a revive */
                C2D_ImageTint ghost_tint;
                C2D_AlphaImageTint(&ghost_tint, 0.5f);
                C2D_DrawSpriteTinted(&body, &ghost_tint);
            } else {
                C2D_DrawSprite(&body);
            }
        } else {
            C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
                C2D_Color32(70, 200, 255, 255));
        }
        if (atlas && g_sheet && !weapon_back && !g_game.portal_sucking && state != NT_GAME_STATE_GHOST)
            draw_player_weapon(sx, sy, angle, atlas);
        draw_weapon_swap(sx, sy, angle);
        /* Player mutation sprites & FX (SubTopCont/Draw_0.gml:60-73, StrongSpiritRefill, HammerHead, GammaGuts, etc.) */
        draw_player_marks(context, sx, sy);
    }
    return true;
    return false;
}

static bool draw_win(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    const unsigned f = (unsigned)image_index;
    if (!name) return true;
    if (strcmp(name, "Die") == 0) BFX(10, WIN_DIE, BFX_ONCE(WIN_DIE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Wait") == 0) BFX(10, WIN_WAIT, BFX_LOOP(WIN_WAIT, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Collapse") == 0) BFX(10, WIN_COLLAPSE, BFX_ONCE(WIN_COLLAPSE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgIdle") == 0) BFX(10, WIN_MSGIDLE, BFX_LOOP(WIN_MSGIDLE, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgSigh") == 0) BFX(10, WIN_MSGSIGH, BFX_ONCE(WIN_MSGSIGH, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "MsgWalk") == 0) BFX(10, WIN_MSGWALK, BFX_LOOP(WIN_MSGWALK, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "DeskTurn") == 0) BFX(10, WIN_DESK_TURN, BFX_ONCE(WIN_DESK_TURN, image_index), sx, sy, 1.0f, 1.0f, false);
    else if (strcmp(name, "Tv") == 0) { /* drawn above the walls, see draw_deferred_tv */
        g_deferred_tv_frame = (int)f;
        g_deferred_tv_x = sx;
        g_deferred_tv_y = sy;
    } else
        draw_win_seat(g_game.player_race_id, strcmp(name, "GoSit") == 0, f, sx, sy);
    return true;
    }
    return false;
}

static bool draw_throne2_prop(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name && strcmp(name, "Pipes") == 0) {
        BFX(2, ACTIVATE_PIPES, 0u, sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && strcmp(name, "CampfireOff") == 0) {
        /* scrCampfireMenuCreate: in dead mode `instance_destroy(LogMenu, false)` removes the lit log. */
        BFX(6, CAMP2_OFF, 0u, sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    switch ((unsigned)image_index) { /* sprMutant<race>Dead, last frame */
#define DEAD(n) case n: BFX(6, CAMP2_DEAD##n, NT_BFX_CAMP2_DEAD##n##_COUNT - 1u, sx, sy, 1.0f, 1.0f, false); break
        DEAD(1); DEAD(2); DEAD(3); DEAD(4); DEAD(5); DEAD(6);
        DEAD(7); DEAD(8); DEAD(9); DEAD(10); DEAD(11); DEAD(12);
#undef DEAD
        default: break;
    }
    return true;
    return false;
}

static bool draw_nothing2_appear(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    unsigned f = (unsigned)image_index;
    if (f >= NT_BFX_APPEAR_ALL_COUNT) f = NT_BFX_APPEAR_ALL_COUNT - 1u;
    draw_bfx(f < 14u ? 8u : 9u, f < 14u ? f : f - 14u, sx, sy, (float)NT_BFX_APPEAR_ALL_OX,
        (float)NT_BFX_APPEAR_ALL_OY, 1.0f, 1.0f, false);
    return true;
    }
    return false;
}

static bool draw_boss(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name && (unsigned)state == 31u && strcmp(name, "ScrapBoss") == 0) {
        BFX(5, DOG_EXPLODE, BFX_LOOP(DOG_EXPLODE, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "FrogQueen") == 0) {
        BFX(4, MOM_DYING, BFX_ONCE(MOM_DYING, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && strcmp(name, "Nothing2") == 0) {
        unsigned a;
        for (a = 8u; a <= 9u; ++a) /* the appear sheets are only needed once */
            if (g_bfx_sheet[a]) { C2D_SpriteSheetFree(g_bfx_sheet[a]); g_bfx_sheet[a] = NULL; }
        if ((unsigned)state == 3u)
            BFX(7, NOTHING2_DEATH, BFX_LOOP(NOTHING2_DEATH, image_index), sx, sy, 1.0f, 1.0f, false);
        else if ((unsigned)state == 2u)
            BFX(7, NOTHING2_HURT, BFX_LOOP(NOTHING2_HURT, image_index), sx, sy, 1.0f, 1.0f, false);
        else
            BFX(7, NOTHING2_IDLE, BFX_LOOP(NOTHING2_IDLE, image_index), sx, sy, 1.0f, 1.0f, false);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "Nothing") == 0) {
        draw_throne(sx, sy, (unsigned)state, image_index);
        return true;
    }
    if (name && (unsigned)state >= 20u && strcmp(name, "TechnoMancer") == 0) {
        draw_technomancer(sx, sy, (unsigned)state, image_index);
        return true;
    }
    if (name) {
        const NtBossData *bd = nt_boss_by_gml_name(name);
        const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
        C2D_SpriteSheet bsheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
        if (ba && bsheet) {
            const bool white = (unsigned)state >= 40u; /* Van hit flash */
            const unsigned slot = (unsigned)state % 40u;
            unsigned base = ba->idle_frame, count = ba->idle_count;
            int16_t ox = ba->idle_origin_x, oy = ba->idle_origin_y;
            if (slot == 3u && ba->dead_count) {
                base = ba->dead_frame; count = ba->dead_count;
                ox = ba->dead_origin_x; oy = ba->dead_origin_y;
            } else if (slot == 8u && nt_boss_fx_atlas.sleep_hurt_count) {
                base = nt_boss_fx_atlas.sleep_hurt_frame; count = nt_boss_fx_atlas.sleep_hurt_count;
            } else if ((slot == 2u || slot == 30u) && ba->hurt_count) {
                base = ba->hurt_frame; count = ba->hurt_count;
                ox = ba->hurt_origin_x; oy = ba->hurt_origin_y;
            } else if (slot == 4u && ba->fire_count) {
                base = ba->fire_frame; count = ba->fire_count;
            } else if (slot == 5u && ba->sp1_count) {
                base = ba->sp1_frame; count = ba->sp1_count;
            } else if (slot == 6u && ba->sp2_count) {
                base = ba->sp2_frame; count = ba->sp2_count;
            } else if (slot == 7u && ba->sp3_count) {
                base = ba->sp3_frame; count = ba->sp3_count;
            } else if (slot == 9u && ba->gun_count) {
                base = ba->gun_frame; count = ba->gun_count;
            } else if (slot == 1u && ba->walk_count) {
                base = ba->walk_frame; count = ba->walk_count;
                ox = ba->walk_origin_x; oy = ba->walk_origin_y;
            }
            if (count > 0u) {
                unsigned f = (unsigned)floorf(image_index);
                if (slot == 3u) {
                    if (f >= count) f = count - 1u;
                } else {
                    f = f % count;
                }
                if (base + f < C2D_SpriteSheetCount(bsheet)) {
                    C2D_Sprite bsp;
                    C2D_SpriteFromSheet(&bsp, bsheet, base + f);
                    if (bsp.image.subtex && bsp.image.subtex->width && bsp.image.subtex->height) {
                        const float flip_x = slot != 30u && angle >= 90.0f && angle <= 270.0f ?
                            -NT_WORLD_SCALE : NT_WORLD_SCALE;
                        C2D_SpriteSetPos(&bsp, sx, sy);
                        C2D_SpriteSetScale(&bsp, flip_x, NT_WORLD_SCALE);
                        sprite_origin_pivot(&bsp, (float)ox, (float)oy, flip_x, NT_WORLD_SCALE);
                        if (slot == 30u) C2D_SpriteRotateDegrees(&bsp, -angle); /* GML turns CCW */
                        if (white) {
                            C2D_ImageTint tint;
                            C2D_PlainImageTint(&tint, C2D_Color32(255, 255, 255, 255), 1.0f);
                            C2D_DrawSpriteTinted(&bsp, &tint);
                        } else {
                            C2D_DrawSprite(&bsp);
                        }
                        ++g_sprites_drawn_frame;
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_boss_gun(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (name) {
        C2D_SpriteSheet g1sheet = ensure_boss_sheet(2u);
        const NtBossData *bd = nt_boss_by_gml_name(name);
        const NtBossAtlasEntry *ba = bd ? nt_boss_atlas_find(bd->id) : NULL;
        if (g1sheet && ba && ba->gun_count && ba->gun_frame < C2D_SpriteSheetCount(g1sheet)) {
            C2D_Sprite gsp;
            C2D_SpriteFromSheet(&gsp, g1sheet, ba->gun_frame);
            if (gsp.image.subtex && gsp.image.subtex->width && gsp.image.subtex->height) {
                C2D_SpriteSetCenter(&gsp,
                    (float)ba->gun_origin_x / (float)gsp.image.subtex->width,
                    (float)ba->gun_origin_y / (float)gsp.image.subtex->height);
                C2D_SpriteSetPos(&gsp, sx, sy);
                C2D_SpriteSetScale(&gsp, NT_WORLD_SCALE, image_index < 0.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                C2D_SpriteSetRotation(&gsp, -angle * 0.01745329252f);
                C2D_DrawSprite(&gsp);
                ++g_sprites_drawn_frame;
            }
        }
    }
    return true;
    return false;
}

static bool draw_yung_cuz(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        unsigned base = NT_EXTRA_CUZ_IDLE_FRAME, cnt = NT_EXTRA_CUZ_IDLE_COUNT;
        C2D_SpriteSheet sheet = extra_sheet();
        if (strcmp(name, "sprCuzHorn") == 0) { base = NT_EXTRA_CUZ_HORN_FRAME; cnt = NT_EXTRA_CUZ_HORN_COUNT; }
        else if (strcmp(name, "sprCuzCry") == 0) { base = NT_EXTRA_CUZ_CRY_FRAME; cnt = NT_EXTRA_CUZ_CRY_COUNT; }
        else if (strcmp(name, "sprCuzInteract") == 0) { base = NT_EXTRA_CUZ_HEYA_FRAME; cnt = NT_EXTRA_CUZ_HEYA_COUNT; }
        else if (strcmp(name, "sprCuzInteractFrom") == 0) { base = NT_EXTRA_CUZ_FROM_FRAME; cnt = NT_EXTRA_CUZ_FROM_COUNT; }
        else if (strcmp(name, "sprCuzInteractTo") == 0) { base = NT_EXTRA_CUZ_TO_FRAME; cnt = NT_EXTRA_CUZ_TO_COUNT; }
        /* VenuzCouch/Create_0.gml: the second cousin (Y.V.) games at x - 12, 33 px left of
           Y.C., whenever the player is not Y.V. */
        if (sheet && g_game.cuz_mirrored) {
            C2D_Sprite yv;
            C2D_SpriteFromSheet(&yv, sheet, NT_EXTRA_YV_GAMING_FRAME +
                (unsigned)(g_game.run_ticks * 2u / 5u) % NT_EXTRA_YV_GAMING_COUNT);
            if (yv.image.subtex) {
                C2D_SpriteSetCenter(&yv, 0.5f, 0.5f);
                C2D_SpriteSetPos(&yv, sx - 33.0f * NT_WORLD_SCALE, sy);
                C2D_SpriteSetScale(&yv, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&yv);
                ++g_sprites_drawn_frame;
            }
        }
        if (sheet && cnt) {
            C2D_Sprite csp;
            C2D_SpriteFromSheet(&csp, sheet, base + (unsigned)floorf(image_index) % cnt);
            C2D_SpriteSetCenter(&csp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&csp, sx, sy);
            C2D_SpriteSetScale(&csp, angle > 90.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
                NT_WORLD_SCALE);
            C2D_DrawSprite(&csp);
            ++g_sprites_drawn_frame;
        }
    }
    return true;
    return false;
}

static bool draw_crystal_shield_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_char_sheet) {
        const size_t ccnt = C2D_SpriteSheetCount(g_char_sheet);
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD) {
            if (state == NT_GAME_STATE_FADE) { base = nt_ability_atlas.shield_dis_frame; count = nt_ability_atlas.shield_dis_count; }
            else { base = nt_ability_atlas.shield_frame; count = nt_ability_atlas.shield_count; }
        } else if (kind == NT_GAME_DRAW_MIND_POWER) { base = nt_ability_atlas.mind_power_frame; count = nt_ability_atlas.mind_power_count; }
        else if (kind == NT_GAME_DRAW_ROBOT_EAT) { base = nt_ability_atlas.robot_eat_frame; count = nt_ability_atlas.robot_eat_count; }
        else if (kind == NT_GAME_DRAW_MONEY_FX) { base = nt_ability_atlas.money_frame; count = nt_ability_atlas.money_count; }
        else if (kind == NT_GAME_DRAW_TANGLE_KILL) { base = nt_ability_atlas.tangle_kill_frame; count = nt_ability_atlas.tangle_kill_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_AMMO) { base = nt_ability_atlas.rogue_ammo_frame; count = nt_ability_atlas.rogue_ammo_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) { base = nt_ability_atlas.rogue_explo_frame; count = nt_ability_atlas.rogue_explo_count; }
        else if (kind == NT_GAME_DRAW_TANGLE_SEED) { base = nt_ability_atlas.tangle_seed_frame; count = nt_ability_atlas.tangle_seed_count; }
        else if (kind == NT_GAME_DRAW_TANGLE) { base = nt_ability_atlas.tangle_frame; count = nt_ability_atlas.tangle_count; }
        else if (kind == NT_GAME_DRAW_ALLY) {
            if (state == NT_GAME_STATE_TELL && nt_ability_atlas.ally_appear_count) {
                base = nt_ability_atlas.ally_appear_frame; count = nt_ability_atlas.ally_appear_count;
            } else if (state == NT_GAME_STATE_HURT && nt_ability_atlas.ally_hurt_count) {
                base = nt_ability_atlas.ally_hurt_frame; count = nt_ability_atlas.ally_hurt_count;
            } else if (state == NT_GAME_STATE_WALK && nt_ability_atlas.ally_walk_count) {
                base = nt_ability_atlas.ally_walk_frame; count = nt_ability_atlas.ally_walk_count;
            } else {
                base = nt_ability_atlas.ally_idle_frame; count = nt_ability_atlas.ally_idle_count;
            }
        }
        else if (kind == NT_GAME_DRAW_ALLY_GUN) { base = nt_ability_atlas.ally_gun_frame; count = nt_ability_atlas.ally_gun_count; }
        else if (kind == NT_GAME_DRAW_ALLY_DAMAGE) { base = nt_ability_atlas.ally_dmg_frame; count = nt_ability_atlas.ally_dmg_count; }
        else if (kind == NT_GAME_DRAW_ALLY_BULLET) { base = nt_ability_atlas.ally_bullet_frame; count = nt_ability_atlas.ally_bullet_count; }
        else if (kind == NT_GAME_DRAW_HORROR_BULLET) { base = nt_ability_atlas.horror_bullet_frame; count = nt_ability_atlas.horror_bullet_count; }
        else if (kind == NT_GAME_DRAW_ROGUE_STRIKE) { base = nt_ability_atlas.rogue_strike_frame; count = nt_ability_atlas.rogue_strike_count; }
        if (count > 0u) {
            unsigned f = (unsigned)floorf(image_index);
            /* Tangle/Other_7.gml:1-2: stops on last frame (no loop!). */
            if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD || kind == NT_GAME_DRAW_ROBOT_EAT ||
                kind == NT_GAME_DRAW_ROGUE_EXPLOSION || kind == NT_GAME_DRAW_TANGLE ||
                kind == NT_GAME_DRAW_ALLY_DAMAGE || kind == NT_GAME_DRAW_HORROR_BULLET) {
                if (f >= count) f = count - 1u;
            } else {
                f = f % count;
            }
            if (base + f < ccnt) {
                C2D_Sprite ab;
                C2D_SpriteFromSheet(&ab, g_char_sheet, base + f);
                if (ab.image.subtex) {
                    C2D_SpriteSetCenter(&ab, 0.5f, 0.5f);
                    {
                        float draw_x = sx;
                        /* CrystalShield/Draw_0.gml:38: shake horizontally when time >= 28 before expiring! */
                        if (kind == NT_GAME_DRAW_CRYSTAL_SHIELD && state != NT_GAME_STATE_FADE &&
                            g_game.players[0].active && g_game.players[0].shield_active &&
                            g_game.players[0].shield_time >= 38.0f) {
                            const float amp = ((g_game.players[0].shield_time - 36.0f) / 14.0f) * NT_WORLD_SCALE;
                            const int phase = ((int)(g_enemy_anim_accum * 19.0f) % 3) - 1;
                            draw_x += (float)phase * amp;
                        }
                        C2D_SpriteSetPos(&ab, draw_x, sy);
                    }
                    if (kind == NT_GAME_DRAW_ALLY || kind == NT_GAME_DRAW_ALLY_GUN) {
                        float na = fmodf(angle, 360.0f);
                        if (na < 0.0f) na += 360.0f;
                        const bool flip = na > 90.0f && na < 270.0f;
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE,
                            (kind == NT_GAME_DRAW_ALLY_GUN && flip) ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
                        if (kind == NT_GAME_DRAW_ALLY && flip)
                            C2D_SpriteSetScale(&ab, -NT_WORLD_SCALE, NT_WORLD_SCALE);
                    } else if (kind == NT_GAME_DRAW_ROGUE_EXPLOSION) {
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE * 1.35f, NT_WORLD_SCALE * 1.35f);
                    } else {
                        C2D_SpriteSetScale(&ab, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    }
                    if (kind == NT_GAME_DRAW_ALLY_BULLET || kind == NT_GAME_DRAW_HORROR_BULLET ||
                        kind == NT_GAME_DRAW_ROGUE_STRIKE || kind == NT_GAME_DRAW_ALLY_GUN) {
                        C2D_SpriteSetRotation(&ab, -angle * 0.01745329252f);
                    }
                    C2D_DrawSprite(&ab);
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_inspector_control(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    /* Inspector/Draw_0.gml:4: sprInspectorControl 32x32 origin (16,23), any area */
    draw_extra_at(NT_EXTRA_INSPECTOR_CONTROL_FRAME + (unsigned)image_index % NT_EXTRA_INSPECTOR_CONTROL_COUNT,
        sx, sy, 16.0f, 23.0f);
    return true;
    return false;
}

static bool draw_crown(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Idle and walk of crowns 2..13 are packed back to back from CROWN2_IDLE. */
        static const unsigned first[12][2] = {
#define NT_CROWN_PAIR(n) { NT_EXTRA_CROWN##n##_IDLE_FRAME, NT_EXTRA_CROWN##n##_WALK_FRAME }
            NT_CROWN_PAIR(2), NT_CROWN_PAIR(3), NT_CROWN_PAIR(4), NT_CROWN_PAIR(5),
            NT_CROWN_PAIR(6), NT_CROWN_PAIR(7), NT_CROWN_PAIR(8), NT_CROWN_PAIR(9),
            NT_CROWN_PAIR(10), NT_CROWN_PAIR(11), NT_CROWN_PAIR(12), NT_CROWN_PAIR(13)
#undef NT_CROWN_PAIR
        };
        const unsigned id = (unsigned)angle;
        const bool walk = state == NT_GAME_STATE_WALK;
        if (id < 2u || id > 13u) return true;
        draw_extra_at(first[id - 2u][walk ? 1 : 0] +
            (walk ? (unsigned)image_index % NT_EXTRA_CROWN2_WALK_COUNT : 0u),
            sx, sy, 8.0f, 8.0f);
    }
    return true;
    return false;
}

static bool draw_raven_flight(NtDrawArgs *self)
{
    const char *name = self->name;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Defer flying Ravens to Layer 4d (after WallTop) so they fly cleanly ABOVE walls. */
        if (g_deferred_raven_count < 8u && name) {
            DeferredRavenDraw *dr = &g_deferred_ravens[g_deferred_raven_count++];
            dr->name = name;
            dr->sx = sx;
            dr->sy = sy;
            dr->angle = angle;
            dr->image_index = image_index;
        }
        return true;
    }
    return false;
}
