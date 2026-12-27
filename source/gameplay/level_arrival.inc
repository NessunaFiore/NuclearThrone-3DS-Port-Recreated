/* Arriving at a level: positions, start bonuses and floating texts. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* GenCont/Destroy_0.gml:226-228: at Halloween a wolf howls on subarea 1 if there are Bandits. */
void nt_game_halloween_howl(NtGame *game, unsigned subarea)
{
    size_t i;
    if (!game || !game->halloween || subarea != 1u) return;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        if (!game->enemy_used[i] || !e->active || !e->source || strcmp(e->source->name, "Bandit")) continue;
        emit_sfx(game, NT_SND_sndHalloweenWolf, NT_SFX_PLAY);
        return;
    }
}

/* After the level is loaded: loading it wipes the allies. */
static void arrival_player(NtGame *game, void *arg)
{
    (void)arg;
    /* Rebel Ultra A: Personal Guard (GenCont/Destroy_0.gml:36, Ally/Create_0.gml:11): start with 2 allies of 30 HP! */
    if (nt_game_has_ultra(game, NT_RACE_REBEL, 1u)) {
        const NtEntity *pl_pg = nt_game_player(game);
        if (pl_pg) {
            uint8_t gi, spawned_pg = 0u;
            for (gi = 0u; gi < NT_GAME_ALLY_CAPACITY && spawned_pg < 2u; ++gi) {
                if (!game->allies[gi].active) {
                    NtGameAlly *al = &game->allies[gi];
                    memset(al, 0, sizeof(*al));
                    al->x = pl_pg->x + (spawned_pg == 0u ? -14.0f : 14.0f);
                    al->y = pl_pg->y;
                    al->hp = 30; al->max_hp = 30;
                    al->appear_ticks = 12u; al->fire_cd = 10u; al->decay_ticks = 220u;
                    al->active = 1u;
                    al->owner = game->partner_in_turn;
                    al->voice = spawned_pg;
                    al->voice_ticks = spawned_pg ? 25u : 10u;
                    ++spawned_pg;
                }
            }
        }
    }
}

void nt_game_level_arrival(NtGame *game, unsigned subarea)
{
    const NtEntity *pl = game ? nt_game_player(game) : NULL;
    unsigned n = 0u, k;
    if (!pl || game->debug_map_active) return;
    emit_sfx(game, NT_SND_sndPortalOpen, NT_SFX_PLAY); /* GenCont/Destroy_0.gml:93 */
    for_each_player(game, arrival_player, NULL);
    for (k = 0u; k < 4u; ++k) spawn_portal_spark(game, pl->x, pl->y, 2.0f); /* :90 */
    /* Destroy_0.gml:85-87: Palace (not the throne room), half of the time, 4 IDPDSpawn. */
    if (game->current_area_id == 7 && subarea < 3u && nt_rng_bounded(&game->rng, 2u) == 0u) n += 4u;
    /* Alarm_0.gml:36-42: campfire with a loop: IDPD portals up to 5 + loops. */
    if (game->current_area_id == 0 && game->want_boss_loops)
        n += 5u + (game->want_boss_loops > 4u ? 4u : game->want_boss_loops);
    /* Alarm_1.gml:6-12: a crown just taken. */
    if (game->crown_is_new && !(game->current_area_id == 7 && subarea >= 3u)) {
        game->crown_is_new = 0u;
        ++n;
    }
    for (k = 0u; k < n; ++k)
        (void)nt_game_portal_spawn(game, NT_PORTAL_IDPD_SPAWN, pl->x, pl->y, false);
    {
        /* GenCont/Destroy_0.gml:169-184. The electric guitar needs skin C, which the port does not have. */
        const int loops = (int)game->want_boss_loops - (game->hardmode ? 1 : 0);
        if (game->current_area_id == 0 && loops == 1) {
            const unsigned seats = game->active_player_count > 1u ? 2u : 1u;
            for (k = 0u; k < seats; ++k)
                if ((seats > 1u ? game->seat_race[k] : game->player_race_id) == 1u)
                    (void)spawn_weapon_pickup(game, pl->x, pl->y, 115u, true, false, false);
        }
        if (game->current_area_id == 1 && loops > 0) {
            for (; game->black_swords; --game->black_swords)
                (void)spawn_weapon_pickup(game, pl->x, pl->y, 121u, true, false, false);
        }
    }
}

