/* Firing a weapon: casings, spread, bursts, ammo and reload. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static bool pool_has_room(const NtGame *game, size_t count)
{
    return game->projectile_pool.live + count <= game->projectile_pool.capacity;
}

static NtGameShell *spawn_shell(NtGame *game, const NtEntity *player)
{
    /* scripts/scrBulletShotShellFX/scrBulletShotShellFX.gml:4-12: gunangle + right * 100 + orandom(25). */
    NtGameShell *shell = (NtGameShell *)nt_ring_push(&game->decor_ring);
    const float aim_rad = game->aim_degrees * NT_PI / 180.0f;
    const float right = cosf(aim_rad) >= 0.0f ? 1.0f : -1.0f;
    const float theta = (game->aim_degrees + right * 100.0f + rng_range(&game->rng,
        -nt_decor_data.shell_spread, nt_decor_data.shell_spread)) * NT_PI / 180.0f;
    const float speed = rng_range(&game->rng, nt_decor_data.shell_speed_min,
        nt_decor_data.shell_speed_max);
    memset(shell, 0, sizeof(*shell));
    shell->x = player->x; shell->y = player->y;
    shell->rotation = rng_range(&game->rng, 0.0f, 360.0f);
    shell->vx = cosf(theta) * speed;
    shell->vy = -sinf(theta) * speed;
    shell->life_frames = (uint16_t)(nt_decor_data.shell_lifetime_min +
        nt_rng_bounded(&game->rng, nt_decor_data.shell_lifetime_max -
            nt_decor_data.shell_lifetime_min + 1u));
    return shell;
}

/* scrFire.gml: only these eject a casing when firing (shotguns drop theirs on reload). */
static void spawn_fire_casing(NtGame *game, const NtWeaponData *weapon, const NtEntity *player)
{
    static const struct { const char *symbol; uint8_t heavy; } eject[] = {
        {"wep_revolver", 0u}, {"wep_rusty_revolver", 0u}, {"wep_golden_revolver", 0u},
        {"wep_triple_machinegun", 0u}, {"wep_machinegun", 0u}, {"wep_golden_machinegun", 0u},
        {"wep_minigun", 0u}, {"wep_smg", 0u}, {"wep_quadruple_machinegun", 0u},
        {"wep_smart_gun", 0u}, {"wep_pop_gun", 0u}, {"wep_double_minigun", 0u},
        {"wep_ultra_revolver", 0u}, {"wep_heavy_revolver", 1u}, {"wep_heavy_machinegun", 1u},
        {"wep_incinerator", 0u}, {"wep_bouncer_smg", 0u}};
    size_t i;
    for (i = 0u; i < sizeof(eject) / sizeof(eject[0]); ++i)
        if (strcmp(weapon->symbol, eject[i].symbol) == 0) {
            NtGameShell *shell = spawn_shell(game, player);
            if (shell && eject[i].heavy) shell->bullet_hit = NT_FX_HEAVY_SHELL;
            return;
        }
}

/* scrPlayerGunReloadFX: one spent shot shell per ammo the shot used. */
static void spawn_reload_casings(NtGame *game, const NtWeaponData *weapon)
{
    const NtEntity *pl = nt_entity_get(&game->entities, game->player);
    const float right = cosf(game->aim_degrees * NT_PI / 180.0f) >= 0.0f ? 1.0f : -1.0f;
    unsigned i;
    if (!pl || !weapon || weapon->ammo_type != 2u) return;
    for (i = 0u; i < weapon->ammo_cost; ++i) {
        const float a = (game->aim_degrees + right * 100.0f + rng_range(&game->rng, -20.0f, 20.0f)) *
            NT_PI / 180.0f;
        const float s = rng_range(&game->rng, 2.0f, 4.0f);
        spawn_weapon_fx(game, NT_FX_SHOT_SHELL, pl->x, pl->y, cosf(a) * s, -sinf(a) * s,
            rng_range(&game->rng, 0.0f, 360.0f), (uint16_t)rng_range(&game->rng, 90.0f, 120.0f));
    }
    game->weapon_recoil = -(float)(weapon->ammo_cost < 5u ? weapon->ammo_cost : 5u);
}

/* scrFire.gml wep_black_sword: _mega = hp <= 0 || max_hp <= 0 (headless Chicken). */
static bool black_sword_mega(const NtGame *game, const NtWeaponData *weapon, const NtEntity *player)
{
    return weapon && weapon->id == 121u && player && (player->hp <= 0 || game->player_max_hp <= 0.0f);
}

