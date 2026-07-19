/**
 * mb64_integration.c - libmb64 linkage and level lifecycle for sm64coopdx.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "mb64.h"
#include "mb64_integration.h"
#include "mb64_life_debit.h"
#include "mb64_render.h"
#include "mb64_collision.h"
#include "mb64_objects.h"
#include "mb64_network.h"
#include "mb64_models.h"
#include "mb64_object_fields.h"
#include "mb64_e2e.h"
#include "mb64_behavior_data.h"
#include "mb64_btcm_integration.h"
#include "mb64_tile_types.h"
#include "mb64_units.h"
#include "audio/external.h"
#include "area.h"
#include "behavior_data.h"
#include "camera.h"
#include "debug_hud.h"
#include "envfx.h"
#include "geo_commands.h"
#include "hardcoded.h"
#include "ingame_menu.h"
#include "interaction.h"
#include "level_update.h"
#include "level_geo.h"
#include "mario.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "seq_ids.h"
#include "sound_init.h"
#include "skybox.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "surface_terrains.h"

/* Currently loaded level; NULL until mb64_integration_load() succeeds. */
mb64_level_t *gMb64Level = NULL;
static int sMb64PendingActiveAreaApply = 0;
static int sMb64PendingLoad = 0;
static int sMb64PendingLoadForce = 0;
static int sMb64PendingLoadFreshSpawn = 0;
static int sMb64ApplyMoveMario = 1;
static char sMb64PendingLoadPath[4096] = { 0 };
static char sMb64LoadedPath[4096] = { 0 };
static struct Object sMb64TilePoleObject;
static struct Mb64IntegrationTiming sMb64IntegrationTiming = { 0 };
static bool sMb64SavedFixCollisionBugsValid = false;
static u8 sMb64SavedFixCollisionBugs = 0;
static u64 sMb64CollectedStarMask = 0;
static u64 sMb64PendingCollectedStarMaskSeed = 0;
static bool sMb64PendingCollectedStarMaskSeedValid = false;
static bool sMb64AllStarsExitPromptActive = false;
static bool sMb64AllStarsExitPromptOpened = false;
static u64 sMb64AreaUpdateStartUs = 0;
static u64 sMb64AreaUpdateUsTotal = 0;
static u64 sMb64ObjectVisualsUsTotal = 0;
static u64 sMb64E2eUsTotal = 0;
static u64 sMb64RenderPrepareUsTotal = 0;
static Mb64DeathLifeDebit sMb64DeathLifeDebit = { 0 };

static void mb64_integration_prepare_mario_for_fresh_spawn(void) {
    if (gMarioState == NULL) {
        return;
    }

    /* MB64 level selection reloads content inside the current CoopDx area, so
     * the vanilla warp path cannot run the outgoing action's camera/audio
     * cleanup. Preserve that lifecycle before spawn placement forces idle. */
    update_mario_sound_and_camera(gMarioState);
    if (gCurrentArea != NULL && gCurrentArea->camera != NULL) {
        reset_camera(gCurrentArea->camera);
    }
}

static u32 mb64_integration_now_ms(void) {
    return (u32)((clock() * 1000) / CLOCKS_PER_SEC);
}

u64 mb64_integration_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000ULL + (u64)(ts.tv_nsec / 1000ULL);
}

static void mb64_integration_reset_runtime_timing(void) {
    sMb64AreaUpdateStartUs = 0;
    sMb64AreaUpdateUsTotal = 0;
    sMb64ObjectVisualsUsTotal = 0;
    sMb64E2eUsTotal = 0;
    sMb64RenderPrepareUsTotal = 0;
}

static u32 mb64_integration_elapsed_u32(u64 startUs, u64 endUs) {
    const u64 elapsed = endUs >= startUs ? endUs - startUs : 0;
    return elapsed > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (u32)elapsed;
}

static u32 mb64_integration_avg_u32(u64 total, u32 count) {
    if (count == 0) {
        return 0;
    }
    const u64 avg = total / count;
    return avg > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (u32)avg;
}

void mb64_integration_record_render_prepare_us(u32 elapsedUs) {
    if (!mb64_integration_is_active()) {
        return;
    }
    sMb64IntegrationTiming.renderPrepareSamples++;
    sMb64RenderPrepareUsTotal += elapsedUs;
    sMb64IntegrationTiming.renderPrepareUsAvg =
        mb64_integration_avg_u32(sMb64RenderPrepareUsTotal,
                                 sMb64IntegrationTiming.renderPrepareSamples);
    if (elapsedUs > sMb64IntegrationTiming.renderPrepareUsMax) {
        sMb64IntegrationTiming.renderPrepareUsMax = elapsedUs;
    }
}

static void mb64_integration_enable_collision_selection(void) {
    if (!sMb64SavedFixCollisionBugsValid) {
        sMb64SavedFixCollisionBugs = gLevelValues.fixCollisionBugs;
        sMb64SavedFixCollisionBugsValid = true;
    }
    gLevelValues.fixCollisionBugs = TRUE;
}

static void mb64_integration_restore_collision_selection(void) {
    if (!sMb64SavedFixCollisionBugsValid) {
        return;
    }
    gLevelValues.fixCollisionBugs = sMb64SavedFixCollisionBugs;
    sMb64SavedFixCollisionBugsValid = false;
}

static void mb64_integration_reset_star_collection(void) {
    sMb64CollectedStarMask = 0;
    sMb64AllStarsExitPromptActive = false;
    sMb64AllStarsExitPromptOpened = false;
    for (s32 i = 0; i < MAX_PLAYERS; i++) {
        gMarioStates[i].numStars = 0;
    }
    gHudDisplay.stars = 0;
}

