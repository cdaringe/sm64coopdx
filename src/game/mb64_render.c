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
#include "actors/maker/header.h"

/* ── Coordinate constants ─────────────────────────────────────────────── */
#define MB64_TILE_SCALE  150     /* SM64 units per MB64 grid step         */
#define MB64_TILE_SUBUNITS 16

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

static const u8 sTextureShadeBase[3] = {255, 255, 255};

/* ── Static geometry buffers (heap-allocated by mb64_render_build) ────── */
static Vtx  *sMb64Vtx   = NULL;
static Gfx  *sMb64Gfx   = NULL;
static u32   sMb64GfxCmdCount = 0;
static u32   sMb64VtxCount = 0;
static Vtx  *sMb64FrameVtx[2] = { NULL, NULL };
static Gfx  *sMb64FrameGfx[2] = { NULL, NULL };
int          gMb64RenderReady = 0;
static Vtx  *sMb64WaterVtx = NULL;
static u32   sMb64WaterVtxCount = 0;

struct Mb64AnimatedMaterial {
    Gfx *setup;
    mb64_material_texture_animation_t animation;
    u16 baseS0;
    u16 baseT0;
    u16 baseS1;
    u16 baseT1;
};

static struct Mb64AnimatedMaterial sMb64AnimatedMaterials[8];
static u32 sMb64AnimatedMaterialCount = 0;

struct Mb64AnimatedFace {
    u32 vtxOffset;
    mb64_material_texture_animation_t animation;
    s16 baseTc[4][2];
};

static struct Mb64AnimatedFace *sMb64AnimatedFaces = NULL;
static u32 sMb64AnimatedFaceCount = 0;
static u32 sMb64AnimatedFaceCapacity = 0;

struct Mb64VertexCommand {
    u32 gfxIndex;
    u32 vtxOffset;
};

static struct Mb64VertexCommand *sMb64VertexCommands = NULL;
static u32 sMb64VertexCommandCount = 0;
static u32 sMb64VertexCommandCapacity = 0;

/* ── Geo node (static; re-used across level changes) ─────────────────── */
static struct GraphNodeGenerated sMb64GeoNode;
static int  sMb64NeedsInject = 0;  /* set by mb64_render_on_level_init()  */
static int  sMb64Injected    = 0;  /* 1 once node is in current area tree */

static struct GraphNode *find_node_by_type(struct GraphNode *node, u16 type,
                                            int depth);
static int mb64_render_geo_node_linked_to_current_camera(void);

/* ── Geo callback ─────────────────────────────────────────────────────── */

Gfx *geo_mb64_main(s32 callContext, struct GraphNode *node, UNUSED void *mtxf) {
    if (callContext != GEO_CONTEXT_RENDER) { return NULL; }
    if (!gMb64RenderReady)               { return NULL; }

    for (u32 i = 0; i < sMb64AnimatedMaterialCount; i++) {
        struct Mb64AnimatedMaterial *entry = &sMb64AnimatedMaterials[i];
        const u32 tick = (entry->animation.interval > 1)
            ? (gGlobalTimer / entry->animation.interval)
            : gGlobalTimer;
        const u16 s = (u16)(tick * entry->animation.step_s);
        const u16 t = (u16)(tick * entry->animation.step_t);
        gDPSetTileSize(
            &entry->setup[entry->animation.tile_size_cmd],
            G_TX_RENDERTILE,
            (entry->baseS0 + s) & 0x0FFF,
            (entry->baseT0 + t) & 0x0FFF,
            (entry->baseS1 + s) & 0x0FFF,
            (entry->baseT1 + t) & 0x0FFF
        );
    }

    Vtx *frameVtx = sMb64FrameVtx[gGlobalTimer & 1];
    Gfx *frameGfx = sMb64FrameGfx[gGlobalTimer & 1];
    if (frameVtx == NULL || frameGfx == NULL) {
        return NULL;
    }
    memcpy(frameVtx, sMb64Vtx, sMb64VtxCount * sizeof(Vtx));
    memcpy(frameGfx, sMb64Gfx, sMb64GfxCmdCount * sizeof(Gfx));

    for (u32 i = 0; i < sMb64AnimatedFaceCount; i++) {
        struct Mb64AnimatedFace *entry = &sMb64AnimatedFaces[i];
        const u32 tick = (entry->animation.interval > 1)
            ? (gGlobalTimer / entry->animation.interval)
            : gGlobalTimer;
        const s16 s = (s16)(tick * entry->animation.step_s * 64);
        const s16 t = (s16)(tick * entry->animation.step_t * 64);
        Vtx *verts = &frameVtx[entry->vtxOffset];
        for (int j = 0; j < 4; j++) {
            verts[j].v.tc[0] = entry->baseTc[j][0] + s;
            verts[j].v.tc[1] = entry->baseTc[j][1] + t;
        }
    }

    for (u32 i = 0; i < sMb64VertexCommandCount; i++) {
        const struct Mb64VertexCommand *cmd = &sMb64VertexCommands[i];
        gSPVertexNonGlobal(&frameGfx[cmd->gfxIndex], &frameVtx[cmd->vtxOffset], 4, 0);
    }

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
    return frameGfx;
}

