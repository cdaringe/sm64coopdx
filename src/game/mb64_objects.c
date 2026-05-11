/**
 * mb64_objects.c - MB64 object adapter for sm64coopdx.
 *
 * MB64 and sm64coopdx both descend from SM64 object concepts, but MB64 adds
 * maker-only behavior/model IDs and its object table is not ABI-compatible
 * with coopdx. Keep this as an explicit adapter: supported vanilla-equivalent
 * objects spawn, unsupported MB64-only objects are counted and logged.
 */

#include <stdio.h>

#include "sm64.h"
#include "types.h"
#include "behavior_data.h"
#include "model_ids.h"
#include "object_constants.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "spawn_object.h"
#include "engine/graph_node.h"
#include "pc/lua/utils/smlua_model_utils.h"

#include "mb64_objects.h"

#define MB64_TILE_SCALE       150.0f
#define MB64_GRID_CENTRE       32
#define MB64_OBJECT_LIMIT    1024
#define MB64_OBJECT_TYPE_MAX  256

#define MB64_Y_OFFSET_NONE       0.0f
#define MB64_Y_OFFSET_HALF_TILE (MB64_TILE_SCALE * 0.5f)
#define MB64_Y_OFFSET_TILE       MB64_TILE_SCALE
#define MB64_Y_OFFSET_90        ((90.0f / 256.0f) * MB64_TILE_SCALE)

#define MB64_OBJ_BILLBOARD (1u << 0)

enum Mb64ModelSource {
    MB64_MODEL_EXTENDED,
    MB64_MODEL_LEVEL_SCRIPT,
};

enum Mb64ObjectType {
    OBJECT_TYPE_STAR = 2,
    OBJECT_TYPE_RED_COIN_STAR = 3,
    OBJECT_TYPE_GOOMBA = 4,
    OBJECT_TYPE_BIG_GOOMBA = 5,
    OBJECT_TYPE_TINY_GOOMBA = 6,
    OBJECT_TYPE_PIRANHA_PLANT = 7,
    OBJECT_TYPE_BIG_PIRANHA_PLANT = 8,
    OBJECT_TYPE_TINY_PIRANHA_PLANT = 9,
    OBJECT_TYPE_KOOPA = 10,
    OBJECT_TYPE_COIN = 11,
    OBJECT_TYPE_RED_COIN = 13,
    OBJECT_TYPE_BLUE_COIN = 14,
    OBJECT_TYPE_BLUE_COIN_SWITCH = 15,
    OBJECT_TYPE_BOBOMB = 17,
    OBJECT_TYPE_CHUCKYA = 18,
    OBJECT_TYPE_BULLY = 19,
    OBJECT_TYPE_CHILL_BULLY = 20,
    OBJECT_TYPE_BULLET_BILL = 21,
    OBJECT_TYPE_HEAVE_HO = 22,
    OBJECT_TYPE_TREE = 24,
    OBJECT_TYPE_EXCL_BOX = 25,
    OBJECT_TYPE_WARP_PIPE = 34,
    OBJECT_TYPE_BIG_BULLY = 39,
    OBJECT_TYPE_BIG_CHILL_BULLY = 40,
    OBJECT_TYPE_BOWLING_BALL = 43,
    OBJECT_TYPE_KOOPA_THE_QUICK = 44,
    OBJECT_TYPE_PURPLE_SWITCH = 45,
    OBJECT_TYPE_RECOVERY_HEART = 47,
    OBJECT_TYPE_THWOMP = 49,
    OBJECT_TYPE_WHOMP = 50,
    OBJECT_TYPE_LAKITU = 52,
    OBJECT_TYPE_FLY_GUY = 55,
    OBJECT_TYPE_SNUFIT = 56,
    OBJECT_TYPE_AMP = 57,
    OBJECT_TYPE_BOO = 58,
    OBJECT_TYPE_SCUTTLEBUG = 60,
    OBJECT_TYPE_RED_FLAME = 62,
    OBJECT_TYPE_BLUE_FLAME = 63,
    OBJECT_TYPE_MR_BLIZZARD = 67,
    OBJECT_TYPE_MONEYBAG = 68,
    OBJECT_TYPE_SKEETER = 69,
    OBJECT_TYPE_POKEY = 70,
    OBJECT_TYPE_BBOX_SMALL = 71,
    OBJECT_TYPE_BBOX_NORMAL = 72,
    OBJECT_TYPE_RFBOX = 74,
    OBJECT_TYPE_TOAD = 79,
    OBJECT_TYPE_TUXIE = 80,
    OBJECT_TYPE_UKIKI = 81,
    OBJECT_TYPE_TRIGGER_STAR = 87,
};

