/* Rain, snow and fog. Part of main.c: it is included from there and is not compiled on its own. */

/* Breath in Frozen City (BackCont/Alarm_0.gml, Breath/Create_0.gml: 6 frames at 0.4, alpha 0.8). */
static struct { float x, y, frame; bool active, left; } g_breath[NT_MAX_PLAYERS];

static unsigned g_breath_ticks;

static void step_breath(int area, bool roll)
{
    unsigned i;
    for (i = 0u; i < NT_MAX_PLAYERS; ++i) {
        const NtEntity *body = nt_game_player_n(&g_game, i);
        const uint8_t race = i ? g_game.players[i].race_id : g_game.player_race_id;
        float max_hp, chance = 1.0f;
        if (area != 5 || !body) { g_breath[i].active = false; continue; }
        if (g_breath[i].active && (g_breath[i].frame += 0.4f) >= 6.0f) g_breath[i].active = false;
        if (!roll || race == NT_RACE_ROBOT || race == NT_RACE_PLANT) continue;
        max_hp = i ? (float)g_game.players[i].max_hp : g_game.player_max_hp;
        if (nt_game_has_mutation(&g_game, NT_MUT_STRESS) && max_hp > 0.0f)
            chance += fminf(fmaxf((float)body->hp / max_hp, 0.0f), 1.0f) * 2.0f;
        if ((float)(rand() % 5000) >= chance * 100.0f) continue; /* random(50) < chance */
        g_breath[i].x = body->x; g_breath[i].y = body->y; g_breath[i].frame = 0.0f;
        g_breath[i].left = g_breath_face_left[i];
        g_breath[i].active = true;
    }
}

static void draw_breath(float left, float top, float depth)
{
    const NtPortalAtlasEntry *entry = nt_portal_atlas_find("Breath");
    unsigned i;
    if (!entry || !entry->idle_count || !g_portal_sheet) return;
    for (i = 0u; i < NT_MAX_PLAYERS; ++i) {
        C2D_Sprite sprite;
        C2D_ImageTint tint;
        if (!g_breath[i].active) continue;
        C2D_SpriteFromSheet(&sprite, g_portal_sheet,
            entry->idle_frame + (unsigned)g_breath[i].frame % entry->idle_count);
        if (!sprite.image.subtex) continue;
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, floorf(g_breath[i].x - left + 0.5f), floorf(g_breath[i].y - top + 0.5f));
        C2D_SpriteSetScale(&sprite, g_breath[i].left ? -1.0f : 1.0f, 1.0f);
        C2D_SpriteSetDepth(&sprite, depth);
        C2D_AlphaImageTint(&tint, 0.8f);
        C2D_DrawSpriteTinted(&sprite, &tint);
    }
}

/* Fireflies in the vault (BackCont/Alarm_0.gml, FireFly/Create_0.gml: 13 frames at 0.4). */
#define FIREFLY_MAX 8u
static struct { float x, y, frame; bool active, left; } g_firefly[FIREFLY_MAX];
static int g_firefly_alarm;

static void step_fireflies(int area, float left, float top, NtWeatherFloorFn is_floor)
{
    unsigned i;
    float px, py;
    for (i = 0u; i < FIREFLY_MAX; ++i)
        if (area != 100 || (g_firefly[i].active && (g_firefly[i].frame += 0.4f) >= 13.0f))
            g_firefly[i].active = false;
    if (area != 100 || --g_firefly_alarm > 0) return;
    g_firefly_alarm = (1 + rand() % 61) / 2;
    px = floorf((left + (float)(rand() % 400)) / 32.0f) * 32.0f;
    py = floorf((top + (float)(rand() % 240)) / 32.0f) * 32.0f;
    /* Only over open floor: the tile and its four neighbours. */
    if (!is_floor(NULL, px + 16.0f, py + 16.0f) || !is_floor(NULL, px - 16.0f, py + 16.0f) ||
        !is_floor(NULL, px + 48.0f, py + 16.0f) || !is_floor(NULL, px + 16.0f, py - 16.0f) ||
        !is_floor(NULL, px + 16.0f, py + 48.0f)) return;
    for (i = 0u; i < FIREFLY_MAX; ++i) if (!g_firefly[i].active) {
        g_firefly[i].x = px + (float)(rand() % 32);
        g_firefly[i].y = py + (float)(rand() % 32);
        g_firefly[i].frame = 0.0f;
        g_firefly[i].left = (rand() & 1) != 0;
        g_firefly[i].active = true;
        return;
    }
}

static void draw_fireflies(float left, float top, float depth)
{
    unsigned i;
    if (!g_mutation_sheet || !nt_mutation_atlas.fire_fly_count) return;
    for (i = 0u; i < FIREFLY_MAX; ++i) {
        C2D_Sprite sprite;
        if (!g_firefly[i].active) continue;
        C2D_SpriteFromSheet(&sprite, g_mutation_sheet, nt_mutation_atlas.fire_fly_frame +
            (unsigned)g_firefly[i].frame % nt_mutation_atlas.fire_fly_count);
        if (!sprite.image.subtex) continue;
        C2D_SpriteSetCenter(&sprite, 0.5f, 0.5f);
        C2D_SpriteSetPos(&sprite, floorf(g_firefly[i].x - left + 4.5f), floorf(g_firefly[i].y - top + 8.5f));
        C2D_SpriteSetScale(&sprite, g_firefly[i].left ? -1.0f : 1.0f, 1.0f);
        C2D_SpriteSetDepth(&sprite, depth);
        C2D_DrawSprite(&sprite);
    }
}