/* ── Vertex helpers ───────────────────────────────────────────────────── */

static const u8 *mb64_material_color(const mb64_level_t *lvl, u8 mat) {
    mat &= 0xF;
    if (lvl != NULL && lvl->header.theme == 1) {
        return sDesertMatColors[mat];
    }
    return sDefaultMatColors[mat];
}

#define MB64_RENDER_MATERIAL_FENCE    240
#define MB64_RENDER_MATERIAL_BARS     241
#define MB64_RENDER_MATERIAL_BARS_TOP 242
#define MB64_THEME_CUSTOM             10

static u8 mb64_theme_fence_index(const mb64_level_t *lvl) {
    static const u8 sThemeFence[] = {0, 2};
    if (lvl != NULL && lvl->header.theme == MB64_THEME_CUSTOM) {
        return lvl->header.custom_theme.fence;
    }
    u8 theme = lvl != NULL ? lvl->header.theme : 0;
    return theme < (u8)(sizeof(sThemeFence) / sizeof(sThemeFence[0])) ? sThemeFence[theme] : sThemeFence[0];
}

static u8 mb64_theme_bars_index(const mb64_level_t *lvl) {
    static const u8 sThemeBars[] = {0, 7};
    if (lvl != NULL && lvl->header.theme == MB64_THEME_CUSTOM) {
        return lvl->header.custom_theme.bars;
    }
    u8 theme = lvl != NULL ? lvl->header.theme : 0;
    return theme < (u8)(sizeof(sThemeBars) / sizeof(sThemeBars[0])) ? sThemeBars[theme] : sThemeBars[0];
}

struct Mb64MaterialDisplayLists {
    Gfx *setup;
    Gfx *revert;
};

static struct Mb64MaterialDisplayLists mb64_fence_display_lists(const mb64_level_t *lvl) {
    switch (mb64_theme_fence_index(lvl)) {
        case 1: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerWoodenFence, mat_revert_maker_MakerWoodenFence };
        case 2: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDFence, mat_revert_maker_MakerDFence };
        case 3: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBarbedWire, mat_revert_maker_MakerBarbedWire };
        case 4: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRHRFence, mat_revert_maker_MakerRHRFence };
        case 5: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerHFence, mat_revert_maker_MakerHFence };
        case 6: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerCFence, mat_revert_maker_MakerCFence };
        case 7: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerVPFence, mat_revert_maker_MakerVPFence };
        case 8: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBBHFence, mat_revert_maker_MakerBBHFence };
        case 9: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerJRBFence, mat_revert_maker_MakerJRBFence };
        case 10: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowFence2, mat_revert_maker_MakerSnowFence2 };
        case 11: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowFence, mat_revert_maker_MakerSnowFence };
        case 12: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroFence, mat_revert_maker_MakerRetroFence };
        case 13: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCFence, mat_revert_maker_MakerMCFence };
        default: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerFence, mat_revert_maker_MakerFence };
    }
}

