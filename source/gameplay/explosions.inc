/* Explosions: the live blasts, what they hurt and how they start. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

typedef struct { const NtExplosionSpec *spec; float x, y; const char *cause; } ExplosionHurt;

/* mskExplosion, mskSmallExplosion and mskPopoExplo have one mask per frame and only frame 1 is
   filled; with image_speed 0.4 that is ticks 3 and 4 of the explosion. The rest of the animation
   is harmless. */
static bool blast_mask_live(unsigned age) { return age == 3u || age == 4u; }

/* MeatExplosion has no mask of its own and PlasmaImpact is not kept as a blast. */
static bool blast_always_live(uint8_t kind)
{
    return kind == NT_EXPLO_MEAT || kind == NT_EXPLO_PLASMA || nt_explosion_data[kind].life_frames <= 1u;
}

/* Age this tick's update_blasts will give the blast. */
static unsigned blast_next_age(const NtGameBlast *b)
{
    return b->fresh ? 0u : (unsigned)nt_explosion_data[b->kind].life_frames - b->ticks;
}

static bool blast_live_at(const NtGameBlast *b, unsigned age)
{
    return blast_always_live(b->kind) || blast_mask_live(age);
}

/* Player/enemy Step events cap speed, so a blast cannot fling its target out in one tick. */
static void blast_cap_speed(NtEntity *e)
{
    const float speed = e ? hypotf(e->vx, e->vy) : 0.0f;
    if (speed > 4.0f) { e->vx *= 4.0f / speed; e->vy *= 4.0f / speed; }
}

static void explosion_hurt_cb(NtGame *game, void *arg)
{
    const ExplosionHurt *eh = (const ExplosionHurt *)arg;
    const NtEntity *pl = nt_game_player(game);
    /* A round mask against mskPlayer (8x10): nearest point of the player to the centre. */
    const float dx = pl ? fmaxf(fabsf(pl->x - eh->x) - 4.0f, 0.0f) : 0.0f;
    const float dy = pl ? fmaxf(fabsf(pl->y - eh->y) - 5.0f, 0.0f) : 0.0f;
    if (eh->spec->hurts_player && !game->debug_map_active && pl &&
        dx * dx + dy * dy <= eh->spec->radius * eh->spec->radius) {
        float amount = eh->spec->damage;
        /* scr_explosion_generic_hit: Boiling Veins never lets a blast take the player below 4 HP. */
        if (nt_game_has_mutation(game, NT_MUT_BOILING_VEINS) && (float)pl->hp - amount < 4.0f)
            amount = (float)pl->hp - 4.0f;
        if (amount > 0.0f) {
            /* Explosions ignore the hurt i-frames; only Strong Spirit's longer grace still protects. */
            if (game->player_invulnerability_ticks <= 6u) game->player_invulnerability_ticks = 0;
            game->damage_source = eh->cause;
            if (nt_game_damage_player(game, amount,
                    atan2f(-(pl->y - eh->y), pl->x - eh->x) * 180.0f / NT_PI))
                blast_cap_speed(nt_entity_get(&game->entities, game->player));
        }
    }
}

/* Ally (hitme, team 2): one hit, then a few ticks of grace. It dies in update_ability_entities. */
static void ally_hurt(NtGame *game, NtGameAlly *al, float damage)
{
    if (!al->active || al->hp <= 0 || al->appear_ticks || al->hurt_ticks || damage <= 0.0f) return;
    al->hp = (int16_t)(al->hp - (int16_t)damage);
    al->hurt_ticks = 5u;
    emit_sfx(game, al->hp <= 0 ? NT_SND_sndAllyDead : NT_SND_sndAllyHurt, NT_SFX_PLAY);
}

