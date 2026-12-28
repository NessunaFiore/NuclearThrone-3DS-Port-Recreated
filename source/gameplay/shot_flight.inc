/* What a shot in flight does each tick: its special kind, its walls, its end and what it hits. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static void nuke_steer(NtGame *game, NtGameProjectile *p)
{
    /* objects/Nuke/Step_0.gml:5-17: guided steering via live aim (Touch / C-Stick / CPP). */
    const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
    float spd;
    p->vx += cosf(aim_rad) * 0.5f;
    p->vy -= sinf(aim_rad) * 0.5f;
    spd = hypotf(p->vx, p->vy);
    if (spd > 0.01f) {
        p->vx += (p->vx / spd) * 0.5f;
        p->vy += (p->vy / spd) * 0.5f;
    }
    spd = hypotf(p->vx, p->vy);
    if (spd > 5.0f) {
        p->vx = (p->vx / spd) * 5.0f;
        p->vy = (p->vy / spd) * 5.0f;
    }
    if (spd > 0.01f) { /* Nuke/Step_0.gml:5-9 */
        spawn_weapon_fx(game, NT_FX_SMOKE, p->x - (p->vx / spd) * 6.0f,
            p->y - (p->vy / spd) * 6.0f, 0.0f, 0.0f, 0.0f, 10u);
    }
}

static void seeker_steer(NtGame *game, NtGameProjectile *p)
{
    /* Seeker (Seeker/Create_0.gml:4, Step_0.gml:4-18): steers ONLY toward enemies with clear LOS! */
    float best_x = 0.0f, best_y = 0.0f;
    const bool found = nearest_foe(game, p->x, p->y, 160.0f, true, &best_x, &best_y); /* scrTargetIsVisible */
    if (found) {
        const float boost = nt_game_has_mutation(game, NT_MUT_BOLT_MARROW) ? 1.0f : 0.0f;
        const float accel = 1.0f + boost;
        const float max_spd = 6.0f + boost;
        const float tgt_ang = atan2f(-(best_y - p->y), best_x - p->x);
        float nspd;
        p->vx += cosf(tgt_ang) * accel;
        p->vy -= sinf(tgt_ang) * accel;
        nspd = hypotf(p->vx, p->vy);
        if (nspd > max_spd && nspd > 0.001f) {
            p->vx *= max_spd / nspd;
            p->vy *= max_spd / nspd;
        }
        p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
    }
}

static void bolt_snap_to_enemy(NtGame *game, NtGameProjectile *p)
{
    /* Bolt Marrow (Bolt/Step_0.gml:1-12, Bolt/Create_0.gml:7, Splinter/Create_0.gml:10,
       HeavyBolt/Create_0.gml:2): NEVER rotates (vx,vy)! Only snaps position when < 24 px
       (16 px for HeavyBolt) of nearest live enemy, preserving exact flight direction & angle! */
    const float marrow_dist = (p->damage >= 40.0f) ? 16.0f : 24.0f;
    float best_x = 0.0f, best_y = 0.0f;
    if (nearest_foe(game, p->x, p->y, marrow_dist, false, &best_x, &best_y)) {
        p->x = best_x - p->vx;
        p->y = best_y - p->vy;
    }
}

static bool disc_step(NtGame *game, NtGameProjectile *p, size_t i)
{
    spawn_weapon_fx(game, NT_FX_DISC_TRAIL, p->x, p->y, 0.0f, 0.0f, 0.0f, 8u); /* Disc/Step_0.gml:4 */
    /* Disc (Disc/Step_0.gml:8-15): with Bolt Marrow, nudges 1 px/tick toward enemy within 32 px. */
    if (nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
        float best_x = 0.0f, best_y = 0.0f;
        const bool found = nearest_foe(game, p->x, p->y, 32.0f, false, &best_x, &best_y);
        const float d = found ? hypotf(best_x - p->x, best_y - p->y) : 0.0f;
        if (d > 0.1f) {
            p->x += (best_x - p->x) / d;
            p->y += (best_y - p->y) / d;
        }
    }
    /* Disc/Alarm_0.gml: it turns on its owner once it has been 24 px away, never before (running
       behind it used to set it off at the player's feet). */
    if (!p->walled && p->age_frames >= 4u) {
        const NtEntity *owner = (ai_ref_at(game, p->x, p->y), nt_game_player(game));
        if (!owner || hypotf(owner->x - p->x, owner->y - p->y) > 24.0f) p->walled = 1u;
        game->ai_ref_valid = 0u;
    }
    if (p->walled) {
        if (!game->debug_map_active && hazard_hurt(game, p->x, p->y, 10.0f, 4.0f,
                atan2f(-p->vy, p->vx) * 180.0f / NT_PI, 0u, "Disc")) {
            const NtEntity *pl = nt_game_player(game);
            if (pl && pl->hp <= 0) game->events.flags |= NT_EV_DISC_DEATH;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            return true;
        }
    }
    return false;
}