static void mb64_integration_sync_star_count_display(void) {
    const s32 count = mb64_integration_collected_star_count();
    for (s32 i = 0; i < MAX_PLAYERS; i++) {
        gMarioStates[i].numStars = count;
    }
    gHudDisplay.stars = count;
}

static u64 mb64_integration_star_mask(u8 starIndex) {
    if (starIndex >= 64) {
        return 0;
    }
    return 1ULL << starIndex;
}

bool mb64_integration_star_is_collected(u8 starIndex) {
    const u64 mask = mb64_integration_star_mask(starIndex);
    return mask != 0 && (sMb64CollectedStarMask & mask) != 0;
}

void mb64_integration_collect_star(u8 starIndex) {
    const u64 mask = mb64_integration_star_mask(starIndex);
    if (mask != 0) {
        sMb64CollectedStarMask |= mask;
        mb64_integration_sync_star_count_display();
    }
}

u64 mb64_integration_collected_star_mask(void) {
    return sMb64CollectedStarMask;
}

void mb64_integration_set_collected_star_mask(u64 mask) {
    if (mb64_integration_total_star_count() > 0 && mb64_integration_total_star_count() < 64) {
        const s32 total = mb64_integration_total_star_count();
        const u64 allowed = (1ULL << total) - 1ULL;
        mask &= allowed;
    }
    sMb64CollectedStarMask = mask;
    mb64_integration_sync_star_count_display();
}

void mb64_integration_seed_next_collected_star_mask(u64 mask) {
    sMb64PendingCollectedStarMaskSeed = mask;
    sMb64PendingCollectedStarMaskSeedValid = true;
}

s32 mb64_integration_collected_star_count(void) {
    s32 count = 0;
    u64 mask = sMb64CollectedStarMask;
    while (mask != 0) {
        count += (s32)(mask & 1ULL);
        mask >>= 1;
    }
    return count;
}

s32 mb64_integration_total_star_count(void) {
    if (!mb64_integration_is_active()) {
        return 0;
    }
    const u32 count = mb64_level_play_star_count(gMb64Level);
    return count > 0x7FFFFFFFU ? 0x7FFFFFFF : (s32)count;
}

s32 mb64_integration_coin_star_requirement(void) {
    enum { MB64_COIN_STAR_REQUIREMENT_STEP = 20 };
    if (!mb64_integration_is_active() || gMb64Level == NULL ||
        gMb64Level->header.coinstar == 0) {
        return 0;
    }
    return (s32)gMb64Level->header.coinstar * MB64_COIN_STAR_REQUIREMENT_STEP;
}

bool mb64_integration_all_stars_collected(void) {
    const s32 total = mb64_integration_total_star_count();
    return total > 0 && mb64_integration_collected_star_count() >= total;
}

bool mb64_integration_try_start_all_stars_exit_prompt(struct MarioState *m) {
    static const char sAllStarsExitPrompt[] =
        "You've collected every star!\n"
        "Congratulations!\n"
        "Would you like to exit?";

    sMb64AllStarsExitPromptOpened = false;
    if (m == NULL || m->playerIndex != 0 || !mb64_integration_all_stars_collected() ||
        get_dialog_id() != DIALOG_NONE) {
        return false;
    }

    enable_time_stop_if_alone();
    if (!try_create_dialog_box_with_response_override(gBehaviorValues.dialogs.CollectedStarDialog,
                                                      sAllStarsExitPrompt)) {
        disable_time_stop();
        return false;
    }

    sMb64AllStarsExitPromptOpened = get_dialog_id() == gBehaviorValues.dialogs.CollectedStarDialog;
    sMb64AllStarsExitPromptActive = sMb64AllStarsExitPromptOpened;
    return sMb64AllStarsExitPromptOpened;
}

bool mb64_integration_handle_all_stars_exit_response(struct MarioState *m) {
    if (!sMb64AllStarsExitPromptActive) {
        return false;
    }

    sMb64AllStarsExitPromptActive = false;
    if (gDialogResponse == 1) {
        disable_time_stop();
        enable_background_sound();
        level_trigger_warp(m, WARP_OP_STAR_EXIT);
    } else if (m != NULL) {
        m->actionState = 2;
    }
    return true;
}

bool mb64_integration_all_stars_exit_prompt_opened(void) {
    return sMb64AllStarsExitPromptOpened;
}

bool mb64_integration_note_missing_removed_sync_id(u32 syncId) {
    return mb64_objects_note_missing_removed_sync_id(syncId);
}

enum Mb64BackgroundSlot {
    MB64_BACKGROUND_OCEAN_HILLS,
    MB64_BACKGROUND_CLOUDY_SKY,
    MB64_BACKGROUND_FIERY_SKY,
    MB64_BACKGROUND_GREEN_CAVE,
    MB64_BACKGROUND_HAUNTED_FOREST,
    MB64_BACKGROUND_ICE_MOUNTAINS,
    MB64_BACKGROUND_DESERT_PYRAMIDS,
    MB64_BACKGROUND_UNDERWATER_CITY,
    MB64_BACKGROUND_PINK_SKY,
    MB64_BACKGROUND_NONE,
    MB64_BACKGROUND_COUNT,
};

