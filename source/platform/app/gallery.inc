/* Debug rooms, gallery and custom sprite drawing.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

static const char *weapon_room_label(uint8_t room, bool english)
{
    static const char *const es[5] = {
        "SALA 1/5: BALAS",
        "SALA 2/5: CARTUCHOS Y VIROTES",
        "SALA 3/5: EXPLOSIVOS",
        "SALA 4/5: ENERGIA Y MELEE",
        "SALA 5/5: ARMAS DORADAS"
    };
    static const char *const en[5] = {
        "ROOM 1/5: BULLETS",
        "ROOM 2/5: SHELLS & BOLTS",
        "ROOM 3/5: EXPLOSIVES",
        "ROOM 4/5: ENERGY & MELEE",
        "ROOM 5/5: GOLDEN WEAPONS"
    };
    return english ? en[room % 5u] : es[room % 5u];
}

static const char *weapon_class_label(uint8_t cls, bool english)
{
    static const char *const es[6] = {
        "CUERPO A CUERPO", "BALAS", "CARTUCHOS", "VIROTES", "EXPLOSIVOS", "ENERGIA"
    };
    static const char *const en[6] = {
        "MELEE", "BULLETS", "SHELLS", "BOLTS", "EXPLOSIVES", "ENERGY"
    };
    return english ? en[cls % 6u] : es[cls % 6u];
}

static bool draw_enemy_sprite(const char *name, NtGameDrawState state,
    float sx, float sy, float angle, float image_index)
{
    C2D_SpriteSheet sheet = g_sheet;
    const NtEnemyAtlasSprite *entry = nt_area_enemy_sprite_find(current_area_id(), name);
    unsigned frame = 0, count = 0;
    int origin_x = 0, origin_y = 0;
    C2D_Sprite sprite;
    if (!entry) entry = nt_area_mimic_sprite_find(current_area_id(), name);
    if (!entry && name && strcmp(name, "SpookyBandit") == 0) {
        static const NtEnemyAtlasSprite spooky = NT_EXTRA_SPOOKY_BANDIT_INIT;
        entry = &spooky;
        sheet = extra_sheet();
    }
    if (!entry && name) { /* IDPD outside their home areas */
        static const NtEnemyAtlasSprite loops[NT_LOOPS_ENEMY_COUNT] = NT_LOOPS_ENEMIES_INIT;
        size_t li;
        for (li = 0u; li < NT_LOOPS_ENEMY_COUNT; ++li)
            if (strcmp(loops[li].name, name) == 0) { entry = &loops[li]; sheet = loops_sheet(); break; }
    }
    if (!entry && name) {
        /* Universal cross-area enemy sprite fallback (e.g. Cocoon->Gator, SnowBotRedCar, Loop spawns):
           load primary area's atlas into the 2-slot cache so NO enemy ever draws as a circle! */
        if (strcmp(name, "SnowBotRedCar") == 0) {
            entry = nt_area_enemy_sprite_find(3, name);
            if (entry) sheet = get_fallback_enemy_sheet(3);
        } else {
            size_t ei;
            for (ei = 0; ei < nt_area1_enemy_count; ++ei) {
                if (strcmp(nt_area1_enemy_data[ei].name, name) == 0) {
                    const int pa = nt_area1_enemy_data[ei].primary_area_id;
                    entry = nt_area_enemy_sprite_find(pa, name);
                    if (entry) sheet = get_fallback_enemy_sheet(pa);
                    break;
                }
            }
        }
    }
    if (!entry || !sheet) return false;
    switch (state) {
    case NT_GAME_STATE_WALK: frame = entry->walk_frame; count = entry->walk_count; origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y; break;
    case NT_GAME_STATE_HURT: frame = entry->hurt_frame; count = entry->hurt_count; origin_x = entry->hurt_origin_x; origin_y = entry->hurt_origin_y; break;
    case NT_GAME_STATE_DEAD: frame = entry->dead_frame; count = entry->dead_count; origin_x = entry->dead_origin_x; origin_y = entry->dead_origin_y; break;
    case NT_GAME_STATE_FIRE: frame = entry->fire_frame; count = entry->fire_count; origin_x = entry->fire_origin_x; origin_y = entry->fire_origin_y; break;
    case NT_GAME_STATE_TELL: frame = entry->tell_frame; count = entry->tell_count; origin_x = entry->tell_origin_x; origin_y = entry->tell_origin_y; break;
    case NT_GAME_STATE_EXTRA: frame = entry->extra_frame; count = entry->extra_count; origin_x = entry->extra_origin_x; origin_y = entry->extra_origin_y; break;
    default: frame = entry->idle_frame; count = entry->idle_count; origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y; break;
    }
    /* Several GML enemies and props (SnowMan, WaterMine, Bandit, MeleeBandit) omit
       walk/fire/tell frames and keep idle/walk instead. Never fall back to a circle dot! */
    if (!count) {
        if (state == NT_GAME_STATE_FIRE && entry->walk_count) {
            frame = entry->walk_frame; count = entry->walk_count;
            origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y;
        } else {
            frame = entry->idle_frame; count = entry->idle_count;
            origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y;
        }
    }
    else if (state == NT_GAME_STATE_EXTRA && strcmp(entry->name, "SpookyBandit") != 0)
        sheet = extra_sheet(); /* extra_frame indexes the shared sheet, not the area one */
    if (!count || !sheet) return false;
    if (state == NT_GAME_STATE_DEAD) {
        unsigned dead_frame = (unsigned)image_index;
        if (dead_frame >= count) dead_frame = count - 1u;
        frame += dead_frame; /* Corpse/Other_7.gml:1-3 freezes on the last frame. */
    } else {
        frame += (unsigned)image_index % count; /* objects/enemy/Create_0.gml:3 */
    }
    if (!sheet || frame >= C2D_SpriteSheetCount(sheet)) return false;
    C2D_SpriteFromSheet(&sprite, sheet, frame);
    if (!sprite.image.subtex) return false;
    if (angle >= 500.0f) {
        /* Grunt / EliteGrunt combat roll rotation (encoded as 1000.0f + body_angle). */
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sprite, -(angle - 1000.0f) * 0.01745329252f);
    } else {
        C2D_SpriteSetCenter(&sprite,
            sprite.image.subtex->width ? (float)origin_x / sprite.image.subtex->width : 0.5f,
            sprite.image.subtex->height ? (float)origin_y / sprite.image.subtex->height : 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite,
            angle > 90.0f && angle < 270.0f ? -NT_WORLD_SCALE : NT_WORLD_SCALE,
            NT_WORLD_SCALE);
    }
    C2D_DrawSprite(&sprite);
    return true;
}

