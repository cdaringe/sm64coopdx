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
 * Each solid tile contributes 8 corner vertices (corners of its box).
 * Faces generated:
 *   Top (floor, always)         — 2 triangles, normal +Y
 *   West (-X, if neighbour empty) — 2 triangles, normal -X
 *   East (+X, if neighbour empty) — 2 triangles, normal +X
 *   South(-Z, if neighbour empty) — 2 triangles, normal -Z
 *   North(+Z, if neighbour empty) — 2 triangles, normal +Z
 *
 * Normal winding verified (SM64 formula N=(V2-V1)×(V3-V2)):
 *   Top:   tri(4,6,5),(4,7,6)  → ny=+22500 (floor)
 *   West:  tri(0,3,7),(0,7,4)  → nx=-22500 (wall)
 *   East:  tri(1,5,6),(1,6,2)  → nx=+22500 (wall)
 *   South: tri(1,0,4),(1,4,5)  → nz=-22500 (wall)
 *   North: tri(2,6,7),(2,7,3)  → nz=+22500 (wall)
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "sm64.h"
#include "area.h"
#include "level_update.h"
#include "engine/surface_load.h"
#include "mb64_collision.h"

/* ── Coordinate constants (must match mb64_render.c) ─────────────────── */
#define MB64_TILE_SCALE   150
#define MB64_GRID_CENTRE   32
#define MB64_GRID_SIZE     64
#define MB64_TILE_CULL     21
#define MB64_TILE_WATER    26

/* ── Solid-tile presence grid [z][y][x] ──────────────────────────────── */
static u8 sSolidGrid[MB64_GRID_SIZE][MB64_GRID_SIZE][MB64_GRID_SIZE];

/* ── Heap-allocated terrain data (s16 words) ─────────────────────────── */
static s16 *sTerrainData = NULL;

/* ── Internal helpers ─────────────────────────────────────────────────── */

static int mb64_tile_is_collision_solid(const mb64_tile_t *t) {
    return t != NULL && t->type != 0 &&
           t->type != MB64_TILE_CULL && t->type != MB64_TILE_WATER;
}

/** Returns 1 if the tile at (x,y,z) is solid; bounds-safe. */
static int solid_at(int x, int y, int z) {
    if ((unsigned)x >= MB64_GRID_SIZE) return 0;
    if ((unsigned)y >= MB64_GRID_SIZE) return 0;
    if ((unsigned)z >= MB64_GRID_SIZE) return 0;
    return sSolidGrid[z][y][x];
}

/* ── Public API ───────────────────────────────────────────────────────── */

void mb64_collision_free(void) {
    if (sTerrainData) { free(sTerrainData); sTerrainData = NULL; }
}

