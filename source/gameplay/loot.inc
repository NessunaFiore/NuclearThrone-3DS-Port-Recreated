/* What drops: weapon and ammo rolls, chests of the level, enemy drops. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static int weapon_index_by_id(uint16_t id)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == id) return (int)i;
    return -1;
}

uint16_t nt_game_decide_weapon(NtGame *game, int extra, bool curse)
{
    /* scripts/scrDecideWep/scrDecideWep.gml:1-60: full 117-weapon GML drop table
       filtered by drop_area <= level_hard + extra, curse tier_min and held weapons.
       Golden weapons follow their own drop_area like any other. */
    uint16_t candidates[128];
    size_t count = 0, i;
    const NtWeaponData *primary = game ? current_weapon(game) : NULL;
    const uint16_t held_a = primary ? primary->id : 0u;
    const uint16_t held_b = game ? game->secondary_weapon_id : 0u;
    const bool hardmode = game && game->hardmode;
    const int base = game ? (int)game->level_hard + extra : extra;
    int tier_max = (hardmode ? (base - 13) / 3 : base) +
        (game && team_race(game, NT_RACE_ROBOT) ? 1 : 0); /* scrDecideWep.gml:13-17 */
    int tier_min = -1;
    const bool allow_dup = (game && team_race(game, NT_RACE_STEROIDS)); /* scrDecideWep.gml:34 */
    if (curse) /* median(3, 1, tier_max + extra) */
        tier_min = tier_max + extra < 1 ? 1 : (tier_max + extra > 3 ? 3 : tier_max + extra);
    if (game && team_ultra(game, NT_RACE_ROBOT, 1u)) /* Refined Taste: median(6, 1, ...) */
        tier_min = tier_max + extra < 1 ? 1 : (tier_max + extra > 6 ? 6 : tier_max + extra);
    if (tier_min > tier_max) tier_max = tier_min + 1;
    for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
        const NtWeaponData *w = &nt_arsenal_weapons[i];
        if (!w->implemented) continue;
        if (game && game->tutorial_hold && /* scrDecideWep.gml:38 */
            (w->ammo_type == 0u || w->ammo_type == 4u)) continue;
        if (w->drop_area < 0) continue;
        if (w->drop_area < tier_min || w->drop_area > tier_max) continue;
        if (w->id == 104u && !curse) continue; /* wep_super_disc_gun: cursed only */
        if ((w->id == 122u || w->id == 123u) && !hardmode) continue; /* golden nuke/disc */
        if (w->id == 125u && !nt_game_has_crown(game, NT_CROWN_GUNS)) continue; /* wep_gun_gun */
        candidates[count++] = w->id;
    }
    if (!count) {
        for (i = 0; i < nt_arsenal_weapon_count && count < 128u; ++i) {
            const NtWeaponData *w = &nt_arsenal_weapons[i];
            if (!w->implemented || w->drop_area < 0 || w->is_golden) continue;
            if (w->id == held_a || w->id == held_b) continue;
            candidates[count++] = w->id;
        }
    }
    if (!count) return nt_slice_weapons[0].id;
    if (!game) return candidates[0];
    /* scrDecideWep.gml: draws again while the player holds the pick, so two players only differ then. */
    for (i = 0; i < 64u; ++i) {
        const uint16_t id = candidates[nt_rng_bounded(&game->weapon_rng, (uint32_t)count)];
        if (allow_dup || (id != held_a && id != held_b)) return id;
    }
    return candidates[0];
}

void nt_game_cycle_arsenal_weapon(NtGame *game, int delta)
{
    size_t n;
    if (!game || nt_arsenal_weapon_count == 0u) return;
    n = nt_arsenal_weapon_count;
    if (delta >= 0) game->weapon_index = (game->weapon_index + (size_t)delta) % n;
    else game->weapon_index = (game->weapon_index + n - ((size_t)(-delta) % n)) % n;
    game->reload_frames = 0u;
}

static uint16_t decide_slice_weapon(NtGame *game, int extra)
{
    return nt_game_decide_weapon(game, extra, false);
}