static void update_weather(NtWeather *weather, int area, u64 *last_ms, float left, float top,
    NtWeatherFloorFn is_floor, bool running)
{
    const u64 now = osGetTime();
    if (weather->area != area || !weather->rng) {
        nt_weather_init(weather, area, (uint32_t)svcGetSystemTick() | 1u);
        *last_ms = now;
    }
    if (!running || now - *last_ms > 200u) *last_ms = running ? now - 200u : now;
    while (running && now - *last_ms >= 33u) {
        nt_weather_step(weather, left, top, 400.0f, 240.0f, is_floor, NULL);
        step_breath(area, (++g_breath_ticks & 1u) == 0u); /* alarm[0] = 2 */
        step_fireflies(area, left, top, is_floor);
        *last_ms += 33u;
        if (weather->drip_sound)
            nt_sfx_push(&g_game.sfx, NT_SND_sndSewerDrip, NT_SFX_PLAY, 0.1f, 1.0f, 0.0f);
    }
}

static void draw_weather(bool sky, float left, float top, float depth)
{
    static const struct { const char *name; float cx, cy; } styles[NT_WEATHER_KIND_COUNT] = {
        {"Wind", 0.5f, 0.5f}, {"WindNight", 0.5f, 0.5f}, {"SnowFlake", 0.5f, 0.5f},
        {"RainDrop", 0.0f, 1.0f}, {"RainSplash", 0.5f, 0.5f}, {"Drip", 0.5f, 0.875f},
        {"CheeseDrip", 0.5f, 0.875f}, {"CaveSparkle", 0.5f, 0.5f}
    };
    unsigned i;
    if (!sky) { draw_breath(left, top, depth); draw_fireflies(left, top, depth); }
    for (i = 0u; i < NT_WEATHER_CAPACITY; ++i) {
        const NtWeatherParticle *p = &g_weather.particles[i];
        const NtPortalAtlasEntry *entry;
        C2D_Sprite sprite;
        C2D_ImageTint tint;
        float x, y;
        if (!p->active || nt_weather_is_sky(p->kind) != sky) continue;
        x = floorf(p->x + p->dx - left + 0.5f);
        y = floorf(p->y - p->dy - top + 0.5f);
        if (x < -32.0f || y < -32.0f || x > 432.0f || y > 272.0f) continue;
        entry = nt_portal_atlas_find(styles[p->kind].name);
        if (!entry || !entry->idle_count || !g_portal_sheet) continue;
        C2D_SpriteFromSheet(&sprite, g_portal_sheet,
            entry->idle_frame + (unsigned)p->frame % entry->idle_count);
        if (!sprite.image.subtex) continue;
        C2D_SpriteSetCenter(&sprite, styles[p->kind].cx, styles[p->kind].cy);
        C2D_SpriteSetPos(&sprite, x, y);
        C2D_SpriteSetDepth(&sprite, depth);
        C2D_AlphaImageTint(&tint, p->alpha);
        C2D_DrawSpriteTinted(&sprite, &tint);
    }
}

/* TopCont/Draw_0.gml:1-37: a 480x360 haze over the sewers, drifting left, at FOG_ALPHA 0.1. */
static void draw_fog(float left, float top)
{
    static C2D_SpriteSheet sheet;
    const int area = g_game.current_area_id;
    C2D_Sprite sprite;
    C2D_ImageTint tint;
    float x0, y0;
    int i, j;
    if (area != 2 && area != 102) return;
    if (!sheet) sheet = C2D_SpriteSheetLoad("romfs:/gfx/nt3ds_fog.t3x");
    if (!sheet || C2D_SpriteSheetCount(sheet) < 2u) return;
    C2D_SpriteFromSheet(&sprite, sheet, area == 102 ? 1u : 0u);
    if (!sprite.image.subtex) return;
    C2D_AlphaImageTint(&tint, 0.1f);
    x0 = floorf(left / 480.0f) * 480.0f + 480.0f - floorf(fmodf((float)g_game.run_ticks * 0.5f, 480.0f)) - left;
    y0 = floorf(top / 360.0f) * 360.0f - top;
    for (i = -1; i <= 1; ++i)
        for (j = -1; j <= 1; ++j) {
            const float x = floorf(x0 + (float)i * 480.0f), y = floorf(y0 + (float)j * 360.0f);
            if (x >= 400.0f || y >= 240.0f || x + 480.0f <= 0.0f || y + 360.0f <= 0.0f) continue;
            C2D_SpriteSetPos(&sprite, x, y);
            C2D_SpriteSetDepth(&sprite, 0.0f);
            C2D_DrawSpriteTinted(&sprite, &tint);
        }
}