void mb64_collision_load(const mb64_level_t *lvl) {
    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        return;
    }

    /* ── 1. Build solid-tile presence grid ───────────────────────────── */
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

    /* Cap tiles to keep vertex indices within s16 range (8 verts/tile). */
    if (solid_count > 4000) {
        printf("[MB64_COLLISION] WARNING: solid_count=%u capped to 4000 for s16 safety\n",
               solid_count);
        solid_count = 4000;
    }

    /* ── 2. Count exposed faces → compute buffer size ─────────────────── */
    u32 vtx_count = solid_count * 8;  /* 8 box corners per tile */
    u32 tri_count = 0;
    u32 tile_idx  = 0;

    for (u32 i = 0; i < lvl->header.tile_count && tile_idx < solid_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;
        int tx = t->x, ty = t->y, tz = t->z;
        tri_count += 2;                              /* top face always */
        if (!solid_at(tx-1, ty, tz)) tri_count += 2; /* west  */
        if (!solid_at(tx+1, ty, tz)) tri_count += 2; /* east  */
        if (!solid_at(tx, ty, tz-1)) tri_count += 2; /* south */
        if (!solid_at(tx, ty, tz+1)) tri_count += 2; /* north */
        tile_idx++;
    }

    /* ── 3. Allocate terrain buffer ──────────────────────────────────── */
    /* [0x40][vtx_count][vtx*3] ([surface][tile_tri_count][tri*3]) × tile [0x42] */
    u32 buf_size = 1 + 1 + vtx_count * 3
                 + solid_count * 2 + tri_count * 3
                 + 1;

    mb64_collision_free();
    sTerrainData = (s16 *) malloc(buf_size * sizeof(s16));
    if (sTerrainData == NULL) {
        printf("[MB64_COLLISION] ERROR: malloc failed (buf_size=%u)\n", buf_size);
        return;
    }

    /* ── 4. Fill vertex data ──────────────────────────────────────────── */
    s16 *p = sTerrainData;
    *p++ = TERRAIN_LOAD_VERTICES;
    *p++ = (s16) vtx_count;

    tile_idx = 0;
    for (u32 i = 0; i < lvl->header.tile_count && tile_idx < solid_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;

        s16 x0 = (s16)((t->x - MB64_GRID_CENTRE) * MB64_TILE_SCALE);
        s16 x1 = (s16)(x0 + MB64_TILE_SCALE);
        s16 y0 = (s16)(t->y * MB64_TILE_SCALE);
        s16 y1 = (s16)(y0 + MB64_TILE_SCALE);
        s16 z0 = (s16)((t->z - MB64_GRID_CENTRE) * MB64_TILE_SCALE);
        s16 z1 = (s16)(z0 + MB64_TILE_SCALE);

        /* V0-V3 = bottom row (y=y0), V4-V7 = top row (y=y1):
         *   V0=(x0,y0,z0)  V1=(x1,y0,z0)  V2=(x1,y0,z1)  V3=(x0,y0,z1)
         *   V4=(x0,y1,z0)  V5=(x1,y1,z0)  V6=(x1,y1,z1)  V7=(x0,y1,z1) */
        *p++ = x0; *p++ = y0; *p++ = z0;
        *p++ = x1; *p++ = y0; *p++ = z0;
        *p++ = x1; *p++ = y0; *p++ = z1;
        *p++ = x0; *p++ = y0; *p++ = z1;
        *p++ = x0; *p++ = y1; *p++ = z0;
        *p++ = x1; *p++ = y1; *p++ = z0;
        *p++ = x1; *p++ = y1; *p++ = z1;
        *p++ = x0; *p++ = y1; *p++ = z1;
        tile_idx++;
    }

    /* ── 5. Fill triangle data ────────────────────────────────────────── */
    tile_idx = 0;
    for (u32 i = 0; i < lvl->header.tile_count && tile_idx < solid_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;
        int tx = t->x, ty = t->y, tz = t->z;
        s16 b = (s16)(tile_idx * 8);  /* vertex base index for this tile */
        s16 tile_tri_count = 2;
        if (!solid_at(tx-1, ty, tz)) tile_tri_count += 2;
        if (!solid_at(tx+1, ty, tz)) tile_tri_count += 2;
        if (!solid_at(tx, ty, tz-1)) tile_tri_count += 2;
        if (!solid_at(tx, ty, tz+1)) tile_tri_count += 2;

        *p++ = mb64_surface_for_tile(lvl, t);
        *p++ = tile_tri_count;

        /* Top (floor, +Y): tri(4,6,5), tri(4,7,6) */
        *p++ = b+4; *p++ = b+6; *p++ = b+5;
        *p++ = b+4; *p++ = b+7; *p++ = b+6;

        /* West (-X): only if left neighbour is empty */
        if (!solid_at(tx-1, ty, tz)) {
            *p++ = b+0; *p++ = b+3; *p++ = b+7;
            *p++ = b+0; *p++ = b+7; *p++ = b+4;
        }
        /* East (+X): only if right neighbour is empty */
        if (!solid_at(tx+1, ty, tz)) {
            *p++ = b+1; *p++ = b+5; *p++ = b+6;
            *p++ = b+1; *p++ = b+6; *p++ = b+2;
        }
        /* South (-Z): only if front neighbour is empty */
        if (!solid_at(tx, ty, tz-1)) {
            *p++ = b+1; *p++ = b+0; *p++ = b+4;
            *p++ = b+1; *p++ = b+4; *p++ = b+5;
        }
        /* North (+Z): only if back neighbour is empty */
        if (!solid_at(tx, ty, tz+1)) {
            *p++ = b+2; *p++ = b+6; *p++ = b+7;
            *p++ = b+2; *p++ = b+7; *p++ = b+3;
        }
        tile_idx++;
    }

    *p++ = TERRAIN_LOAD_END;

    /* ── 6. Register with SM64 static surface partition ──────────────── */
    load_area_terrain(gCurrAreaIndex, sTerrainData, NULL, NULL);
    printf("[MB64_COLLISION] built terrain: vtx=%u tri=%u\n", vtx_count, tri_count);
}

