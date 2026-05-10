/**
 * mb64_render.c — Scenario 11: 3-D geometry rendering for mb64 level tiles.
 *
 * Coordinate mapping
 * ------------------
 *  MB64 grid position (tx, ty, tz) in [0, 63] maps to SM64 world-space:
 *    world_x = (tx - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *    world_y =  ty                     * MB64_TILE_SCALE  (y=0 → ground)
 *    world_z = (tz - MB64_GRID_CENTRE) * MB64_TILE_SCALE
 *  This centres the level horizontally at the SM64 world origin.
 *
 * Rendering pipeline
 * ------------------
 *  mb64_render_build() allocates two heap buffers:
 *    sMb64Vtx[solid_tiles * 8]  — one box = 8 vertices (floats, vertex-colour)
 *    sMb64Gfx[...]              — GBI display list: clear lighting, set combine
 *                                 mode, then for each tile: gSPVertex + 6×gSP2Triangles
 *
 *  mb64_render_inject_geo() attaches a static GraphNodeGenerated to the
 *  GraphNodeMasterList found in gCurrentArea's geo tree.  geo_mb64_main()
 *  returns sMb64Gfx each frame; geo_process_master_list_sub() loads the
 *  saved camera matrix before executing it, so world-space vertices project
 *  correctly through the perspective pipeline.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include <ultra64.h>
#include "sm64.h"

#include "engine/graph_node.h"
#include "rendering_graph_node.h"
#include "area.h"
#include "mb64_render.h"
#include "mb64_integration.h"
#include "debug_hud.h"
#include "game_init.h"

/* ── Coordinate constants ─────────────────────────────────────────────── */
#define MB64_TILE_SCALE  150     /* SM64 units per MB64 grid step         */
#define MB64_TILE_HALF   75      /* half-width of each box                */
#define MB64_GRID_CENTRE 32      /* MB64 grid mid-point (maps to x/z = 0) */
#define MB64_GRID_SIZE   64
#define MB64_TILE_CULL   21
#define MB64_TILE_WATER  26

/* ── Material colour tables (16 entries, RGB) ─────────────────────────── */
static const u8 sDefaultMatColors[16][3] = {
    {160,  90,  30},  /* 0  dirt / default     */
    { 60, 160,  40},  /* 1  grass              */
    {140, 130, 120},  /* 2  stone              */
    { 80, 180, 220},  /* 3  water / ice        */
    {200, 140,  60},  /* 4  sand               */
    {220,  70,  70},  /* 5  lava / fire        */
    {240, 210, 100},  /* 6  metal / gold       */
    {220, 220, 220},  /* 7  marble / white     */
    {100,  60, 140},  /* 8  shadow / dark      */
    { 40, 100, 200},  /* 9  deep water         */
    {140, 180,  80},  /* 10 leaf / plant       */
    {180,  60,  30},  /* 11 brick              */
    {240, 240, 240},  /* 12 snow               */
    {120,  80,  40},  /* 13 wood               */
    {200, 200,  60},  /* 14 electric           */
    {100, 180, 140},  /* 15 crystal / teal     */
};

static const u8 sDesertMatColors[16][3] = {
    {213, 170,  94},  /* 0  sand / packed dirt  */
    {178, 108,  49},  /* 1  desert bricks       */
    {134, 119,  91},  /* 2  desert stone        */
    {224, 186, 109},  /* 3  desert tiling       */
    {158, 129,  83},  /* 4  sandstone block     */
    {154, 100,  45},  /* 5  slow quicksand      */
    {202, 151,  71},  /* 6  plating / trim      */
    {135, 124,  59},  /* 7  dry scrub           */
    {219,  74,  33},  /* 8  lava                */
    {116,  78,  38},  /* 9  quicksand           */
    {165, 137,  70},  /* 10 cactus / dry plant  */
    {179, 102,  48},  /* 11 brick fallback      */
    {221, 208, 166},  /* 12 pale stone          */
    {117,  83,  51},  /* 13 wood                */
    {232, 198,  91},  /* 14 gold/electric       */
    {112, 157, 145},  /* 15 oasis accent        */
};

