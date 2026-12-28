/* Lights and drawing of every game entity.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

/* scrDarkness: most circles add random(n) each frame, so their edge flickers. Cosmetic only: no game RNG. */
static float light_flicker(float x, float y, unsigned n)
{
    uint32_t h = (uint32_t)g_game.run_ticks * 2654435761u ^ (uint32_t)(int)x * 73856093u ^ (uint32_t)(int)y * 19349663u;
    h ^= h >> 13;
    return (float)(h % n);
}

/* A light whose two radii flicker: black circle + random(3), gray circle + random(gray). */
static void add_light(float x, float y, float inner, float outer, unsigned gray)
{
    nt_light_add(&g_lights, x, y, inner + light_flicker(x, y, 3u), outer + light_flicker(y, x, gray));
}

/* scrDarkness radii {black circle, gray circle} for things the world draws. */
static void collect_light(NtGameDrawKind kind, const char *name, float x, float y)
{
    switch (kind) {
    case NT_GAME_DRAW_ENEMY_EXPLOSION:
    case NT_GAME_DRAW_FLOOR_EXPLOSION:
    case NT_GAME_DRAW_GREEN_EXPLOSION:
    case NT_GAME_DRAW_POPO_EXPLOSION:
    case NT_GAME_DRAW_ROGUE_EXPLOSION: add_light(x, y, 110.0f, 160.0f, 4u); break;
    case NT_GAME_DRAW_SMALL_EXPLOSION: add_light(x, y, 110.0f, 80.0f, 4u); break;
    case NT_GAME_DRAW_MEAT_EXPLOSION: add_light(x, y, 40.0f, 140.0f, 4u); break;
    case NT_GAME_DRAW_PORTAL:
        if (name && strcmp(name, "IDPDSpawn") == 0) add_light(x, y, 20.0f, 60.0f, 8u);
        else add_light(x, y, 40.0f, 120.0f, 8u);
        break;
    case NT_GAME_DRAW_TANGLE: add_light(x, y, 20.0f, 110.0f, 4u); break;
    case NT_GAME_DRAW_ALLY: nt_light_add(&g_lights, x, y, 30.0f, 90.0f + light_flicker(x, y, 4u)); break;
    case NT_GAME_DRAW_POPO_NADE:
    case NT_GAME_DRAW_JOCK_ROCKET: add_light(x, y, 30.0f, 70.0f, 4u); break;
    case NT_GAME_DRAW_PLAYER_PROJ: /* Flame 30/70; FlameShell has only the black circle */
        if (name && strstr(name, "FlameShell")) add_light(x, y, 30.0f, 30.0f, 3u);
        else if (name && strstr(name, "Flame") && !strstr(name, "Ball")) add_light(x, y, 30.0f, 70.0f, 4u);
        break;
    default: break;
    }
}

