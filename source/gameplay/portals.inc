/* Portals: exits, IDPD arrivals, revives and the walls they clear. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

void nt_game_set_portal_destination(NtGame *game, float x, float y)
{
    if (!game) return;
    /* Retained as a debug destination setter; never creates a portal by itself. */
    game->portal_x = x; game->portal_y = y;
}

/* IDPDSpawn/Alarm_1.gml: choose(1, 1, 2, 3), gated by popolevel. */
/* PortalShock/Step_0.gml: your grenades near the new portal disappear without exploding. */
static void shock_player_grenades(NtGame *game)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PROJECTILE_CAPACITY; ++i) {
        const NtGameProjectile *p = &game->projectile_storage[i];
        if (!game->projectile_used[i] || p->hostile || !p->grenade) continue;
        if (hypotf(p->x - game->portal_x, p->y - game->portal_y) <= 72.0f)
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
    }
}

static void spawn_idpd_units(NtGame *game, float x, float y)
{
    static const uint8_t kinds[4] = {1u, 1u, 2u, 3u};
    const bool elite = game->want_boss_loops > (game->current_area_id == 0 ? 1u : 0u) &&
        nt_rng_bounded(&game->rng, 5u) == 0u;
    uint8_t dir;
    if ((int)game->want_boss_loops - (game->current_area_id == 0 ? 1 : 0) >= 3) {
        (void)spawn_enemy_with_flags(game, "PopoFreak", x, y, nt_rng_next(&game->rng), 0u);
        return;
    }
    do {
        dir = kinds[nt_rng_bounded(&game->rng, 4u)];
    } while ((dir == 3u && game->popo_level < 3.0f) || (dir == 2u && game->popo_level < 5.0f));
    if (dir == 1u) {
        if (elite) {
            (void)spawn_enemy_with_flags(game, "EliteGrunt", x, y, nt_rng_next(&game->rng), 0u);
        } else {
            const unsigned count = 2u + (unsigned)game->want_boss_loops;
            unsigned n;
            for (n = 0u; n < count; ++n) /* IDPDSpawn/Alarm_1.gml: 2 + loops */
                (void)spawn_enemy_with_flags(game, "Grunt", x + rng_range(&game->rng, -2.0f, 2.0f),
                    y + rng_range(&game->rng, -2.0f, 2.0f), nt_rng_next(&game->rng), 0u);
        }
    } else {
        const char *name = dir == 2u ? (elite ? "EliteShielder" : "Shielder") :
            (elite ? "EliteInspector" : "Inspector");
        (void)spawn_enemy_with_flags(game, name, x, y, nt_rng_next(&game->rng), 0u);
    }
}