/* ── Static geometry buffers (heap-allocated by mb64_render_build) ────── */
static Vtx  *sMb64Vtx   = NULL;
static Gfx  *sMb64Gfx   = NULL;
int          gMb64RenderReady = 0;
static u8    sMb64RenderGrid[MB64_GRID_SIZE][MB64_GRID_SIZE][MB64_GRID_SIZE];
static Vtx  *sMb64WaterVtx = NULL;
static u32   sMb64WaterVtxCount = 0;

/* ── Geo node (static; re-used across level changes) ─────────────────── */
static struct GraphNodeGenerated sMb64GeoNode;
static int  sMb64NeedsInject = 0;  /* set by mb64_render_on_level_init()  */
static int  sMb64Injected    = 0;  /* 1 once node is in current area tree */

/* ── Geo callback ─────────────────────────────────────────────────────── */

Gfx *geo_mb64_main(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtxf) {
    if (callContext != GEO_CONTEXT_RENDER) { return NULL; }
    if (!gMb64RenderReady)               { return NULL; }

    if (sMb64WaterVtx != NULL) {
        for (u32 i = 0; i < sMb64WaterVtxCount; i++) {
            s16 phase = (s16)((gGlobalTimer + i * 3) & 0x1F);
            s16 wave = phase < 16 ? phase : 31 - phase;
            sMb64WaterVtx[i].v.cn[0] = (u8)(54 + wave);
            sMb64WaterVtx[i].v.cn[1] = (u8)(132 + wave * 2);
            sMb64WaterVtx[i].v.cn[2] = (u8)(128 + wave * 2);
            sMb64WaterVtx[i].v.cn[3] = (u8)(136 + wave);
        }
    }

    /* Route to LAYER_OPAQUE so geo_append_display_list queues correctly. */
    node->flags = (node->flags & 0xFF) | (LAYER_OPAQUE << 8);
    return sMb64Gfx;
}

/* ── Vertex helpers ───────────────────────────────────────────────────── */

static const u8 *mb64_material_color(const mb64_level_t *lvl, u8 mat) {
    mat &= 0xF;
    if (lvl != NULL && lvl->header.theme == 1) {
        return sDesertMatColors[mat];
    }
    return sDefaultMatColors[mat];
}

static int mb64_is_render_solid(const mb64_tile_t *t) {
    return t != NULL && t->type != 0 &&
           t->type != MB64_TILE_CULL && t->type != MB64_TILE_WATER;
}

static int mb64_is_water(const mb64_tile_t *t) {
    return t != NULL && (t->type == MB64_TILE_WATER || t->waterlogged);
}

static int render_solid_at(int x, int y, int z) {
    if (x < 0 || y < 0 || z < 0 ||
        x >= MB64_GRID_SIZE || y >= MB64_GRID_SIZE || z >= MB64_GRID_SIZE) {
        return 0;
    }
    return sMb64RenderGrid[z][y][x] != 0;
}

static void shade_color(const u8 *base, int delta, u8 out[3]) {
    for (int i = 0; i < 3; i++) {
        int v = (int)base[i] + delta;
        if (v < 0) { v = 0; }
        if (v > 255) { v = 255; }
        out[i] = (u8)v;
    }
}

static void fill_face_vtx(Vtx *v, const float p[4][3],
                          const u8 color[3], u8 alpha, s16 uvSeed) {
    static const s16 tc[4][2] = {
        {0, 0}, {0, 32 << 5}, {32 << 5, 0}, {32 << 5, 32 << 5},
    };
    for (int i = 0; i < 4; i++) {
        v[i].v.ob[0] = (s16)p[i][0];
        v[i].v.ob[1] = (s16)p[i][1];
        v[i].v.ob[2] = (s16)p[i][2];
        v[i].v.flag  = 0;
        v[i].v.tc[0] = tc[i][0] + uvSeed;
        v[i].v.tc[1] = tc[i][1] + uvSeed;
        v[i].v.cn[0] = color[0];
        v[i].v.cn[1] = color[1];
        v[i].v.cn[2] = color[2];
        v[i].v.cn[3] = alpha;
    }
}

static void tile_bounds(const mb64_tile_t *t, float *x0, float *x1,
                        float *y0, float *y1, float *z0, float *z1) {
    float cx = (float)(t->x - MB64_GRID_CENTRE) * MB64_TILE_SCALE;
    float cy = (float)t->y * MB64_TILE_SCALE + MB64_TILE_HALF;
    float cz = (float)(t->z - MB64_GRID_CENTRE) * MB64_TILE_SCALE;
    *x0 = cx - MB64_TILE_HALF; *x1 = cx + MB64_TILE_HALF;
    *y0 = cy - MB64_TILE_HALF; *y1 = cy + MB64_TILE_HALF;
    *z0 = cz - MB64_TILE_HALF; *z1 = cz + MB64_TILE_HALF;
}