/* What the weapon fires decides how the shot behaves and how long it lasts. */
static void set_shot_kind(NtGame *game, const NtWeaponData *weapon, const NtEntity *player,
    NtGameProjectile *p)
{
    if (strcmp(weapon->projectile_symbol, "Nuke") == 0) p->special_kind = NT_SHOT_NUKE;
    else if (strcmp(weapon->projectile_symbol, "Rocket") == 0) p->special_kind = NT_SHOT_ROCKET;
    else if (strcmp(weapon->projectile_symbol, "ClusterNade") == 0) p->special_kind = NT_SHOT_CLUSTER_GRENADE;
    else if (strcmp(weapon->projectile_symbol, "StickyGrenade") == 0) p->special_kind = NT_SHOT_STICKY_GRENADE;
    else if (strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0) p->special_kind = NT_SHOT_HEAVY_GRENADE;
    else if (strcmp(weapon->projectile_symbol, "UltraGrenade") == 0) p->special_kind = NT_SHOT_ULTRA_GRENADE;
    else if (strcmp(weapon->projectile_symbol, "HyperGrenade") == 0) p->special_kind = NT_SHOT_HYPER_GRENADE;
    else if (strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
             strcmp(weapon->projectile_symbol, "ToxicGas") == 0) p->special_kind = NT_SHOT_TOXIC;
    else if (strcmp(weapon->projectile_symbol, "Seeker") == 0) p->special_kind = NT_SHOT_SEEKER;
    else if (strcmp(weapon->projectile_symbol, "Disc") == 0) p->special_kind = NT_SHOT_DISC;
    else if (strcmp(weapon->projectile_symbol, "FlameShell") == 0) p->special_kind = NT_SHOT_FLAME_SHELL;
    else if (strcmp(weapon->projectile_symbol, "Flame") == 0) { p->special_kind = NT_SHOT_FLAME; p->lifetime_ticks = flame_life(game); }
    else if (strcmp(weapon->projectile_symbol, "Flare") == 0 ||
             strcmp(weapon->projectile_symbol, "FlameBall") == 0) p->special_kind = NT_SHOT_FLAME_BALL;
    else if (strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0) { p->special_kind = NT_SHOT_PLASMA_HUGE; p->visual_scale = 1.8f; nt_game_add_freeze(game, 100u); }
    else if (strcmp(weapon->projectile_symbol, "PlasmaBig") == 0) { p->special_kind = NT_SHOT_PLASMA_BIG; p->visual_scale = 1.4f; nt_game_add_freeze(game, 100u); }
    else if (strcmp(weapon->projectile_symbol, "LightningBall") == 0) {
        p->special_kind = NT_SHOT_LIGHTNING_BALL;
        p->lifetime_ticks = 120u;
        /* Wiki: the impact goes up to 50 (LightningBall/Create_0.gml:8 meant to, but sets the wrong variable). */
        if (nt_game_has_mutation(game, NT_MUT_LASER_BRAIN)) p->damage = 50.0f;
    }
    else if (strcmp(weapon->projectile_symbol, "Devastator") == 0) {
        /* Devastator/Create_0.gml:6-12: PortalClear (0.5x), alarm[1]=180 */
        p->special_kind = NT_SHOT_DEVASTATOR;
        p->lifetime_ticks = 180u;
        clear_walls_box(game, player->x, player->y, 16.0f);
    }
    else if (strcmp(weapon->projectile_symbol, "BloodBall") == 0) { p->special_kind = NT_SHOT_BLOOD_BALL; p->lifetime_ticks = 120u; }
    else if (strcmp(weapon->projectile_symbol, "BloodGrenade") == 0) { p->special_kind = NT_SHOT_BLOOD_GRENADE; p->lifetime_ticks = 30u; }
    else if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->special_kind = NT_SHOT_FLAK; p->lifetime_ticks = 14u; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->special_kind = NT_SHOT_SUPER_FLAK; p->lifetime_ticks = 14u; }
    if (strstr(weapon->projectile_symbol, "Slash") != NULL ||
        strstr(weapon->projectile_symbol, "Shank") != NULL) {
        const bool lb = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN);
        p->lifetime_ticks = 8u; /* Slash/Other_7.gml: 3 frames / 0.4 = 8 ticks */
        p->slash = 1u;
        if (strcmp(weapon->projectile_symbol, "EnergyShank") == 0) {
            p->special_kind = NT_SHOT_SHANK;
            p->lifetime_ticks = lb ? 7u : 3u; /* EnergyShank/Create_0.gml:2 (image_speed 0.3 / 0.7) */
        } else if (strstr(weapon->projectile_symbol, "Shank") != NULL) {
            p->special_kind = NT_SHOT_SHANK;
            p->lifetime_ticks = 5u; /* Shank: 2 frames / 0.4 = 5 ticks */
        } else if (strcmp(weapon->projectile_symbol, "BloodSlash") == 0) {
            p->special_kind = NT_SHOT_BLOOD_SLASH;
        } else if (strcmp(weapon->projectile_symbol, "LightningSlash") == 0) {
            p->special_kind = NT_SHOT_LIGHTNING_SLASH;
            p->lifetime_ticks = 10u; /* sprLightningSlash: 4 frames / 0.4 = 10 ticks */
        } else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0) {
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergySlash/Create_0.gml:2 */
        } else if (strcmp(weapon->projectile_symbol, "EnergyHammerSlash") == 0) {
            p->special_kind = NT_SHOT_ENERGY_HAMMER;
            p->lifetime_ticks = lb ? 15u : 8u; /* EnergyHammerSlash/Create_0.gml:2 */
        }
    }
}