NtHandle nt_game_portal_spawn(NtGame *game, NtPortalKind kind,
    float x, float y, bool allow_inactive_debug)
{
    const NtHandle invalid = { UINT16_MAX, 0u };
    const NtPortalDef *def;
    NtHandle h;
    NtGamePortal *p;
    void *slot_ptr = NULL;
    if (!game) return invalid;
    def = nt_portal_def_get(kind);
    if (!def) return invalid;
    if (!def->active_in_normal_run && !allow_inactive_debug) return invalid;
    h = nt_pool_alloc(&game->portal_pool, &slot_ptr);
    if (h.index == UINT16_MAX || !slot_ptr) return invalid;
    p = (NtGamePortal *)slot_ptr;
    memset(p, 0, sizeof(*p));
    p->slot = h;
    p->kind = kind;
    p->x = x;
    p->y = y;
    p->image_index = 0.0f;
    p->state_ticks = 0u;
    p->lifetime_ticks = def->lifetime_ticks;
    p->active = 1u;
    p->shock_done = 0u;
    if (kind == NT_PORTAL_IDPD_SPAWN || kind == NT_PORTAL_VAN_SPAWN) {
        /* IDPDSpawn/Create_0: alarm0 = 40 + 3n. VanSpawn/Create_0: 40 + 10n (n counts itself). */
        unsigned n = 0u;
        size_t i;
        for (i = 0u; i < NT_GAME_PORTAL_CAPACITY; ++i)
            if (game->portal_used[i] && game->portal_storage[i].active &&
                game->portal_storage[i].kind == kind) ++n;
        p->lifetime_ticks = (uint16_t)(40u + n * (kind == NT_PORTAL_IDPD_SPAWN ? 3u : 10u));
        emit_sfx(game, kind == NT_PORTAL_IDPD_SPAWN ? NT_SND_sndIDPDPortalSpawn :
            NT_SND_sndVanWarning, NT_SFX_PLAY);
    }
    if (kind == NT_PORTAL_VAN_SPAWN) /* VanSpawn/Create_0: PortalClear at once */
        clear_walls_box(game, x, y, 32.0f);
    if (kind == NT_PORTAL_IDPD_SPAWN) {
        /* IDPDSpawn/Create_0.gml: it lands on a floor 96..192 px from the player. */
        const NtEntity *pl = nt_game_player(game);
        unsigned attempt;
        game->popo_level += 1.0f;
        for (attempt = 0u; pl && game->tiles && attempt < 32u; ++attempt) {
            const float ang = (float)nt_rng_bounded(&game->rng, 360u) * 0.01745329252f;
            const float len = 96.0f + (float)nt_rng_bounded(&game->rng, 96u);
            const float px = floorf((pl->x + cosf(ang) * len) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
            const float py = floorf((pl->y - sinf(ang) * len) / NT_GAME_TILE_SIZE) * NT_GAME_TILE_SIZE + 16.0f;
            if (px > 0.0f && py > 0.0f && hypotf(px - pl->x, py - pl->y) > 64.0f && !blocked(game, px, py)) {
                p->x = px;
                p->y = py;
                break;
            }
        }
    }
    if (kind == NT_PORTAL_CLEAR) {
        /* PortalClear/Create_0.gml:1 + Collision_Wall.gml:1-6: clear 64x64 (+-32 px), live 5 ticks. */
        p->state = NT_PORTAL_STATE_IDLE;
        if (def->clear_half_extent > 0.0f)
            clear_walls_box(game, x, y, def->clear_half_extent);
    } else if (def->spawn_frames > 0u) {
        p->state = NT_PORTAL_STATE_SPAWNING;
    } else {
        p->state = NT_PORTAL_STATE_IDLE;
    }
    return h;
}

const NtGamePortal *nt_game_portal_get(const NtGame *game, NtHandle handle)
{
    if (!game || handle.index >= NT_GAME_PORTAL_CAPACITY) return NULL;
    if (!game->portal_used[handle.index] ||
        game->portal_generations[handle.index] != handle.generation) return NULL;
    return &game->portal_storage[handle.index];
}

const NtGamePortal *nt_game_portal_first_exit(const NtGame *game)
{
    size_t i;
    if (!game) return NULL;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        const NtGamePortal *p = &game->portal_storage[i];
        if (!game->portal_used[i] || !p->active) continue;
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO || p->kind == NT_PORTAL_BIG)
            return p;
    }
    return NULL;
}

size_t nt_game_live_portals(const NtGame *game)
{
    size_t i, count = 0u;
    if (!game) return 0u;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i)
        if (game->portal_used[i] && game->portal_storage[i].active) ++count;
    return count;
}

/* Throne2Ball/Step_0.gml:22-34: an IDPDPortalCharge with sprNothingBeamParticle, put 16..48 px from the
   ball in a random direction, alarm[0] = 10, moving toward the ball at distance/20 per tick. */
static void spawn_beam_charge_particle(NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        float a, d;
        if (s->active) continue;
        a = shake_random(game, 3.14159265f);
        d = 16.0f + (shake_random(game, 1.0f) * 0.5f + 0.5f) * 32.0f;
        s->x = x + cosf(a) * d; s->y = y + sinf(a) * d;
        s->vx = (x - s->x) / 20.0f;
        s->vy = (y - s->y) / 20.0f;
        s->frame = 10.0f;
        s->frame_speed = (float)((i * 7u) & 3u); /* image_index = random(4) */
        s->variant = NT_PORTAL_SPARK_BEAM;
        s->active = 1u;
        return;
    }
}