static u32 emit_face(Gfx **dl, Vtx **vtx, const float p[4][3],
                     const u8 color[3], u8 alpha, s16 uvSeed) {
    fill_face_vtx(*vtx, p, color, alpha, uvSeed);
    gSPVertex((*dl)++, *vtx, 4, 0);
    gSP2Triangles((*dl)++, 0, 1, 2, 0, 1, 3, 2, 0);
    *vtx += 4;
    return 1;
}

/* ── Build ────────────────────────────────────────────────────────────── */

void mb64_render_build(const mb64_level_t *lvl) {
    mb64_render_free();

    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        printf("[MB64_RENDER] build skipped: no tile data\n");
        return;
    }

    memset(sMb64RenderGrid, 0, sizeof(sMb64RenderGrid));

    /* Count visible faces. MB64 water is not solid geometry; render it as
     * translucent surface quads so it stops looking like opaque blocks. */
    u32 solid = 0;
    u32 water = 0;
    u32 faces = 0;
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) {
            continue;
        }
        if (mb64_is_render_solid(t)) {
            sMb64RenderGrid[t->z][t->y][t->x] = 1;
            solid++;
        } else if (mb64_is_water(t)) {
            water++;
        }
    }

    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_is_render_solid(t)) { continue; }
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) {
            continue;
        }
        int tx = t->x, ty = t->y, tz = t->z;
        if (!render_solid_at(tx, ty + 1, tz)) { faces++; }
        if (!render_solid_at(tx, ty - 1, tz)) { faces++; }
        if (!render_solid_at(tx - 1, ty, tz)) { faces++; }
        if (!render_solid_at(tx + 1, ty, tz)) { faces++; }
        if (!render_solid_at(tx, ty, tz - 1)) { faces++; }
        if (!render_solid_at(tx, ty, tz + 1)) { faces++; }
    }

    if (water > 0) {
        faces += water;
    }
    if (solid == 0) {
        printf("[MB64_RENDER] build skipped: all tiles are type 0\n");
        return;
    }

    /* One quad owns four verts; one draw pair emits two triangles. */
    sMb64Vtx = (Vtx *) malloc(faces * 4 * sizeof(Vtx));
    u32 gfxCount = 8 + faces * 2 + 1;
    sMb64Gfx = (Gfx *) malloc(gfxCount * sizeof(Gfx));

    if (sMb64Vtx == NULL || sMb64Gfx == NULL) {
        printf("[MB64_RENDER] ERROR: malloc failed (faces=%u gfxCount=%u)\n",
               faces, gfxCount);
        mb64_render_free();
        return;
    }

    /* Build GBI display list. */
    Gfx *dl = sMb64Gfx;
    Vtx *vtx = sMb64Vtx;
    u32 emittedFaces = 0;

    /* Setup: disable lighting, enable smooth vertex shading. */
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_CULL_BACK);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(dl++, 0, 0, 0, 0, FALSE);

    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (!mb64_is_render_solid(t)) { continue; }
        if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) {
            continue;
        }

        float x0, x1, y0, y1, z0, z1;
        tile_bounds(t, &x0, &x1, &y0, &y1, &z0, &z1);

        const u8 *base = mb64_material_color(lvl, t->mat);
        u8 top[3], bottom[3], sideA[3], sideB[3];
        shade_color(base, 28, top);
        shade_color(base, -50, bottom);
        shade_color(base, -12, sideA);
        shade_color(base, -30, sideB);
        s16 uvSeed = (s16)(((t->x * 17 + t->y * 5 + t->z * 11 + t->mat * 23) & 0x1F) << 5);
        int tx = t->x, ty = t->y, tz = t->z;

        if (!render_solid_at(tx, ty + 1, tz)) {
            float p[4][3] = {{x0,y1,z1},{x0,y1,z0},{x1,y1,z1},{x1,y1,z0}};
            emittedFaces += emit_face(&dl, &vtx, p, top, 255, uvSeed);
        }
        if (!render_solid_at(tx, ty - 1, tz)) {
            float p[4][3] = {{x0,y0,z0},{x0,y0,z1},{x1,y0,z0},{x1,y0,z1}};
            emittedFaces += emit_face(&dl, &vtx, p, bottom, 255, uvSeed);
        }
        if (!render_solid_at(tx - 1, ty, tz)) {
            float p[4][3] = {{x0,y1,z0},{x0,y0,z0},{x0,y1,z1},{x0,y0,z1}};
            emittedFaces += emit_face(&dl, &vtx, p, sideA, 255, uvSeed);
        }
        if (!render_solid_at(tx + 1, ty, tz)) {
            float p[4][3] = {{x1,y1,z1},{x1,y0,z1},{x1,y1,z0},{x1,y0,z0}};
            emittedFaces += emit_face(&dl, &vtx, p, sideA, 255, uvSeed);
        }
        if (!render_solid_at(tx, ty, tz - 1)) {
            float p[4][3] = {{x1,y1,z0},{x1,y0,z0},{x0,y1,z0},{x0,y0,z0}};
            emittedFaces += emit_face(&dl, &vtx, p, sideB, 255, uvSeed);
        }
        if (!render_solid_at(tx, ty, tz + 1)) {
            float p[4][3] = {{x0,y1,z1},{x0,y0,z1},{x1,y1,z1},{x1,y0,z1}};
            emittedFaces += emit_face(&dl, &vtx, p, sideB, 255, uvSeed);
        }
    }

    if (water > 0) {
        u8 waterColor[3] = {74, 148, 132};
        sMb64WaterVtx = vtx;
        gDPPipeSync(dl++);
        gDPSetRenderMode(dl++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        for (u32 i = 0; i < lvl->header.tile_count; i++) {
            const mb64_tile_t *t = &lvl->tiles[i];
            if (!mb64_is_water(t)) { continue; }
            if (t->x >= MB64_GRID_SIZE || t->y >= MB64_GRID_SIZE || t->z >= MB64_GRID_SIZE) {
                continue;
            }
            float x0, x1, y0, y1, z0, z1;
            tile_bounds(t, &x0, &x1, &y0, &y1, &z0, &z1);
            float waterY = y0 + (MB64_TILE_SCALE * 0.875f);
            float p[4][3] = {{x0,waterY,z1},{x0,waterY,z0},{x1,waterY,z1},{x1,waterY,z0}};
            s16 uvSeed = (s16)(((t->x * 13 + t->z * 19) & 0x1F) << 5);
            emittedFaces += emit_face(&dl, &vtx, p, waterColor, 160, uvSeed);
        }
        sMb64WaterVtxCount = (u32)(vtx - sMb64WaterVtx);
    }
    gSPEndDisplayList(dl++);

    gMb64RenderReady = 1;
    printf("[MB64_RENDER] built display list: solid_tiles=%u water_tiles=%u faces=%u emitted_faces=%u gfx_cmds=%u\n",
           solid, water, faces, emittedFaces, gfxCount);
    fflush(stdout);
}

