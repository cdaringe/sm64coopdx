#ifndef MB64_OBJECTS_H
#define MB64_OBJECTS_H

#include "mb64.h"
#include "types.h"

#define MB64_OBJECT_DEBUG_LABEL_CAPACITY 1024

struct Object;
struct MarioState;
struct Waypoint;

enum Mb64ObjectNetworkDiagnosticKind {
    MB64_OBJECT_NETWORK_DIAG_BULLY,
    MB64_OBJECT_NETWORK_DIAG_THWOMP,
    MB64_OBJECT_NETWORK_DIAG_BULLET_BILL,
    MB64_OBJECT_NETWORK_DIAG_FLY_GUY,
    MB64_OBJECT_NETWORK_DIAG_COUNT,
};

struct Mb64ObjectNetworkDiagnosticCount {
    u32 liveObjectCount;
    u32 syncedObjectCount;
};

struct Mb64ObjectNetworkDiagnostics {
    u32 liveObjectCount;
    u32 syncedObjectCount;
    u32 liveDynamicObjectCount;
    u32 syncedDynamicObjectCount;
    struct Mb64ObjectNetworkDiagnosticCount categories[MB64_OBJECT_NETWORK_DIAG_COUNT];
};

struct Mb64ObjectSpawnDiagnostics {
    u32 spawnedObjectCount;
    u32 unsupportedObjectCount;
    u32 skippedObjectCount;
    u32 failedObjectCount;
    u32 droppedObjectCount;
    u32 totalAuthoredObjectCount;
    u32 vanillaRemovedObjectCount;
    u32 vanillaRemainingObjectCount;
    u32 missingRemovedSyncIdsBuffered;
    u32 missingRemovedSyncIdsPending;
    u32 missingRemovedSyncIdsApplied;
    u32 missingRemovedSyncRedCoinsCollected;
};

struct Mb64RenderGuardDiagnostics {
    u32 rejectedDescendantCount;
    u32 undeclaredDependencyCount;
    u32 modelMismatchCount;
    u32 missingGraphCount;
};

struct Mb64HiddenStarGateDiagnostics {
    u32 triggerStarTrackedSlots;
    u32 hiddenHolders;
    u32 visibleHolders;
    u32 inactiveHolders;
    u32 wrongBehaviorHolders;
    u32 wrongTypeHolders;
    u32 wrongVisualHolders;
};

struct Mb64E2eRuntimeCoinProbe {
    u32 totalCoins;
    u32 blueCoins;
    u32 yellowCoins;
    u32 redCoins;
    u32 drawableCoins;
};

struct Mb64ObjectDebugLabel {
    f32 x;
    f32 y;
    f32 z;
    char text[64];
};

struct Mb64BowlingBallRetirementDiagnostics {
    u32 controllers;
    u32 liveBalls;
    u32 peakLiveBalls;
    u32 retiredTotal;
    u32 retiredPathEnd;
    u32 retiredWall;
};

struct Mb64WoodplatMovingFloorDiagnostics {
    u32 liveWoodplats;
    u32 supportedByLoopingPlatforms;
    u32 physicsRegistered;
    u32 minimumObservedFrames;
};

void mb64_objects_spawn(const mb64_level_t *lvl);
void mb64_objects_free(void);
u32 mb64_objects_lifecycle_cleanup_last_count(void);
u32 mb64_objects_lifecycle_cleanup_total_count(void);
u32 mb64_objects_lifecycle_references_cleared_last_count(void);
void mb64_objects_update_visuals(void);
const Collision *mb64_objects_platform_on_track_collision(
    struct Object *obj, const Collision *fallback);
int mb64_objects_platform_on_track_activate(struct Object *obj, f32 *forwardVel);
int mb64_objects_platform_on_track_speed(struct Object *obj, f32 *forwardVel);
int mb64_objects_platform_on_track_preserve_uniform_scale(struct Object *obj);
int mb64_objects_platform_on_track_uses_source_visual(struct Object *obj);
int mb64_objects_platform_on_track_uses_source_collision(struct Object *obj);
int mb64_objects_bowling_ball_should_retire(struct Object *ball,
                                            int pathReachedEnd,
                                            int hitWall);
int mb64_objects_follow_bowling_ball_path(struct Object *ball, int *handled);
int mb64_objects_bowling_ball_should_retire_after_initial_path(
    struct Object *ball, int pathReachedEnd);
void mb64_objects_get_bowling_ball_retirement_diagnostics(
    struct Mb64BowlingBallRetirementDiagnostics *diag);
void mb64_objects_get_woodplat_moving_floor_diagnostics(
    struct Mb64WoodplatMovingFloorDiagnostics *diag);
