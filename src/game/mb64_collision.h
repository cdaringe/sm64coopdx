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
 *   mb64_collision_set_spawn(lvl)← places Mario at MB64's authored spawn
 */

#include "sm64.h"
#include "mb64.h"

typedef struct {
    s16 x;
    s16 y;
    s16 z;
} Mb64CollisionDebugVertex;

typedef struct {
    s16 surfaceType;
    u8 vertexCount;
    u8 direction;
    u32 indices[4];
} Mb64CollisionDebugFace;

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
 * Teleport Mario to MB64's authored Mario-spawn object. Falls back to a
 * nearby solid tile only when the level has no spawn marker. Also updates
 * gPlayerSpawnInfos[0] so the same position is used on respawn.
 * Safe to call with NULL (no-op).
 */
void mb64_collision_set_spawn(const mb64_level_t *lvl, bool moveMario);

/**
 * Re-apply the last MB64 spawn to CoopDx spawn state after a host warp has
 * rebuilt gPlayerSpawnInfos from vanilla warp nodes. Does not search floors or
 * parse level data; it only uses the already validated MB64 spawn.
 */
bool mb64_collision_reapply_last_spawn(bool moveMario);

bool mb64_collision_last_spawn_authored(void);
void mb64_collision_last_spawn_grid(s16 *x, s16 *y, s16 *z);
void mb64_collision_last_spawn_pos(f32 *x, f32 *y, f32 *z);

void mb64_collision_debug_geometry(const Mb64CollisionDebugVertex **vertices,
                                   u32 *vertexCount,
                                   const Mb64CollisionDebugFace **faces,
                                   u32 *faceCount);

u32 mb64_collision_last_water_region_count(void);
u32 mb64_collision_last_water_dropped_region_count(void);
u32 mb64_collision_last_water_overlap_count(void);
void mb64_collision_last_water_overlap_bounds(s16 *loX, s16 *loZ, s16 *hiX, s16 *hiZ,
                                              s16 *lowerY, s16 *upperY);

/**
 * Translate an MB64 material to the CoopDx runtime surface type used in the
 * loaded terrain. This intentionally adapts MB64 source surface IDs whose
 * numeric values collide with different CoopDx-only surface constants.
 */
s16 mb64_collision_surface_for_material(u8 material);

/**
 * MB64-authored water-level query with Mario Builder 64's Y-aware stacked-water
 * semantics. Use for Mario while an MB64 level is active; stock CoopDx
 * find_water_level(x,z) cannot distinguish vertically overlapping water.
 */
f32 mb64_collision_find_water_level(f32 x, f32 y, f32 z);

/**
 * Active MB64 level playable X/Z bounds in CoopDx world units. The minimum is
 * inclusive in MB64's source contract and the maximum is exclusive.
 */
bool mb64_collision_world_bounds(f32 *min, f32 *max);

/**
 * Clamp an X/Z position into MB64's authored playable bounds for the active
 * level. Returns true when either coordinate was changed.
 */
bool mb64_collision_clamp_world_xz(f32 *x, f32 *z);

/**
 * True when a world-space point lies inside a solid MB64 collision tile.
 * This uses the active MB64 collision grid built by mb64_collision_load().
 */
bool mb64_collision_world_point_inside_solid(f32 x, f32 y, f32 z);

#endif /* MB64_COLLISION_H */
