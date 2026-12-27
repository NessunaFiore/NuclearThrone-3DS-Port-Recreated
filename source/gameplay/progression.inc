/* Rads, levels, mutations, ultras and autoaim.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

size_t nt_game_spawn_rads_ex(NtGame *game, float x, float y, uint16_t amount,
    float src_vx, float src_vy, bool is_prop, bool is_radchest, uint8_t source_kind)
{
    /* scripts/scrRadDrop/scrRadDrop.gml:7-60 + objects/Rad/Create_0.gml:1-12.
       _high = instance_is(self, RadChest) ? 26 : 15; while (_amount > _high) BigRad (+10), else Rad (+1).
       Props share ONE random_angle at speed 16; enemies inherit (direction, speed).
       Each rad adds motion_add(random_angle, random(_amount * 0.5) + 5) and repeat(speed) speed *= 0.9. */
    size_t spawned = 0u;
    uint16_t rem = amount;
    const uint16_t high = is_radchest ? 26u : 15u;
    float base_dir = 0.0f, base_spd = 0.0f;
    uint8_t stalker_bolts = 0u;
    const bool stalker = (game && !is_prop && team_ultra(game, NT_RACE_HORROR, 1u));
    if (!game || amount == 0u) return 0u;
    if (is_prop) {
        base_dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        base_spd = 16.0f;
    } else {
        base_spd = hypotf(src_vx, src_vy);
        base_dir = (base_spd > 0.01f) ? atan2f(-src_vy, src_vx) : 0.0f;
    }
    if (source_kind == 1u) game->rads_spawned_chest += amount;
    else if (source_kind == 2u) game->rads_spawned_prop += amount;
    else game->rads_spawned_enemy += amount;
    while (rem > 0u) {
        void *item = NULL;
        NtHandle h = nt_pool_alloc(&game->rad_pool, &item);
        NtGameRad *r = (NtGameRad *)item;
        float ang, add_spd, vx, vy, spd, dspd;
        int k, steps;
        uint8_t val = (rem > high) ? 10u : 1u;
        if (h.index == UINT16_MAX || !r) break;
        memset(r, 0, sizeof(*r));
        ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        add_spd = rng_range(&game->rng, 0.0f, (float)rem * 0.5f) + 5.0f;
        vx = cosf(base_dir) * base_spd + cosf(ang) * add_spd;
        vy = -sinf(base_dir) * base_spd - sinf(ang) * add_spd;
        spd = hypotf(vx, vy);
        dspd = spd;
        steps = (int)floorf(spd);
        if (steps > 32) steps = 32;
        for (k = 0; k < steps; ++k) dspd *= 0.9f;
        if (spd > 0.001f) {
            vx *= dspd / spd;
            vy *= dspd / spd;
        }
        r->x = x; r->y = y;
        r->vx = vx;
        r->vy = vy;
        r->angle_degrees = rng_range(&game->rng, 0.0f, 360.0f); /* Rad/Create_0.gml:2 */
        r->value = val;
        r->image_index = rng_range(&game->rng, 0.0f, 7.0f);
        r->blink = 30u;
        r->visible = 1u;
        r->active = 1u;
        {
            const uint32_t loops = game->level_hard >= 14u ? (game->level_hard - 14u) / 14u + 1u : 0u;
            const float base_t = 150.0f + rng_range(&game->rng, 0.0f, 30.0f);
            r->alarm_ticks = (uint16_t)ceilf(base_t / ((4.0f + (float)loops) * 0.25f) /
                (nt_game_has_crown(game, NT_CROWN_HASTE) ? 3.0f : 1.0f)); /* Rad/Create_0.gml:9 */
            if (val == 10u && team_ultra(game, NT_RACE_FROG, 1u))
                r->alarm_ticks = (uint16_t)(r->alarm_ticks + 40u);
        }
        game->rad_generations[h.index] = h.generation;
        if (team_ultra(game, NT_RACE_FROG, 1u)) {
            if (val == 10u) frog_gas_cloud(game, x, y, 4u);
            else if (nt_rng_bounded(&game->rng, 100u) < 33u) frog_gas_cloud(game, x, y, 1u);
        }
        /* Horror Ultra A: Stalker (scrRadDrop.gml:46-60): enemies explode in HorrorBullets! */
        if (stalker && stalker_bolts < 4u) {
            void *pslot = NULL;
            NtHandle ph = nt_pool_alloc(&game->projectile_pool, &pslot);
            NtGameProjectile *pr = (NtGameProjectile *)pslot;
            if (ph.index != UINT16_MAX && pr) {
                const float bang = atan2f(-vy, vx);
                memset(pr, 0, sizeof(*pr));
                pr->x = x; pr->y = y;
                pr->vx = cosf(bang) * 9.0f;
                pr->vy = -sinf(bang) * 9.0f;
                pr->angle_degrees = bang * 180.0f / NT_PI;
                pr->damage = 3.0f;
                pr->knockback = 1.0f;
                pr->special_kind = NT_SHOT_HORROR_BEAM; /* HorrorBullet */
                pr->lifetime_ticks = 45u;
                ++stalker_bolts;
            }
        }
        rem = (uint16_t)(rem - val);
        ++spawned;
    }
    return spawned;
}

