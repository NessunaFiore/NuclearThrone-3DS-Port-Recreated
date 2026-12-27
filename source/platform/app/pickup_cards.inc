/* The cards of the lower screen for what can be picked up. Part of main.c: it is included from there and is not compiled on its own. */

/* Secret routes answer the pick up button (Player/Collision_*.gml use KeyCont.press_pick). They act on whichever
   player is the primary one right now, so in co-op the caller swaps the player who pressed in first. */
static void run_pickup_routes(void)
{
    if (g_game.van_can_board) {
        (void)nt_game_try_board_van(&g_game);
    } else if (current_area_id() == 107) {
        const size_t car = nearby_crib_car();
        if (car < NT_WORLD_PROP_CAPACITY) {
            const NtWorldProp *cp = &g_world_props.prop_storage[car];
            if (nt_game_leave_crib_by_car(&g_game, cp->x, cp->y)) {
                const NtHandle h = { (uint16_t)car, g_world_props.prop_generations[car] };
                (void)nt_pool_release(&g_world_props.prop_pool, h);
            }
        }
    } else {
        /* CarVenusFixed (103), IceFlower (105); the Vault crown needs no button */
        (void)nt_game_interact_secret_prop(&g_game);
    }
}

/* Co-op: this console's player is the host (slot 0) or the guest (the partner slot). Each console draws and aims
   only its own crosshair; the other player's is never shown. */
static bool local_is_guest(void)
{
    return g_coop_link && g_game.active_player_count > 1u && g_coop_role == NT_COOP_ROLE_GUEST;
}

static float local_aim_degrees(void)
{
    return local_is_guest() ? g_game.partner.aim_degrees : g_game.aim_degrees;
}

/* Auto-aim in co-op is an input-side feature: the aim it picks is what travels, so the simulation never reads a
   setting that differs between consoles (the core's own auto-aim stays at 0%). */
#define NT_CROSSHAIR_NEAR 16.0f /* the crosshair never comes closer to its player */
static bool g_local_aim_has;
static float g_local_aim_x, g_local_aim_y;

/* How far the crosshair is, for what lands on it (Rogue's Portal Strike). Nothing while auto-aim has a target. */
static uint8_t local_aim_distance(void)
{
    const bool locked = g_coop_link ? g_local_aim_has :
        g_autoaim_percent > 0u && g_game.players[0].autoaim_has_target;
    const float distance = NT_CROSSHAIR_NEAR + g_cstick_aim_dist;
    if (!g_cstick_crosshair_active || locked) return 0u;
    return distance > 255.0f ? 255u : (uint8_t)lroundf(distance);
}

static void coop_local_autoaim(NtGameInput *in)
{
    const bool guest = local_is_guest();
    NtPlayerState *ps;
    float aim;
    g_local_aim_has = false;
    if (g_autoaim_percent == 0u || g_game.active_player_count < 2u) return;
    if (guest) nt_game_partner_enter(&g_game);
    nt_game_set_autoaim_percent(&g_game, 0u, g_autoaim_percent);
    aim = nt_game_compute_autoaim(&g_game, 0u, in->aim_degrees, in->aim_manual);
    ps = &g_game.players[0];
    g_local_aim_has = ps->autoaim_has_target != 0u;
    g_local_aim_x = ps->autoaim_target_x;
    g_local_aim_y = ps->autoaim_target_y;
    nt_game_set_autoaim_percent(&g_game, 0u, 0u);
    if (guest) nt_game_partner_leave(&g_game);
    if (aim != in->aim_degrees) { in->aim_degrees = aim; in->aim_valid = true; }
}

#define NT_HUD_WEAPON_ANGLE (-25.0f) /* the centre card weapon points slightly up */

static void draw_card_label(float cx, const char *label, u32 color)
{
    if (g_font_sheet)
        draw_nt_font_text(cx - nt_font_measure_width(1.0f, label) * 0.5f,
            NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 1.0f, label, color);
}

