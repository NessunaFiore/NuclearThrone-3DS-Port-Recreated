/* The crown that follows the player, cursed weapons and the proto chest. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* Curse/Create_0.gml: a purple wisp rising off cursed things. */
static void spawn_curse(NtGame *game, float x, float y)
{
    spawn_weapon_fx(game, NT_FX_CURSE, x, y, rng_range(&game->rng, -0.2f, 0.2f),
        -rng_range(&game->rng, 0.5f, 1.0f), rng_range(&game->rng, 0.0f, 360.0f), 17u);
}

void nt_game_place_proto_chest(NtGame *game, float x, float y)
{
    if (!game) return;
    /* scrPopChests: the ProtoChest only exists while a crown follows; with no crown the vault has no chest at all
       (the main loop then removes the ProtoChest prop). */
    if (!game->players[0].active || game->players[0].crown_id <= NT_CROWN_NONE) {
        game->proto_chest_active = 0u;
        return;
    }
    game->proto_chest_active = 1u;
    game->proto_chest_open = 0u;
    game->proto_chest_x = x;
    game->proto_chest_y = y;
    if (!game->proto_wep) game->proto_wep = 56u; /* wep_rusty_revolver */
    /* ProtoChest/Other_5: a Frog Pistol left when the room ended comes back golden. */
    if (game->proto_wep == 120u) game->proto_wep = 127u;
}

/* ProtoChest/Collision_Player, Collision_WepPickup and Other_5 (frog pistol turns golden). */
static void update_proto_chest(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    const float x = game->proto_chest_x, y = game->proto_chest_y;
    float dist;
    size_t i;
    if (!game->proto_chest_active || !pl) return;
    dist = hypotf(pl->x - x, pl->y - y);
    if (!game->proto_chest_open) {
        if (dist > 16.0f) return;
        if (!spawn_weapon_pickup(game, x, y, game->proto_wep, true, game->proto_curse != 0u, false))
            return;
        game->proto_chest_open = 1u;
        if (nt_game_has_crown(game, NT_CROWN_HATRED)) { /* ProtoChest/Collision_Player.gml */
            (void)nt_game_damage_player(game, 1.0f, 0.0f);
            (void)nt_game_spawn_rads_ex(game, x, y, 16u, 0.0f, 0.0f, false, false, 0u);
        }
        game->proto_wep = 56u;
        game->proto_curse = 0u;
        return;
    }
    if (dist <= 32.0f) return;
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) {
        NtGamePickup *p = &game->pickup_storage[i];
        if (!game->pickup_used[i] || p->type != NT_PICKUP_WEAPON || !p->active ||
            hypotf(p->x - x, p->y - y) > 16.0f) continue;
        game->proto_wep = p->weapon_id;
        game->proto_curse = p->cursed;
        game->proto_chest_open = 0u;
        p->active = 0u;
        return;
    }
}

static void update_curses(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    size_t i;
    for (i = 0u; i < NT_GAME_PICKUP_CAPACITY; ++i) { /* WepPickup/Step_0.gml:13 */
        const NtGamePickup *p = &game->pickup_storage[i];
        if (!game->pickup_used[i] || !p->cursed) continue;
        if (nt_rng_bounded(&game->rng, p->type == NT_PICKUP_AMMO ? 4u : 6u) == 0u)
            spawn_curse(game, p->x + rng_range(&game->rng, -4.0f, 4.0f),
                p->y + rng_range(&game->rng, -4.0f, 4.0f));
    }
    if (pl && pl->hp > 0 && game->primary_cursed && nt_rng_bounded(&game->rng, 6u) == 0u) {
        const float r = game->aim_degrees * NT_PI / 180.0f; /* Player/Step_0.gml:633 */
        spawn_curse(game, pl->x + cosf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f),
            pl->y - sinf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f));
    }
    if (game->active_player_count > 1u && game->partner.primary_cursed) {
        const NtEntity *other = nt_entity_get_const(&game->entities, game->partner.player);
        if (other && other->hp > 0 && nt_rng_bounded(&game->rng, 6u) == 0u) {
            const float r = game->partner.aim_degrees * NT_PI / 180.0f;
            spawn_curse(game, other->x + cosf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f),
                other->y - sinf(r) * 10.0f + rng_range(&game->rng, -3.0f, 3.0f));
        }
    }
}

/* CrownObject (Create_0, Alarm_0, Alarm_1, Step_0). */
/* CrownObject/Collision_hitme.gml: whatever touches it adds 0.5 of speed away from itself. */
static void push_crown_from(NtGame *game, float x, float y, float reach)
{
    const float dx = game->crown_pet.x - x, dy = game->crown_pet.y - y;
    const float d = hypotf(dx, dy);
    if (d <= 0.0f || d > reach) return;
    game->crown_pet.vx += dx / d * 0.5f;
    game->crown_pet.vy += dy / d * 0.5f;
}

static void push_crown_pet(NtGame *game, const NtEntity *pl)
{
    size_t i;
    push_crown_from(game, pl->x, pl->y, 12.0f);
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *en = &game->enemy_storage[i];
        const NtEntity *te;
        if (!game->enemy_used[i] || !en->active || en->dead) continue;
        te = nt_entity_get_const(&game->entities, en->entity);
        if (te) push_crown_from(game, te->x, te->y, 12.0f);
    }
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i)
        if (game->boss_used[i] && game->boss_storage[i].active && !game->boss_storage[i].dead)
            push_crown_from(game, game->boss_storage[i].x, game->boss_storage[i].y, 24.0f);
}

