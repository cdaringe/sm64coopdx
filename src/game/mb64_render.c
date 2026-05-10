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

/* ── Coordinate constants ─────────────────────────────────────────────── */
#define MB64_TILE_SCALE  150     /* SM64 units per MB64 grid step         */
#define MB64_TILE_HALF   75      /* half-width of each box                */
#define MB64_GRID_CENTRE 32      /* MB64 grid mid-point (maps to x/z = 0) */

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

/* ── Geo node (static; re-used across level changes) ─────────────────── */
static struct GraphNodeGenerated sMb64GeoNode;
static int  sMb64NeedsInject = 0;  /* set by mb64_render_on_level_init()  */
static int  sMb64Injected    = 0;  /* 1 once node is in current area tree */

/* ── Geo callback ─────────────────────────────────────────────────────── */

Gfx *geo_mb64_main(s32 callContext, struct GraphNode *node, UNUSED Mat4 mtxf) {
    if (callContext != GEO_CONTEXT_RENDER) { return NULL; }
    if (!gMb64RenderReady)               { return NULL; }
    /* Route to LAYER_OPAQUE so geo_append_display_list queues correctly. */
    node->flags = (node->flags & 0xFF) | (LAYER_OPAQUE << 8);
    return sMb64Gfx;
}

/* ── Vertex helpers ───────────────────────────────────────────────────── */

static void fill_cube_vtx(Vtx *v, float cx, float cy, float cz,
                           u8 r, u8 g, u8 b) {
    float h = (float)MB64_TILE_HALF;
    float px[2] = { cx - h, cx + h };
    float py[2] = { cy - h, cy + h };
    float pz[2] = { cz - h, cz + h };

    /* 8 corners: index = (top<<2)|(right<<1)|front */
    static const int cfg[8][3] = {
        {0,0,1},{1,0,1},{1,0,0},{0,0,0},  /* bottom row (y-) */
        {0,1,1},{1,1,1},{1,1,0},{0,1,0},  /* top row    (y+) */
    };
    for (int i = 0; i < 8; i++) {
        v[i].v.ob[0] = px[cfg[i][1]];
        v[i].v.ob[1] = py[cfg[i][0]];
        v[i].v.ob[2] = pz[cfg[i][2]];
        v[i].v.flag  = 0;
        v[i].v.tc[0] = 0;
        v[i].v.tc[1] = 0;
        v[i].v.cn[0] = r;
        v[i].v.cn[1] = g;
        v[i].v.cn[2] = b;
        v[i].v.cn[3] = 255;
    }
}

static const u8 *mb64_material_color(const mb64_level_t *lvl, u8 mat) {
    mat &= 0xF;
    if (lvl != NULL && lvl->header.theme == 1) {
        return sDesertMatColors[mat];
    }
    return sDefaultMatColors[mat];
}

/* ── Build ────────────────────────────────────────────────────────────── */

void mb64_render_build(const mb64_level_t *lvl) {
    mb64_render_free();

    if (lvl == NULL || lvl->tiles == NULL || lvl->header.tile_count == 0) {
        printf("[MB64_RENDER] build skipped: no tile data\n");
        return;
    }

    /* Count solid tiles (type 0 = empty/air). */
    u32 solid = 0;
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        if (lvl->tiles[i].type != 0) { solid++; }
    }
    if (solid == 0) {
        printf("[MB64_RENDER] build skipped: all tiles are type 0\n");
        return;
    }

    /* Allocate vertex buffer: 8 verts per box. */
    sMb64Vtx = (Vtx *) malloc(solid * 8 * sizeof(Vtx));
    /* GBI commands per tile: 1 gSPVertex + 6 gSP2Triangles = 7.
     * Setup header: gDPPipeSync + gSPClearGeometryMode + gSPSetGeometryMode
     *               + gDPSetCombineMode + gSPTexture = 5.
     * Terminator: gSPEndDisplayList = 1. */
    u32 gfxCount = 5 + solid * 7 + 1;
    sMb64Gfx = (Gfx *) malloc(gfxCount * sizeof(Gfx));

    if (sMb64Vtx == NULL || sMb64Gfx == NULL) {
        printf("[MB64_RENDER] ERROR: malloc failed (solid=%u gfxCount=%u)\n",
               solid, gfxCount);
        mb64_render_free();
        return;
    }

    /* Fill vertices. */
    u32 vi = 0;
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *t = &lvl->tiles[i];
        if (t->type == 0) { continue; }

        u8 mat = t->mat & 0xF;
        float cx = (float)(t->x - MB64_GRID_CENTRE) * MB64_TILE_SCALE;
        float cy = (float)t->y * MB64_TILE_SCALE + MB64_TILE_HALF;
        float cz = (float)(t->z - MB64_GRID_CENTRE) * MB64_TILE_SCALE;

        const u8 *color = mb64_material_color(lvl, mat);
        fill_cube_vtx(&sMb64Vtx[vi * 8], cx, cy, cz,
                      color[0], color[1], color[2]);
        vi++;
    }

    /* Build GBI display list. */
    Gfx *dl = sMb64Gfx;

    /* Setup: disable lighting, enable smooth vertex shading. */
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_CULL_BACK);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(dl++, 0, 0, 0, 0, FALSE);

    /* One draw call per tile: load 8 verts, emit 12 triangles (6 faces). */
    for (u32 i = 0; i < solid; i++) {
        Vtx *v = &sMb64Vtx[i * 8];
        gSPVertex(dl++, v, 8, 0);
        /* bottom */ gSP2Triangles(dl++, 0, 2, 1, 0,  0, 3, 2, 0);
        /* top    */ gSP2Triangles(dl++, 4, 5, 6, 0,  4, 6, 7, 0);
        /* front  */ gSP2Triangles(dl++, 0, 1, 5, 0,  0, 5, 4, 0);
        /* back   */ gSP2Triangles(dl++, 2, 3, 7, 0,  2, 7, 6, 0);
        /* left   */ gSP2Triangles(dl++, 3, 0, 4, 0,  3, 4, 7, 0);
        /* right  */ gSP2Triangles(dl++, 1, 2, 6, 0,  1, 6, 5, 0);
    }
    gSPEndDisplayList(dl++);

    gMb64RenderReady = 1;
    printf("[MB64_RENDER] built display list: solid_tiles=%u gfx_cmds=%u\n",
           solid, gfxCount);
    fflush(stdout);
}

/* ── Free ─────────────────────────────────────────────────────────────── */

void mb64_render_free(void) {
    if (sMb64Vtx) { free(sMb64Vtx); sMb64Vtx = NULL; }
    if (sMb64Gfx) { free(sMb64Gfx); sMb64Gfx = NULL; }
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