unsigned nt_game_unstick_entities(NtGame *game)
{
    unsigned moved = 0u;
    size_t i;
    NtEntity *pl;
    if (!game || !game->tiles) return 0u;
    pl = nt_entity_get(&game->entities, game->player);
    if (pl) {
        float x = pl->x, y = pl->y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) { pl->x = x; pl->y = y; ++moved; }
    }
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        NtEntity *ent;
        float x, y;
        if (!game->enemy_used[i] || !game->enemy_storage[i].active) continue;
        ent = nt_entity_get(&game->entities, game->enemy_storage[i].entity);
        if (!ent) continue;
        x = ent->x; y = ent->y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) { ent->x = x; ent->y = y; ++moved; }
    }
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        float x, y;
        if (!game->pickup_used[i]) continue;
        x = game->pickup_storage[i].x; y = game->pickup_storage[i].y;
        if (blocked(game, x, y) && find_free_spot(game, &x, &y)) {
            game->pickup_storage[i].x = x; game->pickup_storage[i].y = y; ++moved;
        }
    }
    return moved;
}

void nt_game_popup(NtGame *game, uint8_t kind, uint8_t arg, int value)
{
    const NtEntity *pl = game ? nt_game_player(game) : NULL;
    size_t i, slot = 0u;
    uint16_t oldest = 0xFFFFu;
    if (!pl) return;
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) {
        if (!game->popups[i].active) { slot = i; oldest = 0u; break; }
        if (oldest == 0xFFFFu || game->popups[i].order < oldest) { oldest = game->popups[i].order; slot = i; }
    }
    game->popups[slot].x = pl->x;
    game->popups[slot].y = pl->y - 8.0f;
    game->popups[slot].value = (int16_t)value;
    game->popups[slot].kind = kind;
    game->popups[slot].arg = arg;
    game->popups[slot].age = 0u;
    game->popups[slot].active = 1u;
    game->popups[slot].order = ++game->popup_counter;
}

bool nt_game_popup_visible(const NtGamePopup *popup)
{
    return popup && popup->active && (popup->age < 30u || (((popup->age - 30u) / 2u) & 1u) != 0u);
}

static void update_popups(NtGame *game)
{
    size_t i, j;
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) {
        NtGamePopup *p = &game->popups[i];
        if (!p->active) continue;
        if (p->age < 30u) p->y -= 2.0f; /* vspeed = -2 until Alarm_1 */
        ++p->age;
        if (p->age >= 50u) p->active = 0u; /* time 10 -> -1 on 2-tick blinks */
    }
    for (i = 0u; i < NT_GAME_POPUP_CAPACITY; ++i) /* Collision_PopupText.gml: the older one makes room */
        for (j = 0u; j < NT_GAME_POPUP_CAPACITY; ++j) {
            NtGamePopup *a = &game->popups[i], *b = &game->popups[j];
            if (i == j || !a->active || !b->active || a->order >= b->order) continue;
            if (fabsf(a->x - b->x) < 40.0f && fabsf(a->y - b->y) < 9.0f) a->y -= 2.0f;
        }
}

/* GenCont/Destroy_0.gml and Player/Other_4.gml: what each player gets on a new level. */
static void level_start_player(NtGame *game, void *arg)
{
    (void)arg;
    /* Crown of Luck (scrCrowns.gml:71-73): start every area at 1 HP! */
    if (nt_game_has_crown(game, NT_CROWN_LUCK)) {
        NtEntity *pl_lk = nt_entity_get(&game->entities, game->player);
        if (pl_lk && pl_lk->hp > 1) { pl_lk->hp = 1; game->player_last_hp = 1.0f; }
    }
    /* Fish Ultra B: Gun Warrant (GenCont/Destroy_0.gml:31): 7s (210 ticks) infinite ammo on level start! */
    if (nt_game_has_ultra(game, NT_RACE_FISH, 2u)) {
        game->players[0].gun_warrant_ticks = 210u;
    }
    /* Rebel passive (Player/Other_4.gml:54-55): portals heal half of missing HP! */
    if (game->player_race_id == NT_RACE_REBEL) {
        NtEntity *pl_reb = nt_entity_get(&game->entities, game->player);
        if (pl_reb && pl_reb->hp > 0 && pl_reb->hp < (int16_t)game->player_max_hp) {
            int16_t heal = (int16_t)(((int16_t)game->player_max_hp - pl_reb->hp) / 2);
            pl_reb->hp = (int16_t)(pl_reb->hp + heal);
            if (pl_reb->hp > (int16_t)game->player_max_hp) pl_reb->hp = (int16_t)game->player_max_hp;
        }
    }
    if (nt_game_has_mutation(game, NT_MUT_HAMMERHEAD)) {
        game->hammerhead_charges = 25u;
        game->hammerhead_hold = 0.0f;
    }
        if (nt_game_has_mutation(game, NT_MUT_STRONG_SPIRIT)) {
        const NtEntity *pl = nt_game_player(game);
        game->strong_spirit_can_refill = 1u; /* GenCont/Destroy_0.gml: can_spirit = 1 on new level */
        if (pl && !game->strong_spirit_ready && pl->hp >= (int16_t)game->player_max_hp &&
            game->player_max_hp > 1.0f) {
            game->strong_spirit_ready = 1u;
            game->strong_spirit_can_refill = 0u;
            game->strong_spirit_index = 0.0f;
            emit_sfx(game, NT_SND_sndStrongSpiritGain, NT_SFX_PLAY);
            spawn_player_fx(game, NT_PFX_STRONG_SPIRIT_REFILL, true, pl->x, pl->y, 12u);
        }
    }
}