static uint8_t decide_ammo_type(NtGame *game, bool prioritize_primary)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:34-66 (scrAmmoDecideType). */
    const NtWeaponData *w1 = current_weapon(game);
    const NtWeaponData *w2 = game && game->secondary_weapon_id ?
        nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    const uint8_t t1 = (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u) ? w1->ammo_type : 0u;
    const uint8_t t2 = (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u) ? w2->ammo_type : 0u;
    if (t1 && t2 && t1 != t2) {
        const float r1 = nt_game_ammo_cap(game, t1) ?
            (float)game->ammo[t1] / (float)nt_game_ammo_cap(game, t1) : 1.0f;
        const float r2 = nt_game_ammo_cap(game, t2) ?
            (float)game->ammo[t2] / (float)nt_game_ammo_cap(game, t2) : 1.0f;
        if (prioritize_primary && nt_rng_bounded(&game->rng, 2u) == 0u) return t1;
        return r1 <= r2 ? t1 : t2;
    }
    if (t1) return t1;
    if (t2) return t2;
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

static uint8_t decide_ammo_type_mystery(NtGame *game)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:68-82 (scrAmmoDecideTypeMystery). */
    uint8_t types[5];
    size_t count = 0, t;
    for (t = 1u; t <= 5u; ++t)
        if (game->ammo[t] < nt_game_ammo_cap(game, (uint8_t)t)) types[count++] = (uint8_t)t;
    if (count) return types[nt_rng_bounded(&game->rng, (uint32_t)count)];
    return (uint8_t)(1u + nt_rng_bounded(&game->rng, 5u));
}

uint16_t nt_game_ammo_cap(const NtGame *game, uint8_t ammo_type)
{
    /* scripts/scrAmmoInit/scrAmmoInit.gml:131: Back Muscle raises cap (255->555 Bullets, 55->99 others). */
    if (ammo_type < 1u || ammo_type > 5u) return 0u;
    if (game && nt_game_has_mutation(game, NT_MUT_BACK_MUSCLE))
        return ammo_type == 1u ? 555u : 99u;
    return nt_ammo_type_capacity[ammo_type];
}

static bool find_free_spot(const NtGame *game, float *x, float *y)
{
    unsigned ring, step;
    if (!blocked(game, *x, *y)) return true;
    for (ring = 1u; ring <= 24u; ++ring) {
        const float radius = (float)ring * 4.0f;
        for (step = 0u; step < 12u; ++step) {
            const float ang = ((float)step * 30.0f) * 0.01745329252f;
            const float nx = *x + cosf(ang) * radius, ny = *y - sinf(ang) * radius;
            if (!blocked(game, nx, ny)) { *x = nx; *y = ny; return true; }
        }
    }
    return false;
}

/* scrPopChests.gml:29-55: of a chest type's makers, repeatedly drop the one
   nearest to a random point within 250px of the start until one is left. */
static bool pick_maker_chest(const NtGame *game, const uint8_t *flags, size_t limit,
    uint8_t mark, const size_t *used_cells, size_t used_count, NtRng *rng, size_t *out_cell)
{
    const NtEntity *player = nt_game_player(game);
    uint16_t cells[64];
    size_t n = 0u, i, u;
    for (i = 0; i < limit && n < 64u; ++i) {
        const uint8_t f = flags[i];
        const uint8_t kind = (uint8_t)(f & (NT_CANDIDATE_MARK_WEAPON | NT_CANDIDATE_MARK_AMMO));
        if (!(f & NT_CANDIDATE_CHEST) || (mark ? !(kind & mark) : kind != 0u)) continue;
        for (u = 0; u < used_count; ++u) if (used_cells[u] == i) break;
        if (u == used_count) cells[n++] = (uint16_t)i;
    }
    if (!n) return false;
    while (n > 1u) {
        const float ox = (player ? player->x : 0.0f) + (float)nt_rng_bounded(rng, 501u) - 250.0f;
        const float oy = (player ? player->y : 0.0f) + (float)nt_rng_bounded(rng, 501u) - 250.0f;
        size_t worst = 0u;
        float best = -1.0f;
        for (i = 0; i < n; ++i) {
            const float dx = (float)(cells[i] % game->map_width) * NT_GAME_TILE_SIZE + 16.0f - ox;
            const float dy = (float)(cells[i] / game->map_width) * NT_GAME_TILE_SIZE + 16.0f - oy;
            const float d = dx * dx + dy * dy;
            if (best < 0.0f || d < best) { best = d; worst = i; }
        }
        cells[worst] = cells[--n];
    }
    *out_cell = cells[0];
    return true;
}

