/* Plasma, lasers and lightning. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* GML image_xscale of a plasma shot: the port draws Big/Huge with a larger visual_scale (1.4 / 1.8)
   on a smaller sprite; Laser Brain makes the ball bigger (PlasmaBall/Create_0.gml: +0.2). */
static float plasma_scale(const NtGame *game, const NtGameProjectile *p)
{
    const float drawn = p->special_kind == NT_SHOT_PLASMA_HUGE ? 0.8f : p->special_kind == NT_SHOT_PLASMA_BIG ? 0.4f : 0.0f;
    return p->visual_scale - drawn + (nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 0.2f : 0.0f);
}

static bool shot_plasma(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    if (p->plasma && !p->hostile) {
        /* PlasmaBall/Other_7.gml:1-3: after 2-frame spawn anim (image_speed=0.5 -> 4 ticks), speed jumps 2 -> 7! */
        if (p->age_frames == 4u) {
            const float spd = hypotf(p->vx, p->vy);
            if (spd > 0.0f) {
                p->vx = (p->vx / spd) * 7.0f;
                p->vy = (p->vy / spd) * 7.0f;
            }
        }
        /* PlasmaBall/Step_0.gml:10-11: PlasmaTrail every ~2 ticks. */
        if ((p->age_frames & 1u) == 0u) {
            spawn_weapon_fx(game, NT_FX_PLASMA_TRAIL,
                p->x + rng_range(&game->rng, -4.0f, 4.0f),
                p->y + rng_range(&game->rng, -4.0f, 4.0f),
                0.0f, 0.0f, 0.0f, 10u);
        }
    }
    return false;
}

static void spawn_lightning(NtGame *game, float x, float y, float dir, unsigned length)
{
    spawn_bolt(game, x, y, dir, length, false);
}

/* The boss a beam from a to b touches, or -1. Bosses are hitme like any enemy. */
static int beam_boss(const NtGame *game, float ax, float ay, float bx, float by, float pad)
{
    const float len = hypotf(bx - ax, by - ay);
    const unsigned n = (unsigned)(len / 4.0f) + 1u;
    size_t i;
    unsigned s;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        for (s = 0u; s <= n; ++s) {
            const float t = (float)s / (float)n;
            if (boss_point_in_hitbox(b, ax + (bx - ax) * t, ay + (by - ay) * t, pad))
                return (int)i;
        }
    }
    return -1;
}

/* Laser/Alarm_0.gml: 2 px steps until an enemy (after 32 px), a wall or 320 px. */
static void spawn_beam(NtGame *game, float x, float y, float angle, bool hostile)
{
    const float dx = cosf(angle * NT_PI / 180.0f), dy = -sinf(angle * NT_PI / 180.0f);
    /* EnemyLaser: image_yscale 1.25, no Laser Brain. */
    const uint8_t life = !hostile && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 7u : 5u;
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    float px = x, py = y;
    unsigned steps = 0u;
    size_t i, slot = 0u;
    bool stop = false;
    while (!stop) {
        px += dx * 2.0f; py += dy * 2.0f; ++steps;
        if (hostile) {
            if (steps > 16u && pl && hypotf(pl->x - px, pl->y - py) < 8.0f) stop = true;
        } else if (steps > 16u && beam_boss(game, px, py, px, py, 1.0f) >= 0)
            stop = true;
        else if (steps > 16u)
            for (i = 0u; i < NT_GAME_ENEMY_CAPACITY && !stop; ++i) {
                const NtGameEnemy *en = &game->enemy_storage[i];
                const NtEntity *te;
                if (!game->enemy_used[i] || !en->active || en->dead) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (te && te->state == NT_ENTITY_ALIVE &&
                    segment_hits_enemy(en, te, px, py, px, py, 1.0f)) stop = true;
            }
        if (steps > 160u || (game->debug_map_active != 1u &&
            projectile_wall_at(game, px, py, nt_bullet_mask_extents[0]))) stop = true;
    }
    for (i = 0u; i < NT_GAME_LASER_CAPACITY; ++i)
        if (!game->lasers[i].life) { slot = i; break; }
    game->lasers[slot].x = x; game->lasers[slot].y = y; game->lasers[slot].angle = angle;
    game->lasers[slot].len = hypotf(px - x, py - y);
    game->lasers[slot].life = game->lasers[slot].total = life;
    game->lasers[slot].hostile = hostile ? 1u : 0u;
    spawn_weapon_fx(game, NT_FX_SMOKE, px, py, 0.0f, 0.0f, 0.0f, 10u);
}