size_t nt_game_spawn_rads(NtGame *game, float x, float y, uint16_t amount)
{
    return nt_game_spawn_rads_ex(game, x, y, amount, 0.0f, 0.0f, false, false, 0u);
}

/* Rad/Collision_ProtoStatue.gml + ProtoStatue/Step_0.gml:4-13: each rad counts once. */
static void proto_statue_eat_rad(NtGame *game)
{
    ++game->proto_statue_rad;
    if (game->proto_statue_rad > 24u && !game->proto_statue_charged) {
        game->proto_statue_charged = 1u;
        game->proto_statue_hp = (int16_t)(game->proto_statue_hp / 2);
        if (game->proto_statue_hp < 1) game->proto_statue_hp = 1;
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x - 24.0f, game->proto_statue_y, false);
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN,
            game->proto_statue_x + 24.0f, game->proto_statue_y, false);
    }
}

static const float rad_mask[4] = {4.0f, 3.0f, 4.0f, 3.0f}; /* mskRad 8x8 */

/* Rad/Step_0.gml mp_potential_step(target, 12, 0): walls are solid, so the rad turns around
   them in 10 degree steps and stays where it is when no direction is free. */
static void rad_step_toward(const NtGame *game, NtGameRad *r, float tx, float ty)
{
    const float dx = tx - r->x, dy = ty - r->y, dist = hypotf(dx, dy);
    const float step = dist < 12.0f ? dist : 12.0f;
    const float base = atan2f(dy, dx);
    unsigned k;
    if (dist <= 0.01f) return;
    for (k = 0u; k <= 34u; ++k) {
        const float turn = (float)((k + 1u) / 2u) * ((k & 1u) ? 1.0f : -1.0f) * (NT_PI / 18.0f);
        const float nx = r->x + cosf(base + turn) * step, ny = r->y + sinf(base + turn) * step;
        if (!projectile_wall_at(game, nx, ny, rad_mask) &&
            !projectile_wall_at(game, (r->x + nx) * 0.5f, (r->y + ny) * 0.5f, rad_mask)) {
            r->x = nx;
            r->y = ny;
            return;
        }
    }
}

/* A flying rad: Collision_Wall bounces it (move_bounce_solid); short steps so none is skipped. */
static void rad_move(const NtGame *game, NtGameRad *r)
{
    const unsigned n = (unsigned)ceilf(hypotf(r->vx, r->vy) / 4.0f);
    const bool stuck = projectile_wall_at(game, r->x, r->y, rad_mask); /* let it out */
    float sx, sy;
    unsigned k;
    if (!n) return;
    sx = r->vx / (float)n;
    sy = r->vy / (float)n;
    for (k = 0u; k < n; ++k) {
        if (stuck || !projectile_wall_at(game, r->x + sx, r->y, rad_mask)) r->x += sx;
        else { r->vx = -r->vx; sx = -sx; }
        if (stuck || !projectile_wall_at(game, r->x, r->y + sy, rad_mask)) r->y += sy;
        else { r->vy = -r->vy; sy = -sy; }
    }
}

