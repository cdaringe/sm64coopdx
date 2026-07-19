/**
 * mb64_render.c — Scenario 11: 3-D geometry rendering for mb64 level tiles.
 *
 * Coordinate mapping
 * ------------------
 *  MB64 grid position (tx, ty, tz) in [0, 63] maps to SM64 world-space:
 *    world_x = (tx - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *    world_y = (ty - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *    world_z = (tz - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *  This matches MB64's GRID_TO_POS basis for all authored tile axes.
 *
 * Rendering pipeline
 * ------------------
 *  mb64_render_build() asks libmb64 for an mb64_mesh_t. That library owns the
 *  MB64 tile shape, material resolution, water, occlusion, UV, and texture
 *  animation rules. This module converts that library mesh into sm64coopdx GBI
 *  commands and plugs the resulting display list into the active area's geo tree.
 *
 *  mb64_render_inject_geo() attaches static GraphNodeGenerated nodes to the
 *  GraphNodeMasterList found in gCurrentArea's geo tree.  geo_mb64_main()
 *  returns the current layer's display list each frame; geo_process_master_list_sub()
 *  loads the saved camera matrix before executing it, so world-space vertices
 *  project correctly through the perspective pipeline.
 */

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <math.h>

#include <ultra64.h>
#include "sm64.h"

#include "engine/graph_node.h"
#include "engine/surface_load.h"
#include "rendering_graph_node.h"
#include "area.h"
#include "memory.h"
#include "geo_misc.h"
#include "mario.h"
#include "mb64_e2e.h"
#include "object_helpers.h"
#include "object_constants.h"
#include "object_fields.h"
#include "object_list_processor.h"
#include "mb64_render.h"
#include "mb64_integration.h"
#include "mb64_object_fields.h"
#include "mb64_collision.h"
#include "debug_hud.h"
#include "game_init.h"
#include "surface_terrains.h"
#include "actors/mb64_maker/header.h"
#include "mb64_units.h"

extern Gfx mat_maker_MakerMCWater[];
extern Gfx mat_maker_MakerMCLava[];
extern Gfx mat_maker_MakerMCFlowingLava[];

/* libmb64's source renderer uses RM_TEX_EDGE_DECAL for top-material side
 * rims. CoopDx's older GBI header does not name that custom mode, so keep the
 * exact MB64 bit recipe inside this compatibility adapter. */