static bool allocate_projectile(NtGame *game, const NtWeaponData *weapon,
    const NtEntity *player, float angle_offset)
{
    void *item = NULL;
    NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
    NtGameProjectile *p = (NtGameProjectile *)item;
    float theta, speed;
    if (h.index == UINT16_MAX || !p) return false;
    memset(p, 0, sizeof(*p));
    p->weapon_id = weapon->id;
    p->proj_sprite_id = weapon->proj_sprite_id;
    p->ammo_type = weapon->ammo_type;
    p->damage = weapon->damage;
    if (black_sword_mega(game, weapon, player)) { /* damage 80, sprMegaSlash + mskMegaSlash */
        unsigned m;
        p->damage = 80;
        for (m = 0u; m < NT_PROJ_SPRITE_COUNT; ++m)
            if (strcmp(nt_proj_sprite_names[m], "sprMegaSlash") == 0) p->proj_sprite_id = (uint8_t)(m + 1u);
    }
    p->knockback = weapon->knockback;
    p->wallbounce = weapon->initial_wallbounce;
    p->bouncing = (strcmp(weapon->projectile_symbol, "Bullet2") == 0 ||
                   strcmp(weapon->projectile_symbol, "UltraShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "FlameShell") == 0 ||
                   strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                   strcmp(weapon->projectile_symbol, "Disc") == 0);
    p->bouncer = (strcmp(weapon->projectile_symbol, "BouncerBullet") == 0 ||
                  strcmp(weapon->projectile_symbol, "Disc") == 0);
    p->one_bounce = strcmp(weapon->projectile_symbol, "BouncerBullet") == 0;
    if (p->bouncer) p->lifetime_ticks = p->one_bounce ? 600u : 120u; /* the bullet has no lifetime: walls end it */
    /* Slug/HeavySlug/HyperSlug/UltraShell Create_0.gml friction. */
    if (strcmp(weapon->projectile_symbol, "Slug") == 0 ||
        strcmp(weapon->projectile_symbol, "HyperSlug") == 0) p->friction = 0.8f;
    else if (strcmp(weapon->projectile_symbol, "HeavySlug") == 0) p->friction = 1.0f;
    else if (strcmp(weapon->projectile_symbol, "UltraShell") == 0) p->friction = 0.3f;
    if (strcmp(weapon->projectile_symbol, "FlakBullet") == 0) { p->flak = 1u; p->friction = 0.4f; }
    else if (strcmp(weapon->projectile_symbol, "SuperFlakBullet") == 0) { p->flak = 2u; p->friction = 0.4f; }
    p->grenade = (strcmp(weapon->projectile_symbol, "Grenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "SmallGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HeavyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "HyperGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "UltraGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "StickyGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ClusterNade") == 0 ||
                  strcmp(weapon->projectile_symbol, "ToxicGrenade") == 0 ||
                  strcmp(weapon->projectile_symbol, "BloodGrenade") == 0);
    p->bolt = (strcmp(weapon->projectile_symbol, "Bolt") == 0 ||
               strcmp(weapon->projectile_symbol, "HeavyBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "UltraBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "ToxicBolt") == 0 ||
               strcmp(weapon->projectile_symbol, "Splinter") == 0 ||
               strcmp(weapon->projectile_symbol, "Seeker") == 0);
    if (strcmp(weapon->projectile_symbol, "HeavyBolt") == 0) p->bolt = 2u; /* mskHeavyBolt */
    p->plasma = (strcmp(weapon->projectile_symbol, "PlasmaBall") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaBig") == 0 ||
                 strcmp(weapon->projectile_symbol, "PlasmaHuge") == 0);
    p->visual_scale = 1.0f;
    p->wallbreak = strcmp(weapon->projectile_symbol, "UltraBolt") == 0 ? 4u : 0u;
    set_shot_kind(game, weapon, player, p);
    /* Grenade/Create_0.gml:8 (Alarm_1 changes it to .4). Slugs, shells and flak keep their own. */
    if (p->grenade || (p->friction == 0.0f && !p->bouncing)) p->friction = 0.1f;
    if (nt_game_has_mutation(game, NT_MUT_SHOTGUN_SHOULDERS)) {
        if (strcmp(weapon->projectile_symbol, "Bullet2") == 0) p->wallbounce = 5.0f; /* Bullet2/Create_0.gml:8 */
        else if (strcmp(weapon->projectile_symbol, "FlameShell") == 0) p->wallbounce = 1.0f;
        else if (strcmp(weapon->projectile_symbol, "Slug") == 0) p->wallbounce = 4.0f;
        else if (strcmp(weapon->projectile_symbol, "HeavySlug") == 0) p->wallbounce = 6.0f;
        else if (strcmp(weapon->projectile_symbol, "HyperSlug") == 0) p->wallbounce = 5.0f;
    }
    {
        const float base_acc = (game->players[0].active && game->players[0].accuracy > 0.0f) ?
            game->players[0].accuracy : nt_base_character.accuracy;
        const float acc = base_acc *
            (nt_game_has_mutation(game, NT_MUT_EAGLE_EYES) ? 0.4f : 1.0f); /* scrSkills.gml:308 */
        theta = (game->aim_degrees + angle_offset + rng_range(&game->rng,
            -weapon->spread_degrees * acc,
            weapon->spread_degrees * acc)) * NT_PI / 180.0f;
    }
    speed = rng_range(&game->rng, weapon->projectile_speed_min,
        weapon->projectile_speed_max);
    if (weapon->id == 44u) speed += 1.0f; /* scrFire: golden grenades are faster */
    if (p->special_kind == NT_SHOT_HYPER_GRENADE) speed = 0.0f; /* it jumps instead: see shot_hyper_jump */
    if (p->special_kind == NT_SHOT_DEVASTATOR && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN))
        speed *= 0.6f; /* Devastator/Alarm_0.gml:2 */
    if (p->slash && nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) {
        /* scr_projectile_create.gml:69-70 + SawBurst/Other_11.gml:10-13 */
        if (weapon->id != 37u) speed += 3.0f; /* Jackhammer already has speed=4 with Long Arms */
    }
    p->x = player->x; p->y = player->y;
    /* 1:1 GML center-forward offset: (width*0.5 - xorigin) + (LongArms ? 20 : 0). */
    {
        /* scr_projectile_create spawns at the shooter; only flames jump 14 px ahead. */
        float off = strcmp(weapon->projectile_symbol, "Flame") == 0 ? 14.0f : 0.0f;
        const float off_rad = p->slash ? theta : (game->aim_degrees * NT_PI / 180.0f);
        if (p->slash) {
            if (p->special_kind == NT_SHOT_SHANK) off = 21.0f; /* sprShank/sprEnergyShank 32x16 origin=(-5,8) */
            else if (strcmp(weapon->projectile_symbol, "EnergySlash") == 0 ||
                     p->special_kind == NT_SHOT_ENERGY_HAMMER || p->special_kind == NT_SHOT_LIGHTNING_SLASH) off = 32.0f; /* 48x48 origin=(-8,24) */
            else off = 24.0f; /* sprSlash/HeavySlash/BloodSlash/UltraSlash 48x48 origin=(0,24) */
            if (black_sword_mega(game, weapon, player)) off = 36.0f; /* sprMegaSlash 72x72 origin=(0,36) */
            if (nt_game_has_mutation(game, NT_MUT_LONG_ARMS)) off += 20.0f;
        }
        {
            const float ox = player->x + cosf(off_rad) * off;
            const float oy = player->y - sinf(off_rad) * off;
            if (p->slash || !projectile_wall_at(game, ox, oy, nt_bullet_mask_extents[0])) {
                p->x = ox;
                p->y = oy;
            }
        }
    }
    p->vx = cosf(theta) * speed;
    p->vy = -sinf(theta) * speed;
    p->angle_degrees = theta * 180.0f / NT_PI;
    return true;
}

