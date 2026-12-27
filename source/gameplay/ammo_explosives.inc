/* Grenades: sticky ones and the Hyper Launcher. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* Sticky Launcher and Toxic Launcher grenades (Grenade.sticky). */
static bool grenade_is_sticky(const NtGameProjectile *p)
{
    return !p->hostile && p->grenade && (p->special_kind == NT_SHOT_STICKY_GRENADE || p->special_kind == NT_SHOT_TOXIC);
}

/* Whether a grenade touches an enemy or a boss. Fills p's stick fields with what it touched. */
static bool grenade_touch(NtGame *game, NtGameProjectile *p, bool keep)
{
    size_t k;
    for (k = 0u; k < NT_GAME_ENEMY_CAPACITY; ++k) {
        const NtGameEnemy *en = &game->enemy_storage[k];
        const NtEntity *te;
        if (!game->enemy_used[k] || !en->active || en->dead) continue;
        te = nt_entity_get_const(&game->entities, en->entity);
        if (!te || te->state != NT_ENTITY_ALIVE) continue;
        if (p->x + 3.0f < te->x - en->mask_left || p->x - 3.0f > te->x + en->mask_right ||
            p->y + 3.0f < te->y - en->mask_top || p->y - 3.0f > te->y + en->mask_bottom) continue;
        if (keep) {
            p->stick = NT_STICK_ENEMY; p->stick_entity = en->entity;
            p->stick_dx = p->x - te->x; p->stick_dy = p->y - te->y;
        }
        return true;
    }
    for (k = 0u; k < NT_GAME_BOSS_CAPACITY; ++k) {
        const NtGameBoss *bs = &game->boss_storage[k];
        if (!game->boss_used[k] || !bs->active || bs->dead || bs->z < -24.0f) continue;
        if (!boss_point_in_hitbox(bs, p->x, p->y, 3.0f)) continue;
        if (keep) {
            p->stick = NT_STICK_BOSS; p->stick_slot = (uint16_t)k;
            p->stick_dx = p->x - bs->x; p->stick_dy = p->y - bs->y;
        }
        return true;
    }
    return false;
}

/* Grenade/Collision_hitme.gml: a glued grenade travels with its target until the fuse ends. */
static void sticky_follow(NtGame *game, NtGameProjectile *p)
{
    if (!grenade_is_sticky(p) || p->stick == NT_STICK_NONE) return;
    if (fabsf(p->vx) > 0.001f || fabsf(p->vy) > 0.001f) { p->stick = NT_STICK_NONE; return; } /* batted away */
    if (p->stick == NT_STICK_ENEMY) {
        const NtEntity *te = nt_entity_get_const(&game->entities, p->stick_entity);
        if (te && te->state == NT_ENTITY_ALIVE) { p->x = te->x + p->stick_dx; p->y = te->y + p->stick_dy; }
        else p->stick = NT_STICK_WALL; /* the target died: it stays where it was */
    } else if (p->stick == NT_STICK_BOSS) {
        const NtGameBoss *bs = &game->boss_storage[p->stick_slot];
        if (game->boss_used[p->stick_slot] && bs->active && !bs->dead) {
            p->x = bs->x + p->stick_dx; p->y = bs->y + p->stick_dy;
        } else p->stick = NT_STICK_WALL;
    }
}

/* HyperGrenade/Alarm_0.gml: one tick after the shot it crosses the room at once and stops against the
   first wall or enemy. */
static void shot_hyper_jump(NtGame *game, NtGameProjectile *p)
{
    static const float box[4] = {3.0f, 2.0f, 3.0f, 2.0f}; /* sprPopoNade 6x6 */
    const float rad = p->angle_degrees * NT_PI / 180.0f;
    const float dx = cosf(rad), dy = -sinf(rad);
    unsigned n;
    for (n = 0u; n < 16u && !projectile_wall_at(game, p->x + dx, p->y + dy, box); ++n) { p->x += dx; p->y += dy; }
    for (n = 0u; n < 4u; ++n) {
        const float a = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        spawn_weapon_fx(game, NT_FX_SMOKE, p->x, p->y, cosf(a), -sinf(a), 0.0f, 15u);
    }
    nt_game_add_freeze(game, 50u);
    for (n = 0u; n < 100u; ++n) {
        p->x += dx * 6.0f; p->y += dy * 6.0f;
        if (projectile_wall_at(game, p->x, p->y, box) || grenade_touch(game, p, false)) break;
    }
}