static void update_rads(NtGame *game)
{
    /* objects/Rad/Step_0.gml:4-45 & Alarm_0.gml:1-6. */
    size_t i;
    const NtEntity *player = nt_game_player(game);
    const float attract_dist = 80.0f + (nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? 60.0f : 0.0f);
    const bool no_rad_attract = (game->players[0].active && game->players[0].horrornorad_ticks > 0u);
    for (i = 0; i < NT_GAME_RAD_CAPACITY; ++i) {
        NtGameRad *r = &game->rad_storage[i];
        float spd;
        if (!game->rad_used[i] || !r->active) continue;
        player = (ai_ref_at(game, r->x, r->y), nt_game_player(game)); /* co-op: the nearest player */
        r->image_index += (r->image_index < 1.0f) ? rng_range(&game->rng, 0.0f, 0.04f) : 0.4f;
        if (r->image_index >= 7.0f) r->image_index -= 7.0f;
        if (r->alarm_ticks > 0u) {
            --r->alarm_ticks;
        } else {
            if (r->blink > 0u) {
                r->visible ^= 1u;
                --r->blink;
                r->alarm_ticks = 2u;
            } else {
                NtHandle h = {(uint16_t)i, game->rad_generations[i]};
                r->active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
                continue;
            }
        }
        float hx = 0.0f, hy = 0.0f;
        spd = hypotf(r->vx, r->vy);
        if (spd > 0.0f) {
            rad_move(game, r);
            if (spd > 0.2f) {
                const float ns = spd - 0.2f;
                r->vx *= ns / spd;
                r->vy *= ns / spd;
            } else {
                r->vx = r->vy = 0.0f;
            }
        } else if (game->proto_statue_active && game->proto_statue_opened &&
            hypotf(game->proto_statue_x - r->x, game->proto_statue_y - r->y) < 170.0f &&
            !enemy_line_blocked(game, r->x, r->y, game->proto_statue_x, game->proto_statue_y)) {
            /* Rad/Step_0.gml:10-11,24-27: an opened statue pulls resting rads before the player does. */
            const float dx = game->proto_statue_x - r->x, dy = game->proto_statue_y - r->y;
            const float dist = hypotf(dx, dy);
            if (dist > 24.0f) {
                rad_step_toward(game, r, game->proto_statue_x, game->proto_statue_y);
            } else {
                NtHandle h = {(uint16_t)i, game->rad_generations[i]};
                proto_statue_eat_rad(game);
                r->active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
                continue;
            }
        } else if (rad_horror_target(game, r->x, r->y, &hx, &hy)) {
            NtGameEnemy *horror = rad_horror_target(game, r->x, r->y, &hx, &hy);
            const float dx = hx - r->x, dy = hy - r->y, dist = hypotf(dx, dy);
            if (dist > 16.0f) {
                rad_step_toward(game, r, hx, hy);
            } else {
                NtHandle h = {(uint16_t)i, game->rad_generations[i]};
                ++horror->extra_raddrop;
                emit_sfx(game, NT_SND_sndRadPickup, NT_SFX_PLAY);
                /* Rad/Collision_HostileHorror: the same RadEat flash as a player picking it up. */
                spawn_weapon_fx(game, r->value >= 10u ? NT_FX_BIG_RAD_EAT : NT_FX_RAD_EAT, r->x + rng_range(&game->rng, -3.0f, 3.0f),
                    r->y + rng_range(&game->rng, -3.0f, 3.0f), 0.0f, 0.0f, 0.0f, 12u);
                r->active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
                continue;
            }
        } else if (player && player->hp > 0) {
            const float dx = player->x - r->x, dy = player->y - r->y;
            const float dist = hypotf(dx, dy);
            if ((dist < attract_dist && !no_rad_attract) || game->portal_active) {
                rad_step_toward(game, r, player->x, player->y);
            }
        }
        /* Rad/Step_0.gml:4: "if (speed > 0) exit" - a flying rad is not picked up. */
        if (r->vx != 0.0f || r->vy != 0.0f) continue;
        if ((player && player->hp > 0 && hypotf(player->x - r->x, player->y - r->y) <= 12.0f) ||
            (game->portal_active && hypotf(game->portal_x - r->x, game->portal_y - r->y) <= 20.0f)) {
            NtHandle h = {(uint16_t)i, game->rad_generations[i]};
            const float jx = rng_range(&game->rng, -3.0f, 3.0f);
            const float jy = rng_range(&game->rng, -3.0f, 3.0f);
            nt_game_add_rads(game, r->value);
            spawn_weapon_fx(game, r->value >= 10u ? NT_FX_BIG_RAD_EAT : NT_FX_RAD_EAT, r->x + jx, r->y + jy, 0.0f, 0.0f, 0.0f, 12u);
            r->active = 0u;
            (void)nt_pool_release(&game->rad_pool, h);
        }
    }
    game->ai_ref_valid = 0u;
}

