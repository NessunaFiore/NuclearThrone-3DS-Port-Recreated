/* Pickups, chests, drops and portals.
   Part of nt_gameplay.c: it is included from there, in this order, and is not compiled on its own. */

size_t nt_game_memory_footprint_bytes(void)
{
    return sizeof(NtGame);
}

size_t nt_game_spawn_stress_area(NtGame *game, int16_t area_id, size_t count, uint32_t seed)
{
    size_t i, requested = 0;
    const char *enemy_name = "Maggot";
    if (!game || !game->map_width || !game->map_height) return 0;
    /* Pick a native enemy for area_id so stress-spawned enemies draw real sprites. */
    for (i = 0; i < nt_world_spawn_choice_count; ++i) {
        if (nt_world_spawn_choices[i].area_id == area_id &&
            !nt_world_spawn_choices[i].is_loop &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "Barrel") != 0 &&
            strcmp(nt_world_spawn_choices[i].enemy_name, "GoldBarrel") != 0) {
            enemy_name = nt_world_spawn_choices[i].enemy_name;
            break;
        }
    }
    for (i = 0; i < count; ++i) {
        const size_t cell = (i * 17u + (seed % (game->map_width * game->map_height))) %
            ((size_t)game->map_width * game->map_height);
        const float x = (float)(cell % game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        const float y = (float)(cell / game->map_width) * NT_GAME_TILE_SIZE + 16.0f;
        if (game->tiles[cell] != NT_TILE_FLOOR) continue;
        if (nt_game_spawn_enemy(game, enemy_name, x, y, seed + (uint32_t)i)) ++requested;
    }
    game->enemy_stress_spawn_count += (uint16_t)(requested > UINT16_MAX ? UINT16_MAX : requested);
    return requested;
}

size_t nt_game_spawn_stress(NtGame *game, size_t count, uint32_t seed)
{
    return nt_game_spawn_stress_area(game, 1, count, seed);
}

static NtGamePickup *add_pickup_typed_ptr(NtGame *game, NtPickupType type,
    float x, float y, float interaction_radius, uint16_t weapon_id,
    int16_t amount, uint8_t ammo_type)
{
    NtGamePickup *pickup = NULL;
    NtHandle h;
    if (!game || type < NT_PICKUP_WEAPON || type > NT_PICKUP_ROGUE_AMMO ||
        interaction_radius < 0.0f) return NULL;
    h = nt_pool_alloc(&game->pickup_pool, (void **)&pickup);
    if (h.index == UINT16_MAX || !pickup) {
        size_t tail;
        if (game->pending_pickup_count >= NT_GAME_PENDING_PICKUP_CAPACITY) return NULL;
        tail = (game->pending_pickup_head + game->pending_pickup_count) %
            NT_GAME_PENDING_PICKUP_CAPACITY;
        pickup = &game->pending_pickup_storage[tail];
        ++game->pending_pickup_count;
    }
    memset(pickup, 0, sizeof(*pickup));
    pickup->x = x; pickup->y = y; pickup->type = (uint8_t)type;
    pickup->interaction_radius = interaction_radius;
    pickup->weapon_id = weapon_id; pickup->amount = amount; pickup->active = 1u;
    pickup->ammo_type = ammo_type;
    pickup->visible = 1u;
    if (type == NT_PICKUP_AMMO || type == NT_PICKUP_HEALTH) {
        /* AmmoPickup/HPPickup Create + Alarm_0: initial alarm 200..230 at
           loop 0, followed by 31 two-tick blink alarms before destruction.
           Loop/custom-mode multipliers are not active in this build. */
        {
            float alarm = (200.0f + (float)(game->rng.state % 31u)) /
                ((5.0f + (float)game->want_boss_loops) / 5.0f);
            if (nt_game_has_crown(game, NT_CROWN_HASTE)) alarm /= 3.0f;
            pickup->lifetime_ticks = (uint16_t)(ceilf(alarm) + 62.0f);
        }
        /* AmmoPickup/Create_0.gml: with two cursed weapons in the team, half turn into CursedPickup. */
        if (type == NT_PICKUP_AMMO && game->primary_cursed + game->secondary_cursed +
                (game->active_player_count > 1u ?
                    game->partner.primary_cursed + game->partner.secondary_cursed : 0) >= 2 &&
            nt_rng_bounded(&game->rng, 2u) == 0u) {
            float alarm = 200.0f + (float)nt_rng_bounded(&game->rng, 31u);
            if (nt_game_has_crown(game, NT_CROWN_HASTE)) alarm /= 3.0f;
            pickup->cursed = 1u;
            pickup->amount = (int16_t)((pickup->amount * 3 + 1) / 2);
            pickup->lifetime_ticks = (uint16_t)(ceilf(alarm) + 62.0f);
            emit_sfx(game, NT_SND_sndCursedPickup, NT_SFX_HIT);
        }
        pickup->blink_ticks = 2u;
    }
    return pickup;
}

static bool add_pickup_typed(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount, uint8_t ammo_type)
{
    return add_pickup_typed_ptr(game, type, x, y, interaction_radius,
        weapon_id, amount, ammo_type) != NULL;
}

static bool spawn_weapon_pickup(NtGame *game, float x, float y,
    uint16_t weapon_id, bool has_ammo, bool cursed, bool scatter)
{
    NtGamePickup *p = add_pickup_typed_ptr(game, NT_PICKUP_WEAPON, x, y, 0.0f,
        weapon_id, 0, 0u);
    if (!p) return false;
    p->has_ammo = has_ammo ? 1u : 0u;
    p->cursed = cursed ? 1u : 0u;
    /* WepPickup/Create_0.gml:4-8: random angle, rotspeed, and scatter motion. */
    p->angle = rng_range(&game->rng, 0.0f, 360.0f);
    p->rotspeed = (nt_rng_bounded(&game->rng, 2u) ? 1.0f : -1.0f) *
        rng_range(&game->rng, 1.0f, 3.0f);
    if (scatter) {
        const float dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float spd = rng_range(&game->rng, 2.0f, 4.0f);
        p->vx = cosf(dir) * spd;
        p->vy = -sinf(dir) * spd;
    }
    return true;
}

