#include "mb64_e2e_targets.h"

#include <string.h>
#include <ultra64.h>

#include "mb64_object_types.h"
#include "mb64_tile_types.h"
#include "mb64_units.h"

#define MB64_E2E_TARGET_LOW_BULLY_MAX_GRID_Y 5
#define MB64_E2E_TARGET_HIGH_POKEY_MIN_GRID_Y 9
#define MB64_E2E_TARGET_HIGH_YELLOW_COIN_MIN_GRID_Y 9
#define MB64_E2E_TARGET_HIGH_RED_COIN_MIN_GRID_Y 5
#define MB64_E2E_TARGET_LOW_COIN_FORMATION_MAX_GRID_Y 5
#define MB64_E2E_TARGET_DISTANT_TREE_MIN_GRID_Y 15
#define MB64_E2E_TARGET_NEAR_SPAWN_PALM_GRID_Y 9
#define MB64_E2E_TARGET_NEAR_SPAWN_PALM_MAX_GRID_Z 20
#define MB64_E2E_TARGET_CHATEAU_TIMED_BOX_MIN_GRID_Y 40
#define MB64_E2E_TARGET_CHATEAU_TIMED_BOX_MAX_GRID_Z 8

static const mb64_tile_t *mb64_e2e_targets_tile_at(const mb64_level_t *level, u8 x, int y, u8 z) {
    if (level == NULL || level->tiles == NULL) { return NULL; }
    if ((u32)x >= MB64_GRID_SIZE || y < 0 || (u32)y >= MB64_GRID_SIZE || (u32)z >= MB64_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < level->header.tile_count; i++) {
        const mb64_tile_t *tile = &level->tiles[i];
        if (tile->x == x && tile->y == (u8)y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

bool mb64_e2e_target_is_big_chill_bully(const char *target) {
    return target != NULL &&
           (strcmp(target, "big_chill_bully") == 0 ||
            strcmp(target, "chateau_big_chill_bully") == 0);
}

static bool mb64_e2e_targets_box_spawns_yellow_coins(const mb64_level_t *level,
                                                     const mb64_obj_t *obj) {
    if (level == NULL || obj == NULL || obj->type != MB64_OBJECT_TYPE_EXCL_BOX) {
        return false;
    }
    const mb64_exclamation_box_content_t *content =
        mb64_exclamation_box_content(level->header.game, obj->bparam);
    return content != NULL &&
           (content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_SINGLE_COIN ||
            content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_THREE_COINS ||
            content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_TEN_COINS);
}

const mb64_obj_t *mb64_e2e_targets_find_focus_object(const mb64_level_t *level,
                                                     const char *target) {
    if (level == NULL || level->objects == NULL) { return NULL; }
    if (target != NULL && strcmp(target, "scuttlebug") == 0) {
        for (u32 i = 0; i < level->header.object_count; i++) {
            if (level->objects[i].type == MB64_OBJECT_TYPE_SCUTTLEBUG) {
                return &level->objects[i];
            }
        }
        return NULL;
    }

    const mb64_obj_t *firstTree = NULL;
    const mb64_obj_t *distantTree = NULL;
    const mb64_obj_t *nearSpawnPalm = NULL;
    const mb64_obj_t *stoneTree = NULL;
    const mb64_obj_t *firstBully = NULL;
    const mb64_obj_t *lowBully = NULL;
    const mb64_obj_t *firstBigBully = NULL;
    const mb64_obj_t *firstBigChillBully = NULL;
    const mb64_obj_t *firstKingBobomb = NULL;
    const mb64_obj_t *firstWiggler = NULL;
    const mb64_obj_t *firstBreakableBox = NULL;
    const mb64_obj_t *firstThrowableBox = NULL;
    const mb64_obj_t *firstThwomp = NULL;
    const mb64_obj_t *firstWhomp = NULL;
    const mb64_obj_t *firstFlyGuy = NULL;
    const mb64_obj_t *firstMrI = NULL;
    const mb64_obj_t *firstFireSpitter = NULL;
    const mb64_obj_t *firstFlamethrower = NULL;
    const mb64_obj_t *firstMoneybag = NULL;
    const mb64_obj_t *firstLakitu = NULL;
    const mb64_obj_t *firstBoo = NULL;
    const mb64_obj_t *firstBigBoo = NULL;
    const mb64_obj_t *firstPokey = NULL;
    const mb64_obj_t *highPokey = NULL;
    const mb64_obj_t *firstPiranha = NULL;
    const mb64_obj_t *firstFirePiranha = NULL;
    const mb64_obj_t *firstStar = NULL;
    const mb64_obj_t *firstYellowCoin = NULL;
    const mb64_obj_t *highYellowCoin = NULL;
    const mb64_obj_t *firstCoinFormation = NULL;
    const mb64_obj_t *lowCoinFormation = NULL;
    const mb64_obj_t *firstRedCoin = NULL;
    const mb64_obj_t *highRedCoin = NULL;
    const mb64_obj_t *firstBlueCoin = NULL;
    const mb64_obj_t *firstBulletBillMaker = NULL;
    const mb64_obj_t *firstPlatformTrack = NULL;
    const mb64_obj_t *firstPlatformLooping = NULL;
    const mb64_obj_t *bowlingBallWithHighestPath = NULL;
    const mb64_obj_t *firstFireSpinner = NULL;
    const mb64_obj_t *bestFireSpinner = NULL;
    const mb64_obj_t *firstWoodPlat = NULL;
    const mb64_obj_t *firstFatWoodPlat = NULL;
    const mb64_obj_t *firstGreenCoin = NULL;
    const mb64_obj_t *firstOnOffBlock = NULL;
    const mb64_obj_t *firstPurpleSwitch = NULL;
    const mb64_obj_t *chateauPurpleSwitchBlock = NULL;
    const mb64_obj_t *blueSwitch = NULL;
    const mb64_obj_t *firstSwitch = NULL;
    const mb64_obj_t *chateauOnOffCapBlock = NULL;
    const mb64_obj_t *chateauOnOffCoinBox = NULL;
    const mb64_obj_t *firstNoteblock = NULL;
    const mb64_obj_t *firstConveyor = NULL;
    const mb64_obj_t *firstTimedBlock = NULL;
    const mb64_obj_t *calescentSwitchTimedBlock = NULL;
    const mb64_obj_t *firstTimedBox = NULL;
    const mb64_obj_t *chateauNearTimedBox = NULL;
    const mb64_obj_t *firstRfbox = NULL;
    const mb64_obj_t *gargamelCorkBox = NULL;
    const mb64_obj_t *firstToad = NULL;
    const mb64_obj_t *firstTuxie = NULL;
    const mb64_obj_t *firstDeadTree = NULL;
    const mb64_obj_t *firstMotos = NULL;
    const mb64_obj_t *firstSnufit = NULL;
    const mb64_obj_t *firstBadge = NULL;
    const mb64_obj_t *firstKoopaTheQuick = NULL;

    for (u32 i = 0; i < level->header.object_count; i++) {
        const mb64_obj_t *obj = &level->objects[i];
        if (obj->type == MB64_OBJECT_TYPE_KOOPA_THE_QUICK && firstKoopaTheQuick == NULL) {
            firstKoopaTheQuick = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BADGE && firstBadge == NULL) {
            firstBadge = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_MOTOS && firstMotos == NULL) {
            firstMotos = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_SNUFIT && firstSnufit == NULL) {
            firstSnufit = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_WIGGLER && firstWiggler == NULL) {
            firstWiggler = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BBOX_NORMAL && firstBreakableBox == NULL) {
            firstBreakableBox = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BBOX_SMALL && firstThrowableBox == NULL) {
            firstThrowableBox = obj;
        }
        bool isBully = obj->type == MB64_OBJECT_TYPE_BULLY ||
                       obj->type == MB64_OBJECT_TYPE_CHILL_BULLY ||
                       obj->type == MB64_OBJECT_TYPE_BIG_BULLY ||
                       obj->type == MB64_OBJECT_TYPE_BIG_CHILL_BULLY;
        if (isBully && firstBully == NULL) {
            firstBully = obj;
        }
        if (isBully && obj->y <= MB64_E2E_TARGET_LOW_BULLY_MAX_GRID_Y && lowBully == NULL) {
            lowBully = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BIG_CHILL_BULLY && firstBigChillBully == NULL) {
            firstBigChillBully = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BIG_BULLY && firstBigBully == NULL) {
            firstBigBully = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_KING_BOBOMB && firstKingBobomb == NULL) {
            firstKingBobomb = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_THWOMP && firstThwomp == NULL) {
            firstThwomp = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_WHOMP && firstWhomp == NULL) {
            firstWhomp = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_FLY_GUY && firstFlyGuy == NULL) {
            firstFlyGuy = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_MR_I && firstMrI == NULL) {
            firstMrI = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_FIRE_SPITTER && firstFireSpitter == NULL) {
            firstFireSpitter = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_FLAMETHROWER && firstFlamethrower == NULL) {
            firstFlamethrower = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_MONEYBAG && firstMoneybag == NULL) {
            firstMoneybag = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_LAKITU && firstLakitu == NULL) {
            firstLakitu = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BOO && firstBoo == NULL) {
            firstBoo = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BIG_BOO && firstBigBoo == NULL) {
            firstBigBoo = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_PIRANHA_PLANT && firstPiranha == NULL) {
            firstPiranha = obj;
        }
        if ((obj->type == MB64_OBJECT_TYPE_BIG_PIRANHA_PLANT ||
             obj->type == MB64_OBJECT_TYPE_TINY_PIRANHA_PLANT) &&
            firstFirePiranha == NULL) {
            firstFirePiranha = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_POKEY && firstPokey == NULL) {
            firstPokey = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_POKEY &&
            obj->y >= MB64_E2E_TARGET_HIGH_POKEY_MIN_GRID_Y && highPokey == NULL) {
            highPokey = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_STAR && firstStar == NULL) {
            firstStar = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BULLET_BILL && firstBulletBillMaker == NULL) {
            firstBulletBillMaker = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_COIN && firstYellowCoin == NULL) {
            firstYellowCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_COIN &&
            obj->y >= MB64_E2E_TARGET_HIGH_YELLOW_COIN_MIN_GRID_Y && highYellowCoin == NULL) {
            highYellowCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_RED_COIN && firstRedCoin == NULL) {
            firstRedCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_RED_COIN &&
            obj->y >= MB64_E2E_TARGET_HIGH_RED_COIN_MIN_GRID_Y && highRedCoin == NULL) {
            highRedCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BLUE_COIN && firstBlueCoin == NULL) {
            firstBlueCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_GREEN_COIN && firstGreenCoin == NULL) {
            firstGreenCoin = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_COIN_FORMATION && firstCoinFormation == NULL) {
            firstCoinFormation = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_COIN_FORMATION &&
            obj->y <= MB64_E2E_TARGET_LOW_COIN_FORMATION_MAX_GRID_Y && lowCoinFormation == NULL) {
            lowCoinFormation = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_PLATFORM_TRACK && firstPlatformTrack == NULL) {
            firstPlatformTrack = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_PLATFORM_LOOPING && firstPlatformLooping == NULL) {
            firstPlatformLooping = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BOWLING_BALL &&
            (bowlingBallWithHighestPath == NULL ||
             obj->bparam > bowlingBallWithHighestPath->bparam)) {
            bowlingBallWithHighestPath = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_FIRE_SPINNER && firstFireSpinner == NULL) {
            firstFireSpinner = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_FIRE_SPINNER &&
            (bestFireSpinner == NULL || obj->bparam > bestFireSpinner->bparam ||
             (obj->bparam == bestFireSpinner->bparam && obj->y < bestFireSpinner->y))) {
            bestFireSpinner = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_WOODPLAT && firstWoodPlat == NULL) {
            firstWoodPlat = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_WOODPLAT &&
            obj->bparam == MB64_WOODPLAT_FULL && firstFatWoodPlat == NULL) {
            firstFatWoodPlat = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_ON_OFF_BLOCK && firstOnOffBlock == NULL) {
            firstOnOffBlock = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_NOTEBLOCK && firstNoteblock == NULL) {
            firstNoteblock = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_CONVEYOR && firstConveyor == NULL) {
            firstConveyor = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TIMEDBLOCK && firstTimedBlock == NULL) {
            firstTimedBlock = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TIMEDBLOCK && calescentSwitchTimedBlock == NULL) {
            for (u32 j = 0; j < level->header.object_count; j++) {
                const mb64_obj_t *other = &level->objects[j];
                if (other->type == MB64_OBJECT_TYPE_PURPLE_SWITCH &&
                    other->x == obj->x && other->y == obj->y && other->z == obj->z) {
                    calescentSwitchTimedBlock = obj;
                    break;
                }
            }
        }
        if (obj->type == MB64_OBJECT_TYPE_TIMED_BOX && firstTimedBox == NULL) {
            firstTimedBox = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TIMED_BOX && chateauNearTimedBox == NULL &&
            obj->y >= MB64_E2E_TARGET_CHATEAU_TIMED_BOX_MIN_GRID_Y &&
            obj->z <= MB64_E2E_TARGET_CHATEAU_TIMED_BOX_MAX_GRID_Z) {
            chateauNearTimedBox = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_RFBOX && firstRfbox == NULL) {
            firstRfbox = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_BBOX_NORMAL &&
            obj->imbue == MB64_IMBUE_TRIGGER &&
            (gargamelCorkBox == NULL || obj->y > gargamelCorkBox->y)) {
            gargamelCorkBox = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TOAD && firstToad == NULL) {
            firstToad = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TUXIE && firstTuxie == NULL) {
            firstTuxie = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_PURPLE_SWITCH && firstPurpleSwitch == NULL) {
            firstPurpleSwitch = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_ON_OFF_BLOCK &&
            obj->bparam == MB64_ONOFF_COLOR_RED && chateauPurpleSwitchBlock == NULL) {
            for (u32 j = 0; j < level->header.object_count; j++) {
                const mb64_obj_t *other = &level->objects[j];
                if (other->type == MB64_OBJECT_TYPE_PURPLE_SWITCH &&
                    other->x == obj->x && other->y == obj->y && other->z == obj->z) {
                    chateauPurpleSwitchBlock = obj;
                    break;
                }
            }
        }
        if (obj->type == MB64_OBJECT_TYPE_ON_OFF_BLOCK && chateauOnOffCapBlock == NULL) {
            for (u32 j = 0; j < level->header.object_count; j++) {
                const mb64_obj_t *other = &level->objects[j];
                if (other->type == MB64_OBJECT_TYPE_EXCL_BOX &&
                    other->x == obj->x && other->y == obj->y && other->z == obj->z) {
                    chateauOnOffCapBlock = obj;
                    break;
                }
            }
        }
        if (obj->type == MB64_OBJECT_TYPE_ON_OFF_BLOCK && chateauOnOffCoinBox == NULL) {
            for (u32 j = 0; j < level->header.object_count; j++) {
                const mb64_obj_t *other = &level->objects[j];
                if (mb64_e2e_targets_box_spawns_yellow_coins(level, other) &&
                    other->x == obj->x && other->y == obj->y && other->z == obj->z) {
                    chateauOnOffCoinBox = other;
                    break;
                }
            }
        }
        if (obj->type == MB64_OBJECT_TYPE_TREE && firstTree == NULL) {
            firstTree = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TREE &&
            obj->bparam == MB64_TREE_TYPE_DEAD && firstDeadTree == NULL) {
            firstDeadTree = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TREE &&
            obj->y >= MB64_E2E_TARGET_DISTANT_TREE_MIN_GRID_Y && distantTree == NULL) {
            distantTree = obj;
        }
        if (obj->type == MB64_OBJECT_TYPE_TREE && stoneTree == NULL) {
            const mb64_tile_t *under = mb64_e2e_targets_tile_at(level, obj->x, obj->y - 1, obj->z);
            if (under == NULL) {
                under = mb64_e2e_targets_tile_at(level, obj->x, obj->y, obj->z);
            }
            if (under != NULL && under->mat == MB64_THEME_MATERIAL_SLOT_ROCK) {
                stoneTree = obj;
            }
        }
        if (obj->type == MB64_OBJECT_TYPE_TREE && obj->bparam == MB64_TREE_TYPE_PALM &&
            obj->y == MB64_E2E_TARGET_NEAR_SPAWN_PALM_GRID_Y &&
            obj->z <= MB64_E2E_TARGET_NEAR_SPAWN_PALM_MAX_GRID_Z) {
            nearSpawnPalm = obj;
        } else if (obj->type == MB64_OBJECT_TYPE_BUTTON) {
            if (firstSwitch == NULL) { firstSwitch = obj; }
            if (obj->bparam == MB64_ONOFF_COLOR_BLUE) { blueSwitch = obj; }
        }
    }
    if (target != NULL && strcmp(target, "bully") == 0) {
        return lowBully != NULL ? lowBully : firstBully;
    }
    if (target != NULL && strcmp(target, "calescent_bully_recovery") == 0) {
        return firstBigBully;
    }
    if (target != NULL && strcmp(target, "king_bobomb_transparency") == 0) {
        return firstKingBobomb;
    }
    if (target != NULL &&
        (strcmp(target, "wiggler") == 0 || strcmp(target, "wiggler_defeat") == 0)) {
        return firstWiggler;
    }
    if (target != NULL && strcmp(target, "banshee_breakable_boxes") == 0) {
        return firstBreakableBox;
    }
    if (mb64_e2e_target_is_big_chill_bully(target)) {
        return firstBigChillBully;
    }
    if (target != NULL && (strcmp(target, "thwomp") == 0 || strcmp(target, "thwomp_loot") == 0)) {
        return firstThwomp != NULL ? firstThwomp : firstWhomp;
    }
    if (target != NULL && strcmp(target, "fly_guy") == 0) { return firstFlyGuy; }
    if (target != NULL && strcmp(target, "motos") == 0) { return firstMotos; }
    if (target != NULL && strcmp(target, "snufit_projectile") == 0) { return firstSnufit; }
    if (target != NULL && (strcmp(target, "mr_i") == 0 || strcmp(target, "mr_i_loot") == 0)) { return firstMrI; }
    if (target != NULL && strcmp(target, "fire_spitter") == 0) { return firstFireSpitter; }
    if (target != NULL && strcmp(target, "flamethrower") == 0) { return firstFlamethrower; }
    if (target != NULL &&
        (strcmp(target, "moneybag") == 0 || strcmp(target, "moneybag_disguise") == 0)) {
        return firstMoneybag;
    }
    if (target != NULL && strcmp(target, "lakitu") == 0) { return firstLakitu; }
    if (target != NULL && strcmp(target, "boo") == 0) {
        return firstBoo != NULL ? firstBoo : firstBigBoo;
    }
    if (target != NULL && strcmp(target, "piranha") == 0) {
        return firstFirePiranha != NULL ? firstFirePiranha : firstPiranha;
    }
    if (target != NULL && strcmp(target, "fire_piranha") == 0) { return firstFirePiranha; }
    if (target != NULL && (strcmp(target, "pokey") == 0 || strcmp(target, "pokey_loot") == 0)) {
        return highPokey != NULL ? highPokey : firstPokey;
    }
    if (target != NULL && strcmp(target, "bullet_bill") == 0) { return firstBulletBillMaker; }
    if (target != NULL && strcmp(target, "bullet_bill_projectile") == 0) { return firstBulletBillMaker; }
    if (target != NULL && strcmp(target, "bullet_bill_maker") == 0) { return firstBulletBillMaker; }
    if (target != NULL && strcmp(target, "star") == 0) { return firstStar; }
    if (target != NULL && strcmp(target, "yellow_coin") == 0) { return highYellowCoin != NULL ? highYellowCoin : firstYellowCoin; }
    if (target != NULL && strcmp(target, "red_coin") == 0) { return highRedCoin != NULL ? highRedCoin : firstRedCoin; }
    if (target != NULL && strcmp(target, "green_coin") == 0) { return firstGreenCoin; }
    if (target != NULL && strcmp(target, "koopa_race_motion") == 0) { return firstKoopaTheQuick; }
    if (target != NULL && strcmp(target, "coin_formation") == 0) {
        return lowCoinFormation != NULL ? lowCoinFormation : firstCoinFormation;
    }
    if (target != NULL && strcmp(target, "blue_coin") == 0) { return firstBlueCoin; }
    if (target != NULL && strcmp(target, "platform_looping") == 0) { return firstPlatformLooping; }
    if (target != NULL && strcmp(target, "platform_track") == 0) { return firstPlatformTrack != NULL ? firstPlatformTrack : firstPlatformLooping; }
    if (target != NULL && strcmp(target, "calescent_platform_boxes") == 0) { return firstThrowableBox; }
    if (target != NULL &&
        (strcmp(target, "btcm_badge_hud") == 0 ||
         strcmp(target, "btcm_badge_hud_full") == 0 ||
         strcmp(target, "btcm_badge_catalog") == 0)) { return firstBadge; }
    if (target != NULL &&
        (strcmp(target, "calescent_bowling_ball_motion") == 0 ||
         strcmp(target, "everything_bowling_ball_retirement") == 0 ||
         strcmp(target, "everything_lifecycle_reset") == 0)) {
        return bowlingBallWithHighestPath;
    }
    if (target != NULL && strcmp(target, "fire_spinner") == 0) {
        return firstFireSpinner != NULL ? firstFireSpinner : bestFireSpinner;
    }
    if (target != NULL && (strcmp(target, "wooden_platform") == 0 || strcmp(target, "woodplat") == 0)) {
        return firstFatWoodPlat != NULL ? firstFatWoodPlat : firstWoodPlat;
    }
    if (target != NULL && strcmp(target, "on_off_block") == 0) { return firstOnOffBlock; }
    if (target != NULL && strcmp(target, "purple_switch") == 0) {
        return firstPurpleSwitch != NULL ? firstPurpleSwitch : chateauPurpleSwitchBlock;
    }
    if (target != NULL && strcmp(target, "purple_switch_hidden_box") == 0) {
        return firstTimedBox;
    }
    if (target != NULL &&
        (strcmp(target, "calescent_timed_box_before") == 0 ||
         strcmp(target, "calescent_timed_box_after") == 0)) {
        return calescentSwitchTimedBlock != NULL ? calescentSwitchTimedBlock : firstTimedBlock;
    }
    if (target != NULL && strcmp(target, "chateau_on_off_block") == 0) {
        return chateauOnOffCapBlock != NULL ? chateauOnOffCapBlock : firstOnOffBlock;
    }
    if (target != NULL && strcmp(target, "chateau_on_off_coin_box") == 0) {
        return chateauOnOffCoinBox != NULL ? chateauOnOffCoinBox : firstOnOffBlock;
    }
    if (target != NULL && strcmp(target, "chateau_noteblock") == 0) {
        const mb64_obj_t *bestNoteblock = firstNoteblock;
        for (u32 i = 0; i < level->header.object_count; i++) {
            const mb64_obj_t *candidate = &level->objects[i];
            if (candidate->type == MB64_OBJECT_TYPE_NOTEBLOCK &&
                (bestNoteblock == NULL ||
                 candidate->y > bestNoteblock->y ||
                 (candidate->y == bestNoteblock->y && candidate->x > bestNoteblock->x))) {
                bestNoteblock = candidate;
            }
        }
        return bestNoteblock;
    }
    if (target != NULL && (strcmp(target, "chateau_conveyor") == 0 ||
                           strcmp(target, "conveyor") == 0)) {
        return firstConveyor;
    }
    if (target != NULL && strcmp(target, "chateau_timed_block") == 0) { return firstTimedBlock; }
    if (target != NULL && strcmp(target, "chateau_timed_box") == 0) {
        return chateauNearTimedBox != NULL ? chateauNearTimedBox : firstTimedBox;
    }
    if (target != NULL && strcmp(target, "reinforced_box") == 0) { return firstRfbox; }
    if (target != NULL && strcmp(target, "gargamel_cork_box_fit") == 0) { return gargamelCorkBox; }
    if (target != NULL && strcmp(target, "chateau_toad") == 0) { return firstToad; }
    if (target != NULL && strcmp(target, "chateau_tuxie") == 0) { return firstTuxie; }
    if (target != NULL && (strcmp(target, "distant_tree") == 0 || strcmp(target, "hill_tree_depth") == 0)) {
        return distantTree != NULL ? distantTree : firstTree;
    }
    if (target != NULL && strcmp(target, "stone_tree") == 0) {
        return stoneTree != NULL ? stoneTree : (distantTree != NULL ? distantTree : firstTree);
    }
    if (target != NULL && strcmp(target, "dead_tree") == 0) {
        return firstDeadTree;
    }
    if (target != NULL && strcmp(target, "tree") == 0) {
        return nearSpawnPalm != NULL ? nearSpawnPalm : firstTree;
    }
    if (blueSwitch != NULL) { return blueSwitch; }
    if (firstSwitch != NULL) { return firstSwitch; }
    if (nearSpawnPalm != NULL) { return nearSpawnPalm; }
    return firstTree;
}