static const s8 sMb64SkyboxMap[MB64_BACKGROUND_COUNT] = {
    [MB64_BACKGROUND_OCEAN_HILLS] = BACKGROUND_OCEAN_SKY,
    [MB64_BACKGROUND_CLOUDY_SKY] = BACKGROUND_BELOW_CLOUDS,
    [MB64_BACKGROUND_FIERY_SKY] = BACKGROUND_FLAMING_SKY,
    [MB64_BACKGROUND_GREEN_CAVE] = BACKGROUND_GREEN_SKY,
    [MB64_BACKGROUND_HAUNTED_FOREST] = BACKGROUND_HAUNTED,
    [MB64_BACKGROUND_ICE_MOUNTAINS] = BACKGROUND_SNOW_MOUNTAINS,
    [MB64_BACKGROUND_DESERT_PYRAMIDS] = BACKGROUND_DESERT,
    [MB64_BACKGROUND_UNDERWATER_CITY] = BACKGROUND_UNDERWATER_CITY,
    [MB64_BACKGROUND_PINK_SKY] = BACKGROUND_PURPLE_SKY,
    /* MB64's final source-table slot is NULL/None. Levels such as Chilled
     * Chateau show their dark authored edge through boundary geometry instead
     * of a vanilla skybox, so do not substitute an unrelated CoopDx backdrop. */
    [MB64_BACKGROUND_NONE] = BACKGROUND_OVERRIDE_BLACK,
};

static const s32 sMb64EnvFxMap[MB64_ENVFX_COUNT] = {
    [MB64_ENVFX_NONE] = ENVFX_MODE_NONE,
    [MB64_ENVFX_ASHES] = ENVFX_ASHES,
    [MB64_ENVFX_SNOW] = ENVFX_MB64_SNOW,
    [MB64_ENVFX_RAIN] = ENVFX_RAIN,
    [MB64_ENVFX_SANDSTORM] = ENVFX_SANDSTORM,
};

/* Convert libmb64 save-format envfx ids to CoopDx runtime particle modes. */
int mb64_integration_envfx_mode_for_e2e(u8 mb64EnvFx) {
    if (mb64EnvFx >= ARRAY_COUNT(sMb64EnvFxMap)) {
        return ENVFX_MODE_NO_OVERRIDE;
    }
    return sMb64EnvFxMap[mb64EnvFx];
}

u16 mb64_integration_music_sequence_for_e2e(u8 mb64Seq) {
    const u8 seq = mb64_music_sequence_from_index(mb64Seq);
    if (seq != 0) {
        return seq;
    }
    printf("[MB64_THEME] invalid_music_index=%u fallback_seq=%u\n", mb64Seq, SEQ_LEVEL_GRASS);
    return SEQ_LEVEL_GRASS;
}

static void mb64_integration_apply_theme(const mb64_level_t *lvl) {
    gOverrideBackground = BACKGROUND_OVERRIDE_NONE;
    gOverrideEnvFx = ENVFX_MODE_NO_OVERRIDE;

    if (lvl == NULL) {
        return;
    }

    if (lvl->header.bg < ARRAY_COUNT(sMb64SkyboxMap)) {
        gOverrideBackground = sMb64SkyboxMap[lvl->header.bg];
    }
    if (lvl->header.envfx < ARRAY_COUNT(sMb64EnvFxMap)) {
        gOverrideEnvFx = mb64_integration_envfx_mode_for_e2e(lvl->header.envfx);
    }
    if (gCurrentArea != NULL) {
        const u16 seq = mb64_integration_music_sequence_for_e2e(lvl->header.seq[0]);
        gCurrentArea->musicParam = 0;
        gCurrentArea->musicParam2 = SEQUENCE_ARGS(4, seq);
        set_background_music(gCurrentArea->musicParam, gCurrentArea->musicParam2, 0);
    }

    printf("[MB64_THEME] theme=%u bg=%u skybox=%d envfx=%u mode=%d music_index=%u music_seq=%u music_args=%u\n",
           lvl->header.theme, lvl->header.bg, gOverrideBackground,
           lvl->header.envfx, gOverrideEnvFx, lvl->header.seq[0],
           mb64_integration_music_sequence_for_e2e(lvl->header.seq[0]),
           SEQUENCE_ARGS(4, mb64_integration_music_sequence_for_e2e(lvl->header.seq[0])));
}

