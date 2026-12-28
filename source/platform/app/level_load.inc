/* Loading an area: its sheets, its level and the change from one to the next. Part of main.c: it is included from there and is not compiled on its own. */

/* GameCont.area is already the destination while a secret portal breaks the level, so every tile
   FloorExplo/Create_0 makes (floor, Wall, Top) uses its art. Compare before and after. */
#define FOREIGN_SIDE 33
static uint8_t g_kind_before[FOREIGN_SIDE * FOREIGN_SIDE];

static int foreign_reach(float radius)
{
    const int reach = (int)(radius / 16.0f) + 4;
    return reach > FOREIGN_SIDE / 2 ? FOREIGN_SIDE / 2 : reach;
}

static void foreign_tiles(float x, float y, float radius, bool mark)
{
    const int reach = foreign_reach(radius), side = reach * 2 + 1;
    int dx, dy;
    for (dy = 0; dy < side; ++dy) {
        for (dx = 0; dx < side; ++dx) {
            const int sx = (int)(x / 16.0f) - reach + dx, sy = (int)(y / 16.0f) - reach + dy;
            size_t i;
            if (sx < 0 || sy < 0 || sx >= (int)g_world_tiles.sub_width ||
                sy >= (int)g_world_tiles.sub_height) continue;
            i = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
            if (!mark) g_kind_before[dy * side + dx] = g_world_tiles.sub_kind[i];
            else if (g_kind_before[dy * side + dx] != g_world_tiles.sub_kind[i] && i / 8u < sizeof(g_foreign_floor))
                g_foreign_floor[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
    }
}

static bool secret_portal_breaking(void)
{
    return g_game.secret_portal_area >= 100 && g_game.secret_portal_area != current_area_id();
}

static bool is_foreign_tile(size_t i)
{
    return i / 8u < sizeof(g_foreign_floor) && (g_foreign_floor[i / 8u] & (1u << (i % 8u)));
}

/* Block of the destination inside the SECRET_EXPLO frames, or -1. */
static int secret_area_index(int area)
{
    static const int areas[6] = { 100, 101, 102, 103, 105, 106 };
    int i;
    for (i = 0; i < 6; ++i) if (areas[i] == area) return i;
    return -1;
}

static void on_world_wall_destroy(void *user, float x, float y, float radius, bool leave_scorch)
{
    (void)user;
    if (!g_world_tiles_ready || (g_debug_map_mode && !g_debug_weapons_mode && !g_debug_bosses_mode && !g_debug_events_mode)) return;
    const bool secret = secret_portal_breaking();
    if (secret) foreign_tiles(x, y, radius, false);
    if (nt_world_tiles_destroy_radius(&g_world_tiles, g_tiles, x, y, radius,
        g_level_seed ^ (uint32_t)x ^ ((uint32_t)y << 16)) > 0u) {
        if (secret) {
            g_foreign_area = g_game.secret_portal_area;
            foreign_tiles(x, y, radius, true);
        }
        nt_world_props_on_terrain_destroyed(&g_world_props, x, y, radius,
            g_level_seed ^ (uint32_t)x, leave_scorch);
    }
}

static bool world_cb_is_walkable(void *user, int sx, int sy)
{
    (void)user;
    if (!g_world_tiles_ready) return false;
    return nt_world_sub_is_walkable(&g_world_tiles, sx, sy);
}

static bool world_cb_is_wall(void *user, int sx, int sy)
{
    (void)user;
    if (!g_world_tiles_ready) return false;
    return nt_world_sub_is_wall(&g_world_tiles, sx, sy);
}

static unsigned world_cb_explode_dead_props(void *user, float cx, float cy,
    float hw, float hh, void (*on_ex)(void *ctx, float x, float y), void *ctx)
{
    (void)user;
    return nt_world_props_explode_dead_in_rect(&g_world_props, cx, cy, hw, hh, on_ex, ctx);
}

static float world_cb_floor_friction(void *user, float x, float y)
{
    (void)user;
    if (!g_world_tiles_ready) return 0.45f;
    return nt_world_tiles_floor_friction(&g_world_tiles, x, y);
}

/* GenCont/Alarm_1.gml:96-117: in a proto vault, four floors tell the story of the area you left. */
static void pick_story_floors(void)
{
    unsigned found = 0u, k;
    size_t i;
    for (k = 0u; k < 4u; ++k) g_story_floor[k] = -1;
    if (current_area_id() != 100 || !g_game.proto_theme) return;
    for (i = 0u; i < MAP_CELLS; ++i) {
        unsigned slot;
        if (g_game.tiles[i] != NT_TILE_FLOOR ||
            (g_world_tiles.floor_meta[i] & NT_FLOOR_META_STYLEB_BIT)) continue;
        slot = found < 4u ? found : (unsigned)rand() % (found + 1u);
        if (slot < 4u) g_story_floor[slot] = (int)i;
        ++found;
    }
}

static void regenerate_level(void)
{
    NtLevelGenConfig config;
    g_level_seed = nt_level_seed(g_seed, (int16_t)current_area_id(),
        (uint8_t)g_subarea, g_loops);
    config.width = MAP_W;
    config.height = MAP_H;
    config.area_id = (int16_t)current_area_id();
    config.subarea = (uint8_t)g_subarea;
    config.loops = g_loops;
    config.seed = g_level_seed;
    {
        unsigned retry;
        g_generation_ok = false;
        if (g_tutorial.active) tutorial_room();
        for (retry = 0; retry < 8u && !g_generation_ok; ++retry) {
            config.seed = nt_level_seed(g_seed + retry, (int16_t)current_area_id(),
                (uint8_t)g_subarea, g_loops);
            g_level_seed = config.seed;
            config.vault_statues = nt_game_vault_statue_count(&g_game);
            g_generation_ok = nt_levelgen_generate(&config,
                g_tiles, MAP_CELLS, g_candidate_flags, MAP_CELLS,
                g_makers, MAKER_CAPACITY, &g_level);
        }
    }
    if (!g_generation_ok) {
        memset(g_tiles, 0, sizeof(g_tiles));
        memset(g_candidate_flags, 0, sizeof(g_candidate_flags));
        g_world_tiles_ready = false;
        return;
    }
    memset(g_foreign_floor, 0, sizeof(g_foreign_floor));
    g_world_tiles_ready = nt_world_tiles_build(&g_world_tiles,
        g_tiles, MAP_W, MAP_H,
        (int16_t)current_area_id(), (uint8_t)g_subarea, g_level_seed,
        g_floor_meta, sizeof(g_floor_meta),
        g_sub_kind, sizeof(g_sub_kind),
        g_sub_meta, sizeof(g_sub_meta));
    nt_world_tiles_apply_styleb(&g_world_tiles, g_candidate_flags);
    {
        const NtAreaParams *ap = current_area_params();
        const uint8_t max_sub = (uint8_t)(ap ? ap->max_subarea : 1u);
        const float start_px = (float)g_level.start_x * 32.0f + 16.0f;
        const float start_py = (float)g_level.start_y * 32.0f + 16.0f;
        if (g_tutorial.active) nt_world_props_init(&g_world_props);
        else {
        nt_world_tiles_add_small_walls(&g_world_tiles, g_tiles, start_px, start_py,
            max_sub, (uint16_t)g_loops, g_level_seed);
        nt_world_props_populate(&g_world_props, &g_world_tiles,
            g_tiles, MAP_W, MAP_H, start_px, start_py,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub, g_level_seed);
        nt_world_props_populate_fixed_structures(&g_world_props,
            (int16_t)current_area_id(), (uint8_t)g_subarea, max_sub,
            start_px, start_py,
            g_level.struct_x0, g_level.struct_y0,
            g_level.struct_x1, g_level.struct_y1, g_level_seed);
        if (current_area_id() == 100 && g_level.vault_statue_count > 0u) {
            nt_world_props_populate_vault_statues(&g_world_props,
                g_level.vault_statue_x, g_level.vault_statue_y,
                g_level.vault_statue_count, (float)g_level.struct_x0 * 32.0f + 16.0f);
        }
        if (current_area_id() == 6) {
            nt_world_props_populate_labs_servers(&g_world_props,
                g_candidate_flags, MAP_W, MAP_H, start_px, start_py, g_level_seed);
        }
        /* GenCont/Destroy_0.gml:68,105-110: arrival PortalClear (64x64, +/-32px walls + TopPot <=20px)
           runs identically on first game start and every area transition (does NOT destroy props). */
        if (nt_world_tiles_portal_clear(&g_world_tiles, g_tiles, start_px, start_py, 32.0f,
                g_level_seed ^ 0xA2210001u) > 0u) {
            nt_world_props_on_terrain_destroyed(&g_world_props, start_px, start_py, 32.0f,
                g_level_seed ^ 0xA2210002u, false);
        }
        nt_world_props_clear_top_decals_near(&g_world_props, start_px, start_py, 20.0f);
        }
    }
    if (g_game_ready) {
        nt_game_set_level(&g_game, g_tiles, MAP_W, MAP_H,
            g_level.start_x, g_level.start_y);
        nt_game_set_area_id(&g_game, (int16_t)current_area_id());
        nt_game_set_world_callbacks(&g_game, on_world_wall_destroy,
            world_cb_is_walkable, world_cb_is_wall, NULL);
        nt_game_set_floor_friction_cb(&g_game, world_cb_floor_friction);
        nt_game_set_explode_props_cb(&g_game, world_cb_explode_dead_props);
        nt_game_reseed(&g_game, g_level_seed);
        {
            const time_t now = time(NULL);
            const struct tm *date = localtime(&now);
            /* UberCont/Other_4.gml:40 */
            g_game.halloween = !g_coop_link && date && date->tm_mon == 9 && date->tm_mday >= 30; /* co-op: each clock differs */
        }
        g_game.tutorial_hold = g_tutorial.active && !g_tutorial.portal ? 1u : 0u;
        if (g_tutorial.active) tutorial_targets();
        else {
            const NtAreaParams *area_params = current_area_params();
            const uint16_t max_sub = area_params ? area_params->max_subarea : 1u;
            (void)nt_game_spawn_level_chests(&g_game, g_candidate_flags, MAP_CELLS,
                (uint16_t)current_area_id(), (uint16_t)g_subarea,
                max_sub, (uint16_t)g_loops, g_level_seed ^ 0xC4E57u);
            /* Never overlap any chest with a world prop! */
            {
                size_t ci;
                for (ci = 0; ci < NT_GAME_PICKUP_CAPACITY; ++ci) {
                    if (g_game.pickup_used[ci] && g_game.pickup_storage[ci].active) {
                        nt_world_props_clear_near(&g_world_props,
                            g_game.pickup_storage[ci].x, g_game.pickup_storage[ci].y, 28.0f);
                    }
                }
            }
            /* Place 16x16 Wall under every Scrapyards Trap (scrPopProps.gml:21,27). */
            if (g_world_tiles_ready && current_area_id() == 3) {
                size_t ti;
                for (ti = 0; ti < NT_WORLD_PROP_CAPACITY; ++ti) {
                    const NtWorldProp *tp = &g_world_props.prop_storage[ti];
                    int sx, sy;
                    size_t sidx;
                    if (!g_world_props.prop_used[ti] || !tp->def || tp->dead) continue;
                    if (strcmp(tp->def->name, "Trap") != 0) continue;
                    sx = (int)floorf(tp->x / 16.0f);
                    sy = (int)floorf(tp->y / 16.0f);
                    if (sx <= 0 || sy <= 0 || sx + 1 >= (int)g_world_tiles.sub_width ||
                        sy + 1 >= (int)g_world_tiles.sub_height) continue;
                    sidx = (size_t)sy * (size_t)g_world_tiles.sub_width + (size_t)sx;
                    g_world_tiles.sub_kind[sidx] = NT_SUB_WALL;
                    g_world_tiles.sub_meta[sidx] = NT_SUB_META_BOT_VIS_BIT;
                }
            }
            (void)nt_game_spawn_area_population(&g_game, g_candidate_flags,
                MAP_CELLS, MAP_W, (int16_t)current_area_id(),
                (uint16_t)g_subarea, max_sub, (uint16_t)g_loops, g_level_seed);
            {
                const NtWorldProp *couch = find_world_prop("VenuzCouch", NULL);
                if (couch) nt_game_seat_cuz(&g_game, couch->x, couch->y);
            }
            place_secret_structures();
            (void)nt_game_unstick_entities(&g_game);
    nt_game_halloween_howl(&g_game, g_subarea);
    nt_game_level_arrival(&g_game, (unsigned)g_subarea);
            pick_story_floors();
        }
    }
}

static void unload_bfx_sheets(void);

static void unload_boss_sheets(void)
{
    unload_bfx_sheets();
    if (g_boss_g2_sheet) { C2D_SpriteSheetFree(g_boss_g2_sheet); g_boss_g2_sheet = NULL; }
    if (g_boss_g1_sheet) { C2D_SpriteSheetFree(g_boss_g1_sheet); g_boss_g1_sheet = NULL; }
    if (g_boss_throne_sheet) { C2D_SpriteSheetFree(g_boss_throne_sheet); g_boss_throne_sheet = NULL; }
    if (g_boss_sheet) { C2D_SpriteSheetFree(g_boss_sheet); g_boss_sheet = NULL; }
}

static C2D_SpriteSheet ensure_boss_sheet(uint8_t sheet_idx)
{
    /* Lazy-load boss atlases on demand so Old 3DS linear RAM is not starved by 6 MiB of idle sheets. */
    C2D_SpriteSheet *slot = (sheet_idx == 3u) ? &g_boss_g2_sheet : (sheet_idx == 2u) ? &g_boss_g1_sheet :
        ((sheet_idx == 1u) ? &g_boss_throne_sheet : &g_boss_sheet);
    const char *path = (sheet_idx == 3u) ? "romfs:/gfx/nt3ds_bosses_g2.t3x" :
        (sheet_idx == 2u) ? nt_boss_fx_atlas.g1_romfs_path :
        ((sheet_idx == 1u) ? nt_boss_throne_atlas_romfs_path : nt_boss_atlas_romfs_path);
    if (!*slot && path) {
        *slot = C2D_SpriteSheetLoad(path);
        if (*slot) {
            C2D_Image img = C2D_SpriteSheetGetImage(*slot, 0);
            if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
        }
    }
    return *slot;
}

static void unload_area_atlas(void)
{
    unsigned fi;
    unload_boss_sheets();
    for (fi = 0u; fi < NT_SHEET_SLOTS; ++fi) {
        if (g_fallback_sheets[fi]) C2D_SpriteSheetFree(g_fallback_sheets[fi]);
        g_fallback_sheets[fi] = NULL;
        g_fallback_area_ids[fi] = -1;
    }
    if (g_world_sheet) C2D_SpriteSheetFree(g_world_sheet);
    g_world_sheet = NULL;
    if (g_sheet) C2D_SpriteSheetFree(g_sheet);
    g_sheet = NULL;
    g_sheet_area = -1;
    if (g_secret_sheet) C2D_SpriteSheetFree(g_secret_sheet);
    g_secret_sheet = NULL;
    if (g_extra_sheet) C2D_SpriteSheetFree(g_extra_sheet);
    g_extra_sheet = NULL;
    if (g_loops_sheet) C2D_SpriteSheetFree(g_loops_sheet);
    g_loops_sheet = NULL;
    g_loops_failed = false;
    g_floor_ready = false;
    g_wall_ready = false;
    g_wall_top_ready = g_player_ready = false;
    g_bullet1_ready = g_bullet2_ready = false;
}

static C2D_SpriteSheet get_fallback_enemy_sheet(int area_id)
{
    const NtAreaAtlas *atlas;
    int slot;
    if (area_id == current_area_id()) return g_sheet;
    atlas = nt_area_atlas_find(area_id);
    if (!atlas || !atlas->romfs_path) return NULL;
    /* A further sheet (2 MiB) only while linear memory allows it. */
    slot = nt_sheet_slot(g_fallback_area_ids, g_fallback_used, area_id, g_render_frame,
        g_fallback_area_ids[0] < 0 || g_fallback_area_ids[1] < 0 ||
        linearSpaceFree() > 5u * 1024u * 1024u);
    if (slot < 0) return NULL;
    g_fallback_used[slot] = g_render_frame;
    if (g_fallback_area_ids[slot] == area_id && g_fallback_sheets[slot])
        return g_fallback_sheets[slot];
    if (g_fallback_sheets[slot]) C2D_SpriteSheetFree(g_fallback_sheets[slot]);
    g_fallback_sheets[slot] = C2D_SpriteSheetLoad(atlas->romfs_path);
    g_fallback_area_ids[slot] = g_fallback_sheets[slot] ? area_id : -1;
    if (g_fallback_sheets[slot]) {
        C2D_Image img = C2D_SpriteSheetGetImage(g_fallback_sheets[slot], 0);
        if (img.tex) C3D_TexSetFilter(img.tex, GPU_NEAREST, GPU_NEAREST);
    }
    return g_fallback_sheets[slot];
}

static C2D_SpriteSheet active_world_sheet(void)
{
    if (g_sheet_override) return g_sheet_override;
    return g_world_sheet ? g_world_sheet : g_sheet;
}

static void load_area_atlas(void)
{
    const NtAreaAtlas *atlas = current_atlas();
    C2D_SpriteSheet wsheet;
    if (!atlas) return;
    g_sheet = C2D_SpriteSheetLoad(atlas->romfs_path);
    if (!g_sheet) return;
    g_sheet_area = current_area_id();
    if (atlas->world_romfs_path) {
        g_world_sheet = C2D_SpriteSheetLoad(atlas->world_romfs_path);
    }
    wsheet = active_world_sheet();
    C2D_SpriteFromSheet(&g_floor_sprite, wsheet, atlas->floor_frame);
    /* Nearest-neighbor filtering eliminates linear atlas texel bleed (black tile seams). */
    if (g_floor_sprite.image.tex)
        C3D_TexSetFilter(g_floor_sprite.image.tex, GPU_NEAREST, GPU_NEAREST);
    C2D_SpriteFromSheet(&g_wall_sprite, wsheet, atlas->wall_frame);
    C2D_SpriteFromSheet(&g_wall_top_sprite, wsheet, atlas->wall_top_frame);
    C2D_SpriteFromSheet(&g_player_sprite, g_sheet, atlas->player_frame);
    if (g_player_sprite.image.tex)
        C3D_TexSetFilter(g_player_sprite.image.tex, GPU_NEAREST, GPU_NEAREST);
    C2D_SpriteFromSheet(&g_bullet1_sprite, g_sheet, atlas->bullet1_frame);
    C2D_SpriteFromSheet(&g_bullet2_sprite, g_sheet, atlas->bullet2_frame);
    g_floor_ready = g_floor_sprite.image.subtex != NULL;
    g_wall_ready = g_wall_sprite.image.subtex != NULL;
    g_wall_top_ready = g_wall_top_sprite.image.subtex != NULL;
    g_player_ready = g_player_sprite.image.subtex != NULL;
    g_bullet1_ready = g_bullet1_sprite.image.subtex != NULL;
    g_bullet2_ready = g_bullet2_sprite.image.subtex != NULL;
}

static unsigned gallery_enemy_total(void)
{
    return (unsigned)nt_area1_enemy_count + 2u; /* + SnowBandit (area 5) + SnowBotRedCar (area 3) */
}

static void sync_gallery_area_atlas(void)
{
    size_t i;
    int target_area = 1;
    const int before = current_area_id();
    if (!g_area_id_count) return;
    if (g_gallery_section == 2u) {
        if (!nt_prop_def_count) return;
        g_gallery_prop %= (unsigned)nt_prop_def_count;
        target_area = nt_prop_defs[g_gallery_prop].primary_area_id;
    } else {
        const unsigned total = gallery_enemy_total();
        if (!total) return;
        g_gallery_enemy %= total;
        if (g_gallery_enemy == (unsigned)nt_area1_enemy_count)
            target_area = 5; /* SnowBandit (Bandit in area 5) */
        else if (g_gallery_enemy == (unsigned)nt_area1_enemy_count + 1u)
            target_area = 3; /* SnowBotRedCar (area 3) */
        else
            target_area = nt_area1_enemy_data[g_gallery_enemy].primary_area_id;
    }
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == target_area) { g_area_index = (int)i; break; }
    if (!g_sheet || before != current_area_id()) {
        unload_area_atlas();
        load_area_atlas();
    }
}

static void enter_sprite_gallery(void)
{
    if (g_gallery_area_saved || !g_area_id_count) return;
    g_gallery_saved_area_index = g_area_index;
    g_gallery_area_saved = true;
    sync_gallery_area_atlas();
}

static void leave_sprite_gallery(void)
{
    if (!g_gallery_area_saved) return;
    g_area_index = g_gallery_saved_area_index;
    g_gallery_area_saved = false;
    unload_area_atlas();
    load_area_atlas();
}

static void begin_area_change(int delta)
{
    const int from = current_area_id();
    g_area_index = (g_area_index + delta + (int)g_area_id_count) %
        (int)g_area_id_count;
    g_subarea = 1;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = true;
    g_transition_stage = 0; g_transition_from = from; g_transition_to = current_area_id();
}

static void reset_run_to_desert_l0(void)
{
    const int from = current_area_id();
    size_t i;
    g_loops = 0u;
    g_subarea = 1;
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == 1) { g_area_index = (int)i; break; }
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = (from != current_area_id());
    g_transition_stage = 0;
    g_transition_from = from;
    g_transition_to = current_area_id();
}