static void gallery_mutations(C2D_Text *text)
{
    char line[128];
    const unsigned total_m = (unsigned)NT_MUTATION_COUNT + 3u;
    const unsigned idx = g_gallery_mutation % total_m;
    if (idx < NT_MUTATION_COUNT) {
        const NtMutationData *md = &nt_mutation_data[idx];
        if (g_mutation_sheet && nt_mutation_atlas.skill_icon_count > md->id &&
            (unsigned)(nt_mutation_atlas.skill_icon_frame + md->id) < C2D_SpriteSheetCount(g_mutation_sheet)) {
            C2D_Sprite sp;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, nt_mutation_atlas.skill_icon_frame + md->id);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, 200.0f, 108.0f);
                C2D_SpriteSetScale(&sp, 3.0f, 3.0f);
                C2D_DrawSprite(&sp);
            }
        }
        snprintf(line, sizeof(line), "%u/%u %s", idx + 1u, total_m,
            g_language == NT_LANGUAGE_ES ? md->name_es : md->name_en);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(text, g_text_buffer, line);
        C2D_DrawText(text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
            C2D_Color32(160, 245, 160, 255));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(text, g_text_buffer,
            g_language == NT_LANGUAGE_ES ? md->desc_es : md->desc_en);
        C2D_DrawText(text, C2D_WithColor, 10, 196, 0.5f, 0.40f, 0.40f,
            C2D_Color32(235, 242, 250, 255));
    } else {
        const unsigned ridx = idx - NT_MUTATION_COUNT;
        unsigned base = ridx == 0u ? nt_mutation_atlas.rad_frame :
            (ridx == 1u ? nt_mutation_atlas.big_rad_frame : nt_mutation_atlas.exp_bar_frame);
        unsigned cnt = ridx == 0u ? nt_mutation_atlas.rad_count :
            (ridx == 1u ? nt_mutation_atlas.big_rad_count : nt_mutation_atlas.exp_bar_count);
        if (g_mutation_sheet && cnt && base < C2D_SpriteSheetCount(g_mutation_sheet)) {
            C2D_Sprite sp;
            unsigned f = ((unsigned)(g_enemy_anim_accum * 0.5f)) % cnt;
            C2D_SpriteFromSheet(&sp, g_mutation_sheet, base + f);
            if (sp.image.subtex) {
                C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
                C2D_SpriteSetPos(&sp, 200.0f, 108.0f);
                C2D_SpriteSetScale(&sp, 3.5f, 3.5f);
                C2D_DrawSprite(&sp);
            }
        }
        snprintf(line, sizeof(line), "%u/%u %s", idx + 1u, total_m,
            ridx == 0u ? "RAD (+1 XP)" : (ridx == 1u ? "BIG RAD (+10 XP)" : "EXP BAR (0..16)"));
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(text, g_text_buffer, line);
        C2D_DrawText(text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
            C2D_Color32(130, 255, 130, 255));
    }
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer,
        g_language == NT_LANGUAGE_ES ? "L/R seccion | Izq/Der mutacion/rad" : "L/R section | Left/Right mutation/rad");
    C2D_DrawText(text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
        C2D_Color32(175, 205, 225, 255));
}