/* One tick of a live explosion: everything overlapping it is hit again. */
static void blast_apply(NtGame *game, NtExplosionKind kind, float x, float y, bool hurts_player)
{
    const NtExplosionSpec *spec = &nt_explosion_data[kind];
    size_t ei, pi;
    if (hurts_player) {
        ExplosionHurt eh;
        eh.spec = spec; eh.x = x; eh.y = y;
        eh.cause = kind == NT_EXPLO_SMALL ? "SmallExplosion" : kind == NT_EXPLO_GREEN ? "GreenExplosion" :
            kind == NT_EXPLO_POPO ? "PopoExplosion" :
            (kind == NT_EXPLO_ROGUE_STRIKE || kind == NT_EXPLO_ROGUE_STRIKE_TB) ? "RogueStrike" : "Explosion";
        for_each_player(game, explosion_hurt_cb, &eh); /* every player in range, as in co-op */
        for (ei = 0; ei < NT_GAME_ALLY_CAPACITY; ++ei) /* what hurts a player hurts their allies */
            if (fabsf(game->allies[ei].x - x) <= spec->radius + 6.0f &&
                fabsf(game->allies[ei].y - y) <= spec->radius + 6.0f)
                ally_hurt(game, &game->allies[ei], spec->damage);
    }
    for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
        NtGameEnemy *en = &game->enemy_storage[ei];
        const NtEntity *ee;
        if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
        if (kind == NT_EXPLO_POPO && is_idpd_enemy(en->source->name)) continue;
        ee = nt_entity_get_const(&game->entities, en->entity);
        if (ee && fabsf(ee->x - x) <= spec->radius + 6.0f && fabsf(ee->y - y) <= spec->radius + 6.0f) {
            (void)nt_game_damage_enemy(game, en->entity, spec->damage, spec->knockback,
                atan2f(-(ee->y - y), ee->x - x) * 180.0f / NT_PI);
            if (game->enemy_used[ei]) blast_cap_speed(nt_entity_get(&game->entities, en->entity));
        }
    }
    for (ei = 0; ei < NT_GAME_BOSS_CAPACITY; ++ei) {
        NtGameBoss *bs = &game->boss_storage[ei];
        if (!game->boss_used[ei] || !bs->active || bs->dead) continue;
        if (bs->z < -24.0f) continue;
        /* scr_can_hit: same team. The Captain's arrival blast (Last/Create_0.gml) spares him. */
        if (kind == NT_EXPLO_POPO && (bs->boss_id == NT_BOSS_LAST || bs->boss_id == NT_BOSS_VAN)) continue;
        if (boss_point_in_hitbox(bs, x, y, spec->radius)) {
            const float away = atan2f(-(bs->y - y), bs->x - x);
            bs->push_x += cosf(away) * 6.0f;
            bs->push_y -= sinf(away) * 6.0f;
            (void)nt_game_damage_boss(game, ei, spec->damage);
        }
    }
    if (spec->clears_enemy_proj) {
        /* MeatExplosion/Collision_projectile.gml:1-3 & PopoExplosion/Collision_projectile.gml:7-9 */
        for (pi = 0; pi < NT_GAME_PROJECTILE_CAPACITY; ++pi) {
            NtGameProjectile *pr;
            if (!game->projectile_used[pi]) continue;
            pr = &game->projectile_storage[pi];
            if (!pr->hostile || pr->area_effect || pr->slash) continue;
            if (kind == NT_EXPLO_POPO && pr->grenade) continue;
            if (hypotf(pr->x - x, pr->y - y) <= spec->radius + 4.0f)
                release_projectile(game, pi, PROJECTILE_DESTROY_HIT);
        }
    }
}

static bool blast_owns_shell(const NtGame *game, size_t shell)
{
    size_t i;
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i)
        if (game->blasts[i].ticks && game->blasts[i].fx == shell + 1u) return true;
    return false;
}

static bool blast_is_explosion(uint8_t kind)
{
    return kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_SMALL || kind == NT_EXPLO_GREEN;
}

