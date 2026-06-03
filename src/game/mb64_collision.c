/**
 * mb64_collision.c — Scenario 12: SM64 collision terrain from mb64 tiles.
 *
 * Coordinate mapping (identical to mb64_render.c):
 *   world_x = (tx - 32) * 150   (centres the 64-wide grid at x=0)
 *   world_y =  ty        * 150   (y=0 → ground)
 *   world_z = (tz - 32) * 150
 *
 * Terrain buffer format (s16 words, matches load_area_terrain parser):
 *   TERRAIN_LOAD_VERTICES (0x40)
 *   vtx_count
 *   [x y z] × vtx_count          ← s16 world-space coordinates
 *   SURFACE_DEFAULT (0x00)
 *   tri_count
 *   [v0 v1 v2] × tri_count       ← s16 global vertex indices
 *   TERRAIN_LOAD_END (0x42)
 *
 * libmb64 owns MB64 tile solidity, shaped faces, occlusion, and material
 * resolution. This module only converts libmb64 mesh faces into SM64's
 * TERRAIN_LOAD_* s16 stream.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "sm64.h"
#include "area.h"
#include "level_update.h"
#include "mario.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "mb64.h"
#include "mb64_collision.h"

/* ── Coordinate constants (must match mb64_render.c) ─────────────────── */
#define MB64_TILE_SCALE   150
#define MB64_TILE_SUBUNITS 16
#define MB64_GRID_CENTRE   32
#define MB64_GRID_SIZE     64
#define MB64_TILE_TROLL    22
#define MB64_BAD_FLOOR_Y   (-10000.0f)
#define MB64_SPAWN_FLOOR_PROBE 300.0f
#define MB64_SPAWN_MAX_FLOOR_GAP 25.0f

/* ── Solid-tile presence grid [z][y][x] ──────────────────────────────── */
static u8 sSolidGrid[MB64_GRID_SIZE][MB64_GRID_SIZE][MB64_GRID_SIZE];

/* ── Heap-allocated terrain data (s16 words) ─────────────────────────── */
static s16 *sTerrainData = NULL;

static bool sLastSpawnAuthored = false;
static s16 sLastSpawnGridX = -1;
static s16 sLastSpawnGridY = -1;
static s16 sLastSpawnGridZ = -1;
static f32 sLastSpawnX = 0.0f;
static f32 sLastSpawnY = 0.0f;
static f32 sLastSpawnZ = 0.0f;

bool mb64_collision_last_spawn_authored(void) {
    return sLastSpawnAuthored;
}

void mb64_collision_last_spawn_grid(s16 *x, s16 *y, s16 *z) {
    if (x != NULL) { *x = sLastSpawnGridX; }
    if (y != NULL) { *y = sLastSpawnGridY; }
    if (z != NULL) { *z = sLastSpawnGridZ; }
}

void mb64_collision_last_spawn_pos(f32 *x, f32 *y, f32 *z) {
    if (x != NULL) { *x = sLastSpawnX; }
    if (y != NULL) { *y = sLastSpawnY; }
    if (z != NULL) { *z = sLastSpawnZ; }
}

static s16 mb64_world_x(u8 gridX) {
    return (s16)(((s32)gridX - MB64_GRID_CENTRE) * MB64_TILE_SCALE + (MB64_TILE_SCALE / 2));
}

static s16 mb64_world_y(u8 gridY) {
    return (s16)((s32)gridY * MB64_TILE_SCALE);
}

static s16 mb64_world_z(u8 gridZ) {
    return (s16)(((s32)gridZ - MB64_GRID_CENTRE) * MB64_TILE_SCALE + (MB64_TILE_SCALE / 2));
}

static int solid_at(int x, int y, int z);

static void mb64_collision_apply_spawn(s16 wx, s16 wy, s16 wz, s16 yaw) {
    gPlayerSpawnInfos[0].startPos[0] = wx;
    gPlayerSpawnInfos[0].startPos[1] = wy;
    gPlayerSpawnInfos[0].startPos[2] = wz;
    gPlayerSpawnInfos[0].startAngle[1] = yaw;
    gPlayerSpawnInfos[0].areaIndex = gCurrAreaIndex;

    if (gMarioState != NULL) {
        gMarioState->pos[0] = (f32)wx;
        gMarioState->pos[1] = (f32)wy;
        gMarioState->pos[2] = (f32)wz;
        gMarioState->faceAngle[1] = yaw;
        gMarioState->vel[0] = 0.0f;
        gMarioState->vel[1] = 0.0f;
        gMarioState->vel[2] = 0.0f;
        gMarioState->forwardVel = 0.0f;
        set_mario_action(gMarioState, ACT_IDLE, 0);
        if (gMarioState->marioObj != NULL) {
            gMarioState->marioObj->header.gfx.pos[0] = (f32)wx;
            gMarioState->marioObj->header.gfx.pos[1] = (f32)wy;
            gMarioState->marioObj->header.gfx.pos[2] = (f32)wz;
            gMarioState->marioObj->header.gfx.angle[1] = yaw;
        }
    }
}

