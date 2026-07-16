#include "actors/mb64_blaster/collision_header.h"
#include "actors/mb64_conveyor_half/collision_header.h"
#include "actors/mb64_gooner/collision_header.h"
#include "actors/mb64_noteblock/collision_header.h"
#include "actors/mb64_onoffblock/collision_header.h"
#include "actors/mb64_onoffbutton/collision_header.h"
#include "actors/mb64_woodplat/collision_header.h"
#include "actors/mb64_chicken/anim_header.h"
#include "actors/mb64_rex/anim_header.h"
#include "actors/mb64_crab_anims/anim_header.h"
#include "actors/mb64_hammerbro/anim_header.h"
#include "actors/mb64_moleman3/anim_header.h"
#include "actors/mb64_cobie2/anim_header.h"
#include "actors/mb64_motos/header.h"
#include "actors/mb64_gooner/collision_header.h"
#include "actors/mb64_showrunner/anim_header.h"

#define MB64_MOTOS_DRAWING_DISTANCE 3500.0f
#include "game/mb64_behavior_data.h"
const BehaviorScript bhvMb64BulletBillCannon[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_FLOAT(oCollisionDistance, 128),
    LOAD_COLLISION_DATA(blaster_collision),
    BEGIN_LOOP(),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_bullet_bill_init(void);
extern void bhv_mb64_bullet_bill_loop(void);
const BehaviorScript bhvMb64BulletBill[] = {
    BEGIN(OBJ_LIST_DESTRUCTIVE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_MOVE_XZ_USING_FVEL | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    SET_HOME(),
    SCALE(/*Unused*/ 0, /*Field*/ 40),
    SET_FLOAT(oDrawingDistance, 3500),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 50, /*Gravity*/ 0, /*Bounciness*/ 0, /*Drag strength*/ 0, /*Friction*/ 0, /*Buoyancy*/ 0, /*Unused*/ 0, 0),
    CALL_NATIVE(bhv_mb64_bullet_bill_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_bullet_bill_loop),
    END_LOOP(),
};

extern void bhv_mb64_fire_spinner_loop(void);
const BehaviorScript bhvMb64FireSpinner[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    SET_FLOAT(oCollisionDistance, 4000),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_fire_spinner_loop),
    END_LOOP(),
};

extern void bhv_mb64_podoboo_loop(void);
const BehaviorScript bhvMb64Podoboo[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO),
    SET_HOME(),
    SET_INTERACT_TYPE(INTERACT_FLAME),
    SET_FLOAT(oDrawingDistance, 3500),
    SET_HITBOX_WITH_OFFSET(/*Radius*/ 120, /*Height*/ 100, /*Downwards offset*/ 50),
    SET_INT(oIntangibleTimer, 0),
    BEGIN_LOOP(),
        SET_INT(oInteractStatus, 0),
        CALL_NATIVE(bhv_mb64_podoboo_loop),
    END_LOOP(),
};

extern void bhv_mb64_woodplat_init(void);
extern void bhv_mb64_woodplat_loop(void);
extern void bhv_mb64_woodplat_col_init(void);
const BehaviorScript bhvMb64WoodPlatCol[] = {
    BEGIN(OBJ_LIST_SURFACE),
    LOAD_COLLISION_DATA(woodplat_collision),
    CALL_NATIVE(bhv_mb64_woodplat_col_init),
    BEGIN_LOOP(),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

const BehaviorScript bhvMb64WoodPlat[] = {
    BEGIN(OBJ_LIST_DEFAULT),
    OR_INT(oFlags, OBJ_FLAG_ACTIVE_FROM_AFAR | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_woodplat_init),
    DELAY(1),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_woodplat_loop),
    END_LOOP(),
};