static void flare_step(NtGame *game, NtGameProjectile *p)
{
    /* Flare/Alarm_1 + Step_0: friction 0.3, and a slow Flame left behind every tick. */
    const float spd = hypotf(p->vx, p->vy);
    const float dir = atan2f(-p->vy, p->vx) + rng_range(&game->rng, -10.0f, 10.0f) * NT_PI / 180.0f;
    const float fs = rng_range(&game->rng, 0.0f, 1.0f);
    NtGameProjectile *cf = NULL;
    const NtHandle fh = nt_pool_alloc(&game->projectile_pool, (void **)&cf);
    if (fh.index != UINT16_MAX && cf) {
        game->projectile_generations[fh.index] = fh.generation;
        memset(cf, 0, sizeof(*cf));
        cf->weapon_id = 50u; cf->proj_sprite_id = 38u; cf->ammo_type = 4u; cf->damage = 2.0f;
        cf->special_kind = NT_SHOT_FLAME; cf->lifetime_ticks = flame_life(game); cf->x = p->x; cf->y = p->y;
        cf->vx = cosf(dir) * fs; cf->vy = -sinf(dir) * fs;
    }
    if (spd > 0.3f) { p->vx *= (spd - 0.3f) / spd; p->vy *= (spd - 0.3f) / spd; }
    else { p->vx *= 0.001f; p->vy *= 0.001f; }
}

static void lightning_ball_step(NtGame *game, NtGameProjectile *p)
{
    /* LightningBall/Step_0.gml: friction 0.025, jitter and random bolts. */
    const float spd = hypotf(p->vx, p->vy);
    if (spd > 0.025f) {
        p->vx *= (spd - 0.025f) / spd;
        p->vy *= (spd - 0.025f) / spd;
    }
    p->x += rng_range(&game->rng, -1.0f, 1.0f);
    p->y += rng_range(&game->rng, -1.0f, 1.0f);
    if (nt_rng_bounded(&game->rng, 4u) == 0u) {
        static const uint8_t mul[6] = {1u, 1u, 1u, 1u, 2u, 3u};
        spawn_lightning(game, p->x, p->y, rng_range(&game->rng, 0.0f, 360.0f),
            5u * mul[nt_rng_bounded(&game->rng, 6u)]);
    }
}

static bool shot_special_kind(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->special_kind == NT_SHOT_HYPER_GRENADE && !p->hostile) {
        if (p->age_frames == 1u) shot_hyper_jump(game, p);
        else if (p->age_frames >= 3u) { /* HyperGrenade/Alarm_1.gml, two ticks after landing */
            const NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            trigger_projectile_destroy_fx(game, &snap);
            return true;
        }
    } else if (p->special_kind == NT_SHOT_NUKE) {
        nuke_steer(game, p);
    } else if (p->special_kind == NT_SHOT_ROCKET) {
        /* Rocket/Create_0.gml: alarm[1]=5 at speed 2, then accel 2 up to 12 (Step_0.gml). */
        const float spd = hypotf(p->vx, p->vy);
        if (p->age_frames >= 5u && spd > 0.0f && spd < 12.0f) {
            const float ns = spd + 2.0f > 12.0f ? 12.0f : spd + 2.0f;
            p->vx *= ns / spd;
            p->vy *= ns / spd;
        }
        spawn_weapon_fx(game, NT_FX_SMOKE, p->x, p->y, 0.0f, 0.0f, 0.0f, 10u); /* Rocket/Step_0.gml:6 */
    } else if (p->special_kind == NT_SHOT_SEEKER && !p->hostile) {
        seeker_steer(game, p);
    } else if (p->bolt && !p->stuck && !p->hostile && nt_game_has_mutation(game, NT_MUT_BOLT_MARROW)) {
        bolt_snap_to_enemy(game, p);
    } else if (p->special_kind == NT_SHOT_FLAME_SHELL && !p->hostile && hypotf(p->vx, p->vy) < 5.0f) {
        release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME); /* FlameShell/Step_0.gml:6 */
        return true;
    } else if (p->special_kind == NT_SHOT_DISC && !p->hostile) {
        if (disc_step(game, p, i)) return true;
    } else if (p->special_kind == NT_SHOT_FLAME) {
        /* Flame/Create_0.gml + Step_0.gml: friction 0.15, and it wavers 3 degrees a tick. */
        const float spd = hypotf(p->vx, p->vy);
        const float left = spd > 0.15f ? spd - 0.15f : 0.0f;
        const float dir = atan2f(-p->vy, p->vx) + rng_range(&game->rng, -3.0f, 3.0f) * NT_PI / 180.0f;
        p->vx = cosf(dir) * left;
        p->vy = -sinf(dir) * left;
    } else if (p->special_kind == NT_SHOT_FLAME_BALL && p->weapon_id == 52u && !p->hostile && p->age_frames >= 6u) {
        flare_step(game, p);
    } else if (p->special_kind == NT_SHOT_LIGHTNING_BALL && !p->hostile) {
        lightning_ball_step(game, p);
    } else if (p->special_kind == NT_SHOT_DEVASTATOR && !p->hostile) {
        /* Devastator/Step_0.gml:1-5: PlasmaImpact(x+orandom(16), y+orandom(16)) + jitter */
        nt_game_spawn_explosion_typed(game,
            p->x + rng_range(&game->rng, -16.0f, 16.0f),
            p->y + rng_range(&game->rng, -16.0f, 16.0f), NT_EXPLO_PLASMA);
        p->x += rng_range(&game->rng, -1.0f, 1.0f);
        p->y += rng_range(&game->rng, -1.0f, 1.0f);
    }
    return false;
}