static void gallery_weapons(C2D_Text *text)
{
    char line[128];
    const NtWeaponData *wd = &nt_arsenal_weapons[g_gallery_weapon % nt_arsenal_weapon_count];
    const NtWeaponAtlasEntry *wspr = nt_weapon_atlas_find_id(wd->id);
    if (g_weapon_sheet && wspr && wspr->count && wspr->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        C2D_Sprite sprite;
        const unsigned frame = (g_gallery_state & 1u) && wspr->count > 1u ? 1u : 0u;
        C2D_SpriteFromSheet(&sprite, g_weapon_sheet, wspr->frame + frame);
        if (sprite.image.subtex) {
            C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sprite, 200.0f, 110.0f);
            C2D_SpriteSetScale(&sprite, 3.0f, 3.0f);
            C2D_DrawSprite(&sprite);
        }
    }
    snprintf(line, sizeof(line), "%u/%u %s (%s)",
        (unsigned)(g_gallery_weapon % nt_arsenal_weapon_count) + 1u,
        (unsigned)nt_arsenal_weapon_count, wd->name,
        weapon_class_label(wd->ammo_type, g_language != NT_LANGUAGE_ES));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 174, 0.5f, 0.44f, 0.44f,
        C2D_Color32(235, 242, 250, 255));
    snprintf(line, sizeof(line), "%s | Ld:%u Sp:%.0f Co:%u | %s",
        wd->projectile_symbol, (unsigned)wd->reload_frames,
        (double)wd->spread_degrees, (unsigned)wd->ammo_cost,
        wd->implemented ? (g_language == NT_LANGUAGE_ES ? "ACTIVA" : "ACTIVE") :
                          (g_language == NT_LANGUAGE_ES ? "PENDIENTE" : "PENDING"));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 196, 0.5f, 0.42f, 0.42f,
        wd->implemented ? C2D_Color32(160, 235, 170, 255) : C2D_Color32(245, 195, 130, 255));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer,
        g_language == NT_LANGUAGE_ES ?
            "L/R seccion | Izq/Der arma | Arr/Abj brillo" :
            "L/R section | Left/Right weapon | Up/Down shine");
    C2D_DrawText(text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
        C2D_Color32(175, 205, 225, 255));
}