/* scrFire.gml:528-537 (wep_smart_gun): _gunangle and gunangle turn toward instance_nearest(enemy),
   walls ignored; the 5-degree spread is applied afterwards. */
static void smart_gun_aim(NtGame *game, const NtEntity *player)
{
    float best = 1e30f, ang = game->aim_degrees;
    bool found = false;
    size_t i;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        const NtEntity *ee;
        float d;
        if (!game->enemy_used[i] || !e->active || e->dead) continue;
        ee = nt_entity_get_const(&game->entities, e->entity);
        if (!ee) continue;
        d = (ee->x - player->x) * (ee->x - player->x) + (ee->y - player->y) * (ee->y - player->y);
        if (d < best) { best = d; found = true; ang = atan2f(-(ee->y - player->y), ee->x - player->x) * 180.0f / NT_PI; }
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *b = &game->boss_storage[i];
        float d;
        if (!game->boss_used[i] || !b->active || b->dead) continue;
        d = (b->x - player->x) * (b->x - player->x) + (b->y - player->y) * (b->y - player->y);
        if (d < best) { best = d; found = true; ang = atan2f(-(b->y - player->y), b->x - player->x) * 180.0f / NT_PI; }
    }
    if (found) game->aim_degrees = ang;
}

static bool burst_running(const NtGameBurst *bursts, uint16_t weapon_id)
{
    size_t i;
    for (i = 0u; i < NT_GAME_BURST_CAPACITY; ++i)
        if (bursts[i].active && bursts[i].weapon_id == weapon_id) return true;
    return false;
}

/* FlameSound and DragonSound: start, loop while any burst lasts, stop. */
static void update_flame_sounds(NtGame *game)
{
    static const struct { uint16_t weapon, start, loop, stop; } flame[2] = {
        { 50u, NT_SND_sndFlamerStart, NT_SND_sndFlamerLoop, NT_SND_sndFlamerStop },
        { 51u, NT_SND_sndDragonStart, NT_SND_sndDragonLoop, NT_SND_sndDragonStop } };
    unsigned k;
    for (k = 0u; k < 2u; ++k) {
        const bool on = burst_running(game->weapon_bursts, flame[k].weapon) ||
            (game->active_player_count > 1u && burst_running(game->partner.bursts, flame[k].weapon));
        if (on) {
            if (!game->sfx_flame[k]) {
                emit_sfx(game, flame[k].start, NT_SFX_PLAY);
                emit_sfx(game, flame[k].loop, NT_SFX_LOOP);
            }
            game->sfx_flame[k] = 1u;
        } else if (game->sfx_flame[k] && ++game->sfx_flame[k] > 2u) { /* timeout > 1 */
            emit_sfx(game, flame[k].loop, NT_SFX_STOP);
            emit_sfx(game, flame[k].stop, NT_SFX_PLAY);
            game->sfx_flame[k] = 0u;
        }
    }
}