#define MB64_RM_TEX_EDGE_DECAL(clk) \
    (AA_EN | Z_CMP | IM_RD | CVG_DST_WRAP | ZMODE_DEC | CVG_X_ALPHA | \
     ALPHA_CVG_SEL | GBL_c##clk(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_A_MEM))

/* ── Coordinate constants ─────────────────────────────────────────────── */

/* Vertex color for textured MB64 faces. CoopDx material display lists own the
 * visible texture/light setup; vertices stay white so they do not tint assets. */
static const u8 sTextureShadeBase[3] = {255, 255, 255};

#define MB64_DEBUG_LOCAL_RADIUS 1600.0f
#define MB64_DEBUG_OBJECT_ONLY_RADIUS 480.0f
#define MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES 4096
#define MB64_DEBUG_OBJECT_NORMAL_START 8.0f
#define MB64_DEBUG_OBJECT_NORMAL_LENGTH 90.0f
#define MB64_DEBUG_OBJECT_WIREFRAME_OFFSET 18.0f

enum {
    MB64_RENDER_LAYER_OPAQUE,
    MB64_RENDER_LAYER_TRANSPARENT,
    MB64_RENDER_LAYER_COUNT,
};

static const u8 sMb64RenderLayerIds[MB64_RENDER_LAYER_COUNT] = {
    LAYER_OPAQUE,
    LAYER_TRANSPARENT,
};

/* ── Static geometry buffers (heap-allocated by mb64_render_build) ────── */
static Vtx  *sMb64Vtx = NULL;
static Gfx  *sMb64Gfx[MB64_RENDER_LAYER_COUNT] = { NULL, NULL };
static u32   sMb64GfxCmdCount[MB64_RENDER_LAYER_COUNT] = { 0, 0 };
static u32   sMb64LayerFaceCount[MB64_RENDER_LAYER_COUNT] = { 0, 0 };
static u32   sMb64VtxCount = 0;
static Vtx  *sMb64FrameVtx[2] = { NULL, NULL };
static Gfx  *sMb64FrameGfx[MB64_RENDER_LAYER_COUNT][2] = { { NULL, NULL }, { NULL, NULL } };
int          gMb64RenderReady = 0;
static u32   sMb64WaterVtxOffset = 0;
static u32   sMb64WaterVtxCount = 0;
static u32   sMb64DuplicateFaceCount = 0;
static bool  sMb64PreparedFrameValid = false;
static bool  sMb64E2eAnimatedOnly = false;
static u32   sMb64PreparedFrameTimer = 0;
static Vtx  *sMb64PreparedFrameVtx = NULL;
static Gfx  *sMb64PreparedFrameGfx[MB64_RENDER_LAYER_COUNT] = { NULL, NULL };

struct Mb64AnimatedMaterial {
    /* Immutable maker setup plus two renderer-owned frame clones. */
    Gfx *setup;
    Gfx *frameSetup[2];
    u32 setupCmdCount;
    mb64_material_texture_animation_t animation;
    u16 baseS0;
    u16 baseT0;
    u16 baseS1;
    u16 baseT1;
};

static struct Mb64AnimatedMaterial sMb64AnimatedMaterials[8];
static u32 sMb64AnimatedMaterialCount = 0;
static u32 sMb64AnimatedMaterialPrepareCount = 0;
static bool sMb64AnimatedMaterialWindowChanged = false;
static u16 sMb64AnimatedMaterialPreviousS0 = 0;
static u16 sMb64AnimatedMaterialPreviousT0 = 0;

struct Mb64AnimatedMaterialCommand {
    /* A copied layer command rebound to its renderer-owned material clone. */
    u8 renderLayer;
    u8 materialIndex;
    u32 gfxIndex;
};

static struct Mb64AnimatedMaterialCommand *sMb64AnimatedMaterialCommands = NULL;
static u32 sMb64AnimatedMaterialCommandCount = 0;
static u32 sMb64AnimatedMaterialCommandCapacity = 0;

struct Mb64VertexCommand {
    /* gSPVertex command location rewritten to point at the current frame buffer. */
    u8 renderLayer;
    u32 gfxIndex;
    u32 vtxOffset;
};

static struct Mb64VertexCommand *sMb64VertexCommands = NULL;
static u32 sMb64VertexCommandCount = 0;
static u32 sMb64VertexCommandCapacity = 0;

/* ── Geo node (static; re-used across level changes) ─────────────────── */
static struct GraphNodeGenerated sMb64GeoNodes[MB64_RENDER_LAYER_COUNT];
static int  sMb64NeedsInject = 0;  /* set by mb64_render_on_level_init()  */
static int  sMb64Injected    = 0;  /* 1 once at least one node is in current area tree */

static struct GraphNode *find_node_by_type(struct GraphNode *node, u16 type,
                                            int depth);
static int mb64_render_geo_node_linked_to_current_camera(struct GraphNodeGenerated *node);
static int mb64_render_mesh_begin(const mb64_mesh_info_t *info, void *user);
static int mb64_render_mesh_face(const mb64_mesh_face_t *face, void *user);
static int mb64_render_mesh_end(const mb64_mesh_info_t *info, void *user);
static void mb64_prepare_animated_materials(u8 frameIndex,
                                            Gfx *frameGfx[MB64_RENDER_LAYER_COUNT]);
static bool mb64_prepare_frame_buffers(void);
static void mb64_rebind_vertex_commands(Vtx *frameVtx, Gfx *frameGfx[MB64_RENDER_LAYER_COUNT]);
static void mb64_update_water_vertices(Vtx *frameVtx);
static Gfx *mb64_render_collision_debug_overlay(void);

struct Mb64RenderLayerBuildContext {
    Gfx *dl;
    u32 gfxCapacity;
    u32 emittedFaces;
    u8 cullBackEnabled;
    u8 waterStarted;
};

struct Mb64RenderBuildContext {
    const mb64_level_t *lvl;
    Vtx *vtx;
    struct Mb64RenderLayerBuildContext layers[MB64_RENDER_LAYER_COUNT];
    u8 pointTextureFilter;
    u8 started;
    u8 waterColor[4];
    mb64_material_texture_animation_t waterAnimation;
};

u32 mb64_render_last_duplicate_face_count(void) {
    return sMb64DuplicateFaceCount;
}

u32 mb64_render_last_opaque_face_count(void) {
    return sMb64LayerFaceCount[MB64_RENDER_LAYER_OPAQUE];
}

u32 mb64_render_last_transparent_face_count(void) {
    return sMb64LayerFaceCount[MB64_RENDER_LAYER_TRANSPARENT];
}

u32 mb64_render_animated_material_count(void) {
    return sMb64AnimatedMaterialCount;
}

u32 mb64_render_animated_material_prepare_count(void) {
    return sMb64AnimatedMaterialPrepareCount;
}

int mb64_render_animated_material_window_changed(void) {
    return sMb64AnimatedMaterialWindowChanged;
}

void mb64_render_set_e2e_animated_only(int enabled) {
    sMb64E2eAnimatedOnly = enabled != 0;
}

/* ── Geo callback ─────────────────────────────────────────────────────── */

Gfx *geo_mb64_main(s32 callContext, struct GraphNode *node, UNUSED void *mtxf) {
    if (callContext != GEO_CONTEXT_RENDER) { return NULL; }
    if (!gMb64RenderReady)               { return NULL; }

    struct GraphNodeGenerated *generated = (struct GraphNodeGenerated *) node;
    const u8 renderLayer = generated->parameter == MB64_RENDER_LAYER_TRANSPARENT
        ? MB64_RENDER_LAYER_TRANSPARENT
        : MB64_RENDER_LAYER_OPAQUE;
    if (sMb64LayerFaceCount[renderLayer] == 0) {
        return NULL;
    }

    if (!mb64_prepare_frame_buffers()) {
        return NULL;
    }

    Gfx *frameGfx = sMb64PreparedFrameGfx[renderLayer];
    node->flags = (node->flags & 0xFF) | (sMb64RenderLayerIds[renderLayer] << 8);
    if (renderLayer == MB64_RENDER_LAYER_OPAQUE) {
        Gfx *debugGfx = mb64_render_collision_debug_overlay();
        if (debugGfx == NULL) {
            return frameGfx;
        }
        Gfx *combinedStart = alloc_display_list(3 * sizeof(*combinedStart));
        Gfx *combined = combinedStart;
        if (combinedStart == NULL) {
            return frameGfx;
        }
        gSPDisplayList(combined++, frameGfx);
        gSPDisplayList(combined++, debugGfx);
        gSPEndDisplayList(combined++);
        return combinedStart;
    }
    return frameGfx;
}

static bool mb64_collision_debug_enabled(void) {
    const char *value = getenv("MB64_DEBUG_OVERLAY");
    if (value != NULL) {
        while (*value == ' ' || *value == '\t') { value++; }
        if ((value[0] == '1' && (value[1] == '\0' || value[1] == ' ' || value[1] == '\t')) ||
            strcasecmp(value, "true") == 0) {
            return true;
        }
        const char *cursor = value;
        while (*cursor != '\0') {
            while (*cursor == ',' || *cursor == ' ' || *cursor == '\t') { cursor++; }
            const char *token = cursor;
            while (*cursor != '\0' && *cursor != ',') { cursor++; }
            const char *end = cursor;
            while (end > token && (end[-1] == ' ' || end[-1] == '\t')) { end--; }
            if ((size_t)(end - token) == 4 && strncasecmp(token, "coll", 4) == 0) {
                return true;
            }
        }
    }
    return mb64_e2e_wants_collision_debug_overlay();
}

static f32 mb64_debug_dist2_from_origin(f32 x, f32 y, f32 z) {
    extern struct MarioState gMarioStates[];
    Vec3f origin;
    if (mb64_e2e_collision_debug_origin(origin)) {
        const f32 dx = x - origin[0];
        const f32 dy = y - origin[1];
        const f32 dz = z - origin[2];
        return dx * dx + dy * dy + dz * dz;
    }

    const struct MarioState *m = &gMarioStates[0];
    const f32 dx = x - m->pos[0];
    const f32 dy = y - m->pos[1];
    const f32 dz = z - m->pos[2];
    return dx * dx + dy * dy + dz * dz;
}

static void mb64_debug_face_direction_normal(u8 direction, f32 *nx, f32 *ny, f32 *nz) {
    switch (direction) {
        case MB64_MESH_FACE_TOP:
            *nx = 0.0f; *ny = 1.0f; *nz = 0.0f;
            break;
        case MB64_MESH_FACE_BOTTOM:
            *nx = 0.0f; *ny = -1.0f; *nz = 0.0f;
            break;
        case MB64_MESH_FACE_POS_X:
            *nx = 1.0f; *ny = 0.0f; *nz = 0.0f;
            break;
        case MB64_MESH_FACE_NEG_X:
            *nx = -1.0f; *ny = 0.0f; *nz = 0.0f;
            break;
        case MB64_MESH_FACE_POS_Z:
            *nx = 0.0f; *ny = 0.0f; *nz = 1.0f;
            break;
        case MB64_MESH_FACE_NEG_Z:
            *nx = 0.0f; *ny = 0.0f; *nz = -1.0f;
            break;
        default:
            *nx = 0.0f; *ny = 0.0f; *nz = 0.0f;
            break;
    }
}

static bool mb64_debug_face_normal(const Mb64CollisionDebugVertex *vertices,
                                   const Mb64CollisionDebugFace *face,
                                   f32 *cx, f32 *cy, f32 *cz,
                                   f32 *nx, f32 *ny, f32 *nz) {
    const Mb64CollisionDebugVertex *a = &vertices[face->indices[0]];
    const Mb64CollisionDebugVertex *b = &vertices[face->indices[1]];
    const Mb64CollisionDebugVertex *c = &vertices[face->indices[2]];
    const f32 abx = (f32)b->x - (f32)a->x;
    const f32 aby = (f32)b->y - (f32)a->y;
    const f32 abz = (f32)b->z - (f32)a->z;
    const f32 acx = (f32)c->x - (f32)a->x;
    const f32 acy = (f32)c->y - (f32)a->y;
    const f32 acz = (f32)c->z - (f32)a->z;
    f32 x = aby * acz - abz * acy;
    f32 y = abz * acx - abx * acz;
    f32 z = abx * acy - aby * acx;
    const f32 len = sqrtf(x * x + y * y + z * z);
    if (len < 0.01f) {
        return false;
    }

    x /= len;
    y /= len;
    z /= len;
    f32 expectedX;
    f32 expectedY;
    f32 expectedZ;
    mb64_debug_face_direction_normal(face->direction, &expectedX, &expectedY, &expectedZ);
    if (x * expectedX + y * expectedY + z * expectedZ < 0.0f) {
        x = -x;
        y = -y;
        z = -z;
    }
    *cx = 0.0f;
    *cy = 0.0f;
    *cz = 0.0f;
    for (u32 i = 0; i < face->vertexCount; i++) {
        const Mb64CollisionDebugVertex *v = &vertices[face->indices[i]];
        *cx += (f32)v->x;
        *cy += (f32)v->y;
        *cz += (f32)v->z;
    }
    *cx /= (f32)face->vertexCount;
    *cy /= (f32)face->vertexCount;
    *cz /= (f32)face->vertexCount;
    *nx = x;
    *ny = y;
    *nz = z;
    return true;
}

static void mb64_debug_make_collision_vertex(Vtx *verts, u32 index,
                                             const Mb64CollisionDebugVertex *src,
                                             u8 r, u8 g, u8 b, u8 a) {
    make_vertex(verts, index, src->x, src->y, src->z, 0, 0, r, g, b, a);
}

static bool mb64_debug_surface_normal(const struct Surface *surface,
                                      f32 *cx, f32 *cy, f32 *cz,
                                      f32 *nx, f32 *ny, f32 *nz) {
    if (surface == NULL || (surface->flags & SURFACE_FLAG_INTANGIBLE)) {
        return false;
    }

    *cx = ((f32)surface->vertex1[0] + (f32)surface->vertex2[0] + (f32)surface->vertex3[0]) / 3.0f;
    *cy = ((f32)surface->vertex1[1] + (f32)surface->vertex2[1] + (f32)surface->vertex3[1]) / 3.0f;
    *cz = ((f32)surface->vertex1[2] + (f32)surface->vertex2[2] + (f32)surface->vertex3[2]) / 3.0f;

    *nx = surface->normal.x;
    *ny = surface->normal.y;
    *nz = surface->normal.z;
    return fabsf(*nx) + fabsf(*ny) + fabsf(*nz) > 0.01f;
}

static void mb64_debug_make_object_wire_vertex(Vtx *verts, u32 index,
                                               const Vec3s src,
                                               f32 nx, f32 ny, f32 nz) {
    make_vertex(verts, index,
                (f32)src[0] + nx * MB64_DEBUG_OBJECT_WIREFRAME_OFFSET,
                (f32)src[1] + ny * MB64_DEBUG_OBJECT_WIREFRAME_OFFSET,
                (f32)src[2] + nz * MB64_DEBUG_OBJECT_WIREFRAME_OFFSET,
                0, 0, 0, 240, 255, 255);
}

static bool mb64_debug_collision_triangle_normal(const Vec3s vertices[MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES],
                                                 u16 aIndex, u16 bIndex, u16 cIndex,
                                                 f32 *cx, f32 *cy, f32 *cz,
                                                 f32 *nx, f32 *ny, f32 *nz) {
    const Vec3s a = { vertices[aIndex][0], vertices[aIndex][1], vertices[aIndex][2] };
    const Vec3s b = { vertices[bIndex][0], vertices[bIndex][1], vertices[bIndex][2] };
    const Vec3s c = { vertices[cIndex][0], vertices[cIndex][1], vertices[cIndex][2] };
    const f32 abx = (f32)b[0] - (f32)a[0];
    const f32 aby = (f32)b[1] - (f32)a[1];
    const f32 abz = (f32)b[2] - (f32)a[2];
    const f32 acx = (f32)c[0] - (f32)a[0];
    const f32 acy = (f32)c[1] - (f32)a[1];
    const f32 acz = (f32)c[2] - (f32)a[2];
    f32 x = aby * acz - abz * acy;
    f32 y = abz * acx - abx * acz;
    f32 z = abx * acy - aby * acx;
    const f32 len = sqrtf(x * x + y * y + z * z);
    if (len < 0.01f) {
        return false;
    }

    x /= len;
    y /= len;
    z /= len;
    *cx = ((f32)a[0] + (f32)b[0] + (f32)c[0]) / 3.0f;
    *cy = ((f32)a[1] + (f32)b[1] + (f32)c[1]) / 3.0f;
    *cz = ((f32)a[2] + (f32)b[2] + (f32)c[2]) / 3.0f;
    *nx = x;
    *ny = y;
    *nz = z;
    return true;
}

static const Collision *mb64_debug_transform_object_collision_vertices(
    struct Object *obj,
    Vec3s vertices[MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES],
    u32 *vertexCount
) {
    if (obj == NULL || obj->collisionData == NULL || vertexCount == NULL) {
        return NULL;
    }

    const Collision *data = obj->collisionData;
    if (*data == COL_INIT()) {
        data++;
    }

    const s32 count = *data++;
    if (count <= 0 || count > MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES) {
        return NULL;
    }

    obj->header.gfx.throwMatrix = &obj->transform;
    obj_build_transform_from_pos_and_angle(obj, O_POS_INDEX, O_FACE_ANGLE_INDEX);

    Mat4 scaledTransform;
    obj_apply_scale_to_matrix(obj, scaledTransform, obj->transform);

    for (s32 i = 0; i < count; i++) {
        const f32 vx = (f32)*data++;
        const f32 vy = (f32)*data++;
        const f32 vz = (f32)*data++;
        vertices[i][0] = (s16)(vx * scaledTransform[0][0] +
                               vy * scaledTransform[1][0] +
                               vz * scaledTransform[2][0] +
                               scaledTransform[3][0]);
        vertices[i][1] = (s16)(vx * scaledTransform[0][1] +
                               vy * scaledTransform[1][1] +
                               vz * scaledTransform[2][1] +
                               scaledTransform[3][1]);
        vertices[i][2] = (s16)(vx * scaledTransform[0][2] +
                               vy * scaledTransform[1][2] +
                               vz * scaledTransform[2][2] +
                               scaledTransform[3][2]);
    }

    *vertexCount = (u32)count;
    return data;
}

static bool mb64_debug_next_object_collision_triangle(
    const Collision **cursor,
    u32 vertexCount,
    u16 *a,
    u16 *b,
    u16 *c
) {
    while (cursor != NULL && *cursor != NULL && **cursor != TERRAIN_LOAD_CONTINUE && **cursor != TERRAIN_LOAD_END) {
        const s16 surfaceType = *(*cursor)++;
        const s32 triCount = *(*cursor)++;
        const bool hasForce = surface_has_force(surfaceType);

        for (s32 i = 0; i < triCount; i++) {
            const u16 v1 = (u16)(*cursor)[0];
            const u16 v2 = (u16)(*cursor)[1];
            const u16 v3 = (u16)(*cursor)[2];
            *cursor += hasForce ? 4 : 3;
            if (v1 < vertexCount && v2 < vertexCount && v3 < vertexCount) {
                *a = v1;
                *b = v2;
                *c = v3;
                return true;
            }
        }
    }
    return false;
}

static u32 mb64_count_local_object_collision_faces(bool objectCollisionOnly) {
    static Vec3s vertices[MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES];
    const f32 localRadius = objectCollisionOnly ? MB64_DEBUG_OBJECT_ONLY_RADIUS : MB64_DEBUG_LOCAL_RADIUS;
    const f32 localRadius2 = localRadius * localRadius;
    u32 localFaceCount = 0;

    for (u32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->collisionData == NULL ||
            obj->oMb64AuthoredType <= 0 ||
            (objectCollisionOnly && !mb64_e2e_should_draw_object_collision_debug(obj))) {
            continue;
        }

        u32 vertexCount = 0;
        const Collision *cursor = mb64_debug_transform_object_collision_vertices(obj, vertices, &vertexCount);
        u16 a, b, c;
        while (mb64_debug_next_object_collision_triangle(&cursor, vertexCount, &a, &b, &c)) {
            f32 cx, cy, cz, nx, ny, nz;
            if (mb64_debug_collision_triangle_normal(vertices, a, b, c, &cx, &cy, &cz, &nx, &ny, &nz) &&
                mb64_debug_dist2_from_origin(cx, cy, cz) <= localRadius2) {
                localFaceCount++;
            }
        }
    }

    return localFaceCount;
}

