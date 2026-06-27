#include "smlua_mb64_collision_probe.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "game/game_init.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/mb64_collision.h"
#include "game/mb64_integration.h"
#include "game/mb64_units.h"
#include "mb64_tile_types.h"

#define MB64_PROBE_GRID_CENTRE 32
#define MB64_PROBE_TILE_SCALE MB64_TILE_SCALE_F
#define MB64_PROBE_GRID_SIZE 64
#define MB64_PROBE_WALL_RADIUS 80.0f
#define MB64_PROBE_WALL_OFFSET_Y 60.0f
#define MB64_PROBE_AHEAD_COUNT 5

static const f32 sMb64ProbeAheadDistances[MB64_PROBE_AHEAD_COUNT] = { 45.0f, 90.0f, 135.0f, 190.0f, 260.0f };

static s32 mb64_probe_world_to_grid(f32 world) {
    return (s32)floorf((world / MB64_PROBE_TILE_SCALE) + (f32)MB64_PROBE_GRID_CENTRE);
}

static const mb64_tile_t *mb64_probe_tile_at(s32 gx, s32 gy, s32 gz) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    if ((u32)gx >= MB64_PROBE_GRID_SIZE || (u32)gy >= MB64_PROBE_GRID_SIZE || (u32)gz >= MB64_PROBE_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == gx && tile->y == gy && tile->z == gz) {
            return tile;
        }
    }
    return NULL;
}

static const mb64_tile_t *mb64_probe_tile_for_floor(s32 gx, f32 floorY, s32 gz, s32 *outGridY) {
    const mb64_tile_t *best = NULL;
    f32 bestDelta = 1000000.0f;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    if ((u32)gx >= MB64_PROBE_GRID_SIZE || (u32)gz >= MB64_PROBE_GRID_SIZE) { return NULL; }

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x != gx || tile->z != gz || !mb64_tile_has_collision(tile)) {
            continue;
        }
        const f32 tileBottomY = (f32)tile->y * MB64_PROBE_TILE_SCALE;
        const f32 tileTopY = (f32)(tile->y + 1) * MB64_PROBE_TILE_SCALE;
        f32 delta = fabsf(floorY - tileBottomY);
        const f32 topDelta = fabsf(floorY - tileTopY);
        if (topDelta < delta) {
            delta = topDelta;
        }
        if (best == NULL || delta < bestDelta) {
            best = tile;
            bestDelta = delta;
        }
    }

    if (best != NULL && outGridY != NULL) {
        *outGridY = best->y;
    }
    return best;
}

static void mb64_probe_push_surface(lua_State *L, const struct Surface *surface) {
    lua_newtable(L);
    if (surface == NULL) {
        return;
    }
    lua_pushinteger(L, surface->type);
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, surface->flags);
    lua_setfield(L, -2, "flags");
    lua_pushnumber(L, surface->normal.x);
    lua_setfield(L, -2, "nx");
    lua_pushnumber(L, surface->normal.y);
    lua_setfield(L, -2, "ny");
    lua_pushnumber(L, surface->normal.z);
    lua_setfield(L, -2, "nz");
    lua_pushinteger(L, surface->lowerY);
    lua_setfield(L, -2, "lowerY");
    lua_pushinteger(L, surface->upperY);
    lua_setfield(L, -2, "upperY");
    lua_pushinteger(L, surface->vertex1[0]);
    lua_setfield(L, -2, "v1x");
    lua_pushinteger(L, surface->vertex1[1]);
    lua_setfield(L, -2, "v1y");
    lua_pushinteger(L, surface->vertex1[2]);
    lua_setfield(L, -2, "v1z");
    lua_pushinteger(L, surface->vertex2[0]);
    lua_setfield(L, -2, "v2x");
    lua_pushinteger(L, surface->vertex2[1]);
    lua_setfield(L, -2, "v2y");
    lua_pushinteger(L, surface->vertex2[2]);
    lua_setfield(L, -2, "v2z");
    lua_pushinteger(L, surface->vertex3[0]);
    lua_setfield(L, -2, "v3x");
    lua_pushinteger(L, surface->vertex3[1]);
    lua_setfield(L, -2, "v3y");
    lua_pushinteger(L, surface->vertex3[2]);
    lua_setfield(L, -2, "v3z");
    lua_pushboolean(L, surface->object != NULL);
    lua_setfield(L, -2, "object");
}