static void fire_weapon_volley(NtGame *game, const NtWeaponData *weapon, NtEntity *player)
{
    if (weapon->symbol && strcmp(weapon->symbol, "wep_smart_gun") == 0) smart_gun_aim(game, player);
    {
        /* scrFire.gml: per-weapon snd_play* calls (data/nt_sound_data.c). */
        const NtWeaponSound *ws = game && weapon ? nt_weapon_sound(weapon->id) : NULL;
        size_t si;
        for (si = 0u; ws && si < 3u; ++si)
            emit_sfx(game, si == 0u && black_sword_mega(game, weapon, player) ? NT_SND_sndBlackSwordMega :
                laser_brain_sound(game, ws->sound[si]), (NtSfxMode)ws->mode[si]);
        if (ws) nt_game_camera_kick(game, game->aim_degrees, (float)ws->shift, (float)ws->shake);
    }
    if (weapon->ammo_type == 5u && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN)) {
        unsigned lb; /* scrFire.gml: one LaserBrain flash per ammo used */
        for (lb = 0u; lb < weapon->ammo_cost; ++lb)
            spawn_weapon_fx(game, NT_FX_LASER_BRAIN, player->x, player->y, 0.0f, 0.0f,
                rng_range(&game->rng, 0.0f, 360.0f), 18u);
    }
    size_t i;
    if (strcmp(weapon->projectile_symbol, "Laser") == 0 ||
        strcmp(weapon->projectile_symbol, "Lightning") == 0) {
        const bool is_light = strcmp(weapon->projectile_symbol, "Lightning") == 0;
        const float aim = game->aim_degrees;
        if (strcmp(weapon->symbol, "wep_laser_cannon") == 0) {
            game->cannon_charge = 15u;
            game->cannon_shots = nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 5u : 3u;
        } else if (is_light) { /* scrFire.gml:488-501, 523-527 */
            if (strcmp(weapon->symbol, "wep_lightning_shotgun") == 0) {
                for (i = 0u; i < 8u; ++i)
                    spawn_lightning(game, player->x, player->y, aim,
                        9u + (unsigned)rng_range(&game->rng, 0.0f, 3.999f));
            } else {
                const bool smg = strcmp(weapon->symbol, "wep_lightning_smg") == 0;
                const bool rifle = strcmp(weapon->symbol, "wep_lightning_rifle") == 0;
                const float sp = smg ? 30.0f : 15.0f;
                spawn_lightning(game, player->x, player->y,
                    aim + rng_range(&game->rng, -sp, sp), rifle ? 30u : 14u);
            }
        } else if (strcmp(weapon->symbol, "wep_ultra_laser_pistol") == 0) {
            int k;
            for (k = -2; k <= 2; ++k)
                spawn_laser(game, player->x, player->y,
                    aim + (float)k * 8.0f + rng_range(&game->rng, -1.0f, 1.0f));
        } else { /* scrFire.gml:253-275 */
            const float sp = strcmp(weapon->symbol, "wep_laser_rifle") == 0 ? 3.0f :
                (strcmp(weapon->symbol, "wep_laser_minigun") == 0 ? 12.0f : 1.0f);
            spawn_laser(game, player->x, player->y, aim + rng_range(&game->rng, -sp, sp));
        }
        if (weapon->player_knockback != 0.0f) {
            const float back_rad = (aim + 180.0f) * NT_PI / 180.0f;
            player->vx += cosf(back_rad) * weapon->player_knockback;
            player->vy -= sinf(back_rad) * weapon->player_knockback;
        }
        game->weapon_recoil = weapon->recoil;
        game->shots_fired++;
        game->debug_last_shot_proj = weapon->pellets;
        game->debug_last_shot_speed = 0.0f;
        game->debug_last_shot_life = 6u;
        game->debug_last_shot_children = 0u;
        return;
    }
    if (!pool_has_room(game, weapon->pellets)) {
        game->shots_blocked_by_pool++;
        return;
    }
    {
        NtWeaponData shot = *weapon;
        size_t n = weapon->pellets;
        const char *s = weapon->symbol;
        /* scrFire.gml: Crown of Death adds one grenade. */
        if (strstr(s, "grenade_shotgun") && nt_game_has_crown(game, NT_CROWN_DEATH)) ++n;
        for (i = 0; i < n; ++i) {
            const float half = (float)(n - 1u) * 0.5f;
            float angle_offset = weapon->fan_step_deg > 0.0f && n > 1u ?
                ((float)i - half) * weapon->fan_step_deg : 0.0f;
            shot.spread_degrees = weapon->spread_degrees;
            if (strcmp(s, "wep_quadruple_machinegun") == 0) {
                static const float q[4] = {-17.0f, -7.0f, 6.0f, 17.0f};
                angle_offset = q[i & 3u];
            } else if (strcmp(s, "wep_double_flame_shotgun") == 0) {
                angle_offset = i < 7u ? -15.0f : 15.0f;
            } else if (strcmp(s, "wep_splinter_gun") == 0 ||
                       strcmp(s, "wep_golden_splinter_gun") == 0) {
                if (i >= 3u) shot.spread_degrees = 5.0f;
            } else if (strcmp(s, "wep_wave_gun") == 0) {
                /* WaveBurst: shift = sin(ammo / 2) * 16, ammo counts down from 7. */
                unsigned left = 7u;
                size_t bi;
                for (bi = 0u; bi < NT_GAME_BURST_CAPACITY; ++bi)
                    if (game->weapon_bursts[bi].active && game->weapon_bursts[bi].weapon_id == weapon->id)
                        left = game->weapon_bursts[bi].remaining;
                angle_offset = sinf((float)left * 0.5f) * 16.0f * (i ? 1.0f : -1.0f);
            } else if (strcmp(s, "wep_dragon") == 0 && i >= 2u) {
                shot.spread_degrees = 8.0f;
                angle_offset = i == 2u ? 8.0f : -8.0f;
            }
            if (!allocate_projectile(game, &shot, player, angle_offset)) return;
        }
    }
    game->debug_last_shot_proj = weapon->pellets;
    game->debug_last_shot_speed = (weapon->projectile_speed_min + weapon->projectile_speed_max) * 0.5f;
    game->debug_last_shot_life = weapon->is_melee ? 8u : 120u;
    game->debug_last_shot_children = 0u;
    if (weapon->is_melee) {
        game->player_melee_flip = game->player_melee_flip < 0 ? 1 : -1;
        spawn_weapon_fx(game, NT_FX_DUST, player->x, player->y, 0.0f, 0.0f, 0.0f, 12u); /* Dust */
    }
    if (weapon->player_knockback != 0.0f) {
        const float back_rad = (game->aim_degrees + 180.0f) * NT_PI / 180.0f;
        player->vx += cosf(back_rad) * weapon->player_knockback;
        player->vy -= sinf(back_rad) * weapon->player_knockback;
    }
    game->weapon_recoil = weapon->recoil;
    game->shots_fired++;
    spawn_fire_casing(game, weapon, player);
}