static void spawn_charge_particle(NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        NtPortalSpark *s = &game->portal_sparks[i];
        float speed, px, py, d;
        if (s->active) continue;
        px = x + shake_random(game, 48.0f);
        py = y + shake_random(game, 48.0f);
        d = hypotf(x - px, y - py);
        speed = 2.5f + shake_random(game, 0.5f);
        if (d < 1.0f) return;
        s->x = px; s->y = py;
        s->vx = (x - px) / d * speed;
        s->vy = (y - py) / d * speed;
        s->frame = d / speed + 1.0f;
        s->frame_speed = (float)((i * 7u) & 3u); /* image_index = random(4) */
        s->variant = NT_PORTAL_SPARK_CHARGE;
        s->active = 1u;
        return;
    }
}

static void step_portal_pool(NtGame *game)
{
    size_t i;
    if (!game) return;
    for (i = 0; i < NT_GAME_PORTAL_CAPACITY; ++i) {
        NtGamePortal *p = &game->portal_storage[i];
        const NtPortalDef *def;
        if (!game->portal_used[i] || !p->active) continue;
        def = nt_portal_def_get(p->kind);
        if (!def) {
            p->active = 0u;
            (void)nt_pool_release(&game->portal_pool, p->slot);
            continue;
        }
        ++p->state_ticks;
        if (p->kind == NT_PORTAL_CLEAR) {
            if (p->lifetime_ticks > 0u) --p->lifetime_ticks;
            if (p->lifetime_ticks == 0u) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
            continue;
        }
        if (p->kind == NT_PORTAL_EXIT_NORMAL || p->kind == NT_PORTAL_EXIT_IDPD ||
            p->kind == NT_PORTAL_EXIT_PROTO || p->kind == NT_PORTAL_BIG) {
            const float idle_mod = (float)(def->idle_frames ? def->idle_frames : 4u);
            p->x = game->portal_x;
            p->y = game->portal_y;
            if (!game->portal_active) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            } else if (game->portal_transition_ready) {
                p->state = NT_PORTAL_STATE_DONE;
                p->image_index = (float)(def->disappear_frames ? def->disappear_frames - 1u : 0u);
            } else if (game->portal_player_hidden) {
                p->state = NT_PORTAL_STATE_DISAPPEARING;
                p->image_index = (float)(nt_game_portal_anim_ticks(game, true) - game->portal_disappear_ticks) *
                    def->anim_speed;
            } else if (game->portal_spawn_ticks > 0u) {
                p->state = NT_PORTAL_STATE_SPAWNING;
                p->image_index = (float)(nt_game_portal_anim_ticks(game, false) - game->portal_spawn_ticks) *
                    def->anim_speed;
            } else if (game->portal_entering) {
                p->state = NT_PORTAL_STATE_CLOSING;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            } else {
                p->state = NT_PORTAL_STATE_IDLE;
                p->image_index = fmodf((float)game->portal_animation_ticks * def->anim_speed, idle_mod);
            }
            continue;
        }
        /* IDPDSpawn / VanSpawn: Start -> Charge until alarm0, then the Close animation, with the
           payload 12 ticks into it (alarm1). Charge particles: Step_0.gml. */
        {
            const bool van = p->kind == NT_PORTAL_VAN_SPAWN;
            const unsigned life = p->lifetime_ticks;
            const unsigned t = p->state_ticks;
            if (t < life) {
                const unsigned start = (unsigned)ceilf((float)def->spawn_frames / def->anim_speed);
                if (!van && t < start) {
                    p->state = NT_PORTAL_STATE_SPAWNING;
                    p->image_index = (float)t * def->anim_speed;
                } else {
                    p->state = van ? NT_PORTAL_STATE_SPAWNING : NT_PORTAL_STATE_IDLE;
                    p->image_index = fmodf((float)t * def->anim_speed,
                        (float)(van ? def->spawn_frames : def->idle_frames));
                    spawn_charge_particle(game, p->x, p->y);
                }
                continue;
            }
            p->state = NT_PORTAL_STATE_DISAPPEARING;
            p->image_index = (float)(t - life) * def->anim_speed;
            if (!p->shock_done && t >= life + 12u) {
                p->shock_done = 1u;
                if (van) {
                    static const int8_t at[4][2] = {{-32, 0}, {32, 0}, {0, 32}, {0, -32}};
                    unsigned k;
                    for (k = 0u; k < 4u; ++k)
                        clear_walls_box(game, p->x + at[k][0], p->y + at[k][1], 32.0f);
                    emit_sfx(game, NT_SND_sndVanPortal, NT_SFX_PLAY);
                    (void)nt_game_spawn_boss(game, NT_BOSS_VAN, p->x, p->y,
                        game->want_boss_loops ? game->want_boss_loops : 1u);
                } else {
                    clear_walls_box(game, p->x, p->y, 32.0f);
                    spawn_idpd_units(game, p->x, p->y);
                }
            }
            if (p->image_index >= (float)def->disappear_frames) {
                p->state = NT_PORTAL_STATE_DONE;
                p->active = 0u;
                (void)nt_pool_release(&game->portal_pool, p->slot);
            }
        }
    }
}