extern void bhv_mb64_green_coin_init(void);
extern void bhv_mb64_green_coin_loop(void);
const BehaviorScript bhvMb64GreenCoin[] = {
    BEGIN(OBJ_LIST_LEVEL),
    BILLBOARD(),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    CALL_NATIVE(bhv_mb64_green_coin_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_green_coin_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64BlueCoinMotos[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    BILLBOARD(),
    SET_HITBOX(/*Radius*/ 100, /*Height*/ 64),
    SET_INT(oInteractType, INTERACT_COIN),
    SET_INT(oIntangibleTimer, 0),
    SET_INT(oAnimState, -1),
    CALL_NATIVE(bhv_moving_blue_coin_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_moving_yellow_coin_loop),
        ADD_INT(oAnimState, 1),
    END_LOOP(),
};

extern void bhv_mb64_noteblock_init(void);
extern void bhv_mb64_noteblock_loop(void);
const BehaviorScript bhvMb64Noteblock[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW),
    LOAD_COLLISION_DATA(noteblock_collision),
    SET_FLOAT(oCollisionDistance, 128),
    SET_HOME(),
    SCALE(0, 127),
    CALL_NATIVE(bhv_mb64_noteblock_init),
    DELAY(1),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_noteblock_loop),
    END_LOOP(),
};

extern void bhv_mb64_conveyor_init(void);
extern void bhv_mb64_conveyor_loop(void);
const BehaviorScript bhvMb64Conveyor[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_EXACT_TILE_SIZE),
    LOAD_COLLISION_DATA(conveyor_half_collision),
    SET_FLOAT(oCollisionDistance, 128),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_conveyor_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_conveyor_loop),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_timed_block_init(void);
extern void bhv_mb64_timed_block_loop(void);
const BehaviorScript bhvMb64TimedBlock[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_EXACT_TILE_SIZE)),
    LOAD_COLLISION_DATA(onoffblock_collision),
    SET_FLOAT(oCollisionDistance, 128),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_timed_block_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_timed_block_loop),
    END_LOOP(),
};

extern void bhv_mb64_breakable_box_init(void);
extern void bhv_mb64_breakable_box_loop(void);
const BehaviorScript bhvMb64BreakableBox[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_EXACT_TILE_SIZE),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_breakable_box_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_breakable_box_loop),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_breakable_box_small_init(void);
extern void bhv_mb64_breakable_box_small_loop(void);
const BehaviorScript bhvMb64BreakableBoxSmall[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    ID(id_bhvMb64BreakableBoxSmall),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    CALL_NATIVE(bhv_mb64_breakable_box_small_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_breakable_box_small_loop),
    END_LOOP(),
};

extern void bhv_mb64_looping_platform_init(void);
const BehaviorScript bhvMb64LoopingPlatform[] = {
    BEGIN(OBJ_LIST_SURFACE),
    ID(id_bhvMb64LoopingPlatform),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO |
                    OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_EXACT_TILE_SIZE)),
    SET_FLOAT(oCollisionDistance, 128),
    SET_FLOAT(oDrawingDistance, 20000),
    CALL_NATIVE(bhv_mb64_looping_platform_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_platform_on_track_update),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_breakable_box_fragment_loop(void);
const BehaviorScript bhvMb64BreakableBoxFragment[] = {
    BEGIN(OBJ_LIST_UNIMPORTANT),
    ID(id_bhvMb64BreakableBoxFragment),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_breakable_box_fragment_loop),
    END_LOOP(),
};

extern void bhv_mb64_flamethrower_loop(void);
extern void bhv_mb64_flamethrower_flame_loop(void);
const BehaviorScript bhvMb64Flamethrower[] = {
    BEGIN(OBJ_LIST_SURFACE),
    ID(id_bhvMb64Flamethrower),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    SET_HOME(),
    SET_FLOAT(oCollisionDistance, 200),
    LOAD_COLLISION_DATA(gooner_collision),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_flamethrower_loop),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

const BehaviorScript bhvMb64FlamethrowerFlame[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    ID(id_bhvMb64FlamethrowerFlame),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_INTERACT_TYPE(INTERACT_FLAME),
    SET_HITBOX_WITH_OFFSET(/*Radius*/ 50, /*Height*/ 25, /*Downwards offset*/ 25),
    BILLBOARD(),
    SET_HOME(),
    SET_INT(oIntangibleTimer, 0),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_flamethrower_flame_loop),
        ADD_INT(oAnimState, 1),
    END_LOOP(),
};

extern void bhv_mb64_breakable_box_rf_init(void);
extern void bhv_mb64_breakable_box_rf_loop(void);
const BehaviorScript bhvMb64BreakableBoxRf[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_EXACT_TILE_SIZE),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_breakable_box_rf_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_breakable_box_rf_loop),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_badge_loop(void);
const BehaviorScript bhvMb64Badge[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_HOME(),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    SET_HITBOX(/*Radius*/ 80, /*Height*/ 80),
    SET_INT(oIntangibleTimer, 0),
    SET_FLOAT(oDrawingDistance, 3500),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_badge_loop),
    END_LOOP(),
};