/* ── Free ─────────────────────────────────────────────────────────────── */

void mb64_render_free(void) {
    if (sMb64Vtx) { free(sMb64Vtx); sMb64Vtx = NULL; }
    if (sMb64Gfx) { free(sMb64Gfx); sMb64Gfx = NULL; }
    sMb64WaterVtx = NULL;
    sMb64WaterVtxCount = 0;
    gMb64RenderReady = 0;
    sMb64Injected    = 0;
}

/* ── Level-init hook ──────────────────────────────────────────────────── */

void mb64_render_on_level_init(void) {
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

    /* Initialise (or re-initialise) the static geo node. */
    init_scene_graph_node_links(&sMb64GeoNode.fnNode.node,
                                 GRAPH_NODE_TYPE_GENERATED_LIST);
    sMb64GeoNode.fnNode.func     = geo_mb64_main;
    sMb64GeoNode.fnNode.node.flags =
        GRAPH_RENDER_ACTIVE | (LAYER_OPAQUE << 8);
    sMb64GeoNode.parameter       = 0;

    geo_add_child(camera, &sMb64GeoNode.fnNode.node);

    sMb64Injected    = 1;
    sMb64NeedsInject = 0;
    printf("[MB64_RENDER] geo node injected under camera\n");
    fflush(stdout);
}
