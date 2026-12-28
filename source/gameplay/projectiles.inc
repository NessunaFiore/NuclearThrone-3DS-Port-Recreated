/* Projectiles: impacts, bursts and their update.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

static void spawn_blood_streaks(NtGame *game, float x, float y, float base_ang)
{
    /* BloodGrenade/Destroy_0.gml:11 & BloodBall/Destroy_0.gml:18-22: 3x BloodStreak at 120 deg */
    unsigned k;
    for (k = 0; k < 3u; ++k) {
        NtGameShell *bs = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!bs) break;
        memset(bs, 0, sizeof(*bs));
        bs->x = x; bs->y = y;
        bs->rotation = base_ang + (float)k * 120.0f;
        bs->life_frames = 14u;
        bs->bullet_hit = NT_FX_BLOOD_STREAK; /* BloodStreak */
    }
}

/* AcidStreak: speed 8, friction 0.4, one pass of its animation. */
static void spawn_acid_streaks(NtGame *game, float x, float y, float base, unsigned n, float step)
{
    unsigned k;
    for (k = 0u; k < n; ++k) {
        NtGameShell *as = (NtGameShell *)nt_ring_push(&game->decor_ring);
        if (!as) break;
        memset(as, 0, sizeof(*as));
        as->x = x; as->y = y;
        as->rotation = base + (float)k * step;
        as->life_frames = 10u;
        as->bullet_hit = NT_FX_ACID_STREAK;
    }
}

static bool boss_point_in_hitbox(const NtGameBoss *b, float px, float py, float pad)
{
    const NtBossData *bd = b ? nt_boss_by_id(b->boss_id) : NULL;
    if (!b || !bd) return false;
    /* NothingInactive (phase 0/1) has its own, smaller mask: mskNothingInactive. */
    if (b->boss_id == NT_BOSS_NOTHING && b->phase < 2u)
        return px >= b->x - 96.0f - pad && px <= b->x + 95.0f + pad &&
               py >= b->y - 30.0f - pad && py <= b->y + 78.0f + pad;
    return px >= b->x + bd->bbox_left - pad && px <= b->x + bd->bbox_right + pad &&
           py >= b->y + bd->bbox_top - pad && py <= b->y + bd->bbox_bottom + pad;
}

/* Destroy_0 of PlasmaBall, PlasmaBig and PlasmaHuge: the hit, or the burst that splits the big ones. */
static void plasma_end_sound(NtGame *game, const NtGameProjectile *p)
{
    const NtEntity *player = nt_game_player(game);
    const float distance = player ? hypotf(p->x - player->x, p->y - player->y) : 0.0f;
    const uint16_t burst = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ?
        NT_SND_sndPlasmaBigExplodeUpg : NT_SND_sndPlasmaBigExplode;
    if (p->special_kind == NT_SHOT_PLASMA_HUGE) emit_sfx_at(game, burst, NT_SFX_HIT_BIG, distance);
    else if (p->special_kind == NT_SHOT_PLASMA_BIG) emit_sfx_at(game, burst, NT_SFX_HIT, distance);
    else emit_sfx_at(game, NT_SND_sndPlasmaHit, NT_SFX_HIT, distance);
}

