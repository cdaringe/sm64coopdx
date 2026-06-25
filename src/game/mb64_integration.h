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

/* Restore Mario's level-entry condition after MB64 load/respawn paths. */
void mb64_integration_restore_mario_for_fresh_spawn(void);

/* True when an MB64 level is currently active in the CoopDx area. */
bool mb64_integration_is_active(void);

/* Transient per-loaded-level MB64 star state. */
bool mb64_integration_star_is_collected(u8 starIndex);
void mb64_integration_collect_star(u8 starIndex);
s32 mb64_integration_collected_star_count(void);

/* Apply MB64 tile-stack pole interactions before generic wall pushback wins. */
bool mb64_integration_check_pole_interaction(struct MarioState *m);

/* Active MB64 playable X/Z bounds in CoopDx world units. */
bool mb64_integration_level_bounds(f32 *min, f32 *max);

/* Clamp an X/Z position to the active MB64 playable bounds. */
bool mb64_integration_clamp_level_bounds(f32 *x, f32 *z);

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

/* Absolute/relative path of the currently loaded MB64 file, or "" when inactive. */
const char *mb64_integration_loaded_path(void);

#endif /* MB64_INTEGRATION_H */