static void gallery_props(const char *prop_states_es[], const char *prop_states_en[], C2D_Text *text)
{
    char line[128];
    const NtPropDef *pd = &nt_prop_defs[g_gallery_prop % nt_prop_def_count];
    const NtPropAtlasSprite *pspr = nt_area_prop_sprite_find(current_area_id(), pd->name);
    C2D_SpriteSheet wsheet = active_world_sheet();
    unsigned atlas_start = 0u, count = 0u, frame = 0u;
    int origin_x = 0, origin_y = 0;
    const unsigned st = g_gallery_state % 3u;
    const char *st_label = (g_language == NT_LANGUAGE_ES) ? prop_states_es[st] : prop_states_en[st];
    if (pspr) {
        if (st == 1u) { atlas_start = pspr->hurt_frame; count = pspr->hurt_count; origin_x = pspr->hurt_origin_x; origin_y = pspr->hurt_origin_y; }
        else if (st == 2u) { atlas_start = pspr->dead_frame; count = pspr->dead_count; origin_x = pspr->dead_origin_x; origin_y = pspr->dead_origin_y; }
        else { atlas_start = pspr->idle_frame; count = pspr->idle_count; origin_x = pspr->idle_origin_x; origin_y = pspr->idle_origin_y; }
    }
    if (wsheet && count && atlas_start < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sprite;
        frame = (unsigned)g_enemy_anim_accum % count;
        C2D_SpriteFromSheet(&sprite, wsheet, atlas_start + frame);
        if (sprite.image.subtex) {
            C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f, 116.0f - origin_y * 2.0f);
            C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
            C2D_DrawSprite(&sprite);
        }
    }
    snprintf(line, sizeof(line), "%u/%u %s (%s %u/%u)",
        (unsigned)(g_gallery_prop % nt_prop_def_count) + 1u,
        (unsigned)nt_prop_def_count, pd->name, st_label,
        count ? frame + 1u : 0u, count);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 178, 0.5f, 0.46f, 0.46f,
        C2D_Color32(235, 242, 250, 255));
    if (pd->destructible) {
        snprintf(line, sizeof(line), "%s (HP %ld)",
            g_language == NT_LANGUAGE_ES ? "Destructible" : "Destructible",
            (long)pd->max_hp);
    } else {
        snprintf(line, sizeof(line), "%s",
            g_language == NT_LANGUAGE_ES ? "No destructible" : "Indestructible");
    }
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 198, 0.5f, 0.46f, 0.46f,
        pd->destructible ? C2D_Color32(160, 235, 170, 255) : C2D_Color32(245, 185, 130, 255));
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer,
        g_language == NT_LANGUAGE_ES ?
            "L/R seccion | Izq/Der prop | Arr/Abj estado" :
            "L/R section | Left/Right prop | Up/Down state");
    C2D_DrawText(text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
        C2D_Color32(175, 205, 225, 255));
}

