/**
 * mb64_integration.c — libmb64 linkage + level loader for sm64coopdx.
 *
 * Scenario 9:  references mb64_load/mb64_free so the linker pulls libmb64.a.
 * Scenario 10: Lua C bindings (mb64_integration_load exposed via smlua).
 * Scenario 11: mb64_integration_load() also triggers mb64_render_build() so
 *              the geometry display list is ready for the first frame.
 * Scenario 12: mb64_integration_load() calls mb64_collision_load() when an
 *              area is active (Lua-trigger path); mb64_collision_free() is
 *              called on unload.
 */

#include <stdio.h>
#include <string.h>
#include "mb64.h"
#include "mb64_integration.h"
#include "mb64_render.h"
#include "mb64_collision.h"
#include "mb64_objects.h"
#include "audio/external.h"
#include "area.h"
#include "debug_hud.h"
#include "envfx.h"
#include "geo_commands.h"
#include "level_geo.h"
#include "seq_ids.h"
#include "sound_init.h"
#include "skybox.h"

/* Currently loaded level; NULL until mb64_integration_load() succeeds. */
mb64_level_t *gMb64Level = NULL;
static int sMb64PendingActiveAreaApply = 0;
static int sMb64PendingLoad = 0;
static char sMb64PendingLoadPath[4096] = { 0 };
static char sMb64LoadedPath[4096] = { 0 };

#define MB64_MUSIC_INDEX_SKYLOFT 76
#define MB64_SEQ_SKYLOFT 0x6B

static const s8 sMb64SkyboxMap[] = {
    BACKGROUND_OCEAN_SKY,       /* Ocean Hills */
    BACKGROUND_BELOW_CLOUDS,    /* Cloudy Sky */
    BACKGROUND_FLAMING_SKY,     /* Fiery Sky */
    BACKGROUND_GREEN_SKY,       /* Green Cave */
    BACKGROUND_HAUNTED,         /* Haunted Forest */
    BACKGROUND_SNOW_MOUNTAINS,  /* Ice Mountains */
    BACKGROUND_DESERT,          /* Desert Pyramids */
    BACKGROUND_UNDERWATER_CITY, /* Underwater City */
    BACKGROUND_PURPLE_SKY,      /* Pink Sky */
    BACKGROUND_OVERRIDE_BLACK,   /* None */
};

static const s32 sMb64EnvFxMap[MB64_ENVFX_COUNT] = {
    [MB64_ENVFX_NONE] = ENVFX_MODE_NONE,
    [MB64_ENVFX_ASHES] = ENVFX_ASHES,
    [MB64_ENVFX_SNOW] = ENVFX_SNOW_NORMAL,
    [MB64_ENVFX_RAIN] = ENVFX_RAIN,
    [MB64_ENVFX_SANDSTORM] = ENVFX_SANDSTORM,
};

/* MB64 saves music as an index into seq_musicmenu_array. Keep this table in
 * the same save-format order so the loader does not invent per-level aliases. */
static const u8 sMb64MusicSeqMap[] = {
    0x03, /* Bob-omb Battlefield */
    0x09, /* Slider */
    0x05, /* Dire, Dire Docks */
    0x05, /* Dire, Dire Docks (Underwater) */
    0x06, /* Lethal Lava Land */
    0x08, /* Cool, Cool Mountain */
    0x0A, /* Big Boo's Haunt */
    0x0C, /* Hazy Maze Cave */
    0x0C, /* Hazy Maze Cave (Haze) */
    0x11, /* Koopa's Road */
    0x16, /* Stage Boss */
    0x07, /* Koopa's Theme */
    0x19, /* Ultimate Koopa */
    0x04, /* Inside the Castle Walls */
    [MB64_MUSIC_INDEX_SKYLOFT] = MB64_SEQ_SKYLOFT, /* Skyloft (Skyward Sword) */
};

/* Convert libmb64 save-format envfx ids to CoopDx runtime particle modes. */
int mb64_integration_envfx_mode_for_e2e(u8 mb64EnvFx) {
    if (mb64EnvFx >= ARRAY_COUNT(sMb64EnvFxMap)) {
        return ENVFX_MODE_NO_OVERRIDE;
    }
    return sMb64EnvFxMap[mb64EnvFx];
}