static void draw_card_car(float cx, float cy)
{
    const NtPropAtlasSprite *pspr = nt_area_prop_sprite_find(current_area_id(), "CarVenusFixed");
    C2D_SpriteSheet wsheet = active_world_sheet();
    if (pspr && wsheet && pspr->idle_count && pspr->idle_frame < C2D_SpriteSheetCount(wsheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, wsheet, pspr->idle_frame);
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            float sc = fminf(120.0f / (float)sp.image.subtex->width, 56.0f / (float)sp.image.subtex->height);
            if (sc > 2.0f) sc = 2.0f;
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
}

/* The open IDPD van under the player (sprVanDeactivate, boss sheet). */
static void draw_card_van(float cx, float cy)
{
    const NtBossAtlasEntry *ba = nt_boss_atlas_find(NT_BOSS_VAN);
    C2D_SpriteSheet sheet = ba ? ensure_boss_sheet(ba->sheet) : NULL;
    if (sheet && ba->sp1_count && ba->sp1_frame + ba->sp1_count <= C2D_SpriteSheetCount(sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, sheet, ba->sp1_frame + ba->sp1_count - 1u); /* doors open */
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            const float sc = fminf(120.0f / (float)sp.image.subtex->width,
                56.0f / (float)sp.image.subtex->height);
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
}

/* TopCont/Draw_0.gml:86: the bar of a fallen player (sprFaintedBar, drawn with rectangles). The dark red
   empties while there is time to revive; after that the bright red fills towards each damage pulse. */
static void draw_faint_bar(float x, float y, float w, float h, unsigned seat)
{
    const float unit = h / 9.0f;
    const unsigned left = g_game.ghost[seat].timer;
    float fill;
    u32 color;
    C2D_DrawRectSolid(x, y, 0.8f, w, h, C2D_Color32(0, 0, 0, 255));
    C2D_DrawRectSolid(x + unit, y + unit, 0.81f, w - 2.0f * unit, h - 2.0f * unit, C2D_Color32(255, 255, 255, 255));
    C2D_DrawRectSolid(x + 2.0f * unit, y + 2.0f * unit, 0.82f, w - 4.0f * unit, h - 4.0f * unit,
        C2D_Color32(0, 0, 0, 255));
    if (left) {
        const float mix = 0.5f + sinf((float)g_game.run_ticks / 4.0f) * 0.25f;
        fill = (float)left / 300.0f;
        color = C2D_Color32((u8)(255.0f * (1.0f - mix)), 0, 0, 255);
    } else {
        fill = (float)g_game.ghost[seat].dmg / 30.0f;
        color = C2D_Color32(255, 0, 0, 255);
    }
    C2D_DrawRectSolid(x + 2.0f * unit, y + 2.0f * unit, 0.83f, (w - 4.0f * unit) * fill, h - 4.0f * unit, color);
}

/* The seat this console plays. */
static unsigned coop_seat(void)
{
    return g_coop_link && g_coop_role == NT_COOP_ROLE_GUEST ? 1u : 0u;
}

/* The other player is down: their mutant on the card, so it is clear who to go to. */
static void draw_card_fallen(float cx, float cy, unsigned seat)
{
    const uint8_t race = g_game.seat_race[seat];
    const uint8_t skin = g_coop_link ? (seat ? g_coop_hello.guest_skin : g_coop_hello.host_skin) :
        (seat ? g_coop_partner_skin : g_run_skin);
    const bool skinned = skin && g_skin_sheet && race <= NT_RACE_ROGUE;
    const C2D_SpriteSheet sheet = skinned ? g_skin_sheet : g_char_sheet;
    const NtCharacterAtlasSprite *cspr = nt_character_sprite_find((uint8_t)(race +
        (skinned && race == NT_RACE_REBEL && g_game.current_area_id == 5 ? 32u : skinned ? 16u : 0u)));
    if (sheet && cspr && cspr->hurt_count) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, sheet, cspr->hurt_frame + (unsigned)(g_game.run_ticks * 0.4f) % cspr->hurt_count);
        if (sp.image.subtex) {
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetPos(&sp, cx, cy - 4.0f);
            C2D_SpriteSetScale(&sp, 2.0f, 2.0f);
            C2D_DrawSprite(&sp);
        }
    }
    draw_card_label(cx, g_language != NT_LANGUAGE_ES ? "WALK OVER TO REVIVE" : "PASA ENCIMA PARA REVIVIR",
        C2D_Color32(255, 140, 120, 255));
}