static void advance_world_after_portal(void)
{
    /* Follows objects/GameCont/Other_5.gml:30-116 via core nt_game_resolve_next_stage(). */
    const int from = current_area_id();
    const NtAreaParams *p = nt_area_params_find(from, (unsigned)g_subarea);
    const int max_sub = p ? (int)p->max_subarea : 1;
    int target = 1, next_sub = 1;
    uint32_t next_loops = (uint32_t)g_loops;
    size_t i;
    nt_game_resolve_next_stage(&g_game, from, g_subarea, max_sub, next_loops,
        &target, &next_sub, &next_loops);
    nt_game_on_level_advance(&g_game, (uint16_t)target, (uint16_t)next_sub);
    g_loops = (unsigned)next_loops;
    for (i = 0; i < g_area_id_count; ++i)
        if (g_area_ids[i] == target) { g_area_index = (int)i; break; }
    if (i == g_area_id_count) g_area_index = 0;
    g_subarea = next_sub;
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true;
    g_transition_load_atlas = (from != current_area_id());
    g_transition_stage = 0; g_transition_from = from;
    g_transition_to = current_area_id();
    if (g_run.active) {
        unlock_level_start(g_loops > g_run.loops);
        if (g_profile_dirty) save_profile(); /* a room change is a safe moment to write */
    }
}