static bool shot_expire(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->lifetime_ticks && p->age_frames >= p->lifetime_ticks) {
        NtGameProjectile snap = *p;
        /* BloodSlash/Other_7.gml:2: missing with Blood Hammer costs 1 HP! */
        if (snap.special_kind == NT_SHOT_BLOOD_SLASH && !nt_projectile_hit_any(&snap) && !snap.hostile) {
            game->damage_source = "BloodHammer";
            (void)nt_game_damage_player(game, 1.0f, 0.0f);
        }
        release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
        if (snap.reflected) snap.hostile = 0u; /* sent back by a shield: it still ends like itself */
        if (!snap.hostile && (snap.special_kind == NT_SHOT_LIGHTNING_BALL || snap.special_kind == NT_SHOT_FLAK ||
            snap.special_kind == NT_SHOT_SUPER_FLAK || snap.special_kind == NT_SHOT_BLOOD_BALL || snap.special_kind == NT_SHOT_BLOOD_GRENADE ||
            snap.special_kind == NT_SHOT_STICKY_GRENADE || snap.special_kind == NT_SHOT_CLUSTER_GRENADE || snap.special_kind == NT_SHOT_HEAVY_GRENADE)) {
            trigger_projectile_destroy_fx(game, &snap);
        }
        return true;
    }
    return false;
}

static bool shot_scope(NtShot *self)
{
    NtGameProjectile *p = self->p;
    const float *extent = self->extent;
    {
        /* objects/TrapFire/TrapFire.yy:44 + EnemyBullet1: mskEnemyBullet1 is symmetric (3,2,3,2),
           NOT horizontal Bullet1 (7,8,3,2) which clipped TrapFire Left/Right into Trap's own 16x16 Wall! */
        static const float enemy_bullet_mask[4] = { 3.0f, 2.0f, 3.0f, 2.0f };
        /* Rocket has no mask of its own: the 16x6 rectangle of sprRocket (origin 4,4). */
        static const float rocket_mask[4] = { 4.0f, 11.0f, 3.0f, 2.0f };
        extent = p->hostile ? enemy_bullet_mask : p->special_kind == NT_SHOT_ROCKET ? rocket_mask :
            (p->bolt ? nt_special_projectile_mask_extents[0] :
            (p->grenade ? nt_special_projectile_mask_extents[1] :
            (p->plasma ? nt_special_projectile_mask_extents[2] :
                nt_bullet_mask_extents[p->bouncing ? 1 : 0])));
    }
    {
        /* GML turns the mask with image_angle: without this a vertical shot keeps its
           16 px length sideways and hits the walls of a narrow hallway. Quarter turns only. */
        static float turned[4]; /* {left, right, top, bottom}, rebuilt for every shot */
        const float l = extent[0], r = extent[1], t = extent[2], b = extent[3];
        if (fabsf(p->vy) > fabsf(p->vx)) {
            if (p->vy > 0.0f) { turned[0] = b; turned[1] = t; turned[2] = l; turned[3] = r; }
            else { turned[0] = t; turned[1] = b; turned[2] = r; turned[3] = l; }
            extent = turned;
        } else if (p->vx < 0.0f) {
            turned[0] = r; turned[1] = l; turned[2] = t; turned[3] = b;
            extent = turned;
        }
    }
    self->extent = extent;
    return false;
}

static bool shot_bounce(NtShot *self, NtGame *game, NtGameProjectile *p, size_t i, float nx, float ny,
    float *old_speed, float *new_speed, unsigned sample, unsigned samples, bool hit_x, bool hit_y)
{
    if (!hit_x && !hit_y) { p->x = nx; p->y = ny; }
    else if (grenade_is_sticky(p)) { /* Grenade/Collision_Wall.gml, sticky */
        if (hypotf(p->vx, p->vy) > 0.0f) {
            spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
            emit_sfx(game, NT_SND_sndGrenadeStickWall, NT_SFX_PLAY);
        }
        p->vx = p->vy = 0.0f;
        if (p->stick == NT_STICK_NONE) p->stick = NT_STICK_WALL;
    }
    else if (p->one_bounce && p->walled) { /* BouncerBullet/Collision_Wall.gml, second wall */
        spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
        emit_sfx(game, NT_SND_sndHitWall, NT_SFX_PLAY);
        release_projectile(game, i, PROJECTILE_DESTROY_WALL);
        { self->old_speed = *old_speed; self->new_speed = *new_speed; self->sample = sample; self->samples = samples; return true; }
    }
    else {
        if (p->one_bounce) {
            p->walled = 1u;
            emit_sfx(game, NT_SND_sndBouncerBounce, NT_SFX_PLAY);
        }
        if (hit_x) p->vx = -p->vx; else p->x = nx;
        if (hit_y) p->vy = -p->vy; else p->y = ny;
        *old_speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
        *new_speed = p->bouncer ? *old_speed :
            (p->grenade ? *old_speed * 0.6f : *old_speed * 0.8f + p->wallbounce);
        {
            /* Slug/Collision_Wall.gml caps at 18 and loses wallbounce by 0.9; the rest 16 and 0.95. */
            const bool slug = projectile_is_slug(p) && p->proj_sprite_id == 7u && p->damage < 24.0f;
            const float cap = slug ? 18.0f : 16.0f;
            if (*new_speed > cap) *new_speed = cap;
            if (!p->grenade && !p->bouncer) p->wallbounce *= slug ? 0.9f : 0.95f;
        }
        if (*old_speed > 0.0f) {
            p->vx *= *new_speed / *old_speed;
            p->vy *= *new_speed / *old_speed;
        }
        /* Bullet2/Collision_Wall.gml:53 & Grenade/Collision_Wall.gml:20: Dust on wall bounce! */
        spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
    }
    return false;
}