extern void bhv_mb64_powerup_init(void);
extern void bhv_mb64_powerup_loop(void);
const BehaviorScript bhvMb64CrowbarPower[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO)),
    CALL_NATIVE(bhv_mb64_powerup_init),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_mb64_powerup_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64BMask[] = {
    BEGIN(OBJ_LIST_LEVEL),
    SET_INT(oBehParams2ndByte, 1),
    GOTO(bhvMb64CrowbarPower + 1),
};

extern void bhv_mb64_chicken_init(void);
const BehaviorScript bhvMb64Chicken[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, chicken_anims),
    CALL_NATIVE(bhv_mb64_chicken_init),
    SET_HOME(),
    SET_INT(oInteractionSubtype, INT_SUBTYPE_TWIRL_BOUNCE),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_fly_guy_update),
    END_LOOP(),
};

extern void bhv_mb64_crablet_init(void);
extern void bhv_mb64_crablet_loop(void);
const BehaviorScript bhvMb64Crablet[] = {
    BEGIN(OBJ_LIST_PUSHABLE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, crab_anims_anims),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_crablet_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_crablet_loop),
    END_LOOP(),
};

extern void bhv_mb64_hammer_bro_init(void);
extern void bhv_mb64_hammer_bro_loop(void);
const BehaviorScript bhvMb64HammerBro[] = {
    BEGIN(OBJ_LIST_PUSHABLE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, Hammerbro_anims),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_hammer_bro_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_hammer_bro_loop),
    END_LOOP(),
};

extern void bhv_mb64_hammer_loop(void);
const BehaviorScript bhvMb64Hammer[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_MOVE_XZ_USING_FVEL),
    SET_INTERACT_TYPE(INTERACT_DAMAGE),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 40, /*Gravity*/ -400, /*Bounciness*/ -50, /*Drag strength*/ 1000, /*Friction*/ 1000, /*Buoyancy*/ 200, /*Unused*/ 0, 0),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_hammer_loop),
    END_LOOP(),
};

extern void bhv_mb64_fire_bro_init(void);
extern void bhv_mb64_fire_bro_loop(void);
const BehaviorScript bhvMb64FireBro[] = {
    BEGIN(OBJ_LIST_PUSHABLE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, Hammerbro_anims),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_fire_bro_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_fire_bro_loop),
    END_LOOP(),
};

extern void bhv_mb64_fire_bro_ball_loop(void);
const BehaviorScript bhvMb64FireBroBall[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_MOVE_XZ_USING_FVEL),
    SET_INTERACT_TYPE(INTERACT_FLAME),
    BILLBOARD(),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 0, /*Gravity*/ -400, /*Bounciness*/ -70, /*Drag strength*/ 0, /*Friction*/ 0, /*Buoyancy*/ 200, /*Unused*/ 0, 0),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_fire_bro_ball_loop),
        ANIMATE_TEXTURE(oAnimState, 2),
    END_LOOP(),
};

extern void bhv_mb64_phantasm_init(void);
extern void bhv_mb64_phantasm_loop(void);
const BehaviorScript bhvMb64Phantasm[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    CALL_NATIVE(bhv_mb64_phantasm_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_phantasm_loop),
    END_LOOP(),
};

extern void bhv_mb64_motos_init(void);
extern void bhv_mb64_motos_loop(void);
extern void bhv_mb64_motos_hand_loop(void);
const BehaviorScript bhvMb64Motos[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO)),
    LOAD_ANIMATIONS(oAnimations, motos_anime),
    SET_INT(oInteractType, INTERACT_GRABBABLE),
    SET_FLOAT(oDrawingDistance, MB64_MOTOS_DRAWING_DISTANCE),
    SET_INT(oHealth, 2),
    SET_HITBOX(/*Radius*/ 100, /*Height*/ 100),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 100, /*Gravity*/ -400, /*Bounciness*/ -50, /*Drag strength*/ 1000, /*Friction*/ 1000, /*Buoyancy*/ 200, /*Unused*/ 0, 0),
    SPAWN_OBJ(/*Model*/ MODEL_NONE, /*Behavior*/ bhvMb64MotosHand),
    SET_HOME(),
    SET_INT(oIntangibleTimer, 0),
    CALL_NATIVE(bhv_mb64_motos_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_motos_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64MotosHand[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    BILLBOARD(),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_motos_hand_loop),
    END_LOOP(),
};