static void mb64_debug_collision_color(const Mb64CollisionDebugFace *face, u8 color[4]) {
    s16 surfaceType = face->surfaceType;
    if (surfaceType == SURFACE_BURNING) {
        color[0] = 255;
        color[1] = 48;
        color[2] = 0;
        color[3] = 104;
        return;
    }
    if (surfaceType == SURFACE_DEATH_PLANE) {
        color[0] = 255;
        color[1] = 0;
        color[2] = 255;
        color[3] = 96;
        return;
    }
    if (surfaceType == SURFACE_NO_CAM_COLLISION) {
        color[0] = 80;
        color[1] = 255;
        color[2] = 140;
        color[3] = 88;
        return;
    }
    if (face->direction == MB64_MESH_FACE_BOTTOM) {
        color[0] = 0;
        color[1] = 180;
        color[2] = 255;
        color[3] = 132;
        return;
    }

    color[0] = 0;
    color[1] = 96;
    color[2] = 255;
    color[3] = 72;
}

static Gfx *mb64_render_collision_debug_overlay(void) {
    if (!mb64_collision_debug_enabled()) {
        return NULL;
    }

    const Mb64CollisionDebugVertex *vertices = NULL;
    const Mb64CollisionDebugFace *faces = NULL;
    u32 vertexCount = 0;
    u32 faceCount = 0;
    mb64_collision_debug_geometry(&vertices, &vertexCount, &faces, &faceCount);
    if (vertices == NULL || faces == NULL || vertexCount == 0 || faceCount == 0) {
        return NULL;
    }

    const bool objectCollisionOnly = mb64_e2e_wants_object_collision_debug_only();
    const f32 localRadius = objectCollisionOnly ? MB64_DEBUG_OBJECT_ONLY_RADIUS : MB64_DEBUG_LOCAL_RADIUS;
    const f32 localRadius2 = localRadius * localRadius;
    u32 localFaceCount = 0;
    u32 localObjectCollisionFaceCount = mb64_count_local_object_collision_faces(objectCollisionOnly);
    if (!objectCollisionOnly) {
        for (u32 i = 0; i < faceCount; i++) {
            if (SURFACE_IS_QUICKSAND(faces[i].surfaceType)) {
                continue;
            }
            f32 cx, cy, cz, nx, ny, nz;
            if (!mb64_debug_face_normal(vertices, &faces[i], &cx, &cy, &cz, &nx, &ny, &nz)) {
                continue;
            }
            if (mb64_debug_dist2_from_origin(cx, cy, cz) <= localRadius2) {
                localFaceCount++;
            }
        }
    }

    const u32 objectCollisionVerticesPerFace = 14;
    const u32 objectCollisionGfxPerFace = 12;
    Vtx *debugVtx = alloc_display_list((faceCount * 2 + localFaceCount * 4 +
                                        localObjectCollisionFaceCount * objectCollisionVerticesPerFace) * sizeof(*debugVtx));
    Gfx *debugStart = alloc_display_list((9 + faceCount * 2 + localFaceCount * 2 +
                                          localObjectCollisionFaceCount * objectCollisionGfxPerFace) * sizeof(*debugStart));
    if (debugVtx == NULL || debugStart == NULL) {
        return NULL;
    }

    Vtx *vtx = debugVtx;
    Gfx *dl = debugStart;
    gDPPipeSync(dl++);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_ZBUFFER);
    gSPSetGeometryMode(dl++, G_SHADE);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gDPSetRenderMode(dl++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);

    if (!objectCollisionOnly) {
        for (u32 i = 0; i < faceCount; i++) {
            const Mb64CollisionDebugFace *face = &faces[i];
            if (SURFACE_IS_QUICKSAND(face->surfaceType)) {
                continue;
            }
            f32 cx, cy, cz, nx, ny, nz;
            if (!mb64_debug_face_normal(vertices, face, &cx, &cy, &cz, &nx, &ny, &nz)) {
                continue;
            }

            if (mb64_debug_dist2_from_origin(cx, cy, cz) <= localRadius2) {
                u8 color[4];
                mb64_debug_collision_color(face, color);
                mb64_debug_make_collision_vertex(vtx, 0, &vertices[face->indices[0]], color[0], color[1], color[2], color[3]);
                mb64_debug_make_collision_vertex(vtx, 1, &vertices[face->indices[1]], color[0], color[1], color[2], color[3]);
                mb64_debug_make_collision_vertex(vtx, 2, &vertices[face->indices[2]], color[0], color[1], color[2], color[3]);
                if (face->vertexCount == 4) {
                    mb64_debug_make_collision_vertex(vtx, 3, &vertices[face->indices[3]], color[0], color[1], color[2], color[3]);
                } else {
                    mb64_debug_make_collision_vertex(vtx, 3, &vertices[face->indices[2]], color[0], color[1], color[2], color[3]);
                }
                gSPVertexNonGlobal(dl++, vtx, 4, 0);
                gSP2Triangles(dl++, 0, 1, 2, 0, 1, 3, 2, 0);
                vtx += 4;
            }

            make_vertex(vtx, 0, cx, cy, cz, 0, 0, 0, 40, 255, 255);
            make_vertex(vtx, 1, cx + nx * 120.0f, cy + ny * 120.0f, cz + nz * 120.0f,
                        0, 0, 0, 40, 255, 255);
            gSPVertexNonGlobal(dl++, vtx, 2, 0);
            gSPLine3D(dl++, 0, 1, 0);
            vtx += 2;
        }
    }

    static Vec3s objectVertices[MB64_DEBUG_MAX_OBJECT_COLLISION_VERTICES];
    for (u32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->collisionData == NULL ||
            obj->oMb64AuthoredType <= 0 ||
            (objectCollisionOnly && !mb64_e2e_should_draw_object_collision_debug(obj))) {
            continue;
        }

        u32 vertexCount = 0;
        const Collision *cursor = mb64_debug_transform_object_collision_vertices(obj, objectVertices, &vertexCount);
        u16 a, b, c;
        while (mb64_debug_next_object_collision_triangle(&cursor, vertexCount, &a, &b, &c)) {
            f32 cx, cy, cz, nx, ny, nz;
            if (!mb64_debug_collision_triangle_normal(objectVertices, a, b, c, &cx, &cy, &cz, &nx, &ny, &nz) ||
                mb64_debug_dist2_from_origin(cx, cy, cz) > localRadius2) {
                continue;
            }
            if (objectCollisionOnly && fabsf(ny) < 0.4f) {
                continue;
            }

            mb64_debug_make_object_wire_vertex(vtx, 0, objectVertices[a], nx, ny, nz);
            mb64_debug_make_object_wire_vertex(vtx, 1, objectVertices[b], nx, ny, nz);
            gSPVertexNonGlobal(dl++, vtx, 2, 0);
            gSPLine3D(dl++, 0, 1, 0);
            vtx += 2;

            mb64_debug_make_object_wire_vertex(vtx, 0, objectVertices[b], nx, ny, nz);
            mb64_debug_make_object_wire_vertex(vtx, 1, objectVertices[c], nx, ny, nz);
            gSPVertexNonGlobal(dl++, vtx, 2, 0);
            gSPLine3D(dl++, 0, 1, 0);
            vtx += 2;

            mb64_debug_make_object_wire_vertex(vtx, 0, objectVertices[c], nx, ny, nz);
            mb64_debug_make_object_wire_vertex(vtx, 1, objectVertices[a], nx, ny, nz);
            gSPVertexNonGlobal(dl++, vtx, 2, 0);
            gSPLine3D(dl++, 0, 1, 0);
            vtx += 2;

            make_vertex(vtx, 0,
                        cx + nx * MB64_DEBUG_OBJECT_NORMAL_START,
                        cy + ny * MB64_DEBUG_OBJECT_NORMAL_START,
                        cz + nz * MB64_DEBUG_OBJECT_NORMAL_START,
                        0, 0, 0, 240, 255, 255);
            make_vertex(vtx, 1,
                        cx + nx * MB64_DEBUG_OBJECT_NORMAL_LENGTH,
                        cy + ny * MB64_DEBUG_OBJECT_NORMAL_LENGTH,
                        cz + nz * MB64_DEBUG_OBJECT_NORMAL_LENGTH,
                        0, 0, 0, 240, 255, 255);
            gSPVertexNonGlobal(dl++, vtx, 2, 0);
            gSPLine3D(dl++, 0, 1, 0);
            vtx += 2;
        }
    }

    gDPPipeSync(dl++);
    gDPSetRenderMode(dl++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
    gSPEndDisplayList(dl++);
    return debugStart;
}

