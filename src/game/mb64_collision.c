/**
 * mb64_collision.c — Scenario 12: SM64 collision terrain from mb64 tiles.
 *
 * Coordinate mapping (identical to mb64_render.c):
 *   world_x = (tx - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *   world_y = (ty - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *   world_z = (tz - MB64_GRID_CENTRE) * MB64_TILE_SCALE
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
#include <math.h>

#include "sm64.h"
#include "area.h"
#include "level_update.h"
#include "mario.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "hardcoded.h"
#include "surface_terrains.h"
#include "mb64.h"
#include "mb64_tile_types.h"
#include "mb64_collision.h"
#include "mb64_units.h"

/* ── Coordinate constants (must match mb64_render.c) ─────────────────── */
#define MB64_BAD_FLOOR_Y   (-10000.0f)
#define MB64_SPAWN_FLOOR_PROBE 300.0f
#define MB64_SPAWN_MAX_FLOOR_GAP 25.0f
#define MB64_ENV_REGION_LIMIT 20
#define MB64_WATER_REGION_ID 0
#define MB64_WATER_LEVEL_NONE 0
#define MB64_WATER_LEVEL_ORIGIN 32
#define MB64_WATER_FACE_SURFACE_OFFSET (MB64_TILE_SCALE / 8)

/* ── Solid-tile presence grid [z][y][x] ───────────────────────────────── */
static u8 sSolidGrid[MB64_GRID_SIZE][MB64_GRID_SIZE][MB64_GRID_SIZE];
static u8 sLastWaterLevel = MB64_WATER_LEVEL_NONE;
static const mb64_level_t *sLastLevel = NULL;

/* ── Heap-allocated terrain data (s16 words) ─────────────────────────── */
static s16 *sTerrainData = NULL;

static bool sLastSpawnAuthored = false;
static s16 sLastSpawnGridX = -1;
static s16 sLastSpawnGridY = -1;
static s16 sLastSpawnGridZ = -1;
static f32 sLastSpawnX = 0.0f;
static f32 sLastSpawnY = 0.0f;
static f32 sLastSpawnZ = 0.0f;
static s16 sLastSpawnYaw = 0;
static bool sLastSpawnValid = false;
static Mb64CollisionDebugVertex *sDebugVertices = NULL;
static Mb64CollisionDebugFace *sDebugFaces = NULL;
static u32 sDebugVertexCount = 0;
static u32 sDebugFaceCount = 0;
static u32 sLastWaterRegionCount = 0;
static u32 sLastDroppedWaterRegionCount = 0;
static u32 sLastWaterOverlapCount = 0;
static s16 sLastWaterOverlapUpperY = 0;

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
    return (s16)(((s32)gridY - MB64_GRID_CENTRE) * MB64_TILE_SCALE);
}

static s16 mb64_world_z(u8 gridZ) {
    return (s16)(((s32)gridZ - MB64_GRID_CENTRE) * MB64_TILE_SCALE + (MB64_TILE_SCALE / 2));
}

static f32 mb64_bound_subunits_to_world(int16_t subunits) {
    return (f32)subunits * MB64_TILE_SCALE_F / (f32)MB64_TILE_SUBUNITS;
}

bool mb64_collision_world_bounds(f32 *min, f32 *max) {
    if (sLastLevel == NULL) {
        return false;
    }
    const mb64_level_bounds_t bounds = mb64_level_playable_bounds(sLastLevel);
    if (min != NULL) {
        *min = mb64_bound_subunits_to_world(bounds.min);
    }
    if (max != NULL) {
        *max = mb64_bound_subunits_to_world(bounds.max);
    }
    return true;
}

bool mb64_collision_clamp_world_xz(f32 *x, f32 *z) {
    f32 min = 0.0f;
    f32 max = 0.0f;
    if ((x == NULL && z == NULL) || !mb64_collision_world_bounds(&min, &max)) {
        return false;
    }

    const f32 lower = min + 1.0f;
    const f32 upper = max - 1.0f;
    bool clamped = false;
    if (x != NULL) {
        if (*x <= min) {
            *x = lower;
            clamped = true;
        } else if (*x >= max) {
            *x = upper;
            clamped = true;
        }
    }
    if (z != NULL) {
        if (*z <= min) {
            *z = lower;
            clamped = true;
        } else if (*z >= max) {
            *z = upper;
            clamped = true;
        }
    }
    return clamped;
}

static int solid_at(int x, int y, int z);
static s16 mb64_water_plane_y(u8 waterlevel);

typedef Mb64CollisionDebugVertex Mb64CollisionVertex;

typedef struct {
    s16 surfaceType;
    u8 vertexCount;
    u8 direction;
    s16 indices[4];
} Mb64CollisionBatchFace;

typedef struct {
    s32 vertexIndex;
    Mb64CollisionVertex vertex;
} Mb64CollisionVertexHashEntry;

typedef struct {
    s16 y;
    u8 cells[MB64_GRID_SIZE][MB64_GRID_SIZE];
} Mb64WaterLayer;

typedef struct {
    s16 id;
    s16 loX;
    s16 loZ;
    s16 hiX;
    s16 hiZ;
    s16 y;
} Mb64WaterRegion;

static Mb64WaterRegion sLastWaterOverlap = { 0 };

static void mb64_collision_debug_free(void) {
    free(sDebugVertices);
    free(sDebugFaces);
    sDebugVertices = NULL;
    sDebugFaces = NULL;
    sDebugVertexCount = 0;
    sDebugFaceCount = 0;
}