static void grant_ammo_popup(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    const bool was_full = ammo_type >= 1u && ammo_type <= 5u &&
        game->ammo[ammo_type] >= nt_game_ammo_cap(game, ammo_type);
    grant_ammo_amount(game, ammo_type, amount);
    if (ammo_type < 1u || ammo_type > 5u || !amount) return;
    if (was_full || game->ammo[ammo_type] >= nt_game_ammo_cap(game, ammo_type))
        nt_game_popup(game, NT_POPUP_AMMO_MAX, ammo_type, 0);
    else
        nt_game_popup(game, NT_POPUP_AMMO, ammo_type, amount);
}

static void grant_ammo_amount(NtGame *game, uint8_t ammo_type, uint16_t amount)
{
    uint16_t capacity;
    unsigned total;
    if (!game || ammo_type < 1u || ammo_type > 5u) return;
    capacity = nt_game_ammo_cap(game, ammo_type);
    if (!capacity) return;
    total = (unsigned)game->ammo[ammo_type] + (unsigned)amount;
    game->ammo[ammo_type] = (uint16_t)(total > capacity ? capacity : total);
}

bool nt_game_add_pickup(NtGame *game, NtPickupType type, float x, float y,
    float interaction_radius, uint16_t weapon_id, int16_t amount)
{
    return add_pickup_typed(game, type, x, y, interaction_radius,
        weapon_id, amount, 0u);
}

size_t nt_game_spawn_test_weapons(NtGame *game, const uint8_t *flags,
    size_t count, uint16_t start_x, uint16_t start_y)
{
    static const char *const test_symbols[] = {
        "wep_revolver", "wep_machinegun", "wep_shotgun",
        "wep_crossbow", "wep_grenade_launcher", "wep_plasma_gun", "wep_shovel"
    };
    size_t placed = 0, k, best;
    if (!game || !flags || !game->map_width || !game->map_height) return 0;
    for (k = 0; k < sizeof(test_symbols) / sizeof(test_symbols[0]); ++k) {
        unsigned best_distance = UINT_MAX;
        size_t selected_cell = count;
        const NtWeaponData *fixture_weapon = NULL;
        size_t wi;
        for (wi = 0; wi < nt_slice_weapon_count; ++wi)
            if (strcmp(nt_slice_weapons[wi].symbol, test_symbols[k]) == 0) {
                fixture_weapon = &nt_slice_weapons[wi]; break;
            }
        if (!fixture_weapon) break;
        for (best = 0; best < count && best < (size_t)game->map_width * game->map_height; ++best) {
            unsigned x, y, d;
            bool occupied = false;
            size_t pickup_index;
            if (!(flags[best] & (NT_CANDIDATE_PROP | NT_CANDIDATE_CHEST))) continue;
            x = (unsigned)(best % game->map_width); y = (unsigned)(best / game->map_width);
            d = (x > start_x ? x - start_x : start_x - x) + (y > start_y ? y - start_y : start_y - y);
            for (pickup_index = 0; pickup_index < NT_GAME_PICKUP_CAPACITY; ++pickup_index) {
                const NtGamePickup *placed_pickup = &game->pickup_storage[pickup_index];
                const float px = (float)x * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                const float py = (float)y * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f;
                if (game->pickup_used[pickup_index] && placed_pickup->type == NT_PICKUP_WEAPON &&
                    fabsf(placed_pickup->x - px) < 0.01f && fabsf(placed_pickup->y - py) < 0.01f) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied && d < best_distance) {
                best_distance = d;
                selected_cell = best;
            }
        }
        if (selected_cell == count) break;
        if (!nt_game_add_pickup(game, NT_PICKUP_WEAPON,
            (float)(selected_cell % game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            (float)(selected_cell / game->map_width) * NT_GAME_TILE_SIZE + NT_GAME_TILE_SIZE * 0.5f,
            0.0f, fixture_weapon->id, 0)) break;
        ++placed;
    }
    return placed;
}

static void spawn_pickup_disappear(NtGame *game, const NtGamePickup *pickup)
{
    NtGameShell *effect = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (!effect) return;
    memset(effect, 0, sizeof(*effect));
    effect->x = pickup->x; effect->y = pickup->y;
    /* sprSmallChestFade has 5 frames; SmallChestPickup/Create_0.gml uses 0.4. */
    effect->life_frames = 13u;
    effect->bullet_hit = NT_FX_PICKUP_FADE;
}

static void spawn_chest_open(NtGame *game, const NtGamePickup *pickup)
{
    size_t i;
    const char *profile_name = chest_data_profile_name(pickup->type);
    uint16_t open_frames = 1u;
    NtGameShell *fx;
    for (i = 0; i < nt_chest_data_count; ++i)
        if (strcmp(nt_chest_data[i].name, profile_name) == 0) {
            open_frames = nt_chest_data[i].open_frames ? nt_chest_data[i].open_frames : 1u;
            break;
        }
    /* Persistent ChestOpen instance (objects/ChestOpen/Other_7.gml:1-2). */
    if (game->opened_chest_count < NT_GAME_OPENED_CHEST_CAPACITY) {
        NtGameOpenedChest *oc = &game->opened_chests[game->opened_chest_count++];
        oc->x = pickup->x;
        oc->y = pickup->y;
        oc->image_index = 0.0f;
        oc->frame_count = open_frames;
        oc->type = pickup->type;
        oc->active = 1u;
    }
    /* FXChestOpen burst (objects/FXChestOpen/Create_0.gml:1, 8 frames / 0.4 = 20 ticks). */
    fx = (NtGameShell *)nt_ring_push(&game->decor_ring);
    if (fx) {
        memset(fx, 0, sizeof(*fx));
        fx->x = pickup->x;
        fx->y = pickup->y;
        fx->bullet_hit = NT_FX_CHEST_OPEN;
        fx->life_frames = nt_chest_fx_open_ticks;
    }
}

static bool collect_pickup_impl(NtGame *game, size_t nearest);

/* Collision_Player.gml of each pickup/chest; Player/Collision_WepPickup.gml:13-32. */
static bool collect_pickup_for_player_in_turn(NtGame *game, size_t nearest)
{
    uint8_t type;
    uint16_t weapon_id;
    bool big_heal;
    if (!game || nearest >= NT_GAME_PICKUP_CAPACITY || !game->pickup_used[nearest]) return false;
    type = game->pickup_storage[nearest].type;
    weapon_id = game->pickup_storage[nearest].weapon_id;
    big_heal = nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH);
    {
        const NtGamePickup *pk = &game->pickup_storage[nearest];
        const NtWeaponData *cw = current_weapon(game);
        const NtEntity *pl = nt_game_player(game);
        const uint8_t at = pk->ammo_type ? pk->ammo_type : (cw ? cw->ammo_type : 0u);
        const int amount = pk->amount > 0 ? (int)pk->amount : 0;
        const bool was_full_ammo = at >= 1u && at <= 5u && game->ammo[at] >= nt_game_ammo_cap(game, at);
        const bool was_full_hp = pl && pl->hp >= (int16_t)game->player_max_hp;
        const int hp_before = pl ? (int)pl->hp : 0;
        if (!collect_pickup_impl(game, nearest)) return false;
        if (type == NT_PICKUP_AMMO && at >= 1u && at <= 5u) {
            if (was_full_ammo || game->ammo[at] >= nt_game_ammo_cap(game, at))
                nt_game_popup(game, NT_POPUP_AMMO_MAX, at, 0);
            else
                nt_game_popup(game, NT_POPUP_AMMO, at, amount);
        } else if (type == NT_PICKUP_HEALTH || type == NT_PICKUP_HEALTH_CHEST) {
            const NtEntity *after = nt_game_player(game);
            const int gained = after ? (int)after->hp - hp_before : 0;
            if (was_full_hp || (after && after->hp >= (int16_t)game->player_max_hp))
                nt_game_popup(game, NT_POPUP_HP_MAX, 0u, 0);
            else if (gained > 0)
                nt_game_popup(game, NT_POPUP_HP, 0u, gained);
        } else if (type == NT_PICKUP_WEAPON) {
            nt_game_popup(game, NT_POPUP_WEAPON, 0u, (int)weapon_id);
        }
    }
    switch (type) {
    case NT_PICKUP_WEAPON: {
        const NtWeaponData *picked = nt_weapon_by_id(weapon_id);
        const NtWeaponSound *ws = nt_weapon_sound(weapon_id);
        emit_sfx(game, picked && picked->is_golden ? NT_SND_sndGoldPickup : NT_SND_sndWeaponPickup, NT_SFX_PLAY);
        if (ws) emit_sfx(game, ws->swap, NT_SFX_HIT);
        break;
    }
    case NT_PICKUP_AMMO: emit_sfx(game, NT_SND_sndAmmoPickup, NT_SFX_PLAY); break;
    case NT_PICKUP_HEALTH: spawn_heal_fx(game); emit_sfx(game, big_heal ? NT_SND_sndHPPickupBig : NT_SND_sndHPPickup, NT_SFX_PLAY); break;
    case NT_PICKUP_HEALTH_CHEST: spawn_heal_fx(game); emit_sfx(game, big_heal ? NT_SND_sndHealthChestBig : NT_SND_sndHealthChest, NT_SFX_PLAY); break;
    case NT_PICKUP_WEAPON_CHEST:
        emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisChest : NT_SND_sndWeaponChest,
            NT_SFX_PLAY);
        break;
    case NT_PICKUP_CURSED_CHEST: emit_sfx(game, NT_SND_sndCursedChest, NT_SFX_PLAY); break;
    case NT_PICKUP_BIG_WEAPON_CHEST:
    case NT_PICKUP_GIANT_WEAPON_CHEST:
    case NT_PICKUP_GIANT_AMMO_CHEST:
        emit_sfx(game, NT_SND_sndBigWeaponChest, NT_SFX_HIT);
        emit_sfx(game, nt_game_mutant_sound(game->player_race_id, NT_MUTANT_CHST), NT_SFX_PLAY);
        break;
    case NT_PICKUP_CURSED_BIG_CHEST:
        emit_sfx(game, NT_SND_sndBigCursedChest, NT_SFX_HIT);
        emit_sfx(game, nt_game_mutant_sound(game->player_race_id, NT_MUTANT_CHST), NT_SFX_PLAY);
        break;
    case NT_PICKUP_AMMO_CHEST:
    case NT_PICKUP_AMMO_CHEST_MYSTERY: emit_sfx(game, NT_SND_sndAmmoChest, NT_SFX_PLAY); break;
    case NT_PICKUP_GOLD_CHEST: emit_sfx(game, NT_SND_sndGoldChest, NT_SFX_PLAY); break;
    case NT_PICKUP_ROGUE_CHEST:
    case NT_PICKUP_ROGUE_AMMO: emit_sfx(game, NT_SND_sndRogueCanister, NT_SFX_PLAY); break;
    case NT_PICKUP_IDPD_CHEST:
        emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisChest : NT_SND_sndAmmoChest,
            NT_SFX_PLAY);
        break;
    default: break;
    }
    return true;
}

