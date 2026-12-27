/* Settings, achievements, stats and ranking screens.
   Part of main.c: it is included from there, in this order, and is not compiled on its own. */

static void save_settings(void)
{
    char text[640];
    const size_t n = nt_settings_format(&g_settings, text, sizeof(text));
    FILE *file;
    if (!n) return;
    g_saved_ms = osGetTime();
    file = fopen(nt3ds_store_path("nt3ds_settings.cfg"), "w");
    if (!file) return;
    if (fwrite(text, 1, n, file) == n) g_settings_dirty = false;
    fclose(file);
    nt3ds_store_commit();
}

#define PROFILE_PATH nt3ds_store_path("nt3ds_profile.sav")
#define PROFILE_PATH_BAK nt3ds_store_path("nt3ds_profile.sav.bak")
#define PROFILE_PATH_TMP nt3ds_store_path("nt3ds_profile.sav.tmp")

static bool read_profile(const char *path)
{
    uint8_t data[NT_PROFILE_BYTES];
    size_t n;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    n = fread(data, 1, sizeof(data), file);
    fclose(file);
    return nt_profile_decode(&g_profile, data, n);
}

static void load_profile(void)
{
    nt_profile_default(&g_profile);
    if (!read_profile(PROFILE_PATH)) (void)read_profile(PROFILE_PATH_BAK);
}

/* A player with runs behind them from before the tutorial existed does not get it sprung on them. */
static void tutorial_skip_veterans(void)
{
    char text[640];
    size_t n = 0u, i;
    uint32_t runs = 0u;
    FILE *file = fopen(nt3ds_store_path("nt3ds_settings.cfg"), "r");
    if (file) {
        n = fread(text, 1, sizeof(text) - 1u, file);
        fclose(file);
    }
    text[n] = '\0';
    if (strstr(text, "tutorial=")) return;
    for (i = 0u; i < NT_PROFILE_RACES; ++i) runs += g_profile.race[i].runs;
    if (runs) g_settings.percent[NT_SETTING_TUTORIAL] = 0u;
}

/* Temporary file, then rename over the old one, which stays as the backup. */
static void save_profile(void)
{
    uint8_t data[NT_PROFILE_BYTES];
    const size_t n = nt_profile_encode(&g_profile, data, sizeof(data));
    FILE *file = n ? fopen(PROFILE_PATH_TMP, "wb") : NULL;
    bool ok;
    if (!file) return;
    ok = fwrite(data, 1, n, file) == n;
    ok = fclose(file) == 0 && ok;
    if (!ok) return;
    remove(PROFILE_PATH_BAK);
    (void)rename(PROFILE_PATH, PROFILE_PATH_BAK);
    if (rename(PROFILE_PATH_TMP, PROFILE_PATH) == 0) {
        g_saved_ms = osGetTime();
        g_profile_dirty = false;
    }
    nt3ds_store_commit();
}

/* Unlocks and the vault chest only change in real runs, never in the debug modes. */
/* The run being counted for the statistics. */

/* Popups waiting on screen (AchievementSplash), and whether the profile needs writing. */
/* AchievementSplash (queued), UberCont's corner unlock popup (the latest wins) and the
   UnlockScreen that shows a new mutant or skin once the run is over. */
static struct { uint8_t id[NT_POPUP_CAPACITY]; unsigned count; u64 ms; } g_splash;
static struct { NtPopup item; bool on; u64 ms; } g_corner;
static struct { uint8_t race[8], skin[8]; unsigned count; u64 ms; bool spoke; } g_reveal;
static bool g_profile_dirty; /* the profile needs writing */

static unsigned ui_language(void)
{
    return g_settings.percent[NT_SETTING_LANGUAGE] % 6u;
}

static unsigned text_column(void)
{
    return nt_unlock_text_column(ui_language());
}

