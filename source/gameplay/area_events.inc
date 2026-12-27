/* Things of one place: Yung Cuz, the crib, area names and wall sounds. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static const char *cuz_sprite(const NtGame *game)
{
    if (game->cuz_state == NT_CUZ_HORN) return "sprCuzHorn";
    if (game->cuz_crying) return "sprCuzCry"; /* VenuzTV/Destroy_0.gml:16-23 */
    switch (game->cuz_state) {
    case NT_CUZ_FROM: return "sprCuzInteractFrom";
    case NT_CUZ_HEYA: return "sprCuzInteract";
    case NT_CUZ_TO: return "sprCuzInteractTo";
    default: return "sprCuzIdle";
    }
}

/* YungCuz/Create_0.gml:1 (image_speed 0.4) and Other_7.gml: state changes at animation end. */
static void step_cuz(NtGame *game)
{
    const NtEntity *player = nt_game_player(game);
    const char *name = cuz_sprite(game);
    float frames = 40.0f;
    bool far_away;
    if (strcmp(name, "sprCuzHorn") == 0) frames = 22.0f;
    else if (strcmp(name, "sprCuzCry") == 0) frames = 15.0f;
    else if (strcmp(name, "sprCuzInteract") == 0) frames = 20.0f;
    else if (strcmp(name, "sprCuzIdle") != 0) frames = 4.0f;
    game->cuz_anim += 0.4f;
    if (game->cuz_anim < frames) return;
    game->cuz_anim -= frames;
    if (game->cuz_crying) { game->cuz_state = NT_CUZ_IDLE; return; }
    /* distance_to_object(Player) > 64, measured between centres (32x32 masks). */
    far_away = !player || hypotf(player->x - game->cuz_x, player->y - game->cuz_y) > 80.0f;
    if (far_away) {
        if (game->cuz_state == NT_CUZ_IDLE) return;
        if (game->cuz_state == NT_CUZ_TO) game->cuz_state = NT_CUZ_IDLE;
        else {
            emit_sfx(game, NT_SND_sndCuzBye, NT_SFX_PLAY);
            game->cuz_state = NT_CUZ_TO;
        }
    } else if (game->cuz_state != NT_CUZ_HEYA) {
        if (game->cuz_state == NT_CUZ_FROM) game->cuz_state = NT_CUZ_HEYA;
        else {
            emit_sfx(game, NT_SND_sndCuzGreet, NT_SFX_PLAY);
            game->cuz_state = NT_CUZ_FROM;
        }
    }
}

static const uint16_t k_cuz_sobs[10] = {
    NT_SND_sndCuzCryBonus1, NT_SND_sndCuzCryBonus2, NT_SND_sndCuzCryBonus3, NT_SND_sndCuzCryBonus4,
    NT_SND_sndCuzCryBonus5, NT_SND_sndCuzCryBonus6, NT_SND_sndCuzCryBonus7, NT_SND_sndCuzCryBonus8,
    NT_SND_sndCuzCryBonus9, NT_SND_sndCuzCryBonus10
};

/* YungCuz/Alarm_1.gml: once crying, a different sob every 120-360 frames until you leave. */
static void step_cuz_crying(NtGame *game)
{
    unsigned sob;
    if (!game->cuz_active || !game->cuz_crying) return;
    if (game->cuz_cry_ticks && --game->cuz_cry_ticks) return;
    game->cuz_cry_ticks = (uint16_t)(120u + nt_rng_bounded(&game->rng, 241u));
    sob = (unsigned)nt_rng_bounded(&game->rng, 9u);
    if (sob >= game->cuz_last_sob) ++sob;
    game->cuz_last_sob = (uint8_t)sob;
    emit_sfx(game, k_cuz_sobs[sob], NT_SFX_PLAY);
}

/* YungCuz/Other_5.gml */
static void stop_cuz_crying(NtGame *game)
{
    unsigned i;
    if (!game->cuz_crying) return;
    emit_sfx(game, NT_SND_sndCuzCryNew, NT_SFX_STOP);
    for (i = 0u; i < 10u; ++i) emit_sfx(game, k_cuz_sobs[i], NT_SFX_STOP);
}

void nt_game_seat_cuz(NtGame *game, float couch_x, float couch_y)
{
    bool venuz;
    if (!game || !game->cuz_active) return;
    venuz = game->player_race_id == NT_RACE_VENUZ;
    game->cuz_x = couch_x + (venuz ? -12.0f : 21.0f);
    game->cuz_y = couch_y;
    game->cuz_mirrored = venuz ? 0u : 1u;
}

void nt_game_break_desk(NtGame *game)
{
    if (!game || !game->desk_pending) return;
    game->desk_pending = 0u;
    (void)nt_game_spawn_boss(game, NT_BOSS_LAST, game->desk_x, game->desk_y - 24.0f,
        (uint32_t)game->desk_loops);
}

void nt_game_press_horn(NtGame *game)
{
    if (!game || game->player_race_id != NT_RACE_VENUZ) return;
    nt_game_add_screenshake(game, 5.0f);
    emit_sfx(game, game->current_area_id == 101 ? NT_SND_sndOasisHorn : NT_SND_sndVenuz,
        NT_SFX_PLAY);
    if (!game->cuz_active) return;
    game->cuz_state = NT_CUZ_HORN;
    game->cuz_anim = 0.0f;
    emit_sfx(game, NT_SND_sndCuzHorn, NT_SFX_PLAY);
}

void nt_area_map_name(int area, unsigned subarea, unsigned loops, char *out, size_t size)
{
    int used;
    if (!out || !size) return;
    if (area == 106) used = snprintf(out, size, "HQ%u", subarea);
    else if (area == 107) used = snprintf(out, size, "$$$");
    else if (area > 100) used = snprintf(out, size, "%d-?", area - 100);
    else if (area == 100) used = snprintf(out, size, "???");
    else used = snprintf(out, size, "%d-%u", area, subarea);
    if (loops && used > 0 && (size_t)used < size)
        (void)snprintf(out + used, size - (size_t)used, " L%u", loops);
}

/* scrWallBreakSound: the area is already the destination while a secret portal opens. */
static void emit_wall_break(NtGame *game)
{
    const int area = game->secret_portal_area >= 100 ? game->secret_portal_area :
        game->current_area_id;
    uint16_t id = NT_SND_sndWallBreak;
    switch (area) {
    case 2: case 7: case 102: case 103: case 107: id = NT_SND_sndWallBreakBrick; break;
    case 3: id = NT_SND_sndWallBreakScrap; break;
    case 4: case 104: id = NT_SND_sndWallBreakCrystal; break;
    case 6: id = NT_SND_sndWallBreakLabs; break;
    case 105: id = NT_SND_sndWallBreakJungle; break;
    case 101: id = NT_SND_sndOasisExplosionSmall; break;
    default: break;
    }
    nt_sfx_push(&game->sfx, id, NT_SFX_PLAY, 0.2f, 0.4f, 0.0f);
}

void nt_game_set_area_id(NtGame *game, int16_t area_id)
{
    if (!game) return;
    game->current_area_id = area_id;
    if (area_id == 106) game->tried_hq = 1u; /* however the HQ was reached, its Vans cannot be boarded again */
}