/* Players first so they are never dropped, then lit props. */
static void begin_darkness(const NtEntity *player, float camera_x, float camera_y)
{
    const bool coop = g_game.active_player_count > 1u;
    const bool guest = local_is_guest();
    const bool eyes = (guest ? g_game.partner.state.race_id : g_game.player_race_id) == NT_RACE_EYES;
    /* A headless Chicken has 0 hp but is still the Player object (Player/Step_0.gml:205), so it keeps its light. */
    const bool alive = coop ? !nt_game_player_is_ghost(&g_game, guest ? 1u : 0u) :
        player && (player->hp > 0 || (g_game.players[0].active && g_game.players[0].headless));
    const NtEntity *both[2];
    size_t i;
    g_glow_count = 0u;
    nt_light_reset(&g_lights, (!alive || eyes) ? 0.5f : 1.0f);
    both[0] = coop ? nt_entity_get_const(&g_game.entities, g_game.player) : (alive ? player : NULL);
    both[1] = coop ? nt_entity_get_const(&g_game.entities, g_game.partner.player) : NULL;
    for (i = 0u; i < 2u; ++i) /* Player and Revive: 45 (Eyes 80) lit, 130 dim */
        if (both[i])
            add_light(both[i]->x * NT_WORLD_SCALE - camera_x, both[i]->y * NT_WORLD_SCALE - camera_y,
                eyes ? 80.0f : 45.0f, 130.0f, 4u);
    if (!g_world_tiles_ready || !nt_area_is_dark(current_area_id())) return;
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *prop = &g_world_props.prop_storage[i];
        float x, y, inner = 30.0f, outer = 90.0f;
        if (!g_world_props.prop_used[i] || !prop->def || prop->dead) continue;
        if (strcmp(prop->def->name, "Terminal") == 0) {
            inner = 20.0f;
            outer = 60.0f;
        } else if (strcmp(prop->def->name, "Torch") != 0 && strcmp(prop->def->name, "Barrel") != 0 &&
            strcmp(prop->def->name, "Crystal") != 0) {
            continue;
        }
        x = prop->x * NT_WORLD_SCALE - camera_x;
        y = prop->y * NT_WORLD_SCALE - camera_y;
        if (x > -outer && y > -outer && x < 400.0f + outer && y < 240.0f + outer)
        {
            if (strcmp(prop->def->name, "Crystal") == 0) nt_light_add(&g_lights, x, y, inner, outer);
            else add_light(x, y, inner, outer, 4u);
        }
    }
    add_floor_lights(camera_x, camera_y);
    /* TopDecalCave (caves): glowing crystals on the walls. */
    if (current_area_id() == 4 || current_area_id() == 104)
        for (i = 0u; i < g_world_props.top_decal_count; ++i)
            nt_light_add(&g_lights,
                g_world_props.top_decals[i].x * NT_WORLD_SCALE - camera_x,
                (g_world_props.top_decals[i].y - 8.0f) * NT_WORLD_SCALE - camera_y, 45.0f, 120.0f);
    if (g_game.vault_pickup_active) /* CrownPickup */
        nt_light_add(&g_lights, g_game.vault_pickup_x * NT_WORLD_SCALE - camera_x,
            g_game.vault_pickup_y * NT_WORLD_SCALE - camera_y, 32.0f, 72.0f);
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) { /* HyperCrystal */
        const NtGameBoss *boss = &g_game.boss_storage[i];
        if (!g_game.boss_used[i] || !boss->active || boss->dead || boss->boss_id != NT_BOSS_HYPER_CRYSTAL)
            continue;
        nt_light_add(&g_lights, boss->x * NT_WORLD_SCALE - camera_x,
            boss->y * NT_WORLD_SCALE - camera_y,
            30.0f + boss->orbit_dist / 10.0f, 30.0f + boss->orbit_dist);
    }
}

/* Subtractive surface of the GML: hard-edged circles drawn as 2 px rows, like its 320x240 surface. */
static void draw_darkness(void)
{
    enum { ROW = 2 };
    static NtLightSpan spans[NT_LIGHT_SPAN_CAPACITY];
    int row;
    if (!nt_area_is_dark(current_area_id())) return;
    for (row = 0; row < 240; row += ROW) {
        const unsigned n = nt_light_row(&g_lights, (float)row + 1.0f, 400.0f,
            spans, NT_LIGHT_SPAN_CAPACITY);
        unsigned i;
        for (i = 0u; i < n; ++i) {
            const float x0 = floorf(spans[i].x0 * 0.5f + 0.5f) * 2.0f;
            const float x1 = floorf(spans[i].x1 * 0.5f + 0.5f) * 2.0f;
            if (x1 <= x0) continue;
            /* depth 0: later sprites (crosshair) stay on top */
            C2D_DrawRectSolid(x0, (float)row, 0.0f, x1 - x0, (float)ROW,
                C2D_Color32(0, 0, 0, (u8)(spans[i].darkness * 255.0f)));
        }
    }
}

