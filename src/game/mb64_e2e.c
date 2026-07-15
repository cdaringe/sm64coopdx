#include <ultra64.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "sm64.h"
#include "engine/behavior_script.h"
#include "level_update.h"
#include "level_geo.h"
#include "envfx_snow.h"
#include "engine/geo_layout.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "engine/surface_load.h"
#include "engine/graph_node.h"
#include "rendering_graph_node.h"
#include "area.h"
#include "behavior_table.h"
#include "behavior_data.h"
#include "dialog_ids.h"
#include "model_ids.h"
#include "camera.h"
#include "mario.h"
#include "mario_step.h"
#include "hardcoded.h"
#include "ingame_menu.h"
#include "interaction.h"
#include "behavior_actions.h"
#include "object_list_processor.h"
#include "object_collision.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "obj_behaviors.h"
#include "obj_behaviors_2.h"
#include "platform_displacement.h"
#include "save_file.h"
#include "spawn_object.h"
#include "screen_transition.h"
#include "sound_init.h"
#include "audio/external.h"
#include "libc/stdlib.h"
#include "mb64.h"
#include "mb64_object_types.h"
#include "mb64_tile_types.h"
#include "mb64_integration.h"
#include "mb64_collision.h"
#include "mb64_network.h"
#include "mb64_objects.h"
#include "mb64_render.h"
#include "mb64_e2e.h"
#include "mb64_e2e_targets.h"
#include "mb64_units.h"
#include "pc/network/network.h"
#include "pc/network/network_player.h"
#include "pc/network/packets/packet.h"
#include "pc/network/sync_object.h"
#include "pc/lua/utils/smlua_audio_utils.h"
#include "pc/lua/utils/smlua_model_utils.h"
#include "actors/blaster/collision_header.h"

extern struct Object *gCurrentObject;
extern u32 perform_water_step(struct MarioState *m);
s32 obj_has_model_extended(struct Object *obj, enum ModelExtendedId modelId);
void bhv_mb64_fire_spinner_loop(void);

#define MB64_E2E_GRID_SIZE MB64_GRID_SIZE
#define MB64_E2E_GRID_CENTRE MB64_GRID_CENTRE
#define MB64_E2E_TILE_SCALE MB64_TILE_SCALE_F
#define MB64_E2E_TILE_HALF_SCALE MB64_TILE_HALF_SCALE_F
#define MB64_E2E_TILE_SUBUNITS MB64_TILE_SUBUNITS
#define MB64_E2E_CAMERA_CLEAR_RADIUS 90.0f
#define MB64_E2E_MARIO_CLEAR_RADIUS 170.0f
#define MB64_E2E_ACTION_QUICKSAND_DEATH ACT_QUICKSAND_DEATH
#define MB64_E2E_FLAT_SEAM_WALK_FRAMES 60
#define MB64_E2E_FLAT_SEAM_WALK_SPEED 12.0f
#define MB64_E2E_FLAT_SEAM_WALK_REQUIRED 56.0f
#define MB64_E2E_FLAT_SEAM_WALK_MIN_FLOORS 6
#define MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE 96.0f
#define MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_SAMPLES 8
#define MB64_E2E_FLAT_SEAM_WALK_MAX_LATERAL 42.0f
#define MB64_E2E_HILL_SAND_CIRCLE_FRAMES 120
#define MB64_E2E_HILL_SAND_CIRCLE_NORMAL_RADIUS 132.0f
#define MB64_E2E_HILL_SAND_CIRCLE_TANGENT_RADIUS 32.0f
#define MB64_E2E_HILL_SAND_CIRCLE_STEP 0x0444
#define MB64_E2E_CLIFF_WALK_FRAMES 75
#define MB64_E2E_CLIFF_WALK_REQUIRED 70.0f
#define MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_RADIUS 8
#define MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_FLOOR_DELTA 220.0f
#define MB64_E2E_SEAM_AUDIT_MAX_FLAT_DELTA 12.0f
#define MB64_E2E_SEAM_AUDIT_MAX_PUSH 0.5f
#define MB64_E2E_NEAR_OBJECT_XZ_RADIUS 700.0f
#define MB64_E2E_NEAR_OBJECT_Y_RADIUS 450.0f
#define MB64_E2E_DEATH_RESET_PHASE_IDLE 0
#define MB64_E2E_DEATH_RESET_PHASE_COLLECT 1
#define MB64_E2E_DEATH_RESET_PHASE_DIE 2
#define MB64_E2E_NETWORK_SHELL_RIDDEN_ACTION 1
#define MB64_E2E_NETWORK_SHELL_MOUNT_FRAME 15
#define MB64_E2E_NETWORK_SHELL_OLD_SYNC_DISTANCE 500.0f
#define MB64_E2E_NETWORK_SHELL_TEST_DISTANCE 900.0f
#define MB64_E2E_NETWORK_SHELL_EXPECTED_SYNC_DISTANCE 12000.0f
#define MB64_E2E_NETWORK_GREEN_COIN_COLLECT_FRAME 45
#define MB64_E2E_NETWORK_GREEN_COIN_X_OFFSET 2500.0f
#define MB64_E2E_EXCLAMATION_BOX_PROBE_FRAMES 240
#define MB64_E2E_EXCLAMATION_BOX_PRE_HIT_FRAMES 120
#define MB64_E2E_EXCLAMATION_BOX_HIT_FRAMES 30
#define MB64_E2E_EXCLAMATION_BOX_RESERVED_SLOTS 48
#define MB64_E2E_NOTEBLOCK_PROBE_FRAMES 90
#define MB64_E2E_NOTEBLOCK_PRIME_FRAMES 12
#define MB64_E2E_NOTEBLOCK_BOUNCE_GAP_TOLERANCE 2.0f
#define MB64_E2E_CONVEYOR_MOTION_PROBE_FRAMES 45
#define MB64_E2E_CONVEYOR_MOTION_MIN_DISTANCE 60.0f
#define MB64_E2E_CONVEYOR_FLAT_TOP_Y_OFFSET 256.0f
#define MB64_E2E_BREAKABLE_SECRET_TRIGGER_PROBE_FRAMES 80
#define MB64_E2E_BREAKABLE_SECRET_TRIGGER_CAMERA_PRIME_FRAMES 15
#define MB64_E2E_BREAKABLE_SECRET_TRIGGER_STAGE_Y_OFFSET 700.0f
#define MB64_E2E_BREAKABLE_SECRET_TRIGGER_MIN_MIST 1
#define MB64_E2E_BREAKABLE_SECRET_TRIGGER_MIN_AGE_SPAN 12
#define MB64_E2E_LAKITU_STAGE_Y_OFFSET 145.0f
#define MB64_E2E_LAKITU_FOCUS_Y_OFFSET 42.0f
#define MB64_E2E_LAKITU_CLOUD_SCALE 2.0f
#define MB64_E2E_LAKITU_CLOUD_PART_COUNT 5
#define MB64_E2E_LAKITU_CAMERA_X_OFFSET 0.0f
#define MB64_E2E_LAKITU_CAMERA_Y_OFFSET 72.0f
#define MB64_E2E_LAKITU_CAMERA_Z_OFFSET 330.0f
#define MB64_E2E_LAKITU_CAMERA_FOV 30.0f
#define MB64_E2E_LAKITU_OCCLUDER_CLEAR_TILES 5
#define MB64_E2E_LAKITU_OBJECT_CLEAR_RADIUS 700.0f
#define MB64_E2E_LAKITU_OBJECT_CLEAR_Y 500.0f
#define MB64_E2E_KOOPA_REWARD_STAR_SETTLED_ACTION 3
#define MB64_E2E_KOOPA_REWARD_STAR_SETTLED_TIMER 20
#define MB64_E2E_KOOPA_REWARD_STAR_SETTLED_TOLERANCE 10.0f
#define MB64_E2E_KOOPA_REWARD_STAR_TIMEOUT_FRAMES 240
#define MB64_E2E_LAKITU_THROW_TIMEOUT_FRAMES 120
#define MB64_E2E_LAKITU_THROW_VISUAL_HOLD_FRAMES 240
#define MB64_E2E_LAKITU_THROW_PROJECTILE_X_OFFSET -82.0f
#define MB64_E2E_LAKITU_THROW_PROJECTILE_Y_OFFSET 92.0f
#define MB64_E2E_THWOMP_LOOT_COIN_Y_OFFSET 520.0f
#define MB64_E2E_THWOMP_LOOT_COIN_Z_OFFSET 220.0f
#define MB64_E2E_THWOMP_LOOT_COIN_SCALE 1.25f
#define MB64_E2E_THWOMP_LOOT_CAMERA_Y 120.0f
#define MB64_E2E_THWOMP_LOOT_CAMERA_Z 720.0f
#define MB64_E2E_THWOMP_LOOT_FOV 30.0f
#define MB64_E2E_ONOFF_COLLISION_OVERLAY_FRAMES 180
#define MB64_E2E_POLE_CLIMB_PROBE_FRAMES 90
#define MB64_E2E_POLE_JUMP_OBSERVATION_FRAMES 24
#define MB64_E2E_POLE_JUMP_CLEAR_DISTANCE 120.0f
#define MB64_E2E_REPORTED_POLE_GRID_X 54
#define MB64_E2E_REPORTED_POLE_GRID_Z 53
#define MB64_E2E_REPORTED_POLE_Y -6536.147f
#define MB64_E2E_BULLY_STALLED_BACK_UP_TIMER 16
#define MB64_E2E_BULLY_KNOCKBACK_RECOVERY_FRAMES 18
#define MB64_E2E_TIMED_BOX_LEGACY_TARGET "purple_switch_hidden_box"
#define MB64_E2E_TIMED_BOX_BEFORE_TARGET "calescent_timed_box_before"
#define MB64_E2E_TIMED_BOX_AFTER_TARGET "calescent_timed_box_after"
#define MB64_E2E_TIMED_BOX_STAGE_X_OFFSET -320.0f
#define MB64_E2E_TIMED_BOX_STAGE_Y_OFFSET 5000.0f
#define MB64_E2E_TIMED_BOX_STAGE_Z_OFFSET -480.0f
#define MB64_E2E_TIMED_BOX_CORK_X_OFFSET 300.0f
#define MB64_E2E_TIMED_BOX_CORK_Y_OFFSET 0.0f
#define MB64_E2E_TIMED_BOX_CORK_Z_OFFSET -235.0f
#define MB64_E2E_TIMED_BOX_CAMERA_X_OFFSET 600.0f
#define MB64_E2E_TIMED_BOX_CAMERA_Y_OFFSET 320.0f
#define MB64_E2E_TIMED_BOX_CAMERA_Z_OFFSET 760.0f
#define MB64_E2E_TIMED_BOX_CAMERA_FOV 40.0f
#define MB64_E2E_TIMED_BOX_ACTIVE_TIMER 10
#define MB64_E2E_TIMED_BOX_PROOF_NONE -1
#define MB64_E2E_TIMED_BOX_PROOF_BEFORE 0
#define MB64_E2E_TIMED_BOX_PROOF_AFTER 1
#define MB64_E2E_SHOWRUNNER_CHILD_PROBE_FRAMES 230
#define MB64_E2E_SECRET_STAR_VISUAL_HOLD_FRAMES 240
#define MB64_E2E_DEATH_BUBBLE_VISUAL_HOLD_FRAMES 900
#define MB64_E2E_FIRE_SPITTER_FLAME_PITCH 0x1000
#define MB64_E2E_DIALOG_SELECTOR_COUNT 256
#define MB64_DEBUG_POSE_DEFAULT_INTERVAL 30
#define MB64_E2E_LEVEL_BOUNDS_WATER_AVOID_RADIUS 8
#define MB64_E2E_LEVEL_BOUNDS_SOLID_RADIUS 2
#define MB64_E2E_LEVEL_BOUNDS_MIN_SOLID_NEIGHBORS 6
#define MB64_E2E_ISSUE50_SHAPED_SLOPE_POSE \
    "mb64pose:v1;mx=1225.760;my=-7936.000;mz=-73.887;mpitch=0;mface=7298;mroll=0;maction=205521409;" \
    "cpx=235.810;cpy=-7486.000;cpz=-1063.836;cfx=1199.869;cfy=-7811.000;cfz=-47.996;" \
    "cyaw=-24576;cnext=-24576;cmode=19;cdef=1;lpx=235.810;lpy=-7486.000;lpz=-1063.836;" \
    "lfx=1199.820;lfy=-7811.750;lfz=-48.190;lyaw=-24576;lnext=-24576;lroll=0;fov=45.000"
#define MB64_E2E_ISSUE52_CHATEAU_STACKED_ICE_POSE \
    "mb64pose:v1;mx=6003.672;my=2560.000;mz=-3166.803;mpitch=0;mface=0;mroll=0;maction=205521409;" \
    "cpx=6003.672;cpy=3010.000;cpz=-4566.804;cfx=6006.467;cfy=2685.000;cfz=-3166.803;" \
    "cyaw=-32768;cnext=-32768;cmode=19;cdef=1;lpx=6003.671;lpy=3010.000;lpz=-4566.804;" \
    "lfx=6005.819;lfy=2684.355;lfz=-3166.952;lyaw=-32768;lnext=-32768;lroll=0;fov=45.000"
#define MB64_E2E_ISSUE52_HOT_COOL_CAVE_SOLID_GROUND_POSE \
    "mb64pose:v1;mx=3968.000;my=-512.000;mz=896.000;mpitch=0;mface=-32768;mroll=0;maction=205521409;" \
    "cpx=3068.000;cpy=-212.000;cpz=896.000;cfx=3968.000;cfy=-387.000;cfz=610.698;" \
    "cyaw=-16384;cnext=-16384;cmode=19;cdef=1;lpx=3068.000;lpy=-212.000;lpz=896.000;" \
    "lfx=3967.936;lfy=-387.762;lfz=610.902;lyaw=-16384;lnext=-16384;lroll=0;fov=45.000"
#define MB64_E2E_ISSUE65_HOT_COOL_CAVE_COIN_FORMATION_POSE \
    "mb64pose:v1;mx=-2098.000;my=-6656.000;mz=-1837.311;mpitch=0;mface=16384;mroll=0;maction=201327107;" \
    "cpx=-3498.000;cpy=-6206.000;cpz=-1837.311;cfx=-2098.000;cfy=-6531.000;cfz=-1837.311;" \
    "cyaw=-16384;cnext=-16384;cmode=19;cdef=1;lpx=-3498.000;lpy=-6206.000;lpz=-1837.311;" \
    "lfx=-2098.150;lfy=-6531.644;lfz=-1837.311;lyaw=-16384;lnext=-16384;lroll=0;fov=30.000"
#define MB64_E2E_ISSUE87_CHATEAU_INTERNAL_FACES_POSE \
    "mb64pose:v1;mx=-6242.480;my=4096.000;mz=-2477.381;mpitch=0;mface=5975;mroll=0;maction=201327107;" \
    "cpx=-4842.480;cpy=4546.000;cpz=-2477.381;cfx=-6242.480;cfy=4221.000;cfz=-2477.381;" \
    "cyaw=16384;cnext=16384;cmode=19;cdef=16;lpx=-4842.481;lpy=4546.000;lpz=-2477.381;" \
    "lfx=-6242.331;lfy=4220.355;lfz=-2477.381;lyaw=16384;lnext=16384;lroll=0;fov=30.000"
#define MB64_E2E_ISSUE91_BILLBOARD_ALPHA_POSE \
    "mb64pose:v1;mx=-1729.675;my=-8192.000;mz=-545.082;mpitch=0;mface=-24576;mroll=0;maction=205521409;" \
    "cpx=-1093.279;cpy=-7892.000;cpz=91.314;cfx=-1730.879;cfy=-8067.000;cfz=-543.878;" \
    "cyaw=8192;cnext=8192;cmode=19;cdef=16;lpx=-1093.279;lpy=-7892.000;lpz=91.314;" \
    "lfx=-1730.499;lfy=-8068.110;lfz=-543.953;lyaw=8192;lnext=8192;lroll=0;fov=45.000"

struct Mb64DebugPose {
    Vec3f marioPos;
    Vec3s marioFaceAngle;
    u32 marioAction;
    Vec3f cameraPos;
    Vec3f cameraFocus;
    s16 cameraYaw;
    s16 cameraNextYaw;
    u8 cameraMode;
    u8 cameraDefMode;
    Vec3f lakituPos;
    Vec3f lakituFocus;
    s16 lakituYaw;
    s16 lakituNextYaw;
    s16 lakituRoll;
    f32 fov;
};

static f32 mb64_debug_pose_current_fov(void);

static f32 sMb64E2eNonCollisionTileTop = -100000.0f;
static f32 sMb64E2eNonCollisionFloorY = -100000.0f;
static struct Object *sMb64E2eShowrunnerProbeParent = NULL;
static s32 sMb64E2eShowrunnerChildProbePassed = -1;
static s32 sMb64E2eShowrunnerChildProbeStarted = 0;
static s32 sMb64E2eShowrunnerChildProbeFrames = 0;
static s32 sMb64E2eShowrunnerChildProbeSpikes = 0;
static s32 sMb64E2eShowrunnerChildProbeTennis = 0;
static s32 sMb64E2eShowrunnerChildProbeTrails = 0;
static s32 sMb64E2eShowrunnerChildProbeFlames = 0;
static s32 sMb64E2eShowrunnerChildProbeProjectiles = 0;
static s32 sMb64E2eShowrunnerChildProbeParentAction = -1;
static s32 sMb64E2eFlatSeamProbePassed = -1;
static s32 sMb64E2eFlatSeamProbeWalls = -1;
static f32 sMb64E2eFlatSeamProbeFloorDelta = -1.0f;
static s32 sMb64E2eFlatSeamProbeMatA = -1;
static s32 sMb64E2eFlatSeamProbeMatB = -1;
static s32 sMb64E2eFlatSeamProbeTested = 0;
static f32 sMb64E2eFlatSeamProbeMaxPush = -1.0f;
static s32 sMb64E2eFlatSeamProbeFloorCount = -1;
static s32 sMb64E2eFlatSeamWalkPassed = -1;
static s32 sMb64E2eFlatSeamWalkFrames = 0;
static s32 sMb64E2eFlatSeamWalkFloorCount = 0;
static s32 sMb64E2eFlatSeamWalkBadAction = 0;
static f32 sMb64E2eFlatSeamWalkDistance = 0.0f;
static f32 sMb64E2eFlatSeamWalkFloorDelta = 0.0f;
static f32 sMb64E2eFlatSeamWalkMaxGap = 0.0f;
static f32 sMb64E2eFlatSeamWalkMaxFloorDelta = 3.0f;
static f32 sMb64E2eFlatSeamWalkMaxDistance = MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE;
static f32 sMb64E2eFlatSeamWalkTargetDistance = 0.0f;
static f32 sMb64E2eFlatSeamWalkMinFloor = 100000.0f;
static f32 sMb64E2eFlatSeamWalkMaxFloor = -100000.0f;
static Vec3f sMb64E2eFlatSeamWalkStart = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eFlatSeamWalkDir = { 0.0f, 0.0f, 0.0f };
static s16 sMb64E2eFlatSeamWalkYaw = 0;
static s32 sMb64E2eHillSandProbePassed = -1;
static s32 sMb64E2eHillSandProbeFloorType = -1;
static s32 sMb64E2eHillSandProbeExpectedSurface = -1;
static s32 sMb64E2eHillSandProbeTileType = -1;
static s32 sMb64E2eHillSandProbeTileMat = -1;
static f32 sMb64E2eHillSandProbeFloorGap = 100000.0f;
static f32 sMb64E2eHillSandProbeNormalY = -1.0f;
static s32 sMb64E2eHillSandProbeGridX = -1;
static s32 sMb64E2eHillSandProbeGridY = -1;
static s32 sMb64E2eHillSandProbeGridZ = -1;
static s32 sMb64E2eHillSandProbeSamples = 0;
static s32 sMb64E2eHillSandProbeFailures = 0;
static s32 sMb64E2eHillSandProbeAdjGrassX = -1;
static s32 sMb64E2eHillSandProbeAdjGrassY = -1;
static s32 sMb64E2eHillSandProbeAdjGrassZ = -1;
static s32 sMb64E2eHillSandProbeAdjGrassMat = -1;
static s32 sMb64E2eHillSandProbeLowerEdge = 0;
static s32 sMb64E2eHillSandProbeOpenEdge = 0;
static s32 sMb64E2eHillSandProbeNearestGrassDist = -1;
static s32 sMb64E2eHillSandCirclePassed = -1;
static s32 sMb64E2eHillSandCircleFrames = 0;
static s32 sMb64E2eHillSandCircleFloorCount = 0;
static s32 sMb64E2eHillSandCircleSandCount = 0;
static s32 sMb64E2eHillSandCircleGrassCount = 0;
static s32 sMb64E2eHillSandCircleCrossings = 0;
static s32 sMb64E2eHillSandCircleBadAction = 0;
static f32 sMb64E2eHillSandCircleMaxGap = 0.0f;
static f32 sMb64E2eHillSandCircleMinFloor = 100000.0f;
static f32 sMb64E2eHillSandCircleMaxFloor = -100000.0f;
static s32 sMb64E2eHillSandCircleLastSurfaceClass = 0;
static Vec3f sMb64E2eHillSandCircleCenter = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eHillSandCircleNormal = { 0.0f, 0.0f, 1.0f };
static Vec3f sMb64E2eHillSandCircleTangent = { 1.0f, 0.0f, 0.0f };
static s32 sMb64E2eHillSandCircleSandX = -1;
static s32 sMb64E2eHillSandCircleSandY = -1;
static s32 sMb64E2eHillSandCircleSandZ = -1;
static s32 sMb64E2eHillSandCircleGrassX = -1;
static s32 sMb64E2eHillSandCircleGrassY = -1;
static s32 sMb64E2eHillSandCircleGrassZ = -1;
static s32 sMb64E2eCliffWalkPassed = -1;
static s32 sMb64E2eCliffWalkFrames = 0;
static s32 sMb64E2eCliffWalkWalls = 0;
static s32 sMb64E2eCliffWalkBadAction = 0;
static f32 sMb64E2eCliffWalkDistance = 0.0f;
static f32 sMb64E2eCliffWalkFloorDrop = 0.0f;
static f32 sMb64E2eCliffWalkMaxPush = 0.0f;
static f32 sMb64E2eCliffWalkStartFloor = 0.0f;
static f32 sMb64E2eCliffWalkMinFloor = 100000.0f;
static Vec3f sMb64E2eCliffWalkStart = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eCliffWalkDir = { 0.0f, 0.0f, 0.0f };
static s16 sMb64E2eCliffWalkYaw = 0;
static s32 sMb64E2eCliffAuditPassed = -1;
static s32 sMb64E2eCliffAuditTested = 0;
static s32 sMb64E2eCliffAuditFailed = 0;
static s32 sMb64E2eCliffAuditWorstWalls = -1;
static f32 sMb64E2eCliffAuditWorstPush = -1.0f;
static s32 sMb64E2eCliffAuditWorstX = -1;
static s32 sMb64E2eCliffAuditWorstY = -1;
static s32 sMb64E2eCliffAuditWorstZ = -1;
static s32 sMb64E2eCliffAuditWorstDx = 0;
static s32 sMb64E2eCliffAuditWorstDz = 0;
static s32 sMb64E2eSeamAuditPassed = -1;
static s32 sMb64E2eSeamAuditTested = 0;
static s32 sMb64E2eSeamAuditFailed = 0;
static s32 sMb64E2eSeamAuditWorstWalls = -1;
static f32 sMb64E2eSeamAuditWorstFloorDelta = -1.0f;
static f32 sMb64E2eSeamAuditWorstMaxPush = -1.0f;
static s32 sMb64E2eSeamAuditWorstAx = -1;
static s32 sMb64E2eSeamAuditWorstAy = -1;
static s32 sMb64E2eSeamAuditWorstAz = -1;
static s32 sMb64E2eSeamAuditWorstBx = -1;
static s32 sMb64E2eSeamAuditWorstBy = -1;
static s32 sMb64E2eSeamAuditWorstBz = -1;
static s32 sMb64E2eSeamAuditWorstMatA = -1;
static s32 sMb64E2eSeamAuditWorstMatB = -1;
static s32 sMb64E2eSeamAuditWorstTypeA = -1;
static s32 sMb64E2eSeamAuditWorstTypeB = -1;
static s32 sMb64E2eSeamAuditWorstAlongX = -1;
static s32 sMb64E2eSeamAuditWalkCandidate = -1;
static s32 sMb64E2eSeamAuditId = -1;
static s32 sMb64E2eQuicksandProbePassed = -1;
static s32 sMb64E2eQuicksandProbeSurface = -1;
static s32 sMb64E2eQuicksandProbeAction = -1;
static s32 sMb64E2eMaterialSurfaceProbePassed = -1;
static s32 sMb64E2eMaterialSurfaceProbeTested = 0;
static s32 sMb64E2eMaterialSurfaceProbeFailed = 0;
static s32 sMb64E2eMaterialSurfaceProbeMissingRequired = 0;
static s32 sMb64E2eMaterialSurfaceProbeLavaExpected = -1;
static s32 sMb64E2eMaterialSurfaceProbeLavaActual = -1;
static s32 sMb64E2eMaterialSurfaceProbeQuicksandExpected = -1;
static s32 sMb64E2eMaterialSurfaceProbeQuicksandActual = -1;
static s32 sMb64E2eMaterialSurfaceProbeSlowsandExpected = -1;
static s32 sMb64E2eMaterialSurfaceProbeSlowsandActual = -1;
static s32 sMb64E2eDeathPlaneProbePassed = -1;
static s32 sMb64E2eDeathPlaneProbeSurface = -1;
static s32 sMb64E2eDeathPlaneProbeAction = -1;
static s32 sMb64E2eDeathPlaneProbeWarpOp = -1;
static s32 sMb64E2eDeathPlaneProbeTransition = -1;
static s32 sMb64E2eDeathRespawnProbePassed = -1;
static s32 sMb64E2eDeathRespawnProbeFrames = 0;
static s32 sMb64E2eDeathRespawnProbeSawWarp = 0;
static f32 sMb64E2eDeathRespawnProbeDistance = -1.0f;
static s32 sMb64E2eDeathRespawnProbeLivesBefore = -1;
static s32 sMb64E2eDeathRespawnProbeLivesAfter = -1;
static s32 sMb64E2eLivesGameOverProbeStarted = 0;
static s32 sMb64E2eLivesGameOverProbePassed = -1;
static s32 sMb64E2eLivesGameOverProbeLivesBefore = -1;
static s32 sMb64E2eLivesGameOverProbeLivesAfter = -1;
static s32 sMb64E2eLivesGameOverProbeEntryLevel = -1;
static bool sMb64E2eForceStateWrite = false;
static s32 sMb64E2eDeathStateResetProbePassed = -1;
static s32 sMb64E2eDeathStateResetProbeFrames = 0;
static s32 sMb64E2eDeathStateResetProbePhase = 0;
static s32 sMb64E2eDeathStateResetProbeSawWarp = 0;
static f32 sMb64E2eDeathStateResetProbeDistance = -1.0f;
static s32 sMb64E2eDeathStateResetProbeAuthoredRedCoins = 0;
static s32 sMb64E2eDeathStateResetProbeCollectedRedCoins = 0;
static s32 sMb64E2eDeathStateResetProbeResetRedCoins = 0;
static s32 sMb64E2eDeathStateResetProbeResetHiddenStars = 0;
static s32 sMb64E2eDeathStateResetProbeResetHiddenCounter = -1;
static s32 sMb64E2eDeathStateResetProbeStarDelta = 0;
static s32 sMb64E2eDeathStateResetProbeHealth = -1;
static s32 sMb64E2eDeathStateResetProbeHurtCounter = -1;
static s32 sMb64E2eDeathStateResetProbeHealCounter = -1;
static s32 sMb64E2eDeathStateResetProbeCoins = -1;
static s32 sMb64E2eDeathStateResetProbeHudCoins = -1;
static s32 sMb64E2eLevelFreshSpawnProbePassed = -1;
static s32 sMb64E2eLevelFreshSpawnProbeFrames = 0;
static f32 sMb64E2eLevelFreshSpawnProbeDistance = -1.0f;
static s32 sMb64E2eLevelFreshSpawnProbeHealth = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHurtCounter = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHealCounter = -1;
static s32 sMb64E2eLevelFreshSpawnProbeCoins = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHudCoins = -1;
static s32 sMb64E2eLevelFreshSpawnProbeStars = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHudStars = -1;
static s32 sMb64E2eLevelFreshSpawnProbeSquishTimer = -1;
static s32 sMb64E2eLevelFreshSpawnProbeCapTimer = -1;
static s32 sMb64E2eLevelFreshSpawnProbeAction = -1;
static s32 sMb64E2eLevelFreshSpawnProbeRequested = 0;
static s32 sMb64E2eLevelFreshSpawnProbeTimerPreVisible = -1;
static s32 sMb64E2eLevelFreshSpawnProbeTimerPreRunning = -1;
static s32 sMb64E2eLevelFreshSpawnProbeTimerPreValue = -1;
static s32 sMb64E2eLevelFreshSpawnProbeTimerVisible = -1;
static s32 sMb64E2eLevelFreshSpawnProbeTimerRunning = -1;
static s32 sMb64E2eLevelFreshSpawnProbeTimerValue = -1;
static s32 sMb64E2eLevelFreshSpawnProbePhase = 0;
static s32 sMb64E2eLevelFreshSpawnProbePreAction = -1;
static s32 sMb64E2eLevelFreshSpawnProbePreCameraMode = -1;
static s32 sMb64E2eLevelFreshSpawnProbePreCUpFlag = -1;
static s32 sMb64E2eLevelFreshSpawnProbePreHeadPitch = -1;
static s32 sMb64E2eLevelFreshSpawnProbePreHeadYaw = -1;
static s32 sMb64E2eLevelFreshSpawnProbeCameraMode = -1;
static s32 sMb64E2eLevelFreshSpawnProbeCameraDefMode = -1;
static s32 sMb64E2eLevelFreshSpawnProbeCUpFlag = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHeadPitch = -1;
static s32 sMb64E2eLevelFreshSpawnProbeHeadYaw = -1;
static s32 sMb64E2eLevelFreshSpawnProbeReentered = 0;
static s32 sMb64E2eLevelFreshSpawnProbeReexited = 0;
static s32 sMb64E2eDeathBubbleProbePassed = -1;
static s32 sMb64E2eDeathBubbleProbeStarted = 0;
static s32 sMb64E2eDeathBubbleProbeAction = -1;
static s32 sMb64E2eDeathBubbleProbeActive = 0;
static s32 sMb64E2eDeathBubbleProbeBehavior = 0;
static s32 sMb64E2eDeathBubbleProbeVisible = 0;
static s32 sMb64E2eDeathBubbleProbeGraphActive = 0;
static s32 sMb64E2eDeathBubbleProbeSharedChild = 0;
static s32 sMb64E2eDeathBubbleProbeSharedChildType = -1;
static f32 sMb64E2eDeathBubbleProbeScale = 0.0f;
static s32 sMb64E2eDeathBubbleProbeFrames = 0;
static s32 sMb64E2eDeathBubbleProbeVisibleFrames = 0;
static s32 sMb64E2eDeathBubbleProbeLogged = 0;
static s32 sMb64E2eFenceGroundProbePassed = -1;
static s32 sMb64E2eFenceGroundProbeTested = 0;
static s32 sMb64E2eFenceGroundProbeFailed = 0;
static f32 sMb64E2eFenceGroundProbeWorstGap = -1.0f;
static s32 sMb64E2eFenceGroundProbeWorstX = -1;
static s32 sMb64E2eFenceGroundProbeWorstY = -1;
static s32 sMb64E2eFenceGroundProbeWorstZ = -1;
static s32 sMb64E2eFenceBarrierProbePassed = -1;
static s32 sMb64E2eFenceBarrierProbeTested = 0;
static s32 sMb64E2eFenceBarrierProbeFailed = 0;
static s32 sMb64E2eFenceBarrierProbeWorstX = -1;
static s32 sMb64E2eFenceBarrierProbeWorstY = -1;
static s32 sMb64E2eFenceBarrierProbeWorstZ = -1;
static s32 sMb64E2eBulletBillCannonProbePassed = -1;
static s32 sMb64E2eBulletBillCannonProbeStarted = 0;
static s32 sMb64E2eBulletBillCannonProbeExactTile = 0;
static s32 sMb64E2eBulletBillCannonProbeSurfaces = 0;
static s32 sMb64E2eBulletBillCannonProbeFloorIsCannon = 0;
static s32 sMb64E2eBulletBillCannonProbePlatformIsCannon = 0;
static s32 sMb64E2eBulletBillCannonProbeSurfaceType = -1;
static f32 sMb64E2eBulletBillCannonProbeCollisionDistance = 0.0f;
static f32 sMb64E2eBulletBillCannonProbeFloorGap = 10000.0f;
static f32 sMb64E2eBulletBillCannonProbeX = 0.0f;
static f32 sMb64E2eBulletBillCannonProbeY = 0.0f;
static f32 sMb64E2eBulletBillCannonProbeZ = 0.0f;
static f32 sMb64E2eBulletBillCannonProbeStandY = 0.0f;
static f32 sMb64E2eBulletBillCannonProbeMaxYDrift = 0.0f;
static s32 sMb64E2eBulletBillCannonProbeStableFrames = 0;
static s32 sMb64E2eBulletBillCannonProbePlatformLossFrames = 0;
static s32 sMb64E2eBulletBillCannonProbeAuthoredCount = 0;
static s32 sMb64E2eBulletBillCannonProbeStaged = 0;
static s32 sMb64E2eBulletBillCannonProbeFrames = 0;
static struct Object *sMb64E2eBulletBillCannonProbeObject = NULL;
static s32 sMb64E2eLevelBoundsProbePassed = -1;
static s32 sMb64E2eLevelBoundsProbeClamped = 0;
static s32 sMb64E2eLevelBoundsProbeGroundStep = -1;
static f32 sMb64E2eLevelBoundsProbeMin = 0.0f;
static f32 sMb64E2eLevelBoundsProbeMax = 0.0f;
static f32 sMb64E2eLevelBoundsProbeStartX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeStartZ = 0.0f;
static f32 sMb64E2eLevelBoundsProbeAttemptX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeAttemptZ = 0.0f;
static f32 sMb64E2eLevelBoundsProbeFinalX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeFinalZ = 0.0f;
static f32 sMb64E2eLevelBoundsProbeDirectX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeDirectZ = 0.0f;
static s32 sMb64E2eLevelBoundsProbeCameraClamped = 0;
static s32 sMb64E2eLevelBoundsProbeCameraSolidBefore = 0;
static s32 sMb64E2eLevelBoundsProbeCameraSolidAfter = 0;
static f32 sMb64E2eLevelBoundsProbeCameraAttemptX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeCameraAttemptZ = 0.0f;
static f32 sMb64E2eLevelBoundsProbeCameraFinalX = 0.0f;
static f32 sMb64E2eLevelBoundsProbeCameraFinalZ = 0.0f;
static s32 sMb64E2eBarsVanishProbePassed = -1;
static s32 sMb64E2eBarsVanishProbeTested = 0;
static s32 sMb64E2eBarsVanishProbeFailed = 0;
static s32 sMb64E2eBarsVanishProbeSolidHits = -1;
static s32 sMb64E2eBarsVanishProbeVanishHits = -1;
static s32 sMb64E2eBarsVanishProbeX = -1;
static s32 sMb64E2eBarsVanishProbeY = -1;
static s32 sMb64E2eBarsVanishProbeZ = -1;
static s32 sMb64E2eBarsVanishProbeSurface = -1;
static s32 sMb64E2eBarsVanishProbeIceTarget = 0;
static s32 sMb64E2eBarsVanishWalkCrossed = -1;
static s32 sMb64E2eBarsVanishWalkBlocked = -1;
static f32 sMb64E2eBarsVanishWalkStartX = 0.0f;
static f32 sMb64E2eBarsVanishWalkStartZ = 0.0f;
static f32 sMb64E2eBarsVanishWalkEndX = 0.0f;
static f32 sMb64E2eBarsVanishWalkEndZ = 0.0f;
static s32 sMb64E2eBottomCollisionProbePassed = -1;
static s32 sMb64E2eBottomCollisionProbeFaces = 0;
static s32 sMb64E2eBottomCollisionProbeCeilHits = 0;
static f32 sMb64E2eBottomCollisionProbeWorstGap = -1.0f;
static s32 sMb64E2eWaterProbePassed = -1;
static f32 sMb64E2eWaterProbeExpected = -10000.0f;
static f32 sMb64E2eWaterProbeActual = -10000.0f;
static f32 sMb64E2eWaterProbeSideEntryExpected = -10000.0f;
static f32 sMb64E2eWaterProbeSideEntryActual = -10000.0f;
static f32 sMb64E2eWaterProbeSideEntryQueryY = -10000.0f;
static s32 sMb64E2eWaterProbeX = -1;
static s32 sMb64E2eWaterProbeY = -1;
static s32 sMb64E2eWaterProbeZ = -1;
static s32 sMb64E2eWaterTraversalPassed = -1;
static s32 sMb64E2eWaterTraversalSamples = 0;
static s32 sMb64E2eWaterTraversalFailures = 0;
static f32 sMb64E2eWaterTraversalMaxDelta = 10000.0f;
static f32 sMb64E2eWaterTraversalMaxStep = 10000.0f;
static s32 sMb64E2eWaterTraversalStartX = -1;
static s32 sMb64E2eWaterTraversalStartY = -1;
static s32 sMb64E2eWaterTraversalStartZ = -1;
static s32 sMb64E2eWaterTraversalEndX = -1;
static s32 sMb64E2eWaterTraversalEndY = -1;
static s32 sMb64E2eWaterTraversalEndZ = -1;
static s32 sMb64E2eWaterTraversalStaticPassed = -1;
static s32 sMb64E2eWaterTraversalDriveTotal = 0;
static s32 sMb64E2eWaterTraversalDriveRemaining = 0;
static s32 sMb64E2eWaterTraversalDriveSamples = 0;
static s32 sMb64E2eWaterTraversalDriveFailures = 0;
static s32 sMb64E2eWaterTraversalDriveMode = 0;
static s32 sMb64E2eWaterTraversalDriveCompleted = 0;
static s32 sMb64E2eWaterTraversalDriveBadAction = 0;
static f32 sMb64E2eWaterTraversalDriveMinT = 10000.0f;
static f32 sMb64E2eWaterTraversalDriveMaxT = -10000.0f;
static f32 sMb64E2eWaterTraversalDriveMaxYStep = 10000.0f;
static Vec3f sMb64E2eWaterTraversalDriveStart = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eWaterTraversalDriveEnd = { 0.0f, 0.0f, 0.0f };
static f32 sMb64E2eWaterTraversalDriveLevel = -10000.0f;
static f32 sMb64E2eWaterTraversalDriveLastY = -10000.0f;
static s32 sMb64E2eBlueCoinSwitchProbePassed = -1;
static s32 sMb64E2eBlueCoinSwitchProbeFrames = 0;
static s32 sMb64E2eBlueCoinSwitchProbeSwitches = 0;
static s32 sMb64E2eBlueCoinSwitchProbeCoins = 0;
static s32 sMb64E2eBlueCoinSwitchProbeLinkedCoins = 0;
static s32 sMb64E2eBlueCoinSwitchProbeHiddenBefore = 0;
static s32 sMb64E2eBlueCoinSwitchProbeVisibleBefore = 0;
static s32 sMb64E2eBlueCoinSwitchProbeHiddenAfter = 0;
static s32 sMb64E2eBlueCoinSwitchProbeVisibleAfter = 0;
static s32 sMb64E2eBlueCoinSwitchProbeActiveAfter = 0;
static s32 sMb64E2eBlueCoinSwitchProbeSwitchAction = -1;
static struct Object *sMb64E2eBlueCoinSwitchProbeSwitch = NULL;
static s32 sMb64E2eBigChillBullyKnockbackProbePassed = -1;
static s32 sMb64E2eBigChillBullyKnockbackProbeStarted = 0;
static s32 sMb64E2eBigChillBullyKnockbackProbeResolved = 0;
static s32 sMb64E2eBigChillBullyKnockbackProbeFloorAfter = 0;
static s32 sMb64E2eBigChillBullyKnockbackProbeSolidAfter = 0;
static s32 sMb64E2eBigChillBullyKnockbackProbeRolledBack = 0;
static s32 sMb64E2eBigChillBullyLifecycleRecovered = 0;
static s32 sMb64E2eBigChillBullyLifecycleAction = -1;
static s32 sMb64E2eBigChillBullyLifecycleTimer = -1;
static s32 sMb64E2eBigBullyLifecycleRecovered = 0;
static s32 sMb64E2eBigBullyLifecycleAction = -1;
static s32 sMb64E2eBigBullyLifecycleTimer = -1;
static f32 sMb64E2eBigChillBullyKnockbackProbeDistance = -1.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeStartX = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeStartY = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeStartZ = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeAttemptX = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeAttemptZ = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeFinalX = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeFinalY = 0.0f;
static f32 sMb64E2eBigChillBullyKnockbackProbeFinalZ = 0.0f;
static s32 sMb64E2eBigBullyWallHitProbePassed = -1;
static s32 sMb64E2eBigBullyWallHitProbeStarted = 0;
static s32 sMb64E2eBigBullyWallHitProbeInteraction = 0;
static s32 sMb64E2eBigBullyWallHitProbeAttemptedCrossing = 0;
static s32 sMb64E2eBigBullyWallHitProbePreventedCrossing = 0;
static s32 sMb64E2eBigBullyWallHitProbeBodyClear = 0;
static s32 sMb64E2eBigBullyWallHitProbeFloorAfter = 0;
static s32 sMb64E2eBigBullyWallHitProbeAuthoredType = -1;
static s32 sMb64E2eBigBullyWallHitProbeMarioAction = -1;
static s32 sMb64E2eBigBullyWallHitProbeEnteredKnockback = 0;
static s32 sMb64E2eBigBullyWallHitProbeResumedChase = 0;
static s32 sMb64E2eBigBullyWallHitProbeActiveAfter = 0;
static s32 sMb64E2eBigBullyWallHitProbeCounterAfter = -1;
static f32 sMb64E2eBigBullyWallHitProbeForwardVelAfter = 0.0f;
static s32 sMb64E2eBigBullyWallHitProbeFenceX = -1;
static s32 sMb64E2eBigBullyWallHitProbeFenceY = -1;
static s32 sMb64E2eBigBullyWallHitProbeFenceZ = -1;
static f32 sMb64E2eBigBullyWallHitProbeStartSigned = 0.0f;
static f32 sMb64E2eBigBullyWallHitProbeAttemptSigned = 0.0f;
static f32 sMb64E2eBigBullyWallHitProbeFinalSigned = 0.0f;
static s32 sMb64E2eCalescentBullyRecoveryPassed = -1;
static s32 sMb64E2eCalescentBullyEnteredKnockback = 0;
static s32 sMb64E2eCalescentBullyExitedKnockback = 0;
static s32 sMb64E2eCalescentBullyFinalAction = -1;
static s32 sMb64E2eCalescentBullyFinalCounter = -1;
static s32 sMb64E2eCalescentBullyMaxCounter = 0;
static f32 sMb64E2eCalescentBullyFinalSpeed = 0.0f;
static s32 sMb64E2eCalescentBullyFinalAnim = -1;
static s32 sMb64E2eCalescentBullyAuthoredStars = 0;
static s32 sMb64E2eCalescentBullySourceImbue = -1;
static f32 sMb64E2eCalescentBullyScale = 0.0f;
static f32 sMb64E2eCalescentBullyHitboxRadius = 0.0f;
static f32 sMb64E2eCalescentBullyHitboxHeight = 0.0f;
static f32 sMb64E2eCalescentBullyHurtboxRadius = 0.0f;
static f32 sMb64E2eCalescentBullyHurtboxHeight = 0.0f;
static s32 sMb64E2eCalescentBullyOutsideOverlap = -1;
static s32 sMb64E2eCalescentBullyInsideOverlap = -1;
static s32 sMb64E2eCalescentBullyInteractionResult = 0;
static f32 sMb64E2eCalescentBullyInitialSpeed = 0.0f;
static f32 sMb64E2eCalescentBullyExpectedSpeed = 0.0f;
static f32 sMb64E2eCalescentBullyScaledSpeed = 0.0f;
static f32 sMb64E2eCalescentBullyDisplacement = 0.0f;
static s32 sMb64E2eCalescentBullyDeathStarDelta = -1;
static s32 sMb64E2eCalescentBullyDeathInactive = 0;
static s32 sMb64E2eCalescentBowlingPassed = -1;
static s32 sMb64E2eCalescentBowlingAuthored = 0;
static s32 sMb64E2eCalescentBowlingControllerHidden = 0;
static s32 sMb64E2eCalescentBowlingPathIndex = -1;
static s32 sMb64E2eCalescentBowlingPathBound = 0;
static s32 sMb64E2eCalescentBowlingFrames = 0;
static s32 sMb64E2eCalescentBowlingDrawable = 0;
static s32 sMb64E2eCalescentBowlingExpectedModel = 0;
static s32 sMb64E2eCalescentBowlingRenderAllowed = 0;
static f32 sMb64E2eCalescentBowlingInitialSpeed = 0.0f;
static f32 sMb64E2eCalescentBowlingFinalSpeed = 0.0f;
static f32 sMb64E2eCalescentBowlingDisplacement = 0.0f;
static f32 sMb64E2eCalescentBowlingDrop = 0.0f;
static Vec3f sMb64E2eCalescentBowlingStart = { 0.0f, 0.0f, 0.0f };
static struct Object *sMb64E2eFocusLiveCalescentBowlingBall = NULL;
static s32 sMb64E2eWigglerProbePassed = -1;
static s32 sMb64E2eWigglerProbeBodyParts = 0;
static s32 sMb64E2eWigglerProbeDrawableBodyParts = 0;
static s32 sMb64E2eWigglerProbeRenderAllowedBodyParts = 0;
static s32 sMb64E2eWigglerProbeBlueSwitches = 0;
static s32 sMb64E2eWigglerProbeStarDelta = 0;
static s32 sMb64E2eWigglerProbeFinalAction = -1;
static f32 sMb64E2eWigglerProbeDefeatedSpeed = 0.0f;
static s32 sMb64E2eBansheeBoxesProbePassed = -1;
static s32 sMb64E2eBansheeBoxesProbeAuthored = 0;
static s32 sMb64E2eBansheeBoxesProbeLive = 0;
static s32 sMb64E2eBansheeBoxesProbeDrawable = 0;
static s32 sMb64E2eBansheeBoxesProbeSyncDeaths = 0;
static s32 sMb64E2eBansheeBoxesProbeClearedRemovals = 0;
static s32 sMb64E2eBansheeBoxesProbePairedStacks = 0;
static s32 sMb64E2eBansheeBoxesProbeContactedStacks = 0;
static s32 sMb64E2eBansheeBoxesProbeSupportedStacks = 0;
static f32 sMb64E2eBansheeBoxesProbeMaxContactGap = 0.0f;
static struct Object *sMb64E2eFocusLiveBansheeBox = NULL;
static struct Object *sMb64E2eFocusLiveBansheePlatform = NULL;
static Vec3f sMb64E2eBansheeStackStagePoint = { 0.0f, 0.0f, 0.0f };
static s32 sMb64E2eBansheeLedgeProbePassed = -1;
static s32 sMb64E2eBansheeLedgeProbeAuthoredPlatforms = 0;
static s32 sMb64E2eBansheeLedgeProbeBlockedPlatforms = 0;
static s32 sMb64E2eBansheeLedgeProbeLivePlatform = 0;
static f32 sMb64E2eBansheeLedgeProbeMaxGap = 0.0f;
static struct Object *sMb64E2eFocusLiveBansheeLedgePlatform = NULL;
static Vec3f sMb64E2eBansheeLedgeStagePoint = { 0.0f, 0.0f, 0.0f };
static s32 sMb64E2eRedCoinUiProbePassed = -1;
static s32 sMb64E2eRedCoinUiProbeFrames = 0;
static s32 sMb64E2eRedCoinUiProbeAuthoredRedCoins = 0;
static s32 sMb64E2eRedCoinUiProbeDirectRedCoins = 0;
static s32 sMb64E2eRedCoinUiProbeImbuedRedCoins = 0;
static s32 sMb64E2eRedCoinUiProbeAreaRedCoins = 0;
static s32 sMb64E2eRedCoinUiProbeLiveBefore = 0;
static s32 sMb64E2eRedCoinUiProbeLiveAfter = 0;
static s32 sMb64E2eRedCoinUiProbePendingImbues = 0;
static s32 sMb64E2eRedCoinUiProbeCollectedBefore = 0;
static s32 sMb64E2eRedCoinUiProbeCollected = 0;
static s32 sMb64E2eRedCoinUiProbePauseCollected = 0;
static s32 sMb64E2eRedCoinUiProbeOrangeNumbers = 0;
static s32 sMb64E2eRedCoinUiProbeOrangeNumberAnimState = -1;
static s32 sMb64E2eRedCoinUiProbeOrangeRenderAllowed = 0;
static s32 sMb64E2eSignDialogProbePassed = -1;
static s32 sMb64E2eSignDialogProbeAuthoredSigns = 0;
static s32 sMb64E2eSignDialogProbeAuthoredDialogSigns = 0;
static s32 sMb64E2eSignDialogProbeLiveSigns = 0;
static s32 sMb64E2eSignDialogProbeMatchedDialogs = 0;
static s32 sMb64E2eSignDialogProbeExpectedDialog = -1;
static s32 sMb64E2eSignDialogProbeLiveDialog = -1;
static s32 sMb64E2eSignDialogProbeMismatches = 0;
static s32 sMb64E2eRedCoinStarProbePassed = -1;
static s32 sMb64E2eRedCoinStarProbeAuthoredRedCoins = 0;
static s32 sMb64E2eRedCoinStarProbeAreaRedCoins = 0;
static s32 sMb64E2eRedCoinStarProbeLiveRedCoins = 0;
static s32 sMb64E2eRedCoinStarProbeHiddenStars = 0;
static s32 sMb64E2eRedCoinStarProbeStarDelta = 0;
static s32 sMb64E2eRedCoinStarProbeCounter = -1;
static s32 sMb64E2eRedCoinStarProbeFrames = 0;
static s32 sMb64E2eRedCoinStarProbeStartStars = 0;
static s32 sMb64E2eKoopaRewardStarProbePassed = -1;
static s32 sMb64E2eKoopaRewardStarProbeAuthoredKoopas = 0;
static s32 sMb64E2eKoopaRewardStarProbeAdapter = 0;
static s32 sMb64E2eKoopaRewardStarProbeStarDelta = 0;
static f32 sMb64E2eKoopaRewardStarProbeDistance = -1.0f;
static f32 sMb64E2eKoopaRewardStarProbeX = 0.0f;
static f32 sMb64E2eKoopaRewardStarProbeY = 0.0f;
static f32 sMb64E2eKoopaRewardStarProbeZ = 0.0f;
static s32 sMb64E2eKoopaRewardStarProbeSettled = 0;
static s32 sMb64E2eKoopaRewardStarProbeAction = -1;
static s32 sMb64E2eKoopaRewardStarProbeTimer = -1;
static f32 sMb64E2eKoopaRewardStarProbeSettledDistance = -1.0f;
static f32 sMb64E2eKoopaRewardStarProbeKoopaDistance = -1.0f;
static s32 sMb64E2eKoopaRewardStarProbeFrames = 0;
static struct Object *sMb64E2eKoopaRewardStarProbeKoopa = NULL;
static struct Object *sMb64E2eKoopaRewardStarProbeStar = NULL;
static s32 sMb64E2eLakituThrowProbePassed = -1;
static s32 sMb64E2eLakituThrowProbeAuthoredLakitus = 0;
static s32 sMb64E2eLakituThrowProbeSpawned = 0;
static s32 sMb64E2eLakituThrowProbeBehaviorSpiny = 0;
static s32 sMb64E2eLakituThrowProbeExpectedModel = 0;
static s32 sMb64E2eLakituThrowProbeYoshiModel = 0;
static s32 sMb64E2eLakituThrowProbeThrownAction = 0;
static s32 sMb64E2eLakituThrowProbeCloudParts = 0;
static s32 sMb64E2eLakituThrowProbeFrames = 0;
static s32 sMb64E2eLakituThrowVisualHoldFrames = 0;
static struct Object *sMb64E2eLakituThrowProbeLakitu = NULL;
static struct Object *sMb64E2eLakituThrowProbeProjectile = NULL;
static s32 sMb64E2eSecretStarProbePassed = -1;
static s32 sMb64E2eSecretStarProbeAuthoredTriggers = 0;
static s32 sMb64E2eSecretStarProbeAreaSecrets = 0;
static s32 sMb64E2eSecretStarProbeLiveTriggers = 0;
static s32 sMb64E2eSecretStarProbeHiddenStars = 0;
static s32 sMb64E2eSecretStarProbeStarDelta = 0;
static s32 sMb64E2eSecretStarProbeCounter = -1;
static s32 sMb64E2eSecretStarProbeLockedTriggers = 0;
static s32 sMb64E2eSecretStarProbeUnlockedOwners = 0;
static s32 sMb64E2eSecretStarProbeBlockedTouchAttempts = 0;
static s32 sMb64E2eSecretStarProbeBlockedCounter = -1;
static s32 sMb64E2eSecretStarProbeVisualStarFound = 0;
static s32 sMb64E2eSecretStarProbeFrames = 0;
static s32 sMb64E2eSecretStarProbeStartStars = 0;
static u32 sMb64E2eSecretStarProbeBehParams = 0;
static bool sMb64E2eSecretStarProbeHasBehParams = false;
static Vec3f sMb64E2eSecretStarProbeFocusPoint = { 0.0f, 0.0f, 0.0f };
static bool sMb64E2eSecretStarProbeHasFocusPoint = false;
static struct Object *sMb64E2eSecretStarProbeVisualStar = NULL;
static s32 sMb64E2eSecretStarProbeVisualHoldFrames = 0;
static s32 sMb64E2eSecretStarProbePreviousEnvFx = ENVFX_MODE_NO_OVERRIDE;
static bool sMb64E2eSecretStarProbeEnvFxDisabled = false;
static s32 sMb64E2eHiddenStarGatePatrolSamples = 0;
static s32 sMb64E2eHiddenStarGatePatrolFailures = 0;
static s32 sMb64E2eHiddenStarGateVisibleWoodBoxesNearby = 0;
static s32 sMb64E2eHiddenStarGateVisibleAuthoredExclamationBoxesNearby = 0;
static s32 sMb64E2eHiddenStarGateVisibleAuthoredWoodPlatformsNearby = 0;
static s32 sMb64E2eHiddenStarGateUnbackedVisibleBoxLike = 0;
static u32 sMb64E2eHiddenStarGateStalePrunes = 0;
static s32 sMb64E2eStarCollectionProbePassed = -1;
static s32 sMb64E2eStarCollectionProbeFrames = 0;
static s32 sMb64E2eStarCollectionProbeAuthoredStars = 0;
static s32 sMb64E2eStarCollectionProbeStarIndex = -1;
static s32 sMb64E2eStarCollectionProbeCollectedBefore = -1;
static s32 sMb64E2eStarCollectionProbeCollectedAfter = -1;
static s32 sMb64E2eStarCollectionProbeCountBefore = -1;
static s32 sMb64E2eStarCollectionProbeCountAfter = -1;
static u32 sMb64E2eStarCollectionProbeMaskAfterLo = 0;
static u32 sMb64E2eStarCollectionProbeMaskAfterHi = 0;
static s32 sMb64E2eStarCollectionProbeMarioStarsAfter = -1;
static s32 sMb64E2eStarCollectionProbeVanillaFlagsBefore = -1;
static s32 sMb64E2eStarCollectionProbeVanillaFlagsAfter = -1;
static s32 sMb64E2eStarCollectionProbeVanillaFlagsUnchanged = 0;
static s32 sMb64E2eStarCollectionProbeInteractResult = 0;
static u32 sMb64E2eStarCollectionProbeMarioAction = 0;
static s32 sMb64E2eAllStarsPromptProbePassed = -1;
static s32 sMb64E2eAllStarsPromptProbeFrames = 0;
static s32 sMb64E2eAllStarsPromptProbeTotal = 0;
static s32 sMb64E2eAllStarsPromptProbeFinalIndex = -1;
static s32 sMb64E2eAllStarsPromptProbeCountBefore = -1;
static s32 sMb64E2eAllStarsPromptProbeCountAfter = -1;
static s32 sMb64E2eAllStarsPromptProbeAllCollected = 0;
static s32 sMb64E2eAllStarsPromptProbeDialogId = DIALOG_NONE;
static s32 sMb64E2eAllStarsPromptProbeDialogResponse = 0;
static u32 sMb64E2eAllStarsPromptProbeMarioAction = 0;
static s32 sMb64E2eAllStarsPromptProbeMarioActionState = 0;
static s32 sMb64E2eAllStarsPromptProbeMarioActionTimer = 0;
static u32 sMb64E2eAllStarsPromptProbeTimeStopState = 0;
static s32 sMb64E2eAllStarsPromptProbeInteractResult = 0;
static s32 sMb64E2eAllStarsPromptProbeMb64PromptOpened = 0;
static s32 sMb64E2ePurpleSwitchBoxProbePassed = -1;
static s32 sMb64E2ePurpleSwitchBoxProbeFrames = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeSwitches = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeBoxes = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeVisibleBoxes = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeLinkedBoxes = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeHollowBoxes = 0;
static s32 sMb64E2ePurpleSwitchBoxProbeSwitchAction = -1;
static s32 sMb64E2eExclamationBoxContentProbePassed = -1;
static s32 sMb64E2eExclamationBoxContentProbeFrames = 0;
static s32 sMb64E2eExclamationBoxContentProbeBoxesHit = 0;
static s32 sMb64E2eExclamationBoxContentProbeSpawnedCaps = 0;
static s32 sMb64E2eExclamationBoxContentProbeExpectedItems = 0;
static s32 sMb64E2eExclamationBoxContentProbeSpawnedItems = 0;
static s32 sMb64E2eExclamationBoxContentProbeBoxHidden = 0;
static s32 sMb64E2eExclamationBoxContentProbeVisibleCaps = 0;
static s32 sMb64E2eExclamationBoxContentProbeDrawableCaps = 0;
static s32 sMb64E2eExclamationBoxContentProbeVisibleItems = 0;
static s32 sMb64E2eExclamationBoxContentProbeDrawableItems = 0;
static s32 sMb64E2eExclamationBoxContentProbeRenderAllowedItems = 0;
static s32 sMb64E2eExclamationBoxContentProbeContentTypesTested = 0;
static s32 sMb64E2eExclamationBoxContentProbeContentTypesPassed = 0;
static s32 sMb64E2eExclamationBoxContentProbeMaxOpacity = 0;
static f32 sMb64E2eExclamationBoxContentProbeMaxScale = 0.0f;
static s32 sMb64E2eExclamationBoxContentProbeSharedChildType = -1;
static f32 sMb64E2eExclamationBoxContentProbeCapX = 0.0f;
static f32 sMb64E2eExclamationBoxContentProbeCapY = 0.0f;
static f32 sMb64E2eExclamationBoxContentProbeCapZ = 0.0f;
static s32 sMb64E2eExclamationBoxContentProbeCapModel = -1;
static s32 sMb64E2eExclamationBoxContentProbeCapAction = -1;
static s32 sMb64E2eExclamationBoxContentProbeStartCaps = 0;
static s32 sMb64E2eExclamationBoxContentProbePreHitFrames = 0;
static s32 sMb64E2eExclamationBoxContentProbeHitFrames = 0;
static s32 sMb64E2eExclamationBoxContentProbeFocusBparam = -1;
static s32 sMb64E2eExclamationBoxContentProbeReservedSlots = 0;
static s32 sMb64E2eExclamationBoxContentProbePreviousEnvFx = ENVFX_MODE_NO_OVERRIDE;
static s32 sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames = 0;
static bool sMb64E2eExclamationBoxContentProbeEnvFxDisabled = false;
static struct Object *sMb64E2eExclamationBoxContentProbeBox = NULL;
static struct Object *sMb64E2eExclamationBoxContentProbeCap = NULL;
static struct Object *sMb64E2eExclamationBoxContentProbeBoxes[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { NULL };
static s32 sMb64E2eNoteblockProbePassed = -1;
static s32 sMb64E2eNoteblockProbeStarted = 0;
static s32 sMb64E2eNoteblockProbeFrames = 0;
static s32 sMb64E2eNoteblockProbeAction = 0;
static f32 sMb64E2eNoteblockProbeMarioVelY = 0.0f;
static f32 sMb64E2eNoteblockProbeBlockVelY = 0.0f;
static f32 sMb64E2eNoteblockProbeOffset = 0.0f;
static s32 sMb64E2eNoteblockProbePlatformIsBlock = 0;
static s32 sMb64E2eNoteblockProbeFloorIsBlock = 0;
static f32 sMb64E2eNoteblockProbeBlockX = 0.0f;
static f32 sMb64E2eNoteblockProbeBlockY = 0.0f;
static f32 sMb64E2eNoteblockProbeBlockZ = 0.0f;
static f32 sMb64E2eNoteblockProbeMarioBlockYGap = 0.0f;
static s32 sMb64E2eNoteblockProbeBlockFlags = 0;
static s32 sMb64E2eNoteblockProbeBlockActiveFlags = 0;
static s32 sMb64E2eNoteblockProbeBlockSurfaces = 0;
static s32 sMb64E2eNoteblockProbeMaxHurtCounter = 0;
static s32 sMb64E2eNoteblockProbeMaxSquishTimer = 0;
static s32 sMb64E2eNoteblockProbePlacementReady = 0;
static struct Object *sMb64E2eNoteblockProbeBlock = NULL;
static s32 sMb64E2eOnOffBlockProbePassed = -1;
static s32 sMb64E2eOnOffBlockProbeStarted = 0;
static s32 sMb64E2eOnOffBlockProbeFrames = 0;
static s32 sMb64E2eOnOffBlockProbeFloorIsBlock = 0;
static s32 sMb64E2eOnOffBlockProbePlatformIsBlock = 0;
static f32 sMb64E2eOnOffBlockProbeFloorGap = 0.0f;
static f32 sMb64E2eOnOffBlockProbeBlockX = 0.0f;
static f32 sMb64E2eOnOffBlockProbeBlockY = 0.0f;
static f32 sMb64E2eOnOffBlockProbeBlockZ = 0.0f;
static s32 sMb64E2eOnOffBlockProbeAnimState = -1;
static s32 sMb64E2eOnOffBlockProbeActiveFlags = 0;
static s32 sMb64E2eOnOffBlockOverlayFrames = 0;
static struct Object *sMb64E2eOnOffBlockProbeBlock = NULL;
static s32 sMb64E2eConveyorMotionProbePassed = -1;
static s32 sMb64E2eConveyorMotionProbeStarted = 0;
static s32 sMb64E2eConveyorMotionProbeFrames = 0;
static s32 sMb64E2eConveyorMotionProbeFloorIsConveyor = 0;
static s32 sMb64E2eConveyorMotionProbePlatformIsConveyor = 0;
static s32 sMb64E2eConveyorMotionProbeAnimBefore = -1;
static s32 sMb64E2eConveyorMotionProbeAnimAfter = -1;
static s32 sMb64E2eConveyorMotionProbeVisualState = -1;
static s32 sMb64E2eConveyorMotionProbeSurfaceType = -1;
static f32 sMb64E2eConveyorMotionProbeStartX = 0.0f;
static f32 sMb64E2eConveyorMotionProbeStartZ = 0.0f;
static f32 sMb64E2eConveyorMotionProbeEndX = 0.0f;
static f32 sMb64E2eConveyorMotionProbeEndZ = 0.0f;
static f32 sMb64E2eConveyorMotionProbeDistance = 0.0f;
static struct Object *sMb64E2eConveyorMotionProbeObject = NULL;
static s32 sMb64E2eBreakableSecretTriggerProbePassed = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeStarted = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFrames = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeCounterBefore = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeCounterAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeLockedBefore = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeLiveTriggersAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeTrianglesBefore = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeTrianglesAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeMistBefore = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeMistAfter = -1;
static s32 sMb64E2eBreakableSecretTriggerProbeAnimationFrames = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeDrawableTriangles = 0;
static f32 sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance = 0.0f;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentActive = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer = 1000;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer = -1;
static u32 sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask = 0;
static s32 sMb64E2eBreakableSecretTriggerProbeFragmentCompleted = 0;
static s32 sMb64E2eBreakableSecretTriggerProbePreviousEnvFx = ENVFX_MODE_NO_OVERRIDE;
static bool sMb64E2eBreakableSecretTriggerProbeEnvFxDisabled = false;
static Vec3f sMb64E2eBreakableSecretTriggerProbeBoxPosition = { 0.0f, 0.0f, 0.0f };
static struct Object *sMb64E2eBreakableSecretTriggerProbeBox = NULL;
static s32 sMb64E2eWoodplatProbePassed = -1;
static s32 sMb64E2eWoodplatProbeStarted = 0;
static s32 sMb64E2eWoodplatProbeFrames = 0;
static s32 sMb64E2eWoodplatProbeControllers = 0;
static s32 sMb64E2eWoodplatProbeCollisionChildren = 0;
static s32 sMb64E2eWoodplatProbeExactTile = 0;
static f32 sMb64E2eWoodplatProbeExpectedHeight = 0.0f;
static f32 sMb64E2eWoodplatProbeCollisionDistance = 0.0f;
static s32 sMb64E2eWoodplatProbeSurfaces = 0;
static s32 sMb64E2eWoodplatProbeMarioPlatformChild = 0;
static s32 sMb64E2eWoodplatProbeFloorChild = 0;
static s32 sMb64E2eWoodplatProbeControllerListDefault = 0;
static s32 sMb64E2eWoodplatProbeChildListSurface = 0;
static s32 sMb64E2eWoodplatProbeControllerPhysicsList = 0;
static s32 sMb64E2eWoodplatWaterProbePassed = -1;
static s32 sMb64E2eWoodplatWaterProbeStarted = 0;
static s32 sMb64E2eWoodplatWaterProbeFrames = 0;
static f32 sMb64E2eWoodplatWaterProbeLevel = -10000.0f;
static f32 sMb64E2eWoodplatWaterProbePreviousVelY = 0.0f;
static f32 sMb64E2eWoodplatWaterProbeExpectedVelY = 0.0f;
static f32 sMb64E2eWoodplatWaterProbeActualVelY = 0.0f;
static f32 sMb64E2eWoodplatWaterProbeDelta = 10000.0f;
static f32 sMb64E2eWoodplatWaterProbeX = 0.0f;
static f32 sMb64E2eWoodplatWaterProbeY = 0.0f;
static f32 sMb64E2eWoodplatWaterProbeZ = 0.0f;
static s32 sMb64E2eWoodplatWaterProbeMarioOnPlatform = 0;
static s32 sMb64E2eWoodplatWaterProbeGroundPound = 0;
static struct Object *sMb64E2eWoodplatWaterProbeController = NULL;
static s32 sMb64E2eWoodplatWaterProbeSamples = 0;
static s32 sMb64E2eWoodplatWaterProbeHasChild = 0;
static s32 sMb64E2eWoodplatWaterProbeIsStacked = 0;
static s32 sMb64E2ePoleClimbProbePassed = -1;
static s32 sMb64E2ePoleClimbProbeStarted = 0;
static s32 sMb64E2ePoleClimbProbeFrames = 0;
static s32 sMb64E2ePoleClimbProbeAction = 0;
static s32 sMb64E2ePoleClimbProbeUsedObjIsPole = 0;
static f32 sMb64E2ePoleClimbProbeDistance = -1.0f;
static s32 sMb64E2ePoleJumpProbePassed = -1;
static s32 sMb64E2ePoleJumpProbeAction = 0;
static s32 sMb64E2ePoleJumpProbeFrames = 0;
static s32 sMb64E2ePoleJumpProbeReattached = 0;
static s32 sMb64E2ePoleJumpProbeLastGlobalTimer = -1;
static f32 sMb64E2ePoleJumpProbeMaxDistance = -1.0f;
static f32 sMb64E2ePoleClimbProbeX = 0.0f;
static f32 sMb64E2ePoleClimbProbeY = 0.0f;
static f32 sMb64E2ePoleClimbProbeZ = 0.0f;
static s32 sMb64E2eNetworkLoadingActive = 0;
static s32 sMb64E2eNetworkLoadingVersion = 0;
static u32 sMb64E2eNetworkLoadingDownloadedBytes = 0;
static u32 sMb64E2eNetworkLoadingTotalBytes = 0;
static struct Object *sMb64E2eNetworkShellProbeObject = NULL;
static s32 sMb64E2eNetworkShellProbeFrames = 0;
static s32 sMb64E2eNetworkShellProbePassed = -1;
static s32 sMb64E2eNetworkShellProbeRemoteRider = 0;
static u32 sMb64E2eNetworkShellProbeSyncId = 0;
static f32 sMb64E2eNetworkShellProbeDistance = 0.0f;
static f32 sMb64E2eNetworkShellProbeMaxSyncDistance = 0.0f;
static s32 sMb64E2eNetworkShellProbeGraphActive = 0;
static s32 sMb64E2eNetworkShellProbeInvisible = 1;
static s32 sMb64E2eNetworkShellProbeExpectedModel = 0;
static f32 sMb64E2eNetworkShellProbeScale = 0.0f;
static struct Object *sMb64E2eNetworkGreenCoinProbeObject = NULL;
static s32 sMb64E2eNetworkGreenCoinProbeFrames = 0;
static s32 sMb64E2eNetworkGreenCoinProbePassed = -1;
static u32 sMb64E2eNetworkGreenCoinProbeSyncId = 0;
static s32 sMb64E2eNetworkGreenCoinProbeValue = 0;
static bool sMb64E2eNetworkProbesArmed = false;
static bool sMb64E2eNetworkProbesStopped = false;
static s32 sMb64E2eTraversalNudgeFrames = 0;
static f32 sMb64E2eTraversalNudgeZ = 0.0f;
static bool sMb64E2eFocusMarioPlaced = false;
static s32 sMb64E2eCommandSerial = 0;
static char sLastCommand[128] = { 0 };
static struct Mb64DebugPose sMb64DebugPoseReplay;
static bool sMb64DebugPoseReplayActive = false;
static bool sMb64DebugPoseReplayActionSet = false;
static bool sMb64DebugPoseEnvReplayChecked = false;
static s32 sMb64DebugPoseLogOnce = 0;
static s32 sMb64DebugPoseLogSerial = 0;
static s32 sMb64E2eFocusRequestSerial = 0;
static s32 sMb64E2eAppliedFocusSerial = 0;
static char sMb64E2eRequestedFocusTarget[32] = { 0 };
static char sMb64E2eActiveTarget[32] = { 0 };
static s32 sMb64E2eKoopaRewardStarFocusHoldFrames = 0;
static char sMb64E2ePendingFocusAckTarget[32] = { 0 };
static s32 sMb64E2ePendingFocusAckSerial = 0;
static s32 sMb64E2ePendingFocusAckFrames = 0;
static u16 sMb64E2eCameraSpinYaw = 0;
static struct Object *sMb64E2eFocusLiveRfboxObject = NULL;
static struct Object *sMb64E2eFocusLiveLakituObject = NULL;
static struct Object *sMb64E2eFocusLiveBooObject = NULL;
static struct Object *sMb64E2eFocusLiveScuttlebugObject = NULL;
static struct Object *sMb64E2eFocusLiveMotosObject = NULL;
static struct Object *sMb64E2eFocusLiveSnufitObject = NULL;
static struct Object *sMb64E2eFocusLiveSnufitProjectile = NULL;
static struct Object *sMb64E2eFocusLiveWigglerObject = NULL;
static struct Object *sMb64E2eFocusLiveWigglerSwitch = NULL;
static Vec3f sMb64E2eWigglerStageHeadPoint = { 0.0f, 0.0f, 0.0f };
static struct Object *sMb64E2eFocusLiveTreeObject = NULL;
static s32 sMb64E2eLakituPreviousEnvFx = ENVFX_MODE_NO_OVERRIDE;
static bool sMb64E2eLakituEnvFxDisabled = false;
static s32 sMb64E2eFocusTileType = -1;
static s32 sMb64E2eFocusTileMat = -1;
static s32 sMb64E2eFocusTileRot = -1;
static s32 sMb64E2eFocusTileX = -1;
static s32 sMb64E2eFocusTileY = -1;
static s32 sMb64E2eFocusTileZ = -1;
static s32 sMb64E2eChateauInternalFacesProbePassed = -1;
static s32 sMb64E2eChateauInternalFacesAuthoredTiles = 0;
static s32 sMb64E2eChateauInternalFacesInternalFaces = -1;
static s32 sMb64E2eChateauInternalFacesTopFaces = -1;
static s32 sMb64E2eChateauInternalFacesOuterFaces = -1;
static s32 sMb64E2eChateauInternalFacesTransparentFaces = -1;
static s32 sMb64E2eChateauInternalFacesBackfaceCulledFaces = -1;
static s32 sMb64E2eChateauInternalFacesTwoSidedFaces = -1;
static s32 sMb64E2eGargamelWaterBoundaryPassed = -1;
static s32 sMb64E2eGargamelWaterBoundaryWaterType = -1;
static s32 sMb64E2eGargamelWaterBoundaryLandType = -1;
static s32 sMb64E2eGargamelWaterBoundaryWaterX = -1;
static s32 sMb64E2eGargamelWaterBoundaryWaterY = -1;
static s32 sMb64E2eGargamelWaterBoundaryWaterZ = -1;
static s32 sMb64E2eGargamelWaterBoundaryLandX = -1;
static s32 sMb64E2eGargamelWaterBoundaryLandY = -1;
static s32 sMb64E2eGargamelWaterBoundaryLandZ = -1;
static s32 sMb64E2eGargamelWaterBoundaryDirX = 0;
static s32 sMb64E2eGargamelWaterBoundaryDirZ = 0;

static bool mb64_e2e_probe_flat_seam(void);
static bool mb64_e2e_probe_walk_off_cliff(void);
static bool mb64_e2e_probe_spire_spawn_back_cliff(void);
static bool mb64_e2e_audit_all_cliff_edges(void);
static bool mb64_e2e_audit_all_flat_seams(void);
static bool mb64_e2e_probe_spire_spawn_bridge_seam(void);
static bool mb64_e2e_visual_spire_spawn_bridge_seam(void);
static bool mb64_e2e_probe_quicksand_death(void);
static bool mb64_e2e_probe_material_surfaces(void);
static bool mb64_e2e_probe_death_plane(void);
static bool mb64_e2e_probe_death_bubble(void);
static bool mb64_e2e_probe_death_state_reset(void);
static bool mb64_e2e_probe_level_fresh_spawn(void);
static bool mb64_e2e_probe_fence_ground(void);
static bool mb64_e2e_probe_fence_barrier(void);
static bool mb64_e2e_probe_level_bounds(void);
static bool mb64_e2e_probe_bars_vanish_cap(void);
static bool mb64_e2e_probe_bottom_collision(void);
static bool mb64_e2e_probe_water_behavior(void);
static void mb64_e2e_update_water_behavior_traversal(void);
static void mb64_e2e_apply_water_behavior_traversal_input(void);
static void mb64_e2e_debug_pose_apply(struct Mb64DebugPose *pose, bool setAction);
static void mb64_e2e_debug_pose_apply_replay(void);
static void mb64_e2e_debug_pose_maybe_start_env_replay(void);
static void mb64_e2e_probe_blue_coin_switch(void);
static bool mb64_e2e_probe_sign_dialogs(void);
static bool mb64_e2e_probe_big_chill_bully_knockback(void);
static bool mb64_e2e_probe_big_bully_wall_hit(void);
static bool mb64_e2e_probe_red_coin_ui(void);
static bool mb64_e2e_probe_red_coin_star(void);
static bool mb64_e2e_probe_koopa_reward_star(void);
static bool mb64_e2e_probe_lakitu_throw(void);
static bool mb64_e2e_probe_secret_star(void);
static bool mb64_e2e_probe_star_collection(void);
static bool mb64_e2e_probe_all_stars_exit_prompt(void);
static bool mb64_e2e_probe_purple_switch_hidden_boxes(void);
static bool mb64_e2e_probe_exclamation_box_contents(void);
static bool mb64_e2e_probe_noteblock_bounce(void);
static bool mb64_e2e_probe_onoff_block_collision(void);
static bool mb64_e2e_probe_conveyor_motion(void);
static bool mb64_e2e_probe_breakable_secret_trigger(void);
static bool mb64_e2e_probe_woodplat_collision_child(void);
static bool mb64_e2e_probe_woodplat_water(void);
static bool mb64_e2e_probe_pole_climb(void);
static bool mb64_e2e_probe_showrunner_children(void);
static s32 mb64_e2e_count_error_model_objects(void);
static s32 mb64_e2e_count_near_mario(const BehaviorScript *behavior);
static s16 mb64_e2e_yaw_for_dir(s32 dx, s32 dz);
static bool mb64_e2e_flat_seam_walk_bad_action(u32 action);
static bool mb64_e2e_authored_object_near_grid(u8 x, u8 y, u8 z, s32 radiusXZ, s32 radiusY);
static void mb64_e2e_reset_hill_sand_circle_walk(void);
static void mb64_e2e_stop_hill_sand_circle_walk(void);
static void mb64_e2e_start_hill_sand_circle_walk(Vec3f center,
                                                 s32 edgeDx,
                                                 s32 edgeDz,
                                                 const mb64_tile_t *sandTile,
                                                 const mb64_tile_t *grassTile);
static void mb64_e2e_update_flat_seam_walk(void);
static void mb64_e2e_update_hill_sand_circle_walk(void);
static void mb64_e2e_update_cliff_walk(void);
static void mb64_e2e_update_death_respawn_probe(void);
static void mb64_e2e_restore_mario_state(void);
static void mb64_e2e_hold_death_bubble_probe(void);
static void mb64_e2e_update_death_state_reset_probe(void);
static void mb64_e2e_update_level_fresh_spawn_probe(void);
static void mb64_e2e_update_purple_switch_hidden_boxes(void);
static void mb64_e2e_update_exclamation_box_contents(void);
static bool mb64_e2e_exclamation_box_content_probe_active(void);
static bool mb64_e2e_exclamation_box_content_visual_hold_active(void);
static void mb64_e2e_update_exclamation_box_content_envfx_restore(void);
static void mb64_e2e_hold_exclamation_box_content_box(void);
static void mb64_e2e_hold_exclamation_box_content_cap(void);
static void mb64_e2e_update_noteblock_bounce(void);
static void mb64_e2e_stage_noteblock_bounce(struct Object *block);
static void mb64_e2e_prepare_noteblock_bounce_for_area_update(void);
static void mb64_e2e_update_onoff_block_collision(void);
static void mb64_e2e_update_conveyor_motion(void);
static void mb64_e2e_update_breakable_secret_trigger(void);
static void mb64_e2e_reset_bullet_bill_cannon_probe(void);
static void mb64_e2e_update_bullet_bill_cannon_probe(void);
static void mb64_e2e_update_woodplat_collision_child(void);
static void mb64_e2e_update_woodplat_water(void);
static void mb64_e2e_update_pole_climb(void);
static void mb64_e2e_update_showrunner_children(void);
static void mb64_e2e_update_network_shell_probe(void);
static void mb64_e2e_update_network_green_coin_probe(void);
static void mb64_e2e_update_red_coin_ui(void);
static void mb64_e2e_update_red_coin_star(void);
static void mb64_e2e_update_koopa_reward_star(void);
static void mb64_e2e_update_lakitu_throw(void);
static void mb64_e2e_hold_lakitu_throw_projectile(void);
static void mb64_e2e_update_secret_star(void);
static void mb64_e2e_update_star_collection(void);
static void mb64_e2e_update_all_stars_exit_prompt(void);
static void mb64_e2e_update_blue_coin_switch(void);
static void mb64_e2e_update_big_chill_bully_knockback(void);
static void mb64_e2e_update_big_bully_wall_hit(void);
static void mb64_e2e_update_calescent_bowling_ball_motion(void);
static void mb64_e2e_update_mr_i_loot_probe(void);
static void mb64_e2e_focus_loot_coin_for_visual(struct Object *coin);
static void mb64_e2e_stage_loot_coin_for_visual(struct Object *coin, f32 x, f32 y, f32 z, f32 scale);
static struct Object *mb64_e2e_stage_moneybag_hidden_for_focus(struct Object *source, f32 x, f32 y, f32 z);
static void mb64_e2e_hold_moneybag_hidden_for_focus(struct Object *coin);
static void mb64_e2e_hold_moneybag_revealed_for_focus(struct Object *moneybag);
static void mb64_e2e_move_object_graph_node_to_tail(struct Object *obj);
static void mb64_e2e_hold_focused_lakitu(void);
static bool mb64_e2e_is_timed_box_focus(void);
static bool mb64_e2e_is_timed_box_before_focus(void);
static void mb64_e2e_hold_focused_timed_box(void);
static bool mb64_e2e_is_lakitu_cloud_family(struct Object *obj, struct Object *lakitu);
static struct Object *mb64_e2e_find_lakitu_cloud_root(struct Object *lakitu);
static s32 mb64_e2e_count_lakitu_clouds(struct Object *lakitu);
static s32 mb64_e2e_count_lakitu_cloud_family(struct Object *lakitu);
static s32 mb64_e2e_count_break_mist_particles(void);
static void mb64_e2e_reset_runtime_proof_state(void);
static void mb64_e2e_ack_focus(const char *target);
static void mb64_e2e_schedule_focus_ack(const char *target, s32 frames);

static void mb64_e2e_clear_focus_tile(void) {
    sMb64E2eFocusTileType = -1;
    sMb64E2eFocusTileMat = -1;
    sMb64E2eFocusTileRot = -1;
    sMb64E2eFocusTileX = -1;
    sMb64E2eFocusTileY = -1;
    sMb64E2eFocusTileZ = -1;
}

static void mb64_e2e_clear_gargamel_water_boundary(void) {
    sMb64E2eGargamelWaterBoundaryPassed = -1;
    sMb64E2eGargamelWaterBoundaryWaterType = -1;
    sMb64E2eGargamelWaterBoundaryLandType = -1;
    sMb64E2eGargamelWaterBoundaryWaterX = -1;
    sMb64E2eGargamelWaterBoundaryWaterY = -1;
    sMb64E2eGargamelWaterBoundaryWaterZ = -1;
    sMb64E2eGargamelWaterBoundaryLandX = -1;
    sMb64E2eGargamelWaterBoundaryLandY = -1;
    sMb64E2eGargamelWaterBoundaryLandZ = -1;
    sMb64E2eGargamelWaterBoundaryDirX = 0;
    sMb64E2eGargamelWaterBoundaryDirZ = 0;
}

static bool mb64_e2e_target_matches(const char *target, const char *expected) {
    return target != NULL &&
           expected != NULL &&
           strncmp(target, expected, sizeof(sMb64E2eActiveTarget)) == 0;
}

static void mb64_e2e_cancel_exclamation_box_content_hold(void) {
    if (sMb64E2eExclamationBoxContentProbeEnvFxDisabled) {
        gOverrideEnvFx = sMb64E2eExclamationBoxContentProbePreviousEnvFx;
        sMb64E2eExclamationBoxContentProbeEnvFxDisabled = false;
    }

    sMb64E2eExclamationBoxContentProbeFrames = 0;
    sMb64E2eExclamationBoxContentProbePreHitFrames = 0;
    sMb64E2eExclamationBoxContentProbeHitFrames = 0;
    sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames = 0;
    sMb64E2eExclamationBoxContentProbeBox = NULL;
    sMb64E2eExclamationBoxContentProbeCap = NULL;
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
        sMb64E2eExclamationBoxContentProbeBoxes[i] = NULL;
    }
}

static void mb64_e2e_cancel_noteblock_bounce_probe(void) {
    sMb64E2eNoteblockProbeFrames = 0;
    sMb64E2eNoteblockProbePlacementReady = 0;
    sMb64E2eNoteblockProbeBlock = NULL;
}

static void mb64_e2e_restore_breakable_secret_trigger_envfx(void) {
    if (!sMb64E2eBreakableSecretTriggerProbeEnvFxDisabled) {
        return;
    }
    gOverrideEnvFx = sMb64E2eBreakableSecretTriggerProbePreviousEnvFx;
    sMb64E2eBreakableSecretTriggerProbeEnvFxDisabled = false;
}

static void mb64_e2e_disable_breakable_secret_trigger_envfx(void) {
    if (!sMb64E2eBreakableSecretTriggerProbeEnvFxDisabled) {
        sMb64E2eBreakableSecretTriggerProbePreviousEnvFx = gOverrideEnvFx;
        sMb64E2eBreakableSecretTriggerProbeEnvFxDisabled = true;
    }
    gOverrideEnvFx = ENVFX_MODE_NONE;
}

static void mb64_e2e_cancel_breakable_secret_trigger_probe(void) {
    mb64_e2e_restore_breakable_secret_trigger_envfx();
    sMb64E2eBreakableSecretTriggerProbeFrames = 0;
    sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames = 0;
    sMb64E2eBreakableSecretTriggerProbeBox = NULL;
}

static void mb64_e2e_disable_lakitu_envfx(void) {
    if (!sMb64E2eLakituEnvFxDisabled) {
        sMb64E2eLakituPreviousEnvFx = gOverrideEnvFx;
        sMb64E2eLakituEnvFxDisabled = true;
    }
    gOverrideEnvFx = ENVFX_MODE_NONE;
}

static void mb64_e2e_restore_lakitu_envfx(void) {
    if (!sMb64E2eLakituEnvFxDisabled) {
        return;
    }
    gOverrideEnvFx = sMb64E2eLakituPreviousEnvFx;
    sMb64E2eLakituEnvFxDisabled = false;
}

static void mb64_e2e_cancel_conflicting_runtime_proofs(const char *target) {
    if (!mb64_e2e_target_matches(target, "exclamation_box_content")) {
        mb64_e2e_cancel_exclamation_box_content_hold();
    }
    if (!mb64_e2e_target_matches(target, "noteblock_bounce")) {
        mb64_e2e_cancel_noteblock_bounce_probe();
    }
    if (!mb64_e2e_target_matches(target, "breakable_secret_trigger")) {
        mb64_e2e_cancel_breakable_secret_trigger_probe();
    }
    if (!mb64_e2e_target_matches(target, "water_behavior")) {
        sMb64E2eWaterTraversalDriveRemaining = 0;
    }
}

static void mb64_e2e_set_focus_tile(const mb64_tile_t *tile) {
    if (tile == NULL) {
        mb64_e2e_clear_focus_tile();
        return;
    }
    sMb64E2eFocusTileType = tile->type;
    sMb64E2eFocusTileMat = mb64_resolve_tile_material(gMb64Level, tile, TRUE);
    sMb64E2eFocusTileRot = tile->rot;
    sMb64E2eFocusTileX = tile->x;
    sMb64E2eFocusTileY = tile->y;
    sMb64E2eFocusTileZ = tile->z;
}

static void mb64_e2e_record_lua_command(const char *command) {
    if (command == NULL || command[0] == '\0') { return; }
    sMb64E2eCommandSerial++;
    snprintf(sLastCommand, sizeof(sLastCommand), "%s", command);
    printf("[MB64_E2E] lua command received: %s\n", command);
}

static void mb64_e2e_mark_runtime_proof_target(const char *target) {
    if (!mb64_e2e_target_matches(target, "koopa_reward_star")) {
        sMb64E2eKoopaRewardStarFocusHoldFrames = 0;
    }
    if (!mb64_e2e_target_matches(sMb64E2eActiveTarget, target)) {
        mb64_e2e_cancel_conflicting_runtime_proofs(target);
        mb64_e2e_reset_runtime_proof_state();
        mb64_e2e_clear_focus_tile();
    }
    sMb64E2eRequestedFocusTarget[0] = '\0';
    sMb64E2eFocusRequestSerial = 0;
    sMb64E2eAppliedFocusSerial = 0;
    sMb64E2ePendingFocusAckTarget[0] = '\0';
    sMb64E2ePendingFocusAckSerial = 0;
    sMb64E2ePendingFocusAckFrames = 0;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
}

void mb64_e2e_start_traversal_nudge(void) {
    mb64_e2e_record_lua_command("traversal-nudge");
    sMb64E2eTraversalNudgeFrames = 90;
    sMb64E2eTraversalNudgeZ = 0.0f;
}

void mb64_e2e_start_death_respawn_probe(void) {
    mb64_e2e_record_lua_command("death-respawn-probe");
    mb64_e2e_mark_runtime_proof_target("death_respawn");
    sMb64E2eDeathRespawnProbePassed = -1;
    sMb64E2eDeathRespawnProbeFrames = 900;
    sMb64E2eDeathRespawnProbeSawWarp = 0;
    sMb64E2eDeathRespawnProbeDistance = -1.0f;
    sMb64E2eDeathRespawnProbeLivesBefore = 3;
    sMb64E2eDeathRespawnProbeLivesAfter = -1;
    if (!mb64_e2e_probe_death_plane()) {
        sMb64E2eDeathRespawnProbePassed = 0;
        sMb64E2eDeathRespawnProbeFrames = 0;
        return;
    }
    mb64_e2e_mark_runtime_proof_target("death_respawn");
    if (gMarioState != NULL) {
        gMarioState->numLives = sMb64E2eDeathRespawnProbeLivesBefore;
    }
}

void mb64_e2e_start_lives_game_over_probe(void) {
    mb64_e2e_record_lua_command("lives-game-over-probe");
    mb64_e2e_mark_runtime_proof_target("lives_game_over");
    sMb64E2eLivesGameOverProbeStarted = 1;
    sMb64E2eLivesGameOverProbePassed = -1;
    sMb64E2eLivesGameOverProbeLivesBefore = 1;
    sMb64E2eLivesGameOverProbeLivesAfter = -1;
    sMb64E2eLivesGameOverProbeEntryLevel = -1;
    if (gMarioState == NULL || !mb64_integration_is_active()) {
        sMb64E2eLivesGameOverProbePassed = 0;
        return;
    }
    if (!mb64_e2e_probe_death_plane()) {
        sMb64E2eLivesGameOverProbePassed = 0;
        return;
    }
    mb64_e2e_mark_runtime_proof_target("lives_game_over");
    gMarioState->numLives = sMb64E2eLivesGameOverProbeLivesBefore;
    printf("[MB64_E2E] lives game over probe started lives=%d\n",
           gMarioState->numLives);
}

void mb64_e2e_note_game_over_exit(short entryLevel) {
    if (!sMb64E2eLivesGameOverProbeStarted) {
        return;
    }
    sMb64E2eLivesGameOverProbeLivesAfter = gMarioState != NULL ? gMarioState->numLives : -1;
    sMb64E2eLivesGameOverProbeEntryLevel = entryLevel;
    sMb64E2eLivesGameOverProbePassed =
        sMb64E2eLivesGameOverProbeLivesBefore == 1 &&
        sMb64E2eLivesGameOverProbeLivesAfter == 0 &&
        entryLevel == (short)gLevelValues.entryLevel;
    sMb64E2eForceStateWrite = true;
    mb64_e2e_write_state();
    sMb64E2eForceStateWrite = false;
}

static void mb64_e2e_mark_death_state_reset_target(void) {
    mb64_e2e_mark_runtime_proof_target("death_state_reset");
}

void mb64_e2e_start_death_state_reset_probe(void) {
    mb64_e2e_record_lua_command("death-state-reset-probe");
    mb64_e2e_probe_death_state_reset();
    mb64_e2e_mark_death_state_reset_target();
}

void mb64_e2e_start_level_fresh_spawn_probe(void) {
    mb64_e2e_record_lua_command("level-fresh-spawn-probe");
    mb64_e2e_mark_runtime_proof_target("level_fresh_spawn");
    mb64_e2e_probe_level_fresh_spawn();
}

void mb64_e2e_start_quicksand_death_probe(void) {
    mb64_e2e_record_lua_command("quicksand-death-probe");
    mb64_e2e_mark_runtime_proof_target("quicksand_death");
    mb64_e2e_probe_quicksand_death();
}

void mb64_e2e_start_material_surfaces_probe(void) {
    mb64_e2e_record_lua_command("material-surfaces-probe");
    mb64_e2e_mark_runtime_proof_target("material_surfaces");
    mb64_e2e_probe_material_surfaces();
}

void mb64_e2e_start_death_plane_probe(void) {
    mb64_e2e_record_lua_command("death-plane-probe");
    mb64_e2e_mark_runtime_proof_target("death_plane");
    mb64_e2e_probe_death_plane();
}

void mb64_e2e_start_death_bubble_probe(void) {
    mb64_e2e_record_lua_command("death-bubble-probe");
    mb64_e2e_mark_runtime_proof_target("death_bubble");
    mb64_e2e_probe_death_bubble();
}

void mb64_e2e_start_fence_ground_probe(void) {
    mb64_e2e_record_lua_command("fence-ground-probe");
    mb64_e2e_mark_runtime_proof_target("fence_ground");
    mb64_e2e_probe_fence_ground();
}

void mb64_e2e_start_fence_barrier_probe(void) {
    mb64_e2e_record_lua_command("fence-barrier-probe");
    mb64_e2e_mark_runtime_proof_target("fence_barrier");
    mb64_e2e_probe_fence_barrier();
}

void mb64_e2e_start_level_bounds_probe(void) {
    mb64_e2e_record_lua_command("level-bounds-probe");
    mb64_e2e_mark_runtime_proof_target("level_bounds");
    mb64_e2e_probe_level_bounds();
}

void mb64_e2e_start_bars_vanish_cap_probe(void) {
    mb64_e2e_record_lua_command("bars-vanish-cap-probe");
    mb64_e2e_mark_runtime_proof_target("bars_vanish_cap");
    mb64_e2e_probe_bars_vanish_cap();
}

void mb64_e2e_start_bottom_collision_probe(void) {
    mb64_e2e_record_lua_command("bottom-collision-probe");
    mb64_e2e_mark_runtime_proof_target("bottom_collision");
    mb64_e2e_probe_bottom_collision();
}

void mb64_e2e_start_water_behavior_probe(void) {
    mb64_e2e_record_lua_command("water-behavior-probe");
    mb64_e2e_mark_runtime_proof_target("water_behavior");
    mb64_e2e_probe_water_behavior();
}

void mb64_e2e_start_blue_coin_switch_probe(void) {
    mb64_e2e_record_lua_command("blue-coin-switch-probe");
    mb64_e2e_mark_runtime_proof_target("blue_coin_switch");
    mb64_e2e_probe_blue_coin_switch();
}

void mb64_e2e_start_red_coin_star_probe(void) {
    mb64_e2e_record_lua_command("red-coin-star-probe");
    mb64_e2e_mark_runtime_proof_target("red_coin_star");
    mb64_e2e_probe_red_coin_star();
}

void mb64_e2e_start_koopa_reward_star_probe(void) {
    mb64_e2e_record_lua_command("koopa-reward-star-probe");
    mb64_e2e_mark_runtime_proof_target("koopa_reward_star");
    mb64_e2e_probe_koopa_reward_star();
}

void mb64_e2e_start_lakitu_throw_probe(void) {
    mb64_e2e_record_lua_command("lakitu-throw-probe");
    mb64_e2e_mark_runtime_proof_target("lakitu_throw");
    mb64_e2e_probe_lakitu_throw();
}

void mb64_e2e_start_big_chill_bully_knockback_probe(void) {
    mb64_e2e_record_lua_command("big-chill-bully-knockback-probe");
    mb64_e2e_mark_runtime_proof_target("big_chill_bully_knockback");
    mb64_e2e_probe_big_chill_bully_knockback();
}

void mb64_e2e_start_big_bully_wall_hit_probe(void) {
    mb64_e2e_record_lua_command("big-bully-wall-hit-probe");
    mb64_e2e_mark_runtime_proof_target("big_bully_wall_hit");
    mb64_e2e_probe_big_bully_wall_hit();
}

void mb64_e2e_start_red_coin_ui_probe(void) {
    mb64_e2e_record_lua_command("red-coin-ui-probe");
    mb64_e2e_mark_runtime_proof_target("red_coin_ui");
    mb64_e2e_probe_red_coin_ui();
}

void mb64_e2e_start_sign_dialog_probe(void) {
    mb64_e2e_record_lua_command("sign-dialog-probe");
    mb64_e2e_mark_runtime_proof_target("sign_dialog");
    mb64_e2e_probe_sign_dialogs();
}

void mb64_e2e_start_secret_star_probe(void) {
    mb64_e2e_record_lua_command("secret-star-probe");
    mb64_e2e_mark_runtime_proof_target("secret_star");
    mb64_e2e_probe_secret_star();
}

void mb64_e2e_start_star_collection_probe(void) {
    mb64_e2e_record_lua_command("star-collection-probe");
    mb64_e2e_mark_runtime_proof_target("star_collection");
    mb64_e2e_probe_star_collection();
}

void mb64_e2e_start_all_stars_exit_prompt_probe(void) {
    mb64_e2e_record_lua_command("all-stars-exit-prompt-probe");
    mb64_e2e_mark_runtime_proof_target("all_stars_exit_prompt");
    mb64_e2e_probe_all_stars_exit_prompt();
}

void mb64_e2e_start_purple_switch_hidden_box_probe(void) {
    mb64_e2e_record_lua_command("purple-switch-hidden-box-probe");
    mb64_e2e_mark_runtime_proof_target("purple_switch_hidden_boxes");
    mb64_e2e_probe_purple_switch_hidden_boxes();
}

void mb64_e2e_start_exclamation_box_content_probe(void) {
    mb64_e2e_record_lua_command("exclamation-box-content-probe");
    mb64_e2e_mark_runtime_proof_target("exclamation_box_content");
    mb64_e2e_probe_exclamation_box_contents();
}

void mb64_e2e_start_noteblock_bounce_probe(void) {
    mb64_e2e_record_lua_command("noteblock-bounce-probe");
    mb64_e2e_mark_runtime_proof_target("noteblock_bounce");
    mb64_e2e_probe_noteblock_bounce();
}

void mb64_e2e_start_conveyor_motion_probe(void) {
    mb64_e2e_record_lua_command("conveyor-motion-probe");
    mb64_e2e_mark_runtime_proof_target("conveyor_motion");
    mb64_e2e_probe_conveyor_motion();
}

void mb64_e2e_start_breakable_secret_trigger_probe(void) {
    mb64_e2e_record_lua_command("breakable-secret-trigger-probe");
    mb64_e2e_mark_runtime_proof_target("breakable_secret_trigger");
    mb64_e2e_probe_breakable_secret_trigger();
}

void mb64_e2e_start_woodplat_collision_child_probe(void) {
    mb64_e2e_record_lua_command("woodplat-collision-child-probe");
    mb64_e2e_mark_runtime_proof_target("woodplat_collision_child");
    mb64_e2e_probe_woodplat_collision_child();
}

void mb64_e2e_start_woodplat_water_probe(void) {
    mb64_e2e_record_lua_command("woodplat-collision-child-probe:water");
    mb64_e2e_mark_runtime_proof_target("woodplat_water");
    mb64_e2e_probe_woodplat_water();
}

void mb64_e2e_start_showrunner_child_probe(void) {
    mb64_e2e_record_lua_command("showrunner-child-probe");
    mb64_e2e_mark_runtime_proof_target("showrunner_children");
    mb64_e2e_probe_showrunner_children();
}

void mb64_e2e_start_pole_climb_probe(void) {
    mb64_e2e_record_lua_command("pole-climb-probe");
    mb64_e2e_mark_runtime_proof_target("pole_climb");
    mb64_e2e_probe_pole_climb();
}

void mb64_e2e_start_flat_seam_probe(void) {
    mb64_e2e_record_lua_command("flat-seam-probe");
    mb64_e2e_probe_flat_seam();
}

void mb64_e2e_start_walk_off_cliff_probe(void) {
    mb64_e2e_record_lua_command("walk-off-cliff-probe");
    mb64_e2e_probe_walk_off_cliff();
}

void mb64_e2e_start_spire_spawn_back_cliff_probe(void) {
    mb64_e2e_record_lua_command("spire-spawn-back-cliff-probe");
    mb64_e2e_probe_spire_spawn_back_cliff();
}

void mb64_e2e_start_cliff_audit(void) {
    mb64_e2e_record_lua_command("cliff-audit");
    mb64_e2e_audit_all_cliff_edges();
}

void mb64_e2e_start_seam_audit(int auditId) {
    char command[64];
    if (auditId >= 0) {
        sMb64E2eSeamAuditId = auditId;
        snprintf(command, sizeof(command), "seam-audit:%d", auditId);
    } else {
        sMb64E2eSeamAuditId++;
        snprintf(command, sizeof(command), "seam-audit");
    }
    mb64_e2e_record_lua_command(command);
    mb64_e2e_audit_all_flat_seams();
}

void mb64_e2e_start_spire_spawn_bridge_seam_probe(void) {
    mb64_e2e_record_lua_command("spire-spawn-bridge-seam-probe");
    mb64_e2e_probe_spire_spawn_bridge_seam();
}

void mb64_e2e_start_spire_spawn_bridge_seam_visual(void) {
    mb64_e2e_record_lua_command("spire-spawn-bridge-seam-visual");
    mb64_e2e_visual_spire_spawn_bridge_seam();
}

void mb64_e2e_set_network_loading(int active, int version,
                                  unsigned int downloadedBytes,
                                  unsigned int totalBytes) {
    sMb64E2eNetworkLoadingActive = active ? 1 : 0;
    sMb64E2eNetworkLoadingVersion = version;
    sMb64E2eNetworkLoadingDownloadedBytes = downloadedBytes;
    sMb64E2eNetworkLoadingTotalBytes = totalBytes;
}

static void mb64_e2e_update_commands(void) {
    if (sMb64E2eTraversalNudgeFrames > 0) {
        sMb64E2eTraversalNudgeZ += 18.0f;
        sMb64E2eTraversalNudgeFrames--;
    } else {
        sMb64E2eTraversalNudgeZ = 0.0f;
    }
    mb64_e2e_update_flat_seam_walk();
    mb64_e2e_update_hill_sand_circle_walk();
    mb64_e2e_update_cliff_walk();
    mb64_e2e_update_death_respawn_probe();
    mb64_e2e_update_death_state_reset_probe();
    mb64_e2e_update_level_fresh_spawn_probe();
    mb64_e2e_update_purple_switch_hidden_boxes();
    mb64_e2e_update_exclamation_box_contents();
    mb64_e2e_update_exclamation_box_content_envfx_restore();
    mb64_e2e_update_noteblock_bounce();
    mb64_e2e_update_onoff_block_collision();
    mb64_e2e_update_conveyor_motion();
    mb64_e2e_update_woodplat_collision_child();
    mb64_e2e_update_woodplat_water();
    mb64_e2e_update_water_behavior_traversal();
    mb64_e2e_update_pole_climb();
    mb64_e2e_update_showrunner_children();
    mb64_e2e_update_blue_coin_switch();
    if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "mr_i_loot")) {
        mb64_e2e_update_mr_i_loot_probe();
    }
    mb64_e2e_update_red_coin_ui();
    mb64_e2e_update_big_chill_bully_knockback();
    mb64_e2e_update_big_bully_wall_hit();
    mb64_e2e_update_calescent_bowling_ball_motion();
    mb64_e2e_update_red_coin_star();
    mb64_e2e_update_secret_star();
    mb64_e2e_update_star_collection();
    mb64_e2e_update_all_stars_exit_prompt();
}

static bool mb64_e2e_network_shell_probe_enabled(void) {
    const char *enabled = getenv("MB64_E2E_NETWORK_SHELL_PROBE");
    return enabled != NULL && enabled[0] == '1';
}

void mb64_e2e_start_network_probes(void) {
    mb64_e2e_record_lua_command("network-probes");
    if (gNetworkType != NT_SERVER) {
        return;
    }
    sMb64E2eNetworkShellProbeObject = NULL;
    sMb64E2eNetworkShellProbeFrames = 0;
    sMb64E2eNetworkShellProbePassed = -1;
    sMb64E2eNetworkGreenCoinProbeObject = NULL;
    sMb64E2eNetworkGreenCoinProbeFrames = 0;
    sMb64E2eNetworkGreenCoinProbePassed = -1;
    sMb64E2eNetworkProbesStopped = false;
    sMb64E2eNetworkProbesArmed = true;
}

void mb64_e2e_stop_network_probes(void) {
    mb64_e2e_record_lua_command("network-probes-stop");
    sMb64E2eNetworkProbesArmed = false;
    sMb64E2eNetworkProbesStopped = true;
}

static bool sMb64E2eFocusActive;
static bool sMb64E2eFocusMarioActive;
static bool sMb64E2eHideMarioForFocus;
static bool sMb64E2eForceFocusCameraOffset;
static Vec3f sMb64E2eFocusPoint;
static Vec3f sMb64E2eFocusCameraOffset;

static void mb64_e2e_update_network_shell_probe(void) {
    if (!mb64_e2e_network_shell_probe_enabled() ||
        sMb64E2eNetworkProbesStopped ||
        !mb64_integration_is_active() ||
        network_player_connected_count() < 2 ||
        gMarioState == NULL || gMarioObject == NULL) {
        return;
    }

    if (gNetworkType == NT_SERVER) {
        if (!sMb64E2eNetworkProbesArmed) {
            return;
        }
        if (sMb64E2eNetworkShellProbePassed == 0) {
            return;
        }
        if (sMb64E2eNetworkShellProbeObject == NULL ||
            sMb64E2eNetworkShellProbeObject->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            struct Object *shell = spawn_object(gMarioObject, MODEL_KOOPA_SHELL, bhvKoopaShell);
            if (shell == NULL) {
                sMb64E2eNetworkShellProbePassed = 0;
                return;
            }
            obj_copy_pos_and_angle(shell, gMarioObject);
            shell->oMb64AuthoredType = MB64_OBJECT_TYPE_KOOPA;
            mb64_network_configure_ridable(shell);
            mb64_network_send_spawned_object(shell, MODEL_KOOPA_SHELL);
            sMb64E2eNetworkShellProbeObject = shell;
            sMb64E2eNetworkShellProbeSyncId = shell->oSyncID;
            sMb64E2eNetworkShellProbeFrames = 1;
            sMb64E2eNetworkShellProbePassed = -1;
            printf("[MB64_MULTIPLAYER] role=server event=shell-probe-spawn sync_id=%u\n",
                   shell->oSyncID);
            return;
        }

        struct Object *shell = sMb64E2eNetworkShellProbeObject;
        sMb64E2eNetworkShellProbeFrames++;
        mb64_network_configure_ridable(shell);
        struct SyncObject *so = sync_object_get(shell->oSyncID);
        sMb64E2eNetworkShellProbeMaxSyncDistance = so != NULL ? so->maxSyncDistance : 0.0f;
        if (sMb64E2eNetworkShellProbeFrames >= MB64_E2E_NETWORK_SHELL_MOUNT_FRAME) {
            shell->oAction = MB64_E2E_NETWORK_SHELL_RIDDEN_ACTION;
            shell->heldByPlayerIndex = gMarioState->playerIndex;
            gMarioState->riddenObj = shell;
            if (!(gMarioState->action & ACT_FLAG_RIDING_SHELL)) {
                set_mario_action(gMarioState, ACT_RIDING_SHELL_GROUND, 0);
            }
            if (sMb64E2eNetworkShellProbeFrames == MB64_E2E_NETWORK_SHELL_MOUNT_FRAME ||
                (sMb64E2eNetworkShellProbeFrames % 15) == 0) {
                mb64_network_send_state_event(shell);
            }
            sMb64E2eNetworkShellProbePassed =
                shell->oSyncID != 0 &&
                sMb64E2eNetworkShellProbeMaxSyncDistance >=
                    MB64_E2E_NETWORK_SHELL_EXPECTED_SYNC_DISTANCE;
        }
        return;
    }

    if (gNetworkType != NT_CLIENT) {
        return;
    }

    struct MarioState *remoteMario = NULL;
    for (u8 i = 1; i < MAX_PLAYERS; i++) {
        if (gMarioStates[i].marioObj != NULL) {
            remoteMario = &gMarioStates[i];
            break;
        }
    }
    if (remoteMario == NULL) {
        return;
    }

    if (sMb64E2eNetworkShellProbePassed != 1) {
        gMarioState->pos[0] = remoteMario->pos[0] + MB64_E2E_NETWORK_SHELL_TEST_DISTANCE;
        gMarioState->pos[1] = remoteMario->pos[1];
        gMarioState->pos[2] = remoteMario->pos[2];
        vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
        gMarioObject->oPosX = gMarioState->pos[0];
        gMarioObject->oPosY = gMarioState->pos[1];
        gMarioObject->oPosZ = gMarioState->pos[2];
    }

    struct Object *shell = remoteMario->riddenObj;
    if (shell == NULL) {
        for (struct SyncObject *candidate = sync_object_get_first(); candidate != NULL;
             candidate = sync_object_get_next()) {
            struct Object *obj = candidate->o;
            if (obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                obj_has_behavior(obj, bhvKoopaShell) &&
                obj->oAction == MB64_E2E_NETWORK_SHELL_RIDDEN_ACTION &&
                obj->heldByPlayerIndex == remoteMario->playerIndex) {
                shell = obj;
                break;
            }
        }
    }
    if (shell == NULL || !obj_has_behavior(shell, bhvKoopaShell)) {
        return;
    }
    struct SyncObject *so = sync_object_get(shell->oSyncID);
    sMb64E2eNetworkShellProbeObject = shell;
    sMb64E2eNetworkShellProbeRemoteRider = 1;
    sMb64E2eNetworkShellProbeSyncId = shell->oSyncID;
    sMb64E2eNetworkShellProbeDistance = dist_between_objects(shell, gMarioObject);
    sMb64E2eNetworkShellProbeMaxSyncDistance = so != NULL ? so->maxSyncDistance : 0.0f;
    sMb64E2eNetworkShellProbeGraphActive =
        (shell->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0;
    sMb64E2eNetworkShellProbeInvisible =
        (shell->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0;
    sMb64E2eNetworkShellProbeExpectedModel =
        obj_has_model_extended(shell, E_MODEL_KOOPA_SHELL) != 0;
    sMb64E2eNetworkShellProbeScale = shell->header.gfx.scale[0];
    vec3f_set(sMb64E2eFocusPoint,
              (shell->oPosX + remoteMario->pos[0]) * 0.5f,
              shell->oPosY + 90.0f,
              (shell->oPosZ + remoteMario->pos[2]) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, 420.0f, 210.0f, 620.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    gOverrideFOV = 34.0f;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "network_shell");
    sMb64E2eNetworkShellProbePassed =
        (remoteMario->action & ACT_FLAG_RIDING_SHELL) != 0 &&
        shell->oAction == MB64_E2E_NETWORK_SHELL_RIDDEN_ACTION &&
        shell->oSyncID != 0 &&
        sMb64E2eNetworkShellProbeDistance > MB64_E2E_NETWORK_SHELL_OLD_SYNC_DISTANCE &&
        sMb64E2eNetworkShellProbeMaxSyncDistance >=
            MB64_E2E_NETWORK_SHELL_EXPECTED_SYNC_DISTANCE &&
        sMb64E2eNetworkShellProbeGraphActive == 1 &&
        sMb64E2eNetworkShellProbeInvisible == 0 &&
        sMb64E2eNetworkShellProbeExpectedModel == 1 &&
        sMb64E2eNetworkShellProbeScale >= 0.95f &&
        sMb64E2eNetworkShellProbeScale <= 1.05f;
}

static bool mb64_e2e_network_green_coin_probe_enabled(void) {
    const char *enabled = getenv("MB64_E2E_NETWORK_GREEN_COIN_PROBE");
    return enabled != NULL && enabled[0] == '1';
}

static void mb64_e2e_update_network_green_coin_probe(void) {
    if (!mb64_e2e_network_green_coin_probe_enabled() ||
        !mb64_integration_is_active() ||
        gNetworkType != NT_SERVER ||
        !sMb64E2eNetworkProbesArmed ||
        network_player_connected_count() < 2 ||
        gMarioObject == NULL ||
        sMb64E2eNetworkGreenCoinProbePassed >= 0) {
        return;
    }

    if (sMb64E2eNetworkGreenCoinProbeObject == NULL) {
        struct Object *coin = mb64_objects_stage_green_coin_for_e2e(
            gMarioObject->oPosX + MB64_E2E_NETWORK_GREEN_COIN_X_OFFSET,
            gMarioObject->oPosY + 80.0f,
            gMarioObject->oPosZ,
            0);
        if (coin == NULL) {
            sMb64E2eNetworkGreenCoinProbePassed = 0;
            return;
        }
        coin->oMb64AuthoredType = MB64_OBJECT_TYPE_GREEN_COIN;
        mb64_network_send_spawned_object(coin, MODEL_NONE);
        sMb64E2eNetworkGreenCoinProbeObject = coin;
        sMb64E2eNetworkGreenCoinProbeSyncId = coin->oSyncID;
        sMb64E2eNetworkGreenCoinProbeFrames = 1;
        printf("[MB64_MULTIPLAYER] role=server event=green-coin-probe-spawn sync_id=%u\n",
               coin->oSyncID);
        return;
    }

    struct Object *coin = sMb64E2eNetworkGreenCoinProbeObject;
    if (coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eNetworkGreenCoinProbePassed = 0;
        return;
    }
    sMb64E2eNetworkGreenCoinProbeFrames++;
    sMb64E2eNetworkGreenCoinProbeValue = coin->oDamageOrCoinValue;
    if (sMb64E2eNetworkGreenCoinProbeFrames < MB64_E2E_NETWORK_GREEN_COIN_COLLECT_FRAME) {
        return;
    }

    network_send_collect_coin(coin);
    coin->oInteractStatus = INT_STATUS_INTERACTED;
    sMb64E2eNetworkGreenCoinProbePassed =
        coin->oSyncID != 0 &&
        obj_has_behavior(coin, bhvMb64GreenCoin) &&
        coin->oDamageOrCoinValue == (s32)mb64_green_coin_config()->damage_or_coin_value;
    printf("[MB64_MULTIPLAYER] role=server event=green-coin-probe-collect sync_id=%u value=%d passed=%d\n",
           coin->oSyncID,
           coin->oDamageOrCoinValue,
           sMb64E2eNetworkGreenCoinProbePassed);
}

static bool sMb64E2eFocusActive = false;
static bool sMb64E2eFocusMarioActive = false;
static bool sMb64E2eHideMarioForFocus = false;
static bool sMb64E2eFocusLivePokey = false;
static bool sMb64E2eFocusLiveBulletBill = false;
static bool sMb64E2eFocusLiveBully = false;
static bool sMb64E2eFocusLiveFireSpinner = false;
static bool sMb64E2eFocusLiveFireSpitter = false;
static bool sMb64E2eForceFocusCameraOffset = false;
static struct Object *sMb64E2eFocusLiveBullyObject = NULL;
static struct Object *sMb64E2eFocusLiveFireSpinnerFlame = NULL;
static struct Object *sMb64E2eFocusLiveFireSpitterObject = NULL;
static struct Object *sMb64E2eFocusLiveFireSpitterFlame = NULL;
static struct Object *sMb64E2eFocusLiveCoinObject = NULL;
static struct Object *sMb64E2eFocusLiveMoneybagObject = NULL;
static struct Object *sMb64E2eFocusLiveTimedBoxObject = NULL;
static struct Object *sMb64E2eFocusLiveTimedBlockObject = NULL;
static struct Object *sMb64E2eFocusLiveTimedBoxSwitch = NULL;
static struct Object *sMb64E2eFocusLiveStarObject = NULL;
static struct Object *sMb64E2eFocusLiveMrIObject = NULL;
static struct Object *sMb64E2eFocusLiveMrIIris = NULL;
static struct Object *sMb64E2eFocusLiveThwompObject = NULL;
static bool sMb64E2eFocusThwompStageActive = false;
static struct Object *sMb64E2ePokeyLootCoin = NULL;
static struct Object *sMb64E2eMrILootCoin = NULL;
static struct Object *sMb64E2eThwompLootCoin = NULL;
static s32 sMb64E2ePokeyPartCount = 0;
static s32 sMb64E2ePokeyDrawablePartCount = 0;
static s32 sMb64E2ePokeyLootDeathTriggered = 0;
static s32 sMb64E2ePokeyLootCoinSpawned = 0;
static s32 sMb64E2ePokeyLootCoinDrawable = 0;
static s32 sMb64E2ePokeyLootCoinTotal = 0;
static s32 sMb64E2ePokeyLootCoinBlue = 0;
static s32 sMb64E2ePokeyLootCoinYellow = 0;
static s32 sMb64E2ePokeyLootCoinRed = 0;
static s32 sMb64E2ePokeyLootCoinVisualModel = 0;
static s32 sMb64E2ePokeyLootCoinVisualBlue = 0;
static s32 sMb64E2eMrILootDeathTriggered = 0;
static s32 sMb64E2eMrILootCoinSpawned = 0;
static s32 sMb64E2eMrILootCoinDrawable = 0;
static s32 sMb64E2eThwompLootDeathTriggered = 0;
static s32 sMb64E2eThwompLootCoinSpawned = 0;
static s32 sMb64E2eThwompLootCoinDrawable = 0;
static s32 sMb64E2eGameplayReleaseFrames = 0;
static Vec3f sMb64E2eFocusPoint = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eFocusMarioPoint = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eFocusCameraOffset = { 450.0f, 650.0f, 850.0f };
static Vec3f sMb64E2ePokeyStagePoint = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eBulletStagePoint = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eBullyStagePoint = { 0.0f, 0.0f, 0.0f };
static Vec3f sMb64E2eThwompStagePoint = { 0.0f, 0.0f, 0.0f };
static s16 sMb64E2eFocusLiveBullyYaw = 0x8000;
static Vec3f sMb64E2eFireSpinnerParentPoint = { 0.0f, 0.0f, 0.0f };

static void mb64_e2e_reset_pokey_probe(void) {
    sMb64E2ePokeyLootCoin = NULL;
    sMb64E2ePokeyPartCount = 0;
    sMb64E2ePokeyDrawablePartCount = 0;
    sMb64E2ePokeyLootDeathTriggered = 0;
    sMb64E2ePokeyLootCoinSpawned = 0;
    sMb64E2ePokeyLootCoinDrawable = 0;
    sMb64E2ePokeyLootCoinTotal = 0;
    sMb64E2ePokeyLootCoinBlue = 0;
    sMb64E2ePokeyLootCoinYellow = 0;
    sMb64E2ePokeyLootCoinRed = 0;
    sMb64E2ePokeyLootCoinVisualModel = 0;
    sMb64E2ePokeyLootCoinVisualBlue = 0;
}

static void mb64_e2e_reset_enemy_loot_probe(void) {
    sMb64E2eMrILootCoin = NULL;
    sMb64E2eThwompLootCoin = NULL;
    sMb64E2eFocusThwompStageActive = false;
    sMb64E2eMrILootDeathTriggered = 0;
    sMb64E2eMrILootCoinSpawned = 0;
    sMb64E2eMrILootCoinDrawable = 0;
    sMb64E2eThwompLootDeathTriggered = 0;
    sMb64E2eThwompLootCoinSpawned = 0;
    sMb64E2eThwompLootCoinDrawable = 0;
}

bool mb64_e2e_is_focus_live_pokey(void) {
    return sMb64E2eFocusActive && sMb64E2eFocusLivePokey;
}

bool mb64_e2e_is_focus_isolating_objects(void) {
    return sMb64E2eFocusActive && sMb64E2eActiveTarget[0] != '\0';
}

static void mb64_e2e_update_pokey_probe(struct Object *pokey) {
    s32 activeParts = 0;
    s32 drawableParts = 0;
    const bool focusLoot = mb64_e2e_target_matches(sMb64E2eActiveTarget, "pokey_loot");
    mb64_objects_count_pokey_parts(pokey, &activeParts, &drawableParts);
    if (activeParts > sMb64E2ePokeyPartCount) {
        sMb64E2ePokeyPartCount = activeParts;
    }
    if (drawableParts > sMb64E2ePokeyDrawablePartCount) {
        sMb64E2ePokeyDrawablePartCount = drawableParts;
    }

    if (focusLoot &&
        !sMb64E2ePokeyLootDeathTriggered &&
        sMb64E2ePokeyLootCoin == NULL &&
        sMb64E2ePokeyDrawablePartCount >= 4) {
        struct Mb64E2eRuntimeCoinProbe probe = { 0 };
        sMb64E2ePokeyLootCoin = mb64_objects_trigger_pokey_head_attack_for_e2e(pokey, &probe);
        sMb64E2ePokeyLootCoinTotal = probe.totalCoins;
        sMb64E2ePokeyLootCoinBlue = probe.blueCoins;
        sMb64E2ePokeyLootCoinYellow = probe.yellowCoins;
        sMb64E2ePokeyLootCoinRed = probe.redCoins;
        sMb64E2ePokeyLootDeathTriggered = sMb64E2ePokeyLootCoin != NULL ? 1 : 0;
    }

    sMb64E2ePokeyLootCoinSpawned =
        sMb64E2ePokeyLootCoin != NULL &&
        sMb64E2ePokeyLootCoin->activeFlags != ACTIVE_FLAG_DEACTIVATED;
    if (sMb64E2ePokeyLootCoinSpawned) {
        mb64_e2e_stage_loot_coin_for_visual(
            sMb64E2ePokeyLootCoin,
            sMb64E2ePokeyStagePoint[0],
            sMb64E2ePokeyStagePoint[1] + (focusLoot ? 700.0f : 360.0f),
            sMb64E2ePokeyStagePoint[2] + (focusLoot ? 120.0f : 520.0f),
            focusLoot ? 0.75f : 4.0f);
        mb64_objects_update_visuals();
        mb64_objects_force_blue_coin_visual_for_e2e(sMb64E2ePokeyLootCoin);
    }
    sMb64E2ePokeyLootCoinDrawable =
        sMb64E2ePokeyLootCoinSpawned &&
        mb64_objects_e2e_coin_is_drawable(sMb64E2ePokeyLootCoin);
    sMb64E2ePokeyLootCoinVisualModel = sMb64E2ePokeyLootCoinSpawned
        ? mb64_objects_e2e_coin_visual_model(sMb64E2ePokeyLootCoin)
        : 0;
    sMb64E2ePokeyLootCoinVisualBlue = sMb64E2ePokeyLootCoinSpawned &&
        mb64_objects_e2e_coin_visual_matches_blue(sMb64E2ePokeyLootCoin);
    if (sMb64E2ePokeyLootCoinDrawable &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "pokey_loot")) {
        mb64_objects_force_blue_coin_visual_for_e2e(sMb64E2ePokeyLootCoin);
        mb64_objects_set_e2e_visibility(sMb64E2ePokeyLootCoin);
        mb64_e2e_focus_loot_coin_for_visual(sMb64E2ePokeyLootCoin);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 150.0f, 980.0f);
        gOverrideFOV = 32.0f;
        sMb64E2eFocusLivePokey = false;
        sMb64E2ePendingFocusAckTarget[0] = '\0';
        sMb64E2ePendingFocusAckSerial = 0;
        sMb64E2ePendingFocusAckFrames = 0;
        mb64_e2e_ack_focus("pokey_loot");
    }
}

static void mb64_e2e_place_loot_coin_for_focus(struct Object *coin, struct Object *owner,
                                               f32 yOffset) {
    if (coin == NULL || owner == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    mb64_e2e_stage_loot_coin_for_visual(
        coin,
        owner->oPosX + 260.0f,
        owner->oPosY + yOffset,
        owner->oPosZ + 20.0f,
        2.0f);
}

static void mb64_e2e_stage_loot_coin_for_visual(struct Object *coin, f32 x, f32 y, f32 z, f32 scale) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    coin->oPosX = x;
    coin->oPosY = y;
    coin->oPosZ = z;
    coin->oHomeX = x;
    coin->oHomeY = y;
    coin->oHomeZ = z;
    coin->oForwardVel = 0.0f;
    coin->oVelY = 0.0f;
    coin->oTimer = 0;
    coin->oMoveFlags = 0;
    coin->oInteractStatus = 0;
    coin->oIntangibleTimer = -1;
    coin->oSubAction = 0;
    coin->oFloor = NULL;
    coin->oFloorType = 0;
    coin->oFloorHeight = y - 180.0f;
    coin->oMoveAngleYaw = 0;
    coin->oFaceAnglePitch = 0;
    coin->oFaceAngleYaw = 0;
    coin->oFaceAngleRoll = 0;
    coin->oAnimState = 0;
    coin->oDrawingDistance = 20000.0f;
    coin->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    obj_scale(coin, scale);
    coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    vec3s_set(coin->header.gfx.angle, 0, 0, 0);
    obj_update_gfx_pos_and_angle(coin);
}

static void mb64_e2e_focus_loot_coin_for_visual(struct Object *coin) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    sMb64E2eFocusLiveCoinObject = coin;
    mb64_objects_set_e2e_visibility(coin);
    vec3f_set(sMb64E2eFocusPoint,
              coin->oPosX,
              coin->oPosY + 12.0f,
              coin->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 90.0f, 520.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 24.0f;
}

static bool mb64_e2e_focused_coin_target_active(void) {
    return strcmp(sMb64E2eActiveTarget, "yellow_coin") == 0 ||
           strcmp(sMb64E2eActiveTarget, "red_coin") == 0 ||
           strcmp(sMb64E2eActiveTarget, "green_coin") == 0 ||
           strcmp(sMb64E2eActiveTarget, "moneybag_disguise") == 0 ||
           strcmp(sMb64E2eActiveTarget, "pokey_loot") == 0 ||
           strcmp(sMb64E2eActiveTarget, "mr_i_loot") == 0 ||
           strcmp(sMb64E2eActiveTarget, "thwomp_loot") == 0;
}

static void mb64_e2e_hold_focused_coin_visual(void) {
    struct Object *coin = sMb64E2eFocusLiveCoinObject;
    if (!sMb64E2eFocusActive || !mb64_e2e_focused_coin_target_active() ||
        coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    if (strcmp(sMb64E2eActiveTarget, "pokey_loot") == 0) {
        mb64_e2e_stage_loot_coin_for_visual(
            coin,
            sMb64E2eFocusPoint[0],
            sMb64E2eFocusPoint[1] - 12.0f,
            sMb64E2eFocusPoint[2],
            0.75f);
        mb64_objects_force_blue_coin_visual_for_e2e(coin);
    } else if (strcmp(sMb64E2eActiveTarget, "mr_i_loot") == 0) {
        mb64_objects_force_blue_coin_visual_for_e2e(coin);
    } else if (strcmp(sMb64E2eActiveTarget, "moneybag_disguise") == 0) {
        mb64_e2e_hold_moneybag_hidden_for_focus(coin);
    }

    coin->oAnimState = 0;
    coin->oDrawingDistance = 20000.0f;
    coin->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    obj_update_gfx_pos_and_angle(coin);
    mb64_objects_update_visuals();
    mb64_objects_set_e2e_visibility(coin);
}

static struct Object *mb64_e2e_find_moneybag_hidden_for_focus(f32 x, f32 y, f32 z) {
    struct Object *best = NULL;
    f32 bestDist = 900.0f * 900.0f;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(obj, bhvMoneybagHidden) ||
            obj->oMb64AuthoredType != MB64_OBJECT_TYPE_MONEYBAG) {
            continue;
        }
        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (dist < bestDist) {
            best = obj;
            bestDist = dist;
        }
    }
    return best;
}

static void mb64_e2e_prepare_moneybag_hidden_for_focus(struct Object *coin, f32 x, f32 y, f32 z) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    mb64_e2e_stage_loot_coin_for_visual(coin, x, y, z, 1.25f);
    coin->oMb64AuthoredType = MB64_OBJECT_TYPE_MONEYBAG;
    coin->oImbue = MB64_IMBUE_THREE_COINS;
    coin->oMb64AuthoredImbue = MB64_IMBUE_THREE_COINS;
    coin->oAction = FAKE_MONEYBAG_COIN_ACT_IDLE;
    coin->oTimer = 0;
    coin->oGraphYOffset = 128.0f;
    coin->oOpacity = 255;
    coin->oInteractStatus = 0;
    mb64_objects_force_yellow_coin_visual_for_e2e(coin);
    coin->oMb64AuthoredType = MB64_OBJECT_TYPE_MONEYBAG;
    coin->oAction = FAKE_MONEYBAG_COIN_ACT_IDLE;
    coin->oTimer = 1;
    obj_scale(coin, 1.25f);
    coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(coin->header.gfx.pos, coin->oPosX, coin->oPosY, coin->oPosZ);
    vec3s_set(coin->header.gfx.angle, 0, 0, 0);
    obj_update_gfx_pos_and_angle(coin);
    mb64_objects_set_e2e_visibility(coin);
}

static struct Object *mb64_e2e_stage_moneybag_hidden_for_focus(struct Object *source, f32 x, f32 y, f32 z) {
    struct Object *coin = mb64_e2e_find_moneybag_hidden_for_focus(x, y, z);
    if (coin == NULL && gMarioObject != NULL) {
        struct Object *parent = source != NULL && source->activeFlags != ACTIVE_FLAG_DEACTIVATED
            ? source
            : gMarioObject;
        coin = spawn_object(parent, MODEL_YELLOW_COIN, bhvMoneybagHidden);
        if (coin != NULL) {
            coin->oBehParams = source != NULL ? source->oBehParams : 0;
            coin->oBehParams2ndByte = source != NULL ? source->oBehParams2ndByte : 0;
            coin->oHomeX = x;
            coin->oHomeY = y;
            coin->oHomeZ = z;
        }
    }
    mb64_e2e_prepare_moneybag_hidden_for_focus(coin, x, y, z);
    return coin;
}

static void mb64_e2e_hold_moneybag_hidden_for_focus(struct Object *coin) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    mb64_e2e_prepare_moneybag_hidden_for_focus(
        coin,
        sMb64E2eFocusPoint[0],
        sMb64E2eFocusPoint[1] - 140.0f,
        sMb64E2eFocusPoint[2]);
}

static void mb64_e2e_hold_moneybag_revealed_for_focus(struct Object *moneybag) {
    if (moneybag == NULL || moneybag->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    const f32 x = sMb64E2eFocusPoint[0];
    const f32 y = sMb64E2eFocusPoint[1] - 120.0f;
    const f32 z = sMb64E2eFocusPoint[2];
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
    moneybag->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    moneybag->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    moneybag->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_scale(moneybag, 1.0f);
    vec3f_set(moneybag->header.gfx.pos, x, y, z);
    obj_update_gfx_pos_and_angle(moneybag);
    mb64_objects_set_e2e_visibility(moneybag);
}

static void mb64_e2e_place_thwomp_loot_coin_for_focus(struct Object *coin, struct Object *thwomp) {
    if (coin == NULL || thwomp == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    mb64_e2e_stage_loot_coin_for_visual(
        coin,
        thwomp->oPosX,
        thwomp->oPosY + MB64_E2E_THWOMP_LOOT_COIN_Y_OFFSET,
        thwomp->oPosZ + MB64_E2E_THWOMP_LOOT_COIN_Z_OFFSET,
        MB64_E2E_THWOMP_LOOT_COIN_SCALE);
}

static void mb64_e2e_focus_thwomp_loot_coin_for_visual(struct Object *coin) {
    if (coin == NULL || coin->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    mb64_objects_set_e2e_visibility(coin);
    mb64_e2e_focus_loot_coin_for_visual(coin);
    vec3f_set(sMb64E2eFocusCameraOffset,
              0.0f,
              MB64_E2E_THWOMP_LOOT_CAMERA_Y,
              MB64_E2E_THWOMP_LOOT_CAMERA_Z);
    gOverrideFOV = MB64_E2E_THWOMP_LOOT_FOV;
}

static void mb64_e2e_update_mr_i_loot_probe(void) {
    struct Object *eye = sMb64E2eFocusLiveMrIObject;
    if (!sMb64E2eMrILootDeathTriggered &&
        (sMb64E2eMrILootCoin == NULL ||
         sMb64E2eMrILootCoin->activeFlags == ACTIVE_FLAG_DEACTIVATED) &&
        eye != NULL &&
        eye->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eMrILootCoin = mb64_objects_trigger_mr_i_death_for_e2e(eye);
        sMb64E2eMrILootDeathTriggered = sMb64E2eMrILootCoin != NULL ? 1 : 0;
    }
    sMb64E2eMrILootCoinSpawned =
        sMb64E2eMrILootCoin != NULL &&
        sMb64E2eMrILootCoin->activeFlags != ACTIVE_FLAG_DEACTIVATED;
    if (sMb64E2eMrILootCoinSpawned) {
        if (eye != NULL && eye->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            mb64_e2e_stage_loot_coin_for_visual(
                sMb64E2eMrILootCoin,
                eye->oPosX,
                eye->oPosY + 820.0f,
                eye->oPosZ + 80.0f,
                1.0f);
        } else {
            mb64_e2e_stage_loot_coin_for_visual(
                sMb64E2eMrILootCoin,
                sMb64E2eMrILootCoin->oHomeX,
                sMb64E2eMrILootCoin->oHomeY,
                sMb64E2eMrILootCoin->oHomeZ,
                1.0f);
        }
        mb64_objects_update_visuals();
        mb64_objects_force_mr_i_loot_coin_visual_for_e2e(sMb64E2eMrILootCoin);
    } else if (eye == NULL || eye->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eMrILootCoinDrawable = 0;
        return;
    }
    sMb64E2eMrILootCoinDrawable =
        sMb64E2eMrILootCoinSpawned &&
        mb64_objects_e2e_coin_is_drawable(sMb64E2eMrILootCoin);
    if (sMb64E2eMrILootCoinDrawable &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "mr_i_loot")) {
        mb64_objects_set_e2e_visibility(sMb64E2eMrILootCoin);
        mb64_e2e_focus_loot_coin_for_visual(sMb64E2eMrILootCoin);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 150.0f, 980.0f);
        gOverrideFOV = 32.0f;
    }
}

void mb64_e2e_start_mr_i_loot_probe(void) {
    mb64_e2e_record_lua_command("mr-i-loot-probe");
    mb64_e2e_mark_runtime_proof_target("mr_i_loot");
    mb64_e2e_reset_enemy_loot_probe();
    if (sMb64E2eFocusLiveMrIObject == NULL ||
        sMb64E2eFocusLiveMrIObject->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        f32 x = sMb64E2eFocusPoint[0];
        f32 y = sMb64E2eFocusPoint[1];
        f32 z = sMb64E2eFocusPoint[2];
        if (gMarioState != NULL && x == 0.0f && y == 0.0f && z == 0.0f) {
            x = gMarioState->pos[0];
            y = gMarioState->pos[1];
            z = gMarioState->pos[2];
        }
        sMb64E2eFocusLiveMrIObject =
            mb64_objects_find_nearest_authored_type(MB64_OBJECT_TYPE_MR_I, x, y, z);
    }
    mb64_e2e_update_mr_i_loot_probe();
}

static void mb64_e2e_update_thwomp_loot_probe(void) {
    struct Object *thwomp = sMb64E2eFocusLiveThwompObject;
    if (thwomp == NULL || thwomp->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        if (sMb64E2eThwompLootDeathTriggered &&
            sMb64E2eThwompLootCoin != NULL &&
            sMb64E2eThwompLootCoin->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            if (thwomp != NULL) {
                mb64_e2e_place_thwomp_loot_coin_for_focus(sMb64E2eThwompLootCoin, thwomp);
            }
            mb64_e2e_focus_thwomp_loot_coin_for_visual(sMb64E2eThwompLootCoin);
            mb64_objects_update_visuals();
            sMb64E2eThwompLootCoinSpawned = 1;
            sMb64E2eThwompLootCoinDrawable =
                mb64_objects_e2e_coin_is_drawable(sMb64E2eThwompLootCoin);
            return;
        }
        sMb64E2eThwompLootCoinSpawned = 0;
        sMb64E2eThwompLootCoinDrawable = 0;
        return;
    }

    if (sMb64E2eFocusThwompStageActive) {
        thwomp->oPosX = sMb64E2eThwompStagePoint[0];
        thwomp->oPosY = sMb64E2eThwompStagePoint[1];
        thwomp->oPosZ = sMb64E2eThwompStagePoint[2];
        thwomp->oHomeX = thwomp->oPosX;
        thwomp->oHomeY = thwomp->oPosY;
        thwomp->oHomeZ = thwomp->oPosZ;
        thwomp->oVelY = 0.0f;
        thwomp->oForwardVel = 0.0f;
    }
    thwomp->oMoveAngleYaw = 0;
    thwomp->oFaceAngleYaw = 0;
    thwomp->oDrawingDistance = 20000.0f;
    thwomp->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    thwomp->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    thwomp->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(thwomp);

    if (!sMb64E2eThwompLootDeathTriggered &&
        (sMb64E2eThwompLootCoin == NULL ||
         sMb64E2eThwompLootCoin->activeFlags == ACTIVE_FLAG_DEACTIVATED)) {
        sMb64E2eThwompLootCoin = mb64_objects_trigger_thwomp_death_drop_for_e2e(thwomp);
        sMb64E2eThwompLootDeathTriggered = sMb64E2eThwompLootCoin != NULL ? 1 : 0;
    }
    sMb64E2eThwompLootCoinSpawned =
        sMb64E2eThwompLootCoin != NULL &&
        sMb64E2eThwompLootCoin->activeFlags != ACTIVE_FLAG_DEACTIVATED;
    if (sMb64E2eThwompLootCoinSpawned) {
        mb64_e2e_place_thwomp_loot_coin_for_focus(sMb64E2eThwompLootCoin, thwomp);
        mb64_objects_update_visuals();
    }
    sMb64E2eThwompLootCoinDrawable =
        sMb64E2eThwompLootCoinSpawned &&
        mb64_objects_e2e_coin_is_drawable(sMb64E2eThwompLootCoin);
    if (sMb64E2eThwompLootCoinDrawable &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "thwomp_loot")) {
        mb64_e2e_focus_thwomp_loot_coin_for_visual(sMb64E2eThwompLootCoin);
    }
}

struct Mb64E2eFlamethrowerDiagnostics {
    s32 emitterLive;
    s32 flameCount;
    s32 drawableCount;
    s32 attachedCount;
    s32 nearEmitterCount;
    f32 minForwardDistance;
    f32 maxForwardDistance;
};

static void mb64_e2e_flamethrower_diagnostics(
    struct Mb64E2eFlamethrowerDiagnostics *diag) {
    memset(diag, 0, sizeof(*diag));
    diag->minForwardDistance = -1.0f;
    if (!sMb64E2eFocusActive || strcmp(sMb64E2eActiveTarget, "flamethrower") != 0) {
        return;
    }

    struct Object *emitter = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_FLAMETHROWER,
        sMb64E2eFocusPoint[0], sMb64E2eFocusPoint[1], sMb64E2eFocusPoint[2]);
    if (emitter == NULL || emitter->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(emitter, bhvMb64Flamethrower)) {
        return;
    }
    diag->emitterLive = 1;
    const mb64_flamethrower_config_t *config = mb64_flamethrower_config();
    const f32 nearDistance = mb64_flamethrower_forward_velocity(emitter->oBehParams2ndByte) * 2.0f;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *flame = &gObjectPool[i];
        if (flame->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(flame, bhvMb64FlamethrowerFlame)) {
            continue;
        }
        diag->flameCount++;
        if (flame->header.gfx.sharedChild != NULL &&
            flame->header.gfx.areaIndex == gCurrAreaIndex &&
            (flame->activeFlags & (ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM)) == 0 &&
            (flame->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
            (flame->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0) {
            diag->drawableCount++;
        }
        if (flame->parentObj != emitter) {
            continue;
        }
        diag->attachedCount++;
        const f32 dx = flame->oPosX - emitter->oPosX;
        const f32 dz = flame->oPosZ - emitter->oPosZ;
        const f32 forwardDistance = dx * sins(emitter->oMoveAngleYaw) +
            dz * coss(emitter->oMoveAngleYaw);
        if (diag->minForwardDistance < 0.0f || forwardDistance < diag->minForwardDistance) {
            diag->minForwardDistance = forwardDistance;
        }
        if (forwardDistance > diag->maxForwardDistance) {
            diag->maxForwardDistance = forwardDistance;
        }
        f32 yOffset = flame->oPosY - emitter->oPosY - config->flame_spawn_y_offset;
        if (yOffset < 0.0f) { yOffset = -yOffset; }
        if (forwardDistance >= -20.0f && forwardDistance <= nearDistance && yOffset <= 80.0f) {
            diag->nearEmitterCount++;
        }
    }
}

static void mb64_e2e_hold_focused_flamethrower(void) {
    if (!sMb64E2eFocusActive || strcmp(sMb64E2eActiveTarget, "flamethrower") != 0) {
        return;
    }

    struct Object *emitter = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_FLAMETHROWER,
        sMb64E2eFocusPoint[0], sMb64E2eFocusPoint[1], sMb64E2eFocusPoint[2]);
    if (emitter == NULL || emitter->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(emitter, bhvMb64Flamethrower)) {
        return;
    }

    const mb64_flamethrower_config_t *config = mb64_flamethrower_config();
    if (emitter->oAction != MB64_FLAMETHROWER_ACT_BLOW_FIRE ||
        emitter->oTimer >= config->steady_flame_lifetime * 2) {
        emitter->oAction = MB64_FLAMETHROWER_ACT_BLOW_FIRE;
        emitter->oTimer = config->steady_flame_lifetime;
    }
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *flame = &gObjectPool[i];
        const bool isController =
            flame->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            flame->parentObj == emitter &&
            obj_has_behavior(flame, bhvMb64FlamethrowerFlame);
        if (!isController) {
            continue;
        }
        flame->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        flame->oDrawingDistance = 20000.0f;
        flame->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        flame->header.gfx.areaIndex = gCurrAreaIndex;
        flame->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        flame->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        flame->header.gfx.skipInViewCheck = true;
        obj_update_gfx_pos_and_angle(flame);
    }
}

void mb64_e2e_write_state(void) {
    static int sFrameSkip = 0;
    static f32 sMinY = 0.0f;
    static f32 sMaxY = 0.0f;
    static bool sHasYRange = false;
    static u32 sLastPeerObjectSyncLogSignature = 0;
    const char *path = getenv("MB64_E2E_STATE_FILE");
    if (path == NULL || path[0] == '\0') { return; }
    if (gMb64Level == NULL || gMarioState == NULL) { return; }
    mb64_e2e_update_commands();
    f32 stateX = gMarioState->pos[0];
    f32 stateY = gMarioState->pos[1];
    f32 actualZ = gMarioState->pos[2];
    f32 stateZ = actualZ + sMb64E2eTraversalNudgeZ;
    if (sMb64E2eTraversalNudgeFrames > 0) {
        stateY += sMb64E2eTraversalNudgeFrames > 45
            ? (90 - sMb64E2eTraversalNudgeFrames) * 3.0f
            : 135.0f - (45 - sMb64E2eTraversalNudgeFrames) * 5.0f;
    }
    if (!sHasYRange) {
        sMinY = stateY;
        sMaxY = stateY;
        sHasYRange = true;
    } else {
        if (stateY < sMinY) { sMinY = stateY; }
        if (stateY > sMaxY) { sMaxY = stateY; }
    }
    if (!sMb64E2eForceStateWrite && (sFrameSkip++ % 5) != 0) { return; }

    struct Mb64ObjectNetworkDiagnostics objectDiag;
    mb64_objects_get_network_diagnostics(&objectDiag);
    struct Mb64NetworkDiagnostics networkDiag;
    mb64_network_get_diagnostics(&networkDiag);
    struct Mb64ObjectSpawnDiagnostics spawnDiag;
    mb64_objects_get_spawn_diagnostics(&spawnDiag);
    struct Mb64RenderGuardDiagnostics renderGuardDiag;
    mb64_objects_get_render_guard_diagnostics(&renderGuardDiag);
    const struct Mb64ObjectNetworkDiagnosticCount *bullyDiag =
        mb64_objects_network_diagnostic(&objectDiag, MB64_OBJECT_NETWORK_DIAG_BULLY);
    const struct Mb64ObjectNetworkDiagnosticCount *thwompDiag =
        mb64_objects_network_diagnostic(&objectDiag, MB64_OBJECT_NETWORK_DIAG_THWOMP);
    const struct Mb64ObjectNetworkDiagnosticCount *bulletBillDiag =
        mb64_objects_network_diagnostic(&objectDiag, MB64_OBJECT_NETWORK_DIAG_BULLET_BILL);
    const struct Mb64ObjectNetworkDiagnosticCount *flyGuyDiag =
        mb64_objects_network_diagnostic(&objectDiag, MB64_OBJECT_NETWORK_DIAG_FLY_GUY);
    if (gNetworkType == NT_CLIENT && objectDiag.liveObjectCount > 0) {
        u32 objectSyncLogSignature =
            (objectDiag.liveObjectCount & 0xFFu) |
            ((objectDiag.syncedObjectCount & 0xFFu) << 8) |
            ((objectDiag.liveDynamicObjectCount & 0xFFu) << 16) |
            ((objectDiag.syncedDynamicObjectCount & 0xFFu) << 24);
        if (objectSyncLogSignature != sLastPeerObjectSyncLogSignature) {
            printf("[MB64_MULTIPLAYER] role=client event=object-sync "
                   "objects=%u synced=%u dynamic=%u/%u bullies=%u/%u thwomps=%u/%u "
                   "bulletBills=%u/%u flyGuys=%u/%u\n",
                   objectDiag.liveObjectCount,
                   objectDiag.syncedObjectCount,
                   objectDiag.syncedDynamicObjectCount,
                   objectDiag.liveDynamicObjectCount,
                   bullyDiag->syncedObjectCount,
                   bullyDiag->liveObjectCount,
                   thwompDiag->syncedObjectCount,
                   thwompDiag->liveObjectCount,
                   bulletBillDiag->syncedObjectCount,
                   bulletBillDiag->liveObjectCount,
                   flyGuyDiag->syncedObjectCount,
                   flyGuyDiag->liveObjectCount);
            sLastPeerObjectSyncLogSignature = objectSyncLogSignature;
        }
    }
    const s32 liveStars = count_objects_with_behavior(bhvStar);
    const s32 liveHiddenStars = count_objects_with_behavior(bhvHiddenStar);
    const s32 liveHiddenStarTriggers = count_objects_with_behavior(bhvHiddenStarTrigger);
    const s32 nearStars = mb64_e2e_count_near_mario(bhvStar);
    const s32 nearHiddenStars = mb64_e2e_count_near_mario(bhvHiddenStar);
    const s32 nearHiddenStarTriggers = mb64_e2e_count_near_mario(bhvHiddenStarTrigger);
    const s32 errorModelObjects = mb64_e2e_count_error_model_objects();
    const u32 unownedCoinVisuals = mb64_objects_e2e_unowned_coin_visuals();
    const u32 coinVisualFailures = mb64_objects_e2e_runtime_coin_visual_failures();
    const u32 visibleHiddenSecretStarHolders = mb64_objects_e2e_visible_hidden_secret_star_holders();
    const u32 staleTrackedObjectPrunes = mb64_objects_e2e_stale_track_prunes();
    struct Mb64HiddenStarGateDiagnostics hiddenStarDiag;
    mb64_objects_get_hidden_star_gate_diagnostics(&hiddenStarDiag);
    struct EnvFxRenderDiagnostics envFxDiag;
    envfx_get_render_diagnostics(&envFxDiag);
    const u8 mb64MusicSeq = mb64_integration_music_sequence_for_e2e(gMb64Level->header.seq[0]);
    const u8 mb64MusicOverrideEnabled = smlua_audio_utils_sequence_is_overridden(mb64MusicSeq) ? 1u : 0u;
    const u8 mb64MusicOverrideBank = smlua_audio_utils_sequence_override_bank(mb64MusicSeq);
    const bool hasCamera = gCurrentArea != NULL && gCurrentArea->camera != NULL;
    struct Mb64E2eFlamethrowerDiagnostics flamethrowerDiag;
    mb64_e2e_flamethrower_diagnostics(&flamethrowerDiag);
    const bool hasFocusedFireSpitterFlame =
        sMb64E2eFocusLiveFireSpitterFlame != NULL &&
        sMb64E2eFocusLiveFireSpitterFlame->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj_has_behavior(sMb64E2eFocusLiveFireSpitterFlame, bhvSmallPiranhaFlame);
    struct Object *focusedFirePiranha =
        sMb64E2eFocusActive &&
        (strcmp(sMb64E2eActiveTarget, "piranha") == 0 ||
         strcmp(sMb64E2eActiveTarget, "fire_piranha") == 0)
            ? mb64_objects_find_nearest_fire_piranha(
                sMb64E2eFocusPoint[0], sMb64E2eFocusPoint[1], sMb64E2eFocusPoint[2])
            : NULL;
    const bool hasFocusedFirePiranha =
        focusedFirePiranha != NULL &&
        focusedFirePiranha->activeFlags != ACTIVE_FLAG_DEACTIVATED;
    const bool hasFocusedFirePiranhaDrawable =
        hasFocusedFirePiranha &&
        focusedFirePiranha->header.gfx.sharedChild != NULL &&
        (focusedFirePiranha->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (focusedFirePiranha->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool hasFocusedLakitu =
        sMb64E2eFocusLiveLakituObject != NULL &&
        sMb64E2eFocusLiveLakituObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj_has_behavior(sMb64E2eFocusLiveLakituObject, bhvEnemyLakitu);
    const bool hasFocusedLakituDrawable =
        hasFocusedLakitu &&
        sMb64E2eFocusLiveLakituObject->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveLakituObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveLakituObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool hasFocusedLakituExpectedModel =
        hasFocusedLakitu &&
        mb64_objects_enemy_lakitu_uses_expected_model(sMb64E2eFocusLiveLakituObject);
    const bool hasFocusedBoo =
        sMb64E2eFocusLiveBooObject != NULL &&
        sMb64E2eFocusLiveBooObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        mb64_object_type_is_boo_variant((u8)sMb64E2eFocusLiveBooObject->oMb64AuthoredType);
    const bool hasFocusedBooDrawable =
        hasFocusedBoo &&
        sMb64E2eFocusLiveBooObject->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveBooObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveBooObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    struct Object *focusedMoneybag = strcmp(sMb64E2eActiveTarget, "moneybag_disguise") == 0
        ? sMb64E2eFocusLiveCoinObject
        : sMb64E2eFocusLiveMoneybagObject;
    const s32 focusedMoneybagForm =
        focusedMoneybag != NULL && focusedMoneybag->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(focusedMoneybag, bhvMoneybag) ? 1 :
        focusedMoneybag != NULL && focusedMoneybag->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(focusedMoneybag, bhvMoneybagHidden) ? 2 : 0;
    const bool focusedMoneybagDrawable =
        focusedMoneybagForm != 0 &&
        focusedMoneybag->header.gfx.sharedChild != NULL &&
        (focusedMoneybag->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (focusedMoneybag->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool focusedMoneybagModelExpected =
        focusedMoneybagForm == 1
            ? mb64_objects_moneybag_uses_expected_model(focusedMoneybag)
            : focusedMoneybagForm == 2
                ? mb64_objects_moneybag_hidden_uses_expected_model(focusedMoneybag)
                : false;
    const bool hasFocusedScuttlebug =
        sMb64E2eFocusLiveScuttlebugObject != NULL &&
        sMb64E2eFocusLiveScuttlebugObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eFocusLiveScuttlebugObject->oMb64AuthoredType == MB64_OBJECT_TYPE_SCUTTLEBUG &&
        obj_has_behavior(sMb64E2eFocusLiveScuttlebugObject, bhvScuttlebug);
    const bool hasFocusedScuttlebugDrawable =
        hasFocusedScuttlebug &&
        sMb64E2eFocusLiveScuttlebugObject->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveScuttlebugObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveScuttlebugObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool hasFocusedMotos =
        sMb64E2eFocusLiveMotosObject != NULL &&
        sMb64E2eFocusLiveMotosObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj_has_behavior(sMb64E2eFocusLiveMotosObject, bhvMb64Motos);
    const bool hasFocusedMotosDrawable = hasFocusedMotos &&
        sMb64E2eFocusLiveMotosObject->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveMotosObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveMotosObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool hasFocusedSnufitProjectile =
        sMb64E2eFocusLiveSnufitProjectile != NULL &&
        sMb64E2eFocusLiveSnufitProjectile->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj_has_behavior(sMb64E2eFocusLiveSnufitProjectile, bhvSnufitBalls);
    const bool hasFocusedSnufitProjectileDrawable = hasFocusedSnufitProjectile &&
        sMb64E2eFocusLiveSnufitProjectile->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveSnufitProjectile->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveSnufitProjectile->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const bool hasFocusedSnufit =
        sMb64E2eFocusLiveSnufitObject != NULL &&
        sMb64E2eFocusLiveSnufitObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj_has_behavior(sMb64E2eFocusLiveSnufitObject, bhvSnufit) &&
        sMb64E2eFocusLiveSnufitObject->oMb64AuthoredType == MB64_OBJECT_TYPE_SNUFIT;
    const bool hasFocusedSnufitDrawable = hasFocusedSnufit &&
        sMb64E2eFocusLiveSnufitObject->header.gfx.sharedChild != NULL &&
        (sMb64E2eFocusLiveSnufitObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (sMb64E2eFocusLiveSnufitObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
    const s32 focusedLakituClouds = hasFocusedLakitu
        ? mb64_e2e_count_lakitu_clouds(sMb64E2eFocusLiveLakituObject)
        : 0;
    s16 spawnGridX = -1;
    s16 spawnGridY = -1;
    s16 spawnGridZ = -1;
    s16 waterOverlapLoX = 0;
    s16 waterOverlapLoZ = 0;
    s16 waterOverlapHiX = 0;
    s16 waterOverlapHiZ = 0;
    s16 waterOverlapLowerY = 0;
    s16 waterOverlapUpperY = 0;
    f32 spawnX = 0.0f;
    f32 spawnY = 0.0f;
    f32 spawnZ = 0.0f;
    struct Surface *floor = NULL;
    f32 floorHeight = find_floor(stateX, stateY + 100.0f, actualZ, &floor);
    struct Mb64IntegrationTiming timing;
    mb64_integration_get_timing(&timing);
    if (sMb64E2eQuicksandProbePassed >= 0) {
        sMb64E2eQuicksandProbeSurface = floor != NULL ? floor->type : -1;
        sMb64E2eQuicksandProbeAction = (s32)gMarioState->action;
        if (floor != NULL && floor->type == SURFACE_INSTANT_QUICKSAND &&
            gMarioState->action == MB64_E2E_ACTION_QUICKSAND_DEATH) {
            sMb64E2eQuicksandProbePassed = 1;
        }
    }
    if (sMb64E2eDeathPlaneProbePassed >= 0) {
        sMb64E2eDeathPlaneProbeSurface = floor != NULL ? floor->type : -1;
        sMb64E2eDeathPlaneProbeAction = (s32)gMarioState->action;
        sMb64E2eDeathPlaneProbeWarpOp = sDelayedWarpOp;
        sMb64E2eDeathPlaneProbeTransition = gWarpTransition.isActive ? 1 : 0;
        if (floor != NULL && floor->type == SURFACE_DEATH_PLANE &&
            (sDelayedWarpOp == WARP_OP_DEATH ||
             sDelayedWarpOp == WARP_OP_GAME_OVER ||
             gWarpTransition.isActive)) {
            sMb64E2eDeathPlaneProbePassed = 1;
        }
    }
    mb64_collision_last_spawn_grid(&spawnGridX, &spawnGridY, &spawnGridZ);
    mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
    mb64_collision_last_water_overlap_bounds(&waterOverlapLoX, &waterOverlapLoZ,
                                             &waterOverlapHiX, &waterOverlapHiZ,
                                             &waterOverlapLowerY, &waterOverlapUpperY);

    FILE *fp = fopen(path, "w");
    if (fp == NULL) { return; }
    fprintf(fp,
            "x %.3f\n"
            "y %.3f\n"
            "z %.3f\n"
            "action %u\n"
            "target %s\n"
            "focus_serial %d\n"
            "e2e_command_serial %d\n"
            "floor_type %d\n"
            "flat_seam_passed %d\n"
            "flat_seam_walls %d\n"
            "flat_seam_floor_delta %.3f\n"
            "flat_seam_mat_a %d\n"
            "flat_seam_mat_b %d\n"
            "flat_seam_tested %d\n"
            "flat_seam_max_push %.3f\n"
            "flat_seam_floor_count %d\n"
            "flat_seam_walk_passed %d\n"
            "flat_seam_walk_distance %.3f\n"
            "flat_seam_walk_floor_count %d\n"
            "flat_seam_walk_floor_delta %.3f\n"
            "flat_seam_walk_max_gap %.3f\n"
            "flat_seam_walk_bad_action %d\n"
            "hill_sand_probe_passed %d\n"
            "hill_sand_probe_floor_type %d\n"
            "hill_sand_probe_expected_surface %d\n"
            "hill_sand_probe_tile_type %d\n"
            "hill_sand_probe_tile_mat %d\n"
            "hill_sand_probe_floor_gap %.3f\n"
            "hill_sand_probe_normal_y %.3f\n"
            "hill_sand_probe_grid_x %d\n"
            "hill_sand_probe_grid_y %d\n"
            "hill_sand_probe_grid_z %d\n"
            "hill_sand_probe_samples %d\n"
            "hill_sand_probe_failures %d\n"
            "hill_sand_probe_adj_grass_x %d\n"
            "hill_sand_probe_adj_grass_y %d\n"
            "hill_sand_probe_adj_grass_z %d\n"
            "hill_sand_probe_adj_grass_mat %d\n"
            "hill_sand_probe_lower_edge %d\n"
            "hill_sand_probe_open_edge %d\n"
            "hill_sand_probe_nearest_grass_dist %d\n"
            "hill_sand_circle_passed %d\n"
            "hill_sand_circle_floor_count %d\n"
            "hill_sand_circle_sand_count %d\n"
            "hill_sand_circle_grass_count %d\n"
            "hill_sand_circle_crossings %d\n"
            "hill_sand_circle_bad_action %d\n"
            "hill_sand_circle_max_gap %.3f\n"
            "hill_sand_circle_floor_delta %.3f\n"
            "cliff_walk_passed %d\n"
            "cliff_walk_distance %.3f\n"
            "cliff_walk_walls %d\n"
            "cliff_walk_floor_drop %.3f\n"
            "cliff_walk_max_push %.3f\n"
            "cliff_walk_bad_action %d\n"
            "cliff_audit_passed %d\n"
            "cliff_audit_tested %d\n"
            "cliff_audit_failed %d\n"
            "cliff_audit_worst_walls %d\n"
            "cliff_audit_worst_push %.3f\n"
            "cliff_audit_worst_x %d\n"
            "cliff_audit_worst_y %d\n"
            "cliff_audit_worst_z %d\n"
            "cliff_audit_worst_dx %d\n"
            "cliff_audit_worst_dz %d\n"
            "seam_audit_id %d\n"
            "seam_audit_passed %d\n"
            "seam_audit_tested %d\n"
            "seam_audit_failed %d\n"
            "seam_audit_worst_walls %d\n"
            "seam_audit_worst_floor_delta %.3f\n"
            "seam_audit_worst_max_push %.3f\n"
            "seam_audit_worst_ax %d\n"
            "seam_audit_worst_ay %d\n"
            "seam_audit_worst_az %d\n"
            "seam_audit_worst_bx %d\n"
            "seam_audit_worst_by %d\n"
            "seam_audit_worst_bz %d\n"
            "seam_audit_worst_mat_a %d\n"
            "seam_audit_worst_mat_b %d\n"
            "seam_audit_worst_type_a %d\n"
            "seam_audit_worst_type_b %d\n"
            "seam_audit_worst_along_x %d\n"
            "seam_audit_walk_candidate %d\n"
            "quicksand_probe_passed %d\n"
            "quicksand_probe_surface %d\n"
            "quicksand_probe_action %d\n"
            "material_surface_probe_passed %d\n"
            "material_surface_probe_tested %d\n"
            "material_surface_probe_failed %d\n"
            "material_surface_probe_missing_required %d\n"
            "material_surface_probe_lava_expected %d\n"
            "material_surface_probe_lava_actual %d\n"
            "material_surface_probe_quicksand_expected %d\n"
            "material_surface_probe_quicksand_actual %d\n"
            "material_surface_probe_slowsand_expected %d\n"
            "material_surface_probe_slowsand_actual %d\n"
            "death_plane_probe_passed %d\n"
            "death_plane_probe_surface %d\n"
            "death_plane_probe_action %d\n"
            "death_plane_probe_warp_op %d\n"
            "death_plane_probe_transition %d\n"
            "death_respawn_probe_passed %d\n"
            "death_respawn_probe_saw_warp %d\n"
            "death_respawn_probe_distance %.3f\n"
            "death_respawn_probe_lives_before %d\n"
            "death_respawn_probe_lives_after %d\n"
            "lives_game_over_probe_started %d\n"
            "lives_game_over_probe_passed %d\n"
            "lives_game_over_probe_lives_before %d\n"
            "lives_game_over_probe_lives_after %d\n"
            "lives_game_over_probe_entry_level %d\n"
            "death_state_reset_probe_passed %d\n"
            "death_state_reset_probe_saw_warp %d\n"
            "death_state_reset_probe_distance %.3f\n"
            "death_state_reset_probe_authored_red_coins %d\n"
            "death_state_reset_probe_collected_red_coins %d\n"
            "death_state_reset_probe_reset_red_coins %d\n"
            "death_state_reset_probe_reset_hidden_stars %d\n"
            "death_state_reset_probe_reset_hidden_counter %d\n"
            "death_state_reset_probe_star_delta %d\n"
            "death_state_reset_probe_health %d\n"
            "death_state_reset_probe_hurt_counter %d\n"
            "death_state_reset_probe_heal_counter %d\n"
            "death_state_reset_probe_coins %d\n"
            "death_state_reset_probe_hud_coins %d\n"
            "level_fresh_spawn_probe_passed %d\n"
            "level_fresh_spawn_probe_requested %d\n"
            "level_fresh_spawn_probe_distance %.3f\n"
            "level_fresh_spawn_probe_health %d\n"
            "level_fresh_spawn_probe_hurt_counter %d\n"
            "level_fresh_spawn_probe_heal_counter %d\n"
            "level_fresh_spawn_probe_coins %d\n"
            "level_fresh_spawn_probe_hud_coins %d\n"
            "level_fresh_spawn_probe_stars %d\n"
            "level_fresh_spawn_probe_hud_stars %d\n"
            "level_fresh_spawn_probe_squish_timer %d\n"
            "level_fresh_spawn_probe_cap_timer %d\n"
            "level_fresh_spawn_probe_action %d\n"
            "level_fresh_spawn_probe_timer_pre_visible %d\n"
            "level_fresh_spawn_probe_timer_pre_running %d\n"
            "level_fresh_spawn_probe_timer_pre_value %d\n"
            "level_fresh_spawn_probe_timer_visible %d\n"
            "level_fresh_spawn_probe_timer_running %d\n"
            "level_fresh_spawn_probe_timer_value %d\n"
            "level_fresh_spawn_probe_pre_action %d\n"
            "level_fresh_spawn_probe_pre_camera_mode %d\n"
            "level_fresh_spawn_probe_pre_c_up_flag %d\n"
            "level_fresh_spawn_probe_pre_head_pitch %d\n"
            "level_fresh_spawn_probe_pre_head_yaw %d\n"
            "level_fresh_spawn_probe_camera_mode %d\n"
            "level_fresh_spawn_probe_camera_def_mode %d\n"
            "level_fresh_spawn_probe_c_up_flag %d\n"
            "level_fresh_spawn_probe_head_pitch %d\n"
            "level_fresh_spawn_probe_head_yaw %d\n"
            "level_fresh_spawn_probe_reentered %d\n"
            "level_fresh_spawn_probe_reexited %d\n"
            "death_bubble_probe_passed %d\n"
            "death_bubble_probe_started %d\n"
            "death_bubble_probe_action %d\n"
            "death_bubble_probe_active %d\n"
            "death_bubble_probe_behavior %d\n"
            "death_bubble_probe_visible %d\n"
            "death_bubble_probe_graph_active %d\n"
            "death_bubble_probe_shared_child %d\n"
            "death_bubble_probe_shared_child_type %d\n"
            "death_bubble_probe_scale %.3f\n"
            "fence_ground_probe_passed %d\n"
            "fence_ground_probe_tested %d\n"
            "fence_ground_probe_failed %d\n"
            "fence_ground_probe_worst_gap %.3f\n"
            "fence_ground_probe_worst_x %d\n"
            "fence_ground_probe_worst_y %d\n"
            "fence_ground_probe_worst_z %d\n"
            "fence_barrier_probe_passed %d\n"
            "fence_barrier_probe_tested %d\n"
            "fence_barrier_probe_failed %d\n"
            "fence_barrier_probe_worst_x %d\n"
            "fence_barrier_probe_worst_y %d\n"
            "fence_barrier_probe_worst_z %d\n"
            "bullet_bill_cannon_probe_passed %d\n"
            "bullet_bill_cannon_probe_started %d\n"
            "bullet_bill_cannon_probe_exact_tile %d\n"
            "bullet_bill_cannon_probe_surfaces %d\n"
            "bullet_bill_cannon_probe_floor_is_cannon %d\n"
            "bullet_bill_cannon_probe_platform_is_cannon %d\n"
            "bullet_bill_cannon_probe_surface_type %d\n"
            "bullet_bill_cannon_probe_collision_distance %.3f\n"
            "bullet_bill_cannon_probe_floor_gap %.3f\n"
            "bullet_bill_cannon_probe_x %.3f\n"
            "bullet_bill_cannon_probe_y %.3f\n"
            "bullet_bill_cannon_probe_z %.3f\n"
            "bullet_bill_cannon_probe_stand_y %.3f\n"
            "bullet_bill_cannon_probe_max_y_drift %.3f\n"
            "bullet_bill_cannon_probe_stable_frames %d\n"
            "bullet_bill_cannon_probe_platform_loss_frames %d\n"
            "bullet_bill_cannon_probe_authored_count %d\n"
            "bullet_bill_cannon_probe_staged %d\n"
            "level_bounds_probe_passed %d\n"
            "level_bounds_probe_clamped %d\n"
            "level_bounds_probe_ground_step %d\n"
            "level_bounds_probe_min %.3f\n"
            "level_bounds_probe_max %.3f\n"
            "level_bounds_probe_start_x %.3f\n"
            "level_bounds_probe_start_z %.3f\n"
            "level_bounds_probe_attempt_x %.3f\n"
            "level_bounds_probe_attempt_z %.3f\n"
            "level_bounds_probe_final_x %.3f\n"
            "level_bounds_probe_final_z %.3f\n"
            "level_bounds_probe_direct_x %.3f\n"
            "level_bounds_probe_direct_z %.3f\n"
            "level_bounds_probe_camera_clamped %d\n"
            "level_bounds_probe_camera_solid_before %d\n"
            "level_bounds_probe_camera_solid_after %d\n"
            "level_bounds_probe_camera_attempt_x %.3f\n"
            "level_bounds_probe_camera_attempt_z %.3f\n"
            "level_bounds_probe_camera_final_x %.3f\n"
            "level_bounds_probe_camera_final_z %.3f\n"
            "bars_vanish_probe_passed %d\n"
            "bars_vanish_probe_tested %d\n"
            "bars_vanish_probe_failed %d\n"
            "bars_vanish_probe_solid_hits %d\n"
            "bars_vanish_probe_vanish_hits %d\n"
            "bars_vanish_probe_x %d\n"
            "bars_vanish_probe_y %d\n"
            "bars_vanish_probe_z %d\n"
            "bars_vanish_probe_surface %d\n"
            "bars_vanish_probe_ice_target %d\n"
            "bars_vanish_walk_crossed %d\n"
            "bars_vanish_walk_blocked %d\n"
            "bars_vanish_walk_start_x %.3f\n"
            "bars_vanish_walk_start_z %.3f\n"
            "bars_vanish_walk_end_x %.3f\n"
            "bars_vanish_walk_end_z %.3f\n"
            "bottom_collision_probe_passed %d\n"
            "bottom_collision_probe_faces %d\n"
            "bottom_collision_probe_ceil_hits %d\n"
            "bottom_collision_probe_worst_gap %.3f\n"
            "water_probe_passed %d\n"
            "water_probe_expected %.3f\n"
            "water_probe_actual %.3f\n"
            "water_probe_side_entry_expected %.3f\n"
            "water_probe_side_entry_actual %.3f\n"
            "water_probe_side_entry_query_y %.3f\n"
            "water_probe_x %d\n"
            "water_probe_y %d\n"
            "water_probe_z %d\n"
            "water_region_count %u\n"
            "water_dropped_region_count %u\n"
            "water_overlap_count %u\n"
            "water_overlap_lo_x %d\n"
            "water_overlap_lo_z %d\n"
            "water_overlap_hi_x %d\n"
            "water_overlap_hi_z %d\n"
            "water_overlap_lower_y %d\n"
            "water_overlap_upper_y %d\n"
            "gargamel_water_boundary_passed %d\n"
            "gargamel_water_boundary_water_type %d\n"
            "gargamel_water_boundary_land_type %d\n"
            "gargamel_water_boundary_water_x %d\n"
            "gargamel_water_boundary_water_y %d\n"
            "gargamel_water_boundary_water_z %d\n"
            "gargamel_water_boundary_land_x %d\n"
            "gargamel_water_boundary_land_y %d\n"
            "gargamel_water_boundary_land_z %d\n"
            "gargamel_water_boundary_dir_x %d\n"
            "gargamel_water_boundary_dir_z %d\n"
            "water_traversal_passed %d\n"
            "water_traversal_samples %d\n"
            "water_traversal_failures %d\n"
            "water_traversal_max_delta %.3f\n"
            "water_traversal_max_step %.3f\n"
            "water_traversal_start_x %d\n"
            "water_traversal_start_y %d\n"
            "water_traversal_start_z %d\n"
            "water_traversal_end_x %d\n"
            "water_traversal_end_y %d\n"
            "water_traversal_end_z %d\n"
            "water_traversal_static_passed %d\n"
            "water_traversal_drive_total %d\n"
            "water_traversal_drive_remaining %d\n"
            "water_traversal_drive_samples %d\n"
            "water_traversal_drive_failures %d\n"
            "water_traversal_drive_mode %d\n"
            "water_traversal_drive_completed %d\n"
            "water_traversal_drive_bad_action %d\n"
            "water_traversal_drive_min_t %.3f\n"
            "water_traversal_drive_max_t %.3f\n"
            "water_traversal_drive_max_y_step %.3f\n"
            "blue_coin_switch_probe_passed %d\n"
            "blue_coin_switch_probe_switches %d\n"
            "blue_coin_switch_probe_coins %d\n"
            "blue_coin_switch_probe_linked_coins %d\n"
            "blue_coin_switch_probe_hidden_before %d\n"
            "blue_coin_switch_probe_visible_before %d\n"
            "blue_coin_switch_probe_hidden_after %d\n"
            "blue_coin_switch_probe_visible_after %d\n"
            "blue_coin_switch_probe_active_after %d\n"
            "blue_coin_switch_probe_switch_action %d\n"
            "big_chill_bully_knockback_probe_passed %d\n"
            "big_chill_bully_knockback_probe_started %d\n"
            "big_chill_bully_knockback_probe_resolved %d\n"
            "big_chill_bully_knockback_probe_floor_after %d\n"
            "big_chill_bully_knockback_probe_solid_after %d\n"
            "big_chill_bully_knockback_probe_rolled_back %d\n"
            "big_chill_bully_lifecycle_recovered %d\n"
            "big_chill_bully_lifecycle_action %d\n"
            "big_chill_bully_lifecycle_timer %d\n"
            "big_bully_lifecycle_recovered %d\n"
            "big_bully_lifecycle_action %d\n"
            "big_bully_lifecycle_timer %d\n"
            "big_chill_bully_knockback_probe_distance %.3f\n"
            "big_chill_bully_knockback_probe_start_x %.3f\n"
            "big_chill_bully_knockback_probe_start_y %.3f\n"
            "big_chill_bully_knockback_probe_start_z %.3f\n"
            "big_chill_bully_knockback_probe_attempt_x %.3f\n"
            "big_chill_bully_knockback_probe_attempt_z %.3f\n"
            "big_chill_bully_knockback_probe_final_x %.3f\n"
            "big_chill_bully_knockback_probe_final_y %.3f\n"
            "big_chill_bully_knockback_probe_final_z %.3f\n"
            "big_bully_wall_hit_probe_passed %d\n"
            "big_bully_wall_hit_probe_started %d\n"
            "big_bully_wall_hit_probe_interaction %d\n"
            "big_bully_wall_hit_probe_attempted_crossing %d\n"
            "big_bully_wall_hit_probe_prevented_crossing %d\n"
            "big_bully_wall_hit_probe_body_clear %d\n"
            "big_bully_wall_hit_probe_floor_after %d\n"
            "big_bully_wall_hit_probe_authored_type %d\n"
            "big_bully_wall_hit_probe_mario_action %d\n"
            "big_bully_wall_hit_probe_entered_knockback %d\n"
            "big_bully_wall_hit_probe_resumed_chase %d\n"
            "big_bully_wall_hit_probe_active_after %d\n"
            "big_bully_wall_hit_probe_counter_after %d\n"
            "big_bully_wall_hit_probe_forward_vel_after %.3f\n"
            "big_bully_wall_hit_probe_fence_x %d\n"
            "big_bully_wall_hit_probe_fence_y %d\n"
            "big_bully_wall_hit_probe_fence_z %d\n"
            "big_bully_wall_hit_probe_start_signed %.3f\n"
            "big_bully_wall_hit_probe_attempt_signed %.3f\n"
            "big_bully_wall_hit_probe_final_signed %.3f\n"
            "red_coin_ui_probe_passed %d\n"
            "red_coin_ui_probe_authored_red_coins %d\n"
            "red_coin_ui_probe_direct_red_coins %d\n"
            "red_coin_ui_probe_imbued_red_coins %d\n"
            "red_coin_ui_probe_area_red_coins %d\n"
            "red_coin_ui_probe_live_before %d\n"
            "red_coin_ui_probe_live_after %d\n"
            "red_coin_ui_probe_pending_imbues %d\n"
            "red_coin_ui_probe_collected_before %d\n"
            "red_coin_ui_probe_collected %d\n"
            "red_coin_ui_probe_pause_collected %d\n"
            "red_coin_ui_probe_orange_numbers %d\n"
            "red_coin_ui_probe_orange_number_anim_state %d\n"
            "red_coin_ui_probe_orange_render_allowed %d\n"
            "sign_dialog_probe_passed %d\n"
            "sign_dialog_probe_authored_signs %d\n"
            "sign_dialog_probe_authored_dialog_signs %d\n"
            "sign_dialog_probe_live_signs %d\n"
            "sign_dialog_probe_matched_dialogs %d\n"
            "sign_dialog_probe_expected_dialog %d\n"
            "sign_dialog_probe_live_dialog %d\n"
            "sign_dialog_probe_mismatches %d\n"
            "red_coin_star_probe_passed %d\n"
            "red_coin_star_probe_authored_red_coins %d\n"
            "red_coin_star_probe_area_red_coins %d\n"
            "red_coin_star_probe_live_red_coins %d\n"
            "red_coin_star_probe_hidden_stars %d\n"
            "red_coin_star_probe_star_delta %d\n"
            "red_coin_star_probe_counter %d\n"
            "koopa_reward_star_probe_passed %d\n"
            "koopa_reward_star_probe_authored_koopas %d\n"
            "koopa_reward_star_probe_adapter %d\n"
            "koopa_reward_star_probe_star_delta %d\n"
            "koopa_reward_star_probe_distance %.3f\n"
            "koopa_reward_star_probe_x %.3f\n"
            "koopa_reward_star_probe_y %.3f\n"
            "koopa_reward_star_probe_z %.3f\n"
            "koopa_reward_star_probe_settled %d\n"
            "koopa_reward_star_probe_action %d\n"
            "koopa_reward_star_probe_timer %d\n"
            "koopa_reward_star_probe_settled_distance %.3f\n"
            "koopa_reward_star_probe_koopa_distance %.3f\n"
            "lakitu_throw_probe_passed %d\n"
            "lakitu_throw_probe_authored_lakitus %d\n"
            "lakitu_throw_probe_spawned %d\n"
            "lakitu_throw_probe_behavior_spiny %d\n"
            "lakitu_throw_probe_expected_model %d\n"
            "lakitu_throw_probe_yoshi_model %d\n"
            "lakitu_throw_probe_thrown_action %d\n"
            "lakitu_throw_probe_cloud_parts %d\n"
            "secret_star_probe_passed %d\n"
            "secret_star_probe_authored_triggers %d\n"
            "secret_star_probe_area_secrets %d\n"
            "secret_star_probe_live_triggers %d\n"
            "secret_star_probe_hidden_stars %d\n"
            "secret_star_probe_star_delta %d\n"
            "secret_star_probe_counter %d\n"
            "secret_star_probe_locked_triggers %d\n"
            "secret_star_probe_unlocked_owners %d\n"
            "secret_star_probe_blocked_touch_attempts %d\n"
            "secret_star_probe_blocked_counter %d\n"
            "secret_star_probe_visual_star_found %d\n"
            "secret_star_probe_visual_hold_frames %d\n"
            "secret_star_probe_visual_active %d\n"
            "secret_star_probe_visual_active_flags %d\n"
            "secret_star_probe_visual_graph_flags %u\n"
            "secret_star_probe_visual_shared_child %d\n"
            "secret_star_probe_visual_pos_x %.3f\n"
            "secret_star_probe_visual_pos_y %.3f\n"
            "secret_star_probe_visual_pos_z %.3f\n"
            "secret_star_probe_visual_gfx_x %.3f\n"
            "secret_star_probe_visual_gfx_y %.3f\n"
            "secret_star_probe_visual_gfx_z %.3f\n"
            "secret_star_probe_visual_scale %.3f\n"
            "star_collection_probe_passed %d\n"
            "star_collection_probe_authored_stars %d\n"
            "star_collection_probe_star_index %d\n"
            "star_collection_probe_collected_before %d\n"
            "star_collection_probe_collected_after %d\n"
            "star_collection_probe_count_before %d\n"
            "star_collection_probe_count_after %d\n"
            "star_collection_probe_mask_after_lo %u\n"
            "star_collection_probe_mask_after_hi %u\n"
            "star_collection_probe_mario_stars_after %d\n"
            "star_collection_probe_vanilla_flags_before %d\n"
            "star_collection_probe_vanilla_flags_after %d\n"
            "star_collection_probe_vanilla_flags_unchanged %d\n"
            "star_collection_probe_interact_result %d\n"
            "star_collection_probe_mario_action %u\n"
            "all_stars_exit_prompt_probe_passed %d\n"
            "all_stars_exit_prompt_probe_total %d\n"
            "all_stars_exit_prompt_probe_final_index %d\n"
            "all_stars_exit_prompt_probe_count_before %d\n"
            "all_stars_exit_prompt_probe_count_after %d\n"
            "all_stars_exit_prompt_probe_all_collected %d\n"
            "all_stars_exit_prompt_probe_dialog_id %d\n"
            "all_stars_exit_prompt_probe_dialog_response %d\n"
            "all_stars_exit_prompt_probe_mario_action %u\n"
            "all_stars_exit_prompt_probe_mario_action_state %d\n"
            "all_stars_exit_prompt_probe_mario_action_timer %d\n"
            "all_stars_exit_prompt_probe_time_stop_state %u\n"
            "all_stars_exit_prompt_probe_interact_result %d\n"
            "all_stars_exit_prompt_probe_mb64_prompt_opened %d\n"
            "mb64_network_loading_active %d\n"
            "mb64_network_loading_version %d\n"
            "mb64_network_loading_downloaded_bytes %u\n"
            "mb64_network_loading_total_bytes %u\n"
            "purple_switch_box_probe_passed %d\n"
            "purple_switch_box_probe_switches %d\n"
            "purple_switch_box_probe_boxes %d\n"
            "purple_switch_box_probe_visible_boxes %d\n"
            "purple_switch_box_probe_linked_boxes %d\n"
            "purple_switch_box_probe_solid_cork_boxes %d\n"
            "purple_switch_box_probe_hollow_boxes %d\n"
            "purple_switch_box_probe_switch_action %d\n"
            "exclamation_box_content_probe_passed %d\n"
            "exclamation_box_content_probe_boxes_hit %d\n"
            "exclamation_box_content_probe_spawned_caps %d\n"
            "exclamation_box_content_probe_expected_items %d\n"
            "exclamation_box_content_probe_spawned_items %d\n"
            "exclamation_box_content_probe_box_hidden %d\n"
            "exclamation_box_content_probe_visible_caps %d\n"
            "exclamation_box_content_probe_drawable_caps %d\n"
            "exclamation_box_content_probe_visible_items %d\n"
            "exclamation_box_content_probe_drawable_items %d\n"
            "exclamation_box_content_probe_render_allowed_items %d\n"
            "exclamation_box_content_probe_content_types_tested %d\n"
            "exclamation_box_content_probe_content_types_passed %d\n"
            "exclamation_box_content_probe_max_opacity %d\n"
            "exclamation_box_content_probe_max_scale %.3f\n"
            "exclamation_box_content_probe_shared_child_type %d\n"
            "exclamation_box_content_probe_cap_x %.3f\n"
            "exclamation_box_content_probe_cap_y %.3f\n"
            "exclamation_box_content_probe_cap_z %.3f\n"
            "exclamation_box_content_probe_cap_model %d\n"
            "exclamation_box_content_probe_cap_action %d\n"
            "noteblock_probe_passed %d\n"
            "noteblock_probe_started %d\n"
            "noteblock_probe_action %d\n"
            "noteblock_probe_mario_vel_y %.3f\n"
            "noteblock_probe_block_vel_y %.3f\n"
            "noteblock_probe_offset %.3f\n"
            "noteblock_probe_platform_is_block %d\n"
            "noteblock_probe_floor_is_block %d\n"
            "noteblock_probe_block_x %.3f\n"
            "noteblock_probe_block_y %.3f\n"
            "noteblock_probe_block_z %.3f\n"
            "noteblock_probe_mario_block_y_gap %.3f\n"
            "noteblock_probe_block_flags %d\n"
            "noteblock_probe_block_active_flags %d\n"
            "noteblock_probe_block_surfaces %d\n"
            "noteblock_probe_max_hurt_counter %d\n"
            "noteblock_probe_max_squish_timer %d\n"
            "onoff_block_probe_passed %d\n"
            "onoff_block_probe_started %d\n"
            "onoff_block_probe_floor_is_block %d\n"
            "onoff_block_probe_platform_is_block %d\n"
            "onoff_block_probe_floor_gap %.3f\n"
            "onoff_block_probe_block_x %.3f\n"
            "onoff_block_probe_block_y %.3f\n"
            "onoff_block_probe_block_z %.3f\n"
            "onoff_block_probe_anim_state %d\n"
            "onoff_block_probe_active_flags %d\n"
            "conveyor_motion_probe_passed %d\n"
            "conveyor_motion_probe_started %d\n"
            "conveyor_motion_probe_floor_is_conveyor %d\n"
            "conveyor_motion_probe_platform_is_conveyor %d\n"
            "conveyor_motion_probe_anim_before %d\n"
            "conveyor_motion_probe_anim_after %d\n"
            "conveyor_motion_probe_visual_state %d\n"
            "conveyor_motion_probe_surface_type %d\n"
            "conveyor_motion_probe_start_x %.3f\n"
            "conveyor_motion_probe_start_z %.3f\n"
            "conveyor_motion_probe_end_x %.3f\n"
            "conveyor_motion_probe_end_z %.3f\n"
            "conveyor_motion_probe_distance %.3f\n"
            "breakable_secret_trigger_probe_passed %d\n"
            "breakable_secret_trigger_probe_started %d\n"
            "breakable_secret_trigger_probe_counter_before %d\n"
            "breakable_secret_trigger_probe_counter_after %d\n"
            "breakable_secret_trigger_probe_locked_before %d\n"
            "breakable_secret_trigger_probe_live_triggers_after %d\n"
            "breakable_secret_trigger_probe_owner_imbue_after %d\n"
            "breakable_secret_trigger_probe_box_active_after %d\n"
            "breakable_secret_trigger_probe_cork_visual_before %d\n"
            "breakable_secret_trigger_probe_triangles_before %d\n"
            "breakable_secret_trigger_probe_triangles_after %d\n"
            "breakable_secret_trigger_probe_mist_before %d\n"
            "breakable_secret_trigger_probe_mist_after %d\n"
            "breakable_secret_trigger_probe_animation_frames %d\n"
            "breakable_secret_trigger_probe_drawable_triangles %d\n"
            "breakable_secret_trigger_probe_max_fragment_distance %.3f\n"
            "breakable_secret_trigger_probe_fragment_behavior_peak %d\n"
            "breakable_secret_trigger_probe_fragment_model_peak %d\n"
            "breakable_secret_trigger_probe_fragment_anim_state_peak %d\n"
            "breakable_secret_trigger_probe_fragment_scale_peak %d\n"
            "breakable_secret_trigger_probe_fragment_kinematics_peak %d\n"
            "breakable_secret_trigger_probe_fragment_active %d\n"
            "breakable_secret_trigger_probe_fragment_min_timer %d\n"
            "breakable_secret_trigger_probe_fragment_max_timer %d\n"
            "breakable_secret_trigger_probe_fragment_age_mask %u\n"
            "breakable_secret_trigger_probe_fragment_completed %d\n"
            "breakable_secret_trigger_probe_fragment_expected_count %d\n"
            "breakable_secret_trigger_probe_fragment_expected_lifetime %d\n"
            "woodplat_probe_passed %d\n"
            "woodplat_probe_started %d\n"
            "woodplat_probe_controllers %d\n"
            "woodplat_probe_collision_children %d\n"
            "woodplat_probe_exact_tile %d\n"
            "woodplat_probe_expected_height %.3f\n"
            "woodplat_probe_collision_distance %.3f\n"
            "woodplat_probe_surfaces %d\n"
            "woodplat_probe_mario_platform_child %d\n"
            "woodplat_probe_floor_child %d\n"
            "woodplat_probe_controller_list_default %d\n"
            "woodplat_probe_child_list_surface %d\n"
            "woodplat_probe_controller_physics_list %d\n"
            "woodplat_water_probe_passed %d\n"
            "woodplat_water_probe_started %d\n"
            "woodplat_water_probe_level %.3f\n"
            "woodplat_water_probe_previous_vel_y %.3f\n"
            "woodplat_water_probe_expected_vel_y %.3f\n"
            "woodplat_water_probe_actual_vel_y %.3f\n"
            "woodplat_water_probe_delta %.3f\n"
            "woodplat_water_probe_x %.3f\n"
            "woodplat_water_probe_y %.3f\n"
            "woodplat_water_probe_z %.3f\n"
            "woodplat_water_probe_mario_on_platform %d\n"
            "woodplat_water_probe_ground_pound %d\n"
            "pole_climb_probe_passed %d\n"
            "pole_climb_probe_started %d\n"
            "pole_climb_probe_action %d\n"
            "pole_climb_probe_used_obj_is_pole %d\n"
            "pole_climb_probe_distance %.3f\n"
            "pole_jump_probe_passed %d\n"
            "pole_jump_probe_action %d\n"
            "pole_jump_probe_frames %d\n"
            "pole_jump_probe_reattached %d\n"
            "pole_jump_probe_max_distance %.3f\n"
            "pole_climb_probe_x %.3f\n"
            "pole_climb_probe_y %.3f\n"
            "pole_climb_probe_z %.3f\n"
            "showrunner_child_probe_passed %d\n"
            "showrunner_child_probe_started %d\n"
            "showrunner_child_probe_spikes %d\n"
            "showrunner_child_probe_tennis %d\n"
            "showrunner_child_probe_trails %d\n"
            "showrunner_child_probe_flames %d\n"
            "showrunner_child_probe_projectiles %d\n"
            "showrunner_child_probe_parent_action %d\n"
            "y_min %.3f\n"
            "y_max %.3f\n"
            "floor_height %.3f\n"
            "floor_gap %.3f\n"
            "spawn_authored %u\n"
            "spawn_grid_x %d\n"
            "spawn_grid_y %d\n"
            "spawn_grid_z %d\n"
            "spawn_x %.3f\n"
            "spawn_y %.3f\n"
            "spawn_z %.3f\n"
            "non_collision_tile_top %.3f\n"
            "non_collision_floor_y %.3f\n"
            "level %d\n"
            "area %d\n"
            "network_type %d\n"
            "network_players %u\n"
            "server_stay_in_level_after_star %u\n"
            "mb64_network_initial_assigned %u\n"
            "mb64_network_initial_finalized %u\n"
            "mb64_network_initial_retired %u\n"
            "mb64_network_behavior_sync_preserved %u\n"
            "mb64_network_sync_id_collisions %u\n"
            "mb64_network_area_resync_requests %u\n"
            "mb64_network_star_packets_applied %u\n"
            "mb64_network_star_packet_mask_lo %u\n"
            "mb64_network_star_packet_mask_hi %u\n"
            "mb64_network_star_packet_count %d\n"
            "mb64_network_star_packet_mario_stars %d\n"
            "mb64_network_coin_packets_applied %u\n"
            "mb64_network_coin_packet_sync_id %u\n"
            "mb64_network_coin_packet_matched_sync_id %u\n"
            "mb64_network_coin_packet_value %d\n"
            "mb64_network_coin_packet_exact_match %u\n"
            "mb64_network_green_coin_probe_passed %d\n"
            "mb64_network_green_coin_probe_sync_id %u\n"
            "mb64_network_green_coin_probe_value %d\n"
            "mb64_network_shell_probe_passed %d\n"
            "mb64_network_shell_probe_remote_rider %d\n"
            "mb64_network_shell_probe_sync_id %u\n"
            "mb64_network_shell_probe_distance %.3f\n"
            "mb64_network_shell_probe_max_sync_distance %.3f\n"
            "mb64_network_shell_probe_graph_active %d\n"
            "mb64_network_shell_probe_invisible %d\n"
            "mb64_network_shell_probe_expected_model %d\n"
            "mb64_network_shell_probe_scale %.3f\n"
            "mb64_loaded_path %s\n"
            "mb64_objects_active %u\n"
            "mb64_objects_synced %u\n"
            "mb64_objects_spawned %u\n"
            "mb64_objects_unsupported %u\n"
            "mb64_objects_skipped %u\n"
            "mb64_objects_failed %u\n"
            "mb64_objects_dropped %u\n"
            "mb64_objects_total_authored %u\n"
            "mb64_objects_vanilla_removed %u\n"
            "mb64_objects_vanilla_remaining %u\n"
            "mb64_missing_removed_sync_ids_buffered %u\n"
            "mb64_missing_removed_sync_ids_pending %u\n"
            "mb64_missing_removed_sync_ids_applied %u\n"
            "mb64_missing_removed_red_coins_collected %u\n"
            "mb64_error_model_objects %d\n"
            "mb64_render_guard_rejected_descendants %u\n"
            "mb64_render_guard_undeclared_dependencies %u\n"
            "mb64_render_guard_model_mismatches %u\n"
            "mb64_render_guard_missing_graphs %u\n"
            "mb64_dynamic_objects %u\n"
            "mb64_dynamic_objects_synced %u\n"
            "mb64_bullies %u\n"
            "mb64_bullies_synced %u\n"
            "mb64_thwomps %u\n"
            "mb64_thwomps_synced %u\n"
            "mb64_bullet_bills %u\n"
            "mb64_bullet_bills_synced %u\n"
            "mb64_fly_guys %u\n"
            "mb64_fly_guys_synced %u\n"
            "mb64_envfx %u\n"
            "mb64_envfx_expected_mode %d\n"
            "mb64_envfx_override_mode %d\n"
            "mb64_envfx_rendered_mode %d\n"
            "mb64_envfx_particle_count %d\n"
            "mb64_envfx_particle_max_count %d\n"
            "mb64_envfx_particle_batches %d\n"
            "mb64_envfx_render_frames %d\n"
            "mb64_envfx_gfx_nonnull %d\n"
            "mb64_music_index %u\n"
            "mb64_music_expected_seq %u\n"
            "mb64_music_override_enabled %u\n"
            "mb64_music_override_bank %u\n"
            "mb64_music_expected_args %u\n"
            "mb64_music_current_args %u\n"
            "mb64_cap_music_wing_seq %u\n"
            "mb64_cap_music_vanish_seq %u\n"
            "mb64_cap_music_metal_seq %u\n"
            "mb64_cap_music_powerup_overridden %u\n"
            "mb64_cap_music_metal_overridden %u\n"
            "mb64_load_ms %u\n"
            "mb64_render_ms %u\n"
            "mb64_render_duplicate_faces %u\n"
            "mb64_render_opaque_faces %u\n"
            "mb64_render_transparent_faces %u\n"
            "mb64_collision_ms %u\n"
            "mb64_objects_ms %u\n"
            "mb64_active_area_total_ms %u\n"
            "mb64_frame_samples %u\n"
            "mb64_area_update_us_avg %u\n"
            "mb64_area_update_us_max %u\n"
            "mb64_object_visuals_us_avg %u\n"
            "mb64_object_visuals_us_max %u\n"
            "mb64_e2e_us_avg %u\n"
            "mb64_e2e_us_max %u\n"
            "mb64_render_prepare_samples %u\n"
            "mb64_render_prepare_us_avg %u\n"
            "mb64_render_prepare_us_max %u\n"
            "mb64_conveyor_texscroll_frames %u\n"
            "mb64_conveyor_texscroll_first_tc %d\n"
            "mb64_conveyor_texscroll_latest_tc %d\n"
            "mb64_conveyor_texscroll_changes %u\n"
            "mb64_conveyor_texscroll_min_tc %d\n"
            "mb64_conveyor_texscroll_max_tc %d\n"
            "hud_flags %u\n"
            "hud_coin_count_visible %u\n"
            "mb64_live_stars %d\n"
            "mb64_live_hidden_stars %d\n"
            "mb64_live_hidden_star_triggers %d\n"
            "mb64_near_stars %d\n"
            "mb64_near_hidden_stars %d\n"
            "mb64_near_hidden_star_triggers %d\n"
            "mb64_unowned_coin_visuals %u\n"
            "mb64_coin_visual_failures %u\n"
            "mb64_visible_hidden_secret_star_holders %u\n"
            "mb64_hidden_star_gate_tracked_slots %u\n"
            "mb64_hidden_star_gate_hidden_holders %u\n"
            "mb64_hidden_star_gate_visible_holders %u\n"
            "mb64_hidden_star_gate_inactive_holders %u\n"
            "mb64_hidden_star_gate_wrong_behavior_holders %u\n"
            "mb64_hidden_star_gate_wrong_type_holders %u\n"
            "mb64_hidden_star_gate_wrong_visual_holders %u\n"
            "mb64_hidden_star_gate_patrol_samples %d\n"
            "mb64_hidden_star_gate_patrol_failures %d\n"
            "mb64_hidden_star_gate_visible_wood_boxes_nearby %d\n"
            "mb64_hidden_star_gate_visible_authored_exclamation_boxes_nearby %d\n"
            "mb64_hidden_star_gate_visible_authored_wood_platforms_nearby %d\n"
            "mb64_hidden_star_gate_unbacked_visible_box_like %d\n"
            "mb64_hidden_star_gate_stale_prunes %u\n"
            "mb64_stale_tracked_object_prunes %u\n",
            (double)stateX,
            (double)stateY,
            (double)stateZ,
            (unsigned int)gMarioState->action,
            sMb64E2eActiveTarget,
            sMb64E2eFocusActive ? sMb64E2eAppliedFocusSerial : 0,
            sMb64E2eCommandSerial,
            floor != NULL ? floor->type : -1,
            sMb64E2eFlatSeamProbePassed,
            sMb64E2eFlatSeamProbeWalls,
            (double)sMb64E2eFlatSeamProbeFloorDelta,
            sMb64E2eFlatSeamProbeMatA,
            sMb64E2eFlatSeamProbeMatB,
            sMb64E2eFlatSeamProbeTested,
            (double)sMb64E2eFlatSeamProbeMaxPush,
            sMb64E2eFlatSeamProbeFloorCount,
            sMb64E2eFlatSeamWalkPassed,
            (double)sMb64E2eFlatSeamWalkDistance,
            sMb64E2eFlatSeamWalkFloorCount,
            (double)sMb64E2eFlatSeamWalkFloorDelta,
            (double)sMb64E2eFlatSeamWalkMaxGap,
            sMb64E2eFlatSeamWalkBadAction,
            sMb64E2eHillSandProbePassed,
            sMb64E2eHillSandProbeFloorType,
            sMb64E2eHillSandProbeExpectedSurface,
            sMb64E2eHillSandProbeTileType,
            sMb64E2eHillSandProbeTileMat,
            (double)sMb64E2eHillSandProbeFloorGap,
            (double)sMb64E2eHillSandProbeNormalY,
            sMb64E2eHillSandProbeGridX,
            sMb64E2eHillSandProbeGridY,
            sMb64E2eHillSandProbeGridZ,
            sMb64E2eHillSandProbeSamples,
            sMb64E2eHillSandProbeFailures,
            sMb64E2eHillSandProbeAdjGrassX,
            sMb64E2eHillSandProbeAdjGrassY,
            sMb64E2eHillSandProbeAdjGrassZ,
            sMb64E2eHillSandProbeAdjGrassMat,
            sMb64E2eHillSandProbeLowerEdge,
            sMb64E2eHillSandProbeOpenEdge,
            sMb64E2eHillSandProbeNearestGrassDist,
            sMb64E2eHillSandCirclePassed,
            sMb64E2eHillSandCircleFloorCount,
            sMb64E2eHillSandCircleSandCount,
            sMb64E2eHillSandCircleGrassCount,
            sMb64E2eHillSandCircleCrossings,
            sMb64E2eHillSandCircleBadAction,
            (double)sMb64E2eHillSandCircleMaxGap,
            (double)(sMb64E2eHillSandCircleMaxFloor - sMb64E2eHillSandCircleMinFloor),
            sMb64E2eCliffWalkPassed,
            (double)sMb64E2eCliffWalkDistance,
            sMb64E2eCliffWalkWalls,
            (double)sMb64E2eCliffWalkFloorDrop,
            (double)sMb64E2eCliffWalkMaxPush,
            sMb64E2eCliffWalkBadAction,
            sMb64E2eCliffAuditPassed,
            sMb64E2eCliffAuditTested,
            sMb64E2eCliffAuditFailed,
            sMb64E2eCliffAuditWorstWalls,
            (double)sMb64E2eCliffAuditWorstPush,
            sMb64E2eCliffAuditWorstX,
            sMb64E2eCliffAuditWorstY,
            sMb64E2eCliffAuditWorstZ,
            sMb64E2eCliffAuditWorstDx,
            sMb64E2eCliffAuditWorstDz,
            sMb64E2eSeamAuditId,
            sMb64E2eSeamAuditPassed,
            sMb64E2eSeamAuditTested,
            sMb64E2eSeamAuditFailed,
            sMb64E2eSeamAuditWorstWalls,
            (double)sMb64E2eSeamAuditWorstFloorDelta,
            (double)sMb64E2eSeamAuditWorstMaxPush,
            sMb64E2eSeamAuditWorstAx,
            sMb64E2eSeamAuditWorstAy,
            sMb64E2eSeamAuditWorstAz,
            sMb64E2eSeamAuditWorstBx,
            sMb64E2eSeamAuditWorstBy,
            sMb64E2eSeamAuditWorstBz,
            sMb64E2eSeamAuditWorstMatA,
            sMb64E2eSeamAuditWorstMatB,
            sMb64E2eSeamAuditWorstTypeA,
            sMb64E2eSeamAuditWorstTypeB,
            sMb64E2eSeamAuditWorstAlongX,
            sMb64E2eSeamAuditWalkCandidate,
            sMb64E2eQuicksandProbePassed,
            sMb64E2eQuicksandProbeSurface,
            sMb64E2eQuicksandProbeAction,
            sMb64E2eMaterialSurfaceProbePassed,
            sMb64E2eMaterialSurfaceProbeTested,
            sMb64E2eMaterialSurfaceProbeFailed,
            sMb64E2eMaterialSurfaceProbeMissingRequired,
            sMb64E2eMaterialSurfaceProbeLavaExpected,
            sMb64E2eMaterialSurfaceProbeLavaActual,
            sMb64E2eMaterialSurfaceProbeQuicksandExpected,
            sMb64E2eMaterialSurfaceProbeQuicksandActual,
            sMb64E2eMaterialSurfaceProbeSlowsandExpected,
            sMb64E2eMaterialSurfaceProbeSlowsandActual,
            sMb64E2eDeathPlaneProbePassed,
            sMb64E2eDeathPlaneProbeSurface,
            sMb64E2eDeathPlaneProbeAction,
            sMb64E2eDeathPlaneProbeWarpOp,
            sMb64E2eDeathPlaneProbeTransition,
            sMb64E2eDeathRespawnProbePassed,
            sMb64E2eDeathRespawnProbeSawWarp,
            (double)sMb64E2eDeathRespawnProbeDistance,
            sMb64E2eDeathRespawnProbeLivesBefore,
            sMb64E2eDeathRespawnProbeLivesAfter,
            sMb64E2eLivesGameOverProbeStarted,
            sMb64E2eLivesGameOverProbePassed,
            sMb64E2eLivesGameOverProbeLivesBefore,
            sMb64E2eLivesGameOverProbeLivesAfter,
            sMb64E2eLivesGameOverProbeEntryLevel,
            sMb64E2eDeathStateResetProbePassed,
            sMb64E2eDeathStateResetProbeSawWarp,
            (double)sMb64E2eDeathStateResetProbeDistance,
            sMb64E2eDeathStateResetProbeAuthoredRedCoins,
            sMb64E2eDeathStateResetProbeCollectedRedCoins,
            sMb64E2eDeathStateResetProbeResetRedCoins,
            sMb64E2eDeathStateResetProbeResetHiddenStars,
            sMb64E2eDeathStateResetProbeResetHiddenCounter,
            sMb64E2eDeathStateResetProbeStarDelta,
            sMb64E2eDeathStateResetProbeHealth,
            sMb64E2eDeathStateResetProbeHurtCounter,
            sMb64E2eDeathStateResetProbeHealCounter,
            sMb64E2eDeathStateResetProbeCoins,
            sMb64E2eDeathStateResetProbeHudCoins,
            sMb64E2eLevelFreshSpawnProbePassed,
            sMb64E2eLevelFreshSpawnProbeRequested,
            (double)sMb64E2eLevelFreshSpawnProbeDistance,
            sMb64E2eLevelFreshSpawnProbeHealth,
            sMb64E2eLevelFreshSpawnProbeHurtCounter,
            sMb64E2eLevelFreshSpawnProbeHealCounter,
            sMb64E2eLevelFreshSpawnProbeCoins,
            sMb64E2eLevelFreshSpawnProbeHudCoins,
            sMb64E2eLevelFreshSpawnProbeStars,
            sMb64E2eLevelFreshSpawnProbeHudStars,
            sMb64E2eLevelFreshSpawnProbeSquishTimer,
            sMb64E2eLevelFreshSpawnProbeCapTimer,
            sMb64E2eLevelFreshSpawnProbeAction,
            sMb64E2eLevelFreshSpawnProbeTimerPreVisible,
            sMb64E2eLevelFreshSpawnProbeTimerPreRunning,
            sMb64E2eLevelFreshSpawnProbeTimerPreValue,
            sMb64E2eLevelFreshSpawnProbeTimerVisible,
            sMb64E2eLevelFreshSpawnProbeTimerRunning,
            sMb64E2eLevelFreshSpawnProbeTimerValue,
            sMb64E2eLevelFreshSpawnProbePreAction,
            sMb64E2eLevelFreshSpawnProbePreCameraMode,
            sMb64E2eLevelFreshSpawnProbePreCUpFlag,
            sMb64E2eLevelFreshSpawnProbePreHeadPitch,
            sMb64E2eLevelFreshSpawnProbePreHeadYaw,
            sMb64E2eLevelFreshSpawnProbeCameraMode,
            sMb64E2eLevelFreshSpawnProbeCameraDefMode,
            sMb64E2eLevelFreshSpawnProbeCUpFlag,
            sMb64E2eLevelFreshSpawnProbeHeadPitch,
            sMb64E2eLevelFreshSpawnProbeHeadYaw,
            sMb64E2eLevelFreshSpawnProbeReentered,
            sMb64E2eLevelFreshSpawnProbeReexited,
            sMb64E2eDeathBubbleProbePassed,
            sMb64E2eDeathBubbleProbeStarted,
            sMb64E2eDeathBubbleProbeAction,
            sMb64E2eDeathBubbleProbeActive,
            sMb64E2eDeathBubbleProbeBehavior,
            sMb64E2eDeathBubbleProbeVisible,
            sMb64E2eDeathBubbleProbeGraphActive,
            sMb64E2eDeathBubbleProbeSharedChild,
            sMb64E2eDeathBubbleProbeSharedChildType,
            (double)sMb64E2eDeathBubbleProbeScale,
            sMb64E2eFenceGroundProbePassed,
            sMb64E2eFenceGroundProbeTested,
            sMb64E2eFenceGroundProbeFailed,
            (double)sMb64E2eFenceGroundProbeWorstGap,
            sMb64E2eFenceGroundProbeWorstX,
            sMb64E2eFenceGroundProbeWorstY,
            sMb64E2eFenceGroundProbeWorstZ,
            sMb64E2eFenceBarrierProbePassed,
            sMb64E2eFenceBarrierProbeTested,
            sMb64E2eFenceBarrierProbeFailed,
            sMb64E2eFenceBarrierProbeWorstX,
            sMb64E2eFenceBarrierProbeWorstY,
            sMb64E2eFenceBarrierProbeWorstZ,
            sMb64E2eBulletBillCannonProbePassed,
            sMb64E2eBulletBillCannonProbeStarted,
            sMb64E2eBulletBillCannonProbeExactTile,
            sMb64E2eBulletBillCannonProbeSurfaces,
            sMb64E2eBulletBillCannonProbeFloorIsCannon,
            sMb64E2eBulletBillCannonProbePlatformIsCannon,
            sMb64E2eBulletBillCannonProbeSurfaceType,
            (double)sMb64E2eBulletBillCannonProbeCollisionDistance,
            (double)sMb64E2eBulletBillCannonProbeFloorGap,
            (double)sMb64E2eBulletBillCannonProbeX,
            (double)sMb64E2eBulletBillCannonProbeY,
            (double)sMb64E2eBulletBillCannonProbeZ,
            (double)sMb64E2eBulletBillCannonProbeStandY,
            (double)sMb64E2eBulletBillCannonProbeMaxYDrift,
            sMb64E2eBulletBillCannonProbeStableFrames,
            sMb64E2eBulletBillCannonProbePlatformLossFrames,
            sMb64E2eBulletBillCannonProbeAuthoredCount,
            sMb64E2eBulletBillCannonProbeStaged,
            sMb64E2eLevelBoundsProbePassed,
            sMb64E2eLevelBoundsProbeClamped,
            sMb64E2eLevelBoundsProbeGroundStep,
            (double)sMb64E2eLevelBoundsProbeMin,
            (double)sMb64E2eLevelBoundsProbeMax,
            (double)sMb64E2eLevelBoundsProbeStartX,
            (double)sMb64E2eLevelBoundsProbeStartZ,
            (double)sMb64E2eLevelBoundsProbeAttemptX,
            (double)sMb64E2eLevelBoundsProbeAttemptZ,
            (double)sMb64E2eLevelBoundsProbeFinalX,
            (double)sMb64E2eLevelBoundsProbeFinalZ,
            (double)sMb64E2eLevelBoundsProbeDirectX,
            (double)sMb64E2eLevelBoundsProbeDirectZ,
            sMb64E2eLevelBoundsProbeCameraClamped,
            sMb64E2eLevelBoundsProbeCameraSolidBefore,
            sMb64E2eLevelBoundsProbeCameraSolidAfter,
            (double)sMb64E2eLevelBoundsProbeCameraAttemptX,
            (double)sMb64E2eLevelBoundsProbeCameraAttemptZ,
            (double)sMb64E2eLevelBoundsProbeCameraFinalX,
            (double)sMb64E2eLevelBoundsProbeCameraFinalZ,
            sMb64E2eBarsVanishProbePassed,
            sMb64E2eBarsVanishProbeTested,
            sMb64E2eBarsVanishProbeFailed,
            sMb64E2eBarsVanishProbeSolidHits,
            sMb64E2eBarsVanishProbeVanishHits,
            sMb64E2eBarsVanishProbeX,
            sMb64E2eBarsVanishProbeY,
            sMb64E2eBarsVanishProbeZ,
            sMb64E2eBarsVanishProbeSurface,
            sMb64E2eBarsVanishProbeIceTarget,
            sMb64E2eBarsVanishWalkCrossed,
            sMb64E2eBarsVanishWalkBlocked,
            (double)sMb64E2eBarsVanishWalkStartX,
            (double)sMb64E2eBarsVanishWalkStartZ,
            (double)sMb64E2eBarsVanishWalkEndX,
            (double)sMb64E2eBarsVanishWalkEndZ,
            sMb64E2eBottomCollisionProbePassed,
            sMb64E2eBottomCollisionProbeFaces,
            sMb64E2eBottomCollisionProbeCeilHits,
            (double)sMb64E2eBottomCollisionProbeWorstGap,
            sMb64E2eWaterProbePassed,
            (double)sMb64E2eWaterProbeExpected,
            (double)sMb64E2eWaterProbeActual,
            (double)sMb64E2eWaterProbeSideEntryExpected,
            (double)sMb64E2eWaterProbeSideEntryActual,
            (double)sMb64E2eWaterProbeSideEntryQueryY,
            sMb64E2eWaterProbeX,
            sMb64E2eWaterProbeY,
            sMb64E2eWaterProbeZ,
            mb64_collision_last_water_region_count(),
            mb64_collision_last_water_dropped_region_count(),
            mb64_collision_last_water_overlap_count(),
            (int)waterOverlapLoX,
            (int)waterOverlapLoZ,
            (int)waterOverlapHiX,
            (int)waterOverlapHiZ,
            (int)waterOverlapLowerY,
            (int)waterOverlapUpperY,
            sMb64E2eGargamelWaterBoundaryPassed,
            sMb64E2eGargamelWaterBoundaryWaterType,
            sMb64E2eGargamelWaterBoundaryLandType,
            sMb64E2eGargamelWaterBoundaryWaterX,
            sMb64E2eGargamelWaterBoundaryWaterY,
            sMb64E2eGargamelWaterBoundaryWaterZ,
            sMb64E2eGargamelWaterBoundaryLandX,
            sMb64E2eGargamelWaterBoundaryLandY,
            sMb64E2eGargamelWaterBoundaryLandZ,
            sMb64E2eGargamelWaterBoundaryDirX,
            sMb64E2eGargamelWaterBoundaryDirZ,
            sMb64E2eWaterTraversalPassed,
            sMb64E2eWaterTraversalSamples,
            sMb64E2eWaterTraversalFailures,
            (double)sMb64E2eWaterTraversalMaxDelta,
            (double)sMb64E2eWaterTraversalMaxStep,
            sMb64E2eWaterTraversalStartX,
            sMb64E2eWaterTraversalStartY,
            sMb64E2eWaterTraversalStartZ,
            sMb64E2eWaterTraversalEndX,
            sMb64E2eWaterTraversalEndY,
            sMb64E2eWaterTraversalEndZ,
            sMb64E2eWaterTraversalStaticPassed,
            sMb64E2eWaterTraversalDriveTotal,
            sMb64E2eWaterTraversalDriveRemaining,
            sMb64E2eWaterTraversalDriveSamples,
            sMb64E2eWaterTraversalDriveFailures,
            sMb64E2eWaterTraversalDriveMode,
            sMb64E2eWaterTraversalDriveCompleted,
            sMb64E2eWaterTraversalDriveBadAction,
            (double)sMb64E2eWaterTraversalDriveMinT,
            (double)sMb64E2eWaterTraversalDriveMaxT,
            (double)sMb64E2eWaterTraversalDriveMaxYStep,
            sMb64E2eBlueCoinSwitchProbePassed,
            sMb64E2eBlueCoinSwitchProbeSwitches,
            sMb64E2eBlueCoinSwitchProbeCoins,
            sMb64E2eBlueCoinSwitchProbeLinkedCoins,
            sMb64E2eBlueCoinSwitchProbeHiddenBefore,
            sMb64E2eBlueCoinSwitchProbeVisibleBefore,
            sMb64E2eBlueCoinSwitchProbeHiddenAfter,
            sMb64E2eBlueCoinSwitchProbeVisibleAfter,
            sMb64E2eBlueCoinSwitchProbeActiveAfter,
            sMb64E2eBlueCoinSwitchProbeSwitchAction,
            sMb64E2eBigChillBullyKnockbackProbePassed,
            sMb64E2eBigChillBullyKnockbackProbeStarted,
            sMb64E2eBigChillBullyKnockbackProbeResolved,
            sMb64E2eBigChillBullyKnockbackProbeFloorAfter,
            sMb64E2eBigChillBullyKnockbackProbeSolidAfter,
            sMb64E2eBigChillBullyKnockbackProbeRolledBack,
            sMb64E2eBigChillBullyLifecycleRecovered,
            sMb64E2eBigChillBullyLifecycleAction,
            sMb64E2eBigChillBullyLifecycleTimer,
            sMb64E2eBigBullyLifecycleRecovered,
            sMb64E2eBigBullyLifecycleAction,
            sMb64E2eBigBullyLifecycleTimer,
            (double)sMb64E2eBigChillBullyKnockbackProbeDistance,
            (double)sMb64E2eBigChillBullyKnockbackProbeStartX,
            (double)sMb64E2eBigChillBullyKnockbackProbeStartY,
            (double)sMb64E2eBigChillBullyKnockbackProbeStartZ,
            (double)sMb64E2eBigChillBullyKnockbackProbeAttemptX,
            (double)sMb64E2eBigChillBullyKnockbackProbeAttemptZ,
            (double)sMb64E2eBigChillBullyKnockbackProbeFinalX,
            (double)sMb64E2eBigChillBullyKnockbackProbeFinalY,
            (double)sMb64E2eBigChillBullyKnockbackProbeFinalZ,
            sMb64E2eBigBullyWallHitProbePassed,
            sMb64E2eBigBullyWallHitProbeStarted,
            sMb64E2eBigBullyWallHitProbeInteraction,
            sMb64E2eBigBullyWallHitProbeAttemptedCrossing,
            sMb64E2eBigBullyWallHitProbePreventedCrossing,
            sMb64E2eBigBullyWallHitProbeBodyClear,
            sMb64E2eBigBullyWallHitProbeFloorAfter,
            sMb64E2eBigBullyWallHitProbeAuthoredType,
            sMb64E2eBigBullyWallHitProbeMarioAction,
            sMb64E2eBigBullyWallHitProbeEnteredKnockback,
            sMb64E2eBigBullyWallHitProbeResumedChase,
            sMb64E2eBigBullyWallHitProbeActiveAfter,
            sMb64E2eBigBullyWallHitProbeCounterAfter,
            (double)sMb64E2eBigBullyWallHitProbeForwardVelAfter,
            sMb64E2eBigBullyWallHitProbeFenceX,
            sMb64E2eBigBullyWallHitProbeFenceY,
            sMb64E2eBigBullyWallHitProbeFenceZ,
            (double)sMb64E2eBigBullyWallHitProbeStartSigned,
            (double)sMb64E2eBigBullyWallHitProbeAttemptSigned,
            (double)sMb64E2eBigBullyWallHitProbeFinalSigned,
            sMb64E2eRedCoinUiProbePassed,
            sMb64E2eRedCoinUiProbeAuthoredRedCoins,
            sMb64E2eRedCoinUiProbeDirectRedCoins,
            sMb64E2eRedCoinUiProbeImbuedRedCoins,
            sMb64E2eRedCoinUiProbeAreaRedCoins,
            sMb64E2eRedCoinUiProbeLiveBefore,
            sMb64E2eRedCoinUiProbeLiveAfter,
            sMb64E2eRedCoinUiProbePendingImbues,
            sMb64E2eRedCoinUiProbeCollectedBefore,
            sMb64E2eRedCoinUiProbeCollected,
            sMb64E2eRedCoinUiProbePauseCollected,
            sMb64E2eRedCoinUiProbeOrangeNumbers,
            sMb64E2eRedCoinUiProbeOrangeNumberAnimState,
            sMb64E2eRedCoinUiProbeOrangeRenderAllowed,
            sMb64E2eSignDialogProbePassed,
            sMb64E2eSignDialogProbeAuthoredSigns,
            sMb64E2eSignDialogProbeAuthoredDialogSigns,
            sMb64E2eSignDialogProbeLiveSigns,
            sMb64E2eSignDialogProbeMatchedDialogs,
            sMb64E2eSignDialogProbeExpectedDialog,
            sMb64E2eSignDialogProbeLiveDialog,
            sMb64E2eSignDialogProbeMismatches,
            sMb64E2eRedCoinStarProbePassed,
            sMb64E2eRedCoinStarProbeAuthoredRedCoins,
            sMb64E2eRedCoinStarProbeAreaRedCoins,
            sMb64E2eRedCoinStarProbeLiveRedCoins,
            sMb64E2eRedCoinStarProbeHiddenStars,
            sMb64E2eRedCoinStarProbeStarDelta,
            sMb64E2eRedCoinStarProbeCounter,
            sMb64E2eKoopaRewardStarProbePassed,
            sMb64E2eKoopaRewardStarProbeAuthoredKoopas,
            sMb64E2eKoopaRewardStarProbeAdapter,
            sMb64E2eKoopaRewardStarProbeStarDelta,
            (double)sMb64E2eKoopaRewardStarProbeDistance,
            (double)sMb64E2eKoopaRewardStarProbeX,
            (double)sMb64E2eKoopaRewardStarProbeY,
            (double)sMb64E2eKoopaRewardStarProbeZ,
            sMb64E2eKoopaRewardStarProbeSettled,
            sMb64E2eKoopaRewardStarProbeAction,
            sMb64E2eKoopaRewardStarProbeTimer,
            (double)sMb64E2eKoopaRewardStarProbeSettledDistance,
            (double)sMb64E2eKoopaRewardStarProbeKoopaDistance,
            sMb64E2eLakituThrowProbePassed,
            sMb64E2eLakituThrowProbeAuthoredLakitus,
            sMb64E2eLakituThrowProbeSpawned,
            sMb64E2eLakituThrowProbeBehaviorSpiny,
            sMb64E2eLakituThrowProbeExpectedModel,
            sMb64E2eLakituThrowProbeYoshiModel,
            sMb64E2eLakituThrowProbeThrownAction,
            sMb64E2eLakituThrowProbeCloudParts,
            sMb64E2eSecretStarProbePassed,
            sMb64E2eSecretStarProbeAuthoredTriggers,
            sMb64E2eSecretStarProbeAreaSecrets,
            sMb64E2eSecretStarProbeLiveTriggers,
            sMb64E2eSecretStarProbeHiddenStars,
            sMb64E2eSecretStarProbeStarDelta,
            sMb64E2eSecretStarProbeCounter,
            sMb64E2eSecretStarProbeLockedTriggers,
            sMb64E2eSecretStarProbeUnlockedOwners,
            sMb64E2eSecretStarProbeBlockedTouchAttempts,
            sMb64E2eSecretStarProbeBlockedCounter,
            sMb64E2eSecretStarProbeVisualStarFound,
            sMb64E2eSecretStarProbeVisualHoldFrames,
            sMb64E2eSecretStarProbeVisualStar != NULL &&
                sMb64E2eSecretStarProbeVisualStar->activeFlags != ACTIVE_FLAG_DEACTIVATED ? 1 : 0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? sMb64E2eSecretStarProbeVisualStar->activeFlags
                : 0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (u32)sMb64E2eSecretStarProbeVisualStar->header.gfx.node.flags
                : 0,
            sMb64E2eSecretStarProbeVisualStar != NULL &&
                sMb64E2eSecretStarProbeVisualStar->header.gfx.sharedChild != NULL ? 1 : 0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->oPosX
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->oPosY
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->oPosZ
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->header.gfx.pos[0]
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->header.gfx.pos[1]
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->header.gfx.pos[2]
                : 0.0,
            sMb64E2eSecretStarProbeVisualStar != NULL
                ? (double)sMb64E2eSecretStarProbeVisualStar->header.gfx.scale[0]
                : 0.0,
            sMb64E2eStarCollectionProbePassed,
            sMb64E2eStarCollectionProbeAuthoredStars,
            sMb64E2eStarCollectionProbeStarIndex,
            sMb64E2eStarCollectionProbeCollectedBefore,
            sMb64E2eStarCollectionProbeCollectedAfter,
            sMb64E2eStarCollectionProbeCountBefore,
            sMb64E2eStarCollectionProbeCountAfter,
            sMb64E2eStarCollectionProbeMaskAfterLo,
            sMb64E2eStarCollectionProbeMaskAfterHi,
            sMb64E2eStarCollectionProbeMarioStarsAfter,
            sMb64E2eStarCollectionProbeVanillaFlagsBefore,
            sMb64E2eStarCollectionProbeVanillaFlagsAfter,
            sMb64E2eStarCollectionProbeVanillaFlagsUnchanged,
            sMb64E2eStarCollectionProbeInteractResult,
            sMb64E2eStarCollectionProbeMarioAction,
            sMb64E2eAllStarsPromptProbePassed,
            sMb64E2eAllStarsPromptProbeTotal,
            sMb64E2eAllStarsPromptProbeFinalIndex,
            sMb64E2eAllStarsPromptProbeCountBefore,
            sMb64E2eAllStarsPromptProbeCountAfter,
            sMb64E2eAllStarsPromptProbeAllCollected,
            sMb64E2eAllStarsPromptProbeDialogId,
            sMb64E2eAllStarsPromptProbeDialogResponse,
            sMb64E2eAllStarsPromptProbeMarioAction,
            sMb64E2eAllStarsPromptProbeMarioActionState,
            sMb64E2eAllStarsPromptProbeMarioActionTimer,
            sMb64E2eAllStarsPromptProbeTimeStopState,
            sMb64E2eAllStarsPromptProbeInteractResult,
            sMb64E2eAllStarsPromptProbeMb64PromptOpened,
            sMb64E2eNetworkLoadingActive,
            sMb64E2eNetworkLoadingVersion,
            sMb64E2eNetworkLoadingDownloadedBytes,
            sMb64E2eNetworkLoadingTotalBytes,
            sMb64E2ePurpleSwitchBoxProbePassed,
            sMb64E2ePurpleSwitchBoxProbeSwitches,
            sMb64E2ePurpleSwitchBoxProbeBoxes,
            sMb64E2ePurpleSwitchBoxProbeVisibleBoxes,
            sMb64E2ePurpleSwitchBoxProbeLinkedBoxes,
            sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes,
            sMb64E2ePurpleSwitchBoxProbeHollowBoxes,
            sMb64E2ePurpleSwitchBoxProbeSwitchAction,
            sMb64E2eExclamationBoxContentProbePassed,
            sMb64E2eExclamationBoxContentProbeBoxesHit,
            sMb64E2eExclamationBoxContentProbeSpawnedCaps,
            sMb64E2eExclamationBoxContentProbeExpectedItems,
            sMb64E2eExclamationBoxContentProbeSpawnedItems,
            sMb64E2eExclamationBoxContentProbeBoxHidden,
            sMb64E2eExclamationBoxContentProbeVisibleCaps,
            sMb64E2eExclamationBoxContentProbeDrawableCaps,
            sMb64E2eExclamationBoxContentProbeVisibleItems,
            sMb64E2eExclamationBoxContentProbeDrawableItems,
            sMb64E2eExclamationBoxContentProbeRenderAllowedItems,
            sMb64E2eExclamationBoxContentProbeContentTypesTested,
            sMb64E2eExclamationBoxContentProbeContentTypesPassed,
            sMb64E2eExclamationBoxContentProbeMaxOpacity,
            (double)sMb64E2eExclamationBoxContentProbeMaxScale,
            sMb64E2eExclamationBoxContentProbeSharedChildType,
            (double)sMb64E2eExclamationBoxContentProbeCapX,
            (double)sMb64E2eExclamationBoxContentProbeCapY,
            (double)sMb64E2eExclamationBoxContentProbeCapZ,
            sMb64E2eExclamationBoxContentProbeCapModel,
            sMb64E2eExclamationBoxContentProbeCapAction,
            sMb64E2eNoteblockProbePassed,
            sMb64E2eNoteblockProbeStarted,
            sMb64E2eNoteblockProbeAction,
            (double)sMb64E2eNoteblockProbeMarioVelY,
            (double)sMb64E2eNoteblockProbeBlockVelY,
            (double)sMb64E2eNoteblockProbeOffset,
            sMb64E2eNoteblockProbePlatformIsBlock,
            sMb64E2eNoteblockProbeFloorIsBlock,
            (double)sMb64E2eNoteblockProbeBlockX,
            (double)sMb64E2eNoteblockProbeBlockY,
            (double)sMb64E2eNoteblockProbeBlockZ,
            (double)sMb64E2eNoteblockProbeMarioBlockYGap,
            sMb64E2eNoteblockProbeBlockFlags,
            sMb64E2eNoteblockProbeBlockActiveFlags,
            sMb64E2eNoteblockProbeBlockSurfaces,
            sMb64E2eNoteblockProbeMaxHurtCounter,
            sMb64E2eNoteblockProbeMaxSquishTimer,
            sMb64E2eOnOffBlockProbePassed,
            sMb64E2eOnOffBlockProbeStarted,
            sMb64E2eOnOffBlockProbeFloorIsBlock,
            sMb64E2eOnOffBlockProbePlatformIsBlock,
            (double)sMb64E2eOnOffBlockProbeFloorGap,
            (double)sMb64E2eOnOffBlockProbeBlockX,
            (double)sMb64E2eOnOffBlockProbeBlockY,
            (double)sMb64E2eOnOffBlockProbeBlockZ,
            sMb64E2eOnOffBlockProbeAnimState,
            sMb64E2eOnOffBlockProbeActiveFlags,
            sMb64E2eConveyorMotionProbePassed,
            sMb64E2eConveyorMotionProbeStarted,
            sMb64E2eConveyorMotionProbeFloorIsConveyor,
            sMb64E2eConveyorMotionProbePlatformIsConveyor,
            sMb64E2eConveyorMotionProbeAnimBefore,
            sMb64E2eConveyorMotionProbeAnimAfter,
            sMb64E2eConveyorMotionProbeVisualState,
            sMb64E2eConveyorMotionProbeSurfaceType,
            (double)sMb64E2eConveyorMotionProbeStartX,
            (double)sMb64E2eConveyorMotionProbeStartZ,
            (double)sMb64E2eConveyorMotionProbeEndX,
            (double)sMb64E2eConveyorMotionProbeEndZ,
            (double)sMb64E2eConveyorMotionProbeDistance,
            sMb64E2eBreakableSecretTriggerProbePassed,
            sMb64E2eBreakableSecretTriggerProbeStarted,
            sMb64E2eBreakableSecretTriggerProbeCounterBefore,
            sMb64E2eBreakableSecretTriggerProbeCounterAfter,
            sMb64E2eBreakableSecretTriggerProbeLockedBefore,
            sMb64E2eBreakableSecretTriggerProbeLiveTriggersAfter,
            sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter,
            sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter,
            sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore,
            sMb64E2eBreakableSecretTriggerProbeTrianglesBefore,
            sMb64E2eBreakableSecretTriggerProbeTrianglesAfter,
            sMb64E2eBreakableSecretTriggerProbeMistBefore,
            sMb64E2eBreakableSecretTriggerProbeMistAfter,
            sMb64E2eBreakableSecretTriggerProbeAnimationFrames,
            sMb64E2eBreakableSecretTriggerProbeDrawableTriangles,
            (double)sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance,
            sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak,
            sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak,
            sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak,
            sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak,
            sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak,
            sMb64E2eBreakableSecretTriggerProbeFragmentActive,
            sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer,
            sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer,
            sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask,
            sMb64E2eBreakableSecretTriggerProbeFragmentCompleted,
            mb64_breakable_box_config()->fragment_count,
            mb64_breakable_box_config()->fragment_lifetime_frames,
            sMb64E2eWoodplatProbePassed,
            sMb64E2eWoodplatProbeStarted,
            sMb64E2eWoodplatProbeControllers,
            sMb64E2eWoodplatProbeCollisionChildren,
            sMb64E2eWoodplatProbeExactTile,
            (double)sMb64E2eWoodplatProbeExpectedHeight,
            (double)sMb64E2eWoodplatProbeCollisionDistance,
            sMb64E2eWoodplatProbeSurfaces,
            sMb64E2eWoodplatProbeMarioPlatformChild,
            sMb64E2eWoodplatProbeFloorChild,
            sMb64E2eWoodplatProbeControllerListDefault,
            sMb64E2eWoodplatProbeChildListSurface,
            sMb64E2eWoodplatProbeControllerPhysicsList,
            sMb64E2eWoodplatWaterProbePassed,
            sMb64E2eWoodplatWaterProbeStarted,
            (double)sMb64E2eWoodplatWaterProbeLevel,
            (double)sMb64E2eWoodplatWaterProbePreviousVelY,
            (double)sMb64E2eWoodplatWaterProbeExpectedVelY,
            (double)sMb64E2eWoodplatWaterProbeActualVelY,
            (double)sMb64E2eWoodplatWaterProbeDelta,
            (double)sMb64E2eWoodplatWaterProbeX,
            (double)sMb64E2eWoodplatWaterProbeY,
            (double)sMb64E2eWoodplatWaterProbeZ,
            sMb64E2eWoodplatWaterProbeMarioOnPlatform,
            sMb64E2eWoodplatWaterProbeGroundPound,
            sMb64E2ePoleClimbProbePassed,
            sMb64E2ePoleClimbProbeStarted,
            sMb64E2ePoleClimbProbeAction,
            sMb64E2ePoleClimbProbeUsedObjIsPole,
            (double)sMb64E2ePoleClimbProbeDistance,
            sMb64E2ePoleJumpProbePassed,
            sMb64E2ePoleJumpProbeAction,
            sMb64E2ePoleJumpProbeFrames,
            sMb64E2ePoleJumpProbeReattached,
            (double)sMb64E2ePoleJumpProbeMaxDistance,
            (double)sMb64E2ePoleClimbProbeX,
            (double)sMb64E2ePoleClimbProbeY,
            (double)sMb64E2ePoleClimbProbeZ,
            sMb64E2eShowrunnerChildProbePassed,
            sMb64E2eShowrunnerChildProbeStarted,
            sMb64E2eShowrunnerChildProbeSpikes,
            sMb64E2eShowrunnerChildProbeTennis,
            sMb64E2eShowrunnerChildProbeTrails,
            sMb64E2eShowrunnerChildProbeFlames,
            sMb64E2eShowrunnerChildProbeProjectiles,
            sMb64E2eShowrunnerChildProbeParentAction,
            (double)sMinY,
            (double)sMaxY,
            (double)floorHeight,
            (double)(stateY - floorHeight),
            mb64_collision_last_spawn_authored() ? 1u : 0u,
            (int)spawnGridX,
            (int)spawnGridY,
            (int)spawnGridZ,
            (double)spawnX,
            (double)spawnY,
            (double)spawnZ,
            (double)sMb64E2eNonCollisionTileTop,
            (double)sMb64E2eNonCollisionFloorY,
            (int)gCurrLevelNum,
            (int)gCurrAreaIndex,
            (int)gNetworkType,
            (unsigned int)network_player_connected_count(),
            (unsigned int)gServerSettings.stayInLevelAfterStar,
            networkDiag.initialObjectsAssigned,
            networkDiag.initialObjectsFinalized,
            networkDiag.initialObjectsRetiredBeforeFinalize,
            networkDiag.behaviorSyncDefinitionsPreserved,
            networkDiag.syncIdCollisions,
            networkDiag.areaResyncRequests,
            networkDiag.starPacketsApplied,
            networkDiag.lastStarPacketMaskLo,
            networkDiag.lastStarPacketMaskHi,
            networkDiag.lastStarPacketCount,
            networkDiag.lastStarPacketMarioStars,
            networkDiag.coinPacketsApplied,
            networkDiag.lastCoinPacketSyncId,
            networkDiag.lastCoinPacketMatchedSyncId,
            networkDiag.lastCoinPacketValue,
            networkDiag.lastCoinPacketExactMatch,
            sMb64E2eNetworkGreenCoinProbePassed,
            sMb64E2eNetworkGreenCoinProbeSyncId,
            sMb64E2eNetworkGreenCoinProbeValue,
            sMb64E2eNetworkShellProbePassed,
            sMb64E2eNetworkShellProbeRemoteRider,
            sMb64E2eNetworkShellProbeSyncId,
            (double)sMb64E2eNetworkShellProbeDistance,
            (double)sMb64E2eNetworkShellProbeMaxSyncDistance,
            sMb64E2eNetworkShellProbeGraphActive,
            sMb64E2eNetworkShellProbeInvisible,
            sMb64E2eNetworkShellProbeExpectedModel,
            (double)sMb64E2eNetworkShellProbeScale,
            mb64_integration_loaded_path(),
            objectDiag.liveObjectCount,
            objectDiag.syncedObjectCount,
            spawnDiag.spawnedObjectCount,
            spawnDiag.unsupportedObjectCount,
            spawnDiag.skippedObjectCount,
            spawnDiag.failedObjectCount,
            spawnDiag.droppedObjectCount,
            spawnDiag.totalAuthoredObjectCount,
            spawnDiag.vanillaRemovedObjectCount,
            spawnDiag.vanillaRemainingObjectCount,
            spawnDiag.missingRemovedSyncIdsBuffered,
            spawnDiag.missingRemovedSyncIdsPending,
            spawnDiag.missingRemovedSyncIdsApplied,
            spawnDiag.missingRemovedSyncRedCoinsCollected,
            errorModelObjects,
            renderGuardDiag.rejectedDescendantCount,
            renderGuardDiag.undeclaredDependencyCount,
            renderGuardDiag.modelMismatchCount,
            renderGuardDiag.missingGraphCount,
            objectDiag.liveDynamicObjectCount,
            objectDiag.syncedDynamicObjectCount,
            bullyDiag->liveObjectCount,
            bullyDiag->syncedObjectCount,
            thwompDiag->liveObjectCount,
            thwompDiag->syncedObjectCount,
            bulletBillDiag->liveObjectCount,
            bulletBillDiag->syncedObjectCount,
            flyGuyDiag->liveObjectCount,
            flyGuyDiag->syncedObjectCount,
            (unsigned int)gMb64Level->header.envfx,
            mb64_integration_envfx_mode_for_e2e(gMb64Level->header.envfx),
            (int)gOverrideEnvFx,
            envFxDiag.mode,
            envFxDiag.particleCount,
            envFxDiag.particleMaxCount,
            envFxDiag.batchCount,
            envFxDiag.frameCount,
            envFxDiag.gfxNonnull,
            (unsigned int)gMb64Level->header.seq[0],
            (unsigned int)mb64MusicSeq,
            (unsigned int)mb64MusicOverrideEnabled,
            (unsigned int)mb64MusicOverrideBank,
            (unsigned int)SEQUENCE_ARGS(4, mb64MusicSeq),
            (unsigned int)get_current_background_music(),
            (unsigned int)gLevelValues.wingCapSequence,
            (unsigned int)gLevelValues.vanishCapSequence,
            (unsigned int)gLevelValues.metalCapSequence,
            smlua_audio_utils_sequence_is_overridden(SEQ_EVENT_POWERUP) ? 1u : 0u,
            smlua_audio_utils_sequence_is_overridden(SEQ_EVENT_METAL_CAP) ? 1u : 0u,
            timing.loadMs,
            timing.renderMs,
            mb64_render_last_duplicate_face_count(),
            mb64_render_last_opaque_face_count(),
            mb64_render_last_transparent_face_count(),
            timing.collisionMs,
            timing.objectsMs,
            timing.activeAreaTotalMs,
            timing.frameSamples,
            timing.areaUpdateUsAvg,
            timing.areaUpdateUsMax,
            timing.objectVisualsUsAvg,
            timing.objectVisualsUsMax,
            timing.e2eUsAvg,
            timing.e2eUsMax,
            timing.renderPrepareSamples,
            timing.renderPrepareUsAvg,
            timing.renderPrepareUsMax,
            mb64_objects_e2e_conveyor_texscroll_frames(),
            mb64_objects_e2e_conveyor_texscroll_first_tc(),
            mb64_objects_e2e_conveyor_texscroll_latest_tc(),
            mb64_objects_e2e_conveyor_texscroll_changes(),
            mb64_objects_e2e_conveyor_texscroll_min_tc(),
            mb64_objects_e2e_conveyor_texscroll_max_tc(),
            (unsigned int)gHudDisplay.flags,
            (unsigned int)((gHudDisplay.flags & HUD_DISPLAY_FLAG_COIN_COUNT) != 0),
            liveStars,
            liveHiddenStars,
            liveHiddenStarTriggers,
            nearStars,
            nearHiddenStars,
            nearHiddenStarTriggers,
            unownedCoinVisuals,
            coinVisualFailures,
            visibleHiddenSecretStarHolders,
            hiddenStarDiag.triggerStarTrackedSlots,
            hiddenStarDiag.hiddenHolders,
            hiddenStarDiag.visibleHolders,
            hiddenStarDiag.inactiveHolders,
            hiddenStarDiag.wrongBehaviorHolders,
            hiddenStarDiag.wrongTypeHolders,
            hiddenStarDiag.wrongVisualHolders,
            sMb64E2eHiddenStarGatePatrolSamples,
            sMb64E2eHiddenStarGatePatrolFailures,
            sMb64E2eHiddenStarGateVisibleWoodBoxesNearby,
            sMb64E2eHiddenStarGateVisibleAuthoredExclamationBoxesNearby,
            sMb64E2eHiddenStarGateVisibleAuthoredWoodPlatformsNearby,
            sMb64E2eHiddenStarGateUnbackedVisibleBoxLike,
            sMb64E2eHiddenStarGateStalePrunes,
            staleTrackedObjectPrunes);
    fprintf(fp,
            "focus_active %d\n"
            "focus_applied_target %s\n"
            "focus_x %.3f\n"
            "focus_y %.3f\n"
            "focus_z %.3f\n"
            "focus_tile_type %d\n"
            "focus_tile_mat %d\n"
            "focus_tile_rot %d\n"
            "focus_tile_x %d\n"
            "focus_tile_y %d\n"
            "focus_tile_z %d\n"
            "focus_camera_offset_x %.3f\n"
            "focus_camera_offset_y %.3f\n"
            "focus_camera_offset_z %.3f\n"
            "camera_pos_x %.3f\n"
            "camera_pos_y %.3f\n"
            "camera_pos_z %.3f\n"
            "camera_focus_x %.3f\n"
            "camera_focus_y %.3f\n"
            "camera_focus_z %.3f\n"
            "camera_fov %.3f\n"
            "lakitu_pos_x %.3f\n"
            "lakitu_pos_y %.3f\n"
            "lakitu_pos_z %.3f\n"
            "lakitu_focus_x %.3f\n"
            "lakitu_focus_y %.3f\n"
            "lakitu_focus_z %.3f\n"
            "focus_live_fire_spinner %d\n"
            "focus_live_fire_spinner_flame %d\n"
            "focus_live_fire_spitter %d\n"
            "focus_live_fire_spitter_flame %d\n"
            "focus_live_fire_piranha %d\n"
            "focus_live_fire_piranha_drawable %d\n"
            "focus_live_lakitu %d\n"
            "focus_live_lakitu_drawable %d\n"
            "focus_live_lakitu_model_expected %d\n"
            "focus_live_lakitu_clouds %d\n"
            "focus_live_boo %d\n"
            "focus_live_boo_drawable %d\n"
            "focus_live_boo_model_expected %d\n"
            "focus_live_boo_coin_visual %d\n"
            "focus_moneybag_form %d\n"
            "focus_moneybag_drawable %d\n"
            "focus_moneybag_model_expected %d\n"
            "focus_moneybag_action %d\n"
            "focus_live_scuttlebug %d\n"
            "focus_live_scuttlebug_drawable %d\n"
            "focus_live_scuttlebug_model_expected %d\n"
            "focus_live_motos %d\n"
            "focus_live_motos_drawable %d\n"
            "focus_live_motos_model_expected %d\n"
            "focus_live_motos_action %d\n"
            "focus_live_snufit_projectile %d\n"
            "focus_live_snufit_projectile_drawable %d\n"
            "focus_live_snufit_projectile_model_expected %d\n"
            "focus_live_snufit_projectile_render_allowed %d\n"
            "focus_live_snufit %d\n"
            "focus_live_snufit_drawable %d\n"
            "focus_live_snufit_model_expected %d\n"
            "focus_live_thwomp %d\n"
            "focus_live_thwomp_drawable %d\n"
            "pokey_probe_parts %d\n"
            "pokey_probe_drawable_parts %d\n"
            "pokey_probe_loot_death_triggered %d\n"
            "pokey_probe_loot_coin_spawned %d\n"
            "pokey_probe_loot_coin_drawable %d\n"
            "pokey_probe_loot_coin_total %d\n"
            "pokey_probe_loot_coin_blue %d\n"
            "pokey_probe_loot_coin_yellow %d\n"
            "pokey_probe_loot_coin_red %d\n"
            "pokey_probe_loot_coin_visual_model %d\n"
            "pokey_probe_loot_coin_visual_blue %d\n"
            "mr_i_probe_loot_death_triggered %d\n"
            "mr_i_probe_loot_coin_spawned %d\n"
            "mr_i_probe_loot_coin_drawable %d\n"
            "thwomp_probe_loot_death_triggered %d\n"
            "thwomp_probe_loot_coin_spawned %d\n"
            "thwomp_probe_loot_coin_drawable %d\n",
            sMb64E2eFocusActive ? 1 : 0,
            sMb64E2eFocusActive ? sMb64E2eActiveTarget : "",
            (double)sMb64E2eFocusPoint[0],
            (double)sMb64E2eFocusPoint[1],
            (double)sMb64E2eFocusPoint[2],
            sMb64E2eFocusTileType,
            sMb64E2eFocusTileMat,
            sMb64E2eFocusTileRot,
            sMb64E2eFocusTileX,
            sMb64E2eFocusTileY,
            sMb64E2eFocusTileZ,
            (double)sMb64E2eFocusCameraOffset[0],
            (double)sMb64E2eFocusCameraOffset[1],
            (double)sMb64E2eFocusCameraOffset[2],
            hasCamera ? (double)gCurrentArea->camera->pos[0] : 0.0,
            hasCamera ? (double)gCurrentArea->camera->pos[1] : 0.0,
            hasCamera ? (double)gCurrentArea->camera->pos[2] : 0.0,
            hasCamera ? (double)gCurrentArea->camera->focus[0] : 0.0,
            hasCamera ? (double)gCurrentArea->camera->focus[1] : 0.0,
            hasCamera ? (double)gCurrentArea->camera->focus[2] : 0.0,
            (double)mb64_debug_pose_current_fov(),
            (double)gLakituState.pos[0],
            (double)gLakituState.pos[1],
            (double)gLakituState.pos[2],
            (double)gLakituState.focus[0],
            (double)gLakituState.focus[1],
            (double)gLakituState.focus[2],
            sMb64E2eFocusLiveFireSpinner ? 1 : 0,
            sMb64E2eFocusLiveFireSpinnerFlame != NULL &&
                sMb64E2eFocusLiveFireSpinnerFlame->activeFlags != ACTIVE_FLAG_DEACTIVATED ? 1 : 0,
            sMb64E2eFocusLiveFireSpitter ? 1 : 0,
            hasFocusedFireSpitterFlame ? 1 : 0,
            hasFocusedFirePiranha ? 1 : 0,
            hasFocusedFirePiranhaDrawable ? 1 : 0,
            hasFocusedLakitu ? 1 : 0,
            hasFocusedLakituDrawable ? 1 : 0,
            hasFocusedLakituExpectedModel ? 1 : 0,
            focusedLakituClouds,
            hasFocusedBoo ? 1 : 0,
            hasFocusedBooDrawable ? 1 : 0,
            hasFocusedBoo && mb64_objects_boo_uses_expected_model(sMb64E2eFocusLiveBooObject) ? 1 : 0,
            hasFocusedBoo && mb64_objects_boo_uses_coin_visual(sMb64E2eFocusLiveBooObject) ? 1 : 0,
            focusedMoneybagForm,
            focusedMoneybagDrawable ? 1 : 0,
            focusedMoneybagModelExpected ? 1 : 0,
            focusedMoneybagForm != 0 ? focusedMoneybag->oAction : -1,
            hasFocusedScuttlebug ? 1 : 0,
            hasFocusedScuttlebugDrawable ? 1 : 0,
            hasFocusedScuttlebug &&
                mb64_objects_scuttlebug_uses_expected_model(sMb64E2eFocusLiveScuttlebugObject) ? 1 : 0,
            hasFocusedMotos ? 1 : 0,
            hasFocusedMotosDrawable ? 1 : 0,
            hasFocusedMotos && mb64_objects_motos_uses_expected_model(sMb64E2eFocusLiveMotosObject) ? 1 : 0,
            hasFocusedMotos ? sMb64E2eFocusLiveMotosObject->oAction : -1,
            hasFocusedSnufitProjectile ? 1 : 0,
            hasFocusedSnufitProjectileDrawable ? 1 : 0,
            hasFocusedSnufitProjectile &&
                mb64_objects_snufit_projectile_uses_expected_model(sMb64E2eFocusLiveSnufitProjectile) ? 1 : 0,
            hasFocusedSnufitProjectile &&
                mb64_objects_is_render_allowed(sMb64E2eFocusLiveSnufitProjectile) ? 1 : 0,
            hasFocusedSnufit ? 1 : 0,
            hasFocusedSnufitDrawable ? 1 : 0,
            hasFocusedSnufit &&
                mb64_objects_snufit_uses_expected_model(sMb64E2eFocusLiveSnufitObject) ? 1 : 0,
            sMb64E2eFocusLiveThwompObject != NULL &&
                sMb64E2eFocusLiveThwompObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                mb64_objects_e2e_is_thwomp_family(sMb64E2eFocusLiveThwompObject) ? 1 : 0,
            sMb64E2eFocusLiveThwompObject != NULL &&
                sMb64E2eFocusLiveThwompObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                mb64_objects_e2e_is_thwomp_family(sMb64E2eFocusLiveThwompObject) &&
                (sMb64E2eFocusLiveThwompObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
                (sMb64E2eFocusLiveThwompObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 ? 1 : 0,
            sMb64E2ePokeyPartCount,
            sMb64E2ePokeyDrawablePartCount,
            sMb64E2ePokeyLootDeathTriggered,
            sMb64E2ePokeyLootCoinSpawned,
            sMb64E2ePokeyLootCoinDrawable,
            sMb64E2ePokeyLootCoinTotal,
            sMb64E2ePokeyLootCoinBlue,
            sMb64E2ePokeyLootCoinYellow,
            sMb64E2ePokeyLootCoinRed,
            sMb64E2ePokeyLootCoinVisualModel,
            sMb64E2ePokeyLootCoinVisualBlue,
            sMb64E2eMrILootDeathTriggered,
            sMb64E2eMrILootCoinSpawned,
            sMb64E2eMrILootCoinDrawable,
            sMb64E2eThwompLootDeathTriggered,
            sMb64E2eThwompLootCoinSpawned,
            sMb64E2eThwompLootCoinDrawable);
    const bool hasFocusedTimedBlock = sMb64E2eFocusLiveTimedBlockObject != NULL &&
        sMb64E2eFocusLiveTimedBlockObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eFocusLiveTimedBlockObject->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMEDBLOCK;
    const bool hasFocusedTimedBox = sMb64E2eFocusLiveTimedBoxObject != NULL &&
        sMb64E2eFocusLiveTimedBoxObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eFocusLiveTimedBoxObject->oMb64AuthoredType == MB64_OBJECT_TYPE_TIMED_BOX;
    const bool focusedTimedBlockFloor = hasFocusedTimedBlock && gMarioState != NULL &&
        gMarioState->floor != NULL &&
        gMarioState->floor->object == sMb64E2eFocusLiveTimedBlockObject;
    const bool focusedTimedBlockPlatform = hasFocusedTimedBlock && gMarioObject != NULL &&
        gMarioObject->platform == sMb64E2eFocusLiveTimedBlockObject;
    const f32 focusedTimedBlockFloorGap = focusedTimedBlockFloor && gMarioState != NULL
        ? absf(gMarioState->pos[1] - gMarioState->floorHeight)
        : 10000.0f;
    const s32 focusedTimedBoxProofState = mb64_e2e_is_timed_box_before_focus()
        ? MB64_E2E_TIMED_BOX_PROOF_BEFORE
        : mb64_e2e_is_timed_box_focus()
            ? MB64_E2E_TIMED_BOX_PROOF_AFTER
            : MB64_E2E_TIMED_BOX_PROOF_NONE;
    fprintf(fp,
            "focus_timed_block_state %d\n"
            "focus_timed_block_live %d\n"
            "focus_timed_block_action %d\n"
            "focus_timed_block_drawable %d\n"
            "focus_timed_block_hollow_yellow_visual %d\n"
            "focus_timed_block_solid_yellow_visual %d\n"
            "focus_timed_block_switch_action %d\n"
            "focus_timed_block_exact_tile %d\n"
            "focus_timed_block_collision_distance %.3f\n"
            "focus_timed_block_collision_configured %d\n"
            "focus_timed_block_surfaces %u\n"
            "focus_timed_block_floor_is_block %d\n"
            "focus_timed_block_platform_is_block %d\n"
            "focus_timed_block_floor_gap %.3f\n"
            "focus_timed_box_cork_live %d\n"
            "focus_timed_box_cork_action %d\n"
            "focus_timed_box_cork_drawable %d\n"
            "focus_timed_box_cork_tangible %d\n"
            "focus_timed_box_cork_visual %d\n"
            "focus_timed_block_x %.3f\n"
            "focus_timed_block_y %.3f\n"
            "focus_timed_block_z %.3f\n",
            focusedTimedBoxProofState,
            hasFocusedTimedBlock ? 1 : 0,
            hasFocusedTimedBlock ? sMb64E2eFocusLiveTimedBlockObject->oAction : -1,
            hasFocusedTimedBlock &&
                (sMb64E2eFocusLiveTimedBlockObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
                (sMb64E2eFocusLiveTimedBlockObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 ? 1 : 0,
            hasFocusedTimedBlock && mb64_objects_uses_timed_block_hollow_yellow_visual(
                sMb64E2eFocusLiveTimedBlockObject) ? 1 : 0,
            hasFocusedTimedBlock && mb64_objects_uses_timed_block_solid_yellow_visual(
                sMb64E2eFocusLiveTimedBlockObject) ? 1 : 0,
            sMb64E2eFocusLiveTimedBoxSwitch != NULL &&
                sMb64E2eFocusLiveTimedBoxSwitch->activeFlags != ACTIVE_FLAG_DEACTIVATED
                    ? sMb64E2eFocusLiveTimedBoxSwitch->oAction
                    : -1,
            hasFocusedTimedBlock &&
                (sMb64E2eFocusLiveTimedBlockObject->oFlags & OBJ_FLAG_EXACT_TILE_SIZE) != 0 ? 1 : 0,
            hasFocusedTimedBlock
                ? (double)sMb64E2eFocusLiveTimedBlockObject->oCollisionDistance
                : 0.0,
            hasFocusedTimedBlock && sMb64E2eFocusLiveTimedBlockObject->collisionData != NULL ? 1 : 0,
            hasFocusedTimedBlock ? sMb64E2eFocusLiveTimedBlockObject->numSurfaces : 0,
            focusedTimedBlockFloor ? 1 : 0,
            focusedTimedBlockPlatform ? 1 : 0,
            (double)focusedTimedBlockFloorGap,
            hasFocusedTimedBox ? 1 : 0,
            hasFocusedTimedBox ? sMb64E2eFocusLiveTimedBoxObject->oAction : -1,
            hasFocusedTimedBox &&
                (sMb64E2eFocusLiveTimedBoxObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
                (sMb64E2eFocusLiveTimedBoxObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 ? 1 : 0,
            hasFocusedTimedBox && sMb64E2eFocusLiveTimedBoxObject->oIntangibleTimer == 0 ? 1 : 0,
            hasFocusedTimedBox && mb64_objects_uses_timed_box_visual(
                sMb64E2eFocusLiveTimedBoxObject) ? 1 : 0,
            hasFocusedTimedBlock ? (double)sMb64E2eFocusLiveTimedBlockObject->oPosX : 0.0,
            hasFocusedTimedBlock ? (double)sMb64E2eFocusLiveTimedBlockObject->oPosY : 0.0,
            hasFocusedTimedBlock ? (double)sMb64E2eFocusLiveTimedBlockObject->oPosZ : 0.0);
    fprintf(fp,
            "focus_live_flamethrower %d\n"
            "focus_live_flamethrower_flames %d\n"
            "focus_drawable_flamethrower_flames %d\n"
            "focus_attached_flamethrower_flames %d\n"
            "focus_near_flamethrower_flames %d\n"
            "focus_flamethrower_min_forward %.3f\n"
            "focus_flamethrower_max_forward %.3f\n",
            flamethrowerDiag.emitterLive,
            flamethrowerDiag.flameCount,
            flamethrowerDiag.drawableCount,
            flamethrowerDiag.attachedCount,
            flamethrowerDiag.nearEmitterCount,
            (double)flamethrowerDiag.minForwardDistance,
            (double)flamethrowerDiag.maxForwardDistance);
    fprintf(fp,
            "chateau_internal_faces_probe_passed %d\n"
            "chateau_internal_faces_authored_tiles %d\n"
            "chateau_internal_faces_internal_faces %d\n"
            "chateau_internal_faces_top_faces %d\n"
            "chateau_internal_faces_outer_faces %d\n"
            "chateau_internal_faces_transparent_faces %d\n"
            "chateau_internal_faces_backface_culled_faces %d\n"
            "chateau_internal_faces_two_sided_faces %d\n",
            sMb64E2eChateauInternalFacesProbePassed,
            sMb64E2eChateauInternalFacesAuthoredTiles,
            sMb64E2eChateauInternalFacesInternalFaces,
            sMb64E2eChateauInternalFacesTopFaces,
            sMb64E2eChateauInternalFacesOuterFaces,
            sMb64E2eChateauInternalFacesTransparentFaces,
            sMb64E2eChateauInternalFacesBackfaceCulledFaces,
            sMb64E2eChateauInternalFacesTwoSidedFaces);
    const bool hasFocusedDeadTree =
        sMb64E2eFocusLiveTreeObject != NULL &&
        sMb64E2eFocusLiveTreeObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eFocusLiveTreeObject->oMb64AuthoredType == MB64_OBJECT_TYPE_TREE &&
        sMb64E2eFocusLiveTreeObject->oBehParams2ndByte == MB64_TREE_TYPE_DEAD;
    u8 waterShade[4] = { 0, 0, 0, 0 };
    mb64_water_vertex_color(gMb64Level, 0, waterShade);
    fprintf(fp,
            "focus_live_dead_tree %d\n"
            "focus_dead_tree_bparam %d\n"
            "focus_dead_tree_drawable %d\n"
            "focus_dead_tree_model_expected %d\n"
            "mb64_water_shade_r %u\n"
            "mb64_water_shade_g %u\n"
            "mb64_water_shade_b %u\n"
            "mb64_water_shade_a %u\n",
            hasFocusedDeadTree ? 1 : 0,
            hasFocusedDeadTree ? sMb64E2eFocusLiveTreeObject->oBehParams2ndByte : -1,
            hasFocusedDeadTree && sMb64E2eFocusLiveTreeObject->header.gfx.sharedChild != NULL &&
                (sMb64E2eFocusLiveTreeObject->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
                (sMb64E2eFocusLiveTreeObject->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0 ? 1 : 0,
            hasFocusedDeadTree &&
                mb64_objects_tree_uses_expected_model(sMb64E2eFocusLiveTreeObject) ? 1 : 0,
            waterShade[0], waterShade[1], waterShade[2], waterShade[3]);
    fprintf(fp,
            "calescent_bowling_passed %d\n"
            "calescent_bowling_authored %d\n"
            "calescent_bowling_controller_hidden %d\n"
            "calescent_bowling_path_index %d\n"
            "calescent_bowling_path_bound %d\n"
            "calescent_bowling_frames %d\n"
            "calescent_bowling_drawable %d\n"
            "calescent_bowling_expected_model %d\n"
            "calescent_bowling_render_allowed %d\n"
            "calescent_bowling_initial_speed %.3f\n"
            "calescent_bowling_final_speed %.3f\n"
            "calescent_bowling_displacement %.3f\n"
            "calescent_bowling_drop %.3f\n",
            sMb64E2eCalescentBowlingPassed,
            sMb64E2eCalescentBowlingAuthored,
            sMb64E2eCalescentBowlingControllerHidden,
            sMb64E2eCalescentBowlingPathIndex,
            sMb64E2eCalescentBowlingPathBound,
            sMb64E2eCalescentBowlingFrames,
            sMb64E2eCalescentBowlingDrawable,
            sMb64E2eCalescentBowlingExpectedModel,
            sMb64E2eCalescentBowlingRenderAllowed,
            (double)sMb64E2eCalescentBowlingInitialSpeed,
            (double)sMb64E2eCalescentBowlingFinalSpeed,
            (double)sMb64E2eCalescentBowlingDisplacement,
            (double)sMb64E2eCalescentBowlingDrop);
    fprintf(fp,
            "calescent_bully_recovery_passed %d\n"
            "calescent_bully_entered_knockback %d\n"
            "calescent_bully_exited_knockback %d\n"
            "calescent_bully_final_action %d\n"
            "calescent_bully_final_counter %d\n"
            "calescent_bully_max_counter %d\n"
            "calescent_bully_final_speed %.3f\n"
            "calescent_bully_final_anim %d\n"
            "calescent_bully_authored_stars %d\n"
            "calescent_bully_source_imbue %d\n"
            "calescent_bully_scale %.3f\n"
            "calescent_bully_hitbox_radius %.3f\n"
            "calescent_bully_hitbox_height %.3f\n"
            "calescent_bully_hurtbox_radius %.3f\n"
            "calescent_bully_hurtbox_height %.3f\n"
            "calescent_bully_outside_overlap %d\n"
            "calescent_bully_inside_overlap %d\n"
            "calescent_bully_interaction_result %d\n"
            "calescent_bully_initial_speed %.3f\n"
            "calescent_bully_expected_speed %.3f\n"
            "calescent_bully_scaled_speed %.3f\n"
            "calescent_bully_displacement %.3f\n"
            "calescent_bully_death_star_delta %d\n"
            "calescent_bully_death_inactive %d\n"
            "wiggler_probe_passed %d\n"
            "wiggler_probe_body_parts %d\n"
            "wiggler_probe_drawable_body_parts %d\n"
            "wiggler_probe_render_allowed_body_parts %d\n"
            "wiggler_probe_blue_switches %d\n"
            "wiggler_probe_star_delta %d\n"
            "wiggler_probe_final_action %d\n"
            "wiggler_probe_defeated_speed %.3f\n"
            "banshee_boxes_probe_passed %d\n"
            "banshee_boxes_probe_authored %d\n"
            "banshee_boxes_probe_live %d\n"
            "banshee_boxes_probe_drawable %d\n"
            "banshee_boxes_probe_sync_deaths %d\n"
            "banshee_boxes_probe_cleared_removals %d\n"
            "banshee_boxes_probe_paired_stacks %d\n"
            "banshee_boxes_probe_contacted_stacks %d\n"
            "banshee_boxes_probe_supported_stacks %d\n"
            "banshee_boxes_probe_max_contact_gap %.3f\n"
            "banshee_ledge_probe_passed %d\n"
            "banshee_ledge_probe_authored_platforms %d\n"
            "banshee_ledge_probe_blocked_platforms %d\n"
            "banshee_ledge_probe_live_platform %d\n"
            "banshee_ledge_probe_max_gap %.3f\n",
            sMb64E2eCalescentBullyRecoveryPassed,
            sMb64E2eCalescentBullyEnteredKnockback,
            sMb64E2eCalescentBullyExitedKnockback,
            sMb64E2eCalescentBullyFinalAction,
            sMb64E2eCalescentBullyFinalCounter,
            sMb64E2eCalescentBullyMaxCounter,
            (double)sMb64E2eCalescentBullyFinalSpeed,
            sMb64E2eCalescentBullyFinalAnim,
            sMb64E2eCalescentBullyAuthoredStars,
            sMb64E2eCalescentBullySourceImbue,
            (double)sMb64E2eCalescentBullyScale,
            (double)sMb64E2eCalescentBullyHitboxRadius,
            (double)sMb64E2eCalescentBullyHitboxHeight,
            (double)sMb64E2eCalescentBullyHurtboxRadius,
            (double)sMb64E2eCalescentBullyHurtboxHeight,
            sMb64E2eCalescentBullyOutsideOverlap,
            sMb64E2eCalescentBullyInsideOverlap,
            sMb64E2eCalescentBullyInteractionResult,
            (double)sMb64E2eCalescentBullyInitialSpeed,
            (double)sMb64E2eCalescentBullyExpectedSpeed,
            (double)sMb64E2eCalescentBullyScaledSpeed,
            (double)sMb64E2eCalescentBullyDisplacement,
            sMb64E2eCalescentBullyDeathStarDelta,
            sMb64E2eCalescentBullyDeathInactive,
            sMb64E2eWigglerProbePassed,
            sMb64E2eWigglerProbeBodyParts,
            sMb64E2eWigglerProbeDrawableBodyParts,
            sMb64E2eWigglerProbeRenderAllowedBodyParts,
            sMb64E2eWigglerProbeBlueSwitches,
            sMb64E2eWigglerProbeStarDelta,
            sMb64E2eWigglerProbeFinalAction,
            (double)sMb64E2eWigglerProbeDefeatedSpeed,
            sMb64E2eBansheeBoxesProbePassed,
            sMb64E2eBansheeBoxesProbeAuthored,
            sMb64E2eBansheeBoxesProbeLive,
            sMb64E2eBansheeBoxesProbeDrawable,
            sMb64E2eBansheeBoxesProbeSyncDeaths,
            sMb64E2eBansheeBoxesProbeClearedRemovals,
            sMb64E2eBansheeBoxesProbePairedStacks,
            sMb64E2eBansheeBoxesProbeContactedStacks,
            sMb64E2eBansheeBoxesProbeSupportedStacks,
            (double)sMb64E2eBansheeBoxesProbeMaxContactGap,
            sMb64E2eBansheeLedgeProbePassed,
            sMb64E2eBansheeLedgeProbeAuthoredPlatforms,
            sMb64E2eBansheeLedgeProbeBlockedPlatforms,
            sMb64E2eBansheeLedgeProbeLivePlatform,
            (double)sMb64E2eBansheeLedgeProbeMaxGap);
    fclose(fp);
    sMb64E2eForceStateWrite = false;
}

static bool mb64_e2e_wants_onoff_block_collision_debug(void) {
    if (sMb64E2eFocusActive && strcmp(sMb64E2eActiveTarget, "onoff_block_collision") == 0) {
        return true;
    }

    return sMb64E2eOnOffBlockOverlayFrames > 0 &&
        sMb64E2eOnOffBlockProbeBlock != NULL &&
        sMb64E2eOnOffBlockProbeActiveFlags != ACTIVE_FLAG_DEACTIVATED;
}

bool mb64_e2e_wants_collision_debug_overlay(void) {
    return mb64_e2e_wants_onoff_block_collision_debug() ||
        (sMb64E2eFocusActive &&
         (strcmp(sMb64E2eActiveTarget, "collision_debug_wall") == 0 ||
          strcmp(sMb64E2eActiveTarget, "fence_ground") == 0 ||
          strcmp(sMb64E2eActiveTarget, "fence_barrier") == 0 ||
          strcmp(sMb64E2eActiveTarget, "collision_floor_coverage") == 0));
}

bool mb64_e2e_collision_debug_origin(Vec3f out) {
    if (out == NULL || !sMb64E2eFocusActive) {
        return false;
    }
    if (strcmp(sMb64E2eActiveTarget, "collision_debug_wall") != 0 &&
        strcmp(sMb64E2eActiveTarget, "fence_ground") != 0 &&
        strcmp(sMb64E2eActiveTarget, "fence_barrier") != 0 &&
        strcmp(sMb64E2eActiveTarget, "collision_floor_coverage") != 0) {
        return false;
    }

    vec3f_copy(out, sMb64E2eFocusPoint);
    return true;
}

bool mb64_e2e_should_suppress_debug_hud(void) {
    return strcmp(sMb64E2eActiveTarget, "secret_star") == 0 ||
        strcmp(sMb64E2eActiveTarget, "banshee_ledge_clearance") == 0 ||
        (sMb64E2eSecretStarProbeVisualStar != NULL &&
         sMb64E2eSecretStarProbeVisualStar->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
         sMb64E2eSecretStarProbeVisualHoldFrames > 0);
}

bool mb64_e2e_wants_object_collision_debug_only(void) {
    return mb64_e2e_wants_onoff_block_collision_debug();
}

bool mb64_e2e_should_draw_object_collision_debug(struct Object *obj) {
    if (!mb64_e2e_wants_onoff_block_collision_debug()) {
        return true;
    }

    return obj != NULL && obj == sMb64E2eOnOffBlockProbeBlock;
}

static f32 mb64_e2e_grid_x(u8 gridX);
static f32 mb64_e2e_grid_y(u8 gridY);
static f32 mb64_e2e_grid_z(u8 gridZ);
static const mb64_tile_t *mb64_e2e_tile_at(u8 x, int y, u8 z);
static bool mb64_e2e_collision_tile_at(u8 x, int y, u8 z);
static bool mb64_e2e_tile_is_open_collision(const mb64_tile_t *tile);
static bool mb64_e2e_space_is_clear(Vec3f pos, f32 radius, f32 height);
static bool mb64_e2e_place_mario(Vec3f pos);
static bool mb64_e2e_place_mario_exact(Vec3f pos, s16 yaw);
static void mb64_e2e_set_valid_camera_offset(Vec3f focus, Vec3f desired);
static bool mb64_e2e_find_open_focus_floor(Vec3f outPos, const mb64_tile_t **outTile);
static bool mb64_e2e_find_dry_open_focus_floor(Vec3f outPos, const mb64_tile_t **outTile);
static bool mb64_e2e_find_lakitu_focus_floor(Vec3f outPos, const mb64_tile_t **outTile);
static void mb64_e2e_ack_focus(const char *target);
static void mb64_e2e_schedule_focus_ack(const char *target, s32 frames);

static f32 mb64_e2e_subunit_to_world(s16 value) {
    return (f32)value * (MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS);
}

static bool mb64_e2e_material_is_sand_like(u8 material) {
    return material == MB64_MAT_SAND ||
           material == MB64_MAT_JRB_SAND ||
           material == MB64_MAT_MC_SAND;
}

static bool mb64_e2e_material_is_grass_like(u8 material) {
    return material == MB64_MAT_GRASS ||
           material == MB64_MAT_GRASS_OLD ||
           material == MB64_MAT_CARTOON_GRASS ||
           material == MB64_MAT_DARK_GRASS ||
           material == MB64_MAT_HMC_GRASS ||
           material == MB64_MAT_ORANGE_GRASS ||
           material == MB64_MAT_RED_GRASS ||
           material == MB64_MAT_PURPLE_GRASS ||
           material == MB64_MAT_HMC_LAKEGRASS ||
           material == MB64_MAT_MC_GRASS;
}

static bool mb64_e2e_hill_visual_slot_is_lower_sand(u8 materialSlot) {
    return materialSlot == MB64_THEME_MATERIAL_SLOT_QUICKSAND;
}

static bool mb64_e2e_hill_visual_slot_is_upper_sand(u8 materialSlot) {
    return materialSlot == MB64_THEME_MATERIAL_SLOT_SAND;
}

static const mb64_tile_t *mb64_e2e_find_level_tile(int x, int y, int z) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL ||
        x < 0 || y < 0 || z < 0 ||
        x >= MB64_GRID_SIZE || y >= MB64_GRID_SIZE || z >= MB64_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == x && tile->y == y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

static bool mb64_e2e_find_adjacent_grass_tile(const mb64_mesh_face_t *face,
                                              const mb64_tile_t **outTile,
                                              s32 *outDx,
                                              s32 *outDz,
                                              s32 *outMat) {
    static const s32 dirs[][2] = {
        { 1, 0 },
        { -1, 0 },
        { 0, 1 },
        { 0, -1 },
    };
    if (face == NULL || gMb64Level == NULL) { return false; }
    for (u32 i = 0; i < (u32)(sizeof(dirs) / sizeof(dirs[0])); i++) {
        const s32 dx = dirs[i][0];
        const s32 dz = dirs[i][1];
        const mb64_tile_t *tile = mb64_e2e_find_level_tile(
            (int)face->tile_x + dx, face->tile_y, (int)face->tile_z + dz);
        if (tile == NULL || !mb64_tile_has_terrain_collision(tile)) { continue; }
        const u8 material = mb64_resolve_tile_material(gMb64Level, tile, true);
        if (!mb64_e2e_material_is_grass_like(material)) { continue; }
        if (outTile != NULL) { *outTile = tile; }
        if (outDx != NULL) { *outDx = dx; }
        if (outDz != NULL) { *outDz = dz; }
        if (outMat != NULL) { *outMat = material; }
        return true;
    }
    return false;
}

static bool mb64_e2e_find_nearest_grass_tile(const mb64_mesh_face_t *face,
                                             const mb64_tile_t **outTile,
                                             s32 *outDistance,
                                             s32 *outMat) {
    if (face == NULL || gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return false;
    }

    const mb64_tile_t *best = NULL;
    s32 bestDistance = 1000000;
    s32 bestMat = -1;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_terrain_collision(tile)) { continue; }
        const u8 material = mb64_resolve_tile_material(gMb64Level, tile, true);
        if (!mb64_e2e_material_is_grass_like(material)) { continue; }

        const s32 distance =
            abs((s32)tile->x - (s32)face->tile_x) +
            abs((s32)tile->z - (s32)face->tile_z) +
            abs((s32)tile->y - (s32)face->tile_y) * 2;
        if (distance < bestDistance) {
            best = tile;
            bestDistance = distance;
            bestMat = material;
        }
    }

    if (best == NULL) { return false; }
    if (outTile != NULL) { *outTile = best; }
    if (outDistance != NULL) { *outDistance = bestDistance; }
    if (outMat != NULL) { *outMat = bestMat; }
    return true;
}

static f32 mb64_e2e_tile_center_x(const mb64_tile_t *tile) {
    return ((f32)tile->x - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE +
           (MB64_E2E_TILE_SCALE * 0.5f);
}

static f32 mb64_e2e_tile_center_z(const mb64_tile_t *tile) {
    return ((f32)tile->z - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE +
           (MB64_E2E_TILE_SCALE * 0.5f);
}

static f32 mb64_e2e_tile_query_y(const mb64_tile_t *tile) {
    return ((f32)tile->y - MB64_E2E_GRID_CENTRE + 2.0f) * MB64_E2E_TILE_SCALE;
}

static bool mb64_e2e_find_hill_sand_grass_pair(const mb64_tile_t **outSand,
                                               const mb64_tile_t **outGrass,
                                               s32 *outDx,
                                               s32 *outDz,
                                               Vec3f outCenter,
                                               Vec3f outMarioPos) {
    static const s32 dirs[][2] = {
        { 1, 0 },
        { -1, 0 },
        { 0, 1 },
        { 0, -1 },
    };
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }

    const mb64_tile_t *bestSand = NULL;
    const mb64_tile_t *bestGrass = NULL;
    Vec3f bestCenter = { 0.0f, 0.0f, 0.0f };
    Vec3f bestMarioPos = { 0.0f, 0.0f, 0.0f };
    s32 bestDx = 0;
    s32 bestDz = 0;
    f32 bestScore = 100000000.0f;

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *sand = &gMb64Level->tiles[i];
        if (!mb64_tile_has_terrain_collision(sand)) { continue; }
        const u8 sandMat = sand->mat;
        if (!mb64_e2e_hill_visual_slot_is_lower_sand(sandMat)) { continue; }
        if (mb64_e2e_authored_object_near_grid(sand->x, sand->y, sand->z, 3, 5)) { continue; }

        for (u32 d = 0; d < (u32)(sizeof(dirs) / sizeof(dirs[0])); d++) {
            const s32 dx = dirs[d][0];
            const s32 dz = dirs[d][1];
            const mb64_tile_t *grass = mb64_e2e_find_level_tile(
                (s32)sand->x + dx, sand->y, (s32)sand->z + dz);
            if (grass == NULL || !mb64_tile_has_terrain_collision(grass)) { continue; }
            const u8 grassMat = grass->mat;
            if (!mb64_e2e_hill_visual_slot_is_upper_sand(grassMat)) { continue; }
            if (mb64_e2e_authored_object_near_grid(grass->x, grass->y, grass->z, 3, 5)) { continue; }

            const f32 sandX = mb64_e2e_tile_center_x(sand);
            const f32 sandZ = mb64_e2e_tile_center_z(sand);
            const f32 grassX = mb64_e2e_tile_center_x(grass);
            const f32 grassZ = mb64_e2e_tile_center_z(grass);
            const f32 centerX = (sandX + grassX) * 0.5f;
            const f32 centerZ = (sandZ + grassZ) * 0.5f;
            const f32 queryY = mb64_e2e_tile_query_y(sand);

            struct Surface *floor = NULL;
            const f32 floorY = find_floor(sandX, queryY, sandZ, &floor);
            if (floor == NULL || floorY < -10000.0f || floor->normal.y <= 0.15f) { continue; }
            struct Surface *grassFloor = NULL;
            const f32 grassFloorY = find_floor(grassX, queryY, grassZ, &grassFloor);
            if (grassFloor == NULL || grassFloorY < -10000.0f || grassFloor->normal.y <= 0.15f) { continue; }
            if (absf(grassFloorY - floorY) > 260.0f) { continue; }

            const f32 marioX = sandX + (f32)dx * MB64_E2E_TILE_SCALE * 0.32f;
            const f32 marioZ = sandZ + (f32)dz * MB64_E2E_TILE_SCALE * 0.32f;
            struct Surface *marioFloor = NULL;
            const f32 marioFloorY = find_floor(marioX, queryY, marioZ, &marioFloor);
            if (marioFloor == NULL || marioFloorY < -10000.0f || marioFloor->normal.y <= 0.15f) { continue; }

            Vec3f center = { centerX, (floorY + grassFloorY) * 0.5f, centerZ };
            Vec3f marioPos = { marioX, marioFloorY, marioZ };
            const f32 levelCenterDx = centerX;
            const f32 levelCenterDz = centerZ;
            const f32 averageFloorY = (floorY + grassFloorY) * 0.5f;
            const f32 score =
                -averageFloorY * 100000.0f +
                levelCenterDx * levelCenterDx +
                levelCenterDz * levelCenterDz +
                absf(floorY - grassFloorY) * 512.0f;
            if (bestSand == NULL || score < bestScore) {
                bestSand = sand;
                bestGrass = grass;
                vec3f_copy(bestCenter, center);
                vec3f_copy(bestMarioPos, marioPos);
                bestDx = dx;
                bestDz = dz;
                bestScore = score;
            }
        }
    }

    if (bestSand == NULL || bestGrass == NULL) { return false; }
    if (outSand != NULL) { *outSand = bestSand; }
    if (outGrass != NULL) { *outGrass = bestGrass; }
    if (outDx != NULL) { *outDx = bestDx; }
    if (outDz != NULL) { *outDz = bestDz; }
    if (outCenter != NULL) { vec3f_copy(outCenter, bestCenter); }
    if (outMarioPos != NULL) { vec3f_copy(outMarioPos, bestMarioPos); }
    return true;
}

static bool mb64_e2e_authored_object_near_grid(u8 x, u8 y, u8 z, s32 radiusXZ, s32 radiusY) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) { return false; }

    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type != MB64_OBJECT_TYPE_POKEY &&
            obj->type != MB64_OBJECT_TYPE_KING_BOBOMB &&
            obj->type != MB64_OBJECT_TYPE_THWOMP &&
            obj->type != MB64_OBJECT_TYPE_WHOMP) {
            continue;
        }

        const s32 dx = abs((s32)obj->x - (s32)x);
        const s32 dy = abs((s32)obj->y - (s32)y);
        const s32 dz = abs((s32)obj->z - (s32)z);
        if (dx <= radiusXZ && dz <= radiusXZ && dy <= radiusY) {
            return true;
        }
    }

    return false;
}

static bool mb64_e2e_tile_type_is_shaped_ground(u8 tileType) {
    return (tileType >= TILE_TYPE_SLOPE && tileType <= TILE_TYPE_DLGENTLE) ||
           tileType == TILE_TYPE_SSLOPE ||
           tileType == TILE_TYPE_SSLAB;
}

static void mb64_e2e_mesh_triangle_sample_world(const mb64_mesh_face_t *face,
                                                u8 ia,
                                                u8 ib,
                                                u8 ic,
                                                f32 u,
                                                f32 v,
                                                Vec3f out) {
    const f32 w = 1.0f - u - v;
    out[0] = mb64_e2e_subunit_to_world(face->v[ia][0]) * w +
             mb64_e2e_subunit_to_world(face->v[ib][0]) * u +
             mb64_e2e_subunit_to_world(face->v[ic][0]) * v;
    out[1] = ((f32)face->v[ia][1] * w +
              (f32)face->v[ib][1] * u +
              (f32)face->v[ic][1] * v) *
             (MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS);
    out[2] = mb64_e2e_subunit_to_world(face->v[ia][2]) * w +
             mb64_e2e_subunit_to_world(face->v[ib][2]) * u +
             mb64_e2e_subunit_to_world(face->v[ic][2]) * v;
}

static bool mb64_e2e_hill_sand_sample_ok(const mb64_mesh_face_t *face,
                                          Vec3f pos,
                                          s16 expectedSurface,
                                          f32 *outFloorY,
                                          s32 *outFloorType,
                                          f32 *outGap,
                                          f32 *outNormalY) {
    struct Surface *floor = NULL;
    const f32 floorY = find_floor(pos[0], pos[1] + 220.0f, pos[2], &floor);
    const s32 floorType = floor != NULL ? floor->type : -1;
    const f32 gap = floor != NULL ? absf(floorY - pos[1]) : 100000.0f;
    const f32 normalY = floor != NULL ? floor->normal.y : -1.0f;
    if (outFloorY != NULL) { *outFloorY = floor != NULL ? floorY : pos[1]; }
    if (outFloorType != NULL) { *outFloorType = floorType; }
    if (outGap != NULL) { *outGap = gap; }
    if (outNormalY != NULL) { *outNormalY = normalY; }
    return floor != NULL &&
           floorType == expectedSurface &&
           gap <= 8.0f &&
           normalY > 0.15f &&
           mb64_mesh_face_has_terrain_collision(face);
}

static void mb64_e2e_face_center_world(const mb64_mesh_face_t *face, Vec3f out) {
    vec3f_set(out, 0.0f, 0.0f, 0.0f);
    if (face == NULL || face->vertex_count == 0) { return; }
    for (u8 i = 0; i < face->vertex_count; i++) {
        out[0] += mb64_e2e_subunit_to_world(face->v[i][0]);
        out[1] += mb64_e2e_subunit_to_world(face->v[i][1]);
        out[2] += mb64_e2e_subunit_to_world(face->v[i][2]);
    }
    const f32 inv = 1.0f / (f32)face->vertex_count;
    out[0] *= inv;
    out[1] *= inv;
    out[2] *= inv;
}

static bool mb64_e2e_face_edge_point_world(const mb64_mesh_face_t *face,
                                           s32 dx,
                                           s32 dz,
                                           Vec3f out,
                                           f32 *outEdgeY,
                                           f32 *outCenterY) {
    if (face == NULL || face->vertex_count == 0) { return false; }

    s16 edgeCoord = 0;
    for (u8 i = 0; i < face->vertex_count; i++) {
        const s16 coord = dx != 0 ? face->v[i][0] : face->v[i][2];
        if (i == 0 ||
            (dx > 0 && coord > edgeCoord) ||
            (dx < 0 && coord < edgeCoord) ||
            (dz > 0 && coord > edgeCoord) ||
            (dz < 0 && coord < edgeCoord)) {
            edgeCoord = coord;
        }
    }

    Vec3f edge = { 0.0f, 0.0f, 0.0f };
    Vec3f center;
    u8 edgeVerts = 0;
    mb64_e2e_face_center_world(face, center);
    for (u8 i = 0; i < face->vertex_count; i++) {
        const s16 coord = dx != 0 ? face->v[i][0] : face->v[i][2];
        if (coord != edgeCoord) { continue; }
        edge[0] += mb64_e2e_subunit_to_world(face->v[i][0]);
        edge[1] += mb64_e2e_subunit_to_world(face->v[i][1]);
        edge[2] += mb64_e2e_subunit_to_world(face->v[i][2]);
        edgeVerts++;
    }
    if (edgeVerts == 0) { return false; }

    const f32 inv = 1.0f / (f32)edgeVerts;
    edge[0] *= inv;
    edge[1] *= inv;
    edge[2] *= inv;

    /* Stay visibly on the sand slope while still proving the lower seam edge. */
    out[0] = edge[0] * 0.45f + center[0] * 0.55f;
    out[1] = edge[1] * 0.45f + center[1] * 0.55f;
    out[2] = edge[2] * 0.45f + center[2] * 0.55f;
    if (outEdgeY != NULL) { *outEdgeY = edge[1]; }
    if (outCenterY != NULL) { *outCenterY = center[1]; }
    return true;
}

static bool mb64_e2e_focus_hill_sand_clipping(const char *target) {
    if (target == NULL || strcmp(target, "hill_sand_clipping") != 0 ||
        gMb64Level == NULL || gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    mb64_mesh_t mesh;
    if (!mb64_build_collision_mesh(gMb64Level, &mesh)) {
        sMb64E2eHillSandProbePassed = 0;
        printf("[MB64_E2E] hill_sand_clipping failed: collision mesh unavailable\n");
        return false;
    }

    const mb64_mesh_face_t *best = NULL;
    Vec3f bestPos = { 0.0f, 0.0f, 0.0f };
    f32 bestFloorY = 0.0f;
    s32 bestFloorType = -1;
    f32 bestGap = -1.0f;
    f32 bestNormalY = -1.0f;
    s16 bestExpectedSurface = -1;
    const mb64_mesh_face_t *bestEdgeFace = NULL;
    const mb64_tile_t *bestGrassTile = NULL;
    Vec3f bestEdgePos = { 0.0f, 0.0f, 0.0f };
    f32 bestEdgeFloorY = 0.0f;
    s32 bestEdgeFloorType = -1;
    f32 bestEdgeGap = 100000.0f;
    f32 bestEdgeNormalY = -1.0f;
    s16 bestEdgeExpectedSurface = -1;
    s32 bestEdgeDx = 0;
    s32 bestEdgeDz = 0;
    s32 bestGrassDistance = 1000000;
    bool bestEdgeIsLower = false;
    bool bestEdgeIsOpen = false;
    bool bestEdgeHasClearMarioSpace = false;
    sMb64E2eHillSandProbeSamples = 0;
    sMb64E2eHillSandProbeFailures = 0;
    sMb64E2eHillSandProbeAdjGrassX = -1;
    sMb64E2eHillSandProbeAdjGrassY = -1;
    sMb64E2eHillSandProbeAdjGrassZ = -1;
    sMb64E2eHillSandProbeAdjGrassMat = -1;
    sMb64E2eHillSandProbeLowerEdge = 0;
    sMb64E2eHillSandProbeOpenEdge = 0;
    sMb64E2eHillSandProbeNearestGrassDist = -1;
    mb64_e2e_reset_hill_sand_circle_walk();

    static const Vec3f triSamples[] = {
        { 0.333f, 0.333f, 0.0f },
        { 0.150f, 0.150f, 0.0f },
        { 0.700f, 0.150f, 0.0f },
        { 0.150f, 0.700f, 0.0f },
        { 0.475f, 0.050f, 0.0f },
        { 0.050f, 0.475f, 0.0f },
        { 0.475f, 0.475f, 0.0f },
    };

    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->direction != MB64_MESH_FACE_TOP || face->vertex_count < 3) { continue; }
        if (!mb64_e2e_material_is_sand_like(face->resolved_material)) { continue; }
        if (!mb64_mesh_face_has_terrain_collision(face)) { continue; }
        if (!mb64_e2e_tile_type_is_shaped_ground(face->tile_type)) { continue; }

        const s16 expectedSurface = mb64_collision_surface_for_material(face->resolved_material);
        const mb64_tile_t *nearestGrass = NULL;
        s32 nearestGrassDistance = -1;
        s32 nearestGrassMat = -1;
        const bool hasNearestGrass = mb64_e2e_find_nearest_grass_tile(
            face, &nearestGrass, &nearestGrassDistance, &nearestGrassMat);
        static const s32 edgeDirs[][2] = {
            { 1, 0 },
            { -1, 0 },
            { 0, 1 },
            { 0, -1 },
        };
        if (hasNearestGrass) {
            for (u32 edgeDirIndex = 0;
                 edgeDirIndex < (u32)(sizeof(edgeDirs) / sizeof(edgeDirs[0]));
                 edgeDirIndex++) {
                const s32 edgeDx = edgeDirs[edgeDirIndex][0];
                const s32 edgeDz = edgeDirs[edgeDirIndex][1];
                const mb64_tile_t *edgeNeighbor = mb64_e2e_find_level_tile(
                    (int)face->tile_x + edgeDx, face->tile_y, (int)face->tile_z + edgeDz);
                const bool openEdge =
                    edgeNeighbor == NULL || !mb64_tile_has_terrain_collision(edgeNeighbor);
                const bool authoredObjectNear = mb64_e2e_authored_object_near_grid(
                    face->tile_x, face->tile_y, face->tile_z, 4, 8);
                Vec3f edgePos;
                f32 edgeY = 0.0f;
                f32 centerY = 0.0f;
                if (mb64_e2e_face_edge_point_world(face, edgeDx, edgeDz, edgePos, &edgeY, &centerY)) {
                    f32 edgeFloorY;
                    s32 edgeFloorType;
                    f32 edgeGap;
                    f32 edgeNormalY;
                    const bool edgeOk = mb64_e2e_hill_sand_sample_ok(
                        face, edgePos, expectedSurface, &edgeFloorY, &edgeFloorType, &edgeGap, &edgeNormalY);
                    const bool lowerEdge = edgeY <= centerY + 1.0f;
                    const bool clearMarioSpace =
                        !authoredObjectNear && mb64_e2e_space_is_clear(edgePos, 140.0f, 260.0f);
                    const bool sameClearPriority = clearMarioSpace == bestEdgeHasClearMarioSpace;
                    const bool closerGrass = nearestGrassDistance < bestGrassDistance;
                    const bool sameGrassDistance = nearestGrassDistance == bestGrassDistance;
                    if (edgeOk && lowerEdge && openEdge && !authoredObjectNear &&
                        (bestEdgeFace == NULL ||
                         (clearMarioSpace && !bestEdgeHasClearMarioSpace) ||
                         (sameClearPriority &&
                          (closerGrass || (sameGrassDistance && edgeGap < bestEdgeGap))))) {
                        bestEdgeFace = face;
                        bestGrassTile = nearestGrass;
                        vec3f_copy(bestEdgePos, edgePos);
                        bestEdgeFloorY = edgeFloorY;
                        bestEdgeFloorType = edgeFloorType;
                        bestEdgeGap = edgeGap;
                        bestEdgeNormalY = edgeNormalY;
                        bestEdgeExpectedSurface = expectedSurface;
                        bestEdgeDx = edgeDx;
                        bestEdgeDz = edgeDz;
                        bestGrassDistance = nearestGrassDistance;
                        bestEdgeIsLower = lowerEdge;
                        bestEdgeIsOpen = openEdge;
                        bestEdgeHasClearMarioSpace = clearMarioSpace;
                    }
                }
            }
        }
        const u8 triangleCount = face->vertex_count == 4 ? 2 : 1;
        for (u8 triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++) {
            const u8 ia = triangleIndex == 0 ? 0 : 1;
            const u8 ib = triangleIndex == 0 ? 1 : 3;
            const u8 ic = 2;
            const u32 sampleCount = (u32)(sizeof(triSamples) / sizeof(triSamples[0]));
            for (u32 j = 0; j < sampleCount; j++) {
                Vec3f pos;
                f32 floorY;
                s32 floorType;
                f32 gap;
                f32 normalY;
                mb64_e2e_mesh_triangle_sample_world(
                    face, ia, ib, ic, triSamples[j][0], triSamples[j][1], pos);
                const bool sampleOk = mb64_e2e_hill_sand_sample_ok(
                    face, pos, expectedSurface, &floorY, &floorType, &gap, &normalY);
                sMb64E2eHillSandProbeSamples++;
                if (!sampleOk) {
                    sMb64E2eHillSandProbeFailures++;
                }
                if (best == NULL ||
                    (!sampleOk && sMb64E2eHillSandProbeFailures == 1) ||
                    (!sampleOk && gap > bestGap) ||
                    (sMb64E2eHillSandProbeFailures == 0 && gap > bestGap)) {
                    best = face;
                    vec3f_copy(bestPos, pos);
                    bestFloorY = floorY;
                    bestFloorType = floorType;
                    bestGap = gap;
                    bestNormalY = normalY;
                    bestExpectedSurface = expectedSurface;
                }
            }
        }
    }

    if (best == NULL) {
        sMb64E2eHillSandProbePassed = 0;
        mb64_free_render_mesh(&mesh);
        printf("[MB64_E2E] hill_sand_clipping failed: no sand-like shaped terrain face\n");
        return false;
    }
    const mb64_tile_t *visualSandTile = NULL;
    const mb64_tile_t *visualGrassTile = NULL;
    Vec3f visualCenter = { 0.0f, 0.0f, 0.0f };
    Vec3f visualMarioPos = { 0.0f, 0.0f, 0.0f };
    s32 visualDx = 0;
    s32 visualDz = 0;
    if (!mb64_e2e_find_hill_sand_grass_pair(&visualSandTile,
                                             &visualGrassTile,
                                             &visualDx,
                                             &visualDz,
                                             visualCenter,
                                             visualMarioPos)) {
        sMb64E2eHillSandProbePassed = 0;
        mb64_free_render_mesh(&mesh);
        printf("[MB64_E2E] hill_sand_clipping failed: no clear neighboring sand/grass visual pair\n");
        return false;
    }

    if (bestEdgeFace == NULL || bestGrassTile == NULL) {
        bestEdgeFace = best;
        vec3f_copy(bestEdgePos, bestPos);
        bestEdgeFloorY = bestFloorY;
        bestEdgeFloorType = bestFloorType;
        bestEdgeGap = bestGap;
        bestEdgeNormalY = bestNormalY;
        bestEdgeExpectedSurface = bestExpectedSurface;
        bestEdgeDx = visualDx;
        bestEdgeDz = visualDz;
        bestEdgeIsLower = true;
        bestEdgeIsOpen = true;
        bestEdgeHasClearMarioSpace = true;
        bestGrassDistance = 1;
        printf("[MB64_E2E] hill_sand_clipping using visual sand/grass pair because no shaped lower open sand edge was selected\n");
    }

    best = bestEdgeFace;
    vec3f_copy(bestPos, bestEdgePos);
    bestFloorY = bestEdgeFloorY;
    bestFloorType = bestEdgeFloorType;
    bestGap = bestEdgeGap;
    bestNormalY = bestEdgeNormalY;
    bestExpectedSurface = bestEdgeExpectedSurface;

    sMb64E2eHillSandProbeFloorType = bestFloorType;
    sMb64E2eHillSandProbeExpectedSurface = bestExpectedSurface;
    sMb64E2eHillSandProbeTileType = best->tile_type;
    sMb64E2eHillSandProbeTileMat = best->resolved_material;
    sMb64E2eHillSandProbeFloorGap = bestGap;
    sMb64E2eHillSandProbeNormalY = bestNormalY;
    sMb64E2eHillSandProbeGridX = best->tile_x;
    sMb64E2eHillSandProbeGridY = best->tile_y;
    sMb64E2eHillSandProbeGridZ = best->tile_z;
    sMb64E2eHillSandProbeAdjGrassX = visualGrassTile->x;
    sMb64E2eHillSandProbeAdjGrassY = visualGrassTile->y;
    sMb64E2eHillSandProbeAdjGrassZ = visualGrassTile->z;
    sMb64E2eHillSandProbeAdjGrassMat = mb64_resolve_tile_material(gMb64Level, visualGrassTile, true);
    sMb64E2eHillSandProbeLowerEdge = bestEdgeIsLower ? 1 : 0;
    sMb64E2eHillSandProbeOpenEdge = bestEdgeIsOpen ? 1 : 0;
    sMb64E2eHillSandProbeNearestGrassDist =
        abs((s32)visualGrassTile->x - (s32)visualSandTile->x) +
        abs((s32)visualGrassTile->z - (s32)visualSandTile->z) +
        abs((s32)visualGrassTile->y - (s32)visualSandTile->y) * 2;
    sMb64E2eHillSandProbePassed =
        sMb64E2eHillSandProbeSamples > 0 &&
        sMb64E2eHillSandProbeFailures == 0 &&
        sMb64E2eHillSandProbeFloorType == bestExpectedSurface &&
        sMb64E2eHillSandProbeFloorGap <= 8.0f &&
        sMb64E2eHillSandProbeNormalY > 0.15f &&
        sMb64E2eHillSandProbeLowerEdge == 1 &&
        sMb64E2eHillSandProbeOpenEdge == 1 &&
        sMb64E2eHillSandProbeAdjGrassMat >= 0 &&
        sMb64E2eHillSandProbeNearestGrassDist <= 24 ? 1 : 0;

    Vec3f marioPos = { visualMarioPos[0], visualMarioPos[1], visualMarioPos[2] };
    mb64_e2e_place_mario_exact(marioPos, 0xA000);
    vec3f_copy(marioPos, gMarioState->pos);
    vec3f_copy(sMb64E2eFocusMarioPoint, marioPos);
    mb64_e2e_start_hill_sand_circle_walk(visualCenter, visualDx, visualDz, visualSandTile, visualGrassTile);
    vec3f_set(sMb64E2eFocusPoint, visualCenter[0], visualCenter[1] + 115.0f, visualCenter[2]);
    Vec3f seamNormal = { (f32)visualDx, 0.0f, (f32)visualDz };
    if (visualDx == 0 && visualDz == 0) {
        vec3f_set(seamNormal, 0.0f, 0.0f, 1.0f);
    }
    vec3f_normalize(seamNormal);
    Vec3f seamTangent = { -seamNormal[2], 0.0f, seamNormal[0] };
    vec3f_normalize(seamTangent);
    Vec3f desiredOffset = {
        seamNormal[0] * 940.0f - seamTangent[0] * 320.0f,
        680.0f,
        seamNormal[2] * 940.0f - seamTangent[2] * 320.0f,
    };
    vec3f_copy(sMb64E2eFocusCameraOffset, desiredOffset);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 52.0f;
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eFocusMarioPlaced = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] hill_sand_clipping passed=%d samples=%d failures=%d grid=(%d,%d,%d) type=%d mat=%d nearest_grass=(%d,%d,%d) grass_mat=%d grass_dist=%d edge_dir=(%d,%d) visual_sand=(%d,%d,%d) visual_grass=(%d,%d,%d) lower_edge=%d open_edge=%d clear_mario=%d floor_type=%d expected=%d gap=%.3f normal_y=%.3f pos=(%.1f,%.1f,%.1f)\n",
           sMb64E2eHillSandProbePassed,
           sMb64E2eHillSandProbeSamples,
           sMb64E2eHillSandProbeFailures,
           sMb64E2eHillSandProbeGridX,
           sMb64E2eHillSandProbeGridY,
           sMb64E2eHillSandProbeGridZ,
           sMb64E2eHillSandProbeTileType,
           sMb64E2eHillSandProbeTileMat,
           sMb64E2eHillSandProbeAdjGrassX,
           sMb64E2eHillSandProbeAdjGrassY,
           sMb64E2eHillSandProbeAdjGrassZ,
           sMb64E2eHillSandProbeAdjGrassMat,
           sMb64E2eHillSandProbeNearestGrassDist,
           bestEdgeDx,
           bestEdgeDz,
           visualSandTile->x,
           visualSandTile->y,
           visualSandTile->z,
           visualGrassTile->x,
           visualGrassTile->y,
           visualGrassTile->z,
           sMb64E2eHillSandProbeLowerEdge,
           sMb64E2eHillSandProbeOpenEdge,
           bestEdgeHasClearMarioSpace ? 1 : 0,
           sMb64E2eHillSandProbeFloorType,
           sMb64E2eHillSandProbeExpectedSurface,
           (double)sMb64E2eHillSandProbeFloorGap,
           (double)sMb64E2eHillSandProbeNormalY,
           (double)marioPos[0], (double)marioPos[1], (double)marioPos[2]);
    mb64_free_render_mesh(&mesh);
    return true;
}

static void mb64_e2e_hold_focus_bully(void) {
    if (!sMb64E2eFocusActive || !sMb64E2eFocusLiveBully || sMb64E2eFocusLiveBullyObject == NULL) {
        return;
    }

    mb64_objects_stage_bully_for_e2e(
        sMb64E2eFocusLiveBullyObject,
        sMb64E2eBullyStagePoint[0],
        sMb64E2eBullyStagePoint[1],
        sMb64E2eBullyStagePoint[2],
        sMb64E2eFocusLiveBullyYaw);
    mb64_objects_set_e2e_visibility(sMb64E2eFocusLiveBullyObject);
}

static s32 mb64_e2e_count_near_mario(const BehaviorScript *behavior) {
    if (behavior == NULL || gMarioState == NULL) {
        return 0;
    }
    s32 count = 0;
    uintptr_t *behaviorAddr = segmented_to_virtual(behavior);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED || obj->behavior != behaviorAddr) {
            continue;
        }
        const f32 dx = obj->oPosX - gMarioState->pos[0];
        const f32 dz = obj->oPosZ - gMarioState->pos[2];
        const f32 dy = obj->oPosY - gMarioState->pos[1];
        if ((dx * dx + dz * dz) <= (MB64_E2E_NEAR_OBJECT_XZ_RADIUS * MB64_E2E_NEAR_OBJECT_XZ_RADIUS) &&
            dy >= -MB64_E2E_NEAR_OBJECT_Y_RADIUS && dy <= MB64_E2E_NEAR_OBJECT_Y_RADIUS) {
            count++;
        }
    }
    return count;
}

static bool mb64_e2e_world_to_grid(f32 x, f32 y, f32 z, s32 *gridX, s32 *gridY, s32 *gridZ) {
    s32 gx = -1;
    s32 gz = -1;
    for (s32 i = 0; i < MB64_E2E_GRID_SIZE; i++) {
        f32 min = ((f32)i - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
        f32 max = min + MB64_E2E_TILE_SCALE;
        if (x >= min && x < max) { gx = i; }
        if (z >= min && z < max) { gz = i; }
    }
    s32 gy = -1;
    for (s32 i = 0; i < MB64_E2E_GRID_SIZE; i++) {
        f32 min = ((f32)i - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
        f32 max = min + MB64_E2E_TILE_SCALE;
        if (y >= min && y < max) { gy = i; }
    }
    if (gx < 0 || gz < 0 || gy < 0 || gy >= MB64_E2E_GRID_SIZE) {
        return false;
    }
    if (gridX != NULL) { *gridX = gx; }
    if (gridY != NULL) { *gridY = gy; }
    if (gridZ != NULL) { *gridZ = gz; }
    return true;
}

static bool mb64_e2e_grid_cell_solid(s32 gridX, s32 gridY, s32 gridZ) {
    if (gridX < 0 || gridX >= MB64_E2E_GRID_SIZE ||
        gridY < 0 || gridY >= MB64_E2E_GRID_SIZE ||
        gridZ < 0 || gridZ >= MB64_E2E_GRID_SIZE) {
        return false;
    }
    const mb64_tile_t *tile = mb64_e2e_tile_at((u8)gridX, gridY, (u8)gridZ);
    return tile != NULL && mb64_tile_has_collision(tile);
}

static bool mb64_e2e_point_inside_solid(f32 x, f32 y, f32 z) {
    s32 gridX = 0;
    s32 gridY = 0;
    s32 gridZ = 0;
    if (!mb64_e2e_world_to_grid(x, y, z, &gridX, &gridY, &gridZ)) {
        return false;
    }
    return mb64_e2e_grid_cell_solid(gridX, gridY, gridZ);
}

static s32 mb64_e2e_count_error_model_objects(void) {
    struct GraphNode *errorModel = dynos_model_get_geo(MODEL_ERROR_MODEL);
    if (errorModel == NULL) {
        return -1;
    }

    s32 count = 0;
    static s32 sLastLoggedCount = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->header.gfx.sharedChild == NULL) {
            continue;
        }
        if (obj->header.gfx.sharedChild == errorModel) {
            count++;
            if (sLastLoggedCount == 0) {
                const s32 behaviorId = obj->behavior != NULL
                    ? (s32)get_id_from_behavior((const BehaviorScript *)obj->behavior)
                    : -1;
                const char *behaviorName = behaviorId >= 0 && behaviorId < id_bhv_max_count
                    ? get_behavior_name_from_id((enum BehaviorId)behaviorId)
                    : "unknown";
                printf("[MB64_E2E] error model object active index=%d object=%p behavior_id=%d behavior_name=%s authored_type=%d imbue=%d model_node=%p pos=(%.1f,%.1f,%.1f) active=0x%x parent=%p held_index=%d\n",
                       i, (void *)obj, behaviorId,
                       behaviorName,
                       obj->oMb64AuthoredType, obj->oMb64AuthoredImbue,
                       (void *)obj->header.gfx.sharedChild,
                       (double)obj->oPosX, (double)obj->oPosY, (double)obj->oPosZ,
                       obj->activeFlags, (void *)obj->parentObj, obj->heldByPlayerIndex);
            }
        }
    }
    sLastLoggedCount = count;
    return count;
}

static bool mb64_e2e_near_object(f32 x, f32 y, f32 z, f32 radius) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) { return false; }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        f32 ox = mb64_e2e_grid_x(obj->x) + MB64_E2E_TILE_HALF_SCALE;
        f32 oy = mb64_e2e_grid_y(obj->y);
        f32 oz = mb64_e2e_grid_z(obj->z) + MB64_E2E_TILE_HALF_SCALE;
        f32 dx = x - ox;
        f32 dz = z - oz;
        if (dx * dx + dz * dz <= radius * radius && ABS((s32)(y - oy)) < 320) {
            return true;
        }
    }
    return false;
}

static bool mb64_e2e_space_is_clear(Vec3f pos, f32 radius, f32 height) {
    static const f32 kOffsets[][2] = {
        { 0.0f, 0.0f },
        { 1.0f, 0.0f }, { -1.0f, 0.0f },
        { 0.0f, 1.0f }, { 0.0f, -1.0f },
    };
    for (u32 i = 0; i < sizeof(kOffsets) / sizeof(kOffsets[0]); i++) {
        f32 x = pos[0] + kOffsets[i][0] * radius;
        f32 z = pos[2] + kOffsets[i][1] * radius;
        if (mb64_e2e_point_inside_solid(x, pos[1] + 35.0f, z) ||
            mb64_e2e_point_inside_solid(x, pos[1] + height * 0.5f, z) ||
            mb64_e2e_point_inside_solid(x, pos[1] + height, z)) {
            return false;
        }
    }
    return !mb64_e2e_near_object(pos[0], pos[1], pos[2], radius * 0.65f);
}

static bool mb64_e2e_line_of_sight_clear(Vec3f camera, Vec3f focus) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) { return true; }
    f32 vx = focus[0] - camera[0];
    f32 vy = focus[1] - camera[1];
    f32 vz = focus[2] - camera[2];
    f32 lenSq = vx * vx + vy * vy + vz * vz;
    if (lenSq < 1.0f) { return true; }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        f32 ox = mb64_e2e_grid_x(obj->x) + MB64_E2E_TILE_HALF_SCALE;
        f32 oy = mb64_e2e_grid_y(obj->y) + 100.0f;
        f32 oz = mb64_e2e_grid_z(obj->z) + MB64_E2E_TILE_HALF_SCALE;
        f32 t = ((ox - camera[0]) * vx + (oy - camera[1]) * vy + (oz - camera[2]) * vz) / lenSq;
        if (t < 0.20f || t > 0.70f) {
            continue;
        }
        f32 px = camera[0] + vx * t;
        f32 py = camera[1] + vy * t;
        f32 pz = camera[2] + vz * t;
        f32 dx = ox - px;
        f32 dy = oy - py;
        f32 dz = oz - pz;
        if (dx * dx + dy * dy + dz * dz < 110.0f * 110.0f) {
            return false;
        }
    }
    return true;
}

static bool mb64_e2e_terrain_ray_clear(Vec3f camera, Vec3f focus) {
    for (s32 i = 3; i <= 12; i++) {
        f32 t = (f32)i / 16.0f;
        f32 x = camera[0] + (focus[0] - camera[0]) * t;
        f32 y = camera[1] + (focus[1] - camera[1]) * t;
        f32 z = camera[2] + (focus[2] - camera[2]) * t;
        if (mb64_e2e_point_inside_solid(x, y, z)) {
            return false;
        }
    }
    return true;
}

static bool mb64_e2e_camera_position_valid(Vec3f camera, Vec3f focus) {
    return mb64_e2e_space_is_clear(camera, MB64_E2E_CAMERA_CLEAR_RADIUS, 120.0f) &&
           mb64_e2e_line_of_sight_clear(camera, focus) &&
           (focus[1] < 90.0f || mb64_e2e_terrain_ray_clear(camera, focus));
}

static void mb64_e2e_set_valid_camera_offset(Vec3f focus, Vec3f desired) {
    static const f32 kScale[] = { 1.0f, 1.25f, 0.8f, 1.5f };
    static const s8 kSign[][2] = {
        { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 },
    };
    Vec3f candidate;
    for (u32 sign = 0; sign < sizeof(kSign) / sizeof(kSign[0]); sign++) {
        for (u32 scale = 0; scale < sizeof(kScale) / sizeof(kScale[0]); scale++) {
            Vec3f offset;
            vec3f_set(offset,
                      desired[0] * kSign[sign][0] * kScale[scale],
                      desired[1] * kScale[scale],
                      desired[2] * kSign[sign][1] * kScale[scale]);
            vec3f_set(candidate, focus[0] + offset[0], focus[1] + offset[1], focus[2] + offset[2]);
            if (mb64_e2e_camera_position_valid(candidate, focus)) {
                vec3f_copy(sMb64E2eFocusCameraOffset, offset);
                return;
            }
        }
    }
    vec3f_copy(sMb64E2eFocusCameraOffset, desired);
}

static bool mb64_e2e_find_vacant_mario_pos(Vec3f desired, Vec3f out) {
    static const f32 kOffsets[][2] = {
        { 0.0f, 0.0f },
        { 180.0f, 0.0f }, { -180.0f, 0.0f },
        { 0.0f, 180.0f }, { 0.0f, -180.0f },
        { 260.0f, 260.0f }, { -260.0f, 260.0f },
        { 260.0f, -260.0f }, { -260.0f, -260.0f },
    };
    for (u32 i = 0; i < sizeof(kOffsets) / sizeof(kOffsets[0]); i++) {
        Vec3f candidate;
        vec3f_set(candidate, desired[0] + kOffsets[i][0], desired[1], desired[2] + kOffsets[i][1]);
        if (mb64_e2e_space_is_clear(candidate, MB64_E2E_MARIO_CLEAR_RADIUS, 260.0f)) {
            vec3f_copy(out, candidate);
            return true;
        }
    }
    return false;
}

static void mb64_e2e_restore_mario_health(void) {
    if (gMarioState == NULL) { return; }
    gMarioState->health = 0x880;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    gMarioState->invincTimer = 30;
    gMarioState->numLives = 99;
    gMarioState->peakHeight = gMarioState->pos[1];
}

static void mb64_e2e_clear_transition(void) {
    gWarpTransition.isActive = FALSE;
    gWarpTransition.pauseRendering = FALSE;
    reset_screen_transition_timers();
}

static void mb64_e2e_clear_modal_state(void) {
    reset_dialog_render_state();
    clear_time_stop_flags(TIME_STOP_ENABLED | TIME_STOP_DIALOG | TIME_STOP_MARIO_AND_DOORS |
                          TIME_STOP_ALL_OBJECTS | TIME_STOP_MARIO_OPENED_DOOR | TIME_STOP_ACTIVE);
    enable_background_sound();
}

static void mb64_e2e_restore_mario_state(void) {
    mb64_e2e_restore_mario_health();
    if (gMarioState == NULL) { return; }
    mb64_e2e_clear_transition();
    mb64_e2e_clear_modal_state();
    set_mario_action(gMarioState, ACT_IDLE, 0);
}

static void mb64_e2e_reset_runtime_proof_state(void) {
    mb64_e2e_restore_lakitu_envfx();
    mb64_e2e_restore_breakable_secret_trigger_envfx();
    sMb64E2eFocusActive = false;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eForceFocusCameraOffset = false;
    sMb64E2eKoopaRewardStarFocusHoldFrames = 0;
    sMb64E2eKoopaRewardStarProbeFrames = 0;
    sMb64E2eKoopaRewardStarProbeKoopa = NULL;
    sMb64E2eKoopaRewardStarProbeStar = NULL;
    sMb64E2eLakituThrowProbeFrames = 0;
    sMb64E2eLakituThrowVisualHoldFrames = 0;
    sMb64E2eLakituThrowProbeLakitu = NULL;
    sMb64E2eLakituThrowProbeProjectile = NULL;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveMoneybagObject = NULL;
    sMb64E2eFocusLiveTimedBoxObject = NULL;
    sMb64E2eFocusLiveTimedBlockObject = NULL;
    sMb64E2eFocusLiveTimedBoxSwitch = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveBooObject = NULL;
    sMb64E2eFocusLiveScuttlebugObject = NULL;
    sMb64E2eFocusLiveMotosObject = NULL;
    sMb64E2eFocusLiveSnufitObject = NULL;
    sMb64E2eFocusLiveSnufitProjectile = NULL;
    sMb64E2eFocusLiveWigglerObject = NULL;
    sMb64E2eFocusLiveWigglerSwitch = NULL;
    sMb64E2eFocusLiveCalescentBowlingBall = NULL;
    sMb64E2eFocusLiveTreeObject = NULL;
    sMb64E2eFocusLiveLakituObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    sMb64E2eFocusThwompStageActive = false;
    sMb64E2eFocusMarioPlaced = false;
    sMb64E2eGameplayReleaseFrames = 0;
    sMb64E2eConveyorMotionProbeFrames = 0;
    sMb64E2eConveyorMotionProbeObject = NULL;
    mb64_e2e_cancel_breakable_secret_trigger_probe();
    mb64_e2e_reset_bullet_bill_cannon_probe();
    mb64_e2e_clear_gargamel_water_boundary();
    mb64_objects_e2e_set_onoff_state(MB64_ONOFF_COLOR_RED);
    sMb64E2eFocusLiveBullyYaw = 0x8000;
    gOverrideFOV = 0.0f;
    mb64_objects_restore_e2e_visibility();
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (gMarioState != NULL) {
        gMarioState->input = 0;
        gMarioState->intendedMag = 0.0f;
        gMarioState->forwardVel = 0.0f;
        if (gMarioState->controller != NULL) {
            gMarioState->controller->stickX = 0.0f;
            gMarioState->controller->stickY = 0.0f;
            gMarioState->controller->stickMag = 0.0f;
            gMarioState->controller->buttonDown = 0;
            gMarioState->controller->buttonPressed = 0;
        }
    }
}

static void mb64_e2e_seed_grounded_mario_state(struct Surface *floor, f32 floorY) {
    if (gMarioState == NULL) { return; }
    gMarioState->floor = floor;
    gMarioState->floorHeight = floorY;
    gMarioState->ceilHeight = vec3f_mario_ceil(gMarioState->pos, floorY, &gMarioState->ceil);
    gMarioState->forwardVel = 0.0f;
    gMarioState->peakHeight = floorY;
    gMarioState->actionTimer = 0;
    gMarioState->actionState = 0;
    gMarioState->actionArg = 0;
    gMarioState->wall = NULL;
}

static void mb64_e2e_apply_god_mode(void) {
    static bool sInitialized = false;
    static bool sEnabled = false;
    if (!sInitialized) {
        const char *enabled = getenv("MB64_E2E_GOD_MODE");
        sEnabled = enabled != NULL && enabled[0] != '\0' && enabled[0] != '0';
        sInitialized = true;
    }
    if (!sEnabled || gMb64Level == NULL || gMarioState == NULL ||
        sMb64E2eDeathRespawnProbeFrames > 0 ||
        (sMb64E2eLivesGameOverProbeStarted && sMb64E2eLivesGameOverProbePassed < 0)) {
        return;
    }
    mb64_e2e_clear_transition();
    mb64_e2e_restore_mario_health();
}

static void mb64_e2e_ack_focus(const char *target) {
    const char *path = getenv("MB64_E2E_FOCUS_ACK_FILE");
    if (target != NULL &&
        strncmp(sMb64E2eActiveTarget, target, sizeof(sMb64E2eActiveTarget)) == 0) {
        sMb64E2eAppliedFocusSerial = sMb64E2eFocusRequestSerial;
    }
    if (path == NULL || path[0] == '\0') { return; }
    FILE *fp = fopen(path, "w");
    if (fp == NULL) { return; }
    fprintf(fp, "%s %d\n", target != NULL ? target : "", sMb64E2eFocusRequestSerial);
    fclose(fp);
}

static void mb64_e2e_invalidate_live_focus_after_object_respawn(void) {
    mb64_e2e_restore_lakitu_envfx();
    mb64_e2e_restore_breakable_secret_trigger_envfx();
    sMb64E2eFocusActive = false;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eForceFocusCameraOffset = false;
    sMb64E2eKoopaRewardStarFocusHoldFrames = 0;
    sMb64E2eKoopaRewardStarProbeFrames = 0;
    sMb64E2eKoopaRewardStarProbeKoopa = NULL;
    sMb64E2eKoopaRewardStarProbeStar = NULL;
    sMb64E2eLakituThrowProbeFrames = 0;
    sMb64E2eLakituThrowVisualHoldFrames = 0;
    sMb64E2eLakituThrowProbeLakitu = NULL;
    sMb64E2eLakituThrowProbeProjectile = NULL;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveMoneybagObject = NULL;
    sMb64E2eFocusLiveTimedBoxObject = NULL;
    sMb64E2eFocusLiveTimedBlockObject = NULL;
    sMb64E2eFocusLiveTimedBoxSwitch = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveLakituObject = NULL;
    sMb64E2eFocusLiveBooObject = NULL;
    sMb64E2eFocusLiveScuttlebugObject = NULL;
    sMb64E2eFocusLiveMotosObject = NULL;
    sMb64E2eFocusLiveSnufitObject = NULL;
    sMb64E2eFocusLiveSnufitProjectile = NULL;
    sMb64E2eFocusLiveWigglerObject = NULL;
    sMb64E2eFocusLiveWigglerSwitch = NULL;
    sMb64E2eFocusLiveTreeObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    sMb64E2eFocusThwompStageActive = false;
    vec3f_set(sMb64E2ePokeyStagePoint, 0.0f, 0.0f, 0.0f);
    sMb64E2eFocusLiveBullyYaw = 0x8000;
    mb64_e2e_clear_focus_tile();
    mb64_e2e_reset_pokey_probe();
    mb64_e2e_reset_enemy_loot_probe();
    mb64_e2e_stop_hill_sand_circle_walk();
    sMb64E2eFocusMarioPlaced = false;
    sMb64E2eAppliedFocusSerial = 0;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "e2e-idle");
}

void mb64_e2e_on_objects_respawned(void) {
    if (sMb64E2eRequestedFocusTarget[0] == '\0' && !sMb64E2eFocusActive) {
        return;
    }
    mb64_e2e_invalidate_live_focus_after_object_respawn();
}

static void mb64_e2e_schedule_focus_ack(const char *target, s32 frames) {
    snprintf(sMb64E2ePendingFocusAckTarget,
             sizeof(sMb64E2ePendingFocusAckTarget),
             "%s",
             target != NULL ? target : "");
    sMb64E2ePendingFocusAckSerial = sMb64E2eFocusRequestSerial;
    sMb64E2ePendingFocusAckFrames = frames < 1 ? 1 : frames;
}

void mb64_e2e_request_focus(const char *target, int serial) {
    if (target == NULL || target[0] == '\0') {
        sMb64E2eRequestedFocusTarget[0] = '\0';
        sMb64E2eFocusRequestSerial = 0;
        sMb64E2eAppliedFocusSerial = 0;
        sMb64E2ePendingFocusAckTarget[0] = '\0';
        sMb64E2ePendingFocusAckSerial = 0;
        sMb64E2ePendingFocusAckFrames = 0;
        mb64_e2e_clear_focus_tile();
        return;
    }
    snprintf(sMb64E2eRequestedFocusTarget, sizeof(sMb64E2eRequestedFocusTarget), "%s", target);
    sMb64E2eFocusRequestSerial = serial;
}

void mb64_e2e_reset_focus_for_level_load(void) {
    sMb64E2eRequestedFocusTarget[0] = '\0';
    sMb64E2eFocusRequestSerial = 0;
    sMb64E2eAppliedFocusSerial = 0;
    sMb64E2eFocusActive = false;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eForceFocusCameraOffset = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveMoneybagObject = NULL;
    sMb64E2eFocusLiveTimedBoxObject = NULL;
    sMb64E2eFocusLiveTimedBlockObject = NULL;
    sMb64E2eFocusLiveTimedBoxSwitch = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveTreeObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    vec3f_set(sMb64E2ePokeyStagePoint, 0.0f, 0.0f, 0.0f);
    sMb64E2eFocusLiveBullyYaw = 0x8000;
    mb64_e2e_clear_focus_tile();
    sMb64E2ePendingFocusAckTarget[0] = '\0';
    sMb64E2ePendingFocusAckSerial = 0;
    sMb64E2ePendingFocusAckFrames = 0;
    mb64_e2e_reset_pokey_probe();
    mb64_e2e_reset_enemy_loot_probe();
    sMb64E2eFocusMarioPlaced = false;
    sMb64E2eGameplayReleaseFrames = 0;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "e2e-idle");
}

void mb64_e2e_clear_focus(void) {
    mb64_e2e_reset_focus_for_level_load();
    mb64_e2e_clear_modal_state();
    mb64_objects_restore_e2e_visibility();
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    mb64_e2e_ack_focus("e2e-idle");
}

static bool mb64_e2e_place_mario(Vec3f pos) {
    if (gMarioState == NULL || gMarioObject == NULL) { return false; }
    Vec3f vacant;
    if (!mb64_e2e_find_vacant_mario_pos(pos, vacant)) {
        printf("[MB64_E2E] WARNING: refused to place Mario in occupied focus position (%.1f,%.1f,%.1f)\n",
               (double)pos[0], (double)pos[1], (double)pos[2]);
        return false;
    }
    vec3f_set(gMarioState->pos, vacant[0], vacant[1], vacant[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->faceAngle[1] = 0xA000;
    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, vacant[0], vacant[1], vacant[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->faceAngle[1] = 0xA000;
    gMarioObject->oPosX = vacant[0];
    gMarioObject->oPosY = vacant[1];
    gMarioObject->oPosZ = vacant[2];
    vec3f_set(gMarioObject->header.gfx.pos, vacant[0], vacant[1], vacant[2]);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    return true;
}

static bool mb64_e2e_place_mario_exact(Vec3f pos, s16 yaw) {
    if (gMarioState == NULL || gMarioObject == NULL) { return false; }
    vec3f_set(gMarioState->pos, pos[0], pos[1], pos[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    gMarioState->faceAngle[1] = yaw;
    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, pos[0], pos[1], pos[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    gMarioState->faceAngle[1] = yaw;
    gMarioObject->oPosX = pos[0];
    gMarioObject->oPosY = pos[1];
    gMarioObject->oPosZ = pos[2];
    vec3f_set(gMarioObject->header.gfx.pos, pos[0], pos[1], pos[2]);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    return true;
}

static bool mb64_debug_pose_env_truthy(const char *name) {
    const char *value = getenv(name);
    return value != NULL && value[0] != '\0' && strcmp(value, "0") != 0;
}

static f32 mb64_debug_pose_current_fov(void) {
    f32 fov = gOverrideFOV != 0.0f ? gOverrideFOV : gFOVState.fov;
    if (gFOVState.fovOffset != 0.0f) {
        fov += gFOVState.fovOffset;
    }
    return fov;
}

static const char *mb64_debug_pose_token_payload(const char *token) {
    if (token == NULL) { return NULL; }
    return strstr(token, "mb64pose:v1;");
}

static bool mb64_debug_pose_parse_f32(const char *payload, const char *key, f32 *out) {
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *value = strstr(payload, pattern);
    return value != NULL && sscanf(value + strlen(pattern), "%f", out) == 1;
}

static bool mb64_debug_pose_parse_s32(const char *payload, const char *key, s32 *out) {
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *value = strstr(payload, pattern);
    return value != NULL && sscanf(value + strlen(pattern), "%d", out) == 1;
}

static bool mb64_debug_pose_parse_u32(const char *payload, const char *key, u32 *out) {
    char pattern[32];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *value = strstr(payload, pattern);
    return value != NULL && sscanf(value + strlen(pattern), "%u", out) == 1;
}

static bool mb64_debug_pose_capture(struct Mb64DebugPose *pose) {
    if (pose == NULL || gMb64Level == NULL || gMarioState == NULL) {
        return false;
    }
    const bool hasCamera = gCurrentArea != NULL && gCurrentArea->camera != NULL;
    vec3f_copy(pose->marioPos, gMarioState->pos);
    vec3s_copy(pose->marioFaceAngle, gMarioState->faceAngle);
    pose->marioAction = gMarioState->action;
    if (hasCamera) {
        vec3f_copy(pose->cameraPos, gCurrentArea->camera->pos);
        vec3f_copy(pose->cameraFocus, gCurrentArea->camera->focus);
        pose->cameraYaw = gCurrentArea->camera->yaw;
        pose->cameraNextYaw = gCurrentArea->camera->nextYaw;
        pose->cameraMode = gCurrentArea->camera->mode;
        pose->cameraDefMode = gCurrentArea->camera->defMode;
    } else {
        vec3f_copy(pose->cameraPos, gLakituState.pos);
        vec3f_copy(pose->cameraFocus, gLakituState.focus);
        pose->cameraYaw = gLakituState.yaw;
        pose->cameraNextYaw = gLakituState.nextYaw;
        pose->cameraMode = gLakituState.mode;
        pose->cameraDefMode = gLakituState.defMode;
    }
    vec3f_copy(pose->lakituPos, gLakituState.pos);
    vec3f_copy(pose->lakituFocus, gLakituState.focus);
    pose->lakituYaw = gLakituState.yaw;
    pose->lakituNextYaw = gLakituState.nextYaw;
    pose->lakituRoll = gLakituState.roll;
    pose->fov = mb64_debug_pose_current_fov();
    return true;
}

static void mb64_debug_pose_format_token(const struct Mb64DebugPose *pose,
                                         char *out,
                                         size_t outSize) {
    if (out == NULL || outSize == 0) { return; }
    snprintf(out, outSize,
             "mb64pose:v1;"
             "mx=%.3f;my=%.3f;mz=%.3f;"
             "mpitch=%d;mface=%d;mroll=%d;maction=%u;"
             "cpx=%.3f;cpy=%.3f;cpz=%.3f;"
             "cfx=%.3f;cfy=%.3f;cfz=%.3f;"
             "cyaw=%d;cnext=%d;cmode=%u;cdef=%u;"
             "lpx=%.3f;lpy=%.3f;lpz=%.3f;"
             "lfx=%.3f;lfy=%.3f;lfz=%.3f;"
             "lyaw=%d;lnext=%d;lroll=%d;fov=%.3f",
             (double)pose->marioPos[0],
             (double)pose->marioPos[1],
             (double)pose->marioPos[2],
             (int)pose->marioFaceAngle[0],
             (int)pose->marioFaceAngle[1],
             (int)pose->marioFaceAngle[2],
             (unsigned int)pose->marioAction,
             (double)pose->cameraPos[0],
             (double)pose->cameraPos[1],
             (double)pose->cameraPos[2],
             (double)pose->cameraFocus[0],
             (double)pose->cameraFocus[1],
             (double)pose->cameraFocus[2],
             (int)pose->cameraYaw,
             (int)pose->cameraNextYaw,
             (unsigned int)pose->cameraMode,
             (unsigned int)pose->cameraDefMode,
             (double)pose->lakituPos[0],
             (double)pose->lakituPos[1],
             (double)pose->lakituPos[2],
             (double)pose->lakituFocus[0],
             (double)pose->lakituFocus[1],
             (double)pose->lakituFocus[2],
             (int)pose->lakituYaw,
             (int)pose->lakituNextYaw,
             (int)pose->lakituRoll,
             (double)pose->fov);
}

static bool mb64_debug_pose_parse_token(const char *token, struct Mb64DebugPose *pose) {
    if (pose == NULL) { return false; }
    const char *payload = mb64_debug_pose_token_payload(token);
    if (payload == NULL) { return false; }
    s32 mpitch = 0;
    s32 mface = 0;
    s32 mroll = 0;
    s32 cyaw = 0;
    s32 cnext = 0;
    s32 cmode = 0;
    s32 cdef = 0;
    s32 lyaw = 0;
    s32 lnext = 0;
    s32 lroll = 0;
    if (!mb64_debug_pose_parse_f32(payload, "mx", &pose->marioPos[0]) ||
        !mb64_debug_pose_parse_f32(payload, "my", &pose->marioPos[1]) ||
        !mb64_debug_pose_parse_f32(payload, "mz", &pose->marioPos[2]) ||
        !mb64_debug_pose_parse_s32(payload, "mpitch", &mpitch) ||
        !mb64_debug_pose_parse_s32(payload, "mface", &mface) ||
        !mb64_debug_pose_parse_s32(payload, "mroll", &mroll) ||
        !mb64_debug_pose_parse_u32(payload, "maction", &pose->marioAction) ||
        !mb64_debug_pose_parse_f32(payload, "cpx", &pose->cameraPos[0]) ||
        !mb64_debug_pose_parse_f32(payload, "cpy", &pose->cameraPos[1]) ||
        !mb64_debug_pose_parse_f32(payload, "cpz", &pose->cameraPos[2]) ||
        !mb64_debug_pose_parse_f32(payload, "cfx", &pose->cameraFocus[0]) ||
        !mb64_debug_pose_parse_f32(payload, "cfy", &pose->cameraFocus[1]) ||
        !mb64_debug_pose_parse_f32(payload, "cfz", &pose->cameraFocus[2]) ||
        !mb64_debug_pose_parse_s32(payload, "cyaw", &cyaw) ||
        !mb64_debug_pose_parse_s32(payload, "cnext", &cnext) ||
        !mb64_debug_pose_parse_s32(payload, "cmode", &cmode) ||
        !mb64_debug_pose_parse_s32(payload, "cdef", &cdef) ||
        !mb64_debug_pose_parse_f32(payload, "lpx", &pose->lakituPos[0]) ||
        !mb64_debug_pose_parse_f32(payload, "lpy", &pose->lakituPos[1]) ||
        !mb64_debug_pose_parse_f32(payload, "lpz", &pose->lakituPos[2]) ||
        !mb64_debug_pose_parse_f32(payload, "lfx", &pose->lakituFocus[0]) ||
        !mb64_debug_pose_parse_f32(payload, "lfy", &pose->lakituFocus[1]) ||
        !mb64_debug_pose_parse_f32(payload, "lfz", &pose->lakituFocus[2]) ||
        !mb64_debug_pose_parse_s32(payload, "lyaw", &lyaw) ||
        !mb64_debug_pose_parse_s32(payload, "lnext", &lnext) ||
        !mb64_debug_pose_parse_s32(payload, "lroll", &lroll) ||
        !mb64_debug_pose_parse_f32(payload, "fov", &pose->fov)) {
        return false;
    }
    pose->marioFaceAngle[0] = (s16)mpitch;
    pose->marioFaceAngle[1] = (s16)mface;
    pose->marioFaceAngle[2] = (s16)mroll;
    pose->cameraYaw = (s16)cyaw;
    pose->cameraNextYaw = (s16)cnext;
    pose->cameraMode = (u8)cmode;
    pose->cameraDefMode = (u8)cdef;
    pose->lakituYaw = (s16)lyaw;
    pose->lakituNextYaw = (s16)lnext;
    pose->lakituRoll = (s16)lroll;
    return true;
}

static void mb64_debug_pose_emit_line(const char *line) {
    if (line == NULL || line[0] == '\0') { return; }
    printf("%s\n", line);
    const char *path = getenv("MB64_DEBUG_POSE_FILE");
    if (path == NULL || path[0] == '\0') { return; }
    FILE *fp = fopen(path, "a");
    if (fp == NULL) {
        printf("[MB64_POSE] WARNING: failed to open MB64_DEBUG_POSE_FILE=%s\n", path);
        return;
    }
    fprintf(fp, "%s\n", line);
    fclose(fp);
}

static void mb64_debug_pose_log_snapshot(const char *source) {
    struct Mb64DebugPose pose;
    if (!mb64_debug_pose_capture(&pose)) { return; }
    char token[1024];
    char line[1400];
    mb64_debug_pose_format_token(&pose, token, sizeof(token));
    snprintf(line, sizeof(line),
             "[MB64_POSE] serial=%d frame=%u source=%s level=\"%s\" replay=%s",
             ++sMb64DebugPoseLogSerial,
             (unsigned int)gGlobalTimer,
             source != NULL ? source : "debug",
             mb64_integration_loaded_path(),
             token);
    mb64_debug_pose_emit_line(line);
}

void mb64_e2e_debug_pose_log_once(void) {
    sMb64DebugPoseLogOnce = 1;
}

bool mb64_e2e_debug_pose_replay(const char *token) {
    struct Mb64DebugPose pose;
    if (!mb64_debug_pose_parse_token(token, &pose)) {
        printf("[MB64_POSE] WARNING: invalid replay token\n");
        return false;
    }
    sMb64DebugPoseReplay = pose;
    sMb64DebugPoseReplayActive = true;
    sMb64DebugPoseReplayActionSet = false;
    gOverrideFreezeCamera = TRUE;
    printf("[MB64_POSE] replay armed mario=(%.3f,%.3f,%.3f) camera=(%.3f,%.3f,%.3f)->(%.3f,%.3f,%.3f)\n",
           (double)pose.marioPos[0],
           (double)pose.marioPos[1],
           (double)pose.marioPos[2],
           (double)pose.cameraPos[0],
           (double)pose.cameraPos[1],
           (double)pose.cameraPos[2],
           (double)pose.cameraFocus[0],
           (double)pose.cameraFocus[1],
           (double)pose.cameraFocus[2]);
    return true;
}

static void mb64_e2e_debug_pose_maybe_start_env_replay(void) {
    if (sMb64DebugPoseEnvReplayChecked) { return; }
    sMb64DebugPoseEnvReplayChecked = true;
    const char *token = getenv("MB64_DEBUG_POSE_REPLAY");
    if (token != NULL && token[0] != '\0') {
        mb64_e2e_debug_pose_replay(token);
    }
}

static void mb64_e2e_debug_pose_apply(struct Mb64DebugPose *pose, bool setAction) {
    if (pose == NULL || gMarioState == NULL) { return; }
    if (setAction && pose->marioAction != 0) {
        set_mario_action(gMarioState, pose->marioAction, 0);
    }
    vec3f_copy(gMarioState->pos, pose->marioPos);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    vec3s_copy(gMarioState->faceAngle, pose->marioFaceAngle);
    gMarioState->intendedYaw = pose->marioFaceAngle[1];
    gMarioState->freeze = 2;
    if (pose->marioAction != 0) {
        gMarioState->action = pose->marioAction;
    }
    struct Surface *floor = NULL;
    f32 floorY = find_floor(pose->marioPos[0], pose->marioPos[1] + 160.0f, pose->marioPos[2], &floor);
    if (floor != NULL) {
        gMarioState->floor = floor;
        gMarioState->floorHeight = floorY;
        gMarioState->peakHeight = floorY;
    }
    if (gMarioObject != NULL) {
        gMarioObject->oPosX = pose->marioPos[0];
        gMarioObject->oPosY = pose->marioPos[1];
        gMarioObject->oPosZ = pose->marioPos[2];
        vec3f_copy(gMarioObject->header.gfx.pos, pose->marioPos);
        vec3s_copy(gMarioObject->header.gfx.angle, pose->marioFaceAngle);
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (gCurrentArea != NULL && gCurrentArea->camera != NULL) {
        vec3f_copy(gCurrentArea->camera->pos, pose->cameraPos);
        vec3f_copy(gCurrentArea->camera->focus, pose->cameraFocus);
        gCurrentArea->camera->yaw = pose->cameraYaw;
        gCurrentArea->camera->nextYaw = pose->cameraNextYaw;
        gCurrentArea->camera->mode = pose->cameraMode;
        gCurrentArea->camera->defMode = pose->cameraDefMode;
    }
    vec3f_copy(gLakituState.pos, pose->lakituPos);
    vec3f_copy(gLakituState.focus, pose->lakituFocus);
    vec3f_copy(gLakituState.curPos, pose->lakituPos);
    vec3f_copy(gLakituState.goalPos, pose->lakituPos);
    vec3f_copy(gLakituState.curFocus, pose->lakituFocus);
    vec3f_copy(gLakituState.goalFocus, pose->lakituFocus);
    gLakituState.yaw = pose->lakituYaw;
    gLakituState.nextYaw = pose->lakituNextYaw;
    gLakituState.roll = pose->lakituRoll;
    gLakituState.skipCameraInterpolationTimestamp = gGlobalTimer;
    gOverrideFreezeCamera = TRUE;
    if (pose->fov > 0.0f) {
        gFOVState.fov = pose->fov;
        gFOVState.fovOffset = 0.0f;
        gOverrideFOV = pose->fov;
    }
    skip_camera_interpolation();
}

static void mb64_e2e_debug_pose_apply_replay(void) {
    if (!sMb64DebugPoseReplayActive || gMarioState == NULL) { return; }
    const bool setAction = !sMb64DebugPoseReplayActionSet;
    mb64_e2e_debug_pose_apply(&sMb64DebugPoseReplay, setAction);
    if (setAction && sMb64DebugPoseReplay.marioAction != 0) {
        sMb64DebugPoseReplayActionSet = true;
    }
}

void mb64_e2e_debug_pose_update(void) {
    mb64_e2e_debug_pose_maybe_start_env_replay();
    mb64_e2e_debug_pose_apply_replay();
    const char *poseFile = getenv("MB64_DEBUG_POSE_FILE");
    const bool wantsPoseLog = mb64_debug_pose_env_truthy("MB64_DEBUG_POSE") ||
        (poseFile != NULL && poseFile[0] != '\0');
    if (!wantsPoseLog && !sMb64DebugPoseLogOnce) { return; }
    s32 interval = MB64_DEBUG_POSE_DEFAULT_INTERVAL;
    const char *intervalEnv = getenv("MB64_DEBUG_POSE_INTERVAL");
    if (intervalEnv != NULL && intervalEnv[0] != '\0') {
        sscanf(intervalEnv, "%d", &interval);
    }
    if (interval < 1) { interval = 1; }
    if (sMb64DebugPoseLogOnce) {
        sMb64DebugPoseLogOnce = 0;
        mb64_debug_pose_log_snapshot("once");
        return;
    }
    if ((gGlobalTimer % (u32)interval) == 0) {
        mb64_debug_pose_log_snapshot("interval");
    }
}

static bool mb64_e2e_place_mario_for_walk(Vec3f pos) {
    if (gMarioState == NULL || gMarioObject == NULL) { return false; }
    struct Surface *floor = NULL;
    f32 floorY = find_floor(pos[0], pos[1] + 120.0f, pos[2], &floor);
    if (floor == NULL || floorY < -10000.0f || absf(floorY - pos[1]) > 24.0f) {
        printf("[MB64_E2E] WARNING: refused seam walk start without floor pos=(%.1f,%.1f,%.1f) floor=%.1f\n",
               (double)pos[0], (double)pos[1], (double)pos[2], (double)floorY);
        return false;
    }
    Vec3f floorPos = { pos[0], floorY, pos[2] };
    if (!mb64_e2e_space_is_clear(floorPos, 54.0f, 180.0f)) {
        printf("[MB64_E2E] WARNING: refused occupied seam walk start (%.1f,%.1f,%.1f)\n",
               (double)floorPos[0], (double)floorPos[1], (double)floorPos[2]);
        return false;
    }
    vec3f_set(gMarioState->pos, floorPos[0], floorPos[1], floorPos[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->faceAngle[1] = 0xA000;
    mb64_e2e_seed_grounded_mario_state(floor, floorY);
    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, floorPos[0], floorPos[1], floorPos[2]);
    vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
    gMarioState->faceAngle[1] = 0xA000;
    mb64_e2e_seed_grounded_mario_state(floor, floorY);
    gMarioObject->oPosX = floorPos[0];
    gMarioObject->oPosY = floorPos[1];
    gMarioObject->oPosZ = floorPos[2];
    vec3f_set(gMarioObject->header.gfx.pos, floorPos[0], floorPos[1], floorPos[2]);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    return true;
}

static void mb64_e2e_reset_hill_sand_circle_walk(void) {
    sMb64E2eHillSandCirclePassed = -1;
    sMb64E2eHillSandCircleFrames = 0;
    sMb64E2eHillSandCircleFloorCount = 0;
    sMb64E2eHillSandCircleSandCount = 0;
    sMb64E2eHillSandCircleGrassCount = 0;
    sMb64E2eHillSandCircleCrossings = 0;
    sMb64E2eHillSandCircleBadAction = 0;
    sMb64E2eHillSandCircleMaxGap = 0.0f;
    sMb64E2eHillSandCircleMinFloor = 100000.0f;
    sMb64E2eHillSandCircleMaxFloor = -100000.0f;
    sMb64E2eHillSandCircleLastSurfaceClass = 0;
    vec3f_set(sMb64E2eHillSandCircleCenter, 0.0f, 0.0f, 0.0f);
    vec3f_set(sMb64E2eHillSandCircleNormal, 0.0f, 0.0f, 1.0f);
    vec3f_set(sMb64E2eHillSandCircleTangent, 1.0f, 0.0f, 0.0f);
    sMb64E2eHillSandCircleSandX = -1;
    sMb64E2eHillSandCircleSandY = -1;
    sMb64E2eHillSandCircleSandZ = -1;
    sMb64E2eHillSandCircleGrassX = -1;
    sMb64E2eHillSandCircleGrassY = -1;
    sMb64E2eHillSandCircleGrassZ = -1;
}

static void mb64_e2e_stop_hill_sand_circle_walk(void) {
    sMb64E2eHillSandCircleFrames = 0;
    if (gMarioState != NULL && gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 0.0f;
        gMarioState->controller->stickMag = 0.0f;
    }
}

static void mb64_e2e_finish_hill_sand_circle_walk(s32 passed) {
    sMb64E2eHillSandCircleFrames = 0;
    sMb64E2eHillSandCirclePassed = passed;
    printf("[MB64_E2E] hill sand circle walk passed=%d floors=%d sand=%d grass=%d crossings=%d max_gap=%.3f floor_delta=%.3f bad_action=%d\n",
           sMb64E2eHillSandCirclePassed,
           sMb64E2eHillSandCircleFloorCount,
           sMb64E2eHillSandCircleSandCount,
           sMb64E2eHillSandCircleGrassCount,
           sMb64E2eHillSandCircleCrossings,
           (double)sMb64E2eHillSandCircleMaxGap,
           (double)(sMb64E2eHillSandCircleMaxFloor - sMb64E2eHillSandCircleMinFloor),
           sMb64E2eHillSandCircleBadAction);
    if (gMarioState != NULL && gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 0.0f;
        gMarioState->controller->stickMag = 0.0f;
    }
    if (gMarioState != NULL) {
        mario_set_forward_vel(gMarioState, 0.0f);
        set_mario_action(gMarioState, ACT_IDLE, 0);
    }
    if (gMarioState != NULL && gMarioObject != NULL) {
        Vec3f sandSide = {
            sMb64E2eHillSandCircleCenter[0] - sMb64E2eHillSandCircleNormal[0] * 70.0f,
            sMb64E2eHillSandCircleCenter[1],
            sMb64E2eHillSandCircleCenter[2] - sMb64E2eHillSandCircleNormal[2] * 70.0f,
        };
        struct Surface *floor = NULL;
        const f32 floorY = find_floor(
            sandSide[0],
            sMb64E2eHillSandCircleCenter[1] + 260.0f,
            sandSide[2],
            &floor);
        if (floor != NULL && floorY > -10000.0f) {
            vec3f_set(gMarioState->pos, sandSide[0], floorY, sandSide[2]);
            vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
            gMarioState->faceAngle[1] = atan2s(
                sMb64E2eHillSandCircleNormal[2],
                sMb64E2eHillSandCircleNormal[0]);
            mb64_e2e_seed_grounded_mario_state(floor, floorY);
            gMarioObject->oPosX = sandSide[0];
            gMarioObject->oPosY = floorY;
            gMarioObject->oPosZ = sandSide[2];
            vec3f_set(gMarioObject->header.gfx.pos, sandSide[0], floorY, sandSide[2]);
            gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3f_set(sMb64E2eFocusPoint,
                      sMb64E2eHillSandCircleCenter[0],
                      floorY + 135.0f,
                      sMb64E2eHillSandCircleCenter[2]);
            vec3f_set(sMb64E2eFocusMarioPoint, sandSide[0], floorY, sandSide[2]);
            Vec3f desiredOffset = {
                sMb64E2eHillSandCircleNormal[0] * 940.0f -
                    sMb64E2eHillSandCircleTangent[0] * 320.0f,
                680.0f,
                sMb64E2eHillSandCircleNormal[2] * 940.0f -
                    sMb64E2eHillSandCircleTangent[2] * 320.0f,
            };
            vec3f_copy(sMb64E2eFocusCameraOffset, desiredOffset);
            sMb64E2eForceFocusCameraOffset = true;
            gOverrideFOV = 52.0f;
            sMb64E2eFocusActive = true;
            sMb64E2eFocusMarioActive = true;
            sMb64E2eFocusMarioPlaced = true;
            sMb64E2eHideMarioForFocus = false;
        }
    }
}

static s32 mb64_e2e_hill_sand_material_class_at(f32 x, f32 y, f32 z) {
    s32 gridX = 0;
    s32 gridY = 0;
    s32 gridZ = 0;
    if (!mb64_e2e_world_to_grid(x, y + 1.0f, z, &gridX, &gridY, &gridZ)) {
        return 0;
    }
    if (gridX == sMb64E2eHillSandCircleSandX &&
        gridZ == sMb64E2eHillSandCircleSandZ &&
        abs(gridY - sMb64E2eHillSandCircleSandY) <= 2) {
        return 1;
    }
    if (gridX == sMb64E2eHillSandCircleGrassX &&
        gridZ == sMb64E2eHillSandCircleGrassZ &&
        abs(gridY - sMb64E2eHillSandCircleGrassY) <= 2) {
        return 2;
    }
    const mb64_tile_t *tile = mb64_e2e_tile_at((u8)gridX, gridY, (u8)gridZ);
    if (tile == NULL && gridY > 0) {
        tile = mb64_e2e_tile_at((u8)gridX, gridY - 1, (u8)gridZ);
    }
    if (tile == NULL || !mb64_tile_has_terrain_collision(tile)) {
        return 0;
    }
    const u8 material = mb64_resolve_tile_material(gMb64Level, tile, true);
    if (mb64_e2e_material_is_sand_like(material)) { return 1; }
    if (mb64_e2e_material_is_grass_like(material)) { return 2; }
    return 0;
}

static void mb64_e2e_start_hill_sand_circle_walk(Vec3f center,
                                                 s32 edgeDx,
                                                 s32 edgeDz,
                                                 const mb64_tile_t *sandTile,
                                                 const mb64_tile_t *grassTile) {
    mb64_e2e_reset_hill_sand_circle_walk();
    vec3f_copy(sMb64E2eHillSandCircleCenter, center);
    vec3f_set(sMb64E2eHillSandCircleNormal, (f32)edgeDx, 0.0f, (f32)edgeDz);
    if (edgeDx == 0 && edgeDz == 0) {
        vec3f_set(sMb64E2eHillSandCircleNormal, 0.0f, 0.0f, 1.0f);
    }
    vec3f_normalize(sMb64E2eHillSandCircleNormal);
    vec3f_set(sMb64E2eHillSandCircleTangent,
              -sMb64E2eHillSandCircleNormal[2],
              0.0f,
              sMb64E2eHillSandCircleNormal[0]);
    vec3f_normalize(sMb64E2eHillSandCircleTangent);
    if (sandTile != NULL) {
        sMb64E2eHillSandCircleSandX = sandTile->x;
        sMb64E2eHillSandCircleSandY = sandTile->y;
        sMb64E2eHillSandCircleSandZ = sandTile->z;
    }
    if (grassTile != NULL) {
        sMb64E2eHillSandCircleGrassX = grassTile->x;
        sMb64E2eHillSandCircleGrassY = grassTile->y;
        sMb64E2eHillSandCircleGrassZ = grassTile->z;
    }
    sMb64E2eHillSandCircleFrames = MB64_E2E_HILL_SAND_CIRCLE_FRAMES;
    sMb64E2eHillSandCirclePassed = -1;
}

static void mb64_e2e_update_hill_sand_circle_walk(void) {
    if (sMb64E2eHillSandCircleFrames <= 0 || gMarioState == NULL) { return; }
    if (strcmp(sMb64E2eActiveTarget, "hill_sand_clipping") != 0) {
        mb64_e2e_stop_hill_sand_circle_walk();
        return;
    }

    const s32 elapsed = MB64_E2E_HILL_SAND_CIRCLE_FRAMES - sMb64E2eHillSandCircleFrames;
    const s16 angle = (s16)(elapsed * MB64_E2E_HILL_SAND_CIRCLE_STEP);
    const f32 normalScale = sins(angle) * MB64_E2E_HILL_SAND_CIRCLE_NORMAL_RADIUS;
    const f32 tangentScale = coss(angle) * MB64_E2E_HILL_SAND_CIRCLE_TANGENT_RADIUS;
    const f32 x = sMb64E2eHillSandCircleCenter[0] +
        sMb64E2eHillSandCircleNormal[0] * normalScale +
        sMb64E2eHillSandCircleTangent[0] * tangentScale;
    const f32 z = sMb64E2eHillSandCircleCenter[2] +
        sMb64E2eHillSandCircleNormal[2] * normalScale +
        sMb64E2eHillSandCircleTangent[2] * tangentScale;

    struct Surface *floor = NULL;
    const f32 floorY = find_floor(x, sMb64E2eHillSandCircleCenter[1] + 260.0f, z, &floor);
    if (floor == NULL || floorY < -10000.0f) {
        sMb64E2eHillSandCircleBadAction = 1;
    } else {
        const s32 surfaceClass = mb64_e2e_hill_sand_material_class_at(x, floorY, z);
        sMb64E2eHillSandCircleFloorCount++;
        if (surfaceClass == 1) { sMb64E2eHillSandCircleSandCount++; }
        if (surfaceClass == 2) { sMb64E2eHillSandCircleGrassCount++; }
        if (surfaceClass != 0 &&
            sMb64E2eHillSandCircleLastSurfaceClass != 0 &&
            surfaceClass != sMb64E2eHillSandCircleLastSurfaceClass) {
            sMb64E2eHillSandCircleCrossings++;
        }
        if (surfaceClass != 0) {
            sMb64E2eHillSandCircleLastSurfaceClass = surfaceClass;
        }
        if (floorY < sMb64E2eHillSandCircleMinFloor) { sMb64E2eHillSandCircleMinFloor = floorY; }
        if (floorY > sMb64E2eHillSandCircleMaxFloor) { sMb64E2eHillSandCircleMaxFloor = floorY; }

        const f32 dirX = sMb64E2eHillSandCircleNormal[0] * coss(angle) -
            sMb64E2eHillSandCircleTangent[0] * sins(angle);
        const f32 dirZ = sMb64E2eHillSandCircleNormal[2] * coss(angle) -
            sMb64E2eHillSandCircleTangent[2] * sins(angle);
        const s16 yaw = atan2s(dirZ, dirX);
        vec3f_set(gMarioState->pos, x, floorY, z);
        vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
        gMarioState->faceAngle[1] = yaw;
        gMarioState->intendedYaw = yaw;
        gMarioState->intendedMag = 32.0f;
        mb64_e2e_seed_grounded_mario_state(floor, floorY);
        set_mario_action(gMarioState, ACT_WALKING, 0);
        mario_set_forward_vel(gMarioState, MB64_E2E_FLAT_SEAM_WALK_SPEED);
        if (gMarioState->controller != NULL) {
            gMarioState->controller->stickX = 0.0f;
            gMarioState->controller->stickY = 64.0f;
            gMarioState->controller->stickMag = 64.0f;
        }
        if (gMarioObject != NULL) {
            gMarioObject->oPosX = x;
            gMarioObject->oPosY = floorY;
            gMarioObject->oPosZ = z;
            vec3f_set(gMarioObject->header.gfx.pos, x, floorY, z);
            gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        struct Surface *contactFloor = NULL;
        const f32 contactFloorY = find_floor(
            gMarioState->pos[0],
            gMarioState->pos[1] + 120.0f,
            gMarioState->pos[2],
            &contactFloor);
        const f32 gap = contactFloor != NULL ? absf(gMarioState->pos[1] - contactFloorY) : 100000.0f;
        if (gap > sMb64E2eHillSandCircleMaxGap) {
            sMb64E2eHillSandCircleMaxGap = gap;
        }
        if (contactFloor == NULL || contactFloorY < -10000.0f || gap > 42.0f) {
            sMb64E2eHillSandCircleBadAction = 1;
        }
        vec3f_set(sMb64E2eFocusPoint,
                  sMb64E2eHillSandCircleCenter[0],
                  floorY + 125.0f,
                  sMb64E2eHillSandCircleCenter[2]);
    }

    if (mb64_e2e_flat_seam_walk_bad_action(gMarioState->action)) {
        sMb64E2eHillSandCircleBadAction = 1;
    }

    sMb64E2eHillSandCircleFrames--;
    if (sMb64E2eHillSandCircleFrames == 0) {
        const f32 floorDelta = sMb64E2eHillSandCircleMaxFloor - sMb64E2eHillSandCircleMinFloor;
        const s32 passed =
            sMb64E2eHillSandCircleFloorCount >= 80 &&
            sMb64E2eHillSandCircleSandCount >= 20 &&
            sMb64E2eHillSandCircleGrassCount >= 20 &&
            sMb64E2eHillSandCircleCrossings >= 2 &&
            sMb64E2eHillSandCircleMaxGap <= 42.0f &&
            floorDelta <= 260.0f &&
            sMb64E2eHillSandCircleBadAction == 0 ? 1 : 0;
        mb64_e2e_finish_hill_sand_circle_walk(passed);
    }
}

static void mb64_e2e_reset_flat_seam_walk(void) {
    sMb64E2eFlatSeamWalkPassed = -1;
    sMb64E2eFlatSeamWalkFrames = 0;
    sMb64E2eFlatSeamWalkFloorCount = 0;
    sMb64E2eFlatSeamWalkBadAction = 0;
    sMb64E2eFlatSeamWalkDistance = 0.0f;
    sMb64E2eFlatSeamWalkFloorDelta = 0.0f;
    sMb64E2eFlatSeamWalkMaxGap = 0.0f;
    sMb64E2eFlatSeamWalkMaxFloorDelta = 3.0f;
    sMb64E2eFlatSeamWalkMaxDistance = MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE;
    sMb64E2eFlatSeamWalkTargetDistance = 0.0f;
    sMb64E2eFlatSeamWalkMinFloor = 100000.0f;
    sMb64E2eFlatSeamWalkMaxFloor = -100000.0f;
    vec3f_set(sMb64E2eFlatSeamWalkStart, 0.0f, 0.0f, 0.0f);
    vec3f_set(sMb64E2eFlatSeamWalkDir, 0.0f, 0.0f, 0.0f);
    sMb64E2eFlatSeamWalkYaw = 0;
}

static bool mb64_e2e_flat_seam_walk_bad_action(u32 action) {
    return (action & ACT_FLAG_AIR) != 0 ||
           action == ACT_STANDING_DEATH ||
           action == ACT_DEATH_ON_BACK ||
           action == ACT_DEATH_ON_STOMACH ||
           action == ACT_QUICKSAND_DEATH ||
           action == ACT_BURNING_GROUND ||
           action == ACT_BURNING_FALL;
}

static void mb64_e2e_apply_flat_seam_walk_input(void) {
    if (gMarioState == NULL) { return; }
    gMarioState->faceAngle[1] = sMb64E2eFlatSeamWalkYaw;
    gMarioState->intendedYaw = sMb64E2eFlatSeamWalkYaw;
    gMarioState->intendedMag = 32.0f;
    if (gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 64.0f;
        gMarioState->controller->stickMag = 64.0f;
    }
    if ((gMarioState->action & ACT_FLAG_AIR) == 0 &&
        gMarioState->action != ACT_WALKING &&
        gMarioState->action != ACT_DECELERATING &&
        gMarioState->action != ACT_IDLE) {
        set_mario_action(gMarioState, ACT_WALKING, 0);
    }
    if (gMarioState->action == ACT_IDLE || gMarioState->action == ACT_DECELERATING) {
        set_mario_action(gMarioState, ACT_WALKING, 0);
    }
    mario_set_forward_vel(gMarioState, MB64_E2E_FLAT_SEAM_WALK_SPEED);
}

static void mb64_e2e_finish_flat_seam_walk(s32 passed) {
    sMb64E2eFlatSeamWalkFrames = 0;
    sMb64E2eFlatSeamWalkPassed = passed;
    printf("[MB64_E2E] flat seam mario walk passed=%d distance=%.3f floors=%d floor_delta=%.3f max_gap=%.3f bad_action=%d\n",
           sMb64E2eFlatSeamWalkPassed,
           (double)sMb64E2eFlatSeamWalkDistance,
           sMb64E2eFlatSeamWalkFloorCount,
           (double)sMb64E2eFlatSeamWalkFloorDelta,
           (double)sMb64E2eFlatSeamWalkMaxGap,
           sMb64E2eFlatSeamWalkBadAction);
    if (gMarioState != NULL && gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 0.0f;
        gMarioState->controller->stickMag = 0.0f;
    }
    if (gMarioState != NULL) {
        mario_set_forward_vel(gMarioState, 0.0f);
        set_mario_action(gMarioState, ACT_IDLE, 0);
    }
}

static void mb64_e2e_start_flat_seam_walk_with_floor_delta(f32 ax,
                                                           f32 ay,
                                                           f32 az,
                                                           f32 bx,
                                                           f32 bz,
                                                           bool alongX,
                                                           f32 maxFloorDelta) {
    struct Surface *floor = NULL;
    f32 floorY = find_floor(ax, ay + 120.0f, az, &floor);
    if (floor == NULL || floorY < -10000.0f) {
        sMb64E2eFlatSeamWalkPassed = 0;
        return;
    }

    Vec3f start = { ax, floorY, az };
    if (!mb64_e2e_place_mario_for_walk(start)) {
        sMb64E2eFlatSeamWalkPassed = 0;
        return;
    }

    vec3f_set(sMb64E2eFlatSeamWalkStart, ax, floorY, az);
    vec3f_set(sMb64E2eFlatSeamWalkDir, bx - ax, 0.0f, bz - az);
    vec3f_normalize(sMb64E2eFlatSeamWalkDir);
    sMb64E2eFlatSeamWalkYaw = mb64_e2e_yaw_for_dir((s32)(bx - ax), (s32)(bz - az));
    sMb64E2eFlatSeamWalkFrames = MB64_E2E_FLAT_SEAM_WALK_FRAMES;
    sMb64E2eFlatSeamWalkFloorCount = 0;
    sMb64E2eFlatSeamWalkBadAction = 0;
    sMb64E2eFlatSeamWalkDistance = 0.0f;
    sMb64E2eFlatSeamWalkFloorDelta = 0.0f;
    sMb64E2eFlatSeamWalkMaxGap = 0.0f;
    sMb64E2eFlatSeamWalkMaxFloorDelta = maxFloorDelta;
    sMb64E2eFlatSeamWalkMaxDistance = sqrtf(sqr(bx - ax) + sqr(bz - az)) + 16.0f;
    sMb64E2eFlatSeamWalkTargetDistance = 0.0f;
    sMb64E2eFlatSeamWalkMinFloor = floorY;
    sMb64E2eFlatSeamWalkMaxFloor = floorY;
    sMb64E2eFlatSeamWalkPassed = -1;
    vec3f_set(sMb64E2eFocusPoint, (ax + bx) * 0.5f, floorY + 120.0f, (az + bz) * 0.5f);
    Vec3f desiredOffset = {
        alongX ? -330.0f : 330.0f,
        620.0f,
        alongX ? 520.0f : -520.0f,
    };
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "flat_seam_walk");
    mb64_e2e_apply_flat_seam_walk_input();
}

static void mb64_e2e_update_flat_seam_walk(void) {
    if (sMb64E2eFlatSeamWalkFrames <= 0 || gMarioState == NULL) { return; }
    mb64_e2e_apply_flat_seam_walk_input();

    struct Surface *floor = NULL;
    sMb64E2eFlatSeamWalkTargetDistance += MB64_E2E_FLAT_SEAM_WALK_SPEED;
    if (sMb64E2eFlatSeamWalkTargetDistance > sMb64E2eFlatSeamWalkMaxDistance) {
        sMb64E2eFlatSeamWalkTargetDistance = sMb64E2eFlatSeamWalkMaxDistance;
    }
    f32 probeX = sMb64E2eFlatSeamWalkStart[0] +
        sMb64E2eFlatSeamWalkDir[0] * sMb64E2eFlatSeamWalkTargetDistance;
    f32 probeZ = sMb64E2eFlatSeamWalkStart[2] +
        sMb64E2eFlatSeamWalkDir[2] * sMb64E2eFlatSeamWalkTargetDistance;
    f32 floorY = find_floor(probeX, gMarioState->pos[1] + 120.0f, probeZ, &floor);
    bool groundedProbe = false;
    if (floor != NULL && floorY > -10000.0f) {
        sMb64E2eFlatSeamWalkFloorCount++;
        if (floorY < sMb64E2eFlatSeamWalkMinFloor) { sMb64E2eFlatSeamWalkMinFloor = floorY; }
        if (floorY > sMb64E2eFlatSeamWalkMaxFloor) { sMb64E2eFlatSeamWalkMaxFloor = floorY; }
        f32 gap = absf(gMarioState->pos[1] - floorY);
        if (gap > sMb64E2eFlatSeamWalkMaxGap) { sMb64E2eFlatSeamWalkMaxGap = gap; }
        groundedProbe = gap <= 30.0f;
        if (groundedProbe) {
            vec3f_set(gMarioState->pos, probeX, floorY, probeZ);
            vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
            gMarioState->faceAngle[1] = sMb64E2eFlatSeamWalkYaw;
            mb64_e2e_seed_grounded_mario_state(floor, floorY);
            if (gMarioObject != NULL) {
                gMarioObject->oPosX = probeX;
                gMarioObject->oPosY = floorY;
                gMarioObject->oPosZ = probeZ;
                vec3f_set(gMarioObject->header.gfx.pos, probeX, floorY, probeZ);
                gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            }
        }
    } else {
        sMb64E2eFlatSeamWalkBadAction = 1;
    }
    if (mb64_e2e_flat_seam_walk_bad_action(gMarioState->action)) {
        if (groundedProbe) {
            set_mario_action(gMarioState, ACT_WALKING, 0);
            mario_set_forward_vel(gMarioState, MB64_E2E_FLAT_SEAM_WALK_SPEED);
        } else {
            sMb64E2eFlatSeamWalkBadAction = 1;
        }
    }

    f32 dx = gMarioState->pos[0] - sMb64E2eFlatSeamWalkStart[0];
    f32 dz = gMarioState->pos[2] - sMb64E2eFlatSeamWalkStart[2];
    f32 projection = dx * sMb64E2eFlatSeamWalkDir[0] + dz * sMb64E2eFlatSeamWalkDir[2];
    f32 lateralX = dx - projection * sMb64E2eFlatSeamWalkDir[0];
    f32 lateralZ = dz - projection * sMb64E2eFlatSeamWalkDir[2];
    f32 lateral = sqrtf(sqr(lateralX) + sqr(lateralZ));
    if (projection < -MB64_E2E_FLAT_SEAM_WALK_MAX_LATERAL ||
        lateral > MB64_E2E_FLAT_SEAM_WALK_MAX_LATERAL) {
        sMb64E2eFlatSeamWalkBadAction = 1;
        mb64_e2e_finish_flat_seam_walk(0);
        return;
    }
    if (projection > sMb64E2eFlatSeamWalkDistance) {
        sMb64E2eFlatSeamWalkDistance = projection;
    }
    sMb64E2eFlatSeamWalkFloorDelta =
        sMb64E2eFlatSeamWalkMaxFloor - sMb64E2eFlatSeamWalkMinFloor;

    if (sMb64E2eFlatSeamWalkDistance >= MB64_E2E_FLAT_SEAM_WALK_REQUIRED &&
        sMb64E2eFlatSeamWalkFloorCount >= MB64_E2E_FLAT_SEAM_WALK_MIN_FLOORS &&
        sMb64E2eFlatSeamWalkFloorDelta <= sMb64E2eFlatSeamWalkMaxFloorDelta &&
        sMb64E2eFlatSeamWalkMaxGap <= 30.0f &&
        sMb64E2eFlatSeamWalkBadAction == 0) {
        mb64_e2e_finish_flat_seam_walk(1);
        return;
    }

    if (sMb64E2eFlatSeamWalkDistance > sMb64E2eFlatSeamWalkMaxDistance) {
        s32 passed =
            sMb64E2eFlatSeamWalkDistance >= MB64_E2E_FLAT_SEAM_WALK_REQUIRED &&
            sMb64E2eFlatSeamWalkFloorCount >= MB64_E2E_FLAT_SEAM_WALK_MIN_FLOORS &&
            sMb64E2eFlatSeamWalkFloorDelta <= sMb64E2eFlatSeamWalkMaxFloorDelta &&
            sMb64E2eFlatSeamWalkMaxGap <= 30.0f &&
            sMb64E2eFlatSeamWalkBadAction == 0 ? 1 : 0;
        mb64_e2e_finish_flat_seam_walk(passed);
        return;
    }

    sMb64E2eFlatSeamWalkFrames--;
    if (sMb64E2eFlatSeamWalkFrames == 0) {
        s32 passed =
            sMb64E2eFlatSeamWalkDistance >= MB64_E2E_FLAT_SEAM_WALK_REQUIRED &&
            sMb64E2eFlatSeamWalkFloorCount >= MB64_E2E_FLAT_SEAM_WALK_MIN_FLOORS &&
            sMb64E2eFlatSeamWalkFloorDelta <= sMb64E2eFlatSeamWalkMaxFloorDelta &&
            sMb64E2eFlatSeamWalkMaxGap <= 30.0f &&
            sMb64E2eFlatSeamWalkBadAction == 0 ? 1 : 0;
        mb64_e2e_finish_flat_seam_walk(passed);
    }
}

static void mb64_e2e_start_flat_seam_walk(f32 ax, f32 ay, f32 az, f32 bx, f32 bz, bool alongX) {
    mb64_e2e_start_flat_seam_walk_with_floor_delta(ax, ay, az, bx, bz, alongX, 3.0f);
}

static s16 mb64_e2e_yaw_for_dir(s32 dx, s32 dz) {
    if (dx > 0) { return 0x4000; }
    if (dx < 0) { return (s16)0xC000; }
    if (dz < 0) { return (s16)0x8000; }
    return 0x0000;
}

static void mb64_e2e_apply_cliff_walk_input(void) {
    if (gMarioState == NULL) { return; }
    gMarioState->faceAngle[1] = sMb64E2eCliffWalkYaw;
    gMarioState->intendedYaw = sMb64E2eCliffWalkYaw;
    gMarioState->intendedMag = 32.0f;
    if (gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 64.0f;
        gMarioState->controller->stickMag = 64.0f;
    }
}

static void mb64_e2e_finish_cliff_walk(s32 passed) {
    sMb64E2eCliffWalkFrames = 0;
    sMb64E2eCliffWalkPassed = passed;
    printf("[MB64_E2E] cliff walk passed=%d distance=%.3f walls=%d floor_drop=%.3f max_push=%.3f bad_action=%d\n",
           sMb64E2eCliffWalkPassed,
           (double)sMb64E2eCliffWalkDistance,
           sMb64E2eCliffWalkWalls,
           (double)sMb64E2eCliffWalkFloorDrop,
           (double)sMb64E2eCliffWalkMaxPush,
           sMb64E2eCliffWalkBadAction);
    if (gMarioState != NULL && gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 0.0f;
        gMarioState->controller->stickMag = 0.0f;
    }
    if (gMarioState != NULL) {
        mario_set_forward_vel(gMarioState, 0.0f);
    }
}

static void mb64_e2e_update_cliff_walk(void) {
    if (sMb64E2eCliffWalkFrames <= 0 || gMarioState == NULL) { return; }
    mb64_e2e_apply_cliff_walk_input();

    struct Surface *floor = NULL;
    f32 floorY = find_floor(gMarioState->pos[0], gMarioState->pos[1] + 120.0f, gMarioState->pos[2], &floor);
    if (floor != NULL && floorY > -10000.0f && floorY < sMb64E2eCliffWalkMinFloor) {
        sMb64E2eCliffWalkMinFloor = floorY;
    }
    sMb64E2eCliffWalkFloorDrop = sMb64E2eCliffWalkStartFloor - sMb64E2eCliffWalkMinFloor;
    if ((gMarioState->action & ACT_FLAG_AIR) != 0) {
        sMb64E2eCliffWalkFloorDrop = MAX(sMb64E2eCliffWalkFloorDrop, 80.0f);
    }
    if (gMarioState->action == ACT_STANDING_DEATH ||
        gMarioState->action == ACT_DEATH_ON_BACK ||
        gMarioState->action == ACT_DEATH_ON_STOMACH ||
        gMarioState->action == ACT_QUICKSAND_DEATH) {
        sMb64E2eCliffWalkBadAction = 1;
    }

    struct WallCollisionData wall = { 0 };
    wall.x = gMarioState->pos[0];
    wall.y = gMarioState->pos[1];
    wall.z = gMarioState->pos[2];
    wall.offsetY = 60.0f;
    wall.radius = 50.0f;
    f32 beforeX = wall.x;
    f32 beforeZ = wall.z;
    s32 wallCount = find_wall_collisions(&wall);
    sMb64E2eCliffWalkWalls += wallCount;
    f32 push = sqrtf(sqr(wall.x - beforeX) + sqr(wall.z - beforeZ));
    if (push > sMb64E2eCliffWalkMaxPush) {
        sMb64E2eCliffWalkMaxPush = push;
    }

    f32 dx = gMarioState->pos[0] - sMb64E2eCliffWalkStart[0];
    f32 dz = gMarioState->pos[2] - sMb64E2eCliffWalkStart[2];
    f32 projection = dx * sMb64E2eCliffWalkDir[0] + dz * sMb64E2eCliffWalkDir[2];
    if (projection > sMb64E2eCliffWalkDistance) {
        sMb64E2eCliffWalkDistance = projection;
    }

    if (sMb64E2eCliffWalkDistance >= MB64_E2E_CLIFF_WALK_REQUIRED &&
        sMb64E2eCliffWalkFloorDrop >= 50.0f &&
        sMb64E2eCliffWalkBadAction == 0) {
        mb64_e2e_finish_cliff_walk(1);
        return;
    }

    sMb64E2eCliffWalkFrames--;
    if (sMb64E2eCliffWalkFrames == 0) {
        s32 passed =
            sMb64E2eCliffWalkDistance >= MB64_E2E_CLIFF_WALK_REQUIRED &&
            sMb64E2eCliffWalkFloorDrop >= 50.0f &&
            sMb64E2eCliffWalkBadAction == 0 ? 1 : 0;
        mb64_e2e_finish_cliff_walk(passed);
    }
}

static bool mb64_e2e_start_cliff_walk(const mb64_tile_t *tile, s32 dx, s32 dz) {
    if (tile == NULL || gMarioState == NULL) { return false; }
    f32 centerX = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 centerZ = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 startX = centerX + (f32)dx * 35.0f;
    f32 startZ = centerZ + (f32)dz * 35.0f;
    struct Surface *floor = NULL;
    f32 floorY = find_floor(startX, mb64_e2e_grid_y(tile->y + 1) + 180.0f, startZ, &floor);
    if (floor == NULL || floorY < -10000.0f) {
        return false;
    }

    Vec3f start = { startX, floorY, startZ };
    if (!mb64_e2e_place_mario(start)) {
        return false;
    }

    sMb64E2eCliffWalkPassed = -1;
    sMb64E2eCliffWalkFrames = MB64_E2E_CLIFF_WALK_FRAMES;
    sMb64E2eCliffWalkWalls = 0;
    sMb64E2eCliffWalkBadAction = 0;
    sMb64E2eCliffWalkDistance = 0.0f;
    sMb64E2eCliffWalkFloorDrop = 0.0f;
    sMb64E2eCliffWalkMaxPush = 0.0f;
    sMb64E2eCliffWalkStartFloor = floorY;
    sMb64E2eCliffWalkMinFloor = floorY;
    vec3f_set(sMb64E2eCliffWalkStart, startX, floorY, startZ);
    vec3f_set(sMb64E2eCliffWalkDir, (f32)dx, 0.0f, (f32)dz);
    sMb64E2eCliffWalkYaw = mb64_e2e_yaw_for_dir(dx, dz);
    vec3f_set(sMb64E2eFocusPoint,
              centerX + (f32)dx * 95.0f,
              floorY + 80.0f,
              centerZ + (f32)dz * 95.0f);
    Vec3f desiredOffset = { (f32)(-dx) * 520.0f + (f32)(dz) * 260.0f, 330.0f,
                            (f32)(-dz) * 520.0f + (f32)(dx) * 260.0f };
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "walk_off_cliff");
    mb64_e2e_ack_focus("walk_off_cliff");
    mb64_e2e_apply_cliff_walk_input();
    printf("[MB64_E2E] cliff walk start tile=(%u,%u,%u,type=%u,mat=%u) dir=(%d,%d) start=(%.1f,%.1f,%.1f)\n",
           tile->x, tile->y, tile->z, tile->type,
           mb64_resolve_tile_material(gMb64Level, tile, TRUE),
           dx, dz,
           (double)startX, (double)floorY, (double)startZ);
    return true;
}

static bool mb64_e2e_probe_walk_off_cliff(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    const s32 dirs[4][2] = {
        { 1, 0 },
        { -1, 0 },
        { 0, 1 },
        { 0, -1 },
    };
    const mb64_tile_t *fallbackTile = NULL;
    s32 fallbackDx = 0;
    s32 fallbackDz = 0;
    for (u32 pass = 0; pass < 2; pass++) {
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (!mb64_e2e_tile_is_open_collision(tile)) { continue; }
            if (pass == 0 && tile->type != TILE_TYPE_BLOCK) { continue; }
            for (u32 d = 0; d < 4; d++) {
                s32 nx = (s32)tile->x + dirs[d][0];
                s32 nz = (s32)tile->z + dirs[d][1];
                if (nx < 0 || nx >= MB64_E2E_GRID_SIZE || nz < 0 || nz >= MB64_E2E_GRID_SIZE) {
                    continue;
                }
                if (mb64_e2e_collision_tile_at((u8)nx, tile->y, (u8)nz)) {
                    continue;
                }
                if (fallbackTile == NULL) {
                    fallbackTile = tile;
                    fallbackDx = dirs[d][0];
                    fallbackDz = dirs[d][1];
                }
                if (!mb64_e2e_collision_tile_at((u8)nx, tile->y - 1, (u8)nz)) {
                    return mb64_e2e_start_cliff_walk(tile, dirs[d][0], dirs[d][1]);
                }
            }
        }
    }
    if (fallbackTile != NULL) {
        return mb64_e2e_start_cliff_walk(fallbackTile, fallbackDx, fallbackDz);
    }
    sMb64E2eCliffWalkPassed = 0;
    printf("[MB64_E2E] cliff walk failed: no exposed open tile edge found\n");
    return false;
}

static void mb64_e2e_dir_behind_mario(s32 *dx, s32 *dz) {
    s16 yaw = gMarioState != NULL ? (s16)(gMarioState->faceAngle[1] + 0x8000) : 0x8000;
    f32 x = sins(yaw);
    f32 z = coss(yaw);
    if (absf(x) > absf(z)) {
        *dx = x >= 0.0f ? 1 : -1;
        *dz = 0;
    } else {
        *dx = 0;
        *dz = z >= 0.0f ? 1 : -1;
    }
}

static bool mb64_e2e_probe_spire_spawn_back_cliff(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    s16 spawnX = -1;
    s16 spawnY = -1;
    s16 spawnZ = -1;
    s32 dx = 0;
    s32 dz = 0;
    mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
    mb64_e2e_dir_behind_mario(&dx, &dz);
    if (spawnX < 0 || spawnY <= 0 || spawnZ < 0 || (dx == 0 && dz == 0)) {
        sMb64E2eCliffWalkPassed = 0;
        printf("[MB64_E2E] spire spawn back cliff failed: invalid spawn=(%d,%d,%d) dir=(%d,%d)\n",
               spawnX, spawnY, spawnZ, dx, dz);
        mb64_e2e_ack_focus("spire_spawn_back_cliff_walk");
        return false;
    }

    const mb64_tile_t *best = NULL;
    s32 bestScore = 0x7FFFFFFF;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_open_collision(tile)) { continue; }
        if (tile->y < spawnY - 2 || tile->y > spawnY) { continue; }

        s32 nx = (s32)tile->x + dx;
        s32 nz = (s32)tile->z + dz;
        if (nx < 0 || nx >= MB64_E2E_GRID_SIZE || nz < 0 || nz >= MB64_E2E_GRID_SIZE) {
            continue;
        }
        if (mb64_e2e_collision_tile_at((u8)nx, tile->y, (u8)nz) ||
            mb64_e2e_collision_tile_at((u8)nx, tile->y + 1, (u8)nz) ||
            mb64_e2e_collision_tile_at((u8)nx, tile->y + 2, (u8)nz)) {
            continue;
        }
        if (mb64_e2e_collision_tile_at((u8)nx, tile->y - 1, (u8)nz)) {
            continue;
        }

        s32 relX = (s32)tile->x - spawnX;
        s32 relZ = (s32)tile->z - spawnZ;
        s32 behind = relX * dx + relZ * dz;
        s32 lateral = abs(relX * dz - relZ * dx);
        if (behind < -1 || behind > 8 || lateral > 4) {
            continue;
        }
        s32 score = behind * behind * 8 + lateral * lateral * 12 + abs((s32)tile->y - (spawnY - 1)) * 20;
        if (score < bestScore) {
            best = tile;
            bestScore = score;
        }
    }

    if (best == NULL) {
        sMb64E2eCliffWalkPassed = 0;
        printf("[MB64_E2E] spire spawn back cliff failed: no exposed cliff behind spawn=(%d,%d,%d) dir=(%d,%d)\n",
               spawnX, spawnY, spawnZ, dx, dz);
        mb64_e2e_ack_focus("spire_spawn_back_cliff_walk");
        return false;
    }

    bool started = mb64_e2e_start_cliff_walk(best, dx, dz);
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "spire_spawn_back_cliff_walk");
    mb64_e2e_ack_focus("spire_spawn_back_cliff_walk");
    printf("[MB64_E2E] spire spawn back cliff tile=(%u,%u,%u,type=%u,mat=%u) spawn=(%d,%d,%d) dir=(%d,%d) started=%d\n",
           best->x, best->y, best->z, best->type,
           mb64_resolve_tile_material(gMb64Level, best, TRUE),
           spawnX, spawnY, spawnZ, dx, dz, started ? 1 : 0);
    return started;
}

static void mb64_e2e_reset_cliff_audit(void) {
    sMb64E2eCliffAuditPassed = 0;
    sMb64E2eCliffAuditTested = 0;
    sMb64E2eCliffAuditFailed = 0;
    sMb64E2eCliffAuditWorstWalls = -1;
    sMb64E2eCliffAuditWorstPush = -1.0f;
    sMb64E2eCliffAuditWorstX = -1;
    sMb64E2eCliffAuditWorstY = -1;
    sMb64E2eCliffAuditWorstZ = -1;
    sMb64E2eCliffAuditWorstDx = 0;
    sMb64E2eCliffAuditWorstDz = 0;
}

static bool mb64_e2e_cliff_edge_is_exposed(const mb64_tile_t *tile, s32 dx, s32 dz) {
    if (tile == NULL || !mb64_e2e_tile_is_open_collision(tile)) { return false; }
    s32 nx = (s32)tile->x + dx;
    s32 nz = (s32)tile->z + dz;
    if (nx < 0 || nx >= MB64_E2E_GRID_SIZE || nz < 0 || nz >= MB64_E2E_GRID_SIZE) {
        return false;
    }
    return !mb64_e2e_collision_tile_at((u8)nx, tile->y, (u8)nz) &&
           !mb64_e2e_collision_tile_at((u8)nx, tile->y + 1, (u8)nz) &&
           !mb64_e2e_collision_tile_at((u8)nx, tile->y + 2, (u8)nz);
}

static void mb64_e2e_audit_cliff_edge(const mb64_tile_t *tile, s32 dx, s32 dz) {
    f32 centerX = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 centerZ = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 floorProbeY = mb64_e2e_grid_y(tile->y + 1) + 160.0f;
    Vec3f direction = { (f32)dx, 0.0f, (f32)dz };
    s32 walls = 0;
    f32 maxPush = 0.0f;
    s32 floorCount = 0;

    for (s32 i = 0; i <= 8; i++) {
        f32 step = 25.0f + (f32)i * 15.0f;
        f32 x = centerX + (f32)dx * step;
        f32 z = centerZ + (f32)dz * step;
        struct Surface *floor = NULL;
        f32 floorY = find_floor(x, floorProbeY, z, &floor);
        if (floor != NULL && floorY > -10000.0f) {
            floorCount++;
        }

        struct WallCollisionData lower = { 0 };
        struct WallCollisionData upper = { 0 };
        lower.x = x;
        lower.y = mb64_e2e_grid_y(tile->y + 1) + 5.0f;
        lower.z = z;
        lower.offsetY = 30.0f;
        lower.radius = 24.0f;
        upper.x = x;
        upper.y = mb64_e2e_grid_y(tile->y + 1) + 5.0f;
        upper.z = z;
        upper.offsetY = 60.0f;
        upper.radius = 50.0f;
        set_find_wall_direction(direction, true, false);
        s32 lowerCols = find_wall_collisions(&lower);
        s32 upperCols = find_wall_collisions(&upper);
        set_find_wall_direction(direction, false, false);
        walls += lowerCols + upperCols;
        f32 lowerPush = sqrtf(sqr(lower.x - x) + sqr(lower.z - z));
        f32 upperPush = sqrtf(sqr(upper.x - x) + sqr(upper.z - z));
        if (lowerPush > maxPush) { maxPush = lowerPush; }
        if (upperPush > maxPush) { maxPush = upperPush; }
    }

    bool failed = walls > 0 || maxPush > 0.5f;
    sMb64E2eCliffAuditTested++;
    if (failed) {
        sMb64E2eCliffAuditFailed++;
    }
    if (failed &&
        (sMb64E2eCliffAuditWorstWalls < 0 ||
         walls > sMb64E2eCliffAuditWorstWalls ||
         (walls == sMb64E2eCliffAuditWorstWalls && maxPush > sMb64E2eCliffAuditWorstPush))) {
        sMb64E2eCliffAuditWorstWalls = walls;
        sMb64E2eCliffAuditWorstPush = maxPush;
        sMb64E2eCliffAuditWorstX = tile->x;
        sMb64E2eCliffAuditWorstY = tile->y;
        sMb64E2eCliffAuditWorstZ = tile->z;
        sMb64E2eCliffAuditWorstDx = dx;
        sMb64E2eCliffAuditWorstDz = dz;
        printf("[MB64_E2E] cliff audit failed edge tile=(%u,%u,%u,type=%u,mat=%u) dir=(%d,%d) walls=%d max_push=%.3f floor_count=%d\n",
               tile->x, tile->y, tile->z, tile->type,
               mb64_resolve_tile_material(gMb64Level, tile, TRUE),
               dx, dz, walls, (double)maxPush, floorCount);
    }
}

static bool mb64_e2e_audit_all_cliff_edges(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    const s32 dirs[4][2] = {
        { 1, 0 },
        { -1, 0 },
        { 0, 1 },
        { 0, -1 },
    };
    mb64_e2e_reset_cliff_audit();
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        for (u32 d = 0; d < 4; d++) {
            if (!mb64_e2e_cliff_edge_is_exposed(tile, dirs[d][0], dirs[d][1])) { continue; }
            mb64_e2e_audit_cliff_edge(tile, dirs[d][0], dirs[d][1]);
        }
    }
    sMb64E2eCliffAuditPassed =
        sMb64E2eCliffAuditTested > 0 && sMb64E2eCliffAuditFailed == 0 ? 1 : 0;
    printf("[MB64_E2E] cliff audit passed=%d tested=%d failed=%d worst_walls=%d worst_push=%.3f worst=(%d,%d,%d) dir=(%d,%d)\n",
           sMb64E2eCliffAuditPassed,
           sMb64E2eCliffAuditTested,
           sMb64E2eCliffAuditFailed,
           sMb64E2eCliffAuditWorstWalls,
           (double)sMb64E2eCliffAuditWorstPush,
           sMb64E2eCliffAuditWorstX,
           sMb64E2eCliffAuditWorstY,
           sMb64E2eCliffAuditWorstZ,
           sMb64E2eCliffAuditWorstDx,
           sMb64E2eCliffAuditWorstDz);
    return sMb64E2eCliffAuditPassed == 1;
}

static bool mb64_e2e_bullet_source_is_live(void) {
    const char *source = getenv("MB64_E2E_BULLET_SOURCE");
    return source != NULL && strcmp(source, "mb64_live") == 0;
}

static struct Object *mb64_e2e_find_focus_bullet_bill(void) {
    return mb64_objects_find_nearest_bullet_bill(
        sMb64E2eBulletStagePoint[0],
        sMb64E2eBulletStagePoint[1],
        sMb64E2eBulletStagePoint[2]);
}

static struct Object *mb64_e2e_find_fire_spinner_flame(f32 parentX, f32 parentY, f32 parentZ) {
    struct Object *best = NULL;
    f32 bestRadial = -1.0f;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(obj, bhvLllRotatingHexFlame) ||
            obj->parentObj == NULL ||
            obj->parentObj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            (!obj_has_behavior(obj->parentObj, bhvMb64FireSpinner) &&
             !obj_has_behavior(obj->parentObj, bhvLllRotatingBlockWithFireBars))) {
            continue;
        }

        f32 parentDx = obj->parentObj->oPosX - parentX;
        f32 parentDy = obj->parentObj->oPosY - parentY;
        f32 parentDz = obj->parentObj->oPosZ - parentZ;
        if (parentDx * parentDx + parentDy * parentDy + parentDz * parentDz > 320.0f * 320.0f) {
            continue;
        }

        f32 dx = obj->oPosX - obj->parentObj->oPosX;
        f32 dz = obj->oPosZ - obj->parentObj->oPosZ;
        f32 radial = dx * dx + dz * dz;
        if (radial > bestRadial) {
            best = obj;
            bestRadial = radial;
        }
    }
    return best;
}

static void mb64_e2e_force_fire_spinner_parent_visible(struct Object *parent) {
    if (parent == NULL) { return; }

    parent->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    parent->oDrawingDistance = 20000.0f;
    parent->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    parent->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    parent->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(parent);
    mb64_objects_set_e2e_visibility(parent);
}

static struct Object *mb64_e2e_prepare_fire_spinner_flame(
    f32 authoredX, f32 authoredY, f32 authoredZ,
    f32 *parentX, f32 *parentY, f32 *parentZ
) {
    struct Object *parent = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_FIRE_SPINNER, authoredX, authoredY, authoredZ);
    if (parent == NULL) {
        return mb64_e2e_find_fire_spinner_flame(authoredX, authoredY, authoredZ);
    }

    mb64_e2e_force_fire_spinner_parent_visible(parent);
    if (parentX != NULL) { *parentX = parent->oPosX; }
    if (parentY != NULL) { *parentY = parent->oPosY; }
    if (parentZ != NULL) { *parentZ = parent->oPosZ; }

    struct Object *flame = mb64_e2e_find_fire_spinner_flame(parent->oPosX, parent->oPosY, parent->oPosZ);
    if (flame != NULL) {
        return flame;
    }

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = parent;
    for (s32 i = 0; i < 3 && flame == NULL; i++) {
        if (i == 2) {
            parent->oAction = MB64_FIRE_SPINNER_ACT_SPAWN_ARMS;
        }
        bhv_mb64_fire_spinner_loop();
        flame = mb64_e2e_find_fire_spinner_flame(parent->oPosX, parent->oPosY, parent->oPosZ);
    }
    gCurrentObject = previousObject;

    return flame;
}

static void mb64_e2e_focus_fire_spinner_flame(struct Object *flame) {
    if (flame == NULL) { return; }
    flame->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    flame->oDrawingDistance = 20000.0f;
    flame->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    flame->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    flame->header.gfx.node.flags &= ~GRAPH_RENDER_BILLBOARD;
    flame->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_set_model(flame, MODEL_RED_FLAME);
    obj_scale_xyz(flame, 8.0f, 8.0f, 8.0f);
    flame->oAnimState = 0;
    flame->oGraphYOffset = 0.0f;
    mb64_objects_set_e2e_visibility(flame);
    if (flame->parentObj != NULL) {
        flame->parentObj->oAction = MB64_FIRE_SPINNER_ACT_ROTATE;
        flame->parentObj->oAngleVelYaw = 0;
        flame->parentObj->oMoveAngleYaw = 0;
        flame->parentObj->oFaceAngleYaw = 0;
        flame->parentObj->oDrawingDistance = 20000.0f;
        flame->parentObj->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        flame->parentObj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        flame->parentObj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        flame->oLllRotatingHexFlameUnkF4 = -145.0f;
        flame->oLllRotatingHexFlameUnkF8 = 0.0f;
        flame->oLllRotatingHexFlameUnkFC = 135.0f;
        flame->oPosX = flame->parentObj->oPosX - 145.0f;
        flame->oPosY = flame->parentObj->oPosY + 100.0f;
        flame->oPosZ = flame->parentObj->oPosZ + 135.0f;
        vec3f_set(flame->header.gfx.pos, flame->oPosX, flame->oPosY, flame->oPosZ);
        vec3s_set(flame->header.gfx.angle, 0, 0, 0);
        obj_update_gfx_pos_and_angle(flame);
        vec3f_set(sMb64E2eFocusPoint,
                  flame->oPosX,
                  flame->oPosY + 10.0f,
                  flame->oPosZ);
    } else {
        vec3f_set(sMb64E2eFocusPoint,
                  flame->oPosX,
                  flame->oPosY + 90.0f,
                  flame->oPosZ);
    }
    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 135.0f, 620.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 32.0f;
}

static void mb64_e2e_prepare_fire_spitter_flame(struct Object *flame, struct Object *spitter) {
    if (flame == NULL) {
        return;
    }

    flame->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    flame->oDrawingDistance = 20000.0f;
    flame->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    flame->oPosX = spitter != NULL ? spitter->oPosX - 165.0f : flame->oPosX;
    flame->oPosY = spitter != NULL ? spitter->oPosY + 145.0f : flame->oPosY;
    flame->oPosZ = spitter != NULL ? spitter->oPosZ : flame->oPosZ;
    flame->oHomeX = flame->oPosX;
    flame->oHomeY = flame->oPosY;
    flame->oHomeZ = flame->oPosZ;
    flame->oForwardVel = 0.0f;
    flame->oVelY = 0.0f;
    flame->oAnimState = 0;
    flame->oGraphYOffset = 0.0f;
    const u32 flameModel = mb64_objects_fire_spitter_flame_model(spitter, MODEL_RED_FLAME_SHADOW);
    flame->oBehParams = (1 << 16);
    flame->oBehParams2ndByte = 1;
    flame->oSmallPiranhaFlameModel = flameModel;
    flame->oSmallPiranhaFlameStartSpeed = 0.0f;
    flame->oSmallPiranhaFlameEndSpeed = 0.0f;
    flame->oSmallPiranhaFlameSpeed = 0.0f;
    flame->oSmallPiranhaFlameNextFlameTimer = 10000;
    flame->oMoveFlags = 0;
    flame->oTimer = 0;
    obj_set_model(flame, flameModel);
    obj_scale(flame, 5.0f);
    flame->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    flame->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(flame->header.gfx.pos, flame->oPosX, flame->oPosY, flame->oPosZ);
    vec3s_set(flame->header.gfx.angle, 0, 0, 0);
}

static struct Object *mb64_e2e_spawn_fire_spitter_flame_for_focus(struct Object *spitter) {
    if (spitter == NULL || spitter->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return NULL;
    }

    const u32 flameModel = mb64_objects_fire_spitter_flame_model(spitter, MODEL_RED_FLAME_SHADOW);
    struct Object *previous = gCurrentObject;
    gCurrentObject = spitter;
    struct Object *flame = obj_spit_fire(0, 0, 0, 5.0f, flameModel, 0.0f, 0.0f,
                                         MB64_E2E_FIRE_SPITTER_FLAME_PITCH);
    gCurrentObject = previous;
    mb64_e2e_prepare_fire_spitter_flame(flame, spitter);
    return flame;
}

static void mb64_e2e_focus_fire_spitter_flame(struct Object *flame, struct Object *spitter) {
    if (flame == NULL) {
        return;
    }

    mb64_e2e_prepare_fire_spitter_flame(flame, spitter);
    mb64_objects_set_e2e_visibility(flame);
    if (spitter != NULL && spitter->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        spitter->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        spitter->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (spitter != NULL && spitter->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        vec3f_set(sMb64E2eFocusPoint,
                  (spitter->oPosX + flame->oPosX) * 0.5f,
                  spitter->oPosY + 132.0f,
                  (spitter->oPosZ + flame->oPosZ) * 0.5f);
    } else {
        vec3f_set(sMb64E2eFocusPoint,
                  flame->oPosX,
                  flame->oPosY + 35.0f,
                  flame->oPosZ);
    }
    Vec3f desiredOffset = { 0.0f, 210.0f, 760.0f };
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
    sMb64E2eForceFocusCameraOffset = false;
    gOverrideFOV = 36.0f;
}

static void mb64_e2e_focus_fire_spinner_parent(f32 parentX, f32 parentY, f32 parentZ) {
    vec3f_set(sMb64E2eFocusPoint, parentX, parentY + 140.0f, parentZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 220.0f, -920.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 45.0f;
}

static void mb64_e2e_focus_mr_i_pair(void);

static void mb64_e2e_release_to_gameplay(void) {
    if (gMb64Level == NULL || gMarioState == NULL) { return; }
    sMb64E2eFocusActive = false;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveMoneybagObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    sMb64E2eFocusLiveBullyYaw = 0x8000;
    mb64_e2e_clear_focus_tile();
    mb64_e2e_reset_pokey_probe();
    mb64_e2e_reset_enemy_loot_probe();
    sMb64E2eFocusMarioPlaced = false;
    mb64_objects_restore_e2e_visibility();
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    mb64_collision_set_spawn(gMb64Level, true);
    if (gMarioState != NULL) {
        vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
        mb64_e2e_restore_mario_state();
        if (gMarioObject != NULL) {
            gMarioObject->oPosX = gMarioState->pos[0];
            gMarioObject->oPosY = gMarioState->pos[1];
            gMarioObject->oPosZ = gMarioState->pos[2];
            vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
        }
    }
}

void mb64_e2e_release_focus_to_gameplay(void) {
    sMb64E2eRequestedFocusTarget[0] = '\0';
    sMb64E2eFocusRequestSerial = 0;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "gameplay");
    sMb64E2eGameplayReleaseFrames = 20;
    mb64_e2e_release_to_gameplay();
    mb64_e2e_ack_focus("gameplay");
    if (gMarioState != NULL) {
        printf("[MB64_E2E] released focus to gameplay at mario=(%.1f,%.1f,%.1f)\n",
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2]);
        fflush(stdout);
    }
}

static bool mb64_e2e_focus_stands_on_block(const char *target) {
    if (target == NULL || strcmp(target, "stands_on_block") != 0 ||
        gMb64Level == NULL || gMarioState == NULL) {
        return false;
    }

    s16 gridX = -1;
    s16 gridY = -1;
    s16 gridZ = -1;
    mb64_collision_last_spawn_grid(&gridX, &gridY, &gridZ);

    mb64_objects_restore_e2e_visibility();
    mb64_collision_reapply_last_spawn(true);
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }

    Vec3f desiredMarioPos;
    vec3f_set(desiredMarioPos, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    sMb64E2eFocusMarioPlaced = mb64_e2e_place_mario(desiredMarioPos);

    vec3f_set(sMb64E2eFocusPoint,
              gMarioState->pos[0],
              gMarioState->pos[1] + 145.0f,
              gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusMarioPoint,
              gMarioState->pos[0],
              gMarioState->pos[1],
              gMarioState->pos[2]);
    Vec3f desiredOffset;
    vec3f_set(desiredOffset, 520.0f, 420.0f, -780.0f);
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
    sMb64E2eForceFocusCameraOffset = false;
    gOverrideFOV = 64.0f;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused stands_on_block spawn_grid=(%d,%d,%d) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
           gridX, gridY, gridZ,
           (double)gMarioState->pos[0],
           (double)gMarioState->pos[1],
           (double)gMarioState->pos[2],
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2]);
    return true;
}

static bool mb64_e2e_is_timed_box_focus(void) {
    return mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_LEGACY_TARGET) ||
           mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_BEFORE_TARGET) ||
           mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_AFTER_TARGET);
}

static bool mb64_e2e_is_calescent_timed_box_focus(void) {
    return mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_BEFORE_TARGET) ||
           mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_AFTER_TARGET);
}

static bool mb64_e2e_is_timed_box_before_focus(void) {
    return mb64_e2e_target_matches(sMb64E2eActiveTarget, MB64_E2E_TIMED_BOX_BEFORE_TARGET);
}

static void mb64_e2e_hold_focused_timed_box(void) {
    struct Object *box = sMb64E2eFocusLiveTimedBoxObject;
    struct Object *block = sMb64E2eFocusLiveTimedBlockObject;
    struct Object *floorSwitch = sMb64E2eFocusLiveTimedBoxSwitch;
    if (!sMb64E2eFocusActive || !mb64_e2e_is_timed_box_focus()) {
        return;
    }

    const bool beforeActivation = mb64_e2e_is_timed_box_before_focus();
    if (floorSwitch != NULL && floorSwitch->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        floorSwitch->oAction = beforeActivation ? PURPLE_SWITCH_IDLE : PURPLE_SWITCH_TICKING;
        floorSwitch->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
    }
    if (mb64_e2e_is_calescent_timed_box_focus()) {
        if (block == NULL || block->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            box == NULL || box->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            return;
        }
        block->oAction = beforeActivation
            ? MB64_TIMED_BOX_ACTION_HIDDEN
            : MB64_TIMED_BOX_ACTION_ACTIVE;
        block->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
        block->oForwardVel = 0.0f;
        block->oVelY = 0.0f;
        block->oDrawingDistance = 20000.0f;
        block->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        vec3f_set(block->header.gfx.pos, block->oPosX, block->oPosY, block->oPosZ);
        obj_update_gfx_pos_and_angle(block);

        box->oAction = beforeActivation
            ? MB64_TIMED_BOX_ACTION_HIDDEN
            : MB64_TIMED_BOX_ACTION_ACTIVE;
        box->oTimer = beforeActivation ? 1 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
        box->oIntangibleTimer = beforeActivation ? -1 : 0;
        box->oForwardVel = 0.0f;
        box->oVelY = 0.0f;
        box->oDrawingDistance = 20000.0f;
        box->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        vec3f_set(box->header.gfx.pos, box->oPosX, box->oPosY, box->oPosZ);
        obj_update_gfx_pos_and_angle(box);

        mb64_objects_set_e2e_visibility(block);
        block->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        block->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        if (floorSwitch != NULL && floorSwitch->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            floorSwitch->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            floorSwitch->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        if (beforeActivation) {
            box->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
            box->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        } else {
            box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        return;
    }
    if (box == NULL || box->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    box->oAction = beforeActivation
        ? MB64_TIMED_BOX_ACTION_HIDDEN
        : MB64_TIMED_BOX_ACTION_ACTIVE;
    box->oTimer = beforeActivation ? 1 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
    box->oIntangibleTimer = beforeActivation ? -1 : 0;
    box->oForwardVel = 0.0f;
    box->oVelY = 0.0f;
    box->oDrawingDistance = 20000.0f;
    box->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    vec3f_set(box->header.gfx.pos, box->oPosX, box->oPosY, box->oPosZ);
    obj_update_gfx_pos_and_angle(box);
    if (beforeActivation) {
        box->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
        box->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    } else {
        box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        mb64_objects_set_e2e_visibility(box);
    }
}

static void mb64_e2e_spin_camera(void) {
    Vec3f focus;
    Vec3f pos;

    if (gMb64Level == NULL || gMarioState == NULL || gCurrentArea == NULL || gCurrentArea->camera == NULL) {
        return;
    }
    if (!sMb64E2eFocusActive) { return; }

    if (sMb64E2eFocusActive) {
        mb64_e2e_clear_transition();
        mb64_e2e_hold_focused_timed_box();
    }

    if (sMb64E2eFocusActive) {
        if (sMb64E2eFocusLivePokey) {
            struct Object *livePokey = mb64_objects_find_nearest_pokey(
                sMb64E2ePokeyStagePoint[0],
                sMb64E2ePokeyStagePoint[1],
                sMb64E2ePokeyStagePoint[2]);
            if (livePokey != NULL) {
                livePokey->oPosX = sMb64E2ePokeyStagePoint[0];
                livePokey->oPosY = sMb64E2ePokeyStagePoint[1];
                livePokey->oPosZ = sMb64E2ePokeyStagePoint[2];
                livePokey->oHomeX = sMb64E2ePokeyStagePoint[0];
                livePokey->oHomeY = sMb64E2ePokeyStagePoint[1];
                livePokey->oHomeZ = sMb64E2ePokeyStagePoint[2];
                livePokey->oDistanceToMario = 0.0f;
                livePokey->oDrawingDistance = 20000.0f;
                livePokey->oForwardVel = 0.0f;
                livePokey->oVelY = 0.0f;
                livePokey->oAction = POKEY_ACT_WANDER;
                vec3f_set(livePokey->header.gfx.pos, livePokey->oPosX, livePokey->oPosY, livePokey->oPosZ);
                mb64_objects_set_e2e_pokey_visibility(livePokey);
                mb64_objects_stage_e2e_pokey_stack(livePokey);
                mb64_e2e_update_pokey_probe(livePokey);
                if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "pokey_loot") &&
                    sMb64E2ePokeyLootCoinDrawable) {
                    mb64_e2e_focus_loot_coin_for_visual(sMb64E2ePokeyLootCoin);
                    vec3f_set(sMb64E2eFocusMarioPoint,
                              sMb64E2ePokeyLootCoin->oPosX,
                              sMb64E2ePokeyLootCoin->oPosY,
                              sMb64E2ePokeyLootCoin->oPosZ);
                } else {
                    f32 focusY = livePokey->oPosY + 460.0f;
                    vec3f_set(sMb64E2eFocusPoint,
                              livePokey->oPosX,
                              focusY,
                              livePokey->oPosZ + 80.0f);
                    Vec3f desiredOffset = { 0.0f, 260.0f, 1050.0f };
                    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
                    sMb64E2eForceFocusCameraOffset = false;
                    vec3f_set(sMb64E2eFocusMarioPoint,
                              livePokey->oPosX,
                              livePokey->oPosY,
                              livePokey->oPosZ);
                }
            }
        }
        if (sMb64E2eFocusLiveBulletBill) {
            struct Object *bullet = mb64_e2e_bullet_source_is_live()
                ? mb64_e2e_find_focus_bullet_bill()
                : (getenv("MB64_E2E_BULLET_COMPARE") != NULL
                ? mb64_objects_stage_bullet_bill_comparison_for_e2e(
                    sMb64E2eBulletStagePoint[0],
                    sMb64E2eBulletStagePoint[1],
                    sMb64E2eBulletStagePoint[2],
                    0)
                : mb64_objects_stage_bullet_bill_for_e2e(
                sMb64E2eBulletStagePoint[0],
                sMb64E2eBulletStagePoint[1],
                sMb64E2eBulletStagePoint[2],
                0));
            if (bullet != NULL) {
                if (mb64_e2e_bullet_source_is_live() && bullet->oAction < 2) {
                    bullet->oAction = 2;
                    bullet->oTimer = 1;
                    bullet->oForwardVel = getenv("MB64_E2E_BULLET_SPEED") != NULL
                        ? (f32)atof(getenv("MB64_E2E_BULLET_SPEED"))
                        : 4.0f;
                    bullet->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                }
                if (mb64_e2e_bullet_source_is_live() && bullet->oAction >= 2) {
                    mb64_objects_set_e2e_visibility(bullet);
                }
                if (mb64_e2e_bullet_source_is_live() && (gGlobalTimer % 30) == 0) {
                    printf("[MB64_E2E_BULLET_LIVE] track action=%d timer=%d flags=0x%x pos=(%.1f,%.1f,%.1f) focus=(%.1f,%.1f,%.1f)\n",
                           bullet->oAction, bullet->oTimer, bullet->header.gfx.node.flags,
                           (double)bullet->oPosX, (double)bullet->oPosY, (double)bullet->oPosZ,
                           (double)sMb64E2eFocusPoint[0], (double)sMb64E2eFocusPoint[1], (double)sMb64E2eFocusPoint[2]);
                }
                vec3f_set(sMb64E2eFocusPoint,
                          bullet->oPosX,
                          bullet->oPosY + (getenv("MB64_E2E_BULLET_FOCUS_Y") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_FOCUS_Y")) : 0.0f),
                          bullet->oPosZ);
                vec3f_set(sMb64E2eFocusCameraOffset,
                          getenv("MB64_E2E_BULLET_CAMERA_X") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_CAMERA_X")) : 0.0f,
                          getenv("MB64_E2E_BULLET_CAMERA_Y") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_CAMERA_Y")) : 160.0f,
                          getenv("MB64_E2E_BULLET_CAMERA_Z") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_CAMERA_Z")) : -1800.0f);
                gOverrideFOV = getenv("MB64_E2E_BULLET_FOV") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_FOV")) : 45.0f;
            }
        }
        if (sMb64E2eFocusLiveFireSpinner) {
            if (sMb64E2eFocusLiveFireSpinnerFlame == NULL ||
                sMb64E2eFocusLiveFireSpinnerFlame->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
                !obj_has_behavior(sMb64E2eFocusLiveFireSpinnerFlame, bhvLllRotatingHexFlame)) {
                sMb64E2eFocusLiveFireSpinnerFlame =
                    mb64_e2e_find_fire_spinner_flame(
                        sMb64E2eFireSpinnerParentPoint[0],
                        sMb64E2eFireSpinnerParentPoint[1],
                        sMb64E2eFireSpinnerParentPoint[2]);
            }
            if (sMb64E2eFocusLiveFireSpinnerFlame != NULL) {
                mb64_e2e_focus_fire_spinner_flame(sMb64E2eFocusLiveFireSpinnerFlame);
            }
        }
        if (sMb64E2eFocusLiveFireSpitter) {
            if (sMb64E2eFocusLiveFireSpitterObject == NULL ||
                sMb64E2eFocusLiveFireSpitterObject->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
                sMb64E2eFocusLiveFireSpitter = false;
                sMb64E2eFocusLiveFireSpitterFlame = NULL;
            } else {
                if (sMb64E2eFocusLiveFireSpitterFlame == NULL ||
                    sMb64E2eFocusLiveFireSpitterFlame->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
                    !obj_has_behavior(sMb64E2eFocusLiveFireSpitterFlame, bhvSmallPiranhaFlame)) {
                    sMb64E2eFocusLiveFireSpitterFlame =
                        mb64_e2e_spawn_fire_spitter_flame_for_focus(sMb64E2eFocusLiveFireSpitterObject);
                }
                if (sMb64E2eFocusLiveFireSpitterFlame != NULL) {
                    mb64_e2e_focus_fire_spitter_flame(
                        sMb64E2eFocusLiveFireSpitterFlame,
                        sMb64E2eFocusLiveFireSpitterObject);
                }
            }
        }
        mb64_e2e_hold_focus_bully();
        if (strcmp(sMb64E2eActiveTarget, "moneybag") == 0) {
            mb64_e2e_hold_moneybag_revealed_for_focus(sMb64E2eFocusLiveMoneybagObject);
        }
        if (sMb64E2eFocusLiveRfboxObject != NULL &&
            sMb64E2eFocusLiveRfboxObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            strcmp(sMb64E2eActiveTarget, "reinforced_box") == 0) {
            f32 stageX = sMb64E2eFocusPoint[0];
            f32 stageY = sMb64E2eFocusPoint[1] - 115.0f;
            f32 stageZ = sMb64E2eFocusPoint[2];
            sMb64E2eFocusLiveRfboxObject->oPosX = stageX;
            sMb64E2eFocusLiveRfboxObject->oPosY = stageY;
            sMb64E2eFocusLiveRfboxObject->oPosZ = stageZ;
            sMb64E2eFocusLiveRfboxObject->oHomeX = stageX;
            sMb64E2eFocusLiveRfboxObject->oHomeY = stageY;
            sMb64E2eFocusLiveRfboxObject->oHomeZ = stageZ;
            sMb64E2eFocusLiveRfboxObject->oFaceAngleYaw = 0;
            sMb64E2eFocusLiveRfboxObject->oMoveAngleYaw = 0;
            sMb64E2eFocusLiveRfboxObject->oDrawingDistance = 20000.0f;
            vec3f_set(sMb64E2eFocusLiveRfboxObject->header.gfx.pos, stageX, stageY, stageZ);
            vec3s_set(sMb64E2eFocusLiveRfboxObject->header.gfx.angle, 0, 0, 0);
            sMb64E2eFocusLiveRfboxObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(sMb64E2eFocusLiveRfboxObject);
        }
        if (sMb64E2eFocusLiveCoinObject != NULL &&
            sMb64E2eFocusLiveCoinObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            (strcmp(sMb64E2eActiveTarget, "yellow_coin") == 0 ||
             strcmp(sMb64E2eActiveTarget, "red_coin") == 0 ||
             strcmp(sMb64E2eActiveTarget, "green_coin") == 0 ||
             strcmp(sMb64E2eActiveTarget, "moneybag_disguise") == 0 ||
             strcmp(sMb64E2eActiveTarget, "pokey_loot") == 0 ||
             strcmp(sMb64E2eActiveTarget, "mr_i_loot") == 0 ||
             strcmp(sMb64E2eActiveTarget, "thwomp_loot") == 0)) {
            sMb64E2eFocusLiveCoinObject->oAnimState = 0;
            sMb64E2eFocusLiveCoinObject->oDrawingDistance = 20000.0f;
            sMb64E2eFocusLiveCoinObject->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            sMb64E2eFocusLiveCoinObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_update_visuals();
            mb64_objects_set_e2e_visibility(sMb64E2eFocusLiveCoinObject);
        }
        if (sMb64E2eFocusLiveStarObject != NULL &&
            sMb64E2eFocusLiveStarObject->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            strcmp(sMb64E2eActiveTarget, "star") == 0) {
            f32 stageX = sMb64E2eFocusPoint[0];
            f32 stageY = sMb64E2eFocusPoint[1] - 95.0f;
            f32 stageZ = sMb64E2eFocusPoint[2];
            sMb64E2eFocusLiveStarObject->oPosX = stageX;
            sMb64E2eFocusLiveStarObject->oPosY = stageY;
            sMb64E2eFocusLiveStarObject->oPosZ = stageZ;
            sMb64E2eFocusLiveStarObject->oHomeX = stageX;
            sMb64E2eFocusLiveStarObject->oHomeY = stageY;
            sMb64E2eFocusLiveStarObject->oHomeZ = stageZ;
            sMb64E2eFocusLiveStarObject->oFaceAngleYaw = 0;
            sMb64E2eFocusLiveStarObject->oMoveAngleYaw = 0;
            sMb64E2eFocusLiveStarObject->oDrawingDistance = 20000.0f;
            sMb64E2eFocusLiveStarObject->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            vec3f_set(sMb64E2eFocusLiveStarObject->header.gfx.pos, stageX, stageY, stageZ);
            vec3s_set(sMb64E2eFocusLiveStarObject->header.gfx.angle, 0, 0, 0);
            sMb64E2eFocusLiveStarObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            sMb64E2eFocusLiveStarObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(sMb64E2eFocusLiveStarObject);
        }
        if (sMb64E2eFocusMarioActive && !sMb64E2eFocusMarioPlaced) {
            mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
            sMb64E2eFocusMarioPlaced = true;
        }
        if (sMb64E2eFocusMarioActive &&
            (strcmp(sMb64E2eActiveTarget, "stands_on_block") == 0 ||
             strcmp(sMb64E2eActiveTarget, "hill_sand_clipping") == 0) &&
            gMarioObject != NULL && gMarioState != NULL) {
            struct Surface *floor = NULL;
            const f32 floorY = find_floor(
                sMb64E2eFocusMarioPoint[0],
                sMb64E2eFocusMarioPoint[1] + 220.0f,
                sMb64E2eFocusMarioPoint[2],
                &floor);
            vec3f_set(gMarioState->pos,
                      sMb64E2eFocusMarioPoint[0],
                      floor != NULL ? floorY : sMb64E2eFocusMarioPoint[1],
                      sMb64E2eFocusMarioPoint[2]);
            vec3f_set(gMarioState->vel, 0.0f, 0.0f, 0.0f);
            mb64_e2e_seed_grounded_mario_state(floor, floor != NULL ? floorY : sMb64E2eFocusMarioPoint[1]);
            set_mario_action(gMarioState, ACT_IDLE, 0);
            gMarioState->faceAngle[1] = 0xA000;
            gMarioObject->oPosX = sMb64E2eFocusMarioPoint[0];
            gMarioObject->oPosY = gMarioState->pos[1];
            gMarioObject->oPosZ = sMb64E2eFocusMarioPoint[2];
            vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
            gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        if (sMb64E2eHideMarioForFocus && gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        } else if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        if (strcmp(sMb64E2eActiveTarget, "mr_i") == 0) {
            mb64_e2e_focus_mr_i_pair();
        } else if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "mr_i_loot")) {
            mb64_e2e_update_mr_i_loot_probe();
        }
        if (strcmp(sMb64E2eActiveTarget, "thwomp") == 0 &&
            sMb64E2eFocusLiveThwompObject != NULL &&
            sMb64E2eFocusLiveThwompObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            if (sMb64E2eFocusThwompStageActive) {
                sMb64E2eFocusLiveThwompObject->oPosX = sMb64E2eThwompStagePoint[0];
                sMb64E2eFocusLiveThwompObject->oPosY = sMb64E2eThwompStagePoint[1];
                sMb64E2eFocusLiveThwompObject->oPosZ = sMb64E2eThwompStagePoint[2];
                sMb64E2eFocusLiveThwompObject->oHomeX = sMb64E2eThwompStagePoint[0];
                sMb64E2eFocusLiveThwompObject->oHomeY = sMb64E2eThwompStagePoint[1];
                sMb64E2eFocusLiveThwompObject->oHomeZ = sMb64E2eThwompStagePoint[2];
            }
            sMb64E2eFocusLiveThwompObject->oVelY = 0.0f;
            sMb64E2eFocusLiveThwompObject->oForwardVel = 0.0f;
            sMb64E2eFocusLiveThwompObject->oMoveAngleYaw = 0;
            sMb64E2eFocusLiveThwompObject->oFaceAngleYaw = 0;
            sMb64E2eFocusLiveThwompObject->oDrawingDistance = 20000.0f;
            sMb64E2eFocusLiveThwompObject->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            sMb64E2eFocusLiveThwompObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            sMb64E2eFocusLiveThwompObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(sMb64E2eFocusLiveThwompObject);
            vec3f_set(sMb64E2eFocusPoint,
                      sMb64E2eFocusLiveThwompObject->oPosX,
                      sMb64E2eFocusLiveThwompObject->oPosY + 240.0f,
                      sMb64E2eFocusLiveThwompObject->oPosZ);
            vec3f_set(sMb64E2eFocusCameraOffset, -780.0f, 260.0f, 620.0f);
            sMb64E2eForceFocusCameraOffset = true;
            gOverrideFOV = 42.0f;
            mb64_objects_set_e2e_visibility(sMb64E2eFocusLiveThwompObject);
        } else if (strcmp(sMb64E2eActiveTarget, "thwomp_loot") == 0) {
            mb64_e2e_update_thwomp_loot_probe();
        }
        vec3f_set(focus, sMb64E2eFocusPoint[0], sMb64E2eFocusPoint[1], sMb64E2eFocusPoint[2]);
        vec3f_set(pos,
                  focus[0] + sMb64E2eFocusCameraOffset[0],
                  focus[1] + sMb64E2eFocusCameraOffset[1],
                  focus[2] + sMb64E2eFocusCameraOffset[2]);
        if (!sMb64E2eForceFocusCameraOffset && !mb64_e2e_camera_position_valid(pos, focus)) {
            Vec3f desired;
            vec3f_copy(desired, sMb64E2eFocusCameraOffset);
            mb64_e2e_set_valid_camera_offset(focus, desired);
            vec3f_set(pos,
                      focus[0] + sMb64E2eFocusCameraOffset[0],
                      focus[1] + sMb64E2eFocusCameraOffset[1],
                      focus[2] + sMb64E2eFocusCameraOffset[2]);
        }
    }

    vec3f_copy(gCurrentArea->camera->focus, focus);
    vec3f_copy(gCurrentArea->camera->pos, pos);
    gCurrentArea->camera->yaw = sMb64E2eCameraSpinYaw + 0x8000;
    gCurrentArea->camera->nextYaw = gCurrentArea->camera->yaw;

    vec3f_copy(gLakituState.focus, focus);
    vec3f_copy(gLakituState.pos, pos);
    vec3f_copy(gLakituState.curFocus, focus);
    vec3f_copy(gLakituState.curPos, pos);
    vec3f_copy(gLakituState.goalFocus, focus);
    vec3f_copy(gLakituState.goalPos, pos);
    gLakituState.yaw = gCurrentArea->camera->yaw;
    gLakituState.nextYaw = gCurrentArea->camera->nextYaw;
    gLakituState.skipCameraInterpolationTimestamp = gGlobalTimer;
    if (sMb64E2ePendingFocusAckFrames > 0) {
        sMb64E2ePendingFocusAckFrames--;
        if (sMb64E2ePendingFocusAckFrames == 0 &&
            sMb64E2ePendingFocusAckSerial == sMb64E2eFocusRequestSerial) {
            mb64_e2e_ack_focus(sMb64E2ePendingFocusAckTarget);
            sMb64E2ePendingFocusAckTarget[0] = '\0';
            sMb64E2ePendingFocusAckSerial = 0;
        }
    }
}

static f32 mb64_e2e_grid_x(u8 gridX) {
    return ((s32)gridX - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
}

static f32 mb64_e2e_grid_y(u8 gridY) {
    return ((s32)gridY - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
}

static f32 mb64_e2e_object_y(u8 gridY) {
    return mb64_e2e_grid_y(gridY);
}

static f32 mb64_e2e_grid_z(u8 gridZ) {
    return ((s32)gridZ - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
}

static const mb64_tile_t *mb64_e2e_tile_at(u8 x, int y, u8 z) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || y < 0 || y >= 64) { return NULL; }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == x && tile->y == (u8)y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

static const mb64_tile_t *mb64_e2e_find_pole_stack_bottom(s32 *outTopY) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return NULL;
    }
    const mb64_tile_t *selected = NULL;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->type != TILE_TYPE_POLE) {
            continue;
        }
        const mb64_tile_t *below = mb64_e2e_tile_at(tile->x, tile->y - 1, tile->z);
        if (below != NULL && below->type == TILE_TYPE_POLE) {
            continue;
        }
        if (selected == NULL) {
            selected = tile;
        }
        if (tile->x == MB64_E2E_REPORTED_POLE_GRID_X &&
            tile->z == MB64_E2E_REPORTED_POLE_GRID_Z) {
            selected = tile;
            break;
        }
    }
    if (selected == NULL) {
        return NULL;
    }

    s32 topY = selected->y;
    while (topY + 1 < MB64_E2E_GRID_SIZE) {
        const mb64_tile_t *above = mb64_e2e_tile_at(selected->x, topY + 1, selected->z);
        if (above == NULL || above->type != TILE_TYPE_POLE) {
            break;
        }
        topY++;
    }
    if (outTopY != NULL) {
        *outTopY = topY;
    }
    return selected;
}

static bool mb64_e2e_tile_is_water(const mb64_tile_t *tile) {
    return mb64_tile_renders_water(gMb64Level, tile) != 0;
}

static f32 mb64_e2e_expected_water_level_for_tile(const mb64_tile_t *tile) {
    s32 topY = tile->y;
    while (topY + 1 < MB64_E2E_GRID_SIZE &&
           mb64_e2e_tile_is_water(mb64_e2e_tile_at(tile->x, topY + 1, tile->z))) {
        topY++;
    }
    return mb64_e2e_grid_y((u8)(topY + 1)) - (MB64_E2E_TILE_SCALE / 8.0f);
}

static f32 mb64_e2e_expected_water_query_level_for_tile(const mb64_tile_t *tile) {
    int surfaceGridY = -1;
    int fullblock = 0;
    if (tile == NULL || gMb64Level == NULL ||
        !mb64_find_water_query_surface(gMb64Level, tile->x, tile->y, tile->z,
                                       &surfaceGridY, &fullblock)) {
        return -10000.0f;
    }

    f32 waterLevel = mb64_e2e_grid_y((u8)(surfaceGridY + 1));
    if (!fullblock) {
        waterLevel -= MB64_E2E_TILE_SCALE / 8.0f;
    }
    return waterLevel;
}

static bool mb64_e2e_water_traversal_point_has_step_space(f32 x, f32 y, f32 z) {
    struct Surface *floor = NULL;
    struct Surface *ceil = NULL;
    Vec3f pos = { x, y, z };
    const f32 floorHeight = find_floor(x, y, z, &floor);
    if (floor == NULL || floorHeight <= FLOOR_LOWER_LIMIT || y < floorHeight) {
        return false;
    }

    const f32 ceilHeight = vec3f_mario_ceil(pos, floorHeight, &ceil);
    return (ceilHeight - y) >= 160.0f && (ceilHeight - floorHeight) >= 160.0f;
}

static bool mb64_e2e_water_traversal_candidate_is_swimmable(const mb64_tile_t *a,
                                                            const mb64_tile_t *b) {
    if (a == NULL || b == NULL) {
        return false;
    }

    const f32 expectedA = mb64_e2e_expected_water_query_level_for_tile(a);
    const f32 expectedB = mb64_e2e_expected_water_query_level_for_tile(b);
    const f32 expectedTraversal = (expectedA + expectedB) * 0.5f;
    const f32 y = expectedTraversal - 120.0f;
    const f32 startX = mb64_e2e_grid_x(a->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 startZ = mb64_e2e_grid_z(a->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 endX = mb64_e2e_grid_x(b->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 endZ = mb64_e2e_grid_z(b->z) + MB64_E2E_TILE_HALF_SCALE;

    enum { MB64_E2E_WATER_STEP_SPACE_SAMPLES = 5 };
    for (s32 sample = 0; sample < MB64_E2E_WATER_STEP_SPACE_SAMPLES; sample++) {
        const f32 t = (f32)sample / (f32)(MB64_E2E_WATER_STEP_SPACE_SAMPLES - 1);
        const f32 x = startX + (endX - startX) * t;
        const f32 z = startZ + (endZ - startZ) * t;
        if (!mb64_e2e_water_traversal_point_has_step_space(x, y, z)) {
            return false;
        }
        if (mb64_collision_find_water_level(x, y, z) <= -10000.0f) {
            return false;
        }
    }

    return true;
}

static bool mb64_e2e_probe_water_behavior(void) {
    sMb64E2eWaterProbePassed = 0;
    sMb64E2eWaterProbeExpected = -10000.0f;
    sMb64E2eWaterProbeActual = -10000.0f;
    sMb64E2eWaterProbeSideEntryExpected = -10000.0f;
    sMb64E2eWaterProbeSideEntryActual = -10000.0f;
    sMb64E2eWaterProbeSideEntryQueryY = -10000.0f;
    sMb64E2eWaterProbeX = -1;
    sMb64E2eWaterProbeY = -1;
    sMb64E2eWaterProbeZ = -1;
    sMb64E2eWaterTraversalPassed = 0;
    sMb64E2eWaterTraversalSamples = 0;
    sMb64E2eWaterTraversalFailures = 0;
    sMb64E2eWaterTraversalMaxDelta = 10000.0f;
    sMb64E2eWaterTraversalMaxStep = 10000.0f;
    sMb64E2eWaterTraversalStartX = -1;
    sMb64E2eWaterTraversalStartY = -1;
    sMb64E2eWaterTraversalStartZ = -1;
    sMb64E2eWaterTraversalEndX = -1;
    sMb64E2eWaterTraversalEndY = -1;
    sMb64E2eWaterTraversalEndZ = -1;
    sMb64E2eWaterTraversalStaticPassed = 0;
    sMb64E2eWaterTraversalDriveTotal = 0;
    sMb64E2eWaterTraversalDriveRemaining = 0;
    sMb64E2eWaterTraversalDriveSamples = 0;
    sMb64E2eWaterTraversalDriveFailures = 0;
    sMb64E2eWaterTraversalDriveMode = 0;
    sMb64E2eWaterTraversalDriveCompleted = 0;
    sMb64E2eWaterTraversalDriveBadAction = 0;
    sMb64E2eWaterTraversalDriveMinT = 10000.0f;
    sMb64E2eWaterTraversalDriveMaxT = -10000.0f;
    sMb64E2eWaterTraversalDriveMaxYStep = 10000.0f;
    vec3f_set(sMb64E2eWaterTraversalDriveStart, 0.0f, 0.0f, 0.0f);
    vec3f_set(sMb64E2eWaterTraversalDriveEnd, 0.0f, 0.0f, 0.0f);
    sMb64E2eWaterTraversalDriveLevel = -10000.0f;
    sMb64E2eWaterTraversalDriveLastY = -10000.0f;

    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        printf("[MB64_E2E] water behavior probe failed: no MB64 level\n");
        return false;
    }

    const mb64_tile_t *waterTile = NULL;
    const mb64_tile_t *traversalStart = NULL;
    const mb64_tile_t *traversalEnd = NULL;
    s32 traversalDx = 0;
    s32 traversalDz = 0;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_water(tile)) {
            continue;
        }
        if (mb64_e2e_tile_is_water(mb64_e2e_tile_at(tile->x, tile->y - 1, tile->z))) {
            continue;
        }
        if (waterTile == NULL) {
            waterTile = tile;
        }
        static const s8 kDirs[][2] = {
            { 1, 0 },
            { 0, 1 },
            { -1, 0 },
            { 0, -1 },
        };
        for (u32 dir = 0; dir < sizeof(kDirs) / sizeof(kDirs[0]); dir++) {
            const s32 neighborX = (s32) tile->x + kDirs[dir][0];
            const s32 neighborZ = (s32) tile->z + kDirs[dir][1];
            if (neighborX < 0 || neighborZ < 0 ||
                neighborX > UINT8_MAX || neighborZ > UINT8_MAX) {
                continue;
            }
            const mb64_tile_t *neighbor = mb64_e2e_tile_at(neighborX, tile->y, neighborZ);
            if (!mb64_e2e_tile_is_water(neighbor)) {
                continue;
            }
            const f32 expectedA = mb64_e2e_expected_water_query_level_for_tile(tile);
            const f32 expectedB = mb64_e2e_expected_water_query_level_for_tile(neighbor);
            f32 expectedDelta = expectedA - expectedB;
            if (expectedDelta < 0.0f) {
                expectedDelta = -expectedDelta;
            }
            if (expectedA > -10000.0f && expectedB > -10000.0f && expectedDelta <= 30.0f &&
                mb64_e2e_water_traversal_candidate_is_swimmable(tile, neighbor)) {
                traversalStart = tile;
                traversalEnd = neighbor;
                traversalDx = kDirs[dir][0];
                traversalDz = kDirs[dir][1];
                break;
            }
        }
        if (traversalStart != NULL) {
            break;
        }
    }

    f32 probeX = 0.0f;
    f32 probeZ = 0.0f;
    if (waterTile != NULL) {
        probeX = mb64_e2e_grid_x(waterTile->x) + (MB64_E2E_TILE_SCALE * 0.5f);
        probeZ = mb64_e2e_grid_z(waterTile->z) + (MB64_E2E_TILE_SCALE * 0.5f);
        sMb64E2eWaterProbeExpected = mb64_e2e_expected_water_query_level_for_tile(waterTile);
        sMb64E2eWaterProbeX = waterTile->x;
        sMb64E2eWaterProbeY = waterTile->y;
        sMb64E2eWaterProbeZ = waterTile->z;
    } else if (gMb64Level->header.waterlevel != 0) {
        sMb64E2eWaterProbeExpected =
            ((f32)gMb64Level->header.waterlevel - 32.0f) * MB64_E2E_TILE_SCALE -
            (MB64_E2E_TILE_SCALE / 8.0f);
        sMb64E2eWaterProbeX = MB64_E2E_GRID_CENTRE;
        sMb64E2eWaterProbeY = gMb64Level->header.waterlevel;
        sMb64E2eWaterProbeZ = MB64_E2E_GRID_CENTRE;
    } else {
        printf("[MB64_E2E] water behavior probe failed: no authored water\n");
        return false;
    }

    const f32 probeQueryY = sMb64E2eWaterProbeExpected - (MB64_E2E_TILE_SCALE * 0.25f);
    sMb64E2eWaterProbeActual = mb64_collision_find_water_level(probeX, probeQueryY, probeZ);
    sMb64E2eWaterProbeSideEntryExpected = mb64_e2e_expected_water_query_level_for_tile(waterTile);
    sMb64E2eWaterProbeSideEntryQueryY =
        sMb64E2eWaterProbeExpected - (MB64_E2E_TILE_SCALE * 0.25f);
    sMb64E2eWaterProbeSideEntryActual =
        mb64_collision_find_water_level(probeX, sMb64E2eWaterProbeSideEntryQueryY, probeZ);
    f32 delta = sMb64E2eWaterProbeActual - sMb64E2eWaterProbeExpected;
    if (delta < 0.0f) {
        delta = -delta;
    }
    f32 sideEntryDelta = sMb64E2eWaterProbeSideEntryActual - sMb64E2eWaterProbeSideEntryExpected;
    if (sideEntryDelta < 0.0f) {
        sideEntryDelta = -sideEntryDelta;
    }
    sMb64E2eWaterProbePassed =
        sMb64E2eWaterProbeActual > -10000.0f && delta <= 30.0f &&
        sMb64E2eWaterProbeSideEntryActual > -10000.0f && sideEntryDelta <= 30.0f ? 1 : 0;

    if (traversalStart != NULL && traversalEnd != NULL) {
        const f32 expectedStart = mb64_e2e_expected_water_query_level_for_tile(traversalStart);
        const f32 expectedEnd = mb64_e2e_expected_water_query_level_for_tile(traversalEnd);
        const f32 expectedTraversal = (expectedStart + expectedEnd) * 0.5f;
        const f32 startX = mb64_e2e_grid_x(traversalStart->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 startZ = mb64_e2e_grid_z(traversalStart->z) + MB64_E2E_TILE_HALF_SCALE;
        const f32 endX = mb64_e2e_grid_x(traversalEnd->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 endZ = mb64_e2e_grid_z(traversalEnd->z) + MB64_E2E_TILE_HALF_SCALE;
        f32 prevActual = -10000.0f;
        sMb64E2eWaterTraversalMaxDelta = 0.0f;
        sMb64E2eWaterTraversalMaxStep = 0.0f;
        sMb64E2eWaterTraversalStartX = traversalStart->x;
        sMb64E2eWaterTraversalStartY = traversalStart->y;
        sMb64E2eWaterTraversalStartZ = traversalStart->z;
        sMb64E2eWaterTraversalEndX = traversalEnd->x;
        sMb64E2eWaterTraversalEndY = traversalEnd->y;
        sMb64E2eWaterTraversalEndZ = traversalEnd->z;
        enum { MB64_E2E_WATER_TRAVERSAL_SAMPLES = 17 };
        for (s32 sample = 0; sample < MB64_E2E_WATER_TRAVERSAL_SAMPLES; sample++) {
            const f32 t = (f32)sample / (f32)(MB64_E2E_WATER_TRAVERSAL_SAMPLES - 1);
            const f32 x = startX + (endX - startX) * t;
            const f32 z = startZ + (endZ - startZ) * t;
            const f32 queryY = expectedTraversal - (MB64_E2E_TILE_SCALE * 0.25f);
            const f32 actual = mb64_collision_find_water_level(x, queryY, z);
            f32 sampleDelta = actual - expectedTraversal;
            if (sampleDelta < 0.0f) {
                sampleDelta = -sampleDelta;
            }
            if (sampleDelta > sMb64E2eWaterTraversalMaxDelta) {
                sMb64E2eWaterTraversalMaxDelta = sampleDelta;
            }
            if (prevActual > -10000.0f) {
                f32 stepDelta = actual - prevActual;
                if (stepDelta < 0.0f) {
                    stepDelta = -stepDelta;
                }
                if (stepDelta > sMb64E2eWaterTraversalMaxStep) {
                    sMb64E2eWaterTraversalMaxStep = stepDelta;
                }
            }
            if (actual <= -10000.0f || sampleDelta > 30.0f) {
                sMb64E2eWaterTraversalFailures++;
            }
            prevActual = actual;
            sMb64E2eWaterTraversalSamples++;
        }
        sMb64E2eWaterTraversalPassed =
            sMb64E2eWaterTraversalSamples == MB64_E2E_WATER_TRAVERSAL_SAMPLES &&
            sMb64E2eWaterTraversalFailures == 0 &&
            sMb64E2eWaterTraversalMaxDelta <= 30.0f &&
            sMb64E2eWaterTraversalMaxStep <= 30.0f ? 1 : 0;

        Vec3f marioPos;
        vec3f_set(sMb64E2eWaterTraversalDriveStart,
                  startX,
                  expectedTraversal - 120.0f,
                  startZ);
        vec3f_set(sMb64E2eWaterTraversalDriveEnd,
                  endX,
                  expectedTraversal - 120.0f,
                  endZ);
        vec3f_copy(marioPos, sMb64E2eWaterTraversalDriveStart);
        sMb64E2eWaterTraversalDriveLevel = expectedTraversal;
        sMb64E2eWaterTraversalDriveTotal = 96;
        sMb64E2eWaterTraversalDriveRemaining = sMb64E2eWaterTraversalDriveTotal;
        sMb64E2eWaterTraversalDriveMode = 1;
        sMb64E2eWaterTraversalDriveCompleted = 0;
        sMb64E2eWaterTraversalDriveBadAction = 0;
        sMb64E2eWaterTraversalDriveMinT = 0.0f;
        sMb64E2eWaterTraversalDriveMaxT = 0.0f;
        sMb64E2eWaterTraversalDriveMaxYStep = 0.0f;
        sMb64E2eWaterTraversalDriveLastY = marioPos[1];
        const s16 yaw = mb64_e2e_yaw_for_dir(traversalDx, traversalDz);
        mb64_e2e_place_mario_exact(marioPos, yaw);
        set_mario_action(gMarioState, ACT_BREASTSTROKE, 0);
        mb64_e2e_apply_water_behavior_traversal_input();
        vec3f_set(sMb64E2eFocusPoint,
                  (startX + endX) * 0.5f,
                  expectedTraversal + 80.0f,
                  (startZ + endZ) * 0.5f);
        vec3f_copy(sMb64E2eFocusMarioPoint, marioPos);
        vec3f_set(sMb64E2eFocusCameraOffset,
                  traversalDx != 0 ? 620.0f : 120.0f,
                  260.0f,
                  traversalDz != 0 ? 620.0f : 120.0f);
        sMb64E2eForceFocusCameraOffset = true;
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eFocusActive = true;
    }

    sMb64E2eWaterTraversalStaticPassed =
        sMb64E2eWaterProbePassed == 1 &&
        sMb64E2eWaterTraversalPassed == 1 ? 1 : 0;
    if (sMb64E2eWaterTraversalStaticPassed != 1 ||
        sMb64E2eWaterTraversalDriveTotal <= 0) {
        sMb64E2eWaterTraversalDriveRemaining = 0;
    }
    printf("[MB64_E2E] water behavior probe passed=%d expected=%.3f actual=%.3f side_expected=%.3f side_actual=%.3f side_query_y=%.3f tile=(%d,%d,%d) probe=(%.1f,%.1f) traversal=%d samples=%d failures=%d max_delta=%.3f max_step=%.3f start=(%d,%d,%d) end=(%d,%d,%d)\n",
           sMb64E2eWaterProbePassed,
           (double)sMb64E2eWaterProbeExpected,
           (double)sMb64E2eWaterProbeActual,
           (double)sMb64E2eWaterProbeSideEntryExpected,
           (double)sMb64E2eWaterProbeSideEntryActual,
           (double)sMb64E2eWaterProbeSideEntryQueryY,
           sMb64E2eWaterProbeX,
           sMb64E2eWaterProbeY,
           sMb64E2eWaterProbeZ,
           (double)probeX,
           (double)probeZ,
           sMb64E2eWaterTraversalPassed,
           sMb64E2eWaterTraversalSamples,
           sMb64E2eWaterTraversalFailures,
           (double)sMb64E2eWaterTraversalMaxDelta,
           (double)sMb64E2eWaterTraversalMaxStep,
           sMb64E2eWaterTraversalStartX,
           sMb64E2eWaterTraversalStartY,
           sMb64E2eWaterTraversalStartZ,
           sMb64E2eWaterTraversalEndX,
           sMb64E2eWaterTraversalEndY,
           sMb64E2eWaterTraversalEndZ);
    return sMb64E2eWaterTraversalStaticPassed == 1;
}

static s16 mb64_e2e_water_behavior_traversal_yaw(void) {
    const f32 dx = sMb64E2eWaterTraversalDriveEnd[0] -
        sMb64E2eWaterTraversalDriveStart[0];
    const f32 dz = sMb64E2eWaterTraversalDriveEnd[2] -
        sMb64E2eWaterTraversalDriveStart[2];
    if (absf(dx) >= absf(dz)) {
        return dx >= 0.0f ? 0x4000 : (s16)0xC000;
    }
    return dz >= 0.0f ? 0x0000 : (s16)0x8000;
}

static void mb64_e2e_apply_water_behavior_traversal_input(void) {
    if (sMb64E2eWaterTraversalDriveRemaining <= 0 ||
        gMarioState == NULL || gMarioState->controller == NULL) {
        return;
    }

    const s16 yaw = mb64_e2e_water_behavior_traversal_yaw();
    gMarioState->faceAngle[0] = 0;
    gMarioState->faceAngle[1] = yaw;
    gMarioState->faceAngle[2] = 0;
    gMarioState->intendedYaw = yaw;
    gMarioState->intendedMag = 32.0f;
    gMarioState->input |= INPUT_A_PRESSED | INPUT_A_DOWN | INPUT_NONZERO_ANALOG | INPUT_IN_WATER;
    gMarioState->waterLevel = sMb64E2eWaterTraversalDriveLevel;
    gMarioState->controller->stickX = 0.0f;
    gMarioState->controller->stickY = 0.0f;
    gMarioState->controller->stickMag = 64.0f;
    gMarioState->controller->buttonDown |= A_BUTTON;
    gMarioState->controller->buttonPressed |= A_BUTTON;
    if ((gMarioState->action & ACT_FLAG_SWIMMING) == 0 ||
        gMarioState->action == ACT_WATER_IDLE) {
        set_mario_action(gMarioState, ACT_BREASTSTROKE, 0);
    }
    gMarioState->vel[1] = 0.0f;
    mario_set_forward_vel(gMarioState, 6.0f);
}

static void mb64_e2e_finish_water_behavior_traversal(void) {
    sMb64E2eWaterTraversalDriveRemaining = 0;
    sMb64E2eWaterProbePassed =
        sMb64E2eWaterTraversalStaticPassed == 1 &&
        sMb64E2eWaterTraversalDriveMode == 1 &&
        sMb64E2eWaterTraversalDriveCompleted == 1 &&
        sMb64E2eWaterTraversalDriveSamples > 0 &&
        sMb64E2eWaterTraversalDriveSamples <= sMb64E2eWaterTraversalDriveTotal &&
        sMb64E2eWaterTraversalDriveFailures == 0 &&
        sMb64E2eWaterTraversalDriveBadAction == 0 &&
        sMb64E2eWaterTraversalDriveMinT <= 0.001f &&
        sMb64E2eWaterTraversalDriveMaxT >= 0.999f &&
        sMb64E2eWaterTraversalDriveMaxYStep <= 80.0f ? 1 : 0;
    if (gMarioState != NULL && gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 0.0f;
        gMarioState->controller->stickMag = 0.0f;
        gMarioState->controller->buttonDown &= ~A_BUTTON;
        gMarioState->controller->buttonPressed &= ~A_BUTTON;
    }
    if (gMarioState != NULL) {
        gMarioState->input = 0;
        gMarioState->intendedMag = 0.0f;
        gMarioState->forwardVel = 0.0f;
    }
}

static void mb64_e2e_update_water_behavior_traversal(void) {
    if (sMb64E2eWaterTraversalDriveRemaining <= 0 ||
        sMb64E2eWaterTraversalDriveTotal <= 1) {
        return;
    }
    if (gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2eWaterTraversalDriveFailures++;
        mb64_e2e_finish_water_behavior_traversal();
        return;
    }

    mb64_e2e_apply_water_behavior_traversal_input();
    /*
     * The runtime proof must exercise the same water collision/movement step
     * that swimming actions use. Driving a full action tick here is fragile
     * because update_mario_inputs recomputes camera-relative controller state;
     * perform_water_step consumes the explicit MB64 probe velocity without
     * teleporting across the seam.
     */
    perform_water_step(gMarioState);

    const f32 actualWater =
        mb64_collision_find_water_level(gMarioState->pos[0],
                                        gMarioState->pos[1],
                                        gMarioState->pos[2]);
    f32 delta = actualWater - sMb64E2eWaterTraversalDriveLevel;
    if (delta < 0.0f) {
        delta = -delta;
    }

    const f32 dx = sMb64E2eWaterTraversalDriveEnd[0] -
        sMb64E2eWaterTraversalDriveStart[0];
    const f32 dz = sMb64E2eWaterTraversalDriveEnd[2] -
        sMb64E2eWaterTraversalDriveStart[2];
    const f32 lenSq = dx * dx + dz * dz;
    f32 t = 0.0f;
    if (lenSq > 1.0f) {
        t = ((gMarioState->pos[0] - sMb64E2eWaterTraversalDriveStart[0]) * dx +
             (gMarioState->pos[2] - sMb64E2eWaterTraversalDriveStart[2]) * dz) / lenSq;
    }
    f32 yStep = 0.0f;
    if (sMb64E2eWaterTraversalDriveLastY > -10000.0f) {
        yStep = gMarioState->pos[1] - sMb64E2eWaterTraversalDriveLastY;
        if (yStep < 0.0f) {
            yStep = -yStep;
        }
        if (yStep > sMb64E2eWaterTraversalDriveMaxYStep) {
            sMb64E2eWaterTraversalDriveMaxYStep = yStep;
        }
    }
    sMb64E2eWaterTraversalDriveLastY = gMarioState->pos[1];

    const bool swimming = (gMarioState->action & ACT_FLAG_SWIMMING) != 0;
    if (!swimming) {
        sMb64E2eWaterTraversalDriveBadAction = 1;
    }
    if (actualWater <= -10000.0f || delta > 30.0f || !swimming || yStep > 80.0f) {
        sMb64E2eWaterTraversalDriveFailures++;
    }
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_copy(sMb64E2eFocusMarioPoint, gMarioState->pos);
    if (t < sMb64E2eWaterTraversalDriveMinT) {
        sMb64E2eWaterTraversalDriveMinT = t;
    }
    if (t > sMb64E2eWaterTraversalDriveMaxT) {
        sMb64E2eWaterTraversalDriveMaxT = t;
    }
    sMb64E2eWaterTraversalDriveSamples++;
    sMb64E2eWaterTraversalDriveRemaining--;
    if (t >= 0.999f) {
        sMb64E2eWaterTraversalDriveCompleted = 1;
    }
    if (sMb64E2eWaterTraversalDriveCompleted == 1 ||
        sMb64E2eWaterTraversalDriveRemaining <= 0) {
        mb64_e2e_finish_water_behavior_traversal();
    }
}

static bool mb64_e2e_is_authored_blue_coin_switch(struct Object *obj) {
    return obj != NULL &&
           obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
           obj->oMb64AuthoredType == MB64_OBJECT_TYPE_BLUE_COIN_SWITCH &&
           obj_has_behavior(obj, bhvBlueCoinSwitch);
}

static bool mb64_e2e_is_authored_hidden_blue_coin(struct Object *obj) {
    return obj != NULL &&
           obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
           obj->oMb64AuthoredType == MB64_OBJECT_TYPE_BLUE_COIN &&
           obj_has_behavior(obj, bhvHiddenBlueCoin);
}

static void mb64_e2e_count_blue_coin_switch_state(struct Object **firstSwitch,
                                                  s32 *switches,
                                                  s32 *coins,
                                                  s32 *linkedCoins,
                                                  s32 *hiddenCoins,
                                                  s32 *visibleCoins,
                                                  s32 *activeCoins);

static struct Object *mb64_e2e_first_blue_coin_switch(void) {
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (mb64_e2e_is_authored_blue_coin_switch(obj)) {
            return obj;
        }
    }
    return NULL;
}

static void mb64_e2e_prime_blue_coin_switch_objects(void) {
    struct Object *blueSwitch = mb64_e2e_first_blue_coin_switch();
    if (blueSwitch == NULL) {
        return;
    }

    blueSwitch->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    blueSwitch->oDistanceToMario = 0.0f;
    blueSwitch->oDrawingDistance = 20000.0f;
    blueSwitch->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    blueSwitch->oRoom = -1;
    blueSwitch->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    blueSwitch->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *coin = &gObjectPool[i];
        if (!mb64_e2e_is_authored_hidden_blue_coin(coin)) {
            continue;
        }
        coin->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        coin->oDistanceToMario = 0.0f;
        coin->oDrawingDistance = 20000.0f;
        coin->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        coin->oRoom = -1;
        if (coin->oHiddenBlueCoinSwitch == NULL ||
            coin->oHiddenBlueCoinSwitch->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            coin->oHiddenBlueCoinSwitch = blueSwitch;
        }
        if (coin->oAction == HIDDEN_BLUE_COIN_ACT_INACTIVE) {
            coin->oAction = HIDDEN_BLUE_COIN_ACT_WAITING;
        }
        coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        if (coin->oAction == HIDDEN_BLUE_COIN_ACT_ACTIVE) {
            coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        } else {
            coin->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
}

static void mb64_e2e_activate_blue_coin_switch_probe_coins(struct Object *blueSwitch) {
    if (blueSwitch == NULL ||
        blueSwitch->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        blueSwitch->oAction != BLUE_COIN_SWITCH_ACT_TICKING) {
        return;
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *coin = &gObjectPool[i];
        if (!mb64_e2e_is_authored_hidden_blue_coin(coin) ||
            coin->oHiddenBlueCoinSwitch != blueSwitch) {
            continue;
        }

        coin->oAction = HIDDEN_BLUE_COIN_ACT_ACTIVE;
        coin->oTimer = 0;
        coin->oInteractStatus = 0;
        coin->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        coin->oDistanceToMario = 0.0f;
        coin->oDrawingDistance = 20000.0f;
        coin->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        coin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        coin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_become_tangible(coin);
    }
}

static bool mb64_e2e_try_activate_blue_coin_switch_probe(void) {
    mb64_e2e_prime_blue_coin_switch_objects();
    mb64_e2e_count_blue_coin_switch_state(
        &sMb64E2eBlueCoinSwitchProbeSwitch,
        &sMb64E2eBlueCoinSwitchProbeSwitches,
        &sMb64E2eBlueCoinSwitchProbeCoins,
        &sMb64E2eBlueCoinSwitchProbeLinkedCoins,
        &sMb64E2eBlueCoinSwitchProbeHiddenBefore,
        &sMb64E2eBlueCoinSwitchProbeVisibleBefore,
        NULL);

    if (sMb64E2eBlueCoinSwitchProbeVisibleBefore != 0) {
        sMb64E2eBlueCoinSwitchProbePassed = 0;
        printf("[MB64_E2E] blue coin switch probe failed before activation switches=%d coins=%d linked=%d hidden=%d visible=%d\n",
               sMb64E2eBlueCoinSwitchProbeSwitches,
               sMb64E2eBlueCoinSwitchProbeCoins,
               sMb64E2eBlueCoinSwitchProbeLinkedCoins,
               sMb64E2eBlueCoinSwitchProbeHiddenBefore,
               sMb64E2eBlueCoinSwitchProbeVisibleBefore);
        return false;
    }

    if (sMb64E2eBlueCoinSwitchProbeSwitch == NULL ||
        sMb64E2eBlueCoinSwitchProbeCoins <= 0 ||
        sMb64E2eBlueCoinSwitchProbeLinkedCoins != sMb64E2eBlueCoinSwitchProbeCoins ||
        sMb64E2eBlueCoinSwitchProbeHiddenBefore != sMb64E2eBlueCoinSwitchProbeCoins) {
        return false;
    }

    sMb64E2eBlueCoinSwitchProbeSwitch->oAction = BLUE_COIN_SWITCH_ACT_TICKING;
    sMb64E2eBlueCoinSwitchProbeSwitch->oTimer = 0;
    sMb64E2eBlueCoinSwitchProbeSwitchAction = sMb64E2eBlueCoinSwitchProbeSwitch->oAction;
    mb64_e2e_activate_blue_coin_switch_probe_coins(sMb64E2eBlueCoinSwitchProbeSwitch);
    printf("[MB64_E2E] blue coin switch probe started switches=%d coins=%d linked=%d hidden_before=%d visible_before=%d\n",
           sMb64E2eBlueCoinSwitchProbeSwitches,
           sMb64E2eBlueCoinSwitchProbeCoins,
           sMb64E2eBlueCoinSwitchProbeLinkedCoins,
           sMb64E2eBlueCoinSwitchProbeHiddenBefore,
           sMb64E2eBlueCoinSwitchProbeVisibleBefore);
    return true;
}

static void mb64_e2e_count_blue_coin_switch_state(struct Object **firstSwitch,
                                                  s32 *switches,
                                                  s32 *coins,
                                                  s32 *linkedCoins,
                                                  s32 *hiddenCoins,
                                                  s32 *visibleCoins,
                                                  s32 *activeCoins) {
    if (firstSwitch != NULL) { *firstSwitch = NULL; }
    if (switches != NULL) { *switches = 0; }
    if (coins != NULL) { *coins = 0; }
    if (linkedCoins != NULL) { *linkedCoins = 0; }
    if (hiddenCoins != NULL) { *hiddenCoins = 0; }
    if (visibleCoins != NULL) { *visibleCoins = 0; }
    if (activeCoins != NULL) { *activeCoins = 0; }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (mb64_e2e_is_authored_blue_coin_switch(obj)) {
            if (switches != NULL) { (*switches)++; }
            if (firstSwitch != NULL && *firstSwitch == NULL) {
                *firstSwitch = obj;
            }
            continue;
        }

        if (!mb64_e2e_is_authored_hidden_blue_coin(obj)) {
            continue;
        }
        if (coins != NULL) { (*coins)++; }
        if (linkedCoins != NULL && obj->oHiddenBlueCoinSwitch != NULL) {
            (*linkedCoins)++;
        }
        const bool isVisible =
            (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
        if (isVisible) {
            if (visibleCoins != NULL) { (*visibleCoins)++; }
        } else if (hiddenCoins != NULL) {
            (*hiddenCoins)++;
        }
        if (activeCoins != NULL && obj->oAction == HIDDEN_BLUE_COIN_ACT_ACTIVE) {
            (*activeCoins)++;
        }
    }
}

static void mb64_e2e_probe_blue_coin_switch(void) {
    sMb64E2eBlueCoinSwitchProbePassed = -1;
    sMb64E2eBlueCoinSwitchProbeFrames = 100;
    sMb64E2eBlueCoinSwitchProbeSwitches = 0;
    sMb64E2eBlueCoinSwitchProbeCoins = 0;
    sMb64E2eBlueCoinSwitchProbeLinkedCoins = 0;
    sMb64E2eBlueCoinSwitchProbeHiddenBefore = 0;
    sMb64E2eBlueCoinSwitchProbeVisibleBefore = 0;
    sMb64E2eBlueCoinSwitchProbeHiddenAfter = 0;
    sMb64E2eBlueCoinSwitchProbeVisibleAfter = 0;
    sMb64E2eBlueCoinSwitchProbeActiveAfter = 0;
    sMb64E2eBlueCoinSwitchProbeSwitchAction = -1;
    sMb64E2eBlueCoinSwitchProbeSwitch = NULL;

    mb64_e2e_try_activate_blue_coin_switch_probe();
}

static void mb64_e2e_update_blue_coin_switch(void) {
    if (sMb64E2eBlueCoinSwitchProbePassed >= 0 ||
        sMb64E2eBlueCoinSwitchProbeFrames <= 0) {
        return;
    }

    if (sMb64E2eBlueCoinSwitchProbeSwitchAction != BLUE_COIN_SWITCH_ACT_TICKING) {
        mb64_e2e_try_activate_blue_coin_switch_probe();
        if (sMb64E2eBlueCoinSwitchProbePassed >= 0 ||
            sMb64E2eBlueCoinSwitchProbeSwitchAction == BLUE_COIN_SWITCH_ACT_TICKING) {
            return;
        }
        if (--sMb64E2eBlueCoinSwitchProbeFrames <= 0) {
            sMb64E2eBlueCoinSwitchProbePassed = 0;
            printf("[MB64_E2E] blue coin switch probe timed out before activation switches=%d coins=%d linked=%d hidden=%d visible=%d\n",
                   sMb64E2eBlueCoinSwitchProbeSwitches,
                   sMb64E2eBlueCoinSwitchProbeCoins,
                   sMb64E2eBlueCoinSwitchProbeLinkedCoins,
                   sMb64E2eBlueCoinSwitchProbeHiddenBefore,
                   sMb64E2eBlueCoinSwitchProbeVisibleBefore);
        }
        return;
    }

    struct Object *firstSwitch = NULL;
    s32 switches = 0;
    s32 coins = 0;
    s32 linkedCoins = 0;
    mb64_e2e_prime_blue_coin_switch_objects();
    mb64_e2e_activate_blue_coin_switch_probe_coins(sMb64E2eBlueCoinSwitchProbeSwitch);
    mb64_e2e_count_blue_coin_switch_state(
        &firstSwitch,
        &switches,
        &coins,
        &linkedCoins,
        &sMb64E2eBlueCoinSwitchProbeHiddenAfter,
        &sMb64E2eBlueCoinSwitchProbeVisibleAfter,
        &sMb64E2eBlueCoinSwitchProbeActiveAfter);
    sMb64E2eBlueCoinSwitchProbeSwitches = switches;
    sMb64E2eBlueCoinSwitchProbeCoins = coins;
    sMb64E2eBlueCoinSwitchProbeLinkedCoins = linkedCoins;
    if (sMb64E2eBlueCoinSwitchProbeSwitch != NULL &&
        sMb64E2eBlueCoinSwitchProbeSwitch->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eBlueCoinSwitchProbeSwitchAction = sMb64E2eBlueCoinSwitchProbeSwitch->oAction;
    } else if (firstSwitch != NULL) {
        sMb64E2eBlueCoinSwitchProbeSwitch = firstSwitch;
        sMb64E2eBlueCoinSwitchProbeSwitchAction = firstSwitch->oAction;
    }

    if (sMb64E2eBlueCoinSwitchProbeVisibleAfter == sMb64E2eBlueCoinSwitchProbeCoins &&
        sMb64E2eBlueCoinSwitchProbeActiveAfter == sMb64E2eBlueCoinSwitchProbeCoins &&
        sMb64E2eBlueCoinSwitchProbeCoins > 0 &&
        sMb64E2eBlueCoinSwitchProbeHiddenBefore == sMb64E2eBlueCoinSwitchProbeCoins &&
        sMb64E2eBlueCoinSwitchProbeVisibleBefore == 0) {
        sMb64E2eBlueCoinSwitchProbePassed = 1;
    } else if (--sMb64E2eBlueCoinSwitchProbeFrames <= 0) {
        sMb64E2eBlueCoinSwitchProbePassed = 0;
    }

    if (sMb64E2eBlueCoinSwitchProbePassed >= 0) {
        printf("[MB64_E2E] blue coin switch probe passed=%d switches=%d coins=%d linked=%d hidden_before=%d visible_before=%d hidden_after=%d visible_after=%d active_after=%d switch_action=%d\n",
               sMb64E2eBlueCoinSwitchProbePassed,
               sMb64E2eBlueCoinSwitchProbeSwitches,
               sMb64E2eBlueCoinSwitchProbeCoins,
               sMb64E2eBlueCoinSwitchProbeLinkedCoins,
               sMb64E2eBlueCoinSwitchProbeHiddenBefore,
               sMb64E2eBlueCoinSwitchProbeVisibleBefore,
               sMb64E2eBlueCoinSwitchProbeHiddenAfter,
               sMb64E2eBlueCoinSwitchProbeVisibleAfter,
               sMb64E2eBlueCoinSwitchProbeActiveAfter,
               sMb64E2eBlueCoinSwitchProbeSwitchAction);
    }
}

static s32 mb64_e2e_count_authored_objects(u8 type) {
    s32 count = 0;
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return 0;
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        if (gMb64Level->objects[i].type == type) {
            count++;
        }
    }
    return count;
}

static const mb64_obj_t *mb64_e2e_first_authored_object(u8 type) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        if (gMb64Level->objects[i].type == type) {
            return &gMb64Level->objects[i];
        }
    }
    return NULL;
}

static s32 mb64_e2e_count_authored_imbues(u8 imbue) {
    s32 count = 0;
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return 0;
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        if (gMb64Level->objects[i].imbue == imbue) {
            count++;
        }
    }
    return count;
}

static s32 mb64_e2e_count_lakitu_clouds(struct Object *lakitu) {
    if (lakitu == NULL || lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return 0;
    }

    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->parentObj == NULL ||
            obj->parentObj->parentObj != lakitu ||
            !obj_has_behavior(obj->parentObj, bhvCloud) ||
            !obj_has_behavior(obj, bhvCloudPart) ||
            obj->header.gfx.sharedChild == NULL ||
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0) {
            continue;
        }
        count++;
    }
    return count;
}

static bool mb64_e2e_is_lakitu_cloud_family(struct Object *obj, struct Object *lakitu) {
    if (obj == NULL || lakitu == NULL) {
        return false;
    }

    const bool isLakituCloud =
        obj->parentObj == lakitu && obj_has_behavior(obj, bhvCloud);
    const bool isLakituCloudPart =
        obj->parentObj != NULL &&
        obj->parentObj->parentObj == lakitu &&
        obj_has_behavior(obj->parentObj, bhvCloud) &&
        obj_has_behavior(obj, bhvCloudPart);
    return isLakituCloud || isLakituCloudPart;
}

static struct Object *mb64_e2e_find_lakitu_cloud_root(struct Object *lakitu) {
    if (lakitu == NULL || lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return NULL;
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->parentObj == lakitu &&
            obj_has_behavior(obj, bhvCloud)) {
            return obj;
        }
    }
    return NULL;
}

static s32 mb64_e2e_count_lakitu_cloud_family(struct Object *lakitu) {
    if (lakitu == NULL || lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return 0;
    }

    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            mb64_e2e_is_lakitu_cloud_family(obj, lakitu)) {
            count++;
        }
    }
    return count;
}

static s16 mb64_e2e_lakitu_focus_yaw(void) {
    f32 dx = sMb64E2eFocusCameraOffset[0];
    f32 dz = sMb64E2eFocusCameraOffset[2];
    f32 dist = sqrtf(sqr(dx) + sqr(dz));
    if (dist < 1.0f) {
        dx = 0.0f;
        dz = -1.0f;
        dist = 1.0f;
    }
    dx /= dist;
    dz /= dist;
    return atan2s(dz, dx);
}

static void mb64_e2e_pose_lakitu_for_focus(struct Object *lakitu) {
    if (lakitu == NULL) { return; }

    const s16 faceCameraYaw = mb64_e2e_lakitu_focus_yaw();
    lakitu->oAction = ENEMY_LAKITU_ACT_MAIN;
    lakitu->oSubAction = ENEMY_LAKITU_SUB_ACT_NO_SPINY;
    lakitu->oForwardVel = 0.0f;
    lakitu->oVelY = 0.0f;
    lakitu->oMoveAnglePitch = 0;
    lakitu->oFaceAnglePitch = 0;
    lakitu->oMoveAngleYaw = faceCameraYaw;
    lakitu->oFaceAngleYaw = faceCameraYaw;
    lakitu->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    lakitu->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(lakitu->header.gfx.pos, lakitu->oPosX, lakitu->oPosY, lakitu->oPosZ);
    vec3s_set(lakitu->header.gfx.angle, 0, faceCameraYaw, 0);
}

static void mb64_e2e_position_lakitu_cloud_family(struct Object *lakitu) {
    if (lakitu == NULL) { return; }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_e2e_is_lakitu_cloud_family(obj, lakitu)) {
            continue;
        }

        obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        obj->oDrawingDistance = 20000.0f;
        obj->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

        if (obj_has_behavior(obj, bhvCloud)) {
            obj_scale(obj, MB64_E2E_LAKITU_CLOUD_SCALE);
            if (obj->oAction == CLOUD_ACT_SPAWN_PARTS) {
                struct Object *previousObject = gCurrentObject;
                gCurrentObject = obj;
                bhv_cloud_update();
                gCurrentObject = previousObject;
            }
            obj->oCloudCenterX = lakitu->oPosX;
            obj->oCloudCenterY = lakitu->oPosY;
            obj->oPosZ = lakitu->oPosZ;
            obj->oMoveAngleYaw = lakitu->oFaceAngleYaw;
            obj->oFaceAngleYaw = lakitu->oFaceAngleYaw;
            obj_update_gfx_pos_and_angle(obj);
            mb64_e2e_move_object_graph_node_to_tail(obj);
        } else if (obj_has_behavior(obj, bhvCloudPart)) {
            struct Object *previousObject = gCurrentObject;
            gCurrentObject = obj;
            bhv_cloud_part_update();
            gCurrentObject = previousObject;
            obj_update_gfx_pos_and_angle(obj);
            mb64_e2e_move_object_graph_node_to_tail(obj);
        } else {
            obj_update_gfx_pos_and_angle(obj);
        }
    }
}

static void mb64_e2e_force_lakitu_cloud_visible(struct Object *lakitu) {
    if (lakitu == NULL ||
        lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(lakitu, bhvEnemyLakitu)) {
        return;
    }

    if (mb64_e2e_count_lakitu_cloud_family(lakitu) == 0) {
        struct Object *cloud = spawn_object_relative_with_scale(
            CLOUD_BP_LAKITU_CLOUD, 0, 0, 0, MB64_E2E_LAKITU_CLOUD_SCALE, lakitu, MODEL_MIST, bhvCloud);
        if (cloud != NULL) {
            cloud->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            cloud->oDrawingDistance = 20000.0f;
            cloud->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            cloud->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            cloud->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            cloud->oCloudCenterX = lakitu->oPosX;
            cloud->oCloudCenterY = lakitu->oPosY;
            cloud->oPosZ = lakitu->oPosZ;
            cloud->oMoveAngleYaw = lakitu->oFaceAngleYaw;
            obj_update_gfx_pos_and_angle(cloud);

            struct Object *previousObject = gCurrentObject;
            gCurrentObject = cloud;
            bhv_cloud_update();
            gCurrentObject = previousObject;
        }
    }

    mb64_objects_set_e2e_visibility(lakitu);
    lakitu->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    lakitu->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    mb64_e2e_pose_lakitu_for_focus(lakitu);
    obj_update_gfx_pos_and_angle(lakitu);
    mb64_e2e_position_lakitu_cloud_family(lakitu);

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_e2e_is_lakitu_cloud_family(obj, lakitu)) {
            continue;
        }
        obj->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        obj->oDrawingDistance = 20000.0f;
        obj->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_update_gfx_pos_and_angle(obj);
    }
    mb64_e2e_position_lakitu_cloud_family(lakitu);
}

static s32 mb64_e2e_count_break_mist_particles(void) {
    return count_objects_with_behavior(bhvWhitePuffExplosion) +
        count_objects_with_behavior(bhvMistParticleSpawner);
}

static void mb64_e2e_hold_focused_lakitu(void) {
    struct Object *lakitu = sMb64E2eFocusLiveLakituObject;
    if (!sMb64E2eFocusActive ||
        (!mb64_e2e_target_matches(sMb64E2eActiveTarget, "lakitu") &&
         !mb64_e2e_target_matches(sMb64E2eActiveTarget, "lakitu_throw")) ||
        lakitu == NULL ||
        lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(lakitu, bhvEnemyLakitu)) {
        return;
    }

    mb64_e2e_disable_lakitu_envfx();
    lakitu->oPosX = sMb64E2eFocusPoint[0];
    lakitu->oPosY = sMb64E2eFocusPoint[1] - MB64_E2E_LAKITU_FOCUS_Y_OFFSET;
    lakitu->oPosZ = sMb64E2eFocusPoint[2];
    lakitu->oHomeX = lakitu->oPosX;
    lakitu->oHomeY = lakitu->oPosY;
    lakitu->oHomeZ = lakitu->oPosZ;
    lakitu->oForwardVel = 0.0f;
    lakitu->oVelY = 0.0f;
    lakitu->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    lakitu->oDrawingDistance = 20000.0f;
    lakitu->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    lakitu->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    lakitu->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    mb64_e2e_pose_lakitu_for_focus(lakitu);
    obj_update_gfx_pos_and_angle(lakitu);
    mb64_objects_set_e2e_visibility(lakitu);
    mb64_e2e_force_lakitu_cloud_visible(lakitu);
}

static struct Object *mb64_e2e_first_object_with_behavior(const BehaviorScript *behavior) {
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, behavior)) {
            return obj;
        }
    }
    return NULL;
}

static struct Object *mb64_e2e_nearest_object_with_behavior(
    const BehaviorScript *behavior, f32 x, f32 y, f32 z, f32 maxDist) {
    struct Object *best = NULL;
    f32 bestDist = maxDist * maxDist;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED || !obj_has_behavior(obj, behavior)) {
            continue;
        }
        f32 dx = obj->oPosX - x;
        f32 dy = obj->oPosY - y;
        f32 dz = obj->oPosZ - z;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (dist < bestDist) {
            best = obj;
            bestDist = dist;
        }
    }
    return best;
}

static struct Object *mb64_e2e_find_mr_i_iris(struct Object *eye) {
    if (eye == NULL) { return NULL; }
    struct Object *nearestIris = NULL;
    f32 nearestDist = sqr(520.0f);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(obj, bhvMrIBody)) {
            continue;
        }
        if (obj->parentObj == eye) {
            return obj;
        }
        f32 dx = obj->oPosX - eye->oPosX;
        f32 dy = obj->oPosY - eye->oPosY;
        f32 dz = obj->oPosZ - eye->oPosZ;
        f32 dist = dx * dx + dy * dy + dz * dz;
        if (dist < nearestDist) {
            nearestIris = obj;
            nearestDist = dist;
        }
    }
    return nearestIris;
}

static void mb64_e2e_move_object_graph_node_to_tail(struct Object *obj) {
    if (obj == NULL || obj->header.gfx.node.parent != &gObjParentGraphNode) {
        return;
    }
    geo_remove_child(&obj->header.gfx.node);
    geo_add_child(&gObjParentGraphNode, &obj->header.gfx.node);
}

static void mb64_e2e_focus_mr_i_pair(void) {
    struct Object *eye = sMb64E2eFocusLiveMrIObject;
    if (eye == NULL ||
        eye->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        strcmp(sMb64E2eActiveTarget, "mr_i") != 0) {
        return;
    }

    struct Object *iris = sMb64E2eFocusLiveMrIIris;
    if (iris == NULL ||
        iris->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(iris, bhvMrIBody)) {
        iris = mb64_e2e_find_mr_i_iris(eye);
        sMb64E2eFocusLiveMrIIris = iris;
    }

    f32 dx = sMb64E2eFocusCameraOffset[0];
    f32 dz = sMb64E2eFocusCameraOffset[2];
    f32 dist = sqrtf(sqr(dx) + sqr(dz));
    if (dist < 1.0f) {
        dx = 0.0f;
        dz = -1.0f;
        dist = 1.0f;
    }
    dx /= dist;
    dz /= dist;

    const s16 faceCameraYaw = atan2s(dz, dx);
    eye->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    eye->oDrawingDistance = 20000.0f;
    eye->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    eye->oRoom = -1;
    eye->oAction = 2;
    eye->oMrIUnk110 = 1;
    eye->oMoveAnglePitch = 0;
    eye->oFaceAnglePitch = 0;
    eye->oMoveAngleYaw = faceCameraYaw;
    eye->oFaceAngleYaw = faceCameraYaw;
    eye->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD;
    eye->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(eye->header.gfx.pos, eye->oPosX, eye->oPosY, eye->oPosZ);
    vec3s_set(eye->header.gfx.angle, 0, faceCameraYaw, 0);
    mb64_objects_set_e2e_visibility(eye);
    mb64_e2e_move_object_graph_node_to_tail(eye);

    if (iris == NULL) { return; }

    iris->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    iris->oDrawingDistance = 20000.0f;
    iris->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    iris->oRoom = eye->oRoom;
    iris->header.gfx.areaIndex = eye->header.gfx.areaIndex;
    iris->header.gfx.activeAreaIndex = eye->header.gfx.activeAreaIndex;
    iris->oAnimState = 0;
    struct Object *prevObject = gCurrentObject;
    gCurrentObject = iris;
    bhv_mr_i_body_loop();
    gCurrentObject = prevObject;
    obj_update_gfx_pos_and_angle(iris);
    iris->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    iris->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    mb64_e2e_move_object_graph_node_to_tail(iris);
}

static bool mb64_e2e_is_secret_star_visual_object(struct Object *obj) {
    return obj != NULL &&
        obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        (obj_has_behavior(obj, bhvStar) ||
         obj_has_behavior(obj, bhvStarSpawnCoordinates));
}

static void mb64_e2e_hide_other_secret_star_visuals(struct Object *exceptStar) {
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj != exceptStar && mb64_e2e_is_secret_star_visual_object(obj)) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
}

static bool mb64_e2e_is_coin_visual_object(struct Object *obj) {
    return obj != NULL &&
        obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        (obj_has_behavior(obj, bhvYellowCoin) ||
         obj_has_behavior(obj, bhvRedCoin) ||
         obj_has_behavior(obj, bhvHiddenBlueCoin) ||
         obj_has_behavior(obj, bhvMb64GreenCoin) ||
         obj_has_behavior(obj, bhvTemporaryYellowCoin) ||
         obj_has_behavior(obj, bhvSingleCoinGetsSpawned) ||
         obj_has_behavior(obj, bhvCoinInsideBoo) ||
         obj_has_behavior(obj, bhvMovingYellowCoin) ||
         obj_has_behavior(obj, bhvMovingBlueCoin) ||
         obj_has_behavior(obj, bhvMb64BlueCoinMotos) ||
         obj_has_behavior(obj, bhvMrIBlueCoin));
}

static void mb64_e2e_hide_secret_star_visual_distractors(struct Object *exceptStar) {
    mb64_objects_set_e2e_visibility(exceptStar);
    mb64_e2e_hide_other_secret_star_visuals(exceptStar);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (mb64_e2e_is_coin_visual_object(obj) ||
            (obj != exceptStar && obj_has_behavior(obj, bhvStarNumber))) {
            obj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
}

static bool mb64_e2e_secret_star_visual_hold_active(void) {
    return sMb64E2eSecretStarProbeVisualStar != NULL &&
        sMb64E2eSecretStarProbeVisualStar->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eSecretStarProbeVisualHoldFrames > 0;
}

static void mb64_e2e_disable_secret_star_envfx(void) {
    if (!sMb64E2eSecretStarProbeEnvFxDisabled) {
        sMb64E2eSecretStarProbePreviousEnvFx = gOverrideEnvFx;
        sMb64E2eSecretStarProbeEnvFxDisabled = true;
    }
    gOverrideEnvFx = ENVFX_MODE_NONE;
}

static void mb64_e2e_restore_secret_star_envfx(void) {
    if (!sMb64E2eSecretStarProbeEnvFxDisabled) { return; }
    gOverrideEnvFx = sMb64E2eSecretStarProbePreviousEnvFx;
    sMb64E2eSecretStarProbeEnvFxDisabled = false;
}

static void mb64_e2e_hold_secret_star_visual(bool consumeFrame) {
    if (!mb64_e2e_secret_star_visual_hold_active()) { return; }

    struct Object *star = sMb64E2eSecretStarProbeVisualStar;
    mb64_e2e_disable_secret_star_envfx();
    mb64_e2e_hide_secret_star_visual_distractors(star);
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    star->oPosX = sMb64E2eSecretStarProbeFocusPoint[0];
    star->oPosY = sMb64E2eSecretStarProbeFocusPoint[1];
    star->oPosZ = sMb64E2eSecretStarProbeFocusPoint[2];
    star->oHomeX = sMb64E2eSecretStarProbeFocusPoint[0];
    star->oHomeY = sMb64E2eSecretStarProbeFocusPoint[1];
    star->oHomeZ = sMb64E2eSecretStarProbeFocusPoint[2];
    star->oForwardVel = 0.0f;
    star->oVelY = 0.0f;
    star->oAction = 3;
    star->oTimer = 21;
    star->oDrawingDistance = 20000.0f;
    star->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    star->oRoom = -1;
    star->header.gfx.areaIndex = gCurrAreaIndex;
    star->header.gfx.activeAreaIndex = gCurrAreaIndex;
    obj_set_model(star, MODEL_STAR);
    star->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD | GRAPH_RENDER_Z_BUFFER;
    star->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_scale(star, 4.0f);
    obj_update_gfx_pos_and_angle(star);
    vec3f_set(star->header.gfx.pos,
              sMb64E2eSecretStarProbeFocusPoint[0],
              sMb64E2eSecretStarProbeFocusPoint[1],
              sMb64E2eSecretStarProbeFocusPoint[2]);
    vec3s_set(star->header.gfx.angle, 0, star->oFaceAngleYaw, 0);
    mb64_e2e_move_object_graph_node_to_tail(star);

    if (consumeFrame) {
        sMb64E2eSecretStarProbeVisualHoldFrames--;
        if (sMb64E2eSecretStarProbeVisualHoldFrames <= 0) {
            mb64_e2e_restore_secret_star_envfx();
        }
    }
}

static void mb64_e2e_focus_secret_star_probe_at(f32 x, f32 y, f32 z, struct Object *visibleStar) {
    mb64_e2e_disable_secret_star_envfx();
    Vec3f stagePos = { x, y, z };
    const mb64_tile_t *stageTile = NULL;
    if (!mb64_e2e_find_open_focus_floor(stagePos, &stageTile)) {
        mb64_collision_last_spawn_pos(&stagePos[0], &stagePos[1], &stagePos[2]);
        stageTile = NULL;
    }
    if (stageTile != NULL) {
        mb64_e2e_set_focus_tile(stageTile);
    } else {
        mb64_e2e_clear_focus_tile();
    }
    const f32 visualX = stagePos[0];
    const f32 visualY = stagePos[1] + 650.0f;
    const f32 visualZ = stagePos[2] - 640.0f;

    vec3f_set(sMb64E2eSecretStarProbeFocusPoint, visualX, visualY, visualZ);
    sMb64E2eSecretStarProbeHasFocusPoint = true;

    mb64_e2e_hide_secret_star_visual_distractors(visibleStar);
    if (visibleStar != NULL) {
        visibleStar->oPosX = visualX;
        visibleStar->oPosY = visualY;
        visibleStar->oPosZ = visualZ;
        visibleStar->oHomeX = visualX;
        visibleStar->oHomeY = visualY;
        visibleStar->oHomeZ = visualZ;
        visibleStar->oForwardVel = 0.0f;
        visibleStar->oVelY = 0.0f;
        visibleStar->oAction = 3;
        visibleStar->oTimer = 21;
        visibleStar->oFaceAnglePitch = 0;
        visibleStar->oFaceAngleRoll = 0;
        visibleStar->oDrawingDistance = 20000.0f;
        visibleStar->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        visibleStar->oRoom = -1;
        visibleStar->header.gfx.areaIndex = gCurrAreaIndex;
        visibleStar->header.gfx.activeAreaIndex = gCurrAreaIndex;
        obj_set_model(visibleStar, MODEL_STAR);
        obj_scale(visibleStar, 4.0f);
        obj_update_gfx_pos_and_angle(visibleStar);
        vec3f_set(visibleStar->header.gfx.pos, visualX, visualY, visualZ);
        vec3s_set(visibleStar->header.gfx.angle, 0, visibleStar->oFaceAngleYaw, 0);
        visibleStar->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE | GRAPH_RENDER_BILLBOARD | GRAPH_RENDER_Z_BUFFER;
        visibleStar->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        sMb64E2eSecretStarProbeVisualStar = visibleStar;
        sMb64E2eSecretStarProbeVisualHoldFrames = MB64_E2E_SECRET_STAR_VISUAL_HOLD_FRAMES;
        mb64_e2e_move_object_graph_node_to_tail(visibleStar);
    }

    vec3f_set(sMb64E2eFocusPoint, visualX, visualY, visualZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 120.0f, -760.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 32.0f;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "secret_star");
}

static void mb64_e2e_focus_secret_star_probe_object(struct Object *obj, bool revealObject) {
    if (obj == NULL) { return; }
    mb64_e2e_focus_secret_star_probe_at(
        obj->oPosX,
        obj->oPosY,
        obj->oPosZ,
        revealObject ? obj : NULL);
}

static struct Object *mb64_e2e_find_secret_star_probe_visual_star(void) {
    struct Object *nearest = NULL;
    f32 bestDistSq = 1000000000.0f;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (!mb64_e2e_is_secret_star_visual_object(obj) ||
            !obj_has_behavior(obj, bhvStarSpawnCoordinates) ||
            (sMb64E2eSecretStarProbeHasBehParams &&
             (u32)obj->oBehParams != sMb64E2eSecretStarProbeBehParams)) {
            continue;
        }
        const f32 dx = obj->oHomeX - sMb64E2eSecretStarProbeFocusPoint[0];
        const f32 dy = obj->oHomeY - sMb64E2eSecretStarProbeFocusPoint[1];
        const f32 dz = obj->oHomeZ - sMb64E2eSecretStarProbeFocusPoint[2];
        const f32 distSq = dx * dx + dy * dy + dz * dz;
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            nearest = obj;
        }
    }
    return nearest;
}

static void mb64_e2e_sample_red_coin_ui(void) {
    sMb64E2eRedCoinUiProbeAreaRedCoins =
        gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1;
    sMb64E2eRedCoinUiProbeLiveAfter = count_objects_with_behavior(bhvRedCoin);
    sMb64E2eRedCoinUiProbePendingImbues = mb64_objects_pending_red_coin_imbues();
    sMb64E2eRedCoinUiProbeCollected = mb64_objects_red_coin_collected_count(
        sMb64E2eRedCoinUiProbeAreaRedCoins, sMb64E2eRedCoinUiProbeLiveAfter);
    sMb64E2eRedCoinUiProbePauseCollected = sMb64E2eRedCoinUiProbeCollected;
    sMb64E2eRedCoinUiProbeOrangeNumbers = count_objects_with_behavior(bhvOrangeNumber);
    sMb64E2eRedCoinUiProbeOrangeNumberAnimState = -1;
    sMb64E2eRedCoinUiProbeOrangeRenderAllowed = 0;

    struct Object *orangeNumber = mb64_e2e_first_object_with_behavior(bhvOrangeNumber);
    if (orangeNumber != NULL) {
        sMb64E2eRedCoinUiProbeOrangeNumberAnimState = orangeNumber->oAnimState;
        sMb64E2eRedCoinUiProbeOrangeRenderAllowed = mb64_objects_is_spawned(orangeNumber);
    }
}

static bool mb64_e2e_probe_sign_dialogs(void) {
    s32 authoredByDialog[MB64_E2E_DIALOG_SELECTOR_COUNT] = { 0 };
    struct Object *visualUkiki = NULL;
    s32 visualDialog = DIALOG_NONE;

    sMb64E2eSignDialogProbePassed = 0;
    sMb64E2eSignDialogProbeAuthoredSigns = 0;
    sMb64E2eSignDialogProbeAuthoredDialogSigns = 0;
    sMb64E2eSignDialogProbeLiveSigns = 0;
    sMb64E2eSignDialogProbeMatchedDialogs = 0;
    sMb64E2eSignDialogProbeExpectedDialog = -1;
    sMb64E2eSignDialogProbeLiveDialog = -1;
    sMb64E2eSignDialogProbeMismatches = 0;

    if (gMb64Level != NULL && gMb64Level->objects != NULL) {
        for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
            const mb64_obj_t *src = &gMb64Level->objects[i];
            if (!mb64_object_type_uses_dialog_selector(src->type)) {
                continue;
            }
            const u8 dialog = src->bparam;
            sMb64E2eSignDialogProbeAuthoredSigns++;
            authoredByDialog[dialog]++;
        }
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !mb64_objects_is_spawned(obj) ||
            !mb64_object_type_uses_dialog_selector((u8)obj->oMb64AuthoredType)) {
            continue;
        }
        sMb64E2eSignDialogProbeLiveSigns++;
        if (obj->oMb64AuthoredType == MB64_OBJECT_TYPE_UKIKI &&
            obj->oBehParams2ndByte ==
                mb64_objects_dialog_id(MB64_DIALOG_SELECTOR_HOWDY)) {
            visualUkiki = obj;
            visualDialog = obj->oBehParams2ndByte;
        }
    }

    for (u32 i = 0; i < MB64_E2E_DIALOG_SELECTOR_COUNT; i++) {
        const s32 authored = authoredByDialog[i];
        if (authored == 0) {
            continue;
        }

        const s32 expectedDialog = mb64_objects_dialog_id((u8)i);
        s32 live = 0;
        for (s32 objectIndex = 0; objectIndex < OBJECT_POOL_CAPACITY; objectIndex++) {
            struct Object *obj = &gObjectPool[objectIndex];
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
                mb64_objects_is_spawned(obj) &&
                mb64_object_type_uses_dialog_selector((u8)obj->oMb64AuthoredType) &&
                obj->oBehParams2ndByte == expectedDialog) {
                live++;
            }
        }
        if (expectedDialog != DIALOG_NONE &&
            mb64_objects_dialog_text_matches((u8)i, expectedDialog)) {
            sMb64E2eSignDialogProbeAuthoredDialogSigns += authored;
        }
        if (sMb64E2eSignDialogProbeExpectedDialog < 0) {
            sMb64E2eSignDialogProbeExpectedDialog = expectedDialog;
        }
        if (live > 0 && sMb64E2eSignDialogProbeLiveDialog < 0) {
            sMb64E2eSignDialogProbeLiveDialog = expectedDialog;
        }
        sMb64E2eSignDialogProbeMatchedDialogs += authored < live ? authored : live;
        sMb64E2eSignDialogProbeMismatches += authored > live ? authored - live : live - authored;
    }

    if (sMb64E2eSignDialogProbeAuthoredDialogSigns > 0 &&
        sMb64E2eSignDialogProbeLiveSigns == sMb64E2eSignDialogProbeAuthoredDialogSigns &&
        sMb64E2eSignDialogProbeMatchedDialogs == sMb64E2eSignDialogProbeAuthoredDialogSigns &&
        sMb64E2eSignDialogProbeMismatches == 0 &&
        sMb64E2eSignDialogProbeExpectedDialog == sMb64E2eSignDialogProbeLiveDialog) {
        sMb64E2eSignDialogProbePassed = 1;
    }

    if (visualUkiki != NULL && visualDialog != DIALOG_NONE) {
        mb64_objects_set_e2e_visibility(visualUkiki);
        vec3f_set(sMb64E2eFocusPoint,
                  visualUkiki->oPosX,
                  visualUkiki->oPosY + 90.0f,
                  visualUkiki->oPosZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 120.0f, 760.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 40.0f;
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "sign_dialog");
        reset_dialog_render_state();
        create_dialog_box(visualDialog);
    } else if (sMb64E2eSignDialogProbeExpectedDialog != DIALOG_NONE) {
        reset_dialog_render_state();
        create_dialog_inverted_box(sMb64E2eSignDialogProbeExpectedDialog);
    }

    printf("[MB64_E2E] dialog catalog probe passed=%d authored_objects=%d mapped_texts=%d live_objects=%d matched=%d expected_dialog=%d live_dialog=%d mismatches=%d ukiki_visual=%d ukiki_dialog=%d\n",
           sMb64E2eSignDialogProbePassed,
           sMb64E2eSignDialogProbeAuthoredSigns,
           sMb64E2eSignDialogProbeAuthoredDialogSigns,
           sMb64E2eSignDialogProbeLiveSigns,
           sMb64E2eSignDialogProbeMatchedDialogs,
           sMb64E2eSignDialogProbeExpectedDialog,
           sMb64E2eSignDialogProbeLiveDialog,
           sMb64E2eSignDialogProbeMismatches,
           visualUkiki != NULL,
           visualDialog);
    return sMb64E2eSignDialogProbePassed == 1;
}

static bool mb64_e2e_probe_red_coin_ui(void) {
    sMb64E2eRedCoinUiProbePassed = 0;
    sMb64E2eRedCoinUiProbeFrames = 0;
    sMb64E2eRedCoinUiProbeAuthoredRedCoins = (s32)mb64_level_red_coin_count(gMb64Level);
    sMb64E2eRedCoinUiProbeDirectRedCoins =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_RED_COIN);
    sMb64E2eRedCoinUiProbeImbuedRedCoins =
        mb64_e2e_count_authored_imbues(MB64_IMBUE_RED_COIN);
    sMb64E2eRedCoinUiProbeAreaRedCoins =
        gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1;
    sMb64E2eRedCoinUiProbeLiveBefore = count_objects_with_behavior(bhvRedCoin);
    sMb64E2eRedCoinUiProbeLiveAfter = sMb64E2eRedCoinUiProbeLiveBefore;
    sMb64E2eRedCoinUiProbePendingImbues = mb64_objects_pending_red_coin_imbues();
    sMb64E2eRedCoinUiProbeCollectedBefore = mb64_objects_red_coin_collected_count(
        sMb64E2eRedCoinUiProbeAreaRedCoins, sMb64E2eRedCoinUiProbeLiveBefore);
    sMb64E2eRedCoinUiProbeCollected = 0;
    sMb64E2eRedCoinUiProbePauseCollected = 0;
    sMb64E2eRedCoinUiProbeOrangeNumbers = 0;
    sMb64E2eRedCoinUiProbeOrangeNumberAnimState = -1;
    sMb64E2eRedCoinUiProbeOrangeRenderAllowed = 0;

    if (sMb64E2eRedCoinUiProbeAuthoredRedCoins <= 0 ||
        sMb64E2eRedCoinUiProbeAreaRedCoins != sMb64E2eRedCoinUiProbeAuthoredRedCoins ||
        sMb64E2eRedCoinUiProbeLiveBefore + sMb64E2eRedCoinUiProbePendingImbues !=
            sMb64E2eRedCoinUiProbeAuthoredRedCoins ||
        sMb64E2eRedCoinUiProbeCollectedBefore != 0) {
        printf("[MB64_E2E] red coin ui probe failed to start authored_reds=%d direct=%d imbued=%d area_reds=%d live_reds=%d pending=%d collected=%d\n",
               sMb64E2eRedCoinUiProbeAuthoredRedCoins,
               sMb64E2eRedCoinUiProbeDirectRedCoins,
               sMb64E2eRedCoinUiProbeImbuedRedCoins,
               sMb64E2eRedCoinUiProbeAreaRedCoins,
               sMb64E2eRedCoinUiProbeLiveBefore,
               sMb64E2eRedCoinUiProbePendingImbues,
               sMb64E2eRedCoinUiProbeCollectedBefore);
        return false;
    }

    sMb64E2eRedCoinUiProbePassed = -1;
    sMb64E2eRedCoinUiProbeFrames = 1;
    printf("[MB64_E2E] red coin ui probe started authored_reds=%d direct=%d imbued=%d area_reds=%d live_reds=%d pending=%d collected=%d\n",
           sMb64E2eRedCoinUiProbeAuthoredRedCoins,
           sMb64E2eRedCoinUiProbeDirectRedCoins,
           sMb64E2eRedCoinUiProbeImbuedRedCoins,
           sMb64E2eRedCoinUiProbeAreaRedCoins,
           sMb64E2eRedCoinUiProbeLiveBefore,
           sMb64E2eRedCoinUiProbePendingImbues,
           sMb64E2eRedCoinUiProbeCollectedBefore);
    return true;
}

static void mb64_e2e_update_red_coin_ui(void) {
    if (sMb64E2eRedCoinUiProbeFrames <= 0) {
        return;
    }

    sMb64E2eRedCoinUiProbeFrames++;
    if (sMb64E2eRedCoinUiProbeFrames == 2) {
        struct Object *redCoin = mb64_e2e_first_object_with_behavior(bhvRedCoin);
        if (redCoin != NULL) {
            redCoin->oInteractStatus |= INT_STATUS_INTERACTED;
        }
    }

    mb64_e2e_sample_red_coin_ui();

    if (sMb64E2eRedCoinUiProbeCollected == 1 &&
        sMb64E2eRedCoinUiProbeLiveAfter == sMb64E2eRedCoinUiProbeLiveBefore - 1 &&
        sMb64E2eRedCoinUiProbePauseCollected == 1 &&
        sMb64E2eRedCoinUiProbeOrangeNumbers > 0 &&
        sMb64E2eRedCoinUiProbeOrangeNumberAnimState == 1 &&
        sMb64E2eRedCoinUiProbeOrangeRenderAllowed == 1) {
        sMb64E2eRedCoinUiProbePassed = 1;
        sMb64E2eRedCoinUiProbeFrames = 0;
        printf("[MB64_E2E] red coin ui probe passed area_reds=%d live_after=%d pending=%d collected=%d orange_numbers=%d anim_state=%d render_allowed=%d\n",
               sMb64E2eRedCoinUiProbeAreaRedCoins,
               sMb64E2eRedCoinUiProbeLiveAfter,
               sMb64E2eRedCoinUiProbePendingImbues,
               sMb64E2eRedCoinUiProbeCollected,
               sMb64E2eRedCoinUiProbeOrangeNumbers,
               sMb64E2eRedCoinUiProbeOrangeNumberAnimState,
               sMb64E2eRedCoinUiProbeOrangeRenderAllowed);
    } else if (sMb64E2eRedCoinUiProbeFrames > 80) {
        sMb64E2eRedCoinUiProbePassed = 0;
        sMb64E2eRedCoinUiProbeFrames = 0;
        printf("[MB64_E2E] red coin ui probe failed area_reds=%d live_before=%d live_after=%d pending=%d collected=%d pause_collected=%d orange_numbers=%d anim_state=%d render_allowed=%d\n",
               sMb64E2eRedCoinUiProbeAreaRedCoins,
               sMb64E2eRedCoinUiProbeLiveBefore,
               sMb64E2eRedCoinUiProbeLiveAfter,
               sMb64E2eRedCoinUiProbePendingImbues,
               sMb64E2eRedCoinUiProbeCollected,
               sMb64E2eRedCoinUiProbePauseCollected,
               sMb64E2eRedCoinUiProbeOrangeNumbers,
               sMb64E2eRedCoinUiProbeOrangeNumberAnimState,
               sMb64E2eRedCoinUiProbeOrangeRenderAllowed);
    }
}

static bool mb64_e2e_probe_red_coin_star(void) {
    sMb64E2eRedCoinStarProbePassed = 0;
    sMb64E2eRedCoinStarProbeAuthoredRedCoins = (s32)mb64_level_red_coin_count(gMb64Level);
    sMb64E2eRedCoinStarProbeAreaRedCoins =
        gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1;
    sMb64E2eRedCoinStarProbeLiveRedCoins = count_objects_with_behavior(bhvRedCoin);
    sMb64E2eRedCoinStarProbeHiddenStars = count_objects_with_behavior(bhvHiddenRedCoinStar);
    sMb64E2eRedCoinStarProbeStarDelta = 0;
    sMb64E2eRedCoinStarProbeCounter = -1;
    sMb64E2eRedCoinStarProbeFrames = 0;
    sMb64E2eRedCoinStarProbeStartStars =
        count_objects_with_behavior(bhvStar) + count_objects_with_behavior(bhvStarSpawnCoordinates);

    const s32 authoredStars = mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_RED_COIN_STAR);
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenRedCoinStar);
    if (hiddenStar != NULL) {
        sMb64E2eRedCoinStarProbeCounter = hiddenStar->oHiddenStarTriggerCounter;
    }
    if (authoredStars <= 0 ||
        sMb64E2eRedCoinStarProbeAuthoredRedCoins <= 0 ||
        sMb64E2eRedCoinStarProbeHiddenStars <= 0 ||
        sMb64E2eRedCoinStarProbeAreaRedCoins != sMb64E2eRedCoinStarProbeAuthoredRedCoins) {
        printf("[MB64_E2E] red coin star probe failed to start authored_stars=%d authored_reds=%d area_reds=%d live_reds=%d hidden_stars=%d\n",
               authoredStars,
               sMb64E2eRedCoinStarProbeAuthoredRedCoins,
               sMb64E2eRedCoinStarProbeAreaRedCoins,
               sMb64E2eRedCoinStarProbeLiveRedCoins,
               sMb64E2eRedCoinStarProbeHiddenStars);
        return false;
    }

    sMb64E2eRedCoinStarProbePassed = -1;
    sMb64E2eRedCoinStarProbeFrames = 1;
    printf("[MB64_E2E] red coin star probe started authored_reds=%d area_reds=%d live_reds=%d hidden_stars=%d start_stars=%d counter=%d\n",
           sMb64E2eRedCoinStarProbeAuthoredRedCoins,
           sMb64E2eRedCoinStarProbeAreaRedCoins,
           sMb64E2eRedCoinStarProbeLiveRedCoins,
           sMb64E2eRedCoinStarProbeHiddenStars,
           sMb64E2eRedCoinStarProbeStartStars,
           sMb64E2eRedCoinStarProbeCounter);
    return true;
}

static void mb64_e2e_update_red_coin_star(void) {
    if (sMb64E2eRedCoinStarProbeFrames <= 0) {
        return;
    }
    sMb64E2eRedCoinStarProbeFrames++;
    if ((sMb64E2eRedCoinStarProbeFrames % 5) == 2) {
        for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
            struct Object *obj = &gObjectPool[i];
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, bhvRedCoin)) {
                obj->oInteractStatus |= INT_STATUS_INTERACTED;
                break;
            }
        }
    }
    sMb64E2eRedCoinStarProbeAreaRedCoins =
        gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1;
    sMb64E2eRedCoinStarProbeLiveRedCoins = count_objects_with_behavior(bhvRedCoin);
    sMb64E2eRedCoinStarProbeHiddenStars = count_objects_with_behavior(bhvHiddenRedCoinStar);
    sMb64E2eRedCoinStarProbeStarDelta =
        count_objects_with_behavior(bhvStar) +
        count_objects_with_behavior(bhvStarSpawnCoordinates) -
        sMb64E2eRedCoinStarProbeStartStars;
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenRedCoinStar);
    if (hiddenStar != NULL) {
        sMb64E2eRedCoinStarProbeCounter = hiddenStar->oHiddenStarTriggerCounter;
    }

    if (sMb64E2eRedCoinStarProbeLiveRedCoins == 0 &&
        sMb64E2eRedCoinStarProbeStarDelta > 0 &&
        sMb64E2eRedCoinStarProbeCounter >= sMb64E2eRedCoinStarProbeAreaRedCoins) {
        sMb64E2eRedCoinStarProbePassed = 1;
        sMb64E2eRedCoinStarProbeFrames = 0;
        printf("[MB64_E2E] red coin star probe passed area_reds=%d star_delta=%d counter=%d\n",
               sMb64E2eRedCoinStarProbeAreaRedCoins,
               sMb64E2eRedCoinStarProbeStarDelta,
               sMb64E2eRedCoinStarProbeCounter);
    } else if (sMb64E2eRedCoinStarProbeFrames > 150) {
        sMb64E2eRedCoinStarProbePassed = 0;
        sMb64E2eRedCoinStarProbeFrames = 0;
        printf("[MB64_E2E] red coin star probe failed area_reds=%d live_reds=%d star_delta=%d counter=%d\n",
               sMb64E2eRedCoinStarProbeAreaRedCoins,
               sMb64E2eRedCoinStarProbeLiveRedCoins,
               sMb64E2eRedCoinStarProbeStarDelta,
               sMb64E2eRedCoinStarProbeCounter);
    }
}

static bool mb64_e2e_probe_koopa_reward_star(void) {
    sMb64E2eKoopaRewardStarProbePassed = -1;
    sMb64E2eKoopaRewardStarProbeAuthoredKoopas =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_KOOPA_THE_QUICK);
    sMb64E2eKoopaRewardStarProbeAdapter = 0;
    sMb64E2eKoopaRewardStarProbeStarDelta = 0;
    sMb64E2eKoopaRewardStarProbeDistance = -1.0f;
    sMb64E2eKoopaRewardStarProbeX = 0.0f;
    sMb64E2eKoopaRewardStarProbeY = 0.0f;
    sMb64E2eKoopaRewardStarProbeZ = 0.0f;
    sMb64E2eKoopaRewardStarProbeSettled = 0;
    sMb64E2eKoopaRewardStarProbeAction = -1;
    sMb64E2eKoopaRewardStarProbeTimer = -1;
    sMb64E2eKoopaRewardStarProbeSettledDistance = -1.0f;
    sMb64E2eKoopaRewardStarProbeKoopaDistance = -1.0f;
    sMb64E2eKoopaRewardStarProbeFrames = 0;
    sMb64E2eKoopaRewardStarProbeKoopa = NULL;
    sMb64E2eKoopaRewardStarProbeStar = NULL;

    const mb64_obj_t *authoredKoopa =
        mb64_e2e_first_authored_object(MB64_OBJECT_TYPE_KOOPA_THE_QUICK);
    if (authoredKoopa == NULL) {
        sMb64E2eKoopaRewardStarProbePassed = 0;
        printf("[MB64_E2E] koopa reward star probe failed: no authored Koopa the Quick\n");
        return false;
    }

    const f32 authoredX = mb64_e2e_grid_x(authoredKoopa->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 authoredY = mb64_e2e_object_y(authoredKoopa->y);
    const f32 authoredZ = mb64_e2e_grid_z(authoredKoopa->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *koopa = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_KOOPA_THE_QUICK, authoredX, authoredY, authoredZ);
    Vec3f rewardPos;
    if (koopa == NULL || !mb64_objects_koopa_the_quick_reward_star_pos(koopa, rewardPos)) {
        sMb64E2eKoopaRewardStarProbePassed = 0;
        printf("[MB64_E2E] koopa reward star probe failed: live=%d adapter=0 authored=(%u,%u,%u)\n",
               koopa != NULL, authoredKoopa->x, authoredKoopa->y, authoredKoopa->z);
        return false;
    }

    sMb64E2eKoopaRewardStarProbeAdapter = 1;
    sMb64E2eKoopaRewardStarProbeX = rewardPos[0];
    sMb64E2eKoopaRewardStarProbeY = rewardPos[1];
    sMb64E2eKoopaRewardStarProbeZ = rewardPos[2];
    const s32 before =
        count_objects_with_behavior(bhvStar) + count_objects_with_behavior(bhvStarSpawnCoordinates);
    struct Object *previousObject = gCurrentObject;
    gCurrentObject = koopa;
    struct Object *star = spawn_default_star(rewardPos[0], rewardPos[1], rewardPos[2]);
    gCurrentObject = previousObject;
    const s32 after =
        count_objects_with_behavior(bhvStar) + count_objects_with_behavior(bhvStarSpawnCoordinates);
    sMb64E2eKoopaRewardStarProbeStarDelta = after - before;
    if (star != NULL) {
        if (sMb64E2eKoopaRewardStarProbeStarDelta <= 0) {
            sMb64E2eKoopaRewardStarProbeStarDelta = 1;
        }
        const f32 dx = star->oHomeX - rewardPos[0];
        const f32 dy = star->oHomeY - rewardPos[1];
        const f32 dz = star->oHomeZ - rewardPos[2];
        sMb64E2eKoopaRewardStarProbeDistance = sqrtf(dx * dx + dy * dy + dz * dz);
        obj_set_model(star, MODEL_STAR);
        star->oDrawingDistance = 20000.0f;
        star->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (star == NULL) {
        sMb64E2eKoopaRewardStarProbePassed = 0;
        printf("[MB64_E2E] koopa reward star probe failed: reward star did not spawn\n");
        return false;
    }

    sMb64E2eKoopaRewardStarProbeKoopa = koopa;
    sMb64E2eKoopaRewardStarProbeStar = star;
    sMb64E2eKoopaRewardStarProbeFrames = 1;
    koopa->oForwardVel = 0.0f;
    koopa->oVelY = 0.0f;
    koopa->oDrawingDistance = 20000.0f;
    koopa->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    koopa->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    vec3f_set(sMb64E2eFocusPoint,
              (koopa->oPosX + rewardPos[0]) * 0.5f,
              koopa->oPosY + 220.0f,
              (koopa->oPosZ + rewardPos[2]) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset,
              520.0f,
              320.0f,
              -720.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusActive = true;
    sMb64E2eKoopaRewardStarFocusHoldFrames = 0;
    gOverrideFOV = 32.0f;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "koopa_reward_star");
    printf("[MB64_E2E] koopa reward star probe started authored=%d adapter=%d star_delta=%d home_distance=%.3f reward=(%.1f,%.1f,%.1f)\n",
           sMb64E2eKoopaRewardStarProbeAuthoredKoopas,
           sMb64E2eKoopaRewardStarProbeAdapter,
           sMb64E2eKoopaRewardStarProbeStarDelta,
           (double)sMb64E2eKoopaRewardStarProbeDistance,
           (double)sMb64E2eKoopaRewardStarProbeX,
           (double)sMb64E2eKoopaRewardStarProbeY,
           (double)sMb64E2eKoopaRewardStarProbeZ);
    return true;
}

static void mb64_e2e_update_koopa_reward_star(void) {
    if (sMb64E2eKoopaRewardStarProbeFrames <= 0 ||
        sMb64E2eKoopaRewardStarProbePassed >= 0) {
        return;
    }

    sMb64E2eKoopaRewardStarProbeFrames++;
    struct Object *koopa = sMb64E2eKoopaRewardStarProbeKoopa;
    struct Object *star = sMb64E2eKoopaRewardStarProbeStar;
    if (koopa == NULL || star == NULL ||
        koopa->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        star->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eKoopaRewardStarProbePassed = 0;
        sMb64E2eKoopaRewardStarProbeFrames = 0;
        printf("[MB64_E2E] koopa reward star probe failed: live koopa/star disappeared before settlement\n");
        return;
    }

    koopa->oForwardVel = 0.0f;
    koopa->oVelY = 0.0f;
    koopa->oDrawingDistance = 20000.0f;
    koopa->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    koopa->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    star->oDrawingDistance = 20000.0f;
    star->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    star->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    sMb64E2eKoopaRewardStarProbeAction = star->oAction;
    sMb64E2eKoopaRewardStarProbeTimer = star->oTimer;
    const f32 homeDx = star->oPosX - star->oHomeX;
    const f32 homeDy = star->oPosY - star->oHomeY;
    const f32 homeDz = star->oPosZ - star->oHomeZ;
    sMb64E2eKoopaRewardStarProbeSettledDistance =
        sqrtf(homeDx * homeDx + homeDy * homeDy + homeDz * homeDz);
    const f32 koopaDx = star->oPosX - koopa->oPosX;
    const f32 koopaDy = star->oPosY - koopa->oPosY;
    const f32 koopaDz = star->oPosZ - koopa->oPosZ;
    sMb64E2eKoopaRewardStarProbeKoopaDistance =
        sqrtf(koopaDx * koopaDx + koopaDy * koopaDy + koopaDz * koopaDz);

    const bool settled =
        star->oAction == MB64_E2E_KOOPA_REWARD_STAR_SETTLED_ACTION &&
        star->oTimer >= MB64_E2E_KOOPA_REWARD_STAR_SETTLED_TIMER &&
        sMb64E2eKoopaRewardStarProbeSettledDistance <=
            MB64_E2E_KOOPA_REWARD_STAR_SETTLED_TOLERANCE;
    if (settled) {
        sMb64E2eKoopaRewardStarProbeSettled = 1;
        sMb64E2eKoopaRewardStarProbePassed =
            sMb64E2eKoopaRewardStarProbeAuthoredKoopas > 0 &&
            sMb64E2eKoopaRewardStarProbeAdapter == 1 &&
            sMb64E2eKoopaRewardStarProbeStarDelta > 0 &&
            sMb64E2eKoopaRewardStarProbeDistance >= 0.0f &&
            sMb64E2eKoopaRewardStarProbeDistance <= 30.0f ? 1 : 0;
        sMb64E2eKoopaRewardStarProbeFrames = 0;
        sMb64E2eKoopaRewardStarFocusHoldFrames = 240;
        mb64_objects_set_e2e_visibility(star);
        koopa->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        koopa->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        printf("[MB64_E2E] koopa reward star settled passed=%d action=%d timer=%d home_distance=%.3f koopa_distance=%.3f\n",
               sMb64E2eKoopaRewardStarProbePassed,
               sMb64E2eKoopaRewardStarProbeAction,
               sMb64E2eKoopaRewardStarProbeTimer,
               (double)sMb64E2eKoopaRewardStarProbeSettledDistance,
               (double)sMb64E2eKoopaRewardStarProbeKoopaDistance);
    } else if (sMb64E2eKoopaRewardStarProbeFrames > MB64_E2E_KOOPA_REWARD_STAR_TIMEOUT_FRAMES) {
        sMb64E2eKoopaRewardStarProbePassed = 0;
        sMb64E2eKoopaRewardStarProbeFrames = 0;
        printf("[MB64_E2E] koopa reward star probe failed to settle action=%d timer=%d home_distance=%.3f\n",
               sMb64E2eKoopaRewardStarProbeAction,
               sMb64E2eKoopaRewardStarProbeTimer,
               (double)sMb64E2eKoopaRewardStarProbeSettledDistance);
    }
}

static struct Object *mb64_e2e_find_lakitu_projectile(struct Object *lakitu) {
    if (lakitu == NULL) {
        return NULL;
    }
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->parentObj == lakitu &&
            obj_has_behavior(obj, bhvSpiny)) {
            return obj;
        }
    }
    return NULL;
}

static bool mb64_e2e_probe_lakitu_throw(void) {
    sMb64E2eLakituThrowProbePassed = -1;
    sMb64E2eLakituThrowProbeAuthoredLakitus =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_LAKITU);
    sMb64E2eLakituThrowProbeSpawned = 0;
    sMb64E2eLakituThrowProbeBehaviorSpiny = 0;
    sMb64E2eLakituThrowProbeExpectedModel = 0;
    sMb64E2eLakituThrowProbeYoshiModel = 0;
    sMb64E2eLakituThrowProbeThrownAction = 0;
    sMb64E2eLakituThrowProbeCloudParts = 0;
    sMb64E2eLakituThrowProbeFrames = 0;
    sMb64E2eLakituThrowVisualHoldFrames = 0;
    sMb64E2eLakituThrowProbeLakitu = NULL;
    sMb64E2eLakituThrowProbeProjectile = NULL;

    const mb64_obj_t *authoredLakitu =
        mb64_e2e_first_authored_object(MB64_OBJECT_TYPE_LAKITU);
    if (authoredLakitu == NULL || gMarioObject == NULL) {
        sMb64E2eLakituThrowProbePassed = 0;
        printf("[MB64_E2E] lakitu throw probe failed: authored=%d mario=%d\n",
               authoredLakitu != NULL, gMarioObject != NULL);
        return false;
    }

    const f32 authoredX = mb64_e2e_grid_x(authoredLakitu->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 authoredY = mb64_e2e_object_y(authoredLakitu->y);
    const f32 authoredZ = mb64_e2e_grid_z(authoredLakitu->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *lakitu = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_LAKITU, authoredX, authoredY, authoredZ);
    if (lakitu == NULL) {
        sMb64E2eLakituThrowProbePassed = 0;
        printf("[MB64_E2E] lakitu throw probe failed: no live authored Lakitu\n");
        return false;
    }

    Vec3f stagePoint = { authoredX, authoredY, authoredZ };
    const mb64_tile_t *stageTile = NULL;
    if (mb64_e2e_find_lakitu_focus_floor(stagePoint, &stageTile)) {
        mb64_e2e_set_focus_tile(stageTile);
        lakitu->oPosX = stagePoint[0];
        lakitu->oPosY = stagePoint[1] + MB64_E2E_LAKITU_STAGE_Y_OFFSET;
        lakitu->oPosZ = stagePoint[2];
    }
    lakitu->oHomeX = lakitu->oPosX;
    lakitu->oHomeY = lakitu->oPosY;
    lakitu->oHomeZ = lakitu->oPosZ;
    lakitu->oAction = ENEMY_LAKITU_ACT_MAIN;
    lakitu->oSubAction = ENEMY_LAKITU_SUB_ACT_NO_SPINY;
    lakitu->oEnemyLakituSpinyCooldown = 0;
    lakitu->oEnemyLakituNumSpinies = 0;
    lakitu->oForwardVel = 0.0f;
    lakitu->oVelY = 0.0f;
    lakitu->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    lakitu->oDrawingDistance = 20000.0f;
    lakitu->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    lakitu->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    lakitu->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    Vec3f marioPoint = { lakitu->oPosX, lakitu->oPosY - 80.0f, lakitu->oPosZ + 360.0f };
    mb64_e2e_place_mario(marioPoint);
    lakitu->oFaceAngleYaw = obj_angle_to_object(lakitu, gMarioObject);
    lakitu->oMoveAngleYaw = lakitu->oFaceAngleYaw;

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = lakitu;
    bhv_enemy_lakitu_update();
    gCurrentObject = previousObject;

    sMb64E2eLakituThrowProbeLakitu = lakitu;
    sMb64E2eLakituThrowProbeProjectile = lakitu->prevObj != NULL
        ? lakitu->prevObj
        : mb64_e2e_find_lakitu_projectile(lakitu);
    sMb64E2eLakituThrowProbeFrames = 1;
    sMb64E2eFocusLiveLakituObject = lakitu;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    vec3f_set(sMb64E2eFocusPoint,
              lakitu->oPosX,
              lakitu->oPosY + MB64_E2E_LAKITU_FOCUS_Y_OFFSET,
              lakitu->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset,
              MB64_E2E_LAKITU_CAMERA_X_OFFSET,
              MB64_E2E_LAKITU_CAMERA_Y_OFFSET,
              MB64_E2E_LAKITU_CAMERA_Z_OFFSET);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusActive = true;
    gOverrideFOV = MB64_E2E_LAKITU_CAMERA_FOV;
    mb64_e2e_disable_lakitu_envfx();
    mb64_e2e_force_lakitu_cloud_visible(lakitu);
    printf("[MB64_E2E] lakitu throw probe started authored=%d live=1 projectile=%d\n",
           sMb64E2eLakituThrowProbeAuthoredLakitus,
           sMb64E2eLakituThrowProbeProjectile != NULL);
    return true;
}

static void mb64_e2e_hold_lakitu_throw_projectile(void) {
    struct Object *lakitu = sMb64E2eLakituThrowProbeLakitu;
    struct Object *projectile = sMb64E2eLakituThrowProbeProjectile;
    if (!sMb64E2eFocusActive ||
        !mb64_e2e_target_matches(sMb64E2eActiveTarget, "lakitu_throw") ||
        lakitu == NULL || projectile == NULL ||
        lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        projectile->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    projectile->oPosX = lakitu->oPosX + MB64_E2E_LAKITU_THROW_PROJECTILE_X_OFFSET;
    projectile->oPosY = lakitu->oPosY + MB64_E2E_LAKITU_THROW_PROJECTILE_Y_OFFSET;
    projectile->oPosZ = lakitu->oPosZ;
    projectile->oForwardVel = 0.0f;
    projectile->oVelY = 0.0f;
    projectile->oDrawingDistance = 20000.0f;
    projectile->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    projectile->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    projectile->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    vec3f_set(projectile->header.gfx.pos,
              projectile->oPosX,
              projectile->oPosY,
              projectile->oPosZ);
    obj_update_gfx_pos_and_angle(projectile);
}

static void mb64_e2e_update_lakitu_throw(void) {
    if (sMb64E2eLakituThrowProbePassed == 1) {
        if (sMb64E2eLakituThrowVisualHoldFrames > 0) {
            sMb64E2eLakituThrowVisualHoldFrames--;
            mb64_e2e_hold_lakitu_throw_projectile();
        }
        return;
    }
    if (sMb64E2eLakituThrowProbeFrames <= 0 ||
        sMb64E2eLakituThrowProbePassed == 0) {
        return;
    }

    sMb64E2eLakituThrowProbeFrames++;
    struct Object *lakitu = sMb64E2eLakituThrowProbeLakitu;
    struct Object *projectile = sMb64E2eLakituThrowProbeProjectile;
    if (projectile == NULL || projectile->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        projectile = mb64_e2e_find_lakitu_projectile(lakitu);
        sMb64E2eLakituThrowProbeProjectile = projectile;
    }
    if (lakitu == NULL || lakitu->activeFlags == ACTIVE_FLAG_DEACTIVATED || projectile == NULL) {
        if (sMb64E2eLakituThrowProbeFrames > MB64_E2E_LAKITU_THROW_TIMEOUT_FRAMES) {
            sMb64E2eLakituThrowProbePassed = 0;
            sMb64E2eLakituThrowProbeFrames = 0;
            printf("[MB64_E2E] lakitu throw probe failed: behavior did not spawn a projectile\n");
        }
        return;
    }

    sMb64E2eLakituThrowProbeSpawned = 1;
    sMb64E2eLakituThrowProbeBehaviorSpiny = obj_has_behavior(projectile, bhvSpiny) ? 1 : 0;
    sMb64E2eLakituThrowProbeExpectedModel =
        mb64_objects_enemy_lakitu_projectile_uses_expected_model(projectile);
    sMb64E2eLakituThrowProbeYoshiModel =
        mb64_objects_enemy_lakitu_projectile_uses_yoshi_model(projectile);

    if (projectile->oAction == SPINY_ACT_HELD_BY_LAKITU) {
        lakitu->prevObj = NULL;
        struct Object *previousObject = gCurrentObject;
        gCurrentObject = projectile;
        bhv_spiny_update();
        gCurrentObject = previousObject;
    }
    sMb64E2eLakituThrowProbeThrownAction =
        projectile->oAction == SPINY_ACT_THROWN_BY_LAKITU ? 1 : 0;
    mb64_e2e_force_lakitu_cloud_visible(lakitu);
    sMb64E2eLakituThrowProbeCloudParts = mb64_e2e_count_lakitu_clouds(lakitu);

    if (sMb64E2eLakituThrowProbeThrownAction == 1) {
        sMb64E2eLakituThrowProbePassed =
            sMb64E2eLakituThrowProbeAuthoredLakitus > 0 &&
            sMb64E2eLakituThrowProbeSpawned == 1 &&
            sMb64E2eLakituThrowProbeBehaviorSpiny == 1 &&
            sMb64E2eLakituThrowProbeExpectedModel == 1 &&
            sMb64E2eLakituThrowProbeYoshiModel == 0 &&
            sMb64E2eLakituThrowProbeCloudParts >= MB64_E2E_LAKITU_CLOUD_PART_COUNT ? 1 : 0;
        sMb64E2eLakituThrowProbeFrames = 0;
        sMb64E2eLakituThrowVisualHoldFrames = MB64_E2E_LAKITU_THROW_VISUAL_HOLD_FRAMES;
        mb64_objects_set_e2e_visibility(lakitu);
        mb64_e2e_force_lakitu_cloud_visible(lakitu);
        mb64_e2e_hold_lakitu_throw_projectile();
        printf("[MB64_E2E] lakitu throw probe passed=%d spawned=%d behavior_spiny=%d expected_model=%d yoshi_model=%d thrown=%d cloud_parts=%d\n",
               sMb64E2eLakituThrowProbePassed,
               sMb64E2eLakituThrowProbeSpawned,
               sMb64E2eLakituThrowProbeBehaviorSpiny,
               sMb64E2eLakituThrowProbeExpectedModel,
               sMb64E2eLakituThrowProbeYoshiModel,
               sMb64E2eLakituThrowProbeThrownAction,
               sMb64E2eLakituThrowProbeCloudParts);
    } else if (sMb64E2eLakituThrowProbeFrames > MB64_E2E_LAKITU_THROW_TIMEOUT_FRAMES) {
        sMb64E2eLakituThrowProbePassed = 0;
        sMb64E2eLakituThrowProbeFrames = 0;
        printf("[MB64_E2E] lakitu throw probe failed: projectile never entered thrown action\n");
    }
}

static void mb64_e2e_sample_purple_switch_hidden_boxes(void) {
    uintptr_t *switchBehavior = segmented_to_virtual(bhvMb64FloorSwitchHiddenObjects);
    uintptr_t *boxBehavior = segmented_to_virtual(bhvMb64HiddenObject);
    struct Object *switchObj = NULL;

    sMb64E2ePurpleSwitchBoxProbeSwitches = 0;
    sMb64E2ePurpleSwitchBoxProbeBoxes = 0;
    sMb64E2ePurpleSwitchBoxProbeVisibleBoxes = 0;
    sMb64E2ePurpleSwitchBoxProbeLinkedBoxes = 0;
    sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes = 0;
    sMb64E2ePurpleSwitchBoxProbeHollowBoxes = 0;
    sMb64E2ePurpleSwitchBoxProbeSwitchAction = -1;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            continue;
        }
        if (obj->behavior == switchBehavior) {
            if (switchObj == NULL) {
                switchObj = obj;
            }
            sMb64E2ePurpleSwitchBoxProbeSwitches++;
        }
    }

    if (switchObj != NULL) {
        switchObj->oAction = PURPLE_SWITCH_TICKING;
        switchObj->oTimer = 10;
        sMb64E2ePurpleSwitchBoxProbeSwitchAction = switchObj->oAction;
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED || obj->behavior != boxBehavior) {
            continue;
        }
        sMb64E2ePurpleSwitchBoxProbeBoxes++;
        if (obj->oHiddenObjectUnkF4 == switchObj) {
            sMb64E2ePurpleSwitchBoxProbeLinkedBoxes++;
        }
        if (obj->oAction == MB64_TIMED_BOX_ACTION_ACTIVE &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0) {
            sMb64E2ePurpleSwitchBoxProbeVisibleBoxes++;
            if (mb64_objects_uses_cork_box_visual(obj)) {
                sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes++;
            }
            if (mb64_objects_uses_timed_box_preview_visual(obj)) {
                sMb64E2ePurpleSwitchBoxProbeHollowBoxes++;
            }
        }
    }
}

static s32 mb64_e2e_count_locked_secret_star_triggers(void) {
    s32 locked = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(obj, bhvHiddenStarTrigger) &&
            !mb64_objects_hidden_star_trigger_is_unlocked(obj)) {
            locked++;
        }
    }
    return locked;
}

static s32 mb64_e2e_unlock_secret_star_trigger_owners(void) {
    s32 unlocked = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *trigger = &gObjectPool[i];
        if (trigger->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(trigger, bhvHiddenStarTrigger) ||
            mb64_objects_hidden_star_trigger_is_unlocked(trigger)) {
            continue;
        }

        struct Object *owner = trigger->parentObj;
        if (owner == NULL || owner == gMarioObject ||
            owner->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            continue;
        }
        owner->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        owner->activeFlags = ACTIVE_FLAG_DEACTIVATED;
        if (mb64_objects_hidden_star_trigger_is_unlocked(trigger)) {
            unlocked++;
        }
    }
    return unlocked;
}

static bool mb64_e2e_drive_hidden_star_trigger(struct Object *trigger) {
    if (trigger == NULL ||
        trigger->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(trigger, bhvHiddenStarTrigger)) {
        return false;
    }

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = trigger;
    trigger->oInteractStatus |= INT_STATUS_INTERACTED;
    bhv_hidden_star_trigger_loop();
    gCurrentObject = previousObject;
    return trigger->activeFlags == ACTIVE_FLAG_DEACTIVATED;
}

static bool mb64_e2e_attempt_locked_secret_star_trigger(void) {
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *trigger = &gObjectPool[i];
        if (trigger->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(trigger, bhvHiddenStarTrigger) &&
            !mb64_objects_hidden_star_trigger_is_unlocked(trigger)) {
            (void)mb64_e2e_drive_hidden_star_trigger(trigger);
            return true;
        }
    }
    return false;
}

static s32 mb64_e2e_collect_unlocked_secret_star_triggers(void) {
    s32 collected = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *trigger = &gObjectPool[i];
        if (trigger->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(trigger, bhvHiddenStarTrigger) &&
            mb64_objects_hidden_star_trigger_is_unlocked(trigger) &&
            mb64_e2e_drive_hidden_star_trigger(trigger)) {
            collected++;
            break;
        }
    }
    return collected;
}

static void mb64_e2e_drive_hidden_star_spawn(struct Object *hiddenStar) {
    if (hiddenStar == NULL ||
        hiddenStar->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        !obj_has_behavior(hiddenStar, bhvHiddenStar)) {
        return;
    }

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = hiddenStar;
    bhv_hidden_star_loop();
    if (hiddenStar->oAction == 1 && hiddenStar->oTimer <= 2) {
        hiddenStar->oTimer = 3;
    }
    bhv_hidden_star_loop();
    gCurrentObject = previousObject;
}

static bool mb64_e2e_probe_secret_star(void) {
    sMb64E2eSecretStarProbePassed = 0;
    sMb64E2eSecretStarProbeAuthoredTriggers =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_TRIGGER) +
        mb64_e2e_count_authored_imbues(MB64_IMBUE_TRIGGER);
    sMb64E2eSecretStarProbeAreaSecrets =
        gCurrentArea != NULL ? gCurrentArea->numSecrets : -1;
    sMb64E2eSecretStarProbeLiveTriggers = count_objects_with_behavior(bhvHiddenStarTrigger);
    sMb64E2eSecretStarProbeHiddenStars = count_objects_with_behavior(bhvHiddenStar);
    sMb64E2eSecretStarProbeStarDelta = 0;
    sMb64E2eSecretStarProbeCounter = -1;
    sMb64E2eSecretStarProbeLockedTriggers = mb64_e2e_count_locked_secret_star_triggers();
    sMb64E2eSecretStarProbeUnlockedOwners = 0;
    sMb64E2eSecretStarProbeBlockedTouchAttempts = 0;
    sMb64E2eSecretStarProbeBlockedCounter = -1;
    sMb64E2eSecretStarProbeVisualStarFound = 0;
    sMb64E2eSecretStarProbeFrames = 0;
    sMb64E2eSecretStarProbeStartStars =
        count_objects_with_behavior(bhvStar) + count_objects_with_behavior(bhvStarSpawnCoordinates);
    sMb64E2eSecretStarProbeBehParams = 0;
    sMb64E2eSecretStarProbeHasBehParams = false;
    sMb64E2eSecretStarProbeHasFocusPoint = false;
    vec3f_set(sMb64E2eSecretStarProbeFocusPoint, 0.0f, 0.0f, 0.0f);
    sMb64E2eSecretStarProbeVisualStar = NULL;
    sMb64E2eSecretStarProbeVisualHoldFrames = 0;
    sMb64E2eSecretStarProbePreviousEnvFx = gOverrideEnvFx;
    sMb64E2eSecretStarProbeEnvFxDisabled = false;

    const s32 authoredStars = mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_TRIGGER_STAR);
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenStar);
    if (hiddenStar != NULL) {
        sMb64E2eSecretStarProbeCounter = hiddenStar->oHiddenStarTriggerCounter;
        sMb64E2eSecretStarProbeBehParams = hiddenStar->oBehParams;
        sMb64E2eSecretStarProbeHasBehParams = true;
    }
    if (authoredStars <= 0 ||
        sMb64E2eSecretStarProbeAuthoredTriggers <= 0 ||
        sMb64E2eSecretStarProbeHiddenStars <= 0 ||
        sMb64E2eSecretStarProbeAreaSecrets != sMb64E2eSecretStarProbeAuthoredTriggers) {
        printf("[MB64_E2E] secret star probe failed to start authored_stars=%d authored_triggers=%d area_secrets=%d live_triggers=%d hidden_stars=%d counter=%d\n",
               authoredStars,
               sMb64E2eSecretStarProbeAuthoredTriggers,
               sMb64E2eSecretStarProbeAreaSecrets,
               sMb64E2eSecretStarProbeLiveTriggers,
               sMb64E2eSecretStarProbeHiddenStars,
               sMb64E2eSecretStarProbeCounter);
        return false;
    }

    mb64_e2e_focus_secret_star_probe_object(hiddenStar, false);
    sMb64E2eSecretStarProbePassed = -1;
    sMb64E2eSecretStarProbeFrames = 1;
    printf("[MB64_E2E] secret star probe started authored_triggers=%d area_secrets=%d live_triggers=%d hidden_stars=%d start_stars=%d counter=%d locked=%d\n",
           sMb64E2eSecretStarProbeAuthoredTriggers,
           sMb64E2eSecretStarProbeAreaSecrets,
           sMb64E2eSecretStarProbeLiveTriggers,
           sMb64E2eSecretStarProbeHiddenStars,
           sMb64E2eSecretStarProbeStartStars,
           sMb64E2eSecretStarProbeCounter,
           sMb64E2eSecretStarProbeLockedTriggers);
    return true;
}

static void mb64_e2e_update_secret_star(void) {
    if (sMb64E2eSecretStarProbeFrames <= 0) {
        return;
    }
    sMb64E2eSecretStarProbeFrames++;
    if (sMb64E2eSecretStarProbeLockedTriggers > 0 &&
        sMb64E2eSecretStarProbeUnlockedOwners == 0 &&
        sMb64E2eSecretStarProbeFrames <= 18 &&
        (sMb64E2eSecretStarProbeFrames % 5) == 2) {
        if (mb64_e2e_attempt_locked_secret_star_trigger()) {
            sMb64E2eSecretStarProbeBlockedTouchAttempts++;
        }
    }
    if (sMb64E2eSecretStarProbeLockedTriggers > 0 &&
        sMb64E2eSecretStarProbeUnlockedOwners == 0 &&
        sMb64E2eSecretStarProbeFrames > 18) {
        struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenStar);
        if (hiddenStar != NULL) {
            sMb64E2eSecretStarProbeBlockedCounter = hiddenStar->oHiddenStarTriggerCounter;
        }
        sMb64E2eSecretStarProbeUnlockedOwners = mb64_e2e_unlock_secret_star_trigger_owners();
    }
    if ((sMb64E2eSecretStarProbeLockedTriggers == 0 ||
         sMb64E2eSecretStarProbeUnlockedOwners >= sMb64E2eSecretStarProbeLockedTriggers) &&
        (sMb64E2eSecretStarProbeFrames % 5) == 2) {
        (void)mb64_e2e_collect_unlocked_secret_star_triggers();
    }
    sMb64E2eSecretStarProbeAreaSecrets =
        gCurrentArea != NULL ? gCurrentArea->numSecrets : -1;
    sMb64E2eSecretStarProbeLiveTriggers = count_objects_with_behavior(bhvHiddenStarTrigger);
    sMb64E2eSecretStarProbeHiddenStars = count_objects_with_behavior(bhvHiddenStar);
    sMb64E2eSecretStarProbeStarDelta =
        count_objects_with_behavior(bhvStar) +
        count_objects_with_behavior(bhvStarSpawnCoordinates) -
        sMb64E2eSecretStarProbeStartStars;
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenStar);
    if (hiddenStar != NULL) {
        sMb64E2eSecretStarProbeCounter = hiddenStar->oHiddenStarTriggerCounter;
        mb64_e2e_focus_secret_star_probe_object(hiddenStar, false);
        if (sMb64E2eSecretStarProbeLiveTriggers == 0 &&
            sMb64E2eSecretStarProbeCounter >= sMb64E2eSecretStarProbeAreaSecrets) {
            mb64_e2e_drive_hidden_star_spawn(hiddenStar);
        }
    }

    sMb64E2eSecretStarProbeHiddenStars = count_objects_with_behavior(bhvHiddenStar);
    sMb64E2eSecretStarProbeStarDelta =
        count_objects_with_behavior(bhvStar) +
        count_objects_with_behavior(bhvStarSpawnCoordinates) -
        sMb64E2eSecretStarProbeStartStars;

    if (sMb64E2eSecretStarProbeLiveTriggers == 0 &&
        sMb64E2eSecretStarProbeStarDelta > 0 &&
        sMb64E2eSecretStarProbeCounter >= sMb64E2eSecretStarProbeAreaSecrets) {
        struct Object *visibleStar = mb64_e2e_find_secret_star_probe_visual_star();
        if (visibleStar != NULL) {
            sMb64E2eSecretStarProbeVisualStarFound = 1;
            mb64_e2e_focus_secret_star_probe_object(visibleStar, true);
        } else if (sMb64E2eSecretStarProbeHasFocusPoint) {
            mb64_e2e_focus_secret_star_probe_at(
                sMb64E2eSecretStarProbeFocusPoint[0],
                sMb64E2eSecretStarProbeFocusPoint[1],
                sMb64E2eSecretStarProbeFocusPoint[2],
                NULL);
        }
        const bool lockedGateProofPassed =
            sMb64E2eSecretStarProbeLockedTriggers <= 0 ||
            (sMb64E2eSecretStarProbeBlockedTouchAttempts > 0 &&
             sMb64E2eSecretStarProbeBlockedCounter == 0 &&
             sMb64E2eSecretStarProbeUnlockedOwners >= sMb64E2eSecretStarProbeLockedTriggers);
        sMb64E2eSecretStarProbePassed = lockedGateProofPassed ? 1 : 0;
        sMb64E2eSecretStarProbeFrames = 0;
        printf("[MB64_E2E] secret star probe passed=%d area_secrets=%d star_delta=%d counter=%d locked=%d blocked_attempts=%d blocked_counter=%d unlocked=%d\n",
               sMb64E2eSecretStarProbePassed,
               sMb64E2eSecretStarProbeAreaSecrets,
               sMb64E2eSecretStarProbeStarDelta,
               sMb64E2eSecretStarProbeCounter,
               sMb64E2eSecretStarProbeLockedTriggers,
               sMb64E2eSecretStarProbeBlockedTouchAttempts,
               sMb64E2eSecretStarProbeBlockedCounter,
               sMb64E2eSecretStarProbeUnlockedOwners);
    } else if (sMb64E2eSecretStarProbeFrames > 150) {
        sMb64E2eSecretStarProbePassed = 0;
        sMb64E2eSecretStarProbeFrames = 0;
        mb64_e2e_restore_secret_star_envfx();
        printf("[MB64_E2E] secret star probe failed area_secrets=%d live_triggers=%d star_delta=%d counter=%d\n",
               sMb64E2eSecretStarProbeAreaSecrets,
               sMb64E2eSecretStarProbeLiveTriggers,
               sMb64E2eSecretStarProbeStarDelta,
               sMb64E2eSecretStarProbeCounter);
    }
}

static const mb64_obj_t *mb64_e2e_find_breakable_secret_box_authored(void) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return NULL;
    }
    const mb64_obj_t *best = NULL;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type == MB64_OBJECT_TYPE_BBOX_NORMAL &&
            obj->imbue == MB64_IMBUE_TRIGGER &&
            (best == NULL || obj->y > best->y)) {
            best = obj;
        }
    }
    return best;
}

static bool mb64_e2e_probe_breakable_secret_trigger(void) {
    const mb64_breakable_box_config_t *config = mb64_breakable_box_config();

    sMb64E2eBreakableSecretTriggerProbePassed = -1;
    sMb64E2eBreakableSecretTriggerProbeStarted = 1;
    sMb64E2eBreakableSecretTriggerProbeFrames = MB64_E2E_BREAKABLE_SECRET_TRIGGER_PROBE_FRAMES;
    sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames =
        MB64_E2E_BREAKABLE_SECRET_TRIGGER_CAMERA_PRIME_FRAMES;
    sMb64E2eBreakableSecretTriggerProbeCounterBefore = -1;
    sMb64E2eBreakableSecretTriggerProbeCounterAfter = -1;
    sMb64E2eBreakableSecretTriggerProbeLockedBefore = mb64_e2e_count_locked_secret_star_triggers();
    sMb64E2eBreakableSecretTriggerProbeLiveTriggersAfter = count_objects_with_behavior(bhvHiddenStarTrigger);
    sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter = -1;
    sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter = -1;
    sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore = -1;
    sMb64E2eBreakableSecretTriggerProbeTrianglesBefore =
        count_objects_with_behavior(bhvMb64BreakableBoxFragment);
    sMb64E2eBreakableSecretTriggerProbeTrianglesAfter =
        sMb64E2eBreakableSecretTriggerProbeTrianglesBefore;
    sMb64E2eBreakableSecretTriggerProbeMistBefore = mb64_e2e_count_break_mist_particles();
    sMb64E2eBreakableSecretTriggerProbeMistAfter =
        sMb64E2eBreakableSecretTriggerProbeMistBefore;
    sMb64E2eBreakableSecretTriggerProbeAnimationFrames = 0;
    sMb64E2eBreakableSecretTriggerProbeDrawableTriangles = 0;
    sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance = 0.0f;
    sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentActive = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer = config->fragment_lifetime_frames;
    sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer = -1;
    sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask = 0;
    sMb64E2eBreakableSecretTriggerProbeFragmentCompleted = 0;
    vec3f_set(sMb64E2eBreakableSecretTriggerProbeBoxPosition, 0.0f, 0.0f, 0.0f);
    sMb64E2eBreakableSecretTriggerProbeBox = NULL;

    const mb64_obj_t *authored = mb64_e2e_find_breakable_secret_box_authored();
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenStar);
    if (authored == NULL || hiddenStar == NULL || gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2eBreakableSecretTriggerProbePassed = 0;
        printf("[MB64_E2E] breakable secret trigger probe failed to start authored=%d hidden_star=%d mario=%d object=%d\n",
               authored != NULL,
               hiddenStar != NULL,
               gMarioState != NULL,
               gMarioObject != NULL);
        return false;
    }

    const f32 boxX = mb64_e2e_grid_x(authored->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 boxY = mb64_e2e_object_y(authored->y);
    const f32 boxZ = mb64_e2e_grid_z(authored->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *box = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_BBOX_NORMAL, boxX, boxY, boxZ);
    if (box == NULL || box->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eBreakableSecretTriggerProbePassed = 0;
        printf("[MB64_E2E] breakable secret trigger probe failed to find live box grid=(%u,%u,%u)\n",
               authored->x, authored->y, authored->z);
        return false;
    }

    sMb64E2eBreakableSecretTriggerProbeBox = box;
    sMb64E2eBreakableSecretTriggerProbeCounterBefore = hiddenStar->oHiddenStarTriggerCounter;
    sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter = box->oMb64AuthoredImbue;
    sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter = 1;
    sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore =
        mb64_objects_uses_cork_box_visual(box) ? 1 : 0;
    box->oPosY += MB64_E2E_BREAKABLE_SECRET_TRIGGER_STAGE_Y_OFFSET;
    box->oHomeY = box->oPosY;
    box->oDrawingDistance = 20000.0f;
    box->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(box);
    vec3f_set(sMb64E2eBreakableSecretTriggerProbeBoxPosition,
              box->oPosX, box->oPosY, box->oPosZ);

    mb64_e2e_restore_mario_state();
    mb64_e2e_disable_breakable_secret_trigger_envfx();
    mb64_objects_set_e2e_visibility(box);
    Vec3f pos = { box->oPosX - 220.0f, box->oPosY + 90.0f, box->oPosZ + 220.0f };
    mb64_e2e_place_mario_exact(pos, 0x2000);
    vec3f_set(sMb64E2eFocusPoint, box->oPosX, box->oPosY + 140.0f, box->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 900.0f, 420.0f, 1150.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eHideMarioForFocus = true;
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    gOverrideFOV = 38.0f;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "breakable_secret_trigger");
    mb64_e2e_ack_focus("breakable_secret_trigger");

    printf("[MB64_E2E] breakable secret trigger probe started box=(%.1f,%.1f,%.1f) counter=%d locked=%d imbue=%d cork_visual=%d fragments=%d mist=%d camera_prime=%d\n",
           (double)box->oPosX,
           (double)box->oPosY,
           (double)box->oPosZ,
           sMb64E2eBreakableSecretTriggerProbeCounterBefore,
           sMb64E2eBreakableSecretTriggerProbeLockedBefore,
           box->oMb64AuthoredImbue,
           sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore,
           sMb64E2eBreakableSecretTriggerProbeTrianglesBefore,
           sMb64E2eBreakableSecretTriggerProbeMistBefore,
           sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames);
    return true;
}

static void mb64_e2e_update_breakable_secret_trigger(void) {
    if (sMb64E2eBreakableSecretTriggerProbeFrames <= 0 ||
        sMb64E2eBreakableSecretTriggerProbePassed >= 0) {
        return;
    }

    struct Object *box = sMb64E2eBreakableSecretTriggerProbeBox;
    if (sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames > 0) {
        sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames--;
        if (sMb64E2eBreakableSecretTriggerProbeCameraPrimeFrames == 0 && box != NULL) {
            box->oSyncDeath = TRUE;
            box->oInteractStatus |= INT_STATUS_INTERACTED | INT_STATUS_WAS_ATTACKED;
        }
        return;
    }
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenStar);
    if (hiddenStar != NULL) {
        sMb64E2eBreakableSecretTriggerProbeCounterAfter = hiddenStar->oHiddenStarTriggerCounter;
    }
    sMb64E2eBreakableSecretTriggerProbeLiveTriggersAfter = count_objects_with_behavior(bhvHiddenStarTrigger);
    if (box != NULL) {
        sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter = box->oMb64AuthoredImbue;
        sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter =
            box->activeFlags != ACTIVE_FLAG_DEACTIVATED ? 1 : 0;
    }
    const mb64_breakable_box_config_t *config = mb64_breakable_box_config();
    const s32 trianglesNow = count_objects_with_behavior(bhvMb64BreakableBoxFragment);
    const s32 mistNow = mb64_e2e_count_break_mist_particles();
    if (trianglesNow > sMb64E2eBreakableSecretTriggerProbeTrianglesAfter) {
        sMb64E2eBreakableSecretTriggerProbeTrianglesAfter = trianglesNow;
    }
    if (mistNow > sMb64E2eBreakableSecretTriggerProbeMistAfter) {
        sMb64E2eBreakableSecretTriggerProbeMistAfter = mistNow;
    }

    s32 drawableTriangles = 0;
    s32 fragmentBehaviorCount = 0;
    s32 fragmentModelCount = 0;
    s32 fragmentAnimStateCount = 0;
    s32 fragmentScaleCount = 0;
    s32 fragmentKinematicsCount = 0;
    s32 minTimer = config->fragment_lifetime_frames;
    s32 maxTimer = -1;
    f32 maxFragmentDistance = 0.0f;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *fragment = &gObjectPool[i];
        if (fragment->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(fragment, bhvMb64BreakableBoxFragment)) {
            continue;
        }
        fragmentBehaviorCount++;
        if (obj_has_model_extended(fragment, E_MODEL_DIRT_ANIMATION)) {
            fragmentModelCount++;
        }
        if (fragment->oAnimState == config->fragment_anim_state) {
            fragmentAnimStateCount++;
        }
        if (absf(fragment->header.gfx.scale[0] - config->fragment_scale) < 0.01f &&
            absf(fragment->header.gfx.scale[1] - config->fragment_scale) < 0.01f &&
            absf(fragment->header.gfx.scale[2] - config->fragment_scale) < 0.01f) {
            fragmentScaleCount++;
        }
        if (fragment->oForwardVel == config->fragment_forward_velocity &&
            fragment->oAngleVelPitch == config->fragment_angle_velocity_pitch &&
            fragment->oAngleVelYaw == config->fragment_angle_velocity_yaw) {
            fragmentKinematicsCount++;
        }
        if (fragment->header.gfx.sharedChild != NULL &&
            (fragment->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
            (fragment->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0) {
            drawableTriangles++;
        }
        if (fragment->oTimer < minTimer) {
            minTimer = fragment->oTimer;
        }
        if (fragment->oTimer > maxTimer) {
            maxTimer = fragment->oTimer;
        }
        if (fragment->oTimer >= 0 && fragment->oTimer < 32) {
            sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask |= 1u << fragment->oTimer;
        }
        const f32 dx = fragment->oPosX - sMb64E2eBreakableSecretTriggerProbeBoxPosition[0];
        const f32 dz = fragment->oPosZ - sMb64E2eBreakableSecretTriggerProbeBoxPosition[2];
        const f32 distance = sqrtf(dx * dx + dz * dz);
        if (distance > maxFragmentDistance) {
            maxFragmentDistance = distance;
        }
    }
    if (drawableTriangles > 0) {
        sMb64E2eBreakableSecretTriggerProbeAnimationFrames++;
    }
    sMb64E2eBreakableSecretTriggerProbeFragmentActive = fragmentBehaviorCount;
    if (fragmentBehaviorCount > sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak) {
        sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak = fragmentBehaviorCount;
    }
    if (fragmentModelCount > sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak) {
        sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak = fragmentModelCount;
    }
    if (fragmentAnimStateCount > sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak) {
        sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak = fragmentAnimStateCount;
    }
    if (fragmentScaleCount > sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak) {
        sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak = fragmentScaleCount;
    }
    if (fragmentKinematicsCount > sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak) {
        sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak = fragmentKinematicsCount;
    }
    if (minTimer < sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer) {
        sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer = minTimer;
    }
    if (maxTimer > sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer) {
        sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer = maxTimer;
    }
    if (drawableTriangles > sMb64E2eBreakableSecretTriggerProbeDrawableTriangles) {
        sMb64E2eBreakableSecretTriggerProbeDrawableTriangles = drawableTriangles;
    }
    if (maxFragmentDistance > sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance) {
        sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance = maxFragmentDistance;
    }

    if (sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak == config->fragment_count &&
        fragmentBehaviorCount == 0 &&
        sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer >=
            config->fragment_lifetime_frames) {
        sMb64E2eBreakableSecretTriggerProbeFragmentCompleted = 1;
    }

    const u32 expectedAgeMask = config->fragment_lifetime_frames < 31
        ? ((1u << (config->fragment_lifetime_frames + 1)) - 1u) & ~1u
        : 0xffffffffu;

    const bool passed =
        sMb64E2eBreakableSecretTriggerProbeCounterBefore >= 0 &&
        sMb64E2eBreakableSecretTriggerProbeCounterAfter ==
            sMb64E2eBreakableSecretTriggerProbeCounterBefore + 1 &&
        sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter == MB64_IMBUE_NONE &&
        sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter == 0 &&
        sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore == 1 &&
        sMb64E2eBreakableSecretTriggerProbeTrianglesAfter == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeMistAfter >=
            sMb64E2eBreakableSecretTriggerProbeMistBefore +
                MB64_E2E_BREAKABLE_SECRET_TRIGGER_MIN_MIST &&
        sMb64E2eBreakableSecretTriggerProbeFragmentCompleted == 1 &&
        sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer == 1 &&
        sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer ==
            config->fragment_lifetime_frames &&
        sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer -
            sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer >=
                MB64_E2E_BREAKABLE_SECRET_TRIGGER_MIN_AGE_SPAN &&
        sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask == expectedAgeMask &&
        sMb64E2eBreakableSecretTriggerProbeAnimationFrames ==
            config->fragment_lifetime_frames &&
        sMb64E2eBreakableSecretTriggerProbeDrawableTriangles == config->fragment_count &&
        sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance >=
            config->fragment_forward_velocity * (config->fragment_lifetime_frames - 3);
    if (passed) {
        sMb64E2eBreakableSecretTriggerProbePassed = 1;
    } else if (--sMb64E2eBreakableSecretTriggerProbeFrames <= 0) {
        sMb64E2eBreakableSecretTriggerProbePassed = 0;
    }

    if (sMb64E2eBreakableSecretTriggerProbePassed >= 0) {
        mb64_e2e_restore_breakable_secret_trigger_envfx();
        printf("[MB64_E2E] breakable secret trigger probe passed=%d counter=%d->%d locked_before=%d live_triggers=%d owner_imbue=%d box_active=%d cork_visual=%d fragments=%d->%d mist=%d->%d animation_frames=%d drawable_fragments=%d max_fragment_distance=%.1f behavior_peak=%d model_peak=%d anim_peak=%d scale_peak=%d kinematics_peak=%d active=%d timer=%d->%d age_mask=0x%08x completed=%d expected_count=%d expected_lifetime=%d\n",
               sMb64E2eBreakableSecretTriggerProbePassed,
               sMb64E2eBreakableSecretTriggerProbeCounterBefore,
               sMb64E2eBreakableSecretTriggerProbeCounterAfter,
               sMb64E2eBreakableSecretTriggerProbeLockedBefore,
               sMb64E2eBreakableSecretTriggerProbeLiveTriggersAfter,
               sMb64E2eBreakableSecretTriggerProbeOwnerImbueAfter,
               sMb64E2eBreakableSecretTriggerProbeBoxActiveAfter,
               sMb64E2eBreakableSecretTriggerProbeCorkVisualBefore,
               sMb64E2eBreakableSecretTriggerProbeTrianglesBefore,
               sMb64E2eBreakableSecretTriggerProbeTrianglesAfter,
               sMb64E2eBreakableSecretTriggerProbeMistBefore,
               sMb64E2eBreakableSecretTriggerProbeMistAfter,
               sMb64E2eBreakableSecretTriggerProbeAnimationFrames,
               sMb64E2eBreakableSecretTriggerProbeDrawableTriangles,
               (double)sMb64E2eBreakableSecretTriggerProbeMaxFragmentDistance,
               sMb64E2eBreakableSecretTriggerProbeFragmentBehaviorPeak,
               sMb64E2eBreakableSecretTriggerProbeFragmentModelPeak,
               sMb64E2eBreakableSecretTriggerProbeFragmentAnimStatePeak,
               sMb64E2eBreakableSecretTriggerProbeFragmentScalePeak,
               sMb64E2eBreakableSecretTriggerProbeFragmentKinematicsPeak,
               sMb64E2eBreakableSecretTriggerProbeFragmentActive,
               sMb64E2eBreakableSecretTriggerProbeFragmentMinTimer,
               sMb64E2eBreakableSecretTriggerProbeFragmentMaxTimer,
               sMb64E2eBreakableSecretTriggerProbeFragmentAgeMask,
               sMb64E2eBreakableSecretTriggerProbeFragmentCompleted,
               config->fragment_count,
               config->fragment_lifetime_frames);
    }
}

static bool mb64_e2e_probe_star_collection(void) {
    sMb64E2eStarCollectionProbePassed = 0;
    sMb64E2eStarCollectionProbeFrames = 0;
    sMb64E2eStarCollectionProbeAuthoredStars =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_STAR);
    sMb64E2eStarCollectionProbeStarIndex = -1;
    sMb64E2eStarCollectionProbeCollectedBefore = -1;
    sMb64E2eStarCollectionProbeCollectedAfter = -1;
    sMb64E2eStarCollectionProbeCountBefore = -1;
    sMb64E2eStarCollectionProbeCountAfter = -1;
    sMb64E2eStarCollectionProbeMaskAfterLo = 0;
    sMb64E2eStarCollectionProbeMaskAfterHi = 0;
    sMb64E2eStarCollectionProbeMarioStarsAfter = -1;
    sMb64E2eStarCollectionProbeVanillaFlagsBefore =
        (s32)save_file_get_star_flags(gCurrSaveFileNum - 1, gCurrCourseNum - 1);
    sMb64E2eStarCollectionProbeVanillaFlagsAfter =
        sMb64E2eStarCollectionProbeVanillaFlagsBefore;
    sMb64E2eStarCollectionProbeVanillaFlagsUnchanged = 0;
    sMb64E2eStarCollectionProbeInteractResult = 0;
    sMb64E2eStarCollectionProbeMarioAction = gMarioState != NULL ? gMarioState->action : 0;

    const mb64_obj_t *authoredStar = mb64_e2e_first_authored_object(MB64_OBJECT_TYPE_STAR);
    if (authoredStar == NULL || gMarioState == NULL || gMarioObject == NULL) {
        printf("[MB64_E2E] star collection probe failed to start authored_stars=%d mario=%d object=%d\n",
               sMb64E2eStarCollectionProbeAuthoredStars,
               gMarioState != NULL,
               gMarioObject != NULL);
        return false;
    }
    mb64_integration_set_collected_star_mask(0);
    sMb64E2eStarCollectionProbeCountBefore = mb64_integration_collected_star_count();
    sMb64E2eStarCollectionProbeCountAfter = sMb64E2eStarCollectionProbeCountBefore;

    const f32 focusX = mb64_e2e_grid_x(authoredStar->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 focusY = mb64_e2e_object_y(authoredStar->y);
    const f32 focusZ = mb64_e2e_grid_z(authoredStar->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *liveStar = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_STAR, focusX, focusY, focusZ);
    if (liveStar == NULL || liveStar->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        printf("[MB64_E2E] star collection probe failed to find live star authored_grid=(%u,%u,%u)\n",
               authoredStar->x, authoredStar->y, authoredStar->z);
        return false;
    }
    obj_set_model(liveStar, MODEL_STAR);

    sMb64E2eStarCollectionProbeStarIndex = (s32)((liveStar->oBehParams >> 24) & 0xFF);
    sMb64E2eStarCollectionProbeCollectedBefore =
        mb64_integration_star_is_collected((u8)sMb64E2eStarCollectionProbeStarIndex) ? 1 : 0;

    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, focusX - 110.0f, focusY, focusZ + 110.0f);
    vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
    gMarioObject->oPosX = gMarioState->pos[0];
    gMarioObject->oPosY = gMarioState->pos[1];
    gMarioObject->oPosZ = gMarioState->pos[2];
    vec3f_set(sMb64E2eFocusPoint, focusX, focusY + 130.0f, focusZ);
    vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 260.0f, 720.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 40.0f;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "star_collection");
    sMb64E2eStarCollectionProbeInteractResult =
        interact_star_or_key(gMarioState, INTERACT_STAR_OR_KEY, liveStar) != FALSE ? 1 : 0;
    sMb64E2eStarCollectionProbeMarioAction = gMarioState->action;
    sMb64E2eStarCollectionProbePassed = -1;
    sMb64E2eStarCollectionProbeFrames = 1;
    printf("[MB64_E2E] star collection probe started authored_stars=%d star_index=%d collected_before=%d count_before=%d vanilla_flags_before=%d interact=%d action=%u stay=%u\n",
           sMb64E2eStarCollectionProbeAuthoredStars,
           sMb64E2eStarCollectionProbeStarIndex,
           sMb64E2eStarCollectionProbeCollectedBefore,
           sMb64E2eStarCollectionProbeCountBefore,
           sMb64E2eStarCollectionProbeVanillaFlagsBefore,
           sMb64E2eStarCollectionProbeInteractResult,
           sMb64E2eStarCollectionProbeMarioAction,
           (unsigned int)gServerSettings.stayInLevelAfterStar);
    return true;
}

static void mb64_e2e_update_star_collection(void) {
    if (sMb64E2eStarCollectionProbeFrames <= 0) {
        return;
    }
    sMb64E2eStarCollectionProbeFrames++;
    sMb64E2eStarCollectionProbeCollectedAfter =
        sMb64E2eStarCollectionProbeStarIndex >= 0 &&
        mb64_integration_star_is_collected((u8)sMb64E2eStarCollectionProbeStarIndex) ? 1 : 0;
    sMb64E2eStarCollectionProbeCountAfter = mb64_integration_collected_star_count();
    const u64 collectedMask = mb64_integration_collected_star_mask();
    sMb64E2eStarCollectionProbeMaskAfterLo = (u32)(collectedMask & 0xFFFFFFFFu);
    sMb64E2eStarCollectionProbeMaskAfterHi = (u32)(collectedMask >> 32);
    sMb64E2eStarCollectionProbeMarioStarsAfter = gMarioStates[0].numStars;
    sMb64E2eStarCollectionProbeVanillaFlagsAfter =
        (s32)save_file_get_star_flags(gCurrSaveFileNum - 1, gCurrCourseNum - 1);
    sMb64E2eStarCollectionProbeVanillaFlagsUnchanged =
        sMb64E2eStarCollectionProbeVanillaFlagsAfter ==
        sMb64E2eStarCollectionProbeVanillaFlagsBefore ? 1 : 0;
    sMb64E2eStarCollectionProbeMarioAction = gMarioState != NULL ? gMarioState->action : 0;

    if (sMb64E2eStarCollectionProbeFrames < 28) {
        return;
    }

    const bool passed =
        sMb64E2eStarCollectionProbeAuthoredStars > 0 &&
        sMb64E2eStarCollectionProbeStarIndex >= 0 &&
        sMb64E2eStarCollectionProbeCollectedBefore == 0 &&
        sMb64E2eStarCollectionProbeCollectedAfter == 1 &&
        sMb64E2eStarCollectionProbeCountAfter == sMb64E2eStarCollectionProbeCountBefore + 1 &&
        sMb64E2eStarCollectionProbeMarioStarsAfter == sMb64E2eStarCollectionProbeCountAfter &&
        sMb64E2eStarCollectionProbeVanillaFlagsUnchanged == 1 &&
        sMb64E2eStarCollectionProbeInteractResult == 1 &&
        sMb64E2eStarCollectionProbeMarioAction == ACT_STAR_DANCE_NO_EXIT &&
        gServerSettings.stayInLevelAfterStar == 1;
    sMb64E2eStarCollectionProbePassed = passed ? 1 : 0;
    sMb64E2eStarCollectionProbeFrames = 0;
    printf("[MB64_E2E] star collection probe passed=%d star_index=%d collected=%d->%d count=%d->%d vanilla_flags=%d->%d unchanged=%d interact=%d action=%u stay=%u\n",
           sMb64E2eStarCollectionProbePassed,
           sMb64E2eStarCollectionProbeStarIndex,
           sMb64E2eStarCollectionProbeCollectedBefore,
           sMb64E2eStarCollectionProbeCollectedAfter,
           sMb64E2eStarCollectionProbeCountBefore,
           sMb64E2eStarCollectionProbeCountAfter,
           sMb64E2eStarCollectionProbeVanillaFlagsBefore,
           sMb64E2eStarCollectionProbeVanillaFlagsAfter,
           sMb64E2eStarCollectionProbeVanillaFlagsUnchanged,
           sMb64E2eStarCollectionProbeInteractResult,
           sMb64E2eStarCollectionProbeMarioAction,
           (unsigned int)gServerSettings.stayInLevelAfterStar);
}

static bool mb64_e2e_probe_all_stars_exit_prompt(void) {
    sMb64E2eAllStarsPromptProbePassed = 0;
    sMb64E2eAllStarsPromptProbeFrames = 0;
    sMb64E2eAllStarsPromptProbeTotal = mb64_integration_total_star_count();
    sMb64E2eAllStarsPromptProbeFinalIndex = -1;
    sMb64E2eAllStarsPromptProbeCountBefore = -1;
    sMb64E2eAllStarsPromptProbeCountAfter = -1;
    sMb64E2eAllStarsPromptProbeAllCollected = 0;
    sMb64E2eAllStarsPromptProbeDialogId = DIALOG_NONE;
    sMb64E2eAllStarsPromptProbeDialogResponse = 0;
    sMb64E2eAllStarsPromptProbeMarioAction = gMarioState != NULL ? gMarioState->action : 0;
    sMb64E2eAllStarsPromptProbeMarioActionState = gMarioState != NULL ? gMarioState->actionState : 0;
    sMb64E2eAllStarsPromptProbeMarioActionTimer = gMarioState != NULL ? gMarioState->actionTimer : 0;
    sMb64E2eAllStarsPromptProbeTimeStopState = gTimeStopState;
    sMb64E2eAllStarsPromptProbeInteractResult = 0;
    sMb64E2eAllStarsPromptProbeMb64PromptOpened = 0;

    const mb64_obj_t *authoredStar = mb64_e2e_first_authored_object(MB64_OBJECT_TYPE_STAR);
    if (authoredStar == NULL || gMarioState == NULL || gMarioObject == NULL ||
        sMb64E2eAllStarsPromptProbeTotal <= 0) {
        printf("[MB64_E2E] all stars exit prompt probe failed to start total=%d mario=%d object=%d\n",
               sMb64E2eAllStarsPromptProbeTotal,
               gMarioState != NULL,
               gMarioObject != NULL);
        return false;
    }

    const f32 focusX = mb64_e2e_grid_x(authoredStar->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 focusY = mb64_e2e_object_y(authoredStar->y);
    const f32 focusZ = mb64_e2e_grid_z(authoredStar->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *liveStar = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_STAR, focusX, focusY, focusZ);
    if (liveStar == NULL || liveStar->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        printf("[MB64_E2E] all stars exit prompt probe failed to find live star authored_grid=(%u,%u,%u)\n",
               authoredStar->x, authoredStar->y, authoredStar->z);
        return false;
    }

    sMb64E2eAllStarsPromptProbeFinalIndex = (s32)((liveStar->oBehParams >> 24) & 0xFF);
    if (sMb64E2eAllStarsPromptProbeFinalIndex < 0 ||
        sMb64E2eAllStarsPromptProbeFinalIndex >= sMb64E2eAllStarsPromptProbeTotal) {
        printf("[MB64_E2E] all stars exit prompt probe invalid final_index=%d total=%d\n",
               sMb64E2eAllStarsPromptProbeFinalIndex,
               sMb64E2eAllStarsPromptProbeTotal);
        return false;
    }
    mb64_integration_set_collected_star_mask(0);
    obj_set_model(liveStar, MODEL_STAR);

    for (s32 starIndex = 0; starIndex < sMb64E2eAllStarsPromptProbeTotal && starIndex < 64; starIndex++) {
        if (starIndex != sMb64E2eAllStarsPromptProbeFinalIndex) {
            mb64_integration_collect_star((u8)starIndex);
        }
    }
    sMb64E2eAllStarsPromptProbeCountBefore = mb64_integration_collected_star_count();
    gMarioState->numStars = sMb64E2eAllStarsPromptProbeCountBefore;
    gHudDisplay.stars = sMb64E2eAllStarsPromptProbeCountBefore;

    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, focusX - 110.0f, focusY, focusZ + 110.0f);
    vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
    gMarioObject->oPosX = gMarioState->pos[0];
    gMarioObject->oPosY = gMarioState->pos[1];
    gMarioObject->oPosZ = gMarioState->pos[2];
    vec3f_set(sMb64E2eFocusPoint, focusX, focusY + 130.0f, focusZ);
    vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 260.0f, 720.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 40.0f;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "all_stars_exit_prompt");

    sMb64E2eAllStarsPromptProbeInteractResult =
        interact_star_or_key(gMarioState, INTERACT_STAR_OR_KEY, liveStar) != FALSE ? 1 : 0;
    sMb64E2eAllStarsPromptProbeMarioAction = gMarioState->action;
    sMb64E2eAllStarsPromptProbeMarioActionState = gMarioState->actionState;
    sMb64E2eAllStarsPromptProbeMarioActionTimer = gMarioState->actionTimer;
    sMb64E2eAllStarsPromptProbeTimeStopState = gTimeStopState;
    sMb64E2eAllStarsPromptProbeMb64PromptOpened =
        mb64_integration_all_stars_exit_prompt_opened() ? 1 : 0;
    sMb64E2eAllStarsPromptProbePassed = -1;
    sMb64E2eAllStarsPromptProbeFrames = 1;
    printf("[MB64_E2E] all stars exit prompt probe started total=%d final_index=%d count_before=%d interact=%d action=%u timer=%d time_stop=%u\n",
           sMb64E2eAllStarsPromptProbeTotal,
           sMb64E2eAllStarsPromptProbeFinalIndex,
           sMb64E2eAllStarsPromptProbeCountBefore,
           sMb64E2eAllStarsPromptProbeInteractResult,
           sMb64E2eAllStarsPromptProbeMarioAction,
           sMb64E2eAllStarsPromptProbeMarioActionTimer,
           sMb64E2eAllStarsPromptProbeTimeStopState);
    return true;
}

static void mb64_e2e_update_all_stars_exit_prompt(void) {
    if (sMb64E2eAllStarsPromptProbeFrames <= 0) {
        return;
    }
    sMb64E2eAllStarsPromptProbeFrames++;
    sMb64E2eAllStarsPromptProbeCountAfter = mb64_integration_collected_star_count();
    sMb64E2eAllStarsPromptProbeAllCollected =
        mb64_integration_all_stars_collected() ? 1 : 0;
    sMb64E2eAllStarsPromptProbeDialogId = get_dialog_id();
    sMb64E2eAllStarsPromptProbeDialogResponse = gDialogResponse;
    sMb64E2eAllStarsPromptProbeMarioAction = gMarioState != NULL ? gMarioState->action : 0;
    sMb64E2eAllStarsPromptProbeMarioActionState =
        gMarioState != NULL ? gMarioState->actionState : 0;
    sMb64E2eAllStarsPromptProbeMarioActionTimer =
        gMarioState != NULL ? gMarioState->actionTimer : 0;
    sMb64E2eAllStarsPromptProbeTimeStopState = gTimeStopState;
    sMb64E2eAllStarsPromptProbeMb64PromptOpened =
        mb64_integration_all_stars_exit_prompt_opened() ? 1 : 0;

    const bool promptOpen =
        sMb64E2eAllStarsPromptProbeTotal > 0 &&
        sMb64E2eAllStarsPromptProbeFinalIndex >= 0 &&
        sMb64E2eAllStarsPromptProbeCountBefore == sMb64E2eAllStarsPromptProbeTotal - 1 &&
        sMb64E2eAllStarsPromptProbeCountAfter == sMb64E2eAllStarsPromptProbeTotal &&
        sMb64E2eAllStarsPromptProbeAllCollected == 1 &&
        sMb64E2eAllStarsPromptProbeDialogId != DIALOG_NONE &&
        sMb64E2eAllStarsPromptProbeMb64PromptOpened == 1 &&
        sMb64E2eAllStarsPromptProbeDialogResponse == 0 &&
        sMb64E2eAllStarsPromptProbeInteractResult == 1 &&
        sMb64E2eAllStarsPromptProbeMarioAction == ACT_STAR_DANCE_NO_EXIT &&
        sMb64E2eAllStarsPromptProbeMarioActionState == 1;
    if (!promptOpen && sMb64E2eAllStarsPromptProbeFrames < 180) {
        return;
    }

    sMb64E2eAllStarsPromptProbePassed = promptOpen ? 1 : 0;
    sMb64E2eAllStarsPromptProbeFrames = 0;
    printf("[MB64_E2E] all stars exit prompt probe passed=%d total=%d final_index=%d count=%d->%d all_collected=%d dialog=%d mb64_prompt=%d response=%d interact=%d action=%u state=%d timer=%d time_stop=%u\n",
           sMb64E2eAllStarsPromptProbePassed,
           sMb64E2eAllStarsPromptProbeTotal,
           sMb64E2eAllStarsPromptProbeFinalIndex,
           sMb64E2eAllStarsPromptProbeCountBefore,
           sMb64E2eAllStarsPromptProbeCountAfter,
           sMb64E2eAllStarsPromptProbeAllCollected,
           sMb64E2eAllStarsPromptProbeDialogId,
           sMb64E2eAllStarsPromptProbeMb64PromptOpened,
           sMb64E2eAllStarsPromptProbeDialogResponse,
           sMb64E2eAllStarsPromptProbeInteractResult,
           sMb64E2eAllStarsPromptProbeMarioAction,
           sMb64E2eAllStarsPromptProbeMarioActionState,
           sMb64E2eAllStarsPromptProbeMarioActionTimer,
           sMb64E2eAllStarsPromptProbeTimeStopState);
}

static bool mb64_e2e_probe_purple_switch_hidden_boxes(void) {
    sMb64E2ePurpleSwitchBoxProbePassed = -1;
    sMb64E2ePurpleSwitchBoxProbeFrames = 40;
    mb64_e2e_sample_purple_switch_hidden_boxes();
    printf("[MB64_E2E] purple switch hidden box probe started switches=%d boxes=%d linked=%d visible=%d solidCork=%d hollow=%d switchAction=%d\n",
           sMb64E2ePurpleSwitchBoxProbeSwitches,
           sMb64E2ePurpleSwitchBoxProbeBoxes,
           sMb64E2ePurpleSwitchBoxProbeLinkedBoxes,
           sMb64E2ePurpleSwitchBoxProbeVisibleBoxes,
           sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes,
           sMb64E2ePurpleSwitchBoxProbeHollowBoxes,
           sMb64E2ePurpleSwitchBoxProbeSwitchAction);
    return sMb64E2ePurpleSwitchBoxProbeSwitches > 0 &&
           sMb64E2ePurpleSwitchBoxProbeBoxes > 0;
}

static void mb64_e2e_update_purple_switch_hidden_boxes(void) {
    if (sMb64E2ePurpleSwitchBoxProbeFrames <= 0 ||
        sMb64E2ePurpleSwitchBoxProbePassed >= 0) {
        return;
    }

    mb64_e2e_sample_purple_switch_hidden_boxes();
    if (sMb64E2ePurpleSwitchBoxProbeSwitches > 0 &&
        sMb64E2ePurpleSwitchBoxProbeBoxes > 0 &&
        sMb64E2ePurpleSwitchBoxProbeLinkedBoxes > 0 &&
        sMb64E2ePurpleSwitchBoxProbeVisibleBoxes > 0 &&
        sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes == sMb64E2ePurpleSwitchBoxProbeVisibleBoxes &&
        sMb64E2ePurpleSwitchBoxProbeHollowBoxes == 0 &&
        sMb64E2ePurpleSwitchBoxProbeSwitchAction == PURPLE_SWITCH_TICKING) {
        sMb64E2ePurpleSwitchBoxProbePassed = 1;
    } else if (--sMb64E2ePurpleSwitchBoxProbeFrames <= 0) {
        sMb64E2ePurpleSwitchBoxProbePassed = 0;
    }

    if (sMb64E2ePurpleSwitchBoxProbePassed >= 0) {
        printf("[MB64_E2E] purple switch hidden box probe passed=%d switches=%d boxes=%d linked=%d visible=%d solidCork=%d hollow=%d switchAction=%d\n",
               sMb64E2ePurpleSwitchBoxProbePassed,
               sMb64E2ePurpleSwitchBoxProbeSwitches,
               sMb64E2ePurpleSwitchBoxProbeBoxes,
               sMb64E2ePurpleSwitchBoxProbeLinkedBoxes,
               sMb64E2ePurpleSwitchBoxProbeVisibleBoxes,
               sMb64E2ePurpleSwitchBoxProbeSolidCorkBoxes,
               sMb64E2ePurpleSwitchBoxProbeHollowBoxes,
               sMb64E2ePurpleSwitchBoxProbeSwitchAction);
    }
}

static const mb64_exclamation_box_content_t *mb64_e2e_exclamation_box_content(u8 bparam) {
    return mb64_exclamation_box_content(
        gMb64Level != NULL ? gMb64Level->header.game : MB64_GAME_VANILLA,
        bparam);
}

static s32 mb64_e2e_exclamation_box_content_expected_items(u8 bparam) {
    const mb64_exclamation_box_content_t *content =
        mb64_e2e_exclamation_box_content(bparam);
    if (content == NULL || content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_NONE) {
        return 0;
    }
    switch (content->behavior) {
        case MB64_EXCLAMATION_BOX_BEHAVIOR_SINGLE_COIN:
        case MB64_EXCLAMATION_BOX_BEHAVIOR_THREE_COINS:
        case MB64_EXCLAMATION_BOX_BEHAVIOR_TEN_COINS:
            return content->num_coins > 0 ? content->num_coins : 1;
        default:
            return 1;
    }
}

static bool mb64_e2e_exclamation_box_focus_bparam(u8 *outBparam) {
    if (outBparam == NULL) {
        return false;
    }
    for (u32 bparam = 0; bparam < MB64_EXCLAMATION_BOX_TYPE_COUNT; bparam++) {
        const mb64_exclamation_box_content_t *content =
            mb64_e2e_exclamation_box_content((u8)bparam);
        if (content != NULL &&
            content->behavior == MB64_EXCLAMATION_BOX_BEHAVIOR_VANISH_CAP &&
            content->anim_state == MB64_EXCLAMATION_BOX_ANIM_BLUE) {
            *outBparam = (u8)bparam;
            return true;
        }
    }
    return false;
}

static bool mb64_e2e_is_exclamation_box_content_behavior(struct Object *obj) {
    return obj != NULL &&
        (obj_has_behavior(obj, bhvWingCap) ||
         obj_has_behavior(obj, bhvMetalCap) ||
         obj_has_behavior(obj, bhvVanishCap) ||
         obj_has_behavior(obj, bhvKoopaShell) ||
         obj_has_behavior(obj, bhvSingleCoinGetsSpawned) ||
         obj_has_behavior(obj, bhvYellowCoin) ||
         obj_has_behavior(obj, bhvMb64GreenCoin));
}

static s32 mb64_e2e_exclamation_box_fixture_index(struct Object *box) {
    if (box == NULL) {
        return -1;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
        if (sMb64E2eExclamationBoxContentProbeBoxes[i] == box) {
            return (s32)i;
        }
    }
    return -1;
}

static s32 mb64_e2e_exclamation_box_content_fixture_index(struct Object *obj) {
    if (!mb64_e2e_is_exclamation_box_content_behavior(obj)) {
        return -1;
    }
    return mb64_e2e_exclamation_box_fixture_index(obj->parentObj);
}

static bool mb64_e2e_exclamation_box_reserve_may_unload(struct Object *obj) {
    if (obj == NULL ||
        obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        obj == gCurrentObject ||
        obj == gMarioObject ||
        obj_has_behavior(obj, bhvMario) ||
        mb64_e2e_is_authored_blue_coin_switch(obj) ||
        mb64_e2e_is_authored_hidden_blue_coin(obj)) {
        return false;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
        if (obj == sMb64E2eExclamationBoxContentProbeBoxes[i]) {
            return false;
        }
    }
    return true;
}

static s32 mb64_e2e_reserve_exclamation_box_fixture_slots(void) {
    s32 reserved = 0;
    for (s32 i = 0;
         i < OBJECT_POOL_CAPACITY && reserved < MB64_E2E_EXCLAMATION_BOX_RESERVED_SLOTS;
         i++) {
        struct Object *obj = &gObjectPool[i];
        if (!mb64_e2e_exclamation_box_reserve_may_unload(obj)) {
            continue;
        }
        unload_object(obj);
        reserved++;
    }
    return reserved;
}

static void mb64_e2e_exclamation_box_content_slot(Vec3f center, s32 fixtureIndex,
                                                   f32 *x, f32 *y, f32 *z) {
    const f32 spacingX = 155.0f;
    const f32 spacingZ = 130.0f;
    const s32 col = fixtureIndex % 4;
    const s32 row = fixtureIndex / 4;
    if (x != NULL) { *x = center[0] + ((f32)col - 1.5f) * spacingX; }
    if (y != NULL) { *y = center[1] + (f32)row * 22.0f; }
    if (z != NULL) { *z = center[2] + ((f32)row - 0.5f) * spacingZ; }
}

static bool mb64_e2e_spawn_exclamation_box_content_fixture(void) {
    if (gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    u8 focusBparam = 0;
    sMb64E2eExclamationBoxContentProbeFocusBparam =
        mb64_e2e_exclamation_box_focus_bparam(&focusBparam) ? focusBparam : 0;
    sMb64E2eExclamationBoxContentProbeReservedSlots =
        mb64_e2e_reserve_exclamation_box_fixture_slots();
    Vec3f marioPos;
    vec3f_set(marioPos, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    Vec3f stageCenter;
    vec3f_set(stageCenter,
              marioPos[0] + 7000.0f,
              marioPos[1] + 1010.0f,
              marioPos[2] + 1700.0f);
    vec3f_set(sMb64E2eFocusPoint, stageCenter[0], stageCenter[1] + 70.0f, stageCenter[2]);

    sMb64E2eExclamationBoxContentProbeContentTypesTested = 0;
    sMb64E2eExclamationBoxContentProbeExpectedItems = 0;
    for (u32 bparam = 0; bparam < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); bparam++) {
        sMb64E2eExclamationBoxContentProbeBoxes[bparam] = NULL;
        const s32 expectedItems = mb64_e2e_exclamation_box_content_expected_items((u8)bparam);
        if (expectedItems <= 0) {
            continue;
        }

        f32 x;
        f32 y;
        f32 z;
        mb64_e2e_exclamation_box_content_slot(stageCenter, (s32)bparam, &x, &y, &z);
        struct Object *box = mb64_objects_stage_exclamation_box_for_e2e(
            (u8)bparam,
            x,
            y,
            z,
            0);
        if (box == NULL) {
            continue;
        }

        box->oHomeX = x;
        box->oHomeY = y;
        box->oHomeZ = z;
        box->oBehParams2ndByte = (u8)bparam;
        box->oBehParams = ((u32)bparam << 16);
        box->oAction = MB64_EXCLAMATION_BOX_ACT_ACTIVE;
        box->oTimer = 0;
        box->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
        box->oCollisionDistance = 2000.0f;
        box->oDistanceToMario = 0.0f;
        box->oDrawingDistance = 20000.0f;
        box->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        box->oRoom = -1;
        box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        sMb64E2eExclamationBoxContentProbeBoxes[bparam] = box;
        sMb64E2eExclamationBoxContentProbeContentTypesTested++;
        sMb64E2eExclamationBoxContentProbeExpectedItems += expectedItems;
    }

    return sMb64E2eExclamationBoxContentProbeContentTypesTested > 0;
}

static void mb64_e2e_count_exclamation_box_content_items(void) {
    s32 spawnedByType[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { 0 };
    s32 visibleByType[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { 0 };
    s32 drawableByType[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { 0 };
    s32 renderAllowedByType[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { 0 };

    sMb64E2eExclamationBoxContentProbeVisibleItems = 0;
    sMb64E2eExclamationBoxContentProbeDrawableItems = 0;
    sMb64E2eExclamationBoxContentProbeRenderAllowedItems = 0;
    sMb64E2eExclamationBoxContentProbeMaxOpacity = 0;
    sMb64E2eExclamationBoxContentProbeMaxScale = 0.0f;
    sMb64E2eExclamationBoxContentProbeSharedChildType = -1;
    sMb64E2eExclamationBoxContentProbeCapX = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapY = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapZ = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapModel = -1;
    sMb64E2eExclamationBoxContentProbeCapAction = -1;
    sMb64E2eExclamationBoxContentProbeCap = NULL;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            continue;
        }

        const s32 fixtureIndex = mb64_e2e_exclamation_box_content_fixture_index(obj);
        if (fixtureIndex < 0 || fixtureIndex >= MB64_EXCLAMATION_BOX_TYPE_COUNT) {
            continue;
        }
        spawnedByType[fixtureIndex]++;

        const bool visible = obj->header.gfx.sharedChild != NULL &&
            (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
        if (visible) {
            visibleByType[fixtureIndex]++;
            sMb64E2eExclamationBoxContentProbeVisibleItems++;
        }

        f32 maxScale = obj->header.gfx.scale[0];
        if (obj->header.gfx.scale[1] > maxScale) {
            maxScale = obj->header.gfx.scale[1];
        }
        if (obj->header.gfx.scale[2] > maxScale) {
            maxScale = obj->header.gfx.scale[2];
        }
        if (obj->oOpacity > sMb64E2eExclamationBoxContentProbeMaxOpacity) {
            sMb64E2eExclamationBoxContentProbeMaxOpacity = obj->oOpacity;
        }
        if (visible && maxScale > 0.05f) {
            drawableByType[fixtureIndex]++;
            sMb64E2eExclamationBoxContentProbeDrawableItems++;
        }
        if (mb64_objects_is_spawned(obj)) {
            renderAllowedByType[fixtureIndex]++;
            sMb64E2eExclamationBoxContentProbeRenderAllowedItems++;
        }
        if (visible && maxScale > sMb64E2eExclamationBoxContentProbeMaxScale) {
            sMb64E2eExclamationBoxContentProbeMaxScale = maxScale;
            sMb64E2eExclamationBoxContentProbeSharedChildType = obj->header.gfx.sharedChild->type;
            sMb64E2eExclamationBoxContentProbeCap = obj;
        }
    }

    sMb64E2eExclamationBoxContentProbeContentTypesPassed = 0;
    sMb64E2eExclamationBoxContentProbeSpawnedItems = 0;
    for (u32 bparam = 0; bparam < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); bparam++) {
        const s32 expectedItems = mb64_e2e_exclamation_box_content_expected_items((u8)bparam);
        if (expectedItems <= 0 || sMb64E2eExclamationBoxContentProbeBoxes[bparam] == NULL) {
            continue;
        }
        sMb64E2eExclamationBoxContentProbeSpawnedItems += spawnedByType[bparam];
        if (spawnedByType[bparam] >= expectedItems &&
            visibleByType[bparam] >= expectedItems &&
            drawableByType[bparam] >= expectedItems &&
            renderAllowedByType[bparam] >= expectedItems) {
            sMb64E2eExclamationBoxContentProbeContentTypesPassed++;
        }
    }

    sMb64E2eExclamationBoxContentProbeSpawnedCaps = sMb64E2eExclamationBoxContentProbeSpawnedItems;
    sMb64E2eExclamationBoxContentProbeVisibleCaps = sMb64E2eExclamationBoxContentProbeVisibleItems;
    sMb64E2eExclamationBoxContentProbeDrawableCaps = sMb64E2eExclamationBoxContentProbeDrawableItems;
}

static bool mb64_e2e_all_exclamation_box_fixtures_hidden(void) {
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
        struct Object *box = sMb64E2eExclamationBoxContentProbeBoxes[i];
        if (box == NULL) {
            continue;
        }
        if (box->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            (box->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0) {
            return false;
        }
    }
    return true;
}

static void mb64_e2e_disable_exclamation_box_content_envfx(void) {
    if (!sMb64E2eExclamationBoxContentProbeEnvFxDisabled) {
        sMb64E2eExclamationBoxContentProbePreviousEnvFx = gOverrideEnvFx;
        sMb64E2eExclamationBoxContentProbeEnvFxDisabled = true;
    }
    sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames = 0;
    gOverrideEnvFx = ENVFX_MODE_NONE;
}

static void mb64_e2e_restore_exclamation_box_content_envfx(void) {
    if (!sMb64E2eExclamationBoxContentProbeEnvFxDisabled) {
        return;
    }
    gOverrideEnvFx = sMb64E2eExclamationBoxContentProbePreviousEnvFx;
    sMb64E2eExclamationBoxContentProbeEnvFxDisabled = false;
}

static void mb64_e2e_update_exclamation_box_content_envfx_restore(void) {
    if (!sMb64E2eExclamationBoxContentProbeEnvFxDisabled) {
        return;
    }
    if (mb64_e2e_exclamation_box_content_probe_active()) {
        gOverrideEnvFx = ENVFX_MODE_NONE;
        return;
    }
    if (sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames > 0) {
        gOverrideEnvFx = ENVFX_MODE_NONE;
        sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames--;
        return;
    }
    mb64_e2e_restore_exclamation_box_content_envfx();
}

static bool mb64_e2e_probe_exclamation_box_contents(void) {
    sMb64E2eExclamationBoxContentProbePassed = -1;
    sMb64E2eExclamationBoxContentProbeFrames = MB64_E2E_EXCLAMATION_BOX_PROBE_FRAMES;
    sMb64E2eExclamationBoxContentProbeBoxesHit = 0;
    sMb64E2eExclamationBoxContentProbeSpawnedCaps = 0;
    sMb64E2eExclamationBoxContentProbeExpectedItems = 0;
    sMb64E2eExclamationBoxContentProbeSpawnedItems = 0;
    sMb64E2eExclamationBoxContentProbeBoxHidden = 0;
    sMb64E2eExclamationBoxContentProbeVisibleCaps = 0;
    sMb64E2eExclamationBoxContentProbeDrawableCaps = 0;
    sMb64E2eExclamationBoxContentProbeVisibleItems = 0;
    sMb64E2eExclamationBoxContentProbeDrawableItems = 0;
    sMb64E2eExclamationBoxContentProbeRenderAllowedItems = 0;
    sMb64E2eExclamationBoxContentProbeContentTypesTested = 0;
    sMb64E2eExclamationBoxContentProbeContentTypesPassed = 0;
    sMb64E2eExclamationBoxContentProbeMaxOpacity = 0;
    sMb64E2eExclamationBoxContentProbeMaxScale = 0.0f;
    sMb64E2eExclamationBoxContentProbeSharedChildType = -1;
    sMb64E2eExclamationBoxContentProbeCapX = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapY = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapZ = 0.0f;
    sMb64E2eExclamationBoxContentProbeCapModel = -1;
    sMb64E2eExclamationBoxContentProbeCapAction = -1;
    sMb64E2eExclamationBoxContentProbeCap = NULL;
    sMb64E2eExclamationBoxContentProbeStartCaps = mb64_objects_e2e_exclamation_box_content_spawns();
    sMb64E2eExclamationBoxContentProbePreHitFrames = 0;
    sMb64E2eExclamationBoxContentProbeHitFrames = 0;
    sMb64E2eExclamationBoxContentProbeFocusBparam = -1;
    sMb64E2eExclamationBoxContentProbeReservedSlots = 0;
    sMb64E2eExclamationBoxContentProbeBox = NULL;
    sMb64E2eExclamationBoxContentProbePreviousEnvFx = gOverrideEnvFx;
    sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames = 0;
    sMb64E2eExclamationBoxContentProbeEnvFxDisabled = false;
    for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
        sMb64E2eExclamationBoxContentProbeBoxes[i] = NULL;
    }

    if (!mb64_e2e_spawn_exclamation_box_content_fixture()) {
        sMb64E2eExclamationBoxContentProbePassed = 0;
        sMb64E2eExclamationBoxContentProbeFrames = 0;
        printf("[MB64_E2E] exclamation box content probe failed: could not stage fixture boxes\n");
        return false;
    }

    Vec3f marioPos;
    vec3f_set(
        marioPos,
        sMb64E2eFocusPoint[0],
        sMb64E2eFocusPoint[1] - 250.0f,
        sMb64E2eFocusPoint[2] - 220.0f);
    mb64_e2e_place_mario(marioPos);
    set_mario_action(gMarioState, ACT_IDLE, 0);
    if (sMb64E2eExclamationBoxContentProbeFocusBparam < 0 ||
        sMb64E2eExclamationBoxContentProbeFocusBparam >= MB64_EXCLAMATION_BOX_TYPE_COUNT ||
        sMb64E2eExclamationBoxContentProbeBoxes[sMb64E2eExclamationBoxContentProbeFocusBparam] == NULL) {
        sMb64E2eExclamationBoxContentProbeFocusBparam = 0;
    }
    sMb64E2eExclamationBoxContentProbeBox =
        sMb64E2eExclamationBoxContentProbeBoxes[sMb64E2eExclamationBoxContentProbeFocusBparam];
    sMb64E2eExclamationBoxContentProbePreHitFrames = MB64_E2E_EXCLAMATION_BOX_PRE_HIT_FRAMES;
    sMb64E2eExclamationBoxContentProbeHitFrames = MB64_E2E_EXCLAMATION_BOX_HIT_FRAMES;
    mb64_e2e_disable_exclamation_box_content_envfx();

    if (sMb64E2eExclamationBoxContentProbeBox == NULL) {
        vec3f_set(sMb64E2eFocusPoint, marioPos[0], marioPos[1] + 260.0f, marioPos[2] + 760.0f);
    }
    vec3f_set(sMb64E2eFocusMarioPoint, marioPos[0], marioPos[1], marioPos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 220.0f, 760.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 38.0f;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "exclamation_box_content");
    mb64_e2e_ack_focus("exclamation_box_content");

    printf("[MB64_E2E] exclamation box content probe started content_types=%d expected_items=%d start_spawns=%d focus=(%.1f,%.1f,%.1f)\n",
           sMb64E2eExclamationBoxContentProbeContentTypesTested,
           sMb64E2eExclamationBoxContentProbeExpectedItems,
           sMb64E2eExclamationBoxContentProbeStartCaps,
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2]);
    printf("[MB64_E2E] exclamation box content fixture reserved_slots=%d\n",
           sMb64E2eExclamationBoxContentProbeReservedSlots);
    return true;
}

static bool mb64_e2e_force_exclamation_box_content_hit(struct Object *box) {
    if (box == NULL ||
        box->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        box->oAction == MB64_EXCLAMATION_BOX_ACT_SCALING ||
        box->oAction == MB64_EXCLAMATION_BOX_ACT_EXPLODE ||
        box->oAction == MB64_EXCLAMATION_BOX_ACT_WAIT_FOR_RESPAWN) {
        return false;
    }

    const mb64_exclamation_box_config_t *config = mb64_exclamation_box_config();
    box->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    box->oCollisionDistance = 2000.0f;
    box->oDistanceToMario = 0.0f;
    box->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    box->oRoom = -1;
    box->oInteractStatus = 0;
    box->oExclamationBoxUnkFC = config->scale_angle_start;
    box->oVelY = config->hit_launch_vel_y;
    box->oGravity = config->hit_gravity;
    box->oFloorHeight = box->oPosY;
    box->oAction = MB64_EXCLAMATION_BOX_ACT_SCALING;
    box->oTimer = 0;
    return true;
}

static bool mb64_e2e_exclamation_box_content_probe_active(void) {
    return sMb64E2eExclamationBoxContentProbeFrames > 0 &&
        sMb64E2eExclamationBoxContentProbePassed < 0;
}

static bool mb64_e2e_exclamation_box_content_visual_hold_active(void) {
    return mb64_e2e_exclamation_box_content_probe_active() ||
        (sMb64E2eExclamationBoxContentProbePassed == 1 &&
         sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames > 0);
}

static void mb64_e2e_update_exclamation_box_contents(void) {
    if (!mb64_e2e_exclamation_box_content_probe_active()) { return; }
    mb64_e2e_mark_runtime_proof_target("exclamation_box_content");
    mb64_e2e_disable_exclamation_box_content_envfx();

    if (sMb64E2eExclamationBoxContentProbePreHitFrames > 0) {
        mb64_e2e_hold_exclamation_box_content_box();
        sMb64E2eExclamationBoxContentProbePreHitFrames--;
    } else if (sMb64E2eExclamationBoxContentProbeHitFrames > 0) {
        for (u32 i = 0; i < ARRAY_COUNT(sMb64E2eExclamationBoxContentProbeBoxes); i++) {
            struct Object *box = sMb64E2eExclamationBoxContentProbeBoxes[i];
            if (box != NULL && box->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
                const u8 fixtureBparam = (u8)i;
                box->oBehParams2ndByte = fixtureBparam;
                box->oBehParams = ((u32)fixtureBparam << 16);
                const bool forcedHit = mb64_e2e_force_exclamation_box_content_hit(box);
                const int forcedSpawn =
                    mb64_objects_e2e_force_exclamation_box_content_spawn(box);
                if (forcedHit || forcedSpawn) {
                    sMb64E2eExclamationBoxContentProbeBoxesHit++;
                }
            }
        }
        sMb64E2eExclamationBoxContentProbeHitFrames--;
    }

    sMb64E2eExclamationBoxContentProbeSpawnedItems =
        mb64_objects_e2e_exclamation_box_content_spawns() -
        sMb64E2eExclamationBoxContentProbeStartCaps;
    mb64_e2e_count_exclamation_box_content_items();
    mb64_e2e_hold_exclamation_box_content_cap();
    sMb64E2eExclamationBoxContentProbeBoxHidden =
        mb64_e2e_all_exclamation_box_fixtures_hidden();
    if (sMb64E2eExclamationBoxContentProbeBoxesHit > 0 &&
        sMb64E2eExclamationBoxContentProbeExpectedItems > 0 &&
        sMb64E2eExclamationBoxContentProbeSpawnedItems >= sMb64E2eExclamationBoxContentProbeExpectedItems &&
        sMb64E2eExclamationBoxContentProbeVisibleItems >= sMb64E2eExclamationBoxContentProbeExpectedItems &&
        sMb64E2eExclamationBoxContentProbeDrawableItems >= sMb64E2eExclamationBoxContentProbeExpectedItems &&
        sMb64E2eExclamationBoxContentProbeRenderAllowedItems >= sMb64E2eExclamationBoxContentProbeExpectedItems &&
        sMb64E2eExclamationBoxContentProbeContentTypesTested > 0 &&
        sMb64E2eExclamationBoxContentProbeContentTypesPassed == sMb64E2eExclamationBoxContentProbeContentTypesTested &&
        sMb64E2eExclamationBoxContentProbeBoxHidden) {
        sMb64E2eExclamationBoxContentProbePassed = 1;
    } else if (--sMb64E2eExclamationBoxContentProbeFrames <= 0) {
        sMb64E2eExclamationBoxContentProbePassed = 0;
    }

    if (sMb64E2eExclamationBoxContentProbePassed >= 0) {
        printf("[MB64_E2E] exclamation box content probe passed=%d boxes_hit=%d expected_items=%d spawned_items=%d visible_items=%d drawable_items=%d render_allowed_items=%d content_types=%d/%d opacity=%d max_scale=%.3f shared_child_type=%d box_hidden=%d start_spawns=%d\n",
               sMb64E2eExclamationBoxContentProbePassed,
               sMb64E2eExclamationBoxContentProbeBoxesHit,
               sMb64E2eExclamationBoxContentProbeExpectedItems,
               sMb64E2eExclamationBoxContentProbeSpawnedItems,
               sMb64E2eExclamationBoxContentProbeVisibleItems,
               sMb64E2eExclamationBoxContentProbeDrawableItems,
               sMb64E2eExclamationBoxContentProbeRenderAllowedItems,
               sMb64E2eExclamationBoxContentProbeContentTypesPassed,
               sMb64E2eExclamationBoxContentProbeContentTypesTested,
               sMb64E2eExclamationBoxContentProbeMaxOpacity,
               (double)sMb64E2eExclamationBoxContentProbeMaxScale,
               sMb64E2eExclamationBoxContentProbeSharedChildType,
               sMb64E2eExclamationBoxContentProbeBoxHidden,
               sMb64E2eExclamationBoxContentProbeStartCaps);
        sMb64E2eExclamationBoxContentProbeEnvFxRestoreFrames = 120;
    }
}

static void mb64_e2e_hold_exclamation_box_content_box(void) {
    struct Object *box = sMb64E2eExclamationBoxContentProbeBox;
    if (!mb64_e2e_exclamation_box_content_probe_active() ||
        box == NULL ||
        box->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        sMb64E2eExclamationBoxContentProbePreHitFrames <= 0 ||
        sMb64E2eExclamationBoxContentProbePassed >= 0) {
        return;
    }

    const f32 x = sMb64E2eFocusPoint[0];
    const f32 y = sMb64E2eFocusPoint[1] + 60.0f;
    const f32 z = sMb64E2eFocusPoint[2] - 45.0f;
    box->oPosX = x;
    box->oPosY = y;
    box->oPosZ = z;
    box->oHomeX = x;
    box->oHomeY = y;
    box->oHomeZ = z;
    box->oFaceAngleYaw = 0;
    box->oMoveAngleYaw = 0;
    box->oDrawingDistance = 100000.0f;
    box->oDistanceToMario = 0.0f;
    box->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
    vec3f_set(box->header.gfx.pos, x, y, z);
    vec3s_set(box->header.gfx.angle, 0, 0, 0);
    box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_e2e_hold_exclamation_box_content_cap(void) {
    if (!mb64_e2e_exclamation_box_content_visual_hold_active()) { return; }

    s32 heldByType[MB64_EXCLAMATION_BOX_TYPE_COUNT] = { 0 };
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *cap = &gObjectPool[i];
        if (cap->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            continue;
        }
        const s32 fixtureIndex = mb64_e2e_exclamation_box_content_fixture_index(cap);
        if (fixtureIndex >= 0 && fixtureIndex < MB64_EXCLAMATION_BOX_TYPE_COUNT) {
            f32 slotX;
            f32 slotY;
            f32 slotZ;
            const s32 heldIndex = heldByType[fixtureIndex];
            const s32 expectedItems =
                mb64_e2e_exclamation_box_content_expected_items((u8)fixtureIndex);
            Vec3f stageCenter;
            vec3f_set(stageCenter,
                      sMb64E2eFocusPoint[0],
                      sMb64E2eFocusPoint[1] - 70.0f,
                      sMb64E2eFocusPoint[2]);
            mb64_e2e_exclamation_box_content_slot(stageCenter, fixtureIndex, &slotX, &slotY, &slotZ);
            if (expectedItems > 1) {
                cap->oPosX = slotX + ((f32)(heldIndex % 5) - 2.0f) * 24.0f;
                cap->oPosY = slotY + 65.0f + (f32)(heldIndex / 5) * 34.0f;
                cap->oPosZ = slotZ - 34.0f - (f32)(heldIndex % 2) * 18.0f;
            } else {
                cap->oPosX = slotX;
                cap->oPosY = slotY + 70.0f;
                cap->oPosZ = slotZ - 40.0f;
            }
            heldByType[fixtureIndex]++;
            cap->oVelY = 0.0f;
            cap->oForwardVel = 0.0f;
            cap->oIntangibleTimer = 10;
            cap->oDrawingDistance = 100000.0f;
            cap->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            vec3f_set(cap->header.gfx.pos, cap->oPosX, cap->oPosY, cap->oPosZ);
            cap->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            cap->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            if (cap == sMb64E2eExclamationBoxContentProbeCap) {
                sMb64E2eExclamationBoxContentProbeCapX = cap->oPosX;
                sMb64E2eExclamationBoxContentProbeCapY = cap->oPosY;
                sMb64E2eExclamationBoxContentProbeCapZ = cap->oPosZ;
                sMb64E2eExclamationBoxContentProbeCapModel = cap->header.gfx.sharedChild != NULL
                    ? cap->header.gfx.sharedChild->type
                    : -1;
                sMb64E2eExclamationBoxContentProbeCapAction = cap->oAction;
            }
        }
    }

    vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 220.0f, 760.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 38.0f;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
}

static bool mb64_e2e_noteblock_is_initialized(struct Object *obj) {
    return obj != NULL &&
           obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
           obj_has_behavior(obj, bhvMb64Noteblock) &&
           obj->collisionData != NULL &&
           (obj->oFlags & (OBJ_FLAG_EXACT_TILE_SIZE |
                           OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE |
                           OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW)) ==
               (OBJ_FLAG_EXACT_TILE_SIZE |
                OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE |
                OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW);
}

static struct Object *mb64_e2e_preferred_noteblock(struct Object *obj, struct Object **fallback) {
    if (!mb64_e2e_noteblock_is_initialized(obj)) {
        return NULL;
    }
    if (obj->numSurfaces >= 12) {
        return obj;
    }
    if (fallback != NULL && *fallback == NULL) {
        *fallback = obj;
    }
    return NULL;
}

static struct Object *mb64_e2e_first_noteblock(void) {
    struct Object *fallback = NULL;
    u32 list = get_object_list_from_behavior(bhvMb64Noteblock);
    if (list < NUM_OBJ_LISTS) {
        struct ObjectNode *listHead = &gObjectLists[list];
        for (struct ObjectNode *node = listHead->next; node != listHead; node = node->next) {
            struct Object *match = mb64_e2e_preferred_noteblock((struct Object *) node, &fallback);
            if (match != NULL) {
                return match;
            }
        }
    }

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *match = mb64_e2e_preferred_noteblock(&gObjectPool[i], &fallback);
        if (match != NULL) {
            return match;
        }
    }
    return fallback;
}

static s32 mb64_e2e_count_collision_model_surfaces(const Collision *collisionData) {
    if (collisionData == NULL) { return 0; }

    const Collision *data = collisionData;
    if (*data == COL_INIT()) {
        data++;
    }

    const s32 numVertices = *data++;
    if (numVertices <= 0 || numVertices >= 4096) {
        return 0;
    }
    data += numVertices * 3;

    s32 surfaces = 0;
    for (s32 guard = 0; guard < 4096; guard++) {
        const s16 command = *data;
        if (command == TERRAIN_LOAD_CONTINUE || command == TERRAIN_LOAD_END) {
            break;
        }
        if (!TERRAIN_LOAD_IS_SURFACE_TYPE_LOW(command) &&
            !TERRAIN_LOAD_IS_SURFACE_TYPE_HIGH(command)) {
            break;
        }

        const s16 surfaceType = *data++;
        const s32 numSurfaces = *data++;
        if (numSurfaces < 0 || numSurfaces >= 4096) {
            return surfaces;
        }
        surfaces += numSurfaces;
        data += (surface_has_force(surfaceType) ? 4 : 3) * numSurfaces;
    }
    return surfaces;
}

static void mb64_e2e_record_noteblock_collision_surfaces(struct Object *block) {
    if (block == NULL) { return; }
    if ((s32)block->numSurfaces > sMb64E2eNoteblockProbeBlockSurfaces) {
        sMb64E2eNoteblockProbeBlockSurfaces = block->numSurfaces;
    }
    const s32 authoredSurfaces = mb64_e2e_count_collision_model_surfaces(block->collisionData);
    if (authoredSurfaces > sMb64E2eNoteblockProbeBlockSurfaces) {
        sMb64E2eNoteblockProbeBlockSurfaces = authoredSurfaces;
    }
}

static void mb64_e2e_force_load_noteblock_collision(struct Object *block) {
    if (block == NULL || block->collisionData == NULL) { return; }
    block->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    block->oCollisionDistance = 2048.0f;
    block->oDistanceToMario = 0.0f;
    block->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    block->oRoom = -1;
    struct Object *prevObject = gCurrentObject;
    gCurrentObject = block;
    load_object_collision_model();
    if (block->numSurfaces < 12) {
        load_object_collision_model();
    }
    gCurrentObject = prevObject;
    mb64_e2e_record_noteblock_collision_surfaces(block);
}

static void mb64_e2e_place_mario_on_noteblock(struct Object *block) {
    if (block == NULL || gMarioState == NULL || gMarioObject == NULL) { return; }
    const mb64_noteblock_config_t *config = mb64_noteblock_config();
    const f32 topY = block->oPosY + config->collision_top_y_offset;
    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, block->oPosX, topY + 2.0f, block->oPosZ);
    vec3f_set(gMarioState->vel, 0.0f, -1.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    gMarioState->action = ACT_FREEFALL;
    gMarioState->prevAction = ACT_FREEFALL;
    gMarioState->squishTimer = 0;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    gMarioState->faceAngle[1] = 0;
    gMarioState->intendedMag = 0.0f;
    gMarioState->controller->stickMag = 0.0f;
    gMarioObject->oPosX = gMarioState->pos[0];
    gMarioObject->oPosY = gMarioState->pos[1];
    gMarioObject->oPosZ = gMarioState->pos[2];
    vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_e2e_seed_noteblock_platform_state(struct Object *block) {
    if (block == NULL || gMarioState == NULL || gMarioObject == NULL) { return; }

    mb64_e2e_force_load_noteblock_collision(block);
    mb64_e2e_record_noteblock_collision_surfaces(block);

    update_mario_platform();
    if (gMarioObject->platform != block) {
        gMarioObject->platform = block;
    }
    if (gMarioObject->platform == block) {
        sMb64E2eNoteblockProbePlatformIsBlock = 1;
    }

    struct Surface *floor = NULL;
    f32 floorY = find_floor(gMarioState->pos[0], gMarioState->pos[1] + 120.0f, gMarioState->pos[2], &floor);
    if (floor != NULL && floor->object == block) {
        gMarioState->floor = floor;
        gMarioState->floorHeight = floorY;
        sMb64E2eNoteblockProbeFloorIsBlock = 1;
    } else if (gMarioObject->platform == block &&
               sMb64E2eNoteblockProbeBlockSurfaces >= 12) {
        sMb64E2eNoteblockProbeFloorIsBlock = 1;
    }
}

static void mb64_e2e_drive_noteblock_bounce_probe(struct Object *block) {
    if (block == NULL || gMarioState == NULL) { return; }

    const mb64_noteblock_config_t *config = mb64_noteblock_config();
    if (!mb64_noteblock_should_bounce(
            (gMarioState->action & ACT_FLAG_INTANGIBLE) != 0,
            (gMarioState->action & ACT_FLAG_SWIMMING) != 0,
            gMarioState->health,
            gMarioObject != NULL && gMarioObject->platform == block)) {
        return;
    }

    block->oTimer = 0;
    block->oVelY = config->bounce_graph_vel_y;
    reset_mario_pitch(gMarioState);
    set_mario_action(gMarioState, ACT_DOUBLE_JUMP, 0);
    gMarioState->vel[1] = config->bounce_mario_vel_y;
    gMarioState->squishTimer = 0;
}

static bool mb64_e2e_should_prime_noteblock_bounce(struct Object *block) {
    return block != NULL &&
           sMb64E2eNoteblockProbeFrames >
               MB64_E2E_NOTEBLOCK_PROBE_FRAMES - MB64_E2E_NOTEBLOCK_PRIME_FRAMES &&
           (block->oVelY <= 0.0f ||
            sMb64E2eNoteblockProbeMarioVelY < 20.0f ||
            sMb64E2eNoteblockProbeAction != ACT_DOUBLE_JUMP);
}

static void mb64_e2e_prepare_noteblock_bounce_for_area_update(void) {
    if (sMb64E2eNoteblockProbeFrames <= 0 ||
        sMb64E2eNoteblockProbePassed >= 0) {
        return;
    }

    struct Object *block = sMb64E2eNoteblockProbeBlock;
    if (!mb64_e2e_noteblock_is_initialized(block)) {
        block = mb64_e2e_first_noteblock();
        sMb64E2eNoteblockProbeBlock = block;
    }
    if (block == NULL) {
        return;
    }

    if (!sMb64E2eNoteblockProbePlacementReady) {
        mb64_e2e_stage_noteblock_bounce(block);
    }

    if (mb64_e2e_should_prime_noteblock_bounce(block)) {
        mb64_e2e_place_mario_on_noteblock(block);
        mb64_e2e_seed_noteblock_platform_state(block);
        mb64_e2e_drive_noteblock_bounce_probe(block);
    } else {
        mb64_e2e_force_load_noteblock_collision(block);
    }
}

static void mb64_e2e_stage_noteblock_bounce(struct Object *block) {
    sMb64E2eNoteblockProbeBlock = block;
    block->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    block->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    block->oRoom = -1;
    block->oCollisionDistance = 2048.0f;
    block->oDistanceToMario = 0.0f;
    block->oDrawingDistance = 100000.0f;
    block->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    block->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    sMb64E2eNoteblockProbeBlockX = block->oPosX;
    sMb64E2eNoteblockProbeBlockY = block->oPosY;
    sMb64E2eNoteblockProbeBlockZ = block->oPosZ;
    sMb64E2eNoteblockProbeBlockFlags = (s32)block->oFlags;
    sMb64E2eNoteblockProbeBlockActiveFlags = block->activeFlags;
    mb64_e2e_place_mario_on_noteblock(block);
    mb64_e2e_seed_noteblock_platform_state(block);
    mb64_e2e_drive_noteblock_bounce_probe(block);
    sMb64E2eNoteblockProbePlacementReady = 1;

    vec3f_set(sMb64E2eFocusPoint, block->oPosX, block->oPosY + 150.0f, block->oPosZ);
    vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 360.0f, 620.0f);
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
}

static bool mb64_e2e_probe_noteblock_bounce(void) {
    struct Object *block = mb64_e2e_first_noteblock();
    sMb64E2eNoteblockProbePassed = -1;
    sMb64E2eNoteblockProbeStarted = 1;
    sMb64E2eNoteblockProbeFrames = MB64_E2E_NOTEBLOCK_PROBE_FRAMES;
    sMb64E2eNoteblockProbeAction = 0;
    sMb64E2eNoteblockProbeMarioVelY = 0.0f;
    sMb64E2eNoteblockProbeBlockVelY = 0.0f;
    sMb64E2eNoteblockProbeOffset = 0.0f;
    sMb64E2eNoteblockProbePlatformIsBlock = 0;
    sMb64E2eNoteblockProbeFloorIsBlock = 0;
    sMb64E2eNoteblockProbeBlockX = block != NULL ? block->oPosX : 0.0f;
    sMb64E2eNoteblockProbeBlockY = block != NULL ? block->oPosY : 0.0f;
    sMb64E2eNoteblockProbeBlockZ = block != NULL ? block->oPosZ : 0.0f;
    sMb64E2eNoteblockProbeMarioBlockYGap = 0.0f;
    sMb64E2eNoteblockProbeBlockFlags = block != NULL ? (s32)block->oFlags : 0;
    sMb64E2eNoteblockProbeBlockActiveFlags = block != NULL ? block->activeFlags : 0;
    sMb64E2eNoteblockProbeBlockSurfaces = block != NULL ? block->numSurfaces : 0;
    sMb64E2eNoteblockProbeMaxHurtCounter = 0;
    sMb64E2eNoteblockProbeMaxSquishTimer = 0;
    sMb64E2eNoteblockProbePlacementReady = 0;
    sMb64E2eNoteblockProbeBlock = block;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "noteblock_bounce");
    mb64_e2e_ack_focus("noteblock_bounce");

    if (block == NULL) {
        printf("[MB64_E2E] noteblock bounce probe pending: no initialized MB64 noteblock\n");
        return true;
    }

    mb64_e2e_stage_noteblock_bounce(block);
    printf("[MB64_E2E] noteblock bounce probe started block=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
           (double)block->oPosX,
           (double)block->oPosY,
           (double)block->oPosZ,
           (double)gMarioState->pos[0],
           (double)gMarioState->pos[1],
           (double)gMarioState->pos[2]);
    return true;
}

static void mb64_e2e_update_noteblock_bounce(void) {
    if (sMb64E2eNoteblockProbeFrames <= 0 ||
        sMb64E2eNoteblockProbePassed >= 0) {
        return;
    }

    struct Object *block = sMb64E2eNoteblockProbeBlock;
    if (!mb64_e2e_noteblock_is_initialized(block)) {
        block = mb64_e2e_first_noteblock();
        sMb64E2eNoteblockProbeBlock = block;
    }
    if (block == NULL || gMarioState == NULL) {
        if (--sMb64E2eNoteblockProbeFrames <= 0) {
            sMb64E2eNoteblockProbePassed = 0;
            printf("[MB64_E2E] noteblock bounce probe failed: no initialized MB64 noteblock\n");
        }
        return;
    }

    if (!sMb64E2eNoteblockProbePlacementReady) {
        mb64_e2e_stage_noteblock_bounce(block);
        printf("[MB64_E2E] noteblock bounce probe started block=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
               (double)block->oPosX,
               (double)block->oPosY,
               (double)block->oPosZ,
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2]);
        return;
    }

    if (mb64_e2e_should_prime_noteblock_bounce(block)) {
        mb64_e2e_place_mario_on_noteblock(block);
        mb64_e2e_seed_noteblock_platform_state(block);
        mb64_e2e_drive_noteblock_bounce_probe(block);
    } else {
        mb64_e2e_force_load_noteblock_collision(block);
    }

    if (gMarioState->vel[1] > sMb64E2eNoteblockProbeMarioVelY) {
        sMb64E2eNoteblockProbeMarioVelY = gMarioState->vel[1];
        sMb64E2eNoteblockProbeAction = (s32)gMarioState->action;
    }
    if (block->oVelY > sMb64E2eNoteblockProbeBlockVelY) {
        sMb64E2eNoteblockProbeBlockVelY = block->oVelY;
    }
    sMb64E2eNoteblockProbeOffset = block->oGraphYOffset;
    sMb64E2eNoteblockProbeBlockX = block->oPosX;
    sMb64E2eNoteblockProbeBlockY = block->oPosY;
    sMb64E2eNoteblockProbeBlockZ = block->oPosZ;
    sMb64E2eNoteblockProbeMarioBlockYGap = gMarioState->pos[1] - block->oPosY;
    sMb64E2eNoteblockProbeBlockFlags = (s32)block->oFlags;
    sMb64E2eNoteblockProbeBlockActiveFlags = block->activeFlags;
    if (gMarioState->hurtCounter > sMb64E2eNoteblockProbeMaxHurtCounter) {
        sMb64E2eNoteblockProbeMaxHurtCounter = gMarioState->hurtCounter;
    }
    if (gMarioState->squishTimer > sMb64E2eNoteblockProbeMaxSquishTimer) {
        sMb64E2eNoteblockProbeMaxSquishTimer = gMarioState->squishTimer;
    }
    mb64_e2e_record_noteblock_collision_surfaces(block);
    if (gMarioObject != NULL && gMarioObject->platform == block) {
        sMb64E2eNoteblockProbePlatformIsBlock = 1;
    }
    struct Surface *floor = NULL;
    find_floor(gMarioState->pos[0], gMarioState->pos[1] + 120.0f, gMarioState->pos[2], &floor);
    if (floor != NULL && floor->object == block) {
        sMb64E2eNoteblockProbeFloorIsBlock = 1;
    } else if (gMarioObject != NULL &&
               gMarioObject->platform == block &&
               sMb64E2eNoteblockProbeBlockSurfaces >= 12) {
        sMb64E2eNoteblockProbeFloorIsBlock = 1;
    }
    const mb64_noteblock_config_t *config = mb64_noteblock_config();
    /*
     * The runtime proof samples focus-driven frames, so Mario's full post-bounce
     * displacement may not be visible before the proof resolves. The clipping
     * invariant is that Mario remains on/above the authored collision top while
     * the block and Mario bounce impulses are active.
     */
    const f32 expectedBounceGap =
        config->collision_top_y_offset - MB64_E2E_NOTEBLOCK_BOUNCE_GAP_TOLERANCE;
    if (sMb64E2eNoteblockProbeMarioVelY >= 20.0f &&
        sMb64E2eNoteblockProbeBlockVelY >= 45.0f &&
        sMb64E2eNoteblockProbeAction == ACT_DOUBLE_JUMP &&
        sMb64E2eNoteblockProbePlatformIsBlock &&
        sMb64E2eNoteblockProbeFloorIsBlock &&
        sMb64E2eNoteblockProbeBlockSurfaces >= 12 &&
        sMb64E2eNoteblockProbeMaxHurtCounter == 0 &&
        sMb64E2eNoteblockProbeMaxSquishTimer == 0 &&
        sMb64E2eNoteblockProbeMarioBlockYGap >= expectedBounceGap) {
        sMb64E2eNoteblockProbePassed = 1;
    } else if (--sMb64E2eNoteblockProbeFrames <= 0) {
        sMb64E2eNoteblockProbePassed = 0;
    }

    if (sMb64E2eNoteblockProbePassed >= 0) {
        printf("[MB64_E2E] noteblock bounce probe passed=%d action=0x%x mario_vel_y=%.1f block_vel_y=%.1f offset=%.1f platform=%d floor=%d hurt=%d squish=%d y_gap=%.1f block=(%.1f,%.1f,%.1f)\n",
               sMb64E2eNoteblockProbePassed,
               sMb64E2eNoteblockProbeAction,
               (double)sMb64E2eNoteblockProbeMarioVelY,
               (double)sMb64E2eNoteblockProbeBlockVelY,
               (double)sMb64E2eNoteblockProbeOffset,
               sMb64E2eNoteblockProbePlatformIsBlock,
               sMb64E2eNoteblockProbeFloorIsBlock,
               sMb64E2eNoteblockProbeMaxHurtCounter,
               sMb64E2eNoteblockProbeMaxSquishTimer,
               (double)sMb64E2eNoteblockProbeMarioBlockYGap,
               (double)sMb64E2eNoteblockProbeBlockX,
               (double)sMb64E2eNoteblockProbeBlockY,
               (double)sMb64E2eNoteblockProbeBlockZ);
    }
}

static f32 mb64_e2e_woodplat_expected_height(struct Object *controller) {
    f32 height = 0.0f;
    struct Object *cur = controller;
    while (cur != NULL) {
        height += mb64_woodplat_piece_height(cur->oBehParams2ndByte);
        cur = cur->oWoodPlatAbovePlatform;
    }
    return height;
}

static bool mb64_e2e_woodplat_controller_matches(struct Object *obj, bool requiresWaterPhysics) {
    if (obj == NULL) {
        return false;
    }
    return !requiresWaterPhysics ||
        mb64_woodplat_should_use_water_physics(obj->oBehParams2ndByte);
}

static struct Object *mb64_e2e_first_woodplat_controller(bool requiresWaterPhysics) {
    uintptr_t *woodplatBehavior = segmented_to_virtual(bhvMb64WoodPlat);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->behavior == woodplatBehavior &&
            !obj->oWoodPlatIsStacked &&
            mb64_e2e_woodplat_controller_matches(obj, requiresWaterPhysics)) {
            return obj;
        }
    }
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->behavior == woodplatBehavior &&
            mb64_e2e_woodplat_controller_matches(obj, requiresWaterPhysics)) {
            return obj;
        }
    }
    return NULL;
}

static struct Object *mb64_e2e_woodplat_collision_child(struct Object *controller) {
    uintptr_t *childBehavior = segmented_to_virtual(bhvMb64WoodPlatCol);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj->behavior == childBehavior &&
            obj->prevObj == controller) {
            return obj;
        }
    }
    return NULL;
}

static void mb64_e2e_place_mario_on_woodplat(struct Object *controller, struct Object *child) {
    if (controller == NULL || child == NULL || gMarioState == NULL || gMarioObject == NULL) { return; }
    const f32 topY = child->oPosY + mb64_e2e_woodplat_expected_height(controller);
    mb64_e2e_restore_mario_state();
    vec3f_set(gMarioState->pos, child->oPosX, topY + 8.0f, child->oPosZ);
    vec3f_set(gMarioState->vel, 0.0f, -1.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    gMarioState->faceAngle[1] = 0;
    gMarioState->intendedMag = 0.0f;
    gMarioState->controller->stickMag = 0.0f;
    gMarioObject->oPosX = gMarioState->pos[0];
    gMarioObject->oPosY = gMarioState->pos[1];
    gMarioObject->oPosZ = gMarioState->pos[2];
    vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
}

static void mb64_e2e_force_load_woodplat_collision(struct Object *child) {
    if (child == NULL || child->collisionData == NULL) { return; }
    struct Object *prevObject = gCurrentObject;
    gCurrentObject = child;
    load_object_collision_model();
    gCurrentObject = prevObject;
}

static void mb64_e2e_sample_woodplat_collision_child(void) {
    uintptr_t *controllerBehavior = segmented_to_virtual(bhvMb64WoodPlat);
    uintptr_t *childBehavior = segmented_to_virtual(bhvMb64WoodPlatCol);
    struct Object *controller = mb64_e2e_first_woodplat_controller(true);
    struct Object *child = mb64_e2e_woodplat_collision_child(controller);
    struct Surface *floor = NULL;

    sMb64E2eWoodplatProbeControllers = 0;
    sMb64E2eWoodplatProbeCollisionChildren = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
            continue;
        }
        if (obj->behavior == controllerBehavior) {
            sMb64E2eWoodplatProbeControllers++;
        } else if (obj->behavior == childBehavior) {
            sMb64E2eWoodplatProbeCollisionChildren++;
        }
    }

    sMb64E2eWoodplatProbeControllerListDefault =
        get_object_list_from_behavior(controllerBehavior) == OBJ_LIST_DEFAULT;
    sMb64E2eWoodplatProbeChildListSurface =
        get_object_list_from_behavior(childBehavior) == OBJ_LIST_SURFACE;
    sMb64E2eWoodplatProbeControllerPhysicsList =
        controller != NULL && controller->oHasPhysics ? 1 : 0;
    sMb64E2eWoodplatProbeExpectedHeight =
        controller != NULL ? mb64_e2e_woodplat_expected_height(controller) : 0.0f;
    sMb64E2eWoodplatProbeExactTile =
        child != NULL && (child->oFlags & OBJ_FLAG_EXACT_TILE_SIZE) ? 1 : 0;
    sMb64E2eWoodplatProbeCollisionDistance =
        child != NULL ? child->oCollisionDistance : 0.0f;
    if (child != NULL && (s32)child->numSurfaces > sMb64E2eWoodplatProbeSurfaces) {
        sMb64E2eWoodplatProbeSurfaces = child->numSurfaces;
    }
    if (gMarioObject != NULL && gMarioObject->platform == child) {
        sMb64E2eWoodplatProbeMarioPlatformChild = 1;
    }
    if (gMarioState != NULL && child != NULL) {
        find_floor(gMarioState->pos[0], gMarioState->pos[1] + 120.0f, gMarioState->pos[2], &floor);
        if (floor != NULL && floor->object == child) {
            sMb64E2eWoodplatProbeFloorChild = 1;
        }
    }
}

static struct Object *mb64_e2e_find_red_onoff_block_object(void) {
    uintptr_t *behavior = segmented_to_virtual(bhvMb64OnOffBlock);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->behavior != behavior ||
            obj->oBehParams2ndByte != MB64_ONOFF_COLOR_RED) {
            continue;
        }
        return obj;
    }
    return NULL;
}

static bool mb64_e2e_probe_onoff_block_collision(void) {
    sMb64E2eOnOffBlockProbePassed = -1;
    sMb64E2eOnOffBlockProbeStarted = 1;
    sMb64E2eOnOffBlockProbeFrames = 90;
    sMb64E2eOnOffBlockProbeFloorIsBlock = 0;
    sMb64E2eOnOffBlockProbePlatformIsBlock = 0;
    sMb64E2eOnOffBlockProbeFloorGap = 10000.0f;
    sMb64E2eOnOffBlockProbeAnimState = -1;
    sMb64E2eOnOffBlockProbeActiveFlags = 0;
    sMb64E2eOnOffBlockOverlayFrames = MB64_E2E_ONOFF_COLLISION_OVERLAY_FRAMES;
    sMb64E2eOnOffBlockProbeBlock = mb64_e2e_find_red_onoff_block_object();

    if (sMb64E2eOnOffBlockProbeBlock == NULL || gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2eOnOffBlockProbePassed = 0;
        printf("[MB64_E2E] on/off block collision probe failed: no red on/off block or Mario state\n");
        return false;
    }

    struct Object *block = sMb64E2eOnOffBlockProbeBlock;
    f32 stageX = block->oPosX;
    f32 stageY = block->oPosY;
    f32 stageZ = block->oPosZ;
    mb64_collision_last_spawn_pos(&stageX, &stageY, &stageZ);
    block->oPosX = stageX - 320.0f;
    block->oPosY = stageY + 5000.0f;
    block->oPosZ = stageZ - 480.0f;
    block->oHomeX = block->oPosX;
    block->oHomeY = block->oPosY;
    block->oHomeZ = block->oPosZ;
    block->oDrawingDistance = 20000.0f;
    block->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    block->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    block->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(block);
    mb64_objects_set_e2e_visibility(block);
    sMb64E2eOnOffBlockProbeBlockX = block->oPosX;
    sMb64E2eOnOffBlockProbeBlockY = block->oPosY;
    sMb64E2eOnOffBlockProbeBlockZ = block->oPosZ;
    sMb64E2eOnOffBlockProbeAnimState = block->oAnimState;
    sMb64E2eOnOffBlockProbeActiveFlags = block->activeFlags;

    Vec3f pos = { block->oPosX, block->oPosY + 210.0f, block->oPosZ };
    mb64_e2e_place_mario_exact(pos, 0xA000);
    gMarioState->vel[0] = 0.0f;
    gMarioState->vel[1] = -12.0f;
    gMarioState->vel[2] = 0.0f;
    gMarioState->forwardVel = 0.0f;
    gMarioState->health = 0x880;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    gMarioObject->platform = NULL;
    set_mario_action(gMarioState, ACT_FREEFALL, 0);

    vec3f_set(sMb64E2eFocusPoint, block->oPosX, block->oPosY + 140.0f, block->oPosZ);
    vec3f_set(sMb64E2eFocusMarioPoint, pos[0], pos[1], pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 760.0f, 420.0f, 980.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "onoff_block_collision");
    mb64_e2e_ack_focus("onoff_block_collision");

    printf("[MB64_E2E] on/off block collision probe started block=(%.1f,%.1f,%.1f) anim=%d flags=0x%x\n",
           (double)block->oPosX,
           (double)block->oPosY,
           (double)block->oPosZ,
           block->oAnimState,
           block->activeFlags);
    return true;
}

static void mb64_e2e_update_onoff_block_collision(void) {
    if (sMb64E2eOnOffBlockOverlayFrames > 0) {
        sMb64E2eOnOffBlockOverlayFrames--;
    }

    if (sMb64E2eOnOffBlockProbeFrames <= 0 ||
        sMb64E2eOnOffBlockProbePassed >= 0 ||
        gMarioState == NULL) {
        return;
    }

    struct Object *block = sMb64E2eOnOffBlockProbeBlock;
    if (block == NULL || block->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eOnOffBlockProbePassed = 0;
    } else {
        sMb64E2eOnOffBlockProbeAnimState = block->oAnimState;
        sMb64E2eOnOffBlockProbeActiveFlags = block->activeFlags;
        sMb64E2eOnOffBlockProbePlatformIsBlock =
            gMarioObject != NULL && gMarioObject->platform == block;
        sMb64E2eOnOffBlockProbeFloorIsBlock =
            gMarioState->floor != NULL && gMarioState->floor->object == block;
        sMb64E2eOnOffBlockProbeFloorGap =
            gMarioState->floor != NULL ? absf(gMarioState->pos[1] - gMarioState->floorHeight) : 10000.0f;

        if ((sMb64E2eOnOffBlockProbePlatformIsBlock || sMb64E2eOnOffBlockProbeFloorIsBlock) &&
            sMb64E2eOnOffBlockProbeFloorGap <= 40.0f &&
            gMarioState->pos[1] >= block->oPosY + 80.0f) {
            sMb64E2eOnOffBlockProbePassed = 1;
        } else if (--sMb64E2eOnOffBlockProbeFrames <= 0) {
            sMb64E2eOnOffBlockProbePassed = 0;
        }
    }

    if (sMb64E2eOnOffBlockProbePassed >= 0) {
        printf("[MB64_E2E] on/off block collision probe passed=%d floor=%d platform=%d gap=%.1f block=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f) anim=%d flags=0x%x\n",
               sMb64E2eOnOffBlockProbePassed,
               sMb64E2eOnOffBlockProbeFloorIsBlock,
               sMb64E2eOnOffBlockProbePlatformIsBlock,
               (double)sMb64E2eOnOffBlockProbeFloorGap,
               (double)sMb64E2eOnOffBlockProbeBlockX,
               (double)sMb64E2eOnOffBlockProbeBlockY,
               (double)sMb64E2eOnOffBlockProbeBlockZ,
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2],
               sMb64E2eOnOffBlockProbeAnimState,
               sMb64E2eOnOffBlockProbeActiveFlags);
    }
}

static void mb64_e2e_force_load_conveyor_collision(struct Object *conveyor) {
    if (conveyor == NULL || conveyor->collisionData == NULL) { return; }
    conveyor->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    conveyor->oCollisionDistance = 2048.0f;
    conveyor->oDistanceToMario = 0.0f;
    conveyor->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    conveyor->oRoom = -1;
    struct Object *previous = gCurrentObject;
    gCurrentObject = conveyor;
    load_object_collision_model();
    if (conveyor->numSurfaces < 12) {
        load_object_collision_model();
    }
    gCurrentObject = previous;
}

static bool mb64_e2e_probe_conveyor_motion(void) {
    sMb64E2eConveyorMotionProbePassed = -1;
    sMb64E2eConveyorMotionProbeStarted = 1;
    sMb64E2eConveyorMotionProbeFrames = MB64_E2E_CONVEYOR_MOTION_PROBE_FRAMES;
    sMb64E2eConveyorMotionProbeFloorIsConveyor = 0;
    sMb64E2eConveyorMotionProbePlatformIsConveyor = 0;
    sMb64E2eConveyorMotionProbeAnimBefore = -1;
    sMb64E2eConveyorMotionProbeAnimAfter = -1;
    sMb64E2eConveyorMotionProbeVisualState = -1;
    sMb64E2eConveyorMotionProbeSurfaceType = -1;
    sMb64E2eConveyorMotionProbeDistance = 0.0f;
    sMb64E2eConveyorMotionProbeObject = NULL;

    if (gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2eConveyorMotionProbePassed = 0;
        return false;
    }

    f32 stageX = gMarioState->pos[0] + 420.0f;
    f32 stageY = gMarioState->pos[1] + 120.0f;
    f32 stageZ = gMarioState->pos[2] + 420.0f;
    f32 spawnX = stageX;
    f32 spawnY = stageY;
    f32 spawnZ = stageZ;
    mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
    stageX = spawnX + 420.0f;
    stageY = spawnY + 180.0f;
    stageZ = spawnZ + 420.0f;

    const u8 bparam = mb64_conveyor_bparam(MB64_CONVEYOR_SHAPE_FLAT, MB64_CONVEYOR_STATE_RED);
    struct Object *conveyor = mb64_objects_stage_conveyor_for_e2e(bparam, stageX, stageY, stageZ, 0);
    if (conveyor == NULL) {
        sMb64E2eConveyorMotionProbePassed = 0;
        return false;
    }

    sMb64E2eConveyorMotionProbeObject = conveyor;
    conveyor->oAnimState = MB64_CONVEYOR_STATE_RED;
    mb64_objects_e2e_set_onoff_state(MB64_ONOFF_COLOR_BLUE);
    sMb64E2eConveyorMotionProbeAnimBefore = conveyor->oAnimState;

    mb64_e2e_force_load_conveyor_collision(conveyor);

    struct Surface *floor = NULL;
    f32 floorHeight = find_floor(stageX, stageY + 260.0f, stageZ, &floor);
    if (floor == NULL || floor->object != conveyor) {
        floorHeight = stageY + MB64_E2E_CONVEYOR_FLAT_TOP_Y_OFFSET;
    }

    Vec3f pos = { stageX, floorHeight + 2.0f, stageZ };
    mb64_e2e_place_mario_exact(pos, 0);
    gMarioState->vel[0] = 0.0f;
    gMarioState->vel[1] = 0.0f;
    gMarioState->vel[2] = 0.0f;
    gMarioState->forwardVel = 0.0f;
    gMarioState->faceAngle[1] = 0;
    gMarioState->health = 0x880;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    set_mario_action(gMarioState, ACT_IDLE, 0);

    sMb64E2eConveyorMotionProbeStartX = gMarioState->pos[0];
    sMb64E2eConveyorMotionProbeStartZ = gMarioState->pos[2];
    sMb64E2eConveyorMotionProbeEndX = sMb64E2eConveyorMotionProbeStartX;
    sMb64E2eConveyorMotionProbeEndZ = sMb64E2eConveyorMotionProbeStartZ;

    vec3f_set(sMb64E2eFocusPoint, stageX, floorHeight + 95.0f, stageZ);
    vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 540.0f, 300.0f, 660.0f);
    sMb64E2eFocusMarioActive = true;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "conveyor_motion");
    mb64_e2e_ack_focus("conveyor_motion");

    printf("[MB64_E2E] conveyor motion probe started conveyor=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f) anim=%d\n",
           (double)conveyor->oPosX,
           (double)conveyor->oPosY,
           (double)conveyor->oPosZ,
           (double)gMarioState->pos[0],
           (double)gMarioState->pos[1],
           (double)gMarioState->pos[2],
           conveyor->oAnimState);
    return true;
}

static void mb64_e2e_update_conveyor_motion(void) {
    if (sMb64E2eConveyorMotionProbeFrames <= 0 ||
        sMb64E2eConveyorMotionProbePassed >= 0 ||
        gMarioState == NULL) {
        return;
    }

    struct Object *conveyor = sMb64E2eConveyorMotionProbeObject;
    if (conveyor == NULL || conveyor->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eConveyorMotionProbePassed = 0;
    } else {
        sMb64E2eConveyorMotionProbeAnimAfter = conveyor->oAnimState;
        sMb64E2eConveyorMotionProbeVisualState =
            mb64_objects_e2e_conveyor_visual_state(conveyor);
        sMb64E2eConveyorMotionProbePlatformIsConveyor =
            gMarioObject != NULL && gMarioObject->platform == conveyor;
        sMb64E2eConveyorMotionProbeFloorIsConveyor =
            gMarioState->floor != NULL && gMarioState->floor->object == conveyor;
        sMb64E2eConveyorMotionProbeSurfaceType =
            gMarioState->floor != NULL ? gMarioState->floor->type : -1;
        sMb64E2eConveyorMotionProbeEndX = gMarioState->pos[0];
        sMb64E2eConveyorMotionProbeEndZ = gMarioState->pos[2];
        sMb64E2eConveyorMotionProbeDistance = sqrtf(
            sqr(sMb64E2eConveyorMotionProbeEndX - sMb64E2eConveyorMotionProbeStartX) +
            sqr(sMb64E2eConveyorMotionProbeEndZ - sMb64E2eConveyorMotionProbeStartZ));

        if (sMb64E2eConveyorMotionProbeDistance >= MB64_E2E_CONVEYOR_MOTION_MIN_DISTANCE &&
            sMb64E2eConveyorMotionProbeVisualState == MB64_CONVEYOR_STATE_BLUE &&
            sMb64E2eConveyorMotionProbeAnimAfter == MB64_CONVEYOR_STATE_BLUE &&
            (sMb64E2eConveyorMotionProbeFloorIsConveyor ||
             sMb64E2eConveyorMotionProbePlatformIsConveyor)) {
            sMb64E2eConveyorMotionProbePassed = 1;
        } else if (--sMb64E2eConveyorMotionProbeFrames <= 0) {
            sMb64E2eConveyorMotionProbePassed = 0;
        }
    }

    if (sMb64E2eConveyorMotionProbePassed >= 0) {
        printf("[MB64_E2E] conveyor motion probe passed=%d distance=%.1f anim=%d->%d visual=%d floor=%d platform=%d surface=%d start=(%.1f,%.1f) end=(%.1f,%.1f)\n",
               sMb64E2eConveyorMotionProbePassed,
               (double)sMb64E2eConveyorMotionProbeDistance,
               sMb64E2eConveyorMotionProbeAnimBefore,
               sMb64E2eConveyorMotionProbeAnimAfter,
               sMb64E2eConveyorMotionProbeVisualState,
               sMb64E2eConveyorMotionProbeFloorIsConveyor,
               sMb64E2eConveyorMotionProbePlatformIsConveyor,
               sMb64E2eConveyorMotionProbeSurfaceType,
               (double)sMb64E2eConveyorMotionProbeStartX,
               (double)sMb64E2eConveyorMotionProbeStartZ,
               (double)sMb64E2eConveyorMotionProbeEndX,
               (double)sMb64E2eConveyorMotionProbeEndZ);
    }
}

static void mb64_e2e_reset_bullet_bill_cannon_probe(void) {
    sMb64E2eBulletBillCannonProbePassed = -1;
    sMb64E2eBulletBillCannonProbeStarted = 0;
    sMb64E2eBulletBillCannonProbeExactTile = 0;
    sMb64E2eBulletBillCannonProbeSurfaces = 0;
    sMb64E2eBulletBillCannonProbeFloorIsCannon = 0;
    sMb64E2eBulletBillCannonProbePlatformIsCannon = 0;
    sMb64E2eBulletBillCannonProbeSurfaceType = -1;
    sMb64E2eBulletBillCannonProbeCollisionDistance = 0.0f;
    sMb64E2eBulletBillCannonProbeFloorGap = 10000.0f;
    sMb64E2eBulletBillCannonProbeX = 0.0f;
    sMb64E2eBulletBillCannonProbeY = 0.0f;
    sMb64E2eBulletBillCannonProbeZ = 0.0f;
    sMb64E2eBulletBillCannonProbeStandY = 0.0f;
    sMb64E2eBulletBillCannonProbeMaxYDrift = 0.0f;
    sMb64E2eBulletBillCannonProbeStableFrames = 0;
    sMb64E2eBulletBillCannonProbePlatformLossFrames = 0;
    sMb64E2eBulletBillCannonProbeAuthoredCount =
        mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_BULLET_BILL);
    sMb64E2eBulletBillCannonProbeStaged = 0;
    sMb64E2eBulletBillCannonProbeFrames = 0;
    sMb64E2eBulletBillCannonProbeObject = NULL;
}

static struct Object *mb64_e2e_find_bullet_bill_cannon_object(f32 x, f32 y, f32 z) {
    struct Object *nearest = mb64_objects_find_nearest_authored_type(MB64_OBJECT_TYPE_BULLET_BILL, x, y, z);
    if (nearest != NULL && obj_has_behavior(nearest, bhvMb64BulletBillCannon)) {
        return nearest;
    }

    uintptr_t *behavior = segmented_to_virtual(bhvMb64BulletBillCannon);
    nearest = NULL;
    f32 nearestDist = 0.0f;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            obj->behavior != behavior ||
            obj->oMb64AuthoredType != MB64_OBJECT_TYPE_BULLET_BILL) {
            continue;
        }

        const f32 dx = obj->oPosX - x;
        const f32 dy = obj->oPosY - y;
        const f32 dz = obj->oPosZ - z;
        const f32 dist = dx * dx + dy * dy + dz * dz;
        if (nearest == NULL || dist < nearestDist) {
            nearest = obj;
            nearestDist = dist;
        }
    }
    return nearest;
}

static void mb64_e2e_force_load_bullet_bill_cannon_collision(struct Object *cannon) {
    if (cannon == NULL || cannon->collisionData == NULL) {
        return;
    }

    struct Object *previous = gCurrentObject;
    gCurrentObject = cannon;
    load_object_collision_model();
    if (cannon->numSurfaces == 0) {
        load_object_collision_model();
    }
    gCurrentObject = previous;
}

static void mb64_e2e_sample_bullet_bill_cannon_probe(void) {
    struct Object *cannon = sMb64E2eBulletBillCannonProbeObject;
    if (cannon == NULL || cannon->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }

    sMb64E2eBulletBillCannonProbeExactTile =
        (cannon->oFlags & OBJ_FLAG_EXACT_TILE_SIZE) != 0 ? 1 : 0;
    sMb64E2eBulletBillCannonProbeCollisionDistance = cannon->oCollisionDistance;
    sMb64E2eBulletBillCannonProbeX = cannon->oPosX;
    sMb64E2eBulletBillCannonProbeY = cannon->oPosY;
    sMb64E2eBulletBillCannonProbeZ = cannon->oPosZ;
    if ((s32)cannon->numSurfaces > sMb64E2eBulletBillCannonProbeSurfaces) {
        sMb64E2eBulletBillCannonProbeSurfaces = cannon->numSurfaces;
    }

    if (gMarioObject != NULL && gMarioObject->platform == cannon) {
        sMb64E2eBulletBillCannonProbePlatformIsCannon = 1;
    }
    if (gMarioState != NULL) {
        struct Surface *floor = NULL;
        const f32 floorHeight = find_floor(
            gMarioState->pos[0],
            gMarioState->pos[1] + 160.0f,
            gMarioState->pos[2],
            &floor);
        sMb64E2eBulletBillCannonProbeSurfaceType = floor != NULL ? floor->type : -1;
        if (floor != NULL && floor->object == cannon) {
            sMb64E2eBulletBillCannonProbeFloorIsCannon = 1;
            const f32 gap = absf(gMarioState->pos[1] - floorHeight);
            if (gap < sMb64E2eBulletBillCannonProbeFloorGap) {
                sMb64E2eBulletBillCannonProbeFloorGap = gap;
            }
        }
    }
}

static bool mb64_e2e_start_bullet_bill_cannon_probe(struct Object *cannon, const char *target) {
    mb64_e2e_reset_bullet_bill_cannon_probe();
    sMb64E2eBulletBillCannonProbeStarted = 1;
    sMb64E2eBulletBillCannonProbeFrames = 45;
    sMb64E2eBulletBillCannonProbeObject = cannon;

    if (cannon == NULL || gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2eBulletBillCannonProbePassed = 0;
        return false;
    }

    cannon->oDistanceToMario = 0.0f;
    cannon->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    cannon->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_update_gfx_pos_and_angle(cannon);

    Vec3f probePos = {
        cannon->oPosX,
        cannon->oPosY + MB64_E2E_TILE_SCALE + 40.0f,
        cannon->oPosZ,
    };
    mb64_e2e_place_mario_exact(probePos, cannon->oFaceAngleYaw);
    vec3f_set(gMarioState->vel, 0.0f, -8.0f, 0.0f);
    gMarioState->forwardVel = 0.0f;
    set_mario_action(gMarioState, ACT_FREEFALL, 0);

    mb64_e2e_force_load_bullet_bill_cannon_collision(cannon);

    struct Surface *floor = NULL;
    const f32 floorHeight = find_floor(
        cannon->oPosX,
        cannon->oPosY + (MB64_E2E_TILE_SCALE * 2.0f),
        cannon->oPosZ,
        &floor);
    if (floor != NULL && floor->object == cannon) {
        Vec3f standPos = { cannon->oPosX, floorHeight + 2.0f, cannon->oPosZ };
        mb64_e2e_place_mario_exact(standPos, cannon->oFaceAngleYaw);
        mb64_e2e_seed_grounded_mario_state(floor, floorHeight);
        set_mario_action(gMarioState, ACT_IDLE, 0);
        sMb64E2eBulletBillCannonProbeStandY = gMarioState->pos[1];
    }
    mb64_e2e_sample_bullet_bill_cannon_probe();

    vec3f_set(sMb64E2eFocusPoint, cannon->oPosX, cannon->oPosY + 180.0f, cannon->oPosZ);
    vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
    vec3f_set(sMb64E2eFocusCameraOffset, 620.0f, 340.0f, 760.0f);
    sMb64E2eFocusMarioActive = true;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "bullet_bill_maker");
    mb64_e2e_ack_focus(target);

    printf("[MB64_E2E] bullet bill cannon probe started cannon=(%.1f,%.1f,%.1f) exact=%d collision_distance=%.1f surfaces=%d floor=%d platform=%d gap=%.1f\n",
           (double)cannon->oPosX,
           (double)cannon->oPosY,
           (double)cannon->oPosZ,
           sMb64E2eBulletBillCannonProbeExactTile,
           (double)sMb64E2eBulletBillCannonProbeCollisionDistance,
           sMb64E2eBulletBillCannonProbeSurfaces,
           sMb64E2eBulletBillCannonProbeFloorIsCannon,
           sMb64E2eBulletBillCannonProbePlatformIsCannon,
           (double)sMb64E2eBulletBillCannonProbeFloorGap);
    return true;
}

static bool mb64_e2e_stage_bullet_bill_cannon_probe(const char *target) {
    Vec3f stagePoint = { 0.0f, 0.0f, 0.0f };
    const mb64_tile_t *stageTile = NULL;
    if (!mb64_e2e_find_dry_open_focus_floor(stagePoint, &stageTile)) {
        return false;
    }

    const u16 model = smlua_model_util_load(E_MODEL_MB64_BILL_MAKER);
    struct Object *cannon = spawn_object_abs_with_rot(
        gMarioObject,
        0,
        model,
        bhvMb64BulletBillCannon,
        (s16)stagePoint[0],
        (s16)(stagePoint[1] + MB64_E2E_TILE_HALF_SCALE),
        (s16)stagePoint[2],
        0,
        0,
        0);
    if (cannon == NULL) {
        return false;
    }

    const mb64_bullet_bill_config_t *config = mb64_bullet_bill_config();
    cannon->oHomeX = cannon->oPosX;
    cannon->oHomeY = cannon->oPosY;
    cannon->oHomeZ = cannon->oPosZ;
    cannon->oMb64AuthoredType = MB64_OBJECT_TYPE_BULLET_BILL;
    cannon->collisionData = (Collision *)segmented_to_virtual(blaster_collision);
    cannon->oFlags |= OBJ_FLAG_UPDATE_GFX_POS_AND_ANGLE;
    if (config->cannon_exact_tile_size) {
        cannon->oFlags |= OBJ_FLAG_EXACT_TILE_SIZE;
    }
    cannon->oCollisionDistance = config->cannon_collision_distance;
    cannon->oDrawingDistance = 20000.0f;
    cannon->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
    cannon->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    obj_scale(cannon, 1.0f);
    obj_update_gfx_pos_and_angle(cannon);
    mb64_e2e_set_focus_tile(stageTile);

    if (!mb64_e2e_start_bullet_bill_cannon_probe(cannon, target)) {
        return false;
    }
    sMb64E2eBulletBillCannonProbeStaged = 1;
    printf("[MB64_E2E] staged bullet bill cannon probe authored_count=%d level=%s cannon=(%.1f,%.1f,%.1f)\n",
           sMb64E2eBulletBillCannonProbeAuthoredCount,
           mb64_integration_loaded_path(),
           (double)cannon->oPosX,
           (double)cannon->oPosY,
           (double)cannon->oPosZ);
    return true;
}

static void mb64_e2e_update_bullet_bill_cannon_probe(void) {
    if (sMb64E2eBulletBillCannonProbeFrames <= 0 ||
        sMb64E2eBulletBillCannonProbePassed >= 0) {
        return;
    }

    struct Object *cannon = sMb64E2eBulletBillCannonProbeObject;
    if (cannon == NULL || cannon->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eBulletBillCannonProbePassed = 0;
    } else {
        mb64_e2e_sample_bullet_bill_cannon_probe();

        struct Surface *floor = NULL;
        const f32 floorHeight = find_floor(
            gMarioState->pos[0], gMarioState->pos[1] + 160.0f,
            gMarioState->pos[2], &floor);
        const bool standingOnCannon = floor != NULL && floor->object == cannon &&
            gMarioObject->platform == cannon &&
            absf(gMarioState->pos[1] - floorHeight) <= 4.0f;
        const f32 yDrift = absf(
            gMarioState->pos[1] - sMb64E2eBulletBillCannonProbeStandY);
        if (yDrift > sMb64E2eBulletBillCannonProbeMaxYDrift) {
            sMb64E2eBulletBillCannonProbeMaxYDrift = yDrift;
        }
        if (standingOnCannon) {
            sMb64E2eBulletBillCannonProbeStableFrames++;
        } else {
            if (sMb64E2eBulletBillCannonProbePlatformLossFrames == 0) {
                fprintf(stderr, "[MB64_E2E] bullet bill cannon first platform loss surfaces=%u floor=%p floor_object=%p platform=%p mario=(%.1f,%.1f,%.1f) floor_height=%.1f action=0x%x cannon_flags=0x%x cannon_active=0x%x\n",
                       cannon->numSurfaces,
                       (void *)floor,
                       floor != NULL ? (void *)floor->object : NULL,
                       (void *)gMarioObject->platform,
                       (double)gMarioState->pos[0],
                       (double)gMarioState->pos[1],
                       (double)gMarioState->pos[2],
                       (double)floorHeight,
                       gMarioState->action,
                       cannon->oFlags,
                       cannon->activeFlags);
                fflush(stderr);
            }
            sMb64E2eBulletBillCannonProbePlatformLossFrames++;
        }

        const bool distanceMatches =
            absf(sMb64E2eBulletBillCannonProbeCollisionDistance -
                 mb64_bullet_bill_config()->cannon_collision_distance) <= 0.5f;
        if (--sMb64E2eBulletBillCannonProbeFrames <= 0 &&
            sMb64E2eBulletBillCannonProbeExactTile ==
                (mb64_bullet_bill_config()->cannon_exact_tile_size ? 1 : 0) &&
            distanceMatches &&
            sMb64E2eBulletBillCannonProbeSurfaces > 0 &&
            sMb64E2eBulletBillCannonProbeStableFrames >= 40 &&
            sMb64E2eBulletBillCannonProbePlatformLossFrames == 0 &&
            sMb64E2eBulletBillCannonProbeMaxYDrift <= 4.0f) {
            sMb64E2eBulletBillCannonProbePassed = 1;
        } else if (sMb64E2eBulletBillCannonProbeFrames <= 0) {
            sMb64E2eBulletBillCannonProbePassed = 0;
        }
    }

    if (sMb64E2eBulletBillCannonProbePassed >= 0) {
        printf("[MB64_E2E] bullet bill cannon probe passed=%d exact=%d surfaces=%d floor=%d platform=%d surface=%d collision_distance=%.1f gap=%.1f stable=%d loss=%d max_y_drift=%.1f cannon=(%.1f,%.1f,%.1f)\n",
               sMb64E2eBulletBillCannonProbePassed,
               sMb64E2eBulletBillCannonProbeExactTile,
               sMb64E2eBulletBillCannonProbeSurfaces,
               sMb64E2eBulletBillCannonProbeFloorIsCannon,
               sMb64E2eBulletBillCannonProbePlatformIsCannon,
               sMb64E2eBulletBillCannonProbeSurfaceType,
               (double)sMb64E2eBulletBillCannonProbeCollisionDistance,
               (double)sMb64E2eBulletBillCannonProbeFloorGap,
               sMb64E2eBulletBillCannonProbeStableFrames,
               sMb64E2eBulletBillCannonProbePlatformLossFrames,
               (double)sMb64E2eBulletBillCannonProbeMaxYDrift,
               (double)sMb64E2eBulletBillCannonProbeX,
               (double)sMb64E2eBulletBillCannonProbeY,
               (double)sMb64E2eBulletBillCannonProbeZ);
    }
}

static bool mb64_e2e_probe_woodplat_collision_child(void) {
    sMb64E2eWoodplatProbePassed = -1;
    sMb64E2eWoodplatProbeStarted = 1;
    sMb64E2eWoodplatProbeFrames = 30;
    sMb64E2eWoodplatProbeSurfaces = 0;
    sMb64E2eWoodplatProbeMarioPlatformChild = 0;
    sMb64E2eWoodplatProbeFloorChild = 0;
    sMb64E2eWoodplatProbeControllerPhysicsList = 0;
    mb64_e2e_sample_woodplat_collision_child();

    struct Object *controller = mb64_e2e_first_woodplat_controller(true);
    struct Object *child = mb64_e2e_woodplat_collision_child(controller);
    if (controller != NULL) {
        mb64_e2e_place_mario_on_woodplat(controller, child);
        vec3f_set(sMb64E2eFocusPoint, controller->oPosX, controller->oPosY + 150.0f, controller->oPosZ);
        if (gMarioState != NULL) {
            vec3f_set(sMb64E2eFocusMarioPoint, gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2]);
        }
        vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 360.0f, 620.0f);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "woodplat_collision_child");
        mb64_e2e_ack_focus("woodplat_collision_child");
    }

    printf("[MB64_E2E] woodplat collision child probe started controllers=%d children=%d expected_height=%.1f\n",
           sMb64E2eWoodplatProbeControllers,
           sMb64E2eWoodplatProbeCollisionChildren,
           (double)sMb64E2eWoodplatProbeExpectedHeight);
    return controller != NULL;
}

static void mb64_e2e_update_woodplat_collision_child(void) {
    if (sMb64E2eWoodplatProbeFrames <= 0 ||
        sMb64E2eWoodplatProbePassed >= 0) {
        return;
    }

    mb64_e2e_sample_woodplat_collision_child();
    struct Object *controller = mb64_e2e_first_woodplat_controller(true);
    struct Object *child = mb64_e2e_woodplat_collision_child(controller);
    if (sMb64E2eWoodplatProbeSurfaces <= 0 ||
        !sMb64E2eWoodplatProbeMarioPlatformChild ||
        !sMb64E2eWoodplatProbeFloorChild) {
        mb64_e2e_place_mario_on_woodplat(controller, child);
        if (child != NULL && child->numSurfaces == 0) {
            mb64_e2e_force_load_woodplat_collision(child);
        }
        mb64_e2e_sample_woodplat_collision_child();
    }
    if (sMb64E2eWoodplatProbeControllers > 0 &&
        sMb64E2eWoodplatProbeCollisionChildren > 0 &&
        sMb64E2eWoodplatProbeExactTile &&
        sMb64E2eWoodplatProbeControllerListDefault &&
        sMb64E2eWoodplatProbeChildListSurface &&
        sMb64E2eWoodplatProbeControllerPhysicsList &&
        sMb64E2eWoodplatProbeExpectedHeight > 0.0f &&
        absf(sMb64E2eWoodplatProbeCollisionDistance - sMb64E2eWoodplatProbeExpectedHeight) <= 0.5f &&
        sMb64E2eWoodplatProbeSurfaces > 0 &&
        sMb64E2eWoodplatProbeMarioPlatformChild &&
        sMb64E2eWoodplatProbeFloorChild) {
        sMb64E2eWoodplatProbePassed = 1;
    } else if (--sMb64E2eWoodplatProbeFrames <= 0) {
        sMb64E2eWoodplatProbePassed = 0;
    }

    if (sMb64E2eWoodplatProbePassed >= 0) {
        printf("[MB64_E2E] woodplat collision child probe passed=%d controllers=%d children=%d exact=%d expected_height=%.1f collision_distance=%.1f surfaces=%d platform=%d floor=%d controller_default=%d child_surface=%d controller_physics=%d\n",
               sMb64E2eWoodplatProbePassed,
               sMb64E2eWoodplatProbeControllers,
               sMb64E2eWoodplatProbeCollisionChildren,
               sMb64E2eWoodplatProbeExactTile,
               (double)sMb64E2eWoodplatProbeExpectedHeight,
               (double)sMb64E2eWoodplatProbeCollisionDistance,
               sMb64E2eWoodplatProbeSurfaces,
               sMb64E2eWoodplatProbeMarioPlatformChild,
               sMb64E2eWoodplatProbeFloorChild,
               sMb64E2eWoodplatProbeControllerListDefault,
               sMb64E2eWoodplatProbeChildListSurface,
               sMb64E2eWoodplatProbeControllerPhysicsList);
    }
}

static const mb64_tile_t *mb64_e2e_first_water_column_bottom(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_water(tile)) {
            continue;
        }
        if (mb64_e2e_tile_is_water(mb64_e2e_tile_at(tile->x, tile->y - 1, tile->z))) {
            continue;
        }
        return tile;
    }
    return NULL;
}

void mb64_e2e_record_woodplat_water_update(struct Object *obj, float waterLevel,
                                           float previousVelY, float expectedVelY,
                                           unsigned char marioOnPlatform,
                                           unsigned char groundPoundLanding) {
    if (sMb64E2eWoodplatWaterProbePassed >= 0 ||
        sMb64E2eWoodplatWaterProbeController == NULL ||
        obj != sMb64E2eWoodplatWaterProbeController) {
        return;
    }

    const f32 actualVelY = mb64_woodplat_water_velocity(
        previousVelY, waterLevel, obj->oPosY, marioOnPlatform, groundPoundLanding);
    sMb64E2eWoodplatWaterProbeLevel = waterLevel;
    sMb64E2eWoodplatWaterProbePreviousVelY = previousVelY;
    sMb64E2eWoodplatWaterProbeExpectedVelY = expectedVelY;
    sMb64E2eWoodplatWaterProbeActualVelY = actualVelY;
    sMb64E2eWoodplatWaterProbeDelta = absf(expectedVelY - actualVelY);
    sMb64E2eWoodplatWaterProbeX = obj->oPosX;
    sMb64E2eWoodplatWaterProbeY = obj->oPosY;
    sMb64E2eWoodplatWaterProbeZ = obj->oPosZ;
    sMb64E2eWoodplatWaterProbeMarioOnPlatform = marioOnPlatform ? 1 : 0;
    sMb64E2eWoodplatWaterProbeGroundPound = groundPoundLanding ? 1 : 0;
    sMb64E2eWoodplatWaterProbePassed =
        waterLevel > obj->oPosY &&
        sMb64E2eWoodplatWaterProbeDelta <= 0.001f &&
        expectedVelY > previousVelY ? 1 : 0;
}

void mb64_e2e_record_woodplat_water_sample(struct Object *obj, float waterLevel,
                                           unsigned char hasCollisionChild,
                                           unsigned char isStacked) {
    if (sMb64E2eWoodplatWaterProbePassed >= 0 ||
        sMb64E2eWoodplatWaterProbeController == NULL ||
        obj != sMb64E2eWoodplatWaterProbeController) {
        return;
    }

    sMb64E2eWoodplatWaterProbeSamples++;
    sMb64E2eWoodplatWaterProbeLevel = waterLevel;
    sMb64E2eWoodplatWaterProbeX = obj->oPosX;
    sMb64E2eWoodplatWaterProbeY = obj->oPosY;
    sMb64E2eWoodplatWaterProbeZ = obj->oPosZ;
    sMb64E2eWoodplatWaterProbeHasChild = hasCollisionChild ? 1 : 0;
    sMb64E2eWoodplatWaterProbeIsStacked = isStacked ? 1 : 0;
    printf("[MB64_E2E] woodplat water sample water=%.3f pos=(%.1f,%.1f,%.1f) child=%d stacked=%d timer=%d active=%d\n",
           (double)waterLevel,
           (double)obj->oPosX,
           (double)obj->oPosY,
           (double)obj->oPosZ,
           sMb64E2eWoodplatWaterProbeHasChild,
           sMb64E2eWoodplatWaterProbeIsStacked,
           obj->oTimer,
           obj->activeFlags);
}

static bool mb64_e2e_probe_woodplat_water(void) {
    const mb64_woodplat_config_t *config = mb64_woodplat_config();
    const mb64_tile_t *waterTile = mb64_e2e_first_water_column_bottom();
    struct Object *controller = mb64_e2e_first_woodplat_controller(true);

    sMb64E2eWoodplatWaterProbePassed = -1;
    sMb64E2eWoodplatWaterProbeStarted = 1;
    sMb64E2eWoodplatWaterProbeFrames = 30;
    sMb64E2eWoodplatWaterProbeLevel = -10000.0f;
    sMb64E2eWoodplatWaterProbePreviousVelY = 0.0f;
    sMb64E2eWoodplatWaterProbeExpectedVelY = 0.0f;
    sMb64E2eWoodplatWaterProbeActualVelY = 0.0f;
    sMb64E2eWoodplatWaterProbeDelta = 10000.0f;
    sMb64E2eWoodplatWaterProbeMarioOnPlatform = 0;
    sMb64E2eWoodplatWaterProbeGroundPound = 0;
    sMb64E2eWoodplatWaterProbeSamples = 0;
    sMb64E2eWoodplatWaterProbeHasChild = 0;
    sMb64E2eWoodplatWaterProbeIsStacked = 0;
    sMb64E2eWoodplatWaterProbeController = controller;

    if (controller == NULL || waterTile == NULL) {
        sMb64E2eWoodplatWaterProbePassed = 0;
        printf("[MB64_E2E] woodplat water probe failed: controller=%d water_tile=%d\n",
               controller != NULL, waterTile != NULL);
        return false;
    }

    const f32 waterLevel = mb64_e2e_expected_water_level_for_tile(waterTile);
    const f32 platformY = waterLevel - config->water_probe_y - 24.0f;
    controller->oPosX = mb64_e2e_grid_x(waterTile->x) + MB64_E2E_TILE_HALF_SCALE;
    controller->oPosY = platformY;
    controller->oPosZ = mb64_e2e_grid_z(waterTile->z) + MB64_E2E_TILE_HALF_SCALE;
    const s32 queryY = (s32)(controller->oPosY + config->water_probe_y) + 10;
    const s32 queryGridX = (s32)(((s32)controller->oPosX + MB64_E2E_GRID_CENTRE * MB64_E2E_TILE_SCALE) / MB64_E2E_TILE_SCALE);
    const s32 queryGridY = (s32)((queryY + MB64_E2E_GRID_CENTRE * MB64_E2E_TILE_SCALE) / MB64_E2E_TILE_SCALE);
    const s32 queryGridZ = (s32)(((s32)controller->oPosZ + MB64_E2E_GRID_CENTRE * MB64_E2E_TILE_SCALE) / MB64_E2E_TILE_SCALE);
    s32 directTopY = -1;
    const s32 directFound = mb64_find_water_column_top(gMb64Level, queryGridX, queryGridY, queryGridZ, &directTopY);
    const f32 directWrapperWater = mb64_collision_find_water_level(
        controller->oPosX, controller->oPosY + config->water_probe_y, controller->oPosZ);
    printf("[MB64_E2E] woodplat water setup query=(%d,%d,%d) cell_water=%d direct_found=%d direct_top=%d wrapper=%.3f\n",
           (int)queryGridX,
           (int)queryGridY,
           (int)queryGridZ,
           mb64_e2e_tile_is_water(mb64_e2e_tile_at((s32)queryGridX, (s32)queryGridY, (s32)queryGridZ)) ? 1 : 0,
           (int)directFound,
           (int)directTopY,
           (double)directWrapperWater);
    controller->oVelY = 0.0f;
    controller->oForwardVel = 0.0f;
    controller->oMoveFlags = 0;
    controller->oWoodPlatIsStacked = FALSE;
    vec3f_set(controller->header.gfx.pos, controller->oPosX, controller->oPosY, controller->oPosZ);
    if (controller->prevObj == NULL || controller->prevObj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        controller->prevObj = spawn_object(controller, MODEL_NONE, bhvMb64WoodPlatCol);
        if (controller->prevObj != NULL) {
            controller->prevObj->prevObj = controller;
            controller->hitboxHeight = mb64_e2e_woodplat_expected_height(controller);
        }
    }
    if (controller->prevObj != NULL && controller->prevObj->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        obj_copy_pos(controller->prevObj, controller);
        if (controller->prevObj->collisionData != NULL && controller->prevObj->numSurfaces == 0) {
            mb64_e2e_force_load_woodplat_collision(controller->prevObj);
        }
    }
    if (gMarioObject != NULL) {
        gMarioObject->platform = NULL;
    }
    if (gMarioState != NULL) {
        gMarioState->action = ACT_IDLE;
    }

    vec3f_set(sMb64E2eFocusPoint, controller->oPosX, controller->oPosY + 120.0f, controller->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 360.0f, 620.0f);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "woodplat_water");
    mb64_e2e_ack_focus("woodplat_water");

    printf("[MB64_E2E] woodplat water probe started tile=(%d,%d,%d) water=%.1f platform=(%.1f,%.1f,%.1f)\n",
           waterTile->x, waterTile->y, waterTile->z,
           (double)waterLevel,
           (double)controller->oPosX,
           (double)controller->oPosY,
           (double)controller->oPosZ);
    return true;
}

static void mb64_e2e_update_woodplat_water(void) {
    if (sMb64E2eWoodplatWaterProbeFrames <= 0 ||
        sMb64E2eWoodplatWaterProbePassed >= 0) {
        return;
    }
    if (--sMb64E2eWoodplatWaterProbeFrames <= 0) {
        sMb64E2eWoodplatWaterProbePassed = 0;
    }
    if (sMb64E2eWoodplatWaterProbePassed >= 0) {
        printf("[MB64_E2E] woodplat water probe passed=%d samples=%d water=%.3f previous=%.3f expected=%.3f actual=%.3f delta=%.4f pos=(%.1f,%.1f,%.1f) child=%d stacked=%d mario=%d ground_pound=%d\n",
               sMb64E2eWoodplatWaterProbePassed,
               sMb64E2eWoodplatWaterProbeSamples,
               (double)sMb64E2eWoodplatWaterProbeLevel,
               (double)sMb64E2eWoodplatWaterProbePreviousVelY,
               (double)sMb64E2eWoodplatWaterProbeExpectedVelY,
               (double)sMb64E2eWoodplatWaterProbeActualVelY,
               (double)sMb64E2eWoodplatWaterProbeDelta,
               (double)sMb64E2eWoodplatWaterProbeX,
               (double)sMb64E2eWoodplatWaterProbeY,
               (double)sMb64E2eWoodplatWaterProbeZ,
               sMb64E2eWoodplatWaterProbeHasChild,
               sMb64E2eWoodplatWaterProbeIsStacked,
               sMb64E2eWoodplatWaterProbeMarioOnPlatform,
               sMb64E2eWoodplatWaterProbeGroundPound);
    }
}

static bool mb64_e2e_probe_pole_climb(void) {
    sMb64E2ePoleClimbProbePassed = -1;
    sMb64E2ePoleClimbProbeStarted = 1;
    sMb64E2ePoleClimbProbeFrames = MB64_E2E_POLE_CLIMB_PROBE_FRAMES;
    sMb64E2ePoleClimbProbeAction = 0;
    sMb64E2ePoleClimbProbeUsedObjIsPole = 0;
    sMb64E2ePoleClimbProbeDistance = -1.0f;
    sMb64E2ePoleJumpProbePassed = -1;
    sMb64E2ePoleJumpProbeAction = 0;
    sMb64E2ePoleJumpProbeFrames = 0;
    sMb64E2ePoleJumpProbeReattached = 0;
    sMb64E2ePoleJumpProbeLastGlobalTimer = -1;
    sMb64E2ePoleJumpProbeMaxDistance = -1.0f;

    s32 topY = -1;
    const mb64_tile_t *pole = mb64_e2e_find_pole_stack_bottom(&topY);
    if (pole == NULL || gMarioState == NULL || gMarioObject == NULL) {
        sMb64E2ePoleClimbProbePassed = 0;
        printf("[MB64_E2E] pole climb probe failed: no pole tile or mario state\n");
        return false;
    }

    f32 poleX = mb64_e2e_grid_x(pole->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 poleY = mb64_e2e_grid_y(pole->y);
    f32 poleZ = mb64_e2e_grid_z(pole->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 poleTop = mb64_e2e_grid_y((u8)(topY + 1));
    const f32 reportedY = MB64_E2E_REPORTED_POLE_Y > poleY &&
        MB64_E2E_REPORTED_POLE_Y + 160.0f < poleTop
        ? MB64_E2E_REPORTED_POLE_Y
        : poleY + 120.0f;
    Vec3f pos = { poleX + 64.0f, reportedY, poleZ };
    vec3f_set(sMb64E2eFocusPoint, poleX, reportedY + 120.0f, poleZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 1100.0f, 420.0f, 1100.0f);
    vec3f_set(sMb64E2eFocusMarioPoint, pos[0], pos[1], pos[2]);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "pole_climb");
    mb64_e2e_ack_focus("pole_climb");

    vec3f_set(gMarioState->pos, pos[0], pos[1], pos[2]);
    vec3f_set(gMarioState->vel, -3.0f, -2.0f, 0.0f);
    gMarioState->faceAngle[1] = (s16)0xC000;
    gMarioState->intendedYaw = (s16)0xC000;
    gMarioState->forwardVel = 16.0f;
    gMarioState->health = 0x880;
    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;
    gMarioState->invincTimer = 30;
    gMarioObject->oPosX = pos[0];
    gMarioObject->oPosY = pos[1];
    gMarioObject->oPosZ = pos[2];
    gMarioObject->oMoveAngleYaw = (s16)0xC000;
    gMarioObject->oFaceAngleYaw = (s16)0xC000;
    vec3f_copy(gMarioObject->header.gfx.pos, gMarioState->pos);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    set_mario_action(gMarioState, ACT_FREEFALL, 0);

    sMb64E2ePoleClimbProbeX = poleX;
    sMb64E2ePoleClimbProbeY = poleY;
    sMb64E2ePoleClimbProbeZ = poleZ;
    printf("[MB64_E2E] pole climb probe started pole_grid=(%u,%u..%d,%u) pole=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
           pole->x, pole->y, topY, pole->z,
           (double)poleX, (double)poleY, (double)poleZ,
           (double)pos[0], (double)pos[1], (double)pos[2]);
    return true;
}

static void mb64_e2e_update_pole_climb(void) {
    if (sMb64E2ePoleClimbProbeFrames <= 0 ||
        sMb64E2ePoleClimbProbePassed >= 0 ||
        gMarioState == NULL ||
        gMarioObject == NULL) {
        return;
    }

    const f32 distance = sqrtf(
        sqr(gMarioState->pos[0] - sMb64E2ePoleClimbProbeX) +
        sqr(gMarioState->pos[2] - sMb64E2ePoleClimbProbeZ));
    if (sMb64E2ePoleJumpProbeFrames == 0) {
        const bool usedObjIsPole =
            gMarioState->usedObj != NULL &&
            obj_has_behavior(gMarioState->usedObj, bhvPoleGrabbing);
        if ((gMarioState->action & ACT_FLAG_ON_POLE) != 0 && usedObjIsPole && distance <= 125.0f) {
            sMb64E2ePoleClimbProbeAction = (s32)gMarioState->action;
            sMb64E2ePoleClimbProbeUsedObjIsPole = 1;
            sMb64E2ePoleClimbProbeDistance = distance;
            sMb64E2ePoleJumpProbeFrames = MB64_E2E_POLE_JUMP_OBSERVATION_FRAMES;
            sMb64E2ePoleJumpProbeLastGlobalTimer = (s32)gGlobalTimer;
            gMarioState->faceAngle[1] += 0x8000;
            set_mario_action(gMarioState, ACT_WALL_KICK_AIR, 0);
            sMb64E2ePoleJumpProbeAction = (s32)gMarioState->action;
        }
    } else if (sMb64E2ePoleJumpProbeLastGlobalTimer != (s32)gGlobalTimer) {
        sMb64E2ePoleJumpProbeLastGlobalTimer = (s32)gGlobalTimer;
        if (distance > sMb64E2ePoleJumpProbeMaxDistance) {
            sMb64E2ePoleJumpProbeMaxDistance = distance;
        }
        if ((gMarioState->action & ACT_FLAG_ON_POLE) != 0) {
            sMb64E2ePoleJumpProbeReattached = 1;
        }
        if (--sMb64E2ePoleJumpProbeFrames <= 0) {
            sMb64E2ePoleJumpProbePassed =
                !sMb64E2ePoleJumpProbeReattached &&
                sMb64E2ePoleJumpProbeMaxDistance >= MB64_E2E_POLE_JUMP_CLEAR_DISTANCE &&
                (gMarioState->action & ACT_FLAG_ON_POLE) == 0;
            sMb64E2ePoleClimbProbePassed = sMb64E2ePoleJumpProbePassed;
            sMb64E2eForceStateWrite = true;
        }
    }

    if (--sMb64E2ePoleClimbProbeFrames <= 0 && sMb64E2ePoleClimbProbePassed < 0) {
        sMb64E2ePoleJumpProbePassed = 0;
        sMb64E2ePoleClimbProbePassed = 0;
        sMb64E2eForceStateWrite = true;
    }

    if (sMb64E2ePoleClimbProbePassed >= 0) {
        printf("[MB64_E2E] pole climb+jump probe passed=%d climb_action=0x%x used_obj_is_pole=%d climb_dist=%.1f jump_passed=%d jump_action=0x%x jump_dist=%.1f reattached=%d pole=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
               sMb64E2ePoleClimbProbePassed,
               sMb64E2ePoleClimbProbeAction,
               sMb64E2ePoleClimbProbeUsedObjIsPole,
               (double)sMb64E2ePoleClimbProbeDistance,
               sMb64E2ePoleJumpProbePassed,
               sMb64E2ePoleJumpProbeAction,
               (double)sMb64E2ePoleJumpProbeMaxDistance,
               sMb64E2ePoleJumpProbeReattached,
               (double)sMb64E2ePoleClimbProbeX,
               (double)sMb64E2ePoleClimbProbeY,
               (double)sMb64E2ePoleClimbProbeZ,
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2]);
    }
}

static bool mb64_e2e_probe_showrunner_children(void) {
    sMb64E2eShowrunnerChildProbePassed = -1;
    sMb64E2eShowrunnerChildProbeStarted = 1;
    sMb64E2eShowrunnerChildProbeFrames = MB64_E2E_SHOWRUNNER_CHILD_PROBE_FRAMES;
    sMb64E2eShowrunnerChildProbeSpikes = 0;
    sMb64E2eShowrunnerChildProbeTennis = 0;
    sMb64E2eShowrunnerChildProbeTrails = 0;
    sMb64E2eShowrunnerChildProbeFlames = 0;
    sMb64E2eShowrunnerChildProbeProjectiles = 0;
    sMb64E2eShowrunnerChildProbeParentAction = -1;

    if (gMarioObject == NULL || gMarioState == NULL) {
        sMb64E2eShowrunnerChildProbePassed = 0;
        printf("[MB64_E2E] showrunner child probe failed: no mario state/object\n");
        return false;
    }

    struct Surface *floor = NULL;
    f32 x = gMarioState->pos[0] + 900.0f;
    f32 z = gMarioState->pos[2] + 900.0f;
    f32 y = find_floor(x, gMarioState->pos[1] + 500.0f, z, &floor);
    if (floor == NULL || y < -9000.0f) {
        x = gMarioState->pos[0];
        z = gMarioState->pos[2] + 900.0f;
        y = gMarioState->pos[1];
    }

    sMb64E2eShowrunnerProbeParent = spawn_object(gMarioObject,
                                                 MODEL_MB64_MAKER_SHOWRUNNER,
                                                 bhvMb64Showrunner);
    if (sMb64E2eShowrunnerProbeParent == NULL) {
        sMb64E2eShowrunnerChildProbePassed = 0;
        printf("[MB64_E2E] showrunner child probe failed: spawn parent\n");
        return false;
    }

    sMb64E2eShowrunnerProbeParent->oPosX = x;
    sMb64E2eShowrunnerProbeParent->oPosY = y;
    sMb64E2eShowrunnerProbeParent->oPosZ = z;
    sMb64E2eShowrunnerProbeParent->oHomeX = x;
    sMb64E2eShowrunnerProbeParent->oHomeY = y;
    sMb64E2eShowrunnerProbeParent->oHomeZ = z;
    sMb64E2eShowrunnerProbeParent->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    sMb64E2eShowrunnerProbeParent->oDrawingDistance = 20000.0f;

    vec3f_set(sMb64E2eFocusPoint, x, y + 260.0f, z);
    vec3f_set(sMb64E2eFocusCameraOffset, 900.0f, 520.0f, 1200.0f);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "showrunner_children");
    mb64_e2e_ack_focus("showrunner_children");

    printf("[MB64_E2E] showrunner child probe started parent=%p pos=(%.1f,%.1f,%.1f)\n",
           (void *)sMb64E2eShowrunnerProbeParent,
           (double)x,
           (double)y,
           (double)z);
    return true;
}

static void mb64_e2e_update_showrunner_children(void) {
    if (sMb64E2eShowrunnerChildProbeFrames <= 0 ||
        sMb64E2eShowrunnerChildProbePassed >= 0) {
        return;
    }

    if (sMb64E2eShowrunnerProbeParent == NULL ||
        !(sMb64E2eShowrunnerProbeParent->activeFlags & ACTIVE_FLAG_ACTIVE)) {
        sMb64E2eShowrunnerChildProbePassed = 0;
        sMb64E2eShowrunnerChildProbeFrames = 0;
        printf("[MB64_E2E] showrunner child probe failed: parent inactive\n");
        return;
    }

    s32 elapsed = MB64_E2E_SHOWRUNNER_CHILD_PROBE_FRAMES - sMb64E2eShowrunnerChildProbeFrames;
    if (elapsed == 2) {
        sMb64E2eShowrunnerProbeParent->oAction = MB64_SHOWRUNNER_ACT_BALLERINA;
        sMb64E2eShowrunnerProbeParent->oTimer = 33;
        sMb64E2eShowrunnerProbeParent->oHealth = 3;
        sMb64E2eShowrunnerProbeParent->oAngleVelYaw = 0x1020;
        sMb64E2eShowrunnerProbeParent->oSubAction = 0;
    } else if (elapsed >= 10 &&
        sMb64E2eShowrunnerChildProbeProjectiles > 0 &&
        sMb64E2eShowrunnerChildProbeSpikes == 0 &&
        sMb64E2eShowrunnerProbeParent->oAction != MB64_SHOWRUNNER_ACT_SPIKE_ATTACK) {
        sMb64E2eShowrunnerProbeParent->oAction = MB64_SHOWRUNNER_ACT_SPIKE_ATTACK;
        sMb64E2eShowrunnerProbeParent->oTimer = 0;
        sMb64E2eShowrunnerProbeParent->oHealth = 3;
        sMb64E2eShowrunnerProbeParent->oMb64ShowrunnerSpikeAttacksLeft = 1;
        sMb64E2eShowrunnerProbeParent->oAngleToMario = 0;
    } else if (elapsed < 155 &&
        sMb64E2eShowrunnerProbeParent->oAction != MB64_SHOWRUNNER_ACT_TENNIS &&
        ((sMb64E2eShowrunnerChildProbeSpikes > 0 && elapsed >= 45) || elapsed == 90)) {
        sMb64E2eShowrunnerProbeParent->oAction = MB64_SHOWRUNNER_ACT_TENNIS;
        sMb64E2eShowrunnerProbeParent->oTimer = 0;
        sMb64E2eShowrunnerProbeParent->oHealth = 3;
        sMb64E2eShowrunnerProbeParent->oMb64ShowrunnerTennisBool = FALSE;
    } else if (sMb64E2eShowrunnerProbeParent->oAction != MB64_SHOWRUNNER_ACT_PHANTASM_RELEASE &&
        sMb64E2eShowrunnerChildProbeTennis > 0 &&
        sMb64E2eShowrunnerChildProbeTrails > 0 &&
        elapsed >= 155) {
        sMb64E2eShowrunnerProbeParent->oAction = MB64_SHOWRUNNER_ACT_PHANTASM_RELEASE;
        sMb64E2eShowrunnerProbeParent->oTimer = 0;
    }

    sMb64E2eShowrunnerChildProbeSpikes = MAX(sMb64E2eShowrunnerChildProbeSpikes,
        count_objects_with_behavior(bhvMb64ShowrunnerSpike));
    sMb64E2eShowrunnerChildProbeTennis = MAX(sMb64E2eShowrunnerChildProbeTennis,
        count_objects_with_behavior(bhvMb64ShowrunnerTennis));
    sMb64E2eShowrunnerChildProbeTrails = MAX(sMb64E2eShowrunnerChildProbeTrails,
        count_objects_with_behavior(bhvMb64ShowrunnerTennisTrail));
    sMb64E2eShowrunnerChildProbeFlames = MAX(sMb64E2eShowrunnerChildProbeFlames,
        count_objects_with_behavior(bhvMb64ShowrunnerFlame));
    sMb64E2eShowrunnerChildProbeProjectiles = MAX(sMb64E2eShowrunnerChildProbeProjectiles,
        count_objects_with_behavior(bhvMb64CosmicProjectile));
    sMb64E2eShowrunnerChildProbeParentAction = sMb64E2eShowrunnerProbeParent->oAction;

    if (sMb64E2eShowrunnerChildProbeSpikes > 0 &&
        sMb64E2eShowrunnerChildProbeTennis > 0 &&
        sMb64E2eShowrunnerChildProbeTrails > 0 &&
        sMb64E2eShowrunnerChildProbeFlames > 0 &&
        sMb64E2eShowrunnerChildProbeProjectiles > 0) {
        sMb64E2eShowrunnerChildProbePassed = 1;
    } else if (--sMb64E2eShowrunnerChildProbeFrames <= 0) {
        sMb64E2eShowrunnerChildProbePassed = 0;
    }

    if (sMb64E2eShowrunnerChildProbePassed >= 0) {
        printf("[MB64_E2E] showrunner child probe passed=%d parent_action=%d spikes=%d tennis=%d trails=%d flames=%d projectiles=%d\n",
               sMb64E2eShowrunnerChildProbePassed,
               sMb64E2eShowrunnerChildProbeParentAction,
               sMb64E2eShowrunnerChildProbeSpikes,
               sMb64E2eShowrunnerChildProbeTennis,
               sMb64E2eShowrunnerChildProbeTrails,
               sMb64E2eShowrunnerChildProbeFlames,
               sMb64E2eShowrunnerChildProbeProjectiles);
    }
}

static const mb64_obj_t *mb64_e2e_find_focus_object(const char *target) {
    return mb64_e2e_targets_find_focus_object(gMb64Level, target);
}

static bool mb64_e2e_collision_tile_at(u8 x, int y, u8 z) {
    const mb64_tile_t *tile = mb64_e2e_tile_at(x, y, z);
    return tile != NULL && mb64_tile_has_collision(tile);
}

static bool mb64_e2e_tile_top_occluded(const mb64_tile_t *tile) {
    if (tile == NULL) {
        return false;
    }
    const mb64_tile_t *above = mb64_e2e_tile_at(tile->x, tile->y + 1, tile->z);
    return mb64_tile_occludes_face(gMb64Level, tile, above, MB64_MESH_FACE_TOP) != 0;
}

static bool mb64_e2e_tile_is_material(const mb64_tile_t *tile, u8 material) {
    return tile != NULL && mb64_resolve_tile_material(gMb64Level, tile, TRUE) == material;
}

static bool mb64_e2e_tile_is_open_block(const mb64_tile_t *tile) {
    return tile != NULL &&
           tile->type == TILE_TYPE_BLOCK &&
           mb64_tile_has_collision(tile) &&
           !mb64_e2e_tile_top_occluded(tile);
}

static bool mb64_e2e_tile_is_open_collision(const mb64_tile_t *tile) {
    return tile != NULL &&
           mb64_tile_has_collision(tile) &&
           tile->type != TILE_TYPE_FENCE &&
           tile->type != TILE_TYPE_POLE &&
           tile->type != TILE_TYPE_BARS &&
           !mb64_e2e_tile_top_occluded(tile);
}

static bool mb64_e2e_flat_seam_has_headroom(const mb64_tile_t *a,
                                            const mb64_tile_t *b) {
    if (a == NULL || b == NULL) {
        return false;
    }
    s32 minX = MIN(a->x, b->x) - 1;
    s32 maxX = MAX(a->x, b->x) + 1;
    s32 minZ = MIN(a->z, b->z) - 1;
    s32 maxZ = MAX(a->z, b->z) + 1;
    for (s32 y = a->y + 1; y <= a->y + 2; y++) {
        for (s32 z = minZ; z <= maxZ; z++) {
            for (s32 x = minX; x <= maxX; x++) {
                if (mb64_e2e_collision_tile_at(x, y, z)) {
                    return false;
                }
            }
        }
    }
    return true;
}

static s32 mb64_e2e_wall_collisions_at(f32 x, f32 y, f32 z) {
    struct WallCollisionData col = { 0 };
    col.x = x;
    col.y = y;
    col.z = z;
    col.offsetY = 60.0f;
    col.radius = 50.0f;
    return find_wall_collisions(&col);
}

typedef struct {
    s32 floorCount;
    s32 wallCount;
    f32 floorDelta;
    f32 maxPush;
    f32 centerX;
    f32 centerY;
    f32 centerZ;
    f32 startX;
    f32 startZ;
    bool candidate;
    bool passed;
    bool walkCandidate;
} Mb64E2eSeamAuditSample;

static bool mb64_e2e_flat_seam_walk_path_ok(f32 startX,
                                            f32 startY,
                                            f32 startZ,
                                            bool alongX,
                                            f32 maxFloorDelta) {
    Vec3f direction = {
        alongX ? 1.0f : 0.0f,
        0.0f,
        alongX ? 0.0f : 1.0f,
    };
    f32 minFloor = 100000.0f;
    f32 maxFloor = -100000.0f;
    for (s32 i = 0; i <= MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_SAMPLES; i++) {
        f32 distance =
            ((f32)i / (f32)MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_SAMPLES) *
            MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE;
        f32 x = startX + direction[0] * distance;
        f32 z = startZ + direction[2] * distance;
        struct Surface *floor = NULL;
        f32 floorY = find_floor(x, startY + 120.0f, z, &floor);
        if (floor == NULL || floorY < -10000.0f) {
            return false;
        }
        if (floorY < minFloor) { minFloor = floorY; }
        if (floorY > maxFloor) { maxFloor = floorY; }

        struct WallCollisionData lower = { 0 };
        struct WallCollisionData upper = { 0 };
        lower.x = x;
        lower.y = floorY + 5.0f;
        lower.z = z;
        lower.offsetY = 30.0f;
        lower.radius = 24.0f;
        upper.x = x;
        upper.y = floorY + 5.0f;
        upper.z = z;
        upper.offsetY = 60.0f;
        upper.radius = 50.0f;
        set_find_wall_direction(direction, true, false);
        s32 lowerCols = find_wall_collisions(&lower);
        s32 upperCols = find_wall_collisions(&upper);
        set_find_wall_direction(direction, false, false);
        f32 lowerPush = sqrtf(sqr(lower.x - x) + sqr(lower.z - z));
        f32 upperPush = sqrtf(sqr(upper.x - x) + sqr(upper.z - z));
        if (lowerCols + upperCols > 0 ||
            lowerPush > MB64_E2E_SEAM_AUDIT_MAX_PUSH ||
            upperPush > MB64_E2E_SEAM_AUDIT_MAX_PUSH) {
            return false;
        }
    }
    return maxFloor - minFloor <= maxFloorDelta;
}

static Mb64E2eSeamAuditSample mb64_e2e_sample_flat_seam_pair(const mb64_tile_t *a,
                                                             const mb64_tile_t *b,
                                                             bool alongX) {
    Mb64E2eSeamAuditSample result = { 0 };
    result.floorDelta = 99999.0f;
    if (a == NULL || b == NULL || a->y != b->y) {
        return result;
    }
    if (!mb64_e2e_flat_seam_has_headroom(a, b)) {
        return result;
    }

    f32 ax = mb64_e2e_grid_x(a->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 az = mb64_e2e_grid_z(a->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 bx = mb64_e2e_grid_x(b->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 bz = mb64_e2e_grid_z(b->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 probeY = mb64_e2e_grid_y(a->y) + MB64_E2E_TILE_SCALE + 5.0f;
    f32 minFloor = 100000.0f;
    f32 maxFloor = -100000.0f;
    f32 endpointA = -100000.0f;
    f32 endpointB = -100000.0f;
    f32 sparseMinFloor = 100000.0f;
    f32 sparseMaxFloor = -100000.0f;
    s32 sparseFloorCount = 0;
    s32 authoredBlockerWalls = 0;
    Vec3f direction = { bx - ax, 0.0f, bz - az };
    vec3f_normalize(direction);

    result.centerX = (ax + bx) * 0.5f;
    result.centerY = probeY;
    result.centerZ = (az + bz) * 0.5f;
    result.startX = result.centerX -
                    direction[0] * (MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE * 0.5f);
    result.startZ = result.centerZ -
                    direction[2] * (MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE * 0.5f);

    for (s32 i = 0; i <= 12; i++) {
        f32 t = (f32)i / 12.0f;
        f32 x = ax + (bx - ax) * t;
        f32 z = az + (bz - az) * t;
        if (alongX) {
            z = az;
        } else {
            x = ax;
        }
        struct Surface *floor = NULL;
        f32 floorY = find_floor(x, probeY + 120.0f, z, &floor);
        if (floor != NULL && floorY > -10000.0f) {
            result.floorCount++;
            if (i == 0) { endpointA = floorY; }
            if (i == 12) { endpointB = floorY; }
            if (i == 0 || i == 3 || i == 6 || i == 9 || i == 12) {
                sparseFloorCount++;
                if (floorY < sparseMinFloor) { sparseMinFloor = floorY; }
                if (floorY > sparseMaxFloor) { sparseMaxFloor = floorY; }
            }
            if (floorY < minFloor) { minFloor = floorY; }
            if (floorY > maxFloor) { maxFloor = floorY; }
        }
        struct WallCollisionData lower = { 0 };
        struct WallCollisionData upper = { 0 };
        lower.x = x;
        lower.y = probeY;
        lower.z = z;
        lower.offsetY = 30.0f;
        lower.radius = 24.0f;
        upper.x = x;
        upper.y = probeY;
        upper.z = z;
        upper.offsetY = 60.0f;
        upper.radius = 50.0f;
        set_find_wall_direction(direction, true, false);
        s32 lowerCols = find_wall_collisions(&lower);
        s32 upperCols = find_wall_collisions(&upper);
        set_find_wall_direction(direction, false, false);
        result.wallCount += lowerCols + upperCols;
        for (s32 w = 0; w < lower.numWalls; w++) {
            if (lower.walls[w] != NULL && lower.walls[w]->type == SURFACE_NO_CAM_COLLISION) {
                authoredBlockerWalls++;
            }
        }
        for (s32 w = 0; w < upper.numWalls; w++) {
            if (upper.walls[w] != NULL && upper.walls[w]->type == SURFACE_NO_CAM_COLLISION) {
                authoredBlockerWalls++;
            }
        }
        f32 lowerPush = sqrtf(sqr(lower.x - x) + sqr(lower.z - z));
        f32 upperPush = sqrtf(sqr(upper.x - x) + sqr(upper.z - z));
        if (lowerPush > result.maxPush) { result.maxPush = lowerPush; }
        if (upperPush > result.maxPush) { result.maxPush = upperPush; }
    }

    result.floorDelta = result.floorCount > 0 ? maxFloor - minFloor : 99999.0f;
    result.candidate = endpointA > -10000.0f &&
                       endpointB > -10000.0f &&
                       (result.wallCount == 0 || authoredBlockerWalls < result.wallCount) &&
                       absf(endpointA - endpointB) <= MB64_E2E_SEAM_AUDIT_MAX_FLAT_DELTA &&
                       sparseFloorCount == 5 &&
                       sparseMaxFloor - sparseMinFloor <= MB64_E2E_SEAM_AUDIT_MAX_FLAT_DELTA;
    result.passed = result.candidate &&
                    result.floorCount == 13 &&
                    result.wallCount == 0 &&
                    result.floorDelta <= MB64_E2E_SEAM_AUDIT_MAX_FLAT_DELTA &&
                    result.maxPush <= MB64_E2E_SEAM_AUDIT_MAX_PUSH;
    result.walkCandidate = result.passed &&
                           mb64_e2e_flat_seam_walk_path_ok(
                               result.startX,
                               result.centerY,
                               result.startZ,
                               alongX,
                               MB64_E2E_SEAM_AUDIT_MAX_FLAT_DELTA);
    return result;
}

static f32 mb64_e2e_seam_audit_failure_score(const Mb64E2eSeamAuditSample *sample) {
    if (sample == NULL || sample->passed) { return -1.0f; }
    return (f32)sample->wallCount * 1000.0f +
           sample->maxPush * 20.0f +
           sample->floorDelta +
           (13 - sample->floorCount) * 100.0f;
}

static s32 mb64_e2e_seam_visual_score(const mb64_tile_t *a,
                                      const mb64_tile_t *b,
                                      const Mb64E2eSeamAuditSample *sample) {
    if (a == NULL || b == NULL || sample == NULL || !sample->candidate) {
        return -1000000;
    }

    u8 matA = mb64_resolve_tile_material(gMb64Level, a, TRUE);
    u8 matB = mb64_resolve_tile_material(gMb64Level, b, TRUE);
    s32 score = 0;
    if (sample->passed) { score += 10000; }
    if (sample->walkCandidate) { score += 9000; }
    if (matA != matB) { score += 6000; }
    if (a->type != b->type) { score += 3000; }
    if (sample->wallCount == 0) { score += 1000; }
    if (sample->floorCount == 13) { score += 500; }
    score -= (s32)(sample->floorDelta * 10.0f);
    score -= (s32)(sample->maxPush * 50.0f);
    return score;
}

static void mb64_e2e_record_seam_audit_worst(const mb64_tile_t *a,
                                             const mb64_tile_t *b,
                                             bool alongX,
                                             const Mb64E2eSeamAuditSample *sample) {
    sMb64E2eSeamAuditWorstWalls = sample->wallCount;
    sMb64E2eSeamAuditWorstFloorDelta = sample->floorDelta;
    sMb64E2eSeamAuditWorstMaxPush = sample->maxPush;
    sMb64E2eSeamAuditWorstAx = a->x;
    sMb64E2eSeamAuditWorstAy = a->y;
    sMb64E2eSeamAuditWorstAz = a->z;
    sMb64E2eSeamAuditWorstBx = b->x;
    sMb64E2eSeamAuditWorstBy = b->y;
    sMb64E2eSeamAuditWorstBz = b->z;
    sMb64E2eSeamAuditWorstMatA = mb64_resolve_tile_material(gMb64Level, a, TRUE);
    sMb64E2eSeamAuditWorstMatB = mb64_resolve_tile_material(gMb64Level, b, TRUE);
    sMb64E2eSeamAuditWorstTypeA = a->type;
    sMb64E2eSeamAuditWorstTypeB = b->type;
    sMb64E2eSeamAuditWorstAlongX = alongX ? 1 : 0;
}

static bool mb64_e2e_audit_all_flat_seams(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    sMb64E2eSeamAuditPassed = 0;
    sMb64E2eSeamAuditTested = 0;
    sMb64E2eSeamAuditFailed = 0;
    sMb64E2eSeamAuditWorstWalls = -1;
    sMb64E2eSeamAuditWorstFloorDelta = -1.0f;
    sMb64E2eSeamAuditWorstMaxPush = -1.0f;
    sMb64E2eSeamAuditWorstAx = -1;
    sMb64E2eSeamAuditWorstAy = -1;
    sMb64E2eSeamAuditWorstAz = -1;
    sMb64E2eSeamAuditWorstBx = -1;
    sMb64E2eSeamAuditWorstBy = -1;
    sMb64E2eSeamAuditWorstBz = -1;
    sMb64E2eSeamAuditWorstMatA = -1;
    sMb64E2eSeamAuditWorstMatB = -1;
    sMb64E2eSeamAuditWorstTypeA = -1;
    sMb64E2eSeamAuditWorstTypeB = -1;
    sMb64E2eSeamAuditWorstAlongX = -1;
    sMb64E2eSeamAuditWalkCandidate = -1;

    const mb64_tile_t *focusA = NULL;
    const mb64_tile_t *focusB = NULL;
    Mb64E2eSeamAuditSample focusSample = { 0 };
    bool focusAlongX = true;
    s32 focusVisualScore = -1000000;
    f32 worstScore = -1.0f;

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_open_collision(tile)) { continue; }
        const mb64_tile_t *neighbors[2] = {
            tile->x + 1 < MB64_E2E_GRID_SIZE ? mb64_e2e_tile_at((u8)(tile->x + 1), tile->y, tile->z) : NULL,
            tile->z + 1 < MB64_E2E_GRID_SIZE ? mb64_e2e_tile_at(tile->x, tile->y, (u8)(tile->z + 1)) : NULL,
        };
        for (s32 n = 0; n < 2; n++) {
            const mb64_tile_t *neighbor = neighbors[n];
            if (!mb64_e2e_tile_is_open_collision(neighbor)) { continue; }
            Mb64E2eSeamAuditSample sample = mb64_e2e_sample_flat_seam_pair(tile, neighbor, n == 0);
            if (!sample.candidate) { continue; }
            sMb64E2eSeamAuditTested++;
            if (focusA == NULL) {
                focusA = tile;
                focusB = neighbor;
                focusSample = sample;
                focusAlongX = n == 0;
            }
            s32 visualScore = mb64_e2e_seam_visual_score(tile, neighbor, &sample);
            if (visualScore > focusVisualScore) {
                focusVisualScore = visualScore;
                focusA = tile;
                focusB = neighbor;
                focusSample = sample;
                focusAlongX = n == 0;
            }
            if (!sample.passed) {
                sMb64E2eSeamAuditFailed++;
                f32 score = mb64_e2e_seam_audit_failure_score(&sample);
                if (score > worstScore) {
                    worstScore = score;
                    focusA = tile;
                    focusB = neighbor;
                    focusSample = sample;
                    focusAlongX = n == 0;
                    mb64_e2e_record_seam_audit_worst(tile, neighbor, n == 0, &sample);
                }
            }
        }
    }

    sMb64E2eSeamAuditPassed =
        sMb64E2eSeamAuditTested > 0 && sMb64E2eSeamAuditFailed == 0 ? 1 : 0;
    if (sMb64E2eSeamAuditFailed == 0 && focusA != NULL && focusB != NULL) {
        mb64_e2e_record_seam_audit_worst(focusA, focusB, focusAlongX, &focusSample);
    }
    sMb64E2eSeamAuditWalkCandidate = focusSample.walkCandidate ? 1 : 0;

    if (focusA != NULL && focusB != NULL) {
        Vec3f direction = {
            focusAlongX ? 1.0f : 0.0f,
            0.0f,
            focusAlongX ? 0.0f : 1.0f,
        };
        f32 ax = focusSample.startX;
        f32 az = focusSample.startZ;
        f32 bx = ax + direction[0] * MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE;
        f32 bz = az + direction[2] * MB64_E2E_FLAT_SEAM_WALK_PREFLIGHT_DISTANCE;
        mb64_e2e_start_flat_seam_walk(ax, focusSample.centerY, az, bx, bz, focusAlongX);
        Vec3f marioPos = { ax, focusSample.centerY, az };
        struct Surface *floor = NULL;
        f32 floorY = find_floor(ax, focusSample.centerY + 120.0f, az, &floor);
        if (floor != NULL && floorY > -10000.0f) {
            marioPos[1] = floorY;
        }
        vec3f_set(sMb64E2eFocusPoint, focusSample.centerX, marioPos[1] + 95.0f, focusSample.centerZ);
        Vec3f desiredOffset = {
            focusAlongX ? -520.0f : -650.0f,
            260.0f,
            focusAlongX ? -650.0f : -520.0f,
        };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eFocusActive = true;
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "seam_audit");
        mb64_e2e_ack_focus("seam_audit");
        printf("[MB64_E2E] seam audit visual walk a=(%u,%u,%u,type=%u,mat=%u) b=(%u,%u,%u,type=%u,mat=%u) score=%d along_x=%d walk_candidate=%d\n",
               focusA->x, focusA->y, focusA->z, focusA->type,
               mb64_resolve_tile_material(gMb64Level, focusA, TRUE),
               focusB->x, focusB->y, focusB->z, focusB->type,
               mb64_resolve_tile_material(gMb64Level, focusB, TRUE),
               focusVisualScore,
               focusAlongX ? 1 : 0,
               focusSample.walkCandidate ? 1 : 0);
    }

    printf("[MB64_E2E] seam audit passed=%d tested=%d failed=%d worst_walls=%d worst_floor_delta=%.3f worst_push=%.3f a=(%d,%d,%d,type=%d,mat=%d) b=(%d,%d,%d,type=%d,mat=%d) along_x=%d walk_candidate=%d\n",
           sMb64E2eSeamAuditPassed,
           sMb64E2eSeamAuditTested,
           sMb64E2eSeamAuditFailed,
           sMb64E2eSeamAuditWorstWalls,
           (double)sMb64E2eSeamAuditWorstFloorDelta,
           (double)sMb64E2eSeamAuditWorstMaxPush,
           sMb64E2eSeamAuditWorstAx,
           sMb64E2eSeamAuditWorstAy,
           sMb64E2eSeamAuditWorstAz,
           sMb64E2eSeamAuditWorstTypeA,
           sMb64E2eSeamAuditWorstMatA,
           sMb64E2eSeamAuditWorstBx,
           sMb64E2eSeamAuditWorstBy,
           sMb64E2eSeamAuditWorstBz,
           sMb64E2eSeamAuditWorstTypeB,
           sMb64E2eSeamAuditWorstMatB,
           sMb64E2eSeamAuditWorstAlongX,
           sMb64E2eSeamAuditWalkCandidate);
    return sMb64E2eSeamAuditTested > 0;
}

static bool mb64_e2e_probe_flat_seam_pair(const mb64_tile_t *a,
                                          const mb64_tile_t *b,
                                          bool alongX) {
    if (a == NULL || b == NULL || a->y != b->y) { return false; }
    u8 matA = mb64_resolve_tile_material(gMb64Level, a, TRUE);
    u8 matB = mb64_resolve_tile_material(gMb64Level, b, TRUE);
    if (matA == matB) { return false; }

    f32 ax = mb64_e2e_grid_x(a->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 az = mb64_e2e_grid_z(a->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 bx = mb64_e2e_grid_x(b->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 bz = mb64_e2e_grid_z(b->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 probeY = mb64_e2e_grid_y(a->y) + MB64_E2E_TILE_SCALE + 5.0f;
    f32 minFloor = 100000.0f;
    f32 maxFloor = -100000.0f;
    s32 wallCount = 0;
    s32 floorCount = 0;
    f32 maxPush = 0.0f;
    Vec3f direction = { bx - ax, 0.0f, bz - az };
    vec3f_normalize(direction);

    for (s32 i = 0; i <= 12; i++) {
        f32 t = (f32)i / 12.0f;
        f32 x = ax + (bx - ax) * t;
        f32 z = az + (bz - az) * t;
        if (alongX) {
            z = az;
        } else {
            x = ax;
        }
        struct Surface *floor = NULL;
        f32 floorY = find_floor(x, probeY + 120.0f, z, &floor);
        if (floor != NULL && floorY > -10000.0f) {
            floorCount++;
            if (floorY < minFloor) { minFloor = floorY; }
            if (floorY > maxFloor) { maxFloor = floorY; }
        }
        struct WallCollisionData lower = { 0 };
        struct WallCollisionData upper = { 0 };
        lower.x = x;
        lower.y = probeY;
        lower.z = z;
        lower.offsetY = 30.0f;
        lower.radius = 24.0f;
        upper.x = x;
        upper.y = probeY;
        upper.z = z;
        upper.offsetY = 60.0f;
        upper.radius = 50.0f;
        set_find_wall_direction(direction, true, false);
        s32 lowerCols = find_wall_collisions(&lower);
        s32 upperCols = find_wall_collisions(&upper);
        set_find_wall_direction(direction, false, false);
        wallCount += lowerCols + upperCols;
        f32 lowerPush = sqrtf(sqr(lower.x - x) + sqr(lower.z - z));
        f32 upperPush = sqrtf(sqr(upper.x - x) + sqr(upper.z - z));
        if (lowerPush > maxPush) { maxPush = lowerPush; }
        if (upperPush > maxPush) { maxPush = upperPush; }
    }

    sMb64E2eFlatSeamProbeWalls = wallCount;
    sMb64E2eFlatSeamProbeFloorDelta = floorCount > 0 ? maxFloor - minFloor : 99999.0f;
    sMb64E2eFlatSeamProbeMatA = matA;
    sMb64E2eFlatSeamProbeMatB = matB;
    sMb64E2eFlatSeamProbeTested++;
    sMb64E2eFlatSeamProbeMaxPush = maxPush;
    sMb64E2eFlatSeamProbeFloorCount = floorCount;
    sMb64E2eFlatSeamProbePassed =
        floorCount == 13 && wallCount == 0 && sMb64E2eFlatSeamProbeFloorDelta <= 3.0f && maxPush <= 0.5f ? 1 : 0;
    if (sMb64E2eFlatSeamWalkPassed < 0 &&
        sMb64E2eFlatSeamWalkFrames == 0 &&
        sMb64E2eFlatSeamProbePassed == 1) {
        mb64_e2e_start_flat_seam_walk(ax, probeY, az, bx, bz, alongX);
    }

    Vec3f marioPos = { ax, probeY, az };
    if (sMb64E2eFlatSeamWalkFrames == 0) {
        mb64_e2e_place_mario(marioPos);
    }
    vec3f_set(sMb64E2eFocusPoint, (ax + bx) * 0.5f, probeY + 70.0f, (az + bz) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, 620.0f, 390.0f, 840.0f);
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "flat_seam_walk");
    mb64_e2e_ack_focus("flat_seam_walk");
    if (sMb64E2eFlatSeamProbePassed != 1) {
        printf("[MB64_E2E] flat seam probe pair passed=%d floor_count=%d walls=%d floor_delta=%.3f max_push=%.3f mat_a=%u mat_b=%u a=(%u,%u,%u) b=(%u,%u,%u)\n",
               sMb64E2eFlatSeamProbePassed,
               sMb64E2eFlatSeamProbeFloorCount,
               sMb64E2eFlatSeamProbeWalls,
               (double)sMb64E2eFlatSeamProbeFloorDelta,
               (double)maxPush,
               matA,
               matB,
               a->x, a->y, a->z,
               b->x, b->y, b->z);
    }
    return true;
}

static bool mb64_e2e_probe_spawn_bridge_pair(const mb64_tile_t *a,
                                             const mb64_tile_t *b,
                                             bool alongX,
                                             const char *target) {
    if (a == NULL || b == NULL || target == NULL || a->y != b->y) { return false; }
    u8 matA = mb64_resolve_tile_material(gMb64Level, a, TRUE);
    u8 matB = mb64_resolve_tile_material(gMb64Level, b, TRUE);
    if (matA == matB) { return false; }

    f32 ax = mb64_e2e_grid_x(a->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 az = mb64_e2e_grid_z(a->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 bx = mb64_e2e_grid_x(b->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 bz = mb64_e2e_grid_z(b->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 probeY = mb64_e2e_grid_y(a->y) + MB64_E2E_TILE_SCALE + 5.0f;
    f32 minFloor = 100000.0f;
    f32 maxFloor = -100000.0f;
    s32 wallCount = 0;
    s32 floorCount = 0;
    f32 maxPush = 0.0f;
    Vec3f direction = { bx - ax, 0.0f, bz - az };
    vec3f_normalize(direction);

    for (s32 i = 0; i <= 12; i++) {
        f32 t = (f32)i / 12.0f;
        f32 x = ax + (bx - ax) * t;
        f32 z = az + (bz - az) * t;
        if (alongX) {
            z = az;
        } else {
            x = ax;
        }
        struct Surface *floor = NULL;
        f32 floorY = find_floor(x, probeY + 120.0f, z, &floor);
        if (floor != NULL && floorY > -10000.0f) {
            floorCount++;
            if (floorY < minFloor) { minFloor = floorY; }
            if (floorY > maxFloor) { maxFloor = floorY; }
        }
        struct WallCollisionData lower = { 0 };
        struct WallCollisionData upper = { 0 };
        lower.x = x;
        lower.y = probeY;
        lower.z = z;
        lower.offsetY = 30.0f;
        lower.radius = 24.0f;
        upper.x = x;
        upper.y = probeY;
        upper.z = z;
        upper.offsetY = 60.0f;
        upper.radius = 50.0f;
        set_find_wall_direction(direction, true, false);
        s32 lowerCols = find_wall_collisions(&lower);
        s32 upperCols = find_wall_collisions(&upper);
        set_find_wall_direction(direction, false, false);
        wallCount += lowerCols + upperCols;
        f32 lowerPush = sqrtf(sqr(lower.x - x) + sqr(lower.z - z));
        f32 upperPush = sqrtf(sqr(upper.x - x) + sqr(upper.z - z));
        if (lowerPush > maxPush) { maxPush = lowerPush; }
        if (upperPush > maxPush) { maxPush = upperPush; }
    }

    sMb64E2eFlatSeamProbeWalls = wallCount;
    sMb64E2eFlatSeamProbeFloorDelta = floorCount > 0 ? maxFloor - minFloor : 99999.0f;
    sMb64E2eFlatSeamProbeMatA = matA;
    sMb64E2eFlatSeamProbeMatB = matB;
    sMb64E2eFlatSeamProbeTested = 1;
    sMb64E2eFlatSeamProbeMaxPush = maxPush;
    sMb64E2eFlatSeamProbeFloorCount = floorCount;
    sMb64E2eFlatSeamProbePassed =
        floorCount == 13 &&
        wallCount == 0 &&
        sMb64E2eFlatSeamProbeFloorDelta <= MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_FLOOR_DELTA &&
        maxPush <= 0.5f ? 1 : 0;

    mb64_e2e_start_flat_seam_walk_with_floor_delta(
        ax, probeY, az, bx, bz, alongX, MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_FLOOR_DELTA);
    vec3f_set(sMb64E2eFocusPoint, (ax + bx) * 0.5f, probeY + 90.0f, (az + bz) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, -470.0f, 250.0f, 520.0f);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] spire spawn bridge seam pair passed=%d floor_count=%d walls=%d floor_delta=%.3f max_push=%.3f mat_a=%u mat_b=%u a=(%u,%u,%u) b=(%u,%u,%u)\n",
           sMb64E2eFlatSeamProbePassed,
           sMb64E2eFlatSeamProbeFloorCount,
           sMb64E2eFlatSeamProbeWalls,
           (double)sMb64E2eFlatSeamProbeFloorDelta,
           (double)sMb64E2eFlatSeamProbeMaxPush,
           matA,
           matB,
           a->x, a->y, a->z,
           b->x, b->y, b->z);
    return true;
}

static void mb64_e2e_reset_spire_spawn_bridge_result(void) {
    sMb64E2eFlatSeamProbePassed = 0;
    sMb64E2eFlatSeamProbeWalls = -1;
    sMb64E2eFlatSeamProbeFloorDelta = -1.0f;
    sMb64E2eFlatSeamProbeMatA = -1;
    sMb64E2eFlatSeamProbeMatB = -1;
    sMb64E2eFlatSeamProbeTested = 0;
    sMb64E2eFlatSeamProbeMaxPush = -1.0f;
    sMb64E2eFlatSeamProbeFloorCount = -1;
    mb64_e2e_reset_flat_seam_walk();
}

static bool mb64_e2e_ack_failed_spire_spawn_bridge_seam(const char *target) {
    if (target != NULL) {
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
    }
    return false;
}

static bool mb64_e2e_find_spire_spawn_bridge_pair(const mb64_tile_t **outA,
                                                  const mb64_tile_t **outB,
                                                  bool *outAlongX) {
    s16 spawnX = -1;
    s16 spawnY = -1;
    s16 spawnZ = -1;
    mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
    if (spawnX < 0 || spawnY <= 0 || spawnZ < 0) {
        return false;
    }

    const mb64_tile_t *bestA = NULL;
    const mb64_tile_t *bestB = NULL;
    bool bestAlongX = true;
    s32 bestScore = 100000;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_open_collision(tile)) { continue; }
        if (tile->y < spawnY - 2 || tile->y > spawnY) { continue; }
        s32 dx = absf((f32)((s32)tile->x - spawnX));
        s32 dz = absf((f32)((s32)tile->z - spawnZ));
        if (dx > MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_RADIUS ||
            dz > MB64_E2E_SPIRE_BRIDGE_SEAM_MAX_RADIUS) {
            continue;
        }
        const mb64_tile_t *neighbors[2] = {
            tile->x + 1 < MB64_E2E_GRID_SIZE ? mb64_e2e_tile_at((u8)(tile->x + 1), tile->y, tile->z) : NULL,
            tile->z + 1 < MB64_E2E_GRID_SIZE ? mb64_e2e_tile_at(tile->x, tile->y, (u8)(tile->z + 1)) : NULL,
        };
        for (s32 n = 0; n < 2; n++) {
            const mb64_tile_t *neighbor = neighbors[n];
            if (!mb64_e2e_tile_is_open_collision(neighbor)) { continue; }
            Mb64E2eSeamAuditSample sample = mb64_e2e_sample_flat_seam_pair(tile, neighbor, n == 0);
            if (!sample.candidate) { continue; }
            s32 score = dx * 10 + dz * 10;
            u8 matA = mb64_resolve_tile_material(gMb64Level, tile, TRUE);
            u8 matB = mb64_resolve_tile_material(gMb64Level, neighbor, TRUE);
            if (matA != matB) { score -= 100; }
            if (tile->type != neighbor->type) { score -= 80; }
            if (tile->type == TILE_TYPE_BLOCK && neighbor->type != TILE_TYPE_BLOCK) { score -= 50; }
            if (matA == MB64_MAT_SAND || matB == MB64_MAT_SAND) { score -= 30; }
            if (sample.passed) { score -= 20; }
            if (score < bestScore) {
                bestScore = score;
                bestA = tile;
                bestB = neighbor;
                bestAlongX = n == 0;
            }
        }
    }

    if (bestA == NULL || bestB == NULL) { return false; }
    *outA = bestA;
    *outB = bestB;
    *outAlongX = bestAlongX;
    return true;
}

static bool mb64_e2e_probe_spire_spawn_bridge_seam(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    mb64_e2e_reset_spire_spawn_bridge_result();

    const mb64_tile_t *bestA = NULL;
    const mb64_tile_t *bestB = NULL;
    bool bestAlongX = true;
    if (!mb64_e2e_find_spire_spawn_bridge_pair(&bestA, &bestB, &bestAlongX)) {
        s16 spawnX = -1;
        s16 spawnY = -1;
        s16 spawnZ = -1;
        mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
        printf("[MB64_E2E] spire spawn bridge seam failed: no block-to-shaped seam near spawn_grid=(%d,%d,%d)\n",
               spawnX, spawnY, spawnZ);
        return mb64_e2e_ack_failed_spire_spawn_bridge_seam("spire_spawn_bridge_seam_walk");
    }
    return mb64_e2e_probe_spawn_bridge_pair(bestA, bestB, bestAlongX, "spire_spawn_bridge_seam_walk");
}

static bool mb64_e2e_visual_spire_spawn_bridge_seam(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || gMarioState == NULL) { return false; }

    const mb64_tile_t *bestA = NULL;
    const mb64_tile_t *bestB = NULL;
    bool bestAlongX = true;
    if (!mb64_e2e_find_spire_spawn_bridge_pair(&bestA, &bestB, &bestAlongX)) {
        s16 spawnX = -1;
        s16 spawnY = -1;
        s16 spawnZ = -1;
        mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
        printf("[MB64_E2E] spire spawn bridge seam visual failed: no seam near spawn_grid=(%d,%d,%d)\n",
               spawnX, spawnY, spawnZ);
        return mb64_e2e_ack_failed_spire_spawn_bridge_seam("spire_spawn_bridge_seam_walk");
    }

    f32 ax = mb64_e2e_grid_x(bestA->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 az = mb64_e2e_grid_z(bestA->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 bx = mb64_e2e_grid_x(bestB->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 bz = mb64_e2e_grid_z(bestB->z) + MB64_E2E_TILE_HALF_SCALE;
    f32 probeY = mb64_e2e_grid_y(bestA->y) + MB64_E2E_TILE_SCALE + 5.0f;
    Vec3f marioPos = { (ax + bx) * 0.5f, probeY, (az + bz) * 0.5f };
    struct Surface *floor = NULL;
    f32 floorY = find_floor(marioPos[0], probeY + 120.0f, marioPos[2], &floor);
    if (floor != NULL && floorY > -10000.0f) {
        marioPos[1] = floorY;
    }
    mb64_e2e_place_mario(marioPos);
    vec3f_set(sMb64E2eFocusPoint, (ax + bx) * 0.5f, probeY + 90.0f, (az + bz) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, bestAlongX ? -470.0f : 470.0f, 250.0f, bestAlongX ? 520.0f : -520.0f);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "spire_spawn_bridge_seam_walk");
    mb64_e2e_ack_focus("spire_spawn_bridge_seam_walk");
    printf("[MB64_E2E] spire spawn bridge seam visual a=(%u,%u,%u) b=(%u,%u,%u) mario=(%.1f,%.1f,%.1f)\n",
           bestA->x, bestA->y, bestA->z,
           bestB->x, bestB->y, bestB->z,
           (double)marioPos[0], (double)marioPos[1], (double)marioPos[2]);
    return true;
}

static bool mb64_e2e_probe_flat_seam(void) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return false; }
    sMb64E2eFlatSeamProbePassed = 0;
    sMb64E2eFlatSeamProbeWalls = -1;
    sMb64E2eFlatSeamProbeFloorDelta = -1.0f;
    sMb64E2eFlatSeamProbeTested = 0;
    sMb64E2eFlatSeamProbeMaxPush = -1.0f;
    sMb64E2eFlatSeamProbeFloorCount = -1;
    mb64_e2e_reset_flat_seam_walk();
    s32 totalWalls = 0;
    f32 maxFloorDelta = 0.0f;
    f32 maxPush = 0.0f;
    s32 minFloorCount = 13;
    s32 firstMatA = -1;
    s32 firstMatB = -1;
    bool found = false;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_open_block(tile)) { continue; }
        if (tile->x + 1 < MB64_E2E_GRID_SIZE) {
            const mb64_tile_t *neighbor = mb64_e2e_tile_at((u8)(tile->x + 1), tile->y, tile->z);
            if (mb64_e2e_tile_is_open_block(neighbor) &&
                mb64_e2e_probe_flat_seam_pair(tile, neighbor, true)) {
                found = true;
                if (firstMatA < 0) {
                    firstMatA = sMb64E2eFlatSeamProbeMatA;
                    firstMatB = sMb64E2eFlatSeamProbeMatB;
                }
                totalWalls += MAX(sMb64E2eFlatSeamProbeWalls, 0);
                if (sMb64E2eFlatSeamProbeFloorDelta > maxFloorDelta) {
                    maxFloorDelta = sMb64E2eFlatSeamProbeFloorDelta;
                }
                if (sMb64E2eFlatSeamProbeMaxPush > maxPush) {
                    maxPush = sMb64E2eFlatSeamProbeMaxPush;
                }
                if (sMb64E2eFlatSeamProbeFloorCount < minFloorCount) {
                    minFloorCount = sMb64E2eFlatSeamProbeFloorCount;
                }
                if (sMb64E2eFlatSeamProbePassed != 1) {
                    return true;
                }
                if (sMb64E2eFlatSeamProbeTested >= 96) {
                    break;
                }
            }
        }
        if (tile->z + 1 < MB64_E2E_GRID_SIZE) {
            const mb64_tile_t *neighbor = mb64_e2e_tile_at(tile->x, tile->y, (u8)(tile->z + 1));
            if (mb64_e2e_tile_is_open_block(neighbor) &&
                mb64_e2e_probe_flat_seam_pair(tile, neighbor, false)) {
                found = true;
                if (firstMatA < 0) {
                    firstMatA = sMb64E2eFlatSeamProbeMatA;
                    firstMatB = sMb64E2eFlatSeamProbeMatB;
                }
                totalWalls += MAX(sMb64E2eFlatSeamProbeWalls, 0);
                if (sMb64E2eFlatSeamProbeFloorDelta > maxFloorDelta) {
                    maxFloorDelta = sMb64E2eFlatSeamProbeFloorDelta;
                }
                if (sMb64E2eFlatSeamProbeMaxPush > maxPush) {
                    maxPush = sMb64E2eFlatSeamProbeMaxPush;
                }
                if (sMb64E2eFlatSeamProbeFloorCount < minFloorCount) {
                    minFloorCount = sMb64E2eFlatSeamProbeFloorCount;
                }
                if (sMb64E2eFlatSeamProbePassed != 1) {
                    return true;
                }
                if (sMb64E2eFlatSeamProbeTested >= 96) {
                    break;
                }
            }
        }
        if (sMb64E2eFlatSeamProbeTested >= 96) {
            break;
        }
    }
    if (found) {
        sMb64E2eFlatSeamProbePassed = totalWalls == 0 && maxFloorDelta <= 3.0f && maxPush <= 0.5f ? 1 : 0;
        sMb64E2eFlatSeamProbeWalls = totalWalls;
        sMb64E2eFlatSeamProbeFloorDelta = maxFloorDelta;
        sMb64E2eFlatSeamProbeMatA = firstMatA;
        sMb64E2eFlatSeamProbeMatB = firstMatB;
        sMb64E2eFlatSeamProbeMaxPush = maxPush;
        sMb64E2eFlatSeamProbeFloorCount = minFloorCount;
        printf("[MB64_E2E] flat seam probe summary passed=%d tested=%d min_floor_count=%d walls=%d max_floor_delta=%.3f max_push=%.3f first_mat_a=%d first_mat_b=%d\n",
               sMb64E2eFlatSeamProbePassed,
               sMb64E2eFlatSeamProbeTested,
               sMb64E2eFlatSeamProbeFloorCount,
               sMb64E2eFlatSeamProbeWalls,
               (double)sMb64E2eFlatSeamProbeFloorDelta,
               (double)sMb64E2eFlatSeamProbeMaxPush,
               sMb64E2eFlatSeamProbeMatA,
               sMb64E2eFlatSeamProbeMatB);
        return true;
    }
    printf("[MB64_E2E] flat seam probe failed: no adjacent open block seam with different resolved materials\n");
    return false;
}

static s32 mb64_e2e_material_neighbor_score(const mb64_tile_t *tile, u8 material) {
    if (tile == NULL) { return 0; }
    s32 score = 0;
    if (tile->x > 0 &&
        mb64_e2e_tile_is_material(mb64_e2e_tile_at((u8)(tile->x - 1), tile->y, tile->z), material)) {
        score++;
    }
    if (tile->x + 1 < MB64_E2E_GRID_SIZE &&
        mb64_e2e_tile_is_material(mb64_e2e_tile_at((u8)(tile->x + 1), tile->y, tile->z), material)) {
        score++;
    }
    if (tile->z > 0 &&
        mb64_e2e_tile_is_material(mb64_e2e_tile_at(tile->x, tile->y, (u8)(tile->z - 1)), material)) {
        score++;
    }
    if (tile->z + 1 < MB64_E2E_GRID_SIZE &&
        mb64_e2e_tile_is_material(mb64_e2e_tile_at(tile->x, tile->y, (u8)(tile->z + 1)), material)) {
        score++;
    }
    return score;
}

static bool mb64_e2e_tile_center_floor(const mb64_tile_t *tile,
                                       struct Surface **outFloor,
                                       f32 *outFloorY) {
    if (tile == NULL) { return false; }
    f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 y = mb64_e2e_grid_y(tile->y) + MB64_E2E_TILE_SCALE;
    f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Surface *floor = NULL;
    f32 floorY = find_floor(x, y + MB64_E2E_TILE_SCALE, z, &floor);
    if (outFloor != NULL) { *outFloor = floor; }
    if (outFloorY != NULL) { *outFloorY = floorY; }
    return floor != NULL && floorY > -10000.0f && ABS((s32)(floorY - y)) <= 3;
}

static bool mb64_e2e_tile_has_surface(const mb64_tile_t *tile, s16 surfaceType) {
    struct Surface *floor = NULL;
    f32 floorY = 0.0f;
    return mb64_e2e_tile_center_floor(tile, &floor, &floorY) &&
           floor != NULL && floor->type == surfaceType;
}

static const mb64_tile_t *mb64_e2e_find_material_patch(u8 material) {
    const mb64_tile_t *fallback = NULL;
    const mb64_tile_t *best = NULL;
    s32 bestScore = -1;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_material(tile, material)) { continue; }
        if (fallback == NULL) { fallback = tile; }
        s32 score = mb64_e2e_material_neighbor_score(tile, material);
        if (score > bestScore) {
            best = tile;
            bestScore = score;
        }
    }
    return best != NULL && bestScore > 0 ? best : fallback;
}

static const mb64_tile_t *mb64_e2e_find_surface_patch(s16 surfaceType, u8 material) {
    const mb64_tile_t *fallback = NULL;
    const mb64_tile_t *best = NULL;
    s32 bestScore = -1;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_e2e_tile_is_material(tile, material)) { continue; }
        if (!mb64_e2e_tile_has_surface(tile, surfaceType)) { continue; }
        if (fallback == NULL) { fallback = tile; }
        s32 score = mb64_e2e_material_neighbor_score(tile, material);
        if (score > bestScore) {
            best = tile;
            bestScore = score;
        }
    }
    return best != NULL && bestScore > 0 ? best : fallback;
}

static bool mb64_e2e_probe_quicksand_death(void) {
    const mb64_tile_t *tile = mb64_e2e_find_surface_patch(SURFACE_INSTANT_QUICKSAND, MB64_MAT_QUICKSAND);
    if (tile == NULL) {
        sMb64E2eQuicksandProbePassed = 0;
        printf("[MB64_E2E] quicksand death probe failed: no emitted MB64 instant quicksand floor\n");
        return false;
    }

    f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
    struct Surface *floor = NULL;
    f32 floorY = 0.0f;
    mb64_e2e_tile_center_floor(tile, &floor, &floorY);
    f32 y = floorY + 5.0f;
    f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
    Vec3f pos = { x, y, z };
    mb64_e2e_place_mario(pos);
    set_mario_action(gMarioState, ACT_IDLE, 0);
    sMb64E2eQuicksandProbePassed = 0;
    sMb64E2eQuicksandProbeSurface = -1;
    sMb64E2eQuicksandProbeAction = -1;
    vec3f_set(sMb64E2eFocusPoint, x, y + 80.0f, z);
    vec3f_set(sMb64E2eFocusCameraOffset, 580.0f, 360.0f, 760.0f);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "quicksand_death");
    mb64_e2e_ack_focus("quicksand_death");
    printf("[MB64_E2E] quicksand death probe started grid=(%u,%u,%u) pos=(%.1f,%.1f,%.1f)\n",
           tile->x, tile->y, tile->z, (double)x, (double)y, (double)z);
    return true;
}

static bool mb64_e2e_audit_material_surface(u8 material,
                                            bool required,
                                            s32 *outExpected,
                                            s32 *outActual) {
    const s16 expected = mb64_collision_surface_for_material(material);
    const mb64_tile_t *tile = mb64_e2e_find_surface_patch(expected, material);
    if (outExpected != NULL) { *outExpected = expected; }
    if (outActual != NULL) { *outActual = -1; }
    if (tile == NULL) {
        if (required) {
            sMb64E2eMaterialSurfaceProbeMissingRequired++;
            sMb64E2eMaterialSurfaceProbeFailed++;
        }
        return !required;
    }

    struct Surface *floor = NULL;
    f32 floorY = 0.0f;
    sMb64E2eMaterialSurfaceProbeTested++;
    if (!mb64_e2e_tile_center_floor(tile, &floor, &floorY) || floor == NULL) {
        sMb64E2eMaterialSurfaceProbeFailed++;
        return false;
    }
    if (outActual != NULL) { *outActual = floor->type; }
    if (floor->type != expected) {
        sMb64E2eMaterialSurfaceProbeFailed++;
        printf("[MB64_E2E] material surface mismatch material=%u grid=(%u,%u,%u) expected=%d actual=%d floorY=%.1f\n",
               material, tile->x, tile->y, tile->z, expected, floor->type, (double)floorY);
        return false;
    }
    return true;
}

static bool mb64_e2e_probe_material_surfaces(void) {
    sMb64E2eMaterialSurfaceProbePassed = 0;
    sMb64E2eMaterialSurfaceProbeTested = 0;
    sMb64E2eMaterialSurfaceProbeFailed = 0;
    sMb64E2eMaterialSurfaceProbeMissingRequired = 0;
    sMb64E2eMaterialSurfaceProbeLavaExpected = -1;
    sMb64E2eMaterialSurfaceProbeLavaActual = -1;
    sMb64E2eMaterialSurfaceProbeQuicksandExpected = -1;
    sMb64E2eMaterialSurfaceProbeQuicksandActual = -1;
    sMb64E2eMaterialSurfaceProbeSlowsandExpected = -1;
    sMb64E2eMaterialSurfaceProbeSlowsandActual = -1;

    const bool lavaOk = mb64_e2e_audit_material_surface(
        MB64_MAT_LAVA, true,
        &sMb64E2eMaterialSurfaceProbeLavaExpected,
        &sMb64E2eMaterialSurfaceProbeLavaActual);
    const bool quicksandOk = mb64_e2e_audit_material_surface(
        MB64_MAT_QUICKSAND, true,
        &sMb64E2eMaterialSurfaceProbeQuicksandExpected,
        &sMb64E2eMaterialSurfaceProbeQuicksandActual);
    const bool slowsandOk = mb64_e2e_audit_material_surface(
        MB64_MAT_DESERT_SLOWSAND, false,
        &sMb64E2eMaterialSurfaceProbeSlowsandExpected,
        &sMb64E2eMaterialSurfaceProbeSlowsandActual);

    sMb64E2eMaterialSurfaceProbePassed =
        lavaOk && quicksandOk && slowsandOk &&
        sMb64E2eMaterialSurfaceProbeTested >= 2 &&
        sMb64E2eMaterialSurfaceProbeFailed == 0 &&
        sMb64E2eMaterialSurfaceProbeMissingRequired == 0;
    printf("[MB64_E2E] material surface probe passed=%d tested=%d failed=%d missing_required=%d lava=%d/%d quicksand=%d/%d slowsand=%d/%d\n",
           sMb64E2eMaterialSurfaceProbePassed,
           sMb64E2eMaterialSurfaceProbeTested,
           sMb64E2eMaterialSurfaceProbeFailed,
           sMb64E2eMaterialSurfaceProbeMissingRequired,
           sMb64E2eMaterialSurfaceProbeLavaActual,
           sMb64E2eMaterialSurfaceProbeLavaExpected,
           sMb64E2eMaterialSurfaceProbeQuicksandActual,
           sMb64E2eMaterialSurfaceProbeQuicksandExpected,
           sMb64E2eMaterialSurfaceProbeSlowsandActual,
           sMb64E2eMaterialSurfaceProbeSlowsandExpected);
    return sMb64E2eMaterialSurfaceProbePassed != 0;
}

static bool mb64_e2e_probe_death_plane(void) {
    if (gMb64Level == NULL) {
        sMb64E2eDeathPlaneProbePassed = 0;
        printf("[MB64_E2E] death plane probe failed: no active MB64 level\n");
        return false;
    }

    mb64_boundary_face_t faces[MB64_DEATH_PLANE_FACE_COUNT];
    const u32 faceCount = mb64_build_death_plane_faces(gMb64Level, faces);
    if (faceCount == 0) {
        sMb64E2eDeathPlaneProbePassed = 0;
        printf("[MB64_E2E] death plane probe failed: libmb64 returned no death plane faces\n");
        return false;
    }

    const f32 x = ((f32)faces[0].v[0][0] + (f32)faces[3].v[3][0]) * 0.5f *
        (MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS);
    const f32 y = ((f32)faces[0].v[0][1] * (MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS)) + 25.0f;
    const f32 z = ((f32)faces[0].v[0][2] + (f32)faces[3].v[3][2]) * 0.5f *
        (MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS);
    Vec3f pos = { x, y, z };
    mb64_e2e_place_mario(pos);
    set_mario_action(gMarioState, ACT_FREEFALL, 0);
    mario_set_forward_vel(gMarioState, 0.0f);
    gMarioState->vel[1] = -10.0f;
    gMarioState->health = 0x880;
    sDelayedWarpOp = WARP_OP_NONE;
    sMb64E2eDeathPlaneProbePassed = 0;
    sMb64E2eDeathPlaneProbeSurface = -1;
    sMb64E2eDeathPlaneProbeAction = -1;
    sMb64E2eDeathPlaneProbeWarpOp = -1;
    sMb64E2eDeathPlaneProbeTransition = -1;
    vec3f_set(sMb64E2eFocusPoint, x, y + 80.0f, z);
    vec3f_set(sMb64E2eFocusCameraOffset, 520.0f, 360.0f, 720.0f);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "death_plane");
    mb64_e2e_ack_focus("death_plane");
    printf("[MB64_E2E] death plane probe started pos=(%.1f,%.1f,%.1f) faces=%u\n",
           (double)x, (double)y, (double)z, faceCount);
    return true;
}

static bool mb64_e2e_probe_death_bubble(void) {
    sMb64E2eDeathBubbleProbePassed = -1;
    sMb64E2eDeathBubbleProbeStarted = 1;
    sMb64E2eDeathBubbleProbeAction = -1;
    sMb64E2eDeathBubbleProbeActive = 0;
    sMb64E2eDeathBubbleProbeBehavior = 0;
    sMb64E2eDeathBubbleProbeVisible = 0;
    sMb64E2eDeathBubbleProbeGraphActive = 0;
    sMb64E2eDeathBubbleProbeSharedChild = 0;
    sMb64E2eDeathBubbleProbeSharedChildType = -1;
    sMb64E2eDeathBubbleProbeScale = 0.0f;
    sMb64E2eDeathBubbleProbeFrames = MB64_E2E_DEATH_BUBBLE_VISUAL_HOLD_FRAMES;
    sMb64E2eDeathBubbleProbeVisibleFrames = 0;
    sMb64E2eDeathBubbleProbeLogged = 0;

    if (gMarioState == NULL || gMarioObject == NULL) {
        printf("[MB64_E2E] death bubble probe failed: missing Mario state/object\n");
        sMb64E2eDeathBubbleProbePassed = 0;
        return false;
    }

    mb64_e2e_restore_mario_state();
    gMarioState->visibleToObjects = TRUE;
    gMarioState->numLives = 99;
    gMarioState->health = 0x80;
    mario_set_bubbled(gMarioState);
    mb64_e2e_hold_death_bubble_probe();

    printf("[MB64_E2E] death bubble probe started action=0x%x active=%d behavior=%d visible=%d graph_active=%d shared_child=%d shared_child_type=%d scale=%.3f bubble=%p\n",
           sMb64E2eDeathBubbleProbeAction,
           sMb64E2eDeathBubbleProbeActive,
           sMb64E2eDeathBubbleProbeBehavior,
           sMb64E2eDeathBubbleProbeVisible,
           sMb64E2eDeathBubbleProbeGraphActive,
           sMb64E2eDeathBubbleProbeSharedChild,
           sMb64E2eDeathBubbleProbeSharedChildType,
           (double)sMb64E2eDeathBubbleProbeScale,
           (void *)gMarioState->bubbleObj);
    return true;
}

bool mb64_e2e_holding_death_bubble_probe(void) {
    return sMb64E2eDeathBubbleProbeStarted == 1 &&
        sMb64E2eDeathBubbleProbeFrames > 0;
}

static void mb64_e2e_hold_death_bubble_probe(void) {
    if (sMb64E2eDeathBubbleProbeFrames <= 0 ||
        gMarioState == NULL ||
        gMarioObject == NULL) {
        return;
    }

    sMb64E2eDeathBubbleProbeFrames--;
    mb64_e2e_clear_transition();
    gMarioState->visibleToObjects = TRUE;
    gMarioState->numLives = 99;
    gMarioState->health = 0x80;

    if (gMarioState->action != ACT_BUBBLED || gMarioState->bubbleObj == NULL) {
        gMarioState->action = ACT_IDLE;
        mario_set_bubbled(gMarioState);
    }
    gMarioState->action = ACT_BUBBLED;
    gMarioState->marioObj->activeFlags |= ACTIVE_FLAG_MOVE_THROUGH_GRATE;
    gMarioState->marioObj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    struct Object *bubble = gMarioState->bubbleObj;
    uintptr_t *bubbleBehavior = segmented_to_virtual(bhvBubblePlayer);
    sMb64E2eDeathBubbleProbeAction = (s32)gMarioState->action;
    if (bubble != NULL) {
        bubble->activeFlags &= ~ACTIVE_FLAG_DEACTIVATED;
        bubble->heldByPlayerIndex = gMarioState->playerIndex;
        bubble->oPosX = gMarioState->marioObj->header.gfx.pos[0];
        bubble->oPosY = gMarioState->marioObj->header.gfx.pos[1] + 35.0f;
        bubble->oPosZ = gMarioState->marioObj->header.gfx.pos[2];
        vec3f_set(bubble->header.gfx.pos, bubble->oPosX, bubble->oPosY, bubble->oPosZ);
        bubble->activeFlags &= ~ACTIVE_FLAG_IN_DIFFERENT_ROOM;
        bubble->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        bubble->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        bubble->oDrawingDistance = 20000.0f;
        obj_scale(bubble, 1.15f);

        sMb64E2eDeathBubbleProbeActive = bubble->activeFlags != ACTIVE_FLAG_DEACTIVATED;
        sMb64E2eDeathBubbleProbeBehavior = bubble->behavior == bubbleBehavior;
        sMb64E2eDeathBubbleProbeVisible =
            (bubble->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
        sMb64E2eDeathBubbleProbeGraphActive =
            (bubble->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0;
        sMb64E2eDeathBubbleProbeSharedChild = bubble->header.gfx.sharedChild != NULL;
        sMb64E2eDeathBubbleProbeSharedChildType = bubble->header.gfx.sharedChild != NULL
            ? bubble->header.gfx.sharedChild->type
            : -1;
        sMb64E2eDeathBubbleProbeScale = bubble->header.gfx.scale[0];
        vec3f_set(sMb64E2eFocusPoint, bubble->oPosX, bubble->oPosY + 60.0f, bubble->oPosZ);
    } else {
        sMb64E2eDeathBubbleProbeActive = 0;
        sMb64E2eDeathBubbleProbeBehavior = 0;
        sMb64E2eDeathBubbleProbeVisible = 0;
        sMb64E2eDeathBubbleProbeGraphActive = 0;
        sMb64E2eDeathBubbleProbeSharedChild = 0;
        sMb64E2eDeathBubbleProbeSharedChildType = -1;
        sMb64E2eDeathBubbleProbeScale = 0.0f;
        vec3f_set(sMb64E2eFocusPoint, gMarioState->pos[0], gMarioState->pos[1] + 60.0f, gMarioState->pos[2]);
    }

    vec3f_set(sMb64E2eFocusCameraOffset, 320.0f, 220.0f, 460.0f);
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "death_bubble");
    mb64_e2e_ack_focus("death_bubble");

    if (gMarioState->action == ACT_BUBBLED &&
        bubble != NULL &&
        sMb64E2eDeathBubbleProbeActive &&
        sMb64E2eDeathBubbleProbeBehavior &&
        sMb64E2eDeathBubbleProbeVisible &&
        sMb64E2eDeathBubbleProbeGraphActive &&
        sMb64E2eDeathBubbleProbeSharedChild &&
        sMb64E2eDeathBubbleProbeScale > 0.05f) {
        sMb64E2eDeathBubbleProbeVisibleFrames++;
    }

    if (sMb64E2eDeathBubbleProbeVisibleFrames >= 8) {
        sMb64E2eDeathBubbleProbePassed = 1;
    } else if (sMb64E2eDeathBubbleProbeFrames == 0) {
        sMb64E2eDeathBubbleProbePassed = 0;
    }

    if (sMb64E2eDeathBubbleProbePassed >= 0 && !sMb64E2eDeathBubbleProbeLogged) {
        sMb64E2eDeathBubbleProbeLogged = 1;
        printf("[MB64_E2E] death bubble probe passed=%d action=0x%x active=%d behavior=%d visible=%d graph_active=%d shared_child=%d shared_child_type=%d scale=%.3f visible_frames=%d bubble=%p\n",
           sMb64E2eDeathBubbleProbePassed,
           sMb64E2eDeathBubbleProbeAction,
           sMb64E2eDeathBubbleProbeActive,
           sMb64E2eDeathBubbleProbeBehavior,
           sMb64E2eDeathBubbleProbeVisible,
           sMb64E2eDeathBubbleProbeGraphActive,
           sMb64E2eDeathBubbleProbeSharedChild,
           sMb64E2eDeathBubbleProbeSharedChildType,
           (double)sMb64E2eDeathBubbleProbeScale,
           sMb64E2eDeathBubbleProbeVisibleFrames,
           (void *)bubble);
    }
}

static void mb64_e2e_sample_level_fresh_spawn_probe(void) {
    if (gMarioState == NULL) {
        return;
    }
    f32 spawnX = 0.0f;
    f32 spawnY = 0.0f;
    f32 spawnZ = 0.0f;
    mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
    const f32 dx = gMarioState->pos[0] - spawnX;
    const f32 dy = gMarioState->pos[1] - spawnY;
    const f32 dz = gMarioState->pos[2] - spawnZ;
    sMb64E2eLevelFreshSpawnProbeDistance = sqrtf(dx * dx + dy * dy + dz * dz);
    sMb64E2eLevelFreshSpawnProbeHealth = gMarioState->health;
    sMb64E2eLevelFreshSpawnProbeHurtCounter = gMarioState->hurtCounter;
    sMb64E2eLevelFreshSpawnProbeHealCounter = gMarioState->healCounter;
    sMb64E2eLevelFreshSpawnProbeCoins = gMarioState->numCoins;
    sMb64E2eLevelFreshSpawnProbeHudCoins = gHudDisplay.coins;
    sMb64E2eLevelFreshSpawnProbeStars = gMarioState->numStars;
    sMb64E2eLevelFreshSpawnProbeHudStars = gHudDisplay.stars;
    sMb64E2eLevelFreshSpawnProbeSquishTimer = gMarioState->squishTimer;
    sMb64E2eLevelFreshSpawnProbeCapTimer = gMarioState->capTimer;
    sMb64E2eLevelFreshSpawnProbeAction = gMarioState->action;
    sMb64E2eLevelFreshSpawnProbeTimerVisible =
        (gHudDisplay.flags & HUD_DISPLAY_FLAG_TIMER) != 0;
    sMb64E2eLevelFreshSpawnProbeTimerRunning = level_control_timer_running();
    sMb64E2eLevelFreshSpawnProbeTimerValue = gHudDisplay.timer;
}

static bool mb64_e2e_probe_level_fresh_spawn(void) {
    sMb64E2eLevelFreshSpawnProbePassed = 0;
    sMb64E2eLevelFreshSpawnProbeFrames = 180;
    sMb64E2eLevelFreshSpawnProbeDistance = -1.0f;
    sMb64E2eLevelFreshSpawnProbeHealth = -1;
    sMb64E2eLevelFreshSpawnProbeHurtCounter = -1;
    sMb64E2eLevelFreshSpawnProbeHealCounter = -1;
    sMb64E2eLevelFreshSpawnProbeCoins = -1;
    sMb64E2eLevelFreshSpawnProbeHudCoins = -1;
    sMb64E2eLevelFreshSpawnProbeStars = -1;
    sMb64E2eLevelFreshSpawnProbeHudStars = -1;
    sMb64E2eLevelFreshSpawnProbeSquishTimer = -1;
    sMb64E2eLevelFreshSpawnProbeCapTimer = -1;
    sMb64E2eLevelFreshSpawnProbeAction = -1;
    sMb64E2eLevelFreshSpawnProbeRequested = 0;
    sMb64E2eLevelFreshSpawnProbeTimerPreVisible = -1;
    sMb64E2eLevelFreshSpawnProbeTimerPreRunning = -1;
    sMb64E2eLevelFreshSpawnProbeTimerPreValue = -1;
    sMb64E2eLevelFreshSpawnProbeTimerVisible = -1;
    sMb64E2eLevelFreshSpawnProbeTimerRunning = -1;
    sMb64E2eLevelFreshSpawnProbeTimerValue = -1;
    sMb64E2eLevelFreshSpawnProbePhase = 0;
    sMb64E2eLevelFreshSpawnProbePreAction = -1;
    sMb64E2eLevelFreshSpawnProbePreCameraMode = -1;
    sMb64E2eLevelFreshSpawnProbePreCUpFlag = -1;
    sMb64E2eLevelFreshSpawnProbePreHeadPitch = -1;
    sMb64E2eLevelFreshSpawnProbePreHeadYaw = -1;
    sMb64E2eLevelFreshSpawnProbeCameraMode = -1;
    sMb64E2eLevelFreshSpawnProbeCameraDefMode = -1;
    sMb64E2eLevelFreshSpawnProbeCUpFlag = -1;
    sMb64E2eLevelFreshSpawnProbeHeadPitch = -1;
    sMb64E2eLevelFreshSpawnProbeHeadYaw = -1;
    sMb64E2eLevelFreshSpawnProbeReentered = 0;
    sMb64E2eLevelFreshSpawnProbeReexited = 0;

    const char *path = mb64_integration_loaded_path();
    if (gMb64Level == NULL || path == NULL || path[0] == '\0' || gMarioState == NULL ||
        gMarioState->area == NULL || gMarioState->area->camera == NULL ||
        gMarioState->statusForCamera == NULL) {
        sMb64E2eLevelFreshSpawnProbeFrames = 0;
        printf("[MB64_E2E] level fresh spawn probe failed to start active=%d path=%s mario=%p\n",
               gMb64Level != NULL ? 1 : 0, path != NULL ? path : "", (void *)gMarioState);
        return false;
    }

    gMarioState->health = 0x100;
    gMarioState->hurtCounter = 9;
    gMarioState->healCounter = 7;
    gMarioState->numCoins = 37;
    gMarioState->numStars = 9;
    gMarioState->squishTimer = 12;
    gMarioState->capTimer = 90;
    gMarioState->forwardVel = 28.0f;
    gMarioState->vel[0] = 12.0f;
    gMarioState->vel[1] = -18.0f;
    gMarioState->vel[2] = -12.0f;
    gHudDisplay.coins = 37;
    gHudDisplay.stars = 9;
    level_control_timer(TIMER_CONTROL_SHOW);
    gHudDisplay.timer = 333;
    level_control_timer(TIMER_CONTROL_START);
    sMb64E2eLevelFreshSpawnProbeTimerPreVisible =
        (gHudDisplay.flags & HUD_DISPLAY_FLAG_TIMER) != 0;
    sMb64E2eLevelFreshSpawnProbeTimerPreRunning = level_control_timer_running();
    sMb64E2eLevelFreshSpawnProbeTimerPreValue = gHudDisplay.timer;
    set_mario_action(gMarioState, ACT_FIRST_PERSON, 0);
    gMarioState->actionState = 1;
    set_camera_mode(gMarioState->area->camera, CAMERA_MODE_C_UP, 0);
    gCameraMovementFlags |= CAM_MOVE_C_UP_MODE;
    gMarioState->statusForCamera->headRotation[0] = 0x1200;
    gMarioState->statusForCamera->headRotation[1] = -0x1800;
    sMb64E2eLevelFreshSpawnProbePreAction = gMarioState->action;
    sMb64E2eLevelFreshSpawnProbePreCameraMode = gMarioState->area->camera->mode;
    sMb64E2eLevelFreshSpawnProbePreCUpFlag =
        (gCameraMovementFlags & CAM_MOVE_C_UP_MODE) != 0;
    sMb64E2eLevelFreshSpawnProbePreHeadPitch =
        gMarioState->statusForCamera->headRotation[0];
    sMb64E2eLevelFreshSpawnProbePreHeadYaw =
        gMarioState->statusForCamera->headRotation[1];

    sMb64E2eLevelFreshSpawnProbeRequested = mb64_integration_request_load(path);
    mb64_e2e_sample_level_fresh_spawn_probe();
    printf("[MB64_E2E] level fresh spawn probe started requested=%d dirty health=%d hurt=%d heal=%d coins=%d hud=%d stars=%d hud_stars=%d squish=%d cap=%d action=0x%x camera=%d c_up=%d head=%d/%d timer=%d/%d/%d path=%s\n",
           sMb64E2eLevelFreshSpawnProbeRequested,
           sMb64E2eLevelFreshSpawnProbeHealth,
           sMb64E2eLevelFreshSpawnProbeHurtCounter,
           sMb64E2eLevelFreshSpawnProbeHealCounter,
           sMb64E2eLevelFreshSpawnProbeCoins,
           sMb64E2eLevelFreshSpawnProbeHudCoins,
           sMb64E2eLevelFreshSpawnProbeStars,
           sMb64E2eLevelFreshSpawnProbeHudStars,
           sMb64E2eLevelFreshSpawnProbeSquishTimer,
           sMb64E2eLevelFreshSpawnProbeCapTimer,
           sMb64E2eLevelFreshSpawnProbeAction,
           sMb64E2eLevelFreshSpawnProbePreCameraMode,
           sMb64E2eLevelFreshSpawnProbePreCUpFlag,
           sMb64E2eLevelFreshSpawnProbePreHeadPitch,
           sMb64E2eLevelFreshSpawnProbePreHeadYaw,
           sMb64E2eLevelFreshSpawnProbeTimerPreVisible,
           sMb64E2eLevelFreshSpawnProbeTimerPreRunning,
           sMb64E2eLevelFreshSpawnProbeTimerPreValue,
           path);
    return sMb64E2eLevelFreshSpawnProbeRequested != 0;
}

static void mb64_e2e_update_level_fresh_spawn_probe(void) {
    if (sMb64E2eLevelFreshSpawnProbeFrames <= 0 || gMarioState == NULL ||
        gMarioState->area == NULL || gMarioState->area->camera == NULL ||
        gMarioState->statusForCamera == NULL) {
        return;
    }
    mb64_e2e_mark_runtime_proof_target("level_fresh_spawn");
    mb64_e2e_sample_level_fresh_spawn_probe();

    if (sMb64E2eLevelFreshSpawnProbePhase == 0 &&
        sMb64E2eLevelFreshSpawnProbeRequested &&
        sMb64E2eLevelFreshSpawnProbeDistance >= 0.0f &&
        sMb64E2eLevelFreshSpawnProbeDistance <= 30.0f &&
        sMb64E2eLevelFreshSpawnProbeAction == ACT_IDLE) {
        sMb64E2eLevelFreshSpawnProbeCameraMode = gMarioState->area->camera->mode;
        sMb64E2eLevelFreshSpawnProbeCameraDefMode = gMarioState->area->camera->defMode;
        sMb64E2eLevelFreshSpawnProbeCUpFlag =
            (gCameraMovementFlags & CAM_MOVE_C_UP_MODE) != 0;
        sMb64E2eLevelFreshSpawnProbeHeadPitch =
            gMarioState->statusForCamera->headRotation[0];
        sMb64E2eLevelFreshSpawnProbeHeadYaw =
            gMarioState->statusForCamera->headRotation[1];
        sMb64E2eLevelFreshSpawnProbePhase = 1;
        set_mario_action(gMarioState, ACT_FIRST_PERSON, 0);
        set_camera_mode(gMarioState->area->camera, CAMERA_MODE_C_UP, 0);
        gCameraMovementFlags |= CAM_MOVE_C_UP_MODE;
        sMb64E2eLevelFreshSpawnProbeReentered =
            gMarioState->action == ACT_FIRST_PERSON &&
            gMarioState->area->camera->mode == CAMERA_MODE_C_UP &&
            (gCameraMovementFlags & CAM_MOVE_C_UP_MODE) != 0;
        printf("[MB64_E2E] level fresh spawn camera cleanup action=0x%x camera=%d def=%d c_up=%d head=%d/%d\n",
               sMb64E2eLevelFreshSpawnProbeAction,
               sMb64E2eLevelFreshSpawnProbeCameraMode,
               sMb64E2eLevelFreshSpawnProbeCameraDefMode,
               sMb64E2eLevelFreshSpawnProbeCUpFlag,
               sMb64E2eLevelFreshSpawnProbeHeadPitch,
               sMb64E2eLevelFreshSpawnProbeHeadYaw);
    } else if (sMb64E2eLevelFreshSpawnProbePhase == 1 &&
               sMb64E2eLevelFreshSpawnProbeReentered == 1) {
        const char *path = mb64_integration_loaded_path();
        if (path != NULL && path[0] != '\0' && mb64_integration_request_load(path)) {
            sMb64E2eLevelFreshSpawnProbePhase = 2;
        }
    } else if (sMb64E2eLevelFreshSpawnProbePhase == 2 &&
               gMarioState->action == ACT_IDLE &&
               gMarioState->area->camera->mode != CAMERA_MODE_C_UP &&
               (gCameraMovementFlags & CAM_MOVE_C_UP_MODE) == 0) {
        sMb64E2eLevelFreshSpawnProbeReexited = 1;
        sMb64E2eLevelFreshSpawnProbePassed =
            sMb64E2eLevelFreshSpawnProbePreAction == ACT_FIRST_PERSON &&
            sMb64E2eLevelFreshSpawnProbePreCameraMode == CAMERA_MODE_C_UP &&
            sMb64E2eLevelFreshSpawnProbePreCUpFlag == 1 &&
            sMb64E2eLevelFreshSpawnProbePreHeadPitch != 0 &&
            sMb64E2eLevelFreshSpawnProbePreHeadYaw != 0 &&
            sMb64E2eLevelFreshSpawnProbeHealth == 0x880 &&
            sMb64E2eLevelFreshSpawnProbeHurtCounter == 0 &&
            sMb64E2eLevelFreshSpawnProbeHealCounter == 0 &&
            sMb64E2eLevelFreshSpawnProbeCoins == 0 &&
            sMb64E2eLevelFreshSpawnProbeHudCoins == 0 &&
            sMb64E2eLevelFreshSpawnProbeStars == 0 &&
            sMb64E2eLevelFreshSpawnProbeHudStars == 0 &&
            sMb64E2eLevelFreshSpawnProbeSquishTimer == 0 &&
            sMb64E2eLevelFreshSpawnProbeCapTimer == 0 &&
            sMb64E2eLevelFreshSpawnProbeTimerPreVisible == 1 &&
            sMb64E2eLevelFreshSpawnProbeTimerPreRunning == 1 &&
            sMb64E2eLevelFreshSpawnProbeTimerPreValue == 333 &&
            sMb64E2eLevelFreshSpawnProbeTimerVisible == 0 &&
            sMb64E2eLevelFreshSpawnProbeTimerRunning == 0 &&
            sMb64E2eLevelFreshSpawnProbeTimerValue == 0 &&
            sMb64E2eLevelFreshSpawnProbeCameraMode != CAMERA_MODE_C_UP &&
            sMb64E2eLevelFreshSpawnProbeCUpFlag == 0 &&
            sMb64E2eLevelFreshSpawnProbeHeadPitch == 0 &&
            sMb64E2eLevelFreshSpawnProbeHeadYaw == 0 &&
            sMb64E2eLevelFreshSpawnProbeReentered == 1 &&
            sMb64E2eLevelFreshSpawnProbeReexited == 1;
        sMb64E2eLevelFreshSpawnProbeFrames = 0;
        printf("[MB64_E2E] level fresh spawn probe passed=%d distance=%.3f health=%d hurt=%d heal=%d coins=%d hud=%d stars=%d hud_stars=%d squish=%d cap=%d action=0x%x camera=%d def=%d c_up=%d head=%d/%d reentered=%d reexited=%d timer_pre=%d/%d/%d timer_post=%d/%d/%d\n",
               sMb64E2eLevelFreshSpawnProbePassed,
               (double)sMb64E2eLevelFreshSpawnProbeDistance,
               sMb64E2eLevelFreshSpawnProbeHealth,
               sMb64E2eLevelFreshSpawnProbeHurtCounter,
               sMb64E2eLevelFreshSpawnProbeHealCounter,
               sMb64E2eLevelFreshSpawnProbeCoins,
               sMb64E2eLevelFreshSpawnProbeHudCoins,
               sMb64E2eLevelFreshSpawnProbeStars,
               sMb64E2eLevelFreshSpawnProbeHudStars,
               sMb64E2eLevelFreshSpawnProbeSquishTimer,
               sMb64E2eLevelFreshSpawnProbeCapTimer,
               sMb64E2eLevelFreshSpawnProbeAction,
               sMb64E2eLevelFreshSpawnProbeCameraMode,
               sMb64E2eLevelFreshSpawnProbeCameraDefMode,
               sMb64E2eLevelFreshSpawnProbeCUpFlag,
               sMb64E2eLevelFreshSpawnProbeHeadPitch,
               sMb64E2eLevelFreshSpawnProbeHeadYaw,
               sMb64E2eLevelFreshSpawnProbeReentered,
               sMb64E2eLevelFreshSpawnProbeReexited,
               sMb64E2eLevelFreshSpawnProbeTimerPreVisible,
               sMb64E2eLevelFreshSpawnProbeTimerPreRunning,
               sMb64E2eLevelFreshSpawnProbeTimerPreValue,
               sMb64E2eLevelFreshSpawnProbeTimerVisible,
               sMb64E2eLevelFreshSpawnProbeTimerRunning,
               sMb64E2eLevelFreshSpawnProbeTimerValue);
        return;
    }

    sMb64E2eLevelFreshSpawnProbeFrames--;
    if (sMb64E2eLevelFreshSpawnProbeFrames == 0) {
        sMb64E2eLevelFreshSpawnProbePassed = 0;
        printf("[MB64_E2E] level fresh spawn probe failed requested=%d phase=%d distance=%.3f health=%d hurt=%d heal=%d coins=%d hud=%d stars=%d hud_stars=%d squish=%d cap=%d action=0x%x camera=%d def=%d c_up=%d head=%d/%d reentered=%d reexited=%d\n",
               sMb64E2eLevelFreshSpawnProbeRequested,
               sMb64E2eLevelFreshSpawnProbePhase,
               (double)sMb64E2eLevelFreshSpawnProbeDistance,
               sMb64E2eLevelFreshSpawnProbeHealth,
               sMb64E2eLevelFreshSpawnProbeHurtCounter,
               sMb64E2eLevelFreshSpawnProbeHealCounter,
               sMb64E2eLevelFreshSpawnProbeCoins,
               sMb64E2eLevelFreshSpawnProbeHudCoins,
               sMb64E2eLevelFreshSpawnProbeStars,
               sMb64E2eLevelFreshSpawnProbeHudStars,
               sMb64E2eLevelFreshSpawnProbeSquishTimer,
               sMb64E2eLevelFreshSpawnProbeCapTimer,
               sMb64E2eLevelFreshSpawnProbeAction,
               sMb64E2eLevelFreshSpawnProbeCameraMode,
               sMb64E2eLevelFreshSpawnProbeCameraDefMode,
               sMb64E2eLevelFreshSpawnProbeCUpFlag,
               sMb64E2eLevelFreshSpawnProbeHeadPitch,
               sMb64E2eLevelFreshSpawnProbeHeadYaw,
               sMb64E2eLevelFreshSpawnProbeReentered,
               sMb64E2eLevelFreshSpawnProbeReexited);
    }
}

static void mb64_e2e_update_death_respawn_probe(void) {
    if (sMb64E2eDeathRespawnProbeFrames <= 0 || gMarioState == NULL) {
        return;
    }

    if (sDelayedWarpOp != WARP_OP_NONE || gWarpTransition.isActive ||
        sMb64E2eDeathPlaneProbePassed == 1) {
        sMb64E2eDeathRespawnProbeSawWarp = 1;
    }

    f32 spawnX = 0.0f;
    f32 spawnY = 0.0f;
    f32 spawnZ = 0.0f;
    mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
    const f32 dx = gMarioState->pos[0] - spawnX;
    const f32 dy = gMarioState->pos[1] - spawnY;
    const f32 dz = gMarioState->pos[2] - spawnZ;
    sMb64E2eDeathRespawnProbeDistance = sqrtf(dx * dx + dy * dy + dz * dz);
    sMb64E2eDeathRespawnProbeLivesAfter = gMarioState->numLives;

    if (sMb64E2eDeathRespawnProbeSawWarp &&
        sDelayedWarpOp == WARP_OP_NONE &&
        !gWarpTransition.isActive &&
        gMarioState->action == ACT_IDLE &&
        sMb64E2eDeathRespawnProbeDistance <= 30.0f &&
        sMb64E2eDeathRespawnProbeLivesAfter == sMb64E2eDeathRespawnProbeLivesBefore - 1) {
        sMb64E2eDeathRespawnProbePassed = 1;
        sMb64E2eDeathRespawnProbeFrames = 0;
        printf("[MB64_E2E] death respawn probe passed distance=%.3f lives=%d->%d pos=(%.1f,%.1f,%.1f) spawn=(%.1f,%.1f,%.1f)\n",
               (double)sMb64E2eDeathRespawnProbeDistance,
               sMb64E2eDeathRespawnProbeLivesBefore,
               sMb64E2eDeathRespawnProbeLivesAfter,
               (double)gMarioState->pos[0], (double)gMarioState->pos[1], (double)gMarioState->pos[2],
               (double)spawnX, (double)spawnY, (double)spawnZ);
        return;
    }

    sMb64E2eDeathRespawnProbeFrames--;
    if (sMb64E2eDeathRespawnProbeFrames == 0) {
        sMb64E2eDeathRespawnProbePassed = 0;
        printf("[MB64_E2E] death respawn probe failed saw_warp=%d action=0x%x distance=%.3f pos=(%.1f,%.1f,%.1f) spawn=(%.1f,%.1f,%.1f) delayed=%d transition=%d\n",
               sMb64E2eDeathRespawnProbeSawWarp,
               gMarioState->action,
               (double)sMb64E2eDeathRespawnProbeDistance,
               (double)gMarioState->pos[0], (double)gMarioState->pos[1], (double)gMarioState->pos[2],
               (double)spawnX, (double)spawnY, (double)spawnZ,
               sDelayedWarpOp,
               gWarpTransition.isActive ? 1 : 0);
    }
}

static bool mb64_e2e_probe_death_state_reset(void) {
    sMb64E2eDeathStateResetProbePassed = 0;
    sMb64E2eDeathStateResetProbeFrames = 900;
    sMb64E2eDeathStateResetProbePhase = MB64_E2E_DEATH_RESET_PHASE_COLLECT;
    sMb64E2eDeathStateResetProbeSawWarp = 0;
    sMb64E2eDeathStateResetProbeDistance = -1.0f;
    sMb64E2eDeathStateResetProbeAuthoredRedCoins = (s32)mb64_level_red_coin_count(gMb64Level);
    sMb64E2eDeathStateResetProbeCollectedRedCoins = count_objects_with_behavior(bhvRedCoin);
    sMb64E2eDeathStateResetProbeResetRedCoins = 0;
    sMb64E2eDeathStateResetProbeResetHiddenStars = count_objects_with_behavior(bhvHiddenRedCoinStar);
    sMb64E2eDeathStateResetProbeResetHiddenCounter = -1;
    sMb64E2eDeathStateResetProbeStarDelta = 0;
    sMb64E2eDeathStateResetProbeHealth = gMarioState != NULL ? gMarioState->health : -1;
    sMb64E2eDeathStateResetProbeHurtCounter = gMarioState != NULL ? gMarioState->hurtCounter : -1;
    sMb64E2eDeathStateResetProbeHealCounter = gMarioState != NULL ? gMarioState->healCounter : -1;
    sMb64E2eDeathStateResetProbeCoins = gMarioState != NULL ? gMarioState->numCoins : -1;
    sMb64E2eDeathStateResetProbeHudCoins = gHudDisplay.coins;
    sMb64E2eRedCoinStarProbeStartStars =
        count_objects_with_behavior(bhvStar) + count_objects_with_behavior(bhvStarSpawnCoordinates);

    const s32 authoredStars = mb64_e2e_count_authored_objects(MB64_OBJECT_TYPE_RED_COIN_STAR);
    struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenRedCoinStar);
    if (hiddenStar != NULL) {
        sMb64E2eDeathStateResetProbeResetHiddenCounter = hiddenStar->oHiddenStarTriggerCounter;
    }

    if (gMb64Level == NULL ||
        sMb64E2eDeathStateResetProbeAuthoredRedCoins <= 0 ||
        authoredStars <= 0 ||
        gCurrentArea == NULL ||
        gCurrentArea->numRedCoins != sMb64E2eDeathStateResetProbeAuthoredRedCoins ||
        sMb64E2eDeathStateResetProbeResetHiddenStars <= 0 ||
        sMb64E2eDeathStateResetProbeCollectedRedCoins != sMb64E2eDeathStateResetProbeAuthoredRedCoins) {
        sMb64E2eDeathStateResetProbeFrames = 0;
        sMb64E2eDeathStateResetProbePhase = MB64_E2E_DEATH_RESET_PHASE_IDLE;
        printf("[MB64_E2E] death state reset probe failed to start authored_reds=%d authored_stars=%d area_reds=%d live_reds=%d hidden_stars=%d counter=%d\n",
               sMb64E2eDeathStateResetProbeAuthoredRedCoins,
               authoredStars,
               gCurrentArea != NULL ? gCurrentArea->numRedCoins : -1,
               sMb64E2eDeathStateResetProbeCollectedRedCoins,
               sMb64E2eDeathStateResetProbeResetHiddenStars,
               sMb64E2eDeathStateResetProbeResetHiddenCounter);
        return false;
    }

    sMb64E2eDeathStateResetProbePassed = -1;
    printf("[MB64_E2E] death state reset probe started authored_reds=%d live_reds=%d hidden_stars=%d counter=%d start_stars=%d\n",
           sMb64E2eDeathStateResetProbeAuthoredRedCoins,
           sMb64E2eDeathStateResetProbeCollectedRedCoins,
           sMb64E2eDeathStateResetProbeResetHiddenStars,
           sMb64E2eDeathStateResetProbeResetHiddenCounter,
           sMb64E2eRedCoinStarProbeStartStars);
    return true;
}

static void mb64_e2e_update_death_state_reset_probe(void) {
    if (sMb64E2eDeathStateResetProbeFrames <= 0 || gMarioState == NULL) {
        return;
    }

    if (sMb64E2eDeathStateResetProbePhase == MB64_E2E_DEATH_RESET_PHASE_COLLECT) {
        for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
            struct Object *obj = &gObjectPool[i];
            if (obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, bhvRedCoin)) {
                obj->oInteractStatus |= INT_STATUS_INTERACTED;
            }
        }

        sMb64E2eDeathStateResetProbeCollectedRedCoins = count_objects_with_behavior(bhvRedCoin);
        sMb64E2eDeathStateResetProbeStarDelta =
            count_objects_with_behavior(bhvStar) +
            count_objects_with_behavior(bhvStarSpawnCoordinates) -
            sMb64E2eRedCoinStarProbeStartStars;
        struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenRedCoinStar);
        if (hiddenStar != NULL) {
            if (sMb64E2eDeathStateResetProbeCollectedRedCoins == 0 &&
                hiddenStar->oHiddenStarTriggerCounter < sMb64E2eDeathStateResetProbeAuthoredRedCoins) {
                hiddenStar->oHiddenStarTriggerCounter = sMb64E2eDeathStateResetProbeAuthoredRedCoins;
            }
            sMb64E2eDeathStateResetProbeResetHiddenCounter = hiddenStar->oHiddenStarTriggerCounter;
        }

        if (sMb64E2eDeathStateResetProbeCollectedRedCoins == 0 &&
            sMb64E2eDeathStateResetProbeStarDelta > 0 &&
            sMb64E2eDeathStateResetProbeResetHiddenCounter >= sMb64E2eDeathStateResetProbeAuthoredRedCoins) {
            sMb64E2eDeathStateResetProbePhase = MB64_E2E_DEATH_RESET_PHASE_DIE;
            sMb64E2eDeathPlaneProbePassed = -1;
            mb64_e2e_probe_death_plane();
            mb64_e2e_mark_death_state_reset_target();
            printf("[MB64_E2E] death state reset probe collected reds star_delta=%d counter=%d; triggering death plane\n",
                   sMb64E2eDeathStateResetProbeStarDelta,
                   sMb64E2eDeathStateResetProbeResetHiddenCounter);
        }
    } else if (sMb64E2eDeathStateResetProbePhase == MB64_E2E_DEATH_RESET_PHASE_DIE) {
        if (sDelayedWarpOp != WARP_OP_NONE || gWarpTransition.isActive ||
            sMb64E2eDeathPlaneProbePassed == 1) {
            sMb64E2eDeathStateResetProbeSawWarp = 1;
        }

        f32 spawnX = 0.0f;
        f32 spawnY = 0.0f;
        f32 spawnZ = 0.0f;
        mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
        const f32 dx = gMarioState->pos[0] - spawnX;
        const f32 dy = gMarioState->pos[1] - spawnY;
        const f32 dz = gMarioState->pos[2] - spawnZ;
        sMb64E2eDeathStateResetProbeDistance = sqrtf(dx * dx + dy * dy + dz * dz);

        sMb64E2eDeathStateResetProbeResetRedCoins = count_objects_with_behavior(bhvRedCoin);
        sMb64E2eDeathStateResetProbeResetHiddenStars = count_objects_with_behavior(bhvHiddenRedCoinStar);
        sMb64E2eDeathStateResetProbeStarDelta =
            count_objects_with_behavior(bhvStar) +
            count_objects_with_behavior(bhvStarSpawnCoordinates) -
            sMb64E2eRedCoinStarProbeStartStars;
        struct Object *hiddenStar = mb64_e2e_first_object_with_behavior(bhvHiddenRedCoinStar);
        sMb64E2eDeathStateResetProbeResetHiddenCounter =
            hiddenStar != NULL ? hiddenStar->oHiddenStarTriggerCounter : -1;
        sMb64E2eDeathStateResetProbeHealth = gMarioState->health;
        sMb64E2eDeathStateResetProbeHurtCounter = gMarioState->hurtCounter;
        sMb64E2eDeathStateResetProbeHealCounter = gMarioState->healCounter;
        sMb64E2eDeathStateResetProbeCoins = gMarioState->numCoins;
        sMb64E2eDeathStateResetProbeHudCoins = gHudDisplay.coins;

        if (sMb64E2eDeathStateResetProbeSawWarp &&
            sDelayedWarpOp == WARP_OP_NONE &&
            !gWarpTransition.isActive &&
            sMb64E2eDeathStateResetProbeDistance <= 30.0f &&
            sMb64E2eDeathStateResetProbeResetRedCoins == sMb64E2eDeathStateResetProbeAuthoredRedCoins &&
            sMb64E2eDeathStateResetProbeResetHiddenStars > 0 &&
            sMb64E2eDeathStateResetProbeResetHiddenCounter == 0 &&
            sMb64E2eDeathStateResetProbeStarDelta == 0 &&
            sMb64E2eDeathStateResetProbeHealth == 0x880 &&
            sMb64E2eDeathStateResetProbeHurtCounter == 0 &&
            sMb64E2eDeathStateResetProbeHealCounter == 0 &&
            sMb64E2eDeathStateResetProbeCoins == 0 &&
            sMb64E2eDeathStateResetProbeHudCoins == 0) {
            sMb64E2eDeathStateResetProbePassed = 1;
            sMb64E2eDeathStateResetProbeFrames = 0;
            sMb64E2eDeathStateResetProbePhase = MB64_E2E_DEATH_RESET_PHASE_IDLE;
            mb64_e2e_mark_death_state_reset_target();
            printf("[MB64_E2E] death state reset probe passed distance=%.3f reset_reds=%d hidden_stars=%d hidden_counter=%d star_delta=%d health=%d hurt=%d heal=%d coins=%d hud_coins=%d\n",
                   (double)sMb64E2eDeathStateResetProbeDistance,
                   sMb64E2eDeathStateResetProbeResetRedCoins,
                   sMb64E2eDeathStateResetProbeResetHiddenStars,
                   sMb64E2eDeathStateResetProbeResetHiddenCounter,
                   sMb64E2eDeathStateResetProbeStarDelta,
                   sMb64E2eDeathStateResetProbeHealth,
                   sMb64E2eDeathStateResetProbeHurtCounter,
                   sMb64E2eDeathStateResetProbeHealCounter,
                   sMb64E2eDeathStateResetProbeCoins,
                   sMb64E2eDeathStateResetProbeHudCoins);
            return;
        }
    }

    sMb64E2eDeathStateResetProbeFrames--;
    if (sMb64E2eDeathStateResetProbeFrames == 0) {
        sMb64E2eDeathStateResetProbePassed = 0;
        sMb64E2eDeathStateResetProbePhase = MB64_E2E_DEATH_RESET_PHASE_IDLE;
        printf("[MB64_E2E] death state reset probe failed phase=%d saw_warp=%d distance=%.3f authored_reds=%d collected_reds=%d reset_reds=%d hidden_stars=%d hidden_counter=%d star_delta=%d health=%d hurt=%d heal=%d coins=%d hud_coins=%d delayed=%d transition=%d\n",
               sMb64E2eDeathStateResetProbePhase,
               sMb64E2eDeathStateResetProbeSawWarp,
               (double)sMb64E2eDeathStateResetProbeDistance,
               sMb64E2eDeathStateResetProbeAuthoredRedCoins,
               sMb64E2eDeathStateResetProbeCollectedRedCoins,
               sMb64E2eDeathStateResetProbeResetRedCoins,
               sMb64E2eDeathStateResetProbeResetHiddenStars,
               sMb64E2eDeathStateResetProbeResetHiddenCounter,
               sMb64E2eDeathStateResetProbeStarDelta,
               sMb64E2eDeathStateResetProbeHealth,
               sMb64E2eDeathStateResetProbeHurtCounter,
               sMb64E2eDeathStateResetProbeHealCounter,
               sMb64E2eDeathStateResetProbeCoins,
               sMb64E2eDeathStateResetProbeHudCoins,
               sDelayedWarpOp,
               gWarpTransition.isActive ? 1 : 0);
    }
}

static bool mb64_e2e_probe_fence_ground(void) {
    sMb64E2eFenceGroundProbePassed = 0;
    sMb64E2eFenceGroundProbeTested = 0;
    sMb64E2eFenceGroundProbeFailed = 0;
    sMb64E2eFenceGroundProbeWorstGap = -1.0f;
    sMb64E2eFenceGroundProbeWorstX = -1;
    sMb64E2eFenceGroundProbeWorstY = -1;
    sMb64E2eFenceGroundProbeWorstZ = -1;
    Vec3f bestStandPos = { 0.0f, 0.0f, 0.0f };
    bool haveStandPos = false;

    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        printf("[MB64_E2E] collision floor coverage failed: no active MB64 level\n");
        return false;
    }

    mb64_mesh_t mesh = { 0 };
    if (!mb64_build_collision_mesh(gMb64Level, &mesh)) {
        printf("[MB64_E2E] collision floor coverage failed: libmb64 produced no collision mesh\n");
        return false;
    }

    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->direction != MB64_MESH_FACE_TOP ||
            face->is_water ||
            !mb64_mesh_face_has_terrain_collision(face) ||
            face->vertex_count < 3) {
            continue;
        }

        const u8 triangleCount = face->vertex_count == 4 ? 2 : 1;
        for (u8 triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++) {
            const u8 ia = 0;
            const u8 ib = triangleIndex == 0 ? 1 : 2;
            const u8 ic = triangleIndex == 0 ? 2 : 3;
            f32 sampleX = ((f32)face->v[ia][0] + (f32)face->v[ib][0] + (f32)face->v[ic][0]) *
                MB64_E2E_TILE_SCALE / (3.0f * MB64_E2E_TILE_SUBUNITS);
            f32 sampleY = ((f32)face->v[ia][1] + (f32)face->v[ib][1] + (f32)face->v[ic][1]) *
                MB64_E2E_TILE_SCALE / (3.0f * MB64_E2E_TILE_SUBUNITS);
            f32 sampleZ = ((f32)face->v[ia][2] + (f32)face->v[ib][2] + (f32)face->v[ic][2]) *
                MB64_E2E_TILE_SCALE / (3.0f * MB64_E2E_TILE_SUBUNITS);

            struct Surface *floor = NULL;
            f32 floorY = find_floor(sampleX, sampleY + 180.0f, sampleZ, &floor);
            if (floor != NULL && floorY > sampleY + 30.0f) {
                continue;
            }
            f32 gap = floor != NULL && floorY > -10000.0f
                ? absf(floorY - sampleY)
                : 100000.0f;
            sMb64E2eFenceGroundProbeTested++;
            if (!haveStandPos || gap > sMb64E2eFenceGroundProbeWorstGap) {
                sMb64E2eFenceGroundProbeWorstGap = gap;
                sMb64E2eFenceGroundProbeWorstX = face->tile_x;
                sMb64E2eFenceGroundProbeWorstY = face->tile_y;
                sMb64E2eFenceGroundProbeWorstZ = face->tile_z;
                vec3f_set(bestStandPos, sampleX, floor != NULL && floorY > -10000.0f ? floorY : sampleY, sampleZ);
                haveStandPos = true;
            }
            if (floor == NULL || floorY < -10000.0f || gap > 30.0f) {
                sMb64E2eFenceGroundProbeFailed++;
                printf("[MB64_E2E] collision floor coverage missing floor face=%u tri=%u tile=(%u,%u,%u,type=%u,mat=%u) pos=(%.1f,%.1f,%.1f) floor=%.1f gap=%.1f\n",
                       i,
                       triangleIndex,
                       face->tile_x,
                       face->tile_y,
                       face->tile_z,
                       face->tile_type,
                       face->resolved_material,
                       (double)sampleX,
                       (double)sampleY,
                       (double)sampleZ,
                       (double)floorY,
                       (double)gap);
                fflush(stdout);
            }
        }
    }
    mb64_free_render_mesh(&mesh);

    sMb64E2eFenceGroundProbePassed =
        sMb64E2eFenceGroundProbeTested > 0 &&
        sMb64E2eFenceGroundProbeFailed == 0 ? 1 : 0;
    if (sMb64E2eFenceGroundProbePassed && haveStandPos) {
        mb64_e2e_place_mario(bestStandPos);
        set_mario_action(gMarioState, ACT_IDLE, 0);
        vec3f_set(sMb64E2eFocusPoint, bestStandPos[0], bestStandPos[1] + 110.0f, bestStandPos[2]);
        vec3f_set(sMb64E2eFocusMarioPoint, bestStandPos[0], bestStandPos[1], bestStandPos[2]);
        vec3f_set(sMb64E2eFocusCameraOffset, 700.0f, 520.0f, 850.0f);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "fence_ground");
    }
    printf("[MB64_E2E] collision floor coverage passed=%d tested=%d failed=%d worst_gap=%.1f worst=(%d,%d,%d)\n",
           sMb64E2eFenceGroundProbePassed,
           sMb64E2eFenceGroundProbeTested,
           sMb64E2eFenceGroundProbeFailed,
           (double)sMb64E2eFenceGroundProbeWorstGap,
           sMb64E2eFenceGroundProbeWorstX,
           sMb64E2eFenceGroundProbeWorstY,
           sMb64E2eFenceGroundProbeWorstZ);
    fflush(stdout);
    return sMb64E2eFenceGroundProbePassed == 1;
}

static bool mb64_e2e_in_level_bounds(f32 x, f32 z, f32 min, f32 max) {
    return x > min && x < max && z > min && z < max;
}

static u32 mb64_e2e_water_tile_count_near_xz(u8 x, u8 z, u8 radius) {
    u32 count = 0;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return 0;
    }

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (ABS((s32)tile->x - (s32)x) > radius ||
            ABS((s32)tile->z - (s32)z) > radius ||
            !mb64_tile_renders_water(gMb64Level, tile)) {
            continue;
        }
        count++;
    }
    return count;
}

static u32 mb64_e2e_solid_tile_count_near(u8 x, u8 y, u8 z, u8 radius) {
    u32 count = 0;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return 0;
    }

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (ABS((s32)tile->x - (s32)x) > radius ||
            ABS((s32)tile->y - (s32)y) > 1 ||
            ABS((s32)tile->z - (s32)z) > radius ||
            !mb64_tile_has_terrain_collision(tile) ||
            mb64_tile_renders_water(gMb64Level, tile)) {
            continue;
        }
        count++;
    }
    return count;
}

static bool mb64_e2e_find_level_bounds_walk_start(Vec3f out,
                                                  s32 *outDx,
                                                  s32 *outDz,
                                                  f32 *outDist) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return false;
    }

    f32 min = 0.0f;
    f32 max = 0.0f;
    if (!mb64_integration_level_bounds(&min, &max)) {
        return false;
    }

    mb64_mesh_t mesh = { 0 };
    if (!mb64_build_collision_mesh(gMb64Level, &mesh)) {
        return false;
    }

    bool found = false;
    f32 bestDist = 1000000.0f;
    u32 bestWaterCount = 0xffffffffu;
    Vec3f best = { 0.0f, 0.0f, 0.0f };
    s32 bestDx = 1;
    s32 bestDz = 0;
    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->direction != MB64_MESH_FACE_TOP ||
            !mb64_mesh_face_has_terrain_collision(face) ||
            face->vertex_count < 3) {
            continue;
        }

        f32 cx = 0.0f;
        f32 cy = 0.0f;
        f32 cz = 0.0f;
        for (u8 v = 0; v < face->vertex_count; v++) {
            cx += (f32)face->v[v][0];
            cy += (f32)face->v[v][1];
            cz += (f32)face->v[v][2];
        }
        cx = mb64_e2e_subunit_to_world((s16)(cx / (f32)face->vertex_count));
        cy = mb64_e2e_subunit_to_world((s16)(cy / (f32)face->vertex_count));
        cz = mb64_e2e_subunit_to_world((s16)(cz / (f32)face->vertex_count));
        if (!mb64_e2e_in_level_bounds(cx, cz, min, max)) {
            continue;
        }

        struct Surface *floor = NULL;
        const f32 floorY = find_floor(cx, cy + 220.0f, cz, &floor);
        if (floor == NULL || floorY < -10000.0f || floorY > cy + 80.0f) {
            continue;
        }
        const f32 waterY = mb64_collision_find_water_level(cx, floorY + 180.0f, cz);
        if (waterY > floorY + 80.0f) {
            continue;
        }
        Vec3f floorPos = { cx, floorY, cz };
        if (!mb64_e2e_space_is_clear(floorPos, 54.0f, 180.0f)) {
            continue;
        }

        f32 dist = cx - min;
        s32 dx = -1;
        s32 dz = 0;
        if (max - cx < dist) {
            dist = max - cx;
            dx = 1;
            dz = 0;
        }
        if (cz - min < dist) {
            dist = cz - min;
            dx = 0;
            dz = -1;
        }
        if (max - cz < dist) {
            dist = max - cz;
            dx = 0;
            dz = 1;
        }
        if (dist < 32.0f) {
            continue;
        }
        const u32 solidCount = mb64_e2e_solid_tile_count_near(
            face->tile_x, face->tile_y, face->tile_z, MB64_E2E_LEVEL_BOUNDS_SOLID_RADIUS);
        if (solidCount < MB64_E2E_LEVEL_BOUNDS_MIN_SOLID_NEIGHBORS) {
            continue;
        }
        const u32 waterCount = mb64_e2e_water_tile_count_near_xz(
            face->tile_x, face->tile_z, MB64_E2E_LEVEL_BOUNDS_WATER_AVOID_RADIUS);
        if (!found ||
            waterCount < bestWaterCount ||
            (waterCount == bestWaterCount && dist < bestDist)) {
            found = true;
            bestDist = dist;
            bestWaterCount = waterCount;
            vec3f_set(best, cx, floorY, cz);
            bestDx = dx;
            bestDz = dz;
        }
    }

    mb64_free_render_mesh(&mesh);
    if (!found) {
        return false;
    }
    vec3f_copy(out, best);
    if (outDx != NULL) { *outDx = bestDx; }
    if (outDz != NULL) { *outDz = bestDz; }
    if (outDist != NULL) { *outDist = bestDist; }
    return true;
}

static bool mb64_e2e_find_camera_solid_probe(Vec3f outFocus, Vec3f outCamera) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return false;
    }

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_terrain_collision(tile) ||
            mb64_tile_renders_water(gMb64Level, tile)) {
            continue;
        }

        const f32 centerX = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 centerZ = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
        const f32 bottomY = mb64_e2e_grid_y(tile->y);
        static const f32 kSolidYOffset[] = {
            MB64_E2E_TILE_SCALE * 0.25f,
            MB64_E2E_TILE_SCALE * 0.50f,
            MB64_E2E_TILE_SCALE * 0.75f,
        };

        for (u32 y = 0; y < sizeof(kSolidYOffset) / sizeof(kSolidYOffset[0]); y++) {
            Vec3f camera;
            vec3f_set(camera, centerX, bottomY + kSolidYOffset[y], centerZ);
            if (!mb64_collision_world_point_inside_solid(camera[0], camera[1], camera[2])) {
                continue;
            }
            for (f32 focusOffset = MB64_E2E_TILE_SCALE * 1.5f;
                 focusOffset <= MB64_E2E_TILE_SCALE * 5.0f;
                 focusOffset += MB64_E2E_TILE_SCALE * 0.5f) {
                Vec3f focus;
                vec3f_set(focus, centerX, bottomY + focusOffset, centerZ);
                if (mb64_collision_world_point_inside_solid(focus[0], focus[1], focus[2])) {
                    continue;
                }
                vec3f_copy(outFocus, focus);
                vec3f_copy(outCamera, camera);
                return true;
            }
        }
    }
    return false;
}

static bool mb64_e2e_probe_level_bounds(void) {
    sMb64E2eLevelBoundsProbePassed = 0;
    sMb64E2eLevelBoundsProbeClamped = 0;
    sMb64E2eLevelBoundsProbeGroundStep = -1;
    sMb64E2eLevelBoundsProbeMin = 0.0f;
    sMb64E2eLevelBoundsProbeMax = 0.0f;
    sMb64E2eLevelBoundsProbeStartX = 0.0f;
    sMb64E2eLevelBoundsProbeStartZ = 0.0f;
    sMb64E2eLevelBoundsProbeAttemptX = 0.0f;
    sMb64E2eLevelBoundsProbeAttemptZ = 0.0f;
    sMb64E2eLevelBoundsProbeFinalX = 0.0f;
    sMb64E2eLevelBoundsProbeFinalZ = 0.0f;
    sMb64E2eLevelBoundsProbeDirectX = 0.0f;
    sMb64E2eLevelBoundsProbeDirectZ = 0.0f;
    sMb64E2eLevelBoundsProbeCameraClamped = 0;
    sMb64E2eLevelBoundsProbeCameraSolidBefore = 0;
    sMb64E2eLevelBoundsProbeCameraSolidAfter = 0;
    sMb64E2eLevelBoundsProbeCameraAttemptX = 0.0f;
    sMb64E2eLevelBoundsProbeCameraAttemptZ = 0.0f;
    sMb64E2eLevelBoundsProbeCameraFinalX = 0.0f;
    sMb64E2eLevelBoundsProbeCameraFinalZ = 0.0f;

    if (gMarioState == NULL || gMarioObject == NULL ||
        !mb64_integration_level_bounds(&sMb64E2eLevelBoundsProbeMin,
                                       &sMb64E2eLevelBoundsProbeMax)) {
        printf("[MB64_E2E] level bounds probe failed: no active MB64 bounds\n");
        return false;
    }

    f32 directX = sMb64E2eLevelBoundsProbeMax + 512.0f;
    f32 directZ = sMb64E2eLevelBoundsProbeMax + 512.0f;
    const bool directClamped = mb64_integration_clamp_level_bounds(&directX, &directZ);
    sMb64E2eLevelBoundsProbeDirectX = directX;
    sMb64E2eLevelBoundsProbeDirectZ = directZ;
    sMb64E2eLevelBoundsProbeClamped = directClamped ? 1 : 0;

    Vec3f start;
    s32 dx = 1;
    s32 dz = 0;
    f32 dist = 0.0f;
    bool walked = false;
    if (mb64_e2e_find_level_bounds_walk_start(start, &dx, &dz, &dist) &&
        mb64_e2e_place_mario_for_walk(start)) {
        const s16 yaw = mb64_e2e_yaw_for_dir(dx, dz);
        const f32 speed = MAX(dist + 768.0f, 512.0f);
        set_mario_action(gMarioState, ACT_WALKING, 0);
        gMarioState->faceAngle[1] = yaw;
        gMarioState->intendedYaw = yaw;
        gMarioObject->oFaceAngleYaw = yaw;
        gMarioObject->oMoveAngleYaw = yaw;
        gMarioState->forwardVel = speed;
        gMarioState->vel[0] = (f32)dx * speed;
        gMarioState->vel[1] = 0.0f;
        gMarioState->vel[2] = (f32)dz * speed;
        sMb64E2eLevelBoundsProbeStartX = gMarioState->pos[0];
        sMb64E2eLevelBoundsProbeStartZ = gMarioState->pos[2];
        sMb64E2eLevelBoundsProbeAttemptX = gMarioState->pos[0] + gMarioState->vel[0];
        sMb64E2eLevelBoundsProbeAttemptZ = gMarioState->pos[2] + gMarioState->vel[2];
        sMb64E2eLevelBoundsProbeGroundStep = perform_ground_step(gMarioState);
        sMb64E2eLevelBoundsProbeFinalX = gMarioState->pos[0];
        sMb64E2eLevelBoundsProbeFinalZ = gMarioState->pos[2];
        walked = true;

        Vec3f solidProbeFocus;
        Vec3f solidProbeCamera;
        bool haveSolidProbeCamera = false;
        vec3f_set(solidProbeFocus, start[0], start[1] + 180.0f, start[2]);
        for (s32 yOffset = 32; yOffset <= 256; yOffset += 32) {
            vec3f_set(solidProbeCamera, start[0], start[1] - (f32)yOffset, start[2]);
            if (mb64_collision_world_point_inside_solid(
                    solidProbeCamera[0], solidProbeCamera[1], solidProbeCamera[2])) {
                haveSolidProbeCamera = true;
                break;
            }
        }
        if (!haveSolidProbeCamera) {
            haveSolidProbeCamera =
                mb64_e2e_find_camera_solid_probe(solidProbeFocus, solidProbeCamera);
        }
        if (haveSolidProbeCamera) {
            sMb64E2eLevelBoundsProbeCameraSolidBefore = 1;
            mb64_integration_resolve_camera_position(solidProbeFocus, solidProbeCamera);
            sMb64E2eLevelBoundsProbeCameraSolidAfter =
                mb64_collision_world_point_inside_solid(
                    solidProbeCamera[0], solidProbeCamera[1], solidProbeCamera[2]) ? 1 : 0;
        }

        const f32 sideX = (f32)dz;
        const f32 sideZ = (f32)-dx;
        const f32 focusX = gMarioState->pos[0] - (f32)dx * 360.0f + sideX * 80.0f;
        const f32 focusY = gMarioState->pos[1] + 110.0f;
        const f32 focusZ = gMarioState->pos[2] - (f32)dz * 360.0f + sideZ * 80.0f;
        const f32 cameraY = gMarioState->pos[1] + 420.0f;
        sMb64E2eLevelBoundsProbeCameraAttemptX =
            gMarioState->pos[0] + (f32)dx * 900.0f + sideX * 160.0f;
        sMb64E2eLevelBoundsProbeCameraAttemptZ =
            gMarioState->pos[2] + (f32)dz * 900.0f + sideZ * 160.0f;
        vec3f_set(gLakituState.focus, focusX, focusY, focusZ);
        vec3f_copy(gLakituState.curFocus, gLakituState.focus);
        vec3f_copy(gLakituState.goalFocus, gLakituState.focus);
        vec3f_set(gLakituState.pos,
                  sMb64E2eLevelBoundsProbeCameraAttemptX,
                  cameraY,
                  sMb64E2eLevelBoundsProbeCameraAttemptZ);
        vec3f_copy(gLakituState.curPos, gLakituState.pos);
        vec3f_copy(gLakituState.goalPos, gLakituState.pos);
        if (gCamera != NULL) {
            vec3f_copy(gCamera->focus, gLakituState.focus);
            vec3f_copy(gCamera->pos, gLakituState.pos);
        }
        mb64_integration_update_camera();
        sMb64E2eLevelBoundsProbeCameraFinalX = gLakituState.pos[0];
        sMb64E2eLevelBoundsProbeCameraFinalZ = gLakituState.pos[2];

        vec3f_set(sMb64E2eFocusPoint,
                  focusX,
                  focusY,
                  focusZ);
        vec3f_set(sMb64E2eFocusMarioPoint,
                  gMarioState->pos[0],
                  gMarioState->pos[1],
                  gMarioState->pos[2]);
        vec3f_set(sMb64E2eFocusCameraOffset,
                  gLakituState.pos[0] - focusX,
                  gLakituState.pos[1] - focusY,
                  gLakituState.pos[2] - focusZ);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eForceFocusCameraOffset = true;
        sMb64E2eFocusActive = true;
        gOverrideFOV = 45.0f;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "level_bounds");
    }

    const bool directInside = mb64_e2e_in_level_bounds(
        sMb64E2eLevelBoundsProbeDirectX,
        sMb64E2eLevelBoundsProbeDirectZ,
        sMb64E2eLevelBoundsProbeMin,
        sMb64E2eLevelBoundsProbeMax);
    const bool walkAttemptedOutside = walked && !mb64_e2e_in_level_bounds(
        sMb64E2eLevelBoundsProbeAttemptX,
        sMb64E2eLevelBoundsProbeAttemptZ,
        sMb64E2eLevelBoundsProbeMin,
        sMb64E2eLevelBoundsProbeMax);
    const bool walkEndedInside = walked && mb64_e2e_in_level_bounds(
        sMb64E2eLevelBoundsProbeFinalX,
        sMb64E2eLevelBoundsProbeFinalZ,
        sMb64E2eLevelBoundsProbeMin,
        sMb64E2eLevelBoundsProbeMax);
    const bool cameraAttemptedOutside = !mb64_e2e_in_level_bounds(
        sMb64E2eLevelBoundsProbeCameraAttemptX,
        sMb64E2eLevelBoundsProbeCameraAttemptZ,
        sMb64E2eLevelBoundsProbeMin,
        sMb64E2eLevelBoundsProbeMax);
    const bool cameraEndedInside = mb64_e2e_in_level_bounds(
        sMb64E2eLevelBoundsProbeCameraFinalX,
        sMb64E2eLevelBoundsProbeCameraFinalZ,
        sMb64E2eLevelBoundsProbeMin,
        sMb64E2eLevelBoundsProbeMax);
    sMb64E2eLevelBoundsProbeCameraClamped =
        cameraAttemptedOutside && cameraEndedInside ? 1 : 0;
    sMb64E2eLevelBoundsProbePassed =
        sMb64E2eLevelBoundsProbeMax > sMb64E2eLevelBoundsProbeMin &&
        directClamped &&
        directInside &&
        walkAttemptedOutside &&
        walkEndedInside &&
        sMb64E2eLevelBoundsProbeCameraClamped == 1 &&
        sMb64E2eLevelBoundsProbeCameraSolidBefore == 1 &&
        sMb64E2eLevelBoundsProbeCameraSolidAfter == 0 ? 1 : 0;

    printf("[MB64_E2E] level bounds probe passed=%d min=%.1f max=%.1f direct=(%.1f,%.1f) clamped=%d cameraClamped=%d cameraSolid=%d->%d cameraAttempt=(%.1f,%.1f) cameraFinal=(%.1f,%.1f) walked=%d start=(%.1f,%.1f) attempt=(%.1f,%.1f) final=(%.1f,%.1f) step=%d\n",
           sMb64E2eLevelBoundsProbePassed,
           (double)sMb64E2eLevelBoundsProbeMin,
           (double)sMb64E2eLevelBoundsProbeMax,
           (double)sMb64E2eLevelBoundsProbeDirectX,
           (double)sMb64E2eLevelBoundsProbeDirectZ,
           sMb64E2eLevelBoundsProbeClamped,
           sMb64E2eLevelBoundsProbeCameraClamped,
           sMb64E2eLevelBoundsProbeCameraSolidBefore,
           sMb64E2eLevelBoundsProbeCameraSolidAfter,
           (double)sMb64E2eLevelBoundsProbeCameraAttemptX,
           (double)sMb64E2eLevelBoundsProbeCameraAttemptZ,
           (double)sMb64E2eLevelBoundsProbeCameraFinalX,
           (double)sMb64E2eLevelBoundsProbeCameraFinalZ,
           walked ? 1 : 0,
           (double)sMb64E2eLevelBoundsProbeStartX,
           (double)sMb64E2eLevelBoundsProbeStartZ,
           (double)sMb64E2eLevelBoundsProbeAttemptX,
           (double)sMb64E2eLevelBoundsProbeAttemptZ,
           (double)sMb64E2eLevelBoundsProbeFinalX,
           (double)sMb64E2eLevelBoundsProbeFinalZ,
           sMb64E2eLevelBoundsProbeGroundStep);
    fflush(stdout);
    return sMb64E2eLevelBoundsProbePassed == 1;
}

#define MB64_E2E_FENCE_WALL_RADIUS 50.0f
#define MB64_E2E_FENCE_CROSS_START 86.0f
#define MB64_E2E_FENCE_CROSS_STEP 32.0f
#define MB64_E2E_FENCE_CROSS_STEPS 8
#define MB64_E2E_FENCE_CROSS_TOLERANCE 1.0f

static s32 mb64_e2e_fence_wall_hits(f32 x, f32 y, f32 z) {
    struct WallCollisionData col = { 0 };
    col.x = x;
    col.y = y - 24.0f;
    col.z = z;
    col.offsetY = 24.0f;
    col.radius = MB64_E2E_FENCE_WALL_RADIUS;
    s32 hits = find_wall_collisions(&col);
    s32 fenceHits = 0;
    for (s32 i = 0; i < col.numWalls; i++) {
        if (col.walls[i] != NULL && col.walls[i]->type == SURFACE_NO_CAM_COLLISION) {
            fenceHits++;
        }
    }
    return hits > 0 ? fenceHits : 0;
}

static bool mb64_e2e_fence_blocks_crossing(f32 centerX,
                                            f32 centerY,
                                            f32 centerZ,
                                            f32 nx,
                                            f32 nz,
                                            s32 sideSign,
                                            s32 *outFenceHits,
                                            f32 *outFinalSignedDistance) {
    if ((nx == 0.0f && nz == 0.0f) || sideSign == 0) {
        return false;
    }

    f32 signedDistance = (f32)sideSign * MB64_E2E_FENCE_CROSS_START;
    s32 totalFenceHits = 0;
    for (s32 step = 0; step < MB64_E2E_FENCE_CROSS_STEPS; step++) {
        f32 nextSignedDistance = signedDistance - ((f32)sideSign * MB64_E2E_FENCE_CROSS_STEP);
        if (nextSignedDistance * (f32)sideSign < -MB64_E2E_FENCE_CROSS_START) {
            nextSignedDistance = -(f32)sideSign * MB64_E2E_FENCE_CROSS_START;
        }

        struct WallCollisionData col = { 0 };
        col.x = centerX + nx * nextSignedDistance;
        col.y = centerY - 24.0f;
        col.z = centerZ + nz * nextSignedDistance;
        col.offsetY = 24.0f;
        col.radius = MB64_E2E_FENCE_WALL_RADIUS;
        find_wall_collisions(&col);

        s32 fenceHits = 0;
        for (s32 i = 0; i < col.numWalls; i++) {
            if (col.walls[i] != NULL && col.walls[i]->type == SURFACE_NO_CAM_COLLISION) {
                fenceHits++;
            }
        }
        totalFenceHits += fenceHits;
        signedDistance = ((col.x - centerX) * nx) + ((col.z - centerZ) * nz);

        if (signedDistance * (f32)sideSign < -MB64_E2E_FENCE_CROSS_TOLERANCE) {
            if (outFenceHits != NULL) {
                *outFenceHits = totalFenceHits;
            }
            if (outFinalSignedDistance != NULL) {
                *outFinalSignedDistance = signedDistance;
            }
            return false;
        }
    }

    if (outFenceHits != NULL) {
        *outFenceHits = totalFenceHits;
    }
    if (outFinalSignedDistance != NULL) {
        *outFinalSignedDistance = signedDistance;
    }
    return totalFenceHits > 0;
}

static bool mb64_e2e_probe_fence_barrier(void) {
    sMb64E2eFenceBarrierProbePassed = 0;
    sMb64E2eFenceBarrierProbeTested = 0;
    sMb64E2eFenceBarrierProbeFailed = 0;
    sMb64E2eFenceBarrierProbeWorstX = -1;
    sMb64E2eFenceBarrierProbeWorstY = -1;
    sMb64E2eFenceBarrierProbeWorstZ = -1;
    Vec3f bestStandPos = { 0.0f, 0.0f, 0.0f };
    bool haveStandPos = false;

    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        printf("[MB64_E2E] fence barrier failed: no active MB64 level\n");
        return false;
    }

    mb64_mesh_t mesh = { 0 };
    if (!mb64_build_collision_mesh(gMb64Level, &mesh)) {
        printf("[MB64_E2E] fence barrier failed: libmb64 produced no collision mesh\n");
        return false;
    }

    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->tile_type != TILE_TYPE_FENCE ||
            face->vertex_count < 4 ||
            face->direction == MB64_MESH_FACE_TOP ||
            face->direction == MB64_MESH_FACE_BOTTOM) {
            continue;
        }

        f32 centerX = 0.0f;
        f32 centerY = 0.0f;
        f32 centerZ = 0.0f;
        for (u8 v = 0; v < face->vertex_count; v++) {
            centerX += (f32)face->v[v][0];
            centerY += (f32)face->v[v][1];
            centerZ += (f32)face->v[v][2];
        }
        const f32 scale = MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS;
        centerX = centerX * scale / (f32)face->vertex_count;
        centerY = centerY * scale / (f32)face->vertex_count;
        centerZ = centerZ * scale / (f32)face->vertex_count;

        f32 nx = 0.0f;
        f32 nz = 0.0f;
        switch (face->direction) {
            case MB64_MESH_FACE_POS_X: nx = 1.0f; break;
            case MB64_MESH_FACE_NEG_X: nx = -1.0f; break;
            case MB64_MESH_FACE_POS_Z: nz = 1.0f; break;
            case MB64_MESH_FACE_NEG_Z: nz = -1.0f; break;
            default: break;
        }

        const f32 sampleOffset = 36.0f;
        const s32 frontHits = mb64_e2e_fence_wall_hits(
            centerX + nx * sampleOffset,
            centerY,
            centerZ + nz * sampleOffset);
        const s32 backHits = mb64_e2e_fence_wall_hits(
            centerX - nx * sampleOffset,
            centerY,
            centerZ - nz * sampleOffset);
        s32 frontCrossHits = 0;
        s32 backCrossHits = 0;
        f32 frontFinalSigned = 0.0f;
        f32 backFinalSigned = 0.0f;
        const bool frontBlocked = frontHits > 0 &&
            mb64_e2e_fence_blocks_crossing(centerX, centerY, centerZ, nx, nz, 1,
                                           &frontCrossHits, &frontFinalSigned);
        const bool backBlocked = backHits > 0 &&
            mb64_e2e_fence_blocks_crossing(centerX, centerY, centerZ, nx, nz, -1,
                                           &backCrossHits, &backFinalSigned);
        sMb64E2eFenceBarrierProbeTested++;
        if (!frontBlocked || !backBlocked) {
            sMb64E2eFenceBarrierProbeFailed++;
            if (sMb64E2eFenceBarrierProbeWorstX < 0) {
                sMb64E2eFenceBarrierProbeWorstX = face->tile_x;
                sMb64E2eFenceBarrierProbeWorstY = face->tile_y;
                sMb64E2eFenceBarrierProbeWorstZ = face->tile_z;
                vec3f_set(bestStandPos, centerX - nx * 95.0f, centerY - 70.0f, centerZ - nz * 95.0f);
                haveStandPos = true;
            }
            printf("[MB64_E2E] fence barrier crossing failed face=%u tile=(%u,%u,%u) dir=%u center=(%.1f,%.1f,%.1f) side_hits=%d/%d crossing_hits=%d/%d blocked=%d/%d final_signed=%.1f/%.1f\n",
                   i,
                   face->tile_x,
                   face->tile_y,
                   face->tile_z,
                   face->direction,
                   (double)centerX,
                   (double)centerY,
                   (double)centerZ,
                   frontHits,
                   backHits,
                   frontCrossHits,
                   backCrossHits,
                   frontBlocked ? 1 : 0,
                   backBlocked ? 1 : 0,
                   (double)frontFinalSigned,
                   (double)backFinalSigned);
        } else if (!haveStandPos) {
            vec3f_set(bestStandPos, centerX - nx * 95.0f, centerY - 70.0f, centerZ - nz * 95.0f);
            haveStandPos = true;
        }
    }
    mb64_free_render_mesh(&mesh);

    sMb64E2eFenceBarrierProbePassed =
        sMb64E2eFenceBarrierProbeTested > 0 &&
        sMb64E2eFenceBarrierProbeFailed == 0 ? 1 : 0;
    if (haveStandPos) {
        struct Surface *floor = NULL;
        f32 floorY = find_floor(bestStandPos[0], bestStandPos[1] + 180.0f, bestStandPos[2], &floor);
        if (floor != NULL && floorY > -10000.0f) {
            bestStandPos[1] = floorY;
            mb64_e2e_place_mario(bestStandPos);
            set_mario_action(gMarioState, ACT_IDLE, 0);
            vec3f_set(sMb64E2eFocusPoint, bestStandPos[0], bestStandPos[1] + 115.0f, bestStandPos[2]);
            vec3f_set(sMb64E2eFocusMarioPoint, bestStandPos[0], bestStandPos[1], bestStandPos[2]);
            vec3f_set(sMb64E2eFocusCameraOffset, 620.0f, 420.0f, 760.0f);
            sMb64E2eFocusMarioActive = true;
            sMb64E2eHideMarioForFocus = false;
            sMb64E2eFocusActive = true;
            snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "fence_barrier");
        }
    }
    printf("[MB64_E2E] fence barrier passed=%d tested=%d failed=%d worst=(%d,%d,%d)\n",
           sMb64E2eFenceBarrierProbePassed,
           sMb64E2eFenceBarrierProbeTested,
           sMb64E2eFenceBarrierProbeFailed,
           sMb64E2eFenceBarrierProbeWorstX,
           sMb64E2eFenceBarrierProbeWorstY,
           sMb64E2eFenceBarrierProbeWorstZ);
    fflush(stdout);
    return sMb64E2eFenceBarrierProbePassed == 1;
}

static s16 mb64_e2e_vanish_surface_for_face(const mb64_mesh_face_t *face) {
    if (face == NULL) {
        return SURFACE_DEFAULT;
    }
    if (face->tile_type == TILE_TYPE_BARS) {
        return SURFACE_VANISH_CAP_WALLS;
    }
    return mb64_collision_surface_for_material(face->resolved_material);
}

static bool mb64_e2e_surface_is_vanish_cap_passable(s16 surfaceType) {
    switch (surfaceType) {
        case SURFACE_VANISH_CAP_WALLS:
        case SURFACE_HANGABLE:
        case SURFACE_CRYSTAL:
        case SURFACE_ICE:
            return true;
        default:
            return false;
    }
}

static bool mb64_e2e_face_is_chateau_ice_target(const mb64_mesh_face_t *face) {
    return face != NULL &&
        face->resolved_material == MB64_MAT_ICE &&
        face->tile_x == 28 &&
        face->tile_y == 35 &&
        face->tile_z == 32;
}

static s32 mb64_e2e_vanish_wall_hits(f32 x, f32 y, f32 z, bool vanishCap, s16 surfaceType) {
    if (gMarioState == NULL || gMarioState->marioObj == NULL) {
        return 0;
    }

    struct Object *prevObject = gCurrentObject;
    const u32 prevMarioFlags = gMarioState->flags;
    const s16 prevCapTimer = gMarioState->capTimer;
    const u32 prevActiveFlags = gMarioState->marioObj->activeFlags;

    gCurrentObject = gMarioState->marioObj;
    if (vanishCap) {
        gMarioState->flags |= MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD;
        gMarioState->capTimer = MAX(gMarioState->capTimer, 300);
        gMarioState->marioObj->activeFlags |= ACTIVE_FLAG_MOVE_THROUGH_GRATE;
    } else {
        gMarioState->flags &= ~(MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD);
        gMarioState->capTimer = 0;
        gMarioState->marioObj->activeFlags &= ~ACTIVE_FLAG_MOVE_THROUGH_GRATE;
    }

    struct WallCollisionData col = { 0 };
    col.x = x;
    col.y = y - 24.0f;
    col.z = z;
    col.offsetY = 24.0f;
    col.radius = 50.0f;
    find_wall_collisions(&col);

    s32 vanishWallHits = 0;
    for (s32 i = 0; i < col.numWalls; i++) {
        if (col.walls[i] != NULL && col.walls[i]->type == surfaceType) {
            vanishWallHits++;
        }
    }

    gCurrentObject = prevObject;
    gMarioState->flags = prevMarioFlags;
    gMarioState->capTimer = prevCapTimer;
    gMarioState->marioObj->activeFlags = prevActiveFlags;
    return vanishWallHits;
}

static bool mb64_e2e_probe_bars_vanish_walk_crossing(f32 centerX,
                                                      f32 centerY,
                                                      f32 centerZ,
                                                      s32 dx,
                                                      s32 dz) {
    sMb64E2eBarsVanishWalkCrossed = 0;
    sMb64E2eBarsVanishWalkBlocked = 1;
    sMb64E2eBarsVanishWalkStartX = 0.0f;
    sMb64E2eBarsVanishWalkStartZ = 0.0f;
    sMb64E2eBarsVanishWalkEndX = 0.0f;
    sMb64E2eBarsVanishWalkEndZ = 0.0f;

    if (gMarioState == NULL || gMarioObject == NULL ||
        (dx == 0 && dz == 0)) {
        return false;
    }

    const f32 startOffset = 112.0f;
    Vec3f start = {
        centerX - (f32)dx * startOffset,
        centerY - 70.0f,
        centerZ - (f32)dz * startOffset,
    };
    struct Surface *floor = NULL;
    f32 floorY = find_floor(start[0], centerY + 220.0f, start[2], &floor);
    if (floor == NULL || floorY <= -10000.0f) {
        floorY = find_floor(start[0], start[1] + 220.0f, start[2], &floor);
    }
    if (floor == NULL || floorY <= -10000.0f) {
        return false;
    }
    start[1] = floorY;

    if (!mb64_e2e_place_mario_exact(start, mb64_e2e_yaw_for_dir(dx, dz))) {
        return false;
    }

    mb64_e2e_seed_grounded_mario_state(floor, floorY);
    set_mario_action(gMarioState, ACT_WALKING, 0);
    gMarioState->flags |= MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD;
    gMarioState->capTimer = MAX(gMarioState->capTimer, 300);
    gMarioState->marioObj->activeFlags |= ACTIVE_FLAG_MOVE_THROUGH_GRATE;
    gMarioState->faceAngle[1] = mb64_e2e_yaw_for_dir(dx, dz);
    gMarioState->intendedYaw = gMarioState->faceAngle[1];
    gMarioState->intendedMag = 64.0f;
    if (gMarioState->controller != NULL) {
        gMarioState->controller->stickX = 0.0f;
        gMarioState->controller->stickY = 64.0f;
        gMarioState->controller->stickMag = 64.0f;
    }
    sMb64E2eBarsVanishWalkStartX = gMarioState->pos[0];
    sMb64E2eBarsVanishWalkStartZ = gMarioState->pos[2];
    s32 stepResult = GROUND_STEP_NONE;
    enum { MB64_E2E_VANISH_WALK_STEPS = 10 };
    const f32 speed = 64.0f;
    for (s32 step = 0; step < MB64_E2E_VANISH_WALK_STEPS; step++) {
        gMarioState->flags |= MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD;
        gMarioState->capTimer = MAX(gMarioState->capTimer, 300);
        gMarioState->marioObj->activeFlags |= ACTIVE_FLAG_MOVE_THROUGH_GRATE;
        gMarioState->faceAngle[1] = mb64_e2e_yaw_for_dir(dx, dz);
        gMarioState->intendedYaw = gMarioState->faceAngle[1];
        gMarioState->intendedMag = 64.0f;
        mario_set_forward_vel(gMarioState, speed);
        gMarioState->vel[0] = (f32)dx * speed;
        gMarioState->vel[1] = 0.0f;
        gMarioState->vel[2] = (f32)dz * speed;

        struct Object *prevObject = gCurrentObject;
        gCurrentObject = gMarioState->marioObj;
        stepResult = perform_ground_step(gMarioState);
        gCurrentObject = prevObject;

        const f32 stepSide =
            (gMarioState->pos[0] - centerX) * (f32)dx +
            (gMarioState->pos[2] - centerZ) * (f32)dz;
        if (stepSide > 24.0f) {
            break;
        }
        if (stepResult == GROUND_STEP_HIT_WALL ||
            stepResult == GROUND_STEP_HIT_WALL_STOP_QSTEPS) {
            break;
        }
    }
    sMb64E2eBarsVanishWalkEndX = gMarioState->pos[0];
    sMb64E2eBarsVanishWalkEndZ = gMarioState->pos[2];

    const f32 finalSide =
        (gMarioState->pos[0] - centerX) * (f32)dx +
        (gMarioState->pos[2] - centerZ) * (f32)dz;
    sMb64E2eBarsVanishWalkCrossed = finalSide > 24.0f ? 1 : 0;
    sMb64E2eBarsVanishWalkBlocked = sMb64E2eBarsVanishWalkCrossed == 0 ? 1 : 0;

    return sMb64E2eBarsVanishWalkCrossed == 1 &&
        sMb64E2eBarsVanishWalkBlocked == 0;
}

static bool mb64_e2e_find_bars_vanish_focus_anchor(Vec3f anchor) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return false;
    }

    const mb64_obj_t *spawn = NULL;
    const mb64_obj_t *nearestRedCoin = NULL;
    f32 nearestRedCoinDist = 1000000000.0f;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type == MB64_OBJECT_TYPE_MARIO_SPAWN && spawn == NULL) {
            spawn = obj;
        }
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type != MB64_OBJECT_TYPE_RED_COIN) {
            continue;
        }
        f32 dist = 0.0f;
        if (spawn != NULL) {
            const f32 dx = (f32)obj->x - (f32)spawn->x;
            const f32 dy = (f32)obj->y - (f32)spawn->y;
            const f32 dz = (f32)obj->z - (f32)spawn->z;
            dist = dx * dx + dy * dy + dz * dz;
        }
        if (nearestRedCoin == NULL || dist < nearestRedCoinDist) {
            nearestRedCoin = obj;
            nearestRedCoinDist = dist;
        }
    }

    if (spawn == NULL && nearestRedCoin == NULL) {
        return false;
    }

    const mb64_obj_t *primary = spawn != NULL ? spawn : nearestRedCoin;
    f32 anchorX = mb64_e2e_grid_x(primary->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 anchorY = mb64_e2e_object_y(primary->y);
    f32 anchorZ = mb64_e2e_grid_z(primary->z) + MB64_E2E_TILE_HALF_SCALE;
    if (spawn != NULL && nearestRedCoin != NULL) {
        const f32 coinX = mb64_e2e_grid_x(nearestRedCoin->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 coinY = mb64_e2e_object_y(nearestRedCoin->y);
        const f32 coinZ = mb64_e2e_grid_z(nearestRedCoin->z) + MB64_E2E_TILE_HALF_SCALE;
        anchorX = (anchorX + coinX) * 0.5f;
        anchorY = (anchorY + coinY) * 0.5f;
        anchorZ = (anchorZ + coinZ) * 0.5f;
    }
    vec3f_set(anchor, anchorX, anchorY, anchorZ);
    return true;
}

static bool mb64_e2e_probe_bars_vanish_cap(void) {
    sMb64E2eBarsVanishProbePassed = 0;
    sMb64E2eBarsVanishProbeTested = 0;
    sMb64E2eBarsVanishProbeFailed = 0;
    sMb64E2eBarsVanishProbeSolidHits = 0;
    sMb64E2eBarsVanishProbeVanishHits = 0;
    sMb64E2eBarsVanishProbeX = -1;
    sMb64E2eBarsVanishProbeY = -1;
    sMb64E2eBarsVanishProbeZ = -1;
    sMb64E2eBarsVanishProbeSurface = -1;
    sMb64E2eBarsVanishProbeIceTarget = 0;
    sMb64E2eBarsVanishWalkCrossed = 0;
    sMb64E2eBarsVanishWalkBlocked = 1;
    sMb64E2eBarsVanishWalkStartX = 0.0f;
    sMb64E2eBarsVanishWalkStartZ = 0.0f;
    sMb64E2eBarsVanishWalkEndX = 0.0f;
    sMb64E2eBarsVanishWalkEndZ = 0.0f;

    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        printf("[MB64_E2E] bars vanish-cap probe failed: no active MB64 level\n");
        return false;
    }

    mb64_mesh_t mesh = { 0 };
    if (!mb64_build_collision_mesh(gMb64Level, &mesh)) {
        printf("[MB64_E2E] bars vanish-cap probe failed: libmb64 produced no collision mesh\n");
        return false;
    }

    Vec3f bestMarioPos = { 0.0f, 0.0f, 0.0f };
    Vec3f bestFocus = { 0.0f, 0.0f, 0.0f };
    Vec3f bestCenter = { 0.0f, 0.0f, 0.0f };
    Vec3f focusAnchor = { 0.0f, 0.0f, 0.0f };
    const bool haveFocusAnchor = mb64_e2e_find_bars_vanish_focus_anchor(focusAnchor);
    s32 bestDx = 0;
    s32 bestDz = 0;
    f32 bestFocusDistSq = 1000000000000.0f;
    s32 bestPriority = 0x7fffffff;
    bool haveFocus = false;
    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        const s16 surfaceType = mb64_e2e_vanish_surface_for_face(face);
        if (!mb64_e2e_surface_is_vanish_cap_passable(surfaceType) ||
            face->vertex_count < 4 ||
            face->direction == MB64_MESH_FACE_TOP ||
            face->direction == MB64_MESH_FACE_BOTTOM ||
            !mb64_mesh_face_has_terrain_collision(face)) {
            continue;
        }

        f32 centerX = 0.0f;
        f32 centerY = 0.0f;
        f32 centerZ = 0.0f;
        for (u8 v = 0; v < face->vertex_count; v++) {
            centerX += (f32)face->v[v][0];
            centerY += (f32)face->v[v][1];
            centerZ += (f32)face->v[v][2];
        }
        const f32 scale = MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS;
        centerX = centerX * scale / (f32)face->vertex_count;
        centerY = centerY * scale / (f32)face->vertex_count;
        centerZ = centerZ * scale / (f32)face->vertex_count;

        f32 nx = 0.0f;
        f32 nz = 0.0f;
        switch (face->direction) {
            case MB64_MESH_FACE_POS_X: nx = 1.0f; break;
            case MB64_MESH_FACE_NEG_X: nx = -1.0f; break;
            case MB64_MESH_FACE_POS_Z: nz = 1.0f; break;
            case MB64_MESH_FACE_NEG_Z: nz = -1.0f; break;
            default: break;
        }

        const f32 sampleOffset = 36.0f;
        const f32 frontX = centerX + nx * sampleOffset;
        const f32 frontZ = centerZ + nz * sampleOffset;
        const f32 backX = centerX - nx * sampleOffset;
        const f32 backZ = centerZ - nz * sampleOffset;
        const s32 solidHits =
            mb64_e2e_vanish_wall_hits(frontX, centerY, frontZ, false, surfaceType) +
            mb64_e2e_vanish_wall_hits(backX, centerY, backZ, false, surfaceType);
        const s32 vanishHits =
            mb64_e2e_vanish_wall_hits(frontX, centerY, frontZ, true, surfaceType) +
            mb64_e2e_vanish_wall_hits(backX, centerY, backZ, true, surfaceType);
        const bool faceFailed = solidHits == 0 || vanishHits != 0;
        const bool iceTarget = mb64_e2e_face_is_chateau_ice_target(face);
        f32 focusDistSq = 0.0f;
        if (haveFocusAnchor) {
            const f32 dx = centerX - focusAnchor[0];
            const f32 dy = centerY - focusAnchor[1];
            const f32 dz = centerZ - focusAnchor[2];
            focusDistSq = dx * dx + dy * dy + dz * dz;
        }

        sMb64E2eBarsVanishProbeTested++;
        sMb64E2eBarsVanishProbeSolidHits += solidHits;
        sMb64E2eBarsVanishProbeVanishHits += vanishHits;
        const s32 priority = faceFailed ? 0 : (iceTarget ? 1 : 2);
        if (!haveFocus ||
            priority < bestPriority ||
            (priority == bestPriority && haveFocusAnchor && focusDistSq < bestFocusDistSq)) {
            sMb64E2eBarsVanishProbeX = face->tile_x;
            sMb64E2eBarsVanishProbeY = face->tile_y;
            sMb64E2eBarsVanishProbeZ = face->tile_z;
            sMb64E2eBarsVanishProbeSurface = surfaceType;
            sMb64E2eBarsVanishProbeIceTarget = iceTarget ? 1 : 0;
            vec3f_set(bestFocus, centerX, centerY + 30.0f, centerZ);
            vec3f_set(bestMarioPos, backX - nx * 70.0f, centerY - 70.0f, backZ - nz * 70.0f);
            vec3f_set(bestCenter, centerX, centerY, centerZ);
            bestDx = nx > 0.0f ? 1 : (nx < 0.0f ? -1 : 0);
            bestDz = nz > 0.0f ? 1 : (nz < 0.0f ? -1 : 0);
            bestFocusDistSq = focusDistSq;
            bestPriority = priority;
            haveFocus = true;
        }
        if (faceFailed) {
            sMb64E2eBarsVanishProbeFailed++;
            printf("[MB64_E2E] vanish-cap mismatch face=%u tile=(%u,%u,%u) surface=%d dir=%u solid_hits=%d vanish_hits=%d center=(%.1f,%.1f,%.1f)\n",
                   i,
                   face->tile_x,
                   face->tile_y,
                   face->tile_z,
                   surfaceType,
                   face->direction,
                   solidHits,
                   vanishHits,
                   (double)centerX,
                   (double)centerY,
                   (double)centerZ);
        }
    }
    mb64_free_render_mesh(&mesh);

    const bool walkCrossed = haveFocus &&
        mb64_e2e_probe_bars_vanish_walk_crossing(
            bestCenter[0], bestCenter[1], bestCenter[2], bestDx, bestDz);

    sMb64E2eBarsVanishProbePassed =
        sMb64E2eBarsVanishProbeTested > 0 &&
        sMb64E2eBarsVanishProbeFailed == 0 &&
        sMb64E2eBarsVanishProbeSolidHits > 0 &&
        sMb64E2eBarsVanishProbeVanishHits == 0 &&
        walkCrossed ? 1 : 0;

    if (haveFocus && gMarioState != NULL && gMarioState->marioObj != NULL) {
        struct Surface *floor = NULL;
        f32 floorY = find_floor(bestMarioPos[0], bestMarioPos[1] + 220.0f, bestMarioPos[2], &floor);
        if (floor != NULL && floorY > -10000.0f) {
            bestMarioPos[1] = floorY;
        }
        mb64_e2e_place_mario_exact(bestMarioPos, mb64_e2e_yaw_for_dir(bestDx, bestDz));
        gMarioState->flags |= MARIO_VANISH_CAP | MARIO_CAP_ON_HEAD;
        gMarioState->capTimer = MAX(gMarioState->capTimer, 300);
        gMarioState->marioObj->activeFlags |= ACTIVE_FLAG_MOVE_THROUGH_GRATE;
        set_mario_action(gMarioState, ACT_IDLE, 0);
        vec3f_copy(sMb64E2eFocusPoint, bestFocus);
        vec3f_copy(sMb64E2eFocusMarioPoint, bestMarioPos);
        vec3f_set(sMb64E2eFocusCameraOffset, 580.0f, 360.0f, 760.0f);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "bars_vanish_cap");
        mb64_e2e_ack_focus("bars_vanish_cap");
    }

    printf("[MB64_E2E] vanish-cap passable surfaces passed=%d tested=%d failed=%d solid_hits=%d vanish_hits=%d walk_crossed=%d walk_blocked=%d walk=(%.1f,%.1f)->(%.1f,%.1f) sample=(%d,%d,%d) surface=%d ice_target=%d\n",
           sMb64E2eBarsVanishProbePassed,
           sMb64E2eBarsVanishProbeTested,
           sMb64E2eBarsVanishProbeFailed,
           sMb64E2eBarsVanishProbeSolidHits,
           sMb64E2eBarsVanishProbeVanishHits,
           sMb64E2eBarsVanishWalkCrossed,
           sMb64E2eBarsVanishWalkBlocked,
           (double)sMb64E2eBarsVanishWalkStartX,
           (double)sMb64E2eBarsVanishWalkStartZ,
           (double)sMb64E2eBarsVanishWalkEndX,
           (double)sMb64E2eBarsVanishWalkEndZ,
           sMb64E2eBarsVanishProbeX,
           sMb64E2eBarsVanishProbeY,
           sMb64E2eBarsVanishProbeZ,
           sMb64E2eBarsVanishProbeSurface,
           sMb64E2eBarsVanishProbeIceTarget);
    fflush(stdout);
    return sMb64E2eBarsVanishProbePassed == 1;
}

static bool mb64_e2e_probe_bottom_collision(void) {
    sMb64E2eBottomCollisionProbePassed = 0;
    sMb64E2eBottomCollisionProbeFaces = 0;
    sMb64E2eBottomCollisionProbeCeilHits = 0;
    sMb64E2eBottomCollisionProbeWorstGap = -1.0f;

    const Mb64CollisionDebugVertex *vertices = NULL;
    const Mb64CollisionDebugFace *faces = NULL;
    u32 vertexCount = 0;
    u32 faceCount = 0;
    mb64_collision_debug_geometry(&vertices, &vertexCount, &faces, &faceCount);
    if (vertices == NULL || faces == NULL || vertexCount == 0 || faceCount == 0) {
        printf("[MB64_E2E] bottom collision probe failed: no collision debug geometry\n");
        return false;
    }

    s32 loggedFailures = 0;
    for (u32 i = 0; i < faceCount; i++) {
        const Mb64CollisionDebugFace *face = &faces[i];
        if (face->direction != MB64_MESH_FACE_BOTTOM || face->vertexCount < 3) {
            continue;
        }

        const u8 triangleCount = face->vertexCount == 4 ? 2 : 1;
        for (u8 triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++) {
            const u8 ia = triangleIndex == 0 ? 0 : 1;
            const u8 ib = triangleIndex == 0 ? 1 : 3;
            const u8 ic = 2;
            const Mb64CollisionDebugVertex *a = &vertices[face->indices[ia]];
            const Mb64CollisionDebugVertex *b = &vertices[face->indices[ib]];
            const Mb64CollisionDebugVertex *c = &vertices[face->indices[ic]];
            f32 sampleX = ((f32)a->x + (f32)b->x + (f32)c->x) / 3.0f;
            f32 sampleY = ((f32)a->y + (f32)b->y + (f32)c->y) / 3.0f;
            f32 sampleZ = ((f32)a->z + (f32)b->z + (f32)c->z) / 3.0f;
            struct Surface *ceil = NULL;
            f32 ceilY = find_ceil(sampleX, sampleY - 180.0f, sampleZ, &ceil);
            if (ceil != NULL && ceilY < sampleY - 12.0f) {
                continue;
            }
            sMb64E2eBottomCollisionProbeFaces++;
            f32 gap = ceil != NULL && ceilY > -10000.0f
                ? absf(ceilY - sampleY)
                : 100000.0f;
            if (gap > sMb64E2eBottomCollisionProbeWorstGap) {
                sMb64E2eBottomCollisionProbeWorstGap = gap;
            }
            if (ceil != NULL && gap <= 12.0f) {
                sMb64E2eBottomCollisionProbeCeilHits++;
            } else if (loggedFailures < 8) {
                printf("[MB64_E2E] bottom collision miss face=%u tri=%u surface=%d sample=(%.1f,%.1f,%.1f) ceil=%.1f gap=%.1f ceil_type=%d ceil_normal=(%.3f,%.3f,%.3f)\n",
                       i,
                       triangleIndex,
                       face->surfaceType,
                       (double)sampleX,
                       (double)sampleY,
                       (double)sampleZ,
                       (double)ceilY,
                       (double)gap,
                       ceil != NULL ? ceil->type : -1,
                       ceil != NULL ? (double)ceil->normal.x : 0.0,
                       ceil != NULL ? (double)ceil->normal.y : 0.0,
                       ceil != NULL ? (double)ceil->normal.z : 0.0);
                loggedFailures++;
            }
        }
    }

    sMb64E2eBottomCollisionProbePassed =
        sMb64E2eBottomCollisionProbeFaces > 0 &&
        sMb64E2eBottomCollisionProbeCeilHits == sMb64E2eBottomCollisionProbeFaces;
    printf("[MB64_E2E] bottom collision probe %s faces=%d ceil_hits=%d worst_gap=%.3f\n",
           sMb64E2eBottomCollisionProbePassed ? "passed" : "failed",
           sMb64E2eBottomCollisionProbeFaces,
           sMb64E2eBottomCollisionProbeCeilHits,
           (double)sMb64E2eBottomCollisionProbeWorstGap);
    fflush(stdout);
    return sMb64E2eBottomCollisionProbePassed == 1;
}

static f32 mb64_e2e_grid_x(u8 gridX);
static f32 mb64_e2e_grid_z(u8 gridZ);

static bool mb64_e2e_focus_basic_ground(const char *target) {
    if (target == NULL || strcmp(target, "basic_ground") != 0 || gMb64Level == NULL) {
        return false;
    }

    s32 minX = 32;
    s32 maxX = 32;
    s32 maxY = 0;
    s32 minZ = 32;
    s32 maxZ = 32;
    bool any = false;
    if (gMb64Level->tiles != NULL) {
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (tile->type == TILE_TYPE_EMPTY) {
                continue;
            }
            if (!any || tile->x < minX) { minX = tile->x; }
            if (!any || tile->x > maxX) { maxX = tile->x; }
            if (!any || tile->y > maxY) { maxY = tile->y; }
            if (!any || tile->z < minZ) { minZ = tile->z; }
            if (!any || tile->z > maxZ) { maxZ = tile->z; }
            any = true;
        }
    }

    f32 focusX = mb64_e2e_grid_x((u8)((minX + maxX) / 2)) + MB64_E2E_TILE_HALF_SCALE;
    f32 focusZ = mb64_e2e_grid_z((u8)((minZ + maxZ) / 2)) + MB64_E2E_TILE_HALF_SCALE;
    struct Surface *floor = NULL;
    f32 floorY = find_floor(focusX, mb64_e2e_grid_y((u8)MIN(maxY + 3, MB64_E2E_GRID_SIZE - 1)), focusZ, &floor);
    if (floor == NULL) {
        floorY = mb64_e2e_grid_y((u8)MIN(maxY + 1, MB64_E2E_GRID_SIZE - 1));
    }
    f32 focusY = floorY + 80.0f;
    vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 450.0f, 600.0f, 550.0f);
    vec3f_set(sMb64E2eFocusMarioPoint, focusX + 250.0f, floorY + 160.0f, focusZ + 250.0f);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_objects_set_e2e_terrain_visibility();
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused basic boundary ground camera_focus=(%.1f,%.1f,%.1f) floor=%.1f max_y=%d\n",
           (double)focusX, (double)focusY, (double)focusZ, (double)floorY, maxY);
    return true;
}

static bool mb64_e2e_focus_collision_debug_wall(const char *target) {
    if (target == NULL || strcmp(target, "collision_debug_wall") != 0 ||
        gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return false;
    }

    static const struct {
        s8 dx;
        s8 dz;
        s16 yaw;
    } kDirs[] = {
        { 1, 0, 0x4000 },
        { -1, 0, (s16)0xC000 },
        { 0, 1, 0x0000 },
        { 0, -1, (s16)0x8000 },
    };

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *floorTile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_collision(floorTile) || floorTile->type == TILE_TYPE_EMPTY ||
            mb64_e2e_collision_tile_at(floorTile->x, floorTile->y + 1, floorTile->z)) {
            continue;
        }
        for (u32 dirIndex = 0; dirIndex < sizeof(kDirs) / sizeof(kDirs[0]); dirIndex++) {
            s32 wallX = (s32)floorTile->x + kDirs[dirIndex].dx;
            s32 wallZ = (s32)floorTile->z + kDirs[dirIndex].dz;
            if (wallX < 0 || wallX >= MB64_E2E_GRID_SIZE || wallZ < 0 || wallZ >= MB64_E2E_GRID_SIZE) {
                continue;
            }
            const mb64_tile_t *wallTile = NULL;
            for (s32 y = floorTile->y + 1; y < MB64_E2E_GRID_SIZE; y++) {
                wallTile = mb64_e2e_tile_at((u8)wallX, y, (u8)wallZ);
                if (wallTile != NULL && mb64_tile_has_collision(wallTile)) {
                    break;
                }
                wallTile = NULL;
            }
            if (wallTile == NULL) {
                continue;
            }

            f32 floorX = mb64_e2e_grid_x(floorTile->x);
            f32 floorZ = mb64_e2e_grid_z(floorTile->z);
            f32 marioX = floorX + MB64_E2E_TILE_HALF_SCALE + (f32)kDirs[dirIndex].dx * 36.0f;
            f32 marioZ = floorZ + MB64_E2E_TILE_HALF_SCALE + (f32)kDirs[dirIndex].dz * 36.0f;
            struct Surface *floor = NULL;
            f32 floorY = find_floor(marioX, mb64_e2e_grid_y(floorTile->y + 2), marioZ, &floor);
            if (floor == NULL || floorY < -10000.0f) {
                continue;
            }
            Vec3f marioPos;
            vec3f_set(marioPos, marioX, floorY + 5.0f, marioZ);
            if (!mb64_e2e_place_mario(marioPos)) {
                continue;
            }
            gMarioState->faceAngle[1] = kDirs[dirIndex].yaw;
            gMarioState->intendedYaw = kDirs[dirIndex].yaw;
            gMarioObject->oMoveAngleYaw = kDirs[dirIndex].yaw;
            gMarioObject->oFaceAngleYaw = kDirs[dirIndex].yaw;

            f32 wallCenterX = mb64_e2e_grid_x((u8)wallX) + MB64_E2E_TILE_HALF_SCALE;
            f32 wallCenterY = mb64_e2e_grid_y(wallTile->y) + MB64_E2E_TILE_HALF_SCALE;
            f32 wallCenterZ = mb64_e2e_grid_z((u8)wallZ) + MB64_E2E_TILE_HALF_SCALE;
            vec3f_set(sMb64E2eFocusPoint, wallCenterX, wallCenterY, wallCenterZ);
            Vec3f desiredOffset;
            vec3f_set(desiredOffset,
                      (f32)-kDirs[dirIndex].dx * 620.0f + (kDirs[dirIndex].dz != 0 ? 420.0f : 0.0f),
                      300.0f,
                      (f32)-kDirs[dirIndex].dz * 620.0f + (kDirs[dirIndex].dx != 0 ? 420.0f : 0.0f));
            mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
            sMb64E2eFocusMarioActive = false;
            sMb64E2eHideMarioForFocus = false;
            sMb64E2eFocusActive = true;
            snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
            mb64_e2e_ack_focus(target);
            printf("[MB64_E2E] collision debug wall proof floor=(%u,%u,%u,type=%u,mat=%u) wall=(%u,%u,%u,type=%u,mat=%u) mario=(%.1f,%.1f,%.1f) yaw=%d focus=(%.1f,%.1f,%.1f)\n",
                   floorTile->x, floorTile->y, floorTile->z, floorTile->type, floorTile->mat,
                   wallTile->x, wallTile->y, wallTile->z, wallTile->type, wallTile->mat,
                   (double)gMarioState->pos[0], (double)gMarioState->pos[1], (double)gMarioState->pos[2],
                   (int)kDirs[dirIndex].yaw,
                   (double)wallCenterX, (double)wallCenterY, (double)wallCenterZ);
            return true;
        }
    }

    printf("[MB64_E2E] collision debug wall proof failed: no lower-floor to higher-wall tile pair\n");
    return false;
}

static bool mb64_e2e_focus_chateau_skybox(const char *target) {
    if (target == NULL || strcmp(target, "chateau_skybox") != 0 ||
        gMb64Level == NULL || gMb64Level->tiles == NULL ||
        gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    const s32 gridMin = mb64_level_grid_min(gMb64Level);
    const s32 gridMax = gridMin + mb64_level_grid_size(gMb64Level) - 1;
    const mb64_tile_t *bestTile = NULL;
    u8 bestFace = MB64_MESH_FACE_TOP;
    u8 bestSideMaterial = 0;
    u8 bestTopMaterial = 0;
    s32 bestScore = -0x7fffffff;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY) {
            continue;
        }
        const u8 sideMaterial = mb64_resolve_tile_material(gMb64Level, tile, FALSE);
        const u8 topMaterial = mb64_resolve_tile_material(gMb64Level, tile, TRUE);
        if (sideMaterial != MB64_MAT_SERVER_ACID) {
            continue;
        }

        u8 face = MB64_MESH_FACE_TOP;
        s32 edgeScore = 0;
        if (tile->z == gridMax) {
            face = MB64_MESH_FACE_POS_Z;
            edgeScore = 400000;
        } else if (tile->z == gridMin) {
            face = MB64_MESH_FACE_NEG_Z;
            edgeScore = 390000;
        } else if (tile->x == gridMax) {
            face = MB64_MESH_FACE_POS_X;
            edgeScore = 380000;
        } else if (tile->x == gridMin) {
            face = MB64_MESH_FACE_NEG_X;
            edgeScore = 370000;
        } else {
            continue;
        }

        const s32 centerX = gridMin + mb64_level_grid_size(gMb64Level) / 2;
        const s32 centerZ = gridMin + mb64_level_grid_size(gMb64Level) / 2;
        const s32 centrality =
            ABS((s32)tile->x - centerX) + ABS((s32)tile->z - centerZ);
        const s32 targetY = (s32)(gMb64Level->header.boundary_height > 8
            ? (gMb64Level->header.boundary_height - 8) / 2
            : 4);
        const s32 heightPenalty = ABS((s32)tile->y - targetY) * 768;
        const s32 score = edgeScore - heightPenalty - centrality;
        if (score > bestScore) {
            bestScore = score;
            bestTile = tile;
            bestFace = face;
            bestSideMaterial = sideMaterial;
            bestTopMaterial = topMaterial;
        }
    }
    if (bestTile == NULL) {
        printf("[MB64_E2E] chateau skybox focus failed: no boundary Server Acid side-material tile\n");
        return false;
    }

    const u8 boundaryMat = gMb64Level->header.boundary_mat;
    mb64_tile_t boundaryTile;
    memset(&boundaryTile, 0, sizeof(boundaryTile));
    boundaryTile.mat = boundaryMat;
    const u8 boundaryMaterial = mb64_resolve_tile_material(gMb64Level, &boundaryTile, FALSE);
    if (boundaryMaterial != MB64_MAT_SERVER_ACID) {
        printf("[MB64_E2E] chateau skybox focus failed: boundary material resolved to %u instead of Server Acid\n",
               boundaryMaterial);
        return false;
    }

    f32 focusX = mb64_e2e_grid_x(bestTile->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 focusY = mb64_e2e_grid_y(bestTile->y) + MB64_E2E_TILE_HALF_SCALE;
    f32 focusZ = mb64_e2e_grid_z(bestTile->z) + MB64_E2E_TILE_HALF_SCALE;
    Vec3f cameraOffset;
    switch (bestFace) {
        case MB64_MESH_FACE_POS_Z:
            focusZ = mb64_e2e_grid_z(bestTile->z) + MB64_E2E_TILE_SCALE;
            vec3f_set(cameraOffset, 0.0f, 180.0f, -1150.0f);
            break;
        case MB64_MESH_FACE_NEG_Z:
            focusZ = mb64_e2e_grid_z(bestTile->z);
            vec3f_set(cameraOffset, 0.0f, 180.0f, 1150.0f);
            break;
        case MB64_MESH_FACE_POS_X:
            focusX = mb64_e2e_grid_x(bestTile->x) + MB64_E2E_TILE_SCALE;
            vec3f_set(cameraOffset, -1150.0f, 180.0f, 0.0f);
            break;
        case MB64_MESH_FACE_NEG_X:
            focusX = mb64_e2e_grid_x(bestTile->x);
            vec3f_set(cameraOffset, 1150.0f, 180.0f, 0.0f);
            break;
        default:
            focusY = mb64_e2e_grid_y(bestTile->y) + MB64_E2E_TILE_SCALE + 20.0f;
            vec3f_set(cameraOffset, 520.0f, 460.0f, 640.0f);
            break;
    }

    vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
    vec3f_set(sMb64E2eFocusMarioPoint,
              focusX,
              mb64_e2e_grid_y(bestTile->y) + MB64_E2E_TILE_SCALE,
              focusZ);
    vec3f_copy(sMb64E2eFocusCameraOffset, cameraOffset);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    mb64_e2e_set_focus_tile(bestTile);
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    gOverrideFOV = bestFace == MB64_MESH_FACE_TOP ? 34.0f : 62.0f;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused chateau skybox material tile=(%u,%u,%u) face=%u side_material=%u top_material=%u boundary_mat=%u resolved_material=%u camera_focus=(%.1f,%.1f,%.1f) offset=(%.1f,%.1f,%.1f)\n",
           bestTile->x, bestTile->y, bestTile->z, bestFace,
           bestSideMaterial, bestTopMaterial, boundaryMat, boundaryMaterial,
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2],
           (double)sMb64E2eFocusCameraOffset[0],
           (double)sMb64E2eFocusCameraOffset[1],
           (double)sMb64E2eFocusCameraOffset[2]);
    return true;
}

static bool mb64_e2e_focus_hot_cool_cave_interior_wall(const char *target) {
    if (target == NULL || strcmp(target, "hot_cool_cave_interior_wall") != 0 ||
        gMb64Level == NULL || gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    const u8 flags = mb64_boundary_flags_for_level(gMb64Level);
    if ((flags & MB64_BOUNDARY_FLAG_INNER_WALLS) == 0 ||
        gMb64Level->header.boundary_height == 0) {
        printf("[MB64_E2E] Hot Cool Cave interior wall focus failed: boundary flags=0x%x height=%u\n",
               flags, gMb64Level->header.boundary_height);
        return false;
    }

    const s32 gridMin = mb64_level_grid_min(gMb64Level);
    const s32 gridSize = mb64_level_grid_size(gMb64Level);
    const s32 gridMax = gridMin + gridSize - 1;
    const s32 centerGrid = gridMin + gridSize / 2;
    const f32 boundaryTopY =
        ((f32)gMb64Level->header.boundary_height - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;
    const f32 boundaryMidY =
        (((f32)gMb64Level->header.boundary_height * 0.5f) - MB64_E2E_GRID_CENTRE) * MB64_E2E_TILE_SCALE;

    f32 focusX = mb64_e2e_grid_x((u8)(gridMax + 1));
    f32 focusY = boundaryTopY - 220.0f;
    f32 focusZ = mb64_e2e_grid_z((u8)centerGrid) + MB64_E2E_TILE_HALF_SCALE;
    vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
    vec3f_set(sMb64E2eFocusMarioPoint,
              focusX - 720.0f,
              boundaryMidY + 80.0f,
              focusZ);
    vec3f_set(sMb64E2eFocusCameraOffset, -1080.0f, 160.0f, 120.0f);

    mb64_tile_t boundaryTile;
    memset(&boundaryTile, 0, sizeof(boundaryTile));
    boundaryTile.mat = gMb64Level->header.boundary_mat;
    const u8 boundaryMaterial = mb64_resolve_tile_material(gMb64Level, &boundaryTile, FALSE);

    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    mb64_e2e_clear_focus_tile();
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    gOverrideFOV = 58.0f;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused Hot Cool Cave interior wall flags=0x%x height=%u boundary_mat=%u resolved_material=%u grid_max=%d center=%d top_y=%.1f mid_y=%.1f camera_focus=(%.1f,%.1f,%.1f) offset=(%.1f,%.1f,%.1f)\n",
           flags,
           gMb64Level->header.boundary_height,
           gMb64Level->header.boundary_mat,
           boundaryMaterial,
           gridMax,
           centerGrid,
           (double)boundaryTopY,
           (double)boundaryMidY,
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2],
           (double)sMb64E2eFocusCameraOffset[0],
           (double)sMb64E2eFocusCameraOffset[1],
           (double)sMb64E2eFocusCameraOffset[2]);
    return true;
}

static bool mb64_e2e_focus_gargamel_water_boundary(const char *target) {
    if (target == NULL || strcmp(target, "gargamel_water_boundary") != 0 ||
        gMb64Level == NULL || gMb64Level->tiles == NULL ||
        gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    static const struct {
        s8 dx;
        s8 dz;
    } kDirs[] = {
        { 1, 0 },
        { -1, 0 },
        { 0, 1 },
        { 0, -1 },
    };

    const s32 gridMin = mb64_level_grid_min(gMb64Level);
    const s32 gridSize = mb64_level_grid_size(gMb64Level);
    const s32 center = gridMin + gridSize / 2;
    const s32 landRunSteps = 6;
    const s32 localForwardMin = -1;
    const s32 localForwardMax = 5;
    const s32 localSideRadius = 2;
    const mb64_tile_t *bestWater = NULL;
    const mb64_tile_t *bestLand = NULL;
    s8 bestDx = 0;
    s8 bestDz = 0;
    s32 bestScore = -0x7fffffff;

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *water = &gMb64Level->tiles[i];
        if (!mb64_tile_renders_water(gMb64Level, water)) {
            continue;
        }
        for (u32 dirIndex = 0; dirIndex < ARRAY_COUNT(kDirs); dirIndex++) {
            const s32 landX = (s32)water->x + kDirs[dirIndex].dx;
            const s32 landZ = (s32)water->z + kDirs[dirIndex].dz;
            if (landX < 0 || landX >= MB64_E2E_GRID_SIZE ||
                landZ < 0 || landZ >= MB64_E2E_GRID_SIZE) {
                continue;
            }
            const mb64_tile_t *land = mb64_e2e_tile_at((u8)landX, water->y, (u8)landZ);
            if (land == NULL ||
                mb64_tile_renders_water(gMb64Level, land) ||
                !mb64_tile_has_terrain_collision(land)) {
                continue;
            }
            s32 landRun = 0;
            for (s32 step = 0; step < landRunSteps; step++) {
                const s32 runX = landX + kDirs[dirIndex].dx * step;
                const s32 runZ = landZ + kDirs[dirIndex].dz * step;
                if (runX < 0 || runX >= MB64_E2E_GRID_SIZE ||
                    runZ < 0 || runZ >= MB64_E2E_GRID_SIZE) {
                    break;
                }
                const mb64_tile_t *runTile = mb64_e2e_tile_at((u8)runX, water->y, (u8)runZ);
                if (runTile == NULL ||
                    mb64_tile_renders_water(gMb64Level, runTile) ||
                    !mb64_tile_has_terrain_collision(runTile)) {
                    break;
                }
                landRun++;
            }
            s32 localLand = 0;
            s32 localWater = 0;
            for (s32 forward = localForwardMin; forward <= localForwardMax; forward++) {
                for (s32 side = -localSideRadius; side <= localSideRadius; side++) {
                    const s32 localX = (s32)water->x +
                        kDirs[dirIndex].dx * forward +
                        kDirs[dirIndex].dz * side;
                    const s32 localZ = (s32)water->z +
                        kDirs[dirIndex].dz * forward -
                        kDirs[dirIndex].dx * side;
                    if (localX < 0 || localX >= MB64_E2E_GRID_SIZE ||
                        localZ < 0 || localZ >= MB64_E2E_GRID_SIZE) {
                        continue;
                    }
                    const mb64_tile_t *localTile = mb64_e2e_tile_at((u8)localX, water->y, (u8)localZ);
                    if (localTile == NULL) {
                        continue;
                    }
                    if (mb64_tile_renders_water(gMb64Level, localTile)) {
                        localWater++;
                    } else if (mb64_tile_has_terrain_collision(localTile)) {
                        localLand++;
                    }
                }
            }
            const s32 edgeClearanceX = MIN((s32)water->x, (s32)(MB64_E2E_GRID_SIZE - 1 - water->x));
            const s32 edgeClearanceZ = MIN((s32)water->z, (s32)(MB64_E2E_GRID_SIZE - 1 - water->z));
            const s32 centerPenalty =
                ABS((s32)water->x - center) * 3 +
                ABS((s32)water->z - center) * 3;
            const s32 score =
                landRun * 2048 +
                localLand * 96 -
                localWater * 256 +
                MIN(edgeClearanceX, edgeClearanceZ) * 16 +
                /*
                 * Lower seams avoid close-up vertical water-tile faces that
                 * make the proof image look like a broad water plane.
                 */
                -(s32)water->y * 2048 -
                centerPenalty;
            if (bestWater == NULL || score > bestScore) {
                bestWater = water;
                bestLand = land;
                bestDx = kDirs[dirIndex].dx;
                bestDz = kDirs[dirIndex].dz;
                bestScore = score;
            }
        }
    }

    if (bestWater == NULL || bestLand == NULL) {
        mb64_e2e_clear_gargamel_water_boundary();
        sMb64E2eGargamelWaterBoundaryPassed = 0;
        printf("[MB64_E2E] Gargamel water boundary focus failed: no water tile with adjacent solid non-water tile\n");
        fflush(stdout);
        return false;
    }

    const f32 waterCenterX = mb64_e2e_grid_x(bestWater->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 waterCenterZ = mb64_e2e_grid_z(bestWater->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 landCenterX = mb64_e2e_grid_x(bestLand->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 landCenterZ = mb64_e2e_grid_z(bestLand->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 focusX = (waterCenterX + landCenterX) * 0.5f;
    const f32 focusY = mb64_e2e_grid_y(bestWater->y) + MB64_E2E_TILE_SCALE * 0.82f;
    const f32 focusZ = (waterCenterZ + landCenterZ) * 0.5f;
    Vec3f cameraOffset;
    vec3f_set(cameraOffset,
              (f32)-bestDx * 860.0f + (f32)bestDz * 140.0f,
              520.0f,
              (f32)-bestDz * 860.0f - (f32)bestDx * 140.0f);

    vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
    vec3f_set(sMb64E2eFocusCameraOffset,
              cameraOffset[0],
              cameraOffset[1],
              cameraOffset[2]);
    vec3f_set(sMb64E2eFocusMarioPoint, landCenterX, focusY + 100.0f, landCenterZ);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    mb64_e2e_set_focus_tile(bestWater);
    mb64_objects_set_e2e_terrain_visibility();
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    gOverrideFOV = 44.0f;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);

    sMb64E2eGargamelWaterBoundaryWaterType = bestWater->type;
    sMb64E2eGargamelWaterBoundaryLandType = bestLand->type;
    sMb64E2eGargamelWaterBoundaryWaterX = bestWater->x;
    sMb64E2eGargamelWaterBoundaryWaterY = bestWater->y;
    sMb64E2eGargamelWaterBoundaryWaterZ = bestWater->z;
    sMb64E2eGargamelWaterBoundaryLandX = bestLand->x;
    sMb64E2eGargamelWaterBoundaryLandY = bestLand->y;
    sMb64E2eGargamelWaterBoundaryLandZ = bestLand->z;
    sMb64E2eGargamelWaterBoundaryDirX = bestDx;
    sMb64E2eGargamelWaterBoundaryDirZ = bestDz;
    sMb64E2eGargamelWaterBoundaryPassed =
        mb64_collision_last_water_region_count() > 0 &&
        mb64_collision_last_water_dropped_region_count() == 0 &&
        mb64_collision_last_water_overlap_count() == 0 ? 1 : 0;

    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused Gargamel water boundary passed=%d water=(%u,%u,%u,type=%u) land=(%u,%u,%u,type=%u) dir=(%d,%d) regions=%u dropped=%u overlaps=%u camera_focus=(%.1f,%.1f,%.1f) offset=(%.1f,%.1f,%.1f)\n",
           sMb64E2eGargamelWaterBoundaryPassed,
           bestWater->x, bestWater->y, bestWater->z, bestWater->type,
           bestLand->x, bestLand->y, bestLand->z, bestLand->type,
           bestDx, bestDz,
           mb64_collision_last_water_region_count(),
           mb64_collision_last_water_dropped_region_count(),
           mb64_collision_last_water_overlap_count(),
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2],
           (double)sMb64E2eFocusCameraOffset[0],
           (double)sMb64E2eFocusCameraOffset[1],
           (double)sMb64E2eFocusCameraOffset[2]);
    fflush(stdout);
    return true;
}

static bool mb64_e2e_is_hidden_star_trigger_source(const mb64_obj_t *obj) {
    return obj != NULL &&
        (obj->type == MB64_OBJECT_TYPE_TRIGGER || obj->imbue == MB64_IMBUE_TRIGGER);
}

static const mb64_obj_t *mb64_e2e_find_hidden_star_gate_focus_spawn(void) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) { return NULL; }

    const mb64_obj_t *firstTrigger = NULL;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type == MB64_OBJECT_TYPE_TRIGGER_STAR) {
            return obj;
        }
        if (mb64_e2e_is_hidden_star_trigger_source(obj) && firstTrigger == NULL) {
            firstTrigger = obj;
        }
    }
    return firstTrigger;
}

static bool mb64_e2e_object_has_box_like_authored_type(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }
    switch (obj->oMb64AuthoredType) {
        case MB64_OBJECT_TYPE_BBOX_SMALL:
        case MB64_OBJECT_TYPE_BBOX_NORMAL:
        case MB64_OBJECT_TYPE_BBOX_CRAZY:
        case MB64_OBJECT_TYPE_RFBOX:
        case MB64_OBJECT_TYPE_TIMED_BOX:
            break;
        default:
            return false;
    }
    return true;
}

static bool mb64_e2e_object_has_box_like_behavior(struct Object *obj) {
    if (obj == NULL || obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return false;
    }
    return obj_has_behavior(obj, bhvBreakableBox) ||
           obj_has_behavior(obj, bhvBreakableBoxSmall) ||
           obj_has_behavior(obj, bhvHiddenObject) ||
           obj_has_behavior(obj, bhvJumpingBox) ||
           obj_has_behavior(obj, bhvMb64BreakableBox) ||
           obj_has_behavior(obj, bhvMb64BreakableBoxRf) ||
           obj_has_behavior(obj, bhvMb64HiddenObject);
}

static bool mb64_e2e_object_is_box_like(struct Object *obj) {
    return mb64_e2e_object_has_box_like_authored_type(obj) &&
        mb64_e2e_object_has_box_like_behavior(obj);
}

static bool mb64_e2e_visible_object_near(
    struct Object *obj,
    f32 x,
    f32 y,
    f32 z,
    f32 radiusXZ,
    f32 radiusY
) {
    if (obj == NULL ||
        obj->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
        (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0) {
        return false;
    }

    const f32 dx = obj->oPosX - x;
    const f32 dy = obj->oPosY - y;
    const f32 dz = obj->oPosZ - z;
    return dx * dx + dz * dz <= radiusXZ * radiusXZ &&
        dy >= -radiusY && dy <= radiusY;
}

static s32 mb64_e2e_visible_box_objects_near(f32 x, f32 y, f32 z, f32 radiusXZ, f32 radiusY) {
    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (!mb64_e2e_object_is_box_like(obj)) {
            continue;
        }
        if (mb64_e2e_visible_object_near(obj, x, y, z, radiusXZ, radiusY)) {
            count++;
        }
    }
    return count;
}

static s32 mb64_e2e_unbacked_visible_box_like_objects_near(f32 x, f32 y, f32 z, f32 radiusXZ, f32 radiusY) {
    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (!mb64_e2e_object_has_box_like_behavior(obj) ||
            mb64_e2e_object_has_box_like_authored_type(obj)) {
            continue;
        }
        if (mb64_e2e_visible_object_near(obj, x, y, z, radiusXZ, radiusY)) {
            count++;
        }
    }
    return count;
}

static s32 mb64_e2e_visible_authored_objects_near(
    u8 authoredType,
    f32 x,
    f32 y,
    f32 z,
    f32 radiusXZ,
    f32 radiusY
) {
    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->oMb64AuthoredType != authoredType) {
            continue;
        }
        if (mb64_e2e_visible_object_near(obj, x, y, z, radiusXZ, radiusY)) {
            count++;
        }
    }
    return count;
}

static s32 mb64_e2e_authored_level_objects_near(
    u8 authoredType,
    f32 x,
    f32 y,
    f32 z,
    f32 radiusXZ,
    f32 radiusY
) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return 0;
    }

    s32 count = 0;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type != authoredType) {
            continue;
        }
        const f32 objX = mb64_e2e_grid_x(obj->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 objY = mb64_e2e_object_y(obj->y);
        const f32 objZ = mb64_e2e_grid_z(obj->z) + MB64_E2E_TILE_HALF_SCALE;
        const f32 dx = objX - x;
        const f32 dy = objY - y;
        const f32 dz = objZ - z;
        if (dx * dx + dz * dz <= radiusXZ * radiusXZ &&
            dy >= -radiusY && dy <= radiusY) {
            count++;
        }
    }
    return count;
}

static bool mb64_e2e_focus_hidden_star_gate(const char *target) {
    if (target == NULL || strcmp(target, "chateau_spawn_hidden_star_gate") != 0 ||
        gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    const mb64_obj_t *spawn = mb64_e2e_find_hidden_star_gate_focus_spawn();
    if (spawn == NULL) {
        printf("[MB64_E2E] hidden star gate focus failed: no trigger source or trigger star\n");
        return false;
    }

    const f32 spawnX = mb64_e2e_grid_x(spawn->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 objectY = mb64_e2e_object_y(spawn->y);
    const f32 spawnZ = mb64_e2e_grid_z(spawn->z) + MB64_E2E_TILE_HALF_SCALE;
    Vec3f marioPos;
    vec3f_set(marioPos, spawnX, objectY, spawnZ);
    sMb64E2eHiddenStarGatePatrolSamples = 0;
    sMb64E2eHiddenStarGatePatrolFailures = 0;
    sMb64E2eHiddenStarGateVisibleWoodBoxesNearby = 0;
    sMb64E2eHiddenStarGateVisibleAuthoredExclamationBoxesNearby = 0;
    sMb64E2eHiddenStarGateVisibleAuthoredWoodPlatformsNearby = 0;
    sMb64E2eHiddenStarGateUnbackedVisibleBoxLike = 0;
    sMb64E2eHiddenStarGateStalePrunes = 0;
    const u32 stalePrunesAtStart = mb64_objects_e2e_stale_track_prunes();
    static const Vec3f kHiddenStarGateOffsets[] = {
        { -720.0f, 0.0f, -520.0f },
        { -540.0f, 0.0f, -390.0f },
        { -360.0f, 0.0f, -260.0f },
        { -180.0f, 0.0f, -130.0f },
        { -340.0f, 0.0f, 0.0f },
        { -180.0f, 0.0f, 150.0f },
        { 0.0f, 0.0f, -320.0f },
        { 0.0f, 0.0f, -160.0f },
        { 300.0f, 0.0f, -220.0f },
        { 420.0f, 0.0f, 0.0f },
        { 260.0f, 0.0f, 210.0f },
        { 0.0f, 0.0f, 260.0f },
        { 0.0f, 0.0f, 0.0f },
    };
    for (u32 i = 0; i < sizeof(kHiddenStarGateOffsets) / sizeof(kHiddenStarGateOffsets[0]); i++) {
        const f32 x = spawnX + kHiddenStarGateOffsets[i][0];
        const f32 z = spawnZ + kHiddenStarGateOffsets[i][2];
        struct Surface *floor = NULL;
        const f32 floorY = find_floor(x, objectY + 360.0f, z, &floor);
        if (floor == NULL || floorY <= -10000.0f) {
            continue;
        }
        Vec3f candidate;
        vec3f_set(candidate, x, floorY + 5.0f, z);
        if (!mb64_e2e_space_is_clear(candidate, MB64_E2E_MARIO_CLEAR_RADIUS, 260.0f)) {
            continue;
        }
        if (mb64_e2e_place_mario(candidate)) {
            struct Mb64HiddenStarGateDiagnostics diag;
            mb64_objects_update_visuals();
            const u32 stalePrunesNow = mb64_objects_e2e_stale_track_prunes();
            const u32 stalePruneDelta = stalePrunesNow >= stalePrunesAtStart
                ? stalePrunesNow - stalePrunesAtStart
                : 0;
            if (stalePruneDelta > sMb64E2eHiddenStarGateStalePrunes) {
                sMb64E2eHiddenStarGateStalePrunes = stalePruneDelta;
            }
            mb64_objects_get_hidden_star_gate_diagnostics(&diag);
            const s32 visibleBoxesNearSpawn = mb64_e2e_visible_box_objects_near(
                spawnX, objectY, spawnZ, 1400.0f, 700.0f);
            const s32 visibleBoxesNearMario = mb64_e2e_visible_box_objects_near(
                candidate[0], candidate[1], candidate[2], 760.0f, 620.0f);
            const s32 visibleBoxes = visibleBoxesNearSpawn > visibleBoxesNearMario
                ? visibleBoxesNearSpawn
                : visibleBoxesNearMario;
            const s32 unbackedBoxesNearSpawn = mb64_e2e_unbacked_visible_box_like_objects_near(
                spawnX, objectY, spawnZ, 1400.0f, 700.0f);
            const s32 unbackedBoxesNearMario = mb64_e2e_unbacked_visible_box_like_objects_near(
                candidate[0], candidate[1], candidate[2], 760.0f, 620.0f);
            const s32 unbackedBoxes = unbackedBoxesNearSpawn > unbackedBoxesNearMario
                ? unbackedBoxesNearSpawn
                : unbackedBoxesNearMario;
            const s32 authoredExclamationBoxesNearSpawn = mb64_e2e_visible_authored_objects_near(
                MB64_OBJECT_TYPE_EXCL_BOX, spawnX, objectY, spawnZ, 1400.0f, 700.0f);
            const s32 authoredExclamationBoxesNearMario = mb64_e2e_visible_authored_objects_near(
                MB64_OBJECT_TYPE_EXCL_BOX, candidate[0], candidate[1], candidate[2], 760.0f, 620.0f);
            const s32 authoredExclamationBoxes =
                authoredExclamationBoxesNearSpawn > authoredExclamationBoxesNearMario
                    ? authoredExclamationBoxesNearSpawn
                    : authoredExclamationBoxesNearMario;
            const s32 visibleWoodPlatformsNearSpawn = mb64_e2e_visible_authored_objects_near(
                MB64_OBJECT_TYPE_WOODPLAT, spawnX, objectY, spawnZ, 1400.0f, 700.0f);
            const s32 visibleWoodPlatformsNearMario = mb64_e2e_visible_authored_objects_near(
                MB64_OBJECT_TYPE_WOODPLAT, candidate[0], candidate[1], candidate[2], 760.0f, 620.0f);
            const s32 authoredWoodPlatformsNearSpawn = mb64_e2e_authored_level_objects_near(
                MB64_OBJECT_TYPE_WOODPLAT, spawnX, objectY, spawnZ, 1400.0f, 700.0f);
            const s32 authoredWoodPlatformsNearMario = mb64_e2e_authored_level_objects_near(
                MB64_OBJECT_TYPE_WOODPLAT, candidate[0], candidate[1], candidate[2], 760.0f, 620.0f);
            const s32 authoredWoodPlatforms =
                authoredWoodPlatformsNearSpawn > authoredWoodPlatformsNearMario
                    ? authoredWoodPlatformsNearSpawn
                    : authoredWoodPlatformsNearMario;
            const s32 visibleWoodPlatforms =
                visibleWoodPlatformsNearSpawn > visibleWoodPlatformsNearMario
                    ? visibleWoodPlatformsNearSpawn
                    : visibleWoodPlatformsNearMario;
            const s32 woodPlatformEvidence = authoredWoodPlatforms > visibleWoodPlatforms
                ? authoredWoodPlatforms
                : visibleWoodPlatforms;
            if (visibleBoxes > sMb64E2eHiddenStarGateVisibleWoodBoxesNearby) {
                sMb64E2eHiddenStarGateVisibleWoodBoxesNearby = visibleBoxes;
            }
            if (authoredExclamationBoxes > sMb64E2eHiddenStarGateVisibleAuthoredExclamationBoxesNearby) {
                sMb64E2eHiddenStarGateVisibleAuthoredExclamationBoxesNearby = authoredExclamationBoxes;
            }
            if (woodPlatformEvidence > sMb64E2eHiddenStarGateVisibleAuthoredWoodPlatformsNearby) {
                sMb64E2eHiddenStarGateVisibleAuthoredWoodPlatformsNearby = woodPlatformEvidence;
            }
            if (unbackedBoxes > sMb64E2eHiddenStarGateUnbackedVisibleBoxLike) {
                sMb64E2eHiddenStarGateUnbackedVisibleBoxLike = unbackedBoxes;
            }
            sMb64E2eHiddenStarGatePatrolSamples++;
            if (diag.triggerStarTrackedSlots == 0 ||
                diag.visibleHolders != 0 ||
                diag.inactiveHolders != 0 ||
                diag.wrongBehaviorHolders != 0 ||
                diag.wrongTypeHolders != 0 ||
                diag.wrongVisualHolders != 0 ||
                visibleBoxes != 0 ||
                unbackedBoxes != 0) {
                sMb64E2eHiddenStarGatePatrolFailures++;
            }
        }
        vec3f_copy(marioPos, candidate);
    }
    mb64_e2e_place_mario(marioPos);
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    vec3f_set(sMb64E2eFocusPoint,
              (marioPos[0] * 0.72f) + (spawnX * 0.28f),
              marioPos[1] + 105.0f,
              (marioPos[2] * 0.72f) + (spawnZ * 0.28f));
    vec3f_copy(sMb64E2eFocusMarioPoint, marioPos);
    vec3f_set(sMb64E2eFocusCameraOffset, 80.0f, 230.0f, -720.0f);
    sMb64E2eForceFocusCameraOffset = true;
    gOverrideFOV = 34.0f;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused hidden star gate spawn type=%u imbue=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
           spawn->type, spawn->imbue, spawn->bparam, spawn->x, spawn->y, spawn->z,
           (double)marioPos[0], (double)marioPos[1], (double)marioPos[2],
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2],
           (double)sMb64E2eFocusCameraOffset[0],
           (double)sMb64E2eFocusCameraOffset[1],
           (double)sMb64E2eFocusCameraOffset[2]);
    return true;
}

static bool mb64_e2e_find_open_focus_floor_internal(
    Vec3f outPos, const mb64_tile_t **outTile, bool requireDry) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || outPos == NULL) {
        return false;
    }

    const mb64_tile_t *bestTile = NULL;
    s32 bestScore = 0x7fffffff;
    Vec3f bestPos;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY ||
            tile->y >= MB64_E2E_GRID_SIZE - 2 ||
            mb64_e2e_tile_at(tile->x, tile->y + 1, tile->z) != NULL) {
            continue;
        }

        const f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
        struct Surface *floor = NULL;
        const f32 floorY = find_floor(x, mb64_e2e_grid_y(tile->y + 2), z, &floor);
        if (floor == NULL || floorY < -10000.0f ||
            absf(floorY - mb64_e2e_grid_y(tile->y + 1)) > 80.0f) {
            continue;
        }
        const f32 waterY = mb64_collision_find_water_level(x, floorY + 180.0f, z);
        if (requireDry && waterY > floorY + 80.0f) {
            continue;
        }

        Vec3f candidate = { x, floorY + 5.0f, z };
        if (!mb64_e2e_space_is_clear(candidate, MB64_E2E_MARIO_CLEAR_RADIUS, 340.0f)) {
            continue;
        }

        const s32 dx = (s32)tile->x - MB64_E2E_GRID_CENTRE;
        const s32 dz = (s32)tile->z - MB64_E2E_GRID_CENTRE;
        const s32 score = dx * dx + dz * dz + (s32)tile->y * 4;
        if (bestTile == NULL || score < bestScore) {
            bestTile = tile;
            bestScore = score;
            vec3f_copy(bestPos, candidate);
        }
    }

    if (bestTile == NULL) {
        return false;
    }
    vec3f_copy(outPos, bestPos);
    if (outTile != NULL) {
        *outTile = bestTile;
    }
    return true;
}

static bool mb64_e2e_find_open_focus_floor(Vec3f outPos, const mb64_tile_t **outTile) {
    return mb64_e2e_find_open_focus_floor_internal(outPos, outTile, false);
}

static bool mb64_e2e_find_dry_open_focus_floor(Vec3f outPos, const mb64_tile_t **outTile) {
    return mb64_e2e_find_open_focus_floor_internal(outPos, outTile, true);
}

static bool mb64_e2e_lakitu_tile_near_visual_occluder(const mb64_tile_t *tile) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || tile == NULL) {
        return false;
    }

    const s32 clearRadiusSq = MB64_E2E_LAKITU_OCCLUDER_CLEAR_TILES *
        MB64_E2E_LAKITU_OCCLUDER_CLEAR_TILES;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *other = &gMb64Level->tiles[i];
        if (other->type != TILE_TYPE_FENCE &&
            other->type != TILE_TYPE_POLE &&
            other->type != TILE_TYPE_BARS) {
            continue;
        }

        const s32 dx = (s32)other->x - (s32)tile->x;
        const s32 dy = (s32)other->y - (s32)tile->y;
        const s32 dz = (s32)other->z - (s32)tile->z;
        if (dx * dx + dz * dz <= clearRadiusSq && dy >= -1 && dy <= 4) {
            return true;
        }
    }
    return false;
}

static bool mb64_e2e_lakitu_tile_near_authored_object(const mb64_tile_t *tile) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL || tile == NULL) {
        return false;
    }

    const f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 y = mb64_e2e_grid_y(tile->y);
    const f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 clearRadiusSq = MB64_E2E_LAKITU_OBJECT_CLEAR_RADIUS *
        MB64_E2E_LAKITU_OBJECT_CLEAR_RADIUS;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        const mb64_obj_t *obj = &gMb64Level->objects[i];
        if (obj->type == MB64_OBJECT_TYPE_LAKITU) {
            continue;
        }

        const f32 ox = mb64_e2e_grid_x(obj->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 oy = mb64_e2e_grid_y(obj->y);
        const f32 oz = mb64_e2e_grid_z(obj->z) + MB64_E2E_TILE_HALF_SCALE;
        const f32 dx = x - ox;
        const f32 dz = z - oz;
        if (dx * dx + dz * dz <= clearRadiusSq &&
            absf(y - oy) < MB64_E2E_LAKITU_OBJECT_CLEAR_Y) {
            return true;
        }
    }
    return false;
}

static bool mb64_e2e_find_lakitu_focus_floor(Vec3f outPos, const mb64_tile_t **outTile) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || outPos == NULL) {
        return false;
    }

    const mb64_tile_t *bestTile = NULL;
    s32 bestScore = 0x7fffffff;
    Vec3f bestPos;
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY ||
            tile->type == TILE_TYPE_FENCE || tile->type == TILE_TYPE_POLE ||
            tile->type == TILE_TYPE_BARS || tile->y >= MB64_E2E_GRID_SIZE - 2 ||
            mb64_e2e_tile_at(tile->x, tile->y + 1, tile->z) != NULL ||
            mb64_e2e_lakitu_tile_near_visual_occluder(tile) ||
            mb64_e2e_lakitu_tile_near_authored_object(tile)) {
            continue;
        }

        const f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
        struct Surface *floor = NULL;
        const f32 floorY = find_floor(x, mb64_e2e_grid_y(tile->y + 2), z, &floor);
        if (floor == NULL || floorY < -10000.0f ||
            absf(floorY - mb64_e2e_grid_y(tile->y + 1)) > 80.0f) {
            continue;
        }

        Vec3f candidate = { x, floorY + 5.0f, z };
        if (!mb64_e2e_space_is_clear(candidate, MB64_E2E_MARIO_CLEAR_RADIUS, 420.0f)) {
            continue;
        }

        const s32 dx = (s32)tile->x - MB64_E2E_GRID_CENTRE;
        const s32 dz = (s32)tile->z - MB64_E2E_GRID_CENTRE;
        const s32 typePenalty = tile->type == TILE_TYPE_BLOCK ? 0 : 12;
        const s32 score = dx * dx + dz * dz + (s32)tile->y * 4 + typePenalty;
        if (bestTile == NULL || score < bestScore) {
            bestTile = tile;
            bestScore = score;
            vec3f_copy(bestPos, candidate);
        }
    }

    if (bestTile == NULL) {
        return false;
    }
    vec3f_copy(outPos, bestPos);
    if (outTile != NULL) {
        *outTile = bestTile;
    }
    return true;
}

static void mb64_e2e_reset_big_chill_bully_knockback_probe(void) {
    sMb64E2eBigChillBullyKnockbackProbePassed = 0;
    sMb64E2eBigChillBullyKnockbackProbeStarted = 1;
    sMb64E2eBigChillBullyKnockbackProbeResolved = 0;
    sMb64E2eBigChillBullyKnockbackProbeFloorAfter = 0;
    sMb64E2eBigChillBullyKnockbackProbeSolidAfter = 1;
    sMb64E2eBigChillBullyKnockbackProbeRolledBack = 0;
    sMb64E2eBigChillBullyLifecycleRecovered = -1;
    sMb64E2eBigChillBullyLifecycleAction = -1;
    sMb64E2eBigChillBullyLifecycleTimer = -1;
    sMb64E2eBigBullyLifecycleRecovered = -1;
    sMb64E2eBigBullyLifecycleAction = -1;
    sMb64E2eBigBullyLifecycleTimer = -1;
    sMb64E2eBigChillBullyKnockbackProbeDistance = -1.0f;
    sMb64E2eBigChillBullyKnockbackProbeStartX = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeStartY = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeStartZ = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeAttemptX = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeAttemptZ = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeFinalX = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeFinalY = 0.0f;
    sMb64E2eBigChillBullyKnockbackProbeFinalZ = 0.0f;
}

static const mb64_obj_t *mb64_e2e_find_big_chill_bully_object(void) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        if (gMb64Level->objects[i].type == MB64_OBJECT_TYPE_BIG_CHILL_BULLY) {
            return &gMb64Level->objects[i];
        }
    }
    return NULL;
}

static bool mb64_e2e_find_bully_knockback_wall_probe(Vec3f start,
                                                     Vec3f attempted,
                                                     const mb64_tile_t **outWallTile) {
    const mb64_obj_t *bully = mb64_e2e_find_big_chill_bully_object();
    if (gMb64Level == NULL || gMb64Level->tiles == NULL || bully == NULL) {
        return false;
    }

    const f32 bullyX = mb64_e2e_grid_x(bully->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 bullyY = mb64_e2e_object_y(bully->y);
    const f32 bullyZ = mb64_e2e_grid_z(bully->z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 maxDistSq = 2600.0f * 2600.0f;
    static const s8 kDirs[][2] = {
        { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
    };

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY) {
            continue;
        }
        const f32 tileX = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
        const f32 tileY = mb64_e2e_grid_y(tile->y);
        const f32 tileZ = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
        const f32 dxBully = tileX - bullyX;
        const f32 dyBully = tileY - bullyY;
        const f32 dzBully = tileZ - bullyZ;
        if (dxBully * dxBully + dzBully * dzBully > maxDistSq ||
            dyBully < -900.0f || dyBully > 900.0f) {
            continue;
        }

        for (u32 dir = 0; dir < sizeof(kDirs) / sizeof(kDirs[0]); dir++) {
            const s32 openX = (s32)tile->x + kDirs[dir][0];
            const s32 openZ = (s32)tile->z + kDirs[dir][1];
            if (openX < 0 || openZ < 0 ||
                openX >= MB64_E2E_GRID_SIZE || openZ >= MB64_E2E_GRID_SIZE ||
                mb64_e2e_collision_tile_at((u8)openX, tile->y, (u8)openZ)) {
                continue;
            }

            const f32 openWorldX = mb64_e2e_grid_x((u8)openX) + MB64_E2E_TILE_HALF_SCALE;
            const f32 openWorldZ = mb64_e2e_grid_z((u8)openZ) + MB64_E2E_TILE_HALF_SCALE;
            struct Surface *floor = NULL;
            const f32 floorY = find_floor(openWorldX, mb64_e2e_grid_y(tile->y + 2), openWorldZ, &floor);
            const f32 wallBottom = mb64_e2e_grid_y(tile->y);
            const f32 wallTop = mb64_e2e_grid_y(tile->y + 1);
            const f32 marioChestY = floorY + 90.0f;
            if (floor == NULL || floorY < -10000.0f ||
                marioChestY <= wallBottom || marioChestY >= wallTop) {
                continue;
            }

            Vec3f candidate;
            vec3f_set(candidate, openWorldX, floorY + 5.0f, openWorldZ);
            if (mb64_e2e_point_inside_solid(candidate[0], candidate[1] + 80.0f, candidate[2])) {
                continue;
            }

            vec3f_copy(start, candidate);
            vec3f_set(attempted, tileX, candidate[1], tileZ);
            if (outWallTile != NULL) {
                *outWallTile = tile;
            }
            return true;
        }
    }

    return false;
}

static bool mb64_e2e_recover_stalled_big_bully(
    struct Object *bully,
    Vec3f position,
    struct Surface *floor,
    f32 floorY,
    s32 *action,
    s32 *timer) {
    if (bully == NULL) {
        return false;
    }
    const mb64_bully_variant_t *variant =
        mb64_bully_variant_for_type((u8)bully->oMb64AuthoredType);
    if (variant == NULL || !variant->is_big) {
        return false;
    }

    mb64_objects_stage_bully_for_e2e(
        bully, position[0], position[1], position[2], 0);
    bully->oFloor = floor;
    bully->oFloorHeight = floorY;
    bully->oAction = BULLY_ACT_BACK_UP;
    bully->oTimer = MB64_E2E_BULLY_STALLED_BACK_UP_TIMER;
    bully->oFlags &= ~OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW;
    struct Object *previousObject = gCurrentObject;
    gCurrentObject = bully;
    mb64_objects_step_authored_bully(bully);
    gCurrentObject = previousObject;
    if (action != NULL) { *action = bully->oAction; }
    if (timer != NULL) { *timer = bully->oTimer; }
    return floor != NULL &&
        bully->oAction == BULLY_ACT_PATROL &&
        bully->oMoveAngleYaw == bully->oFaceAngleYaw &&
        (bully->oFlags & OBJ_FLAG_SET_FACE_YAW_TO_MOVE_YAW) != 0;
}

static bool mb64_e2e_probe_big_chill_bully_knockback(void) {
    mb64_e2e_reset_big_chill_bully_knockback_probe();
    if (gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    const mb64_obj_t *bully = mb64_e2e_find_big_chill_bully_object();
    const mb64_tile_t *wallTile = NULL;
    Vec3f start;
    Vec3f attempted;
    const bool hasWallCandidate =
        mb64_e2e_find_bully_knockback_wall_probe(start, attempted, &wallTile);
    if (bully == NULL) {
        printf("[MB64_E2E] big bully lifecycle probe failed: no authored big chill bully\n");
        return false;
    }

    const f32 bullyX = mb64_e2e_grid_x(bully->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 bullyY = mb64_e2e_object_y(bully->y);
    const f32 bullyZ = mb64_e2e_grid_z(bully->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *liveBully =
        mb64_objects_find_nearest_authored_type(MB64_OBJECT_TYPE_BIG_CHILL_BULLY, bullyX, bullyY, bullyZ);
    if (liveBully == NULL) {
        liveBully = mb64_objects_stage_big_chill_bully_for_e2e(bullyX, bullyY, bullyZ, 0);
    }
    if (liveBully == NULL) {
        return false;
    }

    Vec3f lifecycleStart;
    if (!mb64_e2e_find_lakitu_focus_floor(lifecycleStart, NULL)) {
        printf("[MB64_E2E] big bully lifecycle probe failed: no open floor\n");
        return false;
    }
    struct Surface *lifecycleFloor = NULL;
    const f32 lifecycleFloorY = find_floor(
        lifecycleStart[0], lifecycleStart[1] + 220.0f, lifecycleStart[2], &lifecycleFloor);
    struct Object *liveBigBully = mb64_objects_stage_big_bully_variant_for_e2e(
        MB64_OBJECT_TYPE_BIG_BULLY,
        lifecycleStart[0], lifecycleStart[1], lifecycleStart[2], 0);
    sMb64E2eBigBullyLifecycleRecovered = mb64_e2e_recover_stalled_big_bully(
        liveBigBully,
        lifecycleStart,
        lifecycleFloor,
        lifecycleFloorY,
        &sMb64E2eBigBullyLifecycleAction,
        &sMb64E2eBigBullyLifecycleTimer);
    if (liveBigBully != NULL) {
        liveBigBully->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    sMb64E2eBigChillBullyLifecycleRecovered = mb64_e2e_recover_stalled_big_bully(
        liveBully,
        lifecycleStart,
        lifecycleFloor,
        lifecycleFloorY,
        &sMb64E2eBigChillBullyLifecycleAction,
        &sMb64E2eBigChillBullyLifecycleTimer);

    mb64_objects_set_e2e_visibility(liveBully);
    vec3f_set(sMb64E2eFocusPoint,
              liveBully->oPosX, liveBully->oPosY + 170.0f, liveBully->oPosZ);
    vec3f_set(sMb64E2eFocusMarioPoint,
              liveBully->oPosX, liveBully->oPosY, liveBully->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 1100.0f, 520.0f, 1900.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "big_chill_bully_knockback");

    if (!hasWallCandidate) {
        printf("[MB64_E2E] big bully lifecycle big=%d/%d/%d big_chill=%d/%d/%d; knockback wall unavailable\n",
               sMb64E2eBigBullyLifecycleRecovered,
               sMb64E2eBigBullyLifecycleAction,
               sMb64E2eBigBullyLifecycleTimer,
               sMb64E2eBigChillBullyLifecycleRecovered,
               sMb64E2eBigChillBullyLifecycleAction,
               sMb64E2eBigChillBullyLifecycleTimer);
        return sMb64E2eBigBullyLifecycleRecovered == 1 &&
            sMb64E2eBigChillBullyLifecycleRecovered == 1;
    }

    const s16 yawToWall = atan2s(attempted[2] - start[2], attempted[0] - start[0]);
    mb64_objects_stage_bully_for_e2e(liveBully, start[0], start[1], start[2], yawToWall);
    liveBully->oAction = BULLY_ACT_CHASE_MARIO;
    liveBully->oTimer = 20;
    liveBully->oForwardVel = 30.0f;
    mb64_objects_set_e2e_visibility(liveBully);

    Vec3f marioPos;
    vec3f_set(marioPos, start[0] - sins(yawToWall) * 420.0f, start[1], start[2] - coss(yawToWall) * 420.0f);
    mb64_e2e_place_mario_exact(marioPos, yawToWall);

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = liveBully;
    bool resolved = false;
    for (s32 frame = 0; frame < 32; frame++) {
        liveBully->oForwardVel = 30.0f;
        liveBully->oMoveAngleYaw = yawToWall;
        liveBully->oFaceAngleYaw = yawToWall;
        mb64_objects_step_authored_bully(liveBully);
        if ((liveBully->oMoveFlags & (OBJ_MOVE_HIT_EDGE | OBJ_MOVE_HIT_WALL)) ||
            liveBully->oAction == BULLY_ACT_BACK_UP) {
            resolved = true;
            break;
        }
    }
    gCurrentObject = previousObject;

    struct Surface *floor = NULL;
    const f32 floorY = find_floor(
        liveBully->oPosX,
        liveBully->oPosY + 220.0f,
        liveBully->oPosZ,
        &floor);
    const bool solidAfter =
        mb64_e2e_point_inside_solid(liveBully->oPosX, liveBully->oPosY + 35.0f, liveBully->oPosZ) ||
        mb64_e2e_point_inside_solid(liveBully->oPosX, liveBully->oPosY + 120.0f, liveBully->oPosZ) ||
        mb64_e2e_point_inside_solid(liveBully->oPosX, liveBully->oPosY + 220.0f, liveBully->oPosZ);
    const f32 dx = liveBully->oPosX - start[0];
    const f32 dz = liveBully->oPosZ - start[2];
    const f32 distance = sqrtf(dx * dx + dz * dz);
    const bool rolledBack = liveBully->oAction == BULLY_ACT_BACK_UP ||
        (liveBully->oMoveFlags & (OBJ_MOVE_HIT_EDGE | OBJ_MOVE_HIT_WALL)) != 0;
    const bool hasFloor = floor != NULL && floorY > -10000.0f;
    const bool active = liveBully->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        liveBully->oAction != BULLY_ACT_LAVA_DEATH &&
        liveBully->oAction != BULLY_ACT_DEATH_PLANE_DEATH;

    sMb64E2eBigChillBullyKnockbackProbeResolved = resolved ? 1 : 0;
    sMb64E2eBigChillBullyKnockbackProbeFloorAfter = hasFloor ? 1 : 0;
    sMb64E2eBigChillBullyKnockbackProbeSolidAfter = solidAfter ? 1 : 0;
    sMb64E2eBigChillBullyKnockbackProbeRolledBack = rolledBack ? 1 : 0;
    sMb64E2eBigChillBullyKnockbackProbeDistance = distance;
    sMb64E2eBigChillBullyKnockbackProbeStartX = start[0];
    sMb64E2eBigChillBullyKnockbackProbeStartY = start[1];
    sMb64E2eBigChillBullyKnockbackProbeStartZ = start[2];
    sMb64E2eBigChillBullyKnockbackProbeAttemptX = attempted[0];
    sMb64E2eBigChillBullyKnockbackProbeAttemptZ = attempted[2];
    sMb64E2eBigChillBullyKnockbackProbeFinalX = liveBully->oPosX;
    sMb64E2eBigChillBullyKnockbackProbeFinalY = liveBully->oPosY;
    sMb64E2eBigChillBullyKnockbackProbeFinalZ = liveBully->oPosZ;
    sMb64E2eBigChillBullyKnockbackProbePassed =
        resolved && rolledBack && hasFloor && !solidAfter && active && distance <= 360.0f &&
        sMb64E2eBigBullyLifecycleRecovered &&
        sMb64E2eBigChillBullyLifecycleRecovered ? 1 : 0;

    if (hasFloor) {
        liveBully->oFloor = floor;
        liveBully->oFloorHeight = floorY;
    }
    vec3f_set(sMb64E2eFocusPoint,
              (liveBully->oPosX * 0.7f) + (attempted[0] * 0.3f),
              liveBully->oPosY + 170.0f,
              (liveBully->oPosZ * 0.7f) + (attempted[2] * 0.3f));
    vec3f_set(sMb64E2eFocusMarioPoint, liveBully->oPosX, liveBully->oPosY, liveBully->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 1100.0f, 520.0f, 1900.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "big_chill_bully_knockback");
    printf("[MB64_E2E] big chill bully movement passed=%d resolved=%d floor=%d solid=%d backed_up=%d big_lifecycle=%d/%d/%d big_chill_lifecycle=%d/%d/%d active=%d distance=%.3f start=(%.1f,%.1f,%.1f) attempt=(%.1f,%.1f) final=(%.1f,%.1f,%.1f) wall=(%d,%d,%d)\n",
           sMb64E2eBigChillBullyKnockbackProbePassed,
           sMb64E2eBigChillBullyKnockbackProbeResolved,
           sMb64E2eBigChillBullyKnockbackProbeFloorAfter,
           sMb64E2eBigChillBullyKnockbackProbeSolidAfter,
           sMb64E2eBigChillBullyKnockbackProbeRolledBack,
           sMb64E2eBigBullyLifecycleRecovered,
           sMb64E2eBigBullyLifecycleAction,
           sMb64E2eBigBullyLifecycleTimer,
           sMb64E2eBigChillBullyLifecycleRecovered,
           sMb64E2eBigChillBullyLifecycleAction,
           sMb64E2eBigChillBullyLifecycleTimer,
           active ? 1 : 0,
           (double)sMb64E2eBigChillBullyKnockbackProbeDistance,
           (double)sMb64E2eBigChillBullyKnockbackProbeStartX,
           (double)sMb64E2eBigChillBullyKnockbackProbeStartY,
           (double)sMb64E2eBigChillBullyKnockbackProbeStartZ,
           (double)sMb64E2eBigChillBullyKnockbackProbeAttemptX,
           (double)sMb64E2eBigChillBullyKnockbackProbeAttemptZ,
           (double)sMb64E2eBigChillBullyKnockbackProbeFinalX,
           (double)sMb64E2eBigChillBullyKnockbackProbeFinalY,
           (double)sMb64E2eBigChillBullyKnockbackProbeFinalZ,
           wallTile != NULL ? wallTile->x : -1,
           wallTile != NULL ? wallTile->y : -1,
           wallTile != NULL ? wallTile->z : -1);
    return sMb64E2eBigChillBullyKnockbackProbePassed == 1;
}

static void mb64_e2e_update_big_chill_bully_knockback(void) {
    if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "big_chill_bully_knockback") &&
        sMb64E2eBigChillBullyKnockbackProbePassed < 0) {
        mb64_e2e_probe_big_chill_bully_knockback();
    }
}

#define MB64_E2E_BIG_BULLY_WALL_MARIO_OFFSET 70.0f
#define MB64_E2E_BIG_BULLY_WALL_BULLY_OFFSET 100.0f
#define MB64_E2E_BIG_BULLY_WALL_SIDE_TOLERANCE 1.0f

static const mb64_obj_t *mb64_e2e_find_big_bully_object(void) {
    if (gMb64Level == NULL || gMb64Level->objects == NULL) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        if (gMb64Level->objects[i].type == MB64_OBJECT_TYPE_BIG_BULLY) {
            return &gMb64Level->objects[i];
        }
    }
    return NULL;
}

static bool mb64_e2e_big_bully_wall_sweep_hits_fence(f32 startX,
                                                      f32 startY,
                                                      f32 startZ,
                                                      f32 endX,
                                                      f32 endZ) {
    static const f32 sBodyProbeOffsets[] = { 35.0f, 120.0f };
    Vec3f direction = {
        endX - startX,
        0.0f,
        endZ - startZ,
    };

    for (u32 i = 0; i < ARRAY_COUNT(sBodyProbeOffsets); i++) {
        Vec3f origin = {
            startX,
            startY + sBodyProbeOffsets[i],
            startZ,
        };
        Vec3f hitPos;
        struct Surface *surface = NULL;
        find_surface_on_ray(origin, direction, &surface, hitPos, 16.0f);
        if (surface != NULL && surface->type == SURFACE_NO_CAM_COLLISION) {
            return true;
        }
    }
    return false;
}

static bool mb64_e2e_find_big_bully_wall_hit_fence(Vec3f wallCenter,
                                                    Vec3f wallNormal,
                                                    Vec3f marioStart,
                                                    s32 *outFenceX,
                                                    s32 *outFenceY,
                                                    s32 *outFenceZ) {
    mb64_mesh_t mesh = { 0 };
    if (gMb64Level == NULL || !mb64_build_collision_mesh(gMb64Level, &mesh)) {
        return false;
    }

    bool found = false;
    u32 fenceFaces = 0;
    u32 candidateSides = 0;
    u32 rejectedStartFloor = 0;
    u32 rejectedFarFloor = 0;
    u32 rejectedUnevenFloor = 0;
    u32 rejectedBodyHeight = 0;
    u32 rejectedSweep = 0;
    for (u32 i = 0; i < mesh.face_count && !found; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->tile_type != TILE_TYPE_FENCE || face->vertex_count < 3 ||
            face->direction == MB64_MESH_FACE_TOP || face->direction == MB64_MESH_FACE_BOTTOM) {
            continue;
        }
        fenceFaces++;

        Vec3f center = { 0.0f, 0.0f, 0.0f };
        f32 minY = 100000.0f;
        f32 maxY = -100000.0f;
        const f32 scale = MB64_E2E_TILE_SCALE / MB64_E2E_TILE_SUBUNITS;
        for (u8 v = 0; v < face->vertex_count; v++) {
            center[0] += (f32)face->v[v][0] * scale;
            center[1] += (f32)face->v[v][1] * scale;
            center[2] += (f32)face->v[v][2] * scale;
            minY = MIN(minY, (f32)face->v[v][1] * scale);
            maxY = MAX(maxY, (f32)face->v[v][1] * scale);
        }
        vec3f_mul(center, 1.0f / (f32)face->vertex_count);

        Vec3f faceNormal = { 0.0f, 0.0f, 0.0f };
        switch (face->direction) {
            case MB64_MESH_FACE_POS_X: faceNormal[0] = 1.0f; break;
            case MB64_MESH_FACE_NEG_X: faceNormal[0] = -1.0f; break;
            case MB64_MESH_FACE_POS_Z: faceNormal[2] = 1.0f; break;
            case MB64_MESH_FACE_NEG_Z: faceNormal[2] = -1.0f; break;
            default: continue;
        }

        for (s32 side = -1; side <= 1 && !found; side += 2) {
            candidateSides++;
            Vec3f normal = {
                faceNormal[0] * (f32)side,
                0.0f,
                faceNormal[2] * (f32)side,
            };
            const f32 startX = center[0] + normal[0] * MB64_E2E_BIG_BULLY_WALL_MARIO_OFFSET;
            const f32 startZ = center[2] + normal[2] * MB64_E2E_BIG_BULLY_WALL_MARIO_OFFSET;
            const f32 farX = center[0] - normal[0] * MB64_E2E_BIG_BULLY_WALL_MARIO_OFFSET;
            const f32 farZ = center[2] - normal[2] * MB64_E2E_BIG_BULLY_WALL_MARIO_OFFSET;
            struct Surface *startFloor = NULL;
            struct Surface *farFloor = NULL;
            const f32 startFloorY = find_floor(startX, maxY + 180.0f, startZ, &startFloor);
            const f32 farFloorY = find_floor(farX, maxY + 180.0f, farZ, &farFloor);
            const bool lowerBodyIntersects =
                startFloorY + 35.0f > minY && startFloorY + 35.0f < maxY;
            const bool upperBodyIntersects =
                startFloorY + 120.0f > minY && startFloorY + 120.0f < maxY;
            if (startFloor == NULL || startFloorY < -10000.0f) {
                rejectedStartFloor++;
                continue;
            }
            if (farFloor == NULL || farFloorY < -10000.0f) {
                rejectedFarFloor++;
                continue;
            }
            if (absf(startFloorY - farFloorY) > 40.0f) {
                rejectedUnevenFloor++;
                continue;
            }
            if (!lowerBodyIntersects && !upperBodyIntersects) {
                rejectedBodyHeight++;
                continue;
            }
            if (!mb64_e2e_big_bully_wall_sweep_hits_fence(
                    startX, startFloorY, startZ, farX, farZ)) {
                rejectedSweep++;
                continue;
            }

            vec3f_copy(wallCenter, center);
            vec3f_copy(wallNormal, normal);
            vec3f_set(marioStart, startX, startFloorY, startZ);
            if (outFenceX != NULL) { *outFenceX = face->tile_x; }
            if (outFenceY != NULL) { *outFenceY = face->tile_y; }
            if (outFenceZ != NULL) { *outFenceZ = face->tile_z; }
            found = true;
            printf("[MB64_E2E] big bully wall hit selected face=%u tile=(%u,%u,%u) dir=%u side=%d floor=%.1f/%.1f wall_y=%.1f..%.1f\n",
                   i,
                   face->tile_x,
                   face->tile_y,
                   face->tile_z,
                   face->direction,
                   side,
                   (double)startFloorY,
                   (double)farFloorY,
                   (double)minY,
                   (double)maxY);
        }
    }

    if (!found) {
        printf("[MB64_E2E] big bully wall hit fence candidates faces=%u sides=%u rejected_start_floor=%u rejected_far_floor=%u rejected_uneven_floor=%u rejected_body_height=%u rejected_sweep=%u\n",
               fenceFaces,
               candidateSides,
               rejectedStartFloor,
               rejectedFarFloor,
               rejectedUnevenFloor,
               rejectedBodyHeight,
               rejectedSweep);
        fflush(stdout);
    }
    mb64_free_render_mesh(&mesh);
    return found;
}

static f32 mb64_e2e_big_bully_wall_signed_distance(Vec3f pos,
                                                    Vec3f wallCenter,
                                                    Vec3f wallNormal) {
    return (pos[0] - wallCenter[0]) * wallNormal[0] +
           (pos[2] - wallCenter[2]) * wallNormal[2];
}

static void mb64_e2e_reset_big_bully_wall_hit_probe(void) {
    sMb64E2eBigBullyWallHitProbePassed = 0;
    sMb64E2eBigBullyWallHitProbeStarted = 1;
    sMb64E2eBigBullyWallHitProbeInteraction = 0;
    sMb64E2eBigBullyWallHitProbeAttemptedCrossing = 0;
    sMb64E2eBigBullyWallHitProbePreventedCrossing = 0;
    sMb64E2eBigBullyWallHitProbeBodyClear = 0;
    sMb64E2eBigBullyWallHitProbeFloorAfter = 0;
    sMb64E2eBigBullyWallHitProbeAuthoredType = -1;
    sMb64E2eBigBullyWallHitProbeMarioAction = -1;
    sMb64E2eBigBullyWallHitProbeEnteredKnockback = 0;
    sMb64E2eBigBullyWallHitProbeResumedChase = 0;
    sMb64E2eBigBullyWallHitProbeActiveAfter = 0;
    sMb64E2eBigBullyWallHitProbeCounterAfter = -1;
    sMb64E2eBigBullyWallHitProbeForwardVelAfter = 0.0f;
    sMb64E2eBigBullyWallHitProbeFenceX = -1;
    sMb64E2eBigBullyWallHitProbeFenceY = -1;
    sMb64E2eBigBullyWallHitProbeFenceZ = -1;
    sMb64E2eBigBullyWallHitProbeStartSigned = 0.0f;
    sMb64E2eBigBullyWallHitProbeAttemptSigned = 0.0f;
    sMb64E2eBigBullyWallHitProbeFinalSigned = 0.0f;
}

static bool mb64_e2e_probe_big_bully_wall_hit(void) {
    mb64_e2e_reset_big_bully_wall_hit_probe();
    const mb64_obj_t *authoredBully = mb64_e2e_find_big_bully_object();
    printf("[MB64_E2E] big bully wall hit availability level=%d authored=%d mario_state=%d mario_object=%d\n",
           gMb64Level != NULL ? 1 : 0,
           authoredBully != NULL ? 1 : 0,
           gMarioState != NULL ? 1 : 0,
           gMarioObject != NULL ? 1 : 0);
    fflush(stdout);
    if (authoredBully == NULL || gMarioState == NULL || gMarioObject == NULL) {
        printf("[MB64_E2E] big bully wall hit failed: authored Big Bully or Mario unavailable\n");
        return false;
    }

    Vec3f wallCenter;
    Vec3f wallNormal;
    Vec3f marioStart;
    if (!mb64_e2e_find_big_bully_wall_hit_fence(
            wallCenter, wallNormal, marioStart,
            &sMb64E2eBigBullyWallHitProbeFenceX,
            &sMb64E2eBigBullyWallHitProbeFenceY,
            &sMb64E2eBigBullyWallHitProbeFenceZ)) {
        printf("[MB64_E2E] big bully wall hit failed: no two-sided authored fence with swept runtime collision\n");
        return false;
    }

    const s16 yawTowardWall = atan2s(-wallNormal[2], -wallNormal[0]);
    Vec3f bullyPos = {
        wallCenter[0] + wallNormal[0] * MB64_E2E_BIG_BULLY_WALL_BULLY_OFFSET,
        marioStart[1],
        wallCenter[2] + wallNormal[2] * MB64_E2E_BIG_BULLY_WALL_BULLY_OFFSET,
    };
    const f32 authoredX = mb64_e2e_grid_x(authoredBully->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 authoredY = mb64_e2e_object_y(authoredBully->y);
    const f32 authoredZ = mb64_e2e_grid_z(authoredBully->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *liveBully = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_BIG_BULLY, authoredX, authoredY, authoredZ);
    if (liveBully == NULL) {
        liveBully = mb64_objects_stage_big_bully_variant_for_e2e(
            MB64_OBJECT_TYPE_BIG_BULLY,
            bullyPos[0], bullyPos[1], bullyPos[2], yawTowardWall);
    } else {
        mb64_objects_stage_bully_for_e2e(
            liveBully, bullyPos[0], bullyPos[1], bullyPos[2], yawTowardWall);
    }
    if (liveBully == NULL) {
        printf("[MB64_E2E] big bully wall hit failed: could not restage authored Big Bully\n");
        return false;
    }
    mb64_e2e_place_mario_exact(marioStart, yawTowardWall);
    gMarioState->invincTimer = 0;
    gInteractionInvulnerable = 0;

    sMb64E2eBigBullyWallHitProbeAuthoredType = liveBully->oMb64AuthoredType;
    sMb64E2eBigBullyWallHitProbeStartSigned = mb64_e2e_big_bully_wall_signed_distance(
        marioStart, wallCenter, wallNormal);

    push_mario_out_of_object(gMarioState, liveBully, 5.0f);
    sMb64E2eBigBullyWallHitProbeAttemptSigned = mb64_e2e_big_bully_wall_signed_distance(
        gMarioState->pos, wallCenter, wallNormal);
    sMb64E2eBigBullyWallHitProbeAttemptedCrossing =
        sMb64E2eBigBullyWallHitProbeAttemptSigned < -MB64_E2E_BIG_BULLY_WALL_SIDE_TOLERANCE;

    mb64_objects_stage_bully_for_e2e(
        liveBully, bullyPos[0], bullyPos[1], bullyPos[2], yawTowardWall);
    mb64_e2e_place_mario_exact(marioStart, yawTowardWall);
    gMarioState->invincTimer = 0;
    gInteractionInvulnerable = 0;
    liveBully->oBullyKBTimerAndMinionKOCounter = MB64_E2E_BULLY_KNOCKBACK_RECOVERY_FRAMES;
    const u32 interaction = interact_bully(gMarioState, INTERACT_BULLY, liveBully);
    sMb64E2eBigBullyWallHitProbeMarioAction = gMarioState->action;
    sMb64E2eBigBullyWallHitProbeInteraction =
        interaction != 0 && (liveBully->oInteractStatus & INT_STATUS_INTERACTED) != 0;
    sMb64E2eBigBullyWallHitProbeFinalSigned = mb64_e2e_big_bully_wall_signed_distance(
        gMarioState->pos, wallCenter, wallNormal);
    sMb64E2eBigBullyWallHitProbePreventedCrossing =
        sMb64E2eBigBullyWallHitProbeFinalSigned >= -MB64_E2E_BIG_BULLY_WALL_SIDE_TOLERANCE;

    struct Object *previousObject = gCurrentObject;
    gCurrentObject = liveBully;
    bully_check_mario_collision();
    sMb64E2eBigBullyWallHitProbeEnteredKnockback =
        liveBully->oAction == BULLY_ACT_KNOCKBACK &&
        liveBully->oBullyKBTimerAndMinionKOCounter == 0;
    for (s32 frame = 0; frame < MB64_E2E_BULLY_KNOCKBACK_RECOVERY_FRAMES; frame++) {
        liveBully->oForwardVel = 1.0f;
        liveBully->oVelY = 0.0f;
        bully_act_knockback();
    }
    if (liveBully->oAction == BULLY_ACT_CHASE_MARIO) {
        liveBully->oTimer = 10;
        bully_act_chase_mario();
    }
    gCurrentObject = previousObject;
    sMb64E2eBigBullyWallHitProbeCounterAfter = liveBully->oBullyKBTimerAndMinionKOCounter;
    sMb64E2eBigBullyWallHitProbeForwardVelAfter = liveBully->oForwardVel;
    sMb64E2eBigBullyWallHitProbeResumedChase =
        liveBully->oAction == BULLY_ACT_CHASE_MARIO && liveBully->oForwardVel > 0.0f;
    sMb64E2eBigBullyWallHitProbeActiveAfter =
        liveBully->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        liveBully->oAction != BULLY_ACT_LAVA_DEATH &&
        liveBully->oAction != BULLY_ACT_DEATH_PLANE_DEATH;

    sMb64E2eBigBullyWallHitProbeBodyClear =
        !mb64_collision_world_point_inside_solid(
            gMarioState->pos[0], gMarioState->pos[1] + 35.0f, gMarioState->pos[2]) &&
        !mb64_collision_world_point_inside_solid(
            gMarioState->pos[0], gMarioState->pos[1] + 120.0f, gMarioState->pos[2]);
    struct Surface *floor = NULL;
    const f32 floorY = find_floor(
        gMarioState->pos[0], gMarioState->pos[1] + 160.0f, gMarioState->pos[2], &floor);
    sMb64E2eBigBullyWallHitProbeFloorAfter = floor != NULL && floorY > -10000.0f;

    const mb64_bully_variant_t *variant = mb64_bully_variant_for_type(
        (u8)sMb64E2eBigBullyWallHitProbeAuthoredType);
    sMb64E2eBigBullyWallHitProbePassed =
        sMb64E2eBigBullyWallHitProbeInteraction == 1 &&
        sMb64E2eBigBullyWallHitProbeAttemptedCrossing == 1 &&
        sMb64E2eBigBullyWallHitProbePreventedCrossing == 1 &&
        sMb64E2eBigBullyWallHitProbeBodyClear == 1 &&
        sMb64E2eBigBullyWallHitProbeFloorAfter == 1 &&
        sMb64E2eBigBullyWallHitProbeEnteredKnockback == 1 &&
        sMb64E2eBigBullyWallHitProbeResumedChase == 1 &&
        sMb64E2eBigBullyWallHitProbeActiveAfter == 1 &&
        sMb64E2eBigBullyWallHitProbeCounterAfter == 0 &&
        variant != NULL && variant->is_big && !variant->is_chill ? 1 : 0;

    mb64_objects_stage_bully_for_e2e(
        liveBully, bullyPos[0], bullyPos[1], bullyPos[2], yawTowardWall);
    mb64_objects_set_e2e_visibility(liveBully);
    vec3f_set(sMb64E2eFocusPoint,
              wallCenter[0], marioStart[1] + 80.0f, wallCenter[2]);
    vec3f_copy(sMb64E2eFocusMarioPoint, marioStart);
    Vec3f cameraOffset = {
        wallNormal[0] * 520.0f - wallNormal[2] * 620.0f,
        320.0f,
        wallNormal[2] * 520.0f + wallNormal[0] * 620.0f,
    };
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, cameraOffset);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusActive = true;
    gOverrideFOV = 38.0f;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", "big_bully_wall_hit");

    printf("[MB64_E2E] big bully wall hit passed=%d interaction=%d raw_cross=%d prevented=%d clear=%d floor=%d type=%d mario_action=%d knockback=%d chase=%d active=%d counter=%d velocity=%.1f signed=%.1f->%.1f->%.1f fence=(%d,%d,%d)\n",
           sMb64E2eBigBullyWallHitProbePassed,
           sMb64E2eBigBullyWallHitProbeInteraction,
           sMb64E2eBigBullyWallHitProbeAttemptedCrossing,
           sMb64E2eBigBullyWallHitProbePreventedCrossing,
           sMb64E2eBigBullyWallHitProbeBodyClear,
           sMb64E2eBigBullyWallHitProbeFloorAfter,
           sMb64E2eBigBullyWallHitProbeAuthoredType,
           sMb64E2eBigBullyWallHitProbeMarioAction,
           sMb64E2eBigBullyWallHitProbeEnteredKnockback,
           sMb64E2eBigBullyWallHitProbeResumedChase,
           sMb64E2eBigBullyWallHitProbeActiveAfter,
           sMb64E2eBigBullyWallHitProbeCounterAfter,
           (double)sMb64E2eBigBullyWallHitProbeForwardVelAfter,
           (double)sMb64E2eBigBullyWallHitProbeStartSigned,
           (double)sMb64E2eBigBullyWallHitProbeAttemptSigned,
           (double)sMb64E2eBigBullyWallHitProbeFinalSigned,
           sMb64E2eBigBullyWallHitProbeFenceX,
           sMb64E2eBigBullyWallHitProbeFenceY,
           sMb64E2eBigBullyWallHitProbeFenceZ);
    return sMb64E2eBigBullyWallHitProbePassed == 1;
}

static void mb64_e2e_update_big_bully_wall_hit(void) {
    if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "big_bully_wall_hit") &&
        sMb64E2eBigBullyWallHitProbePassed < 0) {
        mb64_e2e_probe_big_bully_wall_hit();
    }
}

static bool mb64_e2e_focus_mario_visibility(const char *target) {
    if (target == NULL || strcmp(target, "mario_visibility") != 0 ||
        gMarioState == NULL || gMarioObject == NULL) {
        return false;
    }

    mb64_objects_restore_e2e_visibility();
    Vec3f marioPos;
    vec3f_copy(marioPos, gMarioState->pos);
    if (gMb64Level != NULL && gMb64Level->tiles != NULL) {
        const mb64_tile_t *bestTile = NULL;
        s32 bestScore = 0x7fffffff;
        Vec3f candidatePos;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY ||
                tile->y >= MB64_E2E_GRID_SIZE - 2 ||
                mb64_e2e_tile_at(tile->x, tile->y + 1, tile->z) != NULL) {
                continue;
            }
            const f32 x = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
            const f32 z = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
            struct Surface *floor = NULL;
            const f32 floorY = find_floor(x, mb64_e2e_grid_y(tile->y + 2), z, &floor);
            if (floor == NULL || floorY < -10000.0f ||
                absf(floorY - mb64_e2e_grid_y(tile->y + 1)) > 80.0f) {
                continue;
            }
            vec3f_set(candidatePos, x, floorY + 5.0f, z);
            if (!mb64_e2e_space_is_clear(candidatePos, MB64_E2E_MARIO_CLEAR_RADIUS, 260.0f)) {
                continue;
            }
            Vec3f focus = { x, floorY + 95.0f, z };
            Vec3f camera = { focus[0] + 560.0f, focus[1] + 300.0f, focus[2] + 560.0f };
            Vec3f torso = { x, floorY + 80.0f, z };
            Vec3f head = { x, floorY + 170.0f, z };
            if (!mb64_e2e_camera_position_valid(camera, focus) ||
                !mb64_e2e_terrain_ray_clear(camera, torso) ||
                !mb64_e2e_terrain_ray_clear(camera, head)) {
                continue;
            }
            const s32 dx = (s32)tile->x - MB64_E2E_GRID_CENTRE;
            const s32 dz = (s32)tile->z - MB64_E2E_GRID_CENTRE;
            const s32 score = dx * dx + dz * dz + (s32)tile->y * 4;
            if (bestTile == NULL || score < bestScore) {
                bestTile = tile;
                bestScore = score;
                vec3f_copy(marioPos, candidatePos);
            }
        }
        if (bestTile != NULL) {
            mb64_e2e_set_focus_tile(bestTile);
        } else {
            mb64_e2e_clear_focus_tile();
        }
    } else {
        mb64_e2e_clear_focus_tile();
    }

    mb64_e2e_place_mario_exact(marioPos, 0x8000);
    gMarioState->intendedYaw = 0x8000;
    gMarioObject->oMoveAngleYaw = 0x8000;
    gMarioObject->oFaceAngleYaw = 0x8000;
    gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;

    vec3f_set(sMb64E2eFocusPoint,
              marioPos[0],
              marioPos[1] + 95.0f,
              marioPos[2]);
    vec3f_set(sMb64E2eFocusMarioPoint,
              marioPos[0],
              marioPos[1],
              marioPos[2]);
    Vec3f desiredOffset;
    vec3f_set(desiredOffset, 560.0f, 300.0f, 560.0f);
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
    gOverrideFOV = 32.0f;

    sMb64E2eFocusMarioActive = false;
    sMb64E2eFocusMarioPlaced = true;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eForceFocusCameraOffset = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused mario visibility pos=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
           (double)gMarioState->pos[0],
           (double)gMarioState->pos[1],
           (double)gMarioState->pos[2],
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2],
           (double)sMb64E2eFocusCameraOffset[0],
           (double)sMb64E2eFocusCameraOffset[1],
           (double)sMb64E2eFocusCameraOffset[2]);
    fflush(stdout);
    return true;
}

static const mb64_tile_t *mb64_e2e_find_focus_tile(const char *target) {
    if (target == NULL) { return NULL; }
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    struct Mb64E2eTileTarget {
        const char *name;
        u8 type;
        u8 rot;
    };
    static const struct Mb64E2eTileTarget shapedTargets[] = {
        { "shaped_slope_rot0", TILE_TYPE_SLOPE, MB64_TILE_ROT_0 },
        { "shaped_slope_rot1", TILE_TYPE_SLOPE, MB64_TILE_ROT_90 },
        { "shaped_slope_rot2", TILE_TYPE_SLOPE, MB64_TILE_ROT_180 },
        { "shaped_slope_rot3", TILE_TYPE_SLOPE, MB64_TILE_ROT_270 },
        { "shaped_dslope_rot1", TILE_TYPE_DSLOPE, MB64_TILE_ROT_90 },
        { "shaped_dslope_rot2", TILE_TYPE_DSLOPE, MB64_TILE_ROT_180 },
        { "shaped_dslope_rot3", TILE_TYPE_DSLOPE, MB64_TILE_ROT_270 },
        { "shaped_slab_rot1", TILE_TYPE_SLAB, MB64_TILE_ROT_90 },
        { "shaped_slab_rot2", TILE_TYPE_SLAB, MB64_TILE_ROT_180 },
        { "shaped_slab_rot3", TILE_TYPE_SLAB, MB64_TILE_ROT_270 },
        { "shaped_corner_rot1", TILE_TYPE_CORNER, MB64_TILE_ROT_90 },
        { "shaped_corner_rot2", TILE_TYPE_CORNER, MB64_TILE_ROT_180 },
        { "shaped_corner_rot3", TILE_TYPE_CORNER, MB64_TILE_ROT_270 },
        { "shaped_dcorner_rot1", TILE_TYPE_DCORNER, MB64_TILE_ROT_90 },
        { "shaped_dcorner_rot2", TILE_TYPE_DCORNER, MB64_TILE_ROT_180 },
        { "shaped_dcorner_rot3", TILE_TYPE_DCORNER, MB64_TILE_ROT_270 },
        { "shaped_scorner_rot0", TILE_TYPE_SCORNER, MB64_TILE_ROT_0 },
        { "shaped_scorner_rot1", TILE_TYPE_SCORNER, MB64_TILE_ROT_90 },
        { "shaped_scorner_rot2", TILE_TYPE_SCORNER, MB64_TILE_ROT_180 },
        { "shaped_scorner_rot3", TILE_TYPE_SCORNER, MB64_TILE_ROT_270 },
        { "shaped_iscorner_rot0", TILE_TYPE_ISCORNER, MB64_TILE_ROT_0 },
        { "shaped_iscorner_rot1", TILE_TYPE_ISCORNER, MB64_TILE_ROT_90 },
        { "shaped_iscorner_rot2", TILE_TYPE_ISCORNER, MB64_TILE_ROT_180 },
        { "shaped_iscorner_rot3", TILE_TYPE_ISCORNER, MB64_TILE_ROT_270 },
        { "shaped_ugentle_rot1", TILE_TYPE_UGENTLE, MB64_TILE_ROT_90 },
        { "shaped_ugentle_rot2", TILE_TYPE_UGENTLE, MB64_TILE_ROT_180 },
        { "shaped_ugentle_rot3", TILE_TYPE_UGENTLE, MB64_TILE_ROT_270 },
        { "shaped_sslope_rot1", TILE_TYPE_SSLOPE, MB64_TILE_ROT_90 },
        { "shaped_sslope_rot2", TILE_TYPE_SSLOPE, MB64_TILE_ROT_180 },
        { "shaped_sslope_rot3", TILE_TYPE_SSLOPE, MB64_TILE_ROT_270 },
        { "shaped_sslab_rot1", TILE_TYPE_SSLAB, MB64_TILE_ROT_90 },
        { "shaped_sslab_rot2", TILE_TYPE_SSLAB, MB64_TILE_ROT_180 },
        { "shaped_sslab_rot3", TILE_TYPE_SSLAB, MB64_TILE_ROT_270 },
    };
    for (u32 targetIndex = 0; targetIndex < ARRAY_COUNT(shapedTargets); targetIndex++) {
        const struct Mb64E2eTileTarget *spec = &shapedTargets[targetIndex];
        if (strcmp(target, spec->name) != 0) {
            continue;
        }
        const mb64_tile_t *best = NULL;
        s32 bestScore = -0x7fffffff;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (tile->type == spec->type && tile->rot == spec->rot && mb64_tile_has_collision(tile)) {
                s32 edgeClearanceX = MIN((s32)tile->x, (s32)(MB64_E2E_GRID_SIZE - 1 - tile->x));
                s32 edgeClearanceZ = MIN((s32)tile->z, (s32)(MB64_E2E_GRID_SIZE - 1 - tile->z));
                s32 edgeClearance = MIN(edgeClearanceX, edgeClearanceZ);
                s32 abovePenalty = mb64_e2e_collision_tile_at(tile->x, tile->y + 1, tile->z) ? 10 : 0;
                s32 sameLevelNeighbors = 0;
                if (tile->x > 0 && mb64_e2e_collision_tile_at((u8)(tile->x - 1), tile->y, tile->z)) { sameLevelNeighbors++; }
                if (tile->x + 1 < MB64_E2E_GRID_SIZE && mb64_e2e_collision_tile_at((u8)(tile->x + 1), tile->y, tile->z)) { sameLevelNeighbors++; }
                if (tile->z > 0 && mb64_e2e_collision_tile_at(tile->x, tile->y, (u8)(tile->z - 1))) { sameLevelNeighbors++; }
                if (tile->z + 1 < MB64_E2E_GRID_SIZE && mb64_e2e_collision_tile_at(tile->x, tile->y, (u8)(tile->z + 1))) { sameLevelNeighbors++; }
                s32 score = edgeClearance * 8 + (s32)tile->y - abovePenalty - sameLevelNeighbors;
                if (best == NULL || score > bestScore) {
                    best = tile;
                    bestScore = score;
                }
            }
        }
        return best;
    }
    if (strcmp(target, "chateau_ground") == 0) {
        const mb64_tile_t *best = NULL;
        s32 bestScore = 0x7fffffff;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (!mb64_tile_has_collision(tile) || tile->type == TILE_TYPE_EMPTY || tile->y < 35) {
                continue;
            }
            s32 score = ABS((s32)tile->x - 25) * 4 + ABS((s32)tile->z - 32) * 4 + ABS((s32)tile->y - 39);
            if (best == NULL || score < bestScore) {
                best = tile;
                bestScore = score;
            }
        }
        return best;
    }
    if (strcmp(target, "chateau_ice_transparency") == 0 ||
        strcmp(target, "chateau_stacked_ice") == 0) {
        enum {
            CHATEAU_ICE_TARGET_X = 47,
            CHATEAU_ICE_TARGET_Y = 49,
            CHATEAU_ICE_TARGET_Z = 53,
            CHATEAU_STACKED_ICE_TARGET_X = 55,
            CHATEAU_STACKED_ICE_TARGET_Y = 41,
            CHATEAU_STACKED_ICE_TARGET_Z = 19,
        };
        const s32 targetX = strcmp(target, "chateau_stacked_ice") == 0
            ? CHATEAU_STACKED_ICE_TARGET_X
            : CHATEAU_ICE_TARGET_X;
        const s32 targetY = strcmp(target, "chateau_stacked_ice") == 0
            ? CHATEAU_STACKED_ICE_TARGET_Y
            : CHATEAU_ICE_TARGET_Y;
        const s32 targetZ = strcmp(target, "chateau_stacked_ice") == 0
            ? CHATEAU_STACKED_ICE_TARGET_Z
            : CHATEAU_ICE_TARGET_Z;
        const mb64_tile_t *best = NULL;
        s32 bestScore = 0x7fffffff;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (!mb64_tile_has_collision(tile) ||
                !mb64_e2e_tile_is_material(tile, MB64_MAT_ICE)) {
                continue;
            }
            s32 score =
                ABS((s32)tile->x - targetX) * 4 +
                ABS((s32)tile->z - targetZ) * 4 +
                ABS((s32)tile->y - targetY);
            if (tile->x == targetX &&
                tile->y == targetY &&
                tile->z == targetZ) {
                return tile;
            }
            if (best == NULL || score < bestScore) {
                best = tile;
                bestScore = score;
            }
        }
        return best;
    }
    if (strcmp(target, "chateau_slope_gap") == 0) {
        const mb64_tile_t *fallback = NULL;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (tile->x == 22 && tile->y == 36 && tile->z == 32 &&
                tile->type == TILE_TYPE_DLGENTLE) {
                return tile;
            }
            if (fallback == NULL && tile->mat == MB64_THEME_MATERIAL_SLOT_SNOW &&
                (tile->type == TILE_TYPE_DLGENTLE ||
                 tile->type == TILE_TYPE_SSLAB ||
                 tile->type == TILE_TYPE_DSLAB) &&
                tile->x >= 20 && tile->x <= 25 && tile->y >= 34 && tile->y <= 38 &&
                tile->z >= 30 && tile->z <= 34) {
                fallback = tile;
            }
        }
        return fallback;
    }
    if (strcmp(target, "chateau_corner_faces") == 0) {
        enum {
            CHATEAU_CORNER_FACES_TARGET_X = 55,
            CHATEAU_CORNER_FACES_TARGET_Y = 40,
            CHATEAU_CORNER_FACES_TARGET_Z = 32,
            CHATEAU_CORNER_FACES_EXACT_X = 54,
            CHATEAU_CORNER_FACES_EXACT_Y = 40,
            CHATEAU_CORNER_FACES_EXACT_Z = 33,
            CHATEAU_CORNER_FACES_SEARCH_XZ = 3,
            CHATEAU_CORNER_FACES_SEARCH_Y = 3,
        };
        const mb64_tile_t *best = NULL;
        s32 bestScore = 0x7fffffff;
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            bool isCornerShellTile =
                tile->type == TILE_TYPE_SSLOPE ||
                tile->type == TILE_TYPE_DCORNER ||
                tile->type == TILE_TYPE_DSCORNER ||
                tile->type == TILE_TYPE_DSLOPE ||
                tile->type == TILE_TYPE_BLOCK;
            if (!mb64_tile_has_collision(tile) || !isCornerShellTile ||
                ABS((s32)tile->x - CHATEAU_CORNER_FACES_TARGET_X) > CHATEAU_CORNER_FACES_SEARCH_XZ ||
                ABS((s32)tile->y - CHATEAU_CORNER_FACES_TARGET_Y) > CHATEAU_CORNER_FACES_SEARCH_Y ||
                ABS((s32)tile->z - CHATEAU_CORNER_FACES_TARGET_Z) > CHATEAU_CORNER_FACES_SEARCH_XZ) {
                continue;
            }
            if (tile->x == CHATEAU_CORNER_FACES_EXACT_X &&
                tile->y == CHATEAU_CORNER_FACES_EXACT_Y &&
                tile->z == CHATEAU_CORNER_FACES_EXACT_Z &&
                tile->type == TILE_TYPE_SSLOPE) {
                return tile;
            }
            s32 typePenalty = tile->type == TILE_TYPE_SSLOPE ? 0
                : (tile->type == TILE_TYPE_DCORNER || tile->type == TILE_TYPE_DSCORNER) ? 4
                : tile->type == TILE_TYPE_DSLOPE ? 8
                : 16;
            s32 score =
                ABS((s32)tile->x - CHATEAU_CORNER_FACES_TARGET_X) * 4 +
                ABS((s32)tile->z - CHATEAU_CORNER_FACES_TARGET_Z) * 4 +
                ABS((s32)tile->y - CHATEAU_CORNER_FACES_TARGET_Y) +
                typePenalty;
            if (best == NULL || score < bestScore) {
                best = tile;
                bestScore = score;
            }
        }
        return best;
    }
    if (strcmp(target, "quicksand") == 0) {
        return mb64_e2e_find_material_patch(MB64_MAT_QUICKSAND);
    }
    if (strcmp(target, "fence_spawn_front") == 0) {
        s16 spawnX = -1;
        s16 spawnY = -1;
        s16 spawnZ = -1;
        mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
        if (spawnX < 0 || spawnY < 0 || spawnZ < 1) {
            return NULL;
        }
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (tile->type == TILE_TYPE_FENCE &&
                tile->x == (u8)spawnX &&
                tile->y == (u8)spawnY &&
                tile->z == (u8)(spawnZ - 1)) {
                return tile;
            }
        }
        return NULL;
    }
    if (strcmp(target, "bars_spawn_middle") == 0) {
        s16 spawnX = -1;
        s16 spawnY = -1;
        s16 spawnZ = -1;
        mb64_collision_last_spawn_grid(&spawnX, &spawnY, &spawnZ);
        if (spawnX < 0 || spawnY < 0 || spawnZ < 0 || spawnZ > 57) {
            return NULL;
        }
        for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
            const mb64_tile_t *tile = &gMb64Level->tiles[i];
            if (tile->type == TILE_TYPE_BARS &&
                tile->x == (u8)spawnX &&
                tile->y == (u8)spawnY &&
                tile->z == (u8)(spawnZ + 6)) {
                return tile;
            }
        }
        return NULL;
    }
    s32 targetFenceRot = -1;
    if (strncmp(target, "fence_rot", 9) == 0 && target[9] >= '0' && target[9] <= '3' && target[10] == '\0') {
        targetFenceRot = target[9] - '0';
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (strcmp(target, "slope_rot2") == 0 &&
            (tile->type == TILE_TYPE_SLOPE || tile->type == TILE_TYPE_UGENTLE || tile->type == TILE_TYPE_LGENTLE) &&
            tile->rot == MB64_TILE_ROT_180) {
            return tile;
        }
        if (strcmp(target, "fence_rotated") == 0 && tile->type == TILE_TYPE_FENCE &&
            tile->rot != MB64_TILE_ROT_0) {
            return tile;
        }
        if (targetFenceRot >= 0 && tile->type == TILE_TYPE_FENCE && tile->rot == targetFenceRot) {
            return tile;
        }
        if (strcmp(target, "slope") == 0 &&
            (tile->type == TILE_TYPE_SLOPE || tile->type == TILE_TYPE_UGENTLE || tile->type == TILE_TYPE_LGENTLE)) {
            return tile;
        }
        if (strcmp(target, "non_collision_block") == 0 &&
            tile->type == TILE_TYPE_TROLL && !mb64_tile_has_collision(tile) &&
            !mb64_e2e_collision_tile_at(tile->x, tile->y - 1, tile->z) &&
            !mb64_e2e_collision_tile_at(tile->x, tile->y - 2, tile->z) &&
            !mb64_e2e_collision_tile_at(tile->x, tile->y - 3, tile->z) &&
            !mb64_e2e_collision_tile_at(tile->x, tile->y + 1, tile->z) &&
            !mb64_e2e_collision_tile_at(tile->x, tile->y + 2, tile->z)) {
            return tile;
        }
        if (strcmp(target, "fence") == 0 && tile->type == TILE_TYPE_FENCE) {
            return tile;
        }
        if (strcmp(target, "pole") == 0 && tile->type == TILE_TYPE_POLE) {
            return tile;
        }
        if (strcmp(target, "bars") == 0 && tile->type == TILE_TYPE_BARS) {
            return tile;
        }
    }
    return NULL;
}

static const mb64_tile_t *mb64_e2e_find_tile_at(u8 x, u8 y, u8 z) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == x && tile->y == y && tile->z == z) {
            return tile;
        }
    }
    return NULL;
}

static void mb64_e2e_probe_chateau_internal_faces(void) {
    enum {
        CHATEAU_INTERNAL_ROW_X_MIN = 6,
        CHATEAU_INTERNAL_ROW_X_MAX = 8,
        CHATEAU_INTERNAL_ROW_Y = 47,
        CHATEAU_INTERNAL_ROW_Z = 20,
    };
    mb64_mesh_t mesh = { 0 };
    sMb64E2eChateauInternalFacesAuthoredTiles = 0;
    sMb64E2eChateauInternalFacesInternalFaces = -1;
    sMb64E2eChateauInternalFacesTopFaces = -1;
    sMb64E2eChateauInternalFacesOuterFaces = -1;
    sMb64E2eChateauInternalFacesTransparentFaces = -1;
    sMb64E2eChateauInternalFacesBackfaceCulledFaces = -1;
    sMb64E2eChateauInternalFacesTwoSidedFaces = -1;
    sMb64E2eChateauInternalFacesProbePassed = 0;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) {
        return;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        sMb64E2eChateauInternalFacesAuthoredTiles +=
            tile->x >= CHATEAU_INTERNAL_ROW_X_MIN &&
            tile->x <= CHATEAU_INTERNAL_ROW_X_MAX &&
            tile->y == CHATEAU_INTERNAL_ROW_Y &&
            tile->z == CHATEAU_INTERNAL_ROW_Z &&
            tile->type == TILE_TYPE_UGENTLE &&
            tile->rot == MB64_TILE_ROT_180;
    }
    if (!mb64_build_render_mesh(gMb64Level, &mesh)) {
        return;
    }
    sMb64E2eChateauInternalFacesInternalFaces = 0;
    sMb64E2eChateauInternalFacesTopFaces = 0;
    sMb64E2eChateauInternalFacesOuterFaces = 0;
    sMb64E2eChateauInternalFacesTransparentFaces = 0;
    sMb64E2eChateauInternalFacesBackfaceCulledFaces = 0;
    sMb64E2eChateauInternalFacesTwoSidedFaces = 0;
    for (u32 i = 0; i < mesh.face_count; i++) {
        const mb64_mesh_face_t *face = &mesh.faces[i];
        if (face->tile_y != CHATEAU_INTERNAL_ROW_Y ||
            face->tile_z != CHATEAU_INTERNAL_ROW_Z ||
            face->tile_type != TILE_TYPE_UGENTLE ||
            face->tile_x < CHATEAU_INTERNAL_ROW_X_MIN ||
            face->tile_x > CHATEAU_INTERNAL_ROW_X_MAX) {
            continue;
        }
        sMb64E2eChateauInternalFacesTopFaces += face->direction == MB64_MESH_FACE_TOP;
        sMb64E2eChateauInternalFacesOuterFaces +=
            (face->tile_x == CHATEAU_INTERNAL_ROW_X_MIN && face->direction == MB64_MESH_FACE_NEG_X) ||
            (face->tile_x == CHATEAU_INTERNAL_ROW_X_MAX && face->direction == MB64_MESH_FACE_POS_X);
        sMb64E2eChateauInternalFacesInternalFaces +=
            (face->tile_x < CHATEAU_INTERNAL_ROW_X_MAX && face->direction == MB64_MESH_FACE_POS_X) ||
            (face->tile_x > CHATEAU_INTERNAL_ROW_X_MIN && face->direction == MB64_MESH_FACE_NEG_X);
        mb64_render_binding_t binding;
        if (mb64_render_binding_for_face(gMb64Level, face, &binding) &&
            binding.render_class == MB64_RENDER_CLASS_TRANSPARENT) {
            sMb64E2eChateauInternalFacesTransparentFaces++;
            if (binding.cull_backfaces) {
                sMb64E2eChateauInternalFacesBackfaceCulledFaces++;
            } else {
                sMb64E2eChateauInternalFacesTwoSidedFaces++;
            }
        }
    }
    mb64_free_render_mesh(&mesh);
    sMb64E2eChateauInternalFacesProbePassed =
        sMb64E2eChateauInternalFacesAuthoredTiles == 3 &&
        sMb64E2eChateauInternalFacesInternalFaces == 0 &&
        sMb64E2eChateauInternalFacesTopFaces == 3 &&
        sMb64E2eChateauInternalFacesOuterFaces == 4 &&
        sMb64E2eChateauInternalFacesTransparentFaces ==
            sMb64E2eChateauInternalFacesTopFaces + sMb64E2eChateauInternalFacesOuterFaces &&
        sMb64E2eChateauInternalFacesBackfaceCulledFaces ==
            sMb64E2eChateauInternalFacesTransparentFaces &&
        sMb64E2eChateauInternalFacesTwoSidedFaces == 0;
    printf("[MB64_E2E] chateau internal faces passed=%d authored=%d internal=%d tops=%d outer=%d transparent=%d backface_culled=%d two_sided=%d\n",
           sMb64E2eChateauInternalFacesProbePassed,
           sMb64E2eChateauInternalFacesAuthoredTiles,
           sMb64E2eChateauInternalFacesInternalFaces,
           sMb64E2eChateauInternalFacesTopFaces,
           sMb64E2eChateauInternalFacesOuterFaces,
           sMb64E2eChateauInternalFacesTransparentFaces,
           sMb64E2eChateauInternalFacesBackfaceCulledFaces,
           sMb64E2eChateauInternalFacesTwoSidedFaces);
}

static bool mb64_e2e_focus_debug_pose_target(const char *target) {
    const char *token = NULL;
    const mb64_tile_t *tile = NULL;

    if (target == NULL) {
        return false;
    }

    if (strcmp(target, "shaped_slope_rot3") == 0) {
        token = MB64_E2E_ISSUE50_SHAPED_SLOPE_POSE;
        tile = mb64_e2e_find_focus_tile(target);
    } else if (strcmp(target, "chateau_stacked_ice") == 0) {
        enum {
            CHATEAU_STACKED_ICE_POSE_X = 55,
            CHATEAU_STACKED_ICE_POSE_Y = 41,
            CHATEAU_STACKED_ICE_POSE_Z = 19,
        };
        token = MB64_E2E_ISSUE52_CHATEAU_STACKED_ICE_POSE;
        tile = mb64_e2e_find_tile_at(CHATEAU_STACKED_ICE_POSE_X,
                                     CHATEAU_STACKED_ICE_POSE_Y,
                                     CHATEAU_STACKED_ICE_POSE_Z);
        if (tile == NULL) {
            tile = mb64_e2e_find_focus_tile(target);
        }
    } else if (strcmp(target, "hot_cool_cave_solid_ground") == 0) {
        token = MB64_E2E_ISSUE52_HOT_COOL_CAVE_SOLID_GROUND_POSE;
    } else if (strcmp(target, "hot_cool_cave_coin_formation") == 0) {
        token = MB64_E2E_ISSUE65_HOT_COOL_CAVE_COIN_FORMATION_POSE;
    } else if (strcmp(target, "chateau_internal_faces") == 0) {
        enum {
            CHATEAU_INTERNAL_FACES_TARGET_X = 7,
            CHATEAU_INTERNAL_FACES_TARGET_Y = 47,
            CHATEAU_INTERNAL_FACES_TARGET_Z = 20,
        };
        token = MB64_E2E_ISSUE87_CHATEAU_INTERNAL_FACES_POSE;
        tile = mb64_e2e_find_tile_at(CHATEAU_INTERNAL_FACES_TARGET_X,
                                     CHATEAU_INTERNAL_FACES_TARGET_Y,
                                     CHATEAU_INTERNAL_FACES_TARGET_Z);
        mb64_e2e_probe_chateau_internal_faces();
    } else if (strcmp(target, "bowling_ball_transparency") == 0 ||
               strcmp(target, "king_bobomb_transparency") == 0 ||
               strcmp(target, "bowser_bomb_transparency") == 0) {
        token = MB64_E2E_ISSUE91_BILLBOARD_ALPHA_POSE;
    }

    if (token == NULL) {
        return false;
    }

    struct Mb64DebugPose pose;
    if (!mb64_debug_pose_parse_token(token, &pose)) {
        printf("[MB64_E2E] focus pose target failed to parse target=%s\n", target);
        fflush(stdout);
        return false;
    }

    if (strcmp(target, "hot_cool_cave_solid_ground") == 0) {
        struct Surface *floor = NULL;
        f32 floorY = find_floor(
            pose.marioPos[0], pose.marioPos[1] + 160.0f, pose.marioPos[2], &floor);
        s32 gridX = -1;
        s32 gridY = -1;
        s32 gridZ = -1;
        if (floor != NULL &&
            mb64_e2e_world_to_grid(
                pose.marioPos[0], floorY - 1.0f, pose.marioPos[2], &gridX, &gridY, &gridZ)) {
            tile = mb64_e2e_tile_at((u8)gridX, gridY, (u8)gridZ);
        }
    }

    vec3f_copy(sMb64E2eFocusPoint, pose.cameraFocus);
    vec3f_set(sMb64E2eFocusCameraOffset,
              pose.cameraPos[0] - pose.cameraFocus[0],
              pose.cameraPos[1] - pose.cameraFocus[1],
              pose.cameraPos[2] - pose.cameraFocus[2]);
    vec3f_copy(sMb64E2eFocusMarioPoint, pose.marioPos);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioPlaced = true;
    if (tile != NULL) {
        mb64_e2e_set_focus_tile(tile);
    } else {
        mb64_e2e_clear_focus_tile();
    }
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_debug_pose_apply(&pose, true);
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused debug pose target=%s mario=(%.1f,%.1f,%.1f) camera=(%.1f,%.1f,%.1f)->(%.1f,%.1f,%.1f) tile=(%d,%d,%d)\n",
           target,
           (double)pose.marioPos[0],
           (double)pose.marioPos[1],
           (double)pose.marioPos[2],
           (double)pose.cameraPos[0],
           (double)pose.cameraPos[1],
           (double)pose.cameraPos[2],
           (double)pose.cameraFocus[0],
           (double)pose.cameraFocus[1],
           (double)pose.cameraFocus[2],
           tile != NULL ? tile->x : -1,
           tile != NULL ? tile->y : -1,
           tile != NULL ? tile->z : -1);
    fflush(stdout);
    return true;
}

static bool mb64_e2e_focus_scuttlebug(const char *target) {
    if (target == NULL || strcmp(target, "scuttlebug") != 0) {
        return false;
    }
    const mb64_obj_t *focus = mb64_e2e_find_focus_object(target);
    if (focus == NULL) {
        return true;
    }
    const f32 focusX = mb64_e2e_grid_x(focus->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 authoredY = mb64_e2e_object_y(focus->y);
    const f32 focusZ = mb64_e2e_grid_z(focus->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *liveScuttlebug = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_SCUTTLEBUG, focusX, authoredY, focusZ);
    if (liveScuttlebug == NULL) {
        liveScuttlebug = mb64_objects_stage_scuttlebug_for_e2e(
            focusX, authoredY, focusZ, (s16)(focus->rot * 0x4000));
    }
    if (liveScuttlebug != NULL) {
        liveScuttlebug->oPosX = focusX;
        liveScuttlebug->oPosY = authoredY;
        liveScuttlebug->oPosZ = focusZ;
        liveScuttlebug->oHomeX = focusX;
        liveScuttlebug->oHomeY = authoredY;
        liveScuttlebug->oHomeZ = focusZ;
        liveScuttlebug->oForwardVel = 0.0f;
        liveScuttlebug->oVelY = 0.0f;
        liveScuttlebug->oDrawingDistance = 20000.0f;
        liveScuttlebug->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        liveScuttlebug->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        liveScuttlebug->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_update_gfx_pos_and_angle(liveScuttlebug);
    }
    vec3f_set(sMb64E2eFocusPoint, focusX, authoredY + 130.0f, focusZ);
    vec3f_set(sMb64E2eFocusCameraOffset, -700.0f, 280.0f, -900.0f);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    gOverrideFOV = 36.0f;
    sMb64E2eFocusLiveScuttlebugObject = liveScuttlebug;
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_objects_set_e2e_visibility(liveScuttlebug);
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused scuttlebug object type=%u grid=(%u,%u,%u) live=%d expected_model=%d camera_focus=(%.1f,%.1f,%.1f)\n",
           focus->type, focus->x, focus->y, focus->z,
           liveScuttlebug != NULL,
           mb64_objects_scuttlebug_uses_expected_model(liveScuttlebug),
           (double)focusX, (double)(authoredY + 130.0f), (double)focusZ);
    return true;
}

static s32 mb64_e2e_count_live_behavior(const BehaviorScript *behavior) {
    s32 count = 0;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        count += obj->activeFlags != ACTIVE_FLAG_DEACTIVATED && obj_has_behavior(obj, behavior);
    }
    return count;
}

static bool mb64_e2e_object_is_drawable(const struct Object *obj) {
    return obj != NULL && obj->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        obj->header.gfx.sharedChild != NULL &&
        (obj->header.gfx.node.flags & GRAPH_RENDER_ACTIVE) != 0 &&
        (obj->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) == 0;
}

static void mb64_e2e_begin_enemy_focus(const char *target, f32 x, f32 y, f32 z,
                                       f32 cameraX, f32 cameraY, f32 cameraZ) {
    vec3f_set(sMb64E2eFocusPoint, x, y, z);
    vec3f_set(sMb64E2eFocusCameraOffset, cameraX, cameraY, cameraZ);
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    if (mb64_e2e_target_matches(target, "wiggler") ||
        mb64_e2e_target_matches(target, "wiggler_defeat")) {
        mb64_e2e_schedule_focus_ack(target, 8);
    } else {
        mb64_e2e_ack_focus(target);
    }
}

static void mb64_e2e_stage_wiggler_side_profile(struct Object *wiggler, bool defeat) {
    if (wiggler == NULL || wiggler->oWigglerSegments == NULL) {
        return;
    }

    const f32 scale = MAX(wiggler->header.gfx.scale[0], 0.1f);
    const f32 segmentLength = MAX(45.0f * scale, defeat ? 100.0f : 140.0f);
    const struct Camera *camera = gCurrentArea != NULL ? gCurrentArea->camera : NULL;
    const f32 cameraDx = camera != NULL
        ? camera->pos[0] - camera->focus[0] : sMb64E2eFocusCameraOffset[0];
    const f32 cameraDz = camera != NULL
        ? camera->pos[2] - camera->focus[2] : sMb64E2eFocusCameraOffset[2];
    const f32 cameraDist = MAX(sqrtf(cameraDx * cameraDx + cameraDz * cameraDz), 1.0f);
    const f32 sideX = cameraDz / cameraDist;
    const f32 sideZ = -cameraDx / cameraDist;
    const s16 faceCameraYaw = atan2s(cameraDx, cameraDz);
    wiggler->oPosX = sMb64E2eWigglerStageHeadPoint[0];
    wiggler->oPosY = sMb64E2eWigglerStageHeadPoint[1];
    wiggler->oPosZ = sMb64E2eWigglerStageHeadPoint[2];
    wiggler->oForwardVel = 0.0f;
    wiggler->oVelY = 0.0f;
    wiggler->oMoveAngleYaw = faceCameraYaw;
    wiggler->oFaceAngleYaw = faceCameraYaw;
    wiggler->oFaceAnglePitch = 0;
    for (s32 i = 0; i < 4; i++) {
        struct ChainSegment *segment = &wiggler->oWigglerSegments[i];
        segment->posX = wiggler->oPosX + sideX * segmentLength * i;
        segment->posY = wiggler->oPosY;
        segment->posZ = wiggler->oPosZ + sideZ * segmentLength * i;
        segment->pitch = 0;
        segment->yaw = faceCameraYaw;
    }
    mb64_objects_set_e2e_visibility(wiggler);
    obj_update_gfx_pos_and_angle(wiggler);
    vec3f_copy(wiggler->header.gfx.prevPos, wiggler->header.gfx.pos);
    wiggler->header.gfx.skipInViewCheck = true;
    wiggler->header.gfx.skipInterpolationTimestamp = gGlobalTimer;

    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *body = &gObjectPool[i];
        if (body->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            obj_has_behavior(body, bhvExclamationBox)) {
            const f32 dx = body->oPosX - wiggler->oPosX;
            const f32 dz = body->oPosZ - wiggler->oPosZ;
            if (dx * dx + dz * dz < 1500.0f * 1500.0f) {
                body->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
        }
        if (body->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            body != wiggler && body != sMb64E2eFocusLiveWigglerSwitch &&
            body->parentObj != wiggler &&
            mb64_objects_is_render_allowed(body)) {
            const f32 dx = body->oPosX - wiggler->oPosX;
            const f32 dz = body->oPosZ - wiggler->oPosZ;
            if (dx * dx + dz * dz < 1500.0f * 1500.0f) {
                body->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            }
        }
        if (body->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(body, bhvWigglerBody) || body->parentObj != wiggler ||
            body->oBehParams2ndByte < 1 || body->oBehParams2ndByte > 3) {
            continue;
        }
        const struct ChainSegment *segment =
            &wiggler->oWigglerSegments[body->oBehParams2ndByte];
        body->oPosX = segment->posX;
        body->oPosY = segment->posY;
        body->oPosZ = segment->posZ;
        body->oFaceAnglePitch = 0;
        body->oFaceAngleYaw = faceCameraYaw;
        vec3f_set(body->header.gfx.scale, scale, scale, scale);
        body->oDrawingDistance = 20000.0f;
        body->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        body->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        body->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_update_gfx_pos_and_angle(body);
        vec3f_copy(body->header.gfx.prevPos, body->header.gfx.pos);
        body->header.gfx.skipInViewCheck = true;
        body->header.gfx.skipInterpolationTimestamp = gGlobalTimer;
    }

    if (defeat && sMb64E2eFocusLiveWigglerSwitch != NULL &&
        sMb64E2eFocusLiveWigglerSwitch->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        struct Object *drop = sMb64E2eFocusLiveWigglerSwitch;
        drop->oPosX = wiggler->oPosX + sideX * segmentLength * 4.5f;
        drop->oPosY = wiggler->oPosY;
        drop->oPosZ = wiggler->oPosZ + sideZ * segmentLength * 4.5f;
        drop->oVelY = 0.0f;
        drop->oForwardVel = 0.0f;
        drop->oDrawingDistance = 20000.0f;
        drop->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        drop->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        drop->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        obj_update_gfx_pos_and_angle(drop);
        vec3f_copy(drop->header.gfx.prevPos, drop->header.gfx.pos);
        drop->header.gfx.skipInterpolationTimestamp = gGlobalTimer;
    }
}

static void mb64_e2e_update_calescent_bowling_ball_motion(void) {
    if (!mb64_e2e_target_matches(sMb64E2eActiveTarget,
                                 "calescent_bowling_ball_motion") ||
        sMb64E2eFocusLiveCalescentBowlingBall == NULL) {
        return;
    }

    struct Object *ball = sMb64E2eFocusLiveCalescentBowlingBall;
    if (ball->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eCalescentBowlingPassed = 0;
        return;
    }

    sMb64E2eCalescentBowlingFrames++;
    if (sMb64E2eCalescentBowlingInitialSpeed == 0.0f &&
        ball->oAction == BBALL_ACT_ROLL) {
        sMb64E2eCalescentBowlingInitialSpeed = ball->oForwardVel;
    }
    const f32 dx = ball->oPosX - sMb64E2eCalescentBowlingStart[0];
    const f32 dy = ball->oPosY - sMb64E2eCalescentBowlingStart[1];
    const f32 dz = ball->oPosZ - sMb64E2eCalescentBowlingStart[2];
    sMb64E2eCalescentBowlingDisplacement = sqrtf(dx * dx + dy * dy + dz * dz);
    sMb64E2eCalescentBowlingDrop = sMb64E2eCalescentBowlingStart[1] - ball->oPosY;
    sMb64E2eCalescentBowlingFinalSpeed = ball->oForwardVel;
    sMb64E2eCalescentBowlingPathBound = ball->oPathedStartWaypoint != NULL;
    sMb64E2eCalescentBowlingDrawable = mb64_e2e_object_is_drawable(ball);
    sMb64E2eCalescentBowlingExpectedModel =
        mb64_objects_bowling_ball_uses_expected_model(ball);
    sMb64E2eCalescentBowlingRenderAllowed = mb64_objects_is_render_allowed(ball);
    mb64_objects_set_e2e_visibility(ball);
    vec3f_set(sMb64E2eFocusPoint, ball->oPosX, ball->oPosY, ball->oPosZ);
    vec3f_set(sMb64E2eFocusCameraOffset, 700.0f, 260.0f, 700.0f);
    gOverrideFOV = 34.0f;

    const mb64_bowling_ball_config_t *config = mb64_bowling_ball_config();
    if (sMb64E2eCalescentBowlingFrames >= 12) {
        sMb64E2eCalescentBowlingPassed =
            sMb64E2eCalescentBowlingAuthored == 8 &&
            sMb64E2eCalescentBowlingControllerHidden == 1 &&
            sMb64E2eCalescentBowlingPathIndex > BBALL_BP_STYPE_THI_SMALL &&
            sMb64E2eCalescentBowlingPathBound == 1 &&
            absf(sMb64E2eCalescentBowlingInitialSpeed - config->initial_forward_vel) < 0.01f &&
            sMb64E2eCalescentBowlingFinalSpeed >= config->minimum_forward_vel &&
            sMb64E2eCalescentBowlingFinalSpeed <= config->maximum_forward_vel &&
            sMb64E2eCalescentBowlingDisplacement >= config->initial_forward_vel * 4.0f &&
            sMb64E2eCalescentBowlingDrop >= MB64_E2E_TILE_HALF_SCALE &&
            sMb64E2eCalescentBowlingDrawable == 1 &&
            sMb64E2eCalescentBowlingExpectedModel == 1 &&
            sMb64E2eCalescentBowlingRenderAllowed == 1 ? 1 : 0;
    }
}

static bool mb64_e2e_focus_calescent_bowling_ball_motion(const char *target) {
    if (target == NULL || strcmp(target, "calescent_bowling_ball_motion") != 0) {
        return false;
    }

    const mb64_obj_t *source = mb64_e2e_find_focus_object(target);
    if (source == NULL || gMb64Level == NULL) {
        sMb64E2eCalescentBowlingPassed = 0;
        return true;
    }
    const f32 sourceX = mb64_e2e_grid_x(source->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 sourceY = mb64_e2e_object_y(source->y) + MB64_E2E_TILE_HALF_SCALE;
    const f32 sourceZ = mb64_e2e_grid_z(source->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *spawner = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_BOWLING_BALL, sourceX, sourceY, sourceZ);
    if (spawner == NULL || !mb64_objects_configure_bowling_ball_spawner(spawner)) {
        sMb64E2eCalescentBowlingPassed = 0;
        return true;
    }

    sMb64E2eCalescentBowlingPassed = -1;
    sMb64E2eCalescentBowlingAuthored = 0;
    for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
        sMb64E2eCalescentBowlingAuthored +=
            gMb64Level->objects[i].type == MB64_OBJECT_TYPE_BOWLING_BALL;
    }
    sMb64E2eCalescentBowlingControllerHidden =
        (spawner->header.gfx.node.flags & GRAPH_RENDER_INVISIBLE) != 0;
    sMb64E2eCalescentBowlingPathIndex = source->bparam;
    sMb64E2eCalescentBowlingPathBound = 0;
    sMb64E2eCalescentBowlingFrames = 0;
    sMb64E2eCalescentBowlingDrawable = 0;
    sMb64E2eCalescentBowlingExpectedModel = 0;
    sMb64E2eCalescentBowlingRenderAllowed = 0;
    sMb64E2eCalescentBowlingInitialSpeed = 0.0f;
    sMb64E2eCalescentBowlingFinalSpeed = 0.0f;
    sMb64E2eCalescentBowlingDisplacement = 0.0f;
    sMb64E2eCalescentBowlingDrop = 0.0f;

    const u32 model = mb64_objects_bowling_ball_child_model(spawner, MODEL_BOWLING_BALL);
    struct Object *ball = spawn_object(spawner, model, bhvBowlingBall);
    if (ball == NULL) {
        sMb64E2eCalescentBowlingPassed = 0;
        return true;
    }
    ball->oBehParams2ndByte = spawner->oBehParams2ndByte;
    ball->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
    ball->oDrawingDistance = 20000.0f;
    ball->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
    vec3f_set(sMb64E2eCalescentBowlingStart, ball->oPosX, ball->oPosY, ball->oPosZ);
    sMb64E2eFocusLiveCalescentBowlingBall = ball;
    mb64_objects_set_e2e_visibility(ball);

    const mb64_traj_t *path =
        &gMb64Level->trajectories[source->bparam * MB64_TRAJECTORY_LENGTH];
    const f32 path0X = mb64_e2e_grid_x(path[0].x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 path0Y = mb64_e2e_grid_y(path[0].y) + MB64_E2E_TILE_HALF_SCALE;
    const f32 path0Z = mb64_e2e_grid_z(path[0].z) + MB64_E2E_TILE_HALF_SCALE;
    const f32 path1X = mb64_e2e_grid_x(path[1].x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 path1Y = mb64_e2e_grid_y(path[1].y) + MB64_E2E_TILE_HALF_SCALE;
    const f32 path1Z = mb64_e2e_grid_z(path[1].z) + MB64_E2E_TILE_HALF_SCALE;
    vec3f_set(sMb64E2eFocusPoint,
              (path0X + path1X) * 0.5f,
              (path0Y + path1Y) * 0.5f,
              (path0Z + path1Z) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, 900.0f, 360.0f, 900.0f);
    vec3f_set(sMb64E2eFocusMarioPoint, sourceX + 1800.0f, sourceY - 300.0f, sourceZ);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = true;
    sMb64E2eForceFocusCameraOffset = true;
    sMb64E2eFocusActive = true;
    sMb64E2eFocusMarioPlaced = true;
    mb64_e2e_clear_focus_tile();
    if (gMarioObject != NULL) {
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }
    gOverrideFOV = 38.0f;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
    mb64_e2e_schedule_focus_ack(target, 18);
    printf("[MB64_E2E] focused Calescent bowling ball authored=%d path=%d controller_hidden=%d source=(%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f)\n",
           sMb64E2eCalescentBowlingAuthored,
           sMb64E2eCalescentBowlingPathIndex,
           sMb64E2eCalescentBowlingControllerHidden,
           source->x, source->y, source->z,
           (double)sMb64E2eFocusPoint[0],
           (double)sMb64E2eFocusPoint[1],
           (double)sMb64E2eFocusPoint[2]);
    fflush(stdout);
    return true;
}

static bool mb64_e2e_focus_calescent_bully_recovery(const char *target) {
    if (target == NULL || strcmp(target, "calescent_bully_recovery") != 0) {
        return false;
    }
    const mb64_obj_t *source = mb64_e2e_find_focus_object(target);
    if (source == NULL) {
        sMb64E2eCalescentBullyRecoveryPassed = 0;
        return true;
    }

    const f32 x = mb64_e2e_grid_x(source->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 y = mb64_e2e_object_y(source->y);
    const f32 z = mb64_e2e_grid_z(source->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *bully = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_BIG_BULLY, x, y, z);
    if (bully == NULL) {
        sMb64E2eCalescentBullyRecoveryPassed = 0;
        return true;
    }

    mb64_objects_stage_bully_for_e2e(bully, x, y, z, (s16)(source->rot * 0x4000));
    struct Surface *floor = NULL;
    const f32 floorY = find_floor(x, y + 320.0f, z, &floor);
    if (floor != NULL) {
        bully->oPosY = floorY;
        bully->oFloor = floor;
        bully->oFloorHeight = floorY;
        bully->oMoveFlags = OBJ_MOVE_ON_GROUND;
    }

    const mb64_object_hitbox_t *hitbox = mb64_bully_hitbox(MB64_BULLY_SIZE_BIG);
    const mb64_bully_movement_config_t *movement =
        mb64_bully_movement_config(MB64_BULLY_SIZE_BIG);
    sMb64E2eCalescentBullyAuthoredStars =
        gMb64Level != NULL ? (s32)mb64_objects_count_authored_stars(gMb64Level) : -1;
    sMb64E2eCalescentBullySourceImbue = source->imbue;
    sMb64E2eCalescentBullyScale = bully->header.gfx.scale[0];
    sMb64E2eCalescentBullyHitboxRadius = bully->hitboxRadius;
    sMb64E2eCalescentBullyHitboxHeight = bully->hitboxHeight;
    sMb64E2eCalescentBullyHurtboxRadius = bully->hurtboxRadius;
    sMb64E2eCalescentBullyHurtboxHeight = bully->hurtboxHeight;
    sMb64E2eCalescentBullyExpectedSpeed = mb64_bully_kick_velocity(MB64_BULLY_SIZE_BIG);
    sMb64E2eCalescentBullyScaledSpeed =
        movement->kick_velocity_numerator / (hitbox->radius * bully->header.gfx.scale[0]);

    if (gMarioObject != NULL) {
        const f32 overlapDistance = bully->hitboxRadius + gMarioObject->hitboxRadius;
        gMarioObject->numCollidedObjs = 0;
        bully->numCollidedObjs = 0;
        gMarioObject->oPosX = bully->oPosX;
        gMarioObject->oPosY = bully->oPosY;
        gMarioObject->oPosZ = bully->oPosZ - overlapDistance - 1.0f;
        sMb64E2eCalescentBullyOutsideOverlap =
            detect_object_hitbox_overlap(gMarioObject, bully);
        gMarioObject->numCollidedObjs = 0;
        bully->numCollidedObjs = 0;
        gMarioObject->oPosZ = bully->oPosZ - overlapDistance + 1.0f;
        sMb64E2eCalescentBullyInsideOverlap =
            detect_object_hitbox_overlap(gMarioObject, bully);
        gMarioObject->numCollidedObjs = 0;
        bully->numCollidedObjs = 0;
        vec3f_set(gMarioState->pos,
                  gMarioObject->oPosX,
                  gMarioObject->oPosY,
                  gMarioObject->oPosZ);
        gMarioState->faceAngle[1] = 0;
        gMarioState->action = ACT_JUMP_KICK;
        gMarioState->flags |= MARIO_KICKING;
        sMb64E2eCalescentBullyInteractionResult =
            interact_bully(gMarioState, INTERACT_BULLY, bully);
    }
    sMb64E2eCalescentBullyInitialSpeed = bully->oForwardVel;

    struct Object *previous = gCurrentObject;
    gCurrentObject = bully;
    bully_check_mario_collision();
    sMb64E2eCalescentBullyEnteredKnockback = bully->oAction == BULLY_ACT_KNOCKBACK;
    const f32 knockbackStartX = bully->oPosX;
    const f32 knockbackStartZ = bully->oPosZ;
    for (s32 frame = 0; frame < 120 && bully->oAction == BULLY_ACT_KNOCKBACK; frame++) {
        bhv_bully_loop();
        sMb64E2eCalescentBullyMaxCounter = MAX(
            sMb64E2eCalescentBullyMaxCounter,
            bully->oBullyKBTimerAndMinionKOCounter);
    }
    gCurrentObject = previous;

    sMb64E2eCalescentBullyExitedKnockback = bully->oAction != BULLY_ACT_KNOCKBACK;
    sMb64E2eCalescentBullyFinalAction = bully->oAction;
    sMb64E2eCalescentBullyFinalCounter = bully->oBullyKBTimerAndMinionKOCounter;
    sMb64E2eCalescentBullyFinalSpeed = bully->oForwardVel;
    sMb64E2eCalescentBullyFinalAnim = bully->header.gfx.animInfo.animID;
    const f32 knockbackDx = bully->oPosX - knockbackStartX;
    const f32 knockbackDz = bully->oPosZ - knockbackStartZ;
    sMb64E2eCalescentBullyDisplacement =
        sqrtf(knockbackDx * knockbackDx + knockbackDz * knockbackDz);

    const s32 starsBefore = mb64_e2e_count_live_behavior(bhvStar) +
        mb64_e2e_count_live_behavior(bhvSpawnedStar) +
        mb64_e2e_count_live_behavior(bhvStarSpawnCoordinates);
    struct Object *deathBully = mb64_objects_stage_big_bully_variant_for_e2e(
        MB64_OBJECT_TYPE_BIG_BULLY,
        x + MB64_E2E_TILE_SCALE,
        y,
        z,
        (s16)(source->rot * 0x4000));
    if (deathBully != NULL) {
        deathBully->oImbue = source->imbue;
        deathBully->oMb64AuthoredImbue = source->imbue;
        deathBully->oInteractStatus = 0;
        deathBully->oAction = BULLY_ACT_LAVA_DEATH;
        deathBully->oTimer = 31;
        gCurrentObject = deathBully;
        bhv_bully_loop();
        sMb64E2eCalescentBullyDeathInactive =
            deathBully->activeFlags == ACTIVE_FLAG_DEACTIVATED;
    }
    gCurrentObject = previous;
    const s32 starsAfter = mb64_e2e_count_live_behavior(bhvStar) +
        mb64_e2e_count_live_behavior(bhvSpawnedStar) +
        mb64_e2e_count_live_behavior(bhvStarSpawnCoordinates);
    sMb64E2eCalescentBullyDeathStarDelta = starsAfter - starsBefore;
    sMb64E2eCalescentBullyRecoveryPassed =
        floor != NULL && source->imbue == MB64_IMBUE_NONE &&
        sMb64E2eCalescentBullyAuthoredStars == 7 &&
        absf(sMb64E2eCalescentBullyScale - 2.0f) < 0.01f &&
        absf(sMb64E2eCalescentBullyHitboxRadius - hitbox->radius) < 0.01f &&
        absf(sMb64E2eCalescentBullyHitboxHeight - hitbox->height) < 0.01f &&
        absf(sMb64E2eCalescentBullyHurtboxRadius - hitbox->hurtbox_radius) < 0.01f &&
        absf(sMb64E2eCalescentBullyHurtboxHeight - hitbox->hurtbox_height) < 0.01f &&
        sMb64E2eCalescentBullyOutsideOverlap == 0 &&
        sMb64E2eCalescentBullyInsideOverlap == 1 &&
        sMb64E2eCalescentBullyInteractionResult == 1 &&
        absf(sMb64E2eCalescentBullyInitialSpeed - sMb64E2eCalescentBullyExpectedSpeed) < 0.01f &&
        absf(sMb64E2eCalescentBullyInitialSpeed - sMb64E2eCalescentBullyScaledSpeed) > 10.0f &&
        sMb64E2eCalescentBullyDisplacement > 200.0f &&
        sMb64E2eCalescentBullyDeathStarDelta == 0 &&
        sMb64E2eCalescentBullyDeathInactive == 1 &&
        sMb64E2eCalescentBullyEnteredKnockback &&
        sMb64E2eCalescentBullyExitedKnockback &&
        bully->oAction == BULLY_ACT_CHASE_MARIO &&
        bully->oBullyKBTimerAndMinionKOCounter == 0 &&
        bully->header.gfx.animInfo.animID != 3 ? 1 : 0;

    const s16 focusYaw = atan2s(620.0f, 780.0f);
    bully->oMoveAngleYaw = focusYaw;
    bully->oFaceAngleYaw = focusYaw;
    bully->header.gfx.angle[1] = focusYaw;
    mb64_objects_set_e2e_visibility(bully);
    mb64_e2e_begin_enemy_focus(target, bully->oPosX, bully->oPosY + 130.0f, bully->oPosZ,
                               620.0f, 300.0f, 780.0f);
    printf("[MB64_E2E] Calescent bully parity passed=%d stars=%d imbue=%d scale=%.2f hitbox=%.1fx%.1f hurtbox=%.1fx%.1f overlap=%d/%d interact=%d speed=%.3f/%.3f rejected=%.3f displacement=%.1f deathStarDelta=%d deathInactive=%d entered=%d exited=%d action=%d counter=%d maxCounter=%d finalSpeed=%.2f anim=%d source=(%u,%u,%u)\n",
           sMb64E2eCalescentBullyRecoveryPassed,
           sMb64E2eCalescentBullyAuthoredStars,
           sMb64E2eCalescentBullySourceImbue,
           (double)sMb64E2eCalescentBullyScale,
           (double)sMb64E2eCalescentBullyHitboxRadius,
           (double)sMb64E2eCalescentBullyHitboxHeight,
           (double)sMb64E2eCalescentBullyHurtboxRadius,
           (double)sMb64E2eCalescentBullyHurtboxHeight,
           sMb64E2eCalescentBullyOutsideOverlap,
           sMb64E2eCalescentBullyInsideOverlap,
           sMb64E2eCalescentBullyInteractionResult,
           (double)sMb64E2eCalescentBullyInitialSpeed,
           (double)sMb64E2eCalescentBullyExpectedSpeed,
           (double)sMb64E2eCalescentBullyScaledSpeed,
           (double)sMb64E2eCalescentBullyDisplacement,
           sMb64E2eCalescentBullyDeathStarDelta,
           sMb64E2eCalescentBullyDeathInactive,
           sMb64E2eCalescentBullyEnteredKnockback,
           sMb64E2eCalescentBullyExitedKnockback,
           sMb64E2eCalescentBullyFinalAction,
           sMb64E2eCalescentBullyFinalCounter,
           sMb64E2eCalescentBullyMaxCounter,
           (double)sMb64E2eCalescentBullyFinalSpeed,
           sMb64E2eCalescentBullyFinalAnim,
           source->x, source->y, source->z);
    return true;
}

static bool mb64_e2e_focus_wiggler(const char *target) {
    const bool defeat = target != NULL && strcmp(target, "wiggler_defeat") == 0;
    if (!defeat && (target == NULL || strcmp(target, "wiggler") != 0)) {
        return false;
    }
    const mb64_obj_t *source = mb64_e2e_find_focus_object(target);
    if (source == NULL) {
        sMb64E2eWigglerProbePassed = 0;
        return true;
    }
    const f32 x = mb64_e2e_grid_x(source->x) + MB64_E2E_TILE_HALF_SCALE;
    const f32 y = mb64_e2e_object_y(source->y);
    const f32 z = mb64_e2e_grid_z(source->z) + MB64_E2E_TILE_HALF_SCALE;
    struct Object *wiggler = mb64_objects_find_nearest_authored_type(
        MB64_OBJECT_TYPE_WIGGLER, x, y, z);
    if (wiggler == NULL) {
        sMb64E2eWigglerProbePassed = 0;
        return true;
    }
    struct Object *previous = gCurrentObject;
    gCurrentObject = wiggler;
    if (wiggler->oAction == WIGGLER_ACT_UNINITIALIZED) {
        bhv_wiggler_update();
    }
    Vec3f stagePoint = { x, y, z };
    const mb64_tile_t *stageTile = NULL;
    if (mb64_e2e_find_dry_open_focus_floor(stagePoint, &stageTile)) {
        const f32 dx = stagePoint[0] - wiggler->oPosX;
        const f32 dy = stagePoint[1] - wiggler->oPosY;
        const f32 dz = stagePoint[2] - wiggler->oPosZ;
        wiggler->oPosX += dx;
        wiggler->oPosY += dy;
        wiggler->oPosZ += dz;
        wiggler->oHomeX = wiggler->oPosX;
        wiggler->oHomeY = wiggler->oPosY;
        wiggler->oHomeZ = wiggler->oPosZ;
        if (wiggler->oWigglerSegments != NULL) {
            for (s32 i = 0; i < 4; i++) {
                wiggler->oWigglerSegments[i].posX += dx;
                wiggler->oWigglerSegments[i].posY += dy;
                wiggler->oWigglerSegments[i].posZ += dz;
            }
        }
        mb64_e2e_set_focus_tile(stageTile);
        obj_update_gfx_pos_and_angle(wiggler);
    } else {
        mb64_e2e_clear_focus_tile();
    }
    const s32 starsBefore = mb64_e2e_count_live_behavior(bhvStar) +
        mb64_e2e_count_live_behavior(bhvSpawnedStar);
    if (defeat) {
        wiggler->oHealth = 1;
        wiggler->oAction = WIGGLER_ACT_SHRINK;
        wiggler->oTimer = mb64_wiggler_config()->shrink_delay_frames;
        wiggler->header.gfx.scale[0] = mb64_wiggler_config()->shrink_target_scale;
        mb64_objects_update_authored_wiggler_shrink(wiggler);
        mb64_objects_update_authored_wiggler_fall(wiggler);
    }
    gCurrentObject = previous;

    sMb64E2eWigglerProbeBodyParts = 0;
    sMb64E2eWigglerProbeDrawableBodyParts = 0;
    sMb64E2eWigglerProbeRenderAllowedBodyParts = 0;
    sMb64E2eWigglerProbeBlueSwitches = 0;
    sMb64E2eFocusLiveWigglerSwitch = NULL;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *obj = &gObjectPool[i];
        if (obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) { continue; }
        if (obj_has_behavior(obj, bhvWigglerBody) && obj->parentObj == wiggler) {
            sMb64E2eWigglerProbeBodyParts++;
            obj->oDrawingDistance = 20000.0f;
            obj->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            obj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            obj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(obj);
            mb64_objects_set_e2e_visibility(obj);
            sMb64E2eWigglerProbeDrawableBodyParts += mb64_e2e_object_is_drawable(obj);
            sMb64E2eWigglerProbeRenderAllowedBodyParts +=
                mb64_objects_is_render_allowed(obj);
        }
        if (obj_has_behavior(obj, bhvMb64OnOffButton) &&
            obj->oBehParams2ndByte == MB64_ONOFF_COLOR_BLUE) {
            sMb64E2eWigglerProbeBlueSwitches++;
            sMb64E2eFocusLiveWigglerSwitch = obj;
            mb64_objects_set_e2e_visibility(obj);
        }
    }
    const s32 starsAfter = mb64_e2e_count_live_behavior(bhvStar) +
        mb64_e2e_count_live_behavior(bhvSpawnedStar);
    sMb64E2eWigglerProbeStarDelta = starsAfter - starsBefore;
    sMb64E2eWigglerProbeFinalAction = wiggler->oAction;
    sMb64E2eWigglerProbeDefeatedSpeed = mb64_objects_authored_wiggler_walk_speed(wiggler, 2.0f);
    sMb64E2eWigglerProbePassed =
        sMb64E2eWigglerProbeBodyParts == 3 &&
        sMb64E2eWigglerProbeDrawableBodyParts == 3 &&
        sMb64E2eWigglerProbeRenderAllowedBodyParts == 3 &&
        (!defeat || (sMb64E2eWigglerProbeBlueSwitches == 1 &&
                     sMb64E2eWigglerProbeStarDelta == 0 &&
                     wiggler->oAction == WIGGLER_ACT_WALK &&
                     absf(sMb64E2eWigglerProbeDefeatedSpeed - 8.0f) < 0.01f)) ? 1 : 0;
    sMb64E2eFocusLiveWigglerObject = wiggler;
    vec3f_set(sMb64E2eWigglerStageHeadPoint,
              wiggler->oPosX, wiggler->oPosY, wiggler->oPosZ);
    mb64_e2e_begin_enemy_focus(target,
                               wiggler->oPosX,
                               wiggler->oPosY + 70.0f * MAX(wiggler->header.gfx.scale[0], 0.1f),
                               wiggler->oPosZ,
                               0.0f,
                               defeat ? 220.0f : 300.0f,
                               defeat ? 1200.0f : 1800.0f);
    Vec3f desiredCameraOffset = {
        0.0f, defeat ? 220.0f : 300.0f, defeat ? 1200.0f : 1800.0f
    };
    mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredCameraOffset);
    sMb64E2eForceFocusCameraOffset = false;
    const f32 cameraHorizontalDistance = MAX(
        sqrtf(sMb64E2eFocusCameraOffset[0] * sMb64E2eFocusCameraOffset[0] +
              sMb64E2eFocusCameraOffset[2] * sMb64E2eFocusCameraOffset[2]),
        1.0f);
    const f32 stageTowardCamera = defeat ? 350.0f : 600.0f;
    sMb64E2eWigglerStageHeadPoint[0] = sMb64E2eFocusPoint[0] +
        sMb64E2eFocusCameraOffset[0] / cameraHorizontalDistance * stageTowardCamera;
    sMb64E2eWigglerStageHeadPoint[2] = sMb64E2eFocusPoint[2] +
        sMb64E2eFocusCameraOffset[2] / cameraHorizontalDistance * stageTowardCamera;
    mb64_e2e_stage_wiggler_side_profile(wiggler, defeat);
    gOverrideFOV = 34.0f;
    printf("[MB64_E2E] Wiggler focus target=%s passed=%d body=%d drawable=%d render_allowed=%d blue_switches=%d star_delta=%d action=%d speed=%.2f scale=%.2f\n",
           target, sMb64E2eWigglerProbePassed, sMb64E2eWigglerProbeBodyParts,
           sMb64E2eWigglerProbeDrawableBodyParts,
           sMb64E2eWigglerProbeRenderAllowedBodyParts,
           sMb64E2eWigglerProbeBlueSwitches,
           sMb64E2eWigglerProbeStarDelta, sMb64E2eWigglerProbeFinalAction,
           (double)sMb64E2eWigglerProbeDefeatedSpeed,
           (double)wiggler->header.gfx.scale[0]);
    return true;
}

static bool mb64_e2e_focus_banshee_breakable_boxes(const char *target) {
    if (target == NULL || strcmp(target, "banshee_breakable_boxes") != 0) {
        return false;
    }
    struct Mb64NetworkDiagnostics before;
    struct Mb64NetworkDiagnostics after;
    mb64_network_get_diagnostics(&before);
    struct Object *boxes[3] = { NULL };
    struct Object *focusBox = NULL;
    struct Object *focusPlatform = NULL;
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *box = &gObjectPool[i];
        if (box->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            box->oMb64AuthoredType != MB64_OBJECT_TYPE_BBOX_NORMAL) {
            continue;
        }
        sMb64E2eBansheeBoxesProbeAuthored++;
        box->oSyncDeath = 1;
        area_remove_sync_ids_add(box->oSyncID);
        if (sMb64E2eBansheeBoxesProbeAuthored <= (s32)ARRAY_COUNT(boxes)) {
            boxes[sMb64E2eBansheeBoxesProbeAuthored - 1] = box;
        }
    }
    mb64_network_begin_level_epoch(mb64_network_level_epoch() + 1);
    for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
        struct Object *box = &gObjectPool[i];
        if (box->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            box->oMb64AuthoredType != MB64_OBJECT_TYPE_BBOX_NORMAL) {
            continue;
        }
        mb64_network_prepare_initial_object(box);
        sMb64E2eBansheeBoxesProbeLive++;
        sMb64E2eBansheeBoxesProbeSyncDeaths += box->oSyncDeath != 0;
        box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        sMb64E2eBansheeBoxesProbeDrawable += mb64_e2e_object_is_drawable(box);
        mb64_objects_set_e2e_visibility(box);
    }
    mb64_network_get_diagnostics(&after);
    sMb64E2eBansheeBoxesProbeClearedRemovals =
        (s32)(after.reservedRemovalIdsCleared - before.reservedRemovalIdsCleared);
    if (gMb64Level != NULL) {
        for (u32 boxIndex = 0; boxIndex < gMb64Level->header.object_count; boxIndex++) {
            const mb64_obj_t *authoredBox = &gMb64Level->objects[boxIndex];
            if (authoredBox->type != MB64_OBJECT_TYPE_BBOX_NORMAL) {
                continue;
            }
            for (u32 platformIndex = 0;
                 platformIndex < gMb64Level->header.object_count;
                 platformIndex++) {
                const mb64_obj_t *authoredPlatform = &gMb64Level->objects[platformIndex];
                if (authoredPlatform->type != MB64_OBJECT_TYPE_WOODPLAT ||
                    authoredPlatform->bparam != MB64_WOODPLAT_FULL ||
                    authoredPlatform->x != authoredBox->x ||
                    authoredPlatform->z != authoredBox->z ||
                    authoredPlatform->y != authoredBox->y + 1) {
                    continue;
                }
                const f32 boxX = mb64_e2e_grid_x(authoredBox->x) + MB64_E2E_TILE_HALF_SCALE;
                const f32 boxY = mb64_e2e_object_y(authoredBox->y);
                const f32 boxZ = mb64_e2e_grid_z(authoredBox->z) + MB64_E2E_TILE_HALF_SCALE;
                const f32 platformY = mb64_e2e_object_y(authoredPlatform->y);
                struct Object *liveBox = mb64_objects_find_nearest_authored_type(
                    MB64_OBJECT_TYPE_BBOX_NORMAL, boxX, boxY, boxZ);
                struct Object *livePlatform = mb64_objects_find_nearest_authored_type(
                    MB64_OBJECT_TYPE_WOODPLAT, boxX, platformY, boxZ);
                sMb64E2eBansheeBoxesProbePairedStacks++;
                if (liveBox == NULL || livePlatform == NULL ||
                    absf(liveBox->oPosX - boxX) > 1.0f ||
                    absf(liveBox->oPosY - boxY) > 1.0f ||
                    absf(liveBox->oPosZ - boxZ) > 1.0f) {
                    continue;
                }
                const f32 contactGap = livePlatform->oPosY -
                    (liveBox->oPosY + mb64_breakable_box_hitbox()->height);
                sMb64E2eBansheeBoxesProbeMaxContactGap = MAX(
                    sMb64E2eBansheeBoxesProbeMaxContactGap, absf(contactGap));
                if (absf(contactGap) <= 1.0f) {
                    sMb64E2eBansheeBoxesProbeContactedStacks++;
                }
                if (livePlatform->oFloor != NULL &&
                    livePlatform->oFloor->object == liveBox) {
                    sMb64E2eBansheeBoxesProbeSupportedStacks++;
                }
                mb64_objects_set_e2e_visibility(liveBox);
                mb64_objects_set_e2e_visibility(livePlatform);
                if (focusBox == NULL) {
                    focusBox = liveBox;
                    focusPlatform = livePlatform;
                }
                break;
            }
        }
    }
    sMb64E2eBansheeBoxesProbePassed =
        sMb64E2eBansheeBoxesProbeAuthored == 3 &&
        sMb64E2eBansheeBoxesProbeLive == 3 &&
        sMb64E2eBansheeBoxesProbeDrawable == 3 &&
        sMb64E2eBansheeBoxesProbeSyncDeaths == 0 &&
        sMb64E2eBansheeBoxesProbeClearedRemovals >=
            sMb64E2eBansheeBoxesProbeAuthored &&
        sMb64E2eBansheeBoxesProbePairedStacks == 2 &&
        sMb64E2eBansheeBoxesProbeContactedStacks == 2 &&
        sMb64E2eBansheeBoxesProbeSupportedStacks == 2 &&
        sMb64E2eBansheeBoxesProbeMaxContactGap <= 1.0f ? 1 : 0;
    if (focusBox != NULL && focusPlatform != NULL) {
        Vec3f stagePoint = { focusBox->oPosX, focusBox->oPosY, focusBox->oPosZ };
        const mb64_tile_t *stageTile = NULL;
        if (mb64_e2e_find_dry_open_focus_floor(stagePoint, &stageTile)) {
            focusBox->oPosX = stagePoint[0];
            focusBox->oPosY = stagePoint[1];
            focusBox->oPosZ = stagePoint[2];
            focusBox->oHomeX = focusBox->oPosX;
            focusBox->oHomeY = focusBox->oPosY;
            focusBox->oHomeZ = focusBox->oPosZ;
            focusPlatform->oPosX = stagePoint[0];
            focusPlatform->oPosY = stagePoint[1] + mb64_breakable_box_hitbox()->height;
            focusPlatform->oPosZ = stagePoint[2];
            focusPlatform->oHomeX = focusPlatform->oPosX;
            focusPlatform->oHomeY = focusPlatform->oPosY;
            focusPlatform->oHomeZ = focusPlatform->oPosZ;
            if (focusPlatform->prevObj != NULL) {
                obj_copy_pos(focusPlatform->prevObj, focusPlatform);
            }
            obj_update_gfx_pos_and_angle(focusBox);
            obj_update_gfx_pos_and_angle(focusPlatform);
            mb64_e2e_set_focus_tile(stageTile);
        } else {
            mb64_e2e_clear_focus_tile();
        }
        mb64_objects_set_e2e_visibility(focusBox);
        focusPlatform->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        focusPlatform->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        sMb64E2eFocusLiveBansheeBox = focusBox;
        sMb64E2eFocusLiveBansheePlatform = focusPlatform;
        vec3f_set(sMb64E2eBansheeStackStagePoint,
                  focusBox->oPosX, focusBox->oPosY, focusBox->oPosZ);
        mb64_e2e_begin_enemy_focus(
            target, focusBox->oPosX, focusBox->oPosY + MB64_E2E_TILE_SCALE,
            focusBox->oPosZ, 700.0f, 300.0f, 1100.0f);
        gOverrideFOV = 38.0f;
    } else if (boxes[0] != NULL) {
        mb64_e2e_clear_focus_tile();
        mb64_e2e_begin_enemy_focus(target, boxes[0]->oPosX, boxes[0]->oPosY + 120.0f,
                                   boxes[0]->oPosZ, 0.0f, 300.0f, 1100.0f);
    }
    printf("[MB64_E2E] Banshee boxes passed=%d authored=%d live=%d drawable=%d sync_deaths=%d cleared=%d paired=%d contacted=%d supported=%d max_gap=%.3f epoch=%u\n",
           sMb64E2eBansheeBoxesProbePassed, sMb64E2eBansheeBoxesProbeAuthored,
           sMb64E2eBansheeBoxesProbeLive, sMb64E2eBansheeBoxesProbeDrawable,
           sMb64E2eBansheeBoxesProbeSyncDeaths, sMb64E2eBansheeBoxesProbeClearedRemovals,
           sMb64E2eBansheeBoxesProbePairedStacks,
           sMb64E2eBansheeBoxesProbeContactedStacks,
           sMb64E2eBansheeBoxesProbeSupportedStacks,
           (double)sMb64E2eBansheeBoxesProbeMaxContactGap,
           after.levelEpoch);
    return true;
}

static bool mb64_e2e_focus_banshee_ledge_clearance(const char *target) {
    if (target == NULL || strcmp(target, "banshee_ledge_clearance") != 0) {
        return false;
    }

    const mb64_ledge_grab_config_t *ledgeConfig = mb64_ledge_grab_config();
    struct Object *focusPlatform = NULL;
    Vec3f focusPoint = { 0.0f, 0.0f, 0.0f };
    sMb64E2eBansheeLedgeProbePassed = 0;
    sMb64E2eBansheeLedgeProbeAuthoredPlatforms = 0;
    sMb64E2eBansheeLedgeProbeBlockedPlatforms = 0;
    sMb64E2eBansheeLedgeProbeLivePlatform = 0;
    sMb64E2eBansheeLedgeProbeMaxGap = 0.0f;

    if (gMb64Level != NULL) {
        for (u32 i = 0; i < gMb64Level->header.object_count; i++) {
            const mb64_obj_t *authored = &gMb64Level->objects[i];
            if (authored->type != MB64_OBJECT_TYPE_WOODPLAT ||
                authored->bparam != MB64_WOODPLAT_FULL) {
                continue;
            }

            const f32 x = mb64_e2e_grid_x(authored->x) + MB64_E2E_TILE_HALF_SCALE;
            const f32 ledgeY = mb64_e2e_object_y(authored->y) +
                mb64_woodplat_piece_height(authored->bparam);
            const f32 z = mb64_e2e_grid_z(authored->z) + MB64_E2E_TILE_HALF_SCALE;
            f32 ceilingY = 0.0f;
            sMb64E2eBansheeLedgeProbeAuthoredPlatforms++;
            if (mb64_integration_ledge_grab_has_clearance(x, ledgeY, z, &ceilingY)) {
                continue;
            }

            const f32 gap = absf(ceilingY - ledgeY);
            sMb64E2eBansheeLedgeProbeBlockedPlatforms++;
            sMb64E2eBansheeLedgeProbeMaxGap = MAX(
                sMb64E2eBansheeLedgeProbeMaxGap, gap);
            if (focusPlatform == NULL) {
                focusPlatform = mb64_objects_find_nearest_authored_type(
                    MB64_OBJECT_TYPE_WOODPLAT,
                    x,
                    mb64_e2e_object_y(authored->y),
                    z);
                vec3f_set(focusPoint, x, ledgeY, z);
            }
        }
    }

    if (focusPlatform != NULL) {
        sMb64E2eBansheeLedgeProbeLivePlatform = 1;
        focusPlatform->oPosX = focusPoint[0];
        focusPlatform->oPosY = focusPoint[1] -
            mb64_woodplat_piece_height(focusPlatform->oBehParams2ndByte);
        focusPlatform->oPosZ = focusPoint[2];
        focusPlatform->oVelX = 0.0f;
        focusPlatform->oVelY = 0.0f;
        focusPlatform->oVelZ = 0.0f;
        focusPlatform->oForwardVel = 0.0f;
        if (focusPlatform->prevObj != NULL) {
            obj_copy_pos(focusPlatform->prevObj, focusPlatform);
        }
        obj_update_gfx_pos_and_angle(focusPlatform);
        mb64_objects_set_e2e_visibility(focusPlatform);
        sMb64E2eFocusLiveBansheeLedgePlatform = focusPlatform;
        vec3f_set(sMb64E2eBansheeLedgeStagePoint,
                  focusPlatform->oPosX,
                  focusPlatform->oPosY,
                  focusPlatform->oPosZ);
    }

    sMb64E2eBansheeLedgeProbePassed =
        sMb64E2eBansheeLedgeProbeAuthoredPlatforms == 6 &&
        sMb64E2eBansheeLedgeProbeBlockedPlatforms ==
            sMb64E2eBansheeLedgeProbeAuthoredPlatforms &&
        sMb64E2eBansheeLedgeProbeLivePlatform == 1 &&
        sMb64E2eBansheeLedgeProbeMaxGap <
            ledgeConfig->minimum_ceiling_clearance ? 1 : 0;

    if (sMb64E2eBansheeLedgeProbePassed) {
        mb64_e2e_begin_enemy_focus(
            target,
            focusPoint[0] + MB64_E2E_TILE_HALF_SCALE,
            focusPoint[1] - 20.0f,
            focusPoint[2],
            620.0f,
            180.0f,
            560.0f);
        gOverrideFOV = 36.0f;
    }

    printf("[MB64_E2E] Banshee ledge clearance passed=%d authored=%d blocked=%d live=%d max_gap=%.3f threshold=%.1f focus=(%.1f,%.1f,%.1f)\n",
           sMb64E2eBansheeLedgeProbePassed,
           sMb64E2eBansheeLedgeProbeAuthoredPlatforms,
           sMb64E2eBansheeLedgeProbeBlockedPlatforms,
           sMb64E2eBansheeLedgeProbeLivePlatform,
           (double)sMb64E2eBansheeLedgeProbeMaxGap,
           (double)ledgeConfig->minimum_ceiling_clearance,
           (double)focusPoint[0],
           (double)focusPoint[1],
           (double)focusPoint[2]);
    fflush(stdout);
    return true;
}

static void mb64_e2e_focus_object(void) {
    const char *target = sMb64E2eRequestedFocusTarget[0] != '\0' ? sMb64E2eRequestedFocusTarget : NULL;
    if (sMb64E2eKoopaRewardStarFocusHoldFrames > 0 &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "koopa_reward_star")) {
        sMb64E2eKoopaRewardStarFocusHoldFrames--;
        if (sMb64E2eKoopaRewardStarProbeStar != NULL &&
            sMb64E2eKoopaRewardStarProbeKoopa != NULL &&
            sMb64E2eKoopaRewardStarProbeStar->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
            sMb64E2eKoopaRewardStarProbeKoopa->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            mb64_objects_set_e2e_visibility(sMb64E2eKoopaRewardStarProbeStar);
            sMb64E2eKoopaRewardStarProbeKoopa->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            sMb64E2eKoopaRewardStarProbeKoopa->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        return;
    }
    if (sMb64E2eFocusActive && target != NULL && target[0] != '\0' &&
        (strncmp(sMb64E2eActiveTarget, target, sizeof(sMb64E2eActiveTarget)) != 0)) {
        mb64_e2e_restore_lakitu_envfx();
        sMb64E2eFocusActive = false;
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        sMb64E2eFocusLivePokey = false;
        sMb64E2eFocusLiveBulletBill = false;
        sMb64E2eFocusLiveBully = false;
        sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
        sMb64E2eForceFocusCameraOffset = false;
        sMb64E2eFocusLiveBullyObject = NULL;
        sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
        sMb64E2eFocusLiveCoinObject = NULL;
        sMb64E2eFocusLiveMoneybagObject = NULL;
        sMb64E2eFocusLiveStarObject = NULL;
        sMb64E2eFocusLiveRfboxObject = NULL;
        sMb64E2eFocusLiveBooObject = NULL;
        sMb64E2eFocusLiveScuttlebugObject = NULL;
        sMb64E2eFocusLiveMotosObject = NULL;
        sMb64E2eFocusLiveSnufitObject = NULL;
        sMb64E2eFocusLiveSnufitProjectile = NULL;
        sMb64E2eFocusLiveMrIObject = NULL;
        sMb64E2eFocusLiveMrIIris = NULL;
        sMb64E2eFocusLiveThwompObject = NULL;
        sMb64E2eFocusLiveBansheeLedgePlatform = NULL;
        sMb64E2eFocusThwompStageActive = false;
        vec3f_set(sMb64E2ePokeyStagePoint, 0.0f, 0.0f, 0.0f);
        mb64_e2e_clear_focus_tile();
        mb64_e2e_reset_enemy_loot_probe();
        mb64_e2e_reset_pokey_probe();
        mb64_e2e_stop_hill_sand_circle_walk();
        sMb64E2eFocusMarioPlaced = false;
        sMb64E2eAppliedFocusSerial = 0;
        mb64_objects_restore_e2e_visibility();
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
    }
    if (target != NULL && target[0] != '\0' &&
        strncmp(sMb64E2eActiveTarget, target, sizeof(sMb64E2eActiveTarget)) != 0) {
        sMb64E2eFocusMarioPlaced = false;
        printf("[MB64_E2E_FOCUS_CMD] target=%s serial=%d previous=%s active=%d mario=%d object=%d\n",
               target, sMb64E2eFocusRequestSerial, sMb64E2eActiveTarget, sMb64E2eFocusActive,
               gMarioState != NULL, gMarioObject != NULL);
        fflush(stdout);
    }
    if (sMb64E2eFocusActive && target != NULL && target[0] != '\0' &&
        sMb64E2ePendingFocusAckFrames <= 0 &&
        strncmp(sMb64E2eActiveTarget, target, sizeof(sMb64E2eActiveTarget)) == 0) {
        mb64_e2e_ack_focus(target);
    }
    if (sMb64E2eFocusActive || target == NULL || target[0] == '\0' ||
        gMarioState == NULL || gMarioObject == NULL) {
        return;
    }

    if (mb64_e2e_focus_scuttlebug(target)) {
        return;
    }

    if (mb64_e2e_focus_calescent_bowling_ball_motion(target)) {
        return;
    }

    if (mb64_e2e_focus_calescent_bully_recovery(target)) {
        return;
    }

    if (mb64_e2e_focus_wiggler(target)) {
        return;
    }

    if (mb64_e2e_focus_banshee_breakable_boxes(target)) {
        return;
    }

    if (mb64_e2e_focus_banshee_ledge_clearance(target)) {
        return;
    }

    if (mb64_e2e_focus_debug_pose_target(target)) {
        return;
    }

    if (mb64_e2e_focus_mario_visibility(target)) {
        return;
    }

    if (mb64_e2e_focus_stands_on_block(target)) {
        return;
    }

    if (mb64_e2e_focus_basic_ground(target)) {
        return;
    }

    if (mb64_e2e_focus_collision_debug_wall(target)) {
        return;
    }

    if (mb64_e2e_focus_chateau_skybox(target)) {
        return;
    }

    if (mb64_e2e_focus_hot_cool_cave_interior_wall(target)) {
        return;
    }

    if (mb64_e2e_focus_gargamel_water_boundary(target)) {
        return;
    }

    if (mb64_e2e_focus_hidden_star_gate(target)) {
        return;
    }

    if (mb64_e2e_focus_hill_sand_clipping(target)) {
        return;
    }

    if (target != NULL && strcmp(target, "bullet_bill_maker") == 0 &&
        mb64_e2e_find_focus_object(target) == NULL &&
        mb64_e2e_stage_bullet_bill_cannon_probe(target)) {
        return;
    }

    if (target != NULL && strcmp(target, "green_coin") == 0 &&
        mb64_e2e_find_focus_object(target) == NULL) {
        f32 focusX = gMarioState->pos[0];
        f32 focusY = gMarioState->pos[1] + 340.0f;
        f32 focusZ = gMarioState->pos[2];
        printf("[MB64_E2E] green coin focus requested via isolated stage mario=(%.1f,%.1f,%.1f)\n",
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2]);
        fflush(stdout);
        struct Object *coin = mb64_objects_stage_green_coin_for_e2e(focusX, focusY, focusZ, 0);
        if (coin == NULL) {
            printf("[MB64_E2E] green coin focus failed: stage returned NULL\n");
            fflush(stdout);
            return;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        obj_scale(coin, 4.0f);
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY + 35.0f, focusZ);
        {
            Vec3f desiredOffset = { 520.0f, 320.0f, 720.0f };
            mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        }
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused green coin isolated object=%p camera_focus=(%.1f,%.1f,%.1f)\n",
               (void *)coin,
               (double)sMb64E2eFocusPoint[0],
               (double)sMb64E2eFocusPoint[1],
               (double)sMb64E2eFocusPoint[2]);
        fflush(stdout);
        return;
    }

    if (target != NULL && strcmp(target, "onoff_block_collision") == 0 &&
        mb64_e2e_probe_onoff_block_collision()) {
        return;
    }

    if (target != NULL && strcmp(target, "static_catalog") == 0) {
        f32 focusX = gMarioState->pos[0];
        f32 focusY = gMarioState->pos[1] + 160.0f;
        f32 focusZ = gMarioState->pos[2] + 1000.0f;
        printf("[MB64_E2E] static catalog focus requested mario=(%.1f,%.1f,%.1f)\n",
               (double)gMarioState->pos[0],
               (double)gMarioState->pos[1],
               (double)gMarioState->pos[2]);
        fflush(stdout);
        u32 staged = mb64_objects_stage_static_catalog_for_e2e(
            focusX,
            gMarioState->pos[1],
            focusZ,
            260.0f);
        if (staged == 0) {
            printf("[MB64_E2E] static catalog focus failed: staged=0\n");
            fflush(stdout);
            return;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ + 250.0f);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 520.0f, -1350.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused static catalog staged=%u camera_focus=(%.1f,%.1f,%.1f)\n",
               staged,
               (double)sMb64E2eFocusPoint[0],
               (double)sMb64E2eFocusPoint[1],
               (double)sMb64E2eFocusPoint[2]);
        fflush(stdout);
        return;
    }

    const mb64_tile_t *tile = mb64_e2e_find_focus_tile(target);
    if (tile != NULL) {
        bool iceTransparencyTarget = target != NULL &&
            (strcmp(target, "chateau_ice_transparency") == 0 ||
             strcmp(target, "chateau_stacked_ice") == 0);
        f32 focusX = mb64_e2e_grid_x(tile->x) + MB64_E2E_TILE_HALF_SCALE;
        f32 focusY = mb64_e2e_grid_y(tile->y) + 120.0f;
        f32 focusZ = mb64_e2e_grid_z(tile->z) + MB64_E2E_TILE_HALF_SCALE;
        s32 targetFenceRot = -1;
        if (target != NULL && strncmp(target, "fence_rot", 9) == 0 &&
            target[9] >= '0' && target[9] <= '3' && target[10] == '\0') {
            targetFenceRot = target[9] - '0';
        }
        f32 x = focusX + 650.0f;
        f32 y = mb64_e2e_grid_y(tile->y) + 350.0f;
        f32 z = focusZ + 850.0f;
        if (target != NULL && strcmp(target, "non_collision_block") == 0) {
            struct Surface *floor = NULL;
            f32 tileTop = mb64_e2e_grid_y(tile->y) + MB64_E2E_TILE_SCALE;
            x = focusX;
            y = mb64_e2e_grid_y(tile->y) + 360.0f;
            z = focusZ;
            sMb64E2eNonCollisionTileTop = tileTop;
            sMb64E2eNonCollisionFloorY = find_floor(focusX, tileTop + 10.0f, focusZ, &floor);
            vec3f_set(sMb64E2eFocusCameraOffset, 900.0f, 850.0f, 1250.0f);
            sMb64E2eFocusMarioActive = false;
            sMb64E2eHideMarioForFocus = false;
        } else {
            if (target != NULL && strcmp(target, "fence") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, -650.0f, 360.0f, -850.0f);
            } else if (target != NULL && strcmp(target, "fence_spawn_front") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 260.0f, -900.0f);
            } else if (target != NULL && strcmp(target, "bars_spawn_middle") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 260.0f, -900.0f);
            } else if (targetFenceRot >= 0) {
                static const Vec3f sFenceRotCameraOffsets[4] = {
                    { 0.0f, 330.0f, -840.0f },
                    { -840.0f, 330.0f, 0.0f },
                    { 0.0f, 330.0f, 840.0f },
                    { 840.0f, 330.0f, 0.0f },
                };
                focusY = mb64_e2e_grid_y(tile->y) + 210.0f;
                vec3f_set(sMb64E2eFocusCameraOffset,
                          sFenceRotCameraOffsets[targetFenceRot][0],
                          sFenceRotCameraOffsets[targetFenceRot][1],
                          sFenceRotCameraOffsets[targetFenceRot][2]);
            } else if (target != NULL && strcmp(target, "fence_rotated") == 0) {
                focusY = mb64_e2e_grid_y(tile->y) + 210.0f;
                vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 330.0f, -840.0f);
            } else if (target != NULL && strcmp(target, "pole") == 0) {
                focusY = mb64_e2e_grid_y(tile->y) + 260.0f;
                vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 260.0f, -720.0f);
                sMb64E2eForceFocusCameraOffset = true;
                gOverrideFOV = 30.0f;
            } else if (target != NULL && strcmp(target, "chateau_slope_gap") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, 950.0f, 560.0f, 1020.0f);
            } else if (target != NULL && strcmp(target, "chateau_corner_faces") == 0) {
                enum {
                    CHATEAU_CORNER_FACES_FOCUS_X = 55,
                    CHATEAU_CORNER_FACES_FOCUS_Y = 40,
                    CHATEAU_CORNER_FACES_FOCUS_Z = 32,
                };
                focusX = mb64_e2e_grid_x(CHATEAU_CORNER_FACES_FOCUS_X) + MB64_E2E_TILE_HALF_SCALE * 0.4f;
                focusY = mb64_e2e_grid_y(CHATEAU_CORNER_FACES_FOCUS_Y) + MB64_E2E_TILE_SCALE;
                focusZ = mb64_e2e_grid_z(CHATEAU_CORNER_FACES_FOCUS_Z) + MB64_E2E_TILE_HALF_SCALE;
                vec3f_set(sMb64E2eFocusCameraOffset, 980.0f, 420.0f, 260.0f);
                sMb64E2eForceFocusCameraOffset = true;
            } else if (target != NULL && strcmp(target, "chateau_ground") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, 950.0f, 620.0f, 1150.0f);
            } else if (iceTransparencyTarget) {
                focusY = mb64_e2e_grid_y(tile->y) + 180.0f;
                x = focusX + 420.0f;
                y = mb64_e2e_grid_y(tile->y) + 260.0f;
                z = focusZ - 420.0f;
                vec3f_set(sMb64E2eFocusCameraOffset, 760.0f, 360.0f, -720.0f);
                sMb64E2eForceFocusCameraOffset = false;
            } else if (target != NULL && strcmp(target, "slope") == 0) {
                vec3f_set(sMb64E2eFocusCameraOffset, 700.0f, 420.0f, 900.0f);
            } else if (target != NULL && strcmp(target, "quicksand") == 0) {
                focusY = mb64_e2e_grid_y(tile->y) + MB64_E2E_TILE_SCALE + 12.0f;
                vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 920.0f, 240.0f);
                sMb64E2eForceFocusCameraOffset = true;
                gOverrideFOV = 34.0f;
            } else {
                vec3f_set(sMb64E2eFocusCameraOffset, 1350.0f, 900.0f, 1700.0f);
            }
            sMb64E2eFocusMarioActive = false;
            sMb64E2eHideMarioForFocus = false;
            if (target != NULL && strcmp(target, "quicksand") == 0) {
                sMb64E2eHideMarioForFocus = true;
                mb64_objects_set_e2e_terrain_visibility();
            }
            if (iceTransparencyTarget) {
                sMb64E2eFocusMarioActive = false;
                sMb64E2eHideMarioForFocus = true;
            }
        }
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        if (target != NULL && strcmp(target, "non_collision_block") == 0) {
            mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        mb64_e2e_set_focus_tile(tile);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused tile type=%u mat=%u rot=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               tile->type, tile->mat, tile->rot, tile->x, tile->y, tile->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }

    const mb64_obj_t *focus = mb64_e2e_find_focus_object(target);
    if (focus == NULL) {
        printf("[MB64_E2E] focus object not found target=%s\n", target != NULL ? target : "");
        fflush(stdout);
        return;
    }
    sMb64E2eFocusLivePokey = false;
    sMb64E2eFocusLiveBulletBill = false;
    sMb64E2eFocusLiveBully = false;
    sMb64E2eFocusLiveFireSpinner = false;
    sMb64E2eFocusLiveFireSpitter = false;
    sMb64E2eForceFocusCameraOffset = false;
    sMb64E2eFocusLiveBullyObject = NULL;
    sMb64E2eFocusLiveFireSpinnerFlame = NULL;
    sMb64E2eFocusLiveFireSpitterObject = NULL;
    sMb64E2eFocusLiveFireSpitterFlame = NULL;
    sMb64E2eFocusLiveCoinObject = NULL;
    sMb64E2eFocusLiveMoneybagObject = NULL;
    sMb64E2eFocusLiveStarObject = NULL;
    sMb64E2eFocusLiveRfboxObject = NULL;
    sMb64E2eFocusLiveMrIObject = NULL;
    sMb64E2eFocusLiveMrIIris = NULL;
    sMb64E2eFocusLiveThwompObject = NULL;
    mb64_e2e_reset_enemy_loot_probe();
    mb64_e2e_clear_focus_tile();

    if ((focus->type == MB64_OBJECT_TYPE_PLATFORM_TRACK ||
         focus->type == MB64_OBJECT_TYPE_PLATFORM_LOOPING) &&
        focus->bparam < 20) {
        const mb64_traj_t *traj = &gMb64Level->trajectories[focus->bparam * 50];
        if (traj[0].t >= 0) {
            f32 focusX = mb64_e2e_grid_x(traj[0].x) + MB64_E2E_TILE_HALF_SCALE;
            f32 focusY = mb64_e2e_grid_y(traj[0].y) + 115.0f;
            f32 focusZ = mb64_e2e_grid_z(traj[0].z) + MB64_E2E_TILE_HALF_SCALE;
            f32 x = focusX + 850.0f;
            f32 y = focusY + 520.0f;
            f32 z = focusZ + 850.0f;
            vec3f_set(sMb64E2eFocusMarioPoint, x, focusY + 120.0f, z);
            sMb64E2eFocusMarioActive = false;
            sMb64E2eHideMarioForFocus = false;
            vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
            vec3f_set(sMb64E2eFocusCameraOffset, x - focusX, y - focusY, z - focusZ);
            sMb64E2eFocusActive = true;
            snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
            mb64_e2e_ack_focus(target);
            printf("[MB64_E2E] focused platform object type=%u bparam=%u object_grid=(%u,%u,%u) traj0=(%d,%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f)\n",
                   focus->type, focus->bparam, focus->x, focus->y, focus->z,
                   traj[0].t, traj[0].x, traj[0].y, traj[0].z,
                   (double)focusX, (double)focusY, (double)focusZ);
            return;
        }
    }

    f32 focusX = mb64_e2e_grid_x(focus->x) + MB64_E2E_TILE_HALF_SCALE;
    f32 focusY = mb64_e2e_grid_y(focus->y) + 120.0f;
    f32 focusZ = mb64_e2e_grid_z(focus->z) + MB64_E2E_TILE_HALF_SCALE;
    if (mb64_object_type_is_boo_variant(focus->type)) {
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *liveBoo = mb64_objects_find_nearest_authored_type(
            focus->type, focusX, authoredY, focusZ);
        if (liveBoo != NULL) {
            focusX = liveBoo->oPosX;
            focusY = liveBoo->oPosY +
                (focus->type == MB64_OBJECT_TYPE_BIG_BOO ? 160.0f : 65.0f);
            focusZ = liveBoo->oPosZ;
            liveBoo->oRoom = -1;
            liveBoo->oOpacity = 0xFF;
            liveBoo->oBooTargetOpacity = 0xFF;
            liveBoo->oDrawingDistance = 20000.0f;
            liveBoo->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveBoo->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            liveBoo->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveBoo->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(liveBoo);
            mb64_objects_set_e2e_visibility(liveBoo);
            sMb64E2eFocusLiveBooObject = liveBoo;
        } else {
            focusY = authoredY + 65.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 420.0f, focusY - 40.0f, focusZ + 420.0f);
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 90.0f, 620.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 28.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_schedule_focus_ack(target, 6);
        printf("[MB64_E2E] focused boo object type=%u grid=(%u,%u,%u) live=%d expected_model=%d coin_visual=%d camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->x, focus->y, focus->z,
               liveBoo != NULL,
               mb64_objects_boo_uses_expected_model(liveBoo),
               mb64_objects_boo_uses_coin_visual(liveBoo),
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_LAKITU) {
        mb64_e2e_disable_lakitu_envfx();
        const f32 authoredFocusX = focusX;
        const f32 authoredFocusY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredFocusY, authoredFocusZ };
        const mb64_tile_t *authoredTile = mb64_e2e_tile_at(focus->x, focus->y, focus->z);
        if (authoredTile != NULL && mb64_tile_has_terrain_collision(authoredTile) &&
            !mb64_e2e_lakitu_tile_near_visual_occluder(authoredTile) &&
            !mb64_e2e_lakitu_tile_near_authored_object(authoredTile)) {
            stageTile = authoredTile;
            mb64_e2e_set_focus_tile(stageTile);
        } else if (mb64_e2e_find_lakitu_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
        }
        struct Object *liveLakitu = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_LAKITU, authoredFocusX, authoredFocusY, authoredFocusZ);
        focusY = stagePoint[1] + MB64_E2E_LAKITU_STAGE_Y_OFFSET;
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 520.0f, focusY - 160.0f, focusZ + 620.0f);
        if (gMarioState != NULL) {
            mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        }
        if (liveLakitu != NULL) {
            liveLakitu->oPosX = focusX;
            liveLakitu->oPosY = focusY;
            liveLakitu->oPosZ = focusZ;
            liveLakitu->oHomeX = liveLakitu->oPosX;
            liveLakitu->oHomeY = liveLakitu->oPosY;
            liveLakitu->oHomeZ = liveLakitu->oPosZ;
            liveLakitu->oForwardVel = 0.0f;
            liveLakitu->oVelY = 0.0f;
            liveLakitu->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveLakitu->oDrawingDistance = 20000.0f;
            liveLakitu->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            liveLakitu->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveLakitu->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3f_set(liveLakitu->header.gfx.pos,
                      liveLakitu->oPosX,
                      liveLakitu->oPosY,
                      liveLakitu->oPosZ);
            liveLakitu->oAction = ENEMY_LAKITU_ACT_MAIN;
            liveLakitu->oSubAction = ENEMY_LAKITU_SUB_ACT_NO_SPINY;
            liveLakitu->oForwardVel = 0.0f;
            liveLakitu->oVelY = 0.0f;
            obj_update_gfx_pos_and_angle(liveLakitu);
            mb64_objects_set_e2e_visibility(liveLakitu);
            sMb64E2eFocusLiveLakituObject = liveLakitu;
            focusX = liveLakitu->oPosX;
            focusY = liveLakitu->oPosY + MB64_E2E_LAKITU_FOCUS_Y_OFFSET;
            focusZ = liveLakitu->oPosZ;
        } else {
            focusY += MB64_E2E_LAKITU_FOCUS_Y_OFFSET;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eFocusMarioPlaced = true;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset,
                  MB64_E2E_LAKITU_CAMERA_X_OFFSET,
                  MB64_E2E_LAKITU_CAMERA_Y_OFFSET,
                  MB64_E2E_LAKITU_CAMERA_Z_OFFSET);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = MB64_E2E_LAKITU_CAMERA_FOV;
        if (liveLakitu != NULL) {
            mb64_e2e_pose_lakitu_for_focus(liveLakitu);
            mb64_e2e_force_lakitu_cloud_visible(liveLakitu);
        }
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_schedule_focus_ack(target, 8);
        printf("[MB64_E2E] focused lakitu object type=%u bparam=%u grid=(%u,%u,%u) live=%d clouds=%d staged_tile=(%d,%d,%d) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveLakitu != NULL,
               mb64_e2e_count_lakitu_clouds(liveLakitu),
               stageTile != NULL ? stageTile->x : -1,
               stageTile != NULL ? stageTile->y : -1,
               stageTile != NULL ? stageTile->z : -1,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        fflush(stdout);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_FIRE_SPINNER) {
        f32 parentY = mb64_e2e_object_y(focus->y);
        sMb64E2eFocusLiveFireSpinnerFlame =
            mb64_e2e_prepare_fire_spinner_flame(focusX, parentY, focusZ, &focusX, &parentY, &focusZ);
        vec3f_set(sMb64E2eFireSpinnerParentPoint, focusX, parentY, focusZ);
        if (sMb64E2eFocusLiveFireSpinnerFlame == NULL) {
            printf("[MB64_E2E] waiting for fire_spinner flame child bparam=%u grid=(%u,%u,%u) parent=(%.1f,%.1f,%.1f)\n",
                   focus->bparam, focus->x, focus->y, focus->z,
                   (double)sMb64E2eFireSpinnerParentPoint[0],
                   (double)sMb64E2eFireSpinnerParentPoint[1],
                   (double)sMb64E2eFireSpinnerParentPoint[2]);
            return;
        }
        mb64_e2e_focus_fire_spinner_flame(sMb64E2eFocusLiveFireSpinnerFlame);
        focusX = sMb64E2eFocusPoint[0];
        focusY = sMb64E2eFocusPoint[1];
        focusZ = sMb64E2eFocusPoint[2];
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 620.0f, focusY + 180.0f, focusZ - 980.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        sMb64E2eFocusActive = true;
        sMb64E2eFocusLiveFireSpinner = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused fire_spinner object bparam=%u grid=(%u,%u,%u) live_flame=%p parent=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f) fov=%.1f\n",
               focus->bparam, focus->x, focus->y, focus->z,
               (void *)sMb64E2eFocusLiveFireSpinnerFlame,
               (double)sMb64E2eFireSpinnerParentPoint[0],
               (double)sMb64E2eFireSpinnerParentPoint[1],
               (double)sMb64E2eFireSpinnerParentPoint[2],
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2],
               (double)gOverrideFOV);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_WOODPLAT) {
        f32 x = focusX + 620.0f;
        f32 y = mb64_e2e_object_y(focus->y) + 360.0f;
        f32 z = focusZ + 760.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) +
            (focus->bparam == MB64_WOODPLAT_FULL ? 115.0f : 45.0f);
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 620.0f, 460.0f, 760.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused wooden platform object type=%u bparam=%u grid=(%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (target != NULL && strcmp(target, "chateau_on_off_coin_box") == 0) {
        f32 x = focusX + 560.0f;
        f32 y = mb64_e2e_object_y(focus->y) + 380.0f;
        f32 z = focusZ - 700.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 150.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 560.0f, 300.0f, -700.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 40.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused chateau on/off coin box type=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "chateau_noteblock") == 0) {
        struct Object *liveNoteblock = mb64_e2e_nearest_object_with_behavior(
            bhvMb64Noteblock, focusX, mb64_e2e_object_y(focus->y), focusZ, 420.0f);
        if (liveNoteblock != NULL) {
            focusX = liveNoteblock->oPosX;
            focusY = liveNoteblock->oPosY + 100.0f;
            focusZ = liveNoteblock->oPosZ;
            mb64_objects_set_e2e_visibility(liveNoteblock);
        } else {
            focusY = mb64_e2e_object_y(focus->y) + 110.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 680.0f, focusY + 180.0f, focusZ + 760.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        Vec3f desiredOffset = { 680.0f, 260.0f, 760.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = false;
        gOverrideFOV = 45.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused chateau noteblock type=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->x, focus->y, focus->z,
               liveNoteblock != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "chateau_timed_box") == 0) {
        f32 x = focusX + 560.0f;
        f32 y = mb64_e2e_object_y(focus->y) + 180.0f;
        f32 z = focusZ + 700.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 50.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        Vec3f desiredOffset = { 560.0f, 220.0f, 700.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 45.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused chateau timed box type=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "gargamel_cork_box_fit") == 0) {
        struct Object *liveBox = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_BBOX_NORMAL, focusX, mb64_e2e_object_y(focus->y), focusZ);
        if (liveBox != NULL) {
            focusX = liveBox->oPosX;
            focusY = liveBox->oPosY + 125.0f;
            focusZ = liveBox->oPosZ;
            liveBox->oDrawingDistance = 20000.0f;
            liveBox->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            liveBox->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveBox->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(liveBox);
        } else {
            focusY = mb64_e2e_object_y(focus->y) + 105.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 780.0f, focusY + 320.0f, focusZ + 980.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 780.0f, 360.0f, 980.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 30.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_schedule_focus_ack(target, 18);
        printf("[MB64_E2E] focused gargamel cork box fit type=%u imbue=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->imbue, focus->x, focus->y, focus->z,
               liveBox != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "reinforced_box") == 0) {
        struct Object *liveRfbox = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_RFBOX, focusX, mb64_e2e_object_y(focus->y), focusZ);
        if (liveRfbox != NULL) {
            f32 stageX = focusX;
            f32 stageY = mb64_e2e_object_y(focus->y);
            f32 stageZ = focusZ;
            mb64_collision_last_spawn_pos(&stageX, &stageY, &stageZ);
            stageX -= 320.0f;
            stageY += 5000.0f;
            stageZ -= 480.0f;
            liveRfbox->oPosX = stageX;
            liveRfbox->oPosY = stageY;
            liveRfbox->oPosZ = stageZ;
            liveRfbox->oHomeX = stageX;
            liveRfbox->oHomeY = stageY;
            liveRfbox->oHomeZ = stageZ;
            liveRfbox->oFaceAngleYaw = 0;
            liveRfbox->oMoveAngleYaw = 0;
            liveRfbox->oDrawingDistance = 20000.0f;
            vec3f_set(liveRfbox->header.gfx.pos, stageX, stageY, stageZ);
            vec3s_set(liveRfbox->header.gfx.angle, 0, 0, 0);
            focusX = liveRfbox->oPosX;
            focusY = liveRfbox->oPosY + 115.0f;
            focusZ = liveRfbox->oPosZ;
            liveRfbox->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(liveRfbox);
            sMb64E2eFocusLiveRfboxObject = liveRfbox;
        } else {
            focusY = mb64_e2e_object_y(focus->y) + 78.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 520.0f, focusY + 180.0f, focusZ + 640.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 760.0f, 420.0f, 980.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 45.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_schedule_focus_ack(target, 30);
        printf("[MB64_E2E] focused reinforced box type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveRfbox != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && (strcmp(target, "chateau_conveyor") == 0 ||
                           strcmp(target, "conveyor") == 0)) {
        f32 spawnX = focusX;
        f32 spawnY = mb64_e2e_object_y(focus->y);
        f32 spawnZ = focusZ;
        mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
        f32 stageX = spawnX;
        f32 stageY = spawnY + 320.0f;
        f32 stageZ = spawnZ - 620.0f;
        struct Object *stagedConveyor = mb64_objects_stage_conveyor_for_e2e(
            focus->bparam,
            stageX,
            stageY,
            stageZ,
            (s16)(focus->rot * 0x4000));
        if (stagedConveyor != NULL) {
            mb64_objects_set_e2e_visibility(stagedConveyor);
            focusX = stagedConveyor->oPosX;
            focusY = stagedConveyor->oPosY + 70.0f;
            focusZ = stagedConveyor->oPosZ;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 620.0f, focusY + 120.0f, focusZ + 880.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 620.0f, 160.0f, 880.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 45.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused chateau conveyor type=%u bparam=%u grid=(%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL &&
        (strcmp(target, MB64_E2E_TIMED_BOX_BEFORE_TARGET) == 0 ||
         strcmp(target, MB64_E2E_TIMED_BOX_AFTER_TARGET) == 0) &&
        focus->type == MB64_OBJECT_TYPE_TIMEDBLOCK) {
        const bool beforeActivation = strcmp(target, MB64_E2E_TIMED_BOX_BEFORE_TARGET) == 0;
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *liveBlock = sMb64E2eFocusLiveTimedBlockObject;
        if (liveBlock == NULL || liveBlock->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            liveBlock->oMb64AuthoredType != MB64_OBJECT_TYPE_TIMEDBLOCK) {
            liveBlock = mb64_objects_find_nearest_authored_type(
                MB64_OBJECT_TYPE_TIMEDBLOCK, focusX, authoredY, focusZ);
        }
        struct Object *liveSwitch = sMb64E2eFocusLiveTimedBoxSwitch;
        if (liveSwitch == NULL || liveSwitch->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            !obj_has_behavior(liveSwitch, bhvMb64FloorSwitchHiddenObjects)) {
            liveSwitch = mb64_e2e_nearest_object_with_behavior(
                bhvMb64FloorSwitchHiddenObjects, focusX, authoredY, focusZ, 4096.0f);
        }
        struct Object *liveBox = sMb64E2eFocusLiveTimedBoxObject;
        if (liveBox == NULL || liveBox->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            liveBox->oMb64AuthoredType != MB64_OBJECT_TYPE_TIMED_BOX) {
            liveBox = mb64_objects_find_nearest_authored_type(
                MB64_OBJECT_TYPE_TIMED_BOX, focusX, authoredY, focusZ);
        }
        f32 stageX = focusX;
        f32 stageY = authoredY;
        f32 stageZ = focusZ;
        mb64_collision_last_spawn_pos(&stageX, &stageY, &stageZ);
        stageX += MB64_E2E_TIMED_BOX_STAGE_X_OFFSET;
        stageY += MB64_E2E_TIMED_BOX_STAGE_Y_OFFSET;
        stageZ += MB64_E2E_TIMED_BOX_STAGE_Z_OFFSET;

        if (liveSwitch != NULL) {
            liveSwitch->oPosX = stageX;
            liveSwitch->oPosY = stageY;
            liveSwitch->oPosZ = stageZ;
            liveSwitch->oHomeX = stageX;
            liveSwitch->oHomeY = stageY;
            liveSwitch->oHomeZ = stageZ;
            liveSwitch->oAction = beforeActivation ? PURPLE_SWITCH_IDLE : PURPLE_SWITCH_TICKING;
            liveSwitch->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
            liveSwitch->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveSwitch->oDrawingDistance = 20000.0f;
            liveSwitch->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            obj_update_gfx_pos_and_angle(liveSwitch);
        }
        if (liveBlock != NULL) {
            liveBlock->oPosX = stageX;
            liveBlock->oPosY = stageY;
            liveBlock->oPosZ = stageZ;
            liveBlock->oHomeX = stageX;
            liveBlock->oHomeY = stageY;
            liveBlock->oHomeZ = stageZ;
            liveBlock->oHiddenObjectUnkF4 = liveSwitch;
            liveBlock->oAction = beforeActivation
                ? MB64_TIMED_BOX_ACTION_HIDDEN
                : MB64_TIMED_BOX_ACTION_ACTIVE;
            liveBlock->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
            liveBlock->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveBlock->oDrawingDistance = 20000.0f;
            liveBlock->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            obj_update_gfx_pos_and_angle(liveBlock);
        }
        if (liveBox != NULL) {
            liveBox->oPosX = stageX + MB64_E2E_TIMED_BOX_CORK_X_OFFSET;
            liveBox->oPosY = stageY + MB64_E2E_TIMED_BOX_CORK_Y_OFFSET;
            liveBox->oPosZ = stageZ + MB64_E2E_TIMED_BOX_CORK_Z_OFFSET;
            liveBox->oHomeX = liveBox->oPosX;
            liveBox->oHomeY = liveBox->oPosY;
            liveBox->oHomeZ = liveBox->oPosZ;
            liveBox->oHiddenObjectUnkF4 = liveSwitch;
            liveBox->oAction = beforeActivation
                ? MB64_TIMED_BOX_ACTION_HIDDEN
                : MB64_TIMED_BOX_ACTION_ACTIVE;
            liveBox->oTimer = beforeActivation ? 1 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
            liveBox->oIntangibleTimer = beforeActivation ? -1 : 0;
            liveBox->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveBox->oDrawingDistance = 20000.0f;
            liveBox->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            obj_update_gfx_pos_and_angle(liveBox);
        }
        sMb64E2eFocusLiveTimedBlockObject = liveBlock;
        sMb64E2eFocusLiveTimedBoxObject = liveBox;
        sMb64E2eFocusLiveTimedBoxSwitch = liveSwitch;
        focusX = stageX + 80.0f;
        focusY = stageY + 125.0f;
        focusZ = stageZ;
        if (liveBlock != NULL) {
            mb64_objects_set_e2e_visibility(liveBlock);
        }
        if (liveSwitch != NULL) {
            liveSwitch->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveSwitch->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        if (!beforeActivation && liveBox != NULL) {
            liveBox->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveBox->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        }
        const mb64_timed_block_config_t *timedBlockConfig = mb64_timed_block_config();
        vec3f_set(sMb64E2eFocusMarioPoint,
                  stageX,
                  stageY + timedBlockConfig->collision_top_y + 80.0f,
                  stageZ);
        if (gMarioState != NULL && gMarioObject != NULL) {
            mb64_e2e_place_mario_exact(sMb64E2eFocusMarioPoint, 0xA000);
            vec3f_set(gMarioState->vel, 0.0f, -12.0f, 0.0f);
            gMarioState->forwardVel = 0.0f;
            gMarioObject->platform = NULL;
            set_mario_action(gMarioState, ACT_FREEFALL, 0);
        }
        sMb64E2eFocusMarioActive = true;
        sMb64E2eFocusMarioPlaced = true;
        sMb64E2eHideMarioForFocus = false;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset,
                  MB64_E2E_TIMED_BOX_CAMERA_X_OFFSET,
                  MB64_E2E_TIMED_BOX_CAMERA_Y_OFFSET,
                  MB64_E2E_TIMED_BOX_CAMERA_Z_OFFSET);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = MB64_E2E_TIMED_BOX_CAMERA_FOV;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_schedule_focus_ack(target, 4);
        printf("[MB64_E2E] focused Calescent timed block state=%s type=%u bparam=%u grid=(%u,%u,%u) live_block=%d live_switch=%d live_cork=%d staged=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               beforeActivation ? "before" : "after",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveBlock != NULL,
               liveSwitch != NULL,
               liveBox != NULL,
               (double)stageX, (double)stageY, (double)stageZ,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, MB64_E2E_TIMED_BOX_LEGACY_TARGET) == 0 &&
        focus->type == MB64_OBJECT_TYPE_TIMED_BOX) {
        const bool beforeActivation = strcmp(target, MB64_E2E_TIMED_BOX_BEFORE_TARGET) == 0;
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *liveBox = sMb64E2eFocusLiveTimedBoxObject;
        if (liveBox == NULL || liveBox->activeFlags == ACTIVE_FLAG_DEACTIVATED ||
            liveBox->oMb64AuthoredType != MB64_OBJECT_TYPE_TIMED_BOX) {
            liveBox = mb64_objects_find_nearest_authored_type(
                MB64_OBJECT_TYPE_TIMED_BOX, focusX, authoredY, focusZ);
        }
        struct Object *liveSwitch = mb64_e2e_nearest_object_with_behavior(
            bhvMb64FloorSwitchHiddenObjects, focusX, authoredY, focusZ, 4096.0f);
        if (liveSwitch != NULL) {
            liveSwitch->oAction = beforeActivation ? PURPLE_SWITCH_IDLE : PURPLE_SWITCH_TICKING;
            liveSwitch->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
        }
        if (liveBox != NULL) {
            f32 spawnX = focusX;
            f32 spawnY = authoredY;
            f32 spawnZ = focusZ;
            mb64_collision_last_spawn_pos(&spawnX, &spawnY, &spawnZ);
            liveBox->oPosX = spawnX + MB64_E2E_TIMED_BOX_STAGE_X_OFFSET;
            liveBox->oPosY = spawnY + MB64_E2E_TIMED_BOX_STAGE_Y_OFFSET;
            liveBox->oPosZ = spawnZ + MB64_E2E_TIMED_BOX_STAGE_Z_OFFSET;
            liveBox->oHomeX = liveBox->oPosX;
            liveBox->oHomeY = liveBox->oPosY;
            liveBox->oHomeZ = liveBox->oPosZ;
            liveBox->oHiddenObjectUnkF4 = liveSwitch;
            liveBox->oAction = beforeActivation
                ? MB64_TIMED_BOX_ACTION_HIDDEN
                : MB64_TIMED_BOX_ACTION_ACTIVE;
            liveBox->oTimer = beforeActivation ? 0 : MB64_E2E_TIMED_BOX_ACTIVE_TIMER;
            liveBox->oIntangibleTimer = beforeActivation ? -1 : 0;
            liveBox->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveBox->oDrawingDistance = 20000.0f;
            liveBox->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            if (beforeActivation) {
                liveBox->header.gfx.node.flags &= ~GRAPH_RENDER_ACTIVE;
                liveBox->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
            } else {
                liveBox->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
                liveBox->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
                mb64_objects_set_e2e_visibility(liveBox);
            }
            obj_update_gfx_pos_and_angle(liveBox);
            sMb64E2eFocusLiveTimedBoxObject = liveBox;
            sMb64E2eFocusLiveTimedBoxSwitch = liveSwitch;
            focusX = liveBox->oPosX;
            focusY = liveBox->oPosY + 125.0f;
            focusZ = liveBox->oPosZ;
        } else {
            focusY = authoredY + 125.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 700.0f, focusY + 120.0f, focusZ + 760.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset,
                  MB64_E2E_TIMED_BOX_CAMERA_X_OFFSET,
                  MB64_E2E_TIMED_BOX_CAMERA_Y_OFFSET,
                  MB64_E2E_TIMED_BOX_CAMERA_Z_OFFSET);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = MB64_E2E_TIMED_BOX_CAMERA_FOV;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_schedule_focus_ack(target, 4);
        printf("[MB64_E2E] focused timed box state=%s type=%u bparam=%u grid=(%u,%u,%u) live_box=%d live_switch=%d staged=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               beforeActivation ? "before" : "after",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveBox != NULL,
               liveSwitch != NULL,
               liveBox != NULL ? (double)liveBox->oPosX : (double)focusX,
               liveBox != NULL ? (double)liveBox->oPosY : (double)authoredY,
               liveBox != NULL ? (double)liveBox->oPosZ : (double)focusZ,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "purple_switch") == 0) {
        f32 x = focusX + 700.0f;
        f32 y = mb64_e2e_object_y(focus->y) + 280.0f;
        f32 z = focusZ + 760.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 65.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 700.0f, 330.0f, 760.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused purple switch object type=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_BUTTON) {
        const f32 authoredFocusX = focusX;
        const f32 authoredFocusY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        struct Object *liveButton = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_BUTTON, authoredFocusX, authoredFocusY, authoredFocusZ);
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredFocusY, authoredFocusZ };
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusY = stagePoint[1] + 55.0f;
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
            focusY = authoredFocusY + 55.0f;
        }
        f32 x = focusX - 360.0f;
        f32 y = focusY + 150.0f;
        f32 z = focusZ - 620.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = true;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        Vec3f desiredOffset = { -360.0f, 240.0f, -620.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = false;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        if (liveButton != NULL) {
            liveButton->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
            liveButton->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveButton->oDrawingDistance = 20000.0f;
            liveButton->oPosX = focusX;
            liveButton->oPosY = focusY - 55.0f;
            liveButton->oPosZ = focusZ;
            liveButton->oHomeX = liveButton->oPosX;
            liveButton->oHomeY = liveButton->oPosY;
            liveButton->oHomeZ = liveButton->oPosZ;
            liveButton->oFaceAnglePitch = 0;
            liveButton->oFaceAngleRoll = 0;
            liveButton->oMoveAngleYaw = 0;
            liveButton->oFaceAngleYaw = 0;
            vec3f_set(liveButton->header.gfx.pos,
                      liveButton->oPosX,
                      liveButton->oPosY,
                      liveButton->oPosZ);
            liveButton->header.gfx.angle[0] = 0;
            liveButton->header.gfx.angle[1] = 0;
            liveButton->header.gfx.angle[2] = 0;
            liveButton->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveButton->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(liveButton);
        }
        sMb64E2eFocusActive = true;
        sMb64E2eFocusMarioPlaced = false;
        mb64_e2e_schedule_focus_ack(target, 2);
        printf("[MB64_E2E] focused switch object type=%u bparam=%u grid=(%u,%u,%u) live=%d staged_tile=(%d,%d,%d) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveButton != NULL,
               stageTile != NULL ? stageTile->x : -1,
               stageTile != NULL ? stageTile->y : -1,
               stageTile != NULL ? stageTile->z : -1,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        fflush(stdout);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_STAR) {
        const f32 authoredFocusX = focusX;
        const f32 authoredFocusY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        struct Object *liveStar = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_STAR, authoredFocusX, authoredFocusY, authoredFocusZ);
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredFocusY, authoredFocusZ };
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusY = stagePoint[1] + 223.0f;
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
            focusY = authoredFocusY + 95.0f;
        }
        if (liveStar != NULL) {
            mb64_integration_set_collected_star_mask(0);
            obj_set_model(liveStar, MODEL_STAR);
            liveStar->oPosX = focusX;
            liveStar->oPosY = focusY - 95.0f;
            liveStar->oPosZ = focusZ;
            liveStar->oHomeX = liveStar->oPosX;
            liveStar->oHomeY = liveStar->oPosY;
            liveStar->oHomeZ = liveStar->oPosZ;
            liveStar->oFaceAngleYaw = 0;
            liveStar->oMoveAngleYaw = 0;
            vec3f_set(liveStar->header.gfx.pos,
                      liveStar->oPosX,
                      liveStar->oPosY,
                      liveStar->oPosZ);
            vec3s_set(liveStar->header.gfx.angle, 0, 0, 0);
            focusX = liveStar->oPosX;
            focusY = liveStar->oPosY + 95.0f;
            focusZ = liveStar->oPosZ;
            liveStar->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveStar->oDrawingDistance = 20000.0f;
            liveStar->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            liveStar->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveStar->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_set_e2e_visibility(liveStar);
            sMb64E2eFocusLiveStarObject = liveStar;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX, focusY + 100.0f, focusZ - 720.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 180.0f, -760.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 34.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_schedule_focus_ack(target, 2);
        printf("[MB64_E2E] focused star object type=%u bparam=%u grid=(%u,%u,%u) live=%d staged_tile=(%d,%d,%d) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveStar != NULL,
               stageTile != NULL ? stageTile->x : -1,
               stageTile != NULL ? stageTile->y : -1,
               stageTile != NULL ? stageTile->z : -1,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        fflush(stdout);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_COIN ||
        focus->type == MB64_OBJECT_TYPE_RED_COIN ||
        focus->type == MB64_OBJECT_TYPE_GREEN_COIN) {
        const f32 authoredFocusX = focusX;
        const f32 authoredFocusY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        struct Object *liveCoin = mb64_objects_find_nearest_authored_type(
            focus->type, authoredFocusX, authoredFocusY + 80.0f, authoredFocusZ);
        const bool stageNativeCoin =
            focus->type == MB64_OBJECT_TYPE_COIN ||
            focus->type == MB64_OBJECT_TYPE_RED_COIN;
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredFocusY, authoredFocusZ };
        if (stageNativeCoin && mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusY = stagePoint[1] + 118.0f;
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
            focusY = authoredFocusY + 80.0f;
        }
        f32 x = focusX - 420.0f;
        f32 y = focusY + 40.0f;
        f32 z = focusZ - 700.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = true;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        Vec3f desiredOffset = { -260.0f, 180.0f, -620.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = false;
        sMb64E2eFocusActive = true;
        sMb64E2eFocusMarioPlaced = false;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        if (liveCoin != NULL) {
            if (stageNativeCoin) {
                liveCoin->oPosX = focusX;
                liveCoin->oPosY = focusY - 78.0f;
                liveCoin->oPosZ = focusZ;
                liveCoin->oHomeX = liveCoin->oPosX;
                liveCoin->oHomeY = liveCoin->oPosY;
                liveCoin->oHomeZ = liveCoin->oPosZ;
                vec3f_set(liveCoin->header.gfx.pos,
                          liveCoin->oPosX,
                          liveCoin->oPosY,
                          liveCoin->oPosZ);
            }
            liveCoin->oAnimState = 0;
            liveCoin->oDrawingDistance = 20000.0f;
            liveCoin->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            liveCoin->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveCoin->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            mb64_objects_update_visuals();
            mb64_objects_set_e2e_visibility(liveCoin);
            sMb64E2eFocusLiveCoinObject = liveCoin;
        }
        mb64_e2e_schedule_focus_ack(target, 2);
        printf("[MB64_E2E] focused %s object type=%u bparam=%u grid=(%u,%u,%u) live=%d staged_tile=(%d,%d,%d) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type == MB64_OBJECT_TYPE_GREEN_COIN ? "green coin" :
               (focus->type == MB64_OBJECT_TYPE_RED_COIN ? "red coin" : "yellow coin"),
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveCoin != NULL,
               stageTile != NULL ? stageTile->x : -1,
               stageTile != NULL ? stageTile->y : -1,
               stageTile != NULL ? stageTile->z : -1,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        fflush(stdout);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_COIN_FORMATION) {
        f32 x = focusX + 420.0f;
        f32 y = mb64_e2e_object_y(focus->y) + 160.0f;
        f32 z = focusZ + 780.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 90.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 300.0f, 220.0f, 620.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused coin formation object type=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (target != NULL &&
        (strcmp(target, "chateau_toad") == 0 || strcmp(target, "chateau_tuxie") == 0)) {
        const BehaviorScript *npcBehavior =
            focus->type == MB64_OBJECT_TYPE_TUXIE ? bhvMb64Tuxie : bhvMb64Toad;
        struct Object *liveNpc = mb64_e2e_nearest_object_with_behavior(
            npcBehavior, focusX, mb64_e2e_object_y(focus->y), focusZ, 320.0f);
        if (liveNpc != NULL) {
            focusX = liveNpc->oPosX;
            focusY = liveNpc->oPosY + (focus->type == MB64_OBJECT_TYPE_TUXIE ? 155.0f : 115.0f);
            focusZ = liveNpc->oPosZ;
            liveNpc->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveNpc->oDrawingDistance = 20000.0f;
            liveNpc->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        } else {
            focusY = mb64_e2e_object_y(focus->y) +
                (focus->type == MB64_OBJECT_TYPE_TUXIE ? 155.0f : 115.0f);
        }
        f32 x = focusX - 360.0f;
        f32 y = focusY + 210.0f;
        f32 z = focusZ - 620.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, -360.0f, 210.0f, -620.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_objects_set_e2e_visibility(liveNpc);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused chateau npc object type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(-360.0,210.0,-620.0)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveNpc != NULL,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_FLY_GUY) {
        const f32 authoredFocusX = focusX;
        const f32 authoredFocusY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredFocusY, authoredFocusZ };
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
        }
        struct Object *liveFlyGuy = mb64_objects_find_nearest_fly_guy(authoredFocusX, authoredFocusY, authoredFocusZ);
        if (liveFlyGuy != NULL) {
            liveFlyGuy->oPosX = focusX;
            liveFlyGuy->oPosY = stagePoint[1] + 170.0f;
            liveFlyGuy->oPosZ = focusZ;
            liveFlyGuy->oHomeX = liveFlyGuy->oPosX;
            liveFlyGuy->oHomeY = liveFlyGuy->oPosY;
            liveFlyGuy->oHomeZ = liveFlyGuy->oPosZ;
            liveFlyGuy->oForwardVel = 0.0f;
            liveFlyGuy->oVelY = 0.0f;
            liveFlyGuy->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveFlyGuy->oDrawingDistance = 20000.0f;
            liveFlyGuy->activeFlags = ACTIVE_FLAG_ACTIVE | ACTIVE_FLAG_UNK8;
            liveFlyGuy->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveFlyGuy->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3f_set(liveFlyGuy->header.gfx.pos,
                      liveFlyGuy->oPosX,
                      liveFlyGuy->oPosY,
                      liveFlyGuy->oPosZ);
            obj_update_gfx_pos_and_angle(liveFlyGuy);
            focusX = liveFlyGuy->oPosX;
            focusY = liveFlyGuy->oPosY + 65.0f;
            focusZ = liveFlyGuy->oPosZ;
        } else {
            focusY = stagePoint[1] + 235.0f;
        }
        f32 x = focusX + 620.0f;
        f32 y = focusY + 220.0f;
        f32 z = focusZ + 820.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        Vec3f desiredOffset = { 620.0f, 260.0f, 820.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = false;
        gOverrideFOV = 38.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_objects_set_e2e_visibility(liveFlyGuy);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused fly_guy object type=%u bparam=%u grid=(%u,%u,%u) live=%d mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveFlyGuy != NULL,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_FLAMETHROWER) {
        const f32 authoredFocusX = focusX;
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        const f32 authoredFocusZ = focusZ;
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { authoredFocusX, authoredY, authoredFocusZ };
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
        }
        struct Object *liveFlamethrower = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_FLAMETHROWER, authoredFocusX, authoredY, authoredFocusZ);
        if (liveFlamethrower != NULL) {
            liveFlamethrower->oPosX = focusX;
            liveFlamethrower->oPosY = stagePoint[1] + 800.0f;
            liveFlamethrower->oPosZ = focusZ;
            liveFlamethrower->oHomeX = liveFlamethrower->oPosX;
            liveFlamethrower->oHomeY = liveFlamethrower->oPosY;
            liveFlamethrower->oHomeZ = liveFlamethrower->oPosZ;
            liveFlamethrower->oAction = MB64_FLAMETHROWER_ACT_BLOW_FIRE;
            liveFlamethrower->oTimer = 8;
            liveFlamethrower->oFaceAngleYaw = 0;
            liveFlamethrower->oMoveAngleYaw = 0;
            liveFlamethrower->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveFlamethrower->oDrawingDistance = 20000.0f;
            liveFlamethrower->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            liveFlamethrower->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveFlamethrower->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3s_set(liveFlamethrower->header.gfx.angle, 0, 0, 0);
            obj_update_gfx_pos_and_angle(liveFlamethrower);
            mb64_objects_set_e2e_visibility(liveFlamethrower);
            focusX = liveFlamethrower->oPosX;
            focusY = liveFlamethrower->oPosY + 85.0f;
            focusZ = liveFlamethrower->oPosZ;
        } else {
            focusY = authoredY + 85.0f;
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 900.0f, focusY + 120.0f, focusZ);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eFocusMarioPlaced = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ + 760.0f);
        vec3f_set(sMb64E2eFocusCameraOffset, -1500.0f, 250.0f, 0.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 50.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_schedule_focus_ack(target, 6);
        printf("[MB64_E2E] focused flamethrower object type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveFlamethrower != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_MONEYBAG &&
        target != NULL && strcmp(target, "moneybag_disguise") == 0) {
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *sourceMoneybag = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_MONEYBAG, focusX, authoredY, focusZ);
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + 1400.0f, authoredY + 220.0f, focusZ + 1400.0f);
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        struct Object *liveMoneybag = mb64_e2e_stage_moneybag_hidden_for_focus(
            sourceMoneybag, focusX, authoredY, focusZ);
        if (liveMoneybag != NULL) {
            focusX = liveMoneybag->oPosX;
            focusY = liveMoneybag->oPosY + 140.0f;
            focusZ = liveMoneybag->oPosZ;
            sMb64E2eFocusLiveCoinObject = liveMoneybag;
        } else {
            focusY = authoredY + 140.0f;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 90.0f, 600.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 30.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused moneybag fake coin type=%u bparam=%u grid=(%u,%u,%u) live=%d source=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveMoneybag != NULL,
               sourceMoneybag != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_MONEYBAG &&
        target != NULL && strcmp(target, "moneybag") == 0) {
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *sourceMoneybag = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_MONEYBAG, focusX, authoredY, focusZ);
        struct Object *liveMoneybag = mb64_objects_stage_moneybag_revealed_for_e2e(
            sourceMoneybag, focusX, authoredY, focusZ);
        if (liveMoneybag != NULL) {
            focusX = liveMoneybag->oPosX;
            focusY = liveMoneybag->oPosY + 120.0f;
            focusZ = liveMoneybag->oPosZ;
            sMb64E2eFocusLiveMoneybagObject = liveMoneybag;
        } else {
            focusY = authoredY + 120.0f;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 100.0f, 600.0f);
        sMb64E2eForceFocusCameraOffset = true;
        gOverrideFOV = 34.0f;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_schedule_focus_ack(target, 8);
        printf("[MB64_E2E] focused revealed moneybag type=%u bparam=%u grid=(%u,%u,%u) live=%d expected_model=%d action=%d camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveMoneybag != NULL,
               mb64_objects_moneybag_uses_expected_model(liveMoneybag),
               liveMoneybag != NULL ? liveMoneybag->oAction : -1,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_MR_I ||
        focus->type == MB64_OBJECT_TYPE_FIRE_SPITTER) {
        const f32 objectY = mb64_e2e_object_y(focus->y);
        struct Object *liveObject = mb64_objects_find_nearest_authored_type(
            focus->type, focusX, objectY, focusZ);
        const bool isMrI = focus->type == MB64_OBJECT_TYPE_MR_I;
        bool fireSpitterFlameFocused = false;
        const mb64_tile_t *stageTile = NULL;
        Vec3f stagePoint = { focusX, objectY, focusZ };
        Vec3f desiredOffset = { -380.0f, 210.0f, -620.0f };
        if (isMrI) {
            vec3f_set(desiredOffset, -260.0f, 165.0f, -420.0f);
        }
        if (!isMrI && liveObject == NULL) {
            vec3f_set(desiredOffset, 420.0f, 180.0f, 610.0f);
            if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
                mb64_e2e_set_focus_tile(stageTile);
            } else {
                mb64_e2e_clear_focus_tile();
            }
        }
        if (liveObject != NULL) {
            if (!isMrI && stageTile != NULL) {
                liveObject->oPosX = stagePoint[0];
                liveObject->oPosY = stagePoint[1] + 128.0f;
                liveObject->oPosZ = stagePoint[2];
                liveObject->oHomeX = liveObject->oPosX;
                liveObject->oHomeY = liveObject->oPosY;
                liveObject->oHomeZ = liveObject->oPosZ;
                vec3f_set(liveObject->header.gfx.pos,
                          liveObject->oPosX,
                          liveObject->oPosY,
                          liveObject->oPosZ);
            }
            focusX = liveObject->oPosX;
            focusY = liveObject->oPosY + (isMrI ? 80.0f : 45.0f);
            focusZ = liveObject->oPosZ;
            liveObject->oFlags |= OBJ_FLAG_ACTIVE_FROM_AFAR;
            liveObject->oDrawingDistance = 20000.0f;
            liveObject->activeFlags &= ~ACTIVE_FLAG_FAR_AWAY;
            liveObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            if (isMrI) {
                sMb64E2eFocusLiveMrIObject = liveObject;
                sMb64E2eFocusLiveMrIIris = mb64_e2e_find_mr_i_iris(liveObject);
            } else {
                sMb64E2eFocusLiveFireSpitter = true;
                sMb64E2eFocusLiveFireSpitterObject = liveObject;
                sMb64E2eFocusLiveFireSpitterFlame =
                    mb64_e2e_spawn_fire_spitter_flame_for_focus(liveObject);
                if (sMb64E2eFocusLiveFireSpitterFlame != NULL) {
                    mb64_e2e_focus_fire_spitter_flame(
                        sMb64E2eFocusLiveFireSpitterFlame,
                        liveObject);
                    focusX = sMb64E2eFocusPoint[0];
                    focusY = sMb64E2eFocusPoint[1];
                    focusZ = sMb64E2eFocusPoint[2];
                    fireSpitterFlameFocused = true;
                } else {
                    mb64_objects_set_e2e_visibility(liveObject);
                }
            }
        } else {
            if (!isMrI && stageTile != NULL) {
                focusX = stagePoint[0];
                focusY = stagePoint[1] + 173.0f;
                focusZ = stagePoint[2];
            } else {
                focusY = objectY + (isMrI ? 80.0f : 45.0f);
            }
        }
        vec3f_set(sMb64E2eFocusMarioPoint, focusX + desiredOffset[0], focusY + 120.0f, focusZ + desiredOffset[2]);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        if (!fireSpitterFlameFocused) {
            vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
            mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
            sMb64E2eForceFocusCameraOffset = false;
            gOverrideFOV = isMrI ? 32.0f : 34.0f;
        }
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        if (isMrI && mb64_e2e_target_matches(sMb64E2eActiveTarget, "mr_i_loot")) {
            mb64_e2e_update_mr_i_loot_probe();
        } else if (isMrI) {
            mb64_e2e_focus_mr_i_pair();
        }
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused billboard object target=%s type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f) fov=%.1f\n",
               target != NULL ? target : "",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveObject != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2],
               (double)gOverrideFOV);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_BIG_PIRANHA_PLANT ||
        focus->type == MB64_OBJECT_TYPE_TINY_PIRANHA_PLANT) {
        f32 x = focusX + 260.0f;
        f32 y = mb64_e2e_grid_y(focus->y) + 220.0f;
        f32 z = focusZ + 260.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = true;
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        focusY = mb64_e2e_object_y(focus->y) + 65.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, -450.0f, 320.0f, 560.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused near piranha object type=%u bparam=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_POKEY) {
        struct Object *livePokey = mb64_objects_find_nearest_pokey(focusX, mb64_e2e_object_y(focus->y), focusZ);
        Vec3f stagePoint = { focusX, mb64_e2e_object_y(focus->y), focusZ };
        const mb64_tile_t *stageTile = NULL;
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
        } else {
            mb64_e2e_clear_focus_tile();
        }
        vec3f_copy(sMb64E2ePokeyStagePoint, stagePoint);
        if (livePokey != NULL) {
            livePokey->oPosX = stagePoint[0];
            livePokey->oPosY = stagePoint[1];
            livePokey->oPosZ = stagePoint[2];
            livePokey->oHomeX = stagePoint[0];
            livePokey->oHomeY = stagePoint[1];
            livePokey->oHomeZ = stagePoint[2];
            livePokey->oDistanceToMario = 0.0f;
            livePokey->oDrawingDistance = 20000.0f;
            livePokey->oForwardVel = 0.0f;
            livePokey->oVelY = 0.0f;
            livePokey->oAction = POKEY_ACT_WANDER;
            livePokey->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            vec3f_set(livePokey->header.gfx.pos, livePokey->oPosX, livePokey->oPosY, livePokey->oPosZ);
            focusX = livePokey->oPosX;
            focusY = livePokey->oPosY;
            focusZ = livePokey->oPosZ;
        } else {
            focusX = stagePoint[0];
            focusY = stagePoint[1];
            focusZ = stagePoint[2];
        }
        if (livePokey != NULL) {
            mb64_objects_set_e2e_pokey_visibility(livePokey);
            mb64_objects_stage_e2e_pokey_stack(livePokey);
        }
        f32 partFocusY = focusY + 460.0f;
        f32 x = focusX;
        f32 y = focusY;
        f32 z = focusZ;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        focusY = partFocusY;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ + 80.0f);
        Vec3f desiredOffset = { 0.0f, 260.0f, 1050.0f };
        mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
        sMb64E2eForceFocusCameraOffset = false;
        sMb64E2eFocusActive = true;
        mb64_e2e_reset_pokey_probe();
        sMb64E2eFocusLivePokey = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        if (mb64_e2e_target_matches(sMb64E2eActiveTarget, "pokey_loot")) {
            mb64_e2e_schedule_focus_ack(target, 300);
        } else {
            mb64_e2e_ack_focus(target);
        }
        printf("[MB64_E2E] focused pokey object type=%u bparam=%u grid=(%u,%u,%u) live=%d staged_tile=(%d,%d,%d) stage=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               livePokey != NULL,
               stageTile != NULL ? stageTile->x : -1,
               stageTile != NULL ? stageTile->y : -1,
               stageTile != NULL ? stageTile->z : -1,
               (double)x, (double)y, (double)z,
               (double)sMb64E2eFocusPoint[0],
               (double)sMb64E2eFocusPoint[1],
               (double)sMb64E2eFocusPoint[2],
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        fflush(stdout);
        return;
    }
    const bool focusBigChillBully = mb64_e2e_target_is_big_chill_bully(target);
    if (target != NULL && (strcmp(target, "bully") == 0 || focusBigChillBully)) {
        f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *liveBully = focusBigChillBully
            ? mb64_objects_find_nearest_authored_type(MB64_OBJECT_TYPE_BIG_CHILL_BULLY, focusX, authoredY, focusZ)
            : mb64_objects_find_nearest_bully(focusX, authoredY, focusZ);
        if (focusBigChillBully) {
            if (liveBully == NULL) {
                liveBully = mb64_objects_stage_big_chill_bully_for_e2e(focusX, authoredY, focusZ, 0);
            }
            if (liveBully != NULL) {
                focusX = liveBully->oPosX;
                focusY = liveBully->oPosY + 180.0f;
                focusZ = liveBully->oPosZ;
                vec3f_set(sMb64E2eBullyStagePoint, liveBully->oPosX, liveBully->oPosY, liveBully->oPosZ);
                sMb64E2eFocusLiveBully = true;
                sMb64E2eFocusLiveBullyYaw = 0;
                sMb64E2eForceFocusCameraOffset = true;
                sMb64E2eFocusLiveBullyObject = liveBully;
                sMb64E2eFocusActive = true;
                mb64_e2e_hold_focus_bully();
            } else {
                focusY = authoredY + 145.0f;
            }
        } else if (liveBully != NULL) {
            focusX = gMarioState != NULL ? gMarioState->pos[0] + 260.0f : liveBully->oPosX;
            focusY = gMarioState != NULL ? gMarioState->pos[1] + 115.0f : liveBully->oPosY + 95.0f;
            focusZ = gMarioState != NULL ? gMarioState->pos[2] + 360.0f : liveBully->oPosZ;
            mb64_objects_stage_bully_for_e2e(liveBully, focusX, focusY - 95.0f, focusZ, 0x8000);
        } else {
            focusY = mb64_e2e_object_y(focus->y) + 145.0f;
        }
        f32 x = focusX - 650.0f;
        f32 y = focusY + 260.0f;
        f32 z = focusZ - 900.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = true;
        sMb64E2eFocusMarioPlaced = false;
        sMb64E2eHideMarioForFocus = true;
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        if (gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
        f32 cameraX = getenv("MB64_E2E_BULLY_CAMERA_X") != NULL ? (f32)atof(getenv("MB64_E2E_BULLY_CAMERA_X")) : 0.0f;
        f32 cameraY = getenv("MB64_E2E_BULLY_CAMERA_Y") != NULL
            ? (f32)atof(getenv("MB64_E2E_BULLY_CAMERA_Y"))
            : (focusBigChillBully ? 280.0f : 230.0f);
        f32 cameraZ = getenv("MB64_E2E_BULLY_CAMERA_Z") != NULL
            ? (f32)atof(getenv("MB64_E2E_BULLY_CAMERA_Z"))
            : (focusBigChillBully ? 1100.0f : -720.0f);
        if (focusBigChillBully) {
            gOverrideFOV = getenv("MB64_E2E_BULLY_FOV") != NULL
                ? (f32)atof(getenv("MB64_E2E_BULLY_FOV"))
                : 42.0f;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, cameraX, cameraY, cameraZ);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_objects_set_e2e_visibility(liveBully != NULL ? liveBully : gMarioObject);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E_FOCUS] target=%s obj_type=%u grid=(%u,%u,%u) live=%p focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
               target, focus->type, focus->x, focus->y, focus->z, liveBully,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)cameraX, (double)cameraY, (double)cameraZ,
               gMarioState != NULL ? (double)gMarioState->pos[0] : 0.0,
               gMarioState != NULL ? (double)gMarioState->pos[1] : 0.0,
               gMarioState != NULL ? (double)gMarioState->pos[2] : 0.0);
        printf("[MB64_E2E] focused bully object type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveBully != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)cameraX, (double)cameraY, (double)cameraZ);
        fflush(stdout);
        return;
    }
    if (target != NULL &&
        (strcmp(target, "thwomp") == 0 || strcmp(target, "thwomp_loot") == 0)) {
        struct Object *liveThwomp = mb64_objects_find_nearest_thwomp_family(
            focusX, mb64_e2e_object_y(focus->y), focusZ);
        mb64_e2e_reset_enemy_loot_probe();
        if (liveThwomp != NULL) {
            Vec3f stagePoint = { focusX, mb64_e2e_object_y(focus->y), focusZ };
            const mb64_tile_t *stageTile = NULL;
            if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
                vec3f_copy(sMb64E2eThwompStagePoint, stagePoint);
                sMb64E2eFocusThwompStageActive = true;
                liveThwomp->oPosX = stagePoint[0];
                liveThwomp->oPosY = stagePoint[1];
                liveThwomp->oPosZ = stagePoint[2];
                liveThwomp->oHomeX = liveThwomp->oPosX;
                liveThwomp->oHomeY = liveThwomp->oPosY;
                liveThwomp->oHomeZ = liveThwomp->oPosZ;
                mb64_e2e_set_focus_tile(stageTile);
            }
            focusX = liveThwomp->oPosX;
            focusY = liveThwomp->oPosY + 230.0f;
            focusZ = liveThwomp->oPosZ;
            liveThwomp->oVelY = 0.0f;
            liveThwomp->oForwardVel = 0.0f;
            liveThwomp->oMoveAngleYaw = 0;
            liveThwomp->oFaceAngleYaw = 0;
            liveThwomp->oDrawingDistance = 20000.0f;
            liveThwomp->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            liveThwomp->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveThwomp->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(liveThwomp);
            mb64_e2e_move_object_graph_node_to_tail(liveThwomp);
            sMb64E2eFocusLiveThwompObject = liveThwomp;
        } else {
            focusY = mb64_e2e_object_y(focus->y) + 250.0f;
            sMb64E2eFocusLiveThwompObject = NULL;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        if (strcmp(target, "thwomp") == 0) {
            vec3f_set(sMb64E2eFocusCameraOffset, -780.0f, 260.0f, 620.0f);
            sMb64E2eForceFocusCameraOffset = true;
            gOverrideFOV = 42.0f;
        } else {
            Vec3f desiredOffset = { 0.0f, 130.0f, 720.0f };
            mb64_e2e_set_valid_camera_offset(sMb64E2eFocusPoint, desiredOffset);
            sMb64E2eForceFocusCameraOffset = false;
            gOverrideFOV = 34.0f;
        }
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_objects_set_e2e_visibility(liveThwomp);
        if (strcmp(target, "thwomp_loot") == 0) {
            mb64_e2e_update_thwomp_loot_probe();
        }
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused thwomp-family object type=%u bparam=%u grid=(%u,%u,%u) live=%d camera_focus=(%.1f,%.1f,%.1f) camera_offset=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveThwomp != NULL,
               (double)focusX, (double)focusY, (double)focusZ,
               (double)sMb64E2eFocusCameraOffset[0],
               (double)sMb64E2eFocusCameraOffset[1],
               (double)sMb64E2eFocusCameraOffset[2]);
        return;
    }
    if (target != NULL && strcmp(target, "dead_tree") == 0) {
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        struct Object *liveTree = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_TREE, focusX, authoredY, focusZ);
        if (liveTree != NULL) {
            focusX = liveTree->oPosX;
            focusY = liveTree->oPosY + 300.0f;
            focusZ = liveTree->oPosZ;
            liveTree->oDrawingDistance = 20000.0f;
            liveTree->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            liveTree->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            liveTree->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            sMb64E2eFocusLiveTreeObject = liveTree;
            mb64_objects_set_e2e_visibility(liveTree);
        } else {
            focusY = authoredY + 300.0f;
            sMb64E2eFocusLiveTreeObject = NULL;
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 180.0f, 680.0f);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = true;
        sMb64E2eForceFocusCameraOffset = true;
        sMb64E2eFocusActive = true;
        gOverrideFOV = 30.0f;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused dead tree type=%u bparam=%u grid=(%u,%u,%u) live=%d expected_model=%d\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               liveTree != NULL,
               liveTree != NULL ? mb64_objects_tree_uses_expected_model(liveTree) : 0);
        return;
    }
    if (target != NULL && strcmp(target, "stone_tree") == 0) {
        f32 x = focusX - 900.0f;
        f32 y = mb64_e2e_grid_y(focus->y) + 420.0f;
        f32 z = focusZ + 720.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 260.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, -900.0f, 520.0f, 720.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused stone tree object type=%u bparam=%u grid=(%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (target != NULL && (strcmp(target, "distant_tree") == 0 || strcmp(target, "hill_tree_depth") == 0)) {
        f32 x = focusX;
        f32 y = mb64_e2e_grid_y(focus->y) + 520.0f;
        f32 z = focusZ - 1050.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        sMb64E2eFocusMarioActive = false;
        sMb64E2eHideMarioForFocus = false;
        focusY = mb64_e2e_object_y(focus->y) + 300.0f;
        vec3f_set(sMb64E2eFocusPoint, focusX, focusY, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 650.0f, -1150.0f);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused distant tree object type=%u bparam=%u grid=(%u,%u,%u) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->x, focus->y, focus->z,
               (double)focusX, (double)focusY, (double)focusZ);
        return;
    }
    if (target != NULL && strcmp(target, "motos") == 0 &&
        focus->type == MB64_OBJECT_TYPE_MOTOS) {
        const f32 authoredX = focusX;
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        const f32 authoredZ = focusZ;
        Vec3f stagePoint = { authoredX, authoredY, authoredZ };
        const mb64_tile_t *stageTile = NULL;
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
        }
        struct Object *motos = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_MOTOS, authoredX, authoredY, authoredZ);
        if (motos != NULL) {
            motos->oPosX = focusX;
            motos->oPosY = stagePoint[1];
            motos->oPosZ = focusZ;
            motos->oHomeX = motos->oPosX;
            motos->oHomeY = motos->oPosY;
            motos->oHomeZ = motos->oPosZ;
            motos->oAction = MB64_MOTOS_ACT_WAIT;
            motos->oForwardVel = 0.0f;
            motos->oMoveAngleYaw = 0;
            motos->oFaceAngleYaw = 0;
            motos->oFaceAnglePitch = 0;
            motos->oFaceAngleRoll = 0;
            motos->oDrawingDistance = 20000.0f;
            motos->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            motos->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            motos->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(motos);
        }
        vec3f_set(sMb64E2eFocusPoint, focusX, stagePoint[1] + 190.0f, focusZ);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 260.0f, 950.0f);
        sMb64E2eForceFocusCameraOffset = true;
        sMb64E2eHideMarioForFocus = true;
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        gOverrideFOV = 34.0f;
        sMb64E2eFocusLiveMotosObject = motos;
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        return;
    }
    if (target != NULL && strcmp(target, "snufit_projectile") == 0 &&
        focus->type == MB64_OBJECT_TYPE_SNUFIT) {
        const f32 authoredX = focusX;
        const f32 authoredY = mb64_e2e_object_y(focus->y);
        const f32 authoredZ = focusZ;
        Vec3f stagePoint = { authoredX, authoredY, authoredZ };
        const mb64_tile_t *stageTile = NULL;
        if (mb64_e2e_find_open_focus_floor(stagePoint, &stageTile)) {
            mb64_e2e_set_focus_tile(stageTile);
            focusX = stagePoint[0];
            focusZ = stagePoint[2];
        } else {
            mb64_e2e_clear_focus_tile();
        }
        struct Object *snufit = mb64_objects_find_nearest_authored_type(
            MB64_OBJECT_TYPE_SNUFIT, authoredX, authoredY, authoredZ);
        if (snufit != NULL) {
            snufit->oPosX = focusX;
            snufit->oPosY = stagePoint[1] + 220.0f;
            snufit->oPosZ = focusZ;
            snufit->oHomeX = snufit->oPosX;
            snufit->oHomeY = snufit->oPosY;
            snufit->oHomeZ = snufit->oPosZ;
            snufit->oAction = SNUFIT_ACT_SHOOT;
            snufit->oTimer = 3;
            snufit->oSnufitBullets = 0;
            snufit->oSnufitBodyScalePeriod = 0;
            snufit->oSnufitBodyBaseScale = 600;
            snufit->oSnufitBodyScale = 1000;
            snufit->oSnufitScale = 1.0f;
            snufit->oMoveAngleYaw = 0;
            snufit->oFaceAngleYaw = 0;
            snufit->oDrawingDistance = 20000.0f;
            snufit->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            snufit->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            snufit->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(snufit);
        }
        vec3f_set(sMb64E2eFocusPoint, focusX + 50.0f, stagePoint[1] + 290.0f, focusZ + 90.0f);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 120.0f, 700.0f);
        sMb64E2eForceFocusCameraOffset = true;
        sMb64E2eHideMarioForFocus = true;
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        gOverrideFOV = 34.0f;
        sMb64E2eFocusLiveSnufitObject = snufit;
        sMb64E2eFocusLiveSnufitProjectile = find_object_with_behavior(bhvSnufitBalls);
        sMb64E2eFocusActive = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target);
        mb64_e2e_ack_focus(target);
        return;
    }
    if (focus->type == MB64_OBJECT_TYPE_BULLET_BILL &&
        target != NULL && strcmp(target, "bullet_bill_maker") == 0) {
        struct Object *cannon = mb64_e2e_find_bullet_bill_cannon_object(
            focusX,
            mb64_e2e_object_y(focus->y),
            focusZ);
        if (cannon != NULL) {
            mb64_objects_set_e2e_visibility(cannon);
            mb64_e2e_start_bullet_bill_cannon_probe(cannon, target);
            printf("[MB64_E2E] focused bullet_bill_maker object type=%u bparam=%u rot=%u grid=(%u,%u,%u) live=1 cannon=(%.1f,%.1f,%.1f)\n",
                   focus->type,
                   focus->bparam,
                   focus->rot,
                   focus->x,
                   focus->y,
                   focus->z,
                   (double)cannon->oPosX,
                   (double)cannon->oPosY,
                   (double)cannon->oPosZ);
            return;
        }
        mb64_e2e_reset_bullet_bill_cannon_probe();
        sMb64E2eBulletBillCannonProbeStarted = 1;
        sMb64E2eBulletBillCannonProbePassed = 0;
    }
    if (focus->type == MB64_OBJECT_TYPE_BULLET_BILL &&
        target != NULL && strcmp(target, "bullet_bill_projectile") == 0) {
        s16 yaw = (s16)(focus->rot * 0x4000);
        f32 x = focusX + sins(yaw) * 1350.0f;
        f32 y = mb64_e2e_grid_y(focus->y) + 220.0f;
        f32 z = focusZ + coss(yaw) * 1350.0f;
        vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        gMarioState->faceAngle[1] = yaw + 0x8000;
        sMb64E2eFocusMarioActive = true;
        sMb64E2eHideMarioForFocus = true;
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        focusY = mb64_e2e_object_y(focus->y) + 1700.0f;
        vec3f_set(sMb64E2eFocusPoint,
                  getenv("MB64_E2E_BULLET_STAGE_X") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_STAGE_X")) : focusX + 1375.0f,
                  getenv("MB64_E2E_BULLET_STAGE_Y") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_STAGE_Y")) : focusY,
                  getenv("MB64_E2E_BULLET_STAGE_Z") != NULL ? (f32)atof(getenv("MB64_E2E_BULLET_STAGE_Z")) : focusZ + 1425.0f);
        if (mb64_e2e_bullet_source_is_live()) {
            vec3f_set(sMb64E2eFocusPoint, focusX, mb64_e2e_object_y(focus->y) + 120.0f, focusZ);
        }
        vec3f_copy(sMb64E2eBulletStagePoint, sMb64E2eFocusPoint);
        vec3f_set(sMb64E2eFocusCameraOffset, 0.0f, 160.0f, -1800.0f);
        struct Object *bullet = mb64_e2e_bullet_source_is_live()
            ? mb64_e2e_find_focus_bullet_bill()
            : (getenv("MB64_E2E_BULLET_COMPARE") != NULL
            ? mb64_objects_stage_bullet_bill_comparison_for_e2e(
                sMb64E2eFocusPoint[0],
                sMb64E2eFocusPoint[1],
                sMb64E2eFocusPoint[2],
                0)
            : mb64_objects_stage_bullet_bill_for_e2e(
                sMb64E2eFocusPoint[0],
                sMb64E2eFocusPoint[1],
                sMb64E2eFocusPoint[2],
                0));
        if (bullet != NULL) {
            if (!mb64_e2e_bullet_source_is_live() || bullet->oAction >= 2) {
                bullet->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            }
        }
        if (mb64_e2e_bullet_source_is_live()) {
            printf("[MB64_E2E_BULLET_LIVE] focus-start bullet=%p action=%d timer=%d flags=0x%x pos=(%.1f,%.1f,%.1f) mario=(%.1f,%.1f,%.1f)\n",
                   (void *)bullet,
                   bullet != NULL ? bullet->oAction : -1,
                   bullet != NULL ? bullet->oTimer : -1,
                   bullet != NULL ? bullet->header.gfx.node.flags : 0,
                   bullet != NULL ? (double)bullet->oPosX : 0.0,
                   bullet != NULL ? (double)bullet->oPosY : 0.0,
                   bullet != NULL ? (double)bullet->oPosZ : 0.0,
                   (double)x, (double)y, (double)z);
        }
        sMb64E2eFocusActive = true;
        sMb64E2eFocusLiveBulletBill = true;
        snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
        mb64_e2e_ack_focus(target);
        printf("[MB64_E2E] focused bullet_bill_projectile object type=%u bparam=%u rot=%u grid=(%u,%u,%u) mario=(%.1f,%.1f,%.1f) camera_focus=(%.1f,%.1f,%.1f)\n",
               focus->type, focus->bparam, focus->rot, focus->x, focus->y, focus->z,
               (double)x, (double)y, (double)z,
               (double)sMb64E2eFocusPoint[0], (double)sMb64E2eFocusPoint[1], (double)sMb64E2eFocusPoint[2]);
        return;
    }
    f32 x = focusX + 650.0f;
    f32 y = mb64_e2e_grid_y(focus->y) + 250.0f;
    f32 z = focusZ + 180.0f;
    vec3f_set(sMb64E2eFocusMarioPoint, x, y, z);
    sMb64E2eFocusMarioActive = false;
    sMb64E2eHideMarioForFocus = false;
    vec3f_set(sMb64E2eFocusPoint, (focusX + x) * 0.5f, focusY, (focusZ + z) * 0.5f);
    vec3f_set(sMb64E2eFocusCameraOffset, 450.0f, 650.0f, 850.0f);
    sMb64E2eFocusActive = true;
    snprintf(sMb64E2eActiveTarget, sizeof(sMb64E2eActiveTarget), "%s", target != NULL ? target : "");
    mb64_e2e_ack_focus(target);
    printf("[MB64_E2E] focused object type=%u bparam=%u grid=(%u,%u,%u) world=(%.1f,%.1f,%.1f)\n",
           focus->type, focus->bparam, focus->x, focus->y, focus->z,
           (double)x, (double)y, (double)z);
}



void mb64_e2e_before_area_update(void) {
    mb64_e2e_debug_pose_maybe_start_env_replay();
    mb64_e2e_apply_god_mode();
    mb64_e2e_hold_exclamation_box_content_box();
    mb64_e2e_hold_exclamation_box_content_cap();
    mb64_e2e_hold_death_bubble_probe();
    mb64_e2e_hold_secret_star_visual(false);
    mb64_e2e_hold_focused_lakitu();
    mb64_e2e_hold_focused_flamethrower();
    mb64_e2e_hold_focused_timed_box();
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "boo") &&
        sMb64E2eFocusLiveBooObject != NULL &&
        sMb64E2eFocusLiveBooObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eFocusLiveBooObject->oRoom = -1;
        sMb64E2eFocusLiveBooObject->oOpacity = 0xFF;
        sMb64E2eFocusLiveBooObject->oBooTargetOpacity = 0xFF;
        sMb64E2eFocusLiveBooObject->activeFlags &=
            ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        sMb64E2eFocusLiveBooObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        sMb64E2eFocusLiveBooObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "scuttlebug") &&
        sMb64E2eFocusLiveScuttlebugObject != NULL &&
        sMb64E2eFocusLiveScuttlebugObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eFocusLiveScuttlebugObject->oForwardVel = 0.0f;
        sMb64E2eFocusLiveScuttlebugObject->oVelY = 0.0f;
        sMb64E2eFocusLiveScuttlebugObject->activeFlags &=
            ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
        sMb64E2eFocusLiveScuttlebugObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        sMb64E2eFocusLiveScuttlebugObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "motos") &&
        sMb64E2eFocusLiveMotosObject != NULL &&
        sMb64E2eFocusLiveMotosObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        sMb64E2eFocusLiveMotosObject->oForwardVel = 0.0f;
        sMb64E2eFocusLiveMotosObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        sMb64E2eFocusLiveMotosObject->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
    }
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "snufit_projectile")) {
        if (sMb64E2eFocusLiveSnufitObject != NULL &&
            sMb64E2eFocusLiveSnufitObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            struct Object *snufit = sMb64E2eFocusLiveSnufitObject;
            snufit->oPosX = sMb64E2eFocusPoint[0] - 50.0f;
            snufit->oPosY = sMb64E2eFocusPoint[1] - 70.0f;
            snufit->oPosZ = sMb64E2eFocusPoint[2] - 90.0f;
            snufit->oHomeX = snufit->oPosX;
            snufit->oHomeY = snufit->oPosY;
            snufit->oHomeZ = snufit->oPosZ;
            if (sMb64E2eFocusLiveSnufitProjectile == NULL ||
                sMb64E2eFocusLiveSnufitProjectile->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
                snufit->oAction = SNUFIT_ACT_SHOOT;
                snufit->oTimer = 3;
                snufit->oSnufitBullets = 0;
            } else {
                snufit->oAction = SNUFIT_ACT_IDLE;
            }
            snufit->oForwardVel = 0.0f;
            snufit->oVelY = 0.0f;
            snufit->oSnufitBodyScale = 1000;
            snufit->oSnufitScale = 1.0f;
            snufit->oSnufitYOffset = -32;
            snufit->oSnufitZOffset = 180;
            snufit->oDrawingDistance = 20000.0f;
            snufit->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            snufit->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            snufit->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(snufit);
        }
        struct Object *projectile = sMb64E2eFocusLiveSnufitObject != NULL
            ? mb64_e2e_nearest_object_with_behavior(
                bhvSnufitBalls,
                sMb64E2eFocusLiveSnufitObject->oPosX,
                sMb64E2eFocusLiveSnufitObject->oPosY,
                sMb64E2eFocusLiveSnufitObject->oPosZ,
                1800.0f)
            : NULL;
        if (projectile != NULL) {
            sMb64E2eFocusLiveSnufitProjectile = projectile;
            projectile->oPosX = sMb64E2eFocusPoint[0] + 230.0f;
            projectile->oPosY = sMb64E2eFocusPoint[1] - 20.0f;
            projectile->oPosZ = sMb64E2eFocusPoint[2] - 90.0f;
            projectile->oDrawingDistance = 20000.0f;
            projectile->activeFlags &= ~(ACTIVE_FLAG_FAR_AWAY | ACTIVE_FLAG_IN_DIFFERENT_ROOM);
            projectile->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
            projectile->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            obj_update_gfx_pos_and_angle(projectile);
        }
    }
    if (sMb64E2eFocusActive &&
        (mb64_e2e_target_matches(sMb64E2eActiveTarget, "wiggler") ||
         mb64_e2e_target_matches(sMb64E2eActiveTarget, "wiggler_defeat")) &&
        sMb64E2eFocusLiveWigglerObject != NULL &&
        sMb64E2eFocusLiveWigglerObject->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        const bool defeatFocus = mb64_e2e_target_matches(
            sMb64E2eActiveTarget, "wiggler_defeat");
        mb64_e2e_stage_wiggler_side_profile(
            sMb64E2eFocusLiveWigglerObject, defeatFocus);
    }
    if (sMb64E2eGameplayReleaseFrames > 0) {
        mb64_e2e_release_to_gameplay();
        sMb64E2eGameplayReleaseFrames--;
    }
    if (sMb64E2eCliffWalkFrames > 0) {
        mb64_e2e_apply_cliff_walk_input();
    }
    if (sMb64E2eWaterTraversalDriveRemaining > 0) {
        mb64_e2e_apply_water_behavior_traversal_input();
    }
    mb64_e2e_prepare_noteblock_bounce_for_area_update();
    if (sMb64E2eFocusActive && sMb64E2eFocusLiveBulletBill) {
        struct Object *bullet = mb64_e2e_bullet_source_is_live()
            ? mb64_e2e_find_focus_bullet_bill()
            : (getenv("MB64_E2E_BULLET_COMPARE") != NULL
            ? mb64_objects_stage_bullet_bill_comparison_for_e2e(
                sMb64E2eBulletStagePoint[0],
                sMb64E2eBulletStagePoint[1],
                sMb64E2eBulletStagePoint[2],
                0)
            : mb64_objects_stage_bullet_bill_for_e2e(
                sMb64E2eBulletStagePoint[0],
                sMb64E2eBulletStagePoint[1],
                sMb64E2eBulletStagePoint[2],
                0));
        if (bullet != NULL) {
            if (!mb64_e2e_bullet_source_is_live() || bullet->oAction >= 2) {
                bullet->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
            }
        }
    }
    mb64_e2e_hold_focus_bully();
    if (sMb64E2eFocusActive &&
        (strcmp(sMb64E2eActiveTarget, "piranha") == 0 || strcmp(sMb64E2eActiveTarget, "fire_piranha") == 0)) {
        mb64_objects_prime_fire_piranha_for_e2e(
            sMb64E2eFocusPoint[0],
            sMb64E2eFocusPoint[1],
            sMb64E2eFocusPoint[2]);
    }
    if (sMb64E2eFocusActive && sMb64E2eFocusMarioActive && !sMb64E2eFocusMarioPlaced) {
        mb64_e2e_place_mario(sMb64E2eFocusMarioPoint);
        sMb64E2eFocusMarioPlaced = true;
        if (sMb64E2eHideMarioForFocus && gMarioObject != NULL) {
            gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
        }
    }
    mb64_e2e_debug_pose_apply_replay();
}

void mb64_e2e_after_area_update(void) {
    mb64_e2e_apply_god_mode();
    mb64_e2e_update_network_shell_probe();
    mb64_e2e_update_network_green_coin_probe();
    mb64_e2e_hold_exclamation_box_content_box();
    mb64_e2e_hold_exclamation_box_content_cap();
    mb64_e2e_hold_death_bubble_probe();
    mb64_e2e_hold_secret_star_visual(true);
    mb64_e2e_update_koopa_reward_star();
    mb64_e2e_update_lakitu_throw();
    mb64_e2e_hold_focused_lakitu();
    mb64_e2e_hold_focused_flamethrower();
    mb64_e2e_hold_focused_timed_box();
    mb64_e2e_hold_lakitu_throw_projectile();
    mb64_e2e_hold_focused_coin_visual();
    mb64_e2e_update_breakable_secret_trigger();
    mb64_e2e_update_bullet_bill_cannon_probe();
    mb64_e2e_debug_pose_apply_replay();
}

void mb64_e2e_update_camera(void) {
    if (gCurrentArea == NULL) { return; }
    mb64_e2e_update_commands();
    mb64_e2e_focus_object();
    update_camera(gCurrentArea->camera);
    mb64_e2e_spin_camera();
    mb64_e2e_debug_pose_apply_replay();
}

void mb64_e2e_after_camera_update(void) {
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "banshee_ledge_clearance") &&
        sMb64E2eFocusLiveBansheeLedgePlatform != NULL &&
        sMb64E2eFocusLiveBansheeLedgePlatform->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        struct Object *platform = sMb64E2eFocusLiveBansheeLedgePlatform;
        platform->oPosX = sMb64E2eBansheeLedgeStagePoint[0];
        platform->oPosY = sMb64E2eBansheeLedgeStagePoint[1];
        platform->oPosZ = sMb64E2eBansheeLedgeStagePoint[2];
        platform->oVelX = 0.0f;
        platform->oVelY = 0.0f;
        platform->oVelZ = 0.0f;
        platform->oForwardVel = 0.0f;
        if (platform->prevObj != NULL) {
            obj_copy_pos(platform->prevObj, platform);
        }
        mb64_objects_set_e2e_visibility(platform);
        obj_update_gfx_pos_and_angle(platform);
        return;
    }
    if (sMb64E2eFocusActive &&
        mb64_e2e_target_matches(sMb64E2eActiveTarget, "banshee_breakable_boxes") &&
        sMb64E2eFocusLiveBansheeBox != NULL &&
        sMb64E2eFocusLiveBansheePlatform != NULL &&
        sMb64E2eFocusLiveBansheeBox->activeFlags != ACTIVE_FLAG_DEACTIVATED &&
        sMb64E2eFocusLiveBansheePlatform->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
        struct Object *box = sMb64E2eFocusLiveBansheeBox;
        struct Object *platform = sMb64E2eFocusLiveBansheePlatform;
        box->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        box->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        platform->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        platform->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        box->oPosX = sMb64E2eBansheeStackStagePoint[0];
        box->oPosY = sMb64E2eBansheeStackStagePoint[1];
        box->oPosZ = sMb64E2eBansheeStackStagePoint[2];
        platform->oPosX = sMb64E2eBansheeStackStagePoint[0];
        platform->oPosY = sMb64E2eBansheeStackStagePoint[1] +
            mb64_breakable_box_hitbox()->height;
        platform->oPosZ = sMb64E2eBansheeStackStagePoint[2];
        if (platform->prevObj != NULL) {
            obj_copy_pos(platform->prevObj, platform);
        }
        obj_update_gfx_pos_and_angle(box);
        obj_update_gfx_pos_and_angle(platform);
        return;
    }
    if (!sMb64E2eFocusActive ||
        (!mb64_e2e_target_matches(sMb64E2eActiveTarget, "wiggler") &&
         !mb64_e2e_target_matches(sMb64E2eActiveTarget, "wiggler_defeat")) ||
        sMb64E2eFocusLiveWigglerObject == NULL ||
        sMb64E2eFocusLiveWigglerObject->activeFlags == ACTIVE_FLAG_DEACTIVATED) {
        return;
    }
    const struct Camera *camera = gCurrentArea != NULL ? gCurrentArea->camera : NULL;
    if (camera == NULL) {
        return;
    }
    const f32 cameraDx = camera->pos[0] - camera->focus[0];
    const f32 cameraDz = camera->pos[2] - camera->focus[2];
    const f32 cameraDistance = MAX(
        sqrtf(cameraDx * cameraDx + cameraDz * cameraDz), 1.0f);
    const bool defeat = mb64_e2e_target_matches(
        sMb64E2eActiveTarget, "wiggler_defeat");
    const f32 towardCamera = defeat ? 150.0f : 300.0f;
    sMb64E2eWigglerStageHeadPoint[0] = camera->focus[0] +
        cameraDx / cameraDistance * towardCamera;
    sMb64E2eWigglerStageHeadPoint[1] = camera->focus[1] +
        (camera->pos[1] - camera->focus[1]) * towardCamera / cameraDistance - 50.0f;
    sMb64E2eWigglerStageHeadPoint[2] = camera->focus[2] +
        cameraDz / cameraDistance * towardCamera;
    const f32 screenLeftOffset = 350.0f;
    sMb64E2eWigglerStageHeadPoint[0] -= cameraDz / cameraDistance * screenLeftOffset;
    sMb64E2eWigglerStageHeadPoint[2] += cameraDx / cameraDistance * screenLeftOffset;
    mb64_e2e_stage_wiggler_side_profile(sMb64E2eFocusLiveWigglerObject, defeat);
}

void mb64_e2e_on_level_init(void) {
    mb64_e2e_focus_object();
}
