/* Drawing lasers and lightning. Part of main.c: it is included from there and is not compiled on its own. */

static bool draw_zap_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    /* Lightning/Draw_0.gml, LightningSpawn, LightningHit */
    unsigned frame = 0u, count = 0u;
    float cx = 0.5f, xs = NT_WORLD_SCALE, ys = NT_WORLD_SCALE, rot = 0.0f;
    C2D_Sprite sp;
    if (!g_weapon_sheet) return true;
    if (kind == NT_GAME_DRAW_ZAP) {
        size_t pi;
        for (pi = 0; pi < nt_proj_atlas_count; ++pi)
            if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLightning") == 0) {
                frame = nt_proj_atlas_entries[pi].frame;
                count = nt_proj_atlas_entries[pi].count;
                break;
            }
    } else if (kind == NT_GAME_DRAW_ZAP_SPAWN) {
        frame = nt_weapon_fx_atlas.lightning_spawn_frame;
        count = nt_weapon_fx_atlas.lightning_spawn_count;
    } else {
        frame = nt_weapon_fx_atlas.lightning_hit_frame;
        count = nt_weapon_fx_atlas.lightning_hit_count;
    }
    if (!count) return true;
    frame += (unsigned)image_index % count;
    if (frame >= C2D_SpriteSheetCount(g_weapon_sheet)) return true;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, frame);
    if (!sp.image.subtex || !sp.image.subtex->width) return true;
    if (kind == NT_GAME_DRAW_ZAP) {
        /* state = segment length; yscale = (1 + random(1.5)) / 2 */
        cx = 0.0f;
        xs = (float)state * NT_WORLD_SCALE / (float)sp.image.subtex->width;
        ys *= (1.0f + (float)(rand() % 150) * 0.01f) * 0.5f;
        rot = -angle * 0.01745329252f;
    } else if (kind == NT_GAME_DRAW_ZAP_SPAWN) rot = -angle * 0.01745329252f;
    C2D_SpriteSetCenter(&sp, cx, 0.5f);
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, xs, ys);
    C2D_SpriteSetRotation(&sp, rot);
    C2D_DrawSprite(&sp);
    if (kind == NT_GAME_DRAW_ZAP) draw_beam_glow(&sp, 2.0f);
    return true;
    }
    return false;
}

static bool draw_enemy_zap(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    const NtAreaAtlas *atlas = current_atlas();
    C2D_Sprite sp;
    unsigned first = atlas ? atlas->enemy_lightning_frame : 0u, count = atlas ? atlas->enemy_lightning_count : 0u;
    const C2D_SpriteSheet sheet = area_or_loops(&first, &count, NT_LOOPS_LIGHTNING_FRAME, NT_LOOPS_LIGHTNING_COUNT);
    if (!sheet) return true;
    C2D_SpriteFromSheet(&sp, sheet, first + (unsigned)image_index % count);
    if (!sp.image.subtex || !sp.image.subtex->width) return true;
    C2D_SpriteSetCenter(&sp, 0.0f, 0.5f);
    C2D_SpriteSetPos(&sp, sx, sy);
    C2D_SpriteSetScale(&sp, (float)state * NT_WORLD_SCALE / (float)sp.image.subtex->width,
        (1.0f + (float)(rand() % 150) * 0.01f) * 0.5f * NT_WORLD_SCALE);
    C2D_SpriteSetRotation(&sp, -angle * 0.01745329252f);
    C2D_DrawSprite(&sp);
    draw_beam_glow(&sp, 2.0f);
    return true;
    }
    return false;
}

static bool draw_laser_charge(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
    /* LaserCannon: sprPlasmaBall growing from 0.2 by 0.02 a frame. */
    size_t pi;
    for (pi = 0; pi < nt_proj_atlas_count; ++pi)
        if (g_weapon_sheet && strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprPlasmaBall") == 0) {
            C2D_Sprite sp;
            C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_proj_atlas_entries[pi].frame);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, sx, sy);
                C2D_SpriteSetScale(&sp, image_index * NT_WORLD_SCALE, image_index * NT_WORLD_SCALE);
                C2D_DrawSprite(&sp);
            }
            break;
        }
    return true;
    }
    return false;
}