/* scrDarkness: sewer styleb floors glow (draw_circle r=32 at the tile centre). */
static void add_floor_lights(float camera_x, float camera_y)
{
    const int area = current_area_id();
    const float tile = TILE_SIZE * NT_WORLD_SCALE;
    int x, y;
    if ((area != 2 && area != 102) || !g_world_tiles_ready || !g_game.tiles) return;
    for (y = (int)floorf(camera_y / tile) - 1; y <= (int)floorf((camera_y + 240.0f) / tile) + 1; ++y) {
        for (x = (int)floorf(camera_x / tile) - 1; x <= (int)floorf((camera_x + 400.0f) / tile) + 1; ++x) {
            size_t idx;
            if (x < 0 || y < 0 || x >= (int)g_game.map_width || y >= (int)g_game.map_height) continue;
            idx = (size_t)y * (size_t)g_game.map_width + (size_t)x;
            if (g_game.tiles[idx] != NT_TILE_FLOOR ||
                !(g_world_tiles.floor_meta[idx] & NT_FLOOR_META_STYLEB_BIT)) continue;
            nt_light_add(&g_lights, (float)x * tile + 16.0f - camera_x,
                (float)y * tile + 16.0f - camera_y, 0.0f, 32.0f);
        }
    }
}

static bool g_shadow_pass; /* nt_game_draw runs once only to lay the shadows (BackCont/scrShadows) */

/* scrShadows stacks every shadow on one surface, so two that cross are no darker than one. Here
   they share a depth and only pass the depth test once per pixel. */
static void shadows_begin(void)
{
    C2D_Flush();
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}

/* Takes the depth back down: the scene keeps drawing at depth 0. */
static void shadows_end(void)
{
    C2D_Flush();
    C3D_DepthTest(true, GPU_ALWAYS, GPU_WRITE_DEPTH);
    C2D_DrawRectSolid(0.0f, 0.0f, -0.99f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, 255));
    C2D_Flush();
    C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
}

static uint32_t area_shadow_color(int area)
{
    switch (area) { /* scrAreaGetShadowColor */
    case 2: return C2D_Color32(0x08, 0x0d, 0x01, 102);
    case 4: return C2D_Color32(0x06, 0x02, 0x0c, 102);
    case 5: return C2D_Color32(0x0e, 0x13, 0x44, 102);
    case 7: return C2D_Color32(0x0d, 0x01, 0x01, 102);
    case 100: return C2D_Color32(0x00, 0x03, 0x0e, 102);
    case 101: return C2D_Color32(0x01, 0x2b, 0x43, 102);
    case 102: return C2D_Color32(0x09, 0x00, 0x12, 102);
    case 103: case 107: return C2D_Color32(0x12, 0x00, 0x14, 102);
    case 104: return C2D_Color32(0x42, 0x00, 0x00, 102);
    case 105: return C2D_Color32(0x14, 0x00, 0x01, 102);
    case 106: return C2D_Color32(0x00, 0x24, 0x8c, 102);
    default: return C2D_Color32(0, 0, 0, 102);
    }
}

/* spr_shadow / spr_shadow_x / spr_shadow_y of the objects that change hitme's shd24. */
static void shadow_def(const char *name, unsigned *size, float *dx, float *dy)
{
    static const struct { const char *name; uint8_t size; int8_t dx, dy; } defs[] = {
        {"BanditBoss", 32, 0, 4}, {"BigMaggot", 32, 0, 0}, {"BigSkull", 32, 0, 0}, {"Crab", 48, 0, 0},
        {"CrownGuardian", 24, 0, 4}, {"DogGuardian", 64, 0, 7}, {"ExploGuardian", 32, 0, 8},
        {"FireBaller", 32, 0, 0}, {"SuperFireBaller", 32, 0, 0}, {"FrogQueen", 64, 0, 8},
        {"GoldScorpion", 32, 0, 4}, {"GoldSnowTank", 32, 0, 3}, {"Guardian", 24, 0, 4},
        {"HyperCrystal", 64, 0, 16}, {"Jock", 32, 0, 0}, {"JungleFly", 32, 0, 0}, {"Last", 48, 0, 0},
        {"Maggot", 16, 0, 0}, {"RadMaggot", 16, 0, 0}, {"PopoFreak", 32, 0, 4}, {"Ratking", 32, 0, 4},
        {"RhinoFreak", 24, -2, 4}, {"Salamander", 32, 0, 0}, {"Scorpion", 32, 0, 4},
        {"ScrapBoss", 96, 0, 0}, {"BecomeScrapBoss", 96, 0, 0}, {"SnowBot", 24, 0, 1},
        {"SnowTank", 32, 0, 5}, {"Van", 96, 0, -8}, {"LaserCrystal", 24, 0, 4},
        {"InvLaserCrystal", 24, 0, 4}, {"LightningCrystal", 24, 0, 4}, {"Anchor", 48, 0, 0},
        {"BigDogMissile", 24, 0, 3}, {"ScrapBossMissile", 24, 0, 3},
        {"SnowBotCar", 24, 0, 1}, {"SnowBotRedCar", 24, 0, 1}, {"ProtoStatue", 64, 0, 9},
        {"LastIntro", 24, 0, 4}, {"ProtoChest", 24, 0, -1}
    };
    size_t i;
    *size = 24u; *dx = 0.0f; *dy = 0.0f;
    for (i = 0u; i < sizeof(defs) / sizeof(defs[0]); ++i)
        if (name && strcmp(name, defs[i].name) == 0) {
            *size = defs[i].size; *dx = (float)defs[i].dx; *dy = (float)defs[i].dy;
            return;
        }
}