/* ── Internal helpers ─────────────────────────────────────────────────── */

static int mb64_tile_is_collision_solid(const mb64_tile_t *t) {
    return mb64_tile_has_collision(t);
}

static int mb64_floor_div(int a, int b) {
    int q = a / b;
    int r = a % b;
    return (r != 0 && ((r < 0) != (b < 0))) ? q - 1 : q;
}

static int mb64_mesh_face_lateral_dir(uint8_t direction, int *dx, int *dz) {
    *dx = 0;
    *dz = 0;
    switch (direction) {
        case MB64_MESH_FACE_POS_X:
            *dx = 1;
            return 1;
        case MB64_MESH_FACE_NEG_X:
            *dx = -1;
            return 1;
        case MB64_MESH_FACE_POS_Z:
            *dz = 1;
            return 1;
        case MB64_MESH_FACE_NEG_Z:
            *dz = -1;
            return 1;
        default:
            return 0;
    }
}

static int mb64_mesh_face_tile_grid(const mb64_mesh_face_t *face, int *tileX, int *tileY, int *tileZ) {
    int minX = face->v[0][0];
    int minY = face->v[0][1];
    int minZ = face->v[0][2];
    int maxX = face->v[0][0];
    int maxZ = face->v[0][2];
    for (u8 i = 1; i < face->vertex_count; i++) {
        if (face->v[i][0] < minX) { minX = face->v[i][0]; }
        if (face->v[i][1] < minY) { minY = face->v[i][1]; }
        if (face->v[i][2] < minZ) { minZ = face->v[i][2]; }
        if (face->v[i][0] > maxX) { maxX = face->v[i][0]; }
        if (face->v[i][2] > maxZ) { maxZ = face->v[i][2]; }
    }

    *tileY = mb64_floor_div(minY, MB64_TILE_SUBUNITS);
    switch (face->direction) {
        case MB64_MESH_FACE_POS_X:
            *tileX = mb64_floor_div(maxX, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE - 1;
            *tileZ = mb64_floor_div(minZ, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            return 1;
        case MB64_MESH_FACE_NEG_X:
            *tileX = mb64_floor_div(minX, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            *tileZ = mb64_floor_div(minZ, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            return 1;
        case MB64_MESH_FACE_POS_Z:
            *tileX = mb64_floor_div(minX, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            *tileZ = mb64_floor_div(maxZ, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE - 1;
            return 1;
        case MB64_MESH_FACE_NEG_Z:
            *tileX = mb64_floor_div(minX, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            *tileZ = mb64_floor_div(minZ, MB64_TILE_SUBUNITS) + MB64_GRID_CENTRE;
            return 1;
        default:
            return 0;
    }
}

static int mb64_mesh_face_is_hidden_lateral_seam(const mb64_mesh_face_t *face) {
    int dx = 0;
    int dz = 0;
    int tileX = 0;
    int tileY = 0;
    int tileZ = 0;
    if (!mb64_mesh_face_lateral_dir(face->direction, &dx, &dz)) return 0;
    if (!mb64_mesh_face_tile_grid(face, &tileX, &tileY, &tileZ)) return 0;
    return solid_at(tileX + dx, tileY, tileZ + dz);
}

static int mb64_mesh_face_has_collision(const mb64_mesh_face_t *face) {
    if (face->is_water || face->tile_type == MB64_TILE_TROLL) {
        return 0;
    }
    if (mb64_mesh_face_is_hidden_lateral_seam(face)) {
        return 0;
    }
    return face->direction != MB64_MESH_FACE_BOTTOM;
}

/** Returns 1 if the tile at (x,y,z) is solid; bounds-safe. */
static int solid_at(int x, int y, int z) {
    if ((unsigned)x >= MB64_GRID_SIZE) return 0;
    if ((unsigned)y >= MB64_GRID_SIZE) return 0;
    if ((unsigned)z >= MB64_GRID_SIZE) return 0;
    return sSolidGrid[z][y][x];
}

static int mb64_spawn_floor_is_valid(struct Surface *floor, f32 floorY) {
    return floor != NULL && floorY > MB64_BAD_FLOOR_Y;
}

static int mb64_spawn_floor_is_safe(struct Surface *floor, f32 floorY) {
    if (!mb64_spawn_floor_is_valid(floor, floorY)) return 0;
    if (floor->type == SURFACE_BURNING || floor->type == SURFACE_DEATH_PLANE) return 0;
    if (SURFACE_IS_QUICKSAND(floor->type)) return 0;
    return 1;
}

static int mb64_spawn_tile_has_clearance(int x, int y, int z) {
    if (!solid_at(x, y, z)) return 0;
    if (solid_at(x, y + 1, z)) return 0;
    if (solid_at(x, y + 2, z)) return 0;
    return 1;
}

static int mb64_spawn_tile_clearance_score(int x, int y, int z) {
    int clearance = 0;
    for (int dz = -2; dz <= 2; dz++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (!solid_at(x + dx, y + 1, z + dz)) {
                clearance++;
            }
        }
    }
    return clearance;
}

static int mb64_spawn_tile_floor_y(int x, int y, int z, s16 *outWx, s16 *outWy, s16 *outWz, f32 *outFloorY) {
    s16 wx = mb64_world_x((u8)x);
    s16 wy = (s16)((y + 1) * MB64_TILE_SCALE);
    s16 wz = mb64_world_z((u8)z);
    struct Surface *floor = NULL;
    f32 floorY = find_floor((f32)wx, (f32)wy + MB64_SPAWN_FLOOR_PROBE, (f32)wz, &floor);

    if (!mb64_spawn_floor_is_safe(floor, floorY)) return 0;
    if (abs((int)((f32)wy - floorY)) > MB64_SPAWN_MAX_FLOOR_GAP) return 0;

    if (outWx != NULL) { *outWx = wx; }
    if (outWy != NULL) { *outWy = (s16)floorY; }
    if (outWz != NULL) { *outWz = wz; }
    if (outFloorY != NULL) { *outFloorY = floorY; }
    return 1;
}

static int mb64_find_safe_spawn_tile(const mb64_level_t *lvl, int preferX, int preferY, int preferZ,
                                     int hasPreference, int *outX, int *outY, int *outZ,
                                     s16 *outWx, s16 *outWy, s16 *outWz, int *outClearance) {
    int best_tx = -1;
    int best_ty = 0x7FFF;
    int best_tz = -1;
    int best_dist2 = 0x7FFFFFFF;
    int best_clearance = -1;
    s16 best_wx = 0;
    s16 best_wy = 0;
    s16 best_wz = 0;

    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;
        if (!mb64_spawn_tile_has_clearance(t->x, t->y, t->z)) continue;

        s16 wx = 0;
        s16 wy = 0;
        s16 wz = 0;
        if (!mb64_spawn_tile_floor_y(t->x, t->y, t->z, &wx, &wy, &wz, NULL)) continue;

        int clearance = mb64_spawn_tile_clearance_score(t->x, t->y, t->z);
        int dx = (int)t->x - (hasPreference ? preferX : MB64_GRID_CENTRE);
        int dy = (int)t->y - (hasPreference ? preferY : t->y);
        int dz = (int)t->z - (hasPreference ? preferZ : MB64_GRID_CENTRE);
        int dist2 = dx * dx + dz * dz + dy * dy;

        if (best_tx < 0 ||
            (hasPreference && dist2 < best_dist2) ||
            (hasPreference && dist2 == best_dist2 && clearance > best_clearance) ||
            (!hasPreference && clearance > best_clearance) ||
            (!hasPreference && clearance == best_clearance && dist2 < best_dist2) ||
            (clearance == best_clearance && dist2 == best_dist2 && (int)t->y < best_ty)) {
            best_clearance = clearance;
            best_dist2 = dist2;
            best_tx = t->x;
            best_ty = t->y;
            best_tz = t->z;
            best_wx = wx;
            best_wy = wy;
            best_wz = wz;
        }
    }

    if (best_tx < 0) return 0;
    if (outX != NULL) { *outX = best_tx; }
    if (outY != NULL) { *outY = best_ty; }
    if (outZ != NULL) { *outZ = best_tz; }
    if (outWx != NULL) { *outWx = best_wx; }
    if (outWy != NULL) { *outWy = best_wy; }
    if (outWz != NULL) { *outWz = best_wz; }
    if (outClearance != NULL) { *outClearance = best_clearance; }
    return 1;
}

/* ── Public API ───────────────────────────────────────────────────────── */

void mb64_collision_free(void) {
    if (sTerrainData) { free(sTerrainData); sTerrainData = NULL; }
}

void mb64_collision_load(const mb64_level_t *lvl) {
    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        return;
    }

    /* Build solid-tile presence grid for spawn selection. */
    memset(sSolidGrid, 0, sizeof(sSolidGrid));
    u32 solid_count = 0;
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;
        sSolidGrid[t->z][t->y][t->x] = 1;
        solid_count++;
    }

    if (solid_count == 0) {
        printf("[MB64_COLLISION] no solid tiles, skipping\n");
        return;
    }

    mb64_mesh_t mesh;
    if (!mb64_build_render_mesh(lvl, &mesh)) {
        printf("[MB64_COLLISION] build skipped: libmb64 produced no mesh\n");
        return;
    }

    u32 face_count = 0;
    u32 tri_count = 0;
    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (!mb64_mesh_face_has_collision(face)) {
            continue;
        }
        face_count++;
        tri_count += face->vertex_count == 3 ? 1 : 2;
    }

    if (face_count == 0) {
        printf("[MB64_COLLISION] no solid mesh faces, skipping\n");
        mb64_free_render_mesh(&mesh);
        return;
    }
    if (face_count > 8191) {
        printf("[MB64_COLLISION] WARNING: face_count=%u capped to 8191 for s16 vertex indices\n",
               face_count);
        face_count = 8191;
    }

    u32 vtx_count = face_count * 4;
    u32 buf_size = 1 + 1 + vtx_count * 3
                 + face_count * 2 + tri_count * 3
                 + 1;

    mb64_collision_free();
    sTerrainData = (s16 *) malloc(buf_size * sizeof(s16));
    if (sTerrainData == NULL) {
        printf("[MB64_COLLISION] ERROR: malloc failed (buf_size=%u)\n", buf_size);
        mb64_free_render_mesh(&mesh);
        return;
    }

    s16 *p = sTerrainData;
    *p++ = TERRAIN_LOAD_VERTICES;
    *p++ = (s16) vtx_count;

    u32 emitted_tri_count = 0;
    for (u32 i = 0, emitted = 0; i < mesh.face_count && emitted < face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (!mb64_mesh_face_has_collision(face)) {
            continue;
        }
        for (u32 j = 0; j < 4; j++) {
            *p++ = (s16)((s32)face->v[j][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
            *p++ = (s16)((s32)face->v[j][1] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
            *p++ = (s16)((s32)face->v[j][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        }
        emitted++;
    }

    for (u32 i = 0, emitted = 0; i < mesh.face_count && emitted < face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (!mb64_mesh_face_has_collision(face)) {
            continue;
        }
        s16 b = (s16)(emitted * 4);
        *p++ = mb64_surface_for_material(face->resolved_material);
        *p++ = face->vertex_count == 3 ? 1 : 2;
        *p++ = b + 2; *p++ = b + 1; *p++ = b + 0;
        emitted_tri_count++;
        if (face->vertex_count != 3) {
            *p++ = b + 2; *p++ = b + 3; *p++ = b + 1;
            emitted_tri_count++;
        }
        emitted++;
    }

    *p++ = TERRAIN_LOAD_END;

    load_area_terrain(gCurrAreaIndex, sTerrainData, NULL, NULL);
    printf("[MB64_COLLISION] built terrain: solid_tiles=%u mesh_faces=%u vtx=%u tri=%u\n",
           solid_count, face_count, vtx_count, emitted_tri_count);
    mb64_free_render_mesh(&mesh);
}

void mb64_collision_set_spawn(const mb64_level_t *lvl) {
    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) return;

    sLastSpawnAuthored = false;
    sLastSpawnGridX = -1;
    sLastSpawnGridY = -1;
    sLastSpawnGridZ = -1;
    sLastSpawnX = 0.0f;
    sLastSpawnY = 0.0f;
    sLastSpawnZ = 0.0f;

    if (lvl->objects != NULL) {
        for (u32 i = 0; i < lvl->header.object_count; i++) {
            const mb64_obj_t *obj = &lvl->objects[i];
            if (obj->type != MB64_OBJECT_TYPE_MARIO_SPAWN) {
                continue;
            }

            s16 wx = mb64_world_x(obj->x);
            s16 markerY = mb64_world_y(obj->y);
            s16 wz = mb64_world_z(obj->z);
            s16 yaw = (s16)((u16)obj->rot * 0x4000);
            struct Surface *floor = NULL;
            s16 wy = markerY;
            f32 floorY = find_floor((f32)wx, (f32)markerY + MB64_SPAWN_FLOOR_PROBE, (f32)wz, &floor);

            if (mb64_spawn_floor_is_safe(floor, floorY) &&
                abs((int)((f32)wy - floorY)) <= MB64_SPAWN_MAX_FLOOR_GAP) {
                wy = (s16)floorY;
                sLastSpawnAuthored = true;
                sLastSpawnGridX = obj->x;
                sLastSpawnGridY = obj->y;
                sLastSpawnGridZ = obj->z;
                sLastSpawnX = (f32)wx;
                sLastSpawnY = (f32)wy;
                sLastSpawnZ = (f32)wz;
                mb64_collision_apply_spawn(wx, wy, wz, yaw);
                printf("[MB64_COLLISION] spawn -> (%d, %d, %d) authored=1 object_grid(%u,%u,%u) rot=%u marker_y=%d floor=%.1f gap=%.1f\n",
                       (int)wx, (int)wy, (int)wz,
                       obj->x, obj->y, obj->z, obj->rot,
                       (int)markerY,
                       (double)floorY,
                       (double)((f32)wy - floorY));
                return;
            }

            int best_tx = -1;
            int best_ty = -1;
            int best_tz = -1;
            int best_clearance = -1;
            if (mb64_find_safe_spawn_tile(lvl, obj->x, obj->y, obj->z, 1,
                                          &best_tx, &best_ty, &best_tz,
                                          &wx, &wy, &wz, &best_clearance)) {
                sLastSpawnAuthored = false;
                sLastSpawnGridX = best_tx;
                sLastSpawnGridY = best_ty;
                sLastSpawnGridZ = best_tz;
                sLastSpawnX = (f32)wx;
                sLastSpawnY = (f32)wy;
                sLastSpawnZ = (f32)wz;
                mb64_collision_apply_spawn(wx, wy, wz, yaw);
                printf("[MB64_COLLISION] spawn -> (%d, %d, %d) authored=0 unsafe_authored_grid(%u,%u,%u) fallback_tile(%d,%d,%d) rot=%u marker_y=%d floor=%.1f gap=%.1f clearance=%d\n",
                       (int)wx, (int)wy, (int)wz,
                       obj->x, obj->y, obj->z,
                       best_tx, best_ty, best_tz,
                       obj->rot,
                       (int)markerY,
                       (double)floorY,
                       (double)((f32)markerY - floorY),
                       best_clearance);
                return;
            }

            sLastSpawnGridX = obj->x;
            sLastSpawnGridY = obj->y;
            sLastSpawnGridZ = obj->z;
            sLastSpawnX = (f32)wx;
            sLastSpawnY = (f32)wy;
            sLastSpawnZ = (f32)wz;
            mb64_collision_apply_spawn(wx, wy, wz, yaw);
            printf("[MB64_COLLISION] WARNING: spawn -> (%d, %d, %d) authored=1 unsafe_no_fallback object_grid(%u,%u,%u) rot=%u marker_y=%d floor=%.1f gap=%.1f\n",
                   (int)wx, (int)wy, (int)wz,
                   obj->x, obj->y, obj->z, obj->rot,
                   (int)markerY,
                   (double)floorY,
                   (double)((f32)wy - floorY));
            return;
        }
    }

    int best_tx = -1;
    int best_ty = -1;
    int best_tz = -1;
    int best_clearance = -1;
    s16 wx = 0;
    s16 wy = 0;
    s16 wz = 0;
    if (!mb64_find_safe_spawn_tile(lvl, 0, 0, 0, 0,
                                   &best_tx, &best_ty, &best_tz,
                                   &wx, &wy, &wz, &best_clearance)) {
        printf("[MB64_COLLISION] WARNING: no spawn tile found\n");
        return;
    }

    sLastSpawnGridX = best_tx;
    sLastSpawnGridY = best_ty;
    sLastSpawnGridZ = best_tz;
    sLastSpawnX = (f32)wx;
    sLastSpawnY = (f32)wy;
    sLastSpawnZ = (f32)wz;
    mb64_collision_apply_spawn(wx, wy, wz, 0);

    printf("[MB64_COLLISION] spawn -> (%d, %d, %d) authored=0 above tile grid(%d,%d,%d) clearance=%d\n",
           (int)wx, (int)wy, (int)wz, best_tx, best_ty, best_tz, best_clearance);
}