static void update_weapon_bursts(NtGame *game)
{
    size_t i;
    NtEntity *player;
    if (!game) return;
    player = nt_entity_get(&game->entities, game->player);
    if (!player || player->hp <= 0) return;
    for (i = 0; i < NT_GAME_BURST_CAPACITY; ++i) {
        NtGameBurst *b = &game->weapon_bursts[i];
        if (!b->active || !b->remaining) continue;
        if (b->timer > 0u) { --b->timer; continue; }
        {
            const NtWeaponData *w = nt_weapon_by_id(b->weapon_id);
            if (w) fire_weapon_volley(game, w, player);
        }
        --b->remaining;
        if (b->remaining == 0u) b->active = 0u;
        else b->timer = b->interval;
    }
}

/* Timed bursts (Assault Rifle, Pop Rifle, Heavy Assault, Hyper Rifle, Assault Slugger). */
static void start_burst(NtGame *game, const NtWeaponData *weapon)
{
    size_t bi;
    if (weapon->fire_pattern != NT_WEP_PAT_BURST || weapon->burst_count <= 1u) return;
    for (bi = 0; bi < NT_GAME_BURST_CAPACITY; ++bi) {
        if (!game->weapon_bursts[bi].active) {
            game->weapon_bursts[bi].weapon_id = weapon->id;
            game->weapon_bursts[bi].remaining = (uint8_t)(weapon->burst_count - 1u);
            if (strcmp(weapon->symbol, "wep_grenade_rifle") == 0 &&
                nt_game_has_crown(game, NT_CROWN_DEATH)) /* scrFire: ammo = 3 + crown */
                ++game->weapon_bursts[bi].remaining;
            game->weapon_bursts[bi].interval = weapon->burst_interval ? weapon->burst_interval : 2u;
            game->weapon_bursts[bi].timer = game->weapon_bursts[bi].interval;
            game->weapon_bursts[bi].active = 1u;
            return;
        }
    }
}

/* scrRobotEat: ammo, or health when hurt and without Crown of Life. */
static void robot_drops(NtGame *game, const NtEntity *player, unsigned count)
{
    unsigned i;
    for (i = 0u; i < count; ++i) {
        const float x = player->x + rng_range(&game->rng, -8.0f, 8.0f);
        const float y = player->y + rng_range(&game->rng, -8.0f, 8.0f);
        if (game->player_max_hp > 0.0f && !nt_game_has_crown(game, NT_CROWN_LIFE) &&
            rng_range(&game->rng, 0.0f, game->player_max_hp) > (float)player->hp) {
            (void)add_pickup_typed(game, NT_PICKUP_HEALTH, x, y, 14.0f, 0u, 2, 0u);
        } else {
            const uint8_t at = decide_ammo_type(game, true);
            (void)add_pickup_typed(game, NT_PICKUP_AMMO, x, y, 14.0f, 0u,
                (int16_t)nt_game_ammo_pickup_amount(game, at), at);
        }
    }
}

/* scrFire.gml:22-35, Steroids Throne Butt: a shot may give back ammo for the OTHER weapon. */
static void steroids_refund(NtGame *game, const NtWeaponData *fired, const NtWeaponData *weapon,
    uint16_t other_reload)
{
    uint16_t amount;
    if (game->player_race_id != NT_RACE_STEROIDS ||
        !nt_game_has_mutation(game, NT_MUT_THRONE_BUTT) || !weapon ||
        fired->ammo_type < 1u || fired->ammo_type > 5u ||
        weapon->ammo_type < 1u || weapon->ammo_type > 5u) return;
    amount = nt_game_ammo_pickup_amount(game, weapon->ammo_type);
    if (amount == 0u || nt_rng_bounded(&game->rng, amount) >= weapon->ammo_cost) return;
    if (!(nt_rng_bounded(&game->rng, 2u) == 0u ||
          (other_reload != 0u && nt_rng_bounded(&game->rng, 3u) < 2u))) return;
    grant_ammo_amount(game, weapon->ammo_type, (uint16_t)((amount + 1u) / 2u));
}

