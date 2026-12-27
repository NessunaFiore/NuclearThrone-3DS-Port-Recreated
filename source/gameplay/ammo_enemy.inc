/* Shots only enemies and bosses fire. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static bool shot_idpd_grenade(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_POPO_GRENADE || p->visual_kind == NT_FOE_SHOT_POPO_GRENADE) {
        /* PopoNade (hostile OR melee-batted by player!): slows down after 10 ticks and explodes on fuse. */
        if (p->age_frames >= 10u) {
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.3f) { p->vx *= (spd - 0.3f) / spd; p->vy *= (spd - 0.3f) / spd; }
            else p->vx = p->vy = 0.0f;
        }
        if (p->age_frames >= p->lifetime_ticks) {
            /* PopoNade/Destroy_0.gml:1 -> PopoExplosion (blue, 8 dmg; batted damages ALL enemies including IDPD!). */
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            const bool player_batted = (p->hostile == 0u);
            size_t ei;
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = p->x; ex->y = p->y;
                ex->life_frames = 22u;
                ex->bullet_hit = NT_FX_POPO_EXPLOSION; /* PopoExplosion */
            }
            { /* PopoExplosion/Create_0.gml: a ring of 20 dust and 10 puffs of smoke */
                unsigned k;
                for (k = 0u; k < 30u; ++k) {
                    NtGameShell *fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    const bool ring = k < 20u;
                    const float deg = ring ? (float)k * 18.0f : (float)k * 137.0f;
                    const float spd = ring ? 6.0f : 1.0f + (float)(k % 3u);
                    if (!fx) break;
                    memset(fx, 0, sizeof(*fx));
                    fx->x = p->x; fx->y = p->y;
                    fx->vx = cosf(deg * NT_PI / 180.0f) * spd;
                    fx->vy = -sinf(deg * NT_PI / 180.0f) * spd;
                    fx->life_frames = 12u;
                    fx->bullet_hit = ring ? NT_FX_DUST : NT_FX_SMOKE; /* Dust : Smoke */
                }
            }
            /* PopoExplosion/Collision_Wall.gml: IDPD grenades destroy terrain (Explosion/Create_0.gml:36: no Scorch)! */
            clear_walls_radius(game, p->x, p->y, 28.0f, false);
            if (!game->debug_map_active)
                (void)hazard_hurt(game, p->x, p->y, 32.0f, 8.0f, NAN, 0u, "PopoExplosion");
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
                if (!player_batted && is_idpd_enemy(en->source->name)) continue; /* Unbatted: IDPD immune! */
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 36.0f)
                    (void)nt_game_damage_enemy(game, en->entity, player_batted ? 16.0f : 8.0f, 6.0f,
                        atan2f(-(ee->y - p->y), ee->x - p->x) * 180.0f / NT_PI);
            }
            for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
                const NtGameBoss *bs = &game->boss_storage[ei];
                if (!game->boss_used[ei] || !bs->active || bs->dead || bs->z < -24.0f) continue;
                if (boss_point_in_hitbox(bs, p->x, p->y, 36.0f))
                    (void)nt_game_damage_boss(game, ei, player_batted ? 16.0f : 8.0f);
            }
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_big_dog_missile(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_BIG_DOG_MISSILE) {
        /* ScrapBossMissile: Other_10, Alarm_0 (loops), Collision_Wall, Destroy_0. */
        const NtEntity *pl_m = nt_game_player(game);
        const bool hurt = p->lifetime_ticks && p->lifetime_ticks > p->age_frames + 45u;
        float spd;
        if (pl_m && !hurt) {
            const float mdir = atan2f(-(pl_m->y - p->y), pl_m->x - p->x);
            p->vx += cosf(mdir) * 0.1f;
            p->vy -= sinf(mdir) * 0.1f;
        }
        spd = hypotf(p->vx, p->vy);
        if (spd > 0.01f) { p->vx = (p->vx / spd) * 2.0f; p->vy = (p->vy / spd) * 2.0f; }
        /* sprScrapBossMissileIdle mask: x -8..7, y -4..3 (not the player's mask). */
        if (projectile_wall_at(game, p->x + p->vx, p->y, nt_bigdog_missile_extent)) {
            p->vx = -p->vx; p->knockback -= 3.0f;
            p->lifetime_ticks = (uint16_t)(p->age_frames + 50u);
        }
        if (projectile_wall_at(game, p->x, p->y + p->vy, nt_bigdog_missile_extent)) {
            p->vy = -p->vy; p->knockback -= 3.0f;
            p->lifetime_ticks = (uint16_t)(p->age_frames + 50u);
        }
        p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
        if (nt_rng_bounded(&game->rng, 4u) == 0u) {
            NtGameShell *smoke = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (smoke) {
                memset(smoke, 0, sizeof(*smoke));
                smoke->x = p->x; smoke->y = p->y;
                smoke->life_frames = 12u;
                smoke->bullet_hit = NT_FX_DUST;
            }
        }
        if (game->want_boss_loops > 0u) {
            const unsigned period = game->want_boss_loops < 11u ? 12u - game->want_boss_loops : 1u;
            if (p->age_frames % period == 0u)
                (void)queue_hostile_projectile(game, p->x, p->y, p->angle_degrees, 4.0f, 3.0f, NT_FOE_SHOT_BULLET1);
        }
        if (p->knockback <= 0.0f || (p->lifetime_ticks && p->age_frames + 1u >= p->lifetime_ticks)) {
            const float mx = p->x, my = p->y;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
            (void)nt_game_spawn_enemy_drop(game, "Bandit", mx, my, nt_rng_next(&game->rng));
            return true;
        }
    }
    return false;
}