static void mb64_probe_push_surface_array(lua_State *L, struct Surface **walls, s32 wallCount) {
    lua_newtable(L);
    for (s32 i = 0; i < wallCount && i < 4; i++) {
        mb64_probe_push_surface(L, walls[i]);
        lua_rawseti(L, -2, i + 1);
    }
}

static void mb64_probe_push_tile(lua_State *L, s32 gx, s32 gy, s32 gz) {
    const mb64_tile_t *tile = mb64_probe_tile_at(gx, gy, gz);
    lua_newtable(L);
    lua_pushinteger(L, gx);
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, gy);
    lua_setfield(L, -2, "y");
    lua_pushinteger(L, gz);
    lua_setfield(L, -2, "z");
    if (tile == NULL) {
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "present");
        return;
    }
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "present");
    lua_pushinteger(L, tile->type);
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, tile->mat);
    lua_setfield(L, -2, "mat");
    lua_pushinteger(L, tile->rot);
    lua_setfield(L, -2, "rot");
    lua_pushboolean(L, mb64_tile_has_collision(tile));
    lua_setfield(L, -2, "solid");
    if (gMb64Level != NULL) {
        lua_pushinteger(L, mb64_resolve_tile_material(gMb64Level, tile, TRUE));
        lua_setfield(L, -2, "resolvedMat");
    }
}

/**
 * mb64_get_collision_probe() -> table or nil
 *
 * Runtime-only MB64 field diagnostic for invisible collision reports. It
 * returns Mario position/action/input, the actual SM64 floor/wall query result,
 * and nearby MB64 tile ids/materials so screenshots contain enough state to
 * reproduce a bad collision without guessing.
 */