/* The ammo of a fresh weapon goes to `who`; when that is the co-op partner, their slot is swapped in. */
static void take_weapon_ammo_by(NtGame *game, const NtEntity *who, uint8_t ammo_type)
{
    static NtPlayerSlot saved;
    if (game->active_player_count > 1u && !game->partner_in_turn &&
        who == nt_entity_get_const(&game->entities, game->partner.player)) {
        const uint8_t ai_ref = game->ai_ref_valid;
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
        game->ai_ref_valid = 0u;
        take_weapon_ammo(game, ammo_type);
        game->partner_in_turn = 0u;
        nt_player_slot_save(game, &game->partner);
        nt_player_slot_load(game, &saved);
        game->ai_ref_valid = ai_ref;
        return;
    }
    take_weapon_ammo(game, ammo_type);
}

/* Co-op: the pickup goes to the player nearest to it. When that is the partner, the partner is swapped in. */
static bool collect_pickup(NtGame *game, size_t nearest)
{
    static NtPlayerSlot saved;
    bool result;
    if (game && game->active_player_count > 1u && game->ai_ref_valid && !game->partner_in_turn &&
        nt_game_player(game) == nt_entity_get_const(&game->entities, game->partner.player)) {
        nt_player_slot_save(game, &saved);
        nt_player_slot_load(game, &game->partner);
        game->partner_in_turn = 1u;
        game->ai_ref_valid = 0u;
        result = collect_pickup_for_player_in_turn(game, nearest);
        game->partner_in_turn = 0u;
        nt_player_slot_save(game, &game->partner);
        nt_player_slot_load(game, &saved);
        game->ai_ref_valid = 1u;
        return result;
    }
    return collect_pickup_for_player_in_turn(game, nearest);
}