static void hammer_breaks_walls(NtGame *game, NtGameProjectile *p, float nx, float ny, const float *extent,
    unsigned *sample, unsigned samples, const unsigned first, bool *wall)
{
    if (p->slash && p->special_kind == NT_SHOT_ENERGY_HAMMER && !p->hostile) {
        /* EnergyHammerSlash/Collision_Wall.gml: every wall its 48x48 slash touches breaks, on every tick. */
        static const float hammer[4] = {22.0f, 21.0f, 22.0f, 21.0f};
        if (game->debug_map_active != 1u && projectile_wall_at(game, nx, ny, hammer)) {
            if (!p->walled) {
                p->walled = 1u;
                spawn_weapon_fx(game, NT_FX_MELEE_HIT_WALL, nx, ny, 0.0f, 0.0f, p->angle_degrees, 10u);
                emit_sfx(game, NT_SND_sndMeleeWall, NT_SFX_PLAY);
            }
            clear_walls_radius(game, nx, ny, 30.0f, false);
        }
        p->x = nx; p->y = ny;
    } else if (p->slash) {
        /* Slash/Collision_Wall.gml: it is pushed back, never stopped or destroyed. */
        if (!(game->debug_map_active == 1u && !p->hostile) &&
            projectile_wall_at(game, nx, ny, extent)) {
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 2.0f) { p->x += p->vx / spd * 3.0f; p->y += p->vy / spd * 3.0f; }
            if (!p->walled && p->special_kind != NT_SHOT_SHANK) {
                p->walled = 1u;
                spawn_weapon_fx(game, NT_FX_MELEE_HIT_WALL, nx, ny, 0.0f, 0.0f, p->angle_degrees, 10u);
                emit_sfx(game, NT_SND_sndMeleeWall, NT_SFX_PLAY);
            }
        } else { p->x = nx; p->y = ny; }
    } else
    for (*sample = first; *sample <= samples; ++*sample) {
        const float t = (float)*sample / (float)samples;
        if (!(game->debug_map_active == 1u && !p->hostile) && projectile_blocked(game, p,
            p->x + p->vx * t, p->y + p->vy * t, extent)) { *wall = true; break; }
    }
}