unsigned nt_game_portal_anim_ticks(const NtGame *game, bool closing)
{
    const NtGamePortal *p = nt_game_portal_first_exit(game);
    const NtPortalDef *def = nt_portal_def_get(p ? p->kind : NT_PORTAL_EXIT_NORMAL);
    return def ? (unsigned)ceilf((float)(closing ? def->disappear_frames : def->spawn_frames) /
        def->anim_speed) : 1u;
}

static bool collect_pickup(NtGame *game, size_t nearest);
static bool collect_pickup_for_player_in_turn(NtGame *game, size_t nearest);

/* WantPopo/Step_0.gml: once enough enemies are dead, two IDPD portals. */
static void service_want_popo(NtGame *game)
{
    unsigned alive;
    if (!game->popo_waiting || game->debug_map_active) return;
    alive = (unsigned)nt_game_logical_enemies(game);
    if (!game->popo_base) game->popo_base = (uint16_t)(alive ? alive : 1u);
    while (game->popo_waiting &&
           (!alive || (float)alive < (float)game->popo_base * game->popo_moment[game->popo_waiting - 1u])) {
        const NtEntity *pl = nt_game_player(game);
        --game->popo_waiting;
        if (!pl) return;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
    }
}

/* Corpse/Alarm_0.gml:1-6: no exit while the vault crown or statues remain, in the Crib, or with a
   live RadMaggotChest. */
static bool exit_portal_blocked(const NtGame *game)
{
    size_t i;
    if (game->current_area_id == 107) return true;
    /* BigDogExplo is still to leave its ScrapBossCorpse pieces, which open the portal. */
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (game->boss_used[i] && game->boss_storage[i].active && game->boss_storage[i].dead &&
            (game->boss_storage[i].boss_id == NT_BOSS_SCRAP ||
             game->boss_storage[i].boss_id == NT_BOSS_FROG_QUEEN) && game->boss_storage[i].dead_ticks > 0u)
            return true;
    if (game->current_area_id == 100 && game->vault_pickup_active) return true;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (game->enemy_used[i] && e->active && e->source &&
            strcmp(e->source->name, "RadMaggotChest") == 0) return true;
    }
    return false;
}

static void update_popo_revive(NtGame *game)
{
    size_t r, i;
    for (r = 0u; r < 4u; ++r) {
        NtGameCorpse *best = NULL;
        float bd = 1.0e9f;
        if (!game->popo_revive[r].active || --game->popo_revive[r].ticks) continue;
        if (game->popo_revive[r].phase == 2u) { game->popo_revive[r].active = 0u; continue; } /* ReviveFX over */
        for (i = 0u; i < NT_GAME_CORPSE_CAPACITY; ++i) {
            NtGameCorpse *c = &game->corpse_storage[i];
            const float d = hypotf(c->x - game->popo_revive[r].x, c->y - game->popo_revive[r].y);
            if (c->active && d < bd) { bd = d; best = c; }
        }
        if (!best || game->portal_active) { game->popo_revive[r].active = 0u; continue; }
        if (!game->popo_revive[r].phase) { /* WantRevivePopoFreak/Alarm_0 */
            game->popo_revive[r].phase = 1u;
            game->popo_revive[r].ticks = 15u;
            game->popo_revive[r].x = best->x;
            game->popo_revive[r].y = best->y;
            emit_sfx(game, NT_SND_sndFreakPopoReviveArea, NT_SFX_PLAY);
            continue;
        }
        game->popo_revive[r].active = 0u; /* RevivePopoFreak/Alarm_0 */
        if (blocked(game, best->x, best->y)) continue;
        if (spawn_enemy_with_flags(game, "PopoFreak", best->x, best->y, nt_rng_next(&game->rng), 0u)) {
            game->popo_revive[r].x = best->x;
            game->popo_revive[r].y = best->y;
            game->popo_revive[r].active = 1u;
            game->popo_revive[r].phase = 2u;
            game->popo_revive[r].ticks = 30u; /* 12 frames at 0.4 */
            best->active = 0u;
            if (game->enemies_killed) --game->enemies_killed;
            emit_sfx(game, NT_SND_sndFreakPopoRevive, NT_SFX_PLAY);
        }
    }
}