u16 mb64_integration_music_sequence_for_e2e(u8 mb64Seq) {
    if (mb64Seq < ARRAY_COUNT(sMb64MusicSeqMap) && sMb64MusicSeqMap[mb64Seq] != 0) {
        return sMb64MusicSeqMap[mb64Seq];
    }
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

/**
 * mb64_integration_load() — Load an .mb64 file and store the result.
 *
 * Also calls mb64_render_build() to prepare 3-D geometry (scenario 11),
 * and fills the debug-HUD globals (scenario 5).
 * Returns 1 on success, 0 on failure.
 */
int mb64_integration_load(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    if (gMb64Level != NULL && strcmp(sMb64LoadedPath, path) == 0) {
        printf("[MB64_INTEGRATION] load skipped: already active %s\n", path);
        return 1;
    }

    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_free(gMb64Level);
    gMb64Level = NULL;
    sMb64LoadedPath[0] = '\0';

    gMb64Level = mb64_load(path);
    if (gMb64Level == NULL) {
        printf("[MB64_INTEGRATION] ERROR: failed to load %s\n", path);
        return 0;
    }
    snprintf(sMb64LoadedPath, sizeof(sMb64LoadedPath), "%s", path);

    /* Populate debug HUD globals (scenario 5). */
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

    printf("[MB64_INTEGRATION] loaded %s tiles=%u objs=%u render_build=starting\n",
           path, gMb64Level->header.tile_count,
           gMb64Level->header.object_count);

    /* Build 3-D geometry display list (scenario 11). */
    mb64_render_build(gMb64Level);
    return 1;
}

int mb64_integration_request_load(const char *path) {
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    snprintf(sMb64PendingLoadPath, sizeof(sMb64PendingLoadPath), "%s", path);
    sMb64PendingLoad = 1;
    printf("[MB64_INTEGRATION] queued load %s\n", sMb64PendingLoadPath);
    return 1;
}

int mb64_integration_update(void) {
    int changed = 0;
    if (sMb64PendingLoad) {
        char path[sizeof(sMb64PendingLoadPath)];
        snprintf(path, sizeof(path), "%s", sMb64PendingLoadPath);
        sMb64PendingLoad = 0;
        sMb64PendingLoadPath[0] = '\0';
        if (!mb64_integration_load(path)) {
            return 0;
        }
        changed = 1;
    }

    if (!sMb64PendingActiveAreaApply || gMb64Level == NULL || gCurrentArea == NULL) {
        return changed;
    }

    sMb64PendingActiveAreaApply = 0;
    mb64_integration_apply_theme(gMb64Level);
    mb64_render_on_level_init();
    mb64_collision_load(gMb64Level);
    mb64_collision_set_spawn(gMb64Level);
    mb64_objects_spawn(gMb64Level);

    printf("[MB64_INTEGRATION] active area applied tiles=%u objs=%u\n",
           gMb64Level->header.tile_count, gMb64Level->header.object_count);
    return 1;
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

bool mb64_integration_reset_after_death_warp(void) {
    if (gMb64Level == NULL || gCurrentArea == NULL) {
        return false;
    }

    mb64_integration_reset_spawned_star_state();
    mb64_objects_spawn(gMb64Level);
    mb64_collision_reapply_last_spawn(false);
    printf("[MB64_INTEGRATION] death reset applied objs=%u reds=%d\n",
           gMb64Level->header.object_count,
           gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1);
    return true;
}

bool mb64_integration_is_active(void) {
    return gMb64Level != NULL;
}

/**
 * mb64_integration_free() — Release the currently loaded level.
 */
void mb64_integration_free(void) {
    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_free(gMb64Level);
    mb64_integration_apply_theme(NULL);
    gMb64Level       = NULL;
    sMb64LoadedPath[0] = '\0';
    sMb64PendingActiveAreaApply = 0;
    sMb64PendingLoad = 0;
    sMb64PendingLoadPath[0] = '\0';
    gMb64TileCount   = 0;
    gMb64ObjectCount = 0;
    gMb64LevelName[0] = '\0';
}
