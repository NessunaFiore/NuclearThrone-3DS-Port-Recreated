/* Bolts: their long mask, their trail and what they pierce. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* mskBolt is a thin line that turns with the bolt: from 8 px behind to 15 ahead (mskHeavyBolt
   7 ahead). Samples along it, as the unturned box reached walls far to one side. */
#define BOLT_SAMPLES 7u
static unsigned bolt_mask_points(float x, float y, float angle_degrees, bool heavy,
    float px[BOLT_SAMPLES], float py[BOLT_SAMPLES])
{
    const float c = cosf(angle_degrees * NT_PI / 180.0f), s = -sinf(angle_degrees * NT_PI / 180.0f);
    const float front = heavy ? 7.0f : 15.0f;
    unsigned n = 0u;
    float d;
    for (d = -8.0f; d < front && n + 1u < BOLT_SAMPLES; d += 4.0f, ++n) {
        px[n] = x + c * d;
        py[n] = y + s * d;
    }
    px[n] = x + c * front;
    py[n] = y + s * front;
    return n + 1u;
}

static float bolt_angle(const NtGameProjectile *p)
{
    return p->vx != 0.0f || p->vy != 0.0f ? atan2f(-p->vy, p->vx) * 180.0f / NT_PI
                                         : p->angle_degrees;
}

bool nt_game_bolt_hits_wall(const NtGame *game, float x, float y, float angle_degrees, bool heavy)
{
    static const float thin[4] = {1.0f, 0.0f, 1.0f, 0.0f};
    float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
    const unsigned n = bolt_mask_points(x, y, angle_degrees, heavy, px, py);
    unsigned i;
    for (i = 0u; i < n; ++i)
        if (projectile_wall_at(game, px[i], py[i], thin)) return true;
    return false;
}

static bool bolt_touches_box(const NtGameProjectile *p, float left, float right, float top,
    float bottom)
{
    float px[BOLT_SAMPLES], py[BOLT_SAMPLES];
    const unsigned n = bolt_mask_points(p->x, p->y, bolt_angle(p), p->bolt == 2u, px, py);
    unsigned i;
    for (i = 0u; i < n; ++i)
        if (px[i] + 1.0f >= left && px[i] - 1.0f <= right &&
            py[i] + 1.0f >= top && py[i] - 1.0f <= bottom)
            return true;
    return false;
}

/* The trail segment laid this tick from (x, y). */
/* Bubble/Create_0: up to 2 px/tick any way; image_speed 0.1..0.3 over 7 frames, then gone. */
static void spawn_oasis_bubble(NtGame *game, float x, float y)
{
    NtGameShell *b = (NtGameShell *)nt_ring_push(&game->decor_ring);
    float dir, speed, anim;
    if (!b) return;
    dir = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
    speed = rng_range(&game->rng, 0.0f, 2.0f);
    anim = rng_range(&game->rng, 0.1f, 0.3f);
    memset(b, 0, sizeof(*b));
    b->x = x; b->y = y;
    b->vx = cosf(dir) * speed; b->vy = sinf(dir) * speed;
    b->rotation = anim; /* frames per tick */
    b->life_frames = (uint16_t)(7.0f / anim);
    b->bullet_hit = NT_FX_OASIS_BUBBLE;
}

static NtGameShell *last_bolt_trail(NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_DECOR_CAPACITY; ++i) {
        NtGameShell *s = &game->decor_storage[i];
        if (s->bullet_hit == NT_FX_BOLT_TRAIL && s->life_frames && !s->age_frames && s->x == x && s->y == y) return s;
    }
    return NULL;
}

/* Distance test between a beam piece and an enemy's collision box. */
static bool segment_hits_enemy(const NtGameEnemy *en, const NtEntity *te,
    float ax, float ay, float bx, float by, float thick)
{
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    float t = len2 > 0.0f ? ((te->x - ax) * dx + (te->y - ay) * dy) / len2 : 0.0f;
    float px, py;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    px = ax + dx * t; py = ay + dy * t;
    return px >= te->x - en->mask_left - thick && px <= te->x + en->mask_right + thick &&
        py >= te->y - en->mask_top - thick && py <= te->y + en->mask_bottom + thick;
}