static void gallery_characters(const char *char_states[], C2D_Text *text)
{
    char line[128];
    const NtPlayableCharacter *ch = &nt_playable_characters[
        g_gallery_char % nt_playable_character_count];
    const NtCharacterAtlasSprite *cspr = nt_character_sprite_find(ch->race_id);
    unsigned atlas_start = 0u, count = 0u, frame = 0u;
    int origin_x = 0, origin_y = 0;
    const unsigned st = g_gallery_state % 4u;
    if (cspr) {
        switch (st) {
        case 1u: atlas_start = cspr->walk_frame; count = cspr->walk_count; origin_x = cspr->walk_origin_x; origin_y = cspr->walk_origin_y; break;
        case 2u: atlas_start = cspr->hurt_frame; count = cspr->hurt_count; origin_x = cspr->hurt_origin_x; origin_y = cspr->hurt_origin_y; break;
        case 3u: atlas_start = cspr->dead_frame; count = cspr->dead_count; origin_x = cspr->dead_origin_x; origin_y = cspr->dead_origin_y; break;
        default: atlas_start = cspr->idle_frame; count = cspr->idle_count; origin_x = cspr->idle_origin_x; origin_y = cspr->idle_origin_y; break;
        }
    }
    if (g_char_sheet && count) {
        C2D_Sprite sprite;
        frame = (unsigned)g_enemy_anim_accum % count;
        C2D_SpriteFromSheet(&sprite, g_char_sheet, atlas_start + frame);
        if (sprite.image.subtex) {
            C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f,
                116.0f - origin_y * 2.0f);
            C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
            C2D_DrawSprite(&sprite);
        }
    }
    snprintf(line, sizeof(line), "%u/%u %s  %s  frame %u/%u",
        (unsigned)(g_gallery_char % nt_playable_character_count) + 1u,
        (unsigned)nt_playable_character_count, ch->name, char_states[st],
        count ? frame + 1u : 0u, count);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 196, 0.5f, 0.48f, 0.48f,
        C2D_Color32(235, 242, 250, 255));
    C2D_TextBufClear(g_text_buffer);
    snprintf(line, sizeof(line), "Origin %d,%d  |  L/R section  Left/Right char  Up/Down state",
        origin_x, origin_y);
    C2D_TextParse(text, g_text_buffer, line);
    C2D_DrawText(text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
        C2D_Color32(175, 205, 225, 255));
}

static void gallery_enemies(const char *enemy_states[], C2D_Text *text)
{
    char line[128];
    const NtEnemyAtlasSprite *entry = NULL;
    const char *display_name = NULL;
    unsigned frame = 0, count = 0, atlas_start = 0;
    int origin_x = 0, origin_y = 0;
    const char *state_name = enemy_states[g_gallery_state % 6u];
    if (g_sheet && nt_area1_enemy_count) {
        const unsigned idx = g_gallery_enemy % gallery_enemy_total();
        if (idx == (unsigned)nt_area1_enemy_count) {
            entry = nt_area_enemy_sprite_find(5, "Bandit");
            display_name = "SnowBandit";
        } else if (idx == (unsigned)nt_area1_enemy_count + 1u) {
            entry = nt_area_enemy_sprite_find(3, "SnowBotRedCar");
            display_name = "SnowBotRedCar";
        } else {
            const NtEnemyData *ed = &nt_area1_enemy_data[idx];
            entry = nt_area_enemy_sprite_find(current_area_id(), ed->name);
            if (!entry) entry = nt_area_mimic_sprite_find(current_area_id(), ed->name);
            display_name = ed->name;
        }
    }
    if (!entry) {
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(text, g_text_buffer, "No enemy atlas loaded");
        C2D_DrawText(text, C2D_WithColor, 20, 100, 0.5f, 0.55f, 0.55f,
            C2D_Color32(235, 242, 250, 255));
    } else {
        switch (g_gallery_state % 6u) {
        case 1: atlas_start = entry->walk_frame; count = entry->walk_count; origin_x = entry->walk_origin_x; origin_y = entry->walk_origin_y; break;
        case 2: atlas_start = entry->hurt_frame; count = entry->hurt_count; origin_x = entry->hurt_origin_x; origin_y = entry->hurt_origin_y; break;
        case 3: atlas_start = entry->dead_frame; count = entry->dead_count; origin_x = entry->dead_origin_x; origin_y = entry->dead_origin_y; break;
        case 4: atlas_start = entry->fire_frame; count = entry->fire_count; origin_x = entry->fire_origin_x; origin_y = entry->fire_origin_y; break;
        case 5: atlas_start = entry->tell_frame; count = entry->tell_count; origin_x = entry->tell_origin_x; origin_y = entry->tell_origin_y; break;
        default: atlas_start = entry->idle_frame; count = entry->idle_count; origin_x = entry->idle_origin_x; origin_y = entry->idle_origin_y; break;
        }
        if (count) {
            frame = (unsigned)g_enemy_anim_accum % count;
            C2D_Sprite sprite;
            C2D_SpriteFromSheet(&sprite, g_sheet, atlas_start + frame);
            if (sprite.image.subtex) {
                C2D_SpriteSetPos(&sprite, 200.0f - origin_x * 2.0f,
                    116.0f - origin_y * 2.0f);
                C2D_SpriteSetScale(&sprite, 2.0f, 2.0f);
                C2D_DrawSprite(&sprite);
            }
        }
        snprintf(line, sizeof(line), "%s  %s  frame %u/%u  atlas %u  speed 0.4/tick",
            display_name ? display_name : entry->name, state_name, count ? frame + 1u : 0u, count, atlas_start);
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(text, g_text_buffer, line);
        C2D_DrawText(text, C2D_WithColor, 10, 196, 0.5f, 0.48f, 0.48f,
            C2D_Color32(235, 242, 250, 255));
        C2D_TextBufClear(g_text_buffer);
        snprintf(line, sizeof(line), "Origin %d,%d  |  L/R section  Left/Right enemy  Up/Down state",
            origin_x, origin_y);
        C2D_TextParse(text, g_text_buffer, line);
        C2D_DrawText(text, C2D_WithColor, 10, 218, 0.5f, 0.40f, 0.40f,
            C2D_Color32(175, 205, 225, 255));
    }
}