/* One shd* sprite with its GML origin; x and y in screen pixels. */
static void draw_shadow_sprite(unsigned size, float sx, float sy)
{
    static const struct { uint8_t size, origin_y; uint16_t frame; } sheets[] = {
        {16, 8, NT_EXTRA_SHD16_FRAME}, {24, 12, NT_EXTRA_SHD24_FRAME}, {32, 20, NT_EXTRA_SHD32_FRAME},
        {48, 24, NT_EXTRA_SHD48_FRAME}, {64, 48, NT_EXTRA_SHD64_FRAME}, {96, 48, NT_EXTRA_SHD96_FRAME}
    };
    unsigned i;
    C2D_Sprite sp;
    C2D_ImageTint tint;
    if (!extra_sheet() || sx < -64.0f || sx > 464.0f || sy < -64.0f || sy > 304.0f) return;
    for (i = 0u; i < sizeof(sheets) / sizeof(sheets[0]); ++i) {
        if (sheets[i].size != size) continue;
        C2D_SpriteFromSheet(&sp, extra_sheet(), sheets[i].frame);
        if (!sp.image.subtex) return;
        C2D_SpriteSetCenter(&sp, 0.5f, (float)sheets[i].origin_y / (float)size);
        C2D_SpriteSetPos(&sp, floorf(sx), floorf(sy));
        C2D_SpriteSetScale(&sp, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetDepth(&sp, SHADOW_DEPTH);
        C2D_PlainImageTint(&tint, area_shadow_color(current_area_id()), 1.0f);
        C2D_DrawSpriteTinted(&sp, &tint);
        return;
    }
}

/* The shadow of an object at a world position. */
static void draw_named_shadow(const DrawContext *context, const char *name, float x, float y)
{
    unsigned size;
    float dx, dy;
    shadow_def(name, &size, &dx, &dy);
    draw_shadow_sprite(size, (x + dx) * NT_WORLD_SCALE - context->camera_x,
        (y + dy) * NT_WORLD_SCALE - context->camera_y);
}

static void draw_entity_shadow(const DrawContext *context, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y)
{
    const float sx = x * NT_WORLD_SCALE - context->camera_x, sy = y * NT_WORLD_SCALE - context->camera_y;
    switch (kind) {
    case NT_GAME_DRAW_ENEMY:
        if (name && (strcmp(name, "SnowBotCar") == 0 || strcmp(name, "SnowBotRedCar") == 0))
            draw_shadow_sprite(32u, sx, sy); /* the car's, besides the bot's own */
        draw_named_shadow(context, name, x, y);
        break;
    case NT_GAME_DRAW_PLAYER: case NT_GAME_DRAW_PARTNER: case NT_GAME_DRAW_ALLY:
        draw_named_shadow(context, name, x, y);
        break;
    case NT_GAME_DRAW_CHEST: case NT_GAME_DRAW_ROGUE_CHEST: /* chestprop; ChestOpen and the giant ones have none */
        if (name && strncmp(name, "Giant", 5u) == 0) break;
        if (name && strcmp(name, "BigWeaponChest") == 0) {
            draw_shadow_sprite(32u, sx, sy);
            draw_shadow_sprite(32u, sx, sy - NT_WORLD_SCALE);
        } else draw_shadow_sprite(24u, sx, sy - NT_WORLD_SCALE);
        break;
    case NT_GAME_DRAW_CAR_THROW: case NT_GAME_DRAW_RED_CAR_THROW: /* CarThrow is a prop too */
        draw_shadow_sprite(32u, sx, sy);
        draw_shadow_sprite(24u, sx, sy);
        break;
    case NT_GAME_DRAW_CROWN:
        draw_shadow_sprite(16u, sx, sy + 3.0f * NT_WORLD_SCALE);
        break;
    case NT_GAME_DRAW_CRYSTAL_SHIELD: /* image_speed 0: open, not vanishing; emitted at y - 2 */
        if (state != NT_GAME_STATE_FADE) draw_shadow_sprite(64u, sx, sy + 4.0f * NT_WORLD_SCALE);
        break;
    default:
        break;
    }
}

/* with hitme, for what nt_game_draw does not emit at ground level: bosses, flying Ravens, props
   and the secret-route structures. */
static void draw_static_shadows(const DrawContext *context)
{
    size_t i;
    for (i = 0u; i < NT_GAME_BOSS_CAPACITY; ++i) {
        const NtGameBoss *boss = &g_game.boss_storage[i];
        const NtBossData *data;
        if (!g_game.boss_used[i] || !boss->active) continue;
        if (boss->dead && boss->boss_id != NT_BOSS_SCRAP) continue; /* only BigDogExplo keeps one */
        data = nt_boss_by_id(boss->boss_id);
        if (data) draw_named_shadow(context, data->gml_name, boss->x, boss->y); /* z only lifts the sprite */
    }
    for (i = 0u; i < NT_GAME_ENEMY_CAPACITY; ++i) { /* RavenFly: on the ground, below the bird */
        const NtGameEnemy *enemy = &g_game.enemy_storage[i];
        const NtEntity *body;
        if (!g_game.enemy_used[i] || !enemy->flight_phase ||
            !enemy->source || strcmp(enemy->source->name, "Raven") != 0) continue;
        body = nt_entity_get_const(&g_game.entities, enemy->entity);
        if (body) draw_named_shadow(context, "Raven", body->x, body->y);
    }
    for (i = 0u; i < NT_WORLD_PROP_CAPACITY; ++i) {
        const NtWorldProp *p = &g_world_props.prop_storage[i];
        const char *name;
        float px, py;
        if (!g_world_props.prop_used[i] || !p->def || p->dead) continue;
        px = p->x * NT_WORLD_SCALE - context->camera_x;
        py = p->y * NT_WORLD_SCALE - context->camera_y;
        if (px < -64.0f || px > 464.0f || py < -64.0f || py > 304.0f) continue;
        name = p->def->name;
        if (strcmp(name, "Trap") == 0 || strcmp(name, "CrownPed") == 0 || /* not hitme */
            strcmp(name, "VaultStatue") == 0 || strcmp(name, "StreetLight") == 0 || /* mskNone, invisible */
            (strcmp(name, "BigGeneratorInactive") == 0 && !g_game.throne_active)) continue;
        draw_named_shadow(context, name, p->x, p->y);
    }
    if (g_game.proto_statue_active && !g_game.proto_statue_dead)
        draw_named_shadow(context, "ProtoStatue", g_game.proto_statue_x, g_game.proto_statue_y);
    if (g_game.venus_car_active && g_game.venus_car_repaired)
        draw_named_shadow(context, "CarVenusFixed", g_game.venus_car_x, g_game.venus_car_y);
    if (g_game.vault_pickup_active)
        draw_shadow_sprite(16u, g_game.vault_pickup_x * NT_WORLD_SCALE - context->camera_x,
            (g_game.vault_pickup_y + 3.0f) * NT_WORLD_SCALE - context->camera_y);
}

static void draw_game_entity(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    if (g_shadow_pass) {
        const DrawContext *ctx = (const DrawContext *)user;
        draw_entity_shadow(ctx, kind, name, state, x, y);
        return;
    }
    if (kind == NT_GAME_DRAW_THRONE2_PROP && name && strcmp(name, "IceFlower") == 0) {
        const DrawContext *ctx = (const DrawContext *)user;
        draw_ice_flower(floorf(x * NT_WORLD_SCALE - ctx->camera_x), floorf(y * NT_WORLD_SCALE - ctx->camera_y));
        return;
    }
    draw_game_entity_real(user, kind, name, state, x, y, angle, image_index);
}

/* One function draws each kind, found in a table by its kind. It returns true when it drew everything;
   false leaves the common sprite tail to run. */
typedef struct NtDrawArgs {
    const DrawContext *context;
    NtGameDrawKind kind;
    const char *name;
    NtGameDrawState state;
    float angle;
    float image_index;
    float sx;
    float sy;
    const C2D_Sprite *source;
    bool ready;
} NtDrawArgs;

static void draw_game_entity_real(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index);

/* From here on, what the entities draw can also be kept for the bloom. */
#define C2D_DrawSprite draw_sprite_glowing
#include "draw_actors.inc"
#include "draw_shots.inc"
#include "draw_beams.inc"
#include "draw_loot.inc"
#include "draw_effects.inc"

typedef bool (*NtDrawFunction)(NtDrawArgs *self);

static const NtDrawFunction k_draw_functions[] = {
    [NT_GAME_DRAW_DEBUG_DUMMY] = draw_debug_dummy,
    [NT_GAME_DRAW_PORTAL] = draw_portal,
    [NT_GAME_DRAW_ENEMY] = draw_enemy_group,
    [NT_GAME_DRAW_CORPSE] = draw_enemy_group,
    [NT_GAME_DRAW_ENEMY_WEAPON] = draw_enemy_weapon,
    [NT_GAME_DRAW_ENEMY_SIGHT] = draw_enemy_sight,
    [NT_GAME_DRAW_ENEMY_EXPLOSION] = draw_enemy_explosion,
    [NT_GAME_DRAW_PLASMA_IMPACT] = draw_plasma_impact,
    [NT_GAME_DRAW_ENEMY_SLASH] = draw_enemy_slash,
    [NT_GAME_DRAW_FLOOR_EXPLOSION] = draw_floor_explosion,
    [NT_GAME_DRAW_ENEMY_BULLET1] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET2] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET3] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_BULLET4] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_FIRED_MAGGOT] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_IDPD_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SLUG] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_PLASMA] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_JOCK_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_GOLD_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_ROCKET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_FIREBALL] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_GUARDIAN_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_LASER] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_CAR_THROW] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_RED_CAR_THROW] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SLASH] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SHIELD] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_SHIELD] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_FLAME] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_SHIELD_END] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ELITE_SHIELD_END] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_PLAYER_BUBBLE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_BUBBLE_POP] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_OASIS_BUBBLE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_POPO_NADE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_ENEMY_FLAK] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_TRAP_FIRE] = draw_enemy_bullet1_group,
    [NT_GAME_DRAW_BULLET_HIT] = draw_bullet_hit,
    [NT_GAME_DRAW_PLAYER] = draw_player,
    [NT_GAME_DRAW_PLAYER_PROJ] = draw_player_proj,
    [NT_GAME_DRAW_SMOKE] = draw_smoke_group,
    [NT_GAME_DRAW_BOLT_TRAIL] = draw_smoke_group,
    [NT_GAME_DRAW_PLASMA_TRAIL] = draw_smoke_group,
    [NT_GAME_DRAW_DUST] = draw_smoke_group,
    [NT_GAME_DRAW_MELEE_HIT_WALL] = draw_smoke_group,
    [NT_GAME_DRAW_DEFLECT] = draw_smoke_group,
    [NT_GAME_DRAW_FEATHER] = draw_smoke_group,
    [NT_GAME_DRAW_LEAF] = draw_smoke_group,
    [NT_GAME_DRAW_SHOT_SHELL] = draw_smoke_group,
    [NT_GAME_DRAW_PICKUP_FADE] = draw_pickup_fade,
    [NT_GAME_DRAW_BULLET] = draw_bullet,
    [NT_GAME_DRAW_PELLET] = draw_pellet,
    [NT_GAME_DRAW_HEAVY_SHELL] = draw_heavy_shell,
    [NT_GAME_DRAW_SHELL] = draw_shell,
    [NT_GAME_DRAW_BOLT] = draw_bolt_group,
    [NT_GAME_DRAW_GRENADE] = draw_bolt_group,
    [NT_GAME_DRAW_PLASMA] = draw_bolt_group,
    [NT_GAME_DRAW_SLASH] = draw_bolt_group,
    [NT_GAME_DRAW_HEAVY_SLASH] = draw_bolt_group,
    [NT_GAME_DRAW_PICKUP] = draw_pickup,
    [NT_GAME_DRAW_CHEST] = draw_chest,
    [NT_GAME_DRAW_CHEST_OPEN] = draw_chest_open,
    [NT_GAME_DRAW_CHEST_FX_OPEN] = draw_chest_fx_open,
    [NT_GAME_DRAW_REVIVE_CIRCLE] = draw_revive_circle,
    [NT_GAME_DRAW_RAD] = draw_rad_group,
    [NT_GAME_DRAW_BIG_RAD] = draw_rad_group,
    [NT_GAME_DRAW_RAD_EAT] = draw_rad_group,
    [NT_GAME_DRAW_LEVEL_UP] = draw_rad_group,
    [NT_GAME_DRAW_SMALL_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_GREEN_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_MEAT_EXPLOSION] = draw_small_explosion_group,
    [NT_GAME_DRAW_BLOOD_STREAK] = draw_small_explosion_group,
    [NT_GAME_DRAW_SCORCHMARK] = draw_small_explosion_group,
    [NT_GAME_DRAW_MELT_SPLAT] = draw_small_explosion_group,
    [NT_GAME_DRAW_MELT_SPLAT_BIG] = draw_small_explosion_group,
    [NT_GAME_DRAW_MELT_GHOST] = draw_small_explosion_group,
    [NT_GAME_DRAW_BIG_GUARDIAN_BULLET] = draw_big_guardian_bullet,
    [NT_GAME_DRAW_LH_BOUNCER] = draw_lh_bouncer,
    [NT_GAME_DRAW_MOM_BALL] = draw_mom_ball,
    [NT_GAME_DRAW_WIN] = draw_win,
    [NT_GAME_DRAW_THRONE2_PROP] = draw_throne2_prop,
    [NT_GAME_DRAW_NOTHING2_APPEAR] = draw_nothing2_appear,
    [NT_GAME_DRAW_THRONE2_BALL] = draw_throne2_ball,
    [NT_GAME_DRAW_GUARDIAN_SPAWN] = draw_guardian_spawn,
    [NT_GAME_DRAW_FROG_HEAL] = draw_frog_heal,
    [NT_GAME_DRAW_ACID_STREAK] = draw_acid_streak,
    [NT_GAME_DRAW_BIG_GUARDIAN_SPAWN] = draw_big_guardian_spawn,
    [NT_GAME_DRAW_THRONE_VOLLEY] = draw_throne_volley,
    [NT_GAME_DRAW_BOSS] = draw_boss,
    [NT_GAME_DRAW_BOSS_GUN] = draw_boss_gun,
    [NT_GAME_DRAW_YUNG_CUZ] = draw_yung_cuz,
    [NT_GAME_DRAW_BOSS_BLUE_FIRE] = draw_boss_blue_fire_group,
    [NT_GAME_DRAW_VAN_FLAME] = draw_van_flame,
    [NT_GAME_DRAW_FISH_BOOST] = draw_fish_boost,
    [NT_GAME_DRAW_BIGDOG_MISSILE] = draw_boss_blue_fire_group,
    [NT_GAME_DRAW_CRYSTAL_SHIELD] = draw_crystal_shield_group,
    [NT_GAME_DRAW_MIND_POWER] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROBOT_EAT] = draw_crystal_shield_group,
    [NT_GAME_DRAW_MONEY_FX] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE_KILL] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_AMMO] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_EXPLOSION] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE_SEED] = draw_crystal_shield_group,
    [NT_GAME_DRAW_TANGLE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_BULLET] = draw_crystal_shield_group,
    [NT_GAME_DRAW_HORROR_BULLET] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ROGUE_STRIKE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_GUN] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ALLY_DAMAGE] = draw_crystal_shield_group,
    [NT_GAME_DRAW_ZAP] = draw_zap_group,
    [NT_GAME_DRAW_ZAP_SPAWN] = draw_zap_group,
    [NT_GAME_DRAW_ZAP_HIT] = draw_zap_group,
    [NT_GAME_DRAW_ENEMY_ZAP] = draw_enemy_zap,
    [NT_GAME_DRAW_DISC_TRAIL] = draw_disc_trail,
    [NT_GAME_DRAW_LASER_BRAIN] = draw_laser_brain,
    [NT_GAME_DRAW_IMPACT] = draw_impact,
    [NT_GAME_DRAW_INSPECTOR_CONTROL] = draw_inspector_control,
    [NT_GAME_DRAW_HEAL_FX] = draw_heal_fx,
    [NT_GAME_DRAW_LASER_SPARK] = draw_laser_spark,
    [NT_GAME_DRAW_THROW_HIT] = draw_throw_hit,
    [NT_GAME_DRAW_CURSE] = draw_curse,
    [NT_GAME_DRAW_CROWN] = draw_crown,
    [NT_GAME_DRAW_GOLD_SPARKLE] = draw_gold_sparkle,
    [NT_GAME_DRAW_LASER_CHARGE] = draw_laser_charge,
    [NT_GAME_DRAW_PLAYER_LASER_BEAM] = draw_player_laser_beam,
    [NT_GAME_DRAW_ENEMY_LASER_BEAM] = draw_enemy_laser_beam,
    [NT_GAME_DRAW_ENEMY_LIGHTNING] = draw_enemy_lightning,
    [NT_GAME_DRAW_RAVEN_FLIGHT] = draw_raven_flight,
    [NT_GAME_DRAW_GROUND_FLAME] = draw_ground_flame,
    [NT_GAME_DRAW_TOXIC_GAS] = draw_toxic_gas,
    [NT_GAME_DRAW_POPO_EXPLOSION] = draw_popo_explosion,
    [NT_GAME_DRAW_IDPD_PORTAL] = draw_idpd_portal,
};