static bool venuz_pop_pop(NtGame *game, const NtWeaponData *weapon, NtEntity *player, NtPlayerState *ps)
{
    if (ps->active && ps->race_id == NT_RACE_VENUZ && game->input.ability_pressed &&
        weapon && !game->reload_frames) {
        const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
        const unsigned count = tb ? 4u : 2u;
        const unsigned bonus = nt_game_has_ultra(game, NT_RACE_VENUZ, 2u) ? (tb ? 2u : 1u) : 0u;
        const bool free_ammo = game->debug_map_active || game->debug_run_godmode;
        const uint16_t cost = (uint16_t)(weapon->ammo_cost * count);
        /* scrYVCanPopPop: needs an ammo type, and not these three. */
        const bool can_pop = weapon->ammo_type != 0u && !(weapon->symbol &&
            (strcmp(weapon->symbol, "wep_energy_sword") == 0 ||
             strcmp(weapon->symbol, "wep_energy_screwdriver") == 0 ||
             strcmp(weapon->symbol, "wep_jackhammer") == 0));
        if (!can_pop) {
            emit_sfx(game, NT_SND_sndMutant6No, NT_SFX_PLAY);
        } else if (!free_ammo && (weapon->ammo_type >= 6u || game->ammo[weapon->ammo_type] < cost)) {
            emit_sfx(game, NT_SND_sndEmpty, NT_SFX_PLAY);
        } else if (pool_has_room(game, (size_t)weapon->pellets * (count + bonus))) {
            const float kr = game->aim_degrees * NT_PI / 180.0f;
            unsigned vi;
            float spd;
            for (vi = 0u; vi < bonus; ++vi) fire_weapon_volley(game, weapon, player); /* Back 2 Bizniz */
            player->vx -= cosf(kr) * 8.0f;
            player->vy += sinf(kr) * 8.0f;
            for (vi = 0u; vi < count; ++vi) {
                fire_weapon_volley(game, weapon, player);
                start_burst(game, weapon);
            }
            spd = hypotf(player->vx, player->vy);
            if (spd > 14.0f) { player->vx *= 14.0f / spd; player->vy *= 14.0f / spd; }
            if (!free_ammo) game->ammo[weapon->ammo_type] -= cost;
            game->reload_frames = (uint16_t)(weapon->reload_frames * (tb ? 3u : 2u));
            if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u))
                game->reload_frames = (uint16_t)(game->reload_frames * 0.7f); /* Ima Gun God */
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 10u;
            ++ps->ability_uses;
            if (bonus) spawn_weapon_fx(game, NT_FX_MONEY, player->x, player->y, 0.0f, 0.0f, 0.0f, 16u); /* sprMoney */
            return true;
        }
    }
    return false;
}

static bool robot_eat_weapon(NtGame *game, const NtWeaponData *weapon, NtEntity *player, NtPlayerState *ps)
{
    if (ps->active && ps->race_id == NT_RACE_ROBOT && game->input.ability_pressed &&
        weapon && game->secondary_weapon_id != 0u) {
        const bool was_gold = weapon->is_golden;
        const bool was_cursed = game->primary_cursed != 0u;
        const bool has_rads = weapon->rad_cost > 0u;
        const bool tb = nt_game_has_mutation(game, NT_MUT_THRONE_BUTT);
        int next_idx = weapon_index_by_id(game->secondary_weapon_id);
        if (next_idx >= 0) {
            game->weapon_index = (size_t)next_idx;
            game->secondary_weapon_id = 0u;
            game->primary_cursed = game->secondary_cursed;
            game->secondary_cursed = 0u;
            game->reload_frames = 0u;
            game->secondary_reload_frames = 0u;
            ps->ability_state = NT_ABILITY_ACTIVE;
            ps->ability_timer = 12u;
            ++ps->ability_uses;
            ++game->events.uniq; /* EATEN */
            /* scr_weapon_is_hyper: Hyper Launcher, Rifle and Slugger. */
            if (weapon->name && strncmp(weapon->name, "HYPER", 5u) == 0)
                game->events.flags |= NT_EV_HYPER_EATEN;
            spawn_weapon_fx(game, NT_FX_ROBOT_EAT, player->x, player->y, 0.0f, 0.0f, 0.0f, 15u); /* sprRobotEat */
            spawn_weapon_fx(game, NT_FX_SMOKE, player->x, player->y, 0.0f, 0.0f, 0.0f, 10u); /* Smoke */
            if (was_gold) robot_drops(game, player, tb ? 5u : 4u);
            /* Regurgitate: 43% of an extra chest. */
            if (nt_game_has_ultra(game, NT_RACE_ROBOT, 2u) && nt_rng_bounded(&game->rng, 100u) < 43u) {
                NtPickupType ct;
                if (nt_game_has_crown(game, NT_CROWN_LOVE)) ct = NT_PICKUP_AMMO_CHEST;
                else if (rng_range(&game->rng, 0.0f, game->player_max_hp) > (float)player->hp &&
                         nt_rng_bounded(&game->rng, 3u) < 2u) ct = NT_PICKUP_HEALTH_CHEST;
                else ct = nt_rng_bounded(&game->rng, 3u) == 0u ? NT_PICKUP_WEAPON_CHEST : NT_PICKUP_AMMO_CHEST;
                (void)add_pickup_typed(game, ct, player->x, player->y, 16.0f, 0u, 0, 0u);
            }
            robot_drops(game, player, tb ? 2u : 1u);
            if (has_rads) (void)nt_game_spawn_rads(game, player->x, player->y, 15u);
            if (was_cursed) {
                /* scr_hit_self(7): ignores invulnerability frames. */
                const uint16_t saved = game->player_invulnerability_ticks;
                game->player_invulnerability_ticks = 0u;
                (void)nt_game_damage_player(game, 7.0f, 0.0f);
                if (game->player_invulnerability_ticks < saved) game->player_invulnerability_ticks = saved;
            }
            return true;
        }
    }
    return false;
}