/* Player/Alarm_10.gml: every 30 ticks, 150 HP or less left among every enemy kills them all. */
static void step_anomaly(NtGame *game)
{
    float hp = 0.0f;
    unsigned alive = 0u, pass;
    size_t i;
    if (game->portal_active || game->run_ticks % 30u || !team_ultra(game, NT_RACE_HORROR, 2u)) return;
    for (pass = 0u; pass < 2u; ++pass) {
        for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *e = &game->enemy_storage[i];
            const NtEntity *body;
            if (!game->enemy_used[i] || !e->active || e->dead || e->is_prop) continue;
            body = nt_entity_get_const(&game->entities, e->entity);
            if (!body || body->hp <= 0) continue;
            if (pass) (void)nt_game_damage_enemy(game, e->entity, 1000.0f, 0.0f, 0.0f);
            else { hp += (float)body->hp; ++alive; }
        }
        for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
            const NtGameBoss *b = &game->boss_storage[i];
            if (!game->boss_used[i] || !b->active || b->dead || b->boss_id == NT_BOSS_VAN) continue;
            if (pass) (void)nt_game_damage_boss(game, i, 1000.0f);
            else { hp += (float)b->hp; ++alive; }
        }
        if (!alive || hp > 150.0f) return;
    }
    emit_sfx(game, NT_SND_sndHorrorPortal, NT_SFX_PLAY);
    nt_game_add_screenshake(game, 15.0f);
}