/* Load an .mb64 file and prepare its render, collision, and object state. */
static int mb64_integration_load_internal(const char *path, bool force) {
    mb64_behavior_data_register();
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    if (!force && gMb64Level != NULL && strcmp(sMb64LoadedPath, path) == 0) {
        printf("[MB64_INTEGRATION] load skipped: already active %s\n", path);
        return 1;
    }

    /* MB64 reloads remain in CoopDx's base area, so they bypass the vanilla
     * warp path that normally clears a course timer. */
    level_control_timer(TIMER_CONTROL_HIDE);
    mb64_e2e_reset_focus_for_level_load();
    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_models_clear();
    mb64_free(gMb64Level);
    gMb64Level = NULL;
    sMb64LoadedPath[0] = '\0';
    sMb64IntegrationTiming = (struct Mb64IntegrationTiming) { 0 };
    mb64_integration_reset_runtime_timing();
    mb64_integration_reset_star_collection();

    const u32 loadStartMs = mb64_integration_now_ms();
    gMb64Level = mb64_load(path);
    const u32 loadMs = mb64_integration_now_ms() - loadStartMs;
    sMb64IntegrationTiming.loadMs = loadMs;
    if (gMb64Level == NULL) {
        sMb64PendingCollectedStarMaskSeedValid = false;
        mb64_integration_restore_collision_selection();
        printf("[MB64_INTEGRATION] ERROR: failed to load %s load_ms=%u\n", path, loadMs);
        return 0;
    }
    mb64_btcm_begin_level(gMb64Level, gMarioState);
    if (sMb64PendingCollectedStarMaskSeedValid) {
        mb64_integration_set_collected_star_mask(sMb64PendingCollectedStarMaskSeed);
        sMb64PendingCollectedStarMaskSeed = 0;
        sMb64PendingCollectedStarMaskSeedValid = false;
    }
    snprintf(sMb64LoadedPath, sizeof(sMb64LoadedPath), "%s", path);

    /* Populate debug HUD globals. */
    gMb64TileCount   = (s32)gMb64Level->header.tile_count;
    gMb64ObjectCount = (s32)gMb64Level->header.object_count;
    /* Author field (31 bytes + NUL) doubles as level name. */
    snprintf(gMb64LevelName, MB64_LEVEL_NAME_MAX, "%.*s", 31,
             gMb64Level->header.author);

    /* Defer active-area application out of Lua callbacks. Chained MB64 loads can
     * arrive from HOOK_UPDATE while objects are being processed. Mark the apply
     * before render build so the post-build path stays minimal during reloads. */
    sMb64PendingActiveAreaApply = 1;

    mb64_integration_apply_theme(gMb64Level);

    printf("[MB64_INTEGRATION] loaded %s tiles=%u objs=%u load_ms=%u render_build=starting\n",
           path, gMb64Level->header.tile_count,
           gMb64Level->header.object_count, loadMs);

    /* Build the 3-D geometry display list. */
    const u32 renderStartMs = mb64_integration_now_ms();
    mb64_render_set_e2e_animated_only(FALSE);
    mb64_render_build(gMb64Level);
    sMb64IntegrationTiming.renderMs = mb64_integration_now_ms() - renderStartMs;
    printf("[MB64_INTEGRATION] render_build complete render_ms=%u\n",
           sMb64IntegrationTiming.renderMs);
    return 1;
}

int mb64_integration_load(const char *path) {
    mb64_objects_clear_missing_removed_sync_ids();
    return mb64_integration_load_internal(path, false);
}

int mb64_integration_request_load(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    mb64_objects_clear_missing_removed_sync_ids();
    snprintf(sMb64PendingLoadPath, sizeof(sMb64PendingLoadPath), "%s", path);
    sMb64PendingLoad = 1;
    sMb64PendingLoadForce = 1;
    sMb64PendingLoadFreshSpawn = 0;
    printf("[MB64_INTEGRATION] queued load %s\n", sMb64PendingLoadPath);
    return 1;
}

int mb64_integration_request_host_synced_load(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    mb64_objects_clear_missing_removed_sync_ids();
    snprintf(sMb64PendingLoadPath, sizeof(sMb64PendingLoadPath), "%s", path);
    sMb64PendingLoad = 1;
    sMb64PendingLoadForce = 1;
    sMb64PendingLoadFreshSpawn = 1;
    printf("[MB64_INTEGRATION] queued host-synced load %s fresh_spawn=1\n", sMb64PendingLoadPath);
    return 1;
}

int mb64_integration_update(void) {
    int changed = 0;
    if (sMb64PendingLoad) {
        char path[sizeof(sMb64PendingLoadPath)];
        int force = sMb64PendingLoadForce;
        int freshSpawn = sMb64PendingLoadFreshSpawn;
        snprintf(path, sizeof(path), "%s", sMb64PendingLoadPath);
        sMb64PendingLoad = 0;
        sMb64PendingLoadForce = 0;
        sMb64PendingLoadFreshSpawn = 0;
        sMb64PendingLoadPath[0] = '\0';
        sMb64ApplyMoveMario = freshSpawn ? 0 : 1;
        if (!mb64_integration_load_internal(path, force != 0)) {
            sMb64ApplyMoveMario = 1;
            return 0;
        }
        changed = 1;
    }

    if (!sMb64PendingActiveAreaApply || gMb64Level == NULL || gCurrentArea == NULL) {
        return changed;
    }

    sMb64PendingActiveAreaApply = 0;
    const u32 applyStartMs = mb64_integration_now_ms();
    mb64_integration_apply_theme(gMb64Level);
    mb64_render_on_level_init();
    mb64_integration_enable_collision_selection();
    const u32 collisionStartMs = mb64_integration_now_ms();
    mb64_collision_load(gMb64Level);
    const u32 collisionMs = mb64_integration_now_ms() - collisionStartMs;
    sMb64IntegrationTiming.collisionMs = collisionMs;
    const bool moveMario = sMb64ApplyMoveMario != 0;
    sMb64ApplyMoveMario = 1;
    if (moveMario) {
        mb64_integration_prepare_mario_for_fresh_spawn();
    }
    mb64_collision_set_spawn(gMb64Level, moveMario);
    if (moveMario) {
        mb64_integration_restore_mario_for_fresh_spawn();
    }
    const u32 objectsStartMs = mb64_integration_now_ms();
    mb64_objects_spawn(gMb64Level);
    if (!moveMario) {
        mb64_network_note_host_synced_load();
    }
    const u32 objectsMs = mb64_integration_now_ms() - objectsStartMs;
    sMb64IntegrationTiming.objectsMs = objectsMs;
    sMb64IntegrationTiming.activeAreaTotalMs = mb64_integration_now_ms() - applyStartMs;

    printf("[MB64_INTEGRATION] active area applied tiles=%u objs=%u collision_ms=%u objects_ms=%u total_ms=%u\n",
           gMb64Level->header.tile_count, gMb64Level->header.object_count,
           collisionMs, objectsMs, sMb64IntegrationTiming.activeAreaTotalMs);
    if (!moveMario) {
        printf("[MB64_INTEGRATION] host-synced load recorded spawn without direct Mario move\n");
    }
    return 1;
}