struct Object *mb64_objects_find_supported_woodplat(void);
bool mb64_objects_note_missing_removed_sync_id(u32 syncId);
void mb64_objects_clear_missing_removed_sync_ids(void);
int mb64_objects_apply_conveyor_platform_displacement(struct Object *obj, struct Object *platform);
int mb64_objects_step_authored_bully(struct Object *obj);
int mb64_objects_begin_authored_bully_knockback(struct Object *obj);
int mb64_objects_update_authored_bully_knockback(struct Object *obj);
int mb64_objects_apply_authored_bully_hitbox(struct Object *obj);
int mb64_objects_handle_authored_bully_lava_death(struct Object *obj);
int mb64_objects_handle_authored_bully_death_plane(struct Object *obj);
int mb64_objects_resolve_authored_reward(struct Object *obj, struct Object **starDrop);
f32 mb64_objects_authored_wiggler_walk_speed(struct Object *obj, f32 fallbackSpeed);
int mb64_objects_update_authored_wiggler_shrink(struct Object *obj);
int mb64_objects_update_authored_wiggler_fall(struct Object *obj);
int mb64_objects_should_skip_tile_pole_fallback(const struct MarioState *m);
int mb64_objects_is_spawned(const struct Object *obj);
int mb64_objects_is_render_allowed(const struct Object *obj);
int mb64_objects_configure_koopa_the_quick(struct Object *koopa);
int mb64_objects_start_koopa_the_quick_race(struct Object *koopa);
int mb64_objects_follow_koopa_the_quick_path(struct Object *koopa, int *handled);
int mb64_objects_finish_koopa_the_quick_at_endpoint(struct Object *koopa);
int mb64_objects_koopa_the_quick_reward_star_pos(struct Object *koopa, Vec3f out);
int mb64_objects_configure_bowling_ball_spawner(struct Object *spawner);
int mb64_objects_configure_bowling_ball_physics(struct Object *ball);
void mb64_objects_mark_runtime_child(struct Object *obj);
int mb64_objects_is_runtime_child(const struct Object *obj);
int mb64_objects_set_bowling_ball_waypoints(struct Object *ball);
int mb64_objects_set_bowling_ball_initial_velocity(struct Object *ball);
int mb64_objects_clamp_bowling_ball_velocity(struct Object *ball);
s16 mb64_objects_bowling_ball_yaw_step(struct Object *ball, s16 fallbackStep);
f32 mb64_objects_bowling_ball_exclusion_distance(struct Object *spawner, f32 fallbackDistance);
u32 mb64_objects_bowling_ball_child_model(struct Object *spawner, u32 fallbackModel);
int mb64_objects_bowling_ball_uses_expected_model(struct Object *ball);
u32 mb64_objects_enemy_lakitu_projectile_model(struct Object *lakitu, u32 fallbackModel);
u32 mb64_objects_snufit_projectile_model(struct Object *snufit, u32 fallbackModel);
int mb64_objects_snufit_projectile_uses_expected_model(struct Object *projectile);
int mb64_objects_snufit_uses_expected_model(struct Object *snufit);
int mb64_objects_motos_uses_expected_model(struct Object *motos);
int mb64_objects_enemy_lakitu_uses_expected_model(struct Object *lakitu);
int mb64_objects_enemy_lakitu_projectile_uses_expected_model(struct Object *projectile);
int mb64_objects_enemy_lakitu_projectile_uses_yoshi_model(struct Object *projectile);
int mb64_objects_boo_uses_expected_model(struct Object *boo);
int mb64_objects_boo_uses_coin_visual(struct Object *boo);
int mb64_objects_scuttlebug_uses_expected_model(struct Object *scuttlebug);
int mb64_objects_tree_uses_expected_model(struct Object *tree);
s32 mb64_objects_dialog_id(u8 selector);
int mb64_objects_dialog_text_matches(u8 selector, s32 dialogId);
struct Waypoint *mb64_objects_koopa_the_quick_trajectory(struct Object *koopa);
s32 mb64_objects_koopa_the_quick_trajectory_index(struct Object *koopa, struct Waypoint *waypoint);
u32 mb64_objects_get_debug_labels(struct Mb64ObjectDebugLabel *labels, u32 capacity);
u32 mb64_objects_count_authored_stars(const mb64_level_t *lvl);
s32 mb64_objects_pending_red_coin_imbues(void);
s32 mb64_objects_red_coin_collected_count(s32 totalRedCoins, s32 liveRedCoins);
int mb64_objects_hidden_star_trigger_is_unlocked(struct Object *trigger);
int mb64_objects_moneybag_hidden_update(struct Object *obj);
struct Object *mb64_objects_stage_moneybag_revealed_for_e2e(
    struct Object *source, f32 x, f32 y, f32 z);
int mb64_objects_moneybag_uses_expected_model(struct Object *moneybag);
int mb64_objects_moneybag_hidden_uses_expected_model(struct Object *coin);
void mb64_objects_get_spawn_diagnostics(struct Mb64ObjectSpawnDiagnostics *diag);
void mb64_objects_get_render_guard_diagnostics(struct Mb64RenderGuardDiagnostics *diag);
void mb64_objects_get_network_diagnostics(struct Mb64ObjectNetworkDiagnostics *diag);
const struct Mb64ObjectNetworkDiagnosticCount *mb64_objects_network_diagnostic(
    const struct Mb64ObjectNetworkDiagnostics *diag,
    enum Mb64ObjectNetworkDiagnosticKind kind);