/* The golden weapons in hand are stored for this mutant (scrPlayerTryUnlockGoldenWeapons). */
static void unlock_held_gold(NtPopups *out)
{
    const NtPlayableCharacter *ch = nt_playable_character_by_id(g_run.race);
    const NtWeaponData *held[2];
    unsigned i;
    held[0] = nt_game_current_weapon(&g_game);
    held[1] = g_game.secondary_weapon_id ? nt_weapon_by_id(g_game.secondary_weapon_id) : NULL;
    for (i = 0u; ch && i < 2u; ++i) {
        const NtWeaponData *w = held[i];
        if (!w || !w->name) continue;
        (void)nt_unlock_gold(&g_profile, g_run.race, w->id, ch->starter_weapon_id, w->is_golden,
            strstr(w->name, "NUKE") != NULL || strstr(w->name, "DISC") != NULL, out);
    }
}

static void unlock_flush(const NtPopups *got)
{
    unsigned i;
    if (!got->count) return;
    for (i = 0u; i < got->count; ++i) {
        const NtPopup *p = &got->items[i];
        if (p->kind == NT_POP_ACHIEVEMENT) {
            if (g_splash.count >= NT_POPUP_CAPACITY) continue;
            if (!g_splash.count) g_splash.ms = osGetTime();
            g_splash.id[g_splash.count++] = (uint8_t)p->id;
            continue;
        }
        g_corner.item = *p;
        g_corner.on = true;
        g_corner.ms = osGetTime();
        if (p->kind == NT_POP_GOLD)
            nt_sfx_push(&g_game.sfx, NT_SND_sndGoldUnlock, NT_SFX_PLAY, 0.0f, 1.0f, 0.0f);
        if ((p->kind == NT_POP_RACE || p->kind == NT_POP_SKIN) && g_reveal.count < 8u) {
            unsigned queued;
            bool again = false;
            for (queued = 0u; queued < g_reveal.count; ++queued) /* one screen per unlock */
                if (g_reveal.race[queued] == (uint8_t)p->id &&
                    g_reveal.skin[queued] == (p->kind == NT_POP_SKIN ? 1u : 0u)) again = true;
            if (again) continue;
            g_reveal.race[g_reveal.count] = (uint8_t)p->id;
            g_reveal.skin[g_reveal.count] = p->kind == NT_POP_SKIN ? 1u : 0u;
            if (!g_reveal.count) { g_reveal.ms = 0u; g_reveal.spoke = false; }
            ++g_reveal.count;
        }
    }
    g_profile_dirty = true;
}