/* Clone immutable maker material setups, advance only the clone's tile window,
 * and rebind copied layer commands to that frame-owned clone. The RSP can still
 * consume the other buffer while this frame is prepared, and unrelated actor
 * draws never observe a partially updated shared material display list. */
static void mb64_prepare_animated_materials(
        u8 frameIndex, Gfx *frameGfx[MB64_RENDER_LAYER_COUNT]) {
    for (u32 i = 0; i < sMb64AnimatedMaterialCount; i++) {
        struct Mb64AnimatedMaterial *entry = &sMb64AnimatedMaterials[i];
        Gfx *frameSetup = entry->frameSetup[frameIndex];
        if (frameSetup == NULL) {
            continue;
        }
        memcpy(frameSetup, entry->setup, entry->setupCmdCount * sizeof(Gfx));
        const u32 tick = (entry->animation.interval > 1)
            ? (gGlobalTimer / entry->animation.interval)
            : gGlobalTimer;
        const u16 sSpan = (u16)(entry->baseS1 - entry->baseS0 + 4);
        const u16 tSpan = (u16)(entry->baseT1 - entry->baseT0 + 4);
        const u16 s = mb64_texture_animation_wrapped_offset(
            tick, entry->animation.step_s, sSpan);
        const u16 t = mb64_texture_animation_wrapped_offset(
            tick, entry->animation.step_t, tSpan);
        const u16 s0 = entry->baseS0 + s;
        const u16 t0 = entry->baseT0 + t;
        if (i == 0 && sMb64AnimatedMaterialPrepareCount > 0 &&
            (s0 != sMb64AnimatedMaterialPreviousS0 ||
             t0 != sMb64AnimatedMaterialPreviousT0)) {
            sMb64AnimatedMaterialWindowChanged = true;
        }
        if (i == 0) {
            sMb64AnimatedMaterialPreviousS0 = s0;
            sMb64AnimatedMaterialPreviousT0 = t0;
        }
        gDPSetTileSize(
            &frameSetup[entry->animation.tile_size_cmd],
            G_TX_RENDERTILE,
            s0,
            t0,
            entry->baseS1 + s,
            entry->baseT1 + t);
    }
    if (sMb64AnimatedMaterialCount > 0) {
        sMb64AnimatedMaterialPrepareCount++;
    }
    for (u32 i = 0; i < sMb64AnimatedMaterialCommandCount; i++) {
        const struct Mb64AnimatedMaterialCommand *cmd =
            &sMb64AnimatedMaterialCommands[i];
        if (cmd->renderLayer >= MB64_RENDER_LAYER_COUNT ||
            cmd->materialIndex >= sMb64AnimatedMaterialCount ||
            frameGfx[cmd->renderLayer] == NULL) {
            continue;
        }
        gSPDisplayList(
            &frameGfx[cmd->renderLayer][cmd->gfxIndex],
            sMb64AnimatedMaterials[cmd->materialIndex].frameSetup[frameIndex]);
    }
}

/* Copy immutable build-time buffers once per frame. Animated material updates
 * and gSPVertex pointer patching happen against these per-frame copies. */
static bool mb64_prepare_frame_buffers(void) {
    if (sMb64PreparedFrameValid && sMb64PreparedFrameTimer == gGlobalTimer) {
        return true;
    }

    const u64 prepareStartUs = mb64_integration_time_us();
    sMb64PreparedFrameValid = false;
    sMb64PreparedFrameTimer = gGlobalTimer;
    sMb64PreparedFrameVtx = sMb64FrameVtx[gGlobalTimer & 1];
    sMb64PreparedFrameGfx[MB64_RENDER_LAYER_OPAQUE] = sMb64FrameGfx[MB64_RENDER_LAYER_OPAQUE][gGlobalTimer & 1];
    sMb64PreparedFrameGfx[MB64_RENDER_LAYER_TRANSPARENT] = sMb64FrameGfx[MB64_RENDER_LAYER_TRANSPARENT][gGlobalTimer & 1];
    if (sMb64PreparedFrameVtx == NULL) {
        return false;
    }
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        if (sMb64GfxCmdCount[layer] > 0 && sMb64PreparedFrameGfx[layer] == NULL) {
            return false;
        }
    }

    memcpy(sMb64PreparedFrameVtx, sMb64Vtx, sMb64VtxCount * sizeof(Vtx));
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        if (sMb64PreparedFrameGfx[layer] != NULL && sMb64Gfx[layer] != NULL && sMb64GfxCmdCount[layer] > 0) {
            memcpy(sMb64PreparedFrameGfx[layer], sMb64Gfx[layer], sMb64GfxCmdCount[layer] * sizeof(Gfx));
        }
    }
    mb64_rebind_vertex_commands(sMb64PreparedFrameVtx, sMb64PreparedFrameGfx);
    mb64_prepare_animated_materials((u8)(gGlobalTimer & 1), sMb64PreparedFrameGfx);
    mb64_update_water_vertices(sMb64PreparedFrameVtx);
    sMb64PreparedFrameValid = true;
    mb64_integration_record_render_prepare_us(
        (u32)(mb64_integration_time_us() - prepareStartUs));
    return true;
}

/* Rebind copied gSPVertex commands to the current frame's vertex buffer. */
static void mb64_rebind_vertex_commands(Vtx *frameVtx, Gfx *frameGfx[MB64_RENDER_LAYER_COUNT]) {
    for (u32 i = 0; i < sMb64VertexCommandCount; i++) {
        const struct Mb64VertexCommand *cmd = &sMb64VertexCommands[i];
        if (cmd->renderLayer >= MB64_RENDER_LAYER_COUNT || frameGfx[cmd->renderLayer] == NULL) {
            continue;
        }
        gSPVertexNonGlobal(&frameGfx[cmd->renderLayer][cmd->gfxIndex], &frameVtx[cmd->vtxOffset], 4, 0);
    }
}

/* Ask libmb64 for the water vertex color waveform so CoopDx does not carry MB64
 * palette constants independently of the parser/render metadata source. */
static void mb64_update_water_vertices(Vtx *frameVtx) {
    if (frameVtx != NULL && sMb64WaterVtxCount > 0) {
        Vtx *waterVtx = &frameVtx[sMb64WaterVtxOffset];
        for (u32 i = 0; i < sMb64WaterVtxCount; i++) {
            const s16 x = (s16)(((s32)waterVtx[i].v.ob[0]) >> 4);
            const s16 z = (s16)(((s32)waterVtx[i].v.ob[2]) >> 4);
            s16 phase = (s16)((gGlobalTimer + x * 13 + z * 19) & 0x1F);
            s16 wave = phase < 16 ? phase : 31 - phase;
            mb64_water_vertex_color(NULL, (u8)wave, waterVtx[i].v.cn);
        }
    }
}

/* ── Vertex helpers ───────────────────────────────────────────────────── */

struct Mb64MaterialDisplayLists {
    Gfx *setup;
    Gfx *revert;
};

/* CoopDx display-list pair for one MB64 material. libmb64 owns material ids and
 * texture animation metadata; this table maps resolved ids to imported
 * actors/maker GBI assets that the CoopDx renderer can actually submit. */