static void open_weapon_chest(NtGame *game, const float x, const float y, const uint8_t chest_type)
{
    size_t k;
    if (chest_type == NT_PICKUP_WEAPON_CHEST) {
        /* Steroids Ultra A: Ambidextrous (WeaponChest/Collision_Player.gml:16): drops 2 weapons! */
        const size_t wcnt = nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 2u : 1u;
        const uint16_t cwid = decide_slice_weapon(game, 1); /* scrDecideWep(1 + curse*2): one pick, _count copies */
        for (k = 0; k < wcnt; ++k)
            (void)spawn_weapon_pickup(game, x + (float)k * 8.0f, y, cwid, true, false, true);
    } else if (chest_type == NT_PICKUP_IDPD_CHEST) {
        /* IDPDChest/Collision_Player.gml:12 (8 ammo) + Destroy_0.gml (6 IDPDSpawn). */
        for (k = 0; k < 8u; ++k) {
            const uint8_t at = decide_ammo_type(game, false);
            (void)add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 16.0f, 0u,
                (int16_t)nt_game_ammo_pickup_amount(game, at), at);
        }
        for (k = 0; k < 6u; ++k)
            (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, x, y, false);
    } else if (chest_type == NT_PICKUP_CURSED_CHEST) {
        /* WeaponChest/Collision_Player.gml:13-23: scrDecideWep(3, curse=true), Ambidextrous copies it. */
        const uint16_t cwid = nt_game_decide_weapon(game, 3, true);
        const size_t ccnt = nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 2u : 1u;
        for (k = 0; k < ccnt; ++k)
            (void)spawn_weapon_pickup(game, x + (float)k * 8.0f, y, cwid, true, true, true);
    } else if (chest_type == NT_PICKUP_BIG_WEAPON_CHEST) {
        game->nochest = 0u;
    game->noradch = 0u; /* objects/BigWeaponChest/Destroy_0.gml:1 */
        for (k = 0; k < (nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 4u : 3u); ++k)
            (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 1),
                true, false, true); /* BigWeaponChest/Collision_Player.gml:19 */
    } else if (chest_type == NT_PICKUP_CURSED_BIG_CHEST) {
        game->nochest = 0u;
    game->noradch = 0u; /* objects/CursedBigChest/Destroy_0.gml:1 */
        for (k = 0; k < (nt_game_has_ultra(game, NT_RACE_STEROIDS, 1u) ? 4u : 3u); ++k)
            (void)spawn_weapon_pickup(game, x, y, decide_slice_weapon(game, 3),
                true, true, true); /* CursedBigChest/Collision_Player.gml:20: scrDecideWep(3, false) */
    } else if (chest_type == NT_PICKUP_GOLD_CHEST) {
        /* Prioridad A Etapa C (GoldChest/Collision_Player.gml:7-8): exact scrDecideWepGold()! */
        const uint16_t gw = nt_game_decide_wep_gold(game, game->want_boss_loops);
        if (gw != 0u) {
            (void)spawn_weapon_pickup(game, x, y, gw, true, false, true);
        }
    } else if (chest_type == NT_PICKUP_GIANT_WEAPON_CHEST) {
        /* GiantWeaponChest -> VenuzWeaponSpawn: 25 ticks, one scrDecideWep(6) per tick. */
        game->venuz_weapon_ticks = 25u;
        game->venuz_weapon_x = x;
        game->venuz_weapon_y = y;
    } else if (chest_type == NT_PICKUP_GIANT_AMMO_CHEST) {
        /* GiantAmmoChest/Collision_Player.gml -> VenuzAmmoSpawn: 25 AmmoPickups, one per
           tick (VenuzAmmoSpawn/Step_0.gml), now all 25: the pickup pool holds 40. */
        game->venuz_ammo_ticks = 25u;
        game->venuz_ammo_x = x;
        game->venuz_ammo_y = y;
    } else if (chest_type == NT_PICKUP_ROGUE_CHEST) {
        /* objects/RogueChest/Collision_Player.gml:12: drops RogueAmmo canister! */
        (void)add_pickup_typed(game, NT_PICKUP_ROGUE_AMMO, x, y, 16.0f, 0u, 1, 0u);
    } else if (chest_type == NT_PICKUP_AMMO_CHEST) {
        /* Steroids Ultra B: Get Loaded (AmmoChest/Collision_Player.gml:11): ammo for ALL 5 types! */
        if (nt_game_has_ultra(game, NT_RACE_STEROIDS, 2u)) {
            uint8_t at;
            for (at = 1u; at <= 5u; ++at)
                grant_ammo_popup(game, at, (uint16_t)(2u * nt_game_ammo_pickup_amount(game, at)));
        } else {
            const uint8_t at = decide_ammo_type(game, true);
            grant_ammo_popup(game, at, (uint16_t)(2u * nt_game_ammo_pickup_amount(game, at)));
        }
    } else if (chest_type == NT_PICKUP_AMMO_CHEST_MYSTERY) {
        /* AmmoChestMystery/Collision_Player.gml: three times the pickup of one type not held;
           Get Loaded gets it for every type except the two the weapons would pick. */
        if (nt_game_has_ultra(game, NT_RACE_STEROIDS, 2u)) {
            const uint8_t first = decide_ammo_type(game, true);
            const uint8_t second = decide_ammo_type(game, true);
            uint8_t at;
            for (at = 1u; at <= 5u; ++at)
                if (at != first && at != second)
                    grant_ammo_popup(game, at, (uint16_t)(3u * nt_game_ammo_pickup_amount(game, at)));
        } else {
            const uint8_t at = decide_ammo_type_mystery(game);
            grant_ammo_popup(game, at, (uint16_t)(3u * nt_game_ammo_pickup_amount(game, at)));
        }
    } else {
        size_t source_index;
        NtEntity *player = nt_entity_get(&game->entities, game->player);
        int16_t heal = 4;
        for (source_index = 0; source_index < nt_chest_data_count; ++source_index)
            if (strcmp(nt_chest_data[source_index].name, "HealthChest") == 0) {
                heal = nt_chest_data[source_index].contents_amount;
                break;
            }
        /* HealthChest/Collision_Player.gml:10-11: restores 1 lost Chicken max_hp (headloses). */
        if (game->players[0].active && game->players[0].headloses > 0u) {
            --game->players[0].headloses;
            ++game->players[0].max_hp;
            game->player_max_hp += 1.0f;
        }
        if (player && heal > 0) {
            player->hp = (int16_t)(player->hp + heal);
            if (player->hp > (int16_t)game->player_max_hp)
                player->hp = (int16_t)game->player_max_hp;
        }
    }
}

