/* Ultra mutations: the choice and what each one gives. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

bool nt_game_has_ultra(const NtGame *game, uint8_t race_id, uint8_t ultra_num)
{
    if (!game || !game->players[0].active || ultra_num == 0u) return false;
    return game->players[0].race_id == race_id && game->players[0].ultra_id_hook == ultra_num;
}

/* Opens the ultra screen for `race` (0 = the co-op pair) and says who picks. */
static bool open_ultra_screen(NtGame *game, uint8_t race, uint8_t owner)
{
    const uint8_t count = nt_ultra_count_for_race(race);
    uint8_t i;
    if (count == 0u) return false;
    game->mutation_offer_count = count;
    for (i = 0u; i < count && i < NT_GAME_MUTATION_OFFER_MAX; ++i)
        game->mutation_offers[i] = (uint8_t)(i + 1u);
    game->ultra_race = race;
    game->ultra_owner = owner;
    game->ultra_screen_active = 1u;
    game->mutation_screen_active = 1u;
    return true;
}

bool nt_game_begin_ultra_screen(NtGame *game)
{
    /* objects/UltraIcon/Create_0.gml + LevCont/Create_0.gml:105-130: offers 2 Ultras (3 for Horror).
       Co-op (adaptation asked for by the user): the shared pair, or each player's own ultras one after the other. */
    if (!game || game->ultrapoints == 0u) return false;
    game->ultra_partner_pending = 0u;
    if (game->active_player_count > 1u && game->coop_ultra_mode)
        return game->coop_ultra == 0u && open_ultra_screen(game, 0u, 0u);
    game->ultra_partner_pending = game->active_player_count > 1u ? 1u : 0u;
    return open_ultra_screen(game, game->player_race_id, 0u);
}

void nt_game_set_coop_ultra_mode(NtGame *game, uint8_t shared)
{
    if (game) game->coop_ultra_mode = shared ? 1u : 0u;
}

uint8_t nt_game_selection_owner(const NtGame *game)
{
    return game && game->ultra_screen_active ? game->ultra_owner : 0u;
}

/* UltraIcon/Other_10: ultr_msnd[race, ultra]; underwater it is sndOasisShoot. */
static void emit_ultra_sound(NtGame *game, unsigned race, unsigned ultra)
{
#define U(n) {NT_SND_snd##n##UltraA, NT_SND_snd##n##UltraB}
    static const uint16_t sounds[15][2] = {
        U(Fish), U(Crystal), U(Eyes), U(Melting), U(Plant), U(YV), U(Steroids), U(Robot),
        U(Chicken), U(Rebel), U(Horror), U(Rogue), {NT_SND_NONE, NT_SND_NONE},
        U(Skeleton), U(Frog)};
#undef U
    if (race < 1u || race > 15u || ultra < 1u || ultra > 3u) return;
    emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisShoot :
        ultra == 3u ? NT_SND_sndHorrorUltraC : sounds[race - 1u][ultra - 1u], NT_SFX_PLAY);
}