#define MB64_MAT_ENTRY(name) { mat_maker_Maker##name, mat_revert_maker_Maker##name }
#define MB64_MAT_ENTRY_NO_REVERT(name) { mat_maker_Maker##name, NULL }
#define MB64_MAT_PAIR(name) \
    ((struct Mb64MaterialDisplayLists) { mat_maker_Maker##name, mat_revert_maker_Maker##name })

static const struct Mb64MaterialDisplayLists sMb64MaterialDisplayLists[] = {
    MB64_MAT_ENTRY(Grass),            /* 0 */
    MB64_MAT_ENTRY(VanillaGrass),
    MB64_MAT_ENTRY(CartoonGrass),
    MB64_MAT_ENTRY(DarkGrass),
    MB64_MAT_ENTRY(HGrass),
    MB64_MAT_ENTRY(OrangeGrass),
    MB64_MAT_ENTRY(RedGrass),
    MB64_MAT_ENTRY(PurpleGrass),
    MB64_MAT_ENTRY(Sand),
    MB64_MAT_ENTRY(JRBSand),
    MB64_MAT_ENTRY(Snow),
    MB64_MAT_ENTRY(VanillaSnow),
    MB64_MAT_ENTRY(Dirt),
    MB64_MAT_ENTRY(SandDirt),
    MB64_MAT_ENTRY(LightDirt),
    MB64_MAT_ENTRY(HDirt),
    MB64_MAT_ENTRY(RockyDirt),
    MB64_MAT_ENTRY(VanillaDirt),
    MB64_MAT_ENTRY(WavyDirt),
    MB64_MAT_ENTRY(WavyDirtBlue),
    MB64_MAT_ENTRY(SnowDirt),
    MB64_MAT_ENTRY(PurpleDirt),
    MB64_MAT_ENTRY(HLakewall),
    MB64_MAT_ENTRY(StoneSide),        /* 23 */
    MB64_MAT_ENTRY(HStone),
    MB64_MAT_ENTRY(HMazefloor),
    MB64_MAT_ENTRY(CCMWall),
    MB64_MAT_ENTRY(MountainFloor),
    MB64_MAT_ENTRY(MountainRock),
    MB64_MAT_ENTRY(Stone),
    MB64_MAT_ENTRY(JRBWall),
    MB64_MAT_ENTRY(BlackStone),
    MB64_MAT_ENTRY(RHRStone),
    MB64_MAT_ENTRY(LavaRock),
    MB64_MAT_ENTRY(VolcanicRock),
    MB64_MAT_ENTRY(RHRBasalt),
    MB64_MAT_ENTRY(Obsidian),
    MB64_MAT_ENTRY(CastleCobble),
    MB64_MAT_ENTRY(JRBUnderwater),
    MB64_MAT_ENTRY(SnowRock),
    MB64_MAT_ENTRY(IcyRock),
    MB64_MAT_ENTRY(DStone),
    MB64_MAT_ENTRY(RHRObsidian),
    MB64_MAT_ENTRY(JRBStone),
    MB64_MAT_ENTRY(Bricks),           /* 44 */
    MB64_MAT_ENTRY(DBrick),
    MB64_MAT_ENTRY(RHRBrick),
    MB64_MAT_ENTRY(HBrick),
    MB64_MAT_ENTRY(LightBrownBricks),
    MB64_MAT_ENTRY(BrownBricks),
    MB64_MAT_ENTRY(TTMBricks),
    MB64_MAT_ENTRY(CBrick),
    MB64_MAT_ENTRY(BBHBricks),
    MB64_MAT_ENTRY(RoofBricks),
    MB64_MAT_ENTRY(COutsideBricks),
    MB64_MAT_ENTRY(SnowBricks),
    MB64_MAT_ENTRY(JRBBricks),
    MB64_MAT_ENTRY(SnowTileSide),
    MB64_MAT_ENTRY(TileBricks),
    MB64_MAT_ENTRY(Tiles),            /* 59 */
    MB64_MAT_ENTRY(CTiles),
    MB64_MAT_ENTRY(DTiles),
    MB64_MAT_ENTRY(VBlueTiles),
    MB64_MAT_ENTRY(SnowTiles),
    MB64_MAT_ENTRY(JRBTileTop),
    MB64_MAT_ENTRY(JRBTileSide),
    MB64_MAT_ENTRY(HTileTop),
    MB64_MAT_ENTRY(GraniteTiles),
    MB64_MAT_ENTRY(RHRTiles),
    MB64_MAT_ENTRY(VTiles),
    MB64_MAT_ENTRY(DiamondPattern),
    MB64_MAT_ENTRY(CStone),
    MB64_MAT_ENTRY(SnowBrickTiles),
    MB64_MAT_ENTRY(DStoneBlock),      /* 73 */
    MB64_MAT_ENTRY(VBlock),
    MB64_MAT_ENTRY(BBHWall),
    MB64_MAT_ENTRY(BBHStonePattern),
    MB64_MAT_ENTRY(LauncherTex),
    MB64_MAT_ENTRY(HTileSide),
    MB64_MAT_ENTRY(RHRPattern),
    MB64_MAT_ENTRY(GraniteBlock),
    MB64_MAT_ENTRY(CStoneSide),
    MB64_MAT_ENTRY(CPillar),
    MB64_MAT_ENTRY(BBHPillar),
    MB64_MAT_ENTRY(RHRPillar),
    MB64_MAT_ENTRY(Wood),             /* 85 */
    MB64_MAT_ENTRY(BBHWoodFloor),
    MB64_MAT_ENTRY(BBHWoodWall),
    MB64_MAT_ENTRY(CWood),
    MB64_MAT_ENTRY(JRBWood),
    MB64_MAT_ENTRY(JRBShipSide),
    MB64_MAT_ENTRY(JRBShipTop),
    MB64_MAT_ENTRY(BBHHauntedPlanks),
    MB64_MAT_ENTRY(BBHRoof),
    MB64_MAT_ENTRY(SolidWood),
    MB64_MAT_ENTRY(RHRWood),
    MB64_MAT_ENTRY(BBHMetal),         /* 96 */
    MB64_MAT_ENTRY(JRBMetalSide),
    MB64_MAT_ENTRY(JRBMetal),
    MB64_MAT_ENTRY(CBasementWall),
    MB64_MAT_ENTRY(DTiles2),
    MB64_MAT_ENTRY(VRustyBlock),
    MB64_MAT_ENTRY(CCarpet),          /* 102 */
    MB64_MAT_ENTRY(CWall),
    MB64_MAT_ENTRY(Roof),
    MB64_MAT_ENTRY(CRoof),
    MB64_MAT_ENTRY(SnowRoof),
    MB64_MAT_ENTRY(BBHWindow),
    MB64_MAT_ENTRY(HLight),
    MB64_MAT_ENTRY(Caution),
    MB64_MAT_ENTRY(RRBlocks),
    MB64_MAT_ENTRY(StuddedFloor),
    MB64_MAT_ENTRY(YellowBlock),
    MB64_MAT_ENTRY(TTCSide),
    MB64_MAT_ENTRY(TTCWall),
    MB64_MAT_ENTRY(FlowerTop),
    MB64_MAT_ENTRY(Lava),             /* 116 */
    MB64_MAT_ENTRY(VanillaLava),
    MB64_MAT_ENTRY(ServerAcid),
    MB64_MAT_ENTRY(BurningIce),
    MB64_MAT_ENTRY(Quicksand),
    MB64_MAT_ENTRY(Slowsand),
    MB64_MAT_ENTRY(Void),
    MB64_MAT_ENTRY(RHRMesh),          /* 123 */
    MB64_MAT_ENTRY(VPMesh),
    MB64_MAT_ENTRY(HMesh),
    MB64_MAT_ENTRY(BBHMesh),
    MB64_MAT_ENTRY(GratePink),
    MB64_MAT_ENTRY(TTCGrate),
    MB64_MAT_ENTRY(Ice),
    MB64_MAT_ENTRY(Crystal),
    MB64_MAT_ENTRY(Screen),
    MB64_MAT_ENTRY(RetroGround),      /* 132 */
    MB64_MAT_ENTRY(RetroBrick),
    MB64_MAT_ENTRY_NO_REVERT(RetroTreeTop),
    MB64_MAT_ENTRY(RetroTree),
    MB64_MAT_ENTRY(RetroBlock),
    MB64_MAT_ENTRY(RetroBGround),
    MB64_MAT_ENTRY(RetroBBrick),
    MB64_MAT_ENTRY(RetroBBlock),
    MB64_MAT_ENTRY(RetroWBrick),
    MB64_MAT_ENTRY(RetroLava),
    MB64_MAT_ENTRY(RetroUnderwater),
    MB64_MAT_ENTRY(MCDirt),           /* 143 */
    MB64_MAT_ENTRY(MCGrassTop),
    MB64_MAT_ENTRY(MCCobblestone),
    MB64_MAT_ENTRY(MCStone),
    MB64_MAT_ENTRY(MCOakLogTop),
    MB64_MAT_ENTRY(MCOakLogSide),
    MB64_MAT_ENTRY(MCOakLeaves),
    MB64_MAT_ENTRY(MCWoodPlanks),
    MB64_MAT_ENTRY(MCSand),
    MB64_MAT_ENTRY(MCBricks),
    MB64_MAT_ENTRY_NO_REVERT(MCLava),
    MB64_MAT_ENTRY_NO_REVERT(MCFlowingLava),
    MB64_MAT_ENTRY(MCGlass),
};

/* Select the fence material variant for a libmb64-resolved MB64 fence token.
 * CoopDx binds that token to imported actors/maker Gfx
 * symbols because libmb64 is a parser/mesh library and cannot link game assets. */
static struct Mb64MaterialDisplayLists mb64_fence_display_lists(u8 fence) {
    switch (fence) {
        case MB64_FENCE_WOOD2: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerWoodenFence, mat_revert_maker_MakerWoodenFence };
        case MB64_FENCE_DESERT: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDFence, mat_revert_maker_MakerDFence };
        case MB64_FENCE_BARBED: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBarbedWire, mat_revert_maker_MakerBarbedWire };
        case MB64_FENCE_RHR: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRHRFence, mat_revert_maker_MakerRHRFence };
        case MB64_FENCE_HMC: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerHFence, mat_revert_maker_MakerHFence };
        case MB64_FENCE_CASTLE: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerCFence, mat_revert_maker_MakerCFence };
        case MB64_FENCE_VIRTUAPLEX: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerVPFence, mat_revert_maker_MakerVPFence };
        case MB64_FENCE_BBH: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBBHFence, mat_revert_maker_MakerBBHFence };
        case MB64_FENCE_JRB: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerJRBFence, mat_revert_maker_MakerJRBFence };
        case MB64_FENCE_SNOW2: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowFence2, mat_revert_maker_MakerSnowFence2 };
        case MB64_FENCE_SNOW: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowFence, mat_revert_maker_MakerSnowFence };
        case MB64_FENCE_RETRO: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroFence, mat_revert_maker_MakerRetroFence };
        case MB64_FENCE_MC: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCFence, mat_revert_maker_MakerMCFence };
        default: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerFence, mat_revert_maker_MakerFence };
    }
}

/* Select the bars/mesh material variant for a libmb64-resolved MB64 bars token. */
static struct Mb64MaterialDisplayLists mb64_bars_display_lists(u8 bars, u8 top) {
    switch (bars) {
        case MB64_BAR_RHR:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTop, mat_revert_maker_MakerChainTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerRHRMesh, mat_revert_maker_MakerRHRMesh };
        case MB64_BAR_VP:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTop, mat_revert_maker_MakerChainTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerVPMesh, mat_revert_maker_MakerVPMesh };
        case MB64_BAR_HMC:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMCTop, mat_revert_maker_MakerHMCTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMesh, mat_revert_maker_MakerHMesh };
        case MB64_BAR_BBH:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMCTop, mat_revert_maker_MakerHMCTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerBBHMesh, mat_revert_maker_MakerBBHMesh };
        case MB64_BAR_LLL:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTopPink, mat_revert_maker_MakerChainTopPink }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerGratePink, mat_revert_maker_MakerGratePink };
        case MB64_BAR_TTC:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrateTop, mat_revert_maker_MakerTTCGrateTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrate, mat_revert_maker_MakerTTCGrate };
        case MB64_BAR_DESERT:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerDesertMeshTop, mat_revert_maker_MakerDesertMeshTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerDMesh, mat_revert_maker_MakerDMesh };
        case MB64_BAR_BOB:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerBOBBarsTop, mat_revert_maker_MakerBOBBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerBOBBars, mat_revert_maker_MakerBOBBars };
        case MB64_BAR_RETRO:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroMeshTop, mat_revert_maker_MakerRetroMeshTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroMesh, mat_revert_maker_MakerRetroMesh };
        case MB64_BAR_MC:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCIronBarsTop, mat_revert_maker_MakerMCIronBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCIronBars, mat_revert_maker_MakerMCIronBars };
        default:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerIronBarsTop, mat_revert_maker_MakerIronBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerIronBars, mat_revert_maker_MakerIronBars };
    }
}

/* Map a libmb64 render binding to the required CoopDx setup/revert GBI display
 * lists. Missing entries are invariant violations and abort the build. */
