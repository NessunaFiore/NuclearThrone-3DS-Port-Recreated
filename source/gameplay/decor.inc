/* Shells, smoke, dust and every other short effect of the decor ring. Part of nt_gameplay.c: it is included from there and is not compiled on its own. */

static bool inside_shield(const NtGame *game, float x, float y)
{
    size_t i;
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) {
        const NtGameEnemy *e = &game->enemy_storage[i];
        const NtEntity *body;
        if (!game->enemy_used[i] || !e->active || e->dead || !shield_is_up(e)) continue;
        body = nt_entity_get_const(&game->entities, e->entity);
        if (body && hypotf(body->x - x, body->y - y) <= 24.0f) return true;
    }
    return false;
}

static bool step_toxic_gas(NtGame *game, NtGameShell *shell)
{
    if (shell->bullet_hit == NT_FX_TOXIC_GAS) {
        /* ToxicGas/Create_0.gml:8,20-22: drifts with friction 0.01, intangible first 10 ticks,
           then deals 1 dmg every 10 ticks to player & non-toxic-immune enemies. */
        shell->x += shell->vx; shell->y += shell->vy;
        shell->vx *= 0.98f; shell->vy *= 0.98f;
        if (inside_shield(game, shell->x, shell->y)) { /* PopoShield/Collision_projectile.gml */
            shell->age_frames = shell->life_frames; /* gone */
            return true;
        }
        if (shell->age_frames >= 10u && (shell->age_frames % 10u) == 0u) {
            size_t ei;
            if (!game->debug_map_active)
                (void)hazard_hurt(game, shell->x, shell->y, 14.0f, 1.0f, 0.0f, NT_HAZARD_FROG, "ToxicGas");
            for (ei = 0; ei < NT_GAME_ENEMY_CAPACITY; ++ei) {
                NtGameEnemy *en = &game->enemy_storage[ei];
                NtEntity *et;
                if (!game->enemy_used[ei] || !en->active || en->dead || !en->source) continue;
                et = nt_entity_get(&game->entities, en->entity);
                if (!et) continue;
                if (strcmp(en->source->name, "Exploder") == 0) {
                    /* Exploder/Collision_ToxicGas.gml:18-19: transforms into SuperFrog! */
                    if (hypotf(et->x - shell->x, et->y - shell->y) <= 16.0f) {
                        const NtEnemyData *sf = enemy_data_named("SuperFrog");
                        if (sf) {
                            en->source = sf;
                            et->hp = (int16_t)sf->max_hp;
                            en->max_hp = sf->max_hp;
                            en->melee_damage = sf->melee_damage;
                            en->rage = 0u;
                            en->alarm_ticks = 20u;
                            en->alarm2_ticks = 3u;
                        }
                    }
                    continue;
                }
                if (strcmp(en->source->name, "SuperFrog") == 0 ||
                    strcmp(en->source->name, "FrogEgg") == 0 ||
                    strcmp(en->source->name, "ToxicBarrel") == 0) continue;
                if (hypotf(et->x - shell->x, et->y - shell->y) <= 14.0f)
                    (void)nt_game_damage_enemy(game, en->entity, 1.0f, 0.0f, 0.0f);
            }
            for (ei = 0u; ei < NT_GAME_BOSS_CAPACITY; ++ei) /* the Frog Queen is the only immune one */
                if (boss_is_foe(game, ei) && game->boss_storage[ei].boss_id != NT_BOSS_FROG_QUEEN &&
                    boss_point_in_hitbox(&game->boss_storage[ei], shell->x, shell->y, 6.0f))
                    (void)nt_game_damage_boss(game, ei, 1.0f);
        }
        shell->age_frames++;
        return true;
    }
    return false;
}

static void burst_snow_tank(NtGame *game, NtGameShell *shell)
{
    if ((shell->bullet_hit == NT_FX_SNOW_TANK_DEATH || shell->bullet_hit == NT_FX_GOLD_SNOW_TANK_DEATH) &&
        shell->age_frames + 1u == shell->life_frames) {
        /* SnowTankExplode/Alarm_1.gml:1-15: 3x Explosion (+terrain destroy) + SnowTank/GoldTank Corpse! */
        const char *tname = (shell->bullet_hit == NT_FX_GOLD_SNOW_TANK_DEATH) ? "GoldSnowTank" : "SnowTank";
        const NtEnemyData *td = enemy_data_named(tname);
        NtGameCorpse *corpse = (NtGameCorpse *)nt_ring_push(&game->corpse_ring);
        int k;
        if (corpse) corpse->still = 0u;
        nt_game_spawn_explosion(game, shell->x, shell->y, 34.0f, 10.0f, 0u);
        for (k = 0; k < 2; ++k) {
            NtGameShell *ex = (NtGameShell *)nt_ring_push(&game->decor_ring);
            if (ex) {
                memset(ex, 0, sizeof(*ex));
                ex->x = shell->x + rng_range(&game->rng, -4.0f, 4.0f);
                ex->y = shell->y + rng_range(&game->rng, -4.0f, 4.0f);
                ex->life_frames = 23u;
                ex->bullet_hit = NT_FX_EXPLOSION;
            }
        }
        if (corpse) {
            memset(corpse, 0, sizeof(*corpse));
            corpse->x = shell->x; corpse->y = shell->y;
            corpse->name = tname;
            corpse->frame_count = td ? td->dead_frame_count : 6u;
            corpse->active = 1u;
        }
    }
}