/* Centre of the bottom screen: the thing to use or pick up, else the stowed weapon (tap swaps). */
static void draw_touch_weapon_card(void)
{
    const NtWeaponData *w = nt_game_nearest_weapon_pickup(&g_game);
    const NtWeaponAtlasEntry *wentry;
    const float cx = NT_WEP_CARD_X + NT_WEP_CARD_W * 0.5f;
    const float cy = NT_WEP_CARD_Y + NT_WEP_CARD_H * 0.5f - 4.0f;
    if (nt_game_player_is_ghost(&g_game, 1u - coop_seat())) {
        draw_card_fallen(cx, cy, 1u - coop_seat());
        return;
    }
    if (nearby_crib_car() < NT_WORLD_PROP_CAPACITY) {
        draw_card_car(cx, cy);
        return;
    }
    if (g_game.van_can_board) {
        draw_card_van(cx, cy);
        return;
    }
    if (near_fixed_car()) {
        draw_secret_frame(SECRET_CAR_FIXED, cx, cy, 2.0f);
        draw_card_label(cx, tr(NT_STR_PICK_UP), C2D_Color32(255, 245, 210, 255));
        return;
    }
    if (near_ice_flower()) { /* scrDrawInteractionHUD: "FEED" */
        draw_secret_frame(SECRET_FLOWER, cx, cy, 2.0f);
        draw_card_label(cx, g_language != NT_LANGUAGE_ES ? "FEED" : "ALIMENTAR",
            C2D_Color32(255, 245, 210, 255));
        return;
    }
    if (!w) w = nt_game_secondary_weapon(&g_game);
    if (!w) return;
    /* Frameless centered large weapon sprite + name in original game font (fntM1), NO black box! */
    wentry = nt_weapon_atlas_find_id(w->id);
    if (g_weapon_sheet && wentry && wentry->count &&
        wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        C2D_Sprite sp;
        C2D_SpriteFromSheet(&sp, g_weapon_sheet, wentry->frame);
        if (sp.image.subtex && sp.image.subtex->width && sp.image.subtex->height) {
            float sc = fminf(128.0f / (float)sp.image.subtex->width, 40.0f / (float)sp.image.subtex->height);
            if (sc > 3.2f) sc = 3.2f;
            C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
            C2D_SpriteSetRotationDegrees(&sp, NT_HUD_WEAPON_ANGLE);
            C2D_SpriteSetPos(&sp, cx, cy);
            C2D_SpriteSetScale(&sp, sc, sc);
            C2D_DrawSprite(&sp);
        }
    }
    if (g_font_sheet) {
        const char *name = nt_weapon_name(w->id, g_settings.percent[NT_SETTING_LANGUAGE]);
        if (!name) name = w->name;
        draw_nt_font_text(cx - nt_font_measure_width(1.0f, name) * 0.5f,
            NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 1.0f, name,
            w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    } else {
        C2D_Text txt;
        C2D_TextBufClear(g_text_buffer);
        C2D_TextParse(&txt, g_text_buffer, w->name);
        C2D_DrawText(&txt, C2D_WithColor, NT_WEP_CARD_X + 8.0f, NT_WEP_CARD_Y + NT_WEP_CARD_H - 14.0f, 0.3f,
            0.38f, 0.38f, w->is_golden ? C2D_Color32(255, 230, 95, 255) : C2D_Color32(255, 245, 210, 255));
    }
}

/* second: Steroids dual wield, mirrored against the first gun (Player/Draw_0.gml). */
static void draw_held_weapon(const NtWeaponData *weapon, float sx, float sy, float angle,
    const NtAreaAtlas *atlas, float kick, bool second)
{
    const float recoil = kick * NT_WORLD_SCALE;
    const NtWeaponAtlasEntry *wentry;
    C2D_SpriteSheet wsheet = g_sheet;
    unsigned frame = atlas->revolver_frame;
    wentry = weapon ? nt_weapon_atlas_find_id(weapon->id) : NULL;
    int16_t ox = atlas->revolver_origin_x, oy = atlas->revolver_origin_y;
    C2D_Sprite gun;
    sx -= cosf(angle * 0.01745329252f) * recoil;
    sy += sinf(angle * 0.01745329252f) * recoil;
    if (g_weapon_sheet && wentry && wentry->count &&
        wentry->frame < C2D_SpriteSheetCount(g_weapon_sheet)) {
        wsheet = g_weapon_sheet;
        frame = wentry->frame;
        ox = wentry->origin_x;
        oy = wentry->origin_y;
    } else if (weapon && weapon->id == 4u) {
        frame = atlas->machinegun_frame;
        ox = atlas->machinegun_origin_x; oy = atlas->machinegun_origin_y;
    } else if (weapon && weapon->id == 5u) {
        frame = atlas->shotgun_frame;
        ox = atlas->shotgun_origin_x; oy = atlas->shotgun_origin_y;
    } else if (weapon && weapon->id == 6u) {
        frame = atlas->crossbow_frame; ox = atlas->crossbow_origin_x; oy = atlas->crossbow_origin_y;
    } else if (weapon && weapon->id == 7u) {
        frame = atlas->grenade_launcher_frame; ox = atlas->grenade_launcher_origin_x; oy = atlas->grenade_launcher_origin_y;
    } else if (weapon && weapon->id == 34u) {
        frame = atlas->plasma_gun_frame; ox = atlas->plasma_gun_origin_x; oy = atlas->plasma_gun_origin_y;
    } else if (weapon && weapon->id == 13u) {
        frame = atlas->shovel_frame; ox = atlas->shovel_origin_x; oy = atlas->shovel_origin_y;
    }
    float norm = fmodf(angle, 360.0f);
    if (norm < 0.0f) norm += 360.0f;
    if (!wsheet || frame >= C2D_SpriteSheetCount(wsheet)) return;
    C2D_SpriteFromSheet(&gun, wsheet, frame);
    if (!gun.image.subtex) return;
    C2D_SpriteSetCenter(&gun, gun.image.subtex->width ?
        (float)ox / gun.image.subtex->width : 0.5f,
        gun.image.subtex->height ? (float)oy / gun.image.subtex->height : 0.5f);
    /* C2D_SpriteSetCenter already aligns (ox, oy) to (sx, sy); do not double-subtract! */
    C2D_SpriteSetPos(&gun, sx, sy);
    if (weapon && weapon->is_melee) {
        /* Player/Draw_0.gml:29-31,108-111: melee uses wepflip & +-120 deg wepangle! */
        const bool flipped = (g_game.player_melee_flip < 0) != second;
        /* wepangle * (1 - wkick / 20) */
        const float melee_ang = norm + (flipped ? -120.0f : 120.0f) * (1.0f - kick / 20.0f);
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE, flipped ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -melee_ang * 0.01745329252f);
    } else {
        C2D_SpriteSetScale(&gun, NT_WORLD_SCALE,
            (norm > 90.0f && norm < 270.0f) != second ? -NT_WORLD_SCALE : NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&gun, -norm * 0.01745329252f);
    }
    C2D_DrawSprite(&gun);
}