struct Object *mb64_objects_find_nearest_pokey(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_pokey_part(f32 x, f32 y, f32 z);
void mb64_objects_count_pokey_parts(struct Object *pokey, s32 *activeParts, s32 *drawableParts);
void mb64_objects_stage_e2e_pokey_stack(struct Object *pokey);
struct Object *mb64_objects_find_nearest_runtime_coin_for_e2e(f32 x, f32 y, f32 z, f32 maxDist);
struct Object *mb64_objects_trigger_pokey_head_attack_for_e2e(
    struct Object *pokey,
    struct Mb64E2eRuntimeCoinProbe *probe);
struct Object *mb64_objects_trigger_mr_i_death_for_e2e(struct Object *mrI);
int mb64_objects_thwomp_try_death_drop(struct Object *obj);
struct Object *mb64_objects_trigger_thwomp_death_drop_for_e2e(struct Object *thwomp);
struct Object *mb64_objects_find_nearest_authored_type(u8 type, f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_bully(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_thwomp_family(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_fly_guy(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_bullet_bill(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_fire_piranha(f32 x, f32 y, f32 z);
void mb64_objects_prime_fire_piranha_for_e2e(f32 x, f32 y, f32 z);
void mb64_objects_stage_bully_for_e2e(struct Object *obj, f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_big_bully_variant_for_e2e(
    u8 objectType, f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_big_chill_bully_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_scuttlebug_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_conveyor_for_e2e(u8 bparam, f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_bullet_bill_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_bullet_bill_comparison_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_exclamation_box_for_e2e(u8 bparam, f32 x, f32 y, f32 z, s16 yaw);
int mb64_objects_e2e_force_exclamation_box_content_spawn(struct Object *box);
struct Object *mb64_objects_stage_green_coin_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
u32 mb64_objects_stage_static_catalog_for_e2e(f32 x, f32 y, f32 z, f32 spacing);
u32 mb64_objects_stage_badge_catalog_for_e2e(f32 x, f32 y, f32 z, f32 spacing);
u32 mb64_objects_badge_catalog_drawable_count(void);
void mb64_objects_hold_badge_catalog_for_e2e(void);
u32 mb64_objects_fire_spitter_flame_model(struct Object *spitter, u32 fallbackModel);
void mb64_objects_force_blue_coin_visual_for_e2e(struct Object *coin);
void mb64_objects_force_yellow_coin_visual_for_e2e(struct Object *coin);
void mb64_objects_force_mr_i_loot_coin_visual_for_e2e(struct Object *coin);
void mb64_objects_set_e2e_visibility(struct Object *visibleObject);
void mb64_objects_set_e2e_pokey_visibility(struct Object *visiblePokey);
void mb64_objects_set_e2e_terrain_visibility(void);
void mb64_objects_restore_e2e_visibility(void);
void mb64_objects_set_purple_switch_visual_for_e2e(struct Object *obj);
u32 mb64_objects_e2e_exclamation_box_content_spawns(void);
u32 mb64_objects_e2e_exclamation_box_content_expected_items(void);
u32 mb64_objects_e2e_unowned_coin_visuals(void);
u32 mb64_objects_e2e_runtime_coin_visual_failures(void);
u32 mb64_objects_e2e_conveyor_texscroll_frames(void);
s16 mb64_objects_e2e_conveyor_texscroll_first_tc(void);
s16 mb64_objects_e2e_conveyor_texscroll_latest_tc(void);
u32 mb64_objects_e2e_conveyor_texscroll_changes(void);
s16 mb64_objects_e2e_conveyor_texscroll_min_tc(void);
s16 mb64_objects_e2e_conveyor_texscroll_max_tc(void);
void mb64_objects_e2e_set_onoff_state(u8 state);
int mb64_objects_e2e_conveyor_visual_state(const struct Object *obj);
int mb64_objects_e2e_coin_is_drawable(const struct Object *obj);
int mb64_objects_e2e_coin_visual_model(const struct Object *obj);
int mb64_objects_e2e_coin_visual_matches_blue(const struct Object *obj);
int mb64_objects_e2e_is_thwomp_family(const struct Object *obj);
u32 mb64_objects_e2e_visible_hidden_secret_star_holders(void);
void mb64_objects_get_hidden_star_gate_diagnostics(struct Mb64HiddenStarGateDiagnostics *diag);
int mb64_objects_uses_cork_box_visual(const struct Object *obj);
int mb64_objects_uses_reinforced_box_visual(const struct Object *obj);
int mb64_objects_uses_timed_box_visual(const struct Object *obj);
int mb64_objects_uses_timed_box_preview_visual(const struct Object *obj);
int mb64_objects_uses_timed_block_hollow_yellow_visual(const struct Object *obj);
int mb64_objects_uses_timed_block_solid_yellow_visual(const struct Object *obj);
u32 mb64_objects_e2e_stale_track_prunes(void);

#endif /* MB64_OBJECTS_H */