static struct Mb64MaterialDisplayLists mb64_bars_display_lists(const mb64_level_t *lvl, u8 top) {
    switch (mb64_theme_bars_index(lvl)) {
        case 1:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTop, mat_revert_maker_MakerChainTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerRHRMesh, mat_revert_maker_MakerRHRMesh };
        case 2:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTop, mat_revert_maker_MakerChainTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerVPMesh, mat_revert_maker_MakerVPMesh };
        case 3:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMCTop, mat_revert_maker_MakerHMCTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMesh, mat_revert_maker_MakerHMesh };
        case 4:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerHMCTop, mat_revert_maker_MakerHMCTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerBBHMesh, mat_revert_maker_MakerBBHMesh };
        case 5:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerChainTopPink, mat_revert_maker_MakerChainTopPink }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerGratePink, mat_revert_maker_MakerGratePink };
        case 6:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrateTop, mat_revert_maker_MakerTTCGrateTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrate, mat_revert_maker_MakerTTCGrate };
        case 7:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerDesertMeshTop, mat_revert_maker_MakerDesertMeshTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerDMesh, mat_revert_maker_MakerDMesh };
        case 8:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerBOBBarsTop, mat_revert_maker_MakerBOBBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerBOBBars, mat_revert_maker_MakerBOBBars };
        case 9:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroMeshTop, mat_revert_maker_MakerRetroMeshTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerRetroMesh, mat_revert_maker_MakerRetroMesh };
        case 10:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCIronBarsTop, mat_revert_maker_MakerMCIronBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerMCIronBars, mat_revert_maker_MakerMCIronBars };
        default:
            return top
                ? (struct Mb64MaterialDisplayLists) { mat_maker_MakerIronBarsTop, mat_revert_maker_MakerIronBarsTop }
                : (struct Mb64MaterialDisplayLists) { mat_maker_MakerIronBars, mat_revert_maker_MakerIronBars };
    }
}

static struct Mb64MaterialDisplayLists mb64_material_display_lists(const mb64_level_t *lvl, u8 resolvedMaterial) {
    switch (resolvedMaterial) {
        case MB64_RENDER_MATERIAL_FENCE: return mb64_fence_display_lists(lvl);
        case MB64_RENDER_MATERIAL_BARS: return mb64_bars_display_lists(lvl, FALSE);
        case MB64_RENDER_MATERIAL_BARS_TOP: return mb64_bars_display_lists(lvl, TRUE);
        case MB64_RENDER_MATERIAL_TTC_GRATE_TOP:
            return (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrateTop, mat_revert_maker_MakerTTCGrateTop };
        case 0: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerGrass, mat_revert_maker_MakerGrass };
        case 7: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerPurpleGrass, mat_revert_maker_MakerPurpleGrass };
        case 8: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSand, mat_revert_maker_MakerSand };
        case 10: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnow, mat_revert_maker_MakerSnow };
        case 12: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDirt, mat_revert_maker_MakerDirt };
        case 13: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSandDirt, mat_revert_maker_MakerSandDirt };
        case 20: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowDirt, mat_revert_maker_MakerSnowDirt };
        case 23: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerStoneSide, mat_revert_maker_MakerStoneSide };
        case 29: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerStone, mat_revert_maker_MakerStone };
        case 39: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowRock, mat_revert_maker_MakerSnowRock };
        case 41: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDStone, mat_revert_maker_MakerDStone };
        case 44: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBricks, mat_revert_maker_MakerBricks };
        case 45: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDBrick, mat_revert_maker_MakerDBrick };
        case 54: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerCOutsideBricks, mat_revert_maker_MakerCOutsideBricks };
        case 55: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowBricks, mat_revert_maker_MakerSnowBricks };
        case 57: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowTileSide, mat_revert_maker_MakerSnowTileSide };
        case 58: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerTileBricks, mat_revert_maker_MakerTileBricks };
        case 59: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerTiles, mat_revert_maker_MakerTiles };
        case 61: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDTiles, mat_revert_maker_MakerDTiles };
        case 63: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowTiles, mat_revert_maker_MakerSnowTiles };
        case 72: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowBrickTiles, mat_revert_maker_MakerSnowBrickTiles };
        case 73: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDStoneBlock, mat_revert_maker_MakerDStoneBlock };
        case 85: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerWood, mat_revert_maker_MakerWood };
        case 100: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerDTiles2, mat_revert_maker_MakerDTiles2 };
        case 102: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerCCarpet, mat_revert_maker_MakerCCarpet };
        case 104: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRoof, mat_revert_maker_MakerRoof };
        case 106: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSnowRoof, mat_revert_maker_MakerSnowRoof };
        case 110: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRRBlocks, mat_revert_maker_MakerRRBlocks };
        case 116: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerLava, mat_revert_maker_MakerLava };
        case 118: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerServerAcid, mat_revert_maker_MakerServerAcid };
        case 119: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerBurningIce, mat_revert_maker_MakerBurningIce };
        case 120: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerQuicksand, mat_revert_maker_MakerQuicksand };
        case 121: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerSlowsand, mat_revert_maker_MakerSlowsand };
        case 122: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerVoid, mat_revert_maker_MakerVoid };
        case 123: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerRHRMesh, mat_revert_maker_MakerRHRMesh };
        case 128: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerTTCGrate, mat_revert_maker_MakerTTCGrate };
        case 129: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerIce, mat_revert_maker_MakerIce };
        case 130: return (struct Mb64MaterialDisplayLists) { mat_maker_MakerCrystal, mat_revert_maker_MakerCrystal };
        default: return (struct Mb64MaterialDisplayLists) { NULL, NULL };
    }
}