static void spawn_laser(NtGame *game, float x, float y, float angle)
{
    spawn_beam(game, x, y, angle, false);
}

typedef struct { float ax, ay, bx, by, damage; const char *cause; } BeamHit;

static void beam_hit_player_one(NtGame *game, void *arg)
{
    const BeamHit *bh = (const BeamHit *)arg;
    const float ax = bh->ax, ay = bh->ay, bx = bh->bx, by = bh->by, damage = bh->damage;
    const char *cause = bh->cause;
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    float t;
    if (!pl || game->debug_map_active) return;
    t = len2 > 0.0f ? ((pl->x - ax) * dx + (pl->y - ay) * dy) / len2 : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    if (hypotf(pl->x - ax - dx * t, pl->y - ay - dy * t) > 8.0f) return;
    game->damage_source = cause;
    (void)nt_game_damage_player(game, damage, atan2f(-dy, dx) * 180.0f / NT_PI);
}

static void beam_hit_player(NtGame *game, float ax, float ay, float bx, float by,
    float damage, const char *cause)
{
    BeamHit bh;
    bh.ax = ax; bh.ay = ay; bh.bx = bx; bh.by = by; bh.damage = damage; bh.cause = cause;
    for_each_player(game, beam_hit_player_one, &bh);
    { /* enemy beams and lightning cross allies too */
        const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
        size_t i;
        for (i = 0u; i < NT_GAME_ALLY_CAPACITY; ++i) {
            NtGameAlly *al = &game->allies[i];
            float t = len2 > 0.0f ? ((al->x - ax) * dx + (al->y - ay) * dy) / len2 : 0.0f;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            if (hypotf(al->x - ax - dx * t, al->y - ay - dy * t) <= 8.0f) ally_hurt(game, al, damage);
        }
    }
}

static void queue_beam_prop(NtGame *game, float x0, float y0, float x1, float y1, float r, int dmg)
{
    if (game->beam_prop_count >= 12u) return;
    game->beam_props[game->beam_prop_count].x0 = x0; game->beam_props[game->beam_prop_count].y0 = y0;
    game->beam_props[game->beam_prop_count].x1 = x1; game->beam_props[game->beam_prop_count].y1 = y1;
    game->beam_props[game->beam_prop_count].r = r;
    game->beam_props[game->beam_prop_count].dmg = (int16_t)dmg;
    ++game->beam_prop_count;
}