void mb64_integration_before_area_update(void) {
    sMb64AreaUpdateStartUs = mb64_integration_is_active()
        ? mb64_integration_time_us()
        : 0;
    if (mb64_integration_update()) {
        mb64_e2e_on_level_init();
        sMb64AreaUpdateStartUs = mb64_integration_time_us();
    }
    mb64_e2e_before_area_update();
}

void mb64_integration_after_area_update(void) {
    const u64 objectStartUs = mb64_integration_time_us();
    mb64_objects_update_visuals();
    mb64_network_after_object_update();
    const u64 e2eStartUs = mb64_integration_time_us();
    mb64_e2e_after_area_update();
    const u64 endUs = mb64_integration_time_us();

    if (!mb64_integration_is_active() || sMb64AreaUpdateStartUs == 0) {
        return;
    }

    const u32 objectUs = mb64_integration_elapsed_u32(objectStartUs, e2eStartUs);
    const u32 e2eUs = mb64_integration_elapsed_u32(e2eStartUs, endUs);
    const u32 areaUs = mb64_integration_elapsed_u32(sMb64AreaUpdateStartUs, endUs);
    sMb64IntegrationTiming.frameSamples++;
    sMb64AreaUpdateUsTotal += areaUs;
    sMb64ObjectVisualsUsTotal += objectUs;
    sMb64E2eUsTotal += e2eUs;
    sMb64IntegrationTiming.areaUpdateUsAvg =
        mb64_integration_avg_u32(sMb64AreaUpdateUsTotal,
                                 sMb64IntegrationTiming.frameSamples);
    sMb64IntegrationTiming.objectVisualsUsAvg =
        mb64_integration_avg_u32(sMb64ObjectVisualsUsTotal,
                                 sMb64IntegrationTiming.frameSamples);
    sMb64IntegrationTiming.e2eUsAvg =
        mb64_integration_avg_u32(sMb64E2eUsTotal,
                                 sMb64IntegrationTiming.frameSamples);
    if (areaUs > sMb64IntegrationTiming.areaUpdateUsMax) {
        sMb64IntegrationTiming.areaUpdateUsMax = areaUs;
    }
    if (objectUs > sMb64IntegrationTiming.objectVisualsUsMax) {
        sMb64IntegrationTiming.objectVisualsUsMax = objectUs;
    }
    if (e2eUs > sMb64IntegrationTiming.e2eUsMax) {
        sMb64IntegrationTiming.e2eUsMax = e2eUs;
    }
}

static bool mb64_integration_camera_point_inside_solid(Vec3f pos) {
    return mb64_collision_world_point_inside_solid(pos[0], pos[1], pos[2]);
}

bool mb64_integration_resolve_camera_position(Vec3f focus, Vec3f pos) {
    enum { MB64_CAMERA_SOLID_RAY_STEPS = 48 };

    if (!mb64_integration_is_active() || focus == NULL || pos == NULL ||
        !mb64_integration_camera_point_inside_solid(pos)) {
        return false;
    }

    Vec3f original;
    Vec3f candidate;
    Vec3f lastClear;
    bool foundClear = false;
    vec3f_copy(original, pos);

    for (s32 i = 0; i <= MB64_CAMERA_SOLID_RAY_STEPS; i++) {
        const f32 t = (f32)i / (f32)MB64_CAMERA_SOLID_RAY_STEPS;
        candidate[0] = focus[0] + (original[0] - focus[0]) * t;
        candidate[1] = focus[1] + (original[1] - focus[1]) * t;
        candidate[2] = focus[2] + (original[2] - focus[2]) * t;
        if (mb64_integration_camera_point_inside_solid(candidate)) {
            if (foundClear) {
                break;
            }
            continue;
        }
        vec3f_copy(lastClear, candidate);
        foundClear = true;
    }

    if (!foundClear) {
        for (s32 i = 1; i <= MB64_CAMERA_SOLID_RAY_STEPS; i++) {
            const f32 t = (f32)i / (f32)MB64_CAMERA_SOLID_RAY_STEPS;
            candidate[0] = original[0] + (focus[0] - original[0]) * t;
            candidate[1] = original[1] + (focus[1] - original[1]) * t;
            candidate[2] = original[2] + (focus[2] - original[2]) * t;
            if (!mb64_integration_camera_point_inside_solid(candidate)) {
                vec3f_copy(lastClear, candidate);
                foundClear = true;
                break;
            }
        }
    }

    if (!foundClear) {
        return false;
    }

    vec3f_copy(pos, lastClear);
    mb64_integration_clamp_level_bounds(&pos[0], &pos[2]);
    return true;
}

void mb64_integration_update_camera(void) {
    mb64_e2e_update_camera();
    if (!mb64_integration_is_active()) {
        return;
    }
    mb64_integration_clamp_level_bounds(&gLakituState.pos[0], &gLakituState.pos[2]);
    mb64_integration_clamp_level_bounds(&gLakituState.curPos[0], &gLakituState.curPos[2]);
    mb64_integration_clamp_level_bounds(&gLakituState.goalPos[0], &gLakituState.goalPos[2]);
    mb64_integration_clamp_level_bounds(&gLakituState.focus[0], &gLakituState.focus[2]);
    mb64_integration_clamp_level_bounds(&gLakituState.curFocus[0], &gLakituState.curFocus[2]);
    mb64_integration_clamp_level_bounds(&gLakituState.goalFocus[0], &gLakituState.goalFocus[2]);

    mb64_integration_resolve_camera_position(gLakituState.focus, gLakituState.pos);
    mb64_integration_resolve_camera_position(gLakituState.curFocus, gLakituState.curPos);
    mb64_integration_resolve_camera_position(gLakituState.goalFocus, gLakituState.goalPos);

    if (gCamera != NULL) {
        mb64_integration_clamp_level_bounds(&gCamera->pos[0], &gCamera->pos[2]);
        mb64_integration_clamp_level_bounds(&gCamera->focus[0], &gCamera->focus[2]);
        mb64_integration_resolve_camera_position(gCamera->focus, gCamera->pos);
    }
    mb64_e2e_after_camera_update();
}

