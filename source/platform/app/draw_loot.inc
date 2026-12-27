/* Drawing pickups, chests and rads. Part of main.c: it is included from there and is not compiled on its own. */

static bool draw_pickup_fade(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->pickup_fade_count) {
            C2D_Sprite fade;
            unsigned frame = (unsigned)floorf(image_index);
            if (frame >= atlas->pickup_fade_count) frame = atlas->pickup_fade_count - 1u;
            C2D_SpriteFromSheet(&fade, g_sheet, atlas->pickup_fade_frame + frame);
            if (fade.image.subtex) {
                C2D_SpriteSetPos(&fade, sx - 8.0f * NT_WORLD_SCALE,
                    sy - 8.0f * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&fade, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fade);
            }
        }
        return true;
    }
    return false;
}

static bool draw_pickup(NtDrawArgs *self)
{
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (name && strcmp(name, "Health") == 0) {
            if (atlas && g_sheet && atlas->pickup_health_count) {
                C2D_Sprite pickup;
                unsigned frame = atlas->pickup_health_count ?
                    (unsigned)floorf(image_index) % atlas->pickup_health_count : 0u;
                C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_health_frame + frame);
                if (pickup.image.subtex) {
                    C2D_SpriteSetPos(&pickup, sx - atlas->pickup_health_origin_x,
                        sy - atlas->pickup_health_origin_y);
                    C2D_DrawSprite(&pickup);
                    return true;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(90, 235, 125, 255));
            return true;
        }
        if (name && strcmp(name, "CursedAmmo") == 0) {
            draw_extra_at(NT_EXTRA_CURSED_AMMO_FRAME +
                (unsigned)image_index % NT_EXTRA_CURSED_AMMO_COUNT, sx, sy, 5.0f, 5.0f);
            return true;
        }
        if (name && strcmp(name, "Ammo") == 0) {
            if (atlas && g_sheet && atlas->pickup_ammo_count) {
                C2D_Sprite pickup;
                unsigned frame = atlas->pickup_ammo_count ?
                    (unsigned)floorf(image_index) % atlas->pickup_ammo_count : 0u;
                C2D_SpriteFromSheet(&pickup, g_sheet, atlas->pickup_ammo_frame + frame);
                if (pickup.image.subtex) {
                    C2D_SpriteSetPos(&pickup, sx - atlas->pickup_ammo_origin_x,
                        sy - atlas->pickup_ammo_origin_y);
                    C2D_DrawSprite(&pickup);
                    return true;
                }
            }
            C2D_DrawCircleSolid(sx, sy, 0.2f, 6.0f, C2D_Color32(255, 210, 70, 255));
            return true;
        }
        {
            const NtWeaponAtlasEntry *wentry = name ? nt_weapon_atlas_find_sprite(name) : NULL;
            if (g_weapon_sheet && wentry && wentry->count &&
                wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
                C2D_Sprite gun;
                const unsigned anim = (unsigned)floorf(image_index) % wentry->count;
                C2D_SpriteFromSheet(&gun, g_weapon_sheet, wentry->frame + anim);
                if (gun.image.subtex) {
                    C2D_SpriteSetCenter(&gun,
                        gun.image.subtex->width ? (float)wentry->origin_x / gun.image.subtex->width : 0.5f,
                        gun.image.subtex->height ? (float)wentry->origin_y / gun.image.subtex->height : 0.5f);
                    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                    /* WepPickup/Draw_0.gml:12-17: 1px white outline during glint while ammo==true */
                    if (state == NT_GAME_STATE_FIRE && image_index > 1.0f && wentry->count > 1u) {
                        C2D_Sprite out_sp;
                        C2D_ImageTint wt;
                        C2D_SpriteFromSheet(&out_sp, g_weapon_sheet, wentry->frame + 1u);
                        if (out_sp.image.subtex) {
                            C2D_SpriteSetCenter(&out_sp,
                                out_sp.image.subtex->width ? (float)wentry->origin_x / out_sp.image.subtex->width : 0.5f,
                                out_sp.image.subtex->height ? (float)wentry->origin_y / out_sp.image.subtex->height : 0.5f);
                            C2D_SpriteSetScale(&out_sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                            C2D_SpriteSetRotation(&out_sp, -angle * 0.01745329252f);
                            C2D_PlainImageTint(&wt, C2D_Color32(255, 255, 255, 255), 1.0f);
                            C2D_SpriteSetPos(&out_sp, sx - 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx + 1.0f, sy); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx, sy - 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                            C2D_SpriteSetPos(&out_sp, sx, sy + 1.0f); C2D_DrawSpriteTinted(&out_sp, &wt);
                        }
                    }
                    C2D_SpriteSetPos(&gun, sx, sy);
                    C2D_DrawSprite(&gun);
                    return true;
                }
            }
        }
        {
            unsigned frame = atlas ? atlas->revolver_frame : 0u;
            unsigned count = atlas ? atlas->revolver_count : 0u;
            int16_t ox = atlas ? atlas->revolver_origin_x : 0;
            int16_t oy = atlas ? atlas->revolver_origin_y : 0;
            if (atlas && name) {
                if (strcmp(name, "sprMachinegun") == 0) { frame = atlas->machinegun_frame; count = atlas->machinegun_count; ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y; }
                else if (strcmp(name, "sprShotgun") == 0) { frame = atlas->shotgun_frame; count = atlas->shotgun_count; ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y; }
                else if (strcmp(name, "sprCrossbow") == 0) { frame = atlas->crossbow_frame; count = atlas->crossbow_count; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y; }
                else if (strcmp(name, "sprNader") == 0) { frame = atlas->grenade_launcher_frame; count = atlas->grenade_launcher_count; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y; }
                else if (strcmp(name, "sprPlasmaGun") == 0) { frame = atlas->plasma_gun_frame; count = atlas->plasma_gun_count; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y; }
                else if (strcmp(name, "sprShovel") == 0) { frame = atlas->shovel_frame; count = atlas->shovel_count; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y; }
            }
            if (atlas && g_sheet && count) {
                C2D_Sprite gun;
                const unsigned anim = (unsigned)floorf(image_index) % count;
                C2D_SpriteFromSheet(&gun, g_sheet, frame + anim);
                if (gun.image.subtex) {
                    C2D_SpriteSetCenter(&gun,
                        gun.image.subtex->width ? (float)ox / gun.image.subtex->width : 0.5f,
                        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
                    C2D_SpriteSetPos(&gun, sx, sy);
                    C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, NT_WORLD_SCALE);
                    C2D_SpriteSetRotation(&gun, -angle * 0.01745329252f);
                    C2D_DrawSprite(&gun);
                    return true;
                }
            }
        }
        C2D_DrawCircleSolid(sx, sy, 0.2f, 7.0f, C2D_Color32(255, 220, 120, 255));
    }
    return true;
    return false;
}