bool nt_game_begin_mutation_screen(NtGame *game)
{
    /* objects/LevCont/Create_0.gml:68-130 + scripts/scrDecideSkill/scrDecideSkill.gml:1-17.
       Uses dedicated game->mutation_rng (separate from combat rng & levelgen seed). */
    uint8_t count = 0u;
    unsigned slot, tries;
    const unsigned max_offers = nt_game_has_crown(game, NT_CROWN_DESTINY) ? 1u :
        (4u + (game && team_race(game, NT_RACE_HORROR) ? 1u : 0u));
    if (!game) return false;
    if (game->skillpoints == 0u && game->ultrapoints > 0u)
        return nt_game_begin_ultra_screen(game);
    if (game->skillpoints == 0u) return false;
    game->ultra_screen_active = 0u;
    game->mutation_offer_count = 0u;
    for (slot = 0u; slot < max_offers && slot < NT_GAME_MUTATION_OFFER_MAX; ++slot) {
        uint8_t chosen = 0u;
        for (tries = 0u; tries < 100u; ++tries) {
            const uint8_t cand = (uint8_t)(1u + nt_rng_bounded(&game->mutation_rng, NT_MUTATION_COUNT));
            bool dup = false;
            unsigned j;
            if (cand == NT_MUT_HEAVY_HEART || game->mutations[cand]) continue;
            if (cand == NT_MUT_LAST_WISH && nt_game_has_crown(game, NT_CROWN_DESTINY))
                continue; /* scrSkills.gml:196 */
            for (j = 0u; j < count; ++j) if (game->mutation_offers[j] == cand) { dup = true; break; }
            if (!dup) { chosen = cand; break; }
        }
        if (!chosen && slot == 0u && !nt_game_has_crown(game, NT_CROWN_DESTINY))
            chosen = NT_MUT_LAST_WISH;
        if (!chosen) break;
        game->mutation_offers[count++] = chosen;
    }
    if (!game->mutations[NT_MUT_HEAVY_HEART] && !game->heavyheart_offered &&
        game->heavyheart_count >= 3u && count > 0u) {
        game->heavyheart_offered = 1u; /* GameCont.wantheavy: it is offered once per run */
        game->mutation_offers[0] = NT_MUT_HEAVY_HEART; /* LevCont/Create_0.gml:91-99 */
    }
    game->mutation_offer_count = count;
    game->mutation_screen_active = count > 0u ? 1u : 0u;
    return game->mutation_screen_active != 0u;
}