static bool blast_can_be_pushed_by(uint8_t self, uint8_t other)
{
    if (self == NT_EXPLO_POPO) return other == NT_EXPLO_POPO;
    return blast_is_explosion(other) || other == NT_EXPLO_POPO;
}

static float blast_push_step(uint8_t other)
{
    return other == NT_EXPLO_SMALL ? 6.0f : other == NT_EXPLO_POPO ? 16.0f : 8.0f;
}

/* Explosion/Collision_Explosion.gml: touching explosions shove each other every tick, and
   carry on breaking walls wherever they end up (Explosion/Collision_Wall.gml). */
static void push_blasts(NtGame *game)
{
    size_t i, j;
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
        NtGameBlast *b = &game->blasts[i];
        float ox, oy;
        if (!b->ticks || (!blast_is_explosion(b->kind) && b->kind != NT_EXPLO_POPO) || !blast_mask_live(blast_next_age(b))) continue;
        ox = b->x; oy = b->y;
        for (j = 0u; j < NT_GAME_BLAST_CAPACITY; ++j) {
            const NtGameBlast *o = &game->blasts[j];
            const float reach = nt_explosion_data[b->kind].radius;
            float dx, dy, dir;
            if (j == i || !o->ticks || !blast_can_be_pushed_by(b->kind, o->kind) ||
                !blast_mask_live(blast_next_age(o))) continue;
            dx = b->x - o->x; dy = b->y - o->y;
            if (dx * dx + dy * dy >= (reach + nt_explosion_data[o->kind].radius) *
                    (reach + nt_explosion_data[o->kind].radius)) continue;
            dir = atan2f(dy - rng_range(&game->rng, -1.0f, 1.0f), dx - rng_range(&game->rng, -1.0f, 1.0f));
            b->x += cosf(dir) * blast_push_step(o->kind);
            b->y += sinf(dir) * blast_push_step(o->kind);
        }
        if (b->x == ox && b->y == oy) continue;
        if (b->fx) {
            NtGameShell *fx = &game->decor_storage[b->fx - 1u];
            if (fx->x == ox && fx->y == oy) { fx->x = b->x; fx->y = b->y; }
            else b->fx = 0u; /* the slot was reused */
        }
        clear_walls_radius(game, b->x, b->y, nt_explosion_data[b->kind].radius + 4.0f, false);
    }
}

static void request_prop_blast(NtGame *game, float x, float y, float rad, float dmg)
{
    unsigned n = game->explo_prop_count;
    if (n >= NT_EXPLO_PROP_CAPACITY) return;
    game->explo_props[n].x = x;
    game->explo_props[n].y = y;
    game->explo_props[n].rad = rad;
    game->explo_props[n].dmg = dmg;
    game->explo_prop_count = (uint8_t)(n + 1u);
}

static void update_blasts(NtGame *game)
{
    size_t i;
    push_blasts(game);
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
        NtGameBlast *b = &game->blasts[i];
        if (!b->ticks) continue;
        if (b->fresh) { b->fresh = 0u; continue; } /* hit when it was created */
        --b->ticks;
        if (blast_live_at(b, (unsigned)nt_explosion_data[b->kind].life_frames - 1u - b->ticks))
            blast_apply(game, (NtExplosionKind)b->kind, b->x, b->y, b->hurts_player != 0u);
    }
    /* Every live blast reaches the props; the ones past the capacity take their turn next tick. */
    for (i = 0u; i < NT_GAME_BLAST_CAPACITY && game->explo_prop_count < NT_EXPLO_PROP_CAPACITY; ++i) {
        const size_t at = (game->blast_prop_turn + i) % NT_GAME_BLAST_CAPACITY;
        const NtGameBlast *b = &game->blasts[at];
        if (!b->ticks || !blast_live_at(b,
                (unsigned)nt_explosion_data[b->kind].life_frames - 1u - b->ticks)) continue;
        request_prop_blast(game, b->x, b->y, nt_explosion_data[b->kind].radius + 6.0f,
            nt_explosion_data[b->kind].damage);
        if (game->explo_prop_count == NT_EXPLO_PROP_CAPACITY)
            game->blast_prop_turn = (uint8_t)((at + 1u) % NT_GAME_BLAST_CAPACITY);
    }
}

