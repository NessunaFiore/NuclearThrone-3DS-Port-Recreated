/* Drawing the Throne, secret places and other pieces of the map. Part of main.c: it is included from there and is not compiled on its own. */

/* TechnoMancer/Draw_0.gml */
static void draw_deferred_tv(void);

static void draw_technomancer(float sx, float sy, unsigned state, float t)
{
    const bool flash = state >= 40u && (((unsigned)(t * 2.5f)) & 1u) == 0u;
    const unsigned phase = state % 20u;
    if (phase >= 2u && phase <= 5u)
        BFX(0, TECHNO_ACTIVATE, NT_BFX_TECHNO_ACTIVATE_COUNT - 1u, sx, sy, 1.0f, 1.0f, flash);
    switch (phase) {
    case 1: BFX(0, TECHNO_IDLE, BFX_LOOP(TECHNO_IDLE, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 2: BFX(0, TECHNO_FIRE1, BFX_LOOP(TECHNO_FIRE1, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 3: BFX(0, TECHNO_FIRE2, BFX_LOOP(TECHNO_FIRE2, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 4: BFX(0, TECHNO_APPEAR, BFX_ONCE(TECHNO_APPEAR, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 5: BFX(0, TECHNO_DISAPPEAR, BFX_ONCE(TECHNO_DISAPPEAR, t), sx, sy, 1.0f, 1.0f, flash); break;
    case 6: BFX(0, TECHNO_DEAD, BFX_ONCE(TECHNO_DEAD, t), sx, sy, 1.0f, 1.0f, false); break;
    default: BFX(0, TECHNO_INACTIVE, 0u, sx, sy, 1.0f, 1.0f, flash); break;
    }
}

/* NothingInactive/Draw_0, BecomeNothing/Draw_0, NothingDeath and Nothing/Draw_0. */
static void draw_throne(float sx, float sy, unsigned state, float image_index)
{
    const unsigned phase = state % 20u;
    const unsigned tick = (unsigned)g_enemy_anim_accum;
    const float s = NT_WORLD_SCALE;
    const NtGameBoss *b = NULL;
    size_t i;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (g_game.boss_used[i] && g_game.boss_storage[i].boss_id == NT_BOSS_NOTHING) b = &g_game.boss_storage[i];
    if (!b) return;
    if (phase == 0u || phase == 1u) {
        if (phase == 1u && b->sleep_timer < NT_BFX_ACTIVATE_SWITCHON_COUNT * 5u / 2u)
            BFX(2, ACTIVATE_SWITCHON, BFX_ONCE(ACTIVATE_SWITCHON, b->sleep_timer * 2u / 5u), sx, sy, 1.0f, 1.0f, false);
        else if (phase == 1u) /* NothingInactive/Other_7: after sprNothingSwitchOn it stays on sprNothingOn */
            BFX(2, ACTIVATE_ON, 0u, sx, sy, 1.0f, 1.0f, false);
        else
            BFX(2, ACTIVATE_OFF, 0u, sx, sy, 1.0f, 1.0f, false);
        BFX(1, THRONE_SEAT, 0u, sx, sy - 22.0f * s, 1.0f, 1.0f, false);
        if (phase == 1u) {
            int k;
            for (k = 0; k < 4; ++k) {
                const float fx = sx + (k & 1 ? 81.0f : -81.0f) * s, fy = sy + (k & 2 ? 18.0f : -38.0f) * s;
                if (b->sleep_timer < 8u)
                    BFX(2, ACTIVATE_FLAMESTART, BFX_ONCE(ACTIVATE_FLAMESTART, b->sleep_timer * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
                else
                    BFX(1, THRONE_FLAMEIDLE, BFX_LOOP(THRONE_FLAMEIDLE, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
            }
        }
    } else if (phase == 2u) {
        const unsigned t = b->sleep_timer;
        const unsigned seat = t * 2u / 5u;
        if (t < 200u)
            BFX(2, ACTIVATE_ON, t * 2u / 5u < NT_BFX_ACTIVATE_ON_COUNT || NT_BFX_ACTIVATE_ON_COUNT <= 4u ?
                BFX_ONCE(ACTIVATE_ON, t * 2u / 5u) : 4u, sx, sy, 1.0f, 1.0f, false); /* drawimg = 4 */
        else
            BFX(2, ACTIVATE_ACTIVATE, BFX_ONCE(ACTIVATE_ACTIVATE, image_index), sx, sy, 1.0f, 1.0f, false);
        /* BecomeNothing/Draw_0: sprThroneCorpseDead plays once, then nothing is left of it. */
        if (seat < NT_BFX_THRONE_SEAT_COUNT)
            BFX(1, THRONE_SEAT, seat, sx, sy - 22.0f * s, 1.0f, 1.0f, false);
        if (seat < NT_BFX_ACTIVATE_FLAMEEND_COUNT) { /* NothingInactive/Step_0: the four flames go out */
            int k;
            for (k = 0; k < 4; ++k)
                BFX(2, ACTIVATE_FLAMEEND, seat, sx + (k & 1 ? 81.0f : -81.0f) * s,
                    sy + (k & 2 ? 18.0f : -38.0f) * s, 1.0f, 1.0f, false);
        }
    } else if (phase == 3u && b->dead) { /* NothingDeath until Alarm_0 */
        BFX(2, ACTIVATE_DEATHLOOP, BFX_LOOP(ACTIVATE_DEATHLOOP, image_index), sx, sy, 1.0f, 1.0f, false);
    } else if (phase == 4u) {
        BFX(1, THRONE_DEATH, BFX_ONCE(THRONE_DEATH, image_index), sx, sy, 1.0f, 1.0f, false);
    } else {
        const bool flash = b->hurt_ticks > 2u; /* Nothing/Draw_0: white fog while nexthurt > 2, legs too */
        const float wave = b->orbit_want_dist * 8.0f;
        int leg;
        for (leg = 0; leg < 4; ++leg) {
            const unsigned f = BFX_LOOP(THRONE_LEG, wave + 2.75f * (float)leg);
            const float ly = sy + (float)(leg * 24 - 24) * s;
            BFX(1, THRONE_LEG, f, sx - 128.0f * s, ly, 1.0f, 1.0f, flash);
            BFX(1, THRONE_LEG, f, sx + 128.0f * s, ly, -1.0f, 1.0f, flash);
        }
        BFX(1, THRONE_BACK, BFX_LOOP(THRONE_BACK, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_MIDDLE, BFX_LOOP(THRONE_MIDDLE, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_LEFT, BFX_LOOP(THRONE_LEFT, image_index), sx, sy, 1.0f, 1.0f, flash);
        BFX(1, THRONE_RIGHT, BFX_LOOP(THRONE_RIGHT, image_index), sx, sy, 1.0f, 1.0f, flash);
        if (!b->dead) {
            int k;
            for (k = 0; k < 4; ++k) {
                const float fx = sx + (k & 1 ? 91.0f : -89.0f) * s, fy = sy + (k & 2 ? 13.0f : -43.0f) * s;
                if (b->turn)
                    BFX(1, THRONE_FLAMEBIG, BFX_LOOP(THRONE_FLAMEBIG, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
                else
                    BFX(1, THRONE_FLAMEIDLE, BFX_LOOP(THRONE_FLAMEIDLE, tick * 2u / 5u), fx, fy, 1.0f, 1.0f, false);
            }
        }
    }
}

/* BigTV/Draw_0: the screen, the seated mutant, scanlines. */
static void draw_deferred_tv(void)
{
    const float sx = g_deferred_tv_x, sy = g_deferred_tv_y;
    const int f = g_deferred_tv_frame;
    if (f < 0) return;
    g_deferred_tv_frame = -1;
    if (f < (int)NT_BFX_WIN_TV_TURN_COUNT) BFX(10, WIN_TV_TURN, (unsigned)f, sx, sy, 1.0f, 1.0f, false);
    else {
        BFX(10, WIN_TV_ON, 0u, sx, sy, 1.0f, 1.0f, false);
        g_seat_on_tv = true;
        draw_win_seat(g_game.player_race_id, false, 0u, sx, sy);
        g_seat_on_tv = false;
        BFX(10, WIN_TV_LINES, 0u, sx, sy, 1.0f, 1.0f, false);
    }
}

/* NothingBeam/Draw_0 with its charge, stream and hit particles. */
static void draw_throne_beam(const NtGameBoss *b, float sx, float sy)
{
    const unsigned t = 110u - b->alarm4;
    const float y0 = sy + 48.0f * NT_WORLD_SCALE;
    unsigned k;
    if (!b->alarm4) return;
    if (t < 30u) { /* NothingBeamChargeParticle: gathers on the mouth from 16..80 px */
        for (k = 0u; k < 12u; ++k) {
            const unsigned age = (t + k * 7u) % 20u;
            const float a = (float)((k * 137u + (t + k * 7u) / 20u * 53u) % 360u) * 0.01745329252f;
            const float d = (16.0f + (float)((k * 29u) % 64u)) * (1.0f - (float)age / 20.0f) * NT_WORLD_SCALE;
            BFX(2, ACTIVATE_CHARGE, BFX_ONCE(ACTIVATE_CHARGE, age / 5u), sx + cosf(a) * d,
                y0 - 16.0f * NT_WORLD_SCALE - sinf(a) * d, 1.0f, 1.0f, false);
        }
        return;
    }
    if (t >= 90u) {
        BFX(1, THRONE_BEAMSTOP, BFX_ONCE(THRONE_BEAMSTOP, (t - 90u) * 2u / 5u), sx, y0, 1.0f, 1.0f, false);
        return;
    }
    /* sprNothingBeamStretch: 30x10 with origin (15,10), drawn flipped downwards. */
    BFX(1, THRONE_STRETCH, BFX_LOOP(THRONE_STRETCH, t * 2u / 5u), sx, y0, 1.0f, -b->orbit_dist / 10.0f, false);
    BFX(1, THRONE_BEAM, BFX_LOOP(THRONE_BEAM, t * 2u / 5u), sx, y0, 1.0f, 1.0f, false);
    for (k = 0u; k < 10u; ++k) { /* NothingBeamParticle: 12..22 px per step down the ray */
        const float len = b->orbit_dist > 8.0f ? b->orbit_dist : 8.0f;
        const float d = fmodf((float)(t * (12u + (k * 7u) % 11u) + k * 61u), len);
        const float x = sx + (float)((int)((k * 17u) % 41u) - 20) * NT_WORLD_SCALE;
        BFX(2, ACTIVATE_PARTICLE, BFX_ONCE(ACTIVATE_PARTICLE, (t + k) % 8u), x,
            y0 + d * NT_WORLD_SCALE, 1.0f, 1.0f, false);
    }
    for (k = 0u; k < 3u; ++k) /* NothingBeamHit where the ray meets the wall */
        BFX(2, ACTIVATE_BEAMHIT, BFX_LOOP(ACTIVATE_BEAMHIT, t + k * 2u),
            sx + (float)((int)((t * 13u + k * 19u) % 41u) - 20) * NT_WORLD_SCALE,
            y0 + b->orbit_dist * NT_WORLD_SCALE, 1.0f, 1.0f, false);
}

/* Throne2Ball charge particles: sprNothingBeamParticle rotated along its travel direction. */
static void draw_beam_charge_sparks(float camera_x, float camera_y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_PORTAL_SPARK_CAPACITY; ++i) {
        const NtPortalSpark *s = &g_game.portal_sparks[i];
        if (!s->active || s->variant != NT_PORTAL_SPARK_BEAM) continue;
        g_bfx_rotation = -(atan2f(-s->vy, s->vx) * 180.0f / 3.14159265f);
        BFX(2, ACTIVATE_PARTICLE, BFX_ONCE(ACTIVATE_PARTICLE, (unsigned)s->frame_speed),
            floorf(s->x * NT_WORLD_SCALE - camera_x), floorf(s->y * NT_WORLD_SCALE - camera_y), 1.0f, 1.0f, false);
        g_bfx_rotation = 0.0f;
    }
}

/* NothingBeam depth is -3: the ray is drawn over the Throne, not under it. */
static void draw_throne_beams(float camera_x, float camera_y)
{
    size_t tb;
    draw_beam_charge_sparks(camera_x, camera_y);
    for (tb = 0u; tb < NT_GAME_BOSS_CAPACITY; ++tb) {
        const NtGameBoss *b = &g_game.boss_storage[tb];
        if (g_game.boss_used[tb] && b->active && b->boss_id == NT_BOSS_NOTHING)
            draw_throne_beam(b, floorf(b->x * NT_WORLD_SCALE - camera_x), floorf(b->y * NT_WORLD_SCALE - camera_y));
    }
}

static void draw_secret_structures(float camera_x, float camera_y)
{
#define SX(v) floorf((v) * NT_WORLD_SCALE - camera_x)
#define SY(v) floorf((v) * NT_WORLD_SCALE - camera_y)
    const unsigned tick = (unsigned)g_enemy_anim_accum;
    if (g_game.pizza_grate_active)
        draw_secret_frame(SECRET_GRATE + (g_game.pizza_grate_open ? 1u : 0u),
            SX(g_game.pizza_grate_x), SY(g_game.pizza_grate_y), NT_WORLD_SCALE);
    if (g_game.proto_statue_dead) {
        unsigned f = (unsigned)g_game.proto_statue_dead_anim;
        draw_secret_frame(SECRET_STATUE_DEAD + (f > 2u ? 2u : f),
            SX(g_game.proto_statue_x), SY(g_game.proto_statue_y), NT_WORLD_SCALE);
    } else if (g_game.proto_statue_active) {
        const float x = SX(g_game.proto_statue_x), y = SY(g_game.proto_statue_y);
        const unsigned lights = (unsigned)g_game.proto_statue_anim;
        const unsigned body = g_game.proto_statue_hurt ?
            (g_game.proto_statue_opened ? SECRET_STATUE_HURT2 : SECRET_STATUE_HURT1) + tick % 3u :
            (g_game.proto_statue_opened ? SECRET_STATUE_IDLE2 : SECRET_STATUE_IDLE1);
        draw_secret_frame(body, x, y, NT_WORLD_SCALE);
        draw_secret_frame(SECRET_STATUE_LIGHTS + (lights > 39u ? 39u : lights), x, y, NT_WORLD_SCALE);
        if (g_game.proto_statue_charged && g_game.proto_statue_canim > 0.0f)
            draw_secret_frame(SECRET_STATUE_CHARGED + (unsigned)g_game.proto_statue_canim % 8u,
                x, y, NT_WORLD_SCALE);
    }
    draw_popo_revives(camera_x, camera_y);
    { /* ReviveFX over the corpse that just stood up. */
        size_t rf;
        for (rf = 0u; rf < 8u; ++rf)
            if (g_game.revive_fx[rf].ticks)
                BFX(0, TECHNO_REVIVE, BFX_ONCE(TECHNO_REVIVE, (20u - g_game.revive_fx[rf].ticks) * 2u / 5u),
                    SX(g_game.revive_fx[rf].x), SY(g_game.revive_fx[rf].y), 1.0f, 1.0f, false);
    }
    { /* NecroReviveArea: the circle under a corpse being raised. */
        size_t ra;
        for (ra = 0u; ra < 8u; ++ra)
            if (g_game.revive_area[ra].ticks)
                BFX(0, TECHNO_CIRCLE, BFX_LOOP(TECHNO_CIRCLE, (15u - g_game.revive_area[ra].ticks) * 2u / 5u),
                    SX(g_game.revive_area[ra].x), SY(g_game.revive_area[ra].y), 1.0f, 1.0f, false);
    }
    if (g_game.last_ball_active)
        draw_secret_frame(SECRET_LAST_BALL + tick % 4u,
            SX(g_game.last_ball_x), SY(g_game.last_ball_y), NT_WORLD_SCALE);
    if (g_game.vault_pickup_active)
        draw_secret_frame(SECRET_CROWN, SX(g_game.vault_pickup_x), SY(g_game.vault_pickup_y), NT_WORLD_SCALE);
    if (g_game.venus_car_active && g_game.venus_car_repaired)
        draw_secret_frame(g_game.venus_car_anim < 7.0f ?
            SECRET_CAR_FIX + (unsigned)g_game.venus_car_anim : SECRET_CAR_FIXED,
            SX(g_game.venus_car_x), SY(g_game.venus_car_y), NT_WORLD_SCALE);
#undef SX
#undef SY
}

/* The repaired Venus car of 3-1 next to the player (the Crib cars are props). */
static bool near_fixed_car(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    return pl && g_game.venus_car_active && g_game.venus_car_repaired && !g_game.portal_active &&
        hypotf(pl->x - g_game.venus_car_x, pl->y - g_game.venus_car_y) <= 44.0f;
}

/* The secret-route structures are one entity each: the prop, when there is one, owns the spot. */
static NtWorldProp *find_world_prop(const char *name, NtHandle *handle)
{
    size_t i;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        NtWorldProp *p = &g_world_props.prop_storage[i];
        if (!g_world_props.prop_used[i] || !p->def || strcmp(p->def->name, name) != 0) continue;
        if (handle) {
            handle->index = (uint16_t)i;
            handle->generation = g_world_props.prop_generations[i];
        }
        return p;
    }
    return NULL;
}

static int32_t g_ice_flower_hp;

static void place_secret_structures(void)
{
    const NtWorldProp *p;
    if (g_game.venus_car_active) {
        /* Chests clear nearby props and a full pool drops the last spawn: the car must survive both. */
        p = nt_world_props_require(&g_world_props, "CarVenus", g_game.venus_car_x, g_game.venus_car_y);
        if (p) { g_game.venus_car_x = p->x; g_game.venus_car_y = p->y; }
        else g_game.venus_car_active = 0u;
    }
    if (g_game.vault_pickup_active) {
        p = find_world_prop("CrownPed", NULL);
        if (p) { g_game.vault_pickup_x = p->x; g_game.vault_pickup_y = p->y; }
        g_game.vault_statues = g_level.vault_statue_count;
    }
    if (current_area_id() == 100) {
        p = find_world_prop("ProtoChest", NULL);
        if (p) {
            NtHandle chest;
            nt_game_place_proto_chest(&g_game, p->x, p->y);
            if (!g_game.proto_chest_active && find_world_prop("ProtoChest", &chest))
                (void)nt_pool_release(&g_world_props.prop_pool, chest);
        }
    }
    if (g_game.proto_statue_active)
        nt_world_props_clear_near(&g_world_props, g_game.proto_statue_x, g_game.proto_statue_y, 40.0f);
    if (g_world_tiles_ready)
        nt_game_place_pizza_grate(&g_game, g_floor_meta, MAP_CELLS, g_level_seed);
    if (g_game.pizza_grate_active) /* PizzaEntrance/Create_0.gml */
        nt_world_props_clear_near(&g_world_props, g_game.pizza_grate_x, g_game.pizza_grate_y, 64.0f);
    if (g_game.ice_flower_active) {
        const NtWorldProp *fl;
        nt_world_props_clear_near(&g_world_props, g_game.ice_flower_x, g_game.ice_flower_y, 24.0f);
        fl = nt_world_props_require(&g_world_props, "IceFlower", g_game.ice_flower_x, g_game.ice_flower_y);
        if (fl) {
            g_game.ice_flower_x = fl->x; g_game.ice_flower_y = fl->y;
            g_ice_flower_hp = fl->hp;
            /* IceFlower/Create_0.gml: snd_play(snd_hurt) */
            nt_sfx_push(&g_game.sfx, NT_SND_sndHitFlesh, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        } else g_game.ice_flower_active = 0u;
    }
    /* Load now: a first load on the repairing hit stalls a frame and the logic catch-up skips
       the 7-frame sprVenusCarFix animation. */
    if (g_game.venus_car_active) (void)ensure_secret_sheet();
}

/* The feedable flower follows its world prop: shot down it stays as a corpse (2), fed four times it goes (0). */
static void sync_ice_flower(void)
{
    NtHandle h;
    const NtWorldProp *p;
    if (current_area_id() != 5) return;
    p = find_world_prop("IceFlower", &h);
    if (p && p->hp < g_ice_flower_hp) /* scr_hit: snd_play_hit(snd_hurt) */
        nt_sfx_push(&g_game.sfx, NT_SND_sndHitFlesh, NT_SFX_HIT, 0.0f, 1.0f, 0.0f);
    if (p) g_ice_flower_hp = p->hp;
    if (g_game.ice_flower_active == 1u) {
        if (!p || p->dead) g_game.ice_flower_active = 2u;
        else if (g_game.ice_flower_hurt) /* feeding flashes it too */
            g_world_props.prop_storage[h.index].hurt_timer = g_game.ice_flower_hurt;
    } else if (!g_game.ice_flower_active && p && g_game.ice_flower_feed >= 4u) {
        (void)nt_pool_release(&g_world_props.prop_pool, h);
    }
}

static bool near_ice_flower(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    return pl && g_game.ice_flower_active == 1u &&
        hypotf(pl->x - g_game.ice_flower_x, pl->y - g_game.ice_flower_y) <= 30.0f;
}

/* IceFlower's own sprites: idle, hurt and dead (spr_idle / spr_hurt / spr_dead). */
static void draw_ice_flower(float sx, float sy)
{
    C2D_SpriteSheet sheet = active_world_sheet();
    const NtPropAtlasSprite *a = nt_area_prop_sprite_find(current_area_id(), "IceFlower");
    const NtWorldProp *p = find_world_prop("IceFlower", NULL);
    unsigned base, count, frame;
    int ox, oy;
    C2D_Sprite sp;
    if (!sheet || !a || !p) return;
    if (p->dead) {
        base = a->dead_frame; count = a->dead_count; ox = a->dead_origin_x; oy = a->dead_origin_y;
        frame = count && (unsigned)p->anim_index >= count ? count - 1u : (unsigned)p->anim_index;
    } else if (p->hurt_timer && a->hurt_count) {
        base = a->hurt_frame; count = a->hurt_count; ox = a->hurt_origin_x; oy = a->hurt_origin_y;
        frame = (unsigned)p->anim_index % count;
    } else {
        base = a->idle_frame; count = a->idle_count; ox = a->idle_origin_x; oy = a->idle_origin_y;
        frame = 0u;
    }
    if (!count || base + frame >= C2D_SpriteSheetCount(sheet)) return;
    C2D_SpriteFromSheet(&sp, sheet, base + frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
    sprite_origin_pivot(&sp, (float)ox, (float)oy, (float)p->xscale * NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
}

/* The usable CarVenusFixed of the Crib next to the player, or NT_WORLD_PROP_CAPACITY. */
static size_t nearby_crib_car(void)
{
    const NtEntity *pl = nt_game_player(&g_game);
    size_t i;
    if (!pl || current_area_id() != 107 || g_game.portal_active) return NT_WORLD_PROP_CAPACITY;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *cp = &g_world_props.prop_storage[i];
        if (g_world_props.prop_used[i] && cp->def && !cp->dead &&
            strcmp(cp->def->name, "CarVenusFixed") == 0 &&
            hypotf(pl->x - cp->x, pl->y - cp->y) <= 44.0f)
            return i;
    }
    return NT_WORLD_PROP_CAPACITY;
}

/* Port extra: while the exit is off screen, a dot in its colour on the edge of the view points to it. */
static void draw_portal_marker(float camera_x, float camera_y, float left, float right)
{
    const NtGamePortal *ex = nt_game_portal_first_exit(&g_game);
    const float x = g_game.portal_x * NT_WORLD_SCALE - camera_x, y = g_game.portal_y * NT_WORLD_SCALE - camera_y;
    const float cx = (left + right) * 0.5f, cy = 120.0f;
    const float hw = (right - left) * 0.5f - 9.0f, hh = 120.0f - 9.0f;
    const float dx = x - cx, dy = y - cy;
    float far;
    u32 color = C2D_Color32(168, 80, 240, 255);
    if (!g_game.portal_active || g_game.portal_entering || g_game.game_over || !g_start_mode_confirmed ||
        g_char_select_mode || g_gallery_mode || g_debug_map_mode) return;
    if (x > left && x < right && y > 0.0f && y < 240.0f) return;
    if (g_game.current_area_id == 106 || (ex && ex->kind == NT_PORTAL_EXIT_IDPD)) color = C2D_Color32(60, 120, 255, 255);
    else if (g_game.current_area_id == 100 || (ex && ex->kind == NT_PORTAL_EXIT_PROTO)) color = C2D_Color32(136, 210, 20, 255);
    far = fmaxf(fabsf(dx) / hw, fabsf(dy) / hh);
    if (far < 1.0f) far = 1.0f;
    C2D_DrawCircleSolid(cx + dx / far, cy + dy / far, 0.0f, 6.0f, C2D_Color32(0, 0, 0, 255));
    C2D_DrawCircleSolid(cx + dx / far, cy + dy / far, 0.0f, 4.0f, color);
}

static void draw_popo_revives(float camera_x, float camera_y)
{
    size_t r;
    for (r = 0u; r < sizeof(g_game.popo_revive) / sizeof(g_game.popo_revive[0]); ++r) {
        const float x = floorf(g_game.popo_revive[r].x * NT_WORLD_SCALE - camera_x);
        const float y = floorf(g_game.popo_revive[r].y * NT_WORLD_SCALE - camera_y);
        const unsigned t = g_game.popo_revive[r].ticks;
        if (!g_game.popo_revive[r].active) continue;
        if (g_game.popo_revive[r].phase == 1u) /* RevivePopoFreak */
            draw_loops_at(NT_LOOPS_POPO_REVIVE_AREA_FRAME + (15u - (t < 15u ? t : 15u)) * 2u / 5u %
                NT_LOOPS_POPO_REVIVE_AREA_COUNT, x, y, 17.0f, 20.0f);
        else if (g_game.popo_revive[r].phase == 2u) /* ReviveFX with sprPopoRevive */
            draw_loops_at(NT_LOOPS_POPO_REVIVE_FRAME + (30u - (t < 30u ? t : 30u)) * 2u / 5u %
                NT_LOOPS_POPO_REVIVE_COUNT, x, y, 24.0f, 40.0f);
    }
}

/* Ticks the Captain's desk (LastIntro) has been on screen. */
static uint16_t g_desk_seen;

/* Debris/Create_0.gml: sprDebris<area> follows GameCont.area. */
static bool draw_destination_debris(int area, unsigned index, float x, float y)
{
    C2D_Sprite sprite;
    unsigned first, count;
    switch (area) {
    case 100: first = NT_EXTRA_DEBRIS100_FRAME; count = NT_EXTRA_DEBRIS100_COUNT; break;
    case 101: first = NT_EXTRA_DEBRIS101_FRAME; count = NT_EXTRA_DEBRIS101_COUNT; break;
    case 102: first = NT_EXTRA_DEBRIS102_FRAME; count = NT_EXTRA_DEBRIS102_COUNT; break;
    case 103: first = NT_EXTRA_DEBRIS103_FRAME; count = NT_EXTRA_DEBRIS103_COUNT; break;
    case 105: first = NT_EXTRA_DEBRIS105_FRAME; count = NT_EXTRA_DEBRIS105_COUNT; break;
    case 106: first = NT_EXTRA_DEBRIS106_FRAME; count = NT_EXTRA_DEBRIS106_COUNT; break;
    default: return false;
    }
    if (!extra_sheet() || !count) return false;
    C2D_SpriteFromSheet(&sprite, extra_sheet(), first + index % count);
    C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sprite, x, y);
    C2D_DrawSprite(&sprite);
    return true;
}