static void update_decor(NtGame *game)
{
    size_t i;
    for (i = 0u; i < NT_GAME_BLUE_FLAME_CAPACITY; ++i)
        if (game->blue_flames[i].age < game->blue_flames[i].life) ++game->blue_flames[i].age;
    for (i = 0; i < NT_GAME_DECOR_CAPACITY; ++i) {
        NtGameShell *shell;
        float speed, next_speed;
        shell = &game->decor_storage[i];
        if (!shell->life_frames || shell->age_frames >= shell->life_frames) continue;
        if (shell->bullet_hit == NT_FX_BOLT_STICK) {
            /* BoltStick/Step_0.gml: rides its target, 16 px behind, and goes when the target does. */
            const size_t at = (size_t)shell->vx;
            const NtEntity *target = at < NT_GAME_ENEMY_CAPACITY && game->enemy_used[at] &&
                game->enemy_generations[at] == (uint16_t)shell->vy && !game->enemy_storage[at].dead ?
                nt_entity_get_const(&game->entities, game->enemy_storage[at].entity) : NULL;
            if (!target || target->hp <= 0) { shell->life_frames = 0u; continue; }
            shell->x = target->x - cosf(shell->rotation * NT_PI / 180.0f) * 16.0f;
            shell->y = target->y + sinf(shell->rotation * NT_PI / 180.0f) * 16.0f;
            continue;
        }
        /* Shells that are an explosion of their own (barrels...); a blast's shell already hurts. */
        if (shell->bullet_hit == NT_FX_EXPLOSION && blast_mask_live(shell->age_frames) && !blast_owns_shell(game, i)) {
            size_t enemy_index;
            /* Boiling Veins (scr_hit.gml:174,192): immune to explosions/fire when hp <= 4! */
            (void)hazard_hurt(game, shell->x, shell->y, 32.0f, 5.0f, NAN, NT_HAZARD_BOILING_VEINS, "Explosion");
            for (enemy_index = 0; enemy_index < NT_GAME_ENEMY_CAPACITY; ++enemy_index) {
                NtGameEnemy *enemy = &game->enemy_storage[enemy_index];
                NtEntity *target;
                if (!game->enemy_used[enemy_index] || !enemy->active || enemy->dead) continue;
                target = nt_entity_get(&game->entities, enemy->entity);
                if (target && hypotf(target->x - shell->x, target->y - shell->y) <= 32.0f) {
                    const float angle = atan2f(-(target->y - shell->y), target->x - shell->x) * 180.0f / NT_PI;
                    (void)nt_game_damage_enemy(game, enemy->entity, 5.0f, 6.0f, angle);
                }
            }
        }
        if (shell->bullet_hit == NT_FX_TOXIC_GAS && (shell->age_frames % 10u) == 0u) {
            /* FrogQueen/Collision_ToxicGas.gml:4-11: ToxicGas HEALS Mom (+1 HP) instead of hurting! */
            size_t bi;
            for (bi = 0u; bi < NT_GAME_BOSS_CAPACITY; ++bi) {
                NtGameBoss *bs = &game->boss_storage[bi];
                if (!game->boss_used[bi] || !bs->active || bs->dead || bs->boss_id != NT_BOSS_FROG_QUEEN) continue;
                if (bs->hp < bs->max_hp && boss_point_in_hitbox(bs, shell->x, shell->y, 12.0f)) {
                    NtGameShell *heal = (NtGameShell *)nt_ring_push(&game->decor_ring);
                    ++bs->hp;
                    shell->age_frames = shell->life_frames;
                    if (heal) { /* AnimParticle sprFrogHeal above her head */
                        memset(heal, 0, sizeof(*heal));
                        heal->x = bs->x; heal->y = bs->y - 32.0f;
                        heal->life_frames = 12u;
                        heal->bullet_hit = NT_FX_FROG_HEAL;
                    }
                    break;
                }
            }
        }
        if (shell->bullet_hit == NT_FX_POPO_EXPLOSION && shell->age_frames == 0u) {
            /* PopoExplosion/Create_0.gml:23: blue IDPD explosion, damage = 8! */
            size_t enemy_index;
            if (!game->debug_map_active)
                (void)hazard_hurt(game, shell->x, shell->y, 32.0f, 8.0f, NAN, 0u, "PopoExplosion");
            for (enemy_index = 0; enemy_index < NT_GAME_ENEMY_CAPACITY; ++enemy_index) {
                NtGameEnemy *enemy = &game->enemy_storage[enemy_index];
                NtEntity *target;
                if (!game->enemy_used[enemy_index] || !enemy->active || enemy->dead) continue;
                target = nt_entity_get(&game->entities, enemy->entity);
                if (target && hypotf(target->x - shell->x, target->y - shell->y) <= 32.0f) {
                    const float angle = atan2f(-(target->y - shell->y), target->x - shell->x) * 180.0f / NT_PI;
                    (void)nt_game_damage_enemy(game, enemy->entity, 8.0f, 6.0f, angle);
                }
            }
        }
        if (shell->bullet_hit == NT_FX_IMPACT) { /* impact sprite: vx holds its variant */
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit >= NT_FX_HEAL && shell->bullet_hit <= NT_FX_THROW_HIT) { /* HealFX, LaserCharge, ThrowHit */
            shell->x += shell->vx; shell->y += shell->vy; /* HealFX vspeed -2, LaserCharge motion_add */
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit == NT_FX_CURSE) { /* Curse: friction 0.005 */
            shell->x += shell->vx; shell->y += shell->vy;
            shell->vx *= 0.995f; shell->vy *= 0.995f;
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit == NT_FX_OASIS_BUBBLE) { /* Bubble/Create_0: friction 0.02, gravity 0.08 up */
            const float v = hypotf(shell->vx, shell->vy), left = v > 0.02f ? (v - 0.02f) / v : 0.0f;
            shell->vx *= left;
            shell->vy = shell->vy * left - 0.08f;
            shell->x += shell->vx; shell->y += shell->vy;
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit == NT_FX_FISH_BOOST) { /* friction 0.3 */
            const float v = hypotf(shell->vx, shell->vy), left = v > 0.3f ? (v - 0.3f) / v : 0.0f;
            shell->x += shell->vx; shell->y += shell->vy;
            shell->vx *= left; shell->vy *= left;
            shell->age_frames++;
            continue;
        }
        if (step_toxic_gas(game, shell)) continue;
        if (shell->bullet_hit == NT_FX_IDPD_SPAWN && shell->age_frames + 1u == shell->life_frames) {
            /* IDPDSpawn/Alarm_1.gml:10-48: spawns 2 Grunts (50%), 1 Inspector (25%), or 1 Shielder (25%). */
            spawn_idpd_units(game, shell->x, shell->y);
        }
        if (shell->bullet_hit == NT_FX_REVIVE_CIRCLE && shell->age_frames + 1u == shell->life_frames) {
            /* ReviveCircle/Alarm_0.gml:1-16: revive corpse at (x, y) into a Freak! */
            size_t ci;
            for (ci = 0; ci < NT_GAME_CORPSE_CAPACITY; ++ci) {
                if (game->corpse_storage[ci].active &&
                    hypotf(game->corpse_storage[ci].x - shell->x,
                           game->corpse_storage[ci].y - shell->y) <= 24.0f) {
                    game->corpse_storage[ci].active = 0u;
                    break;
                }
            }
            if (game->enemy_pool.live < (game->debug_map_active ? 8u : 48u)) {
                (void)spawn_enemy_with_flags(game, "Freak", shell->x, shell->y,
                    nt_rng_next(&game->rng), NT_SPAWN_FLAG_NO_KILL_CREDIT);
            }
        }
        burst_snow_tank(game, shell);
        if (shell->bullet_hit == NT_FX_FEATHER || shell->bullet_hit == NT_FX_LEAF) { /* Feather/Step_0.gml */
            const float v = sqrtf(shell->vx * shell->vx + shell->vy * shell->vy);
            if (shell->age_frames < 55u) { /* fall = 40 + random(30) */
                shell->rotation += (i & 1u) ? 2.0f : -2.0f;
                shell->x += shell->vx + 0.35f * sinf((float)(55u - shell->age_frames) / 7.0f);
                shell->y += shell->vy + 0.3f;
                if (v > 0.2f) { shell->vx *= 0.9f; shell->vy *= 0.9f; }
                else shell->vx = shell->vy = 0.0f;
            }
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit == NT_FX_SHOT_SHELL) { /* Shell: friction 0.2 */
            const float v = sqrtf(shell->vx * shell->vx + shell->vy * shell->vy);
            shell->x += shell->vx; shell->y += shell->vy;
            if (v > 0.2f) { shell->vx *= (v - 0.2f) / v; shell->vy *= (v - 0.2f) / v; }
            else shell->vx = shell->vy = 0.0f;
            shell->age_frames++;
            continue;
        }
        if (shell->bullet_hit) {
            shell->age_frames++;
            continue;
        }
        shell->x += shell->vx; shell->y += shell->vy;
        speed = sqrtf(shell->vx * shell->vx + shell->vy * shell->vy);
        next_speed = speed > nt_decor_data.shell_friction
            ? speed - nt_decor_data.shell_friction : 0.0f;
        if (speed > 0.0f) {
            shell->vx *= next_speed / speed;
            shell->vy *= next_speed / speed;
        }
        shell->age_frames++;
    }
}