static void begin_level_reload(void)
{
    g_loading_frames = LOADING_FRAMES;
    g_transition_pending = true; g_transition_load_atlas = false;
    g_transition_stage = 0; g_transition_from = current_area_id();
    g_transition_to = current_area_id();
}

static void transition_phase_log(const char *phase, u64 start)
{
    FILE *fp = fopen(NT3DS_LOG, "a");
    if (fp) {
        const unsigned long us = (unsigned long)((svcGetSystemTick() - start) / CPU_TICKS_PER_USEC);
        fprintf(fp, "transition %d->%d sub=%d phase=%s us=%lu linear=%lu\n",
            g_transition_from, g_transition_to, g_subarea, phase, us,
            (unsigned long)linearSpaceFree());
        fflush(fp);
        fclose(fp);
    }
}

static void diagnostic_checkpoint(const char *name)
{
    FILE *fp = fopen(NT3DS_LOG, "a");
    if (fp) {
        fprintf(fp, "checkpoint=%s area=%d subarea=%d seed=%08lX\n",
            name, current_area_id(), g_subarea, (unsigned long)g_seed);
        fflush(fp);
        fclose(fp);
    }
}

static void advance_transition(void)
{
    u64 t;
    if (!g_transition_pending) return;
    if (g_transition_stage == 0u) {
        t = svcGetSystemTick(); nt_game_clear_transients(&g_game);
        transition_phase_log("clear-pools", t); ++g_transition_stage; return;
    }
    if (g_transition_stage == 1u) {
        /* Same frame on purpose: the bottom HUD never sees an empty sheet. */
        if (g_transition_load_atlas) {
            t = svcGetSystemTick(); unload_area_atlas();
            transition_phase_log("unload-atlas", t);
            t = svcGetSystemTick(); load_area_atlas();
            transition_phase_log("load-atlas", t);
        }
        ++g_transition_stage; return;
    }
    t = svcGetSystemTick(); regenerate_level();
    transition_phase_log("generate-level", t);
    g_transition_pending = false;
}

static void begin_subarea_change(int delta)
{
    const NtAreaParams *params = current_area_params();
    int next = g_subarea + delta;
    if (!params) return;
    if (next < 1) next = params->max_subarea;
    if (next > params->max_subarea) next = 1;
    if (next == g_subarea) return;
    g_subarea = next;
    begin_level_reload();
}
