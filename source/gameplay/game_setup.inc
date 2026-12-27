/* Starting a game and choosing its character. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static void ai_pre_update(NtEntityWorld *world, const NtEntity *entity, void *context);

void nt_game_init(NtGame *game, uint32_t seed)
{
    NtEntityOps ops;
    if (!game) return;
    memset(game, 0, sizeof(*game));
    nt_entity_world_init(&game->entities);
    game->entities.pre_update = ai_pre_update;
    ops.update = player_update; ops.draw = player_draw; ops.destroy = player_destroy;
    (void)nt_entity_register_type(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER, ops);
    game->player = nt_entity_create(&game->entities, NT_GAME_ENTITY_TYPE_PLAYER);
    if (game->player.index != UINT16_MAX) {
        NtEntity *p = nt_entity_get(&game->entities, game->player);
        p->hp = (int16_t)nt_base_character.max_hp;
        game->player_max_hp = nt_base_character.max_hp;
        game->player_last_hp = nt_base_character.max_hp;
        game->player_melee_flip = 1;
    }
    (void)nt_pool_init(&game->projectile_pool, game->projectile_storage,
        game->projectile_generations, game->projectile_used,
        NT_GAME_PROJECTILE_CAPACITY, sizeof(game->projectile_storage[0]));
    (void)nt_ring_init(&game->decor_ring, game->decor_storage,
        NT_GAME_DECOR_CAPACITY, sizeof(game->decor_storage[0]));
    (void)nt_pool_init(&game->pickup_pool, game->pickup_storage,
        game->pickup_generations, game->pickup_used, NT_GAME_PICKUP_CAPACITY,
        sizeof(game->pickup_storage[0]));
    (void)nt_pool_init(&game->portal_pool, game->portal_storage,
        game->portal_generations, game->portal_used, NT_GAME_PORTAL_CAPACITY,
        sizeof(game->portal_storage[0]));
    (void)nt_pool_init(&game->rad_pool, game->rad_storage,
        game->rad_generations, game->rad_used, NT_GAME_RAD_CAPACITY,
        sizeof(game->rad_storage[0]));
    nt_game_reset_progression(game, seed ^ 0x51A7BEEFu);
    game->current_area_id = 1;
    (void)nt_pool_init(&game->enemy_pool, game->enemy_storage,
        game->enemy_generations, game->enemy_used, NT_GAME_ENEMY_CAPACITY,
        sizeof(game->enemy_storage[0]));
    (void)nt_pool_init(&game->boss_pool, game->boss_storage,
        game->boss_generations, game->boss_used, NT_GAME_BOSS_CAPACITY,
        sizeof(game->boss_storage[0]));
    (void)nt_ring_init(&game->corpse_ring, game->corpse_storage,
        NT_GAME_CORPSE_CAPACITY, sizeof(game->corpse_storage[0]));
    (void)nt_spawn_queue_init(&game->enemy_spawn_queue,
        game->enemy_spawn_storage, NT_GAME_SPAWN_QUEUE_CAPACITY);
    nt_rng_seed(&game->rng, seed);
    nt_rng_seed(&game->weapon_rng, seed ^ WEAPON_STREAM);
    game->aim_degrees = 0.0f;
    game->player_animation_state = NT_GAME_STATE_IDLE;
    nt_game_set_character(game, 1u); /* Fish default + populates players[0], active_player_count=1 */
    /* Starting bullets: 3x pickup amount (120 for Fish, 96 for non-Fish; scrAmmoInit.gml:105-128). */
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
    game->ammo[2] = 0;
}

static size_t find_weapon_index_by_id(uint16_t weapon_id)
{
    size_t i;
    for (i = 0; i < nt_arsenal_weapon_count; ++i)
        if (nt_arsenal_weapons[i].id == weapon_id) return i;
    return 0u;
}

void nt_game_set_character(NtGame *game, uint8_t race_id)
{
    const NtPlayableCharacter *ch;
    NtPlayerState *ps;
    NtEntity *player;
    if (!game) return;
    if (!nt_playable_character_by_id(race_id)) race_id = 1u;
    ch = nt_playable_character_by_id(race_id);
    if (!ch) return;
    game->player_race_id = ch->race_id;
    game->active_player_count = 1u;
    memset(game->players, 0, sizeof(game->players));
    ps = &game->players[0];
    ps->active = 1u;
    ps->race_id = ch->race_id;
    ps->max_hp = ch->max_hp;
    ps->max_speed = ch->max_speed;
    ps->accuracy = ch->accuracy;
    ps->reload_scale = ch->reload_scale;
    ps->starter_weapon_id = ch->starter_weapon_id;
    ps->starter_bwep_id = ch->starter_bwep_id;
    ps->ability_is_hold = ch->ability_is_hold;
    ps->ability_state = NT_ABILITY_READY;
    ps->rogue_ammo = (ch->race_id == NT_RACE_ROGUE) ? 1u : 0u;
    ps->rogue_ammo_max = (ch->race_id == NT_RACE_ROGUE) ? 3u : 0u;
    game->player_max_hp = (float)ch->max_hp +
        (nt_game_has_mutation(game, NT_MUT_RHINO_SKIN) ? 4.0f : 0.0f);
    game->player_last_hp = game->player_max_hp;
    player = nt_entity_get(&game->entities, game->player);
    if (player) player->hp = (int16_t)game->player_max_hp;
    game->weapon_index = find_weapon_index_by_id(ch->starter_weapon_id);
    game->secondary_weapon_id = ch->starter_bwep_id;
    game->primary_cursed = 0u;
    game->secondary_cursed = 0u;
    game->reload_frames = 0u;
    game->secondary_reload_frames = 0u;
    game->ammo[1] = (uint16_t)(nt_game_ammo_pickup_amount(game, 1u) * nt_base_character.start_ammo_multiplier);
    if (game->ammo[1] > nt_base_character.max_bullet_ammo)
        game->ammo[1] = nt_base_character.max_bullet_ammo;
}

const NtPlayerState *nt_game_player_state(const NtGame *game, uint8_t player_index)
{
    if (!game || player_index >= NT_MAX_PLAYERS) return NULL;
    return &game->players[player_index];
}

size_t nt_game_format_ability_hud(const NtGame *game, bool english,
    char *out, size_t out_size)
{
    const NtPlayerState *ps;
    const NtPlayableCharacter *ch;
    const char *label;
    const char *state_txt;
    int n;
    if (!out || !out_size) return 0u;
    out[0] = '\0';
    if (!game) return 0u;
    ps = &game->players[0];
    ch = nt_playable_character_by_id(game->player_race_id);
    if (!ch) return 0u;
    label = english ? ch->active_label_en : ch->active_label_es;
    if (ch->race_id == NT_RACE_ROGUE) {
        n = snprintf(out, out_size, "L: %s %u/%u",
            label, (unsigned)ps->rogue_ammo, (unsigned)ps->rogue_ammo_max);
    } else {
        if (ps->ability_state == NT_ABILITY_ACTIVE)
            state_txt = english ? "ACTIVE" : "ACTIVA";
        else if (ps->ability_state == NT_ABILITY_COOLDOWN)
            state_txt = english ? "WAIT" : "ESPERA";
        else if (ps->ability_state == NT_ABILITY_EMPTY)
            state_txt = english ? "EMPTY" : "VACIA";
        else
            state_txt = english ? "READY" : "LISTA";
        n = snprintf(out, out_size, "L: %s [%s]", label, state_txt);
    }
    return (n > 0 && (size_t)n < out_size) ? (size_t)n : strlen(out);
}
