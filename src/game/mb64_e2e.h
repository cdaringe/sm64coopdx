#ifndef MB64_E2E_H
#define MB64_E2E_H

#include <stdbool.h>

struct Object;

void mb64_e2e_write_state(void);
void mb64_e2e_debug_pose_update(void);
void mb64_e2e_debug_pose_log_once(void);
bool mb64_e2e_debug_pose_replay(const char *token);
void mb64_e2e_start_traversal_nudge(void);
void mb64_e2e_start_death_respawn_probe(void);
void mb64_e2e_start_lives_game_over_probe(void);
void mb64_e2e_note_game_over_exit(short entryLevel);
void mb64_e2e_start_death_state_reset_probe(void);
void mb64_e2e_start_level_fresh_spawn_probe(void);
void mb64_e2e_start_quicksand_death_probe(void);
void mb64_e2e_start_material_surfaces_probe(void);
void mb64_e2e_start_death_plane_probe(void);
void mb64_e2e_start_death_bubble_probe(void);
void mb64_e2e_start_fence_ground_probe(void);
void mb64_e2e_start_fence_barrier_probe(void);
void mb64_e2e_start_level_bounds_probe(void);
void mb64_e2e_start_bars_vanish_cap_probe(void);
void mb64_e2e_start_bottom_collision_probe(void);
void mb64_e2e_start_water_behavior_probe(void);
void mb64_e2e_start_blue_coin_switch_probe(void);
void mb64_e2e_start_mr_i_loot_probe(void);
void mb64_e2e_start_big_chill_bully_knockback_probe(void);
void mb64_e2e_start_big_bully_wall_hit_probe(void);
void mb64_e2e_start_red_coin_ui_probe(void);
void mb64_e2e_start_sign_dialog_probe(void);
void mb64_e2e_start_red_coin_star_probe(void);
void mb64_e2e_start_koopa_reward_star_probe(void);
void mb64_e2e_start_lakitu_throw_probe(void);
void mb64_e2e_start_secret_star_probe(void);
void mb64_e2e_start_star_collection_probe(void);
void mb64_e2e_start_network_probes(void);
void mb64_e2e_stop_network_probes(void);
void mb64_e2e_start_all_stars_exit_prompt_probe(void);
void mb64_e2e_start_purple_switch_hidden_box_probe(void);
void mb64_e2e_start_exclamation_box_content_probe(void);
void mb64_e2e_start_noteblock_bounce_probe(void);
void mb64_e2e_start_conveyor_motion_probe(void);
void mb64_e2e_start_breakable_secret_trigger_probe(void);
void mb64_e2e_start_woodplat_collision_child_probe(void);
void mb64_e2e_start_woodplat_water_probe(void);
void mb64_e2e_start_showrunner_child_probe(void);
void mb64_e2e_start_pole_climb_probe(void);
void mb64_e2e_start_flat_seam_probe(void);
void mb64_e2e_start_walk_off_cliff_probe(void);
void mb64_e2e_start_spire_spawn_back_cliff_probe(void);
void mb64_e2e_start_cliff_audit(void);
void mb64_e2e_start_seam_audit(int auditId);
void mb64_e2e_start_spire_spawn_bridge_seam_probe(void);
void mb64_e2e_start_spire_spawn_bridge_seam_visual(void);
void mb64_e2e_request_focus(const char *target, int serial);
void mb64_e2e_reset_focus_for_level_load(void);
void mb64_e2e_clear_focus(void);
void mb64_e2e_release_focus_to_gameplay(void);
void mb64_e2e_set_network_loading(int active, int version,
                                  unsigned int downloadedBytes,
                                  unsigned int totalBytes);
void mb64_e2e_before_area_update(void);
void mb64_e2e_after_area_update(void);
void mb64_e2e_update_camera(void);
void mb64_e2e_after_camera_update(void);
void mb64_e2e_on_level_init(void);
void mb64_e2e_on_objects_respawned(void);
bool mb64_e2e_holding_death_bubble_probe(void);
bool mb64_e2e_wants_collision_debug_overlay(void);
bool mb64_e2e_collision_debug_origin(float out[3]);
bool mb64_e2e_wants_object_collision_debug_only(void);
bool mb64_e2e_should_draw_object_collision_debug(struct Object *obj);
bool mb64_e2e_should_suppress_debug_hud(void);
bool mb64_e2e_is_focus_live_pokey(void);
bool mb64_e2e_is_focus_isolating_objects(void);
void mb64_e2e_record_woodplat_water_update(struct Object *obj, float waterLevel,
                                           float previousVelY, float expectedVelY,
                                           unsigned char marioOnPlatform,
                                           unsigned char groundPoundLanding);
void mb64_e2e_record_woodplat_water_sample(struct Object *obj, float waterLevel,
                                           unsigned char hasCollisionChild,
                                           unsigned char isStacked);

#endif // MB64_E2E_H