static bool shot_hit_wall(NtShot *self, NtGame *game, NtGameProjectile *p, size_t i, float old_speed,
    float new_speed, const float *extent, unsigned sample, unsigned samples, const unsigned first,
    bool wall)
{
    if (wall) {
        const float contact = (float)(sample > 0u && first == 1u ? sample - 1u : 0u) /
            (float)samples;
        p->x += p->vx * contact;
        p->y += p->vy * contact;
        if ((p->hostile == NT_FOE_SHOT_LIL_HUNTER_BOUNCER && !p->walled) || projectile_is_flame(p)) {
            /* move_bounce_solid: Lil Hunter's bouncers bounce once, flames always (speed / 3). */
            const float keep = p->hostile ? 1.0f : 1.0f / 3.0f;
            bool side = projectile_wall_at(game, p->x + p->vx, p->y, extent);
            bool up = projectile_wall_at(game, p->x, p->y + p->vy, extent);
            if (!side && !up) side = up = true;
            p->vx *= side ? -keep : keep;
            p->vy *= up ? -keep : keep;
            if (p->hostile) {
                p->walled = 1u;
                p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
                spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
                emit_sfx(game, NT_SND_sndBouncerBounce, NT_SFX_PLAY);
            }
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (p->bolt && p->wallbreak && !p->hostile) {
            /* UltraBolt/Collision_Wall.gml: breaks the wall ahead and flies on. */
            const float t = (float)sample / (float)samples;
            const float hx = p->x - p->vx * contact + p->vx * t, hy = p->y - p->vy * contact + p->vy * t;
            /* Break under every point of the bolt mask that is in a wall. The game's walls are
               16 px cells broken by centre distance: 12 px always reaches the touched one. */
            float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
            static const float thin[4] = {1.0f, 0.0f, 1.0f, 0.0f};
            const unsigned n = bolt_mask_points(hx, hy, bolt_angle(p), false, px, py);
            unsigned k;
            for (k = 0u; k < n; ++k)
                if (projectile_wall_at(game, px[k], py[k], thin)) clear_walls_box(game, px[k], py[k], 12.0f);
            if (!projectile_blocked(game, p, hx, hy, extent)) {
                --p->wallbreak;
                p->x = hx; p->y = hy;
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
        }
        if (p->bolt) {
            /* Bolt/Collision_Wall.gml:8-12: Dust, speed=0, keep impact angle_degrees, alarm[0]=30, alarm[1]=1. */
            if (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f)
                p->angle_degrees = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
            spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
            p->vx = p->vy = 0.0f;
            p->stuck = 1u;
            p->age_frames = 0u;
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (p->plasma) {
            if (p->special_kind == NT_SHOT_PLASMA_HUGE || p->special_kind == NT_SHOT_PLASMA_BIG) {
                NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_WALL);
                trigger_projectile_destroy_fx(game, &snap);
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            p->visual_scale -= 0.1f; /* PlasmaBall/Collision_Wall.gml */
            spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
            emit_sfx(game, NT_SND_sndHitWall, NT_SFX_HIT);
            if (p->visual_scale <= 0.5f) {
                plasma_end_sound(game, p);
                activate_area_effect(p, true); /* PlasmaBall/Destroy -> PlasmaImpact. */
                { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
            }
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (p->hostile == NT_FOE_SHOT_MAGGOT) {
            (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                game->rng.state ^ p->age_frames);
        } else if (p->hostile == NT_FOE_SHOT_FLAK) {
            unsigned s;
            for (s = 0; s < 16u; ++s)
                (void)queue_hostile_projectile(game, p->x, p->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 8.0f, 12.0f), 2.0f, NT_FOE_SHOT_BULLET3);
        } else if (p->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET) {
            big_guardian_burst(game, p->x, p->y);
        } else if (p->hostile == NT_FOE_SHOT_JOCK_ROCKET || p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_POPO_ROCKET ||
            p->hostile == NT_FOE_SHOT_GOLD_ROCKET || p->hostile == NT_FOE_SHOT_RED_CAR) {
            /* JockRocket (12), CarThrow (17), IDPDRocket (23): explode & destroy terrain! */
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = p->x; ex->y = p->y;
                ex->life_frames = 23u;
                ex->bullet_hit = p->hostile == NT_FOE_SHOT_POPO_ROCKET ? NT_FX_POPO_EXPLOSION : NT_FX_EXPLOSION;
            }
            clear_walls_radius(game, p->x, p->y, 28.0f, p->hostile != NT_FOE_SHOT_POPO_ROCKET);
            if (p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_RED_CAR)
                spawn_ground_flames(game, p->x, p->y, 6u); /* CarThrow/Destroy_0.gml */
        }
        if (p->special_kind == NT_SHOT_ROCKET || p->special_kind == NT_SHOT_NUKE || p->special_kind == NT_SHOT_CLUSTER_GRENADE ||
            p->special_kind == NT_SHOT_TOXIC || p->special_kind == NT_SHOT_FLAME_BALL || p->special_kind == NT_SHOT_BLOOD_BALL ||
            p->special_kind == NT_SHOT_BLOOD_GRENADE || p->special_kind == NT_SHOT_FLAK || p->special_kind == NT_SHOT_SUPER_FLAK ||
            p->special_kind == NT_SHOT_LIGHTNING_BALL || p->special_kind == NT_SHOT_HEAVY_GRENADE) {
            NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_WALL);
            trigger_projectile_destroy_fx(game, &snap);
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (p->flak) {
            const float fx = p->x, fy = p->y;
            const uint8_t ft = p->flak;
            release_projectile(game, i, PROJECTILE_DESTROY_WALL);
            spawn_flak_burst(game, fx, fy, ft);
            { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
        }
        if (!p->hostile) spawn_weapon_fx(game, NT_FX_DUST, p->x, p->y, 0.0f, 0.0f, 0.0f, 12u);
        release_projectile(game, i, PROJECTILE_DESTROY_WALL);
        { self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples; return true; }
    }
    return false;
}

static bool shot_step(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    float nx = self->nx;
    float ny = self->ny;
    float old_speed = self->old_speed;
    float new_speed = self->new_speed;
    const float *extent = self->extent;
    unsigned sample = self->sample;
    unsigned samples = self->samples;
    if (!samples) samples = 1u;
    /* A bullet is longer than the mutant is wide, so against a wall it is born touching it. GML
       only tests where the step ends (a shot leaving the wall flies); the port's sweep would
       kill it at once. So a shot that starts inside a wall tests the end of its step only. */
    const unsigned first = !p->hostile && !p->slash &&
        projectile_blocked(game, p, p->x, p->y, extent) ? samples : 1u;
        /* Slug/HeavySlug/HyperSlug Collision_Wall: move_bounce_solid, like the shells. */
        if (p->bouncing || p->grenade || projectile_is_slug(p)) {
        bool hit_x = false, hit_y = false;
        for (sample = first; sample <= samples; ++sample) {
            const float t = (float)sample / (float)samples;
            if (!(game->debug_map_active == 1u && !p->hostile) &&
                projectile_wall_at(game, p->x + p->vx * t, p->y, extent)) { hit_x = true; break; }
        }
        for (sample = first; sample <= samples; ++sample) {
            const float t = (float)sample / (float)samples;
            const float sx = hit_x ? p->x : nx;
            if (!(game->debug_map_active == 1u && !p->hostile) &&
                projectile_wall_at(game, sx, p->y + p->vy * t, extent)) { hit_y = true; break; }
        }
        /* A corner met diagonally: neither axis alone touches it, but the destination is inside. */
        if (!hit_x && !hit_y && !(game->debug_map_active == 1u && !p->hostile) &&
            projectile_wall_at(game, nx, ny, extent)) hit_x = hit_y = true;
        if (shot_bounce(self, game, p, i, nx, ny, &old_speed, &new_speed, sample, samples, hit_x,
            hit_y)) return true;
    } else {
        bool wall = false;
        hammer_breaks_walls(game, p, nx, ny, extent, &sample, samples, first, &wall);
        if (shot_hit_wall(self, game, p, i, old_speed, new_speed, extent, sample, samples, first,
            wall)) return true;
        if (!p->slash) { p->x = nx; p->y = ny; }
    }
    self->old_speed = old_speed; self->new_speed = new_speed; self->sample = sample; self->samples = samples;
    return false;
}

/* A hostile shot reached the player. */
static bool shot_hit_player(NtGame *game, NtGameProjectile *p, size_t i, const bool use_dummy,
    const float tx, const float ty, bool hit_target)
{
    if (hit_target) {
        if (p->hostile == NT_FOE_SHOT_MAGGOT) {
            (void)nt_game_spawn_enemy(game, "Maggot", p->x, p->y,
                game->rng.state ^ p->age_frames);
        } else if (p->hostile == NT_FOE_SHOT_JOCK_ROCKET || p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_POPO_ROCKET ||
            p->hostile == NT_FOE_SHOT_GOLD_ROCKET || p->hostile == NT_FOE_SHOT_RED_CAR) {
            /* CarThrow (17), JockRocket (12), IDPDRocket (23): explode on hit! */
            if (use_dummy) {
                int k, count = (p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_RED_CAR) ? 4 : 1;
                for (k = 0; k < count; ++k) {
                    NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    if (ex) {
                        memset(ex, 0, sizeof(*ex));
                        ex->x = p->x + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                        ex->y = p->y + (count > 1 ? rng_range(&game->rng, -3.0f, 3.0f) : 0.0f);
                        ex->life_frames = 23u;
                        ex->bullet_hit = p->hostile == NT_FOE_SHOT_POPO_ROCKET ? NT_FX_POPO_EXPLOSION : NT_FX_EXPLOSION;
                    }
                }
            } else {
                nt_game_spawn_explosion(game, p->x, p->y, 32.0f, 5.0f, p->hostile == NT_FOE_SHOT_POPO_ROCKET ? 2u : 0u);
                if (p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_RED_CAR) {
                    int k;
                    for (k = 0; k < 3; ++k) {
                        NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                        if (ex) {
                            memset(ex, 0, sizeof(*ex));
                            ex->x = p->x + rng_range(&game->rng, -3.0f, 3.0f);
                            ex->y = p->y + rng_range(&game->rng, -3.0f, 3.0f);
                            ex->life_frames = 23u;
                            ex->bullet_hit = NT_FX_EXPLOSION;
                        }
                    }
                }
            }
            if (p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_RED_CAR)
                spawn_ground_flames(game, p->x, p->y, 6u); /* CarThrow/Destroy_0.gml */
        } else if (p->hostile == NT_FOE_SHOT_POPO_GRENADE) {
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = p->x; ex->y = p->y;
                ex->life_frames = 20u;
                ex->bullet_hit = NT_FX_POPO_EXPLOSION; /* PopoExplosion */
            }
        } else if (p->hostile == NT_FOE_SHOT_FLAK) {
            unsigned s;
            for (s = 0; s < 16u; ++s)
                (void)queue_hostile_projectile(game, p->x, p->y,
                    rng_range(&game->rng, 0.0f, 360.0f),
                    rng_range(&game->rng, 8.0f, 12.0f), 2.0f, NT_FOE_SHOT_BULLET3);
        } else if (p->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET) {
            big_guardian_burst(game, p->x, p->y);
        } else if (!use_dummy && p->reflected && p->grenade) {
            NtGameProjectile snap = *p;
            snap.hostile = 0u;
            (void)nt_game_damage_player(game, p->damage, atan2f(-(ty - p->y), tx - p->x) * 180.0f / NT_PI);
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            trigger_projectile_destroy_fx(game, &snap);
            return true;
        } else if (!use_dummy) {
            game->damage_source = p->source;
            (void)nt_game_damage_player(game, p->damage,
                atan2f(-(ty - p->y), tx - p->x) * 180.0f / NT_PI);
        }
        release_projectile(game, i, PROJECTILE_DESTROY_HIT);
        return true;
    }
    return false;
}

static bool shot_hit_other_team(NtGame *game, NtGameProjectile *p, size_t i)
{
    {
        const bool popo_proj = is_idpd_projectile(p->hostile);
        size_t ei;
        bool hit_other = false;
        for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
            NtGameEnemy *target = &game->enemy_storage[ei];
            NtEntity *te;
            bool can_hit;
            if (!game->enemy_used[ei] || !target->active || target->dead || !target->source) continue;
            can_hit = target->is_prop ||
                (popo_proj ? !is_idpd_enemy(target->source->name) : is_idpd_enemy(target->source->name));
            if (!can_hit) continue;
            te = nt_entity_get(&game->entities, target->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            if (p->x >= te->x - target->mask_left && p->x <= te->x + target->mask_right &&
                p->y >= te->y - target->mask_top && p->y <= te->y + target->mask_bottom) {
                (void)nt_game_damage_enemy(game, target->entity, p->damage > 0.0f ? p->damage : 1.0f,
                    p->knockback, atan2f(-p->vy, p->vx) * 180.0f / NT_PI);
                hit_other = true;
                break;
            }
        }
        if (hit_other) {
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            return true;
        }
    }
    return false;
}

static void shot_hit_boss(NtGame *game, NtGameProjectile *p, bool *hit_any)
{
    if (!*hit_any) {
        size_t bi;
        const float prad = p->slash ? 14.0f : (p->plasma ? 8.0f : 3.0f);
        for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
            const NtGameBoss *bs = &game->boss_storage[bi];
            if (!game->boss_used[bi] || !bs->active || bs->dead) continue;
            if (bs->z < -24.0f) continue; /* LilHunterFly airborne: untargetable while high in air */
            /* scr_can_hit(other, true): a slash cannot land while nexthurt is running (6 ticks);
               BanditBoss/Other_10.gml:8 zeroes nexthurt while it charges. */
            if ((p->slash || projectile_is_flame(p)) && bs->hurt_ticks && !(bs->boss_id == NT_BOSS_BANDIT && bs->charge != 0)) continue;
            if (boss_point_in_hitbox(bs, p->x, p->y, prad)) {
                const float dmg = p->plasma ? floorf(p->damage * plasma_scale(game, p) + 0.001f) :
                    p->damage > 0.0f ? p->damage : 3.0f;
                if (nt_game_damage_boss(game, bi, dmg)) {
                    *hit_any = true;
                    if (!p->slash) break;
                }
            }
        }
    }
}

static void shot_hit_missile(NtGame *game, NtGameProjectile *p, bool *hit_any)
{
    if (!*hit_any) {
        /* Shootable ScrapBossMissile (hostile == NT_FOE_SHOT_BIG_DOG_MISSILE, 22 HP in knockback): explodes & damages Big Dog! */
        size_t mi;
        for (mi = 0u; mi < NT_GAME_PROJECTILE_CAPACITY; ++mi) {
            NtGameProjectile *mp = &game->projectile_storage[mi];
            if (!game->projectile_used[mi] || mp->hostile != NT_FOE_SHOT_BIG_DOG_MISSILE) continue;
            /* scr_can_hit: no slash for 6 ticks after a hit (lifetime = hit tick + 50). */
            if ((p->slash || projectile_is_flame(p)) && mp->lifetime_ticks > mp->age_frames + 44u) continue;
            if (hypotf(mp->x - p->x, mp->y - p->y) <= (p->slash ? 18.0f : 10.0f)) {
                const float dmg = p->damage > 0.0f ? p->damage : 3.0f;
                mp->knockback -= dmg;
                mp->lifetime_ticks = (uint16_t)(mp->age_frames + 50u);
                emit_sfx(game, NT_SND_sndHitMetal, NT_SFX_PLAY);
                *hit_any = true;
                if (mp->knockback <= 0.0f) {
                    const float mx = mp->x, my = mp->y;
                    release_projectile(game, mi, PROJECTILE_DESTROY_HIT);
                    nt_game_spawn_explosion_typed(game, mx, my, NT_EXPLO_NORMAL);
                }
                if (!p->slash) break;
            }
        }
    }
}

static bool shot_hit_target(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    float distance = self->distance;
    if (p->hostile) {
        const NtEntity *player = (ai_ref_at(game, p->x, p->y), nt_game_player(game)); /* the nearest player */
        const float hit_rad = (p->hostile == NT_FOE_SHOT_CAR || p->hostile == NT_FOE_SHOT_RED_CAR) ? 11.0f : ((p->hostile == NT_FOE_SHOT_JOCK_ROCKET || p->hostile == NT_FOE_SHOT_POPO_ROCKET || p->hostile == NT_FOE_SHOT_GOLD_ROCKET) ? 10.0f : 8.0f);
        const bool use_dummy = (game->debug_map_active && game->debug_dummy_x > 1.0f);
        const float tx = use_dummy ? game->debug_dummy_x : (player ? player->x : 0.0f);
        const float ty = use_dummy ? game->debug_dummy_y : (player ? player->y : 0.0f);
        bool hit_target = false;
        if (use_dummy || player) {
            /* Check both endpoint and midpoint along step so fast projectiles (CarThrow spd 12) never tunnel. */
            const float mx = p->x - p->vx * 0.5f;
            const float my = p->y - p->vy * 0.5f;
            hit_target = (hypotf(tx - p->x, ty - p->y) <= hit_rad) ||
                         (hypotf(tx - mx, ty - my) <= hit_rad);
        }
        /* Co-op: the shield that counts is the one of the player this shot is about to hit. */
        const bool hits_partner = game->active_player_count > 1u && !game->partner_in_turn &&
            player == nt_entity_get_const(&game->entities, game->partner.player);
        if (hit_target && !use_dummy && (hits_partner ? game->partner.state : game->players[0]).shield_active &&
            shield_blocks(game, i))
            return true;
        if (shot_hit_player(game, p, i, use_dummy, tx, ty, hit_target)) return true;
        /* GML team rules: props (team=0) damaged by all; IDPD (team=3) & normal enemies (team=1) damage each other! */
        if (shot_hit_other_team(game, p, i)) return true;
    } else {
        if (grenade_is_sticky(p)) { /* Grenade/Collision_hitme.gml, sticky: no damage, it only glues itself */
            const bool moving = fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f;
            if (p->stick != NT_STICK_ENEMY && p->stick != NT_STICK_BOSS && grenade_touch(game, p, true)) {
                p->vx = p->vy = 0.0f;
                if (moving) emit_sfx(game, NT_SND_sndGrenadeStickWall, NT_SFX_PLAY);
            }
            return false;
        }
        /* Sweep fast player projectiles across midpoint + endpoint so they never tunnel! */
        bool hit_any = false;
        if (distance > 8.0f && !p->slash) {
            const float end_x = p->x, end_y = p->y;
            p->x = end_x - p->vx * 0.5f;
            p->y = end_y - p->vy * 0.5f;
            hit_any = projectile_hit_enemy(game, p);
            if (!hit_any) { p->x = end_x; p->y = end_y; hit_any = projectile_hit_enemy(game, p); }
        } else {
            hit_any = projectile_hit_enemy(game, p);
        }
        shot_hit_boss(game, p, &hit_any);
        shot_hit_missile(game, p, &hit_any);
        if (hit_any) {
        if (projectile_is_flame(p)) { /* Flame/Collision_hitme.gml: it burns on, slower */
            p->vx *= 0.8f;
            p->vy *= 0.8f;
            return true;
        }
        if (p->plasma) {
            p->visual_scale -= 0.1f; /* scr_projectile_generic_plasma_hit (scr_hit.gml:139-145) */
            spawn_weapon_fx(game, NT_FX_SMOKE, p->x, p->y, 0.0f, 0.0f, 0.0f, 14u);
            p->x -= p->vx;
            p->y -= p->vy;
            /* PlasmaBall/Step_0.gml destroys at 0.5, PlasmaBig and PlasmaHuge at 0.4. */
            if (plasma_scale(game, p) > (p->special_kind == NT_SHOT_PLASMA_BIG || p->special_kind == NT_SHOT_PLASMA_HUGE ? 0.401f : 0.501f))
                return true;
            if (p->special_kind == NT_SHOT_PLASMA_HUGE || p->special_kind == NT_SHOT_PLASMA_BIG) {
                NtGameProjectile snap = *p;
                release_projectile(game, i, PROJECTILE_DESTROY_HIT);
                trigger_projectile_destroy_fx(game, &snap);
                return true;
            }
            plasma_end_sound(game, p);
            activate_area_effect(p, true);
            return true;
        }
        if (p->special_kind == NT_SHOT_ROCKET || p->special_kind == NT_SHOT_NUKE || p->special_kind == NT_SHOT_CLUSTER_GRENADE ||
            (p->special_kind == NT_SHOT_TOXIC && !p->bolt) || p->special_kind == NT_SHOT_FLAME_BALL || p->special_kind == NT_SHOT_BLOOD_BALL ||
            p->special_kind == NT_SHOT_BLOOD_GRENADE || p->special_kind == NT_SHOT_FLAK || p->special_kind == NT_SHOT_SUPER_FLAK ||
            p->special_kind == NT_SHOT_LIGHTNING_BALL || p->special_kind == NT_SHOT_HEAVY_GRENADE || p->special_kind == NT_SHOT_HYPER_GRENADE) {
            NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            trigger_projectile_destroy_fx(game, &snap);
            return true;
        }
        if (p->special_kind == NT_SHOT_BLOOD_SLASH) {
            /* BloodSlash/Collision_hitme.gml:10: spawns MeatExplosion (dmg=4, clears enemy proj)! */
            nt_game_spawn_explosion_typed(game, p->x, p->y, NT_EXPLO_MEAT);
            return true;
        }
        if (p->flak) {
            const float fx = p->x, fy = p->y;
            const uint8_t ft = p->flak;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            spawn_flak_burst(game, fx, fy, ft);
            return true;
        }
        if (p->grenade) {
            activate_area_effect(p, false);
            return true;
        }
        if (p->bolt && nt_projectile_hit_any(p)) {
            /* High-HP target pins a BoltStick at the enemy; low-HP target pierced. */
            size_t target_index;
            for (target_index = 0; target_index < NT_GAME_ENEMY_CAPACITY; ++target_index)
                if (nt_projectile_has_hit(p, target_index)) break;
            if (target_index < NT_GAME_ENEMY_CAPACITY && game->enemy_used[target_index]) {
                const NtGameEnemy *target = &game->enemy_storage[target_index];
                const NtEntity *target_entity = nt_entity_get_const(&game->entities, target->entity);
                if (target_entity && target_entity->hp > 0) {
                    p->x = target_entity->x;
                    p->y = target_entity->y;
                }
            }
        }
        {
            const NtGameProjectile snap = *p;
            release_projectile(game, i, PROJECTILE_DESTROY_HIT);
            if (snap.bolt && snap.special_kind == NT_SHOT_TOXIC) trigger_projectile_destroy_fx(game, &snap); /* ToxicBolt */
        }
        return true;
        }
    }
    return false;
}