static void trigger_projectile_destroy_fx(NtGame *game, const NtGameProjectile *snap)
{
    /* Unified 1:1 GML Destroy_0 for player projectiles (wall, enemy, fuse, AND prop impact!). */
    const float sx_e = snap->x, sy_e = snap->y;
    const uint8_t sk = snap->special_kind;
    const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
    unsigned k;
    if (!game || snap->hostile) return;
    if (snap->plasma) plasma_end_sound(game, snap);
    if (sk == 27u) {
        /* FlameShell/Destroy_0.gml: leaves a Flame at half speed. */
        NtGameProjectile *cf = NULL;
        NtHandle fh = nt_pool_alloc(&game->projectile_pool, (void **)&cf);
        if (fh.index != UINT16_MAX && cf) {
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = NT_SHOT_FLAME; cf->lifetime_ticks = flame_life(game); cf->x = sx_e; cf->y = sy_e;
            cf->vx = snap->vx * 0.5f; cf->vy = snap->vy * 0.5f;
        }
        return;
    }
    if (sk == 19u || sk == 20u) /* FlakBullet/Destroy_0.gml:10-13 */
        for (k = 0u; k < 6u; ++k)
            spawn_weapon_fx(game, NT_FX_SMOKE, sx_e, sy_e,
                rng_range(&game->rng, -2.0f, 2.0f), rng_range(&game->rng, -2.0f, 2.0f), 0.0f, 12u);
    if (sk == 16u) {
        /* Nuke/Destroy_0.gml:7-9: 8x Explosion at 12 px (_ang += 60) */
        for (k = 0; k < 8u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 12.0f, sy_e - sinf(a) * 12.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 1u) {
        /* Rocket/Destroy_0.gml:5-19: 1x Explosion center + 3x SmallExplosion at 16 px (120 deg) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            spawn_blast(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_SMALL, false);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 3u) {
        /* Grenade/Destroy_0.gml:1-7 (sticky=1): 3x Explosion at 16 px (120 deg) */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_NORMAL);
        }
        game->debug_last_shot_children = 3u;
    } else if (sk == 22u) {
        /* HeavyGrenade/Destroy_0.gml:2: GreenExplosion (dmg 12) */
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_GREEN);
    } else if (sk == 2u) {
        /* ClusterNade/Destroy_0.gml:1-12: 8x SmallGrenade (spd 3..5, friction 0.4) */
        emit_sfx(game, NT_SND_sndClusterOpen, NT_SFX_PLAY); /* :15 */
        const float pdir = atan2f(-snap->vy, snap->vx);
        for (k = 0; k < 8u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cg = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 3.0f, 5.0f);
            if (ch.index == UINT16_MAX || !cg) break;
            memset(cg, 0, sizeof(*cg));
            cg->weapon_id = 7u; cg->proj_sprite_id = 27u; cg->ammo_type = 4u; cg->damage = 5.0f; cg->knockback = 4.0f;
            cg->grenade = 1u; cg->friction = 0.4f; cg->x = sx_e; cg->y = sy_e;
            cg->vx = cosf(a) * spd + cosf(pdir) * 2.0f; cg->vy = -sinf(a) * spd - sinf(pdir) * 2.0f;
            cg->lifetime_ticks = 24u;
        }
        game->debug_last_shot_children = 8u;
    } else if (sk == 4u && snap->bolt) {
        spawn_toxic_gas(game, sx_e, sy_e, 15u); /* ToxicBolt/Destroy_0.gml: gas, no blast */
    } else if (sk == 4u) {
        nt_game_spawn_explosion(game, sx_e, sy_e, 24.0f, 5.0f, 3u);
    } else if (sk == 18u) {
        /* BloodGrenade/Destroy_0.gml:6-11: 3x MeatExplosion at 24 px (120 deg) + 3x BloodStreak */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 3u;
    } else if (sk == 12u) {
        /* BloodBall/Destroy_0.gml:5-22: PortalClear (no scorch) + 6x MeatExplosion at 24 px + 3x BloodStreak */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 6u; ++k) {
            float a = (base_ang + (float)k * 60.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 24.0f, sy_e - sinf(a) * 24.0f, NT_EXPLO_MEAT);
        }
        spawn_blood_streaks(game, sx_e, sy_e, base_ang);
        game->debug_last_shot_children = 6u;
    } else if (sk == 17u) {
        /* PlasmaHuge/Destroy_0.gml:7-17: 4x PlasmaBig (90 deg) + PortalClear (r=48, no scorch) */
        clear_walls_box(game, sx_e, sy_e, 48.0f);
        for (k = 0; k < 4u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 90.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 35u; cp->ammo_type = 5u; cp->damage = 15.0f; cp->knockback = 6.0f;
            cp->plasma = 1u; cp->special_kind = NT_SHOT_PLASMA_BIG; cp->proj_sprite_id = 43u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 3.0f; cp->vy = -sinf(a) * 3.0f;
            cp->visual_scale = 1.4f;
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 9u) {
        /* PlasmaBig/Destroy_0.gml:8-16: 10x PlasmaBall (spd=2, 36 deg) + PortalClear (no scorch) */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 10u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cp = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 36.0f) * NT_PI / 180.0f;
            if (ch.index == UINT16_MAX || !cp) break;
            memset(cp, 0, sizeof(*cp));
            cp->weapon_id = 34u; cp->ammo_type = 5u; cp->damage = 4.0f; cp->knockback = 4.0f;
            cp->plasma = 1u; cp->proj_sprite_id = 42u;
            cp->x = sx_e; cp->y = sy_e; cp->vx = cosf(a) * 2.0f; cp->vy = -sinf(a) * 2.0f;
            cp->visual_scale = 1.0f;
        }
        game->debug_last_shot_children = 10u;
    } else if (sk == 19u) {
        /* FlakBullet/Destroy_0.gml:1-6: 16x Bullet2 (spd 8..16) */
        for (k = 0; k < 16u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cb = (NtGameProjectile *)it;
            float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 8.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cb) break;
            memset(cb, 0, sizeof(*cb));
            cb->weapon_id = 5u; cb->ammo_type = 2u; cb->damage = 2.0f; cb->knockback = 2.0f;
            cb->bouncing = 1u; cb->friction = NT_BULLET2_FRICTION; cb->proj_sprite_id = 2u; cb->x = sx_e; cb->y = sy_e;
            cb->vx = cosf(a) * spd; cb->vy = -sinf(a) * spd;
        }
        game->debug_last_shot_children = 16u;
    } else if (sk == 20u) {
        /* SuperFlakBullet/Destroy_0.gml:5-10: 5x FlakBullet (spd 12..16, 72 deg) */
        for (k = 0; k < 5u; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (base_ang + (float)k * 72.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 12.0f, 16.0f);
            if (ch.index == UINT16_MAX || !cf) break;
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 38u; cf->ammo_type = 2u; cf->damage = 6.0f; cf->knockback = 4.0f;
            cf->special_kind = NT_SHOT_FLAK; cf->proj_sprite_id = 9u; cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * spd; cf->vy = -sinf(a) * spd; cf->lifetime_ticks = 14u;
        }
        game->debug_last_shot_children = 5u;
    } else if (sk == 11u) {
        /* Devastator/Destroy_0.gml:4-8: PortalClear + 4x PlasmaImpact (+-24 px) */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 4u; ++k) {
            nt_game_spawn_explosion_typed(game,
                sx_e + rng_range(&game->rng, -24.0f, 24.0f),
                sy_e + rng_range(&game->rng, -24.0f, 24.0f), NT_EXPLO_PLASMA);
        }
        game->debug_last_shot_children = 4u;
    } else if (sk == 10u) {
        /* LightningBall/Destroy_0.gml:4-6: PortalClear + 9x Lightning bolts */
        clear_walls_box(game, sx_e, sy_e, 32.0f);
        for (k = 0; k < 9u; ++k)
            spawn_lightning(game, sx_e, sy_e, rng_range(&game->rng, 0.0f, 360.0f),
                10u + nt_rng_bounded(&game->rng, 11u));
        game->debug_last_shot_children = 9u;
    } else if (sk == 28u) {
        /* UltraGrenade/Destroy_0.gml: 3x GreenExplosion at 16 px. */
        for (k = 0; k < 3u; ++k) {
            float a = (base_ang + (float)k * 120.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, sx_e + cosf(a) * 16.0f, sy_e - sinf(a) * 16.0f, NT_EXPLO_GREEN);
        }
        game->debug_last_shot_children = 3u;
    } else if (sk == 8u) {
        /* Flare/Destroy_0.gml: 20 Flames, random direction, speed 4..5. */
        const unsigned flames = snap->weapon_id == 52u ? 20u : 8u;
        for (k = 0; k < flames; ++k) {
            void *it = NULL;
            NtHandle ch = nt_pool_alloc(&game->projectile_pool, &it);
            NtGameProjectile *cf = (NtGameProjectile *)it;
            float a = (float)k * 45.0f * NT_PI / 180.0f, spd = 5.0f;
            if (ch.index == UINT16_MAX || !cf) break;
            if (flames == 20u) {
                a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                spd = rng_range(&game->rng, 4.0f, 5.0f);
            }
            memset(cf, 0, sizeof(*cf));
            cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
            cf->special_kind = NT_SHOT_FLAME; cf->lifetime_ticks = flame_life(game); cf->x = sx_e; cf->y = sy_e;
            cf->vx = cosf(a) * spd; cf->vy = -sinf(a) * spd;
        }
        game->debug_last_shot_children = (uint8_t)flames;
    } else if (snap->grenade) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_NORMAL);
    } else if (snap->plasma) {
        nt_game_spawn_explosion_typed(game, sx_e, sy_e, NT_EXPLO_PLASMA);
    }
}