static void spawn_blast(NtGame *game, float x, float y, NtExplosionKind kind, bool hurts_player)
{
    const NtExplosionSpec *spec;
    NtGameShell *ex;
    if (!game || (unsigned)kind >= (unsigned)NT_EXPLO_COUNT) return;
    spec = &nt_explosion_data[kind];
    if (kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_SMALL || kind == NT_EXPLO_GREEN)
        nt_game_add_screenshake(game, 7.0f); /* Explosion/Create_0.gml:33 */
    /* Creators play these (e.g. Grenade/Destroy_0.gml, MeatExplosion/Create_0.gml:19). */
    if (kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_GREEN) emit_sfx(game, NT_SND_sndExplosion, NT_SFX_PLAY);
    else if (kind == NT_EXPLO_SMALL) emit_sfx(game, NT_SND_sndExplosionS, NT_SFX_PLAY);
    else if (kind == NT_EXPLO_MEAT) emit_sfx(game, NT_SND_sndMeatExplo, NT_SFX_PLAY);
    {
        const float eff_radius = spec->radius;
        game->debug_last_explo_x = x;
        game->debug_last_explo_y = y;
        game->debug_last_explo_dmg_rad = eff_radius;
        game->debug_last_explo_wall_rad = spec->destroys_walls ? eff_radius : 0.0f;
        game->debug_last_explo_ticks = 30u;
        if (blast_always_live((uint8_t)kind)) {
            request_prop_blast(game, x, y, eff_radius + 6.0f, spec->damage);
        }
        /* PizzaEntrance/Collision_Explosion.gml: explosion on 2-1 grate opens Pizza Sewers (102)! */
        (void)nt_game_trigger_pizza_grate(game, x, y, eff_radius + 8.0f);
        (void)nt_game_damage_proto_statue(game, x, y, eff_radius + 8.0f, spec->damage);
    }
    if ((kind == NT_EXPLO_NORMAL || kind == NT_EXPLO_GREEN) &&
        nt_game_has_crown(game, NT_CROWN_DEATH)) {
        unsigned n;
        for (n = 0u; n < 3u; ++n) {
            const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            nt_game_spawn_explosion_typed(game, x + cosf(a) * 12.0f, y - sinf(a) * 12.0f,
                NT_EXPLO_SMALL);
        }
    }
    ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (ex) {
        memset(ex, 0, sizeof(*ex));
        ex->x = x; ex->y = y;
        ex->life_frames = spec->life_frames;
        ex->bullet_hit = spec->decor_kind;
    }
    if (spec->destroys_walls) {
        clear_walls_radius(game, x, y, spec->radius + 4.0f, spec->leaves_scorch != 0u);
    }
    if (blast_always_live((uint8_t)kind)) blast_apply(game, kind, x, y, hurts_player);
    if (kind != NT_EXPLO_PLASMA && spec->life_frames > 1u) { /* PlasmaImpact is not an Explosion */
        size_t i;
        for (i = 0u; i < NT_GAME_BLAST_CAPACITY; ++i) {
            NtGameBlast *bl = &game->blasts[i];
            if (bl->ticks) continue;
            bl->x = x; bl->y = y;
            bl->kind = (uint8_t)kind;
            bl->ticks = (uint8_t)(spec->life_frames - 1u);
            bl->hurts_player = hurts_player ? 1u : 0u;
            bl->fresh = 1u;
            bl->fx = ex ? (uint8_t)(ex - game->decor_storage + 1) : 0u;
            break;
        }
    }
}