static void mutation_player_effect(NtGame *game, void *arg)
{
    const uint8_t mid = *(const uint8_t *)arg;
    NtEntity *player;
    player = nt_entity_get(&game->entities, game->player);
    if (mid == NT_MUT_RHINO_SKIN) {
        /* scrSkills.gml:255-262: max_hp += 4, hp += 4 */
        game->player_max_hp += 4.0f;
        if (player) { player->hp += 4; game->player_last_hp = (float)player->hp; }
    } else if (mid == NT_MUT_LAST_WISH) {
        /* scrSkills.gml:275-302: full HP, +200 Bullets, +20 Shells/Bolts/Explo/Energy, uncurse */
        uint8_t at;
        if (player) { player->hp = (int16_t)game->player_max_hp; game->player_last_hp = game->player_max_hp; }
        grant_ammo_amount(game, 1u, 200u);
        for (at = 2u; at <= 5u; ++at) grant_ammo_amount(game, at, 20u);
        game->primary_cursed = 0u;
        game->secondary_cursed = 0u;
        if (game->player_race_id == NT_RACE_ROGUE) game->players[0].rogue_ammo = game->players[0].rogue_ammo_max;
        if (game->players[0].headloses) { /* Chicken gets back the max HP her lost heads cost */
            game->players[0].max_hp = (uint8_t)(game->players[0].max_hp + game->players[0].headloses);
            game->player_max_hp += (float)game->players[0].headloses;
            game->players[0].headloses = 0u;
        }
    } else if (mid == NT_MUT_THRONE_BUTT) {
        game->players[0].throne_butt_hook = 1u;
    } else if (mid == NT_MUT_HAMMERHEAD) {
        game->hammerhead_charges = 25u;
    } else if (mid == NT_MUT_STRONG_SPIRIT) {
        game->strong_spirit_ready = 1u;
        game->strong_spirit_can_refill = 0u;
        game->strong_spirit_index = 0.0f;
        if (player) spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, player->x, player->y, 12u);
        emit_sfx(game, NT_SND_sndStrongSpiritGain, NT_SFX_PLAY);
    }
}

bool nt_game_apply_mutation_direct(NtGame *game, uint8_t mid)
{
    const NtMutationData *md = nt_mutation_by_id(mid);
    if (!game || !md) return false;
    if (!game->mutations[mid]) {
        game->mutations[mid] = 1u;
        if (game->mutation_order_count < NT_MUTATION_COUNT)
            game->mutation_order[game->mutation_order_count++] = mid;
        if (game->patience_pick && mid != NT_MUT_PATIENCE) { /* LevCont.placeonpatience */
            game->patience_skill = mid;
            game->patience_pick = 0u;
        }
        if (md->is_weapon_mutation) ++game->heavyheart_count;
    }
    if (mid == NT_MUT_PATIENCE) game->patience_pending = 1u;
    for_each_player(game, mutation_player_effect, &mid);
    return true;
}

void nt_game_debug_level_up(NtGame *game)
{
    if (!game) return;
    if (game->level < 10u) {
        nt_game_add_rads(game, game->max_rad - game->rad);
    } else {
        ++game->skillpoints;
    }
    if ((game->skillpoints > 0u || game->ultrapoints > 0u) && !game->mutation_screen_active)
        (void)nt_game_begin_mutation_screen(game);
}

bool nt_game_debug_toggle_mutation(NtGame *game, uint8_t mut_id)
{
    uint8_t i, j;
    if (!game || mut_id == 0u || mut_id > NT_MUTATION_COUNT) return false;
    if (!game->mutations[mut_id]) {
        return nt_game_apply_mutation_direct(game, mut_id);
    }
    game->mutations[mut_id] = 0u;
    if (game->patience_skill == mut_id) game->patience_skill = 0u;
    for (i = 0u; i < game->mutation_order_count; ++i) {
        if (game->mutation_order[i] == mut_id) {
            for (j = i; (uint8_t)(j + 1u) < game->mutation_order_count; ++j)
                game->mutation_order[j] = game->mutation_order[j + 1u];
            --game->mutation_order_count;
            break;
        }
    }
    if (mut_id == NT_MUT_RHINO_SKIN && game->player_max_hp > 4.0f) {
        NtEntity *pl = nt_entity_get(&game->entities, game->player);
        game->player_max_hp -= 4.0f;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            game->player_last_hp = game->player_max_hp;
        }
    } else if (mut_id == NT_MUT_STRONG_SPIRIT) {
        game->strong_spirit_ready = 0u;
    } else if (mut_id == NT_MUT_HAMMERHEAD) {
        game->hammerhead_charges = 0u;
    }
    return true;
}

bool nt_game_debug_remove_last_mutation(NtGame *game)
{
    if (!game || game->mutation_order_count == 0u) return false;
    return nt_game_debug_toggle_mutation(game, game->mutation_order[game->mutation_order_count - 1u]);
}