static bool shot_mom_ball(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_MOM_BALL) { /* MomProjectile: gas trail, 25 clouds when it dies */
        const bool hit = !game->debug_map_active && hazard_hurt(game, p->x + p->vx, p->y + p->vy, 14.0f, 5.0f,
            atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 0u, "FrogQueen");
        spawn_toxic_gas(game, p->x + rng_range(&game->rng, -2.0f, 2.0f), p->y, 1u);
        if (hit || blocked(game, p->x + p->vx, p->y + p->vy)) {
            const float mx = p->x, my = p->y;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            clear_walls_box(game, mx, my, 32.0f);
            spawn_toxic_gas(game, mx, my, 25u);
            return true;
        }
    }
    return false;
}

static bool shot_enemy_shell(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_BULLET3 || p->visual_kind == NT_FOE_SHOT_BULLET3) {
        /* EnemyBullet3/Create_0.gml:4: friction = 0.6; fades out when slow! */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.6f) {
            p->vx *= (spd - 0.6f) / spd;
            p->vy *= (spd - 0.6f) / spd;
        } else {
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
        if (spd < 1.5f) {
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_enemy_flak(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_FLAK) {
        /* EnemyFlak (BuffGator): friction 0.4; bursts into 16 EnemyBullet3 when slow! */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.4f) { p->vx *= (spd - 0.4f) / spd; p->vy *= (spd - 0.4f) / spd; }
        else {
            unsigned s;
            for (s = 0; s < 16u; ++s)
                (void)queue_hostile_projectile(game, p->x, p->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 8.0f, 12.0f), 2.0f, NT_FOE_SHOT_BULLET3);
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            return true;
        }
    }
    return false;
}

static bool shot_big_guardian_bullet(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET) { /* friction 0.1 after the spawn anim; dies when it stops */
        if (p->age_frames > 12u) {
            const float s = hypotf(p->vx, p->vy);
            if (s <= 0.1f) {
                big_guardian_burst(game, p->x, p->y);
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                return true;
            }
            p->vx *= (s - 0.1f) / s;
            p->vy *= (s - 0.1f) / s;
        }
    }
    return false;
}

static bool shot_throne2_ball(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->hostile == NT_FOE_SHOT_THRONE2_BALL) { /* Throne2Ball/Step_0; wallbounce = timeout, angle_degrees = aim */
        const float s = hypotf(p->vx, p->vy);
        if (s > 0.25f) {
            p->vx *= (s - 0.25f) / s;
            p->vy *= (s - 0.25f) / s;
            if (blocked(game, p->x + p->vx, p->y + p->vy)) p->vx = p->vy = 0.0f;
        } else {
            const NtEntity *pl31 = nt_game_player(game);
            p->vx = p->vy = 0.0f;
            p->wallbounce += 1.0f;
            if (p->wallbounce > 40.0f + 10.0f * (float)game->want_boss_loops) {
                clear_walls_box(game, p->x, p->y, 32.0f); /* Throne2Ball/Destroy_0: PortalClear */
                nt_game_add_screenshake(game, 5.0f);
                (void)nt_game_spawn_enemy_drop(game, "Bandit", p->x, p->y, nt_rng_next(&game->rng));
                release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                return true;
            }
            if (p->wallbounce > 15.0f) {
                if (p->wallbounce < 17.0f) emit_sfx(game, NT_SND_sndNothing2Beam, NT_SFX_PLAY);
                (void)queue_hostile_projectile(game, p->x, p->y, p->knockback, 10.0f, 2.0f, NT_FOE_SHOT_HORROR_BULLET);
            } else if (pl31) {
                p->knockback = atan2f(-(pl31->y - p->y), pl31->x - p->x) * 180.0f / NT_PI +
                    rng_range(&game->rng, -30.0f, 30.0f);
                spawn_beam_charge_particle(game, p->x, p->y);
            }
        }
    }
    return false;
}