static void render_animation_gallery(void)
{
    static const char *enemy_states[] = {"idle", "walk", "hurt", "dead", "fire", "tell"};
    static const char *char_states[] = {"idle", "walk", "hurt", "dead"};
    static const char *prop_states_es[] = {"normal", "golpeado", "destruido"};
    static const char *prop_states_en[] = {"normal", "hurt", "destroyed"};
    C2D_Text text;
    C2D_TargetClear(g_top, C2D_Color32(13, 20, 30, 255));
    C2D_SceneBegin(g_top);
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer,
        g_gallery_section == 0u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: ENEMIGOS (L/R: Seccion)" : "GALLERY: ENEMIES (L/R: Section)") :
        g_gallery_section == 1u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: PERSONAJES (L/R: Seccion)" : "GALLERY: CHARACTERS (L/R: Section)") :
        g_gallery_section == 2u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: PROPS (L/R: Seccion)" : "GALLERY: PROPS (L/R: Section)") :
        g_gallery_section == 3u ?
            (g_language == NT_LANGUAGE_ES ? "GALERIA: ARMAS (L/R: Seccion)" : "GALLERY: WEAPONS (L/R: Section)") :
            (g_language == NT_LANGUAGE_ES ? "GALERIA: MUTACIONES Y RADS (L/R)" : "GALLERY: MUTATIONS & RADS (L/R)"));
    C2D_DrawText(&text, C2D_WithColor, 12, 12, 0.5f, 0.54f, 0.54f,
        C2D_Color32(255, 245, 210, 255));
    if (g_gallery_section == 4u) {
        gallery_mutations(&text);
    } else if (g_gallery_section == 3u && nt_arsenal_weapon_count) {
        gallery_weapons(&text);
    } else if (g_gallery_section == 2u && nt_prop_def_count) {
        gallery_props(prop_states_es, prop_states_en, &text);
    } else if (g_gallery_section == 1u) {
        gallery_characters(char_states, &text);
    } else {
        gallery_enemies(enemy_states, &text);
    }
    C2D_TextBufClear(g_text_buffer);
    C2D_TextParse(&text, g_text_buffer,
        g_language == NT_LANGUAGE_ES ? "B volver al menu" : "B back to menu");
    C2D_DrawText(&text, C2D_WithColor, 12, 34, 0.5f, 0.48f, 0.48f,
        C2D_Color32(170, 220, 180, 255));
}
