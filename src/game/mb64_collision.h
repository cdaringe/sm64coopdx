#ifndef MB64_COLLISION_H
#define MB64_COLLISION_H

/**
 * mb64_collision.h — Scenario 12: SM64 collision terrain from mb64 tiles.
 *
 * Builds a SM64 binary terrain buffer from the solid tiles in a parsed
 * mb64_level_t and registers it via load_area_terrain(), replacing the
 * current area's static surface partition with mb64 floors and walls.
 *
 * Call order each level init:
 *   load_area()                  ← resets terrain to original
 *   mb64_collision_load(lvl)     ← replaces terrain with mb64 surfaces
 *   mb64_collision_set_spawn(lvl)← places Mario above the nearest floor
 */

#include "mb64.h"

/**
 * Build SM64 binary terrain from mb64 solid tiles and register it with
 * the static-surface partition via load_area_terrain().
 * Safe to call with NULL (no-op).
 */
void mb64_collision_load(const mb64_level_t *lvl);

/**
 * Free the malloc'd terrain data buffer.
 */
void mb64_collision_free(void);

/**
 * Teleport Mario 300 units above the solid tile nearest to the level's
 * horizontal centre (grid 32,*,32).  Also updates gPlayerSpawnInfos[0]
 * so the same position is used on respawn.
 * Safe to call with NULL (no-op).
 */
void mb64_collision_set_spawn(const mb64_level_t *lvl);

#endif /* MB64_COLLISION_H */