static void take_second_weapon(NtGame *game, size_t nearest, NtGamePickup *p, int next,
    const NtWeaponData *old, const uint8_t new_cursed)
{
    if (game->secondary_weapon_id == 0u) {
        /* Empty secondary slot: move primary to secondary and remove floor pickup. */
        game->secondary_weapon_id = old->id;
        game->secondary_reload_frames = game->reload_frames;
        game->secondary_cursed = game->primary_cursed;
        game->weapon_index = (size_t)next;
        game->reload_frames = 0u;
        game->primary_cursed = new_cursed;
        {
            NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
            (void)nt_pool_release(&game->pickup_pool, collected);
        }
    } else {
        /* Both slots occupied (Player/Collision_WepPickup.gml:39-48):
           drop old primary weapon onto the floor with slide + spin (scrWeaponPickupCreate)! */
        const uint8_t old_cursed = game->primary_cursed;
        const float toss_ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        const float toss_spd = rng_range(&game->rng, 2.0f, 4.0f);
        p->weapon_id = old->id;
        p->cursed = old_cursed;
        p->has_ammo = 0u;
        p->visible = 1u;
        p->active = 1u;
        p->image_index = 0.0f;
        p->vx = cosf(toss_ang) * toss_spd;
        p->vy = -sinf(toss_ang) * toss_spd;
        p->rotspeed = (nt_rng_bounded(&game->rng, 2u) == 0u) ? 1.0f : -1.0f;
        game->weapon_index = (size_t)next;
        game->reload_frames = 0u;
        game->primary_cursed = new_cursed;
    }
}

static bool collect_pickup_impl(NtGame *game, size_t nearest)
{
    if (!game || nearest >= NT_GAME_PICKUP_CAPACITY || !game->pickup_used[nearest]) return false;
    {
        NtGamePickup *p = &game->pickup_storage[nearest];
        if (is_chest_pickup(p->type)) {
            const float x = p->x, y = p->y;
            const uint8_t chest_type = p->type;
            /* The chest's own weapons: its level's seed and its place. */
            nt_rng_seed(&game->weapon_rng, game->weapon_seed ^ WEAPON_STREAM ^
                ((uint32_t)(int)(x / 16.0f) * 73856093u) ^ ((uint32_t)(int)(y / 16.0f) * 19349663u));
            if (nt_game_has_crown(game, NT_CROWN_HATRED)) { /* scrChestOpened.gml:12 */
                (void)nt_game_damage_player(game, 1.0f, 0.0f);
                (void)nt_game_spawn_rads_ex(game, x, y, 16u, 0.0f, 0.0f, false, false, 0u);
            }
            open_weapon_chest(game, x, y, chest_type);
            spawn_chest_open(game, p);
            {
                NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                (void)nt_pool_release(&game->pickup_pool, collected);
            }
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_WEAPON) {
            int next = weapon_index_by_id(p->weapon_id);
            const NtWeaponData *old = current_weapon(game);
            const uint8_t new_cursed = p->cursed;
            if (next < 0 || !old) return false;
            if (!nt_arsenal_weapons[next].implemented) return false; /* Pending weapons cannot be equipped yet */
            /* Cursed weapon lock (objects/Player/Collision_WepPickup.gml:14-18). */
            if (game->primary_cursed && !new_cursed && game->secondary_weapon_id != 0u)
                return false;
            /* First pickup of a fresh weapon grants 2x ammo pickup amount. */
            if (p->has_ammo) {
                const uint8_t ammo_type = nt_arsenal_weapons[next].ammo_type;
                if (ammo_type >= 1u && ammo_type <= 5u) {
                    take_weapon_ammo(game, ammo_type);
                }
                p->has_ammo = 0u;
            }
            if (game->players[0].active && game->players[0].unarmed) {
                /* Chicken unarmed pickup: equip directly into primary without dropping old weapon! */
                game->weapon_index = (size_t)next;
                game->primary_cursed = new_cursed;
                game->reload_frames = 0u;
                game->players[0].unarmed = 0u;
                {
                    NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
                    (void)nt_pool_release(&game->pickup_pool, collected);
                }
                ++game->pickups_collected;
                return true;
            }
            take_second_weapon(game, nearest, p, next, old, new_cursed);
            ++game->pickups_collected;
            return true;
        } else if (p->type == NT_PICKUP_AMMO) {
            const NtWeaponData *w = current_weapon(game);
            const uint8_t type = p->ammo_type ? p->ammo_type : (w ? w->ammo_type : 0u);
            uint16_t capacity;
            if (type >= 6u) return false;
            capacity = nt_game_ammo_cap(game, type); /* 0 for melee */
            if (!capacity) return false;
            {
                const unsigned gain = p->amount > 0 ? (unsigned)p->amount +
                        (nt_game_has_crown(game, NT_CROWN_HASTE) ? 1u : 0u) : 0u;
                unsigned amount = (unsigned)game->ammo[type] + gain;
                game->ammo[type] = (uint16_t)(amount > capacity ? capacity : amount);
                /* AmmoPickup/Collision_Player.gml:8: the co-op ultra gives it to every player. */
                if (game->coop_ultra == 1u && game->active_player_count > 1u) {
                    game->share_from = game->partner_in_turn ? 1u : 0u;
                    game->share_ammo[type] = (uint16_t)(game->share_ammo[type] + gain);
                }
            }
        } else if (p->type == NT_PICKUP_HEALTH) {
            NtEntity *mutable_player = nt_entity_get(&game->entities, game->player);
            int16_t gain;
            if (!mutable_player) return false;
            /* Second Stomach (HPPickup/Collision_Player.gml:18): +2 HP extra from medkits! */
            gain = (int16_t)(p->amount + (nt_game_has_mutation(game, NT_MUT_SECOND_STOMACH) ? 2 : 0) +
                (nt_game_has_crown(game, NT_CROWN_HASTE) ? 1 : 0)); /* HPPickup/Create_0.gml */
            mutable_player->hp += gain;
            if (mutable_player->hp > (int16_t)game->player_max_hp)
                mutable_player->hp = (int16_t)game->player_max_hp;
            /* HPPickup/Collision_Player.gml:11: the same co-op ultra heals every player. */
            if (game->coop_ultra == 1u && game->active_player_count > 1u) {
                game->share_from = game->partner_in_turn ? 1u : 0u;
                game->share_hp = (int16_t)(game->share_hp + gain);
            }
        } else if (p->type == NT_PICKUP_ROGUE_AMMO) {
            /* RogueAmmo/Collision_Player.gml:7-15: +1 (+2 with Super Portal Strike!) up to rogue_ammo_max. */
            NtPlayerState *ps = &game->players[0];
            if (ps->active && ps->rogue_ammo < ps->rogue_ammo_max) {
                const uint8_t add = nt_game_has_ultra(game, NT_RACE_ROGUE, 1u) ? 2u : 1u;
                ps->rogue_ammo = (uint8_t)(ps->rogue_ammo + add);
                if (ps->rogue_ammo > ps->rogue_ammo_max) ps->rogue_ammo = ps->rogue_ammo_max;
                if (ps->ability_state == NT_ABILITY_EMPTY) ps->ability_state = NT_ABILITY_READY;
            }
        } else return false;
        ++game->pickups_collected;
        spawn_pickup_disappear(game, p);
        {
            NtHandle collected = { (uint16_t)nearest, game->pickup_generations[nearest] };
            (void)nt_pool_release(&game->pickup_pool, collected);
        }
        return true;
    }
}