/* The ultra of the player in the fields (the host, or the partner while swapped in). */
static void apply_player_ultra(NtGame *game, uint8_t ultra_num)
{
    /* objects/UltraIcon/Other_10.gml:1-20 + scripts/scrUltras/scrUltras.gml:57-168. */
    NtPlayerState *ps = &game->players[0];
    NtEntity *pl = nt_entity_get(&game->entities, game->player);
    ps->ultra_id_hook = ultra_num;
    emit_ultra_sound(game, ps->race_id, ultra_num);
    /* GameCont/Other_5.gml:30-43: choosing an Ultra as Y.V. sets gocrib = true -> enters 107-1 Crib! */
    if (ps->race_id == NT_RACE_VENUZ) {
        game->gocrib = 1u;
    }
    /* Immediate one-time Ultra effects */
    if (ps->race_id == NT_RACE_CRYSTAL && ultra_num == 1u) {
        /* Fortress (scrUltras.gml:67): +6 max_hp and +6 hp */
        game->player_max_hp += 6.0f;
        if (pl) { pl->hp += 6; game->player_last_hp = (float)pl->hp; }
    } else if (ps->race_id == NT_RACE_MELTING && ultra_num == 2u) {
        /* Detachment (scrUltras.gml:82): +3 mutations, half max_hp (ceil) */
        const float half = ceilf(game->player_max_hp * 0.5f);
        game->player_max_hp = half < 1.0f ? 1.0f : half;
        if (pl && pl->hp > (int16_t)game->player_max_hp) {
            pl->hp = (int16_t)game->player_max_hp;
            game->player_last_hp = game->player_max_hp;
        }
        game->skillpoints = (uint8_t)(game->skillpoints + 3u);
    } else if (ps->race_id == NT_RACE_HORROR && ultra_num == 3u) {
        /* Meltdown (GameCont/Step_0.gml:46): double level-10 rad cap (600 -> 1200) */
        if (game->level >= 10u) game->max_rad = 1200u;
    } else if (ps->race_id == NT_RACE_ROGUE && ultra_num == 1u) {
        /* Super Portal Strike (RogueAmmo/Collision_Player.gml:7): double capacity (3 -> 6) */
        ps->rogue_ammo_max = 6u;
        ps->rogue_ammo = (uint8_t)(ps->rogue_ammo + 3u);
        if (ps->rogue_ammo > ps->rogue_ammo_max) ps->rogue_ammo = ps->rogue_ammo_max;
    } else if (ps->race_id == NT_RACE_FISH && ultra_num == 2u) {
        ps->gun_warrant_ticks = 210u;
    } else if (ps->race_id == NT_RACE_SKELETON && ultra_num == 1u) {
        const NtPlayableCharacter *ch = nt_playable_character_by_id(NT_RACE_MELTING);
        memset(game->mutations, 0, sizeof(game->mutations));
        ps->ultra_id_hook = 0u;
        ps->race_id = NT_RACE_MELTING;
        game->player_race_id = NT_RACE_MELTING;
        ps->max_hp = ch->max_hp;
        ps->max_speed = ch->max_speed;
        ps->accuracy = ch->accuracy;
        ps->ability_is_hold = ch->ability_is_hold;
        game->player_max_hp = (float)ch->max_hp;
        if (pl && pl->hp > (int16_t)ch->max_hp) pl->hp = (int16_t)ch->max_hp;
        if (pl) game->player_last_hp = (float)pl->hp;
        game->skillpoints = 8u;
        game->ultrapoints = 1u;
        game->level = 10u;
        game->rad = 0u;
    }
}

bool nt_game_select_ultra_offer(NtGame *game, uint8_t offer_index)
{
    uint8_t ultra_num;
    if (!game || !game->ultra_screen_active || offer_index >= game->mutation_offer_count) return false;
    ultra_num = game->mutation_offers[offer_index];
    if (game->ultra_race == 0u) {
        /* Race.CoopUltra (scrUltras.gml:48-55): both players get it. */
        game->coop_ultra = ultra_num;
        emit_sfx(game, ultra_num == 1u ? NT_SND_sndCoopUltraA : NT_SND_sndCoopUltraB, NT_SFX_PLAY);
        if (game->ultrapoints > 0u) --game->ultrapoints;
    } else if (game->ultra_owner == 0u && game->ultra_partner_pending) {
        /* Each picks their own: the host first, then the second player gets the same screen for their mutant. */
        apply_player_ultra(game, ultra_num);
        game->ultra_partner_pending = 0u;
        if (open_ultra_screen(game, game->partner.player_race_id, 1u)) return true;
        if (game->ultrapoints > 0u) --game->ultrapoints;
        game->ultra_screen_active = 0u;
        game->mutation_screen_active = 0u;
        game->mutation_offer_count = 0u;
        return true;
    } else {
        if (game->ultrapoints > 0u) --game->ultrapoints;
        if (game->ultra_owner == 1u) {
            nt_game_partner_enter(game);
            apply_player_ultra(game, ultra_num);
            nt_game_partner_leave(game);
        } else {
            apply_player_ultra(game, ultra_num);
        }
    }
    game->ultra_screen_active = 0u;
    game->mutation_screen_active = 0u;
    game->mutation_offer_count = 0u;
    if (game->skillpoints > 0u) (void)nt_game_begin_mutation_screen(game);
    return true;
}