static void try_fire(NtGame *game)
{
    const NtWeaponData *weapon = current_weapon(game);
    NtEntity *player = nt_entity_get(&game->entities, game->player);
    NtPlayerState *ps = &game->players[0];
    bool auto_fire;
    if (!player) return;
    /* Crystal cannot fire while Shield is active; Chicken cannot fire while unarmed. */
    if (ps->active && (ps->unarmed ||
        (ps->race_id == NT_RACE_CRYSTAL && game->input.ability_held))) return;
    /* Y.V. Pop-Pop (scrPowers.gml:132-173). */
    if (venuz_pop_pop(game, weapon, player, ps)) return;
    /* Robot Eat Weapon (scrPowers.gml:174-217 + scrRobotEat). */
    if (robot_eat_weapon(game, weapon, player, ps)) return;
    /* Steroids Dual Wield (Player/Step_0.gml:418-440): fire secondary weapon on L hold. */
    if (ps->active && ps->race_id == NT_RACE_STEROIDS &&
        (game->input.ability_pressed || game->input.ability_held) &&
        game->secondary_weapon_id != 0u && !game->secondary_reload_frames) {
        const NtWeaponData *sec = nt_weapon_by_id(game->secondary_weapon_id);
        if (sec && (game->debug_map_active || game->debug_run_godmode ||
            (sec->ammo_type < 6u && game->ammo[sec->ammo_type] >= sec->ammo_cost)) &&
            pool_has_room(game, sec->pellets)) {
            {
                /* The volley sets weapon_recoil: move that kick to the second gun. */
                const float kick = game->weapon_recoil;
                fire_weapon_volley(game, sec, player);
                game->secondary_recoil = game->weapon_recoil;
                game->weapon_recoil = kick;
            }
            start_burst(game, sec);
            if (!game->debug_map_active && !game->debug_run_godmode && sec->ammo_type < 6u)
                game->ammo[sec->ammo_type] -= sec->ammo_cost;
            game->secondary_reload_frames = sec->reload_frames;
            steroids_refund(game, sec, weapon, game->reload_frames);
        }
    }
    if (!weapon || game->reload_frames) return;
    /* Steroids passive (scrPlayerFiring.gml:39): all weapons fire automatically while held! */
    auto_fire = weapon->automatic || (game->player_race_id == NT_RACE_STEROIDS);
    if (!(game->input.fire_pressed || (auto_fire && game->input.fire_held))) return;
    {
        const bool free_ammo = game->debug_map_active || game->debug_run_godmode ||
            (ps->active && ps->gun_warrant_ticks > 0u); /* Fish Gun Warrant (GenCont/Destroy_0.gml:31) */
        if (!free_ammo && (weapon->ammo_type >= 6 ||
            game->ammo[weapon->ammo_type] < weapon->ammo_cost)) {
            if (game->input.fire_pressed) {
                emit_sfx(game, NT_SND_sndEmpty, NT_SFX_PLAY); /* scrEmpty.gml:20 */
                if (weapon->ammo_type >= 1u && weapon->ammo_type <= 5u)
                    nt_game_popup(game, game->ammo[weapon->ammo_type] > 0u ? NT_POPUP_LOW_AMMO : NT_POPUP_EMPTY,
                        weapon->ammo_type, 0);
            }
            return;
        }
        if (!pool_has_room(game, weapon->pellets)) {
            game->shots_blocked_by_pool++;
            return;
        }
        fire_weapon_volley(game, weapon, player);
        if (!free_ammo)
            game->ammo[weapon->ammo_type] -= weapon->ammo_cost;
        steroids_refund(game, weapon, nt_game_secondary_weapon(game), game->secondary_reload_frames);
    }
    game->reload_frames = weapon->reload_frames;
    /* Ima Gun God (Player/Step_0.gml:475): reload speed 1.6 instead of his usual 1.2. */
    if (nt_game_has_ultra(game, NT_RACE_VENUZ, 1u) && game->reload_frames > 1u)
        game->reload_frames = (uint16_t)(game->reload_frames * 0.75f);
    start_burst(game, weapon);
}