bool nt_game_trigger_projectile_impact(NtGame *game, size_t slot)
{
    NtGameProjectile snap;
    if (!game || slot >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[slot]) return false;
    snap = game->projectile_storage[slot];
    release_projectile(game, slot, PROJECTILE_DESTROY_HIT);
    trigger_projectile_destroy_fx(game, &snap);
    return true;
}

void nt_game_destroy_projectile(NtGame *game, size_t index)
{
    NtGameProjectile *p;
    if (!game || index >= NT_GAME_PROJECTILE_CAPACITY || !game->projectile_used[index]) return;
    p = &game->projectile_storage[index];
    /* Explosive projectiles (allied or enemy) detonate on prop impact! */
    if (p->grenade) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, 0u); /* Explosion/Create_0.gml:3 dmg=5 */
    } else if (p->hostile == NT_FOE_SHOT_JOCK_ROCKET || p->visual_kind == NT_FOE_SHOT_JOCK_ROCKET ||
        p->hostile == NT_FOE_SHOT_GOLD_ROCKET || p->visual_kind == NT_FOE_SHOT_GOLD_ROCKET) {
        nt_game_spawn_explosion(game, p->x, p->y, 28.0f, 8.0f, 0u);
    } else if (p->hostile == NT_FOE_SHOT_POPO_GRENADE || p->visual_kind == NT_FOE_SHOT_POPO_GRENADE ||
        p->hostile == NT_FOE_SHOT_POPO_ROCKET || p->visual_kind == NT_FOE_SHOT_POPO_ROCKET) {
        nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 8.0f, 2u);
    }
    release_projectile(game, index, PROJECTILE_DESTROY_HIT);
}