const NtGamePickup *nt_game_nearest_weapon_drop(const NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game) return NULL;
    player = nt_game_player(game);
    if (!player) return NULL;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON || !p->active || !p->visible) continue;
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    if (nearest == NT_GAME_PICKUP_CAPACITY) return NULL;
    return &game->pickup_storage[nearest];
}

const NtWeaponData *nt_game_nearest_weapon_pickup(const NtGame *game)
{
    const NtGamePickup *drop = nt_game_nearest_weapon_drop(game);
    return drop ? nt_weapon_by_id(drop->weapon_id) : NULL;
}

bool nt_game_pickup_nearest(NtGame *game)
{
    const NtEntity *player;
    size_t i, nearest = NT_GAME_PICKUP_CAPACITY;
    float nearest_d2 = 1.0e30f;
    if (!game || !NT_DEBUG_PICKUPS_WITH_B) return false;
    player = nt_game_player(game);
    if (!player) return false;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const NtGamePickup *p = &game->pickup_storage[i];
        float dx, dy, d2;
        if (p->type != NT_PICKUP_WEAPON) continue; /* Drops are automatic in the GML. */
        dx = p->x - player->x; dy = p->y - player->y; d2 = dx * dx + dy * dy;
        if (player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
            player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
            player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
            player->y - nt_player_mask_extents[2] <= p->y + 13.0f && d2 < nearest_d2) {
            nearest = i; nearest_d2 = d2;
        }
    }
    return nearest != NT_GAME_PICKUP_CAPACITY && collect_pickup(game, nearest);
}

/* WepPickup/Alarm_1.gml: Determination puts the thrown weapon back into a free hand. */
static bool return_thrown_weapon(NtGame *game, const NtGamePickup *p)
{
    const bool mate = p->thrower && game->active_player_count > 1u;
    const int index = weapon_index_by_id(p->weapon_id);
    const NtEntity *pl;
    bool taken = false;
    if (index < 0) return false;
    if (mate) nt_game_partner_enter(game);
    pl = nt_game_player(game);
    if (pl && (pl->hp > 0 || game->players[0].headless)) {
        if (game->players[0].unarmed) {
            game->weapon_index = (size_t)index;
            game->players[0].unarmed = 0u;
            game->primary_cursed = p->cursed;
            game->reload_frames = 0u;
            taken = true;
        } else if (!game->secondary_weapon_id) {
            game->secondary_weapon_id = p->weapon_id;
            game->secondary_cursed = p->cursed;
            game->secondary_reload_frames = 0u;
            taken = true;
        }
    }
    if (taken) /* WepPickup/Alarm_1: AnimParticle sprChickenB, 6 frames at 0.4 */
        spawn_player_fx(game, NT_PFX_CHICKEN_RETURN, !mate, pl->x, pl->y, 15u);
    if (mate) nt_game_partner_leave(game);
    if (taken) {
        unsigned n;
        for (n = 0u; n < 4u; ++n)
            spawn_weapon_fx(game, NT_FX_DUST, p->x + rng_range(&game->rng, -6.0f, 6.0f),
                p->y + rng_range(&game->rng, -6.0f, 6.0f), 0.0f, 0.0f, 0.0f, 12u);
    }
    emit_sfx(game, NT_SND_sndChickenReturn, NT_SFX_PLAY);
    return taken;
}

/* WepPickup/Collision_hitme.gml: 22 + 2 per level. Chicken's Throne Butt goes through at 80% of the speed. */
static void thrown_weapon_hits(NtGame *game, NtGamePickup *p)
{
    const float ang = atan2f(-p->vy, p->vx) * 180.0f / NT_PI;
    const float dmg = 22.0f + 2.0f * (float)game->level;
    bool hit = false;
    size_t i;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY && !hit; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *ee;
        if (!game->enemy_used[i] || !en->active || en->dead || en->hurt_ticks) continue; /* scr_can_hit */
        ee = nt_entity_get_const(&game->entities, en->entity);
        if (ee && hypotf(ee->x - p->x, ee->y - p->y) <= 16.0f)
            hit = nt_game_damage_enemy(game, en->entity, dmg, 6.0f, ang);
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY && !hit; ++i)
        if (boss_is_foe(game, i) && !game->boss_storage[i].hurt_ticks &&
            boss_point_in_hitbox(&game->boss_storage[i], p->x, p->y, 6.0f))
            hit = nt_game_damage_boss(game, i, dmg);
    if (!hit) return;
    spawn_weapon_fx(game, NT_FX_THROW_HIT, p->x, p->y, 0.0f, 0.0f, rng_range(&game->rng, 0.0f, 360.0f), 10u);
    if (nt_game_has_mutation(game, NT_MUT_THRONE_BUTT)) {
        p->vx *= 0.8f; p->vy *= 0.8f;
    } else {
        p->vx = -p->vx * 0.35f; p->vy = -p->vy * 0.35f;
        p->thrown = 2u;
    }
}