static void mb64_collision_debug_capture(const Mb64CollisionVertex *vertices, u32 vertexCount,
                                         const Mb64CollisionDebugFace *faces, u32 faceCount) {
    mb64_collision_debug_free();
    if (vertices == NULL || faces == NULL || vertexCount == 0 || faceCount == 0) {
        return;
    }

    sDebugVertices = (Mb64CollisionDebugVertex *) malloc(vertexCount * sizeof(*sDebugVertices));
    sDebugFaces = (Mb64CollisionDebugFace *) malloc(faceCount * sizeof(*sDebugFaces));
    if (sDebugVertices == NULL || sDebugFaces == NULL) {
        printf("[MB64_COLLISION] WARNING: debug geometry capture failed\n");
        mb64_collision_debug_free();
        return;
    }

    memcpy(sDebugVertices, vertices, vertexCount * sizeof(*sDebugVertices));
    memcpy(sDebugFaces, faces, faceCount * sizeof(*sDebugFaces));
    sDebugVertexCount = vertexCount;
    sDebugFaceCount = faceCount;
}

void mb64_collision_debug_geometry(const Mb64CollisionDebugVertex **vertices,
                                   u32 *vertexCount,
                                   const Mb64CollisionDebugFace **faces,
                                   u32 *faceCount) {
    if (vertices != NULL) { *vertices = sDebugVertices; }
    if (vertexCount != NULL) { *vertexCount = sDebugVertexCount; }
    if (faces != NULL) { *faces = sDebugFaces; }
    if (faceCount != NULL) { *faceCount = sDebugFaceCount; }
}

u32 mb64_collision_last_water_region_count(void) {
    return sLastWaterRegionCount;
}

u32 mb64_collision_last_water_dropped_region_count(void) {
    return sLastDroppedWaterRegionCount;
}

u32 mb64_collision_last_water_overlap_count(void) {
    return sLastWaterOverlapCount;
}

void mb64_collision_last_water_overlap_bounds(s16 *loX, s16 *loZ, s16 *hiX, s16 *hiZ,
                                              s16 *lowerY, s16 *upperY) {
    if (loX != NULL) { *loX = sLastWaterOverlap.loX; }
    if (loZ != NULL) { *loZ = sLastWaterOverlap.loZ; }
    if (hiX != NULL) { *hiX = sLastWaterOverlap.hiX; }
    if (hiZ != NULL) { *hiZ = sLastWaterOverlap.hiZ; }
    if (lowerY != NULL) { *lowerY = sLastWaterOverlap.y; }
    if (upperY != NULL) { *upperY = sLastWaterOverlapUpperY; }
}

f32 mb64_collision_find_water_level(f32 x, f32 y, f32 z) {
    /* MB64 water is Y-aware; libmb64 owns the stacked-column lookup. CoopDx's
     * stock environment-box query is X/Z-only and cannot represent stitched
     * stacked water volumes. */
    s32 queryY = (s32)y + 10;
    f32 waterPlaneHeight = (sLastWaterLevel == MB64_WATER_LEVEL_NONE)
        ? gLevelValues.floorLowerLimit
        : (f32)mb64_water_plane_y(sLastWaterLevel);
    if ((f32)queryY < waterPlaneHeight) {
        return waterPlaneHeight;
    }

    int gx = (int)(((s32)x + MB64_GRID_CENTRE * MB64_TILE_SCALE) / MB64_TILE_SCALE);
    int gy = (int)((queryY + MB64_GRID_CENTRE * MB64_TILE_SCALE) / MB64_TILE_SCALE);
    int gz = (int)(((s32)z + MB64_GRID_CENTRE * MB64_TILE_SCALE) / MB64_TILE_SCALE);
    if (gy >= MB64_GRID_SIZE) {
        gy = MB64_GRID_SIZE - 1;
    }
    if (queryY < -MB64_GRID_CENTRE * MB64_TILE_SCALE ||
        gx < 0 || gx >= MB64_GRID_SIZE || gz < 0 || gz >= MB64_GRID_SIZE) {
        return waterPlaneHeight;
    }

    int waterTopGridY = -1;
    int waterFullblock = 0;
    if (!mb64_find_water_query_surface(sLastLevel, gx, gy, gz, &waterTopGridY, &waterFullblock)) {
        return waterPlaneHeight;
    }

    f32 waterBlockHeight = ((f32)waterTopGridY - MB64_GRID_CENTRE + 1.0f) * MB64_TILE_SCALE;
    if (!waterFullblock) {
        waterBlockHeight -= MB64_WATER_FACE_SURFACE_OFFSET;
    }
    return waterBlockHeight > waterPlaneHeight ? waterBlockHeight : waterPlaneHeight;
}