static bool draw_chest(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int16_t ox = 8, oy = 8;
        if (name && strcmp(name, "RogueChest") == 0 && g_char_sheet &&
            nt_ability_atlas.rogue_chest_count &&
            nt_ability_atlas.rogue_chest_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_char_sheet,
                nt_ability_atlas.rogue_chest_frame +
                ((unsigned)floorf(image_index) % nt_ability_atlas.rogue_chest_count));
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "IDPDChest") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_IDPD_CHEST_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GiantAmmoChest") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_GIANT_AMMO_CHEST_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GoldChest") == 0 && g_weapon_sheet &&
            nt_weapon_fx_atlas.gold_chest_count &&
            nt_weapon_fx_atlas.gold_chest_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_weapon_sheet,
                nt_weapon_fx_atlas.gold_chest_frame +
                ((unsigned)floorf(image_index) % nt_weapon_fx_atlas.gold_chest_count));
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChest") == 0 && current_area_id() == 101) {
            if (strcmp(name, "WeaponChest") == 0) { /* WeaponChest/Create_0.gml */
                draw_extra_at(NT_EXTRA_CLAM_CHEST_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_CLAM_CHEST_COUNT,
                    sx, sy, 16.0f, 16.0f);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChest") == 0 && g_game.player_race_id == NT_RACE_STEROIDS &&
            nt_game_has_ultra(&g_game, NT_RACE_STEROIDS, 1u)) {
            if (strcmp(name, "WeaponChest") == 0) { /* WeaponChest/Create_0.gml */
                draw_extra_at(NT_EXTRA_ULTRA_CHEST_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_ULTRA_CHEST_COUNT,
                    sx, sy, 12.0f, 12.0f);
                return true;
            }
        }
        if (atlas && name) {
            if (strcmp(name, "WeaponChest") == 0) { frame = atlas->chest_weapon_frame; count = atlas->chest_weapon_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
            else if (strcmp(name, "BigWeaponChest") == 0) { frame = atlas->chest_weapon_big_frame; count = atlas->chest_weapon_big_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
            else if (strcmp(name, "CursedChest") == 0) { frame = atlas->chest_cursed_frame; count = atlas->chest_cursed_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
            else if (strcmp(name, "CursedBigChest") == 0) { frame = atlas->chest_cursed_big_frame; count = atlas->chest_cursed_big_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
            else if (strcmp(name, "AmmoChest") == 0) { frame = atlas->chest_ammo_frame; count = atlas->chest_ammo_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
            else if (strcmp(name, "AmmoChestMystery") == 0) { frame = atlas->chest_ammo_mystery_frame; count = atlas->chest_ammo_mystery_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
            else if (strcmp(name, "HealthChest") == 0) { frame = atlas->chest_health_frame; count = atlas->chest_health_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
            else if (strcmp(name, "GiantWeaponChest") == 0) { frame = atlas->chest_giant_weapon_frame; count = atlas->chest_giant_weapon_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
        }
        if (atlas && g_sheet && count) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_sheet, frame + ((unsigned)floorf(image_index) % count));
            if (chest.image.subtex) {
                C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                    sy - oy * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
            name && strstr(name, "Weapon") ? C2D_Color32(185, 130, 65, 255) :
            (name && strstr(name, "Ammo") ? C2D_Color32(210, 185, 70, 255) :
                C2D_Color32(190, 70, 80, 255)));
    }
    return true;
    return false;
}

static bool draw_chest_open(NtDrawArgs *self)
{
    const char *name = self->name;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        unsigned frame = 0u, count = 0u;
        int16_t ox = 8, oy = 8;
        if (name && strcmp(name, "RogueChestOpen") == 0 && g_char_sheet &&
            nt_ability_atlas.rogue_chest_open_count &&
            nt_ability_atlas.rogue_chest_open_frame < C2D_SpriteSheetCount(g_char_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_char_sheet, nt_ability_atlas.rogue_chest_open_frame);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "IDPDChestOpen") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_IDPD_CHEST_OPEN_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GiantAmmoChestOpen") == 0 && extra_sheet()) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, extra_sheet(), NT_EXTRA_GIANT_AMMO_CHEST_OPEN_FRAME);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "GoldChestOpen") == 0 && g_weapon_sheet &&
            nt_weapon_fx_atlas.gold_chest_open_count &&
            nt_weapon_fx_atlas.gold_chest_open_frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_weapon_sheet, nt_weapon_fx_atlas.gold_chest_open_frame);
            if (chest.image.subtex) {
                C2D_SpriteSetCenter(&chest, 0.5f, 0.5f);
                C2D_SpriteSetPos(&chest, sx, sy);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        if (name && strcmp(name, "WeaponChestOpen") == 0 && current_area_id() == 101) {
            draw_extra_at(NT_EXTRA_CLAM_CHEST_OPEN_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_CLAM_CHEST_OPEN_COUNT,
                sx, sy, 16.0f, 16.0f);
            return true;
        }
        if (name && strcmp(name, "WeaponChestOpen") == 0 && g_game.player_race_id == NT_RACE_STEROIDS &&
            nt_game_has_ultra(&g_game, NT_RACE_STEROIDS, 1u)) {
            draw_extra_at(NT_EXTRA_ULTRA_CHEST_OPEN_FRAME + (unsigned)floorf(image_index) % NT_EXTRA_ULTRA_CHEST_OPEN_COUNT,
                sx, sy, 12.0f, 12.0f);
            return true;
        }
        if (atlas && name) {
            if (strcmp(name, "WeaponChestOpen") == 0) { frame = atlas->chest_weapon_open_frame; count = atlas->chest_weapon_open_count; ox = atlas->chest_weapon_origin_x; oy = atlas->chest_weapon_origin_y; }
            else if (strcmp(name, "BigWeaponChestOpen") == 0) { frame = atlas->chest_weapon_big_open_frame; count = atlas->chest_weapon_big_open_count; ox = atlas->chest_weapon_big_origin_x; oy = atlas->chest_weapon_big_origin_y; }
            else if (strcmp(name, "CursedChestOpen") == 0) { frame = atlas->chest_cursed_open_frame; count = atlas->chest_cursed_open_count; ox = atlas->chest_cursed_origin_x; oy = atlas->chest_cursed_origin_y; }
            else if (strcmp(name, "CursedBigChestOpen") == 0) { frame = atlas->chest_cursed_big_open_frame; count = atlas->chest_cursed_big_open_count; ox = atlas->chest_cursed_big_origin_x; oy = atlas->chest_cursed_big_origin_y; }
            else if (strcmp(name, "AmmoChestOpen") == 0) { frame = atlas->chest_ammo_open_frame; count = atlas->chest_ammo_open_count; ox = atlas->chest_ammo_origin_x; oy = atlas->chest_ammo_origin_y; }
            else if (strcmp(name, "AmmoChestMysteryOpen") == 0) { frame = atlas->chest_ammo_mystery_open_frame; count = atlas->chest_ammo_mystery_open_count; ox = atlas->chest_ammo_mystery_origin_x; oy = atlas->chest_ammo_mystery_origin_y; }
            else if (strcmp(name, "HealthChestOpen") == 0) { frame = atlas->chest_health_open_frame; count = atlas->chest_health_open_count; ox = atlas->chest_health_origin_x; oy = atlas->chest_health_origin_y; }
            else if (strcmp(name, "GiantWeaponChestOpen") == 0) { frame = atlas->chest_giant_weapon_open_frame; count = atlas->chest_giant_weapon_open_count; ox = atlas->chest_giant_weapon_origin_x; oy = atlas->chest_giant_weapon_origin_y; }
        }
        if (atlas && g_sheet && count) {
            C2D_Sprite chest;
            C2D_SpriteFromSheet(&chest, g_sheet,
                frame + ((unsigned)floorf(image_index) < count ? (unsigned)floorf(image_index) : count - 1u));
            if (chest.image.subtex) {
                C2D_SpriteSetPos(&chest, sx - ox * NT_WORLD_SCALE,
                    sy - oy * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&chest, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&chest);
                return true;
            }
        }
        C2D_DrawRectSolid(sx - 8.0f, sy - 6.0f, 0.2f, 16.0f, 12.0f,
            C2D_Color32(235, 210, 150, 220));
    }
    return true;
    return false;
}

static bool draw_chest_fx_open(NtDrawArgs *self)
{
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    {
        const NtAreaAtlas *atlas = current_atlas();
        if (atlas && g_sheet && atlas->chest_fx_open_count) {
            C2D_Sprite fx;
            unsigned f = (unsigned)floorf(image_index);
            if (f >= atlas->chest_fx_open_count) f = atlas->chest_fx_open_count - 1u;
            C2D_SpriteFromSheet(&fx, g_sheet, atlas->chest_fx_open_frame + f);
            if (fx.image.subtex) {
                C2D_SpriteSetPos(&fx, sx - atlas->chest_fx_open_origin_x * NT_WORLD_SCALE,
                    sy - atlas->chest_fx_open_origin_y * NT_WORLD_SCALE);
                C2D_SpriteSetScale(&fx, NT_WORLD_SCALE, NT_WORLD_SCALE);
                C2D_DrawSprite(&fx);
                return true;
            }
        }
    }
    return true;
    return false;
}

static bool draw_rad_group(NtDrawArgs *self)
{
    NtGameDrawKind kind = self->kind;
    const char *name = self->name;
    NtGameDrawState state = self->state;
    float angle = self->angle;
    float image_index = self->image_index;
    float sx = self->sx;
    float sy = self->sy;
    if (g_mutation_sheet) {
        unsigned base = 0u, count = 0u;
        if (kind == NT_GAME_DRAW_RAD) { base = nt_mutation_atlas.rad_frame; count = nt_mutation_atlas.rad_count; }
        else if (kind == NT_GAME_DRAW_BIG_RAD) { base = nt_mutation_atlas.big_rad_frame; count = nt_mutation_atlas.big_rad_count; }
        else if (kind == NT_GAME_DRAW_LEVEL_UP) { base = nt_mutation_atlas.level_up_frame; count = nt_mutation_atlas.level_up_count; }
        else if (kind == NT_GAME_DRAW_RAD_EAT) {
            const bool big = name && strcmp(name, "BigRadEat") == 0;
            const bool plut = (state == NT_GAME_STATE_FIRE);
            if (big && plut) { base = nt_mutation_atlas.eat_big_rad_plut_frame; count = nt_mutation_atlas.eat_big_rad_plut_count; }
            else if (big) { base = nt_mutation_atlas.eat_big_rad_frame; count = nt_mutation_atlas.eat_big_rad_count; }
            else if (plut) { base = nt_mutation_atlas.eat_rad_plut_frame; count = nt_mutation_atlas.eat_rad_plut_count; }
            else { base = nt_mutation_atlas.eat_rad_frame; count = nt_mutation_atlas.eat_rad_count; }
        }
        if (count && base < C2D_SpriteSheetCount(g_mutation_sheet)) {
            C2D_Sprite sp;
            unsigned frame = (unsigned)floorf(image_index);
            if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD) frame %= count;
            else if (frame >= count) frame = count - 1u;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + frame);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, sx, sy);
                C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
                if (kind == NT_GAME_DRAW_RAD || kind == NT_GAME_DRAW_BIG_RAD)
                    C2D_SpriteSetRotationDegrees(&sp, -angle);
                C2D_DrawSprite(&sp);
            }
        }
    }
    return true;
    return false;
}