static u8 mb64_material_is_cutout(u8 resolvedMaterial) {
    return resolvedMaterial == MB64_RENDER_MATERIAL_FENCE ||
           resolvedMaterial == MB64_RENDER_MATERIAL_BARS ||
           resolvedMaterial == MB64_RENDER_MATERIAL_BARS_TOP;
}

static Gfx *mb64_water_display_list(const mb64_level_t *lvl) {
    if (lvl != NULL && lvl->header.theme == 1) {
        return mat_maker_MakerGreenWater;
    }
    return mat_maker_MakerWater;
}

static void mb64_register_animated_material(Gfx *setup, mb64_material_texture_animation_t animation) {
    if (setup == NULL || !animation.animated || animation.tile_size_cmd == 0) {
        return;
    }
    for (u32 i = 0; i < sMb64AnimatedMaterialCount; i++) {
        if (sMb64AnimatedMaterials[i].setup == setup) {
            return;
        }
    }
    if (sMb64AnimatedMaterialCount >= (u32)(sizeof(sMb64AnimatedMaterials) / sizeof(sMb64AnimatedMaterials[0]))) {
        printf("[MB64_RENDER] WARNING: animated material registry full\n");
        return;
    }
    Gfx *cmd = &setup[animation.tile_size_cmd];
    struct Mb64AnimatedMaterial *entry = &sMb64AnimatedMaterials[sMb64AnimatedMaterialCount++];
    entry->setup = setup;
    entry->animation = animation;
    entry->baseS0 = (u16)((cmd->words.w0 >> 12) & 0x0FFF);
    entry->baseT0 = (u16)(cmd->words.w0 & 0x0FFF);
    entry->baseS1 = (u16)((cmd->words.w1 >> 12) & 0x0FFF);
    entry->baseT1 = (u16)(cmd->words.w1 & 0x0FFF);
}

static void mb64_register_animated_face(Vtx *verts, mb64_material_texture_animation_t animation) {
    if (verts == NULL || !animation.animated || sMb64AnimatedFaceCount >= sMb64AnimatedFaceCapacity) {
        return;
    }
    struct Mb64AnimatedFace *entry = &sMb64AnimatedFaces[sMb64AnimatedFaceCount++];
    entry->vtxOffset = (u32)(verts - sMb64Vtx);
    entry->animation = animation;
    for (int i = 0; i < 4; i++) {
        entry->baseTc[i][0] = verts[i].v.tc[0];
        entry->baseTc[i][1] = verts[i].v.tc[1];
    }
}

static void mb64_register_vertex_command(Gfx *cmd, Vtx *verts) {
    if (cmd == NULL || verts == NULL || sMb64VertexCommandCount >= sMb64VertexCommandCapacity) {
        return;
    }
    struct Mb64VertexCommand *entry = &sMb64VertexCommands[sMb64VertexCommandCount++];
    entry->gfxIndex = (u32)(cmd - sMb64Gfx);
    entry->vtxOffset = (u32)(verts - sMb64Vtx);
}