bool nt_game_damage_enemy(NtGame *game, NtEntityHandle handle, float damage,
    float knockback, float direction_degrees)
{
    NtEntity *entity;
    NtGameEnemy *enemy;
    if (!game || damage <= 0.0f) return false;
    entity = nt_entity_get(&game->entities, handle);
    enemy = enemy_from_entity(game, entity);
    /* Bullets ignore hurt_ticks (GML check_inframes=false); slashes check it in the hit test. */
    if (!entity || !enemy || entity->state != NT_ENTITY_ALIVE)
        return false;
    if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
        return false; /* BecomeTurret is underground (not a hitme yet). */
    if (enemy->source && strcmp(enemy->source->name, "BigMaggot") == 0 && enemy->flight_phase >= 1u)
        return false; /* BigMaggotBurrow is not a hitme (invulnerable while burrowing/underground/emerging). */
    entity->hp = (int16_t)((float)entity->hp - damage);
    enemy->animation_state = NT_GAME_STATE_HURT;
    enemy->image_index = 0.0f; /* scr_hit.gml:31-32 */
    enemy->hurt_ticks = 6u;
    if (enemy->source && (enemy->drop_seed & 1u) && game->current_area_id != 101 &&
        (strcmp(enemy->source->name, "Grunt") == 0 || strcmp(enemy->source->name, "Inspector") == 0 ||
         strcmp(enemy->source->name, "Shielder") == 0)) {
        const char *sn = enemy->source->name;
        emit_sfx(game, sn[0] == 'G' ? NT_SND_sndGruntHurtF :
            (sn[0] == 'I' ? NT_SND_sndInspectorHurtF : NT_SND_sndShielderHurtF), NT_SFX_HIT);
        if (entity->hp <= 0)
            emit_sfx(game, sn[0] == 'G' ? NT_SND_sndGruntDeadF :
                (sn[0] == 'I' ? NT_SND_sndInspectorDeadF : NT_SND_sndShielderDeadF), NT_SFX_PLAY);
    } else
    emit_object_sfx(game, enemy->source ? enemy->source->name : "enemy",
        entity->x, entity->y, entity->hp <= 0);
    if (!enemy->is_prop && !(enemy->source && strcmp(enemy->source->name, "FrogEgg") == 0)) {
        /* Props (SnowMan/WaterMine/Barrels/RadChest) & FrogEgg (friction=1000) never slide on hit! */
        enemy->knockback_x += cosf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        enemy->knockback_y -= sinf(direction_degrees * NT_PI / 180.0f) * knockback * 0.45f;
        entity->vx += enemy->knockback_x;
        entity->vy += enemy->knockback_y;
    }
    enemy->knockback_x = enemy->knockback_y = 0.0f;
    if (entity->hp <= 0) {
        if (!enemy->is_prop && !(enemy->source && strcmp(enemy->source->name, "FrogEgg") == 0)) {
            /* The corpse takes the whole force of the killing hit (GML motion_add); the living are damped. */
            entity->vx += cosf(direction_degrees * NT_PI / 180.0f) * knockback * 0.55f;
            entity->vy -= sinf(direction_degrees * NT_PI / 180.0f) * knockback * 0.55f;
        }
        enemy->dead = 1u;
        (void)nt_entity_destroy(&game->entities, handle, game);
    }
    return true;
}

static void rebuild_enemy_grid(NtGame *game)
{
    size_t i;
    const size_t cells = (size_t)game->map_width * game->map_height;
    for (i = 0; i < NT_GAME_GRID_MAX_CELLS; ++i) game->enemy_grid_heads[i] = -1;
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle h;
        NtGameEnemy *enemy;
        NtEntity *entity;
        int tx, ty;
        size_t cell;
        game->enemy_grid_next[i] = -1;
        if (!game->enemy_used[i]) continue;
        h.index = (uint16_t)i; h.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, h);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!entity || !game->map_width || !game->map_height ||
            cells > NT_GAME_GRID_MAX_CELLS) continue;
        if (enemy->source && strcmp(enemy->source->name, "Turret") == 0 && enemy->rage == 2u)
            continue; /* BecomeTurret is underground; projectiles pass over it. */
        tx = (int)floorf(entity->x / NT_GAME_TILE_SIZE);
        ty = (int)floorf(entity->y / NT_GAME_TILE_SIZE);
        if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
        cell = (size_t)ty * game->map_width + (size_t)tx;
        game->enemy_grid_next[i] = game->enemy_grid_heads[cell];
        game->enemy_grid_heads[cell] = (int16_t)i;
    }
}

/* A moving projectile against the walls with its own mask. */
static bool projectile_blocked(const NtGame *game, const NtGameProjectile *p, float x, float y,
    const float extent[4])
{
    if (p->bolt && !p->hostile)
        return nt_game_bolt_hits_wall(game, x, y, bolt_angle(p), p->bolt == 2u);
    return projectile_wall_at(game, x, y, extent);
}

/* The shield takes 12 frames at 0.4 to appear and does nothing until then. */
static bool shield_is_up(const NtGameEnemy *enemy)
{
    return enemy->source && enemy->rage && enemy->shield_ticks && enemy->shield_ticks <= 30u &&
        (strcmp(enemy->source->name, "Shielder") == 0 || strcmp(enemy->source->name, "EliteShielder") == 0);
}

/* Rockets, nukes, bolts, seekers, flames and small plasma are typ 2. */
static bool shield_destroys(const NtGameProjectile *p)
{
    return p->bolt || p->special_kind == NT_SHOT_ROCKET || p->special_kind == NT_SHOT_NUKE ||
        p->special_kind == NT_SHOT_SEEKER || p->special_kind == NT_SHOT_FLAME ||
        p->special_kind == NT_SHOT_FLAME_BALL || (p->plasma && p->special_kind == NT_SHOT_BULLET);
}