static void update_beams(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    size_t i, e;
    for (i = 0u; i < NT_GAME_ZAP_CAPACITY; ++i) {
        NtGameZap *z = &game->zaps[i];
        if (!z->life) continue;
        if (z->hostile)
            beam_hit_player(game, z->ox, z->oy, z->x, z->y, 2.0f, "LightningCrystal");
        else
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) {
            NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            /* hurt_ticks is GML nexthurt (6 frames). */
            if (!game->enemy_used[e] || !en->active || en->dead || en->hurt_ticks) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE ||
                !segment_hits_enemy(en, te, z->ox, z->oy, z->x, z->y, 1.0f)) continue;
            spawn_weapon_fx(game, NT_FX_SMOKE, te->x, te->y, 0.0f, 0.0f, 0.0f, 10u);
            emit_sfx(game, NT_SND_sndLightningHit, NT_SFX_PLAY);
            (void)nt_game_damage_enemy(game, en->entity, 7.0f, 4.0f,
                atan2f(-(z->y - z->oy), z->x - z->ox) * 180.0f / NT_PI);
        }
        if (!z->hostile) {
            const int bi = beam_boss(game, z->ox, z->oy, z->x, z->y, 1.0f);
            queue_beam_prop(game, z->ox, z->oy, z->x, z->y, 1.0f, 7);
            if (bi >= 0 && !game->boss_storage[bi].hurt_ticks) {
                spawn_weapon_fx(game, NT_FX_SMOKE, game->boss_storage[bi].x, game->boss_storage[bi].y,
                    0.0f, 0.0f, 0.0f, 10u);
                emit_sfx(game, NT_SND_sndLightningHit, NT_SFX_PLAY);
                (void)nt_game_damage_boss(game, (size_t)bi, 7.0f);
            }
        }
        ++z->age;
        --z->life;
    }
    for (i = 0u; i < NT_GAME_LASER_CAPACITY; ++i) {
        NtGameLaser *l = &game->lasers[i];
        if (!l->life) continue;
        if (l->hostile)
            beam_hit_player(game, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 1.0f, "LaserCrystal");
        else
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) {
            const NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            if (!game->enemy_used[e] || !en->active || en->dead) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE || !segment_hits_enemy(en, te, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f)) continue;
            /* scr_projectile_generic_laser_hit: ignores i-frames. */
            (void)nt_game_damage_enemy(game, en->entity, 2.0f, 4.0f, l->angle);
        }
        if (!l->hostile) {
            const int bi = beam_boss(game, l->x, l->y,
                l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f);
            if (bi >= 0) (void)nt_game_damage_boss(game, (size_t)bi, 2.0f);
            queue_beam_prop(game, l->x, l->y, l->x + cosf(l->angle * NT_PI / 180.0f) * l->len,
                l->y - sinf(l->angle * NT_PI / 180.0f) * l->len, 3.0f, 2);
        }
        --l->life;
    }
    /* LaserCannon: 15 frames of charge, then one laser per frame. */
    if (game->cannon_charge && pl) {
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        const float bx = pl->x + cosf(rad) * 16.0f, by = pl->y - sinf(rad) * 16.0f;
        const float r = 12.0f * (0.2f + 0.02f * (float)(15u - game->cannon_charge));
        --game->cannon_charge;
        for (e = 0u; e < NT_GAME_ENEMY_CAPACITY; ++e) { /* LaserCannon/Collision_hitme.gml */
            const NtGameEnemy *en = &game->enemy_storage[e];
            const NtEntity *te;
            if (!game->enemy_used[e] || !en->active || en->dead || en->hurt_ticks) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (te && te->state == NT_ENTITY_ALIVE && segment_hits_enemy(en, te, bx, by, bx, by, r))
                (void)nt_game_damage_enemy(game, en->entity, 2.0f, 4.0f, game->aim_degrees);
        }
        {
            const int bi = beam_boss(game, bx, by, bx, by, r);
            if (bi >= 0 && !game->boss_storage[bi].hurt_ticks)
                (void)nt_game_damage_boss(game, (size_t)bi, 2.0f);
            queue_beam_prop(game, bx, by, bx, by, r, 2);
        }
    } else if (game->cannon_shots && pl) {
        const float rad = game->aim_degrees * NT_PI / 180.0f;
        --game->cannon_shots;
        emit_sfx(game, nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ?
            NT_SND_sndLaserCannonUpg : NT_SND_sndLaserCannon, NT_SFX_PLAY);
        spawn_laser(game, pl->x + cosf(rad) * 16.0f, pl->y - sinf(rad) * 16.0f, game->aim_degrees);
        game->weapon_recoil = 5.0f;
    }
}

/* scrFire.gml: `_laser_brain ? snd...Upg : snd...` of the energy weapons. */
static uint16_t laser_brain_sound(const NtGame *game, uint16_t id)
{
    if (!nt_game_has_mutation(game, NT_MUT_LASER_BRAIN)) return id;
    switch (id) {
#define UPG(name) case NT_SND_snd##name: return NT_SND_snd##name##Upg
    UPG(GoldLaser); UPG(Laser); UPG(EnergySword); UPG(GoldPlasma); UPG(Plasma); UPG(PlasmaBig);
    UPG(EnergyScrewdriver); UPG(LightningPistol); UPG(LightningRifle); UPG(LightningShotgun);
    UPG(LightningCannon); UPG(PlasmaRifle); UPG(UltraLaser); UPG(PlasmaMinigun); UPG(Devastator); UPG(PlasmaHuge);
#undef UPG
    case NT_SND_sndEnergyHammerUpg: return NT_SND_sndEnergyHammer; /* scrFire.gml:395 has them swapped */
    default: return id;
    }
}