void mb64_integration_after_play_mode_update(void) {
    mb64_e2e_write_state();
    mb64_e2e_debug_pose_update();
}

void mb64_integration_on_level_init(void) {
    if (gMb64Level != NULL) {
        sMb64PendingActiveAreaApply = 1;
    }
}

bool mb64_integration_reapply_spawn_after_warp(bool moveMario) {
    if (gMb64Level == NULL) {
        return false;
    }
    return mb64_collision_reapply_last_spawn(moveMario);
}

static void mb64_integration_reset_spawned_star_state(void) {
    for (int i = 0; i < 8; i++) {
        gSpawnedStarDefault[i] = 0;
        gSpawnedStarNLE[i] = 0;
        gSpawnedStarRed[i] = 0;
        gSpawnedStarHidden[i] = 0;
    }
    gSpawnedStarDefaultCount = 0;
    gSpawnedStarNLECount = 0;
    gSpawnedStarRedCount = 0;
    gSpawnedStarHiddenCount = 0;
}

static bool mb64_integration_object_is_runtime_star_reward(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }
    if (obj->oMb64AuthoredType == MB64_OBJECT_TYPE_STAR ||
        obj->oMb64AuthoredType == MB64_OBJECT_TYPE_RED_COIN_STAR) {
        return false;
    }
    return obj_has_behavior(obj, bhvStar) ||
           obj_has_behavior(obj, bhvStarSpawnCoordinates) ||
           obj_has_behavior(obj, bhvSpawnedStarNoLevelExit);
}

static u32 mb64_integration_clear_runtime_star_rewards(void) {
    u32 cleared = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (!mb64_integration_object_is_runtime_star_reward(obj)) {
            continue;
        }
        obj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
        cleared++;
    }
    return cleared;
}

void mb64_integration_restore_mario_for_fresh_spawn(void) {
    if (gMarioState == NULL) {
        return;
    }
    gMarioState->numCoins = 0;
    gMarioState->health = 0x880;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    gMarioState->freeze = 0;
    gMarioState->invincTimer = 0;
    gMarioState->squishTimer = 0;
    gMarioState->bounceSquishTimer = 0;
    gMarioState->knockbackTimer = 0;
    gMarioState->quicksandDepth = 0.0f;
    gMarioState->forwardVel = 0.0f;
    gMarioState->vel[0] = 0.0f;
    gMarioState->vel[1] = 0.0f;
    gMarioState->vel[2] = 0.0f;
    gMarioState->capTimer = 0;
    gMarioState->numStars = mb64_integration_collected_star_count();
    gHudDisplay.coins = 0;
    gHudDisplay.stars = gMarioState->numStars;
}

bool mb64_integration_reset_after_death_warp(void) {
    if (gMb64Level == NULL || gCurrentArea == NULL) {
        return false;
    }

    mb64_integration_reset_spawned_star_state();
    mb64_objects_spawn(gMb64Level);
    mb64_e2e_on_objects_respawned();
    const u32 clearedRuntimeStars = mb64_integration_clear_runtime_star_rewards();
    mb64_collision_reapply_last_spawn(false);
    mb64_integration_restore_mario_for_fresh_spawn();
    printf("[MB64_INTEGRATION] death reset applied objs=%u reds=%d cleared_runtime_stars=%u\n",
           gMb64Level->header.object_count,
           gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1,
           clearedRuntimeStars);
    return true;
}

bool mb64_integration_debit_life_for_death(struct MarioState *m) {
    if (m == NULL) {
        return false;
    }
    return mb64_death_life_debit_begin(&sMb64DeathLifeDebit,
                                       mb64_integration_is_active(),
                                       m->playerIndex,
                                       &m->numLives);
}

bool mb64_integration_death_exit_should_debit_life(struct MarioState *m) {
    if (m == NULL) {
        return true;
    }
    return mb64_death_life_debit_should_apply_exit(&sMb64DeathLifeDebit,
                                                    m->playerIndex);
}

void mb64_integration_on_game_over(s16 entryLevel) {
    mb64_death_life_debit_reset(&sMb64DeathLifeDebit);
    if (!mb64_integration_is_active()) {
        return;
    }
    mb64_e2e_note_game_over_exit(entryLevel);
    mb64_integration_free();
}

bool mb64_integration_is_active(void) {
    return gMb64Level != NULL;
}

bool mb64_integration_owns_environment_movtex(void) {
    return gMb64Level != NULL;
}

bool mb64_integration_surface_is_vanish_cap_passable(s16 surfaceType) {
    if (!mb64_integration_is_active()) {
        return false;
    }
    return mb64_surface_is_vanish_cap_passable(surfaceType) != 0;
}

bool mb64_integration_surface_has_no_cam_collision(s16 surfaceType) {
    if (!mb64_integration_is_active()) {
        return false;
    }
    return mb64_surface_has_no_camera_collision(surfaceType) != 0;
}

bool mb64_integration_allows_water_plunge_upwarp(void) {
    return !mb64_integration_is_active();
}

bool mb64_integration_floor_prevents_fall_damage(struct MarioState *m) {
    return mb64_integration_is_active() && m != NULL && m->floor != NULL
        && m->floor->object != NULL
        && obj_has_behavior(m->floor->object, bhvMb64Noteblock);
}