static bool pick_chest_cell(const NtGame *game, const uint8_t *flags, size_t count,
    uint8_t mark, const size_t *used_cells, size_t used_count, NtRng *rng, size_t *out_cell)
{
    const NtEntity *player = nt_game_player(game);
    const size_t limit = count < (size_t)game->map_width * game->map_height ?
        count : (size_t)game->map_width * game->map_height;
    int pass;
    if (pick_maker_chest(game, flags, limit, mark, used_cells, used_count, rng, out_cell))
        return true;
    /* No maker of that type: the port still places the chest (the GML fallback,
       scrReplacePropWithChest, compares against infinity and never runs). */
    for (pass = 0; pass < 3; ++pass) {
        size_t i, best_count = 0, selected = limit;
        uint32_t best_distance = 0u;
        for (i = 0; i < limit; ++i) {
            uint32_t x, y, distance;
            size_t u;
            bool taken = false;
            if (pass == 0 && !(flags[i] & NT_CANDIDATE_CHEST)) continue;
            if (pass == 1 && !(flags[i] & NT_CANDIDATE_PROP)) continue;
            if (pass == 2 && (!game->tiles || game->tiles[i] != NT_TILE_FLOOR)) continue;
            for (u = 0; u < used_count; ++u) if (used_cells[u] == i) { taken = true; break; }
            if (taken) continue;
            x = (uint32_t)(i % game->map_width);
            y = (uint32_t)(i / game->map_width);
            for (u = 0; u < NT_GAME_PICKUP_CAPACITY; ++u) {
                const NtGamePickup *p = &game->pickup_storage[u];
                if (game->pickup_used[u] &&
                    fabsf(p->x - ((float)x * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f &&
                    fabsf(p->y - ((float)y * NT_GAME_TILE_SIZE + 16.0f)) < 1.0f) {
                    taken = true; break;
                }
            }
            if (taken) continue;
            if (player && player->x >= 0.0f && player->y >= 0.0f) {
                const uint32_t px = (uint32_t)(player->x / NT_GAME_TILE_SIZE);
                const uint32_t py = (uint32_t)(player->y / NT_GAME_TILE_SIZE);
                const uint32_t dx = x > px ? x - px : px - x;
                const uint32_t dy = y > py ? y - py : py - y;
                distance = dx + dy;
            } else distance = (uint32_t)(i & 0xffffu);
            if (pass > 0 && distance <= 5u) continue;
            if (pass == 0) {
                if (distance > best_distance) {
                    best_distance = distance;
                    selected = i;
                    best_count = 1u;
                } else if (distance == best_distance &&
                    nt_rng_bounded(rng, (uint32_t)(++best_count)) == 0u) {
                    selected = i;
                }
            } else {
                if (distance >= best_distance) {
                    best_distance = distance;
                    selected = i;
                }
            }
        }
        if (selected < limit) {
            *out_cell = selected;
            return true;
        }
    }
    return false;
}

size_t nt_game_spawn_level_chests(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t area_id, uint16_t subarea, uint16_t max_subarea,
    uint16_t loops, uint32_t seed)
{
    size_t used_cells[8] = {0};
    size_t used_count = 0, spawned = 0, cell = 0;
    unsigned weapon_chests = 1u, ammo_chests = 1u, rad_chests = 1u;
    const bool open_mind = game && nt_game_has_mutation(game, NT_MUT_OPEN_MIND);
    NtRng rng;
    const NtEntity *player;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    /* scrPopChests.gml:9-23 + GenCont/Alarm_0.gml:21,45-48 suppresses normal chests in
       Vault, Campfire, and HQ final subarea. Palace 7-3 spawns fixed Weapon+Ammo chests below. */
    if (area_id == nt_chest_area_vault || area_id == nt_chest_area_campfire ||
        (area_id == nt_chest_area_hq && subarea >= max_subarea)) return 0;
    nt_rng_seed(&rng, seed);
    game->weapon_seed = seed;
    nt_rng_seed(&game->weapon_rng, seed ^ WEAPON_STREAM);
    player = nt_game_player(game);
    /* GenCont/Destroy_0.gml:141-166: Palace 7-3 spawns WeaponChest at (10016-32, 10000)
       and AmmoChest at (10016+32, 10000) relative to Player spawn (10016, 10016). */
    if (area_id == nt_chest_area_palace && subarea >= max_subarea) {
        const float base_x = player ? player->x - 16.0f :
            (float)(game->map_width / 2u) * NT_GAME_TILE_SIZE;
        const float base_y = player ? player->y - 32.0f :
            (float)(game->map_height / 2u) * NT_GAME_TILE_SIZE;
        if (add_pickup_typed(game, NT_PICKUP_WEAPON_CHEST, base_x - 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, base_x + 32.0f, base_y, 0.0f, 0u, 0, 0u))
            ++spawned;
        if (open_mind) { /* GenCont/Destroy_0.gml:149-160: a second pair, 32 px higher, of any kind */
            float side;
            for (side = -32.0f; side <= 32.0f; side += 64.0f) {
                const uint32_t kind = nt_rng_bounded(&rng, 3u);
                if (kind == 1u) {
                    (void)nt_game_spawn_enemy(game, "RadChest", base_x + side, base_y - 32.0f, nt_rng_next(&rng));
                } else if (add_pickup_typed(game, kind ? NT_PICKUP_AMMO_CHEST : NT_PICKUP_WEAPON_CHEST,
                        base_x + side, base_y - 32.0f, 0.0f, 0u, 0, 0u))
                    ++spawned;
            }
        }
        return spawned;
    }
    /* GenCont/Alarm_2.gml:68-69 spawns GiantWeaponChests in area_crib. */
    if (area_id == nt_chest_area_crib) {
        size_t k;
        for (k = 0; k < (open_mind ? 4u : 2u); ++k) { /* Alarm_2.gml:58: repeat (1 + openmind) */
            if (!pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_WEAPON, used_cells, used_count, &rng, &cell))
                break;
            used_cells[used_count++] = cell;
            /* GenCont/Alarm_2.gml:63-69: crwn_love turns them into GiantAmmoChests. */
            if (add_pickup_typed(game, nt_game_has_crown(game, NT_CROWN_LOVE) ?
                NT_PICKUP_GIANT_AMMO_CHEST : NT_PICKUP_GIANT_WEAPON_CHEST,
                (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f,
                0.0f, 0u, 0, 0u)) ++spawned;
        }
        return spawned;
    }
    if (open_mind) { /* scrPopChests.gml:25-30: two more, each of a random kind */
        unsigned extra;
        for (extra = 0u; extra < 2u; ++extra) {
            const uint32_t kind = nt_rng_bounded(&rng, 3u);
            if (kind == 0u) ++weapon_chests;
            else if (kind == 1u) ++ammo_chests;
            else ++rad_chests;
        }
    }
    /* 1) WeaponChest slot (scrPopChests.gml:3-69, 157-189). */
    while (weapon_chests-- > 0u && pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_WEAPON, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if (nt_game_has_crown(game, NT_CROWN_LOVE)) { /* scrPopChests.gml:125-137 */
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (area_id == nt_chest_area_cursed_caves) {
            if (add_pickup_typed(game, NT_PICKUP_CURSED_BIG_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->players[0].crown_id >= (uint8_t)NT_CROWN_DEATH && area_id != 101 &&
            area_id != 103 &&
            nt_rng_bounded(&rng, 7u) < (nt_game_has_crown(game, NT_CROWN_CURSES) ? 4u : 1u)) {
            /* WeaponChest/Create_0.gml:6-13 */
            if (add_pickup_typed(game, NT_PICKUP_CURSED_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->nochest > 0u && nt_rng_bounded(&rng, 4u) < game->nochest) {
            if (add_pickup_typed(game, NT_PICKUP_BIG_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (game->same_weapons_for > 4u &&
            nt_rng_bounded(&rng, 100u) < (uint32_t)(game->same_weapons_for - 4u)) {
            if (nt_game_spawn_enemy(game, "WepMimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else {
            /* GenCont/Alarm_1.gml:88-93: the Mansion turns WeaponChests gold. */
            if (add_pickup_typed(game, area_id == 103u ? NT_PICKUP_GOLD_CHEST :
                    NT_PICKUP_WEAPON_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 2) AmmoChest slot (scrPopChests.gml:3-69; AmmoChest/Create_0.gml:10-13). */
    while (ammo_chests-- > 0u && pick_chest_cell(game, flags, count, NT_CANDIDATE_MARK_AMMO, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        used_cells[used_count++] = cell;
        if ((area_id >= 4u || loops > 0u) && nt_rng_bounded(&rng, 41u) == 0u) {
            /* AmmoChest/Create_0.gml: !irandom(40) */
            if (add_pickup_typed(game, NT_PICKUP_IDPD_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if ((area_id >= nt_chest_area_sewers || loops > 0u) &&
            nt_rng_bounded(&rng, 11u) == 0u) {
            if (nt_game_spawn_enemy(game, "Mimic", cx, cy, nt_rng_next(&rng)))
                ++spawned;
        } else if (!(area_id == nt_chest_area_palace && subarea == max_subarea) &&
            nt_rng_bounded(&rng, 4u) == 0u) {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST_MYSTERY, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        }
    }
    /* 4) RadChest and its permutations (scrPopChests.gml:66-121). */
    while (rad_chests-- > 0u && pick_chest_cell(game, flags, count, 0u, used_cells, used_count, &rng, &cell)) {
        const float cx = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float cy = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const char *canister = "RadChest";
        bool health = false;
        used_cells[used_count++] = cell;
        if (team_race(game, NT_RACE_ROGUE)) {
            if (add_pickup_typed(game, NT_PICKUP_ROGUE_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
            continue;
        }
        if (game->noradch >= 2u && !game->horror_spawned) {
            game->horror_spawned = 1u;
            canister = "HostileHorror";
        } else if (game->noradch > 0u) {
            canister = "RadChestBig";
        } else if (player && (float)player->hp < game->player_max_hp * 0.5f &&
                   nt_rng_bounded(&rng, 2u) == 0u) {
            health = true;
        } else if (area_id == 1u && (flags[cell] & NT_CANDIDATE_STYLEB) &&
                   nt_rng_bounded(&rng, 3u) == 0u) {
            canister = "RadMaggotChest";
        }
        if (nt_game_has_crown(game, NT_CROWN_LOVE)) {
            if (add_pickup_typed(game, NT_PICKUP_AMMO_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else if (health || (nt_game_has_crown(game, NT_CROWN_LIFE) &&
                   strcmp(canister, "HostileHorror") != 0)) {
            if ((area_id >= nt_chest_area_sewers || loops >= 1u) &&
                nt_rng_bounded(&rng, 51u) == 0u) {
                if (nt_game_spawn_enemy(game, "SuperMimic", cx, cy, nt_rng_next(&rng)))
                    ++spawned;
            } else if (add_pickup_typed(game, NT_PICKUP_HEALTH_CHEST, cx, cy, 0.0f, 0u, 0, 0u))
                ++spawned;
        } else {
            (void)nt_game_spawn_enemy(game, canister, cx, cy, nt_rng_next(&rng));
        }
    }
    /* scrPopChests.gml:162-164: hard mode opens the run with a BigWeaponChest. */
    if (game->hardmode && loops <= game->hardmode && area_id == 1u && subarea == 1u && player &&
        add_pickup_typed(game, NT_PICKUP_BIG_WEAPON_CHEST, player->x, player->y, 0.0f, 0u, 0, 0u))
        ++spawned;
    return spawned;
}

static bool spawn_drop_roll(NtGame *game, const NtEnemyDropData *drop,
    float x, float y, uint32_t seed)
{
    const NtWeaponData *w1, *w2;
    NtRng rng;
    float need = 0.0f, chance;
    uint8_t ammo_type;
    uint16_t ammo_amount, capacity;
    NtEntity *player;
    player = nt_entity_get(&game->entities, game->player);
    if (!player) return false;
    w1 = current_weapon(game);
    w2 = game->secondary_weapon_id ? nt_weapon_by_id(game->secondary_weapon_id) : NULL;
    /* scrDrop.gml:35-56 sums ammo need across both weapon slots. */
    if (w1 && w1->ammo_type >= 1u && w1->ammo_type <= 5u && nt_ammo_type_capacity[w1->ammo_type]) {
        const float cap = (float)nt_game_ammo_cap(game, w1->ammo_type);
        if ((float)game->ammo[w1->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w1->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    if (w2 && w2->ammo_type >= 1u && w2->ammo_type <= 5u && nt_ammo_type_capacity[w2->ammo_type]) {
        const float cap = (float)nt_game_ammo_cap(game, w2->ammo_type);
        if ((float)game->ammo[w2->ammo_type] < cap * 0.2f) need += 0.75f;
        else if ((float)game->ammo[w2->ammo_type] > cap * 0.6f) need += 0.1f;
        else need += 0.5f;
    } else need += 0.5f;
    if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW)) need += 0.4f; /* scrDrop.gml:27-28 */
    chance = drop->pickup_chance * need; /* scrDrop.gml:58 */
    if (nt_game_has_crown(game, NT_CROWN_RISK)) /* scrDrop.gml:54 */
        chance *= player->hp >= (int16_t)game->player_max_hp ? 1.5f : 0.5f;
    nt_rng_seed(&rng, seed);
    if ((float)(nt_rng_next(&rng) % 100u) < chance) {
        if (nt_game_has_mutation(game, NT_MUT_RABBIT_PAW))
            spawn_player_fx(game, NT_PFX_RABBIT_PAW, false, x, y, 8u);
        if (rng_unit(&rng) * game->player_max_hp > player->hp &&
            (float)(nt_rng_next(&rng) % 300u) / 100.0f < (game->hardmode ? 1.5f : 2.0f) &&
            !nt_game_has_crown(game, NT_CROWN_LIFE) &&
            player->hp < (int16_t)game->player_max_hp) {
            return nt_game_add_pickup(game, NT_PICKUP_HEALTH, x, y, 32.0f,
                0u, (int16_t)nt_area1_hp_pickup);
        }
        if (nt_game_has_crown(game, NT_CROWN_GUNS)) return false; /* no ammo drops */
        ammo_type = decide_ammo_type(game, true);
        capacity = ammo_type <= 5u ? nt_game_ammo_cap(game, ammo_type) : 0u;
        ammo_amount = ammo_type <= 5u ? nt_game_ammo_pickup_amount(game, ammo_type) : 0u;
        if (!ammo_amount || !capacity || game->ammo[ammo_type] >= capacity)
            return false;
        return add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 32.0f, 0u,
            (int16_t)ammo_amount, ammo_type);
    }
    /* scrDrop.gml:77-90: enemy weapon drop. */
    {
        /* Heavy Heart, after the wiki: base odds x 2.10, on top of the Crown of Guns bonus (35% -> 73.5%). */
        const float wchance = (drop->weapon_chance +
                (nt_game_has_crown(game, NT_CROWN_GUNS) ? 9.0f : 0.0f)) *
            (nt_game_has_mutation(game, NT_MUT_HEAVY_HEART) ? 2.1f : 1.0f);
        if (wchance > 0.0f && (float)(nt_rng_next(&rng) % 100u) < wchance) {
            uint16_t wep_id;
            nt_rng_seed(&game->weapon_rng, seed ^ WEAPON_STREAM);
            wep_id = decide_slice_weapon(game, 0);
            return spawn_weapon_pickup(game, x, y, wep_id, true, false, true);
        }
    }
    return false;
}

/* One roll per scrDrop call of the object's Destroy (Mimic, SnowTank, RhinoFreak... call twice). */
bool nt_game_spawn_enemy_drop(NtGame *game, const char *enemy_name,
    float x, float y, uint32_t seed)
{
    size_t i;
    bool dropped = false;
    uint32_t n = 0u;
    if (!game || !enemy_name) return false;
    for (i = 0; i < nt_area1_drop_count; ++i)
        if (strcmp(nt_area1_drop_data[i].enemy_name, enemy_name) == 0)
            dropped |= spawn_drop_roll(game, &nt_area1_drop_data[i], x, y, seed ^ (n++ * 0x9E3779B9u));
    return dropped;
}

static void service_pending_pickup(NtGame *game)
{
    NtGamePickup *slot = NULL;
    NtHandle handle;
    if (!game || !game->pending_pickup_count) return;
    handle = nt_pool_alloc(&game->pickup_pool, (void **)&slot);
    if (handle.index == UINT16_MAX || !slot) return;
    *slot = game->pending_pickup_storage[game->pending_pickup_head];
    memset(&game->pending_pickup_storage[game->pending_pickup_head], 0,
        sizeof(game->pending_pickup_storage[game->pending_pickup_head]));
    game->pending_pickup_head = (game->pending_pickup_head + 1u) %
        NT_GAME_PENDING_PICKUP_CAPACITY;
    --game->pending_pickup_count;
}