static struct Mb64MaterialDisplayLists mb64_material_display_lists(const mb64_render_binding_t *binding) {
    if (binding == NULL) {
        return (struct Mb64MaterialDisplayLists) { NULL, NULL };
    }
    switch (binding->kind) {
        case MB64_RENDER_BINDING_FENCE:
            return mb64_fence_display_lists(binding->token);
        case MB64_RENDER_BINDING_BARS:
            return mb64_bars_display_lists(binding->token, FALSE);
        case MB64_RENDER_BINDING_BARS_TOP:
            return mb64_bars_display_lists(binding->token, TRUE);
        case MB64_RENDER_BINDING_TTC_GRATE_TOP:
            return (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrateTop, mat_revert_maker_MakerTTCGrateTop };
        case MB64_RENDER_BINDING_MATERIAL:
            break;
        default:
            return (struct Mb64MaterialDisplayLists) { NULL, NULL };
    }
    if (binding->token < (u8)(sizeof(sMb64MaterialDisplayLists) / sizeof(sMb64MaterialDisplayLists[0]))) {
        return sMb64MaterialDisplayLists[binding->token];
    }
    return (struct Mb64MaterialDisplayLists) { NULL, NULL };
}

static struct Mb64MaterialDisplayLists mb64_top_side_display_lists(u8 material) {
    switch (material) {
        case MB64_MAT_GRASS: return MB64_MAT_PAIR(GrassSide);
        case MB64_MAT_SAND: return MB64_MAT_PAIR(SandSide);
        case MB64_MAT_SNOW: return MB64_MAT_PAIR(SnowSide);
        case MB64_MAT_TILES: return MB64_MAT_PAIR(TileEdge);
        case MB64_MAT_C_STONETOP: return MB64_MAT_PAIR(CastleHexRim);
        case MB64_MAT_HMC_GRASS: return MB64_MAT_PAIR(HGrassSide);
        case MB64_MAT_BBH_METAL:
        case MB64_MAT_BBH_STONE: return MB64_MAT_PAIR(BBHMetalSide);
        case MB64_MAT_JRB_TILETOP: return MB64_MAT_PAIR(JRBTileRim);
        case MB64_MAT_SNOW_TILES: return MB64_MAT_PAIR(SnowTileRim);
        case MB64_MAT_FLOWERS: return MB64_MAT_PAIR(FlowerEdge);
        case MB64_MAT_RETRO_TREETOP: return MB64_MAT_PAIR(RetroTreeSide);
        case MB64_MAT_MC_GRASS: return MB64_MAT_PAIR(MCGrassEdge);
        case MB64_MAT_LAVA_ROCKS: return MB64_MAT_PAIR(LavaRockEdge);
        case MB64_MAT_DARK_GRASS: return MB64_MAT_PAIR(DarkGrassSide);
        case MB64_MAT_CARTOON_GRASS: return MB64_MAT_PAIR(CartoonGrassSide);
        case MB64_MAT_ORANGE_GRASS: return MB64_MAT_PAIR(OrangeGrassSide);
        case MB64_MAT_RED_GRASS: return MB64_MAT_PAIR(RedGrassSide);
        case MB64_MAT_PURPLE_GRASS: return MB64_MAT_PAIR(PurpleGrassSide);
        default: return (struct Mb64MaterialDisplayLists) { NULL, NULL };
    }
}

/* Select water material for a libmb64-resolved MB64 water token. */
static Gfx *mb64_water_display_list(u8 water) {
    switch (water) {
        case MB64_WATER_GREEN: return mat_maker_MakerGreenWater;
        case MB64_WATER_RETRO: return mat_maker_MakerRetroWater;
        case MB64_WATER_MC: return mat_maker_MakerMCWater;
        default:
            return mat_maker_MakerWater;
    }
}

/* Track material display lists whose tile-size command must scroll each frame. */
static s32 mb64_register_animated_material(
        Gfx *setup, mb64_material_texture_animation_t animation) {
    if (setup == NULL || !animation.animated || animation.tile_size_cmd == 0) {
        return -1;
    }
    Gfx *cmd = &setup[animation.tile_size_cmd];
    if (((cmd->words.w0 >> 24) & 0xFF) != G_SETTILESIZE) {
        printf("[MB64_RENDER] animated material skipped: expected G_SETTILESIZE at cmd=%u, found=0x%02x\n",
               animation.tile_size_cmd, (unsigned int)((cmd->words.w0 >> 24) & 0xFF));
        return -1;
    }
    for (u32 i = 0; i < sMb64AnimatedMaterialCount; i++) {
        if (sMb64AnimatedMaterials[i].setup == setup) {
            return (s32)i;
        }
    }
    if (sMb64AnimatedMaterialCount >= (u32)(sizeof(sMb64AnimatedMaterials) / sizeof(sMb64AnimatedMaterials[0]))) {
        printf("[MB64_RENDER] WARNING: animated material registry full\n");
        return -1;
    }
    u32 setupCmdCount = 0;
    while (setupCmdCount < 64) {
        setupCmdCount++;
        if (((setup[setupCmdCount - 1].words.w0 >> 24) & 0xFF) == G_ENDDL) {
            break;
        }
    }
    if (setupCmdCount == 64 &&
        ((setup[setupCmdCount - 1].words.w0 >> 24) & 0xFF) != G_ENDDL) {
        printf("[MB64_RENDER] animated material skipped: setup has no end command\n");
        return -1;
    }
    struct Mb64AnimatedMaterial *entry =
        &sMb64AnimatedMaterials[sMb64AnimatedMaterialCount];
    memset(entry, 0, sizeof(*entry));
    entry->setup = setup;
    entry->setupCmdCount = setupCmdCount;
    entry->animation = animation;
    entry->baseS0 = (u16)((cmd->words.w0 >> 12) & 0x0FFF);
    entry->baseT0 = (u16)(cmd->words.w0 & 0x0FFF);
    entry->baseS1 = (u16)((cmd->words.w1 >> 12) & 0x0FFF);
    entry->baseT1 = (u16)(cmd->words.w1 & 0x0FFF);
    for (u8 frame = 0; frame < 2; frame++) {
        entry->frameSetup[frame] = (Gfx *)malloc(setupCmdCount * sizeof(Gfx));
        if (entry->frameSetup[frame] == NULL) {
            for (u8 allocated = 0; allocated < frame; allocated++) {
                free(entry->frameSetup[allocated]);
                entry->frameSetup[allocated] = NULL;
            }
            printf("[MB64_RENDER] animated material skipped: frame clone malloc failed\n");
            return -1;
        }
    }
    return (s32)sMb64AnimatedMaterialCount++;
}

static void mb64_register_animated_material_command(
        u8 renderLayer, Gfx *cmd, s32 materialIndex) {
    if (cmd == NULL || materialIndex < 0 || renderLayer >= MB64_RENDER_LAYER_COUNT ||
        sMb64Gfx[renderLayer] == NULL ||
        sMb64AnimatedMaterialCommandCount >= sMb64AnimatedMaterialCommandCapacity) {
        return;
    }
    struct Mb64AnimatedMaterialCommand *entry =
        &sMb64AnimatedMaterialCommands[sMb64AnimatedMaterialCommandCount++];
    entry->renderLayer = renderLayer;
    entry->materialIndex = (u8)materialIndex;
    entry->gfxIndex = (u32)(cmd - sMb64Gfx[renderLayer]);
}

/* Record gSPVertex commands so double-buffered frame vertices can be patched. */
static void mb64_register_vertex_command(u8 renderLayer, Gfx *cmd, Vtx *verts) {
    if (cmd == NULL || verts == NULL || renderLayer >= MB64_RENDER_LAYER_COUNT ||
        sMb64Gfx[renderLayer] == NULL || sMb64VertexCommandCount >= sMb64VertexCommandCapacity) {
        return;
    }
    struct Mb64VertexCommand *entry = &sMb64VertexCommands[sMb64VertexCommandCount++];
    entry->renderLayer = renderLayer;
    entry->gfxIndex = (u32)(cmd - sMb64Gfx[renderLayer]);
    entry->vtxOffset = (u32)(verts - sMb64Vtx);
}

