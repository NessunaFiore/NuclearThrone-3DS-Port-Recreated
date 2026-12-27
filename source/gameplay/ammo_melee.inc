/* Slashes and shanks. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

/* mskSlash (origin 16,24; 64x48) or the sprShank mask, rotated with the swing. The port
   keeps the projectile at the sprite centre, so step back to the GML origin first. */
static bool slash_overlaps(const NtGameProjectile *p, float x, float y,
    float left, float right, float top, float bottom)
{
    const bool shank = p->special_kind == NT_SHOT_SHANK;
    const bool far = p->special_kind == NT_SHOT_LIGHTNING_SLASH || p->special_kind == NT_SHOT_ENERGY_HAMMER ||
        (p->proj_sprite_id < NT_PROJ_SPRITE_COUNT &&
         strcmp(nt_proj_sprite_names[p->proj_sprite_id], "sprEnergySlash") == 0);
    const bool mega = p->proj_sprite_id > 0u && p->proj_sprite_id <= NT_PROJ_SPRITE_COUNT &&
        strcmp(nt_proj_sprite_names[p->proj_sprite_id - 1u], "sprMegaSlash") == 0;
    const float centre = shank ? 21.0f : (mega ? 36.0f : (far ? 32.0f : 24.0f));
    /* mskMegaSlash is 96x72 with origin (24,36). */
    const float u0 = shank ? 6.0f : (mega ? -24.0f : -16.0f), u1 = shank ? 36.0f : (mega ? 72.0f : 48.0f);
    const float half = shank ? 5.0f : (mega ? 36.0f : 24.0f);
    const float rad = p->angle_degrees * NT_PI / 180.0f;
    const float c = cosf(rad), s = -sinf(rad);
    const float dx = x + (right - left) * 0.5f - (p->x - c * centre);
    const float dy = y + (bottom - top) * 0.5f - (p->y - s * centre);
    const float u = dx * c + dy * s, v = dy * c - dx * s;
    const float r = (left + right + top + bottom) * 0.25f;
    return u >= u0 - r && u <= u1 + r && v >= -half - r && v <= half + r;
}

static bool shot_slash(NtShot *self)
{
    NtGame *game = self->game;
    NtGameProjectile *p = self->p;
    size_t i = self->i;
    if (p->slash) {
        /* Slash/Create_0.gml:6 friction = 0.1; Slash/Collision_projectile deflects bullets. */
        const float spd = hypotf(p->vx, p->vy);
        if (spd > 0.1f) {
            p->vx *= (spd - 0.1f) / spd;
            p->vy *= (spd - 0.1f) / spd;
        } else {
            p->vx = p->vy = 0.0f;
        }
        if (!p->hostile) {
            /* objects/Slash/Collision_projectile.gml:1-25:
               typ==0 (laser/slash/area_effect) -> unaffected;
               typ==2 (FiredMaggot=6, CarThrow=17) -> destroyed;
               Grenade (even player's own!) -> batted forward at speed 12;
               typ==1 (other hostile bullets/orbs/rockets/flak/nades) -> deflected keeping exact sprite! */
            size_t j;
            for (j = 0; j < NT_GAME_PROJECTILE_CAPACITY; ++j) {
                NtGameProjectile *other;
                if (j == i || !game->projectile_used[j]) continue;
                other = &game->projectile_storage[j];
                if (other->slash || other->area_effect) continue;
                if (!other->hostile && !other->grenade) continue;
                if (other->hostile == NT_FOE_SHOT_LASER || other->hostile == NT_FOE_SHOT_SLASH || other->hostile == NT_FOE_SHOT_POPO_SLASH ||
                other->hostile == NT_FOE_SHOT_BIG_DOG_MISSILE) continue; /* ScrapBossMissile is an enemy: hit, never deflected */
                if (hypotf(other->x - p->x, other->y - p->y) <= 26.0f) {
                    const float ref_rad = game->aim_degrees * NT_PI / 180.0f;
                    if (other->grenade || other->hostile == NT_FOE_SHOT_POPO_GRENADE ||
                        other->hostile == NT_FOE_SHOT_CAR || other->hostile == NT_FOE_SHOT_RED_CAR) {
                        /* Slash/Collision_projectile.gml: Grenade, PopoNade & CarThrow batted at speed 12! */
                        other->vx = cosf(ref_rad) * 12.0f;
                        other->vy = -sinf(ref_rad) * 12.0f;
                        other->friction = 0.1f;
                        if (other->hostile == NT_FOE_SHOT_POPO_GRENADE) {
                            other->visual_kind = NT_FOE_SHOT_POPO_GRENADE;
                            other->hostile = 0u;
                            other->lifetime_ticks = 60u;
                        } else if (other->hostile == NT_FOE_SHOT_CAR || other->hostile == NT_FOE_SHOT_RED_CAR) {
                            other->visual_kind = NT_FOE_SHOT_CAR;
                            other->hostile = 0u;
                            other->damage = 20.0f;
                        }
                        other->age_frames = 0u;
                        spawn_weapon_fx(game, NT_FX_DEFLECT, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                    } else if (other->hostile == NT_FOE_SHOT_JOCK_ROCKET || other->hostile == NT_FOE_SHOT_POPO_ROCKET || other->hostile == NT_FOE_SHOT_GOLD_ROCKET) {
                        /* JockRocket/Create_0.gml:7 & IDPDRocket/Create_0.gml:6 typ=2 -> destroyed & explodes on melee! */
                        NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
                        if (ex) {
                            memset(ex, 0, sizeof(*ex));
                            ex->x = other->x; ex->y = other->y;
                            ex->life_frames = 23u; ex->bullet_hit = other->hostile == NT_FOE_SHOT_POPO_ROCKET ? NT_FX_POPO_EXPLOSION : NT_FX_EXPLOSION;
                        }
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else if (other->hostile == NT_FOE_SHOT_BIG_GUARDIAN_BULLET) {
                        /* BigGuardianBullet: destroyed by melee before splitting + 50% scrDrop(50,0)! */
                        if (!game->debug_map_active)
                            (void)nt_game_spawn_enemy_drop(game, "Guardian",
                                other->x, other->y, nt_rng_next(&game->rng));
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else if (other->hostile == NT_FOE_SHOT_BULLET2 || other->hostile == NT_FOE_SHOT_HORROR_BULLET || other->hostile == NT_FOE_SHOT_MAGGOT ||
                        other->hostile == NT_FOE_SHOT_GUARDIAN_BULLET || other->hostile == NT_FOE_SHOT_THRONE2_BULLET || other->hostile == NT_FOE_SHOT_EXPLO_GUARDIAN_BULLET || other->hostile == NT_FOE_SHOT_TRAP_FIRE) {
                        /* typ=2 destructibles: EnemyBullet2 (green), FiredMaggot, GuardianBullet, ExploGuardianBullet, TrapFire. */
                        release_projectile(game, j, PROJECTILE_DESTROY_HIT);
                    } else {
                        /* typ=1 deflectables: keep exact original sprite (visual_kind)! */
                        const float rspd = fmaxf(5.0f, hypotf(other->vx, other->vy) * 1.2f);
                        other->vx = cosf(ref_rad) * rspd;
                        other->vy = -sinf(ref_rad) * rspd;
                        other->visual_kind = other->hostile;
                        other->hostile = 0u;
                        other->damage = other->damage > 0.0f ? other->damage * 2.0f : 6.0f;
                        spawn_weapon_fx(game, NT_FX_DEFLECT, other->x, other->y, 0.0f, 0.0f, game->aim_degrees, 10u);
                    }
                }
            }
        }
    }
    return false;
}