static void update_portal(NtGame *game)
{
    NtEntity *player;
    float dx, dy, distance, step;
    if (!game) return;
    if (game->debug_map_active) {
        step_portal_pool(game);
        return;
    }
    step_anomaly(game);
    if (game->portal_active) ++game->portal_animation_ticks;
    if (!game->portal_active && game->portal_candidate_valid && !game->desk_pending && !game->tutorial_hold &&
        !exit_portal_blocked(game) &&
        nt_game_logical_enemies(game) == 0u) {
        if (game->portal_candidate_corpse_index < NT_GAME_CORPSE_CAPACITY) {
            const NtGameCorpse *corpse = &game->corpse_storage[
                game->portal_candidate_corpse_index];
            if (corpse->active) {
                game->portal_candidate_x = corpse->x;
                game->portal_candidate_y = corpse->y;
            }
        }
        if (game->portal_candidate_delay) {
            --game->portal_candidate_delay;
            step_portal_pool(game);
            return;
        }
        game->portal_x = game->portal_candidate_x;
        game->portal_y = game->portal_candidate_y;
        game->portal_active = true;
        game->portal_animation_ticks = 0u;
        /* Register exit portal in unified NtPool (Portal/Create_0.gml:17-20: HQ uses PopoPortal). */
        (void)nt_game_portal_spawn(game,
            (game->current_area_id == 106) ? NT_PORTAL_EXIT_IDPD : NT_PORTAL_EXIT_NORMAL,
            game->portal_x, game->portal_y, false);
    }
    if (!game->portal_active) game->portal_open_done = 0u;
    else if (game->portal_open_done) /* Portal/Collision_Wall.gml runs every step */
        clear_walls_box(game, game->portal_x, game->portal_y, 16.0f);
    else {
        /* Portal/Create_0.gml: every way of opening an exit portal runs through here. */
        size_t hi;
        game->portal_open_done = 1u;
        game->portal_spawn_ticks = (uint8_t)nt_game_portal_anim_ticks(game, false);
        {
            const NtGamePortal *ex = nt_game_portal_first_exit(game);
            if (ex && ex->kind == NT_PORTAL_BIG) /* BigPortal/Collision_Wall: 96x96 */
                clear_walls_box(game, game->portal_x, game->portal_y, 48.0f);
        }
        for (hi = 0u; hi < NT_GAME_PROJECTILE_CAPACITY; ++hi)
            if (game->projectile_used[hi] && game->projectile_storage[hi].hostile)
                release_projectile(game, hi, PROJECTILE_DESTROY_HIT);
        if (team_race(game, NT_RACE_ROGUE)) {
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, game->portal_x, game->portal_y, false);
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, game->portal_x, game->portal_y, false);
            game->popo_level -= 1.5f;
        }
        portal_clear_overlapping_walls(game);
        clear_walls_box(game, game->portal_x, game->portal_y, 32.0f); /* Portal/Create_0: PortalClear */
        /* Portal/Create_0.gml:14 PortalShock (radius ~72 px): open nearby chests & break RadChests! */
        {
            size_t pi, ei;
            for (pi = 0; pi < NT_GAME_PICKUP_CAPACITY; ++pi) {
                if (!game->pickup_used[pi] || !is_chest_pickup(game->pickup_storage[pi].type)) continue;
                if (hypotf(game->pickup_storage[pi].x - game->portal_x,
                    game->pickup_storage[pi].y - game->portal_y) <= 72.0f)
                    (void)collect_pickup(game, pi);
            }
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                const NtEntity *ee;
                if (!game->enemy_used[ei] || !en->active || !en->is_prop || !en->source) continue;
                if (strcmp(en->source->name, "RadChest") != 0 &&
                    strcmp(en->source->name, "RadChestBig") != 0 &&
                    strcmp(en->source->name, "RadMaggotChest") != 0) continue;
                ee = nt_entity_get_const(&game->entities, en->entity);
                if (ee && hypotf(ee->x - game->portal_x, ee->y - game->portal_y) <= 72.0f)
                    (void)nt_game_damage_enemy(game, en->entity, 999.0f, 0.0f, 0.0f);
            }
        }
    }
    if (!game->portal_active) { step_portal_pool(game); return; }
    if (game->portal_spawn_ticks) --game->portal_spawn_ticks;
    if (game->portal_spawn_ticks) { step_portal_pool(game); return; } /* Portal/Other_7.gml:1-12 */
    player = nt_entity_get(&game->entities, game->player);
    if (!player) { step_portal_pool(game); return; }
    if (game->portal_entering) {
        if (!game->portal_player_hidden && game->portal_entry_ticks) {
            float suck_dx = game->portal_x - player->x;
            float suck_dy = game->portal_y - player->y;
            float suck_distance = hypotf(suck_dx, suck_dy);
            --game->portal_entry_ticks;
            game->portal_entry_rotation -= 30.0f; /* Portal/Create_0.gml:43 */
            if (suck_distance > 0.0f) {
                const float suck_step = suck_distance > 5.0f ? 5.0f : suck_distance;
                const float next_x = player->x + suck_dx / suck_distance * suck_step;
                const float next_y = player->y + suck_dy / suck_distance * suck_step;
                if (!blocked(game, next_x, player->y)) player->x = next_x;
                if (!blocked(game, player->x, next_y)) player->y = next_y;
            }
            if (!game->portal_entry_ticks) {
                game->portal_player_hidden = true;
                game->portal_sucking = false;
                game->portal_disappear_ticks = (uint8_t)nt_game_portal_anim_ticks(game, true);
            }
            step_portal_pool(game);
            return;
        }
        if (game->portal_player_hidden && game->portal_disappear_ticks) {
            --game->portal_disappear_ticks;
            if (!game->portal_disappear_ticks) game->portal_transition_ready = true;
            step_portal_pool(game);
            return;
        }
        if (game->portal_transition_ready) { step_portal_pool(game); return; }
    }
    dx = game->portal_x - player->x; dy = game->portal_y - player->y;
    distance = hypotf(dx, dy);
    {
        const NtGamePortal *ex = nt_game_portal_first_exit(game);
        if (ex && ex->kind == NT_PORTAL_BIG && distance > 16.0f &&
            !enemy_line_blocked(game, player->x, player->y, game->portal_x, game->portal_y) &&
            (fabsf(dx) > 48.0f || fabsf(dy) > 48.0f)) {
            /* BigPortal/Step_0.gml:30-45: pulls from anywhere in sight at 5 px per tick. */
            game->portal_sucking = true;
            game->portal_entry_rotation -= 30.0f;
            player->x += dx / distance * 5.0f;
            player->y += dy / distance * 5.0f;
            step_portal_pool(game);
            return;
        }
        if (ex && ex->kind == NT_PORTAL_BIG && fabsf(dx) <= 48.0f && fabsf(dy) <= 48.0f) {
            /* BigPortal/Other_7.gml: going round the loop reloads and uncurses every player. */
            game->primary_cursed = game->secondary_cursed = 0u;
            game->reload_frames = game->secondary_reload_frames = 0u;
            if (game->active_player_count > 1u) {
                game->partner.primary_cursed = game->partner.secondary_cursed = 0u;
                game->partner.reload_frames = game->partner.secondary_reload_frames = 0u;
            }
            game->portal_entering = true;
            game->portal_entry_ticks = 31u;
            game->portal_sucking = true;
            step_portal_pool(game);
            return;
        }
    }
    if (distance <= 48.0f) {
        game->portal_sucking = true;
        game->portal_entry_rotation -= 30.0f; /* GML turns Fish while inside half attraction radius. */
    } else {
        game->portal_sucking = false;
        game->portal_entry_rotation = 0.0f;
    }
    if (fabsf(dx) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(dy) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
        step_portal_pool(game);
        return;
    }
    if (distance > 96.0f || distance == 0.0f ||
        enemy_line_blocked(game, player->x, player->y,
            game->portal_x, game->portal_y)) { step_portal_pool(game); return; }
    step = distance > 48.0f ? 2.0f : 5.0f; /* Portal/Create_0.gml:34-35 */
    player->x += dx / distance * step;
    player->y += dy / distance * step;
    if (fabsf(player->x - game->portal_x) <= 16.0f + nt_player_mask_extents[0] &&
        fabsf(player->y - game->portal_y) <= 16.0f + nt_player_mask_extents[2]) {
        if (!game->portal_entering) {
            game->portal_entering = true;
            game->portal_entry_ticks = 31u; /* endgame=30 then Step hides only after decrement < 0. */
            game->portal_sucking = true;
        }
    }
    step_portal_pool(game);
}