void nt_game_spawn_explosion_typed(NtGame *game, float x, float y, NtExplosionKind kind)
{
    if ((unsigned)kind >= (unsigned)NT_EXPLO_COUNT) return;
    spawn_blast(game, x, y, kind, nt_explosion_data[kind].hurts_player != 0u);
}

void nt_game_spawn_explosion(NtGame *game, float x, float y,
    float radius, float damage, uint8_t kind)
{
    if (!game) return;
    if (kind == 4u) {
        const float base_ang = rng_range(&game->rng, 0.0f, 360.0f);
        unsigned b;
        nt_game_spawn_explosion_typed(game, x, y - 8.0f, NT_EXPLO_NORMAL);
        for (b = 0; b < 16u; ++b) {
            float ang = base_ang + (float)b * 22.5f;
            float rad = ang * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 5.0f, 12.0f);
            void *slot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &slot);
            NtGameProjectile *p = (NtGameProjectile *)slot;
            if (ph.index == UINT16_MAX || !p) break;
            game->projectile_generations[ph.index] = ph.generation;
            memset(p, 0, sizeof(*p));
            p->x = x; p->y = y - 12.0f;
            p->vx = cosf(rad) * spd;
            p->vy = -sinf(rad) * spd;
            p->angle_degrees = ang;
            p->damage = 1.0f;
            p->friction = 0.6f;
            p->bouncing = 1u;
            p->hostile = NT_FOE_SHOT_BULLET3;
            p->lifetime_ticks = 45u;
        }
        return;
    }
    if (kind == 3u) {
        unsigned g;
        nt_game_spawn_explosion_typed(game, x, y, NT_EXPLO_NORMAL);
        for (g = 0; g < 25u; ++g) {
            NtGameShell *tg = (NtGameShell *)nt_ring_push(&game->decor_ring);
            float ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            float spd = rng_range(&game->rng, 0.2f, 1.7f);
            if (!tg) break;
            memset(tg, 0, sizeof(*tg));
            tg->x = x; tg->y = y;
            tg->vx = cosf(ang) * spd; tg->vy = -sinf(ang) * spd;
            tg->rotation = rng_range(&game->rng, 0.0f, 360.0f);
            tg->life_frames = 90u;
            tg->bullet_hit = NT_FX_TOXIC_GAS; /* ToxicGas */
        }
        return;
    }
    (void)radius; (void)damage;
    nt_game_spawn_explosion_typed(game, x, y,
        kind == 2u ? NT_EXPLO_POPO : (kind == 1u ? NT_EXPLO_GREEN : NT_EXPLO_NORMAL));
}

static void activate_area_effect(NtGameProjectile *p, bool plasma)
{
    if (!p) return;
    p->area_effect = 1u;
    p->plasma_impact = plasma ? 1u : 0u;
    p->plasma = 0u;
    p->grenade = 0u;
    p->stuck = 0u;
    p->vx = p->vy = 0.0f;
    p->damage = plasma ? 10.0f : 5.0f;
    p->knockback = plasma ? 2.0f : 6.0f; /* PlasmaImpact/Collision_hitme.gml:2 kb=2; Explosion kb=6 */
    p->effect_radius = 0.0f; /* axis extents below are source-generated from masks */
    p->lifetime_ticks = plasma ? nt_projectile_visual_data.plasma_impact_ticks :
        nt_projectile_visual_data.explosion_ticks;
    p->age_frames = 0u;
    nt_projectile_clear_hits(p);
}