static void mb64_collision_apply_spawn(s16 wx, s16 wy, s16 wz, s16 yaw, bool moveMario) {
    for (u16 i = 0; i < MAX_PLAYERS; i++) {
        gPlayerSpawnInfos[i].startPos[0] = wx;
        gPlayerSpawnInfos[i].startPos[1] = wy;
        gPlayerSpawnInfos[i].startPos[2] = wz;
        gPlayerSpawnInfos[i].startAngle[0] = 0;
        gPlayerSpawnInfos[i].startAngle[1] = yaw;
        gPlayerSpawnInfos[i].startAngle[2] = 0;
        gPlayerSpawnInfos[i].areaIndex = gCurrAreaIndex;
    }
    sLastSpawnYaw = yaw;
    sLastSpawnValid = true;

    if (moveMario && gMarioState != NULL) {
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

bool mb64_collision_reapply_last_spawn(bool moveMario) {
    if (!sLastSpawnValid) {
        return false;
    }

    const s16 wx = (s16)sLastSpawnX;
    const s16 wy = (s16)sLastSpawnY;
    const s16 wz = (s16)sLastSpawnZ;
    for (u16 i = 0; i < MAX_PLAYERS; i++) {
        gPlayerSpawnInfos[i].startPos[0] = wx;
        gPlayerSpawnInfos[i].startPos[1] = wy;
        gPlayerSpawnInfos[i].startPos[2] = wz;
        gPlayerSpawnInfos[i].startAngle[0] = 0;
        gPlayerSpawnInfos[i].startAngle[1] = sLastSpawnYaw;
        gPlayerSpawnInfos[i].startAngle[2] = 0;
        gPlayerSpawnInfos[i].areaIndex = gCurrAreaIndex;
    }

    if (moveMario && gMarioState != NULL) {
        gMarioState->pos[0] = sLastSpawnX;
        gMarioState->pos[1] = sLastSpawnY;
        gMarioState->pos[2] = sLastSpawnZ;
        gMarioState->faceAngle[1] = sLastSpawnYaw;
        gMarioState->vel[0] = 0.0f;
        gMarioState->vel[1] = 0.0f;
        gMarioState->vel[2] = 0.0f;
        gMarioState->forwardVel = 0.0f;
        if (gMarioState->marioObj != NULL) {
            gMarioState->marioObj->oPosX = sLastSpawnX;
            gMarioState->marioObj->oPosY = sLastSpawnY;
            gMarioState->marioObj->oPosZ = sLastSpawnZ;
            gMarioState->marioObj->header.gfx.pos[0] = sLastSpawnX;
            gMarioState->marioObj->header.gfx.pos[1] = sLastSpawnY;
            gMarioState->marioObj->header.gfx.pos[2] = sLastSpawnZ;
            gMarioState->marioObj->header.gfx.angle[1] = sLastSpawnYaw;
        }
    }
    printf("[MB64_COLLISION] reapplied spawn -> (%.1f, %.1f, %.1f) yaw=%d move=%d\n",
           (double)sLastSpawnX, (double)sLastSpawnY, (double)sLastSpawnZ,
           (int)sLastSpawnYaw, moveMario ? 1 : 0);
    return true;
}

/* ── Internal helpers ─────────────────────────────────────────────────── */

s16 mb64_collision_surface_for_material(u8 material) {
    switch (material) {
        case MB64_MAT_LAVA:
        case MB64_MAT_VANILLA_LAVA:
        case MB64_MAT_SERVER_ACID:
        case MB64_MAT_BURNING_ICE:
        case MB64_MAT_RETRO_LAVA:
        case MB64_MAT_MC_LAVA:
        case MB64_MAT_MC_FLOWING_LAVA:
            return SURFACE_BURNING;
        default:
            return mb64_surface_for_material(material);
    }
}

static s16 mb64_collision_surface_for_face(const mb64_mesh_face_t *face) {
    if (face == NULL) {
        return SURFACE_DEFAULT;
    }
    switch (face->resolved_material) {
        case MB64_MAT_LAVA:
        case MB64_MAT_VANILLA_LAVA:
        case MB64_MAT_SERVER_ACID:
        case MB64_MAT_BURNING_ICE:
        case MB64_MAT_RETRO_LAVA:
        case MB64_MAT_MC_LAVA:
        case MB64_MAT_MC_FLOWING_LAVA:
            return SURFACE_BURNING;
        default:
            return mb64_surface_for_mesh_face(face);
    }
}

static int mb64_mesh_face_has_collision(const mb64_mesh_face_t *face) {
    return mb64_mesh_face_has_terrain_collision(face);
}

static u32 mb64_collision_hash_vertex(Mb64CollisionVertex vertex) {
    u32 x = (u16)vertex.x;
    u32 y = (u16)vertex.y;
    u32 z = (u16)vertex.z;
    return (x * 73856093u) ^ (y * 19349663u) ^ (z * 83492791u);
}

static int mb64_collision_vertices_equal(Mb64CollisionVertex a, Mb64CollisionVertex b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

static u32 mb64_collision_hash_capacity(u32 maxVertices) {
    u32 capacity = 1;
    while (capacity < maxVertices * 2u) {
        capacity <<= 1u;
    }
    return capacity;
}

static s32 mb64_collision_add_vertex(Mb64CollisionVertex vertex,
                                     Mb64CollisionVertex *vertices,
                                     u32 *vertexCount,
                                     u32 maxVertices,
                                     Mb64CollisionVertexHashEntry *hash,
                                     u32 hashCapacity) {
    u32 slot = mb64_collision_hash_vertex(vertex) & (hashCapacity - 1u);
    while (hash[slot].vertexIndex >= 0) {
        if (mb64_collision_vertices_equal(hash[slot].vertex, vertex)) {
            return hash[slot].vertexIndex;
        }
        slot = (slot + 1u) & (hashCapacity - 1u);
    }

    if (*vertexCount >= maxVertices) {
        return -1;
    }

    s32 index = (s32)*vertexCount;
    vertices[*vertexCount] = vertex;
    (*vertexCount)++;
    hash[slot].vertexIndex = index;
    hash[slot].vertex = vertex;
    return index;
}

static int mb64_collision_face_is_flat_top(const mb64_mesh_face_t *face) {
    if (face->direction != MB64_MESH_FACE_TOP || face->vertex_count < 3) {
        return 0;
    }
    for (u32 i = 1; i < face->vertex_count; i++) {
        if (face->v[i][1] != face->v[0][1]) {
            return 0;
        }
    }
    return 1;
}

static void mb64_collision_flat_top_bounds(const mb64_mesh_face_t *face,
                                           s16 *minX, s16 *maxX,
                                           s16 *minZ, s16 *maxZ) {
    *minX = (s16)((s32)face->v[0][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
    *maxX = *minX;
    *minZ = (s16)((s32)face->v[0][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
    *maxZ = *minZ;
    for (u32 i = 1; i < face->vertex_count; i++) {
        s16 x = (s16)((s32)face->v[i][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        s16 z = (s16)((s32)face->v[i][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        if (x < *minX) { *minX = x; }
        if (x > *maxX) { *maxX = x; }
        if (z < *minZ) { *minZ = z; }
        if (z > *maxZ) { *maxZ = z; }
    }
}

static int mb64_collision_face_has_source_tile(const mb64_mesh_face_t *face) {
    return face->tile_x < MB64_GRID_SIZE &&
           face->tile_y < MB64_GRID_SIZE &&
           face->tile_z < MB64_GRID_SIZE;
}

static void mb64_collision_flat_top_overlap_flags_for_face(const mb64_mesh_face_t *face,
                                                           int *negX, int *posX,
                                                           int *negZ, int *posZ) {
    *negX = 0;
    *posX = 0;
    *negZ = 0;
    *posZ = 0;
    if (!mb64_collision_face_has_source_tile(face)) {
        return;
    }

    const int x = face->tile_x;
    const int y = face->tile_y;
    const int z = face->tile_z;
    *negX = solid_at(x - 1, y, z);
    *posX = solid_at(x + 1, y, z);
    *negZ = solid_at(x, y, z - 1);
    *posZ = solid_at(x, y, z + 1);
}

static void mb64_collision_expand_flat_top_vertex(Mb64CollisionVertex *vertex,
                                                  s16 minX, s16 maxX,
                                                  s16 minZ, s16 maxZ,
                                                  int overlapNegX,
                                                  int overlapPosX,
                                                  int overlapNegZ,
                                                  int overlapPosZ) {
    const s16 overlap = 4;
    if (overlapNegX && vertex->x == minX) {
        vertex->x = (s16)(vertex->x - overlap);
    } else if (overlapPosX && vertex->x == maxX) {
        vertex->x = (s16)(vertex->x + overlap);
    }
    if (overlapNegZ && vertex->z == minZ) {
        vertex->z = (s16)(vertex->z - overlap);
    } else if (overlapPosZ && vertex->z == maxZ) {
        vertex->z = (s16)(vertex->z + overlap);
    }
}

static void mb64_collision_triangle_normal(const Mb64CollisionVertex *vertices,
                                           s16 a,
                                           s16 b,
                                           s16 c,
                                           Vec3f normal) {
    const Mb64CollisionVertex *v1 = &vertices[a];
    const Mb64CollisionVertex *v2 = &vertices[b];
    const Mb64CollisionVertex *v3 = &vertices[c];
    f32 nx = (f32)(v2->y - v1->y) * (f32)(v3->z - v2->z) -
             (f32)(v2->z - v1->z) * (f32)(v3->y - v2->y);
    f32 ny = (f32)(v2->z - v1->z) * (f32)(v3->x - v2->x) -
             (f32)(v2->x - v1->x) * (f32)(v3->z - v2->z);
    f32 nz = (f32)(v2->x - v1->x) * (f32)(v3->y - v2->y) -
             (f32)(v2->y - v1->y) * (f32)(v3->x - v2->x);
    f32 mag = sqrtf(nx * nx + ny * ny + nz * nz);
    if (mag < 0.0001f) {
        vec3f_set(normal, 0.0f, 0.0f, 0.0f);
        return;
    }
    normal[0] = nx / mag;
    normal[1] = ny / mag;
    normal[2] = nz / mag;
}

static void mb64_collision_face_direction_normal(u8 direction, Vec3f normal) {
    switch (direction) {
        case MB64_MESH_FACE_TOP:
            vec3f_set(normal, 0.0f, 1.0f, 0.0f);
            break;
        case MB64_MESH_FACE_BOTTOM:
            vec3f_set(normal, 0.0f, -1.0f, 0.0f);
            break;
        case MB64_MESH_FACE_POS_X:
            vec3f_set(normal, 1.0f, 0.0f, 0.0f);
            break;
        case MB64_MESH_FACE_NEG_X:
            vec3f_set(normal, -1.0f, 0.0f, 0.0f);
            break;
        case MB64_MESH_FACE_POS_Z:
            vec3f_set(normal, 0.0f, 0.0f, 1.0f);
            break;
        case MB64_MESH_FACE_NEG_Z:
            vec3f_set(normal, 0.0f, 0.0f, -1.0f);
            break;
        default:
            vec3f_set(normal, 0.0f, 0.0f, 0.0f);
            break;
    }
}

static void mb64_collision_write_triangle(s16 **out,
                                          const Mb64CollisionVertex *vertices,
                                          u8 direction,
                                          s16 a,
                                          s16 b,
                                          s16 c) {
    Vec3f triangleNormal = { 0 };
    Vec3f directionNormal = { 0 };
    mb64_collision_triangle_normal(vertices, a, b, c, triangleNormal);
    mb64_collision_face_direction_normal(direction, directionNormal);
    if (vec3f_dot(triangleNormal, directionNormal) < 0.0f) {
        s16 tmp = b;
        b = c;
        c = tmp;
    }
    *(*out)++ = a;
    *(*out)++ = b;
    *(*out)++ = c;
}

static u32 mb64_collision_write_batch(s16 **out,
                                      const Mb64CollisionVertex *vertices,
                                      u32 vertexCount,
                                      const Mb64CollisionBatchFace *faces,
                                      u32 faceCount) {
    if (out == NULL || *out == NULL || vertices == NULL || faces == NULL ||
        vertexCount == 0 || faceCount == 0) {
        return 0;
    }

    *(*out)++ = TERRAIN_LOAD_VERTICES;
    *(*out)++ = (s16)vertexCount;
    for (u32 i = 0; i < vertexCount; i++) {
        *(*out)++ = vertices[i].x;
        *(*out)++ = vertices[i].y;
        *(*out)++ = vertices[i].z;
    }

    u32 triangleCount = 0;
    for (u32 i = 0; i < faceCount; i++) {
        const Mb64CollisionBatchFace *face = &faces[i];
        *(*out)++ = face->surfaceType;
        *(*out)++ = face->vertexCount == 3 ? 1 : 2;
        mb64_collision_write_triangle(
            out, vertices, face->direction,
            face->indices[0], face->indices[1], face->indices[2]);
        triangleCount++;
        if (face->vertexCount != 3) {
            mb64_collision_write_triangle(
                out, vertices, face->direction,
                face->indices[1], face->indices[3], face->indices[2]);
            triangleCount++;
        }
    }
    return triangleCount;
}

/** Returns 1 if the tile at (x,y,z) is solid; bounds-safe. */
static int solid_at(int x, int y, int z) {
    if ((unsigned)x >= MB64_GRID_SIZE) return 0;
    if ((unsigned)y >= MB64_GRID_SIZE) return 0;
    if ((unsigned)z >= MB64_GRID_SIZE) return 0;
    return sSolidGrid[z][y][x];
}

bool mb64_collision_world_point_inside_solid(f32 x, f32 y, f32 z) {
    const f32 gridOffset = (f32)MB64_GRID_CENTRE * MB64_TILE_SCALE_F;
    const int gridX = (int)floorf((x + gridOffset) / MB64_TILE_SCALE_F);
    const int gridY = (int)floorf((y + gridOffset) / MB64_TILE_SCALE_F);
    const int gridZ = (int)floorf((z + gridOffset) / MB64_TILE_SCALE_F);
    return solid_at(gridX, gridY, gridZ) != 0;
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
    s16 wy = (s16)((y - MB64_GRID_CENTRE + 1) * MB64_TILE_SCALE);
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

static s16 mb64_subunit_to_world(s16 value) {
    return (s16)((s32)value * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
}

static s16 mb64_water_plane_y(u8 waterlevel) {
    return (s16)(((s32)waterlevel - MB64_WATER_LEVEL_ORIGIN) * MB64_TILE_SCALE - MB64_WATER_FACE_SURFACE_OFFSET);
}

static s16 mb64_water_cell_min_coord(u8 coord) {
    return (s16)(((s32)coord - MB64_GRID_CENTRE) * MB64_TILE_SCALE);
}

static s16 mb64_water_cell_max_coord(u8 coord) {
    return (s16)(mb64_water_cell_min_coord(coord) + MB64_TILE_SCALE);
}

static int mb64_find_water_layer(Mb64WaterLayer *layers, u32 layerCount, s16 y) {
    for (u32 i = 0; i < layerCount; i++) {
        if (layers[i].y == y) {
            return (int)i;
        }
    }
    return -1;
}

static void mb64_mark_water_cell(Mb64WaterLayer *layers, u32 *layerCount, s16 y, u8 x, u8 z) {
    int layer = mb64_find_water_layer(layers, *layerCount, y);
    if (layer < 0) {
        if (*layerCount >= MB64_GRID_SIZE) {
            return;
        }
        layer = (int)*layerCount;
        (*layerCount)++;
        layers[layer].y = y;
        memset(layers[layer].cells, 0, sizeof(layers[layer].cells));
    }
    layers[layer].cells[z][x] = 1;
}

static u32 mb64_emit_water_rectangles(Mb64WaterLayer *layer,
                                      Mb64WaterRegion regions[MB64_ENV_REGION_LIMIT],
                                      u32 regionCount,
                                      u32 *dropped) {
    for (u8 z = 0; z < MB64_GRID_SIZE; z++) {
        for (u8 x = 0; x < MB64_GRID_SIZE; x++) {
            if (!layer->cells[z][x]) {
                continue;
            }

            u8 width = 1;
            while (x + width < MB64_GRID_SIZE && layer->cells[z][x + width]) {
                width++;
            }

            u8 depth = 1;
            bool canGrow = true;
            while (z + depth < MB64_GRID_SIZE && canGrow) {
                for (u8 dx = 0; dx < width; dx++) {
                    if (!layer->cells[z + depth][x + dx]) {
                        canGrow = false;
                        break;
                    }
                }
                if (canGrow) {
                    depth++;
                }
            }

            for (u8 dz = 0; dz < depth; dz++) {
                for (u8 dx = 0; dx < width; dx++) {
                    layer->cells[z + dz][x + dx] = 0;
                }
            }

            if (regionCount < MB64_ENV_REGION_LIMIT) {
                regions[regionCount++] = (Mb64WaterRegion) {
                    MB64_WATER_REGION_ID,
                    mb64_water_cell_min_coord(x),
                    mb64_water_cell_min_coord(z),
                    mb64_water_cell_max_coord((u8)(x + width - 1)),
                    mb64_water_cell_max_coord((u8)(z + depth - 1)),
                    layer->y,
                };
            } else if (dropped != NULL) {
                (*dropped)++;
            }
        }
    }
    return regionCount;
}

static u32 mb64_collect_water_regions(const mb64_level_t *lvl,
                                      const mb64_mesh_t *mesh,
                                      Mb64WaterRegion regions[MB64_ENV_REGION_LIMIT],
                                      u32 *dropped) {
    u32 regionCount = 0;
    if (dropped != NULL) {
        *dropped = 0;
    }
    if (lvl == NULL || mesh == NULL) {
        return 0;
    }

    if (lvl->header.waterlevel != MB64_WATER_LEVEL_NONE) {
        const s16 minCoord = (s16)(((s32)mb64_level_grid_min(lvl) - MB64_GRID_CENTRE) * MB64_TILE_SCALE);
        const s16 maxCoord = (s16)(minCoord + (s32)mb64_level_grid_size(lvl) * MB64_TILE_SCALE);
        regions[regionCount++] = (Mb64WaterRegion) {
            MB64_WATER_REGION_ID,
            minCoord,
            minCoord,
            maxCoord,
            maxCoord,
            mb64_water_plane_y(lvl->header.waterlevel),
        };
    }

    Mb64WaterLayer *layers = (Mb64WaterLayer *) calloc(MB64_GRID_SIZE, sizeof(*layers));
    if (layers == NULL) {
        printf("[MB64_COLLISION] WARNING: water region allocation failed\n");
        return regionCount;
    }

    u32 layerCount = 0;
    for (u32 i = 0; i < mesh->face_count; i++) {
        const mb64_mesh_face_t *face = &mesh->faces[i];
        if (!face->is_water || face->direction != MB64_MESH_FACE_TOP) {
            continue;
        }
        if (face->tile_x >= MB64_GRID_SIZE || face->tile_z >= MB64_GRID_SIZE) {
            continue;
        }
        mb64_mark_water_cell(layers, &layerCount, mb64_subunit_to_world(face->v[0][1]),
                             face->tile_x, face->tile_z);
    }

    for (u32 i = 0; i < layerCount; i++) {
        regionCount = mb64_emit_water_rectangles(&layers[i], regions, regionCount, dropped);
    }

    free(layers);
    return regionCount;
}

static int mb64_water_regions_overlap_xz(const Mb64WaterRegion *a, const Mb64WaterRegion *b) {
    return a->loX < b->hiX && b->loX < a->hiX && a->loZ < b->hiZ && b->loZ < a->hiZ;
}

static void mb64_record_water_region_diagnostics(const Mb64WaterRegion regions[MB64_ENV_REGION_LIMIT],
                                                 u32 regionCount,
                                                 u32 droppedCount) {
    sLastWaterRegionCount = regionCount;
    sLastDroppedWaterRegionCount = droppedCount;
    sLastWaterOverlapCount = 0;
    sLastWaterOverlap = (Mb64WaterRegion) { 0 };
    sLastWaterOverlapUpperY = 0;

    for (u32 i = 0; i < regionCount; i++) {
        for (u32 j = i + 1; j < regionCount; j++) {
            if (regions[i].y == regions[j].y || !mb64_water_regions_overlap_xz(&regions[i], &regions[j])) {
                continue;
            }
            sLastWaterOverlapCount++;
            if (sLastWaterOverlapCount == 1) {
                const Mb64WaterRegion *lower = regions[i].y <= regions[j].y ? &regions[i] : &regions[j];
                const Mb64WaterRegion *upper = regions[i].y > regions[j].y ? &regions[i] : &regions[j];
                sLastWaterOverlap = (Mb64WaterRegion) {
                    lower->id,
                    lower->loX > upper->loX ? lower->loX : upper->loX,
                    lower->loZ > upper->loZ ? lower->loZ : upper->loZ,
                    lower->hiX < upper->hiX ? lower->hiX : upper->hiX,
                    lower->hiZ < upper->hiZ ? lower->hiZ : upper->hiZ,
                    lower->y,
                };
                sLastWaterOverlapUpperY = upper->y;
            }
        }
    }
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
        if (!mb64_tile_has_terrain_collision(t)) continue;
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
    mb64_collision_debug_free();
    memset(sSolidGrid, 0, sizeof(sSolidGrid));
    sLastWaterLevel = MB64_WATER_LEVEL_NONE;
    sLastLevel = NULL;
    sLastSpawnValid = false;
    sLastWaterRegionCount = 0;
    sLastDroppedWaterRegionCount = 0;
    sLastWaterOverlapCount = 0;
    sLastWaterOverlap = (Mb64WaterRegion) { 0 };
    sLastWaterOverlapUpperY = 0;
}

void mb64_collision_load(const mb64_level_t *lvl) {
    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        return;
    }

    mb64_collision_free();

    /* Build solid-tile presence grid for spawn selection. */
    memset(sSolidGrid, 0, sizeof(sSolidGrid));
    sLastWaterLevel = lvl->header.waterlevel;
    sLastLevel = lvl;
    u32 solid_count = 0;
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;
        if (!mb64_tile_has_terrain_collision(t)) continue;
        sSolidGrid[t->z][t->y][t->x] = 1;
        solid_count++;
    }

    if (solid_count == 0) {
        printf("[MB64_COLLISION] no solid tiles, skipping\n");
        return;
    }

    mb64_mesh_t mesh;
    if (!mb64_build_collision_mesh(lvl, &mesh)) {
        printf("[MB64_COLLISION] build skipped: libmb64 produced no collision mesh\n");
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
    mb64_boundary_face_t deathPlaneFaces[MB64_DEATH_PLANE_FACE_COUNT];
    const u32 death_plane_face_count = mb64_build_death_plane_faces(lvl, deathPlaneFaces);
    face_count += death_plane_face_count;
    tri_count += death_plane_face_count * 2u;

    if (face_count == 0) {
        printf("[MB64_COLLISION] no solid mesh faces, skipping\n");
        mb64_free_render_mesh(&mesh);
        return;
    }

    const u32 maxFaceVertices = face_count * 4u;
    const u32 hashCapacity = mb64_collision_hash_capacity(maxFaceVertices);
    Mb64CollisionVertex *vertices = (Mb64CollisionVertex *) malloc(maxFaceVertices * sizeof(*vertices));
    Mb64CollisionDebugFace *faces =
        (Mb64CollisionDebugFace *) malloc(face_count * sizeof(*faces));
    Mb64CollisionVertexHashEntry *hash =
        (Mb64CollisionVertexHashEntry *) malloc(hashCapacity * sizeof(*hash));
    if (vertices == NULL || faces == NULL || hash == NULL) {
        printf("[MB64_COLLISION] ERROR: malloc failed while deduplicating terrain\n");
        free(vertices);
        free(faces);
        free(hash);
        mb64_free_render_mesh(&mesh);
        return;
    }
    for (u32 i = 0; i < hashCapacity; i++) {
        hash[i].vertexIndex = -1;
    }

    u32 vtx_count = 0;
    u32 emitted_face_count = 0;
    u32 emitted_tri_count = 0;
    u32 skipped_index_faces = 0;
    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (!mb64_mesh_face_has_collision(face)) {
            continue;
        }
        Mb64CollisionDebugFace outFace;
        outFace.surfaceType = mb64_collision_surface_for_face(face);
        outFace.vertexCount = face->vertex_count;
        outFace.direction = face->direction;
        int faceFits = 1;
        int expandFlatTop = mb64_collision_face_is_flat_top(face);
        s16 flatMinX = 0;
        s16 flatMaxX = 0;
        s16 flatMinZ = 0;
        s16 flatMaxZ = 0;
        int overlapNegX = 0;
        int overlapPosX = 0;
        int overlapNegZ = 0;
        int overlapPosZ = 0;
        if (expandFlatTop) {
            mb64_collision_flat_top_bounds(face, &flatMinX, &flatMaxX, &flatMinZ, &flatMaxZ);
            mb64_collision_flat_top_overlap_flags_for_face(
                face, &overlapNegX, &overlapPosX, &overlapNegZ, &overlapPosZ);
        }
        for (u32 j = 0; j < face->vertex_count; j++) {
            Mb64CollisionVertex vertex = {
                (s16)((s32)face->v[j][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
                (s16)((s32)face->v[j][1] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
                (s16)((s32)face->v[j][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
            };
            if (expandFlatTop) {
                mb64_collision_expand_flat_top_vertex(
                    &vertex, flatMinX, flatMaxX, flatMinZ, flatMaxZ,
                    overlapNegX, overlapPosX, overlapNegZ, overlapPosZ);
            }
            s32 index = mb64_collision_add_vertex(vertex, vertices, &vtx_count, maxFaceVertices, hash, hashCapacity);
            if (index < 0) {
                faceFits = 0;
                break;
            }
            outFace.indices[j] = (u32)index;
        }
        if (!faceFits) {
            skipped_index_faces++;
            continue;
        }
        faces[emitted_face_count++] = outFace;
        emitted_tri_count += face->vertex_count == 3 ? 1 : 2;
    }
    for (u32 i = 0; i < death_plane_face_count; i++) {
        Mb64CollisionDebugFace outFace;
        outFace.surfaceType = SURFACE_DEATH_PLANE;
        outFace.vertexCount = 4;
        outFace.direction = MB64_MESH_FACE_TOP;
        int faceFits = 1;
        for (u32 j = 0; j < 4; j++) {
            Mb64CollisionVertex vertex = {
                (s16)((s32)deathPlaneFaces[i].v[j][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
                (s16)((s32)deathPlaneFaces[i].v[j][1] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
                (s16)((s32)deathPlaneFaces[i].v[j][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS),
            };
            s32 index = mb64_collision_add_vertex(
                vertex, vertices, &vtx_count, maxFaceVertices, hash, hashCapacity);
            if (index < 0) {
                faceFits = 0;
                break;
            }
            outFace.indices[j] = (u32)index;
        }
        if (!faceFits) {
            skipped_index_faces++;
            continue;
        }
        faces[emitted_face_count++] = outFace;
        emitted_tri_count += 2;
    }

    if (emitted_face_count == 0 || vtx_count == 0) {
        printf("[MB64_COLLISION] no terrain faces fit after vertex deduplication\n");
        free(vertices);
        free(faces);
        free(hash);
        mb64_free_render_mesh(&mesh);
        return;
    }

    Mb64WaterRegion waterRegions[MB64_ENV_REGION_LIMIT];
    u32 droppedWaterRegions = 0;
    const u32 waterRegionCount = mb64_collect_water_regions(lvl, &mesh, waterRegions, &droppedWaterRegions);

    /* A TERRAIN_LOAD_VERTICES table uses signed 16-bit indices. Reserve a
     * conservative per-face upper bound, then write as many independent
     * vertex tables as the level needs instead of dropping overflow faces. */
    u32 buf_size = emitted_face_count * 24u
                 + (waterRegionCount > 0 ? 1 + 1 + waterRegionCount * 6 : 0)
                 + 1;

    sTerrainData = (s16 *) malloc(buf_size * sizeof(s16));
    if (sTerrainData == NULL) {
        printf("[MB64_COLLISION] ERROR: malloc failed (buf_size=%u)\n", buf_size);
        free(vertices);
        free(faces);
        free(hash);
        mb64_free_render_mesh(&mesh);
        return;
    }
    const u32 maxBatchVertices = 32767u;
    const u32 batchHashCapacity = mb64_collision_hash_capacity(maxBatchVertices);
    Mb64CollisionVertex *batchVertices =
        (Mb64CollisionVertex *) malloc(maxBatchVertices * sizeof(*batchVertices));
    Mb64CollisionBatchFace *batchFaces =
        (Mb64CollisionBatchFace *) malloc(emitted_face_count * sizeof(*batchFaces));
    Mb64CollisionVertexHashEntry *batchHash =
        (Mb64CollisionVertexHashEntry *) malloc(batchHashCapacity * sizeof(*batchHash));
    if (batchVertices == NULL || batchFaces == NULL || batchHash == NULL) {
        printf("[MB64_COLLISION] ERROR: malloc failed while batching terrain indices\n");
        free(batchVertices);
        free(batchFaces);
        free(batchHash);
        free(sTerrainData);
        sTerrainData = NULL;
        free(vertices);
        free(faces);
        free(hash);
        mb64_free_render_mesh(&mesh);
        return;
    }
    for (u32 i = 0; i < batchHashCapacity; i++) {
        batchHash[i].vertexIndex = -1;
    }
    mb64_record_water_region_diagnostics(waterRegions, waterRegionCount, droppedWaterRegions);

    s16 *p = sTerrainData;
    u32 batchVertexCount = 0;
    u32 batchFaceCount = 0;
    u32 batchCount = 0;
    u32 runtimeVertexCount = 0;
    emitted_tri_count = 0;
    for (u32 i = 0; i < emitted_face_count; i++) {
        const Mb64CollisionDebugFace *face = &faces[i];
        if (batchFaceCount > 0 && batchVertexCount > maxBatchVertices - 4u) {
            emitted_tri_count += mb64_collision_write_batch(
                &p, batchVertices, batchVertexCount, batchFaces, batchFaceCount);
            runtimeVertexCount += batchVertexCount;
            batchCount++;
            batchVertexCount = 0;
            batchFaceCount = 0;
            for (u32 slot = 0; slot < batchHashCapacity; slot++) {
                batchHash[slot].vertexIndex = -1;
            }
        }

        Mb64CollisionBatchFace *batchFace = &batchFaces[batchFaceCount];
        batchFace->surfaceType = face->surfaceType;
        batchFace->vertexCount = face->vertexCount;
        batchFace->direction = face->direction;
        bool faceFits = true;
        for (u32 j = 0; j < face->vertexCount; j++) {
            const s32 index = mb64_collision_add_vertex(
                vertices[face->indices[j]], batchVertices, &batchVertexCount,
                maxBatchVertices, batchHash, batchHashCapacity);
            if (index < 0) {
                faceFits = false;
                break;
            }
            batchFace->indices[j] = (s16)index;
        }
        if (!faceFits) {
            /* Four slots are kept free before every face, so this means the
             * source face itself is malformed rather than the level is large. */
            skipped_index_faces++;
            continue;
        }
        batchFaceCount++;
    }
    if (batchFaceCount > 0) {
        emitted_tri_count += mb64_collision_write_batch(
            &p, batchVertices, batchVertexCount, batchFaces, batchFaceCount);
        runtimeVertexCount += batchVertexCount;
        batchCount++;
    }

    if (waterRegionCount > 0) {
        *p++ = TERRAIN_LOAD_ENVIRONMENT;
        *p++ = (s16)waterRegionCount;
        for (u32 i = 0; i < waterRegionCount; i++) {
            *p++ = waterRegions[i].id;
            *p++ = waterRegions[i].loX;
            *p++ = waterRegions[i].loZ;
            *p++ = waterRegions[i].hiX;
            *p++ = waterRegions[i].hiZ;
            *p++ = waterRegions[i].y;
        }
    }

    *p++ = TERRAIN_LOAD_END;

    const u32 serializedWordCount = (u32)(p - sTerrainData);
    if (serializedWordCount > buf_size) {
        printf("[MB64_COLLISION] ERROR: serialized terrain exceeded allocation words=%u capacity=%u\n",
               serializedWordCount, buf_size);
        free(sTerrainData);
        sTerrainData = NULL;
        free(vertices);
        free(faces);
        free(hash);
        free(batchVertices);
        free(batchFaces);
        free(batchHash);
        mb64_free_render_mesh(&mesh);
        return;
    }

    mb64_collision_debug_capture(vertices, vtx_count, faces, emitted_face_count);
    load_area_terrain(gCurrAreaIndex, sTerrainData, NULL, NULL);
    printf("[MB64_COLLISION] built terrain: solid_tiles=%u mesh_faces=%u death_plane_faces=%u vtx=%u runtime_vtx=%u batches=%u tri=%u skipped_index_faces=%u water_regions=%u dropped_water_regions=%u water_overlaps=%u first_water_overlap=(%d,%d)-(%d,%d) y=%d..%d\n",
           solid_count, emitted_face_count, death_plane_face_count,
           vtx_count, runtimeVertexCount, batchCount, emitted_tri_count,
           skipped_index_faces, waterRegionCount, droppedWaterRegions,
           sLastWaterOverlapCount,
           sLastWaterOverlap.loX, sLastWaterOverlap.loZ,
           sLastWaterOverlap.hiX, sLastWaterOverlap.hiZ,
           sLastWaterOverlap.y, sLastWaterOverlapUpperY);
    free(vertices);
    free(faces);
    free(hash);
    free(batchVertices);
    free(batchFaces);
    free(batchHash);
    mb64_free_render_mesh(&mesh);
}

void mb64_collision_set_spawn(const mb64_level_t *lvl, bool moveMario) {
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
                mb64_collision_apply_spawn(wx, wy, wz, yaw, moveMario);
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
                mb64_collision_apply_spawn(wx, wy, wz, yaw, moveMario);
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
            mb64_collision_apply_spawn(wx, wy, wz, yaw, moveMario);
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
    mb64_collision_apply_spawn(wx, wy, wz, 0, moveMario);

    printf("[MB64_COLLISION] spawn -> (%d, %d, %d) authored=0 above tile grid(%d,%d,%d) clearance=%d\n",
           (int)wx, (int)wy, (int)wz, best_tx, best_ty, best_tz, best_clearance);
}