static bool fly_thrown_weapon(NtGame *game, NtGamePickup *p)
{
    if (p->thrown) {
        const float tspd = hypotf(p->vx, p->vy);
        if (tspd < 1.0f) {
            p->thrown = 0u;
        } else {
            const float nx = p->x + p->vx, ny = p->y + p->vy;
            bool bounced = false;
            if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
            else p->x = nx;
            if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
            else p->y = ny;
            if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
            p->angle += p->rotspeed * tspd * 2.0f;
            if (p->thrown == 2u) {
                const float ns = hypotf(p->vx, p->vy);
                if (ns > 0.5f) {
                    p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                } else {
                    p->vx = p->vy = 0.0f; p->thrown = 0u;
                }
            }
            if (tspd > 4.0f) thrown_weapon_hits(game, p);
            return true;
        }
    }
    return false;
}

static bool pull_weapon_to_portal(NtGame *game, size_t i, NtGamePickup *p)
{
    if (game->portal_active && !game->portal_spawn_ticks) {
        const float pdx = game->portal_x - p->x, pdy = game->portal_y - p->y;
        const float pd = hypotf(pdx, pdy);
        if (pd <= 16.0f) {
            if (game->persistent_wep_count < NT_GAME_PERSISTENT_WEP_CAPACITY) {
                NtPersistentWep *pw = &game->persistent_weps[game->persistent_wep_count++];
                pw->weapon_id = p->weapon_id;
                pw->has_ammo = p->has_ammo;
                pw->cursed = p->cursed;
            }
            {
                NtHandle absorbed = { (uint16_t)i, game->pickup_generations[i] };
                (void)nt_pool_release(&game->pickup_pool, absorbed);
            }
            return true;
        }
        if (pd <= 96.0f &&
            !enemy_line_blocked(game, p->x, p->y, game->portal_x, game->portal_y)) {
            const float pspd = pd > 48.0f ? 2.0f : 5.0f;
            const float nx = p->x + (pdx / pd) * pspd;
            const float ny = p->y + (pdy / pd) * pspd;
            if (!blocked(game, nx, p->y)) p->x = nx;
            if (!blocked(game, p->x, ny)) p->y = ny;
            p->angle -= 15.0f * (p->rotspeed != 0.0f ? p->rotspeed : 1.0f);
        }
    }
    return false;
}

static bool touch_chest(NtGame *game, const NtEntity *player, size_t i, NtGamePickup *p)
{
    if (is_chest_pickup(p->type)) {
        const float cdx = player->x - p->x, cdy = player->y - p->y;
        const float radius = (p->type == NT_PICKUP_BIG_WEAPON_CHEST ||
            p->type == NT_PICKUP_CURSED_BIG_CHEST ||
            p->type == NT_PICKUP_GIANT_WEAPON_CHEST ||
            p->type == NT_PICKUP_GIANT_AMMO_CHEST) ? 24.0f : 16.0f;
        if (p->image_index < 1.0f)
            p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
        else p->image_index += 0.4f; /* chestprop/Step_0.gml:4-7 */
        if (p->image_index >= 7.0f) p->image_index = 0.0f;
        /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
        if (p->thrown) {
            const float tspd = hypotf(p->vx, p->vy);
            if (tspd < 1.0f) {
                p->thrown = 0u;
            } else {
                const float nx = p->x + p->vx, ny = p->y + p->vy;
                bool bounced = false;
                if (blocked(game, nx, p->y)) { p->vx = -p->vx * 0.4f; p->vy *= 0.4f; bounced = true; }
                else p->x = nx;
                if (blocked(game, p->x, ny)) { p->vy = -p->vy * 0.4f; p->vx *= 0.4f; bounced = true; }
                else p->y = ny;
                if (bounced) p->thrown = 2u; /* WepPickup/Collision_Wall.gml:7: friction = 0.5 after wall bounce */
                p->angle += p->rotspeed * tspd * 2.0f;
                if (p->thrown == 2u) {
                    const float ns = hypotf(p->vx, p->vy);
                    if (ns > 0.5f) {
                        p->vx *= (ns - 0.5f) / ns; p->vy *= (ns - 0.5f) / ns;
                    } else {
                        p->vx = p->vy = 0.0f; p->thrown = 0u;
                    }
                }
                if (tspd > 4.0f) thrown_weapon_hits(game, p);
                return true;
            }
        }
        /* Chest Collision_Player events are automatic; button B is not used. */
        if (cdx * cdx + cdy * cdy <= radius * radius) (void)collect_pickup(game, i);
        return true;
    }
    return false;
}