/* scrLightningCreate.gml: jagged chain that bends towards enemies and bounces off walls. */
static void spawn_bolt(NtGame *game, float x, float y, float dir, unsigned length, bool hostile)
{
    float idx = 0.0f, last_x = x, last_y = y;
    const float speed = !hostile && nt_game_has_mutation(game, NT_MUT_LASER_BRAIN) ? 0.3f : 0.4f;
    unsigned ammo;
    spawn_weapon_fx(game, NT_FX_LIGHTNING_SPAWN, x + cosf(dir * NT_PI / 180.0f) * 8.0f,
        y - sinf(dir * NT_PI / 180.0f) * 8.0f, 0.0f, 0.0f, dir, 10u);
    for (ammo = length; ammo > 0u; --ammo) {
        const float dst = 8.0f + rng_range(&game->rng, 0.0f, 4.0f);
        const float probe_x = x + cosf(dir * NT_PI / 180.0f) * 80.0f;
        const float probe_y = y - sinf(dir * NT_PI / 180.0f) * 80.0f;
        float best = 1.0e12f, tx = 0.0f, ty = 0.0f, nx, ny, nd, vx, vy;
        const float ox = x, oy = y;
        size_t i, slot = 0u;
        uint8_t oldest = 0u;
        if (hostile) { /* EnemyLightning seeks the player */
            const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
            if (pl) { best = 0.0f; tx = pl->x; ty = pl->y; }
        } else
        for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
            const NtGameEnemy *en = &game->enemy_storage[i];
            const NtEntity *te;
            float d;
            if (!game->enemy_used[i] || !en->active || en->dead || en->is_prop) continue;
            te = nt_entity_get_const(&game->entities, en->entity);
            if (!te || te->state != NT_ENTITY_ALIVE) continue;
            d = hypotf(te->x - probe_x, te->y - probe_y);
            if (d < best) { best = d; tx = te->x; ty = te->y; }
        }
        nd = dir + rng_range(&game->rng, -15.0f, 15.0f);
        vx = cosf(nd * NT_PI / 180.0f) * 4.0f; vy = -sinf(nd * NT_PI / 180.0f) * 4.0f;
        if (best < 1.0e11f) {
            const float d = hypotf(tx - x, ty - y);
            if (d > 0.01f && d < 120.0f) { vx += (tx - x) / d; vy += (ty - y) / d; }
        }
        dir = atan2f(-vy, vx) * 180.0f / NT_PI;
        nx = x + cosf(dir * NT_PI / 180.0f) * dst;
        ny = y - sinf(dir * NT_PI / 180.0f) * dst;
        if (game->debug_map_active != 1u &&
            projectile_wall_at(game, nx, ny, nt_bullet_mask_extents[0])) {
            nx = x; ny = y; dir += 180.0f;
        }
        x = nx; y = ny; last_x = x; last_y = y;
        idx += 0.4f / (float)ammo;
        if (idx >= 4.0f) break;
        for (i = 0u; i < NT_GAME_ZAP_CAPACITY; ++i) {
            if (!game->zaps[i].life) { slot = i; break; }
            if (game->zaps[i].age >= oldest) { oldest = game->zaps[i].age; slot = i; }
        }
        game->zaps[slot].x = x; game->zaps[slot].y = y;
        game->zaps[slot].ox = ox; game->zaps[slot].oy = oy;
        game->zaps[slot].age = 0u;
        game->zaps[slot].hostile = hostile ? 1u : 0u;
        game->zaps[slot].life = (uint8_t)ceilf((4.0f - idx) / speed);
        if (!hostile && game->current_area_id == 101) {
            /* Lightning/Create_0.gml: underwater it shocks everything on screen. */
            const NtEntity *pl = nt_entity_get_const(&game->entities, game->player);
            if (pl) {
                for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
                    const NtGameEnemy *en = &game->enemy_storage[i];
                    const NtEntity *te;
                    if (!game->enemy_used[i] || !en->active || en->dead) continue;
                    te = nt_entity_get_const(&game->entities, en->entity);
                    if (te && fabsf(te->x - pl->x) < 160.0f && fabsf(te->y - pl->y) < 120.0f)
                        (void)nt_game_damage_enemy(game, en->entity, 2.0f, 0.0f, 0.0f);
                }
                (void)nt_game_damage_player(game, 2.0f, 0.0f);
            }
        }
    }
    spawn_weapon_fx(game, NT_FX_LIGHTNING_HIT, last_x, last_y, 0.0f, 0.0f, 0.0f, 10u);
}