static void portal_clear_overlapping_walls(NtGame *game)
{
    /* Portal sprite source bbox is 32x32, centered (sprPortalSpawn.yy:5-8,20,27,92).
       Portal/Collision_Wall calls scrWallDestroy on each overlapping Wall. */
    int x0, x1, y0, y1, x, y;
    if (!game || !game->tiles || !game->map_width || !game->map_height) return;
    if (game->world_on_wall_destroy) {
        game->world_on_wall_destroy(game->world_cb_user, game->portal_x, game->portal_y, 28.0f, false);
    }
    /* Portal/Create_0.gml:14 + PortalShock/Collision_prop.gml:4: destroy props in 44px radius (explosives detonate!) */
    shock_player_grenades(game);
    game->portal_shock_pending = 1u;
    game->portal_shock_x = game->portal_x;
    game->portal_shock_y = game->portal_y;
    x0 = (int)floorf((game->portal_x - 16.0f) / NT_GAME_TILE_SIZE);
    x1 = (int)floorf((game->portal_x + 15.999f) / NT_GAME_TILE_SIZE);
    y0 = (int)floorf((game->portal_y - 16.0f) / NT_GAME_TILE_SIZE);
    y1 = (int)floorf((game->portal_y + 15.999f) / NT_GAME_TILE_SIZE);
    for (y = y0; y <= y1; ++y) for (x = x0; x <= x1; ++x) {
        size_t tile_index;
        NtGameShell *floor_explosion;
        if (x < 0 || y < 0 || x >= game->map_width || y >= game->map_height) continue;
        tile_index = (size_t)y * game->map_width + (size_t)x;
        if (game->tiles[tile_index] != NT_TILE_WALL) continue;
        game->terrain_storage[tile_index] = NT_TILE_FLOOR;
        ++game->portal_terrain_tiles_destroyed;
        (void)floor_explosion;
    }
}