static bool update_area_effect(NtGame *game, NtGameProjectile *p)
{
    const float left = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_left :
        nt_projectile_visual_data.explosion_left;
    const float right = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_right :
        nt_projectile_visual_data.explosion_right;
    const float top = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_top :
        nt_projectile_visual_data.explosion_top;
    const float bottom = p->plasma_impact ? nt_projectile_visual_data.plasma_impact_bottom :
        nt_projectile_visual_data.explosion_bottom;
    size_t i;
    const bool live = p->plasma_impact || blast_mask_live(p->age_frames);
    /* PizzaEntrance/Collision_Explosion.gml: grenades and rockets explode through here too. */
    if (!p->plasma_impact && p->age_frames == 0u)
        (void)nt_game_trigger_pizza_grate(game, p->x, p->y, right + 8.0f);
    if (!p->plasma_impact && p->age_frames == 0u && !game->debug_map_active && game->tiles) {
        /* Explosion/Collision_Wall.gml: destroy walls within 28 px (keep outer map border). */
        int tx, ty;
        const int cx = (int)(p->x / NT_GAME_TILE_SIZE);
        const int cy = (int)(p->y / NT_GAME_TILE_SIZE);
        if (game->world_on_wall_destroy) {
            game->world_on_wall_destroy(game->world_cb_user, p->x, p->y, 32.0f, true);
        }
        /* Grenade/Collision_Explosion.gml:4: explosions detonate nearby grenades in chain reaction! */
        {
            size_t gi;
            for (gi = 0; gi < NT_GAME_PROJECTILE_CAPACITY; ++gi) {
                NtGameProjectile *gp;
                if (!game->projectile_used[gi]) continue;
                gp = &game->projectile_storage[gi];
                if (gp != p && gp->grenade && !gp->area_effect &&
                    hypotf(gp->x - p->x, gp->y - p->y) <= 36.0f) {
                    activate_area_effect(gp, false);
                }
            }
        }
        for (ty = cy - 1; ty <= cy + 1; ++ty) {
            for (tx = cx - 1; tx <= cx + 1; ++tx) {
                if (tx <= 0 || ty <= 0 || tx >= (int)game->map_width - 1 ||
                    ty >= (int)game->map_height - 1) continue;
                if (game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] == NT_TILE_WALL) {
                    const float wx = (float)tx * NT_GAME_TILE_SIZE + 16.0f;
                    const float wy = (float)ty * NT_GAME_TILE_SIZE + 16.0f;
                    if (hypotf(wx - p->x, wy - p->y) <= 44.0f)
                        game->terrain_storage[(size_t)ty * game->map_width + (size_t)tx] = NT_TILE_FLOOR;
                }
            }
        }
    }
    for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtHandle handle;
        NtGameEnemy *enemy;
        NtEntity *entity;
        if (!live || nt_projectile_has_hit(p, i) || !game->enemy_used[i]) continue;
        handle.index = (uint16_t)i; handle.generation = game->enemy_generations[i];
        enemy = (NtGameEnemy *)nt_pool_get(&game->enemy_pool, handle);
        entity = enemy ? nt_entity_get(&game->entities, enemy->entity) : NULL;
        if (!enemy || !entity || entity->state != NT_ENTITY_ALIVE) continue;
        if (entity->x + enemy->mask_right < p->x - left ||
            entity->x - enemy->mask_left > p->x + right ||
            entity->y + enemy->mask_bottom < p->y - top ||
            entity->y - enemy->mask_top > p->y + bottom) continue;
        if (nt_game_damage_enemy(game, enemy->entity, p->damage,
            p->knockback, atan2f(-(entity->y - p->y), entity->x - p->x) *
                180.0f / NT_PI)
            || !game->enemy_used[i])
            nt_projectile_add_hit(p, i);
    }
    if (!p->plasma_impact) {
        /* Explosion/Collision_hitme.gml has no once-only rule: hit again next tick, players too. */
        ExplosionHurt eh;
        eh.spec = &nt_explosion_data[NT_EXPLO_NORMAL]; eh.x = p->x; eh.y = p->y;
        eh.cause = "Explosion"; /* read by the game over portrait */
        if (live && !game->debug_map_active) for_each_player(game, explosion_hurt_cb, &eh);
        nt_projectile_clear_hits(p);
    }
    if (p->lifetime_ticks && ++p->age_frames >= p->lifetime_ticks) return false;
    return true;
}