int smlua_func_mb64_get_collision_probe(lua_State *L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    if (gMb64Level == NULL || gMarioState == NULL) {
        lua_pushnil(L);
        return 1;
    }

    struct MarioState *m = gMarioState;
    struct Surface *floor = NULL;
    f32 floorY = find_floor(m->pos[0], m->pos[1] + 160.0f, m->pos[2], &floor);
    struct WallCollisionData wallData = { 0 };
    wallData.x = m->pos[0];
    wallData.y = m->pos[1];
    wallData.z = m->pos[2];
    wallData.offsetY = MB64_PROBE_WALL_OFFSET_Y;
    wallData.radius = MB64_PROBE_WALL_RADIUS;
    f32 beforeX = wallData.x;
    f32 beforeZ = wallData.z;
    s32 wallCount = find_wall_collisions(&wallData);
    struct Surface *aheadWalls[4] = { 0 };
    s32 aheadWallCount = 0;
    f32 aheadWallDistance = 0.0f;
    f32 aheadProbeX = m->pos[0];
    f32 aheadProbeY = m->pos[1];
    f32 aheadProbeZ = m->pos[2];
    f32 aheadWallPushX = 0.0f;
    f32 aheadWallPushZ = 0.0f;
    Vec3f blockerSource = { m->pos[0], m->pos[1] + MB64_PROBE_WALL_OFFSET_Y, m->pos[2] };
    Vec3f blockerClosest = { m->pos[0], m->pos[1] + MB64_PROBE_WALL_OFFSET_Y, m->pos[2] };
    f32 blockerHorizontalDistance = 0.0f;
    f32 blockerPlaneOffset = 0.0f;
    const s16 probeYaw = m->intendedMag > 1.0f ? m->intendedYaw : m->faceAngle[1];
    const f32 probeDirX = sins(probeYaw);
    const f32 probeDirZ = coss(probeYaw);
    for (s32 probeIndex = 0; probeIndex < MB64_PROBE_AHEAD_COUNT; probeIndex++) {
        const f32 distance = sMb64ProbeAheadDistances[probeIndex];
        struct WallCollisionData aheadData = { 0 };
        aheadData.x = m->pos[0] + probeDirX * distance;
        aheadData.y = m->pos[1];
        aheadData.z = m->pos[2] + probeDirZ * distance;
        aheadData.offsetY = MB64_PROBE_WALL_OFFSET_Y;
        aheadData.radius = MB64_PROBE_WALL_RADIUS;
        const f32 aheadBeforeX = aheadData.x;
        const f32 aheadBeforeZ = aheadData.z;
        const s32 probeWallCount = find_wall_collisions(&aheadData);
        const f32 probePushX = aheadData.x - aheadBeforeX;
        const f32 probePushZ = aheadData.z - aheadBeforeZ;
        if (probeWallCount > 0 || fabsf(probePushX) + fabsf(probePushZ) > 0.5f) {
            aheadWallCount = probeWallCount;
            aheadWallDistance = distance;
            aheadProbeX = aheadBeforeX;
            aheadProbeY = aheadData.y;
            aheadProbeZ = aheadBeforeZ;
            aheadWallPushX = probePushX;
            aheadWallPushZ = probePushZ;
            for (s32 i = 0; i < probeWallCount && i < 4; i++) {
                aheadWalls[i] = aheadData.walls[i];
            }
            break;
        }
    }

    s16 spawnGridX = -1;
    s16 spawnGridY = -1;
    s16 spawnGridZ = -1;
    mb64_collision_last_spawn_grid(&spawnGridX, &spawnGridY, &spawnGridZ);

    const s32 gridX = mb64_probe_world_to_grid(m->pos[0]);
    s32 gridY = (s32)floorf(floorY / MB64_PROBE_TILE_SCALE);
    const s32 gridZ = mb64_probe_world_to_grid(m->pos[2]);
    const mb64_tile_t *tile = mb64_probe_tile_for_floor(gridX, floorY, gridZ, &gridY);
    const struct Surface *blocker = wallCount > 0 ? wallData.walls[0] : aheadWalls[0];
    if (blocker != NULL) {
        blockerSource[0] = wallCount > 0 ? beforeX : aheadProbeX;
        blockerSource[1] = (wallCount > 0 ? m->pos[1] : aheadProbeY) + MB64_PROBE_WALL_OFFSET_Y;
        blockerSource[2] = wallCount > 0 ? beforeZ : aheadProbeZ;
        closest_point_to_triangle((struct Surface *)blocker, blockerSource, blockerClosest);
        const f32 dx = blockerSource[0] - blockerClosest[0];
        const f32 dz = blockerSource[2] - blockerClosest[2];
        blockerHorizontalDistance = sqrtf(dx * dx + dz * dz);
        blockerPlaneOffset = blocker->normal.x * blockerSource[0]
            + blocker->normal.y * blockerSource[1]
            + blocker->normal.z * blockerSource[2]
            + blocker->originOffset;
    }
    if (wallCount > 0 || aheadWallCount > 0) {
        static s32 sLastMb64CollisionProbeLogFrame = -10000;
        static char sLastMb64CollisionProbeSignature[160] = { 0 };
        char signature[160] = { 0 };
        snprintf(signature, sizeof(signature), "%d:%d:%d:%d:%d:%.0f:%p",
                 gridX, gridY, gridZ, wallCount, aheadWallCount, (double)aheadWallDistance, (const void *)blocker);
        if (strncmp(signature, sLastMb64CollisionProbeSignature, sizeof(sLastMb64CollisionProbeSignature)) != 0 ||
            gGlobalTimer - sLastMb64CollisionProbeLogFrame >= 15) {
            snprintf(sLastMb64CollisionProbeSignature, sizeof(sLastMb64CollisionProbeSignature), "%s", signature);
            sLastMb64CollisionProbeLogFrame = gGlobalTimer;
            printf("[MB64_COLLISION_PROBE] frame=%d pos=(%.1f,%.1f,%.1f) grid=(%d,%d,%d) tile=(present=%d type=%d mat=%d rot=%d solid=%d) floor=(present=%d y=%.1f type=%d n=%.3f,%.3f,%.3f) walls=%d ahead=(walls=%d dist=%.1f probe=%.1f,%.1f,%.1f push=%.1f,%.1f yaw=%d dir=%.3f,%.3f) blocker=(present=%d type=%d obj=%d n=%.3f,%.3f,%.3f source=%.1f,%.1f,%.1f closest=%.1f,%.1f,%.1f gap=%.1f plane=%.1f v1=%d,%d,%d v2=%d,%d,%d v3=%d,%d,%d) push=(%.1f,%.1f)\n",
                   gGlobalTimer,
                   (double)m->pos[0], (double)m->pos[1], (double)m->pos[2],
                   gridX, gridY, gridZ,
                   tile != NULL ? 1 : 0,
                   tile != NULL ? tile->type : -1,
                   tile != NULL ? mb64_resolve_tile_material(gMb64Level, tile, TRUE) : -1,
                   tile != NULL ? tile->rot : -1,
                   tile != NULL && mb64_tile_has_collision(tile) ? 1 : 0,
                   floor != NULL ? 1 : 0,
                   (double)floorY,
                   floor != NULL ? floor->type : -1,
                   floor != NULL ? (double)floor->normal.x : 0.0,
                   floor != NULL ? (double)floor->normal.y : 0.0,
                   floor != NULL ? (double)floor->normal.z : 0.0,
                   wallCount,
                   aheadWallCount,
                   (double)aheadWallDistance,
                   (double)aheadProbeX, (double)aheadProbeY, (double)aheadProbeZ,
                   (double)aheadWallPushX, (double)aheadWallPushZ,
                   probeYaw,
                   (double)probeDirX, (double)probeDirZ,
                   blocker != NULL ? 1 : 0,
                   blocker != NULL ? blocker->type : -1,
                   blocker != NULL && blocker->object != NULL ? 1 : 0,
                   blocker != NULL ? (double)blocker->normal.x : 0.0,
                   blocker != NULL ? (double)blocker->normal.y : 0.0,
                   blocker != NULL ? (double)blocker->normal.z : 0.0,
                   (double)blockerSource[0],
                   (double)blockerSource[1],
                   (double)blockerSource[2],
                   (double)blockerClosest[0],
                   (double)blockerClosest[1],
                   (double)blockerClosest[2],
                   (double)blockerHorizontalDistance,
                   (double)blockerPlaneOffset,
                   blocker != NULL ? blocker->vertex1[0] : 0,
                   blocker != NULL ? blocker->vertex1[1] : 0,
                   blocker != NULL ? blocker->vertex1[2] : 0,
                   blocker != NULL ? blocker->vertex2[0] : 0,
                   blocker != NULL ? blocker->vertex2[1] : 0,
                   blocker != NULL ? blocker->vertex2[2] : 0,
                   blocker != NULL ? blocker->vertex3[0] : 0,
                   blocker != NULL ? blocker->vertex3[1] : 0,
                   blocker != NULL ? blocker->vertex3[2] : 0,
                   (double)(wallData.x - beforeX),
                   (double)(wallData.z - beforeZ));
            fflush(stdout);
        }
    }

    lua_newtable(L);
    lua_pushinteger(L, gGlobalTimer);
    lua_setfield(L, -2, "frame");
    lua_pushnumber(L, m->pos[0]);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, m->pos[1]);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, m->pos[2]);
    lua_setfield(L, -2, "z");
    lua_pushinteger(L, m->action);
    lua_setfield(L, -2, "action");
    lua_pushnumber(L, m->forwardVel);
    lua_setfield(L, -2, "forwardVel");
    lua_pushnumber(L, m->intendedMag);
    lua_setfield(L, -2, "intendedMag");
    lua_pushinteger(L, m->intendedYaw);
    lua_setfield(L, -2, "intendedYaw");
    lua_pushinteger(L, m->faceAngle[1]);
    lua_setfield(L, -2, "faceYaw");
    lua_pushinteger(L, probeYaw);
    lua_setfield(L, -2, "probeYaw");
    lua_pushnumber(L, probeDirX);
    lua_setfield(L, -2, "probeDirX");
    lua_pushnumber(L, probeDirZ);
    lua_setfield(L, -2, "probeDirZ");
    lua_pushnumber(L, floorY);
    lua_setfield(L, -2, "floorY");
    lua_pushboolean(L, floor != NULL);
    lua_setfield(L, -2, "hasFloor");
    lua_pushinteger(L, wallCount);
    lua_setfield(L, -2, "wallCount");
    lua_pushnumber(L, wallData.x - beforeX);
    lua_setfield(L, -2, "wallPushX");
    lua_pushnumber(L, wallData.z - beforeZ);
    lua_setfield(L, -2, "wallPushZ");
    lua_pushinteger(L, aheadWallCount);
    lua_setfield(L, -2, "aheadWallCount");
    lua_pushnumber(L, aheadWallDistance);
    lua_setfield(L, -2, "aheadWallDistance");
    lua_pushnumber(L, aheadProbeX);
    lua_setfield(L, -2, "aheadProbeX");
    lua_pushnumber(L, aheadProbeY);
    lua_setfield(L, -2, "aheadProbeY");
    lua_pushnumber(L, aheadProbeZ);
    lua_setfield(L, -2, "aheadProbeZ");
    lua_pushnumber(L, aheadWallPushX);
    lua_setfield(L, -2, "aheadWallPushX");
    lua_pushnumber(L, aheadWallPushZ);
    lua_setfield(L, -2, "aheadWallPushZ");
    lua_pushnumber(L, blockerSource[0]);
    lua_setfield(L, -2, "blockerSourceX");
    lua_pushnumber(L, blockerSource[1]);
    lua_setfield(L, -2, "blockerSourceY");
    lua_pushnumber(L, blockerSource[2]);
    lua_setfield(L, -2, "blockerSourceZ");
    lua_pushnumber(L, blockerClosest[0]);
    lua_setfield(L, -2, "blockerClosestX");
    lua_pushnumber(L, blockerClosest[1]);
    lua_setfield(L, -2, "blockerClosestY");
    lua_pushnumber(L, blockerClosest[2]);
    lua_setfield(L, -2, "blockerClosestZ");
    lua_pushnumber(L, blockerHorizontalDistance);
    lua_setfield(L, -2, "blockerGap");
    lua_pushnumber(L, blockerPlaneOffset);
    lua_setfield(L, -2, "blockerPlaneOffset");
    lua_pushinteger(L, gridX);
    lua_setfield(L, -2, "gridX");
    lua_pushinteger(L, gridY);
    lua_setfield(L, -2, "gridY");
    lua_pushinteger(L, gridZ);
    lua_setfield(L, -2, "gridZ");
    lua_pushinteger(L, spawnGridX);
    lua_setfield(L, -2, "spawnGridX");
    lua_pushinteger(L, spawnGridY);
    lua_setfield(L, -2, "spawnGridY");
    lua_pushinteger(L, spawnGridZ);
    lua_setfield(L, -2, "spawnGridZ");

    if (tile != NULL) {
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, "tilePresent");
        lua_pushinteger(L, tile->type);
        lua_setfield(L, -2, "tileType");
        lua_pushinteger(L, tile->mat);
        lua_setfield(L, -2, "tileMat");
        lua_pushinteger(L, tile->rot);
        lua_setfield(L, -2, "tileRot");
        lua_pushboolean(L, mb64_tile_has_collision(tile));
        lua_setfield(L, -2, "tileSolid");
        lua_pushinteger(L, mb64_resolve_tile_material(gMb64Level, tile, TRUE));
        lua_setfield(L, -2, "tileResolvedMat");
    } else {
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "tilePresent");
    }

    mb64_probe_push_surface(L, floor);
    lua_setfield(L, -2, "floor");

    mb64_probe_push_surface_array(L, wallData.walls, wallCount);
    lua_setfield(L, -2, "walls");

    mb64_probe_push_surface_array(L, aheadWalls, aheadWallCount);
    lua_setfield(L, -2, "aheadWalls");

    lua_newtable(L);
    s32 outIndex = 1;
    for (s32 dz = -2; dz <= 2; dz++) {
        for (s32 dx = -2; dx <= 2; dx++) {
            mb64_probe_push_tile(L, gridX + dx, gridY, gridZ + dz);
            lua_rawseti(L, -2, outIndex++);
        }
    }
    lua_setfield(L, -2, "tiles");
    return 1;
}