static void draw_player_weapon(float sx, float sy, float angle,
    const NtAreaAtlas *atlas)
{
    if (g_game.players[0].active && g_game.players[0].unarmed) return;
    draw_held_weapon(nt_game_current_weapon(&g_game), sx, sy, angle, atlas,
        g_game.weapon_recoil, false);
}

/* WepSwap: sprWepSwap once, 10 px along the aim, whenever the two weapons trade places. */
static void draw_weapon_swap(float sx, float sy, float angle)
{
    static uint16_t held, stowed;
    static float frame = 1000.0f;
    const NtWeaponData *a = nt_game_current_weapon(&g_game), *b = nt_game_secondary_weapon(&g_game);
    const uint16_t ha = a ? a->id : 0u, sb = b ? b->id : 0u;
    C2D_Sprite sp;
    if (ha != held && ha == stowed && sb == held) frame = 0.0f;
    held = ha; stowed = sb;
    if (!g_weapon_sheet || frame >= (float)nt_weapon_fx_atlas.wep_swap_count) return;
    C2D_SpriteFromSheet(&sp, g_weapon_sheet, nt_weapon_fx_atlas.wep_swap_frame + (unsigned)frame);
    if (!sp.image.subtex) return;
    C2D_SpriteSetCenter(&sp, 0.5f, 0.5f);
    C2D_SpriteSetPos(&sp, sx + cosf(angle * 0.01745329252f) * 10.0f * NT_WORLD_SCALE,
        sy - sinf(angle * 0.01745329252f) * 10.0f * NT_WORLD_SCALE);
    C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
    C2D_DrawSprite(&sp);
    frame += 0.4f;
}
