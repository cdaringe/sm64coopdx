/**
 * mb64_objects.c - MB64 object adapter for sm64coopdx.
 *
 * MB64 and sm64coopdx both descend from SM64 object concepts, but MB64 adds
 * maker-only behavior/model IDs and its object table is not ABI-compatible
 * with coopdx. Keep this as an explicit adapter and do not use visually
 * deceptive fallbacks: exact/vanilla-equivalent objects spawn, unsupported
 * MB64-only objects are counted and logged until their MB64 asset path is
 * wired.
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sm64.h"
#include "macros.h"
#include "types.h"
#include "dialog_ids.h"
#include "behavior_data.h"
#include "model_ids.h"
#include "object_constants.h"
#include "object_collision.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "obj_behaviors.h"
#include "obj_behaviors_2.h"
#include "behavior_actions.h"
#include "hardcoded.h"
#include "interaction.h"
#include "level_update.h"
#include "mario.h"
#include "memory.h"
#include "rendering_graph_node.h"
#include "platform_displacement.h"
#include "spawn_object.h"
#include "spawn_sound.h"
#include "rumble_init.h"
#include "audio/external.h"
#include "engine/geo_layout.h"
#include "engine/graph_node.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "surface_terrains.h"
#include "area.h"
#include "pc/lua/smlua_hooks.h"
#include "pc/lua/utils/smlua_model_utils.h"
#include "pc/lua/utils/smlua_text_utils.h"
#include "pc/dialog_table.h"
#include "pc/network/sync_object.h"
#include "data/dynos.c.h"
#include "actors/common0.h"
#include "actors/common1.h"
#include "actors/group2.h"
#include "actors/group5.h"
#include "actors/mb64_gooner/geo_header.h"
#include "actors/mb64_maker.h"
#include "actors/mb64_motos/header.h"
#include "actors/mb64_rex/geo_header.h"
#include "actors/mb64_podoboo/geo_header.h"
#include "actors/mb64_crab/geo_header.h"
#include "actors/mb64_hammerbro/geo_header.h"
#include "actors/mb64_hammer/geo_header.h"
#include "actors/mb64_chicken/geo_header.h"
#include "actors/mb64_badge/geo_header.h"
#include "actors/mb64_showrunner/anim_header.h"
#include "actors/mb64_showrunner/geo_header.h"
#include "actors/mb64_srspike/geo_header.h"
#include "actors/mb64_srball_1/geo_header.h"
#include "actors/mb64_srball_2/geo_header.h"
#include "actors/mb64_crowbar/geo_header.h"
#include "actors/mb64_billmask/geo_header.h"
#include "actors/mb64_moleman3/geo_header.h"
#include "actors/mb64_cobie2/geo_header.h"
#include "actors/mb64_metalstar/geo_header.h"
#include "actors/mb64_spooner/geo_header.h"
#include "actors/mb64_spooner/collision_header.h"
#include "actors/mb64_onoffblock1/geo_header.h"
#include "actors/mb64_onoffblock2/geo_header.h"
#include "actors/mb64_onoffblock/collision_header.h"
#include "actors/mb64_onoffbutton/geo_header.h"
#include "actors/mb64_loopingp/geo_header.h"
#include "actors/mb64_loopingp/collision_header.h"

extern const Gfx mb64_checkerboard_platform_seg8_dl_0800D680[];
extern const Collision mb64_checkerboard_platform_seg8_collision_platform[];
#include "actors/mb64_rfbox/geo_header.h"
#include "actors/mb64_woodplat/collision_header.h"
#include "actors/mb64_conveyor/texscroll.inc.h"
#include "actors/mb64_conveyor/geo_header.h"
#include "actors/mb64_conveyor/collision_header.h"
#include "actors/mb64_conveyor_half/collision_header.h"
#include "actors/mb64_conveyor_slope/collision_header.h"
#include "actors/mb64_conveyor_dslope/collision_header.h"
#include "actors/mb64_noteblock/collision_header.h"
#include "actors/mb64_conveyor_half/texscroll.inc.h"
#include "actors/mb64_conveyor_slope/texscroll.inc.h"
#include "actors/mb64_conveyor_dslope/texscroll.inc.h"
#include "data/dynos_mgr_builtin_externs.h"

#include "mb64_objects.h"
#include "mb64_behavior_data.h"
#include "mb64_btcm_integration.h"
#include "mb64_collision.h"
#include "mb64_e2e.h"
#include "mb64_integration.h"
#include "mb64_network.h"
#include "mb64_models.h"
#include "mb64_object_fields.h"
#include "mb64_tile_types.h"
#include "mb64_units.h"
#include "mb64_object_catalog.h"

#ifndef SOUND_GENERAL_CRAZY_BOX_BOING_SLOW
#define SOUND_GENERAL_CRAZY_BOX_BOING_SLOW SOUND_ARG_LOAD(SOUND_BANK_GENERAL, 0x6C, 0x80, SOUND_DISCRETE)
#endif

#define MB64_INTERACT_NONE 0
#define MB64_THWOMP_DROP_STAR_HEIGHT 384.0f
#define MB64_THWOMP_E2E_DEATH_PLANE_OFFSET_Y 25.0f

/* CoopDx has four base platform-on-track render/collision variants. The MB64
 * looping semantic is a fifth adapter-only type; the shared update path only
 * uses this value for behavior branches, while collision comes from MB64. */
enum { MB64_PLATFORM_ON_TRACK_TYPE_LOOPING = PLATFORM_ON_TRACK_TYPE_GRATE + 1 };

struct Mb64ObjectAdapter;

static struct GraphNodeDisplayList *mb64_native_display_list_node(const Gfx *displayList, u8 layer);
static struct GraphNodeDisplayList *mb64_cached_display_list_node(const Gfx *displayList, u8 layer);
static void mb64_init_static_display_list_node(struct GraphNodeDisplayList *node, const Gfx *displayList, u8 layer);
static const Gfx *mb64_tree_display_list_for_param(u8 bparam);
static struct GraphNodeDisplayList *mb64_woodplat_display_list_node_for_param(u8 bparam);
static void mb64_apply_breakable_box_visual(struct Object *obj);
static void mb64_refresh_authored_breakable_box_small_visual(struct Object *obj);
static u16 mb64_resolve_extended_model(s32 extId);
static bool mb64_prepare_child_models_for_type(u8 type);
static s32 mb64_tree_model_for_param(u8 bparam);
static void mb64_apply_coin_visual_for_extended(struct Object *obj, enum ModelExtendedId extId);
static void mb64_apply_authored_coin_visual(struct Object *obj, const struct Mb64ObjectAdapter *adapter);
static void mb64_apply_pokey_part_visual(struct Object *part);
static bool mb64_object_has_behavior_owned_visibility(struct Object *obj);
static bool mb64_object_is_thwomp_family(const struct Object *obj);
static bool mb64_objects_e2e_death_plane_point(Vec3f pos);
static struct Object *mb64_objects_drop_imbued_object(struct Object *obj, f32 yOffset);
static struct Object *mb64_objects_prepare_e2e_runtime_coin(struct Object *coin,
                                                            enum ModelExtendedId visualOverride);

static u32 sMb64ConveyorTexscrollFrames = 0;
static bool sMb64AuthoredRewardResolving = false;
static s16 sMb64ConveyorTexscrollFirstTc = 0;
static s16 sMb64ConveyorTexscrollLatestTc = 0;
static s16 sMb64ConveyorTexscrollPreviousTc = 0;
static s16 sMb64ConveyorTexscrollMinTc = 0;
static s16 sMb64ConveyorTexscrollMaxTc = 0;
static u32 sMb64ConveyorTexscrollChanges = 0;
static bool sMb64ConveyorTexscrollInitialized = false;
static bool sMb64MissingRemovedSyncIds[SYNC_ID_BLOCK_SIZE] = { false };
static u32 sMb64MissingRemovedSyncIdList[SYNC_ID_BLOCK_SIZE] = { 0 };
static u32 sMb64MissingRemovedSyncIdCount = 0;
static u32 sMb64MissingRemovedSyncIdsBuffered = 0;
static u32 sMb64MissingRemovedSyncIdsApplied = 0;
static u32 sMb64MissingRemovedSyncRedCoinsCollected = 0;

static const Vtx sMb64BreakableBoxVertices[] = {
    {{{ -128,    0, -128}, 0, { 1024,    0}, {0x81, 0x00, 0x00, 0xff}}},
    {{{ -128,    0,  128}, 0, { 1024, 1024}, {0x81, 0x00, 0x00, 0xff}}},
    {{{ -128,  256,  128}, 0, {    0, 1024}, {0x81, 0x00, 0x00, 0xff}}},
    {{{ -128,    0,  128}, 0, {    0, 1024}, {0x00, 0x00, 0x7f, 0xff}}},
    {{{  128,    0,  128}, 0, { 1024, 1024}, {0x00, 0x00, 0x7f, 0xff}}},
    {{{  128,  256,  128}, 0, { 1024,    0}, {0x00, 0x00, 0x7f, 0xff}}},
    {{{ -128,  256,  128}, 0, {    0,    0}, {0x00, 0x00, 0x7f, 0xff}}},
    {{{  128,    0, -128}, 0, { 1024,    0}, {0x00, 0x81, 0x00, 0xff}}},
    {{{  128,    0,  128}, 0, {    0,    0}, {0x00, 0x81, 0x00, 0xff}}},
    {{{ -128,    0,  128}, 0, {    0, 1024}, {0x00, 0x81, 0x00, 0xff}}},
    {{{ -128,    0, -128}, 0, { 1024, 1024}, {0x00, 0x81, 0x00, 0xff}}},
    {{{  128,  256, -128}, 0, {    0,    0}, {0x7f, 0x00, 0x00, 0xff}}},
    {{{  128,  256,  128}, 0, {    0, 1024}, {0x7f, 0x00, 0x00, 0xff}}},
    {{{  128,    0,  128}, 0, { 1024, 1024}, {0x7f, 0x00, 0x00, 0xff}}},
    {{{  128,    0, -128}, 0, { 1024,    0}, {0x7f, 0x00, 0x00, 0xff}}},
    {{{ -128,  256,  128}, 0, {    0,    0}, {0x00, 0x7f, 0x00, 0xff}}},
    {{{  128,  256, -128}, 0, { 1024, 1024}, {0x00, 0x7f, 0x00, 0xff}}},
    {{{ -128,  256, -128}, 0, { 1024,    0}, {0x00, 0x7f, 0x00, 0xff}}},
    {{{  128,  256,  128}, 0, {    0, 1024}, {0x00, 0x7f, 0x00, 0xff}}},
    {{{  128,  256, -128}, 0, {    0,    0}, {0x00, 0x00, 0x81, 0xff}}},
    {{{  128,    0, -128}, 0, {    0, 1024}, {0x00, 0x00, 0x81, 0xff}}},
    {{{ -128,    0, -128}, 0, { 1024, 1024}, {0x00, 0x00, 0x81, 0xff}}},
    {{{ -128,  256, -128}, 0, { 1024,    0}, {0x00, 0x00, 0x81, 0xff}}},
    {{{ -128,    0, -128}, 0, { 1024,    0}, {0x81, 0x00, 0x00, 0xff}}},
    {{{ -128,  256,  128}, 0, {    0, 1024}, {0x81, 0x00, 0x00, 0xff}}},
    {{{ -128,  256, -128}, 0, {    0,    0}, {0x81, 0x00, 0x00, 0xff}}},
};

static const Gfx sMb64BreakableBoxSubDisplayListEnd[] = {
    gsSPLightColor(LIGHT_1, 0xffffffff),
    gsSPLightColor(LIGHT_2, 0x3f3f3fff),
    gsSPVertex(sMb64BreakableBoxVertices, 26, 0),
    gsSP2Triangles( 0,  1,  2, 0x0,  3,  4,  5, 0x0),
    gsSP2Triangles( 3,  5,  6, 0x0,  7,  8,  9, 0x0),
    gsSP2Triangles( 7,  9, 10, 0x0, 11, 12, 13, 0x0),
    gsSP2Triangles(11, 13, 14, 0x0, 15, 16, 17, 0x0),
    gsSP2Triangles(15, 18, 16, 0x0, 19, 20, 21, 0x0),
    gsSP2Triangles(19, 21, 22, 0x0, 23, 24, 25, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_SHADING_SMOOTH),
    gsSPEndDisplayList(),
};

static const Gfx sMb64BreakableBoxSubDisplayListBegin[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_MODULATERGBFADE, G_CC_MODULATERGBFADE),
    gsSPClearGeometryMode(G_SHADING_SMOOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0,
                G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD,
                G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0,
                G_TX_WRAP, 5, G_TX_NOLOD, G_TX_WRAP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsSPEndDisplayList(),
};

static const Gfx sMb64BreakableBoxCorkDisplayList[] = {
    gsSPDisplayList(sMb64BreakableBoxSubDisplayListBegin),
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, breakable_box_seg8_texture_08012290),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPBranchList(sMb64BreakableBoxSubDisplayListEnd),
};

static const Collision sMb64BreakableBoxCollision[] = {
    COL_INIT(),
    COL_VERTEX_INIT(0x8),
    COL_VERTEX(-128, 0, -128),
    COL_VERTEX(-128, 0, 128),
    COL_VERTEX(-128, 256, 128),
    COL_VERTEX(128, 0, 128),
    COL_VERTEX(128, 256, 128),
    COL_VERTEX(128, 0, -128),
    COL_VERTEX(128, 256, -128),
    COL_VERTEX(-128, 256, -128),
    COL_TRI_INIT(SURFACE_NO_CAM_COLLISION, 12),
    COL_TRI(0, 1, 2),
    COL_TRI(1, 3, 4),
    COL_TRI(1, 4, 2),
    COL_TRI(5, 3, 1),
    COL_TRI(5, 1, 0),
    COL_TRI(6, 4, 3),
    COL_TRI(6, 3, 5),
    COL_TRI(7, 4, 6),
    COL_TRI(7, 2, 4),
    COL_TRI(0, 2, 7),
    COL_TRI(7, 6, 5),
    COL_TRI(7, 5, 0),
    COL_TRI_STOP(),
    COL_END(),
};

Gfx *geo_set_color_env(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    Gfx *dlStart;
    Gfx *dlHead;
    struct GraphNodeGenerated *currentGraphNode;

    if (callContext != GEO_CONTEXT_RENDER) {
        return NULL;
    }

    currentGraphNode = (struct GraphNodeGenerated *) node;
    dlStart = alloc_display_list(sizeof(Gfx) * 3);
    if (dlStart == NULL) {
        return NULL;
    }

    dlHead = dlStart;
    currentGraphNode->fnNode.node.flags =
        (currentGraphNode->parameter << 8) | (currentGraphNode->fnNode.node.flags & 0xFF);
    gDPSetEnvColor(dlHead++, 255, 255, 255, 255);
    gSPEndDisplayList(dlHead);
    return dlStart;
}

Gfx *geo_badge_material(s32 callContext, struct GraphNode *node, UNUSED void *context) {
    Gfx *dlStart;
    Gfx *dlHead;
    struct Object *obj;
    struct GraphNodeGenerated *currentGraphNode;

    if (callContext != GEO_CONTEXT_RENDER) {
        return NULL;
    }

    currentGraphNode = (struct GraphNodeGenerated *) node;
    currentGraphNode->fnNode.node.flags =
        (currentGraphNode->fnNode.node.flags & 0xFF) | (LAYER_ALPHA << 8);
    obj = (struct Object *)gCurGraphNodeObject;
    if (obj == NULL || obj->oBehParams2ndByte >= MB64_BTCM_BADGE_COUNT) {
        return NULL;
    }

    dlStart = alloc_display_list(sizeof(Gfx) * 4);
    if (dlStart == NULL) {
        return NULL;
    }
    dlHead = dlStart;
    gSPDisplayList(dlHead++, mb64_badge_icon_table[obj->oBehParams2ndByte]);
    gSPGeometryMode(dlHead++, 0, G_ZBUFFER);
    gSPEndDisplayList(dlHead);
    return dlStart;
}

#define MB64_OBJECT_LIMIT    1024

#define MB64_Y_OFFSET_NONE       0.0f
#define MB64_Y_OFFSET_HALF_TILE MB64_TILE_HALF_SCALE_F
#define MB64_Y_OFFSET_TILE      MB64_TILE_SCALE_F
#define MB64_Y_OFFSET_90        ((90.0f / 256.0f) * MB64_TILE_SCALE_F)
#define MB64_Y_OFFSET_65        ((65.0f / 256.0f) * MB64_TILE_SCALE_F)
#define MB64_MAKER_MODEL_SCALE  (MB64_TILE_SCALE_F / 256.0f)
#define MB64_ONOFF_RENDER_COLOR_YELLOW MB64_ONOFF_COLOR_COUNT
#define MB64_ONOFF_RENDER_COLOR_COUNT (MB64_ONOFF_COLOR_COUNT + 1)
#define MB64_ONOFF_INACTIVE_INDEX 0
#define MB64_ONOFF_ACTIVE_INDEX 1
#define MB64_ONOFF_STATE_COUNT 2
#define MB64_OBJ_BILLBOARD (1u << 0)
#define MB64_OBJ_TREE_VARIANT (1u << 1)
#define MB64_OBJ_MAKER_SCALE (1u << 2)
#define MB64_DRAWDIST_LOW 3500.0f
#define MB64_TRAJECTORY_COUNT 20
#define MB64_TRAJECTORY_LENGTH 50
#define MB64_TRAJECTORY_WAYPOINTS (MB64_TRAJECTORY_LENGTH + 1)
#define MB64_OBJECT_SEMANTIC_BUFFER_SIZE 160
#define MB64_STAR_PARAM_INSTANCE_MASK 0xFFu
#define MB64_CACHED_DISPLAY_LIST_NODE_LIMIT 48
#define oMb64ConveyorVerticalPush OBJECT_FIELD_S32(0x1B)

enum Mb64ObjectSupport {
    MB64_OBJECT_SPAWN,
    MB64_OBJECT_SKIP,
    MB64_OBJECT_UNSUPPORTED,
};

enum Mb64ModelSource {
    MB64_MODEL_EXTENDED,
    MB64_MODEL_LEVEL_SCRIPT,
    MB64_MODEL_NATIVE_GEO,
};

#define MB64_EXPECTED_BOBOMB_MODEL E_MODEL_BLACK_BOBOMB
#define MB64_EXPECTED_KING_BOBOMB_MODEL E_MODEL_KING_BOBOMB
#define MB64_EXPECTED_BOWSER_BOMB_MODEL E_MODEL_BOWSER_BOMB
#define MB64_EXPECTED_BOBOMB_BUDDY_MODEL E_MODEL_BOBOMB_BUDDY

#define o gCurrentObject

extern struct ObjectHitbox sExclamationBoxHitbox;

static bool mb64_extended_model_uses_compiled_geo(s32 extId);
static bool mb64_extended_model_uses_invisible_fallback(s32 extId);
static const GeoLayout *mb64_compiled_geo_for_extended(s32 extId);
static bool mb64_native_model_for_extended(s32 extId, u16 *model);
static bool mb64_loaded_native_model_for_extended(s32 extId, u16 *model);

struct Mb64ObjectAdapter {
    enum Mb64ObjectSupport support;
    s32 model;
    enum Mb64ModelSource modelSource;
    const BehaviorScript *behavior;
    u32 compatibilityFlags;
};

#define MB64_EXT_MODEL(model, behavior, compatibilityFlags) \
    { MB64_OBJECT_SPAWN, model, MB64_MODEL_EXTENDED, behavior, compatibilityFlags }

#define MB64_NATIVE_GEO(behavior, compatibilityFlags) \
    { MB64_OBJECT_SPAWN, MODEL_NONE, MB64_MODEL_NATIVE_GEO, behavior, compatibilityFlags }

#define MB64_NATIVE_GEO_MODEL(model, behavior, compatibilityFlags) \
    { MB64_OBJECT_SPAWN, model, MB64_MODEL_NATIVE_GEO, behavior, compatibilityFlags }

#define MB64_SKIP_OBJECT() \
    { MB64_OBJECT_SKIP, MODEL_NONE, MB64_MODEL_LEVEL_SCRIPT, NULL, 0 }

#define MB64_UNSUPPORTED_OBJECT() \
    { MB64_OBJECT_UNSUPPORTED, MODEL_NONE, MB64_MODEL_LEVEL_SCRIPT, NULL, 0 }

static struct Object *sSpawnedObjects[MB64_OBJECT_LIMIT];
static enum ModelExtendedId sSpawnedObjectVisualModels[MB64_OBJECT_LIMIT];
static const BehaviorScript *sSpawnedObjectExpectedBehaviors[MB64_OBJECT_LIMIT];
static s32 sSpawnedObjectExpectedTypes[MB64_OBJECT_LIMIT];
static u32 sSpawnedObjectInitialSyncIds[MB64_OBJECT_LIMIT];
static bool sSpawnedObjectNetworkFinalizeFailureLogged[MB64_OBJECT_LIMIT];
static u32 sSpawnedObjectCount = 0;
static struct Object *sRuntimeCoinVisualObjects[OBJECT_POOL_CAPACITY];
static enum ModelExtendedId sRuntimeCoinVisualModels[OBJECT_POOL_CAPACITY];
static u32 sRuntimeCoinVisualCount = 0;
static u32 sMb64TrackedObjectStalePrunes = 0;
static u32 sMb64LifecycleCleanupLastCount = 0;
static u32 sMb64LifecycleCleanupTotalCount = 0;
static u32 sMb64LifecycleReferencesClearedLastCount = 0;
static u8 sMb64PlayOnOff = FALSE;
static u16 sMb64BulletBillModel = MODEL_NONE;
static u16 sMb64PokeyHeadModel = MODEL_NONE;
static u16 sMb64PokeyBodyModel = MODEL_NONE;
static u16 sMb64WoodPlatModel = MODEL_NONE;
static u16 sMb64FatPlatModel = MODEL_NONE;
static u16 sMb64HammerModel = MODEL_NONE;
static struct Object *sMb64E2eBulletBillDisplay = NULL;
static struct Object *sMb64E2eBulletBillCompare[4] = { NULL };
static struct Object *sMb64E2eStaticCatalog[16] = { NULL };
static struct Object *sMb64E2eBadgeCatalog[MB64_BTCM_BADGE_COUNT] = { NULL };

enum {
    MB64_BADGE_CATALOG_FACE_CAMERA_YAW = 0x2000,
};

static const f32 sMb64BadgeCatalogInvSqrtTwo = 0.70710678f;
static struct Object *sMb64E2eBigChillBully = NULL;
static struct Object *sMb64E2eBigBully = NULL;
static struct Object *sMb64E2eConveyor = NULL;
static struct Object *sMb64E2eGreenCoinFocus = NULL;
static struct Waypoint sMb64Trajectories[MB64_TRAJECTORY_COUNT][MB64_TRAJECTORY_WAYPOINTS];
static u32 sMb64ExclamationBoxContentSpawns = 0;
static u8 sMb64ExclamationBoxGame = MB64_GAME_VANILLA;
static struct Mb64ObjectSpawnDiagnostics sLastSpawnDiagnostics = { 0 };
static struct Mb64RenderGuardDiagnostics sMb64RenderGuardDiagnostics = { 0 };

struct Mb64RenderGuardAuditRecord {
    const struct Object *object;
    const struct Object *parent;
    const BehaviorScript *behavior;
    const void *modelGraph;
};

static struct Mb64RenderGuardAuditRecord sMb64RenderGuardAuditRecords[OBJECT_POOL_CAPACITY];
static struct Mb64RenderGuardAuditRecord sMb64RenderGuardFallbackRecord;

struct Mb64CachedDisplayListNode {
    const Gfx *displayList;
    u8 layer;
    u8 initialized;
    struct GraphNodeDisplayList node;
};

static struct Mb64CachedDisplayListNode sCachedDisplayListNodes[MB64_CACHED_DISPLAY_LIST_NODE_LIMIT];

static bool mb64_extended_model_requires_dynamic_load(s32 extId);
static u16 mb64_resolve_extended_model(s32 extId);

static const struct Mb64ObjectAdapter sAdapters[MB64_OBJECT_TYPE_COUNT] = {
    [MB64_OBJECT_TYPE_SETTINGS] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_1] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_STAR] = MB64_EXT_MODEL(E_MODEL_STAR, bhvStar, 0),
    [MB64_OBJECT_TYPE_RED_COIN_STAR] = MB64_EXT_MODEL(E_MODEL_TRANSPARENT_STAR, bhvHiddenRedCoinStar, 0),
    [MB64_OBJECT_TYPE_GOOMBA] = MB64_EXT_MODEL(E_MODEL_GOOMBA, bhvGoomba, 0),
    [MB64_OBJECT_TYPE_BIG_GOOMBA] = MB64_EXT_MODEL(E_MODEL_GOOMBA, bhvGoomba, 0),
    [MB64_OBJECT_TYPE_TINY_GOOMBA] = MB64_EXT_MODEL(E_MODEL_GOOMBA, bhvGoomba, 0),
    [MB64_OBJECT_TYPE_PIRANHA_PLANT] = MB64_EXT_MODEL(E_MODEL_PIRANHA_PLANT, bhvPiranhaPlant, 0),
    [MB64_OBJECT_TYPE_BIG_PIRANHA_PLANT] = MB64_EXT_MODEL(E_MODEL_PIRANHA_PLANT, bhvMb64FirePiranhaPlantBig, 0),
    [MB64_OBJECT_TYPE_TINY_PIRANHA_PLANT] = MB64_EXT_MODEL(E_MODEL_PIRANHA_PLANT, bhvFirePiranhaPlant, 0),
    [MB64_OBJECT_TYPE_KOOPA] = MB64_EXT_MODEL(E_MODEL_KOOPA_WITH_SHELL, bhvKoopa, 0),
    [MB64_OBJECT_TYPE_COIN] = MB64_EXT_MODEL(E_MODEL_YELLOW_COIN, bhvYellowCoin, 0),
    [MB64_OBJECT_TYPE_GREEN_COIN] = MB64_NATIVE_GEO(bhvMb64GreenCoin, 0),
    [MB64_OBJECT_TYPE_RED_COIN] = MB64_EXT_MODEL(E_MODEL_RED_COIN, bhvRedCoin, 0),
    [MB64_OBJECT_TYPE_BLUE_COIN] = MB64_EXT_MODEL(E_MODEL_BLUE_COIN, bhvHiddenBlueCoin, 0),
    [MB64_OBJECT_TYPE_BLUE_COIN_SWITCH] = MB64_EXT_MODEL(E_MODEL_BLUE_COIN_SWITCH, bhvBlueCoinSwitch, 0),
    [MB64_OBJECT_TYPE_NOTEBLOCK] = MB64_NATIVE_GEO(bhvMb64Noteblock, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_BOBOMB] = MB64_EXT_MODEL(MB64_EXPECTED_BOBOMB_MODEL, bhvBobomb, 0),
    [MB64_OBJECT_TYPE_CHUCKYA] = MB64_EXT_MODEL(E_MODEL_CHUCKYA, bhvChuckya, 0),
    [MB64_OBJECT_TYPE_BULLY] = MB64_EXT_MODEL(E_MODEL_BULLY, bhvSmallBully, 0),
    [MB64_OBJECT_TYPE_CHILL_BULLY] = MB64_EXT_MODEL(E_MODEL_CHILL_BULLY, bhvSmallChillBully, 0),
    [MB64_OBJECT_TYPE_BULLET_BILL] = MB64_EXT_MODEL(E_MODEL_MB64_BILL_MAKER, bhvMb64BulletBillCannon, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_HEAVE_HO] = MB64_EXT_MODEL(E_MODEL_HEAVE_HO, bhvHeaveHo, 0),
    [MB64_OBJECT_TYPE_MOTOS] = MB64_EXT_MODEL(E_MODEL_MAKER_MOTOS, bhvMb64Motos, 0),
    [MB64_OBJECT_TYPE_TREE] = MB64_NATIVE_GEO_MODEL(E_MODEL_MAKER_TREE_1, bhvTree, MB64_OBJ_TREE_VARIANT),
    [MB64_OBJECT_TYPE_EXCL_BOX] = MB64_NATIVE_GEO(bhvMb64ExclamationBox, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_MARIO_SPAWN] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_REX] = MB64_EXT_MODEL(E_MODEL_REX, bhvMb64Rex, 0),
    [MB64_OBJECT_TYPE_PODOBOO] = MB64_EXT_MODEL(E_MODEL_PODOBOO, bhvMb64Podoboo, 0),
    [MB64_OBJECT_TYPE_CRABLET] = MB64_EXT_MODEL(E_MODEL_MAKER_CRABLET, bhvMb64Crablet, 0),
    [MB64_OBJECT_TYPE_HAMMER_BRO] = MB64_EXT_MODEL(E_MODEL_HAMMER_BRO, bhvMb64HammerBro, 0),
    [MB64_OBJECT_TYPE_FIRE_BRO] = MB64_EXT_MODEL(E_MODEL_HAMMER_BRO, bhvMb64FireBro, 0),
    [MB64_OBJECT_TYPE_CHICKEN] = MB64_EXT_MODEL(E_MODEL_MAKER_CHICKEN, bhvMb64Chicken, 0),
    [MB64_OBJECT_TYPE_PHANTASM] = MB64_EXT_MODEL(E_MODEL_MARIO, bhvMb64Phantasm, 0),
    [MB64_OBJECT_TYPE_WARP_PIPE] = MB64_EXT_MODEL(E_MODEL_MAKER_PIPE, bhvStaticObject, 0),
    [MB64_OBJECT_TYPE_BADGE] = MB64_EXT_MODEL(E_MODEL_BADGE, bhvMb64Badge, 0),
    [MB64_OBJECT_TYPE_KING_BOBOMB] = MB64_EXT_MODEL(MB64_EXPECTED_KING_BOBOMB_MODEL, bhvKingBobomb, 0),
    [MB64_OBJECT_TYPE_KING_WHOMP] = MB64_EXT_MODEL(E_MODEL_WHOMP, bhvWhompKingBoss, 0),
    [MB64_OBJECT_TYPE_BIG_BOO] = MB64_EXT_MODEL(E_MODEL_BOO, bhvBalconyBigBoo, 0),
    [MB64_OBJECT_TYPE_BIG_BULLY] = MB64_EXT_MODEL(E_MODEL_BULLY, bhvBigBully, 0),
    [MB64_OBJECT_TYPE_BIG_CHILL_BULLY] = MB64_EXT_MODEL(E_MODEL_CHILL_BULLY, bhvBigChillBully, 0),
    [MB64_OBJECT_TYPE_WIGGLER] = MB64_EXT_MODEL(E_MODEL_WIGGLER_HEAD, bhvWigglerHead, 0),
    [MB64_OBJECT_TYPE_BOWSER] = MB64_EXT_MODEL(E_MODEL_BOWSER, bhvBowser, 0),
    [MB64_OBJECT_TYPE_PLATFORM_TRACK] = MB64_NATIVE_GEO(bhvPlatformOnTrack, 0),
    [MB64_OBJECT_TYPE_PLATFORM_LOOPING] = MB64_NATIVE_GEO(bhvMb64LoopingPlatform, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_BOWLING_BALL] = MB64_EXT_MODEL(E_MODEL_BOWLING_BALL, bhvBobBowlingBallSpawner, 0),
    [MB64_OBJECT_TYPE_KOOPA_THE_QUICK] = MB64_EXT_MODEL(E_MODEL_KOOPA_WITH_SHELL, bhvKoopa, 0),
    [MB64_OBJECT_TYPE_PURPLE_SWITCH] = MB64_EXT_MODEL(E_MODEL_PURPLE_SWITCH, bhvMb64FloorSwitchHiddenObjects, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_TIMED_BOX] = MB64_EXT_MODEL(E_MODEL_BREAKABLE_BOX, bhvMb64HiddenObject, 0),
    [MB64_OBJECT_TYPE_RECOVERY_HEART] = MB64_EXT_MODEL(E_MODEL_HEART, bhvRecoveryHeart, 0),
    [MB64_OBJECT_TYPE_TEST_MARIO] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_THWOMP] = MB64_EXT_MODEL(E_MODEL_THWOMP, bhvThwomp, 0),
    [MB64_OBJECT_TYPE_WHOMP] = MB64_EXT_MODEL(E_MODEL_WHOMP, bhvSmallWhomp, 0),
    [MB64_OBJECT_TYPE_GRINDEL] = MB64_EXT_MODEL(E_MODEL_MAKER_GRINDEL, bhvGrindel, 0),
    [MB64_OBJECT_TYPE_LAKITU] = MB64_EXT_MODEL(E_MODEL_ENEMY_LAKITU, bhvEnemyLakitu, 0),
    [MB64_OBJECT_TYPE_FLY_GUY] = MB64_EXT_MODEL(E_MODEL_FLYGUY, bhvFlyGuy, 0),
    [MB64_OBJECT_TYPE_SNUFIT] = MB64_EXT_MODEL(E_MODEL_SNUFIT, bhvSnufit, 0),
    [MB64_OBJECT_TYPE_AMP] = MB64_EXT_MODEL(E_MODEL_AMP, bhvCirclingAmp, 0),
    [MB64_OBJECT_TYPE_BOO] = MB64_EXT_MODEL(E_MODEL_BOO, bhvBoo, 0),
    [MB64_OBJECT_TYPE_MR_I] = MB64_EXT_MODEL(E_MODEL_MR_I, bhvMrI, 0),
    [MB64_OBJECT_TYPE_SCUTTLEBUG] = MB64_EXT_MODEL(E_MODEL_SCUTTLEBUG, bhvScuttlebug, 0),
    [MB64_OBJECT_TYPE_BOWSER_BOMB] = MB64_EXT_MODEL(MB64_EXPECTED_BOWSER_BOMB_MODEL, bhvBowserBomb, 0),
    [MB64_OBJECT_TYPE_FIRE_SPINNER] = MB64_EXT_MODEL(E_MODEL_MAKER_FIREBAR, bhvMb64FireSpinner, 0),
    [MB64_OBJECT_TYPE_COIN_FORMATION] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_RED_FLAME] = MB64_EXT_MODEL(E_MODEL_RED_FLAME, bhvFlame, 0),
    [MB64_OBJECT_TYPE_BLUE_FLAME] = MB64_EXT_MODEL(E_MODEL_BLUE_FLAME, bhvFlame, 0),
    [MB64_OBJECT_TYPE_FIRE_SPITTER] = MB64_EXT_MODEL(E_MODEL_BOWLING_BALL, bhvFireSpitter, 0),
    [MB64_OBJECT_TYPE_FLAMETHROWER] = MB64_EXT_MODEL(E_MODEL_MAKER_FLAMETHROWER, bhvMb64Flamethrower, 0),
    [MB64_OBJECT_TYPE_SPINDRIFT] = MB64_EXT_MODEL(E_MODEL_SPINDRIFT, bhvSpindrift, 0),
    [MB64_OBJECT_TYPE_MR_BLIZZARD] = MB64_EXT_MODEL(E_MODEL_MR_BLIZZARD, bhvMrBlizzard, 0),
    [MB64_OBJECT_TYPE_MONEYBAG] = MB64_EXT_MODEL(E_MODEL_MONEYBAG, bhvMoneybagHidden, 0),
    [MB64_OBJECT_TYPE_SKEETER] = MB64_EXT_MODEL(E_MODEL_SKEETER, bhvSkeeter, 0),
    [MB64_OBJECT_TYPE_POKEY] = MB64_EXT_MODEL(E_MODEL_MAKER_POKEY_HEAD, bhvMb64Pokey, 0),
    [MB64_OBJECT_TYPE_BBOX_SMALL] = MB64_EXT_MODEL(E_MODEL_BREAKABLE_BOX_SMALL, bhvMb64BreakableBoxSmall, 0),
    [MB64_OBJECT_TYPE_BBOX_NORMAL] = MB64_NATIVE_GEO(bhvMb64BreakableBox, 0),
    [MB64_OBJECT_TYPE_BBOX_CRAZY] = MB64_EXT_MODEL(E_MODEL_BREAKABLE_BOX_SMALL, bhvJumpingBox, 0),
    [MB64_OBJECT_TYPE_DIAMOND] = MB64_EXT_MODEL(E_MODEL_WDW_WATER_LEVEL_DIAMOND, bhvWaterLevelDiamond, 0),
    [MB64_OBJECT_TYPE_SIGN] = MB64_EXT_MODEL(E_MODEL_WOODEN_SIGNPOST, bhvMessagePanel, 0),
    [MB64_OBJECT_TYPE_BUDDY] = MB64_EXT_MODEL(MB64_EXPECTED_BOBOMB_BUDDY_MODEL, bhvBobombBuddy, 0),
    [MB64_OBJECT_TYPE_BUTTON] = MB64_NATIVE_GEO(bhvMb64OnOffButton, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_ON_OFF_BLOCK] = MB64_NATIVE_GEO(bhvMb64OnOffBlock, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_WOODPLAT] = MB64_NATIVE_GEO(bhvMb64WoodPlat, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_RFBOX] = MB64_NATIVE_GEO(bhvMb64BreakableBoxRf, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_CULL_PREVIEW] = MB64_SKIP_OBJECT(),
    [MB64_OBJECT_TYPE_SHOWRUNNER] = MB64_EXT_MODEL(E_MODEL_MAKER_SHOWRUNNER, bhvMb64Showrunner, 0),
    [MB64_OBJECT_TYPE_CROWBAR] = MB64_EXT_MODEL(E_MODEL_MAKER_CROWBAR, bhvMb64CrowbarPower, 0),
    [MB64_OBJECT_TYPE_MASK] = MB64_EXT_MODEL(E_MODEL_MAKER_MASK, bhvMb64BMask, 0),
    [MB64_OBJECT_TYPE_TOAD] = MB64_EXT_MODEL(E_MODEL_MAKER_TOAD, bhvMb64Toad, 0),
    [MB64_OBJECT_TYPE_TUXIE] = MB64_EXT_MODEL(E_MODEL_MAKER_TUXIE, bhvMb64Tuxie, 0),
    [MB64_OBJECT_TYPE_UKIKI] = MB64_EXT_MODEL(E_MODEL_MAKER_UKIKI, bhvMb64Ukiki, 0),
    [MB64_OBJECT_TYPE_MOLEMAN] = MB64_EXT_MODEL(E_MODEL_MAKER_MOLEMAN, bhvMb64Moleman, 0),
    [MB64_OBJECT_TYPE_COBIE] = MB64_EXT_MODEL(E_MODEL_MAKER_COBIE, bhvMb64Cobie, 0),
    [MB64_OBJECT_TYPE_CONVEYOR] = MB64_NATIVE_GEO(bhvMb64Conveyor, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_TIMEDBLOCK] = MB64_NATIVE_GEO(bhvMb64TimedBlock, MB64_OBJ_MAKER_SCALE),
    [MB64_OBJECT_TYPE_TRIGGER] = MB64_EXT_MODEL(E_MODEL_MAKER_IMBUE_TRIGGER, bhvStaticObject, 0),
    [MB64_OBJECT_TYPE_TRIGGER_STAR] = MB64_EXT_MODEL(E_MODEL_TRANSPARENT_STAR, bhvHiddenStar, 0),
};

STATIC_ASSERT(ARRAY_COUNT(sAdapters) == MB64_OBJECT_TYPE_COUNT, "MB64 object adapter table must cover every MB64 object type");
STATIC_ASSERT(MB64_EXPECTED_BOBOMB_MODEL == E_MODEL_BLACK_BOBOMB, "MB64 bob-omb must use the black bob-omb model asset");
STATIC_ASSERT(MB64_EXPECTED_KING_BOBOMB_MODEL == E_MODEL_KING_BOBOMB, "MB64 King Bob-omb must use the King Bob-omb model asset");
STATIC_ASSERT(MB64_EXPECTED_BOWSER_BOMB_MODEL == E_MODEL_BOWSER_BOMB, "MB64 Bowser bomb must use the Bowser bomb model asset");
STATIC_ASSERT(MB64_EXPECTED_BOBOMB_BUDDY_MODEL == E_MODEL_BOBOMB_BUDDY, "MB64 Bob-omb buddy must use the Bob-omb buddy model asset");
STATIC_ASSERT(MB64_BULLY_SIZE_SMALL == BULLY_BP_SIZE_SMALL, "MB64 small bully size must match CoopDx bully behavior param");
STATIC_ASSERT(MB64_BULLY_SIZE_BIG == BULLY_BP_SIZE_BIG, "MB64 big bully size must match CoopDx bully behavior param");
STATIC_ASSERT(MB64_BULLY_SUBTYPE_GENERIC == BULLY_STYPE_GENERIC, "MB64 generic bully subtype must match CoopDx bully subtype");
STATIC_ASSERT(MB64_BULLY_SUBTYPE_CHILL == BULLY_STYPE_CHILL, "MB64 chill bully subtype must match CoopDx bully subtype");

static const mb64_object_spec_t *mb64_adapter_spec(const struct Mb64ObjectAdapter *adapter) {
    if (adapter == NULL || adapter < sAdapters || adapter >= sAdapters + ARRAY_COUNT(sAdapters)) {
        return NULL;
    }
    return mb64_object_catalog_get((u32) (adapter - sAdapters));
}

static const char *mb64_adapter_name(const struct Mb64ObjectAdapter *adapter) {
    const mb64_object_spec_t *spec = mb64_adapter_spec(adapter);
    return spec != NULL ? spec->name : NULL;
}

static f32 mb64_adapter_y_offset(const struct Mb64ObjectAdapter *adapter) {
    const mb64_object_spec_t *spec = mb64_adapter_spec(adapter);
    return spec != NULL ? spec->y_offset : 0.0f;
}

static f32 mb64_adapter_scale(const struct Mb64ObjectAdapter *adapter) {
    const mb64_object_spec_t *spec = mb64_adapter_spec(adapter);
    return spec != NULL ? spec->scale : 0.0f;
}

static u32 mb64_adapter_flags(const struct Mb64ObjectAdapter *adapter) {
    const mb64_object_spec_t *spec = mb64_adapter_spec(adapter);
    u32 flags = adapter != NULL ? adapter->compatibilityFlags : 0;
    if (spec != NULL && (spec->flags & MB64_OBJECT_FLAG_BILLBOARD) != 0 &&
        (flags & MB64_OBJ_TREE_VARIANT) == 0) {
        flags |= MB64_OBJ_BILLBOARD;
    }
    return flags;
}

static u16 mb64_resolve_model(const mb64_obj_t *src, const struct Mb64ObjectAdapter *adapter);
static f32 mb64_object_x(u8 gridX);
static f32 mb64_object_y(u8 gridY, f32 yOffset);
static f32 mb64_object_z(u8 gridZ);
static struct Object *mb64_nearest_floor_switch_hidden_objects(void);
static void mb64_track_spawned_object(struct Object *obj, enum ModelExtendedId visualModel,
                                      const BehaviorScript *expectedBehavior, s32 expectedType);
static void mb64_clear_spawned_object_slot(u32 index);
static bool mb64_tracked_object_matches(u32 index);
static struct Object *mb64_tracked_object_at(u32 index);
static bool mb64_object_is_thwomp_family(const struct Object *obj);
static bool mb64_object_is_player_object(const struct Object *obj);

enum {
    MB64_TRACKED_OBJECT_COIN_FORMATION_PART = -1,
    MB64_TRACKED_OBJECT_POLE_STACK = -2,
    MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT = -3,
    MB64_TRACKED_OBJECT_RUNTIME_COIN = -4,
    MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN = -5,
    MB64_TRACKED_OBJECT_BULLET_BILL_CHILD = -6,
    MB64_TRACKED_OBJECT_RUNTIME_EFFECT = -7,
    MB64_TRACKED_OBJECT_RUNTIME_CHILD = -8,
};

static const char *mb64_imbue_name(u8 imbue) {
    switch (imbue) {
        case MB64_IMBUE_NONE: return "none";
        case MB64_IMBUE_STAR: return "star";
        case MB64_IMBUE_THREE_COINS: return "three_coins";
        case MB64_IMBUE_ONE_COIN: return "one_coin";
        case MB64_IMBUE_GREEN_COIN: return "green_coin";
        case MB64_IMBUE_BLUE_COIN: return "blue_coin";
        case MB64_IMBUE_RED_SWITCH: return "red_switch";
        case MB64_IMBUE_BLUE_SWITCH: return "blue_switch";
        case MB64_IMBUE_RED_COIN: return "red_coin";
        case MB64_IMBUE_TRIGGER: return "trigger";
        case MB64_IMBUE_CROWBAR: return "crowbar";
        case MB64_IMBUE_BULLET_MASK: return "bullet_bill_mask";
        default:
            return imbue >= MB64_IMBUE_BADGE_BASE ? "badge" : "unknown";
    }
}

static const char *mb64_tree_variant_name(u8 bparam) {
    switch (bparam) {
        case MB64_TREE_TYPE_BUBBLY: return "bubbly";
        case MB64_TREE_TYPE_PALM: return "palm";
        case MB64_TREE_TYPE_SPIKY: return "spiky";
        case MB64_TREE_TYPE_SNOWY: return "snow";
        case MB64_TREE_TYPE_FARM: return "farm";
        case MB64_TREE_TYPE_DEAD: return "dead";
        default: return "unknown";
    }
}

static bool mb64_object_type_is_goomba_variant(u8 type) {
    return type == MB64_OBJECT_TYPE_GOOMBA ||
        type == MB64_OBJECT_TYPE_BIG_GOOMBA ||
        type == MB64_OBJECT_TYPE_TINY_GOOMBA;
}

static bool mb64_object_type_is_koopa_variant(u8 type) {
    return type == MB64_OBJECT_TYPE_KOOPA;
}

static enum ModelExtendedId mb64_bully_model_for_variant(const mb64_bully_variant_t *variant) {
    if (variant == NULL) {
        return E_MODEL_NONE;
    }
    return variant->is_chill ? E_MODEL_CHILL_BULLY : E_MODEL_BULLY;
}

static void mb64_set_object_extended_model(struct Object *obj, enum ModelExtendedId extId) {
    if (obj == NULL || extId == E_MODEL_NONE) {
        return;
    }
    obj_set_model(obj, mb64_resolve_extended_model(extId));
}

static void mb64_apply_bully_variant_semantics(struct Object *obj, u8 type) {
    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type(type);
    if (obj == NULL || variant == NULL) {
        return;
    }

    enum ModelExtendedId model = mb64_bully_model_for_variant(variant);
    if (model != E_MODEL_NONE) {
        mb64_set_object_extended_model(obj, model);
    }
    obj->oBullySubtype = variant->subtype;
    obj->oBehParams2ndByte = variant->size_param;
}

static bool mb64_object_type_uses_hidden_star_dedup(u8 type) {
    return type == MB64_OBJECT_TYPE_RED_COIN_STAR ||
        type == MB64_OBJECT_TYPE_TRIGGER_STAR;
}

u32 mb64_objects_count_authored_stars(const mb64_level_t *lvl) {
    return mb64_level_play_star_count(lvl);
}

static u32 mb64_hidden_star_beh_params(const mb64_obj_t *src, u32 objectIndex, u8 starIndex) {
    const u32 bparam = src != NULL ? src->bparam : 0;
    const u32 type = src != NULL ? src->type : 0;
    return ((u32)starIndex << 24) |
        (bparam << 16) |
        (type << 8) |
        (objectIndex & MB64_STAR_PARAM_INSTANCE_MASK);
}

static const mb64_exclamation_box_content_t *mb64_current_exclamation_box_content(u8 bparam) {
    return mb64_exclamation_box_content(sMb64ExclamationBoxGame, bparam);
}

static enum ModelExtendedId mb64_exclamation_box_model_token(u8 model) {
    switch (model) {
        case MB64_EXCLAMATION_BOX_MODEL_WING_CAP:
            return E_MODEL_MARIOS_WING_CAP;
        case MB64_EXCLAMATION_BOX_MODEL_METAL_CAP:
            return E_MODEL_MARIOS_METAL_CAP;
        case MB64_EXCLAMATION_BOX_MODEL_VANISH_CAP:
            return E_MODEL_MARIOS_CAP;
        case MB64_EXCLAMATION_BOX_MODEL_KOOPA_SHELL:
            return E_MODEL_KOOPA_SHELL;
        case MB64_EXCLAMATION_BOX_MODEL_YELLOW_COIN:
            return E_MODEL_YELLOW_COIN;
        case MB64_EXCLAMATION_BOX_MODEL_GREEN_COIN:
            return E_MODEL_NONE;
        case MB64_EXCLAMATION_BOX_MODEL_ROCKET_BOOTS:
            return E_MODEL_MARIOS_WING_CAP;
        case MB64_EXCLAMATION_BOX_MODEL_VANETAL_CAP:
            return E_MODEL_MARIOS_CAP;
        case MB64_EXCLAMATION_BOX_MODEL_NONE:
        default:
            return E_MODEL_NONE;
    }
}

static const BehaviorScript *mb64_exclamation_box_behavior_token(u8 behavior) {
    switch (behavior) {
        case MB64_EXCLAMATION_BOX_BEHAVIOR_WING_CAP:
            return bhvWingCap;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_METAL_CAP:
            return bhvMetalCap;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_VANISH_CAP:
            return bhvVanishCap;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_KOOPA_SHELL:
            return bhvKoopaShell;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_SINGLE_COIN:
            return bhvSingleCoinGetsSpawned;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_THREE_COINS:
            return bhvThreeCoinsSpawn;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_TEN_COINS:
            return bhvTenCoinsSpawn;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_GREEN_COIN:
            return bhvMb64GreenCoin;
        case MB64_EXCLAMATION_BOX_BEHAVIOR_NONE:
        default:
            return NULL;
    }
}

static const char *mb64_exclamation_box_model_name(u8 model) {
    switch (model) {
        case MB64_EXCLAMATION_BOX_MODEL_WING_CAP: return "wing_cap";
        case MB64_EXCLAMATION_BOX_MODEL_METAL_CAP: return "metal_cap";
        case MB64_EXCLAMATION_BOX_MODEL_VANISH_CAP: return "vanish_cap";
        case MB64_EXCLAMATION_BOX_MODEL_KOOPA_SHELL: return "koopa_shell";
        case MB64_EXCLAMATION_BOX_MODEL_YELLOW_COIN: return "yellow_coin";
        case MB64_EXCLAMATION_BOX_MODEL_GREEN_COIN: return "green_coin";
        case MB64_EXCLAMATION_BOX_MODEL_ROCKET_BOOTS: return "rocket_boots";
        case MB64_EXCLAMATION_BOX_MODEL_VANETAL_CAP: return "vanetal_cap";
        case MB64_EXCLAMATION_BOX_MODEL_NONE: return "none";
        default: return "unknown";
    }
}

static const char *mb64_exclamation_box_content_name(u8 bparam) {
    const mb64_exclamation_box_content_t *content = mb64_current_exclamation_box_content(bparam);
    return content != NULL ? mb64_exclamation_box_model_name(content->model) : "unknown";
}

static bool mb64_exclamation_box_content_spawns_yellow_coins(const mb64_exclamation_box_content_t *content) {
    return content != NULL &&
        (content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_SINGLE_COIN ||
         content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_THREE_COINS ||
         content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_TEN_COINS);
}

static u32 mb64_exclamation_box_content_spawn_count(const mb64_exclamation_box_content_t *content) {
    if (content == NULL) {
        return 0;
    }
    if (mb64_exclamation_box_content_spawns_yellow_coins(content)) {
        return content->num_coins > 0 ? content->num_coins : 1;
    }
    return content->behavior != MB64_EXCLAMATION_BOX_BEHAVIOR_NONE ? 1 : 0;
}

static const char *mb64_onoff_color_name(u8 bparam) {
    switch (bparam) {
        case MB64_ONOFF_COLOR_RED: return "red";
        case MB64_ONOFF_COLOR_BLUE: return "blue";
        case MB64_ONOFF_RENDER_COLOR_YELLOW: return "yellow";
        default: return "unknown";
    }
}

static const char *mb64_coin_formation_shape_name(u8 bparam) {
    switch (bparam & MB64_COIN_FORMATION_SHAPE_MASK) {
        case MB64_COIN_FORMATION_SHAPE_HORIZONTAL_LINE: return "horizontal_line";
        case MB64_COIN_FORMATION_SHAPE_VERTICAL_LINE: return "vertical_line";
        case MB64_COIN_FORMATION_SHAPE_HORIZONTAL_RING: return "horizontal_ring";
        case MB64_COIN_FORMATION_SHAPE_VERTICAL_RING: return "vertical_ring";
        case MB64_COIN_FORMATION_SHAPE_ARROW: return "arrow";
        case MB64_COIN_FORMATION_SHAPE_RESERVOIR: return "reservoir";
        default: return "unknown";
    }
}

static const char *mb64_conveyor_shape_name(u8 bparam) {
    switch (mb64_conveyor_shape(bparam)) {
        case MB64_CONVEYOR_SHAPE_FLAT: return "full";
        case MB64_CONVEYOR_SHAPE_SLOPE: return "slope";
        case MB64_CONVEYOR_SHAPE_DOWNSLOPE: return "down_slope";
        default: return "half";
    }
}

static const char *mb64_conveyor_state_name(u8 bparam) {
    switch (mb64_conveyor_state(bparam)) {
        case MB64_CONVEYOR_STATE_RED: return "red";
        case MB64_CONVEYOR_STATE_BLUE: return "blue";
        default: return "neutral";
    }
}

static s32 mb64_trajectory_point_count(u8 pathIndex) {
    if (pathIndex >= MB64_TRAJECTORY_COUNT) {
        return -1;
    }

    s32 count = 0;
    while (count < MB64_TRAJECTORY_LENGTH &&
           sMb64Trajectories[pathIndex][count].flags != WAYPOINT_FLAGS_END) {
        count++;
    }
    return count;
}

static void mb64_object_semantic_summary(const mb64_obj_t *src, char *out, size_t outSize) {
    if (out == NULL || outSize == 0) {
        return;
    }
    out[0] = '\0';
    if (src == NULL) {
        snprintf(out, outSize, "semantic=invalid imbue_semantic=none");
        return;
    }

    const char *semantic = "none";
    switch (src->type) {
        case MB64_OBJECT_TYPE_TREE:
            snprintf(out, outSize, "semantic=tree_variant:%s imbue_semantic=%s",
                     mb64_tree_variant_name(src->bparam), mb64_imbue_name(src->imbue));
            return;
        case MB64_OBJECT_TYPE_EXCL_BOX: {
            const mb64_exclamation_box_content_t *content =
                mb64_current_exclamation_box_content(src->bparam);
            snprintf(out, outSize, "semantic=box_content:%s respawns=%d imbue_semantic=%s",
                     mb64_exclamation_box_content_name(src->bparam),
                     content != NULL && content->do_respawn ? 1 : 0,
                     mb64_imbue_name(src->imbue));
            return;
        }
        case MB64_OBJECT_TYPE_BUTTON:
        case MB64_OBJECT_TYPE_ON_OFF_BLOCK:
            snprintf(out, outSize, "semantic=onoff_color:%s imbue_semantic=%s",
                     mb64_onoff_color_name(src->bparam), mb64_imbue_name(src->imbue));
            return;
        case MB64_OBJECT_TYPE_WOODPLAT:
            snprintf(out, outSize, "semantic=woodplat_variant:%s height=%.1f imbue_semantic=%s",
                     src->bparam == MB64_WOODPLAT_FULL ? "full" : "thin",
                     mb64_woodplat_piece_height(src->bparam), mb64_imbue_name(src->imbue));
            return;
        case MB64_OBJECT_TYPE_CONVEYOR:
            snprintf(out, outSize, "semantic=conveyor_shape:%s conveyor_state:%s imbue_semantic=%s",
                     mb64_conveyor_shape_name(src->bparam),
                     mb64_conveyor_state_name(src->bparam), mb64_imbue_name(src->imbue));
            return;
        case MB64_OBJECT_TYPE_COIN_FORMATION:
            snprintf(out, outSize, "semantic=coin_formation:%s flying=%d imbue_semantic=%s",
                     mb64_coin_formation_shape_name(src->bparam),
                     (src->bparam & COIN_FORMATION_FLAG_FLYING) != 0 ? 1 : 0,
                     mb64_imbue_name(src->imbue));
            return;
        case MB64_OBJECT_TYPE_PLATFORM_TRACK:
        case MB64_OBJECT_TYPE_PLATFORM_LOOPING: {
            const s32 pointCount = mb64_trajectory_point_count(src->bparam);
            snprintf(out, outSize, "semantic=trajectory:path_%u points=%d valid=%d imbue_semantic=%s",
                     src->bparam, pointCount, pointCount >= 2 ? 1 : 0,
                     mb64_imbue_name(src->imbue));
            return;
        }
        case MB64_OBJECT_TYPE_TRIGGER:
        case MB64_OBJECT_TYPE_TRIGGER_STAR:
            semantic = "linked_trigger_pair";
            break;
        case MB64_OBJECT_TYPE_TIMED_BOX:
        case MB64_OBJECT_TYPE_TIMEDBLOCK:
            semantic = "timed_switch_link";
            break;
        default:
            break;
    }

    snprintf(out, outSize, "semantic=%s imbue_semantic=%s", semantic, mb64_imbue_name(src->imbue));
}

static const char *mb64_object_support_name(enum Mb64ObjectSupport support) {
    switch (support) {
        case MB64_OBJECT_SPAWN: return "spawn";
        case MB64_OBJECT_SKIP: return "skip";
        case MB64_OBJECT_UNSUPPORTED: return "unsupported";
        default: return "unknown";
    }
}

static const char *mb64_object_model_source_name(enum Mb64ModelSource source) {
    switch (source) {
        case MB64_MODEL_EXTENDED: return "extended";
        case MB64_MODEL_LEVEL_SCRIPT: return "level_script";
        case MB64_MODEL_NATIVE_GEO: return "native_geo";
        default: return "unknown";
    }
}

static bool mb64_object_is_star_trigger_source(const mb64_obj_t *src) {
    return src != NULL &&
        (src->type == MB64_OBJECT_TYPE_TRIGGER || src->imbue == MB64_IMBUE_TRIGGER);
}

static bool mb64_object_binding_log_enabled(void) {
    static s8 sEnabled = -1;
    if (sEnabled < 0) {
        sEnabled = getenv("MB64_OBJECT_BINDING_LOG") != NULL ? 1 : 0;
    }
    return sEnabled != 0;
}

static void mb64_log_object_binding(const mb64_obj_t *src, const struct Mb64ObjectAdapter *adapter,
                                    const char *decision, u16 resolvedModel, const struct Object *obj) {
    if (!mb64_object_binding_log_enabled()) {
        return;
    }

    const char *name = adapter != NULL && mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown";
    const enum Mb64ObjectSupport support = adapter != NULL ? adapter->support : MB64_OBJECT_UNSUPPORTED;
    const enum Mb64ModelSource modelSource = adapter != NULL ? adapter->modelSource : MB64_MODEL_LEVEL_SCRIPT;
    const s32 adapterModel = adapter != NULL ? adapter->model : MODEL_NONE;
    const s32 behaviorId = adapter != NULL && adapter->behavior != NULL
        ? (s32)get_id_from_behavior(adapter->behavior)
        : -1;
    const f32 adapterScale = adapter != NULL ? mb64_adapter_scale(adapter) : 0.0f;
    const f32 adapterYOffset = adapter != NULL ? mb64_adapter_y_offset(adapter) : 0.0f;
    const u32 adapterFlags = adapter != NULL ? mb64_adapter_flags(adapter) : 0;
    char semantic[MB64_OBJECT_SEMANTIC_BUFFER_SIZE];
    mb64_object_semantic_summary(src, semantic, sizeof(semantic));

    if (src == NULL) {
        printf("[MB64_OBJECT_BINDING] decision=%s type=invalid name=%s support=%s model_source=%s adapter_model=%d resolved_model=%u behavior_id=%d bparam=0 rot=0 imbue=0 %s grid=(0,0,0) world=(0.0,0.0,0.0) y_offset=%.2f scale=%.3f flags=0x%x object=%p\n",
               decision, name, mb64_object_support_name(support),
               mb64_object_model_source_name(modelSource), adapterModel, resolvedModel,
               behaviorId, semantic, adapterYOffset, adapterScale, adapterFlags, (const void *)obj);
        return;
    }

    printf("[MB64_OBJECT_BINDING] decision=%s type=%u name=%s support=%s model_source=%s adapter_model=%d resolved_model=%u behavior_id=%d bparam=%u rot=%u imbue=%u %s grid=(%u,%u,%u) world=(%.1f,%.1f,%.1f) y_offset=%.2f scale=%.3f flags=0x%x object=%p\n",
           decision, src->type, name, mb64_object_support_name(support),
           mb64_object_model_source_name(modelSource), adapterModel, resolvedModel,
           behaviorId, src->bparam, src->rot, src->imbue, semantic, src->x, src->y, src->z,
           mb64_object_x(src->x), mb64_object_y(src->y, adapterYOffset), mb64_object_z(src->z),
           adapterYOffset, adapterScale, adapterFlags, (const void *)obj);
}

static f32 mb64_object_x(u8 gridX) {
    return (((s32)gridX - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + MB64_TILE_HALF_SCALE_F;
}

static f32 mb64_object_y(u8 gridY, f32 yOffset) {
    return (((s32)gridY - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + yOffset;
}

static f32 mb64_object_z(u8 gridZ) {
    return (((s32)gridZ - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + MB64_TILE_HALF_SCALE_F;
}

static const mb64_tile_t *mb64_object_tile_at(const mb64_level_t *lvl, u8 x, s32 y, u8 z) {
    if (lvl == NULL || lvl->tiles == NULL || y < 0 || y >= MB64_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *tile = &lvl->tiles[i];
        if (tile->x == x && tile->y == (u8)y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

static bool mb64_object_tile_is_pole(const mb64_level_t *lvl, u8 x, s32 y, u8 z) {
    const mb64_tile_t *tile = mb64_object_tile_at(lvl, x, y, z);
    return tile != NULL && tile->type == TILE_TYPE_POLE;
}

static u32 mb64_spawn_pole_tile_stacks(const mb64_level_t *lvl, u32 *failed, u32 *dropped) {
    u32 spawned = 0;
    if (lvl == NULL || lvl->tiles == NULL || gMarioObject == NULL) {
        return 0;
    }

    for (u32 i = 0; i < lvl->header.tile_count; i++) {
        const mb64_tile_t *tile = &lvl->tiles[i];
        if (tile->type != TILE_TYPE_POLE) {
            continue;
        }
        if (mb64_object_tile_is_pole(lvl, tile->x, (s32)tile->y - 1, tile->z)) {
            continue;
        }

        s32 topY = tile->y;
        while (topY + 1 < MB64_GRID_SIZE && mb64_object_tile_is_pole(lvl, tile->x, topY + 1, tile->z)) {
            topY++;
        }

        if (sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
            if (dropped != NULL) {
                (*dropped)++;
            }
            continue;
        }

        struct Object *pole = spawn_object(gMarioObject, MODEL_NONE, bhvPoleGrabbing);
        if (pole == NULL) {
            if (failed != NULL) {
                (*failed)++;
            }
            continue;
        }

        const s32 height = (topY - (s32)tile->y + 1) * MB64_TILE_SCALE;
        s32 tenthHeightValue = height / 10;
        if (tenthHeightValue < 1) {
            tenthHeightValue = 1;
        } else if (tenthHeightValue > 255) {
            tenthHeightValue = 255;
        }
        const u8 tenthHeight = (u8)tenthHeightValue;
        pole->oPosX = mb64_object_x(tile->x);
        pole->oPosY = mb64_object_y(tile->y, 0.0f);
        pole->oPosZ = mb64_object_z(tile->z);
        pole->oHomeX = pole->oPosX;
        pole->oHomeY = pole->oPosY;
        pole->oHomeZ = pole->oPosZ;
        pole->oBehParams2ndByte = tenthHeight;
        pole->oBehParams = ((u32)tenthHeight << 16);
        pole->oInteractType = INTERACT_POLE;
        pole->coopFlags |= COOP_OBJ_FLAG_NON_SYNC;
        pole->hitboxRadius = 80.0f;
        pole->hitboxHeight = (f32)height;
        pole->oIntangibleTimer = 0;
        pole->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        pole->oDrawingDistance = 20000.0f;
        pole->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        pole->oMb64AuthoredType = MB64_TRACKED_OBJECT_POLE_STACK;
        mb64_track_spawned_object(pole, E_MODEL_NONE, bhvPoleGrabbing, MB64_TRACKED_OBJECT_POLE_STACK);
        spawned++;
    }

    if (spawned != 0) {
        printf("[MB64_OBJECTS] synthesized_pole_stacks=%u\n", spawned);
    }
    return spawned;
}

static s16 mb64_traj_coord_xz(u8 grid) {
    return (s16)((((s32)grid - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + MB64_TILE_HALF_SCALE_F);
}

static s16 mb64_traj_coord_y(u8 grid) {
    return (s16)((((s32)grid - MB64_GRID_CENTRE) * MB64_TILE_SCALE_F) + MB64_TILE_HALF_SCALE_F);
}

static const s16 sMb64CoinArrowPositions[][2] = {
    { 0, -150 }, { 0, -50 },  { 0, 50 },  { 0, 150 },
    { -50, 100 }, { -100, 50 }, { 50, 100 }, { 100, 50 },
};

static const s16 sMb64CoinReservoirPositions[][2] = {
    { -200, 0 }, { 200, 0 }, { 0, 200 }, { 0, -200 },
    { -100, 0 }, { 100, 0 }, { 0, 100 }, { 0, -100 },
};

static s16 mb64_coin_offset(f32 offset) {
    return (s16)(offset * MB64_MAKER_MODEL_SCALE);
}

static bool mb64_coin_formation_offset(s32 index, s32 shape, Vec3i pos) {
    pos[0] = 0;
    pos[1] = 0;
    pos[2] = 0;
    bool spawnCoin = true;

    switch (shape & MB64_COIN_FORMATION_SHAPE_MASK) {
        case MB64_COIN_FORMATION_SHAPE_VERTICAL_LINE:
            pos[1] = mb64_coin_offset(index << 7);
            if (index > 4) { spawnCoin = false; }
            break;
        case MB64_COIN_FORMATION_SHAPE_HORIZONTAL_RING:
            pos[0] = mb64_coin_offset(sins(index << 13) * 300.0f);
            pos[2] = mb64_coin_offset(coss(index << 13) * 300.0f);
            break;
        case MB64_COIN_FORMATION_SHAPE_VERTICAL_RING:
            pos[0] = mb64_coin_offset(coss(index << 13) * 200.0f);
            pos[1] = mb64_coin_offset(sins(index << 13) * 200.0f + 256.0f);
            break;
        case MB64_COIN_FORMATION_SHAPE_ARROW:
            pos[0] = mb64_coin_offset(sMb64CoinArrowPositions[index][0]);
            pos[2] = mb64_coin_offset(sMb64CoinArrowPositions[index][1]);
            break;
        case MB64_COIN_FORMATION_SHAPE_RESERVOIR:
            pos[0] = mb64_coin_offset(sMb64CoinReservoirPositions[index][0]);
            pos[2] = mb64_coin_offset(sMb64CoinReservoirPositions[index][1]);
            break;
        case MB64_COIN_FORMATION_SHAPE_HORIZONTAL_LINE:
        default:
            pos[2] = mb64_coin_offset(160.0f * (index - 2));
            if (index > 4) { spawnCoin = false; }
            break;
    }

    return spawnCoin;
}

static void mb64_place_coin_formation_part(struct Object *coin, const mb64_obj_t *src, const Vec3i rel) {
    const s16 yaw = (s16)(src->rot * 0x4000);
    coin->oFaceAnglePitch = 0;
    coin->oFaceAngleYaw = yaw;
    coin->oFaceAngleRoll = 0;
    coin->oMoveAnglePitch = 0;
    coin->oMoveAngleYaw = yaw;
    coin->oMoveAngleRoll = 0;
    coin->oPosX = mb64_object_x(src->x);
    coin->oPosY = mb64_object_y(src->y, 0.0f);
    coin->oPosZ = mb64_object_z(src->z);
    obj_set_parent_relative_pos(coin, rel[0], rel[1], rel[2]);
    obj_build_relative_transform(coin);
}

static enum ModelExtendedId mb64_coin_visual_model_for_type(u8 type) {
    switch (type) {
        case MB64_OBJECT_TYPE_COIN: return E_MODEL_YELLOW_COIN;
        case MB64_OBJECT_TYPE_RED_COIN: return E_MODEL_RED_COIN;
        default: return E_MODEL_NONE;
    }
}

static void mb64_track_spawned_object(struct Object *obj, enum ModelExtendedId visualModel,
                                      const BehaviorScript *expectedBehavior, s32 expectedType) {
    if (obj == NULL || sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
        return;
    }
    (void)mb64_network_prepare_initial_object(obj);
    sSpawnedObjects[sSpawnedObjectCount] = obj;
    sSpawnedObjectVisualModels[sSpawnedObjectCount] = visualModel;
    sSpawnedObjectExpectedBehaviors[sSpawnedObjectCount] = expectedBehavior;
    sSpawnedObjectExpectedTypes[sSpawnedObjectCount] = expectedType;
    sSpawnedObjectInitialSyncIds[sSpawnedObjectCount] =
        obj->oSyncID >= MB64_NETWORK_INITIAL_SYNC_ID_BASE &&
        obj->oSyncID <= MB64_NETWORK_INITIAL_SYNC_ID_LIMIT ? obj->oSyncID : 0;
    sSpawnedObjectNetworkFinalizeFailureLogged[sSpawnedObjectCount] = false;
    sSpawnedObjectCount++;
}

static void mb64_clear_spawned_object_slot(u32 index) {
    if (index >= MB64_OBJECT_LIMIT) {
        return;
    }
    sSpawnedObjects[index] = NULL;
    sSpawnedObjectVisualModels[index] = E_MODEL_NONE;
    sSpawnedObjectExpectedBehaviors[index] = NULL;
    sSpawnedObjectExpectedTypes[index] = 0;
    sSpawnedObjectInitialSyncIds[index] = 0;
    sSpawnedObjectNetworkFinalizeFailureLogged[index] = false;
}

static bool mb64_tracked_object_matches(u32 index) {
    if (index >= sSpawnedObjectCount) {
        return false;
    }
    struct Object *obj = sSpawnedObjects[index];
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }
    const BehaviorScript *expectedBehavior = sSpawnedObjectExpectedBehaviors[index];
    if (expectedBehavior != NULL && !obj_has_behavior(obj, expectedBehavior)) {
        if (!mb64_object_is_thwomp_family(obj)) {
            return false;
        }
    }
    if (obj->oMb64AuthoredType != sSpawnedObjectExpectedTypes[index]) {
        return false;
    }
    return true;
}

static struct Object *mb64_tracked_object_at(u32 index) {
    if (!mb64_tracked_object_matches(index)) {
        return NULL;
    }
    return sSpawnedObjects[index];
}

static u32 mb64_expand_coin_formation(const mb64_obj_t *src, u32 *failed, u32 *dropped) {
    const struct Mb64ObjectAdapter *coinAdapter = &sAdapters[MB64_OBJECT_TYPE_COIN];
    u16 model = mb64_resolve_model(src, coinAdapter);
    if (model == MODEL_ERROR_MODEL) {
        if (failed != NULL) { (*failed)++; }
        return 0;
    }

    u32 spawned = 0;
    for (s32 index = 0; index < 8; index++) {
        Vec3i rel;
        if (!mb64_coin_formation_offset(index, src->bparam, rel)) {
            continue;
        }
        if (sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
            if (dropped != NULL) { (*dropped)++; }
            continue;
        }

        struct Object *coin = spawn_object(gMarioObject, model, coinAdapter->behavior);
        if (coin != NULL) {
            coin->oBehParams2ndByte = index;
            coin->oBehParams = ((u32)index << 16);
            mb64_place_coin_formation_part(coin, src, rel);
            coin->oHomeX = coin->oPosX;
            coin->oHomeY = coin->oPosY;
            coin->oHomeZ = coin->oPosZ;
            vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
            obj_scale(coin, mb64_adapter_scale(coinAdapter));
            obj_set_billboard(coin);
            mb64_apply_authored_coin_visual(coin, coinAdapter);
            coin->oMb64AuthoredType = MB64_TRACKED_OBJECT_COIN_FORMATION_PART;
            mb64_track_spawned_object(coin, E_MODEL_YELLOW_COIN, coinAdapter->behavior,
                                      MB64_TRACKED_OBJECT_COIN_FORMATION_PART);
            spawned++;
        } else if (failed != NULL) {
            (*failed)++;
        }
    }
    return spawned;
}

static void mb64_prepare_trajectories(const mb64_level_t *lvl) {
    for (u32 path = 0; path < MB64_TRAJECTORY_COUNT; path++) {
        for (u32 point = 0; point < MB64_TRAJECTORY_WAYPOINTS; point++) {
            sMb64Trajectories[path][point].flags = WAYPOINT_FLAGS_END;
            vec3s_set(sMb64Trajectories[path][point].pos, 0, 0, 0);
        }
    }

    if (lvl == NULL) {
        return;
    }

    for (u32 path = 0; path < MB64_TRAJECTORY_COUNT; path++) {
        const mb64_traj_t *src = &lvl->trajectories[path * MB64_TRAJECTORY_LENGTH];
        u32 out = 0;
        for (; out < MB64_TRAJECTORY_LENGTH; out++) {
            if (src[out].t < 0) {
                break;
            }
            sMb64Trajectories[path][out].flags = 0;
            vec3s_set(sMb64Trajectories[path][out].pos,
                      mb64_traj_coord_xz(src[out].x),
                      mb64_traj_coord_y(src[out].y),
                      mb64_traj_coord_xz(src[out].z));
        }
        sMb64Trajectories[path][out].flags = WAYPOINT_FLAGS_END;
    }
}

static struct Waypoint *mb64_trajectory_for_object(const mb64_obj_t *src) {
    if (src == NULL || src->bparam >= MB64_TRAJECTORY_COUNT) {
        return NULL;
    }
    if (sMb64Trajectories[src->bparam][0].flags == WAYPOINT_FLAGS_END ||
        sMb64Trajectories[src->bparam][1].flags == WAYPOINT_FLAGS_END) {
        return NULL;
    }
    return sMb64Trajectories[src->bparam];
}

static bool mb64_objects_is_authored_bowling_ball_spawner(const struct Object *spawner) {
    return mb64_integration_is_active() && spawner != NULL &&
        spawner->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        spawner->oMb64AuthoredType == MB64_OBJECT_TYPE_BOWLING_BALL &&
        obj_has_behavior((struct Object *)spawner, bhvBobBowlingBallSpawner);
}

static struct Object *mb64_objects_bowling_ball_spawner(struct Object *ball) {
    if (ball == NULL || !obj_has_behavior(ball, bhvBowlingBall)) {
        return NULL;
    }
    struct Object *spawner = ball->parentObj;
    return mb64_objects_is_authored_bowling_ball_spawner(spawner) ? spawner : NULL;
}

static u32 sMb64BowlingBallsRetiredTotal = 0;
static u32 sMb64BowlingBallsRetiredPathEnd = 0;
static u32 sMb64BowlingBallsRetiredWall = 0;
static u32 sMb64BowlingBallsPeakLive = 0;

static int mb64_objects_follow_authored_path_xz(struct Object *obj, int *handled,
                                                f32 finalReachRadius) {
    if (handled != NULL) {
        *handled = FALSE;
    }
    if (obj == NULL || obj->oPathedStartWaypoint == NULL) {
        return PATH_NONE;
    }
    if (handled != NULL) {
        *handled = TRUE;
    }
    if (obj->oPathedPrevWaypointFlags == 0) {
        obj->oPathedPrevWaypoint = obj->oPathedStartWaypoint;
        obj->oPathedPrevWaypointFlags = WAYPOINT_FLAGS_INITIALIZED;
    }
    struct Waypoint *start = obj->oPathedStartWaypoint;
    struct Waypoint *previous = obj->oPathedPrevWaypoint;
    if (previous == NULL) {
        previous = start;
    }
    struct Waypoint *target = (previous + 1)->flags != WAYPOINT_FLAGS_END
        ? previous + 1 : start;
    obj->oPathedPrevWaypointFlags = previous->flags | WAYPOINT_FLAGS_INITIALIZED;

    const f32 dx = target->pos[0] - obj->oPosX;
    const f32 dy = target->pos[1] - obj->oPosY;
    const f32 dz = target->pos[2] - obj->oPosZ;
    obj->oPathedTargetYaw = atan2s(dz, dx);
    obj->oPathedTargetPitch = atan2s(sqrtf(sqr(dx) + sqr(dz)), -dy);
    const bool targetIsLast = (target + 1)->flags == WAYPOINT_FLAGS_END;
    const int status = targetIsLast && finalReachRadius > 0.0f
        ? mb64_path_follow_status_xz_with_radius(
            previous->pos[0], previous->pos[2], target->pos[0], target->pos[2],
            obj->oPosX, obj->oPosZ, TRUE, finalReachRadius)
        : mb64_path_follow_status_xz(
            previous->pos[0], previous->pos[2], target->pos[0], target->pos[2],
            obj->oPosX, obj->oPosZ, targetIsLast);
    if (status != MB64_PATH_NONE) {
        obj->oPathedPrevWaypoint = target;
    }
    return status;
}

int mb64_objects_follow_bowling_ball_path(struct Object *ball, int *handled) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL) {
        if (handled != NULL) {
            *handled = FALSE;
        }
        return PATH_NONE;
    }
    return mb64_objects_follow_authored_path_xz(ball, handled, 0.0f);
}

int mb64_objects_bowling_ball_should_retire(struct Object *ball,
                                            int pathReachedEnd,
                                            int hitWall) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL) {
        return pathReachedEnd;
    }
    /* MB64's object_step() writes oFloor/oFloorHeight/oFloorType before its
     * death-barrier check. CoopDx's stock object_step() keeps that result in a
     * private temporary, so synchronize the authored child here. */
    struct Surface *floor = NULL;
    ball->oFloorHeight = find_floor(
        ball->oPosX, ball->oPosY, ball->oPosZ, &floor);
    ball->oFloor = floor;
    ball->oFloorType = floor != NULL ? floor->type : 0;
    ball->oFloorRoom = floor != NULL ? floor->room : 0;
    const mb64_bowling_ball_config_t *config = mb64_bowling_ball_config();
    /* Match cur_obj_die_if_on_death_barrier() in MB64: a missing floor is
     * already out of bounds. Waiting for CoopDx's lower limit leaves objects
     * parked forever at its invalid-floor sentinel. */
    const bool outsidePlayableFloor = floor == NULL;
    const bool onDeathPlane = floor != NULL &&
        ball->oFloorType == SURFACE_DEATH_PLANE &&
        ball->oPosY < ball->oFloorHeight + config->death_barrier_clearance;
    const bool leftPlayableFloor = outsidePlayableFloor || onDeathPlane;
    if (!mb64_bowling_ball_should_retire(pathReachedEnd != 0,
                                         hitWall != 0,
                                         leftPlayableFloor)) {
        return FALSE;
    }
    sMb64BowlingBallsRetiredTotal++;
    if (pathReachedEnd) {
        sMb64BowlingBallsRetiredPathEnd++;
    }
    if (hitWall) {
        sMb64BowlingBallsRetiredWall++;
    }
    return TRUE;
}

int mb64_objects_bowling_ball_should_retire_after_initial_path(
    struct Object *ball, int pathReachedEnd) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL || !pathReachedEnd) {
        return FALSE;
    }
    sMb64BowlingBallsRetiredTotal++;
    sMb64BowlingBallsRetiredPathEnd++;
    return mb64_bowling_ball_should_retire(TRUE, FALSE, FALSE);
}

void mb64_objects_get_bowling_ball_retirement_diagnostics(
    struct Mb64BowlingBallRetirementDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    memset(diag, 0, sizeof(*diag));
    for (u32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (mb64_objects_is_authored_bowling_ball_spawner(obj)) {
            diag->controllers++;
        } else if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                   mb64_objects_bowling_ball_spawner(obj) != NULL) {
            diag->liveBalls++;
        }
    }
    if (diag->liveBalls > sMb64BowlingBallsPeakLive) {
        sMb64BowlingBallsPeakLive = diag->liveBalls;
    }
    diag->peakLiveBalls = sMb64BowlingBallsPeakLive;
    diag->retiredTotal = sMb64BowlingBallsRetiredTotal;
    diag->retiredPathEnd = sMb64BowlingBallsRetiredPathEnd;
    diag->retiredWall = sMb64BowlingBallsRetiredWall;
}

static struct Waypoint *mb64_objects_bowling_ball_trajectory_for_spawner(
    const struct Object *spawner) {
    const mb64_bowling_ball_config_t *config = mb64_bowling_ball_config();
    if (!mb64_objects_is_authored_bowling_ball_spawner(spawner) ||
        spawner->oBehParams2ndByte < 0 ||
        spawner->oBehParams2ndByte >= MB64_TRAJECTORY_COUNT ||
        mb64_trajectory_point_count((u8)spawner->oBehParams2ndByte) <
            config->minimum_waypoint_count) {
        return NULL;
    }
    return sMb64Trajectories[spawner->oBehParams2ndByte];
}

int mb64_objects_configure_bowling_ball_spawner(struct Object *spawner) {
    if (!mb64_objects_is_authored_bowling_ball_spawner(spawner)) {
        return FALSE;
    }

    const mb64_bowling_ball_config_t *config = mb64_bowling_ball_config();
    spawner->oBBallSpawnerMaxSpawnDist =
        mb64_objects_bowling_ball_trajectory_for_spawner(spawner) != NULL
            ? config->spawner_max_distance
            : 0.0f;
    spawner->oBBallSpawnerSpawnOdds = config->spawner_spawn_odds;
    spawner->oBBallSpawnerPeriodMinus1 = config->spawner_period_minus_one;
    if (config->hide_spawner) {
        spawner->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    return TRUE;
}

int mb64_objects_configure_bowling_ball_physics(struct Object *ball) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL) {
        return FALSE;
    }
    const mb64_bowling_ball_config_t *config = mb64_bowling_ball_config();
    /* Keep ownership stable if the controller dies before its child. Parent
     * pointers alone are unsafe once the object pool reuses the controller's
     * slot for an unrelated actor. */
    mb64_objects_mark_runtime_child(ball);
    ball->oGravity = config->gravity;
    ball->oFriction = config->friction;
    ball->oBuoyancy = config->buoyancy;
    ball->oWallHitboxRadius = config->wall_hitbox_radius;
    if (config->active_from_afar) {
        ball->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        ball->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    }
    return TRUE;
}

void mb64_objects_mark_runtime_child(struct Object *obj) {
    if (obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        obj->oMb64AuthoredType = MB64_TRACKED_OBJECT_RUNTIME_CHILD;
    }
}

int mb64_objects_is_runtime_child(const struct Object *obj) {
    return obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj->oMb64AuthoredType == MB64_TRACKED_OBJECT_RUNTIME_CHILD;
}

int mb64_objects_set_bowling_ball_waypoints(struct Object *ball) {
    struct Object *spawner = mb64_objects_bowling_ball_spawner(ball);
    if (spawner == NULL) {
        return FALSE;
    }
    struct Waypoint *path = mb64_objects_bowling_ball_trajectory_for_spawner(spawner);
    if (path == NULL) {
        ball->activeFlags = ACTIVE_FLAG_DEACTIVATED;
        return TRUE;
    }
    ball->oBehParams2ndByte = spawner->oBehParams2ndByte;
    ball->oPathedStartWaypoint = path;
    return TRUE;
}

int mb64_objects_set_bowling_ball_initial_velocity(struct Object *ball) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL) {
        return FALSE;
    }
    ball->oForwardVel = mb64_bowling_ball_config()->initial_forward_vel;
    return TRUE;
}

int mb64_objects_clamp_bowling_ball_velocity(struct Object *ball) {
    if (mb64_objects_bowling_ball_spawner(ball) == NULL) {
        return FALSE;
    }
    ball->oForwardVel = mb64_bowling_ball_clamped_forward_velocity(ball->oForwardVel);
    return TRUE;
}

s16 mb64_objects_bowling_ball_yaw_step(struct Object *ball, s16 fallbackStep) {
    return mb64_objects_bowling_ball_spawner(ball) != NULL
        ? (s16)mb64_bowling_ball_config()->yaw_approach_step
        : fallbackStep;
}

f32 mb64_objects_bowling_ball_exclusion_distance(struct Object *spawner, f32 fallbackDistance) {
    return mb64_objects_is_authored_bowling_ball_spawner(spawner)
        ? mb64_bowling_ball_config()->spawner_exclusion_distance
        : fallbackDistance;
}

struct Waypoint *mb64_objects_koopa_the_quick_trajectory(struct Object *koopa) {
    if (!mb64_integration_is_active() || koopa == NULL ||
        koopa->oMb64AuthoredType != MB64_OBJECT_TYPE_KOOPA_THE_QUICK ||
        koopa->oBehParams2ndByte >= MB64_TRAJECTORY_COUNT) {
        return NULL;
    }
    if (sMb64Trajectories[koopa->oBehParams2ndByte][0].flags == WAYPOINT_FLAGS_END ||
        sMb64Trajectories[koopa->oBehParams2ndByte][1].flags == WAYPOINT_FLAGS_END) {
        return NULL;
    }
    return sMb64Trajectories[koopa->oBehParams2ndByte];
}

s32 mb64_objects_koopa_the_quick_trajectory_index(struct Object *koopa, struct Waypoint *waypoint) {
    struct Waypoint *path = mb64_objects_koopa_the_quick_trajectory(koopa);
    if (path == NULL || waypoint == NULL) {
        return 0;
    }
    for (s32 i = 0; i < MB64_TRAJECTORY_WAYPOINTS; i++) {
        if (&path[i] == waypoint) {
            return i;
        }
        if (path[i].flags == WAYPOINT_FLAGS_END) {
            break;
        }
    }
    return 0;
}

static void mb64_objects_rotate_to_trajectory(struct Object *obj, struct Waypoint *path) {
    if (obj == NULL || path == NULL || path[0].flags == WAYPOINT_FLAGS_END ||
        path[1].flags == WAYPOINT_FLAGS_END) {
        return;
    }
    const s16 yaw = atan2s(path[1].pos[2] - path[0].pos[2],
                           path[1].pos[0] - path[0].pos[0]);
    obj->oFaceAngleYaw = yaw;
    obj->oMoveAngleYaw = yaw;
}

int mb64_objects_configure_koopa_the_quick(struct Object *koopa) {
    struct Waypoint *path = mb64_objects_koopa_the_quick_trajectory(koopa);
    if (path == NULL) {
        return 0;
    }

    s32 last = 0;
    while (last + 1 < MB64_TRAJECTORY_WAYPOINTS &&
           path[last + 1].flags != WAYPOINT_FLAGS_END) {
        last++;
    }

    smlua_model_util_store_in_slot(MODEL_KOOPA_FLAG, "koopa_flag_geo");
    struct Object *endpoint = spawn_object(koopa, MODEL_NONE, bhvKoopaRaceEndpoint);
    if (endpoint == NULL) {
        return 0;
    }
    endpoint->oPosX = path[last].pos[0];
    endpoint->oPosY = path[last].pos[1] - MB64_TILE_HALF_SCALE_F;
    endpoint->oPosZ = path[last].pos[2];
    endpoint->oHomeX = endpoint->oPosX;
    endpoint->oHomeY = endpoint->oPosY;
    endpoint->oHomeZ = endpoint->oPosZ;
    koopa->parentObj = endpoint;
    koopa->oKoopaMovementType = KOOPA_BP_KOOPA_THE_QUICK_BOB;
    koopa->oKoopaTheQuickRaceIndex = KOOPA_THE_QUICK_BOB_INDEX;
    koopa->oDrawingDistance = 20000.0f;
    mb64_objects_rotate_to_trajectory(koopa, path);
    return 1;
}

int mb64_objects_start_koopa_the_quick_race(struct Object *koopa) {
    struct Waypoint *path = mb64_objects_koopa_the_quick_trajectory(koopa);
    if (path == NULL) {
        return 0;
    }

    gMarioShotFromCannon = FALSE;
    koopa->oAction = KOOPA_THE_QUICK_ACT_RACE;
    koopa->oForwardVel = 0.0f;
    koopa->oPathedStartWaypoint = path;
    koopa->oPathedPrevWaypoint = path;
    koopa->oKoopaTurningAwayFromWall = FALSE;
    koopa->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    play_race_fanfare();
    return 1;
}

int mb64_objects_follow_koopa_the_quick_path(struct Object *koopa, int *handled) {
    if (mb64_objects_koopa_the_quick_trajectory(koopa) == NULL) {
        if (handled != NULL) {
            *handled = FALSE;
        }
        return PATH_NONE;
    }
    return mb64_objects_follow_authored_path_xz(
        koopa, handled, mb64_koopa_race_finish_radius());
}

int mb64_objects_finish_koopa_the_quick_at_endpoint(struct Object *koopa) {
    struct Waypoint *path = mb64_objects_koopa_the_quick_trajectory(koopa);
    if (path == NULL || koopa->parentObj == NULL ||
        koopa->oAction != KOOPA_THE_QUICK_ACT_RACE) {
        return 0;
    }
    const f32 dx = koopa->parentObj->oPosX - koopa->oPosX;
    const f32 dz = koopa->parentObj->oPosZ - koopa->oPosZ;
    const f32 finishRadius = mb64_koopa_race_finish_radius();
    if (dx * dx + dz * dz >= finishRadius * finishRadius) {
        return 0;
    }
    s32 last = 0;
    while (last + 1 < MB64_TRAJECTORY_WAYPOINTS &&
           path[last + 1].flags != WAYPOINT_FLAGS_END) {
        last++;
    }
    koopa->oPathedPrevWaypoint = &path[last];
    koopa->oAction = KOOPA_THE_QUICK_ACT_DECELERATE;
    koopa->parentObj->oKoopaRaceEndpointKoopaFinished = TRUE;
    return 1;
}

int mb64_objects_koopa_the_quick_reward_star_pos(struct Object *koopa, Vec3f out) {
    if (out == NULL || mb64_objects_koopa_the_quick_trajectory(koopa) == NULL) {
        return 0;
    }
    vec3f_set(out,
              koopa->oPosX + sins(koopa->oFaceAngleYaw) * 200.0f,
              koopa->oPosY + 400.0f,
              koopa->oPosZ + coss(koopa->oFaceAngleYaw) * 200.0f);
    return 1;
}

static bool mb64_object_uses_extended_model(const struct Object *obj, s32 extId) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }

    const u16 model = mb64_resolve_extended_model(extId);
    struct GraphNode *expected = dynos_model_get_geo(model);
    return expected != NULL && obj->header.gfx.sharedChild != NULL &&
        (obj->header.gfx.sharedChild == expected ||
         obj->header.gfx.sharedChild->georef == expected->georef);
}

u32 mb64_objects_enemy_lakitu_projectile_model(struct Object *lakitu, u32 fallbackModel) {
    if (lakitu == NULL ||
        !mb64_integration_is_active() ||
        lakitu->oMb64AuthoredType != MB64_OBJECT_TYPE_LAKITU) {
        return fallbackModel;
    }

    const u16 model = mb64_resolve_extended_model(E_MODEL_SPINY_BALL);
    return model != MODEL_NONE && model != MODEL_ERROR_MODEL ? model : fallbackModel;
}

u32 mb64_objects_snufit_projectile_model(struct Object *snufit, u32 fallbackModel) {
    if (snufit == NULL || !mb64_integration_is_active() ||
        snufit->oMb64AuthoredType != MB64_OBJECT_TYPE_SNUFIT) {
        return fallbackModel;
    }
    const mb64_child_model_dependency_t *dependency =
        mb64_object_child_model_dependency(MB64_OBJECT_TYPE_SNUFIT, 0);
    if (dependency == NULL || dependency->model != MB64_CHILD_MODEL_BOWLING_BALL) {
        return fallbackModel;
    }
    const u16 model = mb64_resolve_extended_model(E_MODEL_BOWLING_BALL);
    return model != MODEL_NONE && model != MODEL_ERROR_MODEL ? model : fallbackModel;
}

int mb64_objects_snufit_projectile_uses_expected_model(struct Object *projectile) {
    return mb64_object_uses_extended_model(projectile, E_MODEL_BOWLING_BALL);
}

int mb64_objects_snufit_uses_expected_model(struct Object *snufit) {
    return snufit != NULL && snufit->oMb64AuthoredType == MB64_OBJECT_TYPE_SNUFIT &&
        mb64_object_uses_extended_model(snufit, E_MODEL_SNUFIT);
}

int mb64_objects_motos_uses_expected_model(struct Object *motos) {
    return motos != NULL && motos->oMb64AuthoredType == MB64_OBJECT_TYPE_MOTOS &&
        mb64_object_uses_extended_model(motos, E_MODEL_MAKER_MOTOS);
}

int mb64_objects_enemy_lakitu_uses_expected_model(struct Object *lakitu) {
    return lakitu != NULL &&
        lakitu->oMb64AuthoredType == MB64_OBJECT_TYPE_LAKITU &&
        mb64_object_uses_extended_model(lakitu, E_MODEL_ENEMY_LAKITU);
}

int mb64_objects_enemy_lakitu_projectile_uses_expected_model(struct Object *projectile) {
    return mb64_object_uses_extended_model(projectile, E_MODEL_SPINY_BALL);
}

int mb64_objects_enemy_lakitu_projectile_uses_yoshi_model(struct Object *projectile) {
    return mb64_object_uses_extended_model(projectile, E_MODEL_YOSHI);
}

int mb64_objects_boo_uses_expected_model(struct Object *boo) {
    return boo != NULL &&
        mb64_object_type_is_boo_variant((u8)boo->oMb64AuthoredType) &&
        mb64_object_uses_extended_model(boo, E_MODEL_BOO);
}

int mb64_objects_scuttlebug_uses_expected_model(struct Object *scuttlebug) {
    return scuttlebug != NULL &&
        scuttlebug->oMb64AuthoredType == MB64_OBJECT_TYPE_SCUTTLEBUG &&
        mb64_object_uses_extended_model(scuttlebug, E_MODEL_SCUTTLEBUG);
}

int mb64_objects_tree_uses_expected_model(struct Object *tree) {
    if (tree == NULL || tree->oMb64AuthoredType != MB64_OBJECT_TYPE_TREE) {
        return false;
    }
    const Gfx *displayList = mb64_tree_display_list_for_param(tree->oBehParams2ndByte);
    struct GraphNodeDisplayList *expected = mb64_cached_display_list_node(displayList, LAYER_ALPHA);
    return expected != NULL && tree->header.gfx.sharedChild == (struct GraphNode *) expected;
}

static bool sMb64DialogIdsInitialized = false;
static s32 sMb64DialogIds[256];

static void mb64_objects_init_dialog_ids(void) {
    if (sMb64DialogIdsInitialized) {
        return;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64DialogIds); i++) {
        sMb64DialogIds[i] = DIALOG_NONE;
    }
    sMb64DialogIdsInitialized = true;
}

s32 mb64_objects_dialog_id(u8 selector) {
    switch (selector) {
        case MB64_DIALOG_SELECTOR_DEFAULT: return DIALOG_000;
        case MB64_DIALOG_SELECTOR_TUXIE_LOST_BABY: return DIALOG_020;
        default: break;
    }
    const mb64_dialog_descriptor_t *descriptor =
        mb64_dialog_descriptor_for_selector(selector);
    if (descriptor == NULL) {
        return DIALOG_NONE;
    }

    mb64_objects_init_dialog_ids();
    s32 dialogId = sMb64DialogIds[selector];
    struct DialogEntry *dialog = dialog_table_get(dialogId);
    if (dialog != NULL && dialog->text != NULL &&
        strcmp(dialog->text, descriptor->text) == 0) {
        return dialogId;
    }

    dialogId = smlua_text_utils_allocate_dialog();
    if (dialogId == DIALOG_NONE) {
        printf("[MB64_OBJECTS] failed to allocate dialog selector=%u\n", selector);
        return DIALOG_NONE;
    }
    smlua_text_utils_dialog_replace(
        dialogId, 1, descriptor->lines_per_box,
        descriptor->left_offset, descriptor->width, descriptor->text);
    dialog = dialog_table_get(dialogId);
    if (dialog == NULL || dialog->text == NULL ||
        strcmp(dialog->text, descriptor->text) != 0) {
        printf("[MB64_OBJECTS] failed to bind dialog selector=%u dialog=%d\n",
               selector, dialogId);
        return DIALOG_NONE;
    }

    sMb64DialogIds[selector] = dialogId;
    printf("[MB64_OBJECTS] bound dialog selector=%u dialog=%d text=\"%s\"\n",
           selector, dialogId, descriptor->text);
    return dialogId;
}

int mb64_objects_dialog_text_matches(u8 selector, s32 dialogId) {
    switch (selector) {
        case MB64_DIALOG_SELECTOR_DEFAULT: return dialogId == DIALOG_000;
        case MB64_DIALOG_SELECTOR_TUXIE_LOST_BABY: return dialogId == DIALOG_020;
        default: break;
    }
    const mb64_dialog_descriptor_t *descriptor =
        mb64_dialog_descriptor_for_selector(selector);
    const struct DialogEntry *dialog = dialog_table_get(dialogId);
    return descriptor != NULL && dialog != NULL && dialog->text != NULL &&
        strcmp(dialog->text, descriptor->text) == 0;
}

static void mb64_init_platform_trajectory(struct Object *obj, const mb64_obj_t *src) {
    struct Waypoint *path = mb64_trajectory_for_object(src);
    if (obj == NULL || path == NULL) {
        return;
    }

    u16 params = PLATFORM_ON_TRACK_TYPE_CHECKERED << 4;
    obj->collisionData = segmented_to_virtual(
        mb64_checkerboard_platform_seg8_collision_platform);
    if (src->type == MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
        const mb64_looping_platform_config_t *config = mb64_looping_platform_config();
        if (config->returns_to_start) {
            params |= PLATFORM_ON_TRACK_BP_RETURN_TO_START;
        }
        if (config->does_not_disappear) {
            params |= PLATFORM_ON_TRACK_BP_DONT_DISAPPEAR;
        }
        params &= ~PLATFORM_ON_TRACK_BP_MASK_TYPE;
        params |= MB64_PLATFORM_ON_TRACK_TYPE_LOOPING << 4;
        obj->collisionData = segmented_to_virtual(loopingp_collision);
    }

    obj->oPlatformOnTrackStartWaypoint = path;
    obj->oBehParams = (u32)params << 16;
    obj->oBehParams2ndByte = src->bparam;

    s16 yaw = atan2s(path[1].pos[2] - path[0].pos[2],
                     path[1].pos[0] - path[0].pos[0]);
    obj->oFaceAngleYaw = (s16)(yaw + 0x4000);
    obj->oMoveAngleYaw = obj->oFaceAngleYaw;
}

void bhv_mb64_looping_platform_init(void) {
    o->oPlatformOnTrackType = MB64_PLATFORM_ON_TRACK_TYPE_LOOPING;
    o->oPlatformOnTrackIsNotSkiLift = true;
    o->oPlatformOnTrackIsNotHMC = true;
    o->oGravity = -1.0f;
    o->collisionData = segmented_to_virtual(loopingp_collision);
}

const Collision *mb64_objects_platform_on_track_collision(
    struct Object *obj, const Collision *fallback) {
    if (obj == NULL) {
        return fallback;
    }
    switch (obj->oMb64AuthoredType) {
        case MB64_OBJECT_TYPE_PLATFORM_TRACK:
            return mb64_checkerboard_platform_seg8_collision_platform;
        case MB64_OBJECT_TYPE_PLATFORM_LOOPING:
            return loopingp_collision;
        default:
            return fallback;
    }
}

int mb64_objects_platform_on_track_activate(struct Object *obj, f32 *forwardVel) {
    if (obj == NULL || forwardVel == NULL ||
        obj->oMb64AuthoredType != MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
        return false;
    }
    const mb64_looping_platform_config_t *config = mb64_looping_platform_config();
    if (!config->activates_immediately) {
        return false;
    }
    *forwardVel = config->forward_vel;
    return true;
}

int mb64_objects_platform_on_track_speed(struct Object *obj, f32 *forwardVel) {
    if (obj == NULL || forwardVel == NULL ||
        obj->oMb64AuthoredType != MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
        return false;
    }
    *forwardVel = mb64_looping_platform_config()->forward_vel;
    return true;
}

int mb64_objects_platform_on_track_preserve_uniform_scale(struct Object *obj) {
    return obj != NULL &&
        mb64_platform_preserves_uniform_scale((u8)obj->oMb64AuthoredType);
}

int mb64_objects_platform_on_track_uses_source_visual(struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    const Gfx *displayList = NULL;
    switch (obj->oMb64AuthoredType) {
        case MB64_OBJECT_TYPE_PLATFORM_TRACK:
            displayList = mb64_checkerboard_platform_seg8_dl_0800D680;
            break;
        case MB64_OBJECT_TYPE_PLATFORM_LOOPING:
            displayList = loopingp_blaster_001_mesh_layer_1;
            break;
        default:
            return false;
    }
    return obj->header.gfx.sharedChild == (struct GraphNode *)
        mb64_cached_display_list_node(displayList, LAYER_OPAQUE);
}

int mb64_objects_platform_on_track_uses_source_collision(struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    const Collision *expected = NULL;
    switch (obj->oMb64AuthoredType) {
        case MB64_OBJECT_TYPE_PLATFORM_TRACK:
            expected = mb64_checkerboard_platform_seg8_collision_platform;
            break;
        case MB64_OBJECT_TYPE_PLATFORM_LOOPING:
            expected = loopingp_collision;
            break;
        default:
            return false;
    }
    return obj->collisionData == segmented_to_virtual(expected);
}

void mb64_objects_get_woodplat_moving_floor_diagnostics(
    struct Mb64WoodplatMovingFloorDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    *diag = (struct Mb64WoodplatMovingFloorDiagnostics) { 0 };
    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || obj->oMb64AuthoredType != MB64_OBJECT_TYPE_WOODPLAT) {
            continue;
        }
        diag->liveWoodplats++;
        diag->physicsRegistered += obj->oHasPhysics != 0;
        if (diag->minimumObservedFrames == 0 || (u32)obj->oTimer < diag->minimumObservedFrames) {
            diag->minimumObservedFrames = (u32)obj->oTimer;
        }
        if (obj->platform != NULL &&
            obj->platform->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->platform->oMb64AuthoredType == MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
            diag->supportedByLoopingPlatforms++;
        }
    }
}

struct Object *mb64_objects_find_supported_woodplat(void) {
    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_WOODPLAT &&
            obj->platform != NULL &&
            obj->platform->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->platform->oMb64AuthoredType == MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
            return obj;
        }
    }
    return NULL;
}

static s32 mb64_tree_model_for_param(u8 bparam) {
    switch (bparam) {
        case MB64_TREE_TYPE_BUBBLY: return E_MODEL_MAKER_TREE_1;
        case MB64_TREE_TYPE_PALM: return E_MODEL_MAKER_TREE_2;
        case MB64_TREE_TYPE_SPIKY: return E_MODEL_MAKER_TREE_3;
        case MB64_TREE_TYPE_SNOWY: return E_MODEL_MAKER_TREE_4;
        case MB64_TREE_TYPE_FARM: return E_MODEL_MAKER_TREE_5;
        case MB64_TREE_TYPE_DEAD: return E_MODEL_MAKER_TREE_6;
        default: return E_MODEL_ERROR_MODEL;
    }
}

static const Gfx *mb64_tree_display_list_for_param(u8 bparam) {
    switch (bparam) {
        case MB64_TREE_TYPE_BUBBLY: return mb64_tree_seg3_dl_bubbly_transparent;
        case MB64_TREE_TYPE_PALM: return mb64_tree_seg3_dl_palm_transparent;
        case MB64_TREE_TYPE_SPIKY: return mb64_tree_seg3_dl_spiky_transparent;
        case MB64_TREE_TYPE_SNOWY: return mb64_tree_seg3_dl_snowy_pine_transparent;
        case MB64_TREE_TYPE_FARM: return mb64_tree_seg3_dl_spiky;
        case MB64_TREE_TYPE_DEAD: return mb64_tree_seg3_dl_dead;
        default: return NULL;
    }
}

static bool mb64_native_model_for_extended(s32 extId, u16 *model) {
    switch (extId) {
        case E_MODEL_NONE: *model = MODEL_NONE; return true;
        case E_MODEL_STAR: *model = MODEL_STAR; return true;
        case E_MODEL_TRANSPARENT_STAR: *model = MODEL_TRANSPARENT_STAR; return true;
        case E_MODEL_GOOMBA: *model = MODEL_GOOMBA; return true;
        case E_MODEL_KOOPA_WITH_SHELL: *model = MODEL_KOOPA_WITH_SHELL; return true;
        case E_MODEL_YELLOW_COIN: *model = MODEL_YELLOW_COIN; return true;
        case E_MODEL_RED_COIN: *model = MODEL_RED_COIN; return true;
        case E_MODEL_BLUE_COIN: *model = MODEL_BLUE_COIN; return true;
        case E_MODEL_BLUE_COIN_SWITCH: *model = MODEL_BLUE_COIN_SWITCH; return true;
        case E_MODEL_1UP: *model = MODEL_1UP; return true;
        case E_MODEL_MARIOS_WING_CAP: *model = MODEL_MARIOS_WING_CAP; return true;
        case E_MODEL_MARIOS_METAL_CAP: *model = MODEL_MARIOS_METAL_CAP; return true;
        case E_MODEL_MARIOS_CAP: *model = MODEL_MARIOS_CAP; return true;
        case E_MODEL_KOOPA_SHELL: *model = MODEL_KOOPA_SHELL; return true;
        case E_MODEL_BLACK_BOBOMB: *model = MODEL_BLACK_BOBOMB; return true;
        case E_MODEL_CHUCKYA: *model = MODEL_CHUCKYA; return true;
        case E_MODEL_FLYGUY: *model = MODEL_FLYGUY; return true;
        case E_MODEL_THWOMP: *model = MODEL_THWOMP; return true;
        case E_MODEL_MAKER_MOTOS: *model = MODEL_MB64_MAKER_MOTOS; return true;
        case E_MODEL_REX: *model = MODEL_MB64_REX; return true;
        case E_MODEL_PODOBOO: *model = MODEL_MB64_PODOBOO; return true;
        case E_MODEL_MAKER_CRABLET: *model = MODEL_MB64_MAKER_CRABLET; return true;
        case E_MODEL_HAMMER_BRO: *model = MODEL_MB64_HAMMER_BRO; return true;
        case E_MODEL_MB64_HAMMER: *model = MODEL_MB64_HAMMER; return true;
        case E_MODEL_MAKER_CHICKEN: *model = MODEL_MB64_MAKER_CHICKEN; return true;
        case E_MODEL_BADGE: *model = MODEL_MB64_BADGE; return true;
        case E_MODEL_MAKER_RFBOX: *model = MODEL_MB64_MAKER_RFBOX; return true;
        case E_MODEL_MAKER_SHOWRUNNER: *model = MODEL_MB64_MAKER_SHOWRUNNER; return true;
        case E_MODEL_MAKER_CROWBAR: *model = MODEL_MB64_MAKER_CROWBAR; return true;
        case E_MODEL_MAKER_MASK: *model = MODEL_MB64_MAKER_MASK; return true;
        case E_MODEL_MAKER_MOLEMAN: *model = MODEL_MB64_MAKER_MOLEMAN; return true;
        case E_MODEL_MAKER_COBIE: *model = MODEL_MB64_MAKER_COBIE; return true;
        case E_MODEL_MAKER_SHOWRUNNER_SPIKE: *model = MODEL_MB64_MAKER_SHOWRUNNER_SPIKE; return true;
        case E_MODEL_MAKER_SHOWRUNNER_BALL: *model = MODEL_MB64_MAKER_SHOWRUNNER_BALL; return true;
        case E_MODEL_MAKER_SHOWRUNNER_BALL_2: *model = MODEL_MB64_MAKER_SHOWRUNNER_BALL_2; return true;
        case E_MODEL_MAKER_SHOWRUNNER_STAR: *model = MODEL_MB64_MAKER_SHOWRUNNER_STAR; return true;
        case E_MODEL_MAKER_FIREBAR: *model = MODEL_MB64_MAKER_FIREBAR; return true;
        case E_MODEL_MAKER_FLAMETHROWER: *model = MODEL_MB64_MAKER_FLAMETHROWER; return true;
        case E_MODEL_ENEMY_LAKITU: *model = MODEL_ENEMY_LAKITU; return true;
        case E_MODEL_AMP: *model = MODEL_AMP; return true;
        case E_MODEL_BOO: *model = MODEL_BOO; return true;
        case E_MODEL_MR_I: *model = MODEL_MR_I; return true;
        case E_MODEL_SCUTTLEBUG: *model = MODEL_SCUTTLEBUG; return true;
        case E_MODEL_BOWSER_BOMB: *model = MODEL_BOWSER_BOMB; return true;
        case E_MODEL_RED_FLAME: *model = MODEL_RED_FLAME; return true;
        case E_MODEL_RED_FLAME_SHADOW: *model = MODEL_RED_FLAME_SHADOW; return true;
        case E_MODEL_BLUE_FLAME: *model = MODEL_BLUE_FLAME; return true;
        case E_MODEL_BOWLING_BALL: *model = MODEL_BOWLING_BALL; return true;
        case E_MODEL_SPINDRIFT: *model = MODEL_SPINDRIFT; return true;
        case E_MODEL_MR_BLIZZARD: *model = MODEL_MR_BLIZZARD; return true;
        case E_MODEL_MONEYBAG: *model = MODEL_MONEYBAG; return true;
        case E_MODEL_SKEETER: *model = MODEL_SKEETER; return true;
        case E_MODEL_BREAKABLE_BOX_SMALL: *model = MODEL_BREAKABLE_BOX_SMALL; return true;
        case E_MODEL_BREAKABLE_BOX: *model = MODEL_BREAKABLE_BOX; return true;
        case E_MODEL_WDW_WATER_LEVEL_DIAMOND: *model = MODEL_WDW_WATER_LEVEL_DIAMOND; return true;
        case E_MODEL_WOODEN_SIGNPOST: *model = MODEL_WOODEN_SIGNPOST; return true;
        case E_MODEL_BOBOMB_BUDDY: *model = MODEL_BOBOMB_BUDDY; return true;
        case E_MODEL_CHECKERBOARD_PLATFORM: *model = MODEL_CHECKERBOARD_PLATFORM; return true;
        case E_MODEL_PURPLE_SWITCH: *model = MODEL_PURPLE_SWITCH; return true;
        case E_MODEL_EXCLAMATION_BOX_OUTLINE: *model = MODEL_EXCLAMATION_BOX_OUTLINE; return true;
        case E_MODEL_EXCLAMATION_BOX: *model = MODEL_EXCLAMATION_BOX; return true;
        case E_MODEL_HEART: *model = MODEL_HEART; return true;
        case E_MODEL_UKIKI: *model = MODEL_UKIKI; return true;
        case E_MODEL_TOAD: *model = MODEL_TOAD; return true;
        case E_MODEL_PENGUIN: *model = MODEL_PENGUIN; return true;
        case E_MODEL_CHILL_BULLY: *model = MODEL_CHILL_BULLY; return true;
        case E_MODEL_BIG_CHILL_BULLY: *model = MODEL_BIG_CHILL_BULLY; return true;
        case E_MODEL_BOWSER: *model = MODEL_BOWSER; return true;
        case E_MODEL_KING_BOBOMB: *model = MODEL_KING_BOBOMB; return true;
        case E_MODEL_WIGGLER_HEAD: *model = MODEL_WIGGLER_HEAD; return true;
        case E_MODEL_BITS_WARP_PIPE: *model = MODEL_BITS_WARP_PIPE; return true;
        case E_MODEL_PALM_TREE: *model = MODEL_SSL_PALM_TREE; return true;
        case E_MODEL_BUBBLY_TREE: *model = MODEL_BOB_BUBBLY_TREE; return true;
        case E_MODEL_COURTYARD_SPIKY_TREE: *model = MODEL_COURTYARD_SPIKY_TREE; return true;
        case E_MODEL_SNOW_TREE: *model = MODEL_CCM_SNOW_TREE; return true;
        default: return false;
    }
}

static bool mb64_loaded_native_model_for_extended(s32 extId, u16 *model) {
    u16 nativeModel = MODEL_NONE;
    if (!mb64_native_model_for_extended(extId, &nativeModel)) {
        return false;
    }
    struct GraphNode *modelNode = dynos_model_get_geo(nativeModel);
    if (modelNode == NULL) {
        return false;
    }
    struct GraphNode *errorModel = dynos_model_get_geo(MODEL_ERROR_MODEL);
    if (errorModel != NULL && modelNode == errorModel) {
        return false;
    }
    const GeoLayout *compiledGeo = mb64_compiled_geo_for_extended(extId);
    if (compiledGeo != NULL && modelNode->georef != compiledGeo) {
        return false;
    }
    *model = nativeModel;
    return true;
}

static bool mb64_same_geo_model_alias_for_extended(s32 extId, enum ModelExtendedId *aliasExtId) {
    switch (extId) {
        // MB64 levels/scripts.c binds these MODEL_MAKER_* ids to the same geo
        // symbols as the vanilla NPC ids. Load the same geo through DynOS so
        // MB64 runtime does not depend on the BOB host script's raw model slots.
        case E_MODEL_MAKER_TOAD: *aliasExtId = E_MODEL_TOAD; return true;
        case E_MODEL_MAKER_TUXIE: *aliasExtId = E_MODEL_PENGUIN; return true;
        case E_MODEL_MAKER_UKIKI: *aliasExtId = E_MODEL_UKIKI; return true;
        default: return false;
    }
}

static bool mb64_extended_model_requires_dynamic_load(s32 extId) {
    switch (extId) {
        case E_MODEL_HEAVE_HO:
        case E_MODEL_BULLY:
        case E_MODEL_BULLY_BOSS:
        case E_MODEL_CHILL_BULLY:
        case E_MODEL_BIG_CHILL_BULLY:
        case E_MODEL_WHOMP:
        case E_MODEL_THWOMP:
        case E_MODEL_KING_BOBOMB:
        case E_MODEL_BOWSER_BOMB:
        case E_MODEL_PENGUIN:
        case E_MODEL_ENEMY_LAKITU:
        case E_MODEL_BOO:
        case E_MODEL_SCUTTLEBUG:
        case E_MODEL_MONEYBAG:
        case E_MODEL_BOWLING_BALL:
        case E_MODEL_SPINDRIFT:
        case E_MODEL_MR_BLIZZARD:
        case E_MODEL_SNUFIT:
        case E_MODEL_MAKER_TREE_1:
        case E_MODEL_MAKER_TREE_2:
        case E_MODEL_MAKER_TREE_3:
        case E_MODEL_MAKER_TREE_4:
        case E_MODEL_MAKER_TREE_5:
        case E_MODEL_MAKER_TREE_6:
        case E_MODEL_MAKER_PIPE:
        case E_MODEL_MAKER_GRINDEL:
        case E_MODEL_MAKER_IMBUE_TRIGGER:
            return true;
        default:
            return false;
    }
}

static void mb64_prepare_extended_model_children(s32 extId) {
    switch (extId) {
        case E_MODEL_MR_I:
            smlua_model_util_store_in_slot(MODEL_MR_I, "mr_i_geo");
            smlua_model_util_store_in_slot(MODEL_MR_I_IRIS, "mr_i_iris_geo");
            break;
        case E_MODEL_WIGGLER_HEAD:
            smlua_model_util_store_in_slot(MODEL_WIGGLER_BODY, "wiggler_body_geo");
            break;
        default:
            break;
    }
}

static const GeoLayout *mb64_compiled_geo_for_extended(s32 extId) {
    switch (extId) {
        case E_MODEL_MAKER_MOTOS: return RCP_HmsEnemymotos_basedata_A;
        case E_MODEL_REX: return rex_geo;
        case E_MODEL_PODOBOO: return podoboo_geo;
        case E_MODEL_MAKER_CRABLET: return crab_geo;
        case E_MODEL_HAMMER_BRO: return HammerBroGeo;
        case E_MODEL_MB64_HAMMER: return hammer_geo;
        case E_MODEL_MAKER_CHICKEN: return chicken_geo;
        case E_MODEL_BADGE: return badge_geo;
        case E_MODEL_MAKER_SHOWRUNNER: return showrunner_geo;
        case E_MODEL_MAKER_CROWBAR: return crowbar_geo;
        case E_MODEL_MAKER_MASK: return billmask_geo;
        case E_MODEL_MAKER_MOLEMAN: return moleman3_geo;
        case E_MODEL_MAKER_COBIE: return cobie2_geo;
        case E_MODEL_MAKER_FIREBAR: return spooner_geo;
        case E_MODEL_MAKER_FLAMETHROWER: return gooner_geo;
        case E_MODEL_RED_FLAME: return red_flame_geo;
        case E_MODEL_BLUE_FLAME: return blue_flame_geo;
        case E_MODEL_MAKER_SHOWRUNNER_SPIKE: return srspike_geo;
        case E_MODEL_MAKER_SHOWRUNNER_BALL: return srball_1_geo;
        case E_MODEL_MAKER_SHOWRUNNER_BALL_2: return srball_2_geo;
        case E_MODEL_MAKER_SHOWRUNNER_STAR: return metalstar_geo;
        default: return NULL;
    }
}

static bool mb64_extended_model_uses_compiled_geo(s32 extId) {
    return mb64_compiled_geo_for_extended(extId) != NULL;
}

static bool mb64_load_native_compiled_model(s32 extId, u16 *model) {
    if (model == NULL) {
        return false;
    }

    u16 nativeModel = MODEL_NONE;
    if (!mb64_native_model_for_extended(extId, &nativeModel) || nativeModel == MODEL_NONE) {
        return false;
    }

    if (extId == E_MODEL_MAKER_MOTOS) {
        motos_prepare_pc_textures();
    }

    if (mb64_loaded_native_model_for_extended(extId, model)) {
        return true;
    }

    const GeoLayout *compiledGeo = mb64_compiled_geo_for_extended(extId);
    if (compiledGeo == NULL) {
        return false;
    }

    u32 id = nativeModel;
    struct GraphNode *node = dynos_model_load_geo(&id, MODEL_POOL_LEVEL, (void *)compiledGeo, true);
    struct GraphNode *errorModel = dynos_model_get_geo(MODEL_ERROR_MODEL);
    if (node == NULL || (errorModel != NULL && node == errorModel)) {
        return false;
    }

    *model = nativeModel;
    return true;
}

static bool mb64_extended_model_uses_invisible_fallback(s32 extId) {
    switch (extId) {
        // These MB64 custom animated GeoLayouts currently crash both DynOS
        // conversion and direct graph processing in sm64coopdx. Keep behavior
        // active without rendering an error placeholder until the asset path is
        // converted to a safe shared loader.
        case E_MODEL_MAKER_SHOWRUNNER:
        case E_MODEL_MAKER_SHOWRUNNER_SPIKE:
        case E_MODEL_MAKER_SHOWRUNNER_BALL:
        case E_MODEL_MAKER_SHOWRUNNER_BALL_2:
        case E_MODEL_MAKER_SHOWRUNNER_STAR:
            return true;
        default:
            return false;
    }
}

static bool mb64_graph_node_matches_model(const struct GraphNode *node, u16 model) {
    struct GraphNode *modelNode = dynos_model_get_geo(model);
    return node != NULL && modelNode != NULL &&
        (node == modelNode || node->georef == modelNode->georef);
}

enum Mb64CoinVisualColor {
    MB64_COIN_VISUAL_YELLOW,
    MB64_COIN_VISUAL_RED,
    MB64_COIN_VISUAL_BLUE,
    MB64_COIN_VISUAL_COUNT,
};

enum {
    MB64_COIN_VISUAL_FRAME_COUNT = 8,
};

static s32 mb64_coin_visual_color_for_extended(enum ModelExtendedId extId) {
    switch (extId) {
        case E_MODEL_YELLOW_COIN: return MB64_COIN_VISUAL_YELLOW;
        case E_MODEL_RED_COIN: return MB64_COIN_VISUAL_RED;
        case E_MODEL_BLUE_COIN: return MB64_COIN_VISUAL_BLUE;
        default: return -1;
    }
}

static struct GraphNodeDisplayList *mb64_coin_display_list_node_for_extended(enum ModelExtendedId extId,
                                                                             s32 animState) {
    static const Gfx *const sFrames[MB64_COIN_VISUAL_COUNT][MB64_COIN_VISUAL_FRAME_COUNT] = {
        [MB64_COIN_VISUAL_YELLOW] = {
            mb64_coin_seg3_dl_yellow_front,
            mb64_coin_seg3_dl_yellow_front,
            mb64_coin_seg3_dl_yellow_tilt_right,
            mb64_coin_seg3_dl_yellow_tilt_right,
            mb64_coin_seg3_dl_yellow_side,
            mb64_coin_seg3_dl_yellow_side,
            mb64_coin_seg3_dl_yellow_tilt_left,
            mb64_coin_seg3_dl_yellow_tilt_left,
        },
        [MB64_COIN_VISUAL_RED] = {
            mb64_coin_seg3_dl_red_front,
            mb64_coin_seg3_dl_red_front,
            mb64_coin_seg3_dl_red_tilt_right,
            mb64_coin_seg3_dl_red_tilt_right,
            mb64_coin_seg3_dl_red_side,
            mb64_coin_seg3_dl_red_side,
            mb64_coin_seg3_dl_red_tilt_left,
            mb64_coin_seg3_dl_red_tilt_left,
        },
        [MB64_COIN_VISUAL_BLUE] = {
            mb64_coin_seg3_dl_blue_front,
            mb64_coin_seg3_dl_blue_front,
            mb64_coin_seg3_dl_blue_tilt_right,
            mb64_coin_seg3_dl_blue_tilt_right,
            mb64_coin_seg3_dl_blue_side,
            mb64_coin_seg3_dl_blue_side,
            mb64_coin_seg3_dl_blue_tilt_left,
            mb64_coin_seg3_dl_blue_tilt_left,
        },
    };
    static struct GraphNodeDisplayList sNodes[MB64_COIN_VISUAL_COUNT][MB64_COIN_VISUAL_FRAME_COUNT];
    static bool sInitialized = false;

    const s32 color = mb64_coin_visual_color_for_extended(extId);
    if (color < 0) {
        return NULL;
    }

    if (!sInitialized) {
        for (s32 colorIndex = 0; colorIndex < MB64_COIN_VISUAL_COUNT; colorIndex++) {
            for (s32 frame = 0; frame < MB64_COIN_VISUAL_FRAME_COUNT; frame++) {
                mb64_init_static_display_list_node(&sNodes[colorIndex][frame], sFrames[colorIndex][frame], LAYER_ALPHA);
            }
        }
        sInitialized = true;
    }

    return &sNodes[color][animState & (MB64_COIN_VISUAL_FRAME_COUNT - 1)];
}

static bool mb64_graph_node_matches_mb64_coin_model(const struct GraphNode *node, enum ModelExtendedId extId) {
    const s32 color = mb64_coin_visual_color_for_extended(extId);
    if (node == NULL || color < 0) {
        return false;
    }
    for (s32 frame = 0; frame < MB64_COIN_VISUAL_FRAME_COUNT; frame++) {
        if (node == (struct GraphNode *)mb64_coin_display_list_node_for_extended(extId, frame)) {
            return true;
        }
    }
    return false;
}

static bool mb64_graph_node_matches_coin_model(const struct GraphNode *node, enum ModelExtendedId extId) {
    switch (extId) {
        case E_MODEL_YELLOW_COIN:
            return mb64_graph_node_matches_mb64_coin_model(node, extId) ||
                   mb64_graph_node_matches_model(node, MODEL_YELLOW_COIN) ||
                   mb64_graph_node_matches_model(node, MODEL_YELLOW_COIN_NO_SHADOW);
        case E_MODEL_RED_COIN:
            return mb64_graph_node_matches_mb64_coin_model(node, extId) ||
                   mb64_graph_node_matches_model(node, MODEL_RED_COIN) ||
                   mb64_graph_node_matches_model(node, MODEL_RED_COIN_NO_SHADOW);
        case E_MODEL_BLUE_COIN:
            return mb64_graph_node_matches_mb64_coin_model(node, extId) ||
                   mb64_graph_node_matches_model(node, MODEL_BLUE_COIN) ||
                   mb64_graph_node_matches_model(node, MODEL_BLUE_COIN_NO_SHADOW);
        default:
            return false;
    }
}

static void mb64_apply_coin_visual_for_extended_visibility(struct Object *obj, enum ModelExtendedId extId,
                                                           bool forceVisible) {
    if (obj == NULL) {
        return;
    }

    struct GraphNodeDisplayList *node = mb64_coin_display_list_node_for_extended(extId, obj->oAnimState);
    if (node == NULL) {
        return;
    }

    obj->header.gfx.sharedChild = (struct GraphNode *)node;
    obj->header.gfx.sharedChild->extraFlags &= ~GRAPH_EXTRA_FORCE_3D;
    obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
    if (forceVisible) {
        obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
}

static void mb64_apply_coin_visual_for_extended(struct Object *obj, enum ModelExtendedId extId) {
    mb64_apply_coin_visual_for_extended_visibility(obj, extId, true);
}

static void mb64_apply_coin_visual_for_hidden_blue_coin(struct Object *obj) {
    mb64_apply_coin_visual_for_extended_visibility(obj, E_MODEL_BLUE_COIN, false);
}

static void mb64_refresh_spawned_content_visual(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        obj->oMb64AuthoredType != MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT) {
        return;
    }
    if (obj_has_behavior(obj, bhvYellowCoin) || obj_has_behavior(obj, bhvSingleCoinGetsSpawned)) {
        mb64_apply_coin_visual_for_extended(obj, E_MODEL_YELLOW_COIN);
    }
}

static bool mb64_graph_node_is_coin_visual(const struct GraphNode *node) {
    return mb64_graph_node_matches_coin_model(node, E_MODEL_YELLOW_COIN) ||
           mb64_graph_node_matches_coin_model(node, E_MODEL_RED_COIN) ||
           mb64_graph_node_matches_coin_model(node, E_MODEL_BLUE_COIN);
}

int mb64_objects_boo_uses_coin_visual(struct Object *boo) {
    return boo != NULL && mb64_graph_node_is_coin_visual(boo->header.gfx.sharedChild);
}

static bool mb64_object_is_coin_behavior(struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    return obj_has_behavior(obj, bhvYellowCoin) ||
           obj_has_behavior(obj, bhvTemporaryYellowCoin) ||
           obj_has_behavior(obj, bhvSingleCoinGetsSpawned) ||
           obj_has_behavior(obj, bhvCoinInsideBoo) ||
           obj_has_behavior(obj, bhvMovingYellowCoin) ||
           obj_has_behavior(obj, bhvMoneybagHidden) ||
           obj_has_behavior(obj, bhvMovingBlueCoin) ||
           obj_has_behavior(obj, bhvBlueCoinSliding) ||
           obj_has_behavior(obj, bhvBlueCoinJumping) ||
           obj_has_behavior(obj, bhvMb64BlueCoinMotos) ||
           obj_has_behavior(obj, bhvHiddenBlueCoin) ||
           obj_has_behavior(obj, bhvMrIBlueCoin) ||
           obj_has_behavior(obj, bhvRedCoin);
}

static bool mb64_object_is_star_reward_behavior(struct Object *obj) {
    return obj != NULL &&
           (obj_has_behavior(obj, bhvStar) ||
            obj_has_behavior(obj, bhvStarSpawnCoordinates) ||
            obj_has_behavior(obj, bhvSpawnedStarNoLevelExit));
}

static enum ModelExtendedId mb64_runtime_coin_visual_model(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return E_MODEL_NONE;
    }
    if (!mb64_object_is_coin_behavior(obj)) {
        return E_MODEL_NONE;
    }
    if (obj->oMb64AuthoredType == MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN ||
        obj->oMb64AuthoredImbue == MB64_IMBUE_BLUE_COIN) {
        return E_MODEL_BLUE_COIN;
    }
    if (obj_has_behavior(obj, bhvRedCoin)) {
        return E_MODEL_RED_COIN;
    }
    if (obj_has_behavior(obj, bhvMovingBlueCoin) ||
        obj_has_behavior(obj, bhvBlueCoinSliding) ||
        obj_has_behavior(obj, bhvBlueCoinJumping) ||
        obj_has_behavior(obj, bhvMb64BlueCoinMotos) ||
        obj_has_behavior(obj, bhvHiddenBlueCoin) ||
        obj_has_behavior(obj, bhvMrIBlueCoin)) {
        return E_MODEL_BLUE_COIN;
    }
    if (obj_has_behavior(obj, bhvYellowCoin) ||
        obj_has_behavior(obj, bhvTemporaryYellowCoin) ||
        obj_has_behavior(obj, bhvSingleCoinGetsSpawned) ||
        obj_has_behavior(obj, bhvCoinInsideBoo) ||
        obj_has_behavior(obj, bhvMovingYellowCoin) ||
        obj_has_behavior(obj, bhvMoneybagHidden)) {
        return E_MODEL_YELLOW_COIN;
    }
    return E_MODEL_NONE;
}

static void mb64_apply_runtime_coin_visual(struct Object *obj) {
    enum ModelExtendedId visualModel = mb64_runtime_coin_visual_model(obj);
    if (visualModel == E_MODEL_NONE) {
        return;
    }
    if (visualModel == E_MODEL_BLUE_COIN && mb64_object_has_behavior_owned_visibility(obj)) {
        mb64_apply_coin_visual_for_hidden_blue_coin(obj);
        return;
    }
    mb64_apply_coin_visual_for_extended(obj, visualModel);
}

static bool mb64_object_is_tracked_runtime_coin(struct Object *obj) {
    return obj != NULL &&
           obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
           mb64_object_is_coin_behavior(obj) &&
           (obj->oMb64AuthoredType == MB64_TRACKED_OBJECT_RUNTIME_COIN ||
            obj->oMb64AuthoredType == MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN);
}

static void mb64_track_runtime_coin_visual(struct Object *coin, enum ModelExtendedId visualModel) {
    if (coin == NULL || visualModel == E_MODEL_NONE) {
        return;
    }
    if (visualModel == E_MODEL_BLUE_COIN) {
        coin->oMb64AuthoredType = MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN;
        coin->oMb64AuthoredImbue = MB64_IMBUE_BLUE_COIN;
    } else {
        coin->oMb64AuthoredType = MB64_TRACKED_OBJECT_RUNTIME_COIN;
    }

    for (u32 i = 0; i < sRuntimeCoinVisualCount; i++) {
        if (sRuntimeCoinVisualObjects[i] == coin) {
            sRuntimeCoinVisualModels[i] = visualModel;
            return;
        }
    }
    if (sRuntimeCoinVisualCount >= ARRAY_COUNT(sRuntimeCoinVisualObjects)) {
        return;
    }
    sRuntimeCoinVisualObjects[sRuntimeCoinVisualCount] = coin;
    sRuntimeCoinVisualModels[sRuntimeCoinVisualCount] = visualModel;
    sRuntimeCoinVisualCount++;
}

static void mb64_forget_runtime_coin_visual(u32 index) {
    if (index >= sRuntimeCoinVisualCount) {
        return;
    }
    const u32 last = sRuntimeCoinVisualCount - 1;
    sRuntimeCoinVisualObjects[index] = sRuntimeCoinVisualObjects[last];
    sRuntimeCoinVisualModels[index] = sRuntimeCoinVisualModels[last];
    sRuntimeCoinVisualObjects[last] = NULL;
    sRuntimeCoinVisualModels[last] = E_MODEL_NONE;
    sRuntimeCoinVisualCount = last;
}

static void mb64_clear_runtime_coin_visuals(void) {
    for (u32 i = 0; i < sRuntimeCoinVisualCount; i++) {
        sRuntimeCoinVisualObjects[i] = NULL;
        sRuntimeCoinVisualModels[i] = E_MODEL_NONE;
    }
    sRuntimeCoinVisualCount = 0;
}

static void mb64_refresh_runtime_coin_visuals(void) {
    if (!mb64_integration_is_active()) {
        mb64_clear_runtime_coin_visuals();
        return;
    }
    for (u32 i = 0; i < sRuntimeCoinVisualCount;) {
        struct Object *coin = sRuntimeCoinVisualObjects[i];
        if (!mb64_object_is_tracked_runtime_coin(coin)) {
            mb64_forget_runtime_coin_visual(i);
            continue;
        }
        const enum ModelExtendedId visualModel = mb64_runtime_coin_visual_model(coin);
        if (visualModel == E_MODEL_NONE) {
            mb64_apply_coin_visual_for_extended(coin, sRuntimeCoinVisualModels[i]);
        } else {
            mb64_apply_runtime_coin_visual(coin);
        }
        i++;
    }
}

u32 mb64_objects_e2e_unowned_coin_visuals(void) {
    u32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0 ||
            !mb64_graph_node_is_coin_visual(obj->header.gfx.sharedChild)) {
            continue;
        }
        if (!mb64_object_is_coin_behavior(obj)) {
            count++;
        }
    }
    return count;
}

u32 mb64_objects_e2e_runtime_coin_visual_failures(void) {
    u32 failures = 0;
    const bool focusIsolatingObjects = mb64_e2e_is_focus_isolating_objects();
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_object_is_coin_behavior(obj) ||
            mb64_object_has_behavior_owned_visibility(obj)) {
            continue;
        }
        if ((obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0) {
            if (!focusIsolatingObjects) {
                failures++;
            }
            continue;
        }
        if ((obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) == 0 ||
            !mb64_graph_node_is_coin_visual(obj->header.gfx.sharedChild)) {
            failures++;
        }
    }
    return failures;
}

int mb64_objects_e2e_coin_is_drawable(const struct Object *obj) {
    return obj != NULL &&
           obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
           (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
           (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 &&
           mb64_object_is_coin_behavior((struct Object *)obj) &&
           mb64_graph_node_is_coin_visual(obj->header.gfx.sharedChild) &&
           mb64_objects_is_spawned(obj);
}

int mb64_objects_e2e_coin_visual_model(const struct Object *obj) {
    return (int)mb64_runtime_coin_visual_model((struct Object *)obj);
}

int mb64_objects_e2e_coin_visual_matches_blue(const struct Object *obj) {
    return obj != NULL &&
           mb64_graph_node_matches_coin_model(obj->header.gfx.sharedChild, E_MODEL_BLUE_COIN);
}

u32 mb64_objects_e2e_visible_hidden_secret_star_holders(void) {
    u32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvHiddenStar) &&
            obj->header.gfx.sharedChild != NULL &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0) {
            count++;
        }
    }
    return count;
}

int mb64_objects_hidden_star_trigger_is_unlocked(struct Object *trigger) {
    if (trigger == NULL || !mb64_integration_is_active()) {
        return TRUE;
    }
    if (!obj_has_behavior(trigger, bhvHiddenStarTrigger)) {
        return TRUE;
    }
    if (trigger->oMb64AuthoredImbue != MB64_IMBUE_TRIGGER ||
        trigger->oMb64AuthoredType == MB64_OBJECT_TYPE_TRIGGER) {
        return TRUE;
    }

    struct Object *owner = trigger->parentObj;
    if (owner == NULL || owner == gMarioObject) {
        return TRUE;
    }
    if (owner->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return TRUE;
    }
    return owner->oMb64AuthoredImbue != MB64_IMBUE_TRIGGER;
}

void mb64_objects_get_hidden_star_gate_diagnostics(struct Mb64HiddenStarGateDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    memset(diag, 0, sizeof(*diag));

    struct GraphNode *thinWoodPlat =
        (struct GraphNode *) mb64_woodplat_display_list_node_for_param(MB64_WOODPLAT_THIN);
    struct GraphNode *fullWoodPlat =
        (struct GraphNode *) mb64_woodplat_display_list_node_for_param(MB64_WOODPLAT_FULL);

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        if (sSpawnedObjectExpectedTypes[i] != MB64_OBJECT_TYPE_TRIGGER_STAR) {
            continue;
        }
        diag->triggerStarTrackedSlots++;

        struct Object *obj = sSpawnedObjects[i];
        if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            diag->inactiveHolders++;
            continue;
        }

        const bool correctType = obj->oMb64AuthoredType == MB64_OBJECT_TYPE_TRIGGER_STAR;
        const bool correctBehavior = obj_has_behavior(obj, bhvHiddenStar);
        const bool visible = (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
        const bool woodplatVisual =
            obj_has_behavior(obj, bhvMb64WoodPlat) ||
            obj->header.gfx.sharedChild == thinWoodPlat ||
            obj->header.gfx.sharedChild == fullWoodPlat;

        if (!correctType) {
            diag->wrongTypeHolders++;
        }
        if (!correctBehavior) {
            diag->wrongBehaviorHolders++;
        }
        if (visible) {
            diag->visibleHolders++;
        }
        if (woodplatVisual) {
            diag->wrongVisualHolders++;
        }
        if (correctType && correctBehavior && !visible && !woodplatVisual) {
            diag->hiddenHolders++;
        }
    }
}

u32 mb64_objects_e2e_stale_track_prunes(void) {
    return sMb64TrackedObjectStalePrunes;
}

static bool mb64_object_is_hidden_secret_star_holder(struct Object *obj) {
    return obj != NULL && obj_has_behavior(obj, bhvHiddenStar);
}

static bool mb64_object_has_behavior_owned_visibility(struct Object *obj) {
    return obj != NULL &&
           (obj_has_behavior(obj, bhvHiddenBlueCoin) ||
            obj_has_behavior(obj, bhvBlueCoinNumber));
}

static void mb64_mark_runtime_blue_coin(struct Object *coin) {
    if (coin == NULL) {
        return;
    }
    mb64_track_runtime_coin_visual(coin, E_MODEL_BLUE_COIN);
}

static void mb64_apply_authored_coin_visual(struct Object *obj, const struct Mb64ObjectAdapter *adapter) {
    if (adapter == NULL || adapter->modelSource != MB64_MODEL_EXTENDED) {
        return;
    }
    if (adapter->model == E_MODEL_BLUE_COIN) {
        mb64_apply_coin_visual_for_hidden_blue_coin(obj);
        return;
    }
    mb64_apply_coin_visual_for_extended(obj, (enum ModelExtendedId) adapter->model);
}

static void mb64_refresh_authored_coin_visual(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    switch (obj->oMb64AuthoredType) {
        case MB64_OBJECT_TYPE_COIN:
            mb64_apply_coin_visual_for_extended(obj, E_MODEL_YELLOW_COIN);
            break;
        case MB64_OBJECT_TYPE_RED_COIN:
            mb64_apply_coin_visual_for_extended(obj, E_MODEL_RED_COIN);
            break;
        case MB64_OBJECT_TYPE_BLUE_COIN:
            mb64_apply_coin_visual_for_hidden_blue_coin(obj);
            break;
        default:
            if (obj_has_behavior(obj, bhvYellowCoin)) {
                mb64_apply_coin_visual_for_extended(obj, E_MODEL_YELLOW_COIN);
            }
            break;
    }
}

static void mb64_refresh_authored_bully_visual(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !mb64_object_type_is_bully_variant((u8)obj->oMb64AuthoredType)) {
        return;
    }

    mb64_apply_bully_variant_semantics(obj, (u8)obj->oMb64AuthoredType);
}

static void mb64_objects_reset_conveyor_texscroll_diagnostics(void) {
    s16 tc = conveyor_000_displaylist_mesh_layer_1_vtx_1[0].n.tc[0];
    sMb64ConveyorTexscrollFrames = 0;
    sMb64ConveyorTexscrollFirstTc = tc;
    sMb64ConveyorTexscrollLatestTc = tc;
    sMb64ConveyorTexscrollPreviousTc = tc;
    sMb64ConveyorTexscrollMinTc = tc;
    sMb64ConveyorTexscrollMaxTc = tc;
    sMb64ConveyorTexscrollChanges = 0;
    sMb64ConveyorTexscrollInitialized = true;
}

static void mb64_objects_update_conveyor_texscroll(void) {
    if (!mb64_integration_is_active()) {
        return;
    }
    if (!sMb64ConveyorTexscrollInitialized) {
        mb64_objects_reset_conveyor_texscroll_diagnostics();
    }

    scroll_actor_geo_conveyor_slope();
    scroll_actor_geo_conveyor_half();
    scroll_actor_geo_conveyor();
    scroll_actor_geo_conveyor_dslope();
    sMb64ConveyorTexscrollFrames++;
    s16 tc = conveyor_000_displaylist_mesh_layer_1_vtx_1[0].n.tc[0];
    if (tc != sMb64ConveyorTexscrollPreviousTc) {
        sMb64ConveyorTexscrollChanges++;
    }
    if (tc < sMb64ConveyorTexscrollMinTc) {
        sMb64ConveyorTexscrollMinTc = tc;
    }
    if (tc > sMb64ConveyorTexscrollMaxTc) {
        sMb64ConveyorTexscrollMaxTc = tc;
    }
    sMb64ConveyorTexscrollPreviousTc = tc;
    sMb64ConveyorTexscrollLatestTc = tc;
}

u32 mb64_objects_e2e_conveyor_texscroll_frames(void) {
    return sMb64ConveyorTexscrollFrames;
}

s16 mb64_objects_e2e_conveyor_texscroll_first_tc(void) {
    return sMb64ConveyorTexscrollFirstTc;
}

s16 mb64_objects_e2e_conveyor_texscroll_latest_tc(void) {
    return sMb64ConveyorTexscrollLatestTc;
}

u32 mb64_objects_e2e_conveyor_texscroll_changes(void) {
    return sMb64ConveyorTexscrollChanges;
}

s16 mb64_objects_e2e_conveyor_texscroll_min_tc(void) {
    return sMb64ConveyorTexscrollMinTc;
}

s16 mb64_objects_e2e_conveyor_texscroll_max_tc(void) {
    return sMb64ConveyorTexscrollMaxTc;
}

void mb64_objects_e2e_set_onoff_state(u8 state) {
    sMb64PlayOnOff = state ? TRUE : FALSE;
}

void mb64_objects_update_visuals(void) {
    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = sSpawnedObjects[i];
        const u32 initialSyncId = sSpawnedObjectInitialSyncIds[i];
        const bool finalized = obj != NULL &&
            obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->oSyncID == initialSyncId &&
            mb64_network_finalize_initial_object(obj, sSpawnedObjectExpectedTypes[i]);
        if (!finalized && initialSyncId != 0 &&
            (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
             obj->oSyncID != initialSyncId)) {
            mb64_network_retire_initial_object(initialSyncId);
        } else if (obj != NULL && initialSyncId != 0 && !finalized &&
                   !sSpawnedObjectNetworkFinalizeFailureLogged[i]) {
            printf("[MB64_NETWORK] finalize-pending slot=%u sync_id=%u authored_type=%d behavior=%d active=%d\n",
                   i,
                   obj->oSyncID,
                   sSpawnedObjectExpectedTypes[i],
                   get_id_from_behavior(obj->behavior),
                   obj->activeFlags);
            sSpawnedObjectNetworkFinalizeFailureLogged[i] = true;
        }
        if (!mb64_tracked_object_matches(i)) {
            if (sSpawnedObjects[i] != NULL) {
                sMb64TrackedObjectStalePrunes++;
            }
            mb64_clear_spawned_object_slot(i);
            continue;
        }
        if (sSpawnedObjectVisualModels[i] != E_MODEL_NONE) {
            mb64_apply_coin_visual_for_extended(obj, sSpawnedObjectVisualModels[i]);
        } else {
            mb64_refresh_authored_coin_visual(obj);
            mb64_refresh_authored_bully_visual(obj);
            mb64_refresh_authored_breakable_box_small_visual(obj);
            mb64_refresh_spawned_content_visual(obj);
        }
    }
    mb64_refresh_runtime_coin_visuals();
    mb64_objects_update_conveyor_texscroll();
}

static u16 mb64_resolve_extended_model(s32 extId) {
    mb64_prepare_extended_model_children(extId);
    enum ModelExtendedId sameGeoExtId = E_MODEL_NONE;
    if (mb64_same_geo_model_alias_for_extended(extId, &sameGeoExtId)) {
        return smlua_model_util_load(sameGeoExtId);
    }
    if (mb64_extended_model_uses_invisible_fallback(extId)) {
        return MODEL_NONE;
    }
    if (mb64_extended_model_uses_compiled_geo(extId)) {
        u16 nativeModel = MODEL_NONE;
        if (mb64_load_native_compiled_model(extId, &nativeModel)) {
            return nativeModel;
        }
        return mb64_model_token_is_private((s32)extId)
            ? mb64_model_load((enum Mb64ModelToken)extId)
            : smlua_model_util_load((enum ModelExtendedId)extId);
    }
    if (mb64_extended_model_requires_dynamic_load(extId)) {
        return mb64_model_token_is_private((s32)extId)
            ? mb64_model_load((enum Mb64ModelToken)extId)
            : smlua_model_util_load((enum ModelExtendedId)extId);
    }
    u16 model = MODEL_NONE;
    if (mb64_loaded_native_model_for_extended(extId, &model)) {
        return model;
    }
    return mb64_model_token_is_private((s32)extId)
        ? mb64_model_load((enum Mb64ModelToken)extId)
        : smlua_model_util_load((enum ModelExtendedId)extId);
}

static enum ModelExtendedId mb64_child_model_extended_id(mb64_child_model_t model) {
    switch (model) {
        case MB64_CHILD_MODEL_BOWLING_BALL: return E_MODEL_BOWLING_BALL;
        case MB64_CHILD_MODEL_SPINY_BALL: return E_MODEL_SPINY_BALL;
        case MB64_CHILD_MODEL_WIGGLER_BODY: return E_MODEL_WIGGLER_BODY;
        case MB64_CHILD_MODEL_MR_I_IRIS: return E_MODEL_MR_I_IRIS;
        case MB64_CHILD_MODEL_TRANSPARENT_STAR: return E_MODEL_TRANSPARENT_STAR;
        case MB64_CHILD_MODEL_STAR: return E_MODEL_STAR;
        case MB64_CHILD_MODEL_BULLET_BILL: return E_MODEL_BULLET_BILL;
        case MB64_CHILD_MODEL_SMOKE: return E_MODEL_SMOKE;
        case MB64_CHILD_MODEL_MIST: return E_MODEL_MIST;
        case MB64_CHILD_MODEL_EXPLOSION: return E_MODEL_EXPLOSION;
        case MB64_CHILD_MODEL_IDLE_WATER_WAVE: return E_MODEL_IDLE_WATER_WAVE;
        case MB64_CHILD_MODEL_WHITE_PARTICLE: return E_MODEL_WHITE_PARTICLE;
        case MB64_CHILD_MODEL_PURPLE_MARBLE: return E_MODEL_PURPLE_MARBLE;
        case MB64_CHILD_MODEL_NUMBER: return E_MODEL_NUMBER;
        case MB64_CHILD_MODEL_SPARKLES_ANIMATION: return E_MODEL_SPARKLES_ANIMATION;
        case MB64_CHILD_MODEL_SPARKLES: return E_MODEL_SPARKLES;
        case MB64_CHILD_MODEL_RED_FLAME_SHADOW: return E_MODEL_RED_FLAME_SHADOW;
        case MB64_CHILD_MODEL_DIRT_ANIMATION: return E_MODEL_DIRT_ANIMATION;
        case MB64_CHILD_MODEL_NONE:
        default: return E_MODEL_NONE;
    }
}

static bool mb64_prepare_child_models_for_type(u8 type) {
    for (u8 index = 0; ; index++) {
        const mb64_child_model_dependency_t *dependency =
            mb64_object_child_model_dependency(type, index);
        if (dependency == NULL) {
            return true;
        }
        const enum ModelExtendedId extId = mb64_child_model_extended_id(dependency->model);
        if (dependency->model == MB64_CHILD_MODEL_NONE) {
            continue;
        }
        if (extId == E_MODEL_NONE) {
            return false;
        }
        const u16 model = mb64_resolve_extended_model(extId);
        if (model == MODEL_NONE || model == MODEL_ERROR_MODEL) {
            return false;
        }
    }
}

u32 mb64_objects_bowling_ball_child_model(struct Object *spawner, u32 fallbackModel) {
    if (!mb64_objects_is_authored_bowling_ball_spawner(spawner)) {
        return fallbackModel;
    }
    const mb64_child_model_dependency_t *dependency =
        mb64_object_child_model_dependency(MB64_OBJECT_TYPE_BOWLING_BALL, 0);
    if (dependency == NULL || dependency->model != MB64_CHILD_MODEL_BOWLING_BALL) {
        return fallbackModel;
    }
    const u16 model = mb64_resolve_extended_model(E_MODEL_BOWLING_BALL);
    return model != MODEL_NONE && model != MODEL_ERROR_MODEL ? model : fallbackModel;
}

int mb64_objects_bowling_ball_uses_expected_model(struct Object *ball) {
    return mb64_objects_bowling_ball_spawner(ball) != NULL &&
        mb64_object_uses_extended_model(ball, E_MODEL_BOWLING_BALL);
}

u32 mb64_objects_fire_spitter_flame_model(struct Object *spitter, u32 fallbackModel) {
    if (spitter == NULL ||
        !mb64_integration_is_active() ||
        spitter->oMb64AuthoredType != MB64_OBJECT_TYPE_FIRE_SPITTER) {
        return fallbackModel;
    }

    const u16 model = mb64_resolve_extended_model(E_MODEL_RED_FLAME_SHADOW);
    return model != MODEL_NONE && model != MODEL_ERROR_MODEL ? model : fallbackModel;
}

static u16 mb64_resolve_model(const mb64_obj_t *src, const struct Mb64ObjectAdapter *adapter) {
    if (adapter->modelSource == MB64_MODEL_NATIVE_GEO) {
        return MODEL_NONE;
    }
    if ((mb64_adapter_flags(adapter) & MB64_OBJ_TREE_VARIANT) != 0) {
        s32 treeModel = mb64_tree_model_for_param(src->bparam);
        if (treeModel == E_MODEL_ERROR_MODEL) {
            return MODEL_ERROR_MODEL;
        }
        return mb64_resolve_extended_model(treeModel);
    }
    if (adapter->modelSource == MB64_MODEL_LEVEL_SCRIPT) {
        return (u16) adapter->model;
    }
    return mb64_resolve_extended_model(adapter->model);
}

static void mb64_validate_expected_object_assets(void) {
    static bool sValidated = false;
    if (sValidated) {
        return;
    }
    sValidated = true;

    for (u32 i = 0; i < ARRAY_COUNT(sAdapters); i++) {
        const struct Mb64ObjectAdapter *adapter = &sAdapters[i];
        if (adapter->support != MB64_OBJECT_SPAWN || adapter->modelSource != MB64_MODEL_EXTENDED) {
            continue;
        }
        if ((mb64_adapter_flags(adapter) & MB64_OBJ_TREE_VARIANT) != 0) {
            for (u8 bparam = 0; bparam < 6; bparam++) {
                s32 treeModel = mb64_tree_model_for_param(bparam);
                if (treeModel == E_MODEL_ERROR_MODEL ||
                    (!mb64_model_token_is_private(treeModel) && treeModel >= E_MODEL_MAX) ||
                    !mb64_extended_model_requires_dynamic_load(treeModel)) {
                    printf("[MB64_OBJECTS] EXPECTED_ASSET_MISMATCH type=%u name=%s tree_bparam=%u table_model=%d source=%d resolved=%u behavior_id=%d\n",
                           i, mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown", bparam,
                           adapter->model, adapter->modelSource, MODEL_ERROR_MODEL,
                           adapter->behavior != NULL ? (s32)get_id_from_behavior(adapter->behavior) : -1);
                }
            }
            continue;
        }
        s32 extId = adapter->model;
        if (mb64_extended_model_uses_invisible_fallback(extId)) {
            continue;
        }
        if (mb64_extended_model_uses_compiled_geo(extId)) {
            const u16 resolvedModel = mb64_resolve_extended_model(extId);
            if (resolvedModel == MODEL_ERROR_MODEL) {
                printf("[MB64_OBJECTS] EXPECTED_ASSET_UNSUPPORTED type=%u name=%s table_model=%d source=%d behavior_id=%d reason=compiled_geo_not_loaded\n",
                       i, mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown", adapter->model,
                       adapter->modelSource,
                       adapter->behavior != NULL ? (s32)get_id_from_behavior(adapter->behavior) : -1);
            }
            continue;
        }
        if (mb64_extended_model_requires_dynamic_load(extId)) {
            if (extId == E_MODEL_ERROR_MODEL ||
                (!mb64_model_token_is_private(extId) && extId >= E_MODEL_MAX)) {
                printf("[MB64_OBJECTS] EXPECTED_ASSET_MISMATCH type=%u name=%s table_model=%d source=%d resolved=%u behavior_id=%d\n",
                       i, mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown", adapter->model,
                       adapter->modelSource, MODEL_ERROR_MODEL,
                       adapter->behavior != NULL ? (s32)get_id_from_behavior(adapter->behavior) : -1);
            }
            continue;
        }

        u16 resolvedModel = mb64_resolve_model(NULL, adapter);
        if (resolvedModel == MODEL_ERROR_MODEL) {
            printf("[MB64_OBJECTS] EXPECTED_ASSET_MISMATCH type=%u name=%s table_model=%d source=%d resolved=%u behavior_id=%d\n",
                   i, mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown", adapter->model,
                   adapter->modelSource, resolvedModel,
                   adapter->behavior != NULL ? (s32)get_id_from_behavior(adapter->behavior) : -1);
        }
    }
}

static struct GraphNodeDisplayList *mb64_native_display_list_node(const Gfx *displayList, u8 layer) {
    struct GraphNodeDisplayList *node = dynamic_pool_alloc(gGraphNodePool, sizeof(struct GraphNodeDisplayList));
    if (node == NULL) {
        return NULL;
    }

    init_scene_graph_node_links(&node->node, GRAPH_NODE_TYPE_DISPLAY_LIST);
    node->node.flags = (layer << 8) | (node->node.flags & 0xFF);
    node->displayList = (Gfx *) displayList;
    return node;
}

static void mb64_init_static_display_list_node(struct GraphNodeDisplayList *node, const Gfx *displayList, u8 layer) {
    init_scene_graph_node_links(&node->node, GRAPH_NODE_TYPE_DISPLAY_LIST);
    node->node.flags = (layer << 8) | (node->node.flags & 0xFF);
    node->displayList = (Gfx *) displayList;
}

static struct GraphNodeDisplayList *mb64_cached_display_list_node(const Gfx *displayList, u8 layer) {
    if (displayList == NULL) {
        return NULL;
    }

    for (u32 i = 0; i < ARRAY_COUNT(sCachedDisplayListNodes); i++) {
        struct Mb64CachedDisplayListNode *cached = &sCachedDisplayListNodes[i];
        if (cached->initialized &&
            cached->displayList == displayList &&
            cached->layer == layer) {
            return &cached->node;
        }
    }

    for (u32 i = 0; i < ARRAY_COUNT(sCachedDisplayListNodes); i++) {
        struct Mb64CachedDisplayListNode *cached = &sCachedDisplayListNodes[i];
        if (!cached->initialized) {
            cached->displayList = displayList;
            cached->layer = layer;
            mb64_init_static_display_list_node(&cached->node, displayList, layer);
            cached->initialized = TRUE;
            return &cached->node;
        }
    }

    printf("[MB64_OBJECTS] WARNING: native display-list node cache full, using dynamic node display=%p layer=%u\n",
           (const void *)displayList, layer);
    return mb64_native_display_list_node(displayList, layer);
}

static u16 mb64_pokey_head_model(void) {
    if (sMb64PokeyHeadModel == MODEL_NONE) {
        sMb64PokeyHeadModel = mb64_model_load(E_MODEL_MAKER_POKEY_HEAD);
    }
    return sMb64PokeyHeadModel;
}

static u16 mb64_pokey_body_model(void) {
    if (sMb64PokeyBodyModel == MODEL_NONE) {
        sMb64PokeyBodyModel = mb64_model_load(E_MODEL_MAKER_POKEY_BODY);
    }
    return sMb64PokeyBodyModel;
}

static u16 mb64_pokey_part_model_for_index(s32 partIndex) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    return partIndex == config->head_part_index ? mb64_pokey_head_model() : mb64_pokey_body_model();
}

static struct GraphNodeDisplayList *mb64_pokey_display_list_node(bool head, s32 animState) {
    enum {
        MB64_POKEY_NODE_HEAD_NORMAL,
        MB64_POKEY_NODE_HEAD_BLINK,
        MB64_POKEY_NODE_BODY,
        MB64_POKEY_NODE_COUNT,
    };
    static struct GraphNodeDisplayList sNodes[MB64_POKEY_NODE_COUNT];
    static bool sInitialized = false;

    if (!sInitialized) {
        mb64_init_static_display_list_node(&sNodes[MB64_POKEY_NODE_HEAD_NORMAL], pokey_seg5_dl_050127D8, LAYER_ALPHA);
        mb64_init_static_display_list_node(&sNodes[MB64_POKEY_NODE_HEAD_BLINK], pokey_seg5_dl_05012808, LAYER_ALPHA);
        mb64_init_static_display_list_node(&sNodes[MB64_POKEY_NODE_BODY], pokey_seg5_dl_050130B0, LAYER_ALPHA);
        sInitialized = true;
    }

    if (head) {
        return &sNodes[(animState & 1) != 0 ? MB64_POKEY_NODE_HEAD_BLINK : MB64_POKEY_NODE_HEAD_NORMAL];
    }
    return &sNodes[MB64_POKEY_NODE_BODY];
}

static const Vtx sMb64PokeyBodyBillboardVerts[] = {
    {{{    26,     26,      0}, 0, {   990,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,     26,      0}, 0, {     0,      0}, {0xff, 0xff, 0xff, 0xff}}},
    {{{   -25,    -25,      0}, 0, {     0,    990}, {0xff, 0xff, 0xff, 0xff}}},
    {{{    26,    -25,      0}, 0, {   990,    990}, {0xff, 0xff, 0xff, 0xff}}},
};

static const Gfx sMb64PokeyBodyBillboardDl[] = {
    gsDPPipeSync(),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsDPSetRenderMode(G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2),
    gsDPSetAlphaCompare(G_AC_THRESHOLD),
    gsSPClearGeometryMode(G_LIGHTING | G_CULL_BOTH),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD, G_TX_WRAP | G_TX_NOMIRROR, G_TX_NOMASK, G_TX_NOLOD),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPTileSync(),
    gsDPSetTile(G_IM_FMT_RGBA, G_IM_SIZ_16b, 8, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 5, G_TX_NOLOD, G_TX_CLAMP, 5, G_TX_NOLOD),
    gsDPSetTileSize(0, 0, 0, (32 - 1) << G_TEXTURE_IMAGE_FRAC, (32 - 1) << G_TEXTURE_IMAGE_FRAC),
    gsDPSetTextureImage(G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, pokey_seg5_texture_05012878),
    gsDPLoadSync(),
    gsDPLoadBlock(G_TX_LOADTILE, 0, 0, 32 * 32 - 1, CALC_DXT(32, G_IM_SIZ_16b_BYTES)),
    gsSPVertex(sMb64PokeyBodyBillboardVerts, 4, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPPipeSync(),
    gsDPSetAlphaCompare(G_AC_NONE),
    gsDPSetRenderMode(G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPSetGeometryMode(G_LIGHTING | G_CULL_BACK),
    gsSPEndDisplayList(),
};

static void mb64_apply_pokey_part_visual(struct Object *part) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    bool isHead = part != NULL && part->oBehParams2ndByte == config->head_part_index;

    if (part == NULL) {
        return;
    }

    u16 model = mb64_pokey_part_model_for_index(part->oBehParams2ndByte);
    if (model != MODEL_NONE) {
        obj_set_model(part, model);
    } else if (isHead) {
        part->header.gfx.sharedChild =
            (struct GraphNode *) mb64_pokey_display_list_node(true, part->oAnimState);
    } else {
        part->header.gfx.sharedChild =
            (struct GraphNode *) mb64_pokey_display_list_node(false, part->oAnimState);
    }
    part->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    part->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    if (part->header.gfx.sharedChild != NULL) {
        part->header.gfx.sharedChild->extraFlags &= ~GRAPH_EXTRA_FORCE_3D;
    }
}

static Gfx sMb64RfboxDisplayList[] = {
    gsSPDisplayList(rfbox_blaster_004_mesh_layer_1),
    gsSPDisplayList(rfbox_material_revert_render_settings),
    gsSPEndDisplayList(),
};

static u8 mb64_exclamation_box_anim_state(u8 bparam) {
    const mb64_exclamation_box_content_t *content = mb64_current_exclamation_box_content(bparam);
    return content != NULL ? content->anim_state : MB64_EXCLAMATION_BOX_ANIM_YELLOW;
}

static struct GraphNodeDisplayList *mb64_exclamation_box_display_list_node_for_param(u8 bparam) {
    static const Gfx *const sVanillaBoxDisplayLists[] = {
        vexclamation_box_seg8_dl_08019318,
        vexclamation_box_seg8_dl_08019378,
        vexclamation_box_seg8_dl_080193D8,
        vexclamation_box_seg8_dl_08019438,
    };
    static struct GraphNodeDisplayList sNodes[ARRAY_COUNT(sVanillaBoxDisplayLists)];
    static bool sInitialized = false;
    if (!sInitialized) {
        for (u32 i = 0; i < ARRAY_COUNT(sVanillaBoxDisplayLists); i++) {
            init_scene_graph_node_links(&sNodes[i].node, GRAPH_NODE_TYPE_DISPLAY_LIST);
            sNodes[i].node.flags = (LAYER_OPAQUE << 8) | (sNodes[i].node.flags & 0xFF);
            sNodes[i].displayList = (Gfx *) sVanillaBoxDisplayLists[i];
        }
        sInitialized = true;
    }
    u8 animState = mb64_exclamation_box_anim_state(bparam);
    if (animState >= ARRAY_COUNT(sVanillaBoxDisplayLists)) {
        animState = MB64_EXCLAMATION_BOX_ANIM_YELLOW;
    }
    return &sNodes[animState];
}

static struct GraphNodeDisplayList *mb64_exclamation_box_display_list_node(const mb64_obj_t *src) {
    return mb64_exclamation_box_display_list_node_for_param(src != NULL ? src->bparam : 0);
}

static struct GraphNodeDisplayList *mb64_woodplat_display_list_node_for_param(u8 bparam) {
    static struct GraphNodeDisplayList sWoodNode;
    static struct GraphNodeDisplayList sFatNode;
    static bool sInitialized = false;
    if (!sInitialized) {
        init_scene_graph_node_links(&sWoodNode.node, GRAPH_NODE_TYPE_DISPLAY_LIST);
        sWoodNode.node.flags = (LAYER_OPAQUE << 8) | (sWoodNode.node.flags & 0xFF);
        sWoodNode.displayList = woodplat_thinwood_mesh_layer_1;

        init_scene_graph_node_links(&sFatNode.node, GRAPH_NODE_TYPE_DISPLAY_LIST);
        sFatNode.node.flags = (LAYER_OPAQUE << 8) | (sFatNode.node.flags & 0xFF);
        sFatNode.displayList = fatplat_thickwood_mesh_layer_1;
        sInitialized = true;
    }
    return bparam == MB64_WOODPLAT_FULL ? &sFatNode : &sWoodNode;
}

static Gfx *mb64_conveyor_display_list_for_param(u8 bparam) {
    const u8 shape = mb64_conveyor_shape(bparam);
    const u8 state = mb64_conveyor_state(bparam);
    switch (shape) {
        case MB64_CONVEYOR_SHAPE_FLAT:
            return state == MB64_CONVEYOR_STATE_RED ? conveyor_000_displaylist_mesh_layer_1_mat_override_conveyor_top_red_0 :
                   state == MB64_CONVEYOR_STATE_BLUE ? conveyor_000_displaylist_mesh_layer_1_mat_override_conveyor_top_blue_1 :
                                conveyor_000_displaylist_mesh_layer_1;
        case MB64_CONVEYOR_SHAPE_SLOPE:
            return state == MB64_CONVEYOR_STATE_RED ? conveyor_slope_000_displaylist_mesh_layer_1_mat_override_conveyor_top_red_0 :
                   state == MB64_CONVEYOR_STATE_BLUE ? conveyor_slope_000_displaylist_mesh_layer_1_mat_override_conveyor_top_blue_1 :
                                conveyor_slope_000_displaylist_mesh_layer_1;
        case MB64_CONVEYOR_SHAPE_DOWNSLOPE:
            return state == MB64_CONVEYOR_STATE_RED ? conveyor_dslope_000_displaylist_mesh_layer_1_mat_override_conveyor_top_red_0 :
                   state == MB64_CONVEYOR_STATE_BLUE ? conveyor_dslope_000_displaylist_mesh_layer_1_mat_override_conveyor_top_blue_1 :
                                conveyor_dslope_000_displaylist_mesh_layer_1;
        default:
            return state == MB64_CONVEYOR_STATE_RED ? conveyor_half_000_displaylist_mesh_layer_1_mat_override_conveyor_top_red_0 :
                   state == MB64_CONVEYOR_STATE_BLUE ? conveyor_half_000_displaylist_mesh_layer_1_mat_override_conveyor_top_blue_1 :
                                conveyor_half_000_displaylist_mesh_layer_1;
    }
}

static Gfx *mb64_onoff_block_display_list(u8 bparam, bool active) {
    const u8 color = bparam < MB64_ONOFF_COLOR_COUNT ? bparam : MB64_ONOFF_RENDER_COLOR_YELLOW;
    if (active) {
        switch (color) {
            case MB64_ONOFF_COLOR_BLUE: return (Gfx *) onoffblock2_000_displaylist_mesh_layer_1_mat_override_blueblock_0;
            case MB64_ONOFF_RENDER_COLOR_YELLOW: return (Gfx *) onoffblock2_000_displaylist_mesh_layer_1_mat_override_yellowblock_1;
            default: return (Gfx *) onoffblock2_000_displaylist_mesh_layer_1;
        }
    }
    switch (color) {
        case MB64_ONOFF_COLOR_BLUE: return (Gfx *) onoffblock1_000_displaylist_mesh_layer_1_mat_override_blueblock_0;
        case MB64_ONOFF_RENDER_COLOR_YELLOW: return (Gfx *) onoffblock1_000_displaylist_mesh_layer_1_mat_override_yellowblock_1;
        default: return (Gfx *) onoffblock1_000_displaylist_mesh_layer_1;
    }
}

static struct GraphNodeDisplayList *mb64_onoff_block_display_list_node(u8 bparam, bool active) {
    static struct GraphNodeDisplayList sNodes[MB64_ONOFF_STATE_COUNT][MB64_ONOFF_RENDER_COLOR_COUNT];
    static bool sInitialized = false;
    if (!sInitialized) {
        for (u8 activeIndex = 0; activeIndex < MB64_ONOFF_STATE_COUNT; activeIndex++) {
            for (u8 color = 0; color < MB64_ONOFF_RENDER_COLOR_COUNT; color++) {
                init_scene_graph_node_links(&sNodes[activeIndex][color].node, GRAPH_NODE_TYPE_DISPLAY_LIST);
                sNodes[activeIndex][color].node.flags =
                    (LAYER_OPAQUE << 8) | (sNodes[activeIndex][color].node.flags & 0xFF);
                sNodes[activeIndex][color].displayList =
                    mb64_onoff_block_display_list(color, activeIndex == MB64_ONOFF_ACTIVE_INDEX);
            }
        }
        sInitialized = true;
    }
    const u8 color = bparam < MB64_ONOFF_COLOR_COUNT ? bparam : MB64_ONOFF_RENDER_COLOR_YELLOW;
    return &sNodes[active ? MB64_ONOFF_ACTIVE_INDEX : MB64_ONOFF_INACTIVE_INDEX][color];
}

static const Collision *mb64_conveyor_collision_for_param(u8 bparam) {
    switch (mb64_conveyor_shape(bparam)) {
        case MB64_CONVEYOR_SHAPE_FLAT:
            return conveyor_collision;
        case MB64_CONVEYOR_SHAPE_SLOPE:
            return conveyor_slope_collision;
        case MB64_CONVEYOR_SHAPE_DOWNSLOPE:
            return conveyor_dslope_collision;
        default:
            return conveyor_half_collision;
    }
}

static u8 mb64_conveyor_object_effective_bparam(const struct Object *obj) {
    return obj != NULL ? mb64_conveyor_effective_bparam(obj->oBehParams2ndByte, sMb64PlayOnOff) :
        MB64_CONVEYOR_SHAPE_HALF;
}

static u8 mb64_conveyor_object_visual_bparam(const struct Object *obj) {
    return obj != NULL ? mb64_conveyor_visual_bparam(
        obj->oBehParams2ndByte,
        obj->oAnimState,
        sMb64PlayOnOff) : MB64_CONVEYOR_SHAPE_HALF;
}

int mb64_objects_e2e_conveyor_visual_state(const struct Object *obj) {
    if (obj == NULL ||
        obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        obj->oMb64AuthoredType != MB64_OBJECT_TYPE_CONVEYOR ||
        !obj_has_behavior((struct Object *)obj, bhvMb64Conveyor)) {
        return -1;
    }

    const u8 visualBparam = mb64_conveyor_object_visual_bparam(obj);
    struct GraphNode *expected = (struct GraphNode *) mb64_cached_display_list_node(
        mb64_conveyor_display_list_for_param(visualBparam),
        LAYER_OPAQUE);
    if (obj->header.gfx.sharedChild != expected) {
        return -1;
    }
    return mb64_conveyor_state(visualBparam);
}

static bool mb64_conveyor_object_has_vertical_push(struct Object *obj) {
    return obj != NULL && mb64_conveyor_has_vertical_push(obj->oBehParams2ndByte, sMb64PlayOnOff);
}

int mb64_objects_apply_conveyor_platform_displacement(struct Object *obj, struct Object *platform) {
    if (!mb64_integration_is_active() ||
        obj == NULL ||
        platform == NULL ||
        platform->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        platform->oMb64AuthoredType != MB64_OBJECT_TYPE_CONVEYOR ||
        !obj_has_behavior(platform, bhvMb64Conveyor)) {
        return FALSE;
    }

    const mb64_conveyor_config_t *config = mb64_conveyor_config();
    struct MarioState *m = get_mario_state_from_object(obj);
    f32 posX = m != NULL ? m->pos[0] : obj->oPosX;
    f32 posY = m != NULL ? m->pos[1] : obj->oPosY;
    f32 posZ = m != NULL ? m->pos[2] : obj->oPosZ;
    s16 currentAngle = platform->oFaceAngleYaw;

    if (m != NULL) {
        const u32 actionGroup = m->action & ACT_GROUP_MASK;
        if (actionGroup == ACT_GROUP_MOVING || actionGroup == ACT_GROUP_STATIONARY) {
            const f32 perpendicularDistance =
                (posX - platform->oPosX) * coss(currentAngle) -
                (posZ - platform->oPosZ) * sins(currentAngle);
            if (perpendicularDistance < -config->mario_edge_threshold) {
                currentAngle += 0x2000;
            } else if (perpendicularDistance > config->mario_edge_threshold) {
                currentAngle -= 0x2000;
            }
        }
    } else {
        const f32 perpendicularDistance =
            (posX - platform->oPosX) * coss(currentAngle) -
            (posZ - platform->oPosZ) * sins(currentAngle);
        if (perpendicularDistance < -config->object_edge_threshold) {
            currentAngle += 0x2000;
        } else if (perpendicularDistance > config->object_edge_threshold) {
            currentAngle -= 0x2000;
        }
    }

    const f32 xVel = config->speed * sins(currentAngle);
    const f32 zVel = config->speed * coss(currentAngle);
    posX += xVel;
    posZ += zVel;

    if (m != NULL) {
        m->pos[0] = posX;
        m->pos[2] = posZ;
    } else {
        obj->oPosX = posX;
        obj->oPosY = posY;
        obj->oPosZ = posZ;
    }

    if (m != NULL) {
        if (platform->oMb64ConveyorVerticalPush > 0 && m->forwardVel < config->max_backward_forward_vel) {
            m->forwardVel = config->max_backward_forward_vel;
        }

        const f32 floorHeight = find_floor_height(posX, posY, posZ);
        if (floorHeight < posY - config->leave_floor_delta &&
            abs_angle_diff(m->faceAngle[1], currentAngle) > config->leave_floor_angle_threshold &&
            m->forwardVel > config->leave_floor_forward_vel) {
            m->forwardVel = config->leave_floor_forward_vel;
        }
    }

    return TRUE;
}

static void mb64_apply_onoff_block_visual(struct Object *obj, bool active) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_onoff_block_display_list_node(
        obj->oBehParams2ndByte,
        active);
    obj->collisionData = (Collision *) segmented_to_virtual(onoffblock_collision);
    obj->oAnimState = obj->oBehParams2ndByte < MB64_ONOFF_COLOR_COUNT
        ? obj->oBehParams2ndByte
        : MB64_ONOFF_RENDER_COLOR_YELLOW;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_noteblock_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
        noteblock_Cube_007_mesh_layer_1,
        LAYER_OPAQUE);
    obj->collisionData = (Collision *) segmented_to_virtual(noteblock_collision);
    obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE |
                   OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE |
                   OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
    obj->oCollisionDistance = MB64_TILE_SCALE;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_bullet_bill_cannon_collision_semantics(struct Object *obj) {
    if (obj == NULL) {
        return;
    }

    const mb64_bullet_bill_config_t *config = mb64_bullet_bill_config();
    if (config->cannon_exact_tile_size) {
        obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    }
    obj->oCollisionDistance = config->cannon_collision_distance;
}

static void mb64_apply_conveyor_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    const u8 effectiveBparam = mb64_conveyor_object_effective_bparam(obj);
    const u8 visualBparam = mb64_conveyor_object_visual_bparam(obj);
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
        mb64_conveyor_display_list_for_param(visualBparam),
        LAYER_OPAQUE);
    obj->collisionData = (Collision *) segmented_to_virtual(mb64_conveyor_collision_for_param(effectiveBparam));
    obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    obj->oCollisionDistance = MB64_TILE_SCALE_F;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_timed_block_state(
    struct Object *obj,
    mb64_timed_block_state_t state
) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
        state.visual == MB64_TIMED_BLOCK_VISUAL_SOLID
            ? (Gfx *) onoffblock2_000_displaylist_mesh_layer_1_mat_override_yellowblock_1
            : (Gfx *) onoffblock1_000_displaylist_mesh_layer_1_mat_override_yellowblock_1,
        LAYER_OPAQUE);
    obj->collisionData = (Collision *) segmented_to_virtual(onoffblock_collision);
    const mb64_timed_block_config_t *config = mb64_timed_block_config();
    if (config->exact_tile_size) {
        obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    }
    obj->oCollisionDistance = config->collision_distance;
    obj->oAnimState = state.visual == MB64_TIMED_BLOCK_VISUAL_SOLID ? 2 : 3;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_rfbox_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
        sMb64RfboxDisplayList,
        LAYER_OPAQUE);
    obj->collisionData = (Collision *) segmented_to_virtual(sMb64BreakableBoxCollision);
    obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    obj->oCollisionDistance = MB64_TILE_SCALE_F;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_breakable_box_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
        sMb64BreakableBoxCorkDisplayList,
        LAYER_OPAQUE);
    obj->collisionData = (Collision *) segmented_to_virtual(sMb64BreakableBoxCollision);
    obj->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    obj->oCollisionDistance = MB64_TILE_SCALE_F;
    obj->oAnimState = mb64_breakable_box_config()->cork_anim_state;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_apply_timed_box_visual(struct Object *obj) {
    if (obj == NULL || obj->oMb64AuthoredType != MB64_OBJECT_TYPE_TIMED_BOX ||
        mb64_object_display_spec_for_type(obj->oMb64AuthoredType).runtime !=
            MB64_OBJECT_DISPLAY_DEFAULT) {
        return;
    }
    mb64_apply_breakable_box_visual(obj);
}

static void mb64_refresh_authored_breakable_box_small_visual(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        obj->oMb64AuthoredType != MB64_OBJECT_TYPE_BBOX_SMALL) {
        return;
    }

    mb64_apply_breakable_box_visual(obj);
    obj_scale(obj, 0.31f);
}

int mb64_objects_uses_cork_box_visual(const struct Object *obj) {
    return obj != NULL &&
        obj->header.gfx.sharedChild == (struct GraphNode *) mb64_cached_display_list_node(
            sMb64BreakableBoxCorkDisplayList,
            LAYER_OPAQUE);
}

int mb64_objects_uses_reinforced_box_visual(const struct Object *obj) {
    return obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_RFBOX &&
        obj->header.gfx.sharedChild == (struct GraphNode *) mb64_cached_display_list_node(
            sMb64RfboxDisplayList,
            LAYER_OPAQUE);
}

int mb64_objects_uses_timed_box_visual(const struct Object *obj) {
    return obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMED_BOX &&
        mb64_objects_uses_cork_box_visual(obj);
}

int mb64_objects_uses_timed_box_preview_visual(const struct Object *obj) {
    return obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMED_BOX &&
        obj->header.gfx.sharedChild == (struct GraphNode *) mb64_cached_display_list_node(
            timedbox_hollowbox_mesh_layer_4,
            LAYER_ALPHA);
}

int mb64_objects_uses_timed_block_hollow_yellow_visual(const struct Object *obj) {
    return obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMEDBLOCK &&
        obj->header.gfx.sharedChild == (struct GraphNode *) mb64_cached_display_list_node(
            onoffblock1_000_displaylist_mesh_layer_1_mat_override_yellowblock_1,
            LAYER_OPAQUE);
}

int mb64_objects_uses_timed_block_solid_yellow_visual(const struct Object *obj) {
    return obj != NULL && obj->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMEDBLOCK &&
        obj->header.gfx.sharedChild == (struct GraphNode *) mb64_cached_display_list_node(
            onoffblock2_000_displaylist_mesh_layer_1_mat_override_yellowblock_1,
            LAYER_OPAQUE);
}

static void mb64_apply_exclamation_box_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_exclamation_box_display_list_node_for_param(obj->oBehParams2ndByte);
    obj->oAnimState = mb64_exclamation_box_anim_state(obj->oBehParams2ndByte);
    obj->header.gfx.scale[0] *= MB64_MAKER_MODEL_SCALE;
    obj->header.gfx.scale[1] *= MB64_MAKER_MODEL_SCALE;
    obj->header.gfx.scale[2] *= MB64_MAKER_MODEL_SCALE;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    if (obj->oAction == MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN) {
        obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        return;
    }
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static s32 mb64_exclamation_box_player_cap_model(struct MarioState *m, s32 model) {
    if (m == NULL) {
        return model;
    }

    switch (model) {
        case MODEL_MARIOS_CAP:
            return m->character->capModelId;
        case MODEL_MARIOS_METAL_CAP:
            return m->character->capMetalModelId;
        case MODEL_MARIOS_WING_CAP:
            return m->character->capWingModelId;
        default:
            return model;
    }
}

static const BehaviorScript *mb64_exclamation_box_tracking_behavior(const mb64_exclamation_box_content_t *content) {
    if (mb64_exclamation_box_content_spawns_yellow_coins(content)) {
        return bhvYellowCoin;
    }
    return content != NULL ? mb64_exclamation_box_behavior_token(content->behavior) : NULL;
}

static enum ModelExtendedId mb64_exclamation_box_visual_model(const mb64_exclamation_box_content_t *content) {
    return mb64_exclamation_box_content_spawns_yellow_coins(content)
        ? E_MODEL_YELLOW_COIN
        : E_MODEL_NONE;
}

static void mb64_exclamation_box_register_spawned_content(
    struct Object *spawned,
    enum ModelExtendedId modelToken,
    enum ModelExtendedId visualModel,
    const BehaviorScript *expectedBehavior,
    s32 model,
    struct Object *player
) {
    if (spawned == NULL) {
        return;
    }

    sMb64ExclamationBoxContentSpawns++;
    spawned->oMb64AuthoredType = MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT;
    spawned->oMb64AuthoredImbue = MB64_IMBUE_NONE;
    spawned->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    spawned->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    spawned->oOpacity = 255;
    spawned->oVelY = 20.0f;
    spawned->oForwardVel = 3.0f;
    if (player != NULL) {
        spawned->oMoveAngleYaw = player->oMoveAngleYaw;
        spawned->globalPlayerIndex = player->globalPlayerIndex;
    }
    if (visualModel != E_MODEL_NONE) {
        mb64_apply_coin_visual_for_extended(spawned, visualModel);
    }
    mb64_track_spawned_object(
        spawned,
        visualModel,
        expectedBehavior,
        MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT);

    enum BehaviorId behaviorId = expectedBehavior != NULL
        ? get_id_from_behavior(expectedBehavior)
        : id_bhvSpawnedStar;
    if (behaviorId != id_bhvSpawnedStar) {
        mb64_network_send_spawned_object(spawned, model);
        struct SyncObject *syncObject = sync_object_get(spawned->oSyncID);
        if (syncObject != NULL) {
            syncObject->extendedModelId = modelToken;
        }
    }
}

static void mb64_exclamation_box_spawn_yellow_coin_contents(
    const mb64_exclamation_box_content_t *content,
    struct Object *player
) {
    const u32 spawnCount = mb64_exclamation_box_content_spawn_count(content);
    const enum ModelExtendedId modelToken = E_MODEL_YELLOW_COIN;
    const s32 model = mb64_resolve_extended_model(modelToken);

    for (u32 i = 0; i < spawnCount; i++) {
        struct Object *spawned = spawn_object(o, model, bhvSingleCoinGetsSpawned);
        if (spawned != NULL) {
            spawned->oPosX += ((f32)i - ((f32)spawnCount - 1.0f) * 0.5f) * 24.0f;
            mb64_exclamation_box_register_spawned_content(
                spawned,
                modelToken,
                E_MODEL_YELLOW_COIN,
                bhvYellowCoin,
                model,
                player);
        }
    }
}

static void mb64_exclamation_box_spawn_contents(void) {
    const mb64_exclamation_box_content_t *content =
        mb64_current_exclamation_box_content(o->oBehParams2ndByte);
    if (content == NULL) {
        printf("[MB64_OBJECTS] exclamation_box_unknown_content bparam=%d pos=(%.1f,%.1f,%.1f)\n",
               o->oBehParams2ndByte, o->oPosX, o->oPosY, o->oPosZ);
        return;
    }
    const enum ModelExtendedId modelToken = mb64_exclamation_box_model_token(content->model);
    const BehaviorScript *behavior = mb64_exclamation_box_behavior_token(content->behavior);
    if (behavior == NULL) {
        printf("[MB64_OBJECTS] exclamation_box_unknown_behavior behavior=%u bparam=%d pos=(%.1f,%.1f,%.1f)\n",
               content->behavior, o->oBehParams2ndByte, o->oPosX, o->oPosY, o->oPosZ);
        return;
    }

    struct MarioState *marioState = nearest_mario_state_to_object(o);
    struct Object *player = marioState != NULL ? marioState->marioObj : NULL;
    if (mb64_exclamation_box_content_spawns_yellow_coins(content)) {
        mb64_exclamation_box_spawn_yellow_coin_contents(content, player);
        o->oBehParams &= 0x00FFFFFF;
        o->oBehParams |= (u32) content->beh_params << 24;
        return;
    }

    s32 model = mb64_exclamation_box_player_cap_model(
        marioState,
        mb64_resolve_extended_model(modelToken));
    struct Object *spawned = spawn_object(o, model, behavior);
    if (spawned != NULL) {
        mb64_exclamation_box_register_spawned_content(
            spawned,
            modelToken,
            mb64_exclamation_box_visual_model(content),
            mb64_exclamation_box_tracking_behavior(content),
            model,
            player);
    }

    o->oBehParams &= 0x00FFFFFF;
    o->oBehParams |= (u32) content->beh_params << 24;
    if (modelToken == E_MODEL_STAR) {
        o->oFlags |= OBJ_FLAG_PERSISTENT_RESPAWN;
    }
}

u32 mb64_objects_e2e_exclamation_box_content_spawns(void) {
    return sMb64ExclamationBoxContentSpawns;
}

u32 mb64_objects_e2e_exclamation_box_content_expected_items(void) {
    u32 expected = 0;
    for (u8 bparam = 0; bparam < MB64_EXCLAMATION_BOX_TYPE_COUNT; bparam++) {
        expected += mb64_exclamation_box_content_spawn_count(
            mb64_current_exclamation_box_content(bparam));
    }
    return expected;
}

static void mb64_exclamation_box_act_init(void) {
    o->oAction = MB64_EXCLAMATION_BOX_ACT_ACTIVE;
    o->oAnimState = mb64_exclamation_box_anim_state(o->oBehParams2ndByte);
}

static void mb64_exclamation_box_act_outline(void) {
    o->oAction = MB64_EXCLAMATION_BOX_ACT_ACTIVE;
    cur_obj_set_model(smlua_model_util_load(E_MODEL_EXCLAMATION_BOX));
}

static void mb64_exclamation_box_act_active(void) {
    const mb64_exclamation_box_config_t *config = mb64_exclamation_box_config();

    obj_set_hitbox(o, &sExclamationBoxHitbox);
    if (o->oTimer == 0) {
        cur_obj_unhide();
        cur_obj_become_tangible();
        o->oInteractStatus = 0;
        o->oPosY = o->oHomeY;
        o->oGraphYOffset = 0.0f;
    }

    if (nearest_mario_state_to_object(o) == &gMarioStates[0] &&
        cur_obj_was_attacked_or_ground_pounded()) {
        cur_obj_become_intangible();
        o->oExclamationBoxUnkFC = config->scale_angle_start;
        o->oVelY = config->hit_launch_vel_y;
        o->oGravity = config->hit_gravity;
        o->oFloorHeight = o->oPosY;
        o->oAction = MB64_EXCLAMATION_BOX_ACT_SCALING;
        network_send_object(o);
        queue_rumble_data_object(o, 5, 80);
    }
    load_object_collision_model();
}

static void mb64_exclamation_box_act_scaling(void) {
    const mb64_exclamation_box_config_t *config = mb64_exclamation_box_config();

    cur_obj_move_using_fvel_and_gravity();
    if (o->oVelY < 0.0f) {
        o->oVelY = 0.0f;
        o->oGravity = 0.0f;
    }

    o->oExclamationBoxUnkF8 = (sins(o->oExclamationBoxUnkFC) + 1.0f) * config->squash_scale_factor;
    o->oExclamationBoxUnkF4 = (-sins(o->oExclamationBoxUnkFC) + 1.0f) * config->stretch_scale_factor +
        config->stretch_scale_offset;
    o->oGraphYOffset = (-sins(o->oExclamationBoxUnkFC) + 1.0f) * config->graph_y_offset_factor;
    o->oExclamationBoxUnkFC += config->scale_angle_step;
    o->header.gfx.scale[0] = o->oExclamationBoxUnkF4 * config->model_scale;
    o->header.gfx.scale[1] = o->oExclamationBoxUnkF8 * config->model_scale;
    o->header.gfx.scale[2] = o->oExclamationBoxUnkF4 * config->model_scale;

    if (mb64_exclamation_box_should_explode(o->oTimer)) {
        o->oAction = MB64_EXCLAMATION_BOX_ACT_EXPLODE;
    }
}

static void mb64_exclamation_box_act_explode(void) {
    const mb64_exclamation_box_content_t *content =
        mb64_current_exclamation_box_content(o->oBehParams2ndByte);
    if (mb64_network_is_local_authority(o)) {
        mb64_exclamation_box_spawn_contents();
    }
    spawn_mist_particles_variable(0, 0, 46.0f);
    spawn_triangle_break_particles(20, 139, 0.3f, o->oAnimState);
    create_sound_spawner(SOUND_GENERAL_BREAK_BOX);

    if (content != NULL && content->do_respawn) {
        o->oAction = MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN;
        cur_obj_become_intangible();
        o->oPosY = o->oHomeY;
        o->oGraphYOffset = 0.0f;
        cur_obj_hide();
        return;
    }

    obj_mark_for_deletion(o);
}

static void mb64_exclamation_box_act_wait_for_respawn(void) {
    if (mb64_exclamation_box_should_respawn(o->oTimer)) {
        o->oAction = MB64_EXCLAMATION_BOX_ACT_ACTIVE;
        sync_object_forget_last_reliable_packet(o->oSyncID);
    }
}

static void mb64_exclamation_box_update(void) {
    switch (o->oAction) {
        case MB64_EXCLAMATION_BOX_ACT_INIT:
            mb64_exclamation_box_act_init();
            break;
        case MB64_EXCLAMATION_BOX_ACT_OUTLINE:
            mb64_exclamation_box_act_outline();
            break;
        case MB64_EXCLAMATION_BOX_ACT_ACTIVE:
            mb64_exclamation_box_act_active();
            break;
        case MB64_EXCLAMATION_BOX_ACT_SCALING:
            mb64_exclamation_box_act_scaling();
            break;
        case MB64_EXCLAMATION_BOX_ACT_EXPLODE:
            mb64_exclamation_box_act_explode();
            break;
        case MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN:
            mb64_exclamation_box_act_wait_for_respawn();
            break;
        default:
            o->oAction = MB64_EXCLAMATION_BOX_ACT_INIT;
            break;
    }
}

static void mb64_attach_native_geo(struct Object *obj, const mb64_obj_t *src, const struct Mb64ObjectAdapter *adapter) {
    if (obj == NULL || src == NULL) {
        return;
    }
    if (adapter->modelSource != MB64_MODEL_NATIVE_GEO) {
        return;
    }

    switch (src->type) {
        case MB64_OBJECT_TYPE_TREE:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
                mb64_tree_display_list_for_param(src->bparam), LAYER_ALPHA);
            if (obj->header.gfx.sharedChild != NULL) {
                obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
                obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            }
            break;

        case MB64_OBJECT_TYPE_EXCL_BOX:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_exclamation_box_display_list_node(src);
            obj->oAnimState = mb64_exclamation_box_anim_state(src->bparam);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            break;

        case MB64_OBJECT_TYPE_BBOX_NORMAL:
            mb64_apply_breakable_box_visual(obj);
            break;

        case MB64_OBJECT_TYPE_BUTTON:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
                mb64_onoff_state_from_bparam(src->bparam) == MB64_ONOFF_COLOR_BLUE
                    ? onoffbutton_000_displaylist_mesh_layer_1_mat_override_blueswitch_0
                    : onoffbutton_000_displaylist_mesh_layer_1,
                LAYER_OPAQUE);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            break;

        case MB64_OBJECT_TYPE_ON_OFF_BLOCK:
            mb64_apply_onoff_block_visual(obj, mb64_onoff_block_is_active(src->bparam, sMb64PlayOnOff));
            break;

        case MB64_OBJECT_TYPE_PLATFORM_LOOPING:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
                loopingp_blaster_001_mesh_layer_1,
                LAYER_OPAQUE);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            break;

        case MB64_OBJECT_TYPE_PLATFORM_TRACK:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_cached_display_list_node(
                mb64_checkerboard_platform_seg8_dl_0800D680,
                LAYER_OPAQUE);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            break;

        case MB64_OBJECT_TYPE_WOODPLAT:
            obj->header.gfx.sharedChild = (struct GraphNode *) mb64_woodplat_display_list_node_for_param(src->bparam);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            break;

        case MB64_OBJECT_TYPE_NOTEBLOCK:
            mb64_apply_noteblock_visual(obj);
            break;

        case MB64_OBJECT_TYPE_CONVEYOR:
            mb64_apply_conveyor_visual(obj);
            break;

        case MB64_OBJECT_TYPE_TIMEDBLOCK:
            mb64_apply_timed_block_state(obj, mb64_timed_block_state(0));
            break;

        case MB64_OBJECT_TYPE_RFBOX:
            mb64_apply_rfbox_visual(obj);
            break;

        default:
            break;
    }
}

void bhv_mb64_exclamation_box_init(void) {
    struct SyncObject* so = sync_object_init(o, SYNC_DISTANCE_ONLY_EVENTS);
    if (so != NULL) {
        so->syncDeathEvent = FALSE;
        sync_object_init_field(o, o->oAction);
        sync_object_init_field(o, o->oTimer);
        sync_object_init_field(o, o->oPosX);
        sync_object_init_field(o, o->oPosY);
        sync_object_init_field(o, o->oPosZ);
        sync_object_init_field(o, o->oExclamationBoxUnkFC);
    }
    mb64_apply_exclamation_box_visual(o);
}

void bhv_mb64_exclamation_box_loop(void) {
    cur_obj_scale(2.0f);
    mb64_exclamation_box_update();
    mb64_apply_exclamation_box_visual(o);
}

static struct ObjectHitbox sMb64BulletBillHitbox = {
    .interactType = INTERACT_DAMAGE,
};

static struct ObjectHitbox sMb64PokeyBodyPartHitbox = {
    .interactType = INTERACT_BOUNCE_TOP,
};

static struct ObjectHitbox sMb64BreakableBoxHitbox = {
    .interactType = INTERACT_BREAKABLE,
};

static struct ObjectHitbox sMb64RfboxHitbox = {
    .interactType = INTERACT_BREAKABLE,
};

static struct ObjectHitbox sMb64MoneybagHiddenHitbox = {
    .interactType = INTERACT_DAMAGE,
    .downOffset = 0,
    .damageOrCoinValue = 2,
    .health = 1,
    .numLootCoins = 0,
    .radius = 120,
    .height = 60,
    .hurtboxRadius = 100,
    .hurtboxHeight = 50,
};

static u8 sMb64PokeyBodyPartAttackHandlers[] = {
    /* ATTACK_PUNCH:                 */ ATTACK_HANDLER_KNOCKBACK,
    /* ATTACK_KICK_OR_TRIP:          */ ATTACK_HANDLER_KNOCKBACK,
    /* ATTACK_FROM_ABOVE:            */ ATTACK_HANDLER_DIE_IF_HEALTH_NON_POSITIVE,
    /* ATTACK_GROUND_POUND_OR_TWIRL: */ ATTACK_HANDLER_DIE_IF_HEALTH_NON_POSITIVE,
    /* ATTACK_FAST_ATTACK:           */ ATTACK_HANDLER_KNOCKBACK,
    /* ATTACK_FROM_BELOW:            */ ATTACK_HANDLER_KNOCKBACK,
};

static void mb64_pokey_update_quicksand_depth(struct Object *obj) {
    if (obj == NULL || obj->oFloor == NULL) {
        return;
    }

    switch (obj->oFloor->type) {
        case SURFACE_INSTANT_QUICKSAND:
            obj->oMb64PokeyQuicksandDepth += 1.0f;
            break;
        case SURFACE_DEEP_QUICKSAND:
            if (obj->oMb64PokeyQuicksandDepth < 15.0f) {
                obj->oMb64PokeyQuicksandDepth += 1.0f;
            }
            break;
        default:
            if (obj->oMb64PokeyQuicksandDepth <= 10.0f) {
                obj->oMb64PokeyQuicksandDepth = 0.0f;
            } else {
                obj->oMb64PokeyQuicksandDepth -= 10.0f;
            }
            break;
    }
}

extern s32 approach_f32_ptr(f32 *px, f32 target, f32 delta);
extern s16 random_linear_offset(s16 base, s16 range);
extern s16 obj_random_fixed_turn(s16 delta);
extern s32 obj_resolve_collisions_and_turn(s16 targetYaw, s16 turnSpeed);
extern s32 obj_bounce_off_walls_edges_objects(s32 *targetYaw);
extern s32 obj_handle_attacks(struct ObjectHitbox *hitbox, s32 attackedMarioAction, u8 *attackHandlers);
extern s32 obj_update_standard_actions(f32 scale);
extern void obj_die_if_health_non_positive(void);
extern void obj_update_blinking(s32 *blinkTimer, s16 baseCycleLength, s16 cycleLengthRange, s16 blinkLength);
extern void treat_far_home_as_mario(f32 threshold, s32 *distanceToPlayer, s32 *angleToPlayer);
extern void breakable_box_init(void);

static bool mb64_e2e_debug_bullet(void);
static s32 mb64_e2e_bullet_model(void);
static bool mb64_e2e_compare_contains(struct Object *candidate);

static u16 mb64_model_for_token(const char *token) {
    if (token == NULL) {
        return MODEL_NONE;
    }
    if (strcmp(token, "MODEL_MAKER_POKEY_HEAD") == 0) {
        return mb64_pokey_head_model();
    }
    if (strcmp(token, "MODEL_MAKER_POKEY_BODY") == 0) {
        return mb64_pokey_body_model();
    }
    if (strcmp(token, "MODEL_MAKER_WOODPLAT") == 0) {
        if (sMb64WoodPlatModel == MODEL_NONE) {
            sMb64WoodPlatModel = mb64_model_load(E_MODEL_MAKER_WOODPLAT);
        }
        return sMb64WoodPlatModel;
    }
    if (strcmp(token, "MODEL_MAKER_FATPLAT") == 0) {
        if (sMb64FatPlatModel == MODEL_NONE) {
            sMb64FatPlatModel = mb64_model_load(E_MODEL_MAKER_FATPLAT);
        }
        return sMb64FatPlatModel;
    }
    if (strcmp(token, "MODEL_BILL_MAKER") == 0) {
        return mb64_e2e_bullet_model();
    }
    if (strcmp(token, "MODEL_BILL_MAKER_2") == 0) {
        return mb64_model_load(E_MODEL_MB64_BILL_MAKER);
    }
    if (strcmp(token, "MODEL_HAMMER") == 0) {
        mb64_native_model_for_extended(E_MODEL_MB64_HAMMER, &sMb64HammerModel);
        return sMb64HammerModel;
    }
    return MODEL_NONE;
}

static bool mb64_e2e_debug_bullet(void) {
    static bool sInitialized = false;
    static bool sEnabled = false;
    if (!sInitialized) {
        const char *enabled = getenv("MB64_E2E_DEBUG_BULLET");
        sEnabled = enabled != NULL && enabled[0] != '\0' && enabled[0] != '0';
        sInitialized = true;
    }
    return sEnabled;
}

static f32 mb64_bullet_bill_launch_speed(void) {
    static bool sInitialized = false;
    static f32 sSpeed = 0.0f;
    if (!sInitialized) {
        const mb64_bullet_bill_config_t *config = mb64_bullet_bill_config();
        sSpeed = config->launch_forward_speed;
        const char *value = getenv("MB64_E2E_BULLET_SPEED");
        if (value != NULL && value[0] != '\0') {
            f32 parsed = (f32)atof(value);
            if (parsed > 0.0f) {
                sSpeed = parsed;
            }
        }
        sInitialized = true;
    }
    return sSpeed;
}

static const char *mb64_e2e_env(const char *name) {
    const char *value = getenv(name);
    return value != NULL && value[0] != '\0' ? value : NULL;
}

static f32 mb64_e2e_env_f32(const char *name, f32 fallback) {
    const char *value = mb64_e2e_env(name);
    return value != NULL ? (f32)atof(value) : fallback;
}

static s16 mb64_e2e_env_s16(const char *name, s16 fallback) {
    const char *value = mb64_e2e_env(name);
    return value != NULL ? (s16)strtol(value, NULL, 0) : fallback;
}

static s32 mb64_e2e_bullet_model(void) {
    const char *value = mb64_e2e_env("MB64_E2E_BULLET_MODEL");
    if (value != NULL && strcmp(value, "raw") == 0) {
        return MODEL_BULLET_BILL;
    }
    if (value == NULL || strcmp(value, "geo") == 0 || strcmp(value, "stock") == 0) {
        if (sMb64BulletBillModel == MODEL_NONE) {
            sMb64BulletBillModel = smlua_model_util_load(E_MODEL_BULLET_BILL);
        }
        return sMb64BulletBillModel;
    }
    if (value != NULL && strcmp(value, "geo_cached") == 0) {
        if (sMb64BulletBillModel == MODEL_NONE) {
            sMb64BulletBillModel = smlua_model_util_load(E_MODEL_BULLET_BILL);
        }
        return sMb64BulletBillModel;
    }
    if (sMb64BulletBillModel == MODEL_NONE) {
        sMb64BulletBillModel = smlua_model_util_load(E_MODEL_BULLET_BILL);
    }
    return sMb64BulletBillModel;
}

static u16 mb64_bullet_bill_model_for_mode(const char *mode) {
    if (mode == NULL || strcmp(mode, "raw") == 0) {
        return MODEL_BULLET_BILL;
    }
    if (strcmp(mode, "geo") == 0) {
        return smlua_model_util_load(E_MODEL_BULLET_BILL);
    }
    if (strcmp(mode, "geo_cached") == 0) {
        return smlua_model_util_load(E_MODEL_BULLET_BILL);
    }
    if (strcmp(mode, "mb64_ext") == 0) {
        return mb64_model_load(E_MODEL_MB64_BULLET_BILL);
    }
    return MODEL_NONE;
}

static const BehaviorScript *mb64_bullet_bill_behavior_for_mode(const char *mode) {
    if (mode != NULL && strcmp(mode, "bullet") == 0) {
        return bhvBulletBill;
    }
    if (mode != NULL && strcmp(mode, "mb64") == 0) {
        return bhvMb64BulletBill;
    }
    return bhvStaticObject;
}

static s16 mb64_e2e_bullet_yaw(s16 fallback) {
    return mb64_e2e_env_s16("MB64_E2E_BULLET_YAW", fallback);
}

static bool mb64_e2e_debug_pokey(void) {
    static bool sInitialized = false;
    static bool sEnabled = false;
    if (!sInitialized) {
        const char *enabled = getenv("MB64_E2E_DEBUG_POKEY");
        sEnabled = enabled != NULL && enabled[0] != '\0' && enabled[0] != '0';
        sInitialized = true;
    }
    return sEnabled;
}

void bhv_mb64_bullet_bill_init(void) {
    o->oIntangibleTimer = -1;
    o->oBulletBillInitialMoveYaw = o->oMoveAngleYaw;
    if (!sync_object_is_initialized(o->oSyncID)) {
        sync_object_init(o, 4000.0f);
        sync_object_init_field(o, o->oAction);
        sync_object_init_field(o, o->oTimer);
        sync_object_init_field(o, o->oPosX);
        sync_object_init_field(o, o->oPosY);
        sync_object_init_field(o, o->oPosZ);
        sync_object_init_field(o, o->oMoveAngleYaw);
        sync_object_init_field(o, o->oFaceAngleYaw);
        sync_object_init_field(o, o->oFaceAnglePitch);
        sync_object_init_field(o, o->oFaceAngleRoll);
        sync_object_init_field(o, o->oForwardVel);
        sync_object_init_field(o, o->oMoveFlags);
    }
}

void bhv_mb64_podoboo_loop(void) {
    const mb64_podoboo_config_t *config = mb64_podoboo_config();
    struct Surface *floor = NULL;
    struct Object *flame = NULL;

    switch (o->oAction) {
        case MB64_PODOBOO_ACT_INIT:
            o->oHomeX = find_floor(o->oPosX, o->oPosY, o->oPosZ, &floor);
            o->oAction = MB64_PODOBOO_ACT_FALL_INTO_LAVA;
            o->oFaceAngleRoll = config->landing_roll_angle;
            o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            break;
        case MB64_PODOBOO_ACT_FALL_INTO_LAVA:
            o->oVelY -= config->gravity;
            o->oPosY += o->oVelY;
            if (o->oFaceAngleRoll < config->landing_roll_angle) {
                o->oFaceAngleRoll += config->roll_step;
            } else {
                o->oFaceAngleRoll = config->landing_roll_angle;
            }
            if (o->oPosY < o->oHomeX) {
                for (int i = 0; i < config->splash_flame_count; i++) {
                    flame = spawn_object(o, MODEL_RED_FLAME, bhvKoopaShellFlame);
                    if (flame != NULL) {
                        flame->oPosY += config->flame_y_offset;
                    }
                }
                cur_obj_play_sound_2(SOUND_OBJ_DIVING_INTO_WATER);
                o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                o->oAction = MB64_PODOBOO_ACT_IDLE_IN_LAVA;
                o->oTimer = 0;
                o->oPosY = o->oHomeX;
                o->oVelY = 0.0f;
            }
            break;
        case MB64_PODOBOO_ACT_IDLE_IN_LAVA:
            cur_obj_become_intangible();
            if (mb64_podoboo_should_reset_idle_timer(o->oDistanceToMario)) {
                o->oTimer = 0;
            }
            if (mb64_podoboo_should_spawn_warmup_flame(o->oTimer)) {
                flame = spawn_object(o, MODEL_RED_FLAME, bhvKoopaShellFlame);
                if (flame != NULL) {
                    flame->oPosY += config->flame_y_offset;
                }
            }
            if (mb64_podoboo_should_launch(o->oTimer)) {
                o->oHomeZ = o->oPosY;
                o->oVelY = mb64_podoboo_launch_velocity(o->oHomeZ, o->oHomeY);
                cur_obj_become_tangible();
                o->oAction = MB64_PODOBOO_ACT_JUMP;
                o->oFaceAngleRoll = 0;
                cur_obj_play_sound_2(SOUND_OBJ_FLAME_BLOWN);
                o->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            }
            break;
        case MB64_PODOBOO_ACT_JUMP:
            o->oPosY += o->oVelY;
            o->oVelY -= config->gravity;
            if (o->oVelY < 0.0f) {
                o->oAction = MB64_PODOBOO_ACT_FALL_INTO_LAVA;
            }
            break;
    }
}

static f32 mb64_woodplat_stack_height_for_object_list(struct Object *basePlat) {
    uint8_t bparams[MB64_OBJECT_LIMIT];
    size_t count = 0;
    struct Object *cur = basePlat;

    while (cur != NULL && count < sizeof(bparams) / sizeof(bparams[0])) {
        bparams[count++] = cur->oBehParams2ndByte;
        cur = cur->oWoodPlatAbovePlatform;
    }

    return mb64_woodplat_stack_height(bparams, count);
}

static void mb64_woodplat_apply_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj->header.gfx.sharedChild = (struct GraphNode *) mb64_woodplat_display_list_node_for_param(obj->oBehParams2ndByte);
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_woodplat_check_above(void) {
    const mb64_woodplat_config_t *config = mb64_woodplat_config();
    struct Object *platform;
    f32 dist;

    if (o->oBehParams2ndByte != MB64_WOODPLAT_FULL) {
        return;
    }

    o->oPosY += config->fat_height;
    platform = cur_obj_nearest_object_with_behavior(bhvMb64WoodPlat);
    if (platform == NULL) {
        o->oPosY -= config->fat_height;
        return;
    }

    dist = dist_between_objects(o, platform);
    o->oPosY -= config->fat_height;
    if (mb64_woodplat_should_stack(o->oBehParams2ndByte, dist)) {
        o->oWoodPlatAbovePlatform = platform;
        platform->oWoodPlatIsStacked = TRUE;
    }
}

void bhv_mb64_woodplat_init(void) {
    const mb64_woodplat_config_t *config = mb64_woodplat_config();

    mb64_woodplat_apply_visual(o);
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->hitboxDownOffset = 0.0f;
    o->oGravity = config->gravity;
    o->oBuoyancy = config->buoyancy;
    mb64_woodplat_check_above();
}

void bhv_mb64_woodplat_loop(void) {
    const mb64_woodplat_config_t *config = mb64_woodplat_config();
    f32 waterLevel;
    Vec3f oldCollisionPos;
    struct Object *curPlat;

    if (o->oWoodPlatIsStacked) {
        return;
    }

    if (o->oTimer == 1 && o->prevObj == NULL) {
        o->prevObj = spawn_object(o, MODEL_NONE, bhvMb64WoodPlatCol);
        if (o->prevObj != NULL) {
            o->prevObj->prevObj = o;
            obj_copy_pos(o->prevObj, o);
            o->hitboxHeight = mb64_woodplat_stack_height_for_object_list(o);
        }
    }

    if (o->prevObj == NULL || o->prevObj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (!mb64_woodplat_should_use_water_physics(o->oBehParams2ndByte)) {
        waterLevel = mb64_collision_find_water_level(o->oHomeX, o->oHomeY + config->water_probe_y, o->oHomeZ);
        o->oVelX = 0.0f;
        o->oVelY = 0.0f;
        o->oVelZ = 0.0f;
        o->oForwardVel = 0.0f;
        cur_obj_set_pos_to_home();
        obj_copy_pos(o->prevObj, o);
        vec3f_set(o->header.gfx.pos, o->oPosX, o->oPosY, o->oPosZ);
        o->header.gfx.angle[0] = o->oFaceAnglePitch;
        o->header.gfx.angle[1] = o->oFaceAngleYaw;
        o->header.gfx.angle[2] = o->oFaceAngleRoll;
        mb64_e2e_record_woodplat_water_sample(o, waterLevel, TRUE, o->oWoodPlatIsStacked);
        return;
    }

    add_obj_to_physics_list(o);

    waterLevel = mb64_collision_find_water_level(o->oPosX, o->oPosY + config->water_probe_y, o->oPosZ);
    mb64_e2e_record_woodplat_water_sample(
        o, waterLevel,
        o->prevObj != NULL && o->prevObj->activeFlags != ACTIVE_FLAG_DEACTIVATED,
        o->oWoodPlatIsStacked);
    if (waterLevel > o->oPosY) {
        const f32 previousVelY = o->oVelY;
        const u8 marioOnPlatform = gMarioObject != NULL && gMarioObject->platform == o->prevObj;
        const u8 groundPoundLanding = gMarioState->action == ACT_GROUND_POUND_LAND;
        const f32 nextVelY = mb64_woodplat_water_velocity(
            previousVelY, waterLevel, o->oPosY, marioOnPlatform, groundPoundLanding);
        mb64_e2e_record_woodplat_water_update(
            o, waterLevel, previousVelY, nextVelY, marioOnPlatform, groundPoundLanding);
        o->oVelY = nextVelY;
    }

    cur_obj_update_floor();
    cur_obj_update_ceiling();
    if (mb64_woodplat_should_use_simple_wall_checks(
            o->oFloor != NULL && o->oFloorType == SURFACE_CONVEYOR,
            o->oFloor != NULL && mb64_conveyor_object_has_vertical_push(o->oFloor->object),
            (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) != 0)) {
        o->oFlags |= OBJ_FLAG_SIMPLE_WALL_CHECKS;
    } else {
        o->oFlags &= ~OBJ_FLAG_SIMPLE_WALL_CHECKS;
    }
    cur_obj_move_standard(config->steep_slope_degrees);
    if (config->follows_moving_floors && o->oFloor != NULL &&
        o->oFloor->object != NULL &&
        o->oFloor->object->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        /* Native MB64's cur_obj_move_standard() applies its floor object's
         * displacement after movement. CoopDx omits that MB64 extension, so
         * preserve the source behavior through its platform API here. */
        apply_platform_displacement(o, o->oFloor->object);
        o->platform = o->oFloor->object;
    } else {
        o->platform = NULL;
    }
    cur_obj_resolve_wall_collisions();

    if (mb64_woodplat_should_die_on_death_barrier(
            o->oFloor != NULL,
            o->oFloorType == SURFACE_DEATH_PLANE,
            o->oPosY,
            o->oFloorHeight)) {
        o->prevObj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
        curPlat = o;
        while (curPlat != NULL) {
            curPlat->activeFlags = ACTIVE_FLAG_DEACTIVATED;
            curPlat = curPlat->oWoodPlatAbovePlatform;
        }
        return;
    }

    vec3f_set(oldCollisionPos, o->prevObj->oPosX, o->prevObj->oPosY, o->prevObj->oPosZ);
    obj_copy_pos(o->prevObj, o);
    vec3f_copy(o->header.gfx.pos, oldCollisionPos);
    o->header.gfx.angle[0] = o->oFaceAnglePitch;
    o->header.gfx.angle[1] = o->oFaceAngleYaw;
    o->header.gfx.angle[2] = o->oFaceAngleRoll;

    curPlat = o;
    while (curPlat->oWoodPlatAbovePlatform != NULL) {
        curPlat->oWoodPlatAbovePlatform->oPosX = curPlat->header.gfx.pos[0];
        curPlat->oWoodPlatAbovePlatform->oPosY = curPlat->header.gfx.pos[1];
        curPlat->oWoodPlatAbovePlatform->oPosZ = curPlat->header.gfx.pos[2];
        curPlat = curPlat->oWoodPlatAbovePlatform;
        curPlat->oPosY += config->fat_height;
        vec3f_set(curPlat->header.gfx.pos, curPlat->oPosX, curPlat->oPosY, curPlat->oPosZ);
        curPlat->header.gfx.angle[0] = curPlat->oFaceAnglePitch;
        curPlat->header.gfx.angle[1] = curPlat->oFaceAngleYaw;
        curPlat->header.gfx.angle[2] = curPlat->oFaceAngleRoll;
    }
}

void bhv_mb64_woodplat_col_init(void) {
    f32 height = mb64_woodplat_stack_height_for_object_list(o->prevObj);

    o->collisionData = (Collision *) segmented_to_virtual(woodplat_collision);
    o->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    o->oCollisionDistance = height;
    o->header.gfx.scale[1] = height / 100.0f;
}

static struct ObjectHitbox sMb64GreenCoinHitbox = {
    .interactType = INTERACT_COIN,
};

extern s32 bhv_coin_sparkles_init(void);

static void mb64_apply_green_coin_visual(struct Object *obj) {
    enum {
        MB64_GREEN_COIN_FRAME_COUNT = 8,
    };
    static const Gfx *sFrames[MB64_GREEN_COIN_FRAME_COUNT] = {
        (Gfx *) mb64_coin_seg3_dl_green_front,
        (Gfx *) mb64_coin_seg3_dl_green_front,
        (Gfx *) mb64_coin_seg3_dl_green_tilt_right,
        (Gfx *) mb64_coin_seg3_dl_green_tilt_right,
        (Gfx *) mb64_coin_seg3_dl_green_side,
        (Gfx *) mb64_coin_seg3_dl_green_side,
        (Gfx *) mb64_coin_seg3_dl_green_tilt_left,
        (Gfx *) mb64_coin_seg3_dl_green_tilt_left,
    };
    static struct GraphNodeDisplayList sNodes[MB64_GREEN_COIN_FRAME_COUNT];
    static bool sInitialized = false;

    if (obj == NULL) {
        return;
    }
    if (!sInitialized) {
        for (s32 i = 0; i < MB64_GREEN_COIN_FRAME_COUNT; i++) {
            mb64_init_static_display_list_node(&sNodes[i], sFrames[i], LAYER_ALPHA);
        }
        sInitialized = true;
    }

    obj->header.gfx.sharedChild = (struct GraphNode *) &sNodes[obj->oAnimState & (MB64_GREEN_COIN_FRAME_COUNT - 1)];
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

void bhv_mb64_green_coin_init(void) {
    const mb64_green_coin_config_t *config = mb64_green_coin_config();

    cur_obj_set_behavior(bhvMb64GreenCoin);
    sMb64GreenCoinHitbox.damageOrCoinValue = (s32)config->damage_or_coin_value;
    sMb64GreenCoinHitbox.radius = (s32)config->hitbox_radius;
    sMb64GreenCoinHitbox.height = (s32)config->hitbox_height;
    obj_set_hitbox(o, &sMb64GreenCoinHitbox);
    mb64_apply_green_coin_visual(o);
    cur_obj_update_floor_height();
}

void bhv_mb64_green_coin_loop(void) {
    bhv_coin_sparkles_init();
    o->oAnimState++;
    mb64_apply_green_coin_visual(o);
}

void bhv_mb64_noteblock_init(void) {
    mb64_apply_noteblock_visual(o);
}

void bhv_mb64_noteblock_loop(void) {
    mb64_apply_noteblock_visual(o);
    const mb64_noteblock_config_t *config = mb64_noteblock_config();
    load_object_collision_model();
    o->oGraphYOffset = sins(mb64_noteblock_graph_angle(o->oTimer)) * o->oVelY;
    o->oVelY = mb64_noteblock_next_velocity(o->oVelY);
    o->header.gfx.throwMatrix = NULL;

    if (!mb64_noteblock_should_bounce(
            (gMarioState->action & ACT_FLAG_INTANGIBLE) != 0,
            (gMarioState->action & ACT_FLAG_SWIMMING) != 0,
            gMarioState->health,
            cur_obj_is_mario_on_platform())) {
        return;
    }

    o->oTimer = 0;
    o->oVelY = config->bounce_graph_vel_y;
    cur_obj_play_sound_2(SOUND_GENERAL_CRAZY_BOX_BOING_SLOW);
    reset_mario_pitch(gMarioState);

    u32 targetAction = ACT_DOUBLE_JUMP;
    u32 targetSubaction = 0;
    const u32 metalMario = gMarioState->action & ACT_FLAG_METAL_WATER;

    if (gMarioState->heldObj != NULL) {
        if (obj_has_behavior(gMarioState->heldObj, bhvJumpingBox)) {
            targetAction = ACT_CRAZY_BOX_BOUNCE;
            targetSubaction = 2;
        } else if (obj_has_behavior(gMarioState->heldObj, bhvBreakableBoxSmall)) {
            targetAction = metalMario ? ACT_HOLD_METAL_WATER_JUMP : ACT_HOLD_JUMP;
        } else {
            mario_stop_riding_and_holding(gMarioState);
        }
    } else if (gMarioState->riddenObj != NULL) {
        targetAction = ACT_RIDING_SHELL_JUMP;
    } else if (metalMario) {
        targetAction = ACT_METAL_WATER_JUMP;
    }

    set_mario_action(gMarioState, targetAction, targetSubaction);
    gMarioState->vel[1] = config->bounce_mario_vel_y;
    gMarioState->squishTimer = 0;
}

void bhv_mb64_conveyor_init(void) {
    o->oAnimState = mb64_conveyor_state(o->oBehParams2ndByte);
    o->oMb64ConveyorVerticalPush = mb64_conveyor_initial_vertical_push(o->oBehParams2ndByte);
    mb64_apply_conveyor_visual(o);
}

void bhv_mb64_conveyor_loop(void) {
    if (mb64_conveyor_should_flip_state(o->oAnimState, sMb64PlayOnOff)) {
        o->oFaceAngleYaw += 0x8000;
        o->oMb64ConveyorVerticalPush *= -1;
        o->oAnimState = sMb64PlayOnOff + 1;
    }

    mb64_apply_conveyor_visual(o);
}

void bhv_mb64_timed_block_init(void) {
    mb64_apply_timed_block_state(o, mb64_timed_block_state(0));
}

static int mb64_timed_block_hidden_timer(void) {
    const u8 doubleTime = FALSE;
    struct Object *floorSwitch = o->oHiddenObjectUnkF4;
    if (floorSwitch == NULL || floorSwitch->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        floorSwitch = mb64_nearest_floor_switch_hidden_objects();
        o->oHiddenObjectUnkF4 = floorSwitch;
    }
    if (floorSwitch == NULL || floorSwitch->oAction != PURPLE_SWITCH_TICKING) {
        return 0;
    }

    const int remaining = mb64_floor_switch_hidden_box_timer(doubleTime) - floorSwitch->oTimer;
    return remaining > 0 ? remaining : 0;
}

void bhv_mb64_timed_block_loop(void) {
    const int hiddenTimer = mb64_timed_block_hidden_timer();
    const mb64_timed_block_state_t state = mb64_timed_block_state(hiddenTimer);
    mb64_apply_timed_block_state(o, state);
    if (state.collision_enabled) {
        load_object_collision_model();
    }
}

static void mb64_fire_spinner_spawn_arm(const mb64_fire_spinner_config_t *config, s16 yaw) {
    const u8 flameCount = mb64_fire_spinner_flames_per_arm(o->oBehParams2ndByte);
    const u16 resolvedFlameModel = mb64_resolve_extended_model(E_MODEL_RED_FLAME);
    const u16 flameModel =
        resolvedFlameModel != MODEL_NONE && resolvedFlameModel != MODEL_ERROR_MODEL
            ? resolvedFlameModel
            : MODEL_RED_FLAME;
    f32 xOffset = sins(yaw) * config->first_flame_distance;
    f32 zOffset = coss(yaw) * config->first_flame_distance;

    for (u8 i = 0; i < flameCount; i++) {
        struct Object *flame = spawn_object(o, flameModel, bhvLllRotatingHexFlame);
        if (flame != NULL) {
            flame->oLllRotatingHexFlameUnkF4 = xOffset;
            flame->oLllRotatingHexFlameUnkF8 = o->oPosY - (2.0f * config->flame_y_offset);
            flame->oLllRotatingHexFlameUnkFC = zOffset;
            flame->oHomeX = xOffset;
            flame->oHomeY = o->oPosY + config->flame_y_offset;
            flame->oHomeZ = zOffset;
            flame->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            flame->oDrawingDistance = o->oDrawingDistance;
            flame->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            obj_scale_xyz(flame, config->flame_scale, config->flame_scale, config->flame_scale);
        }
        xOffset += sins(yaw) * config->flame_spacing;
        zOffset += coss(yaw) * config->flame_spacing;
    }
}

void bhv_mb64_fire_spinner_loop(void) {
    const mb64_fire_spinner_config_t *config = mb64_fire_spinner_config();
    if (!sync_object_is_initialized(o->oSyncID)) {
        sync_object_init(o, 4000.0f);
        sync_object_init_field(o, o->oAngleVelYaw);
    }

    switch (o->oAction) {
        case MB64_FIRE_SPINNER_ACT_INIT:
            o->oAction = MB64_FIRE_SPINNER_ACT_SPAWN_ARMS;
            break;
        case MB64_FIRE_SPINNER_ACT_SPAWN_ARMS:
            mb64_fire_spinner_spawn_arm(config, 0);
            mb64_fire_spinner_spawn_arm(config, -0x8000);
            o->oAngleVelYaw = 0;
            o->oMoveAngleYaw = 0;
            o->oAction = MB64_FIRE_SPINNER_ACT_ROTATE;
            break;
        case MB64_FIRE_SPINNER_ACT_ROTATE:
            o->oAngleVelYaw = config->rotation_speed;
            o->oMoveAngleYaw += o->oAngleVelYaw;
            break;
        case MB64_FIRE_SPINNER_ACT_RESET:
            o->oAction = MB64_FIRE_SPINNER_ACT_INIT;
            break;
    }
}

static u16 mb64_resolve_flamethrower_flame_model(uint8_t variant) {
    const enum ModelExtendedId extendedModel =
        mb64_flamethrower_flame_model(variant) == MB64_FLAMETHROWER_FLAME_MODEL_BLUE
            ? E_MODEL_BLUE_FLAME
            : E_MODEL_RED_FLAME;
    const u16 resolvedModel = mb64_resolve_extended_model(extendedModel);
    if (resolvedModel != MODEL_NONE && resolvedModel != MODEL_ERROR_MODEL) {
        return resolvedModel;
    }
    return extendedModel == E_MODEL_BLUE_FLAME ? MODEL_BLUE_FLAME : MODEL_RED_FLAME;
}

void bhv_mb64_flamethrower_loop(void) {
    const mb64_flamethrower_config_t *config = mb64_flamethrower_config();
    const uint8_t variant = o->oBehParams2ndByte;

    if (!sync_object_is_initialized(o->oSyncID)) {
        sync_object_init(o, SYNC_DISTANCE_ONLY_EVENTS);
        sync_object_init_field(o, o->oAction);
        sync_object_init_field(o, o->oTimer);
        sync_object_init_field(o, o->oFlameThowerUnk110);
    }

    switch (o->oAction) {
        case MB64_FLAMETHROWER_ACT_IDLE:
            if (o->oDistanceToMario < config->activation_distance) {
                o->oAction = MB64_FLAMETHROWER_ACT_BLOW_FIRE;
                network_send_object(o);
            }
            break;

        case MB64_FLAMETHROWER_ACT_BLOW_FIRE: {
            const int lifetime = mb64_flamethrower_flame_lifetime(o->oTimer);
            const float forwardVelocity = mb64_flamethrower_forward_velocity(variant);
            const u16 model = mb64_resolve_flamethrower_flame_model(variant);
            if (o->oTimer >= config->taper_end_frame) {
                o->oAction = MB64_FLAMETHROWER_ACT_COOLDOWN;
            }
            o->oFlameThowerUnk110 = lifetime;
            struct Object *flame = spawn_object_relative(
                variant, 0, config->flame_spawn_y_offset, 0,
                o, model, bhvMb64FlamethrowerFlame);
            if (flame != NULL) {
                flame->oForwardVel = forwardVelocity;
                flame->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
                flame->oDrawingDistance = o->oDrawingDistance;
            }
            cur_obj_play_sound_1(SOUND_AIR_BLOW_FIRE);
            break;
        }

        case MB64_FLAMETHROWER_ACT_COOLDOWN:
            if (o->oTimer > config->cooldown_frames) {
                o->oAction = MB64_FLAMETHROWER_ACT_IDLE;
            }
            break;
    }
}

void bhv_mb64_flamethrower_flame_loop(void) {
    const mb64_flamethrower_config_t *config = mb64_flamethrower_config();
    const uint8_t variant = o->oBehParams2ndByte;

    if (o->oTimer == 0) {
        o->oAnimState = (s32)(random_float() * 10.0f);
        obj_translate_xyz_random(o, config->random_translation_diameter);
    }

    const float scale = mb64_flamethrower_flame_scale(variant, o->oTimer, o->oForwardVel);
    int remainingTime = o->parentObj != NULL ? o->parentObj->oFlameThowerUnk110 : 0;
    if (variant == MB64_FLAMETHROWER_VARIANT_TALL_HITBOX) {
        o->hitboxHeight = config->tall_hitbox_height;
        o->hitboxDownOffset = config->tall_hitbox_down_offset;
        o->oVelY = config->tall_fall_velocity;
        cur_obj_update_floor_height();
        if (o->oPosY - 25.0f * scale < o->oFloorHeight) {
            o->oVelY = 0.0f;
            o->oPosY = o->oFloorHeight + 25.0f * scale;
        }
        remainingTime = (int)(remainingTime / 1.2f);
    }

    obj_scale(o, scale);
    if (variant == MB64_FLAMETHROWER_VARIANT_UPWARDS) {
        o->oPosY += o->oForwardVel;
    } else {
        cur_obj_move_using_fvel_and_gravity();
    }

    if (o->oTimer > remainingTime) {
        obj_mark_for_deletion(o);
    }
    o->oInteractStatus = MB64_INTERACT_NONE;
}

static enum ModelExtendedId mb64_moneybag_hidden_coin_model(struct Object *obj) {
    if (obj == NULL) {
        return E_MODEL_YELLOW_COIN;
    }

    switch (obj->oImbue) {
        case MB64_IMBUE_BLUE_COIN:
            return E_MODEL_BLUE_COIN;
        case MB64_IMBUE_RED_COIN:
            return E_MODEL_RED_COIN;
        case MB64_IMBUE_THREE_COINS:
        case MB64_IMBUE_ONE_COIN:
        case MB64_IMBUE_GREEN_COIN:
        default:
            return E_MODEL_YELLOW_COIN;
    }
}

static void mb64_moneybag_hidden_apply_visual(struct Object *obj) {
    if (obj == NULL) {
        return;
    }

    mb64_apply_coin_visual_for_extended(obj, mb64_moneybag_hidden_coin_model(obj));
    obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD | GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_moneybag_hidden_init_for_mb64(struct Object *obj) {
    if (obj->oImbue == MB64_IMBUE_NONE) {
        obj->oImbue = MB64_IMBUE_THREE_COINS;
        obj->oMb64AuthoredImbue = MB64_IMBUE_THREE_COINS;
    }
    obj->oGraphYOffset = 128.0f;
    obj->oOpacity = 255;
    obj_scale(obj, 1.0f);
    mb64_moneybag_hidden_apply_visual(obj);

    if (!sync_object_is_initialized(obj->oSyncID)) {
        sync_object_init(obj, SYNC_DISTANCE_ONLY_EVENTS);
        sync_object_init_field(obj, obj->oAction);
        sync_object_init_field(obj, obj->oPrevAction);
        sync_object_init_field(obj, obj->oTimer);
        sync_object_init_field(obj, obj->oGraphYOffset);
    }
}

struct Object *mb64_objects_stage_moneybag_revealed_for_e2e(
    struct Object *source, f32 x, f32 y, f32 z) {
    struct Object *parent = source != NULL && source->activeFlags != ACTIVE_FLAG_DEACTIVATED
        ? source
        : gMarioObject;
    if (parent == NULL) {
        return NULL;
    }

    const u32 model = mb64_resolve_extended_model(E_MODEL_MONEYBAG);
    struct Object *moneybag = spawn_object(parent, model, bhvMoneybag);
    if (moneybag == NULL) {
        return NULL;
    }
    moneybag->oMb64AuthoredType = MB64_OBJECT_TYPE_MONEYBAG;
    moneybag->oImbue = source != NULL ? source->oImbue : MB64_IMBUE_THREE_COINS;
    moneybag->oMb64AuthoredImbue = moneybag->oImbue;
    moneybag->oBehParams = source != NULL ? source->oBehParams : 0;
    moneybag->oPosX = x;
    moneybag->oPosY = y;
    moneybag->oPosZ = z;
    moneybag->oHomeX = x;
    moneybag->oHomeY = y;
    moneybag->oHomeZ = z;
    moneybag->oAction = MONEYBAG_ACT_MOVE_AROUND;
    moneybag->oMoneybagJumpState = MONEYBAG_JUMP_LANDING;
    moneybag->oOpacity = 255;
    moneybag->oForwardVel = 0.0f;
    moneybag->oVelY = 0.0f;
    moneybag->oDrawingDistance = 20000.0f;
    moneybag->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    moneybag->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    moneybag->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    moneybag->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_scale(moneybag, 1.0f);
    obj_update_gfx_pos_and_angle(moneybag);
    mb64_objects_set_e2e_visibility(moneybag);
    return moneybag;
}

int mb64_objects_moneybag_uses_expected_model(struct Object *moneybag) {
    return moneybag != NULL &&
        moneybag->oMb64AuthoredType == MB64_OBJECT_TYPE_MONEYBAG &&
        obj_has_behavior(moneybag, bhvMoneybag) &&
        mb64_object_uses_extended_model(moneybag, E_MODEL_MONEYBAG);
}

int mb64_objects_moneybag_hidden_uses_expected_model(struct Object *coin) {
    return coin != NULL &&
        coin->oMb64AuthoredType == MB64_OBJECT_TYPE_MONEYBAG &&
        obj_has_behavior(coin, bhvMoneybagHidden) &&
        mb64_runtime_coin_visual_model(coin) == E_MODEL_YELLOW_COIN &&
        mb64_graph_node_is_coin_visual(coin->header.gfx.sharedChild);
}

int mb64_objects_moneybag_hidden_update(struct Object *obj) {
    if (!mb64_integration_is_active() ||
        obj == NULL ||
        obj->oMb64AuthoredType != MB64_OBJECT_TYPE_MONEYBAG) {
        return FALSE;
    }

    if (obj->oTimer == 0) {
        mb64_moneybag_hidden_init_for_mb64(obj);
    }

    obj_set_hitbox(obj, &sMb64MoneybagHiddenHitbox);

    if (obj->oAction == FAKE_MONEYBAG_COIN_ACT_IDLE) {
        mb64_moneybag_hidden_apply_visual(obj);
        if (gMarioObject != NULL &&
            dist_between_objects(obj, gMarioObject) < 400.0f &&
            sync_object_is_owned_locally(obj->oSyncID)) {
            const u32 moneybagModel = mb64_resolve_extended_model(E_MODEL_MONEYBAG);
            struct Object *moneybag = spawn_object(obj, moneybagModel, bhvMoneybag);
            if (moneybag != NULL) {
                moneybag->oImbue = obj->oImbue;
                moneybag->oMb64AuthoredImbue = obj->oMb64AuthoredImbue;
                moneybag->oMb64AuthoredType = MB64_OBJECT_TYPE_MONEYBAG;
                moneybag->oBehParams = obj->oBehParams;
                moneybag->oHomeX = obj->oHomeX;
                moneybag->oHomeY = obj->oHomeY;
                moneybag->oHomeZ = obj->oHomeZ;
                mb64_network_send_spawned_object(moneybag, moneybagModel);
            }
            cur_obj_play_sound_2(SOUND_ACTION_TELEPORT);
            obj->oAction = FAKE_MONEYBAG_COIN_ACT_TRANSFORM;
            network_send_object(obj);
        }
    } else if (obj->oAction == FAKE_MONEYBAG_COIN_ACT_TRANSFORM) {
        f32 shrink = (f32)obj->oTimer * 0.06f;
        if (shrink > 0.9f) {
            shrink = 0.9f;
        }
        const f32 scale = 1.0f - shrink;
        obj->oGraphYOffset -= 4.0f;
        if (obj->oGraphYOffset < 0.0f) {
            obj->oGraphYOffset = 0.0f;
        }
        obj_scale(obj, scale);
        if (scale <= 0.12f) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            cur_obj_become_intangible();
        } else {
            mb64_moneybag_hidden_apply_visual(obj);
        }
    }

    obj->oInteractStatus = 0;
    return TRUE;
}

static s32 mb64_cur_obj_was_attacked_not_by_mario(void) {
    if ((o->oInteractStatus & INT_STATUS_INTERACTED)
        && (o->oInteractStatus & INT_STATUS_WAS_ATTACKED)
        && gMarioState->interactObj != o) {
        return TRUE;
    }

    return FALSE;
}

static u8 mb64_badge_mario_is_collecting(void) {
    if (gMarioState == NULL) {
        return FALSE;
    }

    return gMarioState->action == ACT_STAR_DANCE_EXIT ||
        gMarioState->action == ACT_STAR_DANCE_NO_EXIT ||
        gMarioState->action == ACT_STAR_DANCE_WATER;
}

void bhv_mb64_chicken_init(void) {
    const mb64_chicken_config_t *config = mb64_chicken_config();

    o->oBehParams2ndByte = config->behavior_param_2;
    o->oDrawingDistance = config->draw_distance;
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->oGravity = config->gravity;
    o->oBounciness = config->bounciness;
    o->oDragStrength = config->drag_strength;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
    cur_obj_init_animation(config->animation_index);
    cur_obj_scale(config->scale);
}

static struct ObjectHitbox sMb64CrabletHitbox = {
    .interactType = INTERACT_BOUNCE_TOP,
};

static void mb64_apply_crablet_hitbox_spec(void) {
    const mb64_object_hitbox_t *hitbox = mb64_crablet_hitbox();

    sMb64CrabletHitbox.downOffset = hitbox->down_offset;
    sMb64CrabletHitbox.damageOrCoinValue = hitbox->damage_or_coin_value;
    sMb64CrabletHitbox.health = hitbox->health;
    sMb64CrabletHitbox.numLootCoins = hitbox->num_loot_coins;
    sMb64CrabletHitbox.radius = hitbox->radius;
    sMb64CrabletHitbox.height = hitbox->height;
    sMb64CrabletHitbox.hurtboxRadius = hitbox->hurtbox_radius;
    sMb64CrabletHitbox.hurtboxHeight = hitbox->hurtbox_height;
}

static void mb64_crablet_update_quicksand_depth(struct Object *obj) {
    if (obj == NULL || obj->oFloor == NULL) {
        return;
    }

    switch (obj->oFloor->type) {
        case SURFACE_INSTANT_QUICKSAND:
            obj->oMb64CrabletQuicksandDepth += 1.0f;
            break;
        case SURFACE_DEEP_QUICKSAND:
            if (obj->oMb64CrabletQuicksandDepth < 15.0f) {
                obj->oMb64CrabletQuicksandDepth += 1.0f;
            }
            break;
        default:
            if (obj->oMb64CrabletQuicksandDepth <= 10.0f) {
                obj->oMb64CrabletQuicksandDepth = 0.0f;
            } else {
                obj->oMb64CrabletQuicksandDepth -= 10.0f;
            }
            break;
    }
}

static s32 mb64_update_angle_from_move_flags(s32 *angle) {
    if (angle == NULL) {
        return 0;
    }
    if (o->oMoveFlags & OBJ_MOVE_HIT_WALL) {
        *angle = o->oWallAngle;
        return 1;
    }
    if (o->oMoveFlags & OBJ_MOVE_HIT_EDGE) {
        *angle = o->oMoveAngleYaw + 0x8000;
        return 1;
    }
    return 0;
}

void bhv_mb64_crablet_init(void) {
    const mb64_crablet_config_t *config = mb64_crablet_config();

    mb64_apply_crablet_hitbox_spec();
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->oGravity = config->gravity;
    o->oBounciness = config->bounciness;
    o->oDragStrength = config->drag_strength;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
    cur_obj_init_animation(config->animation_index);
    obj_set_hitbox(o, &sMb64CrabletHitbox);
    cur_obj_scale(config->scale);
}

void bhv_mb64_crablet_loop(void) {
    const mb64_crablet_config_t *config = mb64_crablet_config();
    struct Object *player = nearest_player_to_object(o);
    s32 angleToPlayer = player ? obj_angle_to_object(o, player) : o->oMoveAngleYaw;
    s16 angleDiff = abs_angle_diff(angleToPlayer, o->oMoveAngleYaw);

    cur_obj_update_floor_and_walls();
    mb64_apply_crablet_hitbox_spec();
    mb64_crablet_update_quicksand_depth(o);

    if (o->oAction != MB64_CRABLET_ACT_SPAWN &&
        cur_obj_set_hitbox_and_die_if_attacked(&sMb64CrabletHitbox, SOUND_OBJ_DYING_ENEMY1, o->oScuttlebugUnkF4)) {
        o->oAction = MB64_CRABLET_ACT_KNOCKBACK_START;
    }

    if (o->oAction != MB64_CRABLET_ACT_PATROL) {
        o->oScuttlebugUnkF8 = MB64_CRABLET_ATTACK_READY;
    }

    switch (o->oAction) {
        case MB64_CRABLET_ACT_SPAWN:
            if (o->oMoveFlags & OBJ_MOVE_LANDED) {
                cur_obj_play_sound_2(SOUND_OBJ_GOOMBA_ALERT);
            } else if (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) {
                o->oAction = MB64_CRABLET_ACT_PATROL;
            }
            break;

        case MB64_CRABLET_ACT_PATROL:
            o->oForwardVel = config->walk_forward_vel;
            if (o->oScuttlebugUnkF8 == MB64_CRABLET_ATTACK_READY) {
                o->oScuttlebugUnkFC = 0;
                o->oScuttlebugUnkF8 = MB64_CRABLET_ATTACK_READY;
                if (mb64_crablet_should_attack(angleDiff, o->oDistanceToMario)) {
                    o->oScuttlebugUnkF8 = MB64_CRABLET_ATTACK_ACTIVE;
                    o->oVelY = config->attack_jump_vel_y;
                    cur_obj_play_sound_2(SOUND_OBJ2_SCUTTLEBUG_ALERT);
                }
                o->oMoveAngleYaw += 0x200;
                o->oAngleToMario = o->oMoveAngleYaw;
                if (mb64_update_angle_from_move_flags(&o->oAngleToMario)) {
                    o->oAction = MB64_CRABLET_ACT_TURN;
                }
            } else {
                o->oForwardVel = config->attack_forward_vel;
                o->oScuttlebugUnkFC++;
                if (mb64_crablet_should_end_attack(o->oScuttlebugUnkFC)) {
                    o->oScuttlebugUnkF8 = MB64_CRABLET_ATTACK_READY;
                }
                cur_obj_rotate_yaw_toward(angleToPlayer, 0x200);
            }
            break;

        case MB64_CRABLET_ACT_TURN:
            o->oForwardVel = config->walk_forward_vel;
            if ((s16) o->oMoveAngleYaw == (s16) o->oAngleToMario) {
                o->oAction = MB64_CRABLET_ACT_PATROL;
            }
            cur_obj_rotate_yaw_toward(o->oAngleToMario, 0x400);
            break;

        case MB64_CRABLET_ACT_KNOCKBACK_START:
            o->oFlags &= ~OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
            o->oForwardVel = config->knockback_forward_vel;
            o->oVelY = config->knockback_vel_y;
            cur_obj_play_sound_2(SOUND_OBJ2_SCUTTLEBUG_ALERT);
            if (o->oMb64CrabletQuicksandDepth > 0.0f) {
                o->oVelY = 0.0f;
                o->oMb64CrabletQuicksandDepth =
                    mb64_crablet_hurt_quicksand_depth((int) o->oMb64CrabletQuicksandDepth);
            }
            o->oAction = MB64_CRABLET_ACT_KNOCKBACK_AIR;
            break;

        case MB64_CRABLET_ACT_KNOCKBACK_AIR:
            o->oForwardVel = config->knockback_forward_vel;
            if (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) {
                o->oAction = MB64_CRABLET_ACT_RECOVER;
                o->oVelY = 0.0f;
                o->oScuttlebugUnkFC = 0;
                o->oFlags |= OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
                o->oInteractStatus = 0;
            }
            break;

        case MB64_CRABLET_ACT_RECOVER:
            o->oForwardVel = config->recover_forward_vel;
            o->oScuttlebugUnkFC++;
            if (mb64_crablet_should_finish_recovery(o->oScuttlebugUnkFC)) {
                o->oAction = MB64_CRABLET_ACT_SPAWN;
            }
            break;
    }

    cur_obj_init_animation_with_accel_and_sound(config->animation_index, o->oForwardVel < 10.0f ? 1.0f : 3.0f);
    if (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) {
        cur_obj_play_sound_2(SOUND_OBJ2_SCUTTLEBUG_WALK);
    }

    cur_obj_move_standard(-50);
}

static struct ObjectHitbox sMb64FireBroHitbox = {
    .interactType = INTERACT_BOUNCE_TOP,
};

static struct ObjectHitbox sMb64HammerHitbox = {
    .interactType = INTERACT_DAMAGE,
};

static void mb64_apply_hitbox_spec(struct ObjectHitbox *dst, const mb64_object_hitbox_t *src) {
    if (dst == NULL || src == NULL) {
        return;
    }

    dst->downOffset = src->down_offset;
    dst->damageOrCoinValue = src->damage_or_coin_value;
    dst->health = src->health;
    dst->numLootCoins = src->num_loot_coins;
    dst->radius = src->radius;
    dst->height = src->height;
    dst->hurtboxRadius = src->hurtbox_radius;
    dst->hurtboxHeight = src->hurtbox_height;
}

static void mb64_apply_fire_bro_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64FireBroHitbox, mb64_fire_bro_hitbox());
}

static void mb64_apply_hammer_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64HammerHitbox, mb64_hammer_projectile_hitbox());
}

static void mb64_apply_bullet_bill_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64BulletBillHitbox, mb64_bullet_bill_hitbox());
}

static void mb64_apply_pokey_body_part_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64PokeyBodyPartHitbox, mb64_pokey_body_part_hitbox());
}

static void mb64_apply_breakable_box_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64BreakableBoxHitbox, mb64_breakable_box_hitbox());
}

static void mb64_apply_rfbox_hitbox_spec(void) {
    mb64_apply_hitbox_spec(&sMb64RfboxHitbox, mb64_reinforced_box_hitbox());
}

static struct ObjectHitbox sMb64PhantasmHitbox = {
    .interactType = INTERACT_BOUNCE_TOP,
};

static struct ObjectHitbox sMb64ShowrunnerHitbox = {
    .interactType = INTERACT_DAMAGE,
};

static struct ObjectHitbox sMb64ShowrunnerTennisHitbox = {
    .interactType = INTERACT_BOUNCE_TOP,
};

static struct SpawnParticlesInfo sMb64ShowrunnerSpikeParticles = {
    /* behParam:        */ 0,
    /* count:           */ 2,
    /* model:           */ MODEL_PEBBLE,
    /* offsetY:         */ 0,
    /* forwardVelBase:  */ 10,
    /* forwardVelRange: */ 10,
    /* velYBase:        */ 20,
    /* velYRange:       */ 10,
    /* gravity:         */ -6,
    /* dragStrength:    */ 0,
    /* sizeBase:        */ 10.0f,
    /* sizeRange:       */ 10.0f,
};

static void mb64_phantasm_apply_hitbox(const mb64_phantasm_config_t *config, bool invincible);
static void mb64_showrunner_apply_hitbox(const mb64_showrunner_config_t *config);

static void mb64_hammer_bro_throw_hammer(const mb64_hammer_bro_config_t *config) {
    struct Object *hammer;
    u16 hammerModel = mb64_model_for_token("MODEL_HAMMER");

    if (!mb64_network_is_local_authority(o) ||
        !mb64_hammer_bro_can_throw(gMarioState->pos[1], o->oPosY)) {
        return;
    }

    hammer = spawn_object(o, hammerModel, bhvMb64Hammer);
    if (hammer == NULL) {
        return;
    }

    hammer->oMoveAngleYaw = o->oFaceAngleYaw;
    hammer->oVelY = mb64_hammer_bro_random_range(random_u16(),
                                                  (u16)config->hammer_vel_y_min,
                                                  (u16)config->hammer_vel_y_max);
    hammer->oForwardVel = mb64_hammer_bro_random_range(random_u16(),
                                                       (u16)config->hammer_forward_vel_min,
                                                       (u16)config->hammer_forward_vel_max);
    hammer->oPosY += mb64_hammer_bro_projectile_y_offset(0.0f);
    hammer->oTimer = 0;
    hammer->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    mb64_network_send_spawned_object(hammer, hammerModel);
    cur_obj_play_sound_2(SOUND_OBJ_KOOPA_DAMAGE);
}

void bhv_mb64_hammer_bro_init(void) {
    const mb64_hammer_bro_config_t *config = mb64_hammer_bro_config();

    mb64_apply_fire_bro_hitbox_spec();
    o->oAnimState = 0;
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->oGravity = config->gravity;
    o->oBounciness = config->bounciness;
    o->oDragStrength = config->drag_strength;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
    obj_set_hitbox(o, &sMb64FireBroHitbox);
    cur_obj_scale(config->scale);
}

void bhv_mb64_hammer_bro_loop(void) {
    const mb64_hammer_bro_config_t *config = mb64_hammer_bro_config();

    mb64_apply_fire_bro_hitbox_spec();
    o->oAnimState = 0;
    o->oFaceAngleYaw = o->oAngleToMario;

    if (o->activeFlags & ACTIVE_FLAG_FAR_AWAY) {
        cur_obj_disable_rendering();
        o->oTimer--;
        return;
    }

    cur_obj_enable_rendering();
    if (o->oAction == 0) {
        o->oAction = 1;
        o->oScuttlebugUnkF4 = 0;
    }

    if (o->oAction == 1) {
        if (o->oDistanceToMario > config->activation_distance) {
            o->oTimer = 0;
        }
        if (mb64_hammer_bro_should_start_throw(o->oDistanceToMario, o->oTimer)) {
            cur_obj_init_animation_with_sound(config->anim_throw);
            o->oAction = 4;
            mb64_hammer_bro_throw_hammer(config);
            o->oTimer = 0;
            o->oScuttlebugUnkFC = mb64_hammer_bro_random_range(random_u16(), 1, 3);
        }
    } else if (o->oAction == 4) {
        o->header.gfx.animInfo.animFrame = 0;
        if (mb64_hammer_bro_should_leave_hold(o->oTimer)) {
            o->oAction = 2;
            o->oTimer = 0;
        }
    } else if (o->oAction == 2) {
        if (mb64_hammer_bro_should_repeat_or_jump(o->oTimer)) {
            o->oTimer = 0;
            o->oScuttlebugUnkFC--;
            if (o->oScuttlebugUnkFC < 1) {
                o->oAction = 3;
                o->oVelY = config->jump_vel_y;
                (void)mb64_hammer_bro_hurt_quicksand_depth(0);
                o->oMoveAngleYaw += 0x8000;
                cur_obj_init_animation_with_sound(config->anim_jump);
            } else {
                o->oAction = 4;
                mb64_hammer_bro_throw_hammer(config);
                cur_obj_init_animation_with_sound(config->anim_idle);
                cur_obj_init_animation_with_sound(config->anim_throw);
            }
        }
    } else if (o->oAction == 3 && o->oTimer > 5 && (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND)) {
        cur_obj_init_animation_with_sound(config->anim_idle);
        o->oAction = 1;
        o->oTimer = random_u16() % (config->landing_rearm_max_timer + 1);
        o->oForwardVel = 0.0f;
        o->oScuttlebugUnkF4 = !o->oScuttlebugUnkF4;
    }

    cur_obj_update_floor_and_walls();
    cur_obj_move_standard(-50);
    cur_obj_set_hitbox_and_die_if_attacked(&sMb64FireBroHitbox,
                                           SOUND_OBJ_KOOPA_DAMAGE,
                                           o->oScuttlebugUnkF4);
}

static void mb64_fire_bro_throw_fireball(const mb64_fire_bro_config_t *config) {
    struct Object *fireball;
    u32 models[] = { MODEL_RED_FLAME };

    if (!mb64_network_is_local_authority(o) ||
        !mb64_fire_bro_can_throw(gMarioState->pos[1], o->oPosY)) {
        return;
    }

    fireball = spawn_object(o, MODEL_RED_FLAME, bhvMb64FireBroBall);
    if (fireball == NULL) {
        return;
    }

    fireball->oMoveAngleYaw = o->oFaceAngleYaw;
    fireball->oVelY = config->fireball_vel_y;
    fireball->oForwardVel = config->fireball_forward_vel;
    fireball->oPosY += config->projectile_y_offset;
    fireball->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    mb64_network_send_spawned_object(fireball, models[0]);
    cur_obj_play_sound_2(SOUND_OBJ_KOOPA_DAMAGE);
    cur_obj_play_sound_2(SOUND_OBJ_FLAME_BLOWN);
}

void bhv_mb64_fire_bro_init(void) {
    const mb64_fire_bro_config_t *config = mb64_fire_bro_config();

    mb64_apply_fire_bro_hitbox_spec();
    o->oBehParams2ndByte = config->behavior_param_2;
    o->oAnimState = config->behavior_param_2;
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->oGravity = config->gravity;
    o->oBounciness = config->bounciness;
    o->oDragStrength = config->drag_strength;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
    obj_set_hitbox(o, &sMb64FireBroHitbox);
    cur_obj_scale(config->scale);
}

void bhv_mb64_fire_bro_loop(void) {
    const mb64_fire_bro_config_t *config = mb64_fire_bro_config();

    mb64_apply_fire_bro_hitbox_spec();
    o->oAnimState = config->behavior_param_2;
    o->oFaceAngleYaw = o->oAngleToMario;

    if (o->activeFlags & ACTIVE_FLAG_FAR_AWAY) {
        cur_obj_disable_rendering();
        o->oTimer--;
        return;
    }

    cur_obj_enable_rendering();
    if (o->oAction == 0) {
        o->oAction = 1;
    }

    if (o->oAction == 1) {
        if (o->oDistanceToMario > config->activation_distance) {
            o->oTimer = 0;
        }
        if (mb64_fire_bro_should_start_throw(o->oDistanceToMario, o->oTimer)) {
            cur_obj_init_animation_with_sound(config->anim_throw);
            o->oAction = 2;
            mb64_fire_bro_throw_fireball(config);
            o->oScuttlebugUnkFC = (random_u16() % 3) + 1;
            o->oTimer = 0;
        }
    } else if (o->oAction == 2) {
        if (mb64_fire_bro_should_repeat_or_jump(o->oTimer)) {
            o->oTimer = 0;
            o->oScuttlebugUnkFC--;
            if (o->oScuttlebugUnkFC < 1) {
                o->oAction = 3;
                o->oVelY = config->jump_vel_y;
                o->oMoveAngleYaw += 0x8000;
                cur_obj_init_animation_with_sound(config->anim_jump);
            } else {
                mb64_fire_bro_throw_fireball(config);
                cur_obj_init_animation_with_sound(config->anim_idle);
                cur_obj_init_animation_with_sound(config->anim_throw);
            }
        }
    } else if (o->oAction == 3 && o->oTimer > 5 && (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND)) {
        cur_obj_init_animation_with_sound(config->anim_idle);
        o->oAction = 1;
        o->oTimer = random_u16() % (config->landing_rearm_max_timer + 1);
        o->oForwardVel = 0.0f;
    }

    cur_obj_update_floor_and_walls();
    cur_obj_move_standard(-50);
    cur_obj_set_hitbox_and_die_if_attacked(&sMb64FireBroHitbox, SOUND_OBJ_KOOPA_DAMAGE, 0);
}

void bhv_mb64_fire_bro_ball_loop(void) {
    const mb64_fire_bro_config_t *config = mb64_fire_bro_config();

    o->oForwardVel = config->fireball_move_forward_vel;
    if (mb64_fire_bro_should_delete_fireball(o->oTimer, (o->oMoveFlags & OBJ_MOVE_HIT_WALL) != 0)) {
        obj_mark_for_deletion(o);
        return;
    }
    if (mb64_fire_bro_should_bounce_fireball(o->oMoveFlags)) {
        cur_obj_play_sound_2(SOUND_OBJ_SNOW_SAND1);
        o->oVelY = 40.0f;
    }

    cur_obj_update_floor_and_walls();
    o->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    cur_obj_move_standard(50);
}

void bhv_mb64_hammer_loop(void) {
    const mb64_hammer_bro_config_t *config = mb64_hammer_bro_config();
    u8 attacked;
    u8 interacted;

    mb64_apply_hammer_hitbox_spec();
    if (o->oAction == 0) {
        o->oPosY += config->hammer_initial_y_offset;
        o->oAction = 1;
    }

    if (!mb64_hammer_should_arm_hitbox(o->oTimer)) {
        o->oFaceAnglePitch = config->hammer_pitch_start;
        return;
    }

    obj_set_hitbox(o, &sMb64HammerHitbox);
    o->oFaceAnglePitch += config->hammer_pitch_step;
    attacked = obj_attack_collided_from_other_object(o) != 0;
    interacted = cur_obj_check_interacted() != 0;
    if (mb64_hammer_should_delete(o->oTimer, o->oMoveFlags, attacked, interacted)) {
        cur_obj_play_sound_2(SOUND_ENV_METAL_BOX_PUSH);
        spawn_mist_particles();
        obj_mark_for_deletion(o);
        return;
    }

    cur_obj_update_floor_and_walls();
    o->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    cur_obj_move_standard(50);
}

void bhv_mb64_phantasm_init(void) {
    const mb64_phantasm_config_t *config = mb64_phantasm_config();

    o->oHealth = mb64_phantasm_initial_health(o->oBehParams2ndByte);
    o->oNumLootCoins = mb64_phantasm_initial_loot_coins(o->oBehParams2ndByte);
    o->oGravity = config->gravity_default;
    o->oDrawingDistance = 4000.0f;
    o->oAction = MB64_PHANTASM_ACT_IDLE;
    o->oTimer = random_u16() % 200;
    o->oHomeX = o->oPosX;
    o->oHomeY = o->oPosY;
    o->oHomeZ = o->oPosZ;
    mb64_phantasm_apply_hitbox(config, false);
    cur_obj_init_animation_with_sound(2);
}

static void mb64_phantasm_apply_hitbox(const mb64_phantasm_config_t *config, bool invincible) {
    sMb64PhantasmHitbox.damageOrCoinValue = (s8)config->damage_or_coin_value;
    sMb64PhantasmHitbox.health = (s8)o->oHealth;
    sMb64PhantasmHitbox.numLootCoins = (s8)o->oNumLootCoins;
    sMb64PhantasmHitbox.radius = (s16)config->hitbox_radius;
    sMb64PhantasmHitbox.height = (s16)config->hitbox_height;
    sMb64PhantasmHitbox.hurtboxRadius = (s16)(invincible ? config->invincible_hurtbox_radius : config->hurtbox_radius);
    sMb64PhantasmHitbox.hurtboxHeight = (s16)(invincible ? config->invincible_hurtbox_height : config->hurtbox_height);
    obj_set_hitbox(o, &sMb64PhantasmHitbox);
}

static void mb64_phantasm_spawn_fireball(const mb64_phantasm_config_t *config) {
    if (!mb64_network_is_local_authority(o)) {
        return;
    }
    struct Object *fireball = spawn_object(o, MODEL_RED_FLAME, bhvMb64FireBroBall);
    u32 models[] = { MODEL_RED_FLAME };

    if (fireball == NULL) {
        return;
    }

    fireball->oMoveAngleYaw = o->oFaceAngleYaw;
    fireball->oVelY = config->fireball_vel_y;
    fireball->oForwardVel = config->fireball_forward_vel;
    fireball->oPosY += config->fireball_y_offset;
    fireball->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    mb64_network_send_spawned_object(fireball, models[0]);
    cur_obj_play_sound_2(SOUND_OBJ_FLAME_BLOWN);
}

void bhv_mb64_phantasm_loop(void) {
    const mb64_phantasm_config_t *config = mb64_phantasm_config();
    f32 oldPosX = o->oPosX;
    f32 oldPosZ = o->oPosZ;
    f32 oldFloorHeight = o->oFloorHeight;
    bool invincible = FALSE;

    o->oFaceAngleYaw = o->oMoveAngleYaw;

    switch (o->oAction) {
        case MB64_PHANTASM_ACT_IDLE:
            o->oForwardVel = 0.0f;
            if (mb64_phantasm_should_wander(o->oTimer)) {
                o->oMoveAngleYaw = random_u16();
                o->oAction = MB64_PHANTASM_ACT_WANDER;
                o->oTimer = 0;
            } else if (mb64_phantasm_should_attack(
                           obj_check_if_facing_toward_angle(o->oFaceAngleYaw,
                                                             o->oAngleToMario,
                                                             config->facing_angle_range) == TRUE,
                           o->oDistanceToMario)) {
                o->oAction = (random_u16() & 1) ? MB64_PHANTASM_ACT_ALERT : MB64_PHANTASM_ACT_FIREBALLS;
                o->oTimer = 0;
            }
            break;

        case MB64_PHANTASM_ACT_WANDER:
            o->oForwardVel = config->wander_speed;
            if ((o->oTimer % 8) == 0) {
                cur_obj_play_sound_2(SOUND_GENERAL_QUIET_POUND1);
            }
            if ((o->oTimer % 20) == 0) {
                o->oMoveAngleYaw += (random_u16() % 0x4000) - 0x2000;
            }
            if (mb64_phantasm_should_wander(o->oTimer)) {
                o->oAction = MB64_PHANTASM_ACT_IDLE;
                o->oTimer = 0;
            } else if (mb64_phantasm_should_attack(
                           obj_check_if_facing_toward_angle(o->oFaceAngleYaw,
                                                             o->oAngleToMario,
                                                             config->facing_angle_range) == TRUE,
                           o->oDistanceToMario)) {
                o->oAction = (random_u16() & 1) ? MB64_PHANTASM_ACT_ALERT : MB64_PHANTASM_ACT_FIREBALLS;
                o->oTimer = 0;
            }
            break;

        case MB64_PHANTASM_ACT_ATTACKED:
            o->oForwardVel *= 0.93f;
            if (mb64_phantasm_should_die_after_hit(o->oTimer, o->oHealth)) {
                obj_spawn_loot_yellow_coins(o, o->oNumLootCoins, 20.0f);
                spawn_mist_particles_variable(0, 0, 100.0f);
                obj_mark_for_deletion(o);
                return;
            }
            if (mb64_phantasm_should_recover_after_hit(o->oTimer)) {
                o->oAction = MB64_PHANTASM_ACT_ALERT;
                o->oTimer = 0;
            }
            break;

        case MB64_PHANTASM_ACT_ALERT:
            invincible = TRUE;
            o->oGravity = gMarioState->pos[1] + config->mario_height_target_offset < o->oPosY
                ? config->gravity_alert_down
                : config->gravity_alert_up;
            if (o->oTimer < config->alert_track_timer) {
                o->oMoveAngleYaw = o->oAngleToMario;
                o->oFaceAngleYaw += 0x2000;
                o->oForwardVel = config->alert_back_speed;
                if ((o->oTimer % 5) == 0) {
                    cur_obj_play_sound_2(SOUND_OBJ_UNKNOWN3);
                }
            } else {
                o->oForwardVel = config->alert_back_speed_min;
            }
            if (o->oTimer > config->alert_timer) {
                o->oAction = MB64_PHANTASM_ACT_KICK;
                o->oTimer = 0;
            }
            break;

        case MB64_PHANTASM_ACT_KICK:
            if (o->oTimer == 1) {
                o->oVelY = config->kick_vel_y;
                o->oMoveAngleYaw = o->oAngleToMario;
                o->oForwardVel = mb64_phantasm_kick_forward_vel(o->oDistanceToMario);
            } else {
                o->oForwardVel *= config->kick_deceleration;
            }
            if (o->oForwardVel < config->kick_recover_speed) {
                o->oAction = MB64_PHANTASM_ACT_WANDER;
                o->oTimer = 0;
            }
            invincible = o->oTimer < 10;
            break;

        case MB64_PHANTASM_ACT_FIREBALLS:
            invincible = TRUE;
            o->oMoveAngleYaw = o->oAngleToMario;
            o->oForwardVel = config->fireball_back_speed;
            if (mb64_phantasm_should_throw_fireball(o->oTimer)) {
                mb64_phantasm_spawn_fireball(config);
            }
            if (mb64_phantasm_should_end_fireball_attack(o->oTimer)) {
                o->oAction = MB64_PHANTASM_ACT_WANDER;
                o->oTimer = 0;
            }
            break;
    }

    mb64_phantasm_apply_hitbox(config, invincible);
    if (!invincible && cur_obj_set_hitbox_and_die_if_attacked(&sMb64PhantasmHitbox, SOUND_OBJ_DYING_ENEMY1, 1)) {
        o->oAction = MB64_PHANTASM_ACT_ATTACKED;
        o->oTimer = 0;
    }

    cur_obj_update_floor_and_walls();
    if (mb64_phantasm_should_prevent_ledge_drop(oldFloorHeight, o->oFloorHeight)) {
        o->oPosX = oldPosX;
        o->oPosZ = oldPosZ;
        o->oForwardVel = 0.0f;
    }
    cur_obj_move_standard(-50);
}

void bhv_mb64_showrunner_init(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    cur_obj_scale(config->scale);
    o->oAction = MB64_SHOWRUNNER_ACT_WAIT;
    o->oHealth = config->health;
    o->oDamageOrCoinValue = (s32)config->damage_or_coin_value;
    o->oDrawingDistance = 6000.0f;
    mb64_showrunner_apply_hitbox(config);
    cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_IDLE);
}

static void mb64_showrunner_apply_hitbox(const mb64_showrunner_config_t *config) {
    sMb64ShowrunnerHitbox.interactType = o->oAction == MB64_SHOWRUNNER_ACT_STUNNED ?
        INTERACT_BOUNCE_TOP : INTERACT_DAMAGE;
    sMb64ShowrunnerHitbox.damageOrCoinValue = (s8)o->oDamageOrCoinValue;
    sMb64ShowrunnerHitbox.health = (s8)o->oHealth;
    sMb64ShowrunnerHitbox.radius = (s16)config->hitbox_radius;
    sMb64ShowrunnerHitbox.height = (s16)config->hitbox_height;
    sMb64ShowrunnerHitbox.hurtboxRadius = (s16)config->hitbox_radius;
    sMb64ShowrunnerHitbox.hurtboxHeight = (s16)config->hitbox_height;
    obj_set_hitbox(o, &sMb64ShowrunnerHitbox);
    o->oInteractType = sMb64ShowrunnerHitbox.interactType;
}

static void mb64_showrunner_finish_spike_attack(const mb64_showrunner_config_t *config) {
    if (o->oMb64ShowrunnerSpikeAttacksLeft > 0) {
        o->oTimer = 0;
        o->oMb64ShowrunnerSpikeAttacksLeft--;
    } else if (o->oHealth == 1) {
        o->oAction = MB64_SHOWRUNNER_ACT_BALLERINA;
        o->oTimer = 0;
    } else {
        o->oAction = MB64_SHOWRUNNER_ACT_TENNIS;
        o->oMb64ShowrunnerTennisBool = FALSE;
        o->oTimer = 0;
    }

    (void) config;
}

static void mb64_showrunner_enter_spike_attack(const mb64_showrunner_config_t *config) {
    struct Object *spike;
    struct Surface *floor;
    u32 spikeModel = mb64_resolve_extended_model(E_MODEL_MAKER_SHOWRUNNER_SPIKE);

    o->oFaceAngleYaw = o->oAngleToMario;
    if (o->oTimer == 1) {
        o->oMb64ShowrunnerSpikeX = o->oPosX + sins(o->oAngleToMario) * config->spike_initial_offset;
        o->oMb64ShowrunnerSpikeY = o->oPosY;
        o->oMb64ShowrunnerSpikeZ = o->oPosZ + coss(o->oAngleToMario) * config->spike_initial_offset;
        o->oMb64ShowrunnerSpikeClose = FALSE;
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_IDLE);
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_SPIKE);
    }
    if (mb64_showrunner_should_spawn_spike(o->oTimer) &&
        mb64_network_is_local_authority(o)) {
        spike = spawn_object(o, spikeModel, bhvMb64ShowrunnerSpike);
        if (spike != NULL) {
            spike->oPosX = o->oMb64ShowrunnerSpikeX;
            spike->oPosY = o->oMb64ShowrunnerSpikeY;
            spike->oPosZ = o->oMb64ShowrunnerSpikeZ;
            spike->oPosY = find_floor(spike->oPosX,
                                      spike->oPosY + config->spike_floor_probe_offset_y,
                                      spike->oPosZ,
                                      &floor);
            spike->oPosY -= config->spike_home_offset_y;
            spike->oHomeY = spike->oPosY;
            if (floor != NULL && floor->type == SURFACE_DEATH_PLANE) {
                obj_mark_for_deletion(spike);
            } else {
                mb64_network_send_spawned_object(spike, spikeModel);
            }
        }
        o->oMb64ShowrunnerSpikeX += sins(o->oAngleToMario) * config->spike_step_offset;
        o->oMb64ShowrunnerSpikeZ += coss(o->oAngleToMario) * config->spike_step_offset;
    }
    if (mb64_showrunner_spike_attack_finished(o->oTimer)) {
        mb64_showrunner_finish_spike_attack(config);
    }
}

static void mb64_showrunner_handle_tennis(const mb64_showrunner_config_t *config) {
    struct Object *tennis;
    u32 tennisModel = mb64_resolve_extended_model(E_MODEL_MAKER_SHOWRUNNER_BALL);

    if (o->oTimer == 1) {
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_IDLE);
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_WIND_UP);
    }

    o->oForwardVel = config->tennis_forward_vel;
    if ((o->oTimer % 30) == 0) {
        o->oAngleVelYaw = random_u16();
    }
    o->oMoveAngleYaw = approach_s16_asymptotic(o->oMoveAngleYaw, o->oAngleVelYaw, 4);

    if (mb64_showrunner_should_start_tennis_projectile(o->oTimer) &&
        mb64_network_is_local_authority(o)) {
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_IDLE);
        cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_BLOCK);
        cur_obj_play_sound_2(SOUND_OBJ_MRI_SHOOT);
        tennis = spawn_object(o, tennisModel, bhvMb64ShowrunnerTennis);
        if (tennis != NULL) {
            tennis->oPosY += config->tennis_projectile_y_offset;
            mb64_network_send_spawned_object(tennis, tennisModel);
        }
    }
}

static void mb64_showrunner_spawn_phantasm_release_flames(const mb64_showrunner_config_t *config) {
    if (!mb64_network_is_local_authority(o)) {
        return;
    }
    u32 flameModel = MODEL_BLUE_FLAME;
    for (s32 i = 0; i < config->phantasm_release_flame_count; i++) {
        struct Object *flame = spawn_object(o, MODEL_BLUE_FLAME, bhvMb64ShowrunnerFlame);
        if (flame == NULL) {
            continue;
        }
        flame->oPosY += config->phantasm_release_flame_y_offset;
        flame->oForwardVel = config->phantasm_release_flame_forward_vel;
        flame->oMoveAngleYaw = (s16)(i * config->phantasm_release_flame_angle_step);
        flame->oFaceAngleYaw = flame->oMoveAngleYaw;
        obj_scale(flame, config->thwomp_flame_scale);
        mb64_network_send_spawned_object(flame, flameModel);
    }
}

static void mb64_showrunner_spawn_ballerina_projectile(const mb64_showrunner_config_t *config) {
    if (!mb64_network_is_local_authority(o)) {
        return;
    }
    u32 projectileModel = mb64_resolve_extended_model(E_MODEL_MAKER_SHOWRUNNER_STAR);
    struct Object *projectile = spawn_object(o, projectileModel, bhvMb64CosmicProjectile);
    if (projectile == NULL) {
        return;
    }
    projectile->oPosY = o->oPosY + random_float() * config->ballerina_projectile_y_range;
    projectile->oMoveAngleYaw = random_u16();
    projectile->oMoveAnglePitch = 0;
    mb64_network_send_spawned_object(projectile, projectileModel);
}

void bhv_mb64_showrunner_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    cur_obj_scale(o->header.gfx.scale[0] > 0.0f ? o->header.gfx.scale[0] : config->scale);
    mb64_showrunner_apply_hitbox(config);
    cur_obj_become_tangible();
    cur_obj_update_floor_and_walls();
    o->oDamageOrCoinValue = (s32)config->damage_or_coin_value;

    switch (o->oAction) {
        case MB64_SHOWRUNNER_ACT_WAIT:
            o->oForwardVel = 0.0f;
            cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_IDLE);
            if (mb64_showrunner_should_trigger(o->oDistanceToMario)) {
                o->oHealth = config->health;
                o->oAction = MB64_SHOWRUNNER_ACT_BACK_AWAY;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_ACT_BACK_AWAY:
            if (o->oTimer == 1) {
                cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_BACK_AWAY);
                o->oForwardVel = config->back_away_forward_vel;
                o->oMoveAngleYaw = o->oAngleToMario;
                o->oFaceAngleYaw = o->oMoveAngleYaw;
            } else if (o->oTimer > config->back_away_recover_timer) {
                o->oForwardVel *= config->back_away_friction;
                if (mb64_showrunner_back_away_finished(o->oForwardVel)) {
                    o->oMb64ShowrunnerSpikeAttacksLeft = config->spike_attacks_initial;
                    o->oAction = MB64_SHOWRUNNER_ACT_SPIKE_ATTACK;
                    o->oForwardVel = 0.0f;
                    o->oTimer = 0;
                }
            }
            break;

        case MB64_SHOWRUNNER_ACT_SPIKE_ATTACK:
            mb64_showrunner_enter_spike_attack(config);
            break;

        case MB64_SHOWRUNNER_ACT_TENNIS:
            mb64_showrunner_handle_tennis(config);
            break;

        case MB64_SHOWRUNNER_ACT_STUNNED:
            o->oForwardVel = 0.0f;
            o->oInteractType = INTERACT_BOUNCE_TOP;
            if (o->oInteractStatus & INT_STATUS_WAS_ATTACKED) {
                o->oHealth--;
                o->oAction = o->oHealth > 0 ? MB64_SHOWRUNNER_ACT_DAMAGED : MB64_SHOWRUNNER_ACT_BATTLE_END;
                cur_obj_init_animation_with_sound(o->oHealth > 0 ?
                    MB64_SHOWRUNNER_ANIM_HURT : MB64_SHOWRUNNER_ANIM_DEAD);
                o->oTimer = 0;
            } else if (mb64_showrunner_should_recover_from_stun(o->oTimer)) {
                o->oAction = MB64_SHOWRUNNER_ACT_TENNIS;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_ACT_DAMAGED:
            if (mb64_showrunner_should_leave_damaged(o->oTimer)) {
                o->oAction = o->oHealth == 2 ?
                    MB64_SHOWRUNNER_ACT_BALLERINA : MB64_SHOWRUNNER_ACT_PHANTASM_RELEASE;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_ACT_BALLERINA:
            cur_obj_init_animation_with_sound(MB64_SHOWRUNNER_ANIM_BALLERINA);
            o->oDamageOrCoinValue = (s32)config->ballerina_damage_or_coin_value;
            if (mb64_showrunner_should_spawn_ballerina_projectile(o->oTimer, o->oSubAction, o->oAngleVelYaw)) {
                mb64_showrunner_spawn_ballerina_projectile(config);
            }
            o->oFaceAngleYaw += o->oAngleVelYaw;
            o->oAngleVelYaw += config->ballerina_spin_accel;
            if (o->oAngleVelYaw > config->ballerina_spin_max) {
                o->oAngleVelYaw = config->ballerina_spin_max;
            }
            if (o->oTimer > config->ballerina_end_timer) {
                o->oAction = MB64_SHOWRUNNER_ACT_TENNIS;
                o->oMb64ShowrunnerTennisBool = FALSE;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_ACT_PHANTASM_RELEASE:
            if (mb64_showrunner_should_spawn_phantasm_release_flames(o->oTimer)) {
                mb64_showrunner_spawn_phantasm_release_flames(config);
            }
            if (o->oTimer > 60) {
                o->oMb64ShowrunnerSpikeAttacksLeft = config->spike_attacks_after_phantasm_release;
                o->oAction = MB64_SHOWRUNNER_ACT_SPIKE_ATTACK;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_ACT_BATTLE_END:
            if (mb64_showrunner_should_drop_items(o->oTimer)) {
                o->oAction = MB64_SHOWRUNNER_ACT_DIE;
                o->oTimer = 0;
                o->oNumLootCoins = config->loot_coins;
            }
            break;

        case MB64_SHOWRUNNER_ACT_DIE:
            cur_obj_become_intangible();
            o->oInteractType = MB64_INTERACT_NONE;
            if (o->oTimer == config->shrink_sound_timer) {
                cur_obj_play_sound_2(SOUND_OBJ_PIRANHA_PLANT_SHRINK);
            }
            if (mb64_showrunner_should_shrink(o->oTimer)) {
                o->header.gfx.scale[0] -= config->shrink_step;
                cur_obj_scale(o->header.gfx.scale[0]);
                if (mb64_showrunner_should_delete(o->header.gfx.scale[0])) {
                    obj_spawn_loot_yellow_coins(o, config->loot_coins, 20.0f);
                    spawn_mist_particles_variable(0, 0, 100.0f);
                    obj_mark_for_deletion(o);
                    return;
                }
            }
            break;
    }

    cur_obj_move_standard(-30);
    o->oInteractStatus = 0;
    o->oIntangibleTimer = 0;
}

void bhv_mb64_showrunner_spike_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    if (o->parentObj == NULL || !(o->parentObj->activeFlags & ACTIVE_FLAG_ACTIVE)) {
        obj_mark_for_deletion(o);
        return;
    }

    switch (o->oAction) {
        case MB64_SHOWRUNNER_SPIKE_ACT_INIT:
            if (o->oTimer == 1) {
                if (mb64_showrunner_spike_should_lock_to_mario(o->parentObj->oMb64ShowrunnerSpikeClose,
                                                               lateral_dist_between_objects(o, gMarioObject))) {
                    o->parentObj->oMb64ShowrunnerSpikeClose = TRUE;
                    o->parentObj->oMb64ShowrunnerSpikeLockedAngle = o->oAngleToMario;
                }
                if (o->parentObj->oMb64ShowrunnerSpikeClose) {
                    o->parentObj->oMb64ShowrunnerSpikeX +=
                        sins(o->parentObj->oMb64ShowrunnerSpikeLockedAngle) * config->spike_step_offset;
                    o->parentObj->oMb64ShowrunnerSpikeZ +=
                        coss(o->parentObj->oMb64ShowrunnerSpikeLockedAngle) * config->spike_step_offset;
                } else {
                    o->parentObj->oMb64ShowrunnerSpikeX += sins(o->oAngleToMario) * config->spike_step_offset;
                    o->parentObj->oMb64ShowrunnerSpikeZ += coss(o->oAngleToMario) * config->spike_step_offset;
                }
                o->oAction = MB64_SHOWRUNNER_SPIKE_ACT_RUMBLE;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_SPIKE_ACT_RUMBLE:
            o->oPosY += config->spike_rumble_offset_y;
            cur_obj_spawn_particles(&sMb64ShowrunnerSpikeParticles);
            o->oPosY -= config->spike_rumble_offset_y;
            if (mb64_showrunner_spike_should_leave_rumble(o->oTimer)) {
                o->oAction = MB64_SHOWRUNNER_SPIKE_ACT_RISE;
                o->oTimer = 0;
                cur_obj_play_sound_2(SOUND_OBJ_KING_BOBOMB_JUMP);
            }
            break;

        case MB64_SHOWRUNNER_SPIKE_ACT_RISE:
            o->oPosY += config->spike_rise_step;
            if (mb64_showrunner_spike_should_finish_rising(o->oPosY, o->oHomeY)) {
                o->oPosY = o->oHomeY + config->spike_rise_height;
                o->oAction = MB64_SHOWRUNNER_SPIKE_ACT_WAIT;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_SPIKE_ACT_WAIT:
            if (mb64_showrunner_spike_should_retract(o->parentObj->oAction)) {
                o->oPosY -= config->spike_rise_step;
                if (mb64_showrunner_spike_should_delete(o->oPosY, o->oHomeY)) {
                    obj_mark_for_deletion(o);
                    return;
                }
            }
            break;
    }
}

void bhv_mb64_showrunner_flame_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    switch (o->oAction) {
        case MB64_SHOWRUNNER_FLAME_ACT_EXIST:
            obj_scale(o, config->thwomp_flame_scale);
            o->oPosX += sins(o->oMoveAngleYaw) * o->oForwardVel;
            o->oPosZ += coss(o->oMoveAngleYaw) * o->oForwardVel;
            if (mb64_showrunner_thwomp_flame_should_leave_exist(o->oTimer, o->oForwardVel)) {
                o->oAction = MB64_SHOWRUNNER_FLAME_ACT_DELETE;
                o->oTimer = 0;
            }
            break;

        case MB64_SHOWRUNNER_FLAME_ACT_DELETE:
            obj_scale(o, mb64_showrunner_thwomp_flame_scale(o->oTimer));
            if (mb64_showrunner_thwomp_flame_should_delete(o->oTimer)) {
                obj_mark_for_deletion(o);
                return;
            }
            break;
    }

    o->oInteractStatus = 0;
    o->oIntangibleTimer = 0;
    o->oAnimState = (s32)(o->oTimer / 2);
}

void bhv_mb64_cosmic_projectile_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    cur_obj_update_floor_and_walls();
    o->oFaceAngleRoll += config->cosmic_projectile_roll_step;
    o->oForwardVel = config->cosmic_projectile_forward_vel;
    o->oPosX += sins(o->oMoveAngleYaw) * o->oForwardVel;
    o->oPosZ += coss(o->oMoveAngleYaw) * o->oForwardVel;
    o->oPosY += -sins(o->oMoveAnglePitch) * o->oForwardVel;
    if (mb64_showrunner_cosmic_projectile_should_delete(o->oTimer, (o->oMoveFlags & OBJ_MOVE_HIT_WALL) != 0)) {
        obj_mark_for_deletion(o);
    }
}

void bhv_mb64_showrunner_tennis_trail_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();

    if (o->oAction == 0) {
        o->oOpacity = config->tennis_trail_initial_opacity;
        o->oAction = 1;
    }

    if (mb64_showrunner_tennis_trail_should_delete(o->oOpacity)) {
        obj_mark_for_deletion(o);
        return;
    }

    o->oOpacity -= config->tennis_trail_fade_step;
}

void bhv_mb64_showrunner_tennis_loop(void) {
    const mb64_showrunner_config_t *config = mb64_showrunner_config();
    struct Object *trail;
    u32 trailModel = mb64_resolve_extended_model(E_MODEL_MAKER_SHOWRUNNER_BALL_2);

    if (o->parentObj == NULL || !(o->parentObj->activeFlags & ACTIVE_FLAG_ACTIVE)) {
        obj_mark_for_deletion(o);
        return;
    }

    trail = mb64_network_is_local_authority(o)
        ? spawn_object(o, trailModel, bhvMb64ShowrunnerTennisTrail)
        : NULL;
    if (trail != NULL) {
        mb64_network_send_spawned_object(trail, trailModel);
    }

    switch (o->oAction) {
        case MB64_SHOWRUNNER_TENNIS_ACT_INIT:
            o->oOpacity = config->tennis_trail_initial_opacity;
            o->oDamageOrCoinValue = config->tennis_initial_damage;
            o->oForwardVel = config->tennis_initial_forward_vel;
            o->oAction = MB64_SHOWRUNNER_TENNIS_ACT_ACTIVE;
            o->oTimer = 0;
            break;

        case MB64_SHOWRUNNER_TENNIS_ACT_ACTIVE:
            sMb64ShowrunnerTennisHitbox.damageOrCoinValue = (s8)o->oDamageOrCoinValue;
            sMb64ShowrunnerTennisHitbox.radius = (s16)config->tennis_hitbox_radius;
            sMb64ShowrunnerTennisHitbox.height = (s16)config->tennis_hitbox_height;
            sMb64ShowrunnerTennisHitbox.hurtboxRadius = (s16)config->tennis_hurtbox_radius;
            sMb64ShowrunnerTennisHitbox.hurtboxHeight = (s16)config->tennis_hurtbox_height;
            obj_set_hitbox(o, &sMb64ShowrunnerTennisHitbox);
            cur_obj_become_tangible();
            o->oInteractType = INTERACT_BOUNCE_TOP;

            if (!mb64_showrunner_tennis_should_return_to_parent(o->parentObj->oMb64ShowrunnerTennisBool)) {
                o->oMoveAngleYaw = obj_turn_toward_object(o, gMarioObject, O_MOVE_ANGLE_YAW_INDEX, config->tennis_turn_rate);
                o->oMoveAnglePitch = obj_turn_toward_object(o, gMarioObject, O_MOVE_ANGLE_PITCH_INDEX, config->tennis_turn_rate);

                if (o->oInteractStatus & INT_STATUS_INTERACTED) {
                    if (o->oInteractStatus & INT_STATUS_WAS_ATTACKED) {
                        o->parentObj->oMb64ShowrunnerTennisBool = TRUE;
                    } else {
                        o->parentObj->oTimer = 0;
                        obj_mark_for_deletion(o);
                        return;
                    }
                }
            } else {
                o->oMoveAngleYaw = obj_turn_toward_object(o, o->parentObj, O_MOVE_ANGLE_YAW_INDEX, config->tennis_turn_rate);
                o->parentObj->oFaceAngleYaw =
                    approach_s16_asymptotic(o->parentObj->oFaceAngleYaw, o->oMoveAngleYaw + 0x8000, 4);
                o->parentObj->oPosY += config->tennis_projectile_y_offset;
                o->oMoveAnglePitch = obj_turn_toward_object(o, o->parentObj, O_MOVE_ANGLE_PITCH_INDEX, config->tennis_turn_rate);
                o->parentObj->oPosY -= config->tennis_projectile_y_offset;

                if (mb64_showrunner_tennis_should_reset_parent(lateral_dist_between_objects(o, o->parentObj))) {
                    o->parentObj->oMb64ShowrunnerTennisBool = FALSE;
                    o->oForwardVel += config->tennis_return_speed_bonus;
                    o->oDamageOrCoinValue++;
                    o->oInteractStatus = 0;
                    o->oIntangibleTimer = 0;
                    cur_obj_play_sound_2(SOUND_OBJ_MRI_SHOOT);
                    obj_init_animation_with_sound(o->parentObj,
                                                  (struct AnimationTable *) showrunner_anims,
                                                  MB64_SHOWRUNNER_ANIM_IDLE);
                    obj_init_animation_with_sound(o->parentObj,
                                                  (struct AnimationTable *) showrunner_anims,
                                                  MB64_SHOWRUNNER_ANIM_BLOCK);

                    if (mb64_showrunner_tennis_should_stun_parent(o->parentObj->oHealth, o->oDamageOrCoinValue)) {
                        o->parentObj->oAction = MB64_SHOWRUNNER_ACT_STUNNED;
                        o->parentObj->oTimer = 0;
                        obj_init_animation_with_sound(o->parentObj,
                                                      (struct AnimationTable *) showrunner_anims,
                                                      MB64_SHOWRUNNER_ANIM_SHOCKED);
                        obj_mark_for_deletion(o);
                        return;
                    }
                }
            }

            o->oPosX += sins(o->oMoveAngleYaw) * o->oForwardVel;
            o->oPosZ += coss(o->oMoveAngleYaw) * o->oForwardVel;
            o->oPosY += sins(-o->oMoveAnglePitch) * o->oForwardVel;
            o->oInteractStatus = 0;
            o->oIntangibleTimer = 0;
            break;
    }
}

struct Mb64MotosAnimationTable {
    u32 count;
    const struct Animation *anims[MB64_MOTOS_ANIM_END];
};

static struct AnimationTable *mb64_motos_animation_table(void) {
    static struct Mb64MotosAnimationTable table = { 0 };
    if (table.count == 0) {
        table.count = MB64_MOTOS_ANIM_END;
        for (u32 i = 0; i < table.count; i++) {
            table.anims[i] = motos_anime[i];
        }
    }
    return (struct AnimationTable *)&table;
}

void bhv_mb64_motos_init(void) {
    const mb64_motos_config_t *config = mb64_motos_config();

    o->oAnimations = mb64_motos_animation_table();
    cur_obj_scale(config->scale);
    o->oAction = MB64_MOTOS_ACT_WAIT;
    o->oIntangibleTimer = 0;
    o->oInteractionSubtype |= INT_SUBTYPE_GRABS_MARIO;
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_WAIT);
}

void bhv_mb64_motos_hand_loop(void) {
    const mb64_motos_config_t *config = mb64_motos_config();

    if (o->parentObj == NULL || o->parentObj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        obj_mark_for_deletion(o);
        return;
    }

    o->oParentRelativePosY = config->hand_relative_y;
    o->oParentRelativePosX = config->hand_relative_x;
    common_anchor_mario_behavior(config->anchor_throw_forward_vel,
                                 config->anchor_throw_vel_y,
                                 config->anchor_throw_status_arg);
    if (o->parentObj->oMb64MotosAnchorAction == 1) {
        vec3f_copy(gMarioState->pos, gMarioObject->header.gfx.pos);
    }
    if (o->parentObj->oAction == MB64_MOTOS_ACT_DEATH) {
        obj_mark_for_deletion(o);
    }
}

static void mb64_motos_spawn_blue_coin(const mb64_motos_config_t *config) {
    if (!mb64_network_is_local_authority(o)) {
        return;
    }
    struct Object *coin = spawn_object(o, MODEL_BLUE_COIN, bhvMb64BlueCoinMotos);

    if (coin == NULL) {
        return;
    }

    cur_obj_play_sound_2(SOUND_GENERAL_COIN_SPURT);
    coin->oForwardVel = config->blue_coin_forward_vel;
    coin->oVelY = config->blue_coin_vel_y;
    coin->oPosY = o->oPosY + config->blue_coin_y_offset;
    coin->oMoveAngleYaw = o->oAngleToMario + random_float() * 1024.0f;
    mb64_mark_runtime_blue_coin(coin);
    mb64_apply_coin_visual_for_extended(coin, E_MODEL_BLUE_COIN);
    mb64_network_send_spawned_object(coin, MODEL_BLUE_COIN);
}

static void mb64_motos_death(const mb64_motos_config_t *config) {
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_WAIT);
    o->oMb64MotosAnchorAction = 2;
    if (obj_lava_death()) {
        mb64_motos_spawn_blue_coin(config);
    }
}

static void mb64_motos_wait(const mb64_motos_config_t *config) {
    (void) config;
    o->oForwardVel = 0.0f;
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_WAIT);
    if (mb64_motos_should_search(o->oDistanceToMario)) {
        o->oAction = MB64_MOTOS_ACT_PLAYER_SEARCH;
    }
}

static void mb64_motos_player_search(const mb64_motos_config_t *config) {
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_WALK);
    o->oForwardVel = config->search_forward_vel;
    cur_obj_rotate_yaw_toward(o->oAngleToMario, config->search_turn_speed);
    if (mb64_motos_should_stop_searching(o->oDistanceToMario)) {
        o->oAction = MB64_MOTOS_ACT_WAIT;
    }
}

static void mb64_motos_player_carry(const mb64_motos_config_t *config) {
    (void) config;
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_CARRY_START);
    o->oMb64MotosEscapeActions = 0;
    if (cur_obj_check_if_near_animation_end()) {
        o->oAction = mb64_motos_should_throw(o->oTimer, (o->oMoveFlags & OBJ_MOVE_HIT_EDGE) != 0)
            ? MB64_MOTOS_ACT_PLAYER_PITCH
            : MB64_MOTOS_ACT_CARRY_RUN;
    }
}

static void mb64_motos_player_pitch(const mb64_motos_config_t *config) {
    o->oForwardVel = 0.0f;
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_PITCH);
    if (cur_obj_check_anim_frame(config->pitch_throw_frame)) {
        o->oMb64MotosAnchorAction = 2;
        o->numCollidedObjs = 10;
    }
    if (cur_obj_check_if_near_animation_end()) {
        o->oAction = MB64_MOTOS_ACT_WAIT;
        o->oInteractStatus &= ~INT_STATUS_GRABBED_MARIO;
    }
}

static void mb64_motos_carry_run(const mb64_motos_config_t *config) {
    o->oForwardVel = config->carry_run_forward_vel;
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_CARRY_RUN);
    o->oMb64MotosEscapeActions += player_performed_grab_escape_action();
    if (mb64_motos_escape_succeeds(o->oMb64MotosEscapeActions)) {
        o->oAction = MB64_MOTOS_ACT_THROWN;
        o->oInteractStatus &= ~INT_STATUS_GRABBED_MARIO;
        o->oMb64MotosAnchorAction = 3;
    }
    cur_obj_play_sound_1(SOUND_AIR_HEAVEHO_MOVE);
    if (mb64_motos_should_throw(o->oTimer, (o->oMoveFlags & OBJ_MOVE_HIT_EDGE) != 0)) {
        o->oAction = MB64_MOTOS_ACT_PLAYER_PITCH;
    }
}

static void mb64_motos_thrown(void) {
    cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_DOWN_STOP);
    cur_obj_extend_animation_if_at_end();
    if (o->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) {
        o->oAction = MB64_MOTOS_ACT_RECOVER;
        o->oTimer = 0;
    }
}

static void mb64_motos_recover(const mb64_motos_config_t *config) {
    (void) config;
    o->oForwardVel = 0.0f;
    if (o->oSubAction == 0) {
        cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_DOWN_STOP);
        cur_obj_extend_animation_if_at_end();
        if (mb64_motos_should_leave_recover_wait(o->oTimer)) {
            o->oSubAction++;
            o->oTimer = 0;
        }
    } else {
        cur_obj_init_animation_with_sound(MB64_MOTOS_ANIM_DOWN_RECOVER);
        if (cur_obj_check_if_near_animation_end()) {
            o->oAction = MB64_MOTOS_ACT_WAIT;
            o->oSubAction = 0;
        }
    }
}

void bhv_mb64_motos_loop(void) {
    const mb64_motos_config_t *config = mb64_motos_config();
    struct Surface *floor = NULL;
    f32 floorY;

    cur_obj_scale(config->scale);
    o->oInteractionSubtype |= INT_SUBTYPE_GRABS_MARIO;

    if (o->oInteractStatus & INT_STATUS_GRABBED_MARIO) {
        o->oAction = MB64_MOTOS_ACT_PLAYER_CARRY;
        o->oMb64MotosAnchorAction = 1;
    }

    switch (o->oHeldState) {
        case HELD_FREE:
            if (o->oAction == MB64_MOTOS_ACT_DEATH) {
                mb64_motos_death(config);
                break;
            }

            cur_obj_update_floor_and_walls();
            switch (o->oAction) {
                case MB64_MOTOS_ACT_WAIT:
                    mb64_motos_wait(config);
                    break;
                case MB64_MOTOS_ACT_PLAYER_SEARCH:
                    mb64_motos_player_search(config);
                    break;
                case MB64_MOTOS_ACT_PLAYER_CARRY:
                    mb64_motos_player_carry(config);
                    break;
                case MB64_MOTOS_ACT_PLAYER_PITCH:
                    mb64_motos_player_pitch(config);
                    break;
                case MB64_MOTOS_ACT_CARRY_RUN:
                    mb64_motos_carry_run(config);
                    break;
                case MB64_MOTOS_ACT_THROWN:
                    mb64_motos_thrown();
                    break;
                case MB64_MOTOS_ACT_RECOVER:
                    mb64_motos_recover(config);
                    break;
            }

            cur_obj_move_standard(-78);
            floorY = find_floor(o->oPosX, o->oPosY, o->oPosZ, &floor);
            if (floor != NULL && floorY + 1.0f > o->oPosY && floor->type == SURFACE_BURNING) {
                o->oAction = MB64_MOTOS_ACT_DEATH;
            }
            break;
        case HELD_HELD:
            cur_obj_unrender_and_reset_state(MB64_MOTOS_ANIM_WALK, MB64_MOTOS_ACT_WAIT);
            break;
        case HELD_THROWN:
        case HELD_DROPPED:
            cur_obj_get_thrown_or_placed(config->placed_forward_vel,
                                         config->placed_vel_y,
                                         MB64_MOTOS_ACT_THROWN);
            break;
    }

    o->oInteractStatus = 0;
}

void bhv_mb64_rex_init(void) {
    const mb64_rex_config_t *config = mb64_rex_config();

    bhv_goomba_init();
    cur_obj_init_animation_with_sound(config->animation_index);
    o->oHealth = config->health;
    o->oGoombaScale = config->scale;
    o->oGraphYOffset = config->graph_y_offset;
    o->oDrawingDistance = config->draw_distance;
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    o->oGravity = config->gravity;
    o->oBounciness = config->bounciness;
    o->oDragStrength = config->drag_strength;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
}

static void mb64_apply_npc_config(const mb64_npc_config_t *config) {
    struct ObjectHitbox hitbox = {
        .interactType = INTERACT_TEXT,
        .downOffset = 0,
        .damageOrCoinValue = 0,
        .health = 0,
        .numLootCoins = 0,
        .radius = (s16)config->hitbox_radius,
        .height = (s16)config->hitbox_height,
        .hurtboxRadius = 0,
        .hurtboxHeight = 0,
    };

    cur_obj_init_animation_with_sound(config->animation_index);
    o->oGraphYOffset = config->graph_y_offset;
    o->oDrawingDistance = config->draw_distance;
    o->oBobombBuddyRole = config->bobomb_buddy_role;
    obj_set_hitbox(o, &hitbox);
}

void bhv_mb64_moleman_init(void) {
    mb64_apply_npc_config(mb64_moleman_config());
}

void bhv_mb64_cobie_init(void) {
    mb64_apply_npc_config(mb64_cobie_config());
}

void bhv_mb64_toad_init(void) {
    mb64_apply_npc_config(mb64_toad_config());
}

void bhv_mb64_tuxie_init(void) {
    mb64_apply_npc_config(mb64_tuxie_config());
}

void bhv_mb64_ukiki_init(void) {
    mb64_apply_npc_config(mb64_ukiki_config());
}

void bhv_mb64_cobie_loop(void) {
    const mb64_npc_config_t *config = mb64_cobie_config();
    if (config->forced_anim_state >= 0) {
        o->oAnimState = config->forced_anim_state;
    }
}

void bhv_mb64_badge_loop(void) {
    const mb64_badge_config_t *config = mb64_badge_config();
    const u8 badgeId = (u8)o->oBehParams2ndByte;
    const u8 equipped = mb64_btcm_has_badge(badgeId);
    const u8 overlapsMario = gMarioObject != NULL && detect_object_hitbox_overlap(gMarioObject, o);
    const u8 marioLevelupDance = mb64_badge_mario_is_collecting();

    switch (o->oAction) {
        case MB64_BADGE_ACT_WAIT:
            if (!mb64_badge_should_collect(equipped, overlapsMario, marioLevelupDance)) {
                break;
            }

            o->oAction = MB64_BADGE_ACT_COLLECT;
            o->oHomeY = 1.0f;
            if (!equipped && badgeId < MB64_BTCM_BADGE_COUNT) {
                mb64_btcm_equip_badge(badgeId);
                if (gMarioState != NULL) {
                    mario_stop_riding_object(gMarioState);
                }
                play_puzzle_jingle();
            }
            break;

        case MB64_BADGE_ACT_COLLECT:
            o->oAngleVelYaw += config->spin_accel;
            o->oFaceAngleYaw += o->oAngleVelYaw;
            cur_obj_scale(o->oHomeY);
            o->oHomeY = mb64_badge_next_collect_scale(o->oHomeY);
            if (mb64_badge_should_delete(o->oHomeY)) {
                obj_mark_for_deletion(o);
            }
            break;
    }

    o->oInteractStatus = 0;
}

void bhv_mb64_powerup_init(void) {
    const mb64_powerup_config_t *config = mb64_powerup_config();
    struct ObjectHitbox hitbox = {
        .interactType = MB64_INTERACT_NONE,
        .health = 0,
        .damageOrCoinValue = 0,
        .numLootCoins = 0,
        .downOffset = (u8) config->hitbox_down_offset,
        .radius = (s16) config->hitbox_radius,
        .height = (s16) config->hitbox_height,
        .hurtboxRadius = (s16) config->hitbox_radius,
        .hurtboxHeight = (s16) config->hitbox_height,
    };

    obj_set_hitbox(o, &hitbox);
    o->oDrawingDistance = config->drawing_distance;
    if (o->oBehParams2ndByte != MB64_POWERUP_TYPE_CROWBAR) {
        o->oGraphYOffset = config->mask_graph_y_offset;
    }
}

void bhv_mb64_powerup_loop(void) {
    const mb64_powerup_config_t *config = mb64_powerup_config();

    if (o->oAction == MB64_POWERUP_ACT_AVAILABLE) {
        if (mb64_powerup_should_sparkle(o->oDistanceToMario, gGlobalTimer)) {
            spawn_object(o, MODEL_NONE, bhvSparkleSpawn);
        }

        o->oFaceAngleYaw += config->yaw_step;
        o->oFaceAnglePitch = config->face_pitch;

        if (obj_check_if_collided_with_object(o, gMarioObject)) {
            const u8 power = mb64_powerup_bit_for_bparam(o->oBehParams2ndByte);
            (void) power;
            play_sound(SOUND_MENU_EXIT_PIPE, gGlobalSoundSource);
            o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            o->oAction = MB64_POWERUP_ACT_RESPAWN_WAIT;
        }
    } else if (o->oAction == MB64_POWERUP_ACT_RESPAWN_WAIT &&
               mb64_powerup_should_respawn(o->oTimer)) {
        o->oAction = MB64_POWERUP_ACT_AVAILABLE;
        o->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
}

void bhv_mb64_breakable_box_init(void) {
    const mb64_breakable_box_config_t *config = mb64_breakable_box_config();

    o->oHiddenObjectUnkF4 = NULL;
    o->oAnimState = config->cork_anim_state;
    o->oNumLootCoins = config->initial_loot_coins;
    mb64_apply_breakable_box_visual(o);
    mb64_apply_breakable_box_hitbox_spec();
    obj_set_hitbox(o, &sMb64BreakableBoxHitbox);
    sync_object_init(o, SYNC_DISTANCE_ONLY_DEATH);
}

static s32 mb64_breakable_box_fragment_model(
    const mb64_breakable_box_config_t *config) {
    if (config != NULL &&
        config->fragment_model == MB64_BREAK_FRAGMENT_MODEL_DIRT_ANIMATION) {
        return MODEL_DIRT_ANIMATION;
    }
    return MODEL_NONE;
}

static void mb64_breakable_box_spawn_fragments(
    const mb64_breakable_box_config_t *config) {
    const s32 model = mb64_breakable_box_fragment_model(config);
    if (config == NULL || model == MODEL_NONE) {
        return;
    }

    for (s32 i = 0; i < config->fragment_count; i++) {
        struct Object *fragment = spawn_object(
            o, model, bhvMb64BreakableBoxFragment);
        if (fragment == NULL) {
            continue;
        }
        fragment->oAnimState = config->fragment_anim_state;
        fragment->oMb64AuthoredType = MB64_TRACKED_OBJECT_RUNTIME_EFFECT;
        fragment->oPosY += config->fragment_spawn_y_offset;
        fragment->oMoveAngleYaw = random_u16();
        fragment->oFaceAngleYaw = fragment->oMoveAngleYaw;
        fragment->oFaceAnglePitch = random_u16();
        fragment->oVelY = mb64_breakable_box_fragment_vertical_velocity(random_float());
        fragment->oAngleVelPitch = config->fragment_angle_velocity_pitch;
        fragment->oAngleVelYaw = config->fragment_angle_velocity_yaw;
        fragment->oForwardVel = config->fragment_forward_velocity;
        obj_scale(fragment, config->fragment_scale);
    }
}

static void mb64_breakable_box_spawn_break_effect(
    const mb64_breakable_box_config_t *config) {
    spawn_mist_particles_variable(0, 0, config->break_coin_radius);
    mb64_breakable_box_spawn_fragments(config);
    obj_mark_for_deletion(o);
}

void bhv_mb64_breakable_box_fragment_loop(void) {
    if (!mb64_breakable_box_fragment_is_active(o->oTimer)) {
        obj_mark_for_deletion(o);
        return;
    }
    cur_obj_rotate_face_angle_using_vel();
    cur_obj_move_using_fvel_and_gravity();
}

void bhv_mb64_breakable_box_loop(void) {
    const mb64_breakable_box_config_t *config = mb64_breakable_box_config();

    o->oAnimState = config->cork_anim_state;
    o->oNumLootCoins = config->initial_loot_coins;
    mb64_apply_breakable_box_visual(o);
    mb64_apply_breakable_box_hitbox_spec();
    obj_set_hitbox(o, &sMb64BreakableBoxHitbox);

    if (cur_obj_was_attacked_or_ground_pounded() || o->oSyncDeath) {
        create_sound_spawner(SOUND_GENERAL_BREAK_BOX);
        mb64_objects_drop_imbued_object(o, config->imbue_drop_y_offset);
        mb64_breakable_box_spawn_break_effect(config);
    }
}

void bhv_mb64_breakable_box_small_init(void) {
    const mb64_throwable_box_config_t *config = mb64_throwable_box_config();
    bhv_breakable_box_small_init();
    o->oGravity = config->gravity;
    o->oFriction = config->friction;
    o->oBuoyancy = config->buoyancy;
    o->oWallHitboxRadius = config->wall_hitbox_radius;
    obj_scale(o, mb64_adapter_scale(&sAdapters[MB64_OBJECT_TYPE_BBOX_SMALL]));
    add_obj_to_physics_list(o);
}

void bhv_mb64_breakable_box_small_loop(void) {
    /* Native MB64's object_step() registers stepped objects every frame. This
     * keeps distant authored moving-platform collision active for them. */
    add_obj_to_physics_list(o);
    bhv_breakable_box_small_loop();
}

void bhv_mb64_breakable_box_rf_init(void) {
    const mb64_reinforced_box_config_t *config = mb64_reinforced_box_config();

    breakable_box_init();
    o->oNumLootCoins = 0;
    o->oTimer = config->init_timer;
    mb64_apply_rfbox_visual(o);
    mb64_apply_rfbox_hitbox_spec();
    obj_set_hitbox(o, &sMb64RfboxHitbox);
}

void bhv_mb64_breakable_box_rf_loop(void) {
    const mb64_reinforced_box_config_t *config = mb64_reinforced_box_config();

    o->oPosX = o->oHomeX;
    o->oPosY = o->oHomeY;
    o->oPosZ = o->oHomeZ;
    mb64_apply_rfbox_visual(o);
    mb64_apply_rfbox_hitbox_spec();
    obj_set_hitbox(o, &sMb64RfboxHitbox);
    o->oIntangibleTimer = 0;

    if (mb64_cur_obj_was_attacked_not_by_mario()) {
        create_sound_spawner(SOUND_OBJ_POUNDING_LOUD);
        obj_explode_and_spawn_coins(config->break_coin_radius, 1);
    } else if (cur_obj_was_attacked_or_ground_pounded()) {
        if (mb64_reinforced_box_should_clank(o->oTimer)) {
            create_sound_spawner(SOUND_OBJ_BULLY_METAL);
            o->oTimer = 1;
        }
    }

    if (gMarioState->interactObj == o) {
        gMarioState->interactObj = NULL;
    }

    o->oInteractStatus = 0;
}

static void mb64_bullet_bill_act_idle_reset(void) {
    o->oIntangibleTimer = -1;
    cur_obj_hide();
    o->oForwardVel = 0.0f;
    o->oMoveAngleYaw = o->oBulletBillInitialMoveYaw;
    o->oFaceAnglePitch = 0;
    o->oFaceAngleRoll = 0;
    o->oMoveFlags = 0;
    cur_obj_set_pos_to_home();
    o->oAction = MB64_BULLET_BILL_ACT_WAIT_FOR_PLAYER;
}

static void mb64_bullet_bill_act_wait_for_player(void) {
    o->oIntangibleTimer = -1;
    struct Object *player = nearest_player_to_object(o);
    s32 distanceToPlayer = player ? dist_between_objects(o, player) : 10000;
    s32 angleToPlayer = player ? obj_angle_to_object(o, player) : 0;
    s16 angleDiff = abs_angle_diff(angleToPlayer, o->oMoveAngleYaw);

    if (mb64_e2e_debug_bullet() && (gGlobalTimer % 30) == 0) {
        printf("[MB64_BULLET] wait pos=(%.1f,%.1f,%.1f) yaw=%d angleToPlayer=%d diff=%d dist=%d hidden=%u\n",
               (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ,
               o->oMoveAngleYaw, angleToPlayer, angleDiff, distanceToPlayer,
               (o->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0);
    }

    if (mb64_bullet_bill_should_wake(angleDiff, (f32) distanceToPlayer)) {
        cur_obj_unhide();
        o->oAction = MB64_BULLET_BILL_ACT_FIRE;
        if (mb64_e2e_debug_bullet()) {
            printf("[MB64_BULLET] fire-start pos=(%.1f,%.1f,%.1f) yaw=%d dist=%d\n",
                   (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ,
                   o->oMoveAngleYaw, distanceToPlayer);
        }
    }
}

static void mb64_bullet_bill_act_fire(void) {
    struct Object *player = nearest_player_to_object(o);
    s32 distanceToPlayer = player ? dist_between_objects(o, player) : 10000;
    s32 angleToPlayer = player ? obj_angle_to_object(o, player) : 0;
    const mb64_bullet_bill_config_t *config = mb64_bullet_bill_config();

    if (!mb64_bullet_bill_should_launch(o->oTimer) &&
        o->oTimer < config->launch_frame) {
        o->oForwardVel = mb64_bullet_bill_forward_velocity(o->oTimer, mb64_bullet_bill_launch_speed());
    } else {
        if (mb64_bullet_bill_should_launch(o->oTimer)) {
            cur_obj_become_tangible();
            cur_obj_play_sound_2(SOUND_OBJ_POUNDING_CANNON);
            cur_obj_shake_screen(SHAKE_POS_SMALL);
            if (mb64_e2e_debug_bullet()) {
                printf("[MB64_BULLET] launch pos=(%.1f,%.1f,%.1f) yaw=%d dist=%d\n",
                       (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ,
                       o->oMoveAngleYaw, distanceToPlayer);
            }
        }

        spawn_object(o, MODEL_SMOKE, bhvWhitePuffSmoke);
        o->oForwardVel = mb64_bullet_bill_forward_velocity(o->oTimer, mb64_bullet_bill_launch_speed());

        if (mb64_bullet_bill_should_floor_probe(o->oTimer)) {
            o->oPosY -= config->floor_probe_offset_y;
            o->hitboxDownOffset -= config->floor_probe_offset_y;
            cur_obj_update_floor_and_walls();
            if (o->oPosY < o->oFloorHeight) {
                o->oMoveFlags |= OBJ_MOVE_ON_GROUND;
            }
            o->oPosY += config->floor_probe_offset_y;
            o->hitboxDownOffset += config->floor_probe_offset_y;
        }

        if (mb64_bullet_bill_should_rotate_toward_player((f32) distanceToPlayer)) {
            cur_obj_rotate_yaw_toward(angleToPlayer, config->rotate_step);
        }

        if (mb64_bullet_bill_should_timeout(o->oTimer)) {
            o->oAction = MB64_BULLET_BILL_ACT_RESET_AFTER_TIMEOUT;
            spawn_mist_particles();
        }

        if (o->oMoveFlags & (OBJ_MOVE_HIT_WALL | OBJ_MOVE_ON_GROUND | OBJ_MOVE_HIT_EDGE)) {
            if (mb64_e2e_debug_bullet()) {
                printf("[MB64_BULLET] collision-reset pos=(%.1f,%.1f,%.1f) flags=0x%x floor=%.1f\n",
                       (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ,
                       o->oMoveFlags, (double)o->oFloorHeight);
            }
            o->oAction = MB64_BULLET_BILL_ACT_EXPLODE;
        }
    }
}

static void mb64_bullet_bill_act_reset_after_timeout(void) {
    o->oAction = MB64_BULLET_BILL_ACT_IDLE_RESET;
}

static void mb64_bullet_bill_act_explode(void) {
    if (o->oTimer == 0) {
        cur_obj_become_intangible();
        cur_obj_hide();
        struct Object *explosion = spawn_object(o, MODEL_EXPLOSION, bhvExplosion);
        if (explosion != NULL) {
            explosion->oGraphYOffset += 100.0f;
        }
    }

    if (mb64_bullet_bill_should_reset_after_explosion(o->oTimer)) {
        o->oAction = MB64_BULLET_BILL_ACT_IDLE_RESET;
    }
}

void bhv_mb64_bullet_bill_loop(void) {
    mb64_apply_bullet_bill_hitbox_spec();
    switch (o->oAction) {
        case MB64_BULLET_BILL_ACT_IDLE_RESET:
            mb64_bullet_bill_act_idle_reset();
            break;
        case MB64_BULLET_BILL_ACT_WAIT_FOR_PLAYER:
            mb64_bullet_bill_act_wait_for_player();
            break;
        case MB64_BULLET_BILL_ACT_FIRE:
            mb64_bullet_bill_act_fire();
            break;
        case MB64_BULLET_BILL_ACT_RESET_AFTER_TIMEOUT:
            mb64_bullet_bill_act_reset_after_timeout();
            break;
        case MB64_BULLET_BILL_ACT_EXPLODE:
            mb64_bullet_bill_act_explode();
            break;
    }

    obj_set_hitbox(o, &sMb64BulletBillHitbox);
    if (cur_obj_check_interacted() || obj_attack_collided_from_other_object(o)) {
        cur_obj_become_intangible();
        o->oAction = MB64_BULLET_BILL_ACT_EXPLODE;
    }
}

static struct Object *mb64_spawn_pokey_blue_coin(struct Object *part) {
    if (part == NULL || !mb64_network_is_local_authority(part->parentObj)) {
        return NULL;
    }

    struct Object *coin = spawn_object(part, MODEL_BLUE_COIN, bhvMb64BlueCoinMotos);
    if (coin == NULL) {
        return NULL;
    }

    cur_obj_play_sound_2(SOUND_GENERAL_COIN_SPURT);
    coin->oForwardVel = 10.0f;
    coin->oVelY = 30.0f;
    coin->oMoveAngleYaw = (s16)(part->oFaceAngleYaw + 0x8000 + (s16)(random_float() * 1024.0f));
    coin->oPosY += 150.0f;
    coin->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    mb64_mark_runtime_blue_coin(coin);
    mb64_apply_coin_visual_for_extended(coin, E_MODEL_BLUE_COIN);
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    mb64_network_send_spawned_object(coin, MODEL_BLUE_COIN);
    return coin;
}

void bhv_mb64_pokey_body_part_update(void) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    s16 offsetAngle;
    f32 baseHeight;

    mb64_apply_pokey_body_part_hitbox_spec();
    mb64_apply_pokey_part_visual(o);

    if (o->parentObj == NULL || !obj_has_behavior(o->parentObj, bhvMb64Pokey) || o->parentObj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        if (mb64_e2e_debug_pokey()) {
            printf("[MB64_POKEY] orphan part=%d parent=%p parent_active=%d parent_bhv_ok=%d pos=(%.1f,%.1f,%.1f)\n",
                   o->oBehParams2ndByte, (void *)o->parentObj,
                   o->parentObj != NULL ? o->parentObj->activeFlags : -1,
                   o->parentObj != NULL ? obj_has_behavior(o->parentObj, bhvMb64Pokey) : 0,
                   (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ);
        }
        if (o->oBehParams2ndByte == config->head_part_index) {
            obj_die_if_health_non_positive();
        } else {
            obj_mark_for_deletion(o);
        }
        return;
    }

    if (obj_update_standard_actions(config->standard_action_scale)) {
        if (o->parentObj->oAction == MB64_POKEY_ACT_UNLOAD_PARTS) {
            obj_mark_for_deletion(o);
        } else {
            cur_obj_update_floor_and_walls();
            obj_update_blinking(&o->oPokeyBodyPartBlinkTimer,
                                config->blink_min_frames,
                                config->blink_max_frames,
                                config->blink_random_frames);

            if (mb64_pokey_should_shift_part(o->oBehParams2ndByte,
                                             o->parentObj->oPokeyAliveBodyPartFlags)) {
                o->parentObj->oPokeyAliveBodyPartFlags =
                    o->parentObj->oPokeyAliveBodyPartFlags | 1 << (o->oBehParams2ndByte - 1);

                o->parentObj->oPokeyAliveBodyPartFlags =
                    o->parentObj->oPokeyAliveBodyPartFlags & ((1 << o->oBehParams2ndByte) ^ ~0);

                o->oBehParams2ndByte -= 1;
            } else if (mb64_pokey_should_expand_bottom(o->parentObj->oPokeyBottomBodyPartSize,
                                                       o->oBehParams2ndByte,
                                                       o->parentObj->oPokeyNumAliveBodyParts)) {
                approach_f32_ptr(&o->parentObj->oPokeyBottomBodyPartSize, 1.0f, config->expand_step);
                cur_obj_scale(o->parentObj->oPokeyBottomBodyPartSize * config->scale);
            }

            offsetAngle = mb64_pokey_part_offset_angle(o->oBehParams2ndByte, o->oTimer);
            o->oPosX = o->parentObj->oPosX + coss(offsetAngle) * config->sway_radius;
            o->oPosZ = o->parentObj->oPosZ + sins(offsetAngle) * config->sway_radius;

            baseHeight = mb64_pokey_part_base_height(o->parentObj->oPosY,
                                                     o->parentObj->oPokeyNumAliveBodyParts,
                                                     o->oBehParams2ndByte,
                                                     o->parentObj->oPokeyBottomBodyPartSize,
                                                     o->parentObj->oMb64PokeyQuicksandDepth);

            if (o->oPosY < baseHeight) {
                o->oPosY = baseHeight;
                o->oVelY = 0.0f;
            }

            if (mb64_e2e_debug_pokey() && (gGlobalTimer % 30) == 0) {
                printf("[MB64_POKEY] part=%d model_node=%p pos=(%.1f,%.1f,%.1f) base=%.1f scale=(%.2f,%.2f,%.2f) parent_parts=%d flags=0x%x invisible=%d\n",
                       o->oBehParams2ndByte,
                       (void *)o->header.gfx.sharedChild,
                       (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ, (double)baseHeight,
                       (double)o->header.gfx.scale[0], (double)o->header.gfx.scale[1], (double)o->header.gfx.scale[2],
                       o->parentObj->oPokeyNumAliveBodyParts, o->parentObj->oPokeyAliveBodyPartFlags,
                       (o->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0);
            }

            o->oNumLootCoins = 0;

            if (mb64_pokey_should_die_in_quicksand(o->oBehParams2ndByte,
                                                   o->parentObj->oPokeyNumAliveBodyParts,
                                                   o->parentObj->oMb64PokeyQuicksandDepth)) {
                o->parentObj->oMb64PokeyQuicksandDepth = 0.0f;
                o->parentObj->oPokeyNumAliveBodyParts--;
                o->parentObj->oPokeyAliveBodyPartFlags =
                    o->parentObj->oPokeyAliveBodyPartFlags & ((1 << o->oBehParams2ndByte) ^ ~0);
                if (o->oBehParams2ndByte == config->head_part_index &&
                    o->parentObj->oMb64AuthoredImbue == MB64_IMBUE_NONE) {
                    mb64_spawn_pokey_blue_coin(o);
                    o->oNumLootCoins = 0;
                }
                obj_mark_for_deletion(o);
            } else if (obj_handle_attacks(&sMb64PokeyBodyPartHitbox, o->oAction, sMb64PokeyBodyPartAttackHandlers)) {
                o->parentObj->oPokeyNumAliveBodyParts--;
                if (o->oBehParams2ndByte == config->head_part_index) {
                    if (o->parentObj->oMb64AuthoredImbue == MB64_IMBUE_NONE) {
                        mb64_spawn_pokey_blue_coin(o);
                    }
                    o->parentObj->oPokeyHeadWasKilled = TRUE;
                    o->oNumLootCoins = 0;
                }

                o->parentObj->oPokeyAliveBodyPartFlags =
                    o->parentObj->oPokeyAliveBodyPartFlags & ((1 << o->oBehParams2ndByte) ^ ~0);
            } else if (o->parentObj->oPokeyHeadWasKilled) {
                cur_obj_become_intangible();

                if (--o->oPokeyBodyPartDeathDelayAfterHeadKilled < 0) {
                    o->parentObj->oPokeyNumAliveBodyParts--;
                    obj_die_if_health_non_positive();
                }
            } else {
                o->oPokeyBodyPartDeathDelayAfterHeadKilled = mb64_pokey_part_death_delay(o->oBehParams2ndByte);
            }

            o->oVelY -= config->gravity;
            o->oPosY += o->oVelY;
        }
    } else {
        o->oAnimState = 1;
    }

    mb64_apply_pokey_part_visual(o);
    o->oGraphYOffset = mb64_pokey_part_graph_y_offset(o->header.gfx.scale[1]);
    if (mb64_e2e_is_focus_live_pokey()) {
        mb64_objects_stage_e2e_pokey_stack(o->parentObj);
    }
}

static void mb64_pokey_act_uninitialized(void) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    struct Object *bodyPart;
    s32 i;

    cur_obj_set_model(MODEL_NONE);
    if (!mb64_pokey_should_spawn_parts(o->oDistanceToMario, o->oDrawingDistance)) {
        return;
    }

    if (mb64_e2e_debug_pokey()) {
        printf("[MB64_POKEY] init parent=%p pos=(%.1f,%.1f,%.1f) dist=%.1f draw=%.1f head_model=%u body_model=%u\n",
               (void *)o, (double)o->oPosX, (double)o->oPosY, (double)o->oPosZ,
               (double)o->oDistanceToMario, (double)o->oDrawingDistance,
               mb64_pokey_head_model(), mb64_pokey_body_model());
    }

    for (i = 0; i < config->segment_count; i++) {
        u16 partModel = mb64_pokey_part_model_for_index(i);
        bodyPart = spawn_object_relative(i, 0, mb64_pokey_part_spawn_y(i), 0, o, partModel, bhvMb64PokeyBodyPart);

        if (bodyPart != NULL) {
            obj_scale(bodyPart, config->scale);
            mb64_apply_pokey_part_visual(bodyPart);
            if (mb64_e2e_debug_pokey()) {
                printf("[MB64_POKEY] spawned part=%d model=%u node=%p pos=(%.1f,%.1f,%.1f) scale=%.2f\n",
                       i, partModel, (void *)bodyPart->header.gfx.sharedChild,
                       (double)bodyPart->oPosX, (double)bodyPart->oPosY, (double)bodyPart->oPosZ,
                       (double)config->scale);
            }
        }
    }

    o->oPokeyAliveBodyPartFlags = mb64_pokey_alive_flags(config->segment_count);
    o->oPokeyNumAliveBodyParts = config->segment_count;
    o->oPokeyBottomBodyPartSize = 1.0f;
    o->oMb64PokeyQuicksandDepth = 0.0f;
    o->oAction = MB64_POKEY_ACT_WANDER;
}

static void mb64_pokey_act_wander(void) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    struct Object* player = nearest_player_to_object(o);
    s32 distanceToPlayer = player ? dist_between_objects(o, player) : 10000;
    s32 angleToPlayer = player ? obj_angle_to_object(o, player) : 0;

    struct Object *bodyPart;
    u8 floorIsInstantQuicksand;

    if (o->oPokeyNumAliveBodyParts == config->head_part_index) {
        obj_mark_for_deletion(o);
    } else if (mb64_pokey_should_unload(o->oDistanceToMario, o->oDrawingDistance)) {
        o->oAction = MB64_POKEY_ACT_UNLOAD_PARTS;
        o->oForwardVel = 0.0f;
    } else {
        treat_far_home_as_mario(1000.0f, &distanceToPlayer, &angleToPlayer);
        cur_obj_update_floor_and_walls();
        mb64_pokey_update_quicksand_depth(o);

        if (o->oPokeyHeadWasKilled) {
            o->oForwardVel = 0.0f;
        } else {
            o->oForwardVel = config->forward_speed;

            floorIsInstantQuicksand = o->oFloor != NULL && o->oFloor->type == SURFACE_INSTANT_QUICKSAND;
            if (o->oPokeyNumAliveBodyParts < config->segment_count) {
                if (mb64_pokey_should_regrow(o->oPokeyNumAliveBodyParts, o->oTimer, floorIsInstantQuicksand)) {
                    u16 partModel = mb64_pokey_part_model_for_index(o->oPokeyNumAliveBodyParts);
                    bodyPart = spawn_object_relative(o->oPokeyNumAliveBodyParts, 0, 0, 0, o,
                                                     partModel, bhvMb64PokeyBodyPart);

                    if (bodyPart != NULL) {
                        o->oPokeyAliveBodyPartFlags =
                            o->oPokeyAliveBodyPartFlags | (1 << o->oPokeyNumAliveBodyParts);
                        o->oPokeyNumAliveBodyParts++;
                        o->oPokeyBottomBodyPartSize = 0.0f;

                        obj_scale(bodyPart, 0.0f);
                        mb64_apply_pokey_part_visual(bodyPart);
                    }

                    o->oTimer = 0;
                }
            } else {
                o->oTimer = 0;
            }

            if (o->oPokeyTurningAwayFromWall) {
                o->oPokeyTurningAwayFromWall =
                    obj_resolve_collisions_and_turn(o->oPokeyTargetYaw, config->turn_step);
            } else {
                if (distanceToPlayer >= config->far_mario_distance) {
                    o->oPokeyTargetYaw = angleToPlayer;
                }

                if (!(o->oPokeyTurningAwayFromWall =
                          obj_bounce_off_walls_edges_objects(&o->oPokeyTargetYaw))) {
                    if (o->oPokeyChangeTargetTimer != 0) {
                        o->oPokeyChangeTargetTimer--;
                    } else if (distanceToPlayer > config->random_wander_distance) {
                        o->oPokeyTargetYaw = obj_random_fixed_turn(config->random_turn_step);
                        o->oPokeyChangeTargetTimer = random_linear_offset(config->random_timer_min,
                                                                          config->random_timer_range);
                    } else {
                        o->oPokeyTargetYaw =
                            angleToPlayer + mb64_pokey_target_angle_offset(distanceToPlayer,
                                                                            angleToPlayer,
                                                                            o->oMoveAngleYaw);
                    }
                }

                cur_obj_rotate_yaw_toward(o->oPokeyTargetYaw, config->turn_step);
            }
        }

        cur_obj_move_standard(config->steep_slope_degrees);
    }
}

static void mb64_pokey_act_unload_parts(void) {
    o->oAction = MB64_POKEY_ACT_UNINITIALIZED;
}

void bhv_mb64_pokey_update(void) {
    o->oDeathSound = SOUND_OBJ_POKEY_DEATH;

    switch (o->oAction) {
        case MB64_POKEY_ACT_UNINITIALIZED:
            mb64_pokey_act_uninitialized();
            break;
        case MB64_POKEY_ACT_WANDER:
            mb64_pokey_act_wander();
            break;
        case MB64_POKEY_ACT_UNLOAD_PARTS:
            mb64_pokey_act_unload_parts();
            break;
    }
}

#undef o

void bhv_mb64_onoff_button_loop(void) {
    struct Object *cur = gCurrentObject;
    const f32 baseScale = cur->header.gfx.scale[0] > 0.0f ? cur->header.gfx.scale[0] : 1.0f;
    const f32 pressedScale = mb64_onoff_button_pressed_scale(baseScale);
    const f32 scaleStep = mb64_onoff_button_scale_step(baseScale);

    if (cur->header.gfx.scale[1] > mb64_onoff_button_collision_min_scale(baseScale)) {
        load_object_collision_model();
    }

    switch (cur->oAction) {
        case MB64_ONOFF_BUTTON_ACT_INIT:
            cur->oAnimState = mb64_onoff_button_initial_anim_state(cur->oBehParams2ndByte);
            cur->oAction = MB64_ONOFF_BUTTON_ACT_RISE;
            if (mb64_onoff_button_is_pressed(cur->oAnimState, sMb64PlayOnOff)) {
                cur->header.gfx.scale[1] = pressedScale;
                cur->oAction = MB64_ONOFF_BUTTON_ACT_PRESSED;
            }
            break;

        case MB64_ONOFF_BUTTON_ACT_RISE:
            cur->header.gfx.scale[1] = approach_f32_symmetric(cur->header.gfx.scale[1], baseScale, scaleStep);
            for (u8 i = 0; i < MAX_PLAYERS; i++) {
                if (!is_player_active(&gMarioStates[i])) {
                    continue;
                }
                if (gMarioStates[i].marioObj != NULL && gMarioStates[i].marioObj->platform == cur) {
                    cur_obj_play_sound_2(SOUND_GENERAL_BUTTON_PRESS);
                    sMb64PlayOnOff = mb64_onoff_state_from_bparam(cur->oBehParams2ndByte);
                    break;
                }
            }
            if (mb64_onoff_button_is_pressed(cur->oAnimState, sMb64PlayOnOff)) {
                cur->oAction = MB64_ONOFF_BUTTON_ACT_PRESSED;
            }
            break;

        case MB64_ONOFF_BUTTON_ACT_PRESSED:
            cur->header.gfx.scale[1] = approach_f32_symmetric(cur->header.gfx.scale[1], pressedScale, scaleStep);
            if (mb64_onoff_button_should_rise(cur->oBehParams2ndByte, sMb64PlayOnOff)) {
                cur->oAction = MB64_ONOFF_BUTTON_ACT_RISE;
            }
            break;
    }
}

void bhv_mb64_onoff_block_init(void) {
    struct Object *cur = gCurrentObject;
    cur->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    cur->oCollisionDistance = MB64_TILE_SCALE;
    cur->oAnimState = mb64_onoff_state_from_bparam(cur->oBehParams2ndByte);
    mb64_apply_onoff_block_visual(cur, mb64_onoff_block_is_active(cur->oBehParams2ndByte, sMb64PlayOnOff));
}

void bhv_mb64_onoff_block_loop(void) {
    struct Object *cur = gCurrentObject;
    const bool active = mb64_onoff_block_is_active(cur->oBehParams2ndByte, sMb64PlayOnOff);
    mb64_apply_onoff_block_visual(cur, active);
    if (active) {
        load_object_collision_model();
    }
}

void bhv_mb64_floor_switch_hidden_objects_loop(void) {
    struct Object *cur = gCurrentObject;
    const mb64_floor_switch_config_t *config = mb64_floor_switch_config();
    const u8 doubleTime = FALSE;
    const f32 switchScale = config->switch_scale * MB64_MAKER_MODEL_SCALE;
    const f32 pressedScale = config->pressed_scale * MB64_MAKER_MODEL_SCALE;
    u8 anyPlayerOnPlatform = FALSE;

    if (!sync_object_is_initialized(cur->oSyncID)) {
        sync_object_init(cur, SYNC_DISTANCE_ONLY_EVENTS);
        sync_object_init_field(cur, cur->oAction);
        sync_object_init_field(cur, cur->oTimer);
    }

    for (s32 i = 0; i < MAX_PLAYERS; i++) {
        if (!is_player_active(&gMarioStates[i])) {
            continue;
        }
        if (gMarioStates[i].marioObj != NULL && gMarioStates[i].marioObj->platform == cur) {
            anyPlayerOnPlatform = TRUE;
            break;
        }
    }

    switch (cur->oAction) {
        case PURPLE_SWITCH_IDLE:
            cur_obj_set_model(smlua_model_util_load(E_MODEL_PURPLE_SWITCH));
            cur_obj_scale(switchScale);
            if (gMarioObject != NULL && gMarioObject->platform == cur && !(gMarioStates[0].action & MARIO_UNKNOWN_13)) {
                if (mb64_floor_switch_should_press(lateral_dist_between_objects(cur, gMarioObject) / MB64_MAKER_MODEL_SCALE)) {
                    cur->oAction = PURPLE_SWITCH_PRESSED;
                    network_send_object(cur);
                }
            }
            break;

        case PURPLE_SWITCH_PRESSED:
            cur_obj_scale_over_time(2, config->scale_frames, switchScale, pressedScale);
            if (mb64_floor_switch_scale_done(cur->oTimer)) {
                cur_obj_play_sound_2(SOUND_GENERAL2_PURPLE_SWITCH);
                cur->oAction = PURPLE_SWITCH_TICKING;
                cur_obj_shake_screen(SHAKE_POS_SMALL);
                queue_rumble_data_object(cur, 5, 80);
            }
            break;

        case PURPLE_SWITCH_TICKING:
            if (cur->oBehParams2ndByte != MB64_FLOOR_SWITCH_TIMER_PERMANENT) {
                if (cur->oBehParams2ndByte == MB64_FLOOR_SWITCH_TIMER_PRESSURE &&
                    !anyPlayerOnPlatform) {
                    cur->oAction++;
                } else {
                    if (cur->oTimer < mb64_floor_switch_fast_tick_threshold(doubleTime)) {
                        play_sound(SOUND_GENERAL2_SWITCH_TICK_FAST, gGlobalSoundSource);
                    } else {
                        play_sound(SOUND_GENERAL2_SWITCH_TICK_SLOW, gGlobalSoundSource);
                    }
                    if (mb64_floor_switch_should_timeout(cur->oTimer, doubleTime)) {
                        cur->oAction = PURPLE_SWITCH_WAIT_FOR_MARIO_TO_GET_OFF;
                    }
                }
            }
            break;

        case PURPLE_SWITCH_UNPRESSED:
            cur_obj_scale_over_time(2, config->scale_frames, pressedScale, switchScale);
            if (mb64_floor_switch_scale_done(cur->oTimer)) {
                cur->oAction = PURPLE_SWITCH_IDLE;
                network_send_object(cur);
            }
            break;

        case PURPLE_SWITCH_WAIT_FOR_MARIO_TO_GET_OFF:
            if (!anyPlayerOnPlatform) {
                cur->oAction = PURPLE_SWITCH_UNPRESSED;
            }
            break;
    }
}

static struct Object *mb64_nearest_floor_switch_hidden_objects(void) {
    struct Object *best = NULL;
    f32 bestDist = 0.0f;
    struct Object *obj = gCurrentObject;
    const BehaviorScript *behavior = segmented_to_virtual(bhvMb64FloorSwitchHiddenObjects);

    if (obj == NULL) {
        return NULL;
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *candidate = &gObjectPool[i];
        if ((candidate->activeFlags == ACTIVE_FLAG_DEACTIVATED) ||
            candidate->behavior != behavior) {
            continue;
        }

        const f32 dx = candidate->oPosX - obj->oPosX;
        const f32 dy = candidate->oPosY - obj->oPosY;
        const f32 dz = candidate->oPosZ - obj->oPosZ;
        const f32 dist = dx * dx + dy * dy + dz * dz;
        if (best == NULL || dist < bestDist) {
            best = candidate;
            bestDist = dist;
        }
    }
    return best;
}

static void mb64_hidden_breakable_box_actions(void) {
    struct Object *floorSwitch;
    struct Object *obj = gCurrentObject;
    const u8 doubleTime = FALSE;
    if (obj == NULL) {
        return;
    }
    mb64_apply_timed_box_visual(obj);
    mb64_apply_breakable_box_hitbox_spec();
    obj_set_hitbox(obj, &sMb64BreakableBoxHitbox);
    if (obj->oAction == MB64_TIMED_BOX_ACTION_HIDDEN) {
        cur_obj_disable_rendering();
        cur_obj_become_intangible();
        if (obj->oTimer == 0) {
            breakable_box_init();
        }
        if (obj->oHiddenObjectUnkF4 == NULL) {
            obj->oHiddenObjectUnkF4 = mb64_nearest_floor_switch_hidden_objects();
        }
        if ((floorSwitch = obj->oHiddenObjectUnkF4) != NULL && floorSwitch->oAction == PURPLE_SWITCH_TICKING) {
            obj->oAction++;
            cur_obj_enable_rendering();
            cur_obj_unhide();
        }
    } else if (obj->oAction == MB64_TIMED_BOX_ACTION_ACTIVE) {
        const int hiddenBoxTimer = mb64_floor_switch_hidden_box_timer(doubleTime) - obj->oTimer;
        cur_obj_become_tangible();
        if (mb64_floor_switch_should_timeout(obj->oTimer, doubleTime)) {
            obj->oAction = MB64_TIMED_BOX_ACTION_HIDDEN;
        } else if (mb64_hidden_box_should_blink(hiddenBoxTimer)) {
            cur_obj_disable_rendering();
        } else {
            cur_obj_enable_rendering();
        }
        if (cur_obj_was_attacked_or_ground_pounded()) {
            spawn_mist_particles();
            spawn_triangle_break_particles(30, 138, 3.0f, 4);
            obj->oAction++;
            cur_obj_play_sound_2(SOUND_GENERAL_BREAK_BOX);
        }
        load_object_collision_model();
    } else {
        cur_obj_become_intangible();
        cur_obj_disable_rendering();
        obj->oInteractStatus = 0;
        if ((floorSwitch = obj->oHiddenObjectUnkF4) != NULL && floorSwitch->oAction == PURPLE_SWITCH_IDLE) {
            obj->oAction = MB64_TIMED_BOX_ACTION_HIDDEN;
        }
    }
}

void bhv_mb64_hidden_object_loop(void) {
    mb64_hidden_breakable_box_actions();
}

static void mb64_spawn_bullet_bill_child(struct Object *cannon) {
    if (sMb64BulletBillModel == MODEL_NONE) {
        sMb64BulletBillModel = smlua_model_util_load(E_MODEL_BULLET_BILL);
    }
    struct Object *child = spawn_object(cannon, sMb64BulletBillModel, bhvMb64BulletBill);
    if (child == NULL) {
        printf("[MB64_OBJECTS] failed to spawn MB64 Bullet Bill child\n");
        return;
    }
    child->coopFlags = COOP_OBJ_FLAG_LUA | (child->coopFlags & COOP_OBJ_FLAG_INITIALIZED);
    obj_copy_pos_and_angle(child, cannon);
    child->oHomeX = child->oPosX;
    child->oHomeY = child->oPosY;
    child->oHomeZ = child->oPosZ;
    child->oBulletBillInitialMoveYaw = child->oMoveAngleYaw;
    child->oMb64AuthoredType = MB64_TRACKED_OBJECT_BULLET_BILL_CHILD;
    mb64_track_spawned_object(child, E_MODEL_NONE, bhvMb64BulletBill,
                              MB64_TRACKED_OBJECT_BULLET_BILL_CHILD);
    if (mb64_e2e_debug_bullet()) {
        printf("[MB64_BULLET] child-spawn model=%d pos=(%.1f,%.1f,%.1f) yaw=%d\n",
               child->header.gfx.sharedChild != NULL ? child->header.gfx.sharedChild->type : -1,
               (double)child->oPosX, (double)child->oPosY, (double)child->oPosZ,
               child->oMoveAngleYaw);
    }
}

static void mb64_objects_unload_active(struct Object *obj) {
    if (obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        if (obj->oSyncID != 0) {
            sync_object_forget(obj->oSyncID);
        }
        unload_object(obj);
    }
}

static struct ObjectNode *mb64_objects_list_for_behavior(const BehaviorScript *behavior) {
    u32 list = get_object_list_from_behavior(behavior);
    if (list >= NUM_OBJ_LISTS) {
        return NULL;
    }
    return &gObjectLists[list];
}

static void mb64_objects_unload_behavior(const BehaviorScript *behavior) {
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(behavior);
    if (listHead == NULL || listHead->next == NULL) {
        return;
    }
    struct Object *obj = (struct Object *) listHead->next;
    while (obj != (struct Object *) listHead) {
        struct Object *next = (struct Object *) obj->header.next;
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, behavior)) {
            mb64_objects_unload_active(obj);
        }
        obj = next;
    }
}

/* Capture ownership before unloading any authored root. Dynamic children use
 * parent ancestry to establish MB64 ownership, so unloading roots first makes
 * those children indistinguishable from vanilla objects. A later object-pool
 * reuse can then turn the stale parent pointer into an apparent attachment to
 * an unrelated actor. */
static u32 mb64_objects_unload_owned_pool_objects(void) {
    bool owned[OBJECT_POOL_CAPACITY] = { false };
    u32 count = 0;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        owned[i] = obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            !mb64_object_is_player_object(obj) &&
            mb64_objects_is_spawned(obj);
    }

    u32 referencesCleared = 0;
    for (u8 player = 0; player < MAX_PLAYERS; player++) {
        struct MarioState *m = &gMarioStates[player];
#define MB64_CLEAR_OWNED_MARIO_REFERENCE(field) \
        do { \
            for (s32 ownedIndex = 0; m->field != NULL && ownedIndex < OBJECT_POOL_CAPACITY; ownedIndex++) { \
                if (owned[ownedIndex] && m->field == &gObjectPool[ownedIndex]) { \
                    m->field = NULL; \
                    referencesCleared++; \
                    break; \
                } \
            } \
        } while (0)
        MB64_CLEAR_OWNED_MARIO_REFERENCE(heldObj);
        MB64_CLEAR_OWNED_MARIO_REFERENCE(heldByObj);
        MB64_CLEAR_OWNED_MARIO_REFERENCE(interactObj);
        MB64_CLEAR_OWNED_MARIO_REFERENCE(riddenObj);
        MB64_CLEAR_OWNED_MARIO_REFERENCE(usedObj);
#undef MB64_CLEAR_OWNED_MARIO_REFERENCE
        if (m->marioObj != NULL) {
            for (s32 ownedIndex = 0; m->marioObj->platform != NULL &&
                 ownedIndex < OBJECT_POOL_CAPACITY; ownedIndex++) {
                if (owned[ownedIndex] && m->marioObj->platform == &gObjectPool[ownedIndex]) {
                    m->marioObj->platform = NULL;
                    referencesCleared++;
                    break;
                }
            }
        }
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        if (!owned[i]) {
            continue;
        }
        mb64_objects_unload_active(&gObjectPool[i]);
        count++;
    }

    sMb64LifecycleCleanupLastCount = count;
    sMb64LifecycleCleanupTotalCount += count;
    sMb64LifecycleReferencesClearedLastCount = referencesCleared;
    return count;
}

static bool mb64_object_is_player_object(const struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    for (u8 i = 0; i < MAX_PLAYERS; i++) {
        if (gMarioStates[i].marioObj == obj) {
            return true;
        }
    }
    return obj == gMarioObject;
}

static u32 mb64_objects_unload_vanilla_level_objects(void) {
    u32 removed = 0;
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            struct Object *next = (struct Object *) obj->header.next;
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                !mb64_object_is_player_object(obj) &&
                !mb64_objects_is_spawned(obj)) {
                mb64_objects_unload_active(obj);
                removed++;
            }
            obj = next;
        }
    }
    return removed;
}

static u32 mb64_objects_count_vanilla_level_objects(void) {
    u32 remaining = 0;
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                !mb64_object_is_player_object(obj) &&
                !mb64_objects_is_spawned(obj)) {
                remaining++;
            }
            obj = (struct Object *) obj->header.next;
        }
    }
    return remaining;
}

void mb64_objects_free(void) {
    if (gCurrentArea != NULL) {
        const u32 lifecycleCleaned = mb64_objects_unload_owned_pool_objects();
        if (lifecycleCleaned > 0) {
            printf("[MB64_OBJECTS] lifecycle cleanup unloaded=%u references_cleared=%u total=%u\n",
                   lifecycleCleaned, sMb64LifecycleReferencesClearedLastCount,
                   sMb64LifecycleCleanupTotalCount);
        }
        mb64_objects_unload_behavior(bhvMb64BulletBill);
        mb64_objects_unload_behavior(bhvMb64WoodPlatCol);
        mb64_objects_unload_active(sMb64E2eBulletBillDisplay);
        mb64_objects_unload_active(sMb64E2eBigChillBully);
        mb64_objects_unload_active(sMb64E2eBigBully);
        mb64_objects_unload_active(sMb64E2eConveyor);
        mb64_objects_unload_active(sMb64E2eGreenCoinFocus);
        for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eStaticCatalog); i++) {
            mb64_objects_unload_active(sMb64E2eStaticCatalog[i]);
        }
        for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
            mb64_objects_unload_active(sMb64E2eBadgeCatalog[i]);
        }
        for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBulletBillCompare); i++) {
            mb64_objects_unload_active(sMb64E2eBulletBillCompare[i]);
        }
        for (u32 i = 0; i < sSpawnedObjectCount; i++) {
            struct Object *obj = sSpawnedObjects[i];
            mb64_network_retire_initial_object(sSpawnedObjectInitialSyncIds[i]);
            if (obj != NULL) {
                mb64_objects_unload_active(obj);
            }
            mb64_clear_spawned_object_slot(i);
        }
    } else {
        for (u32 i = 0; i < sSpawnedObjectCount; i++) {
            mb64_clear_spawned_object_slot(i);
        }
    }
    sSpawnedObjectCount = 0;
    mb64_clear_runtime_coin_visuals();
    sMb64PlayOnOff = FALSE;
    sMb64BulletBillModel = MODEL_NONE;
    sMb64PokeyHeadModel = MODEL_NONE;
    sMb64PokeyBodyModel = MODEL_NONE;
    sMb64WoodPlatModel = MODEL_NONE;
    sMb64FatPlatModel = MODEL_NONE;
    sMb64HammerModel = MODEL_NONE;
    sMb64E2eBulletBillDisplay = NULL;
    sMb64E2eBigChillBully = NULL;
    sMb64E2eBigBully = NULL;
    sMb64E2eConveyor = NULL;
    sMb64E2eGreenCoinFocus = NULL;
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eStaticCatalog); i++) {
        sMb64E2eStaticCatalog[i] = NULL;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
        sMb64E2eBadgeCatalog[i] = NULL;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBulletBillCompare); i++) {
        sMb64E2eBulletBillCompare[i] = NULL;
    }
    sMb64ConveyorTexscrollFrames = 0;
    sMb64ConveyorTexscrollFirstTc = 0;
    sMb64ConveyorTexscrollLatestTc = 0;
    sMb64ConveyorTexscrollPreviousTc = 0;
    sMb64ConveyorTexscrollMinTc = 0;
    sMb64ConveyorTexscrollMaxTc = 0;
    sMb64ConveyorTexscrollChanges = 0;
    sMb64ConveyorTexscrollInitialized = false;
    sMb64RenderGuardDiagnostics = (struct Mb64RenderGuardDiagnostics) { 0 };
    memset(sMb64RenderGuardAuditRecords, 0, sizeof(sMb64RenderGuardAuditRecords));
    sMb64RenderGuardFallbackRecord = (struct Mb64RenderGuardAuditRecord) { 0 };
}

u32 mb64_objects_lifecycle_cleanup_last_count(void) {
    return sMb64LifecycleCleanupLastCount;
}

u32 mb64_objects_lifecycle_cleanup_total_count(void) {
    return sMb64LifecycleCleanupTotalCount;
}

u32 mb64_objects_lifecycle_references_cleared_last_count(void) {
    return sMb64LifecycleReferencesClearedLastCount;
}

static bool mb64_objects_is_tracked_spawned_object(const struct Object *obj) {
    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        if (sSpawnedObjects[i] == obj && mb64_tracked_object_matches(i)) {
            return true;
        }
    }
    return false;
}

static bool mb64_object_has_mb64_owned_type(const struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }

    if (obj->oMb64AuthoredType > MB64_OBJECT_TYPE_SETTINGS &&
        obj->oMb64AuthoredType < MB64_OBJECT_TYPE_COUNT) {
        return true;
    }

    switch (obj->oMb64AuthoredType) {
        case MB64_TRACKED_OBJECT_COIN_FORMATION_PART:
        case MB64_TRACKED_OBJECT_POLE_STACK:
        case MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT:
        case MB64_TRACKED_OBJECT_RUNTIME_COIN:
        case MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN:
        case MB64_TRACKED_OBJECT_BULLET_BILL_CHILD:
        case MB64_TRACKED_OBJECT_RUNTIME_EFFECT:
        case MB64_TRACKED_OBJECT_RUNTIME_CHILD:
            return true;
        default:
            return false;
    }
}

static const struct Object *mb64_object_tracked_mb64_ancestor(const struct Object *obj) {
    const struct Object *parent = obj != NULL ? obj->parentObj : NULL;

    for (u32 depth = 0; depth < 4; depth++) {
        if (parent == NULL || parent->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            return NULL;
        }
        if (mb64_objects_is_tracked_spawned_object(parent) &&
            parent->oMb64AuthoredType > MB64_OBJECT_TYPE_SETTINGS &&
            parent->oMb64AuthoredType < MB64_OBJECT_TYPE_COUNT) {
            return parent;
        }
        parent = parent->parentObj;
    }

    return NULL;
}

static bool mb64_object_matches_declared_child_dependency(const struct Object *obj) {
    const struct Object *parent = obj != NULL ? obj->parentObj : NULL;
    for (u32 depth = 0; depth < 4 && parent != NULL; depth++, parent = parent->parentObj) {
        if (!mb64_objects_is_tracked_spawned_object(parent)) {
            continue;
        }
        if (parent->oMb64AuthoredType <= MB64_OBJECT_TYPE_SETTINGS ||
            parent->oMb64AuthoredType >= MB64_OBJECT_TYPE_COUNT) {
            continue;
        }
        const u8 type = (u8)parent->oMb64AuthoredType;
        for (u8 index = 0; ; index++) {
            const mb64_child_model_dependency_t *dependency =
                mb64_object_child_model_dependency(type, index);
            if (dependency == NULL) {
                break;
            }
            const enum ModelExtendedId extId = mb64_child_model_extended_id(dependency->model);
            if (dependency->model == MB64_CHILD_MODEL_NONE &&
                obj->header.gfx.sharedChild == NULL) {
                return true;
            }
            if (extId != E_MODEL_NONE && mb64_object_uses_extended_model(obj, extId)) {
                return true;
            }
        }
    }
    for (u8 index = 0; ; index++) {
        const mb64_child_model_dependency_t *dependency =
            mb64_object_runtime_effect_model_dependency(index);
        if (dependency == NULL) {
            break;
        }
        const enum ModelExtendedId extId = mb64_child_model_extended_id(dependency->model);
        if (extId != E_MODEL_NONE && mb64_object_uses_extended_model(obj, extId)) {
            return true;
        }
    }
    return false;
}

static struct Mb64RenderGuardAuditRecord *mb64_render_guard_audit_record(
    const struct Object *obj) {
    const uintptr_t objectAddress = (uintptr_t)obj;
    const uintptr_t poolStart = (uintptr_t)&gObjectPool[0];
    const uintptr_t poolEnd = (uintptr_t)&gObjectPool[OBJECT_POOL_CAPACITY];
    if (objectAddress >= poolStart && objectAddress < poolEnd &&
        (objectAddress - poolStart) % sizeof(gObjectPool[0]) == 0) {
        const size_t index = (objectAddress - poolStart) / sizeof(gObjectPool[0]);
        return &sMb64RenderGuardAuditRecords[index];
    }
    return &sMb64RenderGuardFallbackRecord;
}

static void mb64_render_guard_declared_models(u8 type, char *out, size_t outSize) {
    if (out == NULL || outSize == 0) {
        return;
    }
    out[0] = '\0';
    for (u8 index = 0; ; index++) {
        const mb64_child_model_dependency_t *dependency =
            mb64_object_child_model_dependency(type, index);
        if (dependency == NULL) {
            break;
        }
        const enum ModelExtendedId extId = mb64_child_model_extended_id(dependency->model);
        const u16 resolvedModel = extId != E_MODEL_NONE
            ? mb64_resolve_extended_model(extId)
            : MODEL_NONE;
        const size_t used = strlen(out);
        if (used >= outSize - 1) {
            break;
        }
        snprintf(out + used, outSize - used, "%s%s(ext=%d,resolved=%u)",
                 used > 0 ? "," : "", mb64_child_model_name(dependency->model),
                 (s32)extId, resolvedModel);
    }
    for (u8 index = 0; ; index++) {
        const mb64_child_model_dependency_t *dependency =
            mb64_object_runtime_effect_model_dependency(index);
        if (dependency == NULL) {
            break;
        }
        const enum ModelExtendedId extId = mb64_child_model_extended_id(dependency->model);
        const u16 resolvedModel = mb64_resolve_extended_model(extId);
        const size_t used = strlen(out);
        if (used >= outSize - 1) {
            break;
        }
        snprintf(out + used, outSize - used, "%s%s(ext=%d,resolved=%u)",
                 used > 0 ? "," : "", mb64_child_model_name(dependency->model),
                 (s32)extId, resolvedModel);
    }
    if (out[0] == '\0') {
        snprintf(out, outSize, "none");
    }
}

static void mb64_objects_audit_render_rejection(const struct Object *obj) {
    const struct Object *parent = mb64_object_tracked_mb64_ancestor(obj);
    if (obj == NULL || parent == NULL) {
        return;
    }

    struct Mb64RenderGuardAuditRecord *record = mb64_render_guard_audit_record(obj);
    if (record->object == obj && record->parent == parent &&
        record->behavior == obj->behavior && record->modelGraph == obj->header.gfx.sharedChild) {
        return;
    }
    *record = (struct Mb64RenderGuardAuditRecord) {
        .object = obj,
        .parent = parent,
        .behavior = obj->behavior,
        .modelGraph = obj->header.gfx.sharedChild,
    };

    const u8 parentType = (u8)parent->oMb64AuthoredType;
    u32 dependencyCount = 0;
    while (mb64_object_child_model_dependency(parentType, dependencyCount) != NULL) {
        dependencyCount++;
    }

    const char *reason;
    const char *action;
    sMb64RenderGuardDiagnostics.rejectedDescendantCount++;
    if (dependencyCount == 0) {
        reason = "undeclared_child_dependency";
        action = "declare_child_model_in_libmb64_catalog";
        sMb64RenderGuardDiagnostics.undeclaredDependencyCount++;
    } else if (obj->header.gfx.sharedChild == NULL) {
        reason = "declared_child_missing_graph";
        action = "fix_child_model_load_or_spawn_binding";
        sMb64RenderGuardDiagnostics.missingGraphCount++;
    } else {
        reason = "declared_child_model_mismatch";
        action = "fix_spawn_model_or_catalog_dependency";
        sMb64RenderGuardDiagnostics.modelMismatchCount++;
    }

    const enum BehaviorId behaviorId = get_id_from_behavior(obj->behavior);
    const char *behaviorName = get_behavior_name_from_id(behaviorId);
    const char *parentName = parentType < MB64_OBJECT_TYPE_COUNT && mb64_adapter_name(&sAdapters[parentType]) != NULL
        ? mb64_adapter_name(&sAdapters[parentType])
        : "unknown";
    const u32 actualModel = obj->header.gfx.sharedChild != NULL
        ? dynos_model_get_id_from_graph_node(obj->header.gfx.sharedChild)
        : MODEL_NONE;
    const enum ModelExtendedId actualExtModel = obj->header.gfx.sharedChild != NULL
        ? smlua_model_util_id_to_ext_id((u16)actualModel)
        : E_MODEL_NONE;
    char declaredModels[192];
    mb64_render_guard_declared_models(parentType, declaredModels, sizeof(declaredModels));

    fprintf(stderr,
            "[MB64_RENDER_GUARD] error=%s parent_type=%u parent_name=\"%s\" "
            "child_behavior_id=%d child_behavior=\"%s\" child_model=%u child_ext_model=%d "
            "declared_models=\"%s\" object=%p parent=%p action=%s\n",
            reason, parentType, parentName, (s32)behaviorId,
            behaviorName != NULL ? behaviorName : "unknown", actualModel, (s32)actualExtModel,
            declaredModels, (const void *)obj, (const void *)parent, action);
    fflush(stderr);
}

static bool mb64_object_is_owned_dynamic_child(const struct Object *obj) {
    if (mb64_object_tracked_mb64_ancestor(obj) == NULL) {
        return false;
    }
    return mb64_object_matches_declared_child_dependency(obj) ||
           obj_has_behavior((struct Object *)obj, bhvMb64PokeyBodyPart) ||
           obj_has_behavior((struct Object *)obj, bhvMrIBody) ||
           obj_has_behavior((struct Object *)obj, bhvLllRotatingHexFlame) ||
           obj_has_behavior((struct Object *)obj, bhvMb64FlamethrowerFlame) ||
           obj_has_behavior((struct Object *)obj, bhvCloud) ||
           obj_has_behavior((struct Object *)obj, bhvCloudPart) ||
           obj_has_behavior((struct Object *)obj, bhvSpiny) ||
           obj_has_behavior((struct Object *)obj, bhvSmallPiranhaFlame) ||
           mb64_object_is_star_reward_behavior((struct Object *)obj) ||
           mb64_object_is_coin_behavior((struct Object *)obj);
}

static bool mb64_object_is_collectible_effect(const struct Object *obj) {
    return obj_has_behavior((struct Object *)obj, bhvOrangeNumber) ||
           obj_has_behavior((struct Object *)obj, bhvGoldenCoinSparkles);
}

int mb64_objects_is_spawned(const struct Object *obj) {
    if (obj == NULL) {
        return FALSE;
    }
    if (mb64_object_has_mb64_owned_type(obj)) {
        return TRUE;
    }
    if (obj->oMb64AuthoredType == MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT) {
        return TRUE;
    }
    if (obj == sMb64E2eBulletBillDisplay || obj == sMb64E2eBigChillBully ||
        obj == sMb64E2eBigBully || obj == sMb64E2eConveyor ||
        obj == sMb64E2eGreenCoinFocus ||
        mb64_e2e_compare_contains((struct Object *)obj)) {
        return TRUE;
    }
    if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        mb64_object_is_star_reward_behavior((struct Object *)obj)) {
        return TRUE;
    }
    if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        mb64_object_is_coin_behavior((struct Object *)obj)) {
        return TRUE;
    }
    if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        mb64_object_is_collectible_effect(obj)) {
        return TRUE;
    }
    if (mb64_object_is_owned_dynamic_child(obj)) {
        return TRUE;
    }
    if (mb64_objects_is_tracked_spawned_object(obj)) {
        return TRUE;
    }
    return FALSE;
}

int mb64_objects_is_render_allowed(const struct Object *obj) {
    if (obj == NULL) {
        return FALSE;
    }
    /* A retired pool entry cannot be submitted for rendering. Treat it as
     * inert here so its just-cleared ownership/model state cannot create a
     * false undeclared-child diagnostic during end-of-frame traversal. */
    if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return TRUE;
    }

    // The player bubble is an engine-owned attachment, not an MB64-authored object.
    const bool allowed = mb64_objects_is_spawned(obj) ||
                         obj_has_behavior((struct Object *)obj, bhvBubblePlayer);
    if (!allowed) {
        mb64_objects_audit_render_rejection(obj);
    }
    return allowed;
}

static const char *mb64_object_debug_name(const struct Object *obj) {
    if (obj == NULL) {
        return "unknown";
    }

    const s32 type = obj->oMb64AuthoredType;
    if (type > MB64_OBJECT_TYPE_SETTINGS && type < MB64_OBJECT_TYPE_COUNT) {
        const char *name = mb64_adapter_name(&sAdapters[type]);
        return name != NULL ? name : "unknown";
    }

    switch (type) {
        case MB64_TRACKED_OBJECT_COIN_FORMATION_PART: return "coin_formation_part";
        case MB64_TRACKED_OBJECT_POLE_STACK: return "pole_stack";
        case MB64_TRACKED_OBJECT_EXCLAMATION_BOX_CONTENT: return "exclamation_box_content";
        case MB64_TRACKED_OBJECT_RUNTIME_COIN: return "runtime_coin";
        case MB64_TRACKED_OBJECT_RUNTIME_BLUE_COIN: return "runtime_blue_coin";
        case MB64_TRACKED_OBJECT_BULLET_BILL_CHILD: return "bullet_bill_child";
        case MB64_TRACKED_OBJECT_RUNTIME_EFFECT: return "runtime_effect";
        case MB64_TRACKED_OBJECT_RUNTIME_CHILD: return "runtime_child";
        default: break;
    }

    if (mb64_object_is_collectible_effect(obj)) {
        return "collectible_effect";
    }
    if (obj_has_behavior((struct Object *)obj, bhvMb64PokeyBodyPart)) {
        return "pokey_part";
    }
    if (obj_has_behavior((struct Object *)obj, bhvMrIBody)) {
        return "mr_i_body";
    }
    if (obj_has_behavior((struct Object *)obj, bhvSmallPiranhaFlame)) {
        return "piranha_flame";
    }
    if (obj_has_behavior((struct Object *)obj, bhvMb64BulletBill)) {
        return "bullet_bill";
    }
    if (mb64_object_is_coin_behavior((struct Object *)obj)) {
        return "coin";
    }
    if (mb64_object_is_star_reward_behavior((struct Object *)obj)) {
        return "star_reward";
    }
    return "owned_object";
}

u32 mb64_objects_get_debug_labels(struct Mb64ObjectDebugLabel *labels, u32 capacity) {
    if (labels == NULL || capacity == 0 || !mb64_integration_is_active()) {
        return 0;
    }

    u32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY && count < capacity; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED || !mb64_objects_is_spawned(obj)) {
            continue;
        }

        const char *name = mb64_object_debug_name(obj);
        const char *imbue = obj->oMb64AuthoredImbue != MB64_IMBUE_NONE
            ? mb64_imbue_name((u8)obj->oMb64AuthoredImbue)
            : NULL;
        struct Mb64ObjectDebugLabel *label = &labels[count++];
        const bool visibleGraphPos =
            (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
        label->x = visibleGraphPos ? obj->header.gfx.pos[0] : obj->oPosX;
        label->y = (visibleGraphPos ? obj->header.gfx.pos[1] : obj->oPosY) +
            MAX(obj->hitboxHeight, 80.0f) + 60.0f;
        label->z = visibleGraphPos ? obj->header.gfx.pos[2] : obj->oPosZ;
        if (imbue != NULL) {
            snprintf(label->text, sizeof(label->text), "mb %s %s", name, imbue);
        } else {
            snprintf(label->text, sizeof(label->text), "mb %s", name);
        }
    }
    return count;
}

static bool mb64_object_is_active(const struct Object *obj) {
    return obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED;
}

static bool mb64_object_is_synced(const struct Object *obj) {
    return mb64_object_is_active(obj) && obj->oSyncID != 0;
}

static bool mb64_object_is_bully(const struct Object *obj) {
    return obj_has_behavior((struct Object *) obj, bhvSmallBully) ||
           obj_has_behavior((struct Object *) obj, bhvSmallChillBully) ||
           obj_has_behavior((struct Object *) obj, bhvBigBully) ||
           obj_has_behavior((struct Object *) obj, bhvBigChillBully);
}

static bool mb64_object_is_authored_bully(const struct Object *obj) {
    return mb64_integration_is_active() &&
           obj != NULL &&
           mb64_object_type_is_bully_variant((u8)obj->oMb64AuthoredType) &&
           mb64_object_is_bully(obj);
}

int mb64_objects_apply_authored_bully_hitbox(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }

    const mb64_bully_variant_t *variant =
        mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    const mb64_object_hitbox_t *hitbox = mb64_bully_hitbox(variant->size_param);
    obj->oDamageOrCoinValue = hitbox->damage_or_coin_value;
    obj->oHealth = hitbox->health;
    obj->oNumLootCoins = hitbox->num_loot_coins;
    obj->hitboxDownOffset = hitbox->down_offset;
    obj->hitboxRadius = hitbox->radius;
    obj->hitboxHeight = hitbox->height;
    obj->hurtboxRadius = hitbox->hurtbox_radius;
    obj->hurtboxHeight = hitbox->hurtbox_height;
    return TRUE;
}

static void mb64_objects_adjust_authored_bully_drop_home(
    struct Object *obj, const mb64_bully_death_config_t *config) {
    if (obj == NULL || config == NULL || obj->oImbue == MB64_IMBUE_STAR) {
        return;
    }

    const s16 angle = atan2s(obj->oHomeZ - obj->oPosZ, obj->oHomeX - obj->oPosX);
    obj->oHomeX += config->nonstar_home_inset * sins(angle);
    obj->oHomeZ += config->nonstar_home_inset * coss(angle);
    struct Surface *floor = NULL;
    const f32 floorY = find_floor(
        obj->oHomeX,
        obj->oHomeY + config->floor_probe_offset_y,
        obj->oHomeZ,
        &floor);
    if (floor != NULL && floorY > obj->oHomeY - config->floor_max_drop) {
        obj->oHomeY = floorY;
    }
}

static struct Object *mb64_objects_drop_authored_bully_imbue(
    struct Object *obj, const mb64_bully_death_config_t *config) {
    if (obj == NULL || config == NULL || obj->oImbue == MB64_IMBUE_NONE ||
        !mb64_network_is_local_authority(obj)) {
        return NULL;
    }
    if (obj->oImbue != MB64_IMBUE_STAR) {
        return mb64_objects_drop_imbued_object(obj, config->imbue_drop_y_offset);
    }

    struct Surface *ceiling = NULL;
    const f32 ceilingY = find_ceil(
        obj->oHomeX, obj->oHomeY + 10.0f, obj->oHomeZ, &ceiling);
    f32 starY = obj->oHomeY + config->imbue_drop_y_offset;
    if (ceiling != NULL) {
        starY = MIN(starY, ceilingY - config->star_ceiling_clearance);
    }
    struct Object *drop = spawn_default_star(obj->oHomeX, starY, obj->oHomeZ);
    if (drop != NULL) {
        obj->oImbue = MB64_IMBUE_NONE;
        obj->oMb64AuthoredImbue = MB64_IMBUE_NONE;
    }
    return drop;
}

int mb64_objects_handle_authored_bully_lava_death(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }

    const mb64_bully_variant_t *variant =
        mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    const mb64_bully_death_config_t *config = mb64_bully_death_config(variant->size_param);
    if (config->spawn_mist) {
        spawn_mist_particles();
    }
    mb64_objects_adjust_authored_bully_drop_home(obj, config);
    if (obj->oImbue != MB64_IMBUE_NONE) {
        (void)mb64_objects_drop_authored_bully_imbue(obj, config);
    } else if (config->spawn_fallback_coin) {
        bully_spawn_coin();
    }
    return TRUE;
}

int mb64_objects_handle_authored_bully_death_plane(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }

    const mb64_bully_variant_t *variant =
        mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    const mb64_bully_death_config_t *config = mb64_bully_death_config(variant->size_param);
    mb64_objects_adjust_authored_bully_drop_home(obj, config);
    (void)mb64_objects_drop_authored_bully_imbue(obj, config);
    obj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
    return TRUE;
}

int mb64_objects_begin_authored_bully_knockback(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }
    obj->oBullyKBTimerAndMinionKOCounter = 0;
    return TRUE;
}

int mb64_objects_update_authored_bully_knockback(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }

    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    const mb64_bully_movement_config_t *config = mb64_bully_movement_config(variant->size_param);
    obj->oForwardVel *= config->knockback_speed_scale;
    if (obj->oForwardVel < config->knockback_stop_speed &&
        (obj->oMoveFlags & OBJ_MOVE_MASK_ON_GROUND) != 0) {
        obj->oForwardVel = config->knockback_recovery_speed;
        obj->oBullyKBTimerAndMinionKOCounter++;
        obj->oFlags |= OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
        obj->oMoveAngleYaw = obj->oFaceAngleYaw;
        struct Object *player = nearest_player_to_object(obj);
        if (player != NULL) {
            obj_turn_toward_object(obj, player, O_MOVE_ANGLE_YAW_INDEX, 1280);
        }
    } else {
        obj->header.gfx.animInfo.animFrame = 0;
    }

    if (obj->oBullyKBTimerAndMinionKOCounter >= config->knockback_recovery_frames) {
        obj->oAction = BULLY_ACT_CHASE_MARIO;
        obj->oBullyKBTimerAndMinionKOCounter = 0;
        cur_obj_init_animation(1);
    }
    return TRUE;
}

static bool mb64_object_is_authored_wiggler(const struct Object *obj) {
    return mb64_integration_is_active() && obj != NULL &&
        obj->oMb64AuthoredType == MB64_OBJECT_TYPE_WIGGLER &&
        obj_has_behavior((struct Object *)obj, bhvWigglerHead);
}

f32 mb64_objects_authored_wiggler_walk_speed(struct Object *obj, f32 fallbackSpeed) {
    if (!mb64_object_is_authored_wiggler(obj) || obj->oHealth != 1) {
        return fallbackSpeed;
    }
    return mb64_wiggler_config()->defeated_walk_speed;
}

int mb64_objects_update_authored_wiggler_shrink(struct Object *obj) {
    if (!mb64_object_is_authored_wiggler(obj)) {
        return FALSE;
    }

    const mb64_wiggler_config_t *config = mb64_wiggler_config();
    if (obj->oTimer >= config->shrink_delay_frames) {
        if (obj->oTimer == config->shrink_delay_frames) {
            cur_obj_play_sound_2(SOUND_OBJ_ENEMY_DEFEAT_SHRINK);
        }
        if (approach_f32_ptr(&obj->header.gfx.scale[0],
                             config->shrink_target_scale,
                             config->shrink_step)) {
            mb64_objects_drop_imbued_object(obj, config->imbue_drop_y_offset);
            obj->oAction = WIGGLER_ACT_FALL_THROUGH_FLOOR;
        }
        cur_obj_scale(obj->header.gfx.scale[0]);
    }
    return TRUE;
}

int mb64_objects_update_authored_wiggler_fall(struct Object *obj) {
    if (!mb64_object_is_authored_wiggler(obj)) {
        return FALSE;
    }
    obj->oAction = WIGGLER_ACT_WALK;
    return TRUE;
}

int mb64_objects_should_skip_tile_pole_fallback(const struct MarioState *m) {
    if (!mb64_integration_is_active() || m == NULL || m->usedObj == NULL ||
        (m->action != ACT_WALL_KICK_AIR && m->action != ACT_TOP_OF_POLE_JUMP)) {
        return FALSE;
    }

    return m->usedObj->oMb64AuthoredType == MB64_TRACKED_OBJECT_POLE_STACK &&
           obj_has_behavior(m->usedObj, bhvPoleGrabbing);
}

static void mb64_objects_apply_bully_movement_config(struct Object *obj) {
    const mb64_bully_variant_t *variant =
        obj != NULL ? mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType) : NULL;
    const mb64_bully_movement_config_t *config =
        variant != NULL ? mb64_bully_movement_config(variant->size_param) : NULL;
    if (obj == NULL || variant == NULL || config == NULL) {
        return;
    }

    obj->oWallHitboxRadius = config->wall_hitbox_radius;
    obj->oGravity = config->gravity;
    obj->oBounciness = config->bounciness;
    obj->oDragStrength = config->drag_strength;
    obj->oFriction = config->friction;
    obj->oBuoyancy = config->buoyancy;
}

int mb64_objects_step_authored_bully(struct Object *obj) {
    if (!mb64_object_is_authored_bully(obj)) {
        return FALSE;
    }

    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    const mb64_bully_movement_config_t *config = mb64_bully_movement_config(variant->size_param);
    const bool wasMidair = obj->oPosY > obj->oFloorHeight + config->midair_floor_delta;
    const f32 stepStartX = obj->oPosX;
    const f32 stepStartZ = obj->oPosZ;
    const f32 stepStartFloor = obj->oFloorHeight;

    if (obj->oAction == BULLY_ACT_BACK_UP && mb64_bully_back_up_should_end(obj->oTimer)) {
        obj->oMoveAngleYaw = obj->oFaceAngleYaw;
        obj->oFlags |= OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
        obj->oAction = BULLY_ACT_PATROL;
    }

    mb64_objects_apply_bully_movement_config(obj);
    cur_obj_update_floor_and_walls();
    const s16 steepSlopeDegrees = obj->oAction == BULLY_ACT_KNOCKBACK
        ? (s16)config->knockback_steep_slope_degrees
        : (s16)config->steep_slope_degrees;
    cur_obj_move_standard(steepSlopeDegrees);

    if (obj->oAction == BULLY_ACT_KNOCKBACK &&
        config->knockback_allows_ledge_drop &&
        !wasMidair) {
        const f32 intendedX = stepStartX + obj->oVelX;
        const f32 intendedZ = stepStartZ + obj->oVelZ;
        struct Surface *intendedFloor = NULL;
        const f32 intendedFloorY = find_floor(
            intendedX,
            obj->oPosY + config->wall_hitbox_radius,
            intendedZ,
            &intendedFloor);
        const f32 intendedDistance = sqrtf(
            sqr(obj->oVelX) + sqr(obj->oVelZ));
        const f32 actualDistance = sqrtf(
            sqr(obj->oPosX - stepStartX) + sqr(obj->oPosZ - stepStartZ));
        const bool exposedDrop =
            intendedFloor == NULL ||
            intendedFloorY < stepStartFloor - config->wall_hitbox_radius;

        if (exposedDrop && intendedDistance > 0.01f &&
            actualDistance < intendedDistance * 0.5f) {
            obj->oPosX = intendedX;
            obj->oPosZ = intendedZ;
            cur_obj_update_floor();
            obj->oMoveFlags &= ~(OBJ_MOVE_MASK_ON_GROUND | OBJ_MOVE_HIT_EDGE);
            obj->oMoveFlags |= OBJ_MOVE_LEFT_GROUND | OBJ_MOVE_IN_AIR;
        }
    }

    if ((obj->oMoveFlags & (OBJ_MOVE_HIT_EDGE | OBJ_MOVE_HIT_WALL)) &&
        obj->oAction != BULLY_ACT_KNOCKBACK &&
        !wasMidair) {
        obj->oAction = BULLY_ACT_BACK_UP;
    }
    return TRUE;
}

static bool mb64_object_is_dynamic_for_network(const struct Object *obj) {
    if (!mb64_object_is_active(obj)) {
        return false;
    }
    return mb64_object_is_bully(obj) ||
           mb64_object_is_thwomp_family(obj) ||
           obj_has_behavior((struct Object *) obj, bhvFlyGuy) ||
           obj_has_behavior((struct Object *) obj, bhvMb64BulletBill);
}

static void mb64_objects_add_network_category(struct Mb64ObjectNetworkDiagnostics *diag,
                                              enum Mb64ObjectNetworkDiagnosticKind kind,
                                              const struct Object *obj) {
    diag->categories[kind].liveObjectCount++;
    if (mb64_object_is_synced(obj)) {
        diag->categories[kind].syncedObjectCount++;
    }
}

static bool mb64_authored_sync_id_is_valid(u32 syncId) {
    return syncId >= MB64_NETWORK_INITIAL_SYNC_ID_BASE &&
           syncId <= MB64_NETWORK_INITIAL_SYNC_ID_LIMIT;
}

void mb64_objects_clear_missing_removed_sync_ids(void) {
    for (u32 i = 0; i < sMb64MissingRemovedSyncIdCount; i++) {
        const u32 syncId = sMb64MissingRemovedSyncIdList[i];
        if (syncId < ARRAY_COUNT(sMb64MissingRemovedSyncIds)) {
            sMb64MissingRemovedSyncIds[syncId] = false;
        }
        sMb64MissingRemovedSyncIdList[i] = 0;
    }
    sMb64MissingRemovedSyncIdCount = 0;
    sMb64MissingRemovedSyncIdsBuffered = 0;
    sMb64MissingRemovedSyncIdsApplied = 0;
    sMb64MissingRemovedSyncRedCoinsCollected = 0;
}

bool mb64_objects_note_missing_removed_sync_id(u32 syncId) {
    if (!mb64_authored_sync_id_is_valid(syncId) ||
        syncId >= ARRAY_COUNT(sMb64MissingRemovedSyncIds)) {
        return false;
    }
    if (sMb64MissingRemovedSyncIds[syncId]) {
        return true;
    }
    if (sMb64MissingRemovedSyncIdCount >= ARRAY_COUNT(sMb64MissingRemovedSyncIdList)) {
        return false;
    }

    sMb64MissingRemovedSyncIds[syncId] = true;
    sMb64MissingRemovedSyncIdList[sMb64MissingRemovedSyncIdCount++] = syncId;
    sMb64MissingRemovedSyncIdsBuffered++;
    return true;
}

static void mb64_update_red_coin_star_counter_from_live_reds(void) {
    if (gCurrentArea == NULL || gCurrentArea->numRedCoins <= 0) {
        sMb64MissingRemovedSyncRedCoinsCollected = 0;
        return;
    }

    const s32 liveRedCoins = count_objects_with_behavior(bhvRedCoin);
    const s32 collectedRedCoins = mb64_objects_red_coin_collected_count(
        gCurrentArea->numRedCoins, liveRedCoins);
    sMb64MissingRemovedSyncRedCoinsCollected = (u32)collectedRedCoins;

    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                (obj_has_behavior(obj, bhvHiddenRedCoinStar) ||
                 obj_has_behavior(obj, bhvBowserCourseRedCoinStar))) {
                obj->oHiddenStarTriggerCounter = collectedRedCoins;
            }
            obj = (struct Object *) obj->header.next;
        }
    }
}

s32 mb64_objects_pending_red_coin_imbues(void) {
    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            mb64_objects_is_tracked_spawned_object(obj) &&
            obj->oImbue == MB64_IMBUE_RED_COIN) {
            count++;
        }
    }
    return count;
}

s32 mb64_objects_red_coin_collected_count(s32 totalRedCoins, s32 liveRedCoins) {
    const s32 remaining = liveRedCoins + mb64_objects_pending_red_coin_imbues();
    const s32 collected = totalRedCoins - remaining;
    return collected > 0 ? collected : 0;
}

static u32 mb64_objects_apply_missing_removed_sync_ids(void) {
    u32 applied = 0;
    for (u32 i = 0; i < sMb64MissingRemovedSyncIdCount; i++) {
        const u32 syncId = sMb64MissingRemovedSyncIdList[i];
        if (syncId >= ARRAY_COUNT(sMb64MissingRemovedSyncIds) ||
            !sMb64MissingRemovedSyncIds[syncId]) {
            continue;
        }

        struct SyncObject *so = sync_object_get(syncId);
        if (so != NULL) {
            if (so->o != NULL) {
                so->o->activeFlags = ACTIVE_FLAG_DEACTIVATED;
                so->o->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
            sync_object_forget(so->id);
            applied++;
        }
        sMb64MissingRemovedSyncIds[syncId] = false;
        sMb64MissingRemovedSyncIdList[i] = 0;
    }

    sMb64MissingRemovedSyncIdCount = 0;
    sMb64MissingRemovedSyncIdsApplied += applied;
    if (applied > 0) {
        mb64_update_red_coin_star_counter_from_live_reds();
        printf("[MB64_OBJECTS] applied missing removed sync ids=%u collected_reds=%u\n",
               applied, sMb64MissingRemovedSyncRedCoinsCollected);
    }
    return applied;
}

static void mb64_init_authored_object_sync(struct Object *obj, u32 authoredIndex,
                                           u32 *syncCandidates, u32 *syncInitialized) {
    (void)authoredIndex;
    if (obj == NULL) {
        return;
    }

    if (syncCandidates != NULL) {
        (*syncCandidates)++;
    }
    if (!mb64_network_prepare_initial_object(obj)) {
        return;
    }
    if (syncInitialized != NULL) {
        (*syncInitialized)++;
    }
}

const struct Mb64ObjectNetworkDiagnosticCount *mb64_objects_network_diagnostic(
    const struct Mb64ObjectNetworkDiagnostics *diag,
    enum Mb64ObjectNetworkDiagnosticKind kind) {
    static const struct Mb64ObjectNetworkDiagnosticCount sEmpty = { 0 };
    if (diag == NULL || kind >= MB64_OBJECT_NETWORK_DIAG_COUNT) {
        return &sEmpty;
    }
    return &diag->categories[kind];
}

void mb64_objects_get_network_diagnostics(struct Mb64ObjectNetworkDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    memset(diag, 0, sizeof(*diag));

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL) {
            continue;
        }
        diag->liveObjectCount++;
        if (mb64_object_is_synced(obj)) {
            diag->syncedObjectCount++;
        }
        if (mb64_object_is_dynamic_for_network(obj)) {
            diag->liveDynamicObjectCount++;
            if (mb64_object_is_synced(obj)) {
                diag->syncedDynamicObjectCount++;
            }
        }
        if (mb64_object_is_bully(obj)) {
            mb64_objects_add_network_category(diag, MB64_OBJECT_NETWORK_DIAG_BULLY, obj);
        }
        if (mb64_object_is_thwomp_family(obj)) {
            mb64_objects_add_network_category(diag, MB64_OBJECT_NETWORK_DIAG_THWOMP, obj);
        }
        if (obj_has_behavior(obj, bhvFlyGuy)) {
            mb64_objects_add_network_category(diag, MB64_OBJECT_NETWORK_DIAG_FLY_GUY, obj);
        }
    }

    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64BulletBill);
    if (listHead == NULL || listHead->next == NULL) {
        return;
    }
    struct Object *obj = (struct Object *) listHead->next;
    while (obj != (struct Object *) listHead) {
        if (mb64_object_is_active(obj) && obj_has_behavior(obj, bhvMb64BulletBill)) {
            diag->liveObjectCount++;
            diag->liveDynamicObjectCount++;
            mb64_objects_add_network_category(diag, MB64_OBJECT_NETWORK_DIAG_BULLET_BILL, obj);
            if (mb64_object_is_synced(obj)) {
                diag->syncedObjectCount++;
                diag->syncedDynamicObjectCount++;
            }
        }
        obj = (struct Object *) obj->header.next;
    }
}

void mb64_objects_get_spawn_diagnostics(struct Mb64ObjectSpawnDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    *diag = sLastSpawnDiagnostics;
    diag->missingRemovedSyncIdsBuffered = sMb64MissingRemovedSyncIdsBuffered;
    diag->missingRemovedSyncIdsPending = sMb64MissingRemovedSyncIdCount;
    diag->missingRemovedSyncIdsApplied = sMb64MissingRemovedSyncIdsApplied;
    diag->missingRemovedSyncRedCoinsCollected = sMb64MissingRemovedSyncRedCoinsCollected;
}

void mb64_objects_get_render_guard_diagnostics(struct Mb64RenderGuardDiagnostics *diag) {
    if (diag == NULL) {
        return;
    }
    *diag = sMb64RenderGuardDiagnostics;
}

struct Object *mb64_objects_find_nearest_pokey(f32 x, f32 y, f32 z) {
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || !obj_has_behavior(obj, bhvMb64Pokey)) {
            continue;
        }

        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_pokey_part(f32 x, f32 y, f32 z) {
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64PokeyBodyPart);
    if (listHead == NULL || listHead->next == NULL) {
        return NULL;
    }
    struct Object *obj = (struct Object *) listHead->next;
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    while (obj != (struct Object *) listHead) {
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, bhvMb64PokeyBodyPart)) {
            f32 dx = obj->oPosX - x;
            f32 dy = obj->oPosY - y;
            f32 dz = obj->oPosZ - z;
            f32 dist = dx * dx + dy * dy + dz * dz;
            if (nearest == NULL || dist < nearestDist) {
                nearest = obj;
                nearestDist = dist;
            }
        }
        obj = (struct Object *) obj->header.next;
    }

    return nearest;
}

void mb64_objects_count_pokey_parts(struct Object *pokey, s32 *activeParts, s32 *drawableParts) {
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64PokeyBodyPart);
    s32 active = 0;
    s32 drawable = 0;

    if (listHead != NULL && listHead->next != NULL) {
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                obj_has_behavior(obj, bhvMb64PokeyBodyPart) &&
                obj->parentObj == pokey) {
                active++;
                if (obj->header.gfx.sharedChild != NULL &&
                    (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
                    (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 &&
                    mb64_objects_is_spawned(obj)) {
                    drawable++;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    if (activeParts != NULL) {
        *activeParts = active;
    }
    if (drawableParts != NULL) {
        *drawableParts = drawable;
    }
}

static struct Object *mb64_objects_find_pokey_part_by_index(struct Object *pokey, s32 partIndex) {
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64PokeyBodyPart);

    if (pokey == NULL || listHead == NULL || listHead->next == NULL) {
        return NULL;
    }

    struct Object *obj = (struct Object *) listHead->next;
    while (obj != (struct Object *) listHead) {
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvMb64PokeyBodyPart) &&
            obj->parentObj == pokey &&
            obj->oBehParams2ndByte == partIndex) {
            return obj;
        }
        obj = (struct Object *) obj->header.next;
    }

    return NULL;
}

static void mb64_objects_ensure_e2e_pokey_stack(struct Object *pokey) {
    const mb64_pokey_config_t *config = mb64_pokey_config();

    if (pokey == NULL || pokey->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    obj_set_model(pokey, MODEL_NONE);
    for (s32 i = 0; i < config->segment_count; i++) {
        struct Object *part = mb64_objects_find_pokey_part_by_index(pokey, i);
        if (part == NULL) {
            u16 partModel = mb64_pokey_part_model_for_index(i);
            part = spawn_object_relative(i, 0, mb64_pokey_part_spawn_y(i), 0, pokey,
                                         partModel, bhvMb64PokeyBodyPart);
        }
        if (part != NULL) {
            part->parentObj = pokey;
            part->oBehParams2ndByte = i;
            obj_scale(part, config->scale);
            mb64_apply_pokey_part_visual(part);
        }
    }

    pokey->oPokeyAliveBodyPartFlags = mb64_pokey_alive_flags(config->segment_count);
    pokey->oPokeyNumAliveBodyParts = config->segment_count;
    pokey->oPokeyBottomBodyPartSize = 1.0f;
    pokey->oMb64PokeyQuicksandDepth = 0.0f;
    pokey->oAction = MB64_POKEY_ACT_WANDER;
}

void mb64_objects_stage_e2e_pokey_stack(struct Object *pokey) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64PokeyBodyPart);

    if (pokey == NULL || listHead == NULL || listHead->next == NULL) {
        return;
    }
    mb64_objects_ensure_e2e_pokey_stack(pokey);

    struct Object *obj = (struct Object *) listHead->next;
    while (obj != (struct Object *) listHead) {
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvMb64PokeyBodyPart) &&
            obj->parentObj == pokey) {
            s32 visualIndex = obj->oBehParams2ndByte;
            if (visualIndex < 0) {
                visualIndex = 0;
            } else if (visualIndex >= config->segment_count) {
                visualIndex = config->segment_count - 1;
            }
            const f32 stackJitterX = (visualIndex & 1) != 0 ? 22.0f : -22.0f;
            obj->oPosX = pokey->oPosX + stackJitterX;
            obj->oPosY = pokey->oPosY + 160.0f + (f32)visualIndex * 150.0f;
            obj->oPosZ = pokey->oPosZ + 80.0f;
            obj->oVelY = 0.0f;
            obj->oForwardVel = 0.0f;
            obj_scale(obj, config->scale);
            obj->oGraphYOffset = mb64_pokey_part_graph_y_offset(obj->header.gfx.scale[1]);
            mb64_apply_pokey_part_visual(obj);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3f_set(obj->header.gfx.pos, obj->oPosX, obj->oPosY, obj->oPosZ);
        }
        obj = (struct Object *) obj->header.next;
    }
}

static struct Object *mb64_objects_find_pokey_head_part(struct Object *pokey) {
    const mb64_pokey_config_t *config = mb64_pokey_config();
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64PokeyBodyPart);

    if (pokey == NULL || listHead == NULL || listHead->next == NULL) {
        return NULL;
    }

    struct Object *obj = (struct Object *) listHead->next;
    while (obj != (struct Object *) listHead) {
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvMb64PokeyBodyPart) &&
            obj->parentObj == pokey &&
            obj->oBehParams2ndByte == config->head_part_index) {
            return obj;
        }
        obj = (struct Object *) obj->header.next;
    }

    return NULL;
}

struct Object *mb64_objects_find_nearest_runtime_coin_for_e2e(f32 x, f32 y, f32 z, f32 maxDist) {
    struct Object *nearest = NULL;
    f32 nearestDist = maxDist * maxDist;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_object_is_coin_behavior(obj)) {
            continue;
        }
        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

static void mb64_objects_mark_runtime_coins_for_e2e(u8 marks[OBJECT_POOL_CAPACITY]) {
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        marks[i] = obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                   mb64_object_is_coin_behavior(obj);
    }
}

static struct Object *mb64_objects_find_nearest_new_runtime_coin_for_e2e(
    f32 x, f32 y, f32 z, f32 maxDist, const u8 marks[OBJECT_POOL_CAPACITY]) {
    struct Object *nearest = NULL;
    f32 nearestDist = maxDist * maxDist;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (marks[i] ||
            obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_object_is_coin_behavior(obj)) {
            continue;
        }
        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

static void mb64_objects_count_new_runtime_coins_for_e2e(
    f32 x,
    f32 y,
    f32 z,
    f32 maxDist,
    const u8 marks[OBJECT_POOL_CAPACITY],
    struct Mb64E2eRuntimeCoinProbe *probe
) {
    if (probe == NULL) {
        return;
    }

    memset(probe, 0, sizeof(*probe));
    const f32 maxDistSq = maxDist * maxDist;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (marks[i] ||
            obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_object_is_coin_behavior(obj)) {
            continue;
        }
        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        if (dx * dx + dy * dy + dz * dz > maxDistSq) {
            continue;
        }

        enum ModelExtendedId visualModel = mb64_runtime_coin_visual_model(obj);
        (void)mb64_objects_prepare_e2e_runtime_coin(obj, visualModel);
        probe->totalCoins++;
        if (visualModel == E_MODEL_BLUE_COIN) {
            probe->blueCoins++;
        } else if (visualModel == E_MODEL_YELLOW_COIN) {
            probe->yellowCoins++;
        } else if (visualModel == E_MODEL_RED_COIN) {
            probe->redCoins++;
        }
        if (mb64_objects_e2e_coin_is_drawable(obj)) {
            probe->drawableCoins++;
        }
    }
}

static struct Object *mb64_objects_prepare_e2e_runtime_coin(struct Object *coin,
                                                            enum ModelExtendedId visualOverride) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return coin;
    }

    enum ModelExtendedId visualModel = visualOverride != E_MODEL_NONE
        ? visualOverride
        : mb64_runtime_coin_visual_model(coin);
    if (visualModel != E_MODEL_NONE) {
        mb64_track_runtime_coin_visual(coin, visualModel);
        mb64_apply_coin_visual_for_extended(coin, visualModel);
    }
    coin->oDrawingDistance = 20000.0f;
    coin->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    return coin;
}

static bool mb64_objects_e2e_death_plane_point(Vec3f pos) {
    if (gMb64Level == NULL || pos == NULL) {
        return false;
    }

    mb64_boundary_face_t faces[MB64_DEATH_PLANE_FACE_COUNT];
    const u32 faceCount = mb64_build_death_plane_faces(gMb64Level, faces);
    if (faceCount != MB64_DEATH_PLANE_FACE_COUNT) {
        return false;
    }

    const f32 unitScale = MB64_TILE_SCALE_F / (f32)MB64_TILE_SUBUNITS;
    pos[0] = ((f32)faces[0].v[0][0] + (f32)faces[3].v[3][0]) * 0.5f * unitScale;
    pos[1] = ((f32)faces[0].v[0][1] * unitScale) + MB64_THWOMP_E2E_DEATH_PLANE_OFFSET_Y;
    pos[2] = ((f32)faces[0].v[0][2] + (f32)faces[3].v[3][2]) * 0.5f * unitScale;
    return true;
}

void mb64_objects_force_blue_coin_visual_for_e2e(struct Object *coin) {
    (void)mb64_objects_prepare_e2e_runtime_coin(coin, E_MODEL_BLUE_COIN);
}

void mb64_objects_force_yellow_coin_visual_for_e2e(struct Object *coin) {
    (void)mb64_objects_prepare_e2e_runtime_coin(coin, E_MODEL_YELLOW_COIN);
}

void mb64_objects_force_mr_i_loot_coin_visual_for_e2e(struct Object *coin) {
    mb64_objects_force_blue_coin_visual_for_e2e(coin);
}

struct Object *mb64_objects_trigger_pokey_head_attack_for_e2e(
    struct Object *pokey,
    struct Mb64E2eRuntimeCoinProbe *probe
) {
    struct Object *head = mb64_objects_find_pokey_head_part(pokey);
    if (head == NULL) {
        if (probe != NULL) {
            memset(probe, 0, sizeof(*probe));
        }
        return NULL;
    }

    u8 coinsBefore[OBJECT_POOL_CAPACITY];
    mb64_objects_mark_runtime_coins_for_e2e(coinsBefore);
    head->oInteractStatus |= INT_STATUS_INTERACTED | INT_STATUS_WAS_ATTACKED | ATTACK_FROM_ABOVE;
    head->oNumLootCoins = -1;
    struct Object *previous = gCurrentObject;
    gCurrentObject = head;
    bhv_mb64_pokey_body_part_update();
    gCurrentObject = previous;

    mb64_objects_count_new_runtime_coins_for_e2e(
        head->oPosX, head->oPosY, head->oPosZ, 620.0f, coinsBefore, probe);

    return mb64_objects_prepare_e2e_runtime_coin(
        mb64_objects_find_nearest_new_runtime_coin_for_e2e(
            head->oPosX, head->oPosY, head->oPosZ, 620.0f, coinsBefore),
        E_MODEL_NONE);
}

struct Object *mb64_objects_trigger_mr_i_death_for_e2e(struct Object *mrI) {
    if (mrI == NULL || mrI->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return NULL;
    }

    u8 coinsBefore[OBJECT_POOL_CAPACITY];
    mb64_objects_mark_runtime_coins_for_e2e(coinsBefore);
    mrI->oBehParams2ndByte = 0;
    mrI->oNumLootCoins = 5;
    mrI->oAction = 3;
    mrI->oTimer = 104;
    struct Object *previous = gCurrentObject;
    gCurrentObject = mrI;
    bhv_mr_i_loop();
    gCurrentObject = previous;

    return mb64_objects_prepare_e2e_runtime_coin(
        mb64_objects_find_nearest_new_runtime_coin_for_e2e(
            mrI->oPosX, mrI->oPosY, mrI->oPosZ, 620.0f, coinsBefore),
        E_MODEL_BLUE_COIN);
}

static bool mb64_object_is_thwomp_family(const struct Object *obj) {
    return obj != NULL &&
           (obj_has_behavior((struct Object *)obj, bhvThwomp) ||
            obj_has_behavior((struct Object *)obj, bhvThwomp2) ||
            obj_has_behavior((struct Object *)obj, bhvGrindel) ||
            obj_has_behavior((struct Object *)obj, bhvSmallWhomp)) &&
           (obj->oMb64AuthoredType == MB64_OBJECT_TYPE_THWOMP ||
            obj->oMb64AuthoredType == MB64_OBJECT_TYPE_WHOMP ||
            obj->oMb64AuthoredType == MB64_OBJECT_TYPE_GRINDEL);
}

int mb64_objects_e2e_is_thwomp_family(const struct Object *obj) {
    return mb64_object_is_thwomp_family(obj) ? 1 : 0;
}

static struct Object *mb64_objects_spawn_imbued_coin_drop(struct Object *obj, u16 model,
                                                          const BehaviorScript *behavior,
                                                          enum ModelExtendedId visualModel,
                                                          f32 yOffset) {
    struct Object *coin = spawn_object(obj, model, behavior);
    if (coin == NULL) {
        return NULL;
    }

    coin->oPosX = obj->oPosX;
    coin->oPosY = obj->oHomeY + yOffset;
    coin->oPosZ = obj->oPosZ;
    coin->oHomeX = coin->oPosX;
    coin->oHomeY = coin->oPosY;
    coin->oHomeZ = coin->oPosZ;
    coin->oForwardVel = 3.0f;
    coin->oVelY = 30.0f;
    coin->oMoveAngleYaw = random_u16();
    coin->oDrawingDistance = 20000.0f;
    coin->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    if (visualModel != E_MODEL_NONE) {
        mb64_track_runtime_coin_visual(coin, visualModel);
        mb64_apply_coin_visual_for_extended(coin, visualModel);
    }
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    mb64_network_send_spawned_object(coin, model);
    return coin;
}

static struct Object *mb64_objects_find_imbued_trigger_proxy(struct Object *owner) {
    if (owner == NULL) {
        return NULL;
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *trigger = &gObjectPool[i];
        if (trigger->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(trigger, bhvHiddenStarTrigger) &&
            trigger->parentObj == owner &&
            trigger->oMb64AuthoredImbue == MB64_IMBUE_TRIGGER) {
            return trigger;
        }
    }
    return NULL;
}

static bool mb64_objects_arm_imbued_trigger_proxy(struct Object *owner) {
    struct Object *trigger = mb64_objects_find_imbued_trigger_proxy(owner);
    if (trigger == NULL) {
        return false;
    }

    owner->oImbue = MB64_IMBUE_NONE;
    owner->oMb64AuthoredImbue = MB64_IMBUE_NONE;
    trigger->oInteractStatus |= INT_STATUS_INTERACTED;
    trigger->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    return true;
}

static struct Object *mb64_objects_drop_imbued_object(struct Object *obj, f32 yOffset) {
    if (obj == NULL || obj->oImbue == MB64_IMBUE_NONE ||
        !mb64_network_is_local_authority(obj)) {
        return NULL;
    }

    struct Object *drop = NULL;
    bool consumed = false;
    struct Object *previous = gCurrentObject;
    gCurrentObject = obj;

    switch (obj->oImbue) {
        case MB64_IMBUE_STAR:
            sMb64AuthoredRewardResolving = true;
            drop = spawn_default_star(obj->oHomeX, obj->oHomeY + yOffset, obj->oHomeZ);
            sMb64AuthoredRewardResolving = false;
            break;
        case MB64_IMBUE_TRIGGER:
            consumed = mb64_objects_arm_imbued_trigger_proxy(obj);
            break;
        case MB64_IMBUE_ONE_COIN:
            cur_obj_play_sound_2(SOUND_GENERAL_COIN_SPURT);
            drop = mb64_objects_spawn_imbued_coin_drop(
                obj, MODEL_YELLOW_COIN, bhvMovingYellowCoin, E_MODEL_YELLOW_COIN, yOffset);
            break;
        case MB64_IMBUE_THREE_COINS:
            for (u32 i = 0; i < 3; i++) {
                struct Object *coin = mb64_objects_spawn_imbued_coin_drop(
                    obj, MODEL_YELLOW_COIN, bhvMovingYellowCoin,
                    E_MODEL_YELLOW_COIN, yOffset);
                if (drop == NULL) {
                    drop = coin;
                }
            }
            break;
        case MB64_IMBUE_BLUE_COIN:
        case MB64_IMBUE_GREEN_COIN:
            cur_obj_play_sound_2(SOUND_GENERAL_COIN_SPURT);
            drop = mb64_objects_spawn_imbued_coin_drop(
                obj, MODEL_BLUE_COIN, bhvBlueCoinJumping, E_MODEL_BLUE_COIN, yOffset);
            break;
        case MB64_IMBUE_RED_COIN:
            drop = mb64_objects_spawn_imbued_coin_drop(
                obj, MODEL_RED_COIN, bhvRedCoin, E_MODEL_RED_COIN, yOffset);
            break;
        case MB64_IMBUE_RED_SWITCH:
        case MB64_IMBUE_BLUE_SWITCH: {
            const u8 color = obj->oImbue == MB64_IMBUE_BLUE_SWITCH
                ? MB64_ONOFF_COLOR_BLUE
                : MB64_ONOFF_COLOR_RED;
            drop = spawn_object(obj, MODEL_NONE, bhvMb64OnOffButton);
            if (drop != NULL) {
                mb64_obj_t button = { 0 };
                button.type = MB64_OBJECT_TYPE_BUTTON;
                button.bparam = color;
                drop->oPosX = obj->oHomeX;
                drop->oPosY = obj->oHomeY;
                drop->oPosZ = obj->oHomeZ;
                drop->oHomeX = obj->oHomeX;
                drop->oHomeY = obj->oHomeY;
                drop->oHomeZ = obj->oHomeZ;
                drop->oBehParams2ndByte = color;
                drop->oMb64AuthoredType = MB64_OBJECT_TYPE_BUTTON;
                obj_scale(drop, mb64_adapter_scale(&sAdapters[MB64_OBJECT_TYPE_BUTTON]) * MB64_MAKER_MODEL_SCALE);
                mb64_attach_native_geo(drop, &button, &sAdapters[MB64_OBJECT_TYPE_BUTTON]);
                spawn_mist_particles_variable(0, 0, 46.0f);
            }
            break;
        }
        default:
            break;
    }

    if (drop != NULL) {
        drop->oFaceAnglePitch = 0;
        drop->oFaceAngleRoll = 0;
    }
    if (drop != NULL || consumed) {
        obj->oImbue = MB64_IMBUE_NONE;
        obj->oMb64AuthoredImbue = MB64_IMBUE_NONE;
    }

    gCurrentObject = previous;
    return drop;
}

int mb64_objects_resolve_authored_reward(struct Object *obj, struct Object **starDrop) {
    if (starDrop != NULL) {
        *starDrop = NULL;
    }
    if (sMb64AuthoredRewardResolving || !mb64_integration_is_active() || obj == NULL ||
        obj->oMb64AuthoredType < 0 || obj->oMb64AuthoredType >= MB64_OBJECT_TYPE_COUNT) {
        return FALSE;
    }

    const mb64_object_spec_t *spec =
        mb64_object_catalog_get((unsigned int)obj->oMb64AuthoredType);
    if (spec == NULL || spec->reward_policy != MB64_OBJECT_REWARD_AUTHORED_IMBUE) {
        return FALSE;
    }

    const bool starImbue = obj->oImbue == MB64_IMBUE_STAR;
    struct Object *drop = mb64_objects_drop_imbued_object(obj, spec->reward_y_offset);
    if (starDrop != NULL && starImbue) {
        *starDrop = drop;
    }
    return TRUE;
}

int mb64_objects_thwomp_try_death_drop(struct Object *obj) {
    if (!mb64_integration_is_active() ||
        !mb64_object_is_thwomp_family(obj) ||
        obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return FALSE;
    }

    struct Surface *floor = NULL;
    const f32 floorHeight = find_floor(
        obj->oPosX,
        obj->oPosY + mb64_thwomp_floor_probe_offset_y(),
        obj->oPosZ,
        &floor);
    if (floor != NULL) {
        obj->oFloor = floor;
        obj->oFloorHeight = floorHeight;
        obj->oFloorType = floor->type;
    }

    if (!mb64_thwomp_should_die_on_death_barrier(
            floor != NULL,
            floor != NULL && floor->type == SURFACE_DEATH_PLANE,
            obj->oPosY,
            floorHeight)) {
        return FALSE;
    }

    mb64_objects_drop_imbued_object(obj, MB64_THWOMP_DROP_STAR_HEIGHT);
    obj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
    if (obj_has_behavior(obj, bhvGrindel) && obj->prevObj != NULL) {
        obj->prevObj->activeFlags = ACTIVE_FLAG_DEACTIVATED;
    }
    return TRUE;
}

struct Object *mb64_objects_trigger_thwomp_death_drop_for_e2e(struct Object *thwomp) {
    if (thwomp == NULL || thwomp->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return NULL;
    }

    Vec3f deathPoint;
    if (!mb64_objects_e2e_death_plane_point(deathPoint)) {
        return NULL;
    }

    const f32 originalPosX = thwomp->oPosX;
    const f32 originalPosY = thwomp->oPosY;
    const f32 originalPosZ = thwomp->oPosZ;
    const f32 originalHomeX = thwomp->oHomeX;
    const f32 originalHomeY = thwomp->oHomeY;
    const f32 originalHomeZ = thwomp->oHomeZ;
    const f32 originalFloorHeight = thwomp->oFloorHeight;
    const s16 originalFloorType = thwomp->oFloorType;
    struct Surface *originalFloor = thwomp->oFloor;

    u8 coinsBefore[OBJECT_POOL_CAPACITY];
    mb64_objects_mark_runtime_coins_for_e2e(coinsBefore);
    thwomp->oPosX = deathPoint[0];
    thwomp->oPosY = deathPoint[1];
    thwomp->oPosZ = deathPoint[2];
    thwomp->oHomeX = deathPoint[0];
    thwomp->oHomeY = deathPoint[1];
    thwomp->oHomeZ = deathPoint[2];
    thwomp->oFloor = NULL;
    thwomp->oFloorHeight = deathPoint[1];
    thwomp->oFloorType = 0;
    thwomp->oImbue = MB64_IMBUE_THREE_COINS;
    thwomp->oMb64AuthoredImbue = MB64_IMBUE_THREE_COINS;
    (void)mb64_objects_thwomp_try_death_drop(thwomp);
    struct Object *coin = mb64_objects_find_nearest_new_runtime_coin_for_e2e(
        deathPoint[0], deathPoint[1], deathPoint[2], 820.0f, coinsBefore);

    thwomp->oPosX = originalPosX;
    thwomp->oPosY = originalPosY;
    thwomp->oPosZ = originalPosZ;
    thwomp->oHomeX = originalHomeX;
    thwomp->oHomeY = originalHomeY;
    thwomp->oHomeZ = originalHomeZ;
    thwomp->oFloor = originalFloor;
    thwomp->oFloorHeight = originalFloorHeight;
    thwomp->oFloorType = originalFloorType;

    return mb64_objects_prepare_e2e_runtime_coin(coin, E_MODEL_NONE);
}

struct Object *mb64_objects_find_nearest_bully(f32 x, f32 y, f32 z) {
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || !mb64_object_is_bully(obj)) {
            continue;
        }

        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_authored_type(u8 type, f32 x, f32 y, f32 z) {
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || obj->oMb64AuthoredType != type) {
            continue;
        }

        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_thwomp_family(f32 x, f32 y, f32 z) {
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || !mb64_object_is_thwomp_family(obj)) {
            continue;
        }

        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_fly_guy(f32 x, f32 y, f32 z) {
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL || !obj_has_behavior(obj, bhvFlyGuy)) {
            continue;
        }

        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_bullet_bill(f32 x, f32 y, f32 z) {
    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64BulletBill);
    if (listHead == NULL || listHead->next == NULL) {
        return NULL;
    }
    struct Object *obj = (struct Object *) listHead->next;
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    while (obj != (struct Object *) listHead) {
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvMb64BulletBill)) {
            f32 dx = obj->oPosX - x;
            f32 dy = obj->oPosY - y;
            f32 dz = obj->oPosZ - z;
            f32 dist = dx * dx + dy * dy + dz * dz;
            if (nearest == NULL || dist < nearestDist) {
                nearest = obj;
                nearestDist = dist;
            }
        }
        obj = (struct Object *) obj->header.next;
    }

    return nearest;
}

struct Object *mb64_objects_find_nearest_fire_piranha(f32 x, f32 y, f32 z) {
    const BehaviorScript *behaviors[] = {
        bhvFirePiranhaPlant,
        bhvMb64FirePiranhaPlantBig,
    };
    struct Object *nearest = NULL;
    f32 nearestDist = 0.0f;

    for (u32 i = 0; i < ARRAY_COUNT(behaviors); i++) {
        struct ObjectNode *listHead = mb64_objects_list_for_behavior(behaviors[i]);
        if (listHead == NULL || listHead->next == NULL) {
            continue;
        }
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, behaviors[i])) {
                f32 dx = obj->oPosX - x;
                f32 dy = obj->oPosY - y;
                f32 dz = obj->oPosZ - z;
                f32 dist = dx * dx + dy * dy + dz * dz;
                if (nearest == NULL || dist < nearestDist) {
                    nearest = obj;
                    nearestDist = dist;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    return nearest;
}

void mb64_objects_prime_fire_piranha_for_e2e(f32 x, f32 y, f32 z) {
    struct Object *obj = mb64_objects_find_nearest_fire_piranha(x, y, z);
    if (obj == NULL) {
        return;
    }
    obj->oAction = FIRE_PIRANHA_PLANT_ACT_GROW;
    obj->oTimer = 30;
    obj->oFirePiranhaPlantActive = TRUE;
    if (obj->oFirePiranhaPlantNeutralScale <= 0.0f) {
        obj->oFirePiranhaPlantNeutralScale =
            obj_has_behavior(obj, bhvMb64FirePiranhaPlantBig) ? 2.0f : 0.5f;
    }
    obj->oFirePiranhaPlantScale = obj->oFirePiranhaPlantNeutralScale;
    obj->oIntangibleTimer = 0;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_scale(obj, obj->oFirePiranhaPlantNeutralScale);
}

void mb64_objects_stage_bully_for_e2e(struct Object *obj, f32 x, f32 y, f32 z, s16 yaw) {
    if (obj == NULL) {
        return;
    }

    mb64_apply_bully_variant_semantics(obj, obj->oMb64AuthoredType);

    obj->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
    obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    obj->oDrawingDistance = 20000.0f;
    obj->oPosX = x;
    obj->oPosY = y;
    obj->oPosZ = z;
    obj->oHomeX = x;
    obj->oHomeY = y;
    obj->oHomeZ = z;
    obj->oMoveAngleYaw = yaw;
    obj->oFaceAngleYaw = yaw;
    obj->oFaceAnglePitch = 0;
    obj->oFaceAngleRoll = 0;
    obj->oForwardVel = 0.0f;
    obj->oVelX = 0.0f;
    obj->oVelY = 0.0f;
    obj->oVelZ = 0.0f;
    obj->oMoveFlags = 0;
    obj->oAction = BULLY_ACT_PATROL;
    obj->oInteractStatus = 0;
    obj->oIntangibleTimer = 0;
    mb64_objects_apply_bully_movement_config(obj);
    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    if (variant != NULL && variant->is_big) {
        obj->oBehParams2ndByte = variant->size_param;
        obj_scale(obj, 2.0f);
    } else if (obj->oBehParams2ndByte == MB64_BULLY_SIZE_BIG) {
        obj_scale(obj, 2.0f);
    }
    if (obj->header.gfx.scale[0] <= 0.0f) {
        obj_scale(obj, 1.0f);
    }
    mb64_objects_apply_authored_bully_hitbox(obj);
    vec3f_set(obj->header.gfx.pos, x, y, z);
    obj->header.gfx.angle[0] = 0;
    obj->header.gfx.angle[1] = yaw;
    obj->header.gfx.angle[2] = 0;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

struct Object *mb64_objects_stage_big_bully_variant_for_e2e(
    u8 objectType, f32 x, f32 y, f32 z, s16 yaw) {
    if (gMarioObject == NULL) {
        return NULL;
    }

    struct Object **slot = NULL;
    enum ModelExtendedId model = E_MODEL_NONE;
    const BehaviorScript *behavior = NULL;
    if (objectType == MB64_OBJECT_TYPE_BIG_BULLY) {
        slot = &sMb64E2eBigBully;
        model = E_MODEL_BULLY;
        behavior = bhvBigBully;
    } else if (objectType == MB64_OBJECT_TYPE_BIG_CHILL_BULLY) {
        slot = &sMb64E2eBigChillBully;
        model = E_MODEL_CHILL_BULLY;
        behavior = bhvBigChillBully;
    } else {
        return NULL;
    }

    if (*slot == NULL || (*slot)->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        *slot = spawn_object(gMarioObject, mb64_resolve_extended_model(model), behavior);
    }
    struct Object *obj = *slot;
    if (obj == NULL) {
        return NULL;
    }

    obj->oMb64AuthoredType = objectType;
    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type((u8)obj->oMb64AuthoredType);
    if (variant != NULL) {
        obj->oBehParams2ndByte = variant->size_param;
        obj->oBehParams = ((u32)variant->size_param << 16);
    }
    mb64_objects_stage_bully_for_e2e(obj, x, y, z, yaw);
    return obj;
}

struct Object *mb64_objects_stage_big_chill_bully_for_e2e(f32 x, f32 y, f32 z, s16 yaw) {
    return mb64_objects_stage_big_bully_variant_for_e2e(
        MB64_OBJECT_TYPE_BIG_CHILL_BULLY, x, y, z, yaw);
}

struct Object *mb64_objects_stage_scuttlebug_for_e2e(f32 x, f32 y, f32 z, s16 yaw) {
    if (gMarioObject == NULL) {
        return NULL;
    }
    struct Object *obj = spawn_object(
        gMarioObject, mb64_resolve_extended_model(E_MODEL_SCUTTLEBUG), bhvScuttlebug);
    if (obj == NULL) {
        return NULL;
    }
    obj->oMb64AuthoredType = MB64_OBJECT_TYPE_SCUTTLEBUG;
    obj->oPosX = x;
    obj->oPosY = y;
    obj->oPosZ = z;
    obj->oHomeX = x;
    obj->oHomeY = y;
    obj->oHomeZ = z;
    obj->oFaceAngleYaw = yaw;
    obj->oMoveAngleYaw = yaw;
    obj->oForwardVel = 0.0f;
    obj->oVelY = 0.0f;
    obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    obj->oDrawingDistance = 20000.0f;
    obj->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(obj);
    return obj;
}

struct Object *mb64_objects_stage_conveyor_for_e2e(u8 bparam, f32 x, f32 y, f32 z, s16 yaw) {
    const struct Mb64ObjectAdapter *adapter = &sAdapters[MB64_OBJECT_TYPE_CONVEYOR];
    if (gMarioObject == NULL || adapter->behavior == NULL) {
        return NULL;
    }

    if (sMb64E2eConveyor == NULL || sMb64E2eConveyor->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eConveyor = spawn_object(gMarioObject, mb64_resolve_model(NULL, adapter), adapter->behavior);
    }
    struct Object *obj = sMb64E2eConveyor;
    if (obj == NULL) {
        return NULL;
    }

    obj->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
    obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    obj->oDrawingDistance = 20000.0f;
    obj->oPosX = x;
    obj->oPosY = y;
    obj->oPosZ = z;
    obj->oHomeX = x;
    obj->oHomeY = y;
    obj->oHomeZ = z;
    obj->oFaceAngleYaw = yaw;
    obj->oMoveAngleYaw = yaw;
    obj->oBehParams2ndByte = bparam;
    obj->oBehParams = ((u32)bparam << 16);
    obj->oMb64AuthoredType = MB64_OBJECT_TYPE_CONVEYOR;

    f32 scale = mb64_adapter_scale(adapter);
    if ((mb64_adapter_flags(adapter) & MB64_OBJ_MAKER_SCALE) != 0) {
        scale *= MB64_MAKER_MODEL_SCALE;
    }
    obj_scale(obj, scale);
    mb64_apply_conveyor_visual(obj);
    vec3f_set(obj->header.gfx.pos, x, y, z);
    obj->header.gfx.angle[0] = 0;
    obj->header.gfx.angle[1] = yaw;
    obj->header.gfx.angle[2] = 0;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    return obj;
}

struct Object *mb64_objects_stage_exclamation_box_for_e2e(u8 bparam, f32 x, f32 y, f32 z, s16 yaw) {
    const struct Mb64ObjectAdapter *adapter = &sAdapters[MB64_OBJECT_TYPE_EXCL_BOX];
    if (gMarioObject == NULL || adapter->behavior == NULL) {
        return NULL;
    }

    mb64_obj_t src = { 0 };
    src.type = MB64_OBJECT_TYPE_EXCL_BOX;
    src.bparam = bparam;

    const u16 model = mb64_resolve_model(&src, adapter);
    if (adapter->support != MB64_OBJECT_SPAWN || model == MODEL_ERROR_MODEL) {
        return NULL;
    }

    struct Object *obj = spawn_object(gMarioObject, model, adapter->behavior);
    if (obj == NULL) {
        return NULL;
    }

    obj->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
    obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    obj->oDrawingDistance = 20000.0f;
    obj->oPosX = x;
    obj->oPosY = y + mb64_adapter_y_offset(adapter);
    obj->oPosZ = z;
    obj->oHomeX = obj->oPosX;
    obj->oHomeY = obj->oPosY;
    obj->oHomeZ = obj->oPosZ;
    obj->oFaceAngleYaw = yaw;
    obj->oMoveAngleYaw = yaw;
    obj->oBehParams2ndByte = bparam;
    obj->oBehParams = ((u32)bparam << 16);
    obj->oMb64AuthoredType = MB64_OBJECT_TYPE_EXCL_BOX;
    mb64_track_spawned_object(obj, E_MODEL_NONE, adapter->behavior, MB64_OBJECT_TYPE_EXCL_BOX);
    obj->oAction = MB64_EXCLAMATION_BOX_ACT_ACTIVE;
    obj->oTimer = 0;

    f32 scale = mb64_adapter_scale(adapter);
    if ((mb64_adapter_flags(adapter) & MB64_OBJ_MAKER_SCALE) != 0) {
        scale *= MB64_MAKER_MODEL_SCALE;
    }
    obj_scale(obj, scale);
    mb64_attach_native_geo(obj, &src, adapter);
    mb64_apply_exclamation_box_visual(obj);
    vec3f_set(obj->header.gfx.pos, obj->oPosX, obj->oPosY, obj->oPosZ);
    obj->header.gfx.angle[0] = 0;
    obj->header.gfx.angle[1] = yaw;
    obj->header.gfx.angle[2] = 0;
    obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    return obj;
}

int mb64_objects_e2e_force_exclamation_box_content_spawn(struct Object *box) {
    if (box == NULL ||
        box->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        box->oAction == MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN) {
        return 0;
    }

    struct Object *prevObject = gCurrentObject;
    gCurrentObject = box;
    box->oAction = MB64_EXCLAMATION_BOX_ACT_EXPLODE;
    const mb64_exclamation_box_content_t *content =
        mb64_current_exclamation_box_content(box->oBehParams2ndByte);
    mb64_exclamation_box_spawn_contents();
    if (content != NULL && content->do_respawn) {
        box->oAction = MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN;
        cur_obj_become_intangible();
        box->oPosY = box->oHomeY;
        box->oGraphYOffset = 0.0f;
        cur_obj_hide();
    } else {
        obj_mark_for_deletion(box);
    }
    gCurrentObject = prevObject;
    return 1;
}

void mb64_objects_set_e2e_visibility(struct Object *visibleObject) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        if (listHead->next == NULL) {
            continue;
        }
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj != visibleObject) {
                obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj != visibleObject &&
            mb64_object_is_owned_dynamic_child(obj)) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }

    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = mb64_tracked_object_at(i);
        if (obj == NULL) {
            continue;
        }
        if (mb64_object_is_hidden_secret_star_holder(obj) ||
            (obj != visibleObject && mb64_object_has_behavior_owned_visibility(obj))) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        } else if (visibleObject == NULL || obj == visibleObject) {
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        } else {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }

    if (visibleObject != NULL && visibleObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        visibleObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        visibleObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
}

static bool mb64_objects_is_visible_e2e_pokey_part(struct Object *obj, struct Object *visiblePokey) {
    if (visiblePokey == NULL || obj == NULL) {
        return false;
    }
    if (obj == visiblePokey) {
        return true;
    }
    return obj_has_behavior(obj, bhvMb64PokeyBodyPart) && obj->parentObj == visiblePokey;
}

void mb64_objects_set_e2e_pokey_visibility(struct Object *visiblePokey) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        if (listHead->next == NULL) {
            continue;
        }
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
                if (mb64_objects_is_visible_e2e_pokey_part(obj, visiblePokey)) {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                } else {
                    obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    if (visiblePokey != NULL && visiblePokey->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        visiblePokey->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
}

void mb64_objects_set_e2e_terrain_visibility(void) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        if (listHead->next == NULL) {
            continue;
        }
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                !mb64_object_is_player_object(obj)) {
                obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
            obj = (struct Object *) obj->header.next;
        }
    }
}

void mb64_objects_set_purple_switch_visual_for_e2e(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    obj_set_model(obj, MODEL_PURPLE_SWITCH);
}

void mb64_objects_restore_e2e_visibility(void) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        if (listHead->next == NULL) {
            continue;
        }
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                !mb64_object_is_player_object(obj)) {
                if (mb64_object_is_hidden_secret_star_holder(obj)) {
                    obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                } else if (mb64_object_has_behavior_owned_visibility(obj)) {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                } else {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }
    if (sMb64E2eBulletBillDisplay != NULL &&
        sMb64E2eBulletBillDisplay->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eBulletBillDisplay->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    if (sMb64E2eGreenCoinFocus != NULL &&
        sMb64E2eGreenCoinFocus->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eGreenCoinFocus->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eStaticCatalog); i++) {
        if (sMb64E2eStaticCatalog[i] != NULL &&
            sMb64E2eStaticCatalog[i]->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            sMb64E2eStaticCatalog[i]->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
        if (sMb64E2eBadgeCatalog[i] != NULL &&
            sMb64E2eBadgeCatalog[i]->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            sMb64E2eBadgeCatalog[i]->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
}

static bool mb64_e2e_catalog_contains(struct Object *candidate) {
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eStaticCatalog); i++) {
        if (sMb64E2eStaticCatalog[i] == candidate) {
            return true;
        }
    }
    return false;
}

static void mb64_objects_set_e2e_catalog_visibility(void) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
                if (mb64_e2e_catalog_contains(obj)) {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                } else {
                    obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }
}

struct Object *mb64_objects_stage_green_coin_for_e2e(f32 x, f32 y, f32 z, s16 yaw) {
    if (gMarioObject == NULL) {
        return NULL;
    }

    mb64_obj_t src = { 0 };
    src.type = MB64_OBJECT_TYPE_GREEN_COIN;
    src.x = MB64_GRID_CENTRE;
    src.y = 0;
    src.z = MB64_GRID_CENTRE;

    const struct Mb64ObjectAdapter *adapter = &sAdapters[MB64_OBJECT_TYPE_GREEN_COIN];
    u16 model = mb64_resolve_model(&src, adapter);
    if (adapter->support != MB64_OBJECT_SPAWN || model == MODEL_ERROR_MODEL ||
        adapter->behavior == NULL) {
        printf("[MB64_E2E_GREEN_COIN] stage_failed support=%d model=%u behavior=%p\n",
               adapter->support, model, (void *)adapter->behavior);
        fflush(stdout);
        return NULL;
    }

    struct Object *obj = sMb64E2eGreenCoinFocus;
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        obj = spawn_object(gMarioObject, model, adapter->behavior);
        sMb64E2eGreenCoinFocus = obj;
    }
    if (obj == NULL) {
        printf("[MB64_E2E_GREEN_COIN] spawn_failed model=%u behavior=%p\n",
               model, (void *)adapter->behavior);
        fflush(stdout);
        return NULL;
    }

    obj->oPosX = x;
    obj->oPosY = y + mb64_adapter_y_offset(adapter);
    obj->oPosZ = z;
    obj->oHomeX = obj->oPosX;
    obj->oHomeY = obj->oPosY;
    obj->oHomeZ = obj->oPosZ;
    obj->oFaceAngleYaw = yaw;
    obj->oMoveAngleYaw = yaw;
    obj->oBehParams2ndByte = src.bparam;
    obj->oBehParams = ((u32)src.bparam << 16);
    obj_scale(obj, mb64_adapter_scale(adapter));
    obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    obj->oDrawingDistance = 100000.0f;
    if ((mb64_adapter_flags(adapter) & MB64_OBJ_BILLBOARD) != 0) {
        obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
    }
    mb64_attach_native_geo(obj, &src, adapter);
    mb64_apply_green_coin_visual(obj);
    vec3f_set(obj->header.gfx.pos, obj->oPosX, obj->oPosY, obj->oPosZ);
    obj->header.gfx.angle[1] = obj->oFaceAngleYaw;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    mb64_objects_set_e2e_visibility(obj);
    printf("[MB64_E2E_GREEN_COIN] staged type=%u model=%u object=%p shared=%p model_graph=%p active=0x%x graph_flags=0x%x pos=(%.1f,%.1f,%.1f) draw_dist=%.1f\n",
           src.type, model, (void *)obj,
           (void *)obj->header.gfx.sharedChild,
           (void *)dynos_model_get_geo(model),
           obj->activeFlags,
           obj->header.gfx.node.flags,
           (double)obj->oPosX, (double)obj->oPosY, (double)obj->oPosZ,
           (double)obj->oDrawingDistance);
    fflush(stdout);
    return obj;
}

u32 mb64_objects_stage_static_catalog_for_e2e(f32 x, f32 y, f32 z, f32 spacing) {
    static const u8 sCatalogTypes[] = {
        MB64_OBJECT_TYPE_MOTOS,
        MB64_OBJECT_TYPE_REX,
        MB64_OBJECT_TYPE_PODOBOO,
        MB64_OBJECT_TYPE_CRABLET,
        MB64_OBJECT_TYPE_HAMMER_BRO,
        MB64_OBJECT_TYPE_FIRE_BRO,
        MB64_OBJECT_TYPE_CHICKEN,
        MB64_OBJECT_TYPE_PHANTASM,
        MB64_OBJECT_TYPE_BADGE,
        MB64_OBJECT_TYPE_RFBOX,
        MB64_OBJECT_TYPE_SHOWRUNNER,
        MB64_OBJECT_TYPE_CROWBAR,
        MB64_OBJECT_TYPE_MASK,
        MB64_OBJECT_TYPE_MOLEMAN,
        MB64_OBJECT_TYPE_COBIE,
        MB64_OBJECT_TYPE_GREEN_COIN,
    };
    STATIC_ASSERT(ARRAY_COUNT(sCatalogTypes) == ARRAY_COUNT(sMb64E2eStaticCatalog),
                  "MB64 E2E static catalog staging must match storage");
    if (gMarioObject == NULL) {
        return 0;
    }

    u32 staged = 0;
    for (u32 i = 0; i < ARRAY_COUNT(sCatalogTypes); i++) {
        u8 type = sCatalogTypes[i];
        const struct Mb64ObjectAdapter *adapter = &sAdapters[type];
        mb64_obj_t src = { 0 };
        src.type = type;
        src.x = MB64_GRID_CENTRE;
        src.y = 0;
        src.z = MB64_GRID_CENTRE;
        printf("[MB64_E2E_CATALOG] row_start index=%u type=%u name=%s\n",
               i, type, mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown");
        fflush(stdout);
        u16 model = mb64_resolve_model(&src, adapter);
        printf("[MB64_E2E_CATALOG] row_resolved index=%u type=%u model=%u\n", i, type, model);
        fflush(stdout);
        if (adapter->support != MB64_OBJECT_SPAWN || model == MODEL_ERROR_MODEL ||
            adapter->behavior == NULL) {
            printf("[MB64_E2E_CATALOG] skip type=%u name=%s support=%d model=%u behavior=%p\n",
                   type,
                   mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown",
                   adapter->support,
                   model,
                   (void *)adapter->behavior);
            fflush(stdout);
            continue;
        }

        struct Object *obj = sMb64E2eStaticCatalog[i];
        if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            obj = spawn_object(gMarioObject, model, adapter->behavior);
            sMb64E2eStaticCatalog[i] = obj;
        }
        printf("[MB64_E2E_CATALOG] row_spawned index=%u type=%u object=%p\n", i, type, (void *)obj);
        fflush(stdout);
        if (obj == NULL) {
            printf("[MB64_E2E_CATALOG] spawn_failed type=%u name=%s model=%u behavior=%p\n",
                   type,
                   mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown",
                   model,
                   (void *)adapter->behavior);
            fflush(stdout);
            continue;
        }

        s32 row = (s32)(i / 5);
        s32 col = (s32)(i % 5);
        f32 objX = x + ((f32)col - 2.0f) * spacing;
        f32 objY = y + (row == 1 ? 70.0f : 0.0f);
        f32 objZ = z + (f32)row * spacing * 0.95f;
        obj->oPosX = objX;
        obj->oPosY = objY + mb64_adapter_y_offset(adapter);
        obj->oPosZ = objZ;
        obj->oHomeX = obj->oPosX;
        obj->oHomeY = obj->oPosY;
        obj->oHomeZ = obj->oPosZ;
        obj->oFaceAngleYaw = 0x8000;
        obj->oMoveAngleYaw = 0x8000;
        obj->oBehParams2ndByte = src.bparam;
        obj->oBehParams = ((u32)src.bparam << 16);
        f32 scale = mb64_adapter_scale(adapter);
        if ((mb64_adapter_flags(adapter) & MB64_OBJ_MAKER_SCALE) != 0) {
            scale *= MB64_MAKER_MODEL_SCALE;
        }
        obj_scale(obj, scale);
        obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        obj->oDrawingDistance = 20000.0f;
        if ((mb64_adapter_flags(adapter) & MB64_OBJ_BILLBOARD) != 0) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
        }
        mb64_attach_native_geo(obj, &src, adapter);
        vec3f_set(obj->header.gfx.pos, obj->oPosX, obj->oPosY, obj->oPosZ);
        obj->header.gfx.angle[1] = obj->oFaceAngleYaw;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        staged++;
    }

    mb64_objects_set_e2e_catalog_visibility();
    printf("[MB64_E2E_CATALOG] staged=%u expected=%u pos=(%.1f,%.1f,%.1f) spacing=%.1f\n",
           staged, (u32)ARRAY_COUNT(sCatalogTypes), (double)x, (double)y, (double)z, (double)spacing);
    fflush(stdout);
    return staged;
}

static bool mb64_e2e_badge_catalog_contains(struct Object *candidate) {
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
        if (sMb64E2eBadgeCatalog[i] == candidate) {
            return true;
        }
    }
    return false;
}

static void mb64_objects_set_e2e_badge_catalog_visibility(void) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *)listHead->next;
        while (obj != (struct Object *)listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
                if (mb64_e2e_badge_catalog_contains(obj)) {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                } else {
                    obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                }
            }
            obj = (struct Object *)obj->header.next;
        }
    }
}

u32 mb64_objects_stage_badge_catalog_for_e2e(f32 x, f32 y, f32 z, f32 spacing) {
    const f32 catalogVisualScale = 0.5f;
    const struct Mb64ObjectAdapter *adapter = &sAdapters[MB64_OBJECT_TYPE_BADGE];
    if (gMarioObject == NULL || adapter->support != MB64_OBJECT_SPAWN ||
        adapter->behavior == NULL) {
        return 0;
    }

    mb64_obj_t src = { 0 };
    src.type = MB64_OBJECT_TYPE_BADGE;
    src.x = MB64_GRID_CENTRE;
    src.y = 0;
    src.z = MB64_GRID_CENTRE;
    const u16 model = mb64_resolve_model(&src, adapter);
    if (model == MODEL_ERROR_MODEL) {
        return 0;
    }

    u32 staged = 0;
    for (u32 badge = 0; badge < MB64_BTCM_BADGE_COUNT; badge++) {
        struct Object *obj = sMb64E2eBadgeCatalog[badge];
        if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            obj = spawn_object(gMarioObject, model, adapter->behavior);
            sMb64E2eBadgeCatalog[badge] = obj;
        }
        if (obj == NULL) {
            continue;
        }

        const s32 row = (s32)(badge / 5);
        const s32 col = (s32)(badge % 5);
        src.bparam = (u8)badge;
        const f32 horizontal = ((f32)col - 2.0f) * spacing *
            sMb64BadgeCatalogInvSqrtTwo;
        obj->oPosX = x + horizontal;
        obj->oPosY = y + (2.0f - (f32)row) * spacing + mb64_adapter_y_offset(adapter);
        obj->oPosZ = z - horizontal;
        obj->oHomeX = obj->oPosX;
        obj->oHomeY = obj->oPosY;
        obj->oHomeZ = obj->oPosZ;
        obj->oAction = MB64_BADGE_ACT_WAIT;
        /* Align the catalog with its diagonal proof camera. The billboard flag
         * below keeps every medallion face-on as the focus camera settles. */
        obj->oFaceAngleYaw = MB64_BADGE_CATALOG_FACE_CAMERA_YAW;
        obj->oMoveAngleYaw = MB64_BADGE_CATALOG_FACE_CAMERA_YAW;
        obj->oBehParams2ndByte = (u8)badge;
        obj->oBehParams = badge << 16;
        obj->oMb64AuthoredType = MB64_OBJECT_TYPE_BADGE;
        obj->oMb64AuthoredImbue = MB64_IMBUE_NONE;
        obj->oImbue = MB64_IMBUE_NONE;
        obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        obj->oDrawingDistance = 20000.0f;
        obj_scale(obj, mb64_adapter_scale(adapter) * catalogVisualScale);
        mb64_attach_native_geo(obj, &src, adapter);
        vec3f_set(obj->header.gfx.pos, obj->oPosX, obj->oPosY, obj->oPosZ);
        obj->header.gfx.angle[1] = obj->oFaceAngleYaw;
        obj_update_gfx_pos_and_angle(obj);
        obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        staged++;
    }
    mb64_objects_set_e2e_badge_catalog_visibility();
    return staged;
}

u32 mb64_objects_badge_catalog_drawable_count(void) {
    u32 drawable = 0;
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
        const struct Object *obj = sMb64E2eBadgeCatalog[i];
        drawable += obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->header.gfx.sharedChild != NULL &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    }
    return drawable;
}

void mb64_objects_hold_badge_catalog_for_e2e(void) {
    const f32 catalogVisualScale = 0.5f;
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBadgeCatalog); i++) {
        struct Object *obj = sMb64E2eBadgeCatalog[i];
        if (obj == NULL) {
            continue;
        }
        obj->activeFlags |= ACTIVE_FLAG_ACTIVE;
        obj->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        obj->oDrawingDistance = 20000.0f;
        /* Equipped badges normally enter the native collect/shrink action.
         * Freeze only these E2E receipt objects at their authored wait pose;
         * the ordinary level badges continue using the gameplay behavior. */
        obj->oAction = MB64_BADGE_ACT_WAIT;
        obj->oHomeY = obj->oPosY;
        obj->oAngleVelYaw = 0;
        obj->oFaceAngleYaw = MB64_BADGE_CATALOG_FACE_CAMERA_YAW;
        obj->oMoveAngleYaw = MB64_BADGE_CATALOG_FACE_CAMERA_YAW;
        obj_scale(obj, mb64_adapter_scale(&sAdapters[MB64_OBJECT_TYPE_BADGE]) *
            catalogVisualScale);
        obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_update_gfx_pos_and_angle(obj);
    }
    mb64_objects_set_e2e_badge_catalog_visibility();
}

static bool mb64_e2e_compare_contains(struct Object *candidate) {
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eBulletBillCompare); i++) {
        if (sMb64E2eBulletBillCompare[i] == candidate) {
            return true;
        }
    }
    return false;
}

static void mb64_objects_set_e2e_compare_visibility(void) {
    for (s32 list = 0; list < NUM_OBJ_LISTS; list++) {
        struct ObjectNode *listHead = &gObjectLists[list];
        struct Object *obj = (struct Object *) listHead->next;
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
                if (mb64_e2e_compare_contains(obj)) {
                    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                } else {
                    obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
                }
            }
            obj = (struct Object *) obj->header.next;
        }
    }
}

static struct Object *mb64_e2e_spawn_compare_object(u32 index, u16 model, const BehaviorScript *behavior) {
    if (index >= ARRAY_COUNT(sMb64E2eBulletBillCompare) || gMarioObject == NULL) {
        return NULL;
    }
    struct Object *obj = sMb64E2eBulletBillCompare[index];
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        obj = spawn_object(gMarioObject, model, behavior);
        sMb64E2eBulletBillCompare[index] = obj;
    }
    return obj;
}

static void mb64_e2e_place_compare_object(struct Object *obj, f32 x, f32 y, f32 z, s16 yaw, f32 scale) {
    if (obj == NULL) {
        return;
    }
    obj->oPosX = x;
    obj->oPosY = y;
    obj->oPosZ = z;
    obj->oHomeX = x;
    obj->oHomeY = y;
    obj->oHomeZ = z;
    obj->oMoveAngleYaw = yaw;
    obj->oFaceAngleYaw = yaw;
    obj->oFaceAnglePitch = mb64_e2e_env_s16("MB64_E2E_BULLET_PITCH", 0);
    obj->oFaceAngleRoll = mb64_e2e_env_s16("MB64_E2E_BULLET_ROLL", 0);
    obj->oBulletBillInitialMoveYaw = yaw;
    obj->oAction = mb64_e2e_env_s16("MB64_E2E_BULLET_ACTION", MB64_BULLET_BILL_ACT_FIRE);
    obj->oTimer = mb64_e2e_env_s16("MB64_E2E_BULLET_TIMER", 80);
    obj->oForwardVel = mb64_e2e_env_f32("MB64_E2E_BULLET_SPEED", 0.0f);
    obj->oMoveFlags = 0;
    obj->oIntangibleTimer = -1;
    obj_scale(obj, scale);
    vec3f_set(obj->header.gfx.pos, x, y, z);
    obj->header.gfx.angle[0] = obj->oFaceAnglePitch;
    obj->header.gfx.angle[1] = yaw;
    obj->header.gfx.angle[2] = obj->oFaceAngleRoll;
    obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_e2e_apply_bullet_visual(struct Object *obj, const char *mode) {
    if (obj == NULL) {
        return;
    }
    obj_set_model(obj, mb64_bullet_bill_model_for_mode(mode));
}

struct Object *mb64_objects_stage_bullet_bill_comparison_for_e2e(f32 x, f32 y, f32 z, s16 yaw) {
    yaw = mb64_e2e_bullet_yaw(yaw);
    x += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_X", 0.0f);
    y += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_Y", 0.0f);
    z += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_Z", 0.0f);

    const char *mb64Mode = mb64_e2e_env("MB64_E2E_COMPARE_MB64_MODE");
    const char *coopMode = mb64_e2e_env("MB64_E2E_COMPARE_COOP_MODE");
    const char *behaviorMode = mb64_e2e_env("MB64_E2E_COMPARE_BEHAVIOR");
    const BehaviorScript *behavior = mb64_bullet_bill_behavior_for_mode(behaviorMode);
    f32 spacing = mb64_e2e_env_f32("MB64_E2E_COMPARE_SPACING", 700.0f);
    f32 scale = mb64_e2e_env_f32("MB64_E2E_BULLET_SCALE", 0.4f);

    struct Object *mb64Bullet = mb64_e2e_spawn_compare_object(0, mb64_bullet_bill_model_for_mode(mb64Mode), behavior);
    struct Object *coopBullet = mb64_e2e_spawn_compare_object(1, mb64_bullet_bill_model_for_mode(coopMode), behavior);
    struct Object *mb64Marker = mb64_e2e_spawn_compare_object(2, MODEL_GOOMBA, bhvStaticObject);
    struct Object *coopMarker = mb64_e2e_spawn_compare_object(3, MODEL_GOOMBA, bhvStaticObject);

    mb64_e2e_apply_bullet_visual(mb64Bullet, mb64Mode);
    mb64_e2e_apply_bullet_visual(coopBullet, coopMode);
    obj_set_model(mb64Marker, MODEL_GOOMBA);
    obj_set_model(coopMarker, MODEL_GOOMBA);

    mb64_e2e_place_compare_object(mb64Bullet, x - spacing * 0.5f, y, z, yaw, scale);
    mb64_e2e_place_compare_object(coopBullet, x + spacing * 0.5f, y, z, yaw, scale);
    mb64_e2e_place_compare_object(mb64Marker, x - spacing * 0.5f, y + 260.0f, z + 260.0f, yaw, 4.0f);
    mb64_e2e_place_compare_object(coopMarker, x + spacing * 0.5f, y + 260.0f, z + 260.0f, yaw, 4.0f);
    mb64_objects_set_e2e_compare_visibility();

    if (mb64_e2e_debug_bullet()) {
        printf("[MB64_BULLET_COMPARE] mb64_mode=%s coop_mode=%s behavior=%s mb64_shared=%p coop_shared=%p pos=(%.1f,%.1f,%.1f)\n",
               mb64Mode != NULL ? mb64Mode : "geo",
               coopMode != NULL ? coopMode : "raw",
               behaviorMode != NULL ? behaviorMode : "static",
               mb64Bullet != NULL ? (void *)mb64Bullet->header.gfx.sharedChild : NULL,
               coopBullet != NULL ? (void *)coopBullet->header.gfx.sharedChild : NULL,
               (double)x, (double)y, (double)z);
    }
    return mb64Bullet;
}

struct Object *mb64_objects_stage_bullet_bill_for_e2e(f32 x, f32 y, f32 z, s16 yaw) {
    yaw = mb64_e2e_bullet_yaw(yaw);
    x += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_X", 0.0f);
    y += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_Y", 0.0f);
    z += mb64_e2e_env_f32("MB64_E2E_BULLET_OFFSET_Z", 0.0f);
    if (gMarioObject == NULL) { return NULL; }
    if (sMb64E2eBulletBillDisplay == NULL ||
        sMb64E2eBulletBillDisplay->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        const BehaviorScript *behavior = mb64_bullet_bill_behavior_for_mode(mb64_e2e_env("MB64_E2E_BULLET_BEHAVIOR"));
        sMb64E2eBulletBillDisplay = spawn_object(gMarioObject, mb64_e2e_bullet_model(), behavior);
        if (sMb64E2eBulletBillDisplay == NULL) { return NULL; }
        sMb64E2eBulletBillDisplay->parentObj = sMb64E2eBulletBillDisplay;
        sMb64E2eBulletBillDisplay->coopFlags = COOP_OBJ_FLAG_LUA | COOP_OBJ_FLAG_NON_SYNC | (sMb64E2eBulletBillDisplay->coopFlags & COOP_OBJ_FLAG_INITIALIZED);
    }
    struct Object *bullet = sMb64E2eBulletBillDisplay;
    const char *visualMode = mb64_e2e_env("MB64_E2E_BULLET_MODEL");

    struct ObjectNode *listHead = mb64_objects_list_for_behavior(bhvMb64BulletBill);
    struct Object *obj = listHead != NULL ? (struct Object *) listHead->next : NULL;
    if (obj != NULL) {
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, bhvMb64BulletBill) && obj != bullet) {
                obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    listHead = mb64_objects_list_for_behavior(bhvMb64BulletBillCannon);
    obj = listHead != NULL ? (struct Object *) listHead->next : NULL;
    if (obj != NULL) {
        while (obj != (struct Object *) listHead) {
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, bhvMb64BulletBillCannon)) {
                obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
            obj = (struct Object *) obj->header.next;
        }
    }

    mb64_objects_set_e2e_visibility(bullet);
    if (bullet->header.gfx.sharedChild == NULL || visualMode != NULL) {
        obj_set_model(bullet, mb64_e2e_bullet_model());
    }
    obj_scale(bullet, mb64_e2e_env_f32("MB64_E2E_BULLET_SCALE", 0.4f));
    bullet->oPosX = x;
    bullet->oPosY = y;
    bullet->oPosZ = z;
    bullet->oHomeX = x;
    bullet->oHomeY = y;
    bullet->oHomeZ = z;
    bullet->oMoveAngleYaw = yaw;
    bullet->oFaceAngleYaw = yaw;
    bullet->oFaceAnglePitch = mb64_e2e_env_s16("MB64_E2E_BULLET_PITCH", 0);
    bullet->oFaceAngleRoll = mb64_e2e_env_s16("MB64_E2E_BULLET_ROLL", 0);
    bullet->oBulletBillInitialMoveYaw = yaw;
    bullet->oAction = MB64_BULLET_BILL_ACT_FIRE;
    bullet->oTimer = 45;
    bullet->oForwardVel = 0.0f;
    bullet->oMoveFlags = 0;
    bullet->oIntangibleTimer = -1;
    vec3f_set(bullet->header.gfx.pos, x, y, z);
    bullet->header.gfx.angle[0] = bullet->oFaceAnglePitch;
    bullet->header.gfx.angle[1] = yaw;
    bullet->header.gfx.angle[2] = bullet->oFaceAngleRoll;
    bullet->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    if (mb64_e2e_debug_bullet() && (gGlobalTimer % 30) == 0) {
        printf("[MB64_BULLET_E2E] stock-stage model=%d shared=%p pos=(%.1f,%.1f,%.1f) gfx=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f) action=%d timer=%d flags=0x%x\n",
               mb64_e2e_bullet_model(),
               (void *)bullet->header.gfx.sharedChild,
               (double)bullet->oPosX, (double)bullet->oPosY, (double)bullet->oPosZ,
               (double)bullet->header.gfx.pos[0], (double)bullet->header.gfx.pos[1], (double)bullet->header.gfx.pos[2],
               (double)bullet->header.gfx.scale[0], (double)bullet->header.gfx.scale[1], (double)bullet->header.gfx.scale[2],
               bullet->oAction, bullet->oTimer, bullet->header.gfx.node.flags);
    }
    return bullet;
}

static bool mb64_spawn_hidden_star_trigger_proxy(const mb64_obj_t *src, u32 authoredIndex,
                                                struct Object *owner,
                                                u32 *failed, u32 *dropped,
                                                u32 *syncCandidates, u32 *syncInitialized) {
    if (sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
        if (dropped != NULL) {
            (*dropped)++;
        }
        printf("[MB64_OBJECTS] drop_limit synthesized_hidden_star_trigger grid=(%u,%u,%u)\n",
               src->x, src->y, src->z);
        return false;
    }

    struct Object *trigger = spawn_object(gMarioObject, MODEL_NONE, bhvHiddenStarTrigger);
    if (trigger == NULL) {
        if (failed != NULL) {
            (*failed)++;
        }
        printf("[MB64_OBJECTS] spawn_failed synthesized_hidden_star_trigger grid=(%u,%u,%u)\n",
               src->x, src->y, src->z);
        return false;
    }

    trigger->oPosX = mb64_object_x(src->x);
    trigger->oPosY = mb64_object_y(src->y, MB64_Y_OFFSET_HALF_TILE);
    trigger->oPosZ = mb64_object_z(src->z);
    trigger->oHomeX = trigger->oPosX;
    trigger->oHomeY = trigger->oPosY;
    trigger->oHomeZ = trigger->oPosZ;
    trigger->oFaceAngleYaw = (s16)(src->rot * 0x4000);
    trigger->oMoveAngleYaw = trigger->oFaceAngleYaw;
    trigger->oBehParams2ndByte = src->bparam;
    trigger->oBehParams = ((u32)src->bparam << 16);
    trigger->oMb64AuthoredType = src->type;
    trigger->oMb64AuthoredImbue = src->imbue;
    trigger->oImbue = src->imbue;
    if (owner != NULL) {
        trigger->parentObj = owner;
    }
    mb64_init_authored_object_sync(trigger, authoredIndex, syncCandidates, syncInitialized);
    mb64_track_spawned_object(trigger, E_MODEL_NONE, bhvHiddenStarTrigger, src->type);
    printf("[MB64_OBJECTS] synthesized_hidden_star_trigger grid=(%u,%u,%u) owner=%p locked=%d pos=(%.1f,%.1f,%.1f)\n",
           src->x, src->y, src->z,
           (void *)owner,
           owner != NULL ? 1 : 0,
           (double)trigger->oPosX, (double)trigger->oPosY, (double)trigger->oPosZ);
    return true;
}

void mb64_objects_spawn(const mb64_level_t *lvl) {
    u32 unsupported[MB64_OBJECT_TYPE_COUNT] = { 0 };
    u32 unsupportedCount = 0;
    u32 skipped = 0;
    u32 dropped = 0;
    u32 failed = 0;
    u8 redCoinCount = 0;
    u8 secretCount = 0;
    bool hasTrigger = false;
    bool hasTriggerStar = false;
    u32 syncCandidates = 0;
    u32 syncInitialized = 0;

    mb64_objects_free();
    sMb64BowlingBallsRetiredTotal = 0;
    sMb64BowlingBallsRetiredPathEnd = 0;
    sMb64BowlingBallsRetiredWall = 0;
    sMb64BowlingBallsPeakLive = 0;
    u32 vanillaRemoved = mb64_objects_unload_vanilla_level_objects();
    mb64_network_begin_initial_objects();
    mb64_objects_reset_conveyor_texscroll_diagnostics();
    mb64_validate_expected_object_assets();
    mb64_prepare_trajectories(lvl);
    sLastSpawnDiagnostics = (struct Mb64ObjectSpawnDiagnostics) { 0 };
    sMb64ExclamationBoxGame = lvl != NULL ? lvl->header.game : MB64_GAME_VANILLA;

    if (lvl == NULL || gMarioObject == NULL) {
        if (gCurrentArea != NULL) {
            gCurrentArea->numRedCoins = 0;
        }
        if (lvl != NULL) {
            sLastSpawnDiagnostics.totalAuthoredObjectCount = lvl->header.object_count;
        }
        mb64_network_end_initial_objects();
        return;
    }

    const u32 authoredRedCoins = mb64_level_red_coin_count(lvl);
    redCoinCount = authoredRedCoins > UINT8_MAX ? UINT8_MAX : (u8)authoredRedCoins;
    if (lvl->objects != NULL) {
        for (u32 i = 0; i < lvl->header.object_count; i++) {
            const mb64_obj_t *src = &lvl->objects[i];
            if (mb64_object_is_star_trigger_source(src)) {
                hasTrigger = true;
                if (secretCount < 255) {
                    secretCount++;
                }
            } else if (src->type == MB64_OBJECT_TYPE_TRIGGER_STAR) {
                hasTriggerStar = true;
            }
        }
    }
    if (gCurrentArea != NULL) {
        gCurrentArea->numRedCoins = redCoinCount;
        gCurrentArea->numSecrets = hasTrigger && hasTriggerStar ? secretCount : 0;
    }

    u8 playStarIndex = 0;
    for (u32 i = 0; lvl->objects != NULL && i < lvl->header.object_count; i++) {
        const mb64_obj_t *src = &lvl->objects[i];
        if (src->type >= MB64_OBJECT_TYPE_COUNT) {
            unsupportedCount++;
            mb64_log_object_binding(src, NULL, "invalid_type", MODEL_ERROR_MODEL, NULL);
            printf("[MB64_OBJECTS] invalid object type=%u grid=(%u,%u,%u)\n",
                   src->type, src->x, src->y, src->z);
            continue;
        }
        const struct Mb64ObjectAdapter *adapter = &sAdapters[src->type];
        const char *name = mb64_adapter_name(adapter) != NULL ? mb64_adapter_name(adapter) : "unknown";

        if (src->type == MB64_OBJECT_TYPE_COIN_FORMATION) {
            mb64_log_object_binding(src, adapter, "expand_coin_formation", MODEL_NONE, NULL);
            mb64_expand_coin_formation(src, &failed, &dropped);
            continue;
        }
        if (adapter->support == MB64_OBJECT_SKIP) {
            mb64_log_object_binding(src, adapter, "skip", MODEL_NONE, NULL);
            skipped++;
            continue;
        }
        if ((src->type == MB64_OBJECT_TYPE_TRIGGER && !hasTriggerStar) ||
            (src->type == MB64_OBJECT_TYPE_TRIGGER_STAR && !hasTrigger)) {
            mb64_log_object_binding(src, adapter, "skip_unpaired_trigger", MODEL_NONE, NULL);
            printf("[MB64_OBJECTS] skipped_unpaired_trigger type=%u name=%s grid=(%u,%u,%u)\n",
                   src->type, name, src->x, src->y, src->z);
            skipped++;
            continue;
        }
        if (adapter->support != MB64_OBJECT_SPAWN || adapter->behavior == NULL) {
            mb64_log_object_binding(src, adapter, "unsupported", MODEL_NONE, NULL);
            unsupported[src->type]++;
            unsupportedCount++;
            continue;
        }
        if (!mb64_prepare_child_models_for_type(src->type)) {
            mb64_log_object_binding(src, adapter, "child_model_unavailable", MODEL_NONE, NULL);
            printf("[MB64_OBJECTS] child_model_unavailable type=%u name=%s grid=(%u,%u,%u)\n",
                   src->type, name, src->x, src->y, src->z);
            failed++;
            continue;
        }
        if (sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
            mb64_log_object_binding(src, adapter, "drop_limit", MODEL_NONE, NULL);
            dropped++;
            continue;
        }

        s32 dialogId = DIALOG_NONE;
        if (mb64_object_type_uses_dialog_selector(src->type)) {
            dialogId = mb64_objects_dialog_id(src->bparam);
            if (dialogId == DIALOG_NONE) {
                mb64_log_object_binding(src, adapter, "unsupported_dialog", MODEL_NONE, NULL);
                printf("[MB64_OBJECTS] unsupported dialog selector=%u type=%u name=%s grid=(%u,%u,%u)\n",
                       src->bparam, src->type, name, src->x, src->y, src->z);
                unsupported[src->type]++;
                unsupportedCount++;
                continue;
            }
        }

        u16 model = mb64_resolve_model(src, adapter);
        if (model == MODEL_ERROR_MODEL) {
            mb64_log_object_binding(src, adapter, "error_model", model, NULL);
            printf("[MB64_OBJECTS] error_model type=%u name=%s ext_model=%d grid=(%u,%u,%u)\n",
                   src->type, name, adapter->model, src->x, src->y, src->z);
            failed++;
            continue;
        }
        struct Object *obj = spawn_object(gMarioObject, model, adapter->behavior);
        if (obj == NULL) {
            mb64_log_object_binding(src, adapter, "spawn_failed", model, NULL);
            failed++;
            continue;
        }

        obj->oPosX = mb64_object_x(src->x);
        obj->oPosY = mb64_object_y(src->y, mb64_adapter_y_offset(adapter));
        obj->oPosZ = mb64_object_z(src->z);
        obj->oHomeX = obj->oPosX;
        obj->oHomeY = obj->oPosY;
        obj->oHomeZ = obj->oPosZ;
        obj->oFaceAngleYaw = (s16)(src->rot * 0x4000);
        obj->oMoveAngleYaw = (s16)(src->rot * 0x4000);
        obj->oBehParams2ndByte = src->bparam;
        if (mb64_object_type_uses_dialog_selector(src->type)) {
            obj->oBehParams2ndByte = dialogId;
        }
        if (mb64_object_type_is_goomba_variant(src->type)) {
            obj->oBehParams2ndByte = mb64_goomba_size_param_for_type(src->type);
        }
        if (mb64_object_type_is_koopa_variant(src->type)) {
            obj->oBehParams2ndByte = mb64_koopa_behavior_param_for_type(src->type, src->bparam);
        }
        const bool countsAsStar = mb64_object_counts_as_star(src);
        const bool hasMb64StarIndex = countsAsStar && playStarIndex < 63;
        const u8 starIndex = playStarIndex;
        if (hasMb64StarIndex) {
            playStarIndex++;
        }
        obj->oBehParams = hasMb64StarIndex
            ? (((u32)starIndex << 24) | ((u32)obj->oBehParams2ndByte << 16))
            : ((u32)obj->oBehParams2ndByte << 16);
        if (mb64_object_type_uses_hidden_star_dedup(src->type)) {
            obj->oBehParams = mb64_hidden_star_beh_params(src, i, hasMb64StarIndex ? starIndex : 0);
        }
        if (!countsAsStar && mb64_object_type_is_goomba_variant(src->type)) {
            obj->oBehParams = ((u32)obj->oBehParams2ndByte << 16);
        }
        if (!countsAsStar && mb64_object_type_is_koopa_variant(src->type)) {
            obj->oBehParams = ((u32)obj->oBehParams2ndByte << 16);
        }
        f32 scale = mb64_adapter_scale(adapter);
        if ((mb64_adapter_flags(adapter) & MB64_OBJ_MAKER_SCALE) != 0) {
            scale *= MB64_MAKER_MODEL_SCALE;
        }
        obj_scale(obj, scale);
        if (src->type == MB64_OBJECT_TYPE_BULLET_BILL) {
            mb64_apply_bullet_bill_cannon_collision_semantics(obj);
            mb64_spawn_bullet_bill_child(obj);
        }
        if (src->type == MB64_OBJECT_TYPE_BUTTON || src->type == MB64_OBJECT_TYPE_ON_OFF_BLOCK) {
            obj->oAnimState = src->bparam;
        }
        if (src->type == MB64_OBJECT_TYPE_TOAD) {
            obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            obj->oDrawingDistance = 20000.0f;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        if (src->type == MB64_OBJECT_TYPE_PLATFORM_TRACK || src->type == MB64_OBJECT_TYPE_PLATFORM_LOOPING) {
            mb64_init_platform_trajectory(obj, src);
        }
        mb64_attach_native_geo(obj, src, adapter);
        if (src->type == MB64_OBJECT_TYPE_BLUE_COIN) {
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        mb64_apply_authored_coin_visual(obj, adapter);

        if ((mb64_adapter_flags(adapter) & MB64_OBJ_BILLBOARD) != 0) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
        }
        if (src->type == MB64_OBJECT_TYPE_TRIGGER_STAR) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }

        obj->oMb64AuthoredType = src->type;
        obj->oMb64AuthoredImbue = src->imbue;
        obj->oImbue = src->imbue;
        mb64_apply_bully_variant_semantics(obj, src->type);
        mb64_init_authored_object_sync(obj, i, &syncCandidates, &syncInitialized);
        mb64_track_spawned_object(obj, mb64_coin_visual_model_for_type(src->type), adapter->behavior, src->type);
        if (hasTrigger && hasTriggerStar && mb64_object_is_star_trigger_source(src)) {
            struct Object *triggerOwner = src->type == MB64_OBJECT_TYPE_TRIGGER ? NULL : obj;
            (void)mb64_spawn_hidden_star_trigger_proxy(src, lvl->header.object_count + i, triggerOwner,
                                                       &failed, &dropped,
                                                       &syncCandidates, &syncInitialized);
        }
        mb64_log_object_binding(src, adapter, "spawned", model, obj);
    }

    mb64_spawn_pole_tile_stacks(lvl, &failed, &dropped);
    mb64_network_end_initial_objects();

    u32 missingRemovedApplied = mb64_objects_apply_missing_removed_sync_ids();
    vanillaRemoved += mb64_objects_unload_vanilla_level_objects();
    sLastSpawnDiagnostics.spawnedObjectCount = sSpawnedObjectCount;
    sLastSpawnDiagnostics.unsupportedObjectCount = unsupportedCount;
    sLastSpawnDiagnostics.skippedObjectCount = skipped;
    sLastSpawnDiagnostics.failedObjectCount = failed;
    sLastSpawnDiagnostics.droppedObjectCount = dropped;
    sLastSpawnDiagnostics.totalAuthoredObjectCount = lvl->header.object_count;
    sLastSpawnDiagnostics.vanillaRemovedObjectCount = vanillaRemoved;
    sLastSpawnDiagnostics.vanillaRemainingObjectCount = mb64_objects_count_vanilla_level_objects();
    sLastSpawnDiagnostics.missingRemovedSyncIdsBuffered = sMb64MissingRemovedSyncIdsBuffered;
    sLastSpawnDiagnostics.missingRemovedSyncIdsPending = sMb64MissingRemovedSyncIdCount;
    sLastSpawnDiagnostics.missingRemovedSyncIdsApplied = sMb64MissingRemovedSyncIdsApplied;
    sLastSpawnDiagnostics.missingRemovedSyncRedCoinsCollected = sMb64MissingRemovedSyncRedCoinsCollected;

    printf("[MB64_OBJECTS] spawned=%u unsupported=%u skipped=%u failed=%u dropped=%u vanilla_removed=%u vanilla_remaining=%u total=%u red_coins=%u sync=%u/%u deterministic_base=%u missing_removed_applied=%u\n",
           sSpawnedObjectCount, unsupportedCount, skipped, failed, dropped,
           vanillaRemoved, sLastSpawnDiagnostics.vanillaRemainingObjectCount,
           lvl->header.object_count, redCoinCount, syncInitialized, syncCandidates,
           MB64_NETWORK_INITIAL_SYNC_ID_BASE, missingRemovedApplied);
    for (u32 type = 0; type < MB64_OBJECT_TYPE_COUNT; type++) {
        if (unsupported[type] != 0) {
            const char *name = mb64_adapter_name(&sAdapters[type]) != NULL ? mb64_adapter_name(&sAdapters[type]) : "unknown";
            printf("[MB64_OBJECTS] unsupported type=%u name=%s count=%u\n", type, name, unsupported[type]);
        }
    }
}
