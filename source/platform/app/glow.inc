/* The glow around shots and beams. Part of main.c: it is included from there and is not compiled on its own. */

/* scrDrawBloom.gml: what glows is drawn a second time, twice as big, additive and at 0.1 alpha.
   collect_glow says whether the sprites of the entity about to be drawn are kept for that. */
static float glow_scale(NtGameDrawKind kind, const char *name)
{
    static const char *const shots[] = {"Bullet", "Shell", "Slug", "Flak", "Plasma", "Lightning", "FlameBall", "TrapFire"};
    unsigned i;
    switch (kind) {
    case NT_GAME_DRAW_PLAYER_PROJ: /* bolts, grenades and blades do not glow */
        if (!name || strstr(name, "Slash")) return 0.0f;
        if (strstr(name, "Disc")) return 1.0f;
        for (i = 0u; i < sizeof(shots) / sizeof(shots[0]); ++i)
            if (strstr(name, shots[i])) return 2.0f;
        return 0.0f;
    case NT_GAME_DRAW_BULLET:
    case NT_GAME_DRAW_PELLET:
    case NT_GAME_DRAW_ALLY_BULLET:
    case NT_GAME_DRAW_PLASMA:
    case NT_GAME_DRAW_PLASMA_IMPACT:
    case NT_GAME_DRAW_ENEMY_BULLET1:
    case NT_GAME_DRAW_ENEMY_BULLET2:
    case NT_GAME_DRAW_ENEMY_BULLET3:
    case NT_GAME_DRAW_ENEMY_BULLET4:
    case NT_GAME_DRAW_ENEMY_FLAK:
    case NT_GAME_DRAW_LH_BOUNCER:
    case NT_GAME_DRAW_IDPD_BULLET:
    case NT_GAME_DRAW_POPO_PLASMA:
    case NT_GAME_DRAW_POPO_SLUG:
    case NT_GAME_DRAW_GUARDIAN_BULLET:
    case NT_GAME_DRAW_EXPLO_GUARDIAN_BULLET:
    case NT_GAME_DRAW_BIG_GUARDIAN_BULLET:
    case NT_GAME_DRAW_THRONE2_BALL:
    case NT_GAME_DRAW_MOM_BALL:
    case NT_GAME_DRAW_HORROR_BULLET:
    case NT_GAME_DRAW_FIREBALL:
    case NT_GAME_DRAW_SMALL_EXPLOSION:
    case NT_GAME_DRAW_ENEMY_EXPLOSION:
    case NT_GAME_DRAW_FLOOR_EXPLOSION:
    case NT_GAME_DRAW_ROGUE_EXPLOSION:
    case NT_GAME_DRAW_GREEN_EXPLOSION:
    case NT_GAME_DRAW_MEAT_EXPLOSION:
    case NT_GAME_DRAW_POPO_EXPLOSION:
    case NT_GAME_DRAW_PORTAL:
    case NT_GAME_DRAW_IDPD_PORTAL:
    case NT_GAME_DRAW_RAD:
    case NT_GAME_DRAW_BIG_RAD:
    case NT_GAME_DRAW_BULLET_HIT:
    case NT_GAME_DRAW_DEFLECT:
    case NT_GAME_DRAW_TRAP_FIRE:
    case NT_GAME_DRAW_BOSS_BLUE_FIRE:
    case NT_GAME_DRAW_TOXIC_GAS:
    case NT_GAME_DRAW_PLASMA_TRAIL: return 2.0f;
    default: return 0.0f;
    }
}

static void collect_glow(NtGameDrawKind kind, const char *name, float x, float y)
{
    const bool seen = x > -48.0f && y > -48.0f && x < 448.0f && y < 288.0f;
    g_glow_capture = seen ? glow_scale(kind, name) : 0.0f;
}

static void push_glow(const C2D_Sprite *sprite, float xscale, float yscale)
{
    if (g_glow_count >= GLOW_CAPACITY) return;
    g_glows[g_glow_count] = *sprite;
    C2D_SpriteScale(&g_glows[g_glow_count], xscale, yscale);
    ++g_glow_count;
}

/* C2D_DrawSprite of everything the game draws (see draw_entity.inc). */
static bool draw_sprite_glowing(const C2D_Sprite *sprite)
{
    if (g_glow_capture > 0.0f) push_glow(sprite, g_glow_capture, g_glow_capture);
    return C2D_DrawSprite(sprite);
}

/* SubTopCont draws the bloom under the wall tops and the colour outside the level. */
static void draw_glows(void)
{
    C2D_ImageTint tint;
    unsigned i;
    if (!g_glow_count) return;
    C2D_AlphaImageTint(&tint, 0.1f);
    blend_additive();
    for (i = 0u; i < g_glow_count; ++i) C2D_DrawSpriteTinted(&g_glows[i], &tint);
    blend_normal();
    g_glow_count = 0u;
}

/* Beams only grow thicker: lasers x3, lightning x2. */
static void draw_beam_glow(const C2D_Sprite *beam, float thickness)
{
    push_glow(beam, 1.0f, thickness);
}