extern void bhv_mb64_showrunner_init(void);
extern void bhv_mb64_showrunner_loop(void);
extern void bhv_mb64_showrunner_spike_loop(void);
extern void bhv_mb64_showrunner_tennis_loop(void);
extern void bhv_mb64_showrunner_tennis_trail_loop(void);
extern void bhv_mb64_showrunner_flame_loop(void);
extern void bhv_mb64_cosmic_projectile_loop(void);
const BehaviorScript bhvMb64Showrunner[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, showrunner_anims),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_showrunner_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_showrunner_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64ShowrunnerSpike[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO)),
    SET_HOME(),
    SET_FLOAT(oDrawingDistance, 6000),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_showrunner_spike_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64ShowrunnerTennis[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO)),
    SET_HOME(),
    SET_FLOAT(oDrawingDistance, 6000),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_showrunner_tennis_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64ShowrunnerTennisTrail[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_FLOAT(oDrawingDistance, 6000),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_showrunner_tennis_trail_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64ShowrunnerFlame[] = {
    BEGIN(OBJ_LIST_LEVEL),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    BILLBOARD(),
    SET_HOME(),
    SET_INTERACT_TYPE(INTERACT_FLAME),
    SET_HITBOX_WITH_OFFSET(/*Radius*/ 50, /*Height*/ 25, /*Downwards offset*/ 25),
    SET_INT(oIntangibleTimer, 0),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_showrunner_flame_loop),
    END_LOOP(),
};

const BehaviorScript bhvMb64CosmicProjectile[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW)),
    SET_INT(oDamageOrCoinValue, 2),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 40, /*Gravity*/ 0, /*Bounciness*/ 0, /*Drag strength*/ 1000, /*Friction*/ 1000, /*Buoyancy*/ 0, /*Unused*/ 0, 0),
    SET_FLOAT(oDrawingDistance, 7000),
    SET_HITBOX(/*Radius*/ 70, /*Height*/ 50),
    SET_INTERACT_TYPE(INTERACT_DAMAGE),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_mb64_cosmic_projectile_loop),
    END_LOOP(),
};

extern void bhv_mb64_rex_init(void);
const BehaviorScript bhvMb64Rex[] = {
    BEGIN(OBJ_LIST_PUSHABLE),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, Rex_anims),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_rex_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_goomba_update),
    END_LOOP(),
};

extern void bhv_mb64_moleman_init(void);
const BehaviorScript bhvMb64Moleman[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, moleman3_anims),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    DROP_TO_FLOOR(),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_moleman_init),
    CALL_NATIVE(bhv_bobomb_buddy_init),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_bobomb_buddy_loop),
    END_LOOP(),
};

extern void bhv_mb64_cobie_init(void);
extern void bhv_mb64_cobie_loop(void);
const BehaviorScript bhvMb64Cobie[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, cobie2_anims),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    DROP_TO_FLOOR(),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_cobie_init),
    CALL_NATIVE(bhv_bobomb_buddy_init),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_bobomb_buddy_loop),
        CALL_NATIVE(bhv_mb64_cobie_loop),
    END_LOOP(),
};

extern void bhv_mb64_toad_init(void);
const BehaviorScript bhvMb64Toad[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, &toad_seg6_anims_0600FB58),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    DROP_TO_FLOOR(),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_toad_init),
    CALL_NATIVE(bhv_bobomb_buddy_init),
    SET_INT(oOpacity, 255),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_bobomb_buddy_loop),
    END_LOOP(),
};

extern void bhv_mb64_tuxie_init(void);
const BehaviorScript bhvMb64Tuxie[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, &penguin_seg5_anims_05008B74),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    DROP_TO_FLOOR(),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_tuxie_init),
    CALL_NATIVE(bhv_bobomb_buddy_init),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_bobomb_buddy_loop),
    END_LOOP(),
};