static void shade_color(const u8 *base, int delta, u8 out[3]) {
    for (int i = 0; i < 3; i++) {
        int v = (int)base[i] + delta;
        if (v < 0) { v = 0; }
        if (v > 255) { v = 255; }
        out[i] = (u8)v;
    }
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

static u32 emit_face(Gfx **dl, Vtx **vtx, const mb64_mesh_face_t *face,
                     const u8 color[3], u8 alpha, s16 uvSeed,
                     mb64_material_texture_animation_t animation) {
    fill_face_vtx(*vtx, face, color, alpha, uvSeed);
    mb64_register_animated_face(*vtx, animation);
    mb64_register_vertex_command(*dl, *vtx);
    gSPVertexNonGlobal((*dl)++, *vtx, 4, 0);
    if (face->vertex_count == 3) {
        gSP1Triangle((*dl)++, 0, 1, 2, 0);
    } else {
        gSP2Triangles((*dl)++, 0, 1, 2, 0, 1, 3, 2, 0);
    }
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

    mb64_mesh_t mesh;
    if (!mb64_build_render_mesh(lvl, &mesh)) {
        printf("[MB64_RENDER] build skipped: libmb64 produced no render mesh\n");
        return;
    }

    /* One quad owns four verts; one draw pair emits two triangles. */
    sMb64Vtx = (Vtx *) malloc(mesh.face_count * 4 * sizeof(Vtx));
    u32 gfxCount = 32 + mesh.face_count * 6 + 1;
    sMb64Gfx = (Gfx *) malloc(gfxCount * sizeof(Gfx));
    sMb64AnimatedFaces = (struct Mb64AnimatedFace *) malloc(mesh.face_count * sizeof(struct Mb64AnimatedFace));
    sMb64AnimatedFaceCapacity = mesh.face_count;
    sMb64VertexCommands = (struct Mb64VertexCommand *) malloc(mesh.face_count * sizeof(struct Mb64VertexCommand));
    sMb64VertexCommandCapacity = mesh.face_count;

    if (sMb64Vtx == NULL || sMb64Gfx == NULL || sMb64AnimatedFaces == NULL || sMb64VertexCommands == NULL) {
        printf("[MB64_RENDER] ERROR: malloc failed (faces=%u gfxCount=%u)\n",
               mesh.face_count, gfxCount);
        mb64_free_render_mesh(&mesh);
        mb64_render_free();
        return;
    }

    /* Build GBI display list. */
    Gfx *dl = sMb64Gfx;
    Vtx *vtx = sMb64Vtx;
    u32 emittedFaces = 0;
    sMb64AnimatedMaterialCount = 0;
    sMb64AnimatedFaceCount = 0;
    sMb64VertexCommandCount = 0;

    /* Setup: material display lists enable their own texture state per face. */
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_CULL_BACK);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(dl++, 0, 0, 0, 0, FALSE);

    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->is_water) { continue; }
        struct Mb64MaterialDisplayLists materialDls = mb64_material_display_lists(lvl, face->resolved_material);
        u8 cutoutMaterial = mb64_material_is_cutout(face->resolved_material);
        mb64_material_texture_animation_t animation =
            mb64_texture_animation_for_material(face->resolved_material);
        mb64_register_animated_material(
            materialDls.setup,
            animation
        );
        const u8 *base = materialDls.setup != NULL ? sTextureShadeBase : mb64_material_color(lvl, face->material);
        u8 top[3], bottom[3], sideA[3], sideB[3];
        shade_color(base, materialDls.setup != NULL ? 0 : 28, top);
        shade_color(base, materialDls.setup != NULL ? -75 : -50, bottom);
        shade_color(base, materialDls.setup != NULL ? -24 : -12, sideA);
        shade_color(base, materialDls.setup != NULL ? -44 : -30, sideB);
        s16 uvSeed = (s16)(((face->v[0][0] * 17 + face->v[0][1] * 5 +
                              face->v[0][2] * 11 + face->resolved_material * 23) & 0x1F) << 5);
        if (materialDls.setup != NULL) {
            if (cutoutMaterial) {
                gDPPipeSync(dl++);
                gDPSetRenderMode(dl++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
            }
            gSPDisplayList(dl++, materialDls.setup);
        } else {
            gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
            gSPTexture(dl++, 0, 0, 0, 0, FALSE);
        }
        switch (face->direction) {
            case MB64_MESH_FACE_TOP:
                emittedFaces += emit_face(&dl, &vtx, face, top, 255, uvSeed, animation);
                break;
            case MB64_MESH_FACE_BOTTOM:
                emittedFaces += emit_face(&dl, &vtx, face, bottom, 255, uvSeed, animation);
                break;
            case MB64_MESH_FACE_NEG_X:
            case MB64_MESH_FACE_POS_X:
                emittedFaces += emit_face(&dl, &vtx, face, sideA, 255, uvSeed, animation);
                break;
            default:
                emittedFaces += emit_face(&dl, &vtx, face, sideB, 255, uvSeed, animation);
                break;
        }
        if (materialDls.revert != NULL) {
            gSPDisplayList(dl++, materialDls.revert);
        }
        if (cutoutMaterial) {
            gDPPipeSync(dl++);
            gDPSetRenderMode(dl++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        }
    }

    if (mesh.water_tile_count > 0) {
        u8 waterColor[3] = {74, 148, 132};
        Gfx *waterDl = mb64_water_display_list(lvl);
        mb64_material_texture_animation_t waterAnimation = mb64_texture_animation_for_water(lvl);
        mb64_register_animated_material(waterDl, waterAnimation);
        sMb64WaterVtx = vtx;
        gDPPipeSync(dl++);
        gDPSetRenderMode(dl++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        gSPDisplayList(dl++, waterDl);
        for (u32 i = 0; i < mesh.face_count; i++) {
            const mb64_mesh_face_t *face = &mesh.faces[i];
            if (!face->is_water) { continue; }
            s16 uvSeed = (s16)(((face->v[0][0] * 13 + face->v[0][2] * 19) & 0x1F) << 5);
            emittedFaces += emit_face(&dl, &vtx, face, waterColor, 160, uvSeed, waterAnimation);
        }
        sMb64WaterVtxCount = (u32)(vtx - sMb64WaterVtx);
    }
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH | G_FOG);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_CULL_BACK | G_LIGHTING | G_ZBUFFER);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(dl++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetEnvColor(dl++, 0xFF, 0xFF, 0xFF, 0xFF);
    gDPSetPrimColor(dl++, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF);
    gSPEndDisplayList(dl++);
    sMb64GfxCmdCount = (u32)(dl - sMb64Gfx);
    sMb64VtxCount = (u32)(vtx - sMb64Vtx);
    for (int i = 0; i < 2; i++) {
        sMb64FrameVtx[i] = (Vtx *) malloc(sMb64VtxCount * sizeof(Vtx));
        sMb64FrameGfx[i] = (Gfx *) malloc(sMb64GfxCmdCount * sizeof(Gfx));
        if (sMb64FrameVtx[i] == NULL || sMb64FrameGfx[i] == NULL) {
            printf("[MB64_RENDER] ERROR: frame buffer malloc failed (vtx=%u gfx=%u)\n",
                   sMb64VtxCount, sMb64GfxCmdCount);
            mb64_free_render_mesh(&mesh);
            mb64_render_free();
            return;
        }
    }

    gMb64RenderReady = 1;
    printf("[MB64_RENDER] built display list: solid_tiles=%u water_tiles=%u faces=%u emitted_faces=%u gfx_cmds=%u/%u vtx=%u animated_materials=%u animated_faces=%u vertex_cmds=%u\n",
           mesh.solid_tile_count, mesh.water_tile_count, mesh.face_count, emittedFaces,
           sMb64GfxCmdCount, gfxCount, sMb64VtxCount, sMb64AnimatedMaterialCount,
           sMb64AnimatedFaceCount, sMb64VertexCommandCount);
    mb64_free_render_mesh(&mesh);
}