struct Mb64ObjectAdapter {
    const char *name;
    s32 model;
    enum Mb64ModelSource modelSource;
    const BehaviorScript *behavior;
    f32 yOffset;
    f32 scale;
    u32 flags;
};

#define MB64_EXT_MODEL(name, model, behavior, yOffset, scale, flags) \
    { name, model, MB64_MODEL_EXTENDED, behavior, yOffset, scale, flags }

#define MB64_LEVEL_MODEL(name, model, behavior, yOffset, scale, flags) \
    { name, model, MB64_MODEL_LEVEL_SCRIPT, behavior, yOffset, scale, flags }

static struct Object *sSpawnedObjects[MB64_OBJECT_LIMIT];
static u32 sSpawnedObjectCount = 0;

static const struct Mb64ObjectAdapter sAdapters[MB64_OBJECT_TYPE_MAX] = {
    [OBJECT_TYPE_STAR] = MB64_EXT_MODEL("star", E_MODEL_STAR, bhvStar, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_RED_COIN_STAR] = MB64_EXT_MODEL("red_coin_star", E_MODEL_TRANSPARENT_STAR, bhvHiddenRedCoinStar, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_GOOMBA] = MB64_EXT_MODEL("goomba", E_MODEL_GOOMBA, bhvGoomba, MB64_Y_OFFSET_NONE, 1.5f, 0),
    [OBJECT_TYPE_BIG_GOOMBA] = MB64_EXT_MODEL("big_goomba", E_MODEL_GOOMBA, bhvGoomba, MB64_Y_OFFSET_NONE, 3.5f, 0),
    [OBJECT_TYPE_TINY_GOOMBA] = MB64_EXT_MODEL("tiny_goomba", E_MODEL_GOOMBA, bhvGoomba, MB64_Y_OFFSET_NONE, 0.5f, 0),
    [OBJECT_TYPE_PIRANHA_PLANT] = MB64_EXT_MODEL("piranha_plant", E_MODEL_PIRANHA_PLANT, bhvPiranhaPlant, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_BIG_PIRANHA_PLANT] = MB64_EXT_MODEL("big_piranha_plant", E_MODEL_PIRANHA_PLANT, bhvPiranhaPlant, MB64_Y_OFFSET_NONE, 2.0f, 0),
    [OBJECT_TYPE_TINY_PIRANHA_PLANT] = MB64_EXT_MODEL("tiny_piranha_plant", E_MODEL_PIRANHA_PLANT, bhvPiranhaPlant, MB64_Y_OFFSET_NONE, 0.5f, 0),
    [OBJECT_TYPE_KOOPA] = MB64_EXT_MODEL("koopa", E_MODEL_KOOPA_WITH_SHELL, bhvKoopa, MB64_Y_OFFSET_NONE, 1.5f, 0),
    [OBJECT_TYPE_COIN] = MB64_EXT_MODEL("coin", E_MODEL_YELLOW_COIN, bhvYellowCoin, MB64_Y_OFFSET_NONE, 1.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_RED_COIN] = MB64_EXT_MODEL("red_coin", E_MODEL_RED_COIN, bhvRedCoin, MB64_Y_OFFSET_NONE, 1.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_BLUE_COIN] = MB64_EXT_MODEL("blue_coin", E_MODEL_BLUE_COIN, bhvHiddenBlueCoin, MB64_Y_OFFSET_NONE, 1.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_BLUE_COIN_SWITCH] = MB64_EXT_MODEL("blue_coin_switch", E_MODEL_BLUE_COIN_SWITCH, bhvBlueCoinSwitch, MB64_Y_OFFSET_NONE, 3.0f, 0),
    [OBJECT_TYPE_BOBOMB] = MB64_EXT_MODEL("bobomb", E_MODEL_BLACK_BOBOMB, bhvBobomb, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_CHUCKYA] = MB64_EXT_MODEL("chuckya", E_MODEL_CHUCKYA, bhvChuckya, MB64_Y_OFFSET_NONE, 2.0f, 0),
    [OBJECT_TYPE_BULLY] = MB64_LEVEL_MODEL("bully", MODEL_BULLY, bhvSmallBully, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_CHILL_BULLY] = MB64_LEVEL_MODEL("chill_bully", MODEL_CHILL_BULLY, bhvSmallBully, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_BULLET_BILL] = MB64_EXT_MODEL("bullet_bill_cannon", E_MODEL_BULLET_BILL, bhvBulletBillCannon, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_HEAVE_HO] = MB64_EXT_MODEL("heave_ho", E_MODEL_HEAVE_HO, bhvHeaveHo, MB64_Y_OFFSET_NONE, 2.0f, 0),
    [OBJECT_TYPE_TREE] = MB64_EXT_MODEL("tree", E_MODEL_PALM_TREE, bhvTree, MB64_Y_OFFSET_NONE, 1.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_EXCL_BOX] = MB64_EXT_MODEL("exclamation_box", E_MODEL_EXCLAMATION_BOX, bhvExclamationBox, MB64_Y_OFFSET_HALF_TILE, 2.0f, 0),
    [OBJECT_TYPE_WARP_PIPE] = MB64_EXT_MODEL("warp_pipe", E_MODEL_ERROR_MODEL, bhvStaticObject, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_BIG_BULLY] = MB64_LEVEL_MODEL("big_bully", MODEL_BULLY, bhvBigBully, MB64_Y_OFFSET_NONE, 2.0f, 0),
    [OBJECT_TYPE_BIG_CHILL_BULLY] = MB64_LEVEL_MODEL("big_chill_bully", MODEL_CHILL_BULLY, bhvBigBully, MB64_Y_OFFSET_NONE, 2.0f, 0),
    [OBJECT_TYPE_BOWLING_BALL] = MB64_EXT_MODEL("bowling_ball", E_MODEL_BOWLING_BALL, bhvBowlingBall, MB64_Y_OFFSET_HALF_TILE, 1.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_KOOPA_THE_QUICK] = MB64_EXT_MODEL("koopa_the_quick", E_MODEL_KOOPA_WITH_SHELL, bhvKoopa, MB64_Y_OFFSET_NONE, 3.0f, 0),
    [OBJECT_TYPE_PURPLE_SWITCH] = MB64_EXT_MODEL("purple_switch", E_MODEL_PURPLE_SWITCH, bhvFloorSwitchHiddenObjects, MB64_Y_OFFSET_NONE, 1.28f, 0),
    [OBJECT_TYPE_RECOVERY_HEART] = MB64_EXT_MODEL("recovery_heart", E_MODEL_HEART, bhvRecoveryHeart, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_THWOMP] = MB64_EXT_MODEL("thwomp", E_MODEL_THWOMP, bhvThwomp, MB64_Y_OFFSET_NONE, 1.5f, 0),
    [OBJECT_TYPE_WHOMP] = MB64_EXT_MODEL("whomp", E_MODEL_WHOMP, bhvSmallWhomp, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_LAKITU] = MB64_EXT_MODEL("lakitu", E_MODEL_ENEMY_LAKITU, bhvEnemyLakitu, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_FLY_GUY] = MB64_EXT_MODEL("fly_guy", E_MODEL_FLYGUY, bhvFlyGuy, MB64_Y_OFFSET_HALF_TILE, 1.5f, 0),
    [OBJECT_TYPE_SNUFIT] = MB64_EXT_MODEL("snufit", E_MODEL_SNUFIT, bhvSnufit, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_AMP] = MB64_EXT_MODEL("amp", E_MODEL_AMP, bhvCirclingAmp, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_BOO] = MB64_EXT_MODEL("boo", E_MODEL_BOO, bhvBoo, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
    [OBJECT_TYPE_SCUTTLEBUG] = MB64_EXT_MODEL("scuttlebug", E_MODEL_SCUTTLEBUG, bhvScuttlebug, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_RED_FLAME] = MB64_EXT_MODEL("red_flame", E_MODEL_RED_FLAME, bhvFlame, MB64_Y_OFFSET_90, 7.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_BLUE_FLAME] = MB64_EXT_MODEL("blue_flame", E_MODEL_BLUE_FLAME, bhvFlame, MB64_Y_OFFSET_90, 7.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_MR_BLIZZARD] = MB64_EXT_MODEL("mr_blizzard", E_MODEL_MR_BLIZZARD, bhvMrBlizzard, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_MONEYBAG] = MB64_EXT_MODEL("moneybag", E_MODEL_MONEYBAG, bhvMoneybagHidden, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_SKEETER] = MB64_EXT_MODEL("skeeter", E_MODEL_SKEETER, bhvSkeeter, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_POKEY] = MB64_EXT_MODEL("pokey", E_MODEL_POKEY_HEAD, bhvPokey, MB64_Y_OFFSET_NONE, 3.0f, MB64_OBJ_BILLBOARD),
    [OBJECT_TYPE_BBOX_SMALL] = MB64_EXT_MODEL("breakable_box_small", E_MODEL_BREAKABLE_BOX_SMALL, bhvBreakableBoxSmall, MB64_Y_OFFSET_NONE, 0.31f, 0),
    [OBJECT_TYPE_BBOX_NORMAL] = MB64_EXT_MODEL("breakable_box", E_MODEL_BREAKABLE_BOX, bhvBreakableBox, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_RFBOX] = MB64_EXT_MODEL("reinforced_box", E_MODEL_METAL_BOX, bhvStaticObject, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_TOAD] = MB64_EXT_MODEL("toad", E_MODEL_TOAD, bhvStaticObject, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_TUXIE] = MB64_EXT_MODEL("tuxie", E_MODEL_PENGUIN, bhvStaticObject, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_UKIKI] = MB64_EXT_MODEL("ukiki", E_MODEL_UKIKI, bhvStaticObject, MB64_Y_OFFSET_NONE, 1.0f, 0),
    [OBJECT_TYPE_TRIGGER_STAR] = MB64_EXT_MODEL("trigger_star", E_MODEL_TRANSPARENT_STAR, bhvHiddenStar, MB64_Y_OFFSET_HALF_TILE, 1.0f, 0),
};

static f32 mb64_object_x(u8 gridX) {
    return ((s32)gridX - MB64_GRID_CENTRE) * MB64_TILE_SCALE;
}

static f32 mb64_object_y(u8 gridY, f32 yOffset) {
    return ((s32)gridY * MB64_TILE_SCALE) + yOffset;
}

static f32 mb64_object_z(u8 gridZ) {
    return ((s32)gridZ - MB64_GRID_CENTRE) * MB64_TILE_SCALE;
}

void mb64_objects_free(void) {
    for (u32 i = 0; i < sSpawnedObjectCount; i++) {
        struct Object *obj = sSpawnedObjects[i];
        if (obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            obj_mark_for_deletion(obj);
        }
        sSpawnedObjects[i] = NULL;
    }
    sSpawnedObjectCount = 0;
}

void mb64_objects_spawn(const mb64_level_t *lvl) {
    u32 unsupported[MB64_OBJECT_TYPE_MAX] = { 0 };
    u32 unsupportedCount = 0;
    u32 dropped = 0;
    u32 failed = 0;

    mb64_objects_free();

    if (lvl == NULL || lvl->objects == NULL || lvl->header.object_count == 0 || gMarioObject == NULL) {
        return;
    }

    for (u32 i = 0; i < lvl->header.object_count; i++) {
        const mb64_obj_t *src = &lvl->objects[i];
        const struct Mb64ObjectAdapter *adapter = &sAdapters[src->type];

        if (adapter->behavior == NULL) {
            unsupported[src->type]++;
            unsupportedCount++;
            continue;
        }
        if (sSpawnedObjectCount >= MB64_OBJECT_LIMIT) {
            dropped++;
            continue;
        }

        u16 model = adapter->modelSource == MB64_MODEL_LEVEL_SCRIPT
            ? (u16) adapter->model
            : smlua_model_util_load((enum ModelExtendedId) adapter->model);
        struct Object *obj = spawn_object(gMarioObject, model, adapter->behavior);
        if (obj == NULL) {
            failed++;
            continue;
        }

        obj->oPosX = mb64_object_x(src->x);
        obj->oPosY = mb64_object_y(src->y, adapter->yOffset);
        obj->oPosZ = mb64_object_z(src->z);
        obj->oFaceAngleYaw = (s16)(src->rot * 0x4000);
        obj->oMoveAngleYaw = (s16)(src->rot * 0x4000);
        obj->oBehParams2ndByte = src->bparam;
        obj->oBehParams = ((u32)src->bparam << 16);
        obj_scale(obj, adapter->scale);

        if ((adapter->flags & MB64_OBJ_BILLBOARD) != 0) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_BILLBOARD;
        }

        sSpawnedObjects[sSpawnedObjectCount++] = obj;
    }

    printf("[MB64_OBJECTS] spawned=%u unsupported=%u failed=%u dropped=%u total=%u\n",
           sSpawnedObjectCount, unsupportedCount, failed, dropped, lvl->header.object_count);
    for (u32 type = 0; type < MB64_OBJECT_TYPE_MAX; type++) {
        if (unsupported[type] != 0) {
            printf("[MB64_OBJECTS] unsupported type=%u count=%u\n", type, unsupported[type]);
        }
    }
}