bool nt_game_debug_set_ultra(NtGame *game, uint8_t ultra_id)
{
    uint8_t max_u;
    if (!game) return false;
    max_u = (game->player_race_id == NT_RACE_HORROR) ? 3u : 2u;
    if (ultra_id > max_u) ultra_id = 0u;
    if (ultra_id && ultra_id != game->players[0].ultra_id_hook) apply_player_ultra(game, ultra_id);
    else game->players[0].ultra_id_hook = ultra_id;
    return true;
}

bool nt_game_debug_spawn_rad_source(NtGame *game, uint8_t kind)
{
    static const char *const k_sources[6] = {
        "RadChest", "RadChestBig", "RadMaggotChest", "Bandit", "Scorpion", "GoldScorpion"
    };
    const NtEntity *pl;
    float sx, sy;
    if (!game) return false;
    pl = nt_game_player(game);
    if (!pl) return false;
    sx = pl->x + 36.0f;
    sy = pl->y;
    if (blocked(game, sx, sy)) { sx = pl->x - 36.0f; }
    if (blocked(game, sx, sy)) { sx = pl->x; sy = pl->y + 36.0f; }
    if (blocked(game, sx, sy)) { sx = pl->x; sy = pl->y; }
    return nt_game_spawn_enemy(game, k_sources[kind % 6u], sx, sy,
        nt_rng_next(&game->rng));
}

void nt_game_setup_ability_test_scene(NtGame *game)
{
    /* One open 20x14 arena: shooting enemies (shield, telekinesis, allies, beam), a pillar
       (traps, line of sight), still corpses (Melting), pickups and a second weapon. */
    static const struct { const char *name; float x, y; } foes[5] = {
        { "Bandit", 12.5f, 4.5f }, { "Bandit", 12.5f, 10.5f }, { "Bandit", 16.5f, 7.5f },
        { "Scorpion", 15.5f, 2.5f }, { "Maggot", 9.5f, 11.5f } };
    static const struct { const char *name; float x, y; } bodies[4] = {
        { "Bandit", 7.5f, 4.5f }, { "Bandit", 8.5f, 4.5f },
        { "Scorpion", 7.5f, 9.5f }, { "Bandit", 8.5f, 9.5f } };
    static uint8_t tiles[20u * 14u];
    const float t = (float)NT_GAME_TILE_SIZE;
    uint16_t tx, ty;
    size_t i;
    if (!game) return;
    memset(tiles, NT_TILE_WALL, sizeof(tiles));
    for (ty = 1u; ty < 13u; ++ty)
        for (tx = 1u; tx < 19u; ++tx) tiles[ty * 20u + tx] = NT_TILE_FLOOR;
    for (ty = 5u; ty <= 6u; ++ty) tiles[ty * 20u + 10u] = NT_TILE_WALL;
    nt_game_set_level(game, tiles, 20u, 14u, 4u, 7u);
    game->ability_test_active = 1u;
    game->secondary_weapon_id = 5u; /* Shotgun: Robot, Steroids and Chicken need two */
    for (i = 0; i < 5u; ++i)
        (void)spawn_enemy_with_flags(game, foes[i].name, foes[i].x * t, foes[i].y * t,
            201u + (uint32_t)i, 0u);
    for (i = 0; i < 4u; ++i) {
        NtGameCorpse *cp = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
        if (!cp) break;
        memset(cp, 0, sizeof(*cp));
        cp->x = bodies[i].x * t; cp->y = bodies[i].y * t;
        cp->name = bodies[i].name;
        cp->frame_count = 1u;
        cp->active = 1u;
        cp->animation_done = 1u;
    }
    (void)add_pickup_typed(game, NT_PICKUP_HEALTH, 3.5f * t, 2.5f * t, 14.0f, 0u, 2, 0u);
    (void)add_pickup_typed(game, NT_PICKUP_AMMO, 3.5f * t, 11.5f * t, 14.0f, 0u, 32, 1u);
    (void)nt_game_spawn_rads(game, 6.5f * t, 2.5f * t, 5u);
}