/* ── Free ─────────────────────────────────────────────────────────────── */

void mb64_render_free(void) {
    if (sMb64Injected && sMb64GeoNode.fnNode.node.parent != NULL) {
        geo_remove_child(&sMb64GeoNode.fnNode.node);
        sMb64GeoNode.fnNode.node.parent = NULL;
        sMb64GeoNode.fnNode.node.prev = NULL;
        sMb64GeoNode.fnNode.node.next = NULL;
    }
    sMb64Injected = 0;
    sMb64NeedsInject = 0;

    if (sMb64Vtx) { free(sMb64Vtx); sMb64Vtx = NULL; }
    if (sMb64Gfx) { free(sMb64Gfx); sMb64Gfx = NULL; }
    for (int i = 0; i < 2; i++) {
        if (sMb64FrameVtx[i]) { free(sMb64FrameVtx[i]); sMb64FrameVtx[i] = NULL; }
        if (sMb64FrameGfx[i]) { free(sMb64FrameGfx[i]); sMb64FrameGfx[i] = NULL; }
    }
    sMb64GfxCmdCount = 0;
    sMb64VtxCount = 0;
    if (sMb64AnimatedFaces) { free(sMb64AnimatedFaces); sMb64AnimatedFaces = NULL; }
    if (sMb64VertexCommands) { free(sMb64VertexCommands); sMb64VertexCommands = NULL; }
    sMb64WaterVtx = NULL;
    sMb64WaterVtxCount = 0;
    sMb64AnimatedMaterialCount = 0;
    sMb64AnimatedFaceCount = 0;
    sMb64AnimatedFaceCapacity = 0;
    sMb64VertexCommandCount = 0;
    sMb64VertexCommandCapacity = 0;
    gMb64RenderReady = 0;
}

/* ── Level-init hook ──────────────────────────────────────────────────── */

void mb64_render_on_level_init(void) {
    if (sMb64Injected && mb64_render_geo_node_linked_to_current_camera()) {
        sMb64NeedsInject = 0;
        return;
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

static int mb64_render_geo_node_linked_to_current_camera(void) {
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
        if (child == &sMb64GeoNode.fnNode.node) {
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