static void fill_face_vtx(Vtx *v, const mb64_mesh_face_t *face,
                          const u8 color[3], u8 alpha, s16 uvSeed) {
    static const s16 tc[4][2] = {
        {0, 0}, {0, 32 << 5}, {32 << 5, 0}, {32 << 5, 32 << 5},
    };
    for (int i = 0; i < 4; i++) {
        v[i].v.ob[0] = (s16)((s32)face->v[i][0] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        v[i].v.ob[1] = (s16)((s32)face->v[i][1] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        v[i].v.ob[2] = (s16)((s32)face->v[i][2] * MB64_TILE_SCALE / MB64_TILE_SUBUNITS);
        v[i].v.flag  = 0;
        v[i].v.tc[0] = face->use_tc ? face->tc[i][0] : tc[i][0] + uvSeed;
        v[i].v.tc[1] = face->use_tc ? face->tc[i][1] : tc[i][1] + uvSeed;
        v[i].v.cn[0] = color[0];
        v[i].v.cn[1] = color[1];
        v[i].v.cn[2] = color[2];
        v[i].v.cn[3] = alpha;
    }
}

static u32 emit_face(u8 renderLayer, Gfx **dl, Vtx **vtx, const mb64_mesh_face_t *face,
                     const u8 color[3], u8 alpha, s16 uvSeed,
                     UNUSED mb64_material_texture_animation_t animation) {
    fill_face_vtx(*vtx, face, color, alpha, uvSeed);
    mb64_register_vertex_command(renderLayer, *dl, *vtx);
    gSPVertexNonGlobal((*dl)++, *vtx, 4, 0);
    if (face->vertex_count == 3) {
        gSP1Triangle((*dl)++, 0, 1, 2, 0);
    } else {
        gSP2Triangles((*dl)++, 0, 1, 2, 0, 1, 3, 2, 0);
    }
    *vtx += 4;
    return 1;
}

static u8 mb64_render_layer_for_binding(const mb64_render_binding_t *binding) {
    if (binding != NULL &&
        (binding->kind == MB64_RENDER_BINDING_WATER ||
         binding->render_class == MB64_RENDER_CLASS_TRANSPARENT)) {
        return MB64_RENDER_LAYER_TRANSPARENT;
    }
    return MB64_RENDER_LAYER_OPAQUE;
}

static void mb64_render_init_layer_display_list(struct Mb64RenderLayerBuildContext *layer,
                                                u8 pointTextureFilter) {
    gDPPipeSync(layer->dl++);
    if (pointTextureFilter) {
        gDPSetTextureFilter(layer->dl++, G_TF_POINT);
    }
    gSPClearGeometryMode(layer->dl++, G_LIGHTING | G_CULL_BACK);
    gSPSetGeometryMode(layer->dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gDPSetCombineMode(layer->dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(layer->dl++, 0, 0, 0, 0, FALSE);
}

static int mb64_render_mesh_begin(const mb64_mesh_info_t *info, void *user) {
    struct Mb64RenderBuildContext *ctx = (struct Mb64RenderBuildContext *) user;
    if (ctx == NULL || info == NULL) {
        return 0;
    }

    ctx->started = TRUE;
    sMb64DuplicateFaceCount = info->duplicate_face_count;
    const u32 emittedFaceCapacity = info->face_count + info->top_side_face_count;

    sMb64Vtx = (Vtx *) malloc(emittedFaceCapacity * 4 * sizeof(Vtx));
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        ctx->layers[layer].gfxCapacity = 64 + emittedFaceCapacity * 18 + 1;
        sMb64Gfx[layer] = (Gfx *) malloc(ctx->layers[layer].gfxCapacity * sizeof(Gfx));
    }
    sMb64AnimatedMaterialCommands = (struct Mb64AnimatedMaterialCommand *)
        malloc((emittedFaceCapacity + 1) * sizeof(struct Mb64AnimatedMaterialCommand));
    sMb64AnimatedMaterialCommandCapacity = emittedFaceCapacity + 1;
    sMb64VertexCommands = (struct Mb64VertexCommand *) malloc(emittedFaceCapacity * sizeof(struct Mb64VertexCommand));
    sMb64VertexCommandCapacity = emittedFaceCapacity;

    if (sMb64Vtx == NULL || sMb64Gfx[MB64_RENDER_LAYER_OPAQUE] == NULL ||
        sMb64Gfx[MB64_RENDER_LAYER_TRANSPARENT] == NULL ||
        sMb64AnimatedMaterialCommands == NULL ||
        sMb64VertexCommands == NULL) {
        printf("[MB64_RENDER] ERROR: malloc failed (faces=%u opaqueGfx=%u transparentGfx=%u)\n",
               info->face_count,
               ctx->layers[MB64_RENDER_LAYER_OPAQUE].gfxCapacity,
               ctx->layers[MB64_RENDER_LAYER_TRANSPARENT].gfxCapacity);
        return 0;
    }

    ctx->vtx = sMb64Vtx;
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        ctx->layers[layer].dl = sMb64Gfx[layer];
        ctx->layers[layer].emittedFaces = 0;
        ctx->layers[layer].cullBackEnabled = FALSE;
        ctx->layers[layer].waterStarted = FALSE;
        sMb64LayerFaceCount[layer] = 0;
        sMb64GfxCmdCount[layer] = 0;
        ctx->pointTextureFilter =
            mb64_texture_filter_for_level(ctx->lvl) == MB64_TEXTURE_FILTER_POINT;
        mb64_render_init_layer_display_list(&ctx->layers[layer], ctx->pointTextureFilter);
    }
    sMb64AnimatedMaterialCount = 0;
    sMb64AnimatedMaterialCommandCount = 0;
    sMb64AnimatedMaterialPrepareCount = 0;
    sMb64AnimatedMaterialWindowChanged = false;
    sMb64AnimatedMaterialPreviousS0 = 0;
    sMb64AnimatedMaterialPreviousT0 = 0;
    sMb64VertexCommandCount = 0;
    return 1;
}

static int mb64_render_emit_solid_face(struct Mb64RenderBuildContext *ctx,
                                       const mb64_mesh_face_t *face) {
    mb64_render_binding_t binding;
    if (!mb64_render_binding_for_face(ctx->lvl, face, &binding)) {
        printf("[MB64_RENDER] ERROR: libmb64 could not resolve render binding material=%u theme=%u\n",
               face->resolved_material, ctx->lvl->header.theme);
        return 0;
    }

    struct Mb64MaterialDisplayLists materialDls = mb64_material_display_lists(&binding);
    u8 cutoutMaterial = binding.render_class == MB64_RENDER_CLASS_CUTOUT ||
                        binding.render_class == MB64_RENDER_CLASS_CUTOUT_NOCULL;
    u8 transparentMaterial = binding.render_class == MB64_RENDER_CLASS_TRANSPARENT;
    const u8 renderLayer = mb64_render_layer_for_binding(&binding);
    struct Mb64RenderLayerBuildContext *layer = &ctx->layers[renderLayer];
    u8 wantsCullBack = binding.cull_backfaces;
    if (materialDls.setup == NULL) {
        printf("[MB64_RENDER] ERROR: missing material mapping kind=%u token=%u resolved=%u raw=%u theme=%u\n",
               binding.kind, binding.token, face->resolved_material, face->material, ctx->lvl->header.theme);
        return 0;
    }
    if (layer->waterStarted && !transparentMaterial) {
        printf("[MB64_RENDER] ERROR: libmb64 emitted solid render face after water faces\n");
        return 0;
    }

    const s32 animatedMaterialIndex =
        mb64_register_animated_material(materialDls.setup, binding.animation);
    s16 uvSeed = (s16)(((face->v[0][0] * 17 + face->v[0][1] * 5 +
                          face->v[0][2] * 11 + face->resolved_material * 23) & 0x1F) << 5);
    if (cutoutMaterial) {
        gDPPipeSync(layer->dl++);
        gDPSetRenderMode(layer->dl++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
    } else if (transparentMaterial) {
        gDPPipeSync(layer->dl++);
        gDPSetRenderMode(layer->dl++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
    }
    if (wantsCullBack != layer->cullBackEnabled) {
        if (wantsCullBack) {
            gSPSetGeometryMode(layer->dl++, G_CULL_BACK);
        } else {
            gSPClearGeometryMode(layer->dl++, G_CULL_BACK);
        }
        layer->cullBackEnabled = wantsCullBack;
    }
    Gfx *materialCommand = layer->dl;
    gSPDisplayList(layer->dl++, materialDls.setup);
    mb64_register_animated_material_command(
        renderLayer, materialCommand, animatedMaterialIndex);
    layer->emittedFaces += emit_face(renderLayer, &layer->dl, &ctx->vtx, face,
                                     sTextureShadeBase, 255, uvSeed, binding.animation);
    if (materialDls.revert != NULL) {
        gSPDisplayList(layer->dl++, materialDls.revert);
    }
    if (cutoutMaterial || transparentMaterial) {
        gDPPipeSync(layer->dl++);
        gDPSetRenderMode(layer->dl++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
    }
    if (face->top_side_material != UINT8_MAX) {
        const struct Mb64MaterialDisplayLists topSide =
            mb64_top_side_display_lists(face->top_side_material);
        if (topSide.setup == NULL) {
            printf("[MB64_RENDER] ERROR: missing top-side material=%u\n",
                   face->top_side_material);
            return 0;
        }
        gDPPipeSync(layer->dl++);
        /* Match MB64's MAT_DECAL pass: the side-rim textures are cutouts whose
         * transparent texels must reveal the authored wall material below.
         * OPA_DECAL ignores that coverage and paints the transparent palette
         * region across the whole wall (for grass, as a dark-green panel). */
        gDPSetRenderMode(layer->dl++, MB64_RM_TEX_EDGE_DECAL(1), MB64_RM_TEX_EDGE_DECAL(2));
        gSPDisplayList(layer->dl++, topSide.setup);
        mb64_mesh_face_t topSideFace = *face;
        memcpy(topSideFace.tc, face->top_side_tc, sizeof(topSideFace.tc));
        topSideFace.use_tc = 1;
        layer->emittedFaces += emit_face(renderLayer, &layer->dl, &ctx->vtx, &topSideFace,
                                         sTextureShadeBase, 255, 0,
                                         (mb64_material_texture_animation_t) { 0 });
        if (topSide.revert != NULL) {
            gSPDisplayList(layer->dl++, topSide.revert);
        }
        gDPPipeSync(layer->dl++);
        gDPSetRenderMode(layer->dl++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
    }
    return 1;
}

static int mb64_render_begin_water(struct Mb64RenderBuildContext *ctx,
                                   const mb64_mesh_face_t *face) {
    struct Mb64RenderLayerBuildContext *layer = &ctx->layers[MB64_RENDER_LAYER_TRANSPARENT];
    mb64_render_binding_t binding;
    if (!mb64_render_binding_for_face(ctx->lvl, face, &binding)) {
        printf("[MB64_RENDER] ERROR: libmb64 could not resolve water binding theme=%u\n",
               ctx->lvl->header.theme);
        return 0;
    }
    Gfx *waterDl = mb64_water_display_list(binding.token);
    if (waterDl == NULL) {
        printf("[MB64_RENDER] ERROR: missing water material mapping theme=%u water=%u\n",
               ctx->lvl->header.theme, binding.token);
        return 0;
    }

    mb64_water_vertex_color(ctx->lvl, 0, ctx->waterColor);
    ctx->waterAnimation = binding.animation;
    const s32 animatedMaterialIndex =
        mb64_register_animated_material(waterDl, ctx->waterAnimation);
    sMb64WaterVtxOffset = (u32)(ctx->vtx - sMb64Vtx);
    gDPPipeSync(layer->dl++);
    gDPSetRenderMode(layer->dl++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
    Gfx *materialCommand = layer->dl;
    gSPDisplayList(layer->dl++, waterDl);
    mb64_register_animated_material_command(
        MB64_RENDER_LAYER_TRANSPARENT, materialCommand, animatedMaterialIndex);
    layer->waterStarted = TRUE;
    return 1;
}

static int mb64_render_emit_water_face(struct Mb64RenderBuildContext *ctx,
                                       const mb64_mesh_face_t *face) {
    struct Mb64RenderLayerBuildContext *layer = &ctx->layers[MB64_RENDER_LAYER_TRANSPARENT];
    if (!layer->waterStarted && !mb64_render_begin_water(ctx, face)) {
        return 0;
    }

    s16 uvSeed = (s16)(((face->v[0][0] * 13 + face->v[0][2] * 19) & 0x1F) << 5);
    layer->emittedFaces += emit_face(MB64_RENDER_LAYER_TRANSPARENT, &layer->dl, &ctx->vtx, face,
                                     ctx->waterColor, ctx->waterColor[3],
                                     uvSeed, ctx->waterAnimation);
    sMb64WaterVtxCount = (u32)((ctx->vtx - sMb64Vtx) - sMb64WaterVtxOffset);
    return 1;
}

static int mb64_render_mesh_face(const mb64_mesh_face_t *face, void *user) {
    struct Mb64RenderBuildContext *ctx = (struct Mb64RenderBuildContext *) user;
    if (ctx == NULL || face == NULL) {
        return 0;
    }
    if (sMb64E2eAnimatedOnly &&
        !mb64_texture_animation_for_material(face->resolved_material).animated) {
        return 1;
    }
    if (face->is_water) {
        return mb64_render_emit_water_face(ctx, face);
    }
    return mb64_render_emit_solid_face(ctx, face);
}

static void mb64_render_finish_layer_display_list(struct Mb64RenderLayerBuildContext *layer,
                                                  u8 pointTextureFilter) {
    gDPPipeSync(layer->dl++);
    if (pointTextureFilter) {
        gDPSetTextureFilter(layer->dl++, G_TF_BILERP);
    }
    gSPClearGeometryMode(layer->dl++, G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH | G_FOG);
    gSPSetGeometryMode(layer->dl++, G_SHADE | G_SHADING_SMOOTH | G_CULL_BACK | G_LIGHTING | G_ZBUFFER);
    gDPSetCombineMode(layer->dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(layer->dl++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetEnvColor(layer->dl++, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetPrimColor(layer->dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gSPEndDisplayList(layer->dl++);
}

static int mb64_render_mesh_end(const mb64_mesh_info_t *info, void *user) {
    struct Mb64RenderBuildContext *ctx = (struct Mb64RenderBuildContext *) user;
    if (ctx == NULL || info == NULL) {
        return 0;
    }

    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        mb64_render_finish_layer_display_list(&ctx->layers[layer], ctx->pointTextureFilter);
        sMb64GfxCmdCount[layer] = (u32)(ctx->layers[layer].dl - sMb64Gfx[layer]);
        sMb64LayerFaceCount[layer] = ctx->layers[layer].emittedFaces;
    }
    sMb64VtxCount = (u32)(ctx->vtx - sMb64Vtx);

    for (int i = 0; i < 2; i++) {
        sMb64FrameVtx[i] = (Vtx *) malloc(sMb64VtxCount * sizeof(Vtx));
        if (sMb64FrameVtx[i] == NULL) {
            printf("[MB64_RENDER] ERROR: frame vertex buffer malloc failed (vtx=%u)\n",
                   sMb64VtxCount);
            return 0;
        }
        for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
            sMb64FrameGfx[layer][i] = (Gfx *) malloc(sMb64GfxCmdCount[layer] * sizeof(Gfx));
            if (sMb64FrameGfx[layer][i] == NULL) {
                printf("[MB64_RENDER] ERROR: frame gfx buffer malloc failed (layer=%u gfx=%u)\n",
                       layer, sMb64GfxCmdCount[layer]);
                return 0;
            }
        }
    }

    gMb64RenderReady = 1;
    printf("[MB64_RENDER] built display lists: solid_tiles=%u water_tiles=%u faces=%u opaque_faces=%u transparent_faces=%u duplicate_faces=%u opaque_gfx=%u/%u transparent_gfx=%u/%u vtx=%u animated_materials=%u animated_material_commands=%u vertex_cmds=%u\n",
           info->solid_tile_count, info->water_tile_count, info->face_count,
           sMb64LayerFaceCount[MB64_RENDER_LAYER_OPAQUE],
           sMb64LayerFaceCount[MB64_RENDER_LAYER_TRANSPARENT],
           sMb64DuplicateFaceCount,
           sMb64GfxCmdCount[MB64_RENDER_LAYER_OPAQUE], ctx->layers[MB64_RENDER_LAYER_OPAQUE].gfxCapacity,
           sMb64GfxCmdCount[MB64_RENDER_LAYER_TRANSPARENT], ctx->layers[MB64_RENDER_LAYER_TRANSPARENT].gfxCapacity,
           sMb64VtxCount,
           sMb64AnimatedMaterialCount, sMb64AnimatedMaterialCommandCount,
           sMb64VertexCommandCount);
    return 1;
}

/* ── Build ────────────────────────────────────────────────────────────── */

void mb64_render_build(const mb64_level_t *lvl) {
    mb64_render_free();

    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        printf("[MB64_RENDER] build skipped: no tile data\n");
        return;
    }

    struct Mb64RenderBuildContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.lvl = lvl;
    const mb64_mesh_visitor_t visitor = {
        mb64_render_mesh_begin,
        mb64_render_mesh_face,
        mb64_render_mesh_end,
    };

    if (!mb64_visit_render_mesh(lvl, &visitor, &ctx)) {
        if (!ctx.started) {
            printf("[MB64_RENDER] build skipped: libmb64 produced no render mesh\n");
        }
        mb64_render_free();
        return;
    }
}

/* ── Free ─────────────────────────────────────────────────────────────── */

void mb64_render_free(void) {
    if (sMb64Injected) {
        for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
            if (sMb64GeoNodes[layer].fnNode.node.parent != NULL) {
                geo_remove_child(&sMb64GeoNodes[layer].fnNode.node);
                sMb64GeoNodes[layer].fnNode.node.parent = NULL;
                sMb64GeoNodes[layer].fnNode.node.prev = NULL;
                sMb64GeoNodes[layer].fnNode.node.next = NULL;
            }
        }
    }
    sMb64Injected = 0;
    sMb64NeedsInject = 0;

    if (sMb64Vtx) { free(sMb64Vtx); sMb64Vtx = NULL; }
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        if (sMb64Gfx[layer]) { free(sMb64Gfx[layer]); sMb64Gfx[layer] = NULL; }
    }
    for (int i = 0; i < 2; i++) {
        if (sMb64FrameVtx[i]) { free(sMb64FrameVtx[i]); sMb64FrameVtx[i] = NULL; }
        for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
            if (sMb64FrameGfx[layer][i]) {
                free(sMb64FrameGfx[layer][i]);
                sMb64FrameGfx[layer][i] = NULL;
            }
        }
    }
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        sMb64GfxCmdCount[layer] = 0;
        sMb64LayerFaceCount[layer] = 0;
        sMb64PreparedFrameGfx[layer] = NULL;
    }
    sMb64VtxCount = 0;
    for (u32 material = 0; material < sMb64AnimatedMaterialCount; material++) {
        for (u8 frame = 0; frame < 2; frame++) {
            if (sMb64AnimatedMaterials[material].frameSetup[frame] != NULL) {
                free(sMb64AnimatedMaterials[material].frameSetup[frame]);
                sMb64AnimatedMaterials[material].frameSetup[frame] = NULL;
            }
        }
    }
    if (sMb64AnimatedMaterialCommands) {
        free(sMb64AnimatedMaterialCommands);
        sMb64AnimatedMaterialCommands = NULL;
    }
    if (sMb64VertexCommands) { free(sMb64VertexCommands); sMb64VertexCommands = NULL; }
    sMb64WaterVtxOffset = 0;
    sMb64WaterVtxCount = 0;
    sMb64DuplicateFaceCount = 0;
    sMb64AnimatedMaterialCount = 0;
    sMb64AnimatedMaterialPrepareCount = 0;
    sMb64AnimatedMaterialWindowChanged = false;
    sMb64AnimatedMaterialPreviousS0 = 0;
    sMb64AnimatedMaterialPreviousT0 = 0;
    sMb64AnimatedMaterialCommandCount = 0;
    sMb64AnimatedMaterialCommandCapacity = 0;
    sMb64VertexCommandCount = 0;
    sMb64VertexCommandCapacity = 0;
    sMb64PreparedFrameValid = false;
    sMb64PreparedFrameTimer = 0;
    sMb64PreparedFrameVtx = NULL;
    gMb64RenderReady = 0;
}

/* ── Level-init hook ──────────────────────────────────────────────────── */

void mb64_render_on_level_init(void) {
    if (sMb64Injected) {
        bool linked = true;
        for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
            if (sMb64LayerFaceCount[layer] > 0 &&
                !mb64_render_geo_node_linked_to_current_camera(&sMb64GeoNodes[layer])) {
                linked = false;
            }
        }
        if (linked) {
            sMb64NeedsInject = 0;
            return;
        }
    }

    sMb64Injected    = 0;
    sMb64NeedsInject = 1;
}

/* ── Geo tree traversal helper ────────────────────────────────────────── */

static struct GraphNode *find_node_by_type(struct GraphNode *node, u16 type,
                                            int depth) {
    if (node == NULL || depth > 32) { return NULL; }
    if (node->type == type)         { return node; }

    /* Traverse children (circular doubly-linked list). */
    if (node->children != NULL) {
        struct GraphNode *c = node->children;
        do {
            struct GraphNode *found = find_node_by_type(c, type, depth + 1);
            if (found) { return found; }
            c = c->next;
        } while (c != node->children);
    }
    return NULL;
}

static int mb64_render_geo_node_linked_to_current_camera(struct GraphNodeGenerated *node) {
    if (gCurrentArea == NULL || gCurrentArea->root == NULL) {
        return FALSE;
    }

    struct GraphNode *camera =
        find_node_by_type(&gCurrentArea->root->node,
                          GRAPH_NODE_TYPE_CAMERA, 0);
    if (camera == NULL || camera->children == NULL) {
        return FALSE;
    }

    struct GraphNode *child = camera->children;
    do {
        if (node != NULL && child == &node->fnNode.node) {
            return TRUE;
        }
        child = child->next;
    } while (child != camera->children);

    return FALSE;
}

/* ── Geo node injection ───────────────────────────────────────────────── */

void mb64_render_inject_geo(void) {
    if (!sMb64NeedsInject)       { return; }
    if (!gMb64RenderReady)       { return; }
    if (gCurrentArea == NULL)    { return; }
    if (sMb64Injected)           { return; }

    struct GraphNode *camera =
        find_node_by_type(&gCurrentArea->root->node,
                          GRAPH_NODE_TYPE_CAMERA, 0);
    if (camera == NULL) {
        printf("[MB64_RENDER] WARNING: no camera node found in area\n");
        return;
    }

    u8 injectedCount = 0;
    for (u8 layer = 0; layer < MB64_RENDER_LAYER_COUNT; layer++) {
        if (sMb64LayerFaceCount[layer] == 0) {
            continue;
        }
        init_scene_graph_node_links(&sMb64GeoNodes[layer].fnNode.node,
                                    GRAPH_NODE_TYPE_GENERATED_LIST);
        sMb64GeoNodes[layer].fnNode.func = geo_mb64_main;
        sMb64GeoNodes[layer].fnNode.node.flags =
            GRAPH_RENDER_ACTIVE | (sMb64RenderLayerIds[layer] << 8);
        sMb64GeoNodes[layer].parameter = layer;
        geo_add_child(camera, &sMb64GeoNodes[layer].fnNode.node);
        injectedCount++;
    }

    sMb64Injected    = injectedCount > 0;
    sMb64NeedsInject = injectedCount == 0;
    printf("[MB64_RENDER] geo nodes injected under camera: %u\n", injectedCount);
    fflush(stdout);
}