size_t nt_game_format_ability_debug(const NtGame *game, bool english, char *out, size_t out_size)
{
    const NtPlayerState *ps;
    const NtPlayableCharacter *ch;
    const char *state;
    unsigned timer, cost = 0u, allies = 0u, traps = 0u, i;
    int n;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!game) return 0u;
    ps = &game->players[0];
    ch = nt_playable_character_by_id(game->player_race_id);
    if (!ch) return 0u;
    if (ps->ability_state == NT_ABILITY_ACTIVE) state = english ? "ACTIVE" : "ACTIVA";
    else if (ps->ability_state == NT_ABILITY_COOLDOWN) state = english ? "WAIT" : "ESPERA";
    else if (ps->ability_state == NT_ABILITY_EMPTY) state = english ? "EMPTY" : "VACIA";
    else state = english ? "READY" : "LISTA";
    /* T is the value that ends the ability for each mutant. */
    if (ch->race_id == NT_RACE_FISH) timer = ps->roll_ticks;
    else if (ch->race_id == NT_RACE_CRYSTAL) timer = (unsigned)ps->shield_time;
    else if (ch->race_id == NT_RACE_HORROR) timer = ps->horror_beam_ticks;
    else if (ch->race_id == NT_RACE_ROGUE) timer = ps->rogue_ammo;
    else timer = ps->ability_timer;
    for (i = 0u; i < NT_GAME_ALLY_CAPACITY; ++i) if (game->allies[i].active) ++allies;
    for (i = 0u; i < NT_GAME_SNARE_CAPACITY; ++i) if (game->snares[i].active) ++traps;
    if (ch->race_id == NT_RACE_HORROR) cost = 1u + ((unsigned)ps->horror_beam_ticks * 3u) / 100u;
    else if (ch->race_id == NT_RACE_REBEL)
        cost = (allies || nt_game_has_ultra(game, NT_RACE_REBEL, 2u)) ? 2u : 1u;
    else if (ch->race_id == NT_RACE_ROGUE) cost = 1u;
    else if (ch->race_id == NT_RACE_VENUZ) {
        const NtWeaponData *w = nt_game_current_weapon(game);
        if (w) cost = (unsigned)w->ammo_cost * (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) ? 4u : 2u);
    }
    n = snprintf(out, out_size, "%s %s T%u C%u A%u S%u P%u", ch->name, state, timer, cost,
        allies, traps, (unsigned)game->projectile_pool.live);
    return (n > 0 && (size_t)n < out_size) ? (size_t)n : strlen(out);
}

void nt_game_setup_trajectory_test_scene(NtGame *game)
{
    /* Revision 5 Etapa B: deterministic 16x12 arena (32 px/tile) with 4 trajectory test scenarios:
       1) Wall between player (tx=5,ty=8 -> x=176,y=272) and enemy (tx=8,ty=8 -> x=272,y=272) -> wall at tx=7
       2) Side enemy at (x=224,y=192) (+48 px right) while firing straight UP (90 deg)
       3) Corner enemy behind L-wall at (tx=11,ty=4) (no LOS from player)
       4) Low-HP Maggot target at (tx=5,ty=4) directly above player for mid-flight kill test */
    static uint8_t s_traj_tiles[16u * 12u];
    uint16_t tx, ty;
    int widx;
    if (!game) return;
    memset(s_traj_tiles, NT_TILE_WALL, sizeof(s_traj_tiles));
    for (ty = 1u; ty < 11u; ++ty) {
        for (tx = 1u; tx < 15u; ++tx) s_traj_tiles[ty * 16u + tx] = NT_TILE_FLOOR;
    }
    for (ty = 6u; ty <= 10u; ++ty) s_traj_tiles[ty * 16u + 7u] = NT_TILE_WALL;
    for (tx = 9u; tx <= 12u; ++tx) s_traj_tiles[5u * 16u + tx] = NT_TILE_WALL;
    for (ty = 3u; ty <= 5u; ++ty) s_traj_tiles[ty * 16u + 9u] = NT_TILE_WALL;
    nt_game_set_level(game, s_traj_tiles, 16u, 12u, 5u, 8u);
    game->trajectory_test_active = 1u;
    widx = weapon_index_by_id(6u); /* wep_crossbow (Bolt) */
    if (widx >= 0) {
        game->weapon_index = (size_t)widx;
    }
    if (!nt_game_has_mutation(game, NT_MUT_BOLT_MARROW))
        (void)nt_game_apply_mutation_direct(game, NT_MUT_BOLT_MARROW);
    (void)spawn_enemy_with_flags(game, "Bandit", 8.5f * 32.0f, 8.5f * 32.0f, 101u, 0u);
    (void)spawn_enemy_with_flags(game, "Bandit", 5.5f * 32.0f + 48.0f, 6.0f * 32.0f, 102u, 0u);
    (void)spawn_enemy_with_flags(game, "Bandit", 11.5f * 32.0f, 4.0f * 32.0f, 103u, 0u);
    (void)spawn_enemy_with_flags(game, "Maggot", 5.5f * 32.0f, 4.0f * 32.0f, 104u, 0u);
}