static void update_crown_pet(NtGame *game)
{
    const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
    float speed, dist;
    if (!pl || game->players[0].crown_id < (uint8_t)NT_CROWN_DEATH) {
        game->crown_pet.active = 0u;
        return;
    }
    if (!game->crown_pet.active) {
        memset(&game->crown_pet, 0, sizeof(game->crown_pet));
        game->crown_pet.active = 1u;
        game->crown_pet.x = game->crown_pet.tx = pl->x;
        game->crown_pet.y = game->crown_pet.ty = pl->y;
        game->crown_pet.retarget = 30u;
        game->crown_pet.think = 10u;
    }
    if (pl->vx != 0.0f || pl->vy != 0.0f) game->crown_pet.pdir = atan2f(pl->vy, pl->vx);
    if (game->crown_pet.retarget) --game->crown_pet.retarget;
    if (!game->crown_pet.retarget) {
        game->crown_pet.tx = pl->x + rng_range(&game->rng, -32.0f, 32.0f);
        game->crown_pet.ty = pl->y + rng_range(&game->rng, -32.0f, 32.0f);
        game->crown_pet.retarget = (uint16_t)(10u + nt_rng_bounded(&game->rng, 40u));
    }
    dist = hypotf(game->crown_pet.tx - game->crown_pet.x, game->crown_pet.ty - game->crown_pet.y);
    if (game->crown_pet.think) --game->crown_pet.think;
    if (!game->crown_pet.think) {
        const float to = atan2f(game->crown_pet.ty - game->crown_pet.y,
            game->crown_pet.tx - game->crown_pet.x);
        bool push = false;
        float dir = 0.0f;
        game->crown_pet.think = (uint16_t)(20u + nt_rng_bounded(&game->rng, 20u));
        if (dist > 24.0f + rng_range(&game->rng, 0.0f, 48.0f) && nt_rng_bounded(&game->rng, 5u) < 4u) {
            dir = to + rng_range(&game->rng, -45.0f, 45.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.think /= 2u;
            game->crown_pet.walk = (uint16_t)(10u + nt_rng_bounded(&game->rng, 20u));
        } else if (dist < 24.0f && nt_rng_bounded(&game->rng, 5u) < 4u) {
            dir = to + NT_PI + rng_range(&game->rng, -45.0f, 45.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.walk = (uint16_t)(5u + nt_rng_bounded(&game->rng, 20u));
        } else if (nt_rng_bounded(&game->rng, 2u) == 0u) {
            dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f; push = true;
            game->crown_pet.walk = (uint16_t)(5u + nt_rng_bounded(&game->rng, 10u));
        }
        if (push) {
            game->crown_pet.vx += cosf(dir) * 2.0f;
            game->crown_pet.vy += sinf(dir) * 2.0f;
            game->crown_pet.dir = dir;
        }
        /* Alarm_0.gml: while moving it shies from enemies and is pushed the way you head. */
        if (game->crown_pet.vx != 0.0f || game->crown_pet.vy != 0.0f) {
            size_t i;
            float best = 56.0f, ax = 0.0f, ay = 0.0f;
            for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
                const NtGameEnemy *en = &game->enemy_storage[i];
                const NtEntity *te;
                float d;
                if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
                te = nt_entity_get_const(&game->entities, en->entity);
                if (!te) continue;
                d = hypotf(game->crown_pet.x - te->x, game->crown_pet.y - te->y);
                if (d > 0.0f && d < best) {
                    best = d;
                    ax = (game->crown_pet.x - te->x) / d;
                    ay = (game->crown_pet.y - te->y) / d;
                }
            }
            game->crown_pet.vx += ax * 2.0f + cosf(game->crown_pet.pdir);
            game->crown_pet.vy += ay * 2.0f + sinf(game->crown_pet.pdir);
        }
    }
    if (game->crown_pet.walk) {
        game->crown_pet.vx += cosf(game->crown_pet.dir);
        game->crown_pet.vy += sinf(game->crown_pet.dir);
        --game->crown_pet.walk;
    }
    push_crown_pet(game, pl);
    speed = hypotf(game->crown_pet.vx, game->crown_pet.vy);
    if (speed > 0.0f) {
        const bool far = hypotf(pl->x - game->crown_pet.x, pl->y - game->crown_pet.y) > 96.0f;
        const float cap = far ? 3.0f : 2.0f;
        float next = speed > cap ? cap : speed;
        next = next > 0.2f ? next - 0.2f : 0.0f; /* friction */
        game->crown_pet.vx *= next / speed;
        game->crown_pet.vy *= next / speed;
    }
    /* Step_0.gml: past 96 px it also walks 1 px a tick to its target (mp_potential_step). */
    dist = hypotf(game->crown_pet.tx - game->crown_pet.x, game->crown_pet.ty - game->crown_pet.y);
    if (dist > 1.0f && hypotf(pl->x - game->crown_pet.x, pl->y - game->crown_pet.y) > 96.0f) {
        const float sx = (game->crown_pet.tx - game->crown_pet.x) / dist;
        const float sy = (game->crown_pet.ty - game->crown_pet.y) / dist;
        if (!blocked(game, game->crown_pet.x + sx, game->crown_pet.y)) game->crown_pet.x += sx;
        if (!blocked(game, game->crown_pet.x, game->crown_pet.y + sy)) game->crown_pet.y += sy;
    }
    /* Collision_Wall.gml: bounce. */
    if (blocked(game, game->crown_pet.x + game->crown_pet.vx, game->crown_pet.y))
        game->crown_pet.vx = -game->crown_pet.vx;
    if (blocked(game, game->crown_pet.x, game->crown_pet.y + game->crown_pet.vy))
        game->crown_pet.vy = -game->crown_pet.vy;
    game->crown_pet.x += game->crown_pet.vx;
    game->crown_pet.y += game->crown_pet.vy;
}
