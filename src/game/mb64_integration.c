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
#include "mb64.h"
#include "mb64_integration.h"
#include "mb64_render.h"
#include "mb64_collision.h"
#include "mb64_objects.h"
#include "area.h"
#include "debug_hud.h"

/* Currently loaded level; NULL until mb64_integration_load() succeeds. */
mb64_level_t *gMb64Level = NULL;

/**
 * mb64_integration_load() — Load an .mb64 file and store the result.
 *
 * Also calls mb64_render_build() to prepare 3-D geometry (scenario 11),
 * and fills the debug-HUD globals (scenario 5).
 * Returns 1 on success, 0 on failure.
 */
int mb64_integration_load(const char *path) {
    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_free(gMb64Level);

    gMb64Level = mb64_load(path);
    if (gMb64Level == NULL) {
        printf("[MB64_INTEGRATION] ERROR: failed to load %s\n", path);
        return 0;
    }

    /* Populate debug HUD globals (scenario 5). */
    gMb64TileCount   = (s32)gMb64Level->header.tile_count;
    gMb64ObjectCount = (s32)gMb64Level->header.object_count;
    /* Author field (31 bytes + NUL) doubles as level name. */
    snprintf(gMb64LevelName, MB64_LEVEL_NAME_MAX, "%.*s", 31,
             gMb64Level->header.author);

    /* Build 3-D geometry display list (scenario 11). */
    mb64_render_build(gMb64Level);

    /* Update collision terrain if an area is already active (Lua-trigger path).
     * When called during level init, level_update.c re-calls mb64_collision_load
     * after load_area() has reset the surface partition. */
    if (gCurrentArea != NULL) {
        mb64_collision_load(gMb64Level);
        mb64_collision_set_spawn(gMb64Level);
        mb64_objects_spawn(gMb64Level);
    }

    printf("[MB64_INTEGRATION] loaded %s tiles=%u objs=%u render_ready=%d\n",
           path, gMb64Level->header.tile_count,
           gMb64Level->header.object_count, gMb64RenderReady);
    return 1;
}

/**
 * mb64_integration_free() — Release the currently loaded level.
 */
void mb64_integration_free(void) {
    mb64_render_free();
    mb64_collision_free();
    mb64_objects_free();
    mb64_free(gMb64Level);
    gMb64Level       = NULL;
    gMb64TileCount   = 0;
    gMb64ObjectCount = 0;
    gMb64LevelName[0] = '\0';
}