static void update_drop_pickups(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    size_t i;
    if (!game || !player) return;
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        NtGamePickup *p;
        float dx, dy, distance, step_x, step_y;
        if (!game->pickup_used[i]) continue;
        p = &game->pickup_storage[i];
        player = (ai_ref_at(game, p->x, p->y), nt_game_player(game)); /* co-op: the nearest player */
        if (p->type == NT_PICKUP_WEAPON) {
            /* WepPickup/Step_0.gml:4-7: 7-frame glint + sliding motion with friction 0.4. */
            float spd = hypotf(p->vx, p->vy);
            if (p->return_ticks && --p->return_ticks == 0u && return_thrown_weapon(game, p)) {
                const NtHandle back = { (uint16_t)i, game->pickup_generations[i] };
                (void)nt_pool_release(&game->pickup_pool, back);
                continue;
            }
            if (p->image_index < 1.0f)
                p->image_index += rng_range(&game->rng, 0.0f, 0.04f);
            else p->image_index += 0.4f;
            if (p->image_index >= 7.0f) p->image_index = 0.0f;
            /* Chicken Throw Weapon (WepPickup/Step_0.gml:10-36, Collision_hitme.gml:1-18, Collision_Wall.gml:4-8) */
            if (fly_thrown_weapon(game, p)) continue;
            /* Player/Collision_WepPickup.gml:90-105: walking over a fresh WepPickup grants 2x ammo immediately! */
            if (p->has_ammo && p->visible &&
                player->x + nt_player_mask_extents[1] >= p->x - 14.0f &&
                player->x - nt_player_mask_extents[0] <= p->x + 13.0f &&
                player->y + nt_player_mask_extents[3] >= p->y - 14.0f &&
                player->y - nt_player_mask_extents[2] <= p->y + 13.0f) {
                const NtWeaponData *wd = nt_weapon_by_id(p->weapon_id);
                if (wd && wd->ammo_type >= 1u && wd->ammo_type <= 5u) {
                    take_weapon_ammo_by(game, player, wd->ammo_type);
                }
                p->has_ammo = 0u;
            }
            if (spd > 0.0f) {
                const float nx = p->x + p->vx, ny = p->y + p->vy;
                if (blocked(game, nx, p->y)) p->vx = -p->vx;
                else p->x = nx;
                if (blocked(game, p->x, ny)) p->vy = -p->vy;
                else p->y = ny;
                p->angle += p->rotspeed * spd * 2.0f;
                if (spd <= 0.4f) p->vx = p->vy = 0.0f;
                else {
                    p->vx *= (spd - 0.4f) / spd;
                    p->vy *= (spd - 0.4f) / spd;
                }
            }
            /* Portal/Create_0.gml:47-50 + WepPickup/Collision_Portal.gml:4-6:
               attract WepPickup within 96 px toward Portal and carry absorbed weapons to next level! */
            if (pull_weapon_to_portal(game, i, p)) continue;
            continue;
        }
        if (touch_chest(game, player, i, p)) continue;
        if (p->lifetime_ticks) {
            --p->lifetime_ticks;
            if (p->lifetime_ticks <= 62u) {
                if (p->blink_ticks) --p->blink_ticks;
                if (!p->blink_ticks) {
                    p->visible = (uint8_t)!p->visible;
                    p->blink_ticks = 2u;
                }
            }
            if (!p->lifetime_ticks) {
                NtHandle expired = {(uint16_t)i, game->pickup_generations[i]};
                if (p->type == NT_PICKUP_AMMO && p->cursed) { /* CursedPickup/Alarm_0.gml */
                    nt_game_spawn_explosion_typed(game, p->x, p->y, NT_EXPLO_SMALL);
                    emit_sfx(game, NT_SND_sndCursedPickupDisappear, NT_SFX_PLAY);
                } else spawn_pickup_disappear(game, p);
                (void)nt_pool_release(&game->pickup_pool, expired);
                continue;
            }
        }
        p->image_index += 0.4f; /* AmmoPickup/HPPickup Step_0.gml:4-9 */
        dx = player->x - p->x; dy = player->y - p->y;
        distance = hypotf(dx, dy);
        /* AmmoPickup/HPPickup Step_0.gml:25-34,41-49 + Plutonium Hunger (+64 px attraction)! */
        if (distance < (32.0f + (nt_game_has_mutation(game, NT_MUT_PLUTONIUM_HUNGER) ? 64.0f : 0.0f)) || game->portal_active) {
            if (distance > 0.0f) {
                step_x = dx * 6.0f / distance;
                step_y = dy * 6.0f / distance;
                if (!blocked(game, p->x + step_x, p->y)) p->x += step_x;
                if (!blocked(game, p->x, p->y + step_y)) p->y += step_y;
            }
        }
        dx = player->x - p->x; dy = player->y - p->y;
        /* Pickup sprite-mask extents are not generated yet; use a conservative
           contact threshold while preserving the source's collision-driven pickup. */
        if (dx * dx + dy * dy <= 8.0f * 8.0f) (void)collect_pickup(game, i);
    }
    game->ai_ref_valid = 0u;
}

void nt_game_reset_progression(NtGame *game, uint32_t mutation_seed)
{
    uint8_t pi;
    if (!game) return;
    game->rad = 0u;
    game->level = 1u;
    game->max_rad = 60u; /* GameCont/Create_0.gml:24-25 */
    game->skillpoints = 0u;
    game->ultrapoints = 0u;
    game->rads_spawned_enemy = 0u;
    game->rads_spawned_chest = 0u;
    game->rads_spawned_prop = 0u;
    game->rads_collected_total = 0u;
    game->trajectory_test_active = 0u;
    game->ability_test_active = 0u;
    game->heavyheart_count = game->heavyheart_offered = 0u;
    game->patience_pending = 0u;
    game->patience_pick = game->patience_skill = 0u;
    game->level_up_fx_ticks = 0u;
    memset(game->mutations, 0, sizeof(game->mutations));
    memset(game->mutation_order, 0, sizeof(game->mutation_order));
    game->mutation_order_count = 0u;
    game->mutation_screen_active = 0u;
    game->ultra_screen_active = 0u;
    game->mutation_offer_count = 0u;
    for (pi = 0u; pi < NT_MAX_PLAYERS; ++pi) {
        game->players[pi].ultra_id_hook = 0u;
        game->players[pi].throne_butt_hook = 0u;
    }
    nt_rng_seed(&game->mutation_rng, mutation_seed ? mutation_seed : 0x51A7BEEFu);
}

bool nt_game_has_mutation(const NtGame *game, uint8_t mut_id)
{
    if (!game || mut_id == 0u || mut_id > NT_MUTATION_COUNT) return false;
    return game->mutations[mut_id] != 0u;
}

uint8_t nt_game_exp_bar_frame(const NtGame *game)
{
    /* scripts/scrDrawPlayerHUD/scrDrawPlayerHUD.gml:190: min(1, rad / max_rad) * 16 */
    float ratio;
    int frame;
    if (!game || game->max_rad == 0u) return 0u;
    ratio = (float)game->rad / (float)game->max_rad;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    frame = (int)floorf(ratio * 16.0f);
    if (frame < 0) frame = 0;
    if (frame > 16) frame = 16;
    return (uint8_t)frame;
}

void nt_game_add_rads(NtGame *game, uint32_t amount)
{
    /* objects/GameCont/Step_0.gml:42-98: max_rad = max(1, level) * 60, PLAYER_LEVEL_MAX = 10.
       Horror Ultra C (Meltdown, Step_0.gml:46): doubles level-10 rad cap (600 -> 1200)! */
    if (!game || amount == 0u) return;
    if (game->level == 0u) game->level = 1u;
    if (game->max_rad == 0u) game->max_rad = (uint32_t)game->level * 60u;
    if (game->level >= 10u && team_ultra(game, NT_RACE_HORROR, 3u) && game->max_rad < 1200u)
        game->max_rad = 1200u;
    game->rads_collected_total += amount;
    game->rad += amount;
    while (game->rad >= game->max_rad) {
        if (game->level < 10u) {
            game->rad -= game->max_rad;
            ++game->level;
            game->max_rad = (uint32_t)game->level * 60u;
            if (game->level < 10u) ++game->skillpoints;
            else {
                ++game->ultrapoints; /* GameCont/Step_0.gml:55-65: Level 10 triggers Ultra! */
                game->events.flags |= NT_EV_ULTRA;
            }
            game->level_up_fx_ticks = NT_LEVEL_UP_TICKS;
        } else {
            game->rad = game->max_rad;
            break;
        }
    }
}