extern void bhv_mb64_ukiki_init(void);
const BehaviorScript bhvMb64Ukiki[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_HOLDABLE | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_ANIMATIONS(oAnimations, &ukiki_seg5_anims_05015784),
    SET_INTERACT_TYPE(INTERACT_TEXT),
    DROP_TO_FLOOR(),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_ukiki_init),
    CALL_NATIVE(bhv_bobomb_buddy_init),
    BEGIN_LOOP(),
        SET_INT(oIntangibleTimer, 0),
        CALL_NATIVE(bhv_bobomb_buddy_loop),
    END_LOOP(),
};

extern void bhv_mb64_floor_switch_hidden_objects_loop(void);
const BehaviorScript bhvMb64FloorSwitchHiddenObjects[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    LOAD_COLLISION_DATA(purple_switch_seg8_collision_0800C7A8),
    SET_INT(oBehParams2ndByte, 2),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_floor_switch_hidden_objects_loop),
        CALL_NATIVE(load_object_collision_model),
    END_LOOP(),
};

extern void bhv_mb64_hidden_object_loop(void);
const BehaviorScript bhvMb64HiddenObject[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    LOAD_COLLISION_DATA(breakable_box_seg8_collision_08012D70),
    SET_FLOAT(oCollisionDistance, 300),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_hidden_object_loop),
    END_LOOP(),
};

extern void bhv_mb64_exclamation_box_init(void);
extern void bhv_mb64_exclamation_box_loop(void);
const BehaviorScript bhvMb64ExclamationBox[] = {
    BEGIN(OBJ_LIST_SURFACE),
    ID(id_bhvExclamationBox),
    OR_INT(oFlags, (OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_COLLISION_DATA(exclamation_box_outline_seg8_collision_08025F78),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    SET_FLOAT(oCollisionDistance, 300),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_exclamation_box_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_exclamation_box_loop),
    END_LOOP(),
};

extern void bhv_mb64_onoff_button_loop(void);
const BehaviorScript bhvMb64OnOffButton[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, (OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    LOAD_COLLISION_DATA(onoffbutton_collision),
    SET_FLOAT(oCollisionDistance, 300),
    SET_HOME(),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_onoff_button_loop),
    END_LOOP(),
};

extern void bhv_mb64_onoff_block_init(void);
extern void bhv_mb64_onoff_block_loop(void);
const BehaviorScript bhvMb64OnOffBlock[] = {
    BEGIN(OBJ_LIST_SURFACE),
    OR_INT(oFlags, OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE),
    LOAD_COLLISION_DATA(onoffblock_collision),
    SET_FLOAT(oCollisionDistance, 128),
    SET_HOME(),
    CALL_NATIVE(bhv_mb64_onoff_block_init),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_onoff_block_loop),
    END_LOOP(),
};

extern void bhv_mb64_pokey_update(void);
const BehaviorScript bhvMb64Pokey[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    DROP_TO_FLOOR(),
    SET_HOME(),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 60, /*Gravity*/ -400, /*Bounciness*/ 0, /*Drag strength*/ 1000, /*Friction*/ 1000, /*Buoyancy*/ 200, /*Unused*/ 0, 0),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_pokey_update),
    END_LOOP(),
};

extern void bhv_mb64_pokey_body_part_update(void);
const BehaviorScript bhvMb64PokeyBodyPart[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    SET_OBJ_PHYSICS(/*Wall hitbox radius*/ 60, /*Gravity*/ -400, /*Bounciness*/ 0, /*Drag strength*/ 1000, /*Friction*/ 1000, /*Buoyancy*/ 200, /*Unused*/ 0, 0),
    BILLBOARD(),
    BEGIN_LOOP(),
        CALL_NATIVE(bhv_mb64_pokey_body_part_update),
    END_LOOP(),
};

const BehaviorScript bhvMb64FirePiranhaPlantBig[] = {
    BEGIN(OBJ_LIST_GENACTOR),
    ID(id_bhvMb64FirePiranhaPlantBig),
    OR_INT(oFlags, (OBJ_FLAG_COMPUTE_ANGLE_TO_MARIO | OBJ_FLAG_COMPUTE_DIST_TO_MARIO | OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW | OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE)),
    SET_INT(oBehParams, MB64_FIRE_PIRANHA_BIG_BEH_PARAMS),
    GOTO(bhvFirePiranhaPlant + 1 + 1 + 1 + 1),
};
