/* Auto aim. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

void nt_game_set_autoaim_percent(NtGame *game, uint8_t player_index, uint8_t percent)
{
    if (!game || player_index >= NT_MAX_PLAYERS) return;
    if (percent > 100u) percent = 100u;
    game->players[player_index].autoaim_percent = percent;
    if (percent == 0u) {
        game->players[player_index].autoaim_has_target = 0u;
        game->players[player_index].autoaim_target.index = UINT16_MAX;
        game->players[player_index].autoaim_target.generation = 0u;
    }
}

float nt_game_compute_autoaim(NtGame *game, uint8_t player_index, float raw_aim_deg, bool has_manual_aim)
{
    /* Hito 9 (adapted from objects/JoystickAttack/Other_10.gml:11-70):
       Pure deterministic function of game state (zero RNG, zero clock).
       Strict FOV (+-200x120 px) and wall LOS (!enemy_line_blocked). Never sees through walls! */
    NtPlayerState *ps;
    const NtEntity *pl;
    const NtWeaponData *wep;
    uint8_t pct;
    float cone_half, best_score = 1.0e30f, best_dir = raw_aim_deg;
    float best_tx = 0.0f, best_ty = 0.0f;
    NtEntityHandle best_handle;
    bool found = false;
    size_t i;
    if (!game || player_index >= NT_MAX_PLAYERS) return raw_aim_deg;
    ps = &game->players[player_index];
    pct = ps->autoaim_percent;
    if (pct == 0u || has_manual_aim) { /* the player's own aim wins while they hold it */
        ps->autoaim_has_target = 0u;
        ps->autoaim_cone_half_deg = 0.0f;
        return raw_aim_deg;
    }
    pl = nt_game_player(game);
    if (!pl || (pl->hp <= 0 && !ps->headless)) { /* headless Chicken still aims */
        ps->autoaim_has_target = 0u;
        return raw_aim_deg;
    }
    wep = current_weapon(game);
    cone_half = (pct >= 100u) ? 180.0f : (18.0f + 1.62f * (float)pct);
    ps->autoaim_cone_half_deg = cone_half;
    best_handle.index = UINT16_MAX;
    best_handle.generation = 0u;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *te;
        float dx, dy, dist, dir, diff, score;
        bool is_prev;
        if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
        /* Exclude hidden/burrowed/faking-death enemies! */
        if (en->animation_state == NT_GAME_STATE_DEAD) continue;
        if (en->source && strcmp(en->source->name, "BigMaggot") == 0 && en->flight_phase == 2u) continue;
        te = nt_entity_get_const(&game->entities, en->entity);
        if (!te || te->state != NT_ENTITY_ALIVE || te->hp <= 0) continue;
        dx = te->x - pl->x;
        dy = te->y - pl->y;
        /* Strict field-of-view check (400x240 top screen half-extents) */
        if (fabsf(dx) > 200.0f || fabsf(dy) > 120.0f) continue;
        dist = hypotf(dx, dy);
        if (dist < 1.0f) continue;
        /* Weapon-class rules: explosives avoid point-blank snap (<24 px); melee assists <=72 px */
        if (wep && wep->ammo_type == 4u && dist < 24.0f) continue;
        if (wep && wep->ammo_type == 0u && dist > 72.0f) continue;
        /* Strict wall line-of-sight check: NEVER see through walls! */
        if (enemy_line_blocked(game, pl->x, pl->y, te->x, te->y)) continue;
        dir = atan2f(-dy, dx) * 180.0f / NT_PI;
        if (dir < 0.0f) dir += 360.0f;
        diff = dir - raw_aim_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        /* User request: a target at the sides or behind is followed too; the nearest one wins. */
        is_prev = (en->entity.index == ps->autoaim_target.index &&
            en->entity.generation == ps->autoaim_target.generation);
        score = dist + fabsf(diff) * 0.1f - (is_prev ? 16.0f : 0.0f);
        (void)has_manual_aim; (void)cone_half;
        if (score < best_score) {
            best_score = score;
            best_dir = dir;
            best_tx = te->x;
            best_ty = te->y;
            best_handle = en->entity;
            found = true;
        }
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *bs = &game->boss_storage[i];
        float dx, dy, dist, dir, diff, score;
        if (!game->boss_used[i] || !bs->active || bs->dead) continue;
        if (bs->z < -24.0f) continue;
        if (bs->boss_id == NT_BOSS_NOTHING && !game->throne_active) continue; /* Rev 7: ignore inactive Throne! */
        dx = bs->x - pl->x;
        dy = bs->y - pl->y;
        if (fabsf(dx) > 200.0f || fabsf(dy) > 120.0f) continue;
        dist = hypotf(dx, dy);
        if (dist < 1.0f) continue;
        if (wep && wep->ammo_type == 4u && dist < 24.0f) continue;
        if (wep && wep->ammo_type == 0u && dist > 72.0f) continue;
        if (enemy_line_blocked(game, pl->x, pl->y, bs->x, bs->y)) continue;
        dir = atan2f(-dy, dx) * 180.0f / NT_PI;
        if (dir < 0.0f) dir += 360.0f;
        diff = dir - raw_aim_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        score = dist + fabsf(diff) * 0.1f;
        if (score < best_score) {
            best_score = score;
            best_dir = dir;
            best_tx = bs->x;
            best_ty = bs->y;
            best_handle.index = UINT16_MAX;
            best_handle.generation = 0u;
            found = true;
        }
    }
    if (!found) {
        ps->autoaim_has_target = 0u;
        ps->autoaim_target.index = UINT16_MAX;
        ps->autoaim_target.generation = 0u;
        return raw_aim_deg;
    }
    ps->autoaim_has_target = 1u;
    ps->autoaim_target = best_handle;
    ps->autoaim_target_x = best_tx;
    ps->autoaim_target_y = best_ty;
    {
        float diff = best_dir - raw_aim_deg;
        /* JoystickAttack/Other_10.gml:63 turns 0.75 of the way; user request: 100% locks onto the target. */
        float blend = (float)pct / 100.0f;
        float out_deg;
        while (diff > 180.0f) diff -= 360.0f;
        while (diff < -180.0f) diff += 360.0f;
        out_deg = raw_aim_deg + diff * blend;
        while (out_deg >= 360.0f) out_deg -= 360.0f;
        while (out_deg < 0.0f) out_deg += 360.0f;
        return out_deg;
    }
}

size_t nt_game_format_autoaim_label(const NtGame *game, bool english, char *out, size_t out_size)
{
    const unsigned pct = (game && game->players[0].active) ? (unsigned)game->players[0].autoaim_percent : 0u;
    int n;
    if (!out || !out_size) return 0u;
    if (english)
        n = snprintf(out, out_size, "AUTO-AIM: %u%%  (< / >)", pct);
    else
        n = snprintf(out, out_size, "AUTO-AIM: %u%%  (< / >)", pct);
    return n > 0 ? (size_t)n : 0u;
}