static bool draw_player_laser_beam(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Laser/Create_0.gml:14-15 + Draw_0.gml:4-6: sprLaserStart + sprLaser (1.2x or 1.6x w/ Laser Brain) + sprLaserEnd */
        const float len = image_index * NT_WORLD_SCALE;
        const float rad = angle * 0.01745329252f;
        if (g_weapon_sheet && len > 1.0f) {
            const size_t wcnt = C2D_SpriteSheetCount(g_weapon_sheet);
            size_t pi;
            const NtWeaponAtlasEntry *pe = NULL;
            for (pi = 0; pi < nt_proj_atlas_count; ++pi) {
                if (strcmp(nt_proj_atlas_entries[pi].sprite_symbol, "sprLaser") == 0) {
                    pe = &nt_proj_atlas_entries[pi];
                    break;
                }
            }
            if (pe && pe->count && pe->frame < wcnt) {
                C2D_Sprite beam;
                C2D_SpriteFromSheet(&beam, g_weapon_sheet, pe->frame);
                if (beam.image.subtex && beam.image.subtex->width) {
                    const float lb = nt_game_has_mutation(&g_game, NT_MUT_LASER_BRAIN) ? 0.15f : 0.05f;
                    /* Laser/Step_0.gml: image_yscale 1.2 (1.6) - 0.25 per frame */
                    const float thick = fmaxf(0.1f, 0.25f * (float)state - lb) * NT_WORLD_SCALE;
                    C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&beam, sx, sy);
                    C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                    C2D_SpriteSetRotation(&beam, -rad);
                    C2D_DrawSprite(&beam);
                    draw_beam_glow(&beam, 3.0f);
                }
            }
            if (nt_weapon_fx_atlas.laser_start_count && nt_weapon_fx_atlas.laser_start_frame < wcnt) {
                C2D_Sprite sp;
                unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_start_count;
                if (nt_weapon_fx_atlas.laser_start_frame + f < wcnt) {
                    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_start_frame + f);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx, sy);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&sp, -rad);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
            if (nt_weapon_fx_atlas.laser_end_count && nt_weapon_fx_atlas.laser_end_frame < wcnt) {
                C2D_Sprite sp;
                unsigned f = ((unsigned)(8 - (int)state)) % nt_weapon_fx_atlas.laser_end_count;
                if (nt_weapon_fx_atlas.laser_end_frame + f < wcnt) {
                    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.laser_end_frame + f);
                    if (sp.image.subtex) {
                        C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                        C2D_SpriteSetPos(&sp, sx + cosf(rad) * len, sy - sinf(rad) * len);
                        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                        C2D_SpriteSetRotation(&sp, -rad);
                        C2D_DrawSprite(&sp);
                    }
                }
            }
        }
    }
    return true;
    return false;
}