static void roll_proto_theme(NtGame *game, void *arg)
{
    const NtEntity *pl = nt_game_player(game);
    (void)arg;
    if (nt_rng_bounded(&game->rng, 20u) == 0u || (pl && pl->hp <= 1)) game->proto_theme = 1u;
}

/* GameCont/Other_5.gml: rolled when leaving a main area (desert to labs), never in the first desert. */
static void update_proto_theme(NtGame *game, uint16_t next_area_id)
{
    const int area = game->current_area_id;
    if (area < 1 || area > 6 || (int)next_area_id != area + 1) return;
    game->proto_theme = 0u;
    if (game->crown_visits < 3u) for_each_player(game, roll_proto_theme, NULL);
    if (!game->want_boss_loops && area == 1) game->proto_theme = 0u;
}

void nt_game_on_level_advance(NtGame *game, uint16_t next_area_id, uint16_t next_subarea)
{
    /* objects/GameCont/Other_5.gml:1-24 tracks nochest, same_weapons_for, hard. */
    size_t i;
    bool unopened_weapon_chest = false;
    const NtWeaponData *primary;
    uint16_t sig_a, sig_b;
    if (!game) return;
    game->proto_chest_active = 0u;
    /* Portal/Alarm_1.gml:6-12: a chicken sword left on the floor of 1-1. */
    if (game->current_area_id == 1 && game->current_subarea == 1u) {
        for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i)
            if (game->pickup_used[i] && game->pickup_storage[i].type == NT_PICKUP_WEAPON &&
                game->pickup_storage[i].weapon_id == 46u && game->black_swords < 8u) ++game->black_swords;
    }
    update_proto_theme(game, next_area_id);
    if (game->current_area_id == 100 && next_area_id != 100u) {
        ++game->crown_visits;
    }
    nt_game_record_waypoint(game, (int16_t)next_area_id, (uint8_t)next_subarea, (uint8_t)game->want_boss_loops);
    game->current_area_id = (int16_t)next_area_id;
    if (next_area_id == 106u) game->tried_hq = 1u; /* Player/Collision_Van: GameCont.triedhq; a Van in the HQ only dies */
    /* GameCont/Other_5.gml:136: hard += scrGameIsHardmode() ? 2 : 1 */
    game->level_hard = (uint16_t)(game->level_hard + (game->hardmode ? 2u : 1u));
    /* Hito 7 Etapa D: Patience (+1 skillpoint next level), Hammerhead (25 walls), Strong Spirit (recharge at full HP). */
    if (game->patience_pending) {
        ++game->skillpoints;
        game->patience_pending = 0u;
        game->patience_pick = 1u;
    }
    for_each_player(game, level_start_player, NULL);
    for (i = 0; i < NT_GAME_PICKUP_CAPACITY; ++i) if (game->pickup_used[i]) {
        const uint8_t t = game->pickup_storage[i].type;
        if (t == NT_PICKUP_WEAPON_CHEST || t == NT_PICKUP_BIG_WEAPON_CHEST ||
            t == NT_PICKUP_CURSED_CHEST || t == NT_PICKUP_CURSED_BIG_CHEST) {
            unopened_weapon_chest = true;
            break;
        }
    }
    if (unopened_weapon_chest && !(next_area_id == 1u && next_subarea == 1u))
        ++game->nochest;
    /* GameCont/Other_5.gml:148-151: unbroken RadChest/RadChestBig/RadMaggotChest increments noradch! */
    {
        bool unbroken_rad = false;
        for (i = 0; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *en = &game->enemy_storage[i];
            if (!game->enemy_used[i] || !en->active || en->dead || !en->source) continue;
            if (strcmp(en->source->name, "RadChest") == 0 ||
                strcmp(en->source->name, "RadChestBig") == 0 ||
                strcmp(en->source->name, "RadMaggotChest") == 0) {
                unbroken_rad = true;
                break;
            }
        }
        if (unbroken_rad) ++game->noradch;
        else game->noradch = 0u;
    }
    primary = current_weapon(game);
    sig_a = primary ? primary->id : 0u;
    sig_b = game->secondary_weapon_id;
    if (sig_a > sig_b) { uint16_t tmp = sig_a; sig_a = sig_b; sig_b = tmp; }
    if (sig_a == game->last_weapon_sig_a && sig_b == game->last_weapon_sig_b)
        ++game->same_weapons_for;
    else {
        game->same_weapons_for = 0u;
        game->last_weapon_sig_a = sig_a;
        game->last_weapon_sig_b = sig_b;
    }
}