/* Every frame of a real run: drain the game's event bus into the profile. */
static void unlock_tick(void)
{
    NtPopups got = {0};
    NtRaceStats *record;
    unsigned boss, race;
    if (!g_run.active) { memset(&g_game.events, 0, sizeof(g_game.events)); return; }
    /* Turning into Skeleton (or back) moves the counters to that mutant. */
    if (g_game.player_race_id >= 1u && g_game.player_race_id <= NT_PROFILE_RACES)
        g_run.race = g_game.player_race_id;
    race = g_run.race;
    record = &g_profile.race[race - 1u];
    record->uniq += g_game.events.uniq;
    if ((race == NT_RACE_REBEL || race == NT_RACE_SKELETON) && g_game.events.allies > record->uniq)
        record->uniq = g_game.events.allies; /* MOST ALLIES, LUCK STREAK */
    for (boss = 0u; boss < NT_BOSS_COUNT; ++boss) {
        if (!(g_game.events.bosses & (1u << boss))) continue;
        nt_unlock_boss(&g_profile, race, boss, &got);
        if (boss == NT_BOSS_NOTHING)
            nt_unlock_throne(&g_profile, race,
                nt_game_has_mutation(&g_game, NT_MUT_RHINO_SKIN),
                nt_game_has_mutation(&g_game, NT_MUT_STRONG_SPIRIT), g_game.play_ticks, &got);
        if (boss == NT_BOSS_NOTHING || boss == NT_BOSS_NOTHING2)
            nt_unlock_race(&g_profile, NT_RACE_ROGUE, &got); /* reached the Throne */
    }
    if (g_game.events.flags & NT_EV_ULTRA) nt_unlock_ultra(&g_profile, race, &got);
    if (g_game.events.flags & NT_EV_DISC_DEATH) nt_unlock_achievement(&g_profile, NT_ACH_SINCERE, &got);
    if (g_game.events.flags & NT_EV_HYPER_EATEN) nt_unlock_skin_b(&g_profile, NT_RACE_ROBOT, &got);
    memset(&g_game.events, 0, sizeof(g_game.events));
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

/* A new room: scrUnlocksArea, the loop rules and the stored golden weapon. */
static void unlock_level_start(bool looped)
{
    NtPopups got = {0};
    if (!g_run.active) return;
    if (g_run.race == NT_RACE_FROG) nt_unlock_race(&g_profile, NT_RACE_FROG, &got);
    nt_unlock_area(&g_profile, g_run.race, (unsigned)current_area_id(), g_loops, g_run.hard, &got);
    if (looped) {
        nt_unlock_loop(&g_profile, g_loops, &got);
        nt_unlock_crown(&g_profile, g_run.race, g_game.players[0].crown_id, &got);
    }
    unlock_held_gold(&got);
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

/* SitDown/Other_7 and Player/Destroy_0; the statistics are already updated. */
static void unlock_run_end(bool won, bool died)
{
    NtPopups got = {0};
    if (won) {
        nt_unlock_race(&g_profile, NT_RACE_ROGUE, &got);
        nt_unlock_crown(&g_profile, g_run.race, g_game.players[0].crown_id, &got);
        unlock_held_gold(&got);
        nt_unlock_sit(&g_profile, g_run.race,
            g_game.players[0].active && g_game.players[0].headless, 0u, &got);
    } else if (died) {
        nt_unlock_race(&g_profile, NT_RACE_MELTING, &got);
    }
    nt_unlock_check_complete(&g_profile, &got);
    unlock_flush(&got);
}

static void stats_end(bool won, bool died)
{
    NtRunEnd run;
    if (!g_run.active) return;
    g_run.active = false;
    run.kills = g_game.enemies_killed;
    run.ticks = g_game.play_ticks;
    run.area = (uint8_t)current_area_id();
    run.sub = (uint8_t)g_subarea;
    run.loop = g_loops;
    run.hard = g_run.hard;
    run.won = won;
    run.died = died;
    run.special = g_run.special;
    rank_record_run(won, died);
    nt_profile_run_end(&g_profile, g_run.race, &run);
    unlock_run_end(won, died);
    save_profile();
}

static void stats_begin(uint8_t race_id, bool hard)
{
    if (g_debug_run_mode || g_debug_map_mode || g_gallery_mode) return;
    if (g_coop_link) return; /* co-op counts for no stats, ranking, unlocks or records (the user's decision) */
    g_run.active = true;
    g_run.hard = hard;
    g_run.race = race_id;
    g_run.loops = g_loops;
    nt_profile_run_start(&g_profile, race_id, hard);
    g_run.special = !g_rank_run ? 0u : g_rank_kind == NT_RANK_WEEKLY ? 2u : 1u;
    nt_profile_run_special(&g_profile, race_id, g_run.special);
    save_profile();
}

static void sync_stats(void)
{
    if (!g_run.active) return;
    if (!g_start_mode_confirmed) { stats_end(false, false); return; } /* left to the menu */
    if (g_loops > g_run.loops) {
        nt_profile_add_loops(&g_profile, g_run.race, (unsigned)(g_loops - g_run.loops));
        g_run.loops = g_loops;
    }
    if (g_game.win_state >= NT_WIN_SIT) stats_end(true, false); /* SitDown/Other_7 */
    else if (g_game.game_over) stats_end(false, true);
}

static void sync_profile(void)
{
    bool changed = false;
    unlock_tick();
    sync_stats();
    if (!g_start_mode_confirmed || g_char_select_mode || g_debug_run_mode || g_debug_map_mode ||
        g_gallery_mode || g_coop_link) return;
    if (nt_profile_reach_loop(&g_profile, g_loops)) {
        g_unlock_banner_ms = osGetTime();
        changed = true;
    }
    if (!g_coop_link && g_game.proto_wep && (g_game.proto_wep != g_profile.proto_weapon ||
        g_game.proto_curse != g_profile.proto_cursed)) {
        g_profile.proto_weapon = g_game.proto_wep;
        g_profile.proto_cursed = g_game.proto_curse;
        changed = true;
    }
    if (changed) save_profile();
}