static void draw_game_entity_real(void *user, NtGameDrawKind kind, const char *name,
    NtGameDrawState state, float x, float y, float angle, float image_index)
{
    const DrawContext *context = (const DrawContext *)user;
    float sx = x * NT_WORLD_SCALE - context->camera_x;
    float sy = y * NT_WORLD_SCALE - context->camera_y;
    const C2D_Sprite *source = NULL;
    if (kind == NT_GAME_DRAW_PARTNER) { /* co-op: draw with the partner's own race, skin and weapon */
        nt_game_draw_swap_partner(&g_game, true);
        draw_game_entity_real(user, NT_GAME_DRAW_PLAYER, name, state, x, y, angle, image_index);
        nt_game_draw_swap_partner(&g_game, false);
        return;
    }
    collect_light(kind, name, sx, sy);
    collect_glow(kind, name, sx, sy);
    bool ready = false;
    {
        NtDrawArgs self;
        self.context = context;
        self.kind = kind;
        self.name = name;
        self.state = state;
        self.angle = angle;
        self.image_index = image_index;
        self.sx = sx;
        self.sy = sy;
        self.source = source;
        self.ready = ready;
        if ((size_t)kind < sizeof(k_draw_functions) / sizeof(k_draw_functions[0]) && k_draw_functions[kind] &&
            k_draw_functions[kind](&self)) return;
        sx = self.sx; sy = self.sy; source = self.source; ready = self.ready;
    }
    if (source && ready && source->image.subtex) {
        C2D_Sprite sprite = *source;
        /* Draw Bullet1 / Bullet2 at native 1:1 GML pixel dimensions (not stretched 16x16). */
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, sx, sy);
        C2D_SpriteSetScale(&sprite, NT_WORLD_SCALE, NT_WORLD_SCALE);
        C2D_SpriteSetRotation(&sprite, -angle * 0.01745329252f);
        C2D_DrawSprite(&sprite);
    } else if (kind == NT_GAME_DRAW_PLAYER) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, nt_base_character.body_radius,
            C2D_Color32(70, 200, 255, 255));
    } else if (kind == NT_GAME_DRAW_BULLET || kind == NT_GAME_DRAW_PELLET) {
        C2D_DrawCircleSolid(sx, sy, 0.2f, 2.0f, C2D_Color32(255, 220, 120, 255));
    }
}
#undef C2D_DrawSprite