/* typ 1: it changes team and leaves the shield, keeping its sprite and damage. */
static void shield_deflect(NtGame *game, NtGameProjectile *p, float x, float y)
{
    const float out = atan2f(p->y - y, p->x - x);
    const float speed = hypotf(p->vx, p->vy);
    p->vx = cosf(out) * speed;
    p->vy = sinf(out) * speed;
    p->hostile = NT_FOE_SHOT_IDPD_BULLET;
    p->reflected = 1u;
    spawn_weapon_fx(game, NT_FX_DEFLECT, p->x, p->y, 0.0f, 0.0f, atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 8u);
    emit_sfx(game, NT_SND_sndShielderDeflect, NT_SFX_PLAY);
}

static bool projectile_hit_enemy(NtGame *game, NtGameProjectile *projectile)
{
    const float *projectile_extent = (projectile->bolt ? nt_special_projectile_mask_extents[0] :
        (projectile->grenade ? nt_special_projectile_mask_extents[1] :
        (projectile->plasma ? nt_special_projectile_mask_extents[2] :
            nt_bullet_mask_extents[projectile->bouncing ? 1 : 0])));
    uint8_t visited[NT_GAME_ENEMY_CAPACITY] = {0};
    int cx, cy, ox, oy;
    if (!game->map_width || !game->map_height) return false;
    cx = (int)floorf(projectile->x / NT_GAME_TILE_SIZE);
    cy = (int)floorf(projectile->y / NT_GAME_TILE_SIZE);
    const int reach = projectile->slash ? 2 : 1;
    for (oy = -reach; oy <= reach; ++oy) for (ox = -reach; ox <= reach; ++ox) {
      int16_t slot;
      const int tx = cx + ox, ty = cy + oy;
      if (tx < 0 || ty < 0 || tx >= game->map_width || ty >= game->map_height) continue;
      slot = game->enemy_grid_heads[(size_t)ty * game->map_width + (size_t)tx];
      while (slot >= 0) {
        const size_t i = (size_t)slot;
        NtHandle pool_handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        slot = game->enemy_grid_next[i];
        if (visited[i] || !game->enemy_used[i]) continue;
        visited[i] = 1u;
        pool_handle.index = (uint16_t)i;
        pool_handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, pool_handle);
        if (!enemy || !enemy->active) continue;
        /* Slash: scr_can_hit with i-frames, so it can land again after 6 frames. */
        /* DogGuardian/Other_10.gml:27 sets nexthurt = 0 every leap tick: no i-frames while it jumps. */
        if (projectile->slash || projectile_is_flame(projectile) ? (enemy->hurt_ticks != 0u &&
                !(enemy->source && strcmp(enemy->source->name, "DogGuardian") == 0 && enemy->rage == 2u)) :
            (!projectile->plasma && nt_projectile_has_hit(projectile, i))) continue;
        entity = nt_entity_get(&game->entities, enemy->entity);
        if (!entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (projectile->slash) {
            if (!slash_overlaps(projectile, entity->x, entity->y, (float)enemy->mask_left,
                    (float)enemy->mask_right, (float)enemy->mask_top, (float)enemy->mask_bottom))
                continue;
        } else if (projectile->bolt && !projectile->hostile) {
            if (!bolt_touches_box(projectile, entity->x - enemy->mask_left,
                    entity->x + enemy->mask_right, entity->y - enemy->mask_top,
                    entity->y + enemy->mask_bottom))
                continue;
        } else if (projectile->x + projectile_extent[1] < entity->x - enemy->mask_left ||
            projectile->x - projectile_extent[0] > entity->x + enemy->mask_right ||
            projectile->y + projectile_extent[3] < entity->y - enemy->mask_top ||
            projectile->y - projectile_extent[2] > entity->y + enemy->mask_bottom)
            continue;
        {
            float damage = projectile->damage;
            const int16_t hp_before = entity->hp;
            bool hit;
            /* PopoShield / EliteShield: once fully open. Swings and beams (typ 0) go through. */
            if (!projectile->hostile && !projectile->slash && shield_is_up(enemy)) {
                if (shield_destroys(projectile)) { /* typ 2: its Destroy_0 runs on the shield */
                    const NtGameProjectile snap = *projectile;
                    trigger_projectile_destroy_fx(game, &snap);
                    emit_sfx(game, NT_SND_sndShielderDeflect, NT_SFX_PLAY);
                    release_projectile(game, (size_t)(projectile - game->projectile_storage),
                        PROJECTILE_DESTROY_HIT);
                } else {
                    shield_deflect(game, projectile, entity->x, entity->y);
                }
                return false;
            }
            if (projectile->plasma) damage = floorf(damage * plasma_scale(game, projectile) + 0.001f);
            /* Bullet2/Create_0.gml:12-13 + Alarm_2.gml:1 + scr_hit.gml:123: point-blank +1 bonus damage for 2 ticks! */
            if (!projectile->hostile && projectile->bouncing && !projectile->grenade && projectile->age_frames <= 2u)
                damage += 1.0f;
            if (!projectile->hostile && projectile->special_kind == NT_SHOT_HORROR_BEAM)
                ++enemy->extra_raddrop; /* HorrorBullet/Collision_hitme.gml:9: raddrop++ per hit */
            hit = nt_game_damage_enemy(game, enemy->entity, damage,
                projectile->knockback, atan2f(-projectile->vy, projectile->vx) *
                180.0f / NT_PI);
            /* Recycle Gland (scr_hit.gml:103): 60% of hit Bullet1/HeavyBullet/BouncerBullet refund +1 bullet! */
            if (hit && !projectile->hostile && projectile->ammo_type == 1u &&
                nt_game_has_mutation(game, NT_MUT_RECYCLE_GLAND) &&
                nt_rng_bounded(&game->rng, 100u) < 60u) {
                const NtEntity *pl_rg = nt_entity_get_const(&game->entities, game->player);
                /* HeavyBullet and UltraBullet/Collision_hitme.gml give back 2. */
                grant_ammo_amount(game, 1u, projectile->proj_sprite_id == 3u || projectile->proj_sprite_id == 4u ? 2u : 1u);
                emit_sfx(game, NT_SND_sndRecGlandProc, NT_SFX_HIT);
                if (pl_rg) spawn_player_fx(game, NT_PFX_RECYCLE_GLAND, true, pl_rg->x, pl_rg->y, 8u);
            }
            if (hit) {
                nt_projectile_add_hit(projectile, i);
                if (projectile->special_kind == NT_SHOT_LIGHTNING_SLASH && !projectile->hostile)
                    spawn_lightning(game, projectile->x, projectile->y,
                        projectile->angle_degrees + rng_range(&game->rng, -6.0f, 6.0f),
                        6u + nt_rng_bounded(&game->rng, 5u)); /* LightningSlash/Collision_hitme.gml */
                if (projectile->slash) return false; /* Slash/Collision_hitme: cleave all targets! */
                /* scr_projectile_generic_bolt_hit: bolts pierce low-HP targets, splinters never do;
                   otherwise a BoltStick stays pinned on the target. */
                if (projectile->bolt && !projectile->hostile && projectile->proj_sprite_id &&
                    projectile->proj_sprite_id <= NT_PROJ_SPRITE_COUNT) {
                    const bool splinter =
                        strcmp(nt_proj_sprite_names[projectile->proj_sprite_id - 1u], "sprSplinter") == 0;
                    NtGameShell *pin;
                    if (!splinter && hp_before < projectile->damage * 0.5f) return false;
                    pin = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (pin) {
                        memset(pin, 0, sizeof(*pin));
                        pin->bullet_hit = NT_FX_BOLT_STICK;
                        pin->pin_sprite = projectile->proj_sprite_id;
                        pin->vx = (float)i;
                        pin->vy = (float)game->enemy_generations[i];
                        pin->rotation = (projectile->vx != 0.0f || projectile->vy != 0.0f) ?
                            atan2f(-projectile->vy, projectile->vx) * 180.0f / NT_PI :
                            projectile->angle_degrees;
                        pin->x = entity->x - cosf(pin->rotation * NT_PI / 180.0f) * 16.0f;
                        pin->y = entity->y + sinf(pin->rotation * NT_PI / 180.0f) * 16.0f;
                        pin->life_frames = UINT16_MAX;
                    }
                }
            }
            return hit;
        }
      }
    }
    return false;
}