const Collision *mb64_integration_platform_on_track_collision(
    struct Object *obj, const Collision *fallback) {
    if (!mb64_integration_is_active()) {
        return fallback;
    }
    return mb64_objects_platform_on_track_collision(obj, fallback);
}

int mb64_integration_platform_on_track_activate(struct Object *obj, f32 *forwardVel) {
    return mb64_integration_is_active()
        && mb64_objects_platform_on_track_activate(obj, forwardVel);
}

int mb64_integration_platform_on_track_speed(struct Object *obj, f32 *forwardVel) {
    return mb64_integration_is_active()
        && mb64_objects_platform_on_track_speed(obj, forwardVel);
}

f32 mb64_integration_platform_on_track_scale_y(struct Object *obj, f32 hostScaleY) {
    if (!mb64_integration_is_active() ||
        !mb64_objects_platform_on_track_preserve_uniform_scale(obj)) {
        return hostScaleY;
    }
    return obj->header.gfx.scale[0];
}

s32 mb64_integration_red_coin_remaining_count(s32 liveRedCoins) {
    if (!mb64_integration_is_active()) {
        return liveRedCoins;
    }
    return liveRedCoins + mb64_objects_pending_red_coin_imbues();
}

s32 mb64_integration_red_coin_collected_count(s32 totalRedCoins, s32 liveRedCoins) {
    if (!mb64_integration_is_active()) {
        const s32 collected = totalRedCoins - liveRedCoins;
        return collected > 0 ? collected : 0;
    }
    return mb64_objects_red_coin_collected_count(totalRedCoins, liveRedCoins);
}

bool mb64_integration_ledge_grab_has_clearance(f32 x, f32 ledgeY, f32 z,
                                               f32 *ceilingY) {
    const mb64_ledge_grab_config_t *config = mb64_ledge_grab_config();
    struct Surface *ceiling = NULL;
    f32 height;

    if (!mb64_integration_is_active()) {
        return true;
    }

    height = find_ceil(x, ledgeY + config->ceiling_probe_offset_y, z, &ceiling);
    if (ceilingY != NULL) {
        *ceilingY = height;
    }
    return !mb64_ledge_grab_blocked_by_ceiling(ceiling != NULL, ledgeY, height);
}

bool mb64_integration_level_bounds(f32 *min, f32 *max) {
    if (!mb64_integration_is_active()) {
        return false;
    }
    return mb64_collision_world_bounds(min, max);
}

bool mb64_integration_clamp_level_bounds(f32 *x, f32 *z) {
    if (!mb64_integration_is_active()) {
        return false;
    }
    return mb64_collision_clamp_world_xz(x, z);
}

static bool mb64_integration_mario_body_clear(f32 x, f32 y, f32 z) {
    return !mb64_collision_world_point_inside_solid(x, y + 35.0f, z) &&
           !mb64_collision_world_point_inside_solid(x, y + 120.0f, z);
}

static bool mb64_integration_mario_knockback_crosses_surface(Vec3f previousPos, Vec3f attemptedPos) {
    static const f32 sBodyProbeOffsets[] = { 35.0f, 120.0f };
    Vec3f direction = {
        attemptedPos[0] - previousPos[0],
        0.0f,
        attemptedPos[2] - previousPos[2],
    };
    if (direction[0] * direction[0] + direction[2] * direction[2] < 1.0f) {
        return false;
    }

    for (u32 i = 0; i < ARRAY_COUNT(sBodyProbeOffsets); i++) {
        Vec3f origin = {
            previousPos[0],
            previousPos[1] + sBodyProbeOffsets[i],
            previousPos[2],
        };
        Vec3f hitPos;
        struct Surface *surface = NULL;
        find_surface_on_ray(origin, direction, &surface, hitPos, 16.0f);
        if (surface != NULL) {
            return true;
        }
    }
    return false;
}

bool mb64_integration_resolve_mario_object_knockback(struct MarioState *m, Vec3f previousPos) {
    if (!mb64_integration_is_active() || m == NULL) {
        return false;
    }

    Vec3f attemptedPos;
    vec3f_copy(attemptedPos, m->pos);
    f32 resolvedX = attemptedPos[0];
    f32 resolvedY = m->pos[1];
    f32 resolvedZ = attemptedPos[2];
    struct Surface *floor = NULL;
    f32_find_wall_collision(&resolvedX, &resolvedY, &resolvedZ, 60.0f, 50.0f);
    mb64_integration_clamp_level_bounds(&resolvedX, &resolvedZ);

    f32 floorY = find_floor(resolvedX, resolvedY + 160.0f, resolvedZ, &floor);
    if (!mb64_integration_mario_knockback_crosses_surface(previousPos, attemptedPos) &&
        mb64_integration_mario_body_clear(resolvedX, resolvedY, resolvedZ) &&
        floor != NULL && floorY > gLevelValues.floorLowerLimit + 100.0f) {
        m->pos[0] = resolvedX;
        m->pos[2] = resolvedZ;
        m->floor = floor;
        m->floorHeight = floorY;
        return true;
    }

    vec3f_copy(m->pos, previousPos);
    m->floorHeight = find_floor(m->pos[0], m->pos[1] + 160.0f, m->pos[2], &m->floor);
    m->forwardVel *= -0.25f;
    return true;
}

bool mb64_integration_holding_death_bubble_probe(void) {
    return mb64_e2e_holding_death_bubble_probe();
}

bool mb64_integration_should_suppress_debug_hud(void) {
    return mb64_e2e_should_suppress_debug_hud();
}