size_t nt_game_format_rad_debug_hud(const NtGame *game, bool english,
    char *line1, size_t cap1, char *line2, size_t cap2)
{
    int n1 = 0, n2 = 0;
    const uint8_t ult = game ? game->players[0].ultra_id_hook : 0u;
    if (!game || !line1 || !cap1 || !line2 || !cap2) return 0u;
    if (english) {
        n1 = snprintf(line1, cap1, "L%u RAD %lu/%lu COL:%lu M:%u U:%u",
            (unsigned)game->level, (unsigned long)game->rad, (unsigned long)game->max_rad,
            (unsigned long)game->rads_collected_total,
            (unsigned)game->mutation_order_count, (unsigned)ult);
        n2 = snprintf(line2, cap2, "SRC E:%lu C:%lu P:%lu%s",
            (unsigned long)game->rads_spawned_enemy,
            (unsigned long)game->rads_spawned_chest,
            (unsigned long)game->rads_spawned_prop,
            game->trajectory_test_active ? " [TRAJ]" : "");
    } else {
        n1 = snprintf(line1, cap1, "N%u RAD %lu/%lu REC:%lu M:%u U:%u",
            (unsigned)game->level, (unsigned long)game->rad, (unsigned long)game->max_rad,
            (unsigned long)game->rads_collected_total,
            (unsigned)game->mutation_order_count, (unsigned)ult);
        n2 = snprintf(line2, cap2, "ORG E:%lu C:%lu P:%lu%s",
            (unsigned long)game->rads_spawned_enemy,
            (unsigned long)game->rads_spawned_chest,
            (unsigned long)game->rads_spawned_prop,
            game->trajectory_test_active ? " [TRAY]" : "");
    }
    return (n1 > 0 ? (size_t)n1 : 0u) + (n2 > 0 ? (size_t)n2 : 0u);
}

bool nt_game_select_mutation_offer(NtGame *game, uint8_t offer_index)
{
    /* objects/SkillIcon/Other_10.gml:3-7 + scripts/scrSkills/scrSkills.gml:207-250. */
    uint8_t mid;
    if (!game || !game->mutation_screen_active || offer_index >= game->mutation_offer_count) return false;
    if (game->ultra_screen_active) return nt_game_select_ultra_offer(game, offer_index);
    mid = game->mutation_offers[offer_index];
    if (!nt_game_apply_mutation_direct(game, mid)) return false;
    /* SkillIcon/Other_10.gml:6 */
    emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisShoot : nt_game_mutation_sound(mid),
        NT_SFX_PLAY);
    if (game->skillpoints > 0u) --game->skillpoints;
    if (game->skillpoints > 0u) {
        (void)nt_game_begin_mutation_screen(game);
    } else {
        game->mutation_screen_active = 0u;
        game->mutation_offer_count = 0u;
    }
    return true;
}

void nt_game_clear_transients(NtGame *game)
{
    if (game) {
        size_t ri;
        clear_level_transients(game);
        for (ri = 0; ri < NT_GAME_RAD_CAPACITY; ++ri) {
            if (game->rad_used[ri]) {
                NtHandle h = {(uint16_t)ri, game->rad_generations[ri]};
                game->rad_storage[ri].active = 0u;
                (void)nt_pool_release(&game->rad_pool, h);
            }
        }
        game->level_up_fx_ticks = 0u;
    }
}