static void update_projectiles(NtGame *game)
{
    NtShot shot;
    size_t i;
    /* Pre-pass: player melee slashes deflect/bat incoming projectiles BEFORE hostile projectiles
       move into a lunging player (matches GML Slash/Collision_projectile priority). */
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtGameProjectile *p;
        size_t j;
        if (!game->projectile_used[i]) continue;
        p = &game->projectile_storage[i];
        if (!p->slash || p->hostile || p->area_effect) continue;
        /* Slash/Collision_projectile.gml:4 + ToxicGas/Alarm_0.gml:2 (typ=2 after 10 ticks): Slash destroys ToxicGas! */
        for (j = 0; j < NT_GAME_DECOR_CAPACITY; ++j) {
            NtGameShell *tg = &game->decor_storage[j];
            if (tg->bullet_hit == NT_FX_TOXIC_GAS && tg->life_frames && tg->age_frames >= 10u &&
                tg->age_frames < tg->life_frames && hypotf(tg->x - p->x, tg->y - p->y) <= 28.0f) {
                tg->life_frames = 0u;
            }
        }
        for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
            NtGameProjectile *other;
            if (j == i || !game->projectile_used[j]) continue;
            other = &game->projectile_storage[j];
            if (other->slash || other->area_effect) continue;
            if (!other->hostile && !other->grenade && other->special_kind != NT_SHOT_FLAME) continue;
            if (other->hostile == NT_FOE_SHOT_LASER || other->hostile == NT_FOE_SHOT_SLASH || other->hostile == NT_FOE_SHOT_POPO_SLASH ||
                other->hostile == NT_FOE_SHOT_BIG_DOG_MISSILE) continue; /* ScrapBossMissile is an enemy: hit, never deflected */
            if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                if (other->special_kind == NT_SHOT_FLAME) {
                    /* Flame/Create_0.gml:2 (typ=2) + Slash/Collision_projectile.gml:4: Slash destroys Flame! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (p->special_kind == NT_SHOT_SHANK) {
                    /* Slash/Collision_projectile.gml:4-6: Shank/EnergyShank destroys ALL projectiles (no deflect)! */
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    spawn_weapon_fx(game, NT_FX_DEFLECT, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->grenade || other->hostile == NT_FOE_SHOT_POPO_GRENADE ||
                    other->hostile == NT_FOE_SHOT_CAR || other->hostile == NT_FOE_SHOT_RED_CAR) {
                    other->vx = cosf(ref_rad) * 12.0f;
                    other->vy = -sinf(ref_rad) * 12.0f;
                    other->friction = 0.1f;
                    if (other->hostile == NT_FOE_SHOT_POPO_GRENADE) {
                        other->visual_kind = NT_FOE_SHOT_POPO_GRENADE;
                        other->hostile = 0u;
                        other->lifetime_ticks = 60u;
                    } else if (other->hostile == NT_FOE_SHOT_CAR || other->hostile == NT_FOE_SHOT_RED_CAR) {
                        other->visual_kind = NT_FOE_SHOT_CAR;
                        other->hostile = 0u;
                        other->damage = 20.0f;
                    }
                    other->age_frames = 0u;
                    spawn_weapon_fx(game, NT_FX_DEFLECT, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                } else if (other->hostile == NT_FOE_SHOT_JOCK_ROCKET || other->hostile == NT_FOE_SHOT_POPO_ROCKET || other->hostile == NT_FOE_SHOT_GOLD_ROCKET) {
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = other->x; ex->y = other->y;
                        ex->life_frames = 23u; ex->bullet_hit = other->hostile == NT_FOE_SHOT_POPO_ROCKET ? NT_FX_POPO_EXPLOSION : NT_FX_EXPLOSION;
                    }
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET) {
                    if (!game->debug_map_active)
                        (void)nt_game_spawn_enemy_drop(game, "Guardian",
                            other->x, other->y, nt_rng_next(&game->rng));
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else if (other->hostile == NT_FOE_SHOT_BULLET2 || other->hostile == NT_FOE_SHOT_HORROR_BULLET || other->hostile == NT_FOE_SHOT_MAGGOT ||
                    other->hostile == NT_FOE_SHOT_GUARDIAN_BULLET || other->hostile == NT_FOE_SHOT_THRONE2_BULLET || other->hostile == NT_FOE_SHOT_EXPLO_GUARDIAN_BULLET || other->hostile == NT_FOE_SHOT_TRAP_FIRE) {
                    release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                } else {
                    const float rspd = fmaxf(5.0f, hypotf(other->vx, other->vy) * 1.2f);
                    other->vx = cosf(ref_rad) * rspd;
                    other->vy = -sinf(ref_rad) * rspd;
                    other->visual_kind = other->hostile;
                    other->hostile = 0u;
                    other->damage = other->damage > 0.0f ? other->damage * 2.0f : 6.0f;
                    spawn_weapon_fx(game, NT_FX_DEFLECT, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                }
            }
        }
    }
    for (i = 0; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        NtHandle handle;
        NtGameProjectile *p;
        float nx = 0.0f, ny = 0.0f, old_speed = 0.0f, new_speed = 0.0f, distance = 0.0f;
        const float *extent = NULL;
        unsigned sample = 0u, samples = 0u;
        if (!game->projectile_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->projectile_generations[i];
        p = (NtGameProjectile *)nt_pool_get(&game->projectile_pool, handle);
        if (!p) continue;
        shot.game = game; shot.p = p; shot.i = i;
        if (p->area_effect) {
            if (!update_area_effect(game, p))
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            continue;
        }
        if (p->stuck) {
            /* Bolt/Collision_Wall.gml:11-12 + Alarm_1.gml:2: 1 tick of wall-stick damage, then 30-tick dwell. */
            if (p->age_frames == 0u && !p->hostile) {
                (void)projectile_hit_enemy(game, p);
            }
            if (++p->age_frames >= 30u) {
                const NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                if (!snap.hostile && snap.special_kind == NT_SHOT_TOXIC) {
                    emit_sfx(game, NT_SND_sndToxicBoltGas, NT_SFX_PLAY); /* ToxicBolt/Alarm_0.gml */
                    trigger_projectile_destroy_fx(game, &snap);
                }
            }
            continue;
        }
        p->age_frames++;
        sticky_follow(game, p);
        if (shot_special_kind(&shot)) continue;
        if (p->bolt && !p->hostile && !p->stuck && game->current_area_id == 101) {
            /* scrBoltTrail: in the Oasis a bolt leaves bubbles (40% a tick) instead of its trail. */
            if (nt_rng_bounded(&game->rng, 5u) < 2u)
                spawn_oasis_bubble(game, p->x, p->y);
        } else if (p->bolt && !p->hostile && !p->stuck) {
            /* Bolt/Step_2.gml:2 + scrBoltTrail.gml:17-20: BoltTrail along flight segment. */
            const char *spr = p->proj_sprite_id && p->proj_sprite_id <= NT_PROJ_SPRITE_COUNT ?
                nt_proj_sprite_names[p->proj_sprite_id - 1u] : "";
            const bool ultra = strcmp(spr, "sprUltraBolt") == 0;
            const float yscale = ultra || strcmp(spr, "sprHeavyBolt") == 0 ? 1.2f :
                strcmp(spr, "sprSplinter") == 0 || strcmp(spr, "sprSeeker") == 0 ? 0.8f : 1.0f;
            NtGameShell *trail;
            /* vx = length of the step, vy = image_yscale */
            spawn_weapon_fx(game, NT_FX_BOLT_TRAIL, p->x, p->y, hypotf(p->vx, p->vy), yscale,
                atan2f(-p->vy, p->vx) * 180.0f / NT_PI, (uint16_t)(yscale * 5.0f + 1.0f));
            trail = last_bolt_trail(game, p->x, p->y);
            if (trail) trail->pin_sprite = ultra ? 1u : 0u;
        }
        if (shot_plasma(&shot)) continue;
        if (shot_idpd_grenade(&shot)) continue;
        if (shot_expire(&shot)) continue;
        if (p->hostile == NT_FOE_SHOT_POPO_PLASMA && p->age_frames == 4u) {
            /* PopoPlasma/Other_7.gml:4: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed = 7! */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f) {
                p->vx = (p->vx / spd) * 7.0f;
                p->vy = (p->vy / spd) * 7.0f;
            }
        }
        if (p->hostile == NT_FOE_SHOT_JOCK_ROCKET || p->hostile == NT_FOE_SHOT_GOLD_ROCKET) {
            /* JockRocket/Create_0.gml:12 (maxspeed=5) accelerates while flying. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 5.0f) {
                const float ns = spd + 0.3f > 5.0f ? 5.0f : spd + 0.3f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (shot_big_dog_missile(&shot)) continue;
        if (shot_mom_ball(&shot)) continue;
        if (p->hostile == NT_FOE_SHOT_POPO_ROCKET && p->age_frames >= 5u) {
            /* IDPDRocket/Step_0.gml:4-6: after alarm[1]=5, accelerates +1/tick up to speed 12. */
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f && spd < 12.0f) {
                const float ns = spd + 1.0f > 12.0f ? 12.0f : spd + 1.0f;
                p->vx *= ns / spd;
                p->vy *= ns / spd;
            }
        }
        if (shot_slash(&shot)) continue;
        if (shot_enemy_shell(&shot)) continue;
        if (shot_enemy_flak(&shot)) continue;
        /* sprBigGuardianBulletSpawn (12 ticks) / sprGuardianBulletSpawn (10): x -= hspeed. */
        if ((p->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET && p->age_frames <= 12u) || (p->hostile == NT_FOE_SHOT_THRONE2_BULLET && p->age_frames <= 10u)) {
            p->x -= p->vx;
            p->y -= p->vy;
        }
        if (shot_big_guardian_bullet(&shot)) continue;
        if (shot_throne2_ball(&shot)) continue;
        /* Flare is a Grenade with alarm[0]=30 (Flare/Create_0.gml); it bursts into flames. A special
           grenade whose fuse runs out ends in its own Destroy_0 (gas, clusters, green blasts), the
           same as on impact; the ultra one's fuse is 90. */
        if (!p->hostile && ((p->special_kind == NT_SHOT_FLAME_BALL && p->weapon_id == 52u && p->age_frames >= 30u) ||
                (p->grenade && p->special_kind && p->age_frames >= (p->special_kind == NT_SHOT_ULTRA_GRENADE ? 90u : 60u)))) {
            const NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            trigger_projectile_destroy_fx(game, &snap);
            continue;
        }
        if (p->grenade && p->age_frames >= 60u && !p->special_kind) {
            activate_area_effect(p, false); /* Grenade/Alarm_0 + Destroy; Explosion source data. */
            continue;
        }
        shot.extent = extent;
        {
            const bool gone = shot_scope(&shot);
            extent = shot.extent;
            if (gone) continue;
        }
        nx = p->x + p->vx; ny = p->y + p->vy;
        distance = sqrtf(p->vx * p->vx + p->vy * p->vy);
        samples = (unsigned)ceilf(distance);
        shot.nx = nx;
        shot.ny = ny;
        shot.old_speed = old_speed;
        shot.new_speed = new_speed;
        shot.extent = extent;
        shot.sample = sample;
        shot.samples = samples;
        {
            const bool gone = shot_step(&shot);
            old_speed = shot.old_speed;
            new_speed = shot.new_speed;
            sample = shot.sample;
            samples = shot.samples;
            if (gone) continue;
        }
        shot.distance = distance;
        if (shot_hit_target(&shot)) continue;
        if (shot_flak(&shot)) continue;
        if (shot_bounce_out(&shot)) continue;
    }
    game->ai_ref_valid = 0u; /* the hostile-shot target pick above only lasts for this pass */
}