void mb64_integration_get_timing(struct Mb64IntegrationTiming *timing) {
    if (timing == NULL) {
        return;
    }
    *timing = sMb64IntegrationTiming;
}

const char *mb64_integration_loaded_path(void) {
    return sMb64LoadedPath;
}

static s32 mb64_integration_col_pos_to_grid(f32 pos) {
    return (s32)((pos + (MB64_GRID_CENTRE * MB64_TILE_SCALE_F)) / MB64_TILE_SCALE_F);
}

static f32 mb64_integration_grid_xz_center(u8 grid) {
    return (((s32)grid - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + MB64_TILE_HALF_SCALE_F;
}

static f32 mb64_integration_grid_y_bottom(s32 gridY) {
    return ((f32)gridY - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F;
}

static const mb64_tile_t *mb64_integration_tile_at(u8 x, s32 y, u8 z) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || y < 0 || y >= MB64_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == x && tile->y == (u8)y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

static bool mb64_integration_tile_is_pole(u8 x, s32 y, u8 z) {
    const mb64_tile_t *tile = mb64_integration_tile_at(x, y, z);
    return tile != NULL && tile->type == TILE_TYPE_POLE;
}

static bool mb64_integration_check_pole_at(struct MarioState *m, s32 x, s32 y, s32 z) {
    if (m == NULL || x < 0 || x >= MB64_GRID_SIZE || y < 0 || y >= MB64_GRID_SIZE ||
        z < 0 || z >= MB64_GRID_SIZE || !mb64_integration_tile_is_pole((u8)x, y, (u8)z)) {
        return false;
    }

    const f32 poleX = mb64_integration_grid_xz_center((u8)x);
    const f32 poleZ = mb64_integration_grid_xz_center((u8)z);
    const f32 dx = m->pos[0] - poleX;
    const f32 dz = m->pos[2] - poleZ;
    const f32 horizDist = sqrtf(dx * dx + dz * dz);
    if (horizDist >= 118.0f) {
        return false;
    }

    s32 bottomY = y;
    while (bottomY - 1 >= 0 && mb64_integration_tile_is_pole((u8)x, bottomY - 1, (u8)z)) {
        bottomY--;
    }
    s32 topY = y;
    while (topY + 1 < MB64_GRID_SIZE && mb64_integration_tile_is_pole((u8)x, topY + 1, (u8)z)) {
        topY++;
    }

    const f32 poleBottom = mb64_integration_grid_y_bottom(bottomY);
    const f32 poleHeight = (f32)(topY - bottomY + 1) * MB64_TILE_SCALE_F;
    if (m->pos[1] <= poleBottom || m->pos[1] + 160.0f >= poleBottom + poleHeight) {
        return false;
    }

    memset(&sMb64TilePoleObject, 0, sizeof(sMb64TilePoleObject));
    sMb64TilePoleObject.activeFlags = ACTIVE_FLAG_ACTIVE;
    sMb64TilePoleObject.behavior = segmented_to_virtual(bhvPoleGrabbing);
    sMb64TilePoleObject.oPosX = poleX;
    sMb64TilePoleObject.oPosY = poleBottom;
    sMb64TilePoleObject.oPosZ = poleZ;
    sMb64TilePoleObject.oHomeX = poleX;
    sMb64TilePoleObject.oHomeY = poleBottom;
    sMb64TilePoleObject.oHomeZ = poleZ;
    sMb64TilePoleObject.oInteractType = INTERACT_POLE;
    sMb64TilePoleObject.hitboxRadius = 80.0f;
    sMb64TilePoleObject.hitboxHeight = poleHeight;
    sMb64TilePoleObject.oIntangibleTimer = 0;
    return interact_pole(m, INTERACT_POLE, &sMb64TilePoleObject) != FALSE;
}

bool mb64_integration_check_pole_interaction(struct MarioState *m) {
    if (gMb64Level == NULL || m == NULL || (m->action & ACT_FLAG_INTANGIBLE)) {
        return false;
    }
    if (mb64_objects_should_skip_tile_pole_fallback(m)) {
        return false;
    }

    s32 x = mb64_integration_col_pos_to_grid(m->pos[0]);
    s32 y = mb64_integration_col_pos_to_grid(m->pos[1]);
    s32 z = mb64_integration_col_pos_to_grid(m->pos[2]);
    if (mb64_integration_check_pole_at(m, x, y, z)) {
        return true;
    }

    s32 topY = mb64_integration_col_pos_to_grid(m->pos[1] + 160.0f);
    if (topY != y) {
        return mb64_integration_check_pole_at(m, x, topY, z);
    }
    return false;
}

/**
 * mb64_integration_free() — Release the currently loaded level.
 */
void mb64_integration_free(void) {
    if (gMb64Level != NULL) {
        level_control_timer(TIMER_CONTROL_HIDE);
    }
    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_btcm_end_level();
    mb64_free(gMb64Level);
    mb64_integration_apply_theme(NULL);
    mb64_integration_restore_collision_selection();
    gMb64Level       = NULL;
    sMb64LoadedPath[0] = '\0';
    sMb64PendingActiveAreaApply = 0;
    sMb64PendingLoad = 0;
    sMb64PendingLoadFreshSpawn = 0;
    sMb64ApplyMoveMario = 1;
    sMb64PendingLoadPath[0] = '\0';
    sMb64IntegrationTiming = (struct Mb64IntegrationTiming) { 0 };
    mb64_integration_reset_runtime_timing();
    gMb64TileCount   = 0;
    gMb64ObjectCount = 0;
    gMb64LevelName[0] = '\0';
    mb64_integration_reset_star_collection();
}
