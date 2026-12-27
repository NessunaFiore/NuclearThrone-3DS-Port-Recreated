/* Bullets, shells, slugs and flak. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static void spawn_flak_burst(NtGame *game, float x, float y, uint8_t flak_tier)
{
    /* FlakBullet/Destroy_0.gml: 12 Bullet2 radial; SuperFlakBullet: 2 FlakBullet + 12 Bullet2! */
    unsigned k;
    nt_game_add_freeze(game, flak_tier > 1u ? 100u : 20u); /* (Super)FlakBullet/Destroy_0 */
    for (k = 0; k < 12u; ++k) {
        void *item = NULL;
        NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
        NtGameProjectile *c = (NtGameProjectile *)item;
        float ang, spd;
        if (h.index == UINT16_MAX || !c) break;
        memset(c, 0, sizeof(*c));
        ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
        spd = rng_range(&game->rng, 10.0f, 16.0f);
        c->weapon_id = 5u;
        c->proj_sprite_id = 2u; /* sprBullet2 */
        c->ammo_type = 2u;
        c->damage = 2.0f;
        c->knockback = 2.0f;
        c->bouncing = 1u;
        c->x = x; c->y = y;
        c->vx = cosf(ang) * spd;
        c->vy = -sinf(ang) * spd;
        c->angle_degrees = ang * 180.0f / NT_PI;
        c->visual_scale = 1.0f;
    }
    if (flak_tier >= 2u) {
        for (k = 0; k < 2u; ++k) {
            void *item = NULL;
            NtHandle h = nt_pool_alloc(&game->projectile_pool, &item);
            NtGameProjectile *c = (NtGameProjectile *)item;
            float ang, spd;
            if (h.index == UINT16_MAX || !c) break;
            memset(c, 0, sizeof(*c));
            ang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
            spd = rng_range(&game->rng, 8.0f, 11.0f);
            c->weapon_id = 38u;
            c->proj_sprite_id = 9u; /* sprFlakBullet */
            c->ammo_type = 2u;
            c->damage = 5.0f;
            c->knockback = 6.0f;
            c->flak = 1u;
            c->friction = 0.4f;
            c->angle_degrees = ang * 180.0f / NT_PI;
            c->x = x; c->y = y;
            c->vx = cosf(ang) * spd;
            c->vy = -sinf(ang) * spd;
            c->visual_scale = 1.0f;
        }
    }
}

/* Slug / HyperSlug / HeavySlug (sprSlugBullet, sprHeavySlug). They are not flagged `bouncing`
   because their damage rules differ from the shells, but they rub, bounce and fade like them. */
static bool projectile_is_slug(const NtGameProjectile *p)
{
    return !p->hostile && (p->proj_sprite_id == 7u || p->proj_sprite_id == 8u);
}

static bool shot_flak(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->flak) {
        const float spd = sqrtf(p->vx * p->vx + p->vy * p->vy);
        if (spd <= 1.2f) {
            const float fx = p->x, fy = p->y;
            const uint8_t ft = p->flak;
            release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
            spawn_flak_burst(game, fx, fy, ft);
            return true;
        } else {
            const float reduced = spd > 0.4f ? spd - 0.4f : 0.0f;
            p->vx *= reduced / spd;
            p->vy *= reduced / spd;
        }
    }
    return false;
}

static bool shot_bounce_out(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if ((p->bouncing && !p->bouncer) || p->grenade || projectile_is_slug(p)) {
        float speed = sqrtf(p->vx * p->vx + p->vy * p->vy);
        /* GML built-in friction is applied each simulation frame. */
        if (speed > 0.0f) {
            if (p->grenade && p->age_frames == 6u) {
                /* Grenade/Alarm_1.gml:1-7: friction=0.4 + 4 Smoke! */
                unsigned sk;
                p->friction = 0.4f;
                for (sk = 0; sk < 4u; ++sk) {
                    const float sang = rng_range(&game->rng, 0.0f, 360.0f) * NT_PI / 180.0f;
                    const float sspd = rng_range(&game->rng, 0.2f, 2.0f);
                    spawn_weapon_fx(game, NT_FX_SMOKE, p->x, p->y, cosf(sang) * sspd, -sinf(sang) * sspd, 0.0f, 15u);
                }
            } else if (p->grenade && p->age_frames > 6u) {
                p->friction = 0.4f;
            }
            const float friction = p->grenade || p->friction > 0.0f ?
                p->friction : NT_BULLET2_FRICTION;
            const float reduced = speed > friction ? speed - friction : 0.0f;
            p->vx *= reduced / speed;
            p->vy *= reduced / speed;
            speed = reduced;
        }
        if ((p->bouncing && !p->grenade) || projectile_is_slug(p)) {
            /* Step_0.gml: below speed 6 the fade starts; slugs play 6 frames at 0.4. */
            const bool slug = projectile_is_slug(p);
            if (speed < 6.0f && !p->fading) {
                p->fading = 1u;
                p->fade_progress = 0.0f;
            }
            if (p->fading) {
                p->fade_progress += slug ? 0.4f : nt_projectile_visual_data.bullet2_fade_speed;
                if (p->fade_progress >= (slug ? 6.0f : nt_projectile_visual_data.bullet2_fade_frames)) {
                    /* Bullet2 Other_7 destroys only after spr_fade ends. */
                    release_projectile(game, i, PROJECTILE_DESTROY_LIFETIME);
                    return true;
                }
            }
        }
    }
    return false;
}