static bool draw_enemy_laser_beam(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* Laser/Step_0.gml:4-8: sprEnemyLaser stretched along raycast length! */
        const NtAreaAtlas *atlas = current_atlas();
        const float len = image_index * NT_WORLD_SCALE;
        const float cr = angle * 0.01745329252f;
        /* Laser/Draw_0.gml: spr_start at the origin, spr_end at the impact. */
        draw_extra_at(NT_EXTRA_ELASER_START_FRAME, sx, sy, 6.0f, 6.0f);
        draw_extra_at(NT_EXTRA_ELASER_END_FRAME, sx + cosf(cr) * len, sy - sinf(cr) * len,
            8.0f, 8.0f);
        if (atlas && g_sheet && atlas->enemy_laser_count && len > 1.0f) {
            C2D_Sprite beam;
            C2D_SpriteFromSheet(&beam, g_sheet, atlas->enemy_laser_frame);
            if (beam.image.subtex && beam.image.subtex->width) {
                const float thick = fmaxf(0.35f, (float)state * 0.22f) * NT_WORLD_SCALE;
                C2D_SpriteSetCenter(&beam, 0.0f, 0.5f);
                C2D_SpriteSetPos(&beam, sx, sy);
                C2D_SpriteSetScale(&beam, len / (float)beam.image.subtex->width, thick);
                C2D_SpriteSetRotation(&beam, -angle * 0.01745329252f);
                C2D_DrawSprite(&beam);
                draw_beam_glow(&beam, 3.0f);
                return true;
            }
        }
        {
            const float rad = angle * 0.01745329252f;
            const float ex = sx + cosf(rad) * len;
            const float ey = sy - sinf(rad) * len;
            const float w = fmaxf(1.2f, (float)state * 1.1f);
            C2D_DrawLine(sx, sy, C2D_Color32(255, 50, 90, 235),
                ex, ey, C2D_Color32(255, 50, 90, 235), w + 2.0f, 0.46f);
            C2D_DrawLine(sx, sy, C2D_Color32(255, 235, 245, 255),
                ex, ey, C2D_Color32(255, 235, 245, 255), fmaxf(1.0f, w * 0.45f), 0.47f);
        }
        return true;
    }
    return false;
}

static bool draw_enemy_lightning(NtDrawArgs *self)
{
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        /* LightningCrystal/Alarm_2.gml: jagged multi-segment sprLightning chain! */
        const NtAreaAtlas *atlas = current_atlas();
        const float rad = angle * 0.01745329252f;
        const float dx = cosf(rad), dy = -sinf(rad);
        const float px = -dy, py = dx;
        const int segs = 10;
        unsigned first = atlas ? atlas->enemy_lightning_frame : 0u, count = atlas ? atlas->enemy_lightning_count : 0u;
        const C2D_SpriteSheet sheet = area_or_loops(&first, &count, NT_LOOPS_LIGHTNING_FRAME, NT_LOOPS_LIGHTNING_COUNT);
        const float step_len = (image_index * NT_WORLD_SCALE) / (float)segs;
        float cx = sx, cy = sy;
        int s;
        for (s = 1; s <= segs; ++s) {
            const float hash = sinf((float)(s * 37 + (int)state * 13) + angle);
            const float jitter = (s == segs) ? 0.0f : hash * 10.0f;
            const float nx = sx + dx * step_len * (float)s + px * jitter;
            const float ny = sy + dy * step_len * (float)s + py * jitter;
            if (sheet) {
                C2D_Sprite bolt;
                const float seg_d = hypotf(nx - cx, ny - cy);
                const float seg_a = atan2f(ny - cy, nx - cx);
                C2D_SpriteFromSheet(&bolt, sheet, first + (unsigned)(s + (int)state) % count);
                if (bolt.image.subtex && bolt.image.subtex->width) {
                    C2D_SpriteSetCenter(&bolt, 0.0f, 0.5f);
                    C2D_SpriteSetPos(&bolt, cx, cy);
                    C2D_SpriteSetScale(&bolt, seg_d / (float)bolt.image.subtex->width, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&bolt, seg_a);
                    C2D_DrawSprite(&bolt);
                    draw_beam_glow(&bolt, 2.0f);
                }
            } else {
                C2D_DrawLine(cx, cy, C2D_Color32(80, 195, 255, 240),
                    nx, ny, C2D_Color32(80, 195, 255, 240), 3.6f, 0.46f);
                C2D_DrawLine(cx, cy, C2D_Color32(240, 252, 255, 255),
                    nx, ny, C2D_Color32(240, 252, 255, 255), 1.6f, 0.47f);
            }
            cx = nx; cy = ny;
        }
        return true;
    }
    return false;
}