void mb64_collision_set_spawn(const mb64_level_t *lvl) {
    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) return;

    /* Find a solid tile with real standing clearance. Prefer tiles with open
     * space around Mario at body height so the verification camera does not
     * start buried against MB64 wall geometry. */
    int best_tx = -1, best_ty = 0x7FFF, best_tz = -1;
    int best_dist2 = 0x7FFFFFFF;
    int best_clearance = -1;

    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_tile_is_collision_solid(t)) continue;
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) continue;

        /* Require exposed top and headroom. */
        if (solid_at(t->x, t->y + 1, t->z)) continue;
        if (solid_at(t->x, t->y + 2, t->z)) continue;

        int clearance = 0;
        for (int dz = -2; dz <= 2; dz++) {
            for (int dx = -2; dx <= 2; dx++) {
                if (!solid_at((int)t->x + dx, (int)t->y + 1, (int)t->z + dz)) {
                    clearance++;
                }
            }
        }

        int dx = (int)t->x - MB64_GRID_CENTRE;
        int dz = (int)t->z - MB64_GRID_CENTRE;
        int dist2 = dx*dx + dz*dz;
        if (clearance > best_clearance ||
            (clearance == best_clearance && dist2 < best_dist2) ||
            (clearance == best_clearance && dist2 == best_dist2 && (int)t->y < best_ty)) {
            best_clearance = clearance;
            best_dist2     = dist2;
            best_tx        = t->x;
            best_ty        = t->y;
            best_tz        = t->z;
        }
    }

    if (best_tx < 0) {
        printf("[MB64_COLLISION] WARNING: no spawn tile found\n");
        return;
    }

    /* Spawn at the center of the collision tile, not at its lower corner. */
    s16 wx = (s16)((best_tx - MB64_GRID_CENTRE) * MB64_TILE_SCALE + (MB64_TILE_SCALE / 2));
    s16 wy = (s16)((best_ty + 1) * MB64_TILE_SCALE + 300);
    s16 wz = (s16)((best_tz - MB64_GRID_CENTRE) * MB64_TILE_SCALE + (MB64_TILE_SCALE / 2));

    /* Update spawn info for future respawns. */
    gPlayerSpawnInfos[0].startPos[0] = wx;
    gPlayerSpawnInfos[0].startPos[1] = wy;
    gPlayerSpawnInfos[0].startPos[2] = wz;

    /* Teleport active Mario immediately. */
    if (gMarioState != NULL) {
        gMarioState->pos[0] = (f32)wx;
        gMarioState->pos[1] = (f32)wy;
        gMarioState->pos[2] = (f32)wz;
        gMarioState->faceAngle[1] = 0;
        if (gMarioState->marioObj != NULL) {
            gMarioState->marioObj->header.gfx.pos[0] = (f32)wx;
            gMarioState->marioObj->header.gfx.pos[1] = (f32)wy;
            gMarioState->marioObj->header.gfx.pos[2] = (f32)wz;
            gMarioState->marioObj->header.gfx.angle[1] = 0;
        }
    }

    printf("[MB64_COLLISION] spawn -> (%d, %d, %d) above tile grid(%d,%d,%d) clearance=%d\n",
           (int)wx, (int)wy, (int)wz, best_tx, best_ty, best_tz, best_clearance);
}
