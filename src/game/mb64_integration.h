#ifndef MB64_INTEGRATION_H
#define MB64_INTEGRATION_H

#include <stdbool.h>
#include "types.h"
#include "mb64.h"

struct MarioState;

struct Mb64IntegrationTiming {
    u32 loadMs;
    u32 renderMs;
    u32 collisionMs;
    u32 objectsMs;
    u32 activeAreaTotalMs;
    u32 frameSamples;
    u32 areaUpdateUsAvg;
    u32 areaUpdateUsMax;
    u32 objectVisualsUsAvg;
    u32 objectVisualsUsMax;
    u32 e2eUsAvg;
    u32 e2eUsMax;
    u32 renderPrepareSamples;
    u32 renderPrepareUsAvg;
    u32 renderPrepareUsMax;
};

/* The currently loaded level (NULL until an .mb64 is loaded). */
extern mb64_level_t *gMb64Level;

/* Load an .mb64 file; returns 1 on success, 0 on failure. */
int mb64_integration_load(const char *path);

/* Queue an .mb64 load for the next MB64 integration update. */
int mb64_integration_request_load(const char *path);

/* Queue a host-synced peer load; spawn info is recorded but Mario is not
 * directly moved during the load, so Lua can trigger a fresh same-level warp. */
int mb64_integration_request_host_synced_load(const char *path);

/* Apply a pending active-area MB64 reload outside Lua callbacks. */
int mb64_integration_update(void);

/* MB64 lifecycle hooks used by CoopDx's core area update loop. */
void mb64_integration_before_area_update(void);
void mb64_integration_after_area_update(void);
void mb64_integration_update_camera(void);
void mb64_integration_after_play_mode_update(void);

/* Re-apply the loaded MB64 level after a CoopDx level transition. */
void mb64_integration_on_level_init(void);

/* Override vanilla warp-node spawn info with the active MB64 spawn. */
bool mb64_integration_reapply_spawn_after_warp(bool moveMario);

/* Reset MB64-authored gameplay state after a same-level death respawn. */
bool mb64_integration_reset_after_death_warp(void);
bool mb64_integration_debit_life_for_death(struct MarioState *m);
bool mb64_integration_death_exit_should_debit_life(struct MarioState *m);
void mb64_integration_on_game_over(s16 entryLevel);

/* Restore Mario's level-entry condition after MB64 load/respawn paths. */
void mb64_integration_restore_mario_for_fresh_spawn(void);

/* True when an MB64 level is currently active in the CoopDx area. */
bool mb64_integration_is_active(void);

/* True when MB64's imported mesh owns fixed environment movtex for the active area. */
bool mb64_integration_owns_environment_movtex(void);

/* True for MB64-authored surfaces that MB64 treats as vanish-cap pass-through. */
bool mb64_integration_surface_is_vanish_cap_passable(s16 surfaceType);

/* True for MB64-authored surfaces that MB64 excludes from camera collision. */
bool mb64_integration_surface_has_no_cam_collision(s16 surfaceType);

/* False when MB64 source semantics intentionally omit the water-plunge upwarp. */
bool mb64_integration_allows_water_plunge_upwarp(void);

/* True when the active MB64 floor absorbs landing damage. */
bool mb64_integration_floor_prevents_fall_damage(struct MarioState *m);

/* Optional platform-on-track policy supplied only while MB64 is active. */
const Collision *mb64_integration_platform_on_track_collision(
    struct Object *obj, const Collision *fallback);
int mb64_integration_platform_on_track_activate(struct Object *obj, f32 *forwardVel);
int mb64_integration_platform_on_track_speed(struct Object *obj, f32 *forwardVel);
f32 mb64_integration_platform_on_track_scale_y(struct Object *obj, f32 hostScaleY);

/* Include MB64 red-coin imbues that have not spawned their collectible yet. */
s32 mb64_integration_red_coin_remaining_count(s32 liveRedCoins);
s32 mb64_integration_red_coin_collected_count(s32 totalRedCoins, s32 liveRedCoins);

/* MB64 ledge grabs require source-parity headroom at the resolved hang point. */
bool mb64_integration_ledge_grab_has_clearance(f32 x, f32 ledgeY, f32 z,
                                               f32 *ceilingY);

/* Transient per-loaded-level MB64 star state. */
bool mb64_integration_star_is_collected(u8 starIndex);
void mb64_integration_collect_star(u8 starIndex);
u64 mb64_integration_collected_star_mask(void);
void mb64_integration_set_collected_star_mask(u64 mask);
void mb64_integration_seed_next_collected_star_mask(u64 mask);
s32 mb64_integration_collected_star_count(void);
s32 mb64_integration_total_star_count(void);
s32 mb64_integration_coin_star_requirement(void);
bool mb64_integration_all_stars_collected(void);
bool mb64_integration_try_start_all_stars_exit_prompt(struct MarioState *m);
bool mb64_integration_handle_all_stars_exit_response(struct MarioState *m);
bool mb64_integration_all_stars_exit_prompt_opened(void);

/* Buffer an MB64 authored sync removal that arrived before the object exists. */
bool mb64_integration_note_missing_removed_sync_id(u32 syncId);

/* Apply MB64 tile-stack pole interactions before generic wall pushback wins. */
bool mb64_integration_check_pole_interaction(struct MarioState *m);

/* Active MB64 playable X/Z bounds in CoopDx world units. */
bool mb64_integration_level_bounds(f32 *min, f32 *max);

/* Clamp an X/Z position to the active MB64 playable bounds. */
bool mb64_integration_clamp_level_bounds(f32 *x, f32 *z);

/* Move an MB64 camera point out of a solid MB64 tile, preserving its focus ray. */
bool mb64_integration_resolve_camera_position(Vec3f focus, Vec3f pos);

/* Validate Mario after object knockback that may have moved him through MB64 walls. */
bool mb64_integration_resolve_mario_object_knockback(struct MarioState *m, Vec3f previousPos);

/* True when MB64 proof harness is intentionally holding Mario in death bubble. */
bool mb64_integration_holding_death_bubble_probe(void);

/* True when MB64 proof harness needs an unobstructed visual frame. */
bool mb64_integration_should_suppress_debug_hud(void);

/* Free the currently loaded level. */
void mb64_integration_free(void);

/* E2E-visible mapping from MB64 save-format envfx id to CoopDx runtime mode. */
int mb64_integration_envfx_mode_for_e2e(u8 mb64EnvFx);

/* E2E-visible mapping from MB64 music menu index to CoopDx sequence id. */
u16 mb64_integration_music_sequence_for_e2e(u8 mb64Seq);

/* Latest MB64 integration timing breakdown for observability/E2E reports. */
void mb64_integration_get_timing(struct Mb64IntegrationTiming *timing);
u64 mb64_integration_time_us(void);
void mb64_integration_record_render_prepare_us(u32 elapsedUs);

/* Absolute/relative path of the currently loaded MB64 file, or "" when inactive. */
const char *mb64_integration_loaded_path(void);

#endif /* MB64_INTEGRATION_H */
