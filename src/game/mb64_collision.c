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
#include "engine/surface_load.h"
#include "mb64_collision.h"

/* ── Coordinate constants (must match mb64_render.c) ─────────────────── */
#define MB64_TILE_SCALE   150
#define MB64_TILE_SUBUNITS 16
#define MB64_GRID_CENTRE   32
#define MB64_GRID_SIZE     64
#define MB64_TILE_TROLL    22

/* ── Solid-tile presence grid [z][y][x] ──────────────────────────────── */
static u8 sSolidGrid[MB64_GRID_SIZE][MB64_GRID_SIZE][MB64_GRID_SIZE];

/* ── Heap-allocated terrain data (s16 words) ─────────────────────────── */
static s16 *sTerrainData = NULL;

/* ── Internal helpers ─────────────────────────────────────────────────── */

static int mb64_tile_is_collision_solid(const mb64_tile_t *t) {
    return mb64_tile_has_collision(t);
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
        if (face->is_water || face->tile_type == MB64_TILE_TROLL) {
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
        if (face->is_water || face->tile_type == MB64_TILE_TROLL) {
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
        if (face->is_water || face->tile_type == MB64_TILE_TROLL) {
            continue;
        }
        s16 b = (s16)(emitted * 4);
        *p++ = mb64_surface_for_material(face->resolved_material);
        *p++ = face->vertex_count == 3 ? 1 : 2;
        *p++ = b + 0; *p++ = b + 1; *p++ = b + 2;
        emitted_tri_count++;
        if (face->vertex_count != 3) {
            *p++ = b + 1; *p++ = b + 3; *p++ = b + 2;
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
