#!/usr/bin/env python3
"""Verify MB64 integration boundaries inside CoopDx core modules."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


FORBIDDEN_LEVEL_UPDATE_PATTERNS: tuple[tuple[str, re.Pattern[str]], ...] = (
    (
        "level_update.c must not include mb64_e2e.h directly; use mb64_integration.h hooks",
        re.compile(r'^\s*#\s*include\s+"mb64_e2e\.h"', re.MULTILINE),
    ),
    (
        "level_update.c must not include lower-level MB64 modules directly; use mb64_integration.h hooks",
        re.compile(r'^\s*#\s*include\s+"mb64_(?:collision|objects|render|theme)\.h"', re.MULTILINE),
    ),
    (
        "level_update.c must not call mb64_e2e_* directly; use mb64_integration_* hooks",
        re.compile(r"\bmb64_e2e_[A-Za-z0-9_]+\s*\("),
    ),
)

FORBIDDEN_CORE_E2E_PATTERNS: tuple[tuple[str, re.Pattern[str]], ...] = (
    (
        'core gameplay modules must not include mb64_e2e.h directly; use mb64_integration.h hooks',
        re.compile(r'^\s*#\s*include\s+"mb64_e2e\.h"', re.MULTILINE),
    ),
    (
        "core gameplay modules must not call mb64_e2e_* directly; use mb64_integration_* hooks",
        re.compile(r"\bmb64_e2e_[A-Za-z0-9_]+\s*\("),
    ),
)

ALLOWED_COOPDX_MB64_BEHAVIOR_CALLBACKS: frozenset[str] = frozenset(
    {
        # Temporary CoopDx-side MB64 ports. Keep this set small and shrink it as
        # behavior logic moves behind libmb64/MB64-owned helper APIs.
        "bhv_mb64_breakable_box_init",
        "bhv_mb64_breakable_box_loop",
        "bhv_mb64_breakable_box_fragment_loop",
        "bhv_mb64_breakable_box_rf_init",
        "bhv_mb64_breakable_box_rf_loop",
        "bhv_mb64_bullet_bill_init",
        "bhv_mb64_bullet_bill_loop",
        "bhv_mb64_badge_loop",
        "bhv_mb64_chicken_init",
        "bhv_mb64_cosmic_projectile_loop",
        "bhv_mb64_crablet_init",
        "bhv_mb64_crablet_loop",
        "bhv_mb64_fire_bro_ball_loop",
        "bhv_mb64_fire_bro_init",
        "bhv_mb64_fire_bro_loop",
        "bhv_mb64_flamethrower_flame_loop",
        "bhv_mb64_flamethrower_loop",
        "bhv_mb64_green_coin_init",
        "bhv_mb64_green_coin_loop",
        "bhv_mb64_hammer_bro_init",
        "bhv_mb64_hammer_bro_loop",
        "bhv_mb64_hammer_loop",
        "bhv_mb64_phantasm_init",
        "bhv_mb64_phantasm_loop",
        "bhv_mb64_showrunner_init",
        "bhv_mb64_showrunner_loop",
        "bhv_mb64_showrunner_flame_loop",
        "bhv_mb64_showrunner_spike_loop",
        "bhv_mb64_showrunner_tennis_loop",
        "bhv_mb64_showrunner_tennis_trail_loop",
        "bhv_mb64_motos_init",
        "bhv_mb64_motos_loop",
        "bhv_mb64_motos_hand_loop",
        "bhv_mb64_rex_init",
        "bhv_mb64_moleman_init",
        "bhv_mb64_cobie_init",
        "bhv_mb64_cobie_loop",
        "bhv_mb64_toad_init",
        "bhv_mb64_tuxie_init",
        "bhv_mb64_ukiki_init",
        "bhv_mb64_conveyor_init",
        "bhv_mb64_conveyor_loop",
        "bhv_mb64_exclamation_box_init",
        "bhv_mb64_exclamation_box_loop",
        "bhv_mb64_floor_switch_hidden_objects_loop",
        "bhv_mb64_fire_spinner_loop",
        "bhv_mb64_hidden_object_loop",
        "bhv_mb64_noteblock_init",
        "bhv_mb64_noteblock_loop",
        "bhv_mb64_onoff_block_init",
        "bhv_mb64_onoff_block_loop",
        "bhv_mb64_onoff_button_loop",
        "bhv_mb64_podoboo_loop",
        "bhv_mb64_pokey_body_part_update",
        "bhv_mb64_pokey_update",
        "bhv_mb64_powerup_init",
        "bhv_mb64_powerup_loop",
        "bhv_mb64_timed_block_init",
        "bhv_mb64_timed_block_loop",
        "bhv_mb64_woodplat_col_init",
        "bhv_mb64_woodplat_init",
        "bhv_mb64_woodplat_loop",
    }
)

FORBIDDEN_COOPDX_THEME_BRANCH_PATTERNS: tuple[tuple[str, re.Pattern[str]], ...] = (
    (
        "CoopDx MB64 code must not switch on level->header.theme directly; use libmb64 theme/material APIs",
        re.compile(r"\bswitch\s*\([^)]*header\.theme[^)]*\)"),
    ),
    (
        "CoopDx MB64 code must not compare level->header.theme directly; use libmb64 theme/material APIs",
        re.compile(r"\bheader\.theme\s*(?:==|!=|<=|>=|<|>)"),
    ),
    (
        "CoopDx MB64 code must not compare against raw MB64 theme constants; use libmb64 theme/material APIs",
        re.compile(r"(?:==|!=|<=|>=|<|>)\s*MB64_THEME_[A-Z0-9_]+"),
    ),
)

ALLOWED_C_MB64_E2E_COMMAND_PREFIXES: frozenset[str] = frozenset()

REQUIRED_WOODPLAT_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_woodplat_config",
        "mb64_woodplat_stack_height",
        "mb64_woodplat_should_stack",
        "mb64_woodplat_water_velocity",
        "mb64_woodplat_should_die_on_death_barrier",
    }
)

REQUIRED_LOOPING_PLATFORM_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_looping_platform_config",
    }
)

REQUIRED_EXCLAMATION_BOX_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_exclamation_box_config",
        "mb64_exclamation_box_should_explode",
        "mb64_exclamation_box_should_respawn",
    }
)

REQUIRED_FLOOR_SWITCH_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_floor_switch_config",
        "mb64_floor_switch_hidden_box_timer",
        "mb64_floor_switch_fast_tick_threshold",
        "mb64_floor_switch_should_press",
        "mb64_floor_switch_scale_done",
        "mb64_floor_switch_should_timeout",
        "mb64_hidden_box_should_blink",
        "mb64_timed_block_config",
        "mb64_timed_block_state",
    }
)

REQUIRED_CONVEYOR_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_conveyor_shape",
        "mb64_conveyor_state",
        "mb64_conveyor_effective_bparam",
        "mb64_conveyor_has_vertical_push",
        "mb64_conveyor_should_flip_state",
    }
)

REQUIRED_NOTEBLOCK_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_noteblock_config",
        "mb64_noteblock_graph_angle",
        "mb64_noteblock_next_velocity",
        "mb64_noteblock_should_bounce",
    }
)

REQUIRED_ONOFF_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_onoff_button_pressed_scale",
        "mb64_onoff_button_scale_step",
        "mb64_onoff_button_collision_min_scale",
        "mb64_onoff_button_initial_anim_state",
        "mb64_onoff_button_is_pressed",
        "mb64_onoff_button_should_rise",
        "mb64_onoff_state_from_bparam",
        "mb64_onoff_block_is_active",
    }
)

REQUIRED_CRABLET_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_crablet_config",
        "mb64_crablet_hitbox",
        "mb64_crablet_should_attack",
        "mb64_crablet_should_end_attack",
        "mb64_crablet_should_finish_recovery",
        "mb64_crablet_hurt_quicksand_depth",
    }
)

REQUIRED_BRO_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_fire_bro_config",
        "mb64_fire_bro_hitbox",
        "mb64_fire_bro_can_throw",
        "mb64_fire_bro_should_start_throw",
        "mb64_fire_bro_should_repeat_or_jump",
        "mb64_fire_bro_should_delete_fireball",
        "mb64_fire_bro_should_bounce_fireball",
        "mb64_hammer_bro_config",
        "mb64_hammer_projectile_hitbox",
        "mb64_hammer_bro_can_throw",
        "mb64_hammer_bro_should_start_throw",
        "mb64_hammer_bro_should_leave_hold",
        "mb64_hammer_bro_should_repeat_or_jump",
        "mb64_hammer_bro_random_range",
        "mb64_hammer_bro_hurt_quicksand_depth",
        "mb64_hammer_bro_projectile_y_offset",
        "mb64_hammer_should_arm_hitbox",
        "mb64_hammer_should_delete",
    }
)

REQUIRED_AUX_BEHAVIOR_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_chicken_config",
        "mb64_motos_config",
        "mb64_motos_should_search",
        "mb64_motos_should_stop_searching",
        "mb64_motos_should_throw",
        "mb64_motos_escape_succeeds",
        "mb64_motos_should_leave_recover_wait",
        "mb64_rex_config",
        "mb64_moleman_config",
        "mb64_cobie_config",
        "mb64_toad_config",
        "mb64_tuxie_config",
        "mb64_ukiki_config",
        "mb64_podoboo_config",
        "mb64_podoboo_launch_velocity",
        "mb64_podoboo_should_reset_idle_timer",
        "mb64_podoboo_should_spawn_warmup_flame",
        "mb64_podoboo_should_launch",
    }
)

REQUIRED_COLLECTIBLE_BEHAVIOR_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_badge_config",
        "mb64_badge_is_equipped",
        "mb64_badge_should_collect",
        "mb64_badge_next_collect_scale",
        "mb64_badge_should_delete",
        "mb64_green_coin_config",
        "mb64_powerup_config",
        "mb64_powerup_bit_for_bparam",
        "mb64_powerup_should_sparkle",
        "mb64_powerup_should_respawn",
    }
)

REQUIRED_PHANTASM_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_phantasm_config",
        "mb64_phantasm_initial_health",
        "mb64_phantasm_initial_loot_coins",
        "mb64_phantasm_should_wander",
        "mb64_phantasm_should_attack",
        "mb64_phantasm_should_throw_fireball",
        "mb64_phantasm_should_end_fireball_attack",
        "mb64_phantasm_should_die_after_hit",
        "mb64_phantasm_should_recover_after_hit",
        "mb64_phantasm_kick_forward_vel",
        "mb64_phantasm_should_prevent_ledge_drop",
    }
)

REQUIRED_REINFORCED_BOX_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_reinforced_box_config",
        "mb64_reinforced_box_hitbox",
        "mb64_reinforced_box_should_clank",
    }
)

REQUIRED_FIRE_SPINNER_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_fire_spinner_config",
        "mb64_fire_spinner_flames_per_arm",
    }
)

REQUIRED_HITBOX_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_bullet_bill_hitbox",
        "mb64_pokey_body_part_hitbox",
        "mb64_reinforced_box_hitbox",
    }
)

REQUIRED_SHOWRUNNER_LIBMB64_SYMBOLS: frozenset[str] = frozenset(
    {
        "MB64_SHOWRUNNER_ACT_WAIT",
        "MB64_SHOWRUNNER_SPIKE_ACT_RUMBLE",
        "MB64_SHOWRUNNER_TENNIS_ACT_ACTIVE",
        "MB64_SHOWRUNNER_FLAME_ACT_EXIST",
        "MB64_SHOWRUNNER_FLAME_ACT_DELETE",
        "mb64_showrunner_config",
        "mb64_showrunner_should_trigger",
        "mb64_showrunner_should_spawn_spike",
        "mb64_showrunner_should_start_tennis_projectile",
        "mb64_showrunner_should_recover_from_stun",
        "mb64_showrunner_should_leave_damaged",
        "mb64_showrunner_should_drop_items",
        "mb64_showrunner_should_shrink",
        "mb64_showrunner_should_delete",
        "mb64_showrunner_should_spawn_ballerina_projectile",
        "mb64_showrunner_should_spawn_phantasm_release_flames",
        "mb64_showrunner_spike_should_lock_to_mario",
        "mb64_showrunner_spike_should_leave_rumble",
        "mb64_showrunner_spike_should_finish_rising",
        "mb64_showrunner_spike_should_retract",
        "mb64_showrunner_spike_should_delete",
        "mb64_showrunner_tennis_should_return_to_parent",
        "mb64_showrunner_tennis_should_reset_parent",
        "mb64_showrunner_tennis_should_stun_parent",
        "mb64_showrunner_tennis_trail_should_delete",
        "mb64_showrunner_thwomp_flame_should_leave_exist",
        "mb64_showrunner_thwomp_flame_should_delete",
        "mb64_showrunner_thwomp_flame_scale",
        "mb64_showrunner_cosmic_projectile_should_delete",
    }
)

REQUIRED_LIBMB64_SYMBOL_GROUPS: tuple[tuple[str, frozenset[str]], ...] = (
    ("wood platform", REQUIRED_WOODPLAT_LIBMB64_CALLS),
    ("looping platform", REQUIRED_LOOPING_PLATFORM_LIBMB64_CALLS),
    ("exclamation box", REQUIRED_EXCLAMATION_BOX_LIBMB64_CALLS),
    ("floor switch", REQUIRED_FLOOR_SWITCH_LIBMB64_CALLS),
    ("conveyor", REQUIRED_CONVEYOR_LIBMB64_CALLS),
    ("noteblock", REQUIRED_NOTEBLOCK_LIBMB64_CALLS),
    ("on/off", REQUIRED_ONOFF_LIBMB64_CALLS),
    ("crablet", REQUIRED_CRABLET_LIBMB64_CALLS),
    ("bro", REQUIRED_BRO_LIBMB64_CALLS),
    ("aux behavior", REQUIRED_AUX_BEHAVIOR_LIBMB64_CALLS),
    ("collectible", REQUIRED_COLLECTIBLE_BEHAVIOR_LIBMB64_CALLS),
    ("phantasm", REQUIRED_PHANTASM_LIBMB64_CALLS),
    ("reinforced box", REQUIRED_REINFORCED_BOX_LIBMB64_CALLS),
    ("fire spinner", REQUIRED_FIRE_SPINNER_LIBMB64_CALLS),
    ("hitbox", REQUIRED_HITBOX_LIBMB64_CALLS),
    ("showrunner", REQUIRED_SHOWRUNNER_LIBMB64_SYMBOLS),
)

REQUIRED_LUA_E2E_COMMAND_DISPATCH: tuple[tuple[str, str, str | None], ...] = (
    ("load command", 'command:match("^load:(.+)$")', None),
    ("selector command", 'command == "selector"', None),
    ("camera spin command", 'command == "camera-spin-once"', None),
    ("traversal nudge command", 'command:match("^traversal%-nudge")', '"mb64_e2e_start_traversal_nudge"'),
    ("death respawn command", 'command:match("^death%-respawn%-probe")', '"mb64_e2e_start_death_respawn_probe"'),
    ("death state reset command", 'command:match("^death%-state%-reset%-probe")', '"mb64_e2e_start_death_state_reset_probe"'),
    ("quicksand death command", 'command:match("^quicksand%-death%-probe")', '"mb64_e2e_start_quicksand_death_probe"'),
    ("material surface command", 'command:match("^material%-surfaces%-probe")', '"mb64_e2e_start_material_surfaces_probe"'),
    ("death plane command", 'command:match("^death%-plane%-probe")', '"mb64_e2e_start_death_plane_probe"'),
    ("death bubble command", 'command:match("^death%-bubble%-probe")', '"mb64_e2e_start_death_bubble_probe"'),
    ("fence ground command", 'command:match("^fence%-ground%-probe")', '"mb64_e2e_start_fence_ground_probe"'),
    ("bottom collision command", 'command:match("^bottom%-collision%-probe")', '"mb64_e2e_start_bottom_collision_probe"'),
    ("water behavior command", 'command:match("^water%-behavior%-probe")', '"mb64_e2e_start_water_behavior_probe"'),
    ("red coin ui command", 'command:match("^red%-coin%-ui%-probe")', '"mb64_e2e_start_red_coin_ui_probe"'),
    ("sign dialog command", 'command:match("^sign%-dialog%-probe")', '"mb64_e2e_start_sign_dialog_probe"'),
    ("red coin star command", 'command:match("^red%-coin%-star%-probe")', '"mb64_e2e_start_red_coin_star_probe"'),
    ("secret star command", 'command:match("^secret%-star%-probe")', '"mb64_e2e_start_secret_star_probe"'),
    ("purple switch hidden box command", 'command:match("^purple%-switch%-hidden%-box%-probe")', '"mb64_e2e_start_purple_switch_hidden_box_probe"'),
    ("exclamation box content command", 'command:match("^exclamation%-box%-content%-probe")', '"mb64_e2e_start_exclamation_box_content_probe"'),
    ("noteblock bounce command", 'command:match("^noteblock%-bounce%-probe")', '"mb64_e2e_start_noteblock_bounce_probe"'),
    ("woodplat water command", 'command:match("^woodplat%-collision%-child%-probe:water")', '"mb64_e2e_start_woodplat_water_probe"'),
    ("woodplat collision child command", 'command:match("^woodplat%-collision%-child%-probe")', '"mb64_e2e_start_woodplat_collision_child_probe"'),
    ("showrunner child command", 'command:match("^showrunner%-child%-probe")', '"mb64_e2e_start_showrunner_child_probe"'),
    ("pole climb command", 'command:match("^pole%-climb%-probe")', '"mb64_e2e_start_pole_climb_probe"'),
    ("flat seam command", 'command:match("^flat%-seam%-probe")', '"mb64_e2e_start_flat_seam_probe"'),
    ("walk off cliff command", 'command:match("^walk%-off%-cliff%-probe")', '"mb64_e2e_start_walk_off_cliff_probe"'),
    ("spire spawn back cliff command", 'command:match("^spire%-spawn%-back%-cliff%-probe")', '"mb64_e2e_start_spire_spawn_back_cliff_probe"'),
    ("cliff audit command", 'command:match("^cliff%-audit")', '"mb64_e2e_start_cliff_audit"'),
    ("seam audit command", 'command:match("^seam%-audit")', '"mb64_e2e_start_seam_audit"'),
    ("spire bridge seam command", 'command:match("^spire%-spawn%-bridge%-seam%-probe")', '"mb64_e2e_start_spire_spawn_bridge_seam_probe"'),
    ("spire bridge seam visual command", 'command:match("^spire%-spawn%-bridge%-seam%-visual")', '"mb64_e2e_start_spire_spawn_bridge_seam_visual"'),
)

MB64_PHYSICS_LIST_SYMBOLS: frozenset[str] = frozenset(
    {
        "physics_object_list_head",
        "physics_object_list_tail",
        "add_obj_to_physics_list",
        "nextPhysicsObj",
        "oHasPhysics",
    }
)


def read_text(path: Path) -> str:
    try:
        return path.read_text()
    except FileNotFoundError:
        raise SystemExit(f"missing source file: {path}") from None


def verify_level_update_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/level_update.c"
    text = read_text(path)
    failures: list[str] = []
    for reason, pattern in FORBIDDEN_LEVEL_UPDATE_PATTERNS:
        if pattern.search(text):
            failures.append(f"{path}: {reason}")
    return failures


def verify_core_e2e_boundary(coop_root: Path) -> list[str]:
    game_dir = coop_root / "src/game"
    failures: list[str] = []
    for path in sorted(game_dir.glob("*.[ch]")):
        if path.name.startswith("mb64_"):
            continue
        text = read_text(path)
        for reason, pattern in FORBIDDEN_CORE_E2E_PATTERNS:
            if pattern.search(text):
                failures.append(f"{path}: {reason}")
    return failures


def verify_mb64_behavior_port_allowlist(coop_root: Path) -> list[str]:
    paths = [
        coop_root / "src/game/mb64_objects.c",
        coop_root / "data/behavior_data.c",
        coop_root / "include/behavior_data.h",
    ]
    found: set[str] = set()
    for path in paths:
        found.update(re.findall(r"\bbhv_mb64_[A-Za-z0-9_]+\b", read_text(path)))

    unexpected = sorted(found - ALLOWED_COOPDX_MB64_BEHAVIOR_CALLBACKS)
    missing = sorted(ALLOWED_COOPDX_MB64_BEHAVIOR_CALLBACKS - found)

    failures: list[str] = []
    if unexpected:
        failures.append(
            "new CoopDx-side MB64 behavior callbacks must not be added without "
            f"an explicit architecture decision: {', '.join(unexpected)}"
        )
    if missing:
        failures.append(
            "MB64 behavior callback allowlist contains stale entries; remove "
            f"or update them: {', '.join(missing)}"
        )
    return failures


def verify_mb64_theme_boundary(coop_root: Path) -> list[str]:
    paths = [
        coop_root / "src/game/mb64_collision.c",
        coop_root / "src/game/mb64_integration.c",
        coop_root / "src/game/mb64_objects.c",
        coop_root / "src/game/mb64_render.c",
    ]
    failures: list[str] = []
    for path in paths:
        text = read_text(path)
        for reason, pattern in FORBIDDEN_COOPDX_THEME_BRANCH_PATTERNS:
            if pattern.search(text):
                failures.append(f"{path}: {reason}")
    return failures


def verify_crablet_adapter_uses_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_CRABLET_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 Crablet adapter must keep portable action, hitbox, and "
            "movement predicates owned by libmb64; missing calls/constants in "
            f"mb64_objects.c: {', '.join(missing_calls)}"
        )
    if re.search(r"\benum\s+Mb64Crablet(?:Action|AttackState)\b", text):
        failures.append(
            "MB64 Crablet action/attack-state ids must come from libmb64, not "
            "CoopDx-local enum declarations."
        )

    return failures


def verify_bro_adapters_use_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    missing_calls = sorted(call for call in REQUIRED_BRO_LIBMB64_CALLS if call not in text)
    if not missing_calls:
        return []
    return [
        "MB64 Fire Bro/Hammer Bro adapters must keep portable hitbox, timing, "
        "and projectile predicates owned by libmb64; missing calls/constants "
        f"in mb64_objects.c: {', '.join(missing_calls)}"
    ]


def verify_aux_behavior_adapters_use_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_AUX_BEHAVIOR_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 Motos, Chicken, Rex, Podoboo, and NPC adapters must keep "
            "portable config/timing/action predicates owned by libmb64; "
            f"missing calls/constants in mb64_objects.c: {', '.join(missing_calls)}"
        )

    forbidden_local_enums = sorted(
        enum_name
        for enum_name in (
            "Mb64Chicken",
            "Mb64Motos",
            "Mb64Podoboo",
            "Mb64Rex",
        )
        if re.search(rf"\benum\s+{enum_name}[A-Za-z0-9_]*\b", text)
    )
    if forbidden_local_enums:
        failures.append(
            "MB64 auxiliary behavior enums/config ids belong in libmb64, not "
            f"CoopDx mb64_objects.c: {', '.join(forbidden_local_enums)}"
        )

    return failures


def verify_collectible_adapters_use_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    missing_calls = sorted(call for call in REQUIRED_COLLECTIBLE_BEHAVIOR_LIBMB64_CALLS if call not in text)
    if not missing_calls:
        return []
    return [
        "MB64 Badge, Green Coin, and Powerup adapters must keep portable "
        "collection, value, sparkle, and respawn predicates owned by libmb64; "
        f"missing calls/constants in mb64_objects.c: {', '.join(missing_calls)}"
    ]


def verify_phantasm_adapter_uses_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_PHANTASM_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 Phantasm adapter must keep portable health, loot, action, "
            "attack, movement, and ledge predicates owned by libmb64; missing "
            f"calls/constants in mb64_objects.c: {', '.join(missing_calls)}"
        )

    if re.search(r"\benum\s+Mb64Phantasm", text):
        failures.append(
            "MB64 Phantasm portable action enums belong in libmb64, not "
            "CoopDx mb64_objects.c"
        )

    return failures


def verify_reinforced_box_adapter_uses_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    missing_calls = sorted(call for call in REQUIRED_REINFORCED_BOX_LIBMB64_CALLS if call not in text)
    if not missing_calls:
        return []
    return [
        "MB64 reinforced-box adapter must keep portable hitbox, clank, "
        "and break config owned by libmb64; missing calls/constants in "
        f"mb64_objects.c: {', '.join(missing_calls)}"
    ]


def verify_fire_spinner_adapter_uses_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    missing_calls = sorted(call for call in REQUIRED_FIRE_SPINNER_LIBMB64_CALLS if call not in text)
    if not missing_calls:
        return []
    return [
        "MB64 Fire Spinner adapter must keep portable flame count, spacing, "
        "scale, and rotation config owned by libmb64; missing calls/constants "
        f"in mb64_objects.c: {', '.join(missing_calls)}"
    ]


def verify_mb64_e2e_command_surface(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_e2e.c"
    text = read_text(path)
    found = set(re.findall(r'\bstrncmp\s*\(\s*command\s*,\s*"([^"]+)"', text))
    found.update(re.findall(r'\bstrcmp\s*\(\s*command\s*,\s*"([^"]+)"', text))
    found.update(re.findall(r'\bmb64_e2e_command_starts_with\s*\(\s*command\s*,\s*"([^"]+)"', text))
    unexpected = sorted(found - ALLOWED_C_MB64_E2E_COMMAND_PREFIXES)
    missing = sorted(ALLOWED_C_MB64_E2E_COMMAND_PREFIXES - found)

    failures: list[str] = []
    if unexpected:
        failures.append(
            "new MB64 E2E commands must not be added to C orchestration by default; "
            "drive them from mb64-loader Lua or expose narrow C query hooks: "
            f"{', '.join(unexpected)}"
        )
    if missing:
        failures.append(
            "MB64 E2E C command allowlist contains stale entries; remove or "
            f"update them: {', '.join(missing)}"
        )
    if "MB64_E2E_COMMAND_FILE" in text:
        failures.append(
            "mb64_e2e.c must not read MB64_E2E_COMMAND_FILE directly; "
            "the mb64-loader Lua mod owns command-file polling and calls "
            "narrow C E2E probe/camera entry points."
        )
    for env_name in ("MB64_E2E_FOCUS_FILE", "MB64_E2E_FOCUS_TARGET", "MB64_E2E_FOCUS_OBJECTS"):
        if env_name in text:
            failures.append(
                "mb64_e2e.c must not poll MB64 focus request env/files directly; "
                "the mb64-loader Lua mod owns focus request polling and calls "
                f"mb64_e2e_request_focus(). Found {env_name}."
            )
    return failures


def verify_mb64_e2e_lua_command_dispatch(coop_root: Path) -> list[str]:
    loader_path = coop_root / "mods/mb64-loader/main.lua"
    smlua_path = coop_root / "src/pc/lua/smlua_functions.c"
    loader = read_text(loader_path)
    smlua = read_text(smlua_path)

    failures: list[str] = []
    for label, lua_fragment, binding_fragment in REQUIRED_LUA_E2E_COMMAND_DISPATCH:
        if lua_fragment not in loader:
            failures.append(f"{loader_path}: missing Lua-owned MB64 E2E dispatch for {label}")
        if binding_fragment is not None and binding_fragment not in smlua:
            failures.append(f"{smlua_path}: missing narrow C Lua hook binding for {label}: {binding_fragment}")

    if "mb64_e2e_apply_command" in loader:
        failures.append(
            f"{loader_path}: E2E commands must dispatch to explicit narrow hooks, "
            "not a generic C mb64_e2e_apply_command bridge."
        )

    return failures


def verify_mb64_e2e_uses_named_object_types(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_e2e.c"
    text = read_text(path)
    raw_type_pattern = re.compile(r"\bfocus->type\s*(?:==|!=)\s*\d+\b")
    matches = [match.group(0) for match in raw_type_pattern.finditer(text)]
    if not matches:
        return []
    return [
        "mb64_e2e.c must compare MB64 focus object types with "
        f"MB64_OBJECT_TYPE_* constants, not raw save-format ids: {', '.join(matches)}"
    ]


def verify_woodplat_engine_gap_inventory(coop_root: Path) -> list[str]:
    mb64_objects_path = coop_root / "src/game/mb64_objects.c"
    object_helpers_path = coop_root / "src/game/object_helpers.c"
    object_constants_path = coop_root / "include/object_constants.h"
    mb64_objects = read_text(mb64_objects_path)
    object_helpers = read_text(object_helpers_path)
    object_constants = read_text(object_constants_path)

    failures: list[str] = []
    missing_calls = sorted(call for call in REQUIRED_WOODPLAT_LIBMB64_CALLS if call not in mb64_objects)
    if missing_calls:
        failures.append(
            "MB64 wooden-platform adapter must keep portable MB64 constants and "
            "predicates owned by libmb64; missing calls in mb64_objects.c: "
            f"{', '.join(missing_calls)}"
        )

    engine_helpers = {
        "add_obj_to_physics_list": "add_obj_to_physics_list(" in object_helpers,
        "cur_obj_update_ceiling": "cur_obj_update_ceiling(" in object_helpers,
    }
    for helper, exists in engine_helpers.items():
        if exists and f"{helper}(" not in mb64_objects:
            failures.append(
                "CoopDx now exposes the MB64 wooden-platform engine helper "
                f"{helper}; wire it into bhv_mb64_woodplat_loop before claiming "
                "wood-platform behavior parity."
            )

    has_simple_wall_flag = "OBJ_FLAG_SIMPLE_WALL_CHECKS" in object_constants
    uses_simple_wall_predicate = "mb64_woodplat_should_use_simple_wall_checks" in mb64_objects
    if has_simple_wall_flag and not uses_simple_wall_predicate:
        failures.append(
            "CoopDx now exposes OBJ_FLAG_SIMPLE_WALL_CHECKS; wire "
            "mb64_woodplat_should_use_simple_wall_checks into "
            "bhv_mb64_woodplat_loop before claiming wood-platform behavior parity."
        )

    physics_symbol_hits: dict[str, list[str]] = {}
    for root in (coop_root / "src", coop_root / "include", coop_root / "data"):
        for path in sorted(root.rglob("*")):
            if path.suffix not in {".c", ".h"}:
                continue
            rel_path = str(path.relative_to(coop_root))
            text = read_text(path)
            for symbol in MB64_PHYSICS_LIST_SYMBOLS:
                if symbol in text:
                    physics_symbol_hits.setdefault(symbol, []).append(rel_path)

    if physics_symbol_hits and "add_obj_to_physics_list(o)" not in mb64_objects:
        hits = "; ".join(
            f"{symbol}: {', '.join(paths)}" for symbol, paths in sorted(physics_symbol_hits.items())
        )
        failures.append(
            "CoopDx has gained MB64 physics-list symbols without wiring "
            "bhv_mb64_woodplat_loop to add_obj_to_physics_list(o). Either keep "
            "the physics-list subsystem out of CoopDx or complete the MB64 "
            f"wood-platform parity port. Hits: {hits}"
        )

    return failures


def verify_looping_platform_libmb64_boundary(coop_root: Path) -> list[str]:
    mb64_objects_path = coop_root / "src/game/mb64_objects.c"
    platform_path = coop_root / "src/game/behaviors/platform_on_track.inc.c"
    mb64_objects = read_text(mb64_objects_path)
    platform = read_text(platform_path)
    combined = f"{mb64_objects}\n{platform}"
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_LOOPING_PLATFORM_LIBMB64_CALLS if call not in combined)
    if missing_calls:
        failures.append(
            "MB64 looping-platform spawn/runtime policy must stay owned by "
            "libmb64; missing calls in mb64_objects.c/platform_on_track.inc.c: "
            f"{', '.join(missing_calls)}"
        )

    required_hooks = {
        "mb64_integration_platform_on_track_collision(",
        "mb64_integration_platform_on_track_activate(",
        "mb64_integration_platform_on_track_speed(",
    }
    missing_hooks = sorted(hook for hook in required_hooks if hook not in platform)
    if missing_hooks:
        failures.append(
            "The stock platform behavior must delegate optional platform policy "
            f"through narrow integration hooks; missing: {', '.join(missing_hooks)}"
        )

    forbidden_core_tokens = sorted(
        token for token in (
            '#include "mb64.h"',
            "mb64_looping_platform_config(",
            "PLATFORM_ON_TRACK_BP_MB64_LOOPING",
            "PLATFORM_ON_TRACK_TYPE_MB64_LOOPING",
            "loopingp_collision",
        ) if token in platform
    )
    if forbidden_core_tokens:
        failures.append(
            "The stock platform behavior contains MB64-owned policy instead of "
            f"a neutral hook: {', '.join(forbidden_core_tokens)}"
        )

    return failures


def verify_exclamation_box_libmb64_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_EXCLAMATION_BOX_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 exclamation-box adapter must keep portable MB64 constants and "
            "predicates owned by libmb64; missing calls in mb64_objects.c: "
            f"{', '.join(missing_calls)}"
        )

    forbidden_defines = sorted(
        name
        for name in (
            "MB64_EXCLAMATION_BOX_SCALE_ANGLE_START",
            "MB64_EXCLAMATION_BOX_SCALE_ANGLE_STEP",
            "MB64_EXCLAMATION_BOX_EXPLODE_FRAME",
            "MB64_EXCLAMATION_BOX_RESPAWN_FRAMES",
        )
        if re.search(rf"^\s*#\s*define\s+{name}\b", text, re.MULTILINE)
    )
    if forbidden_defines:
        failures.append(
            "MB64 exclamation-box behavior constants belong in libmb64, not "
            f"CoopDx mb64_objects.c: {', '.join(forbidden_defines)}"
        )

    return failures


def verify_floor_switch_libmb64_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_FLOOR_SWITCH_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 floor-switch/hidden-box adapter must keep portable MB64 "
            "timing, scale, and radius constants owned by libmb64; missing "
            f"calls in mb64_objects.c: {', '.join(missing_calls)}"
        )

    forbidden_defines = sorted(
        name
        for name in (
            "MB64_PURPLE_SWITCH_SCALE",
            "MB64_PURPLE_SWITCH_PRESSED_SCALE",
        )
        if re.search(rf"^\s*#\s*define\s+{name}\b", text, re.MULTILINE)
    )
    if forbidden_defines:
        failures.append(
            "MB64 floor-switch behavior constants belong in libmb64, not "
            f"CoopDx mb64_objects.c: {', '.join(forbidden_defines)}"
        )

    return failures


def verify_conveyor_libmb64_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_CONVEYOR_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 conveyor adapter must keep portable bparam shape/state and "
            "on/off flip rules owned by libmb64; missing calls in "
            f"mb64_objects.c: {', '.join(missing_calls)}"
        )

    forbidden_patterns = {
        "raw conveyor shape mask": re.compile(r"oBehParams2ndByte\s*&\s*0x3"),
        "raw conveyor state shift": re.compile(r"oBehParams2ndByte\s*>>\s*2"),
        "raw conveyor bparam mask": re.compile(r"bparam\s*&\s*0x0?3"),
        "raw conveyor bparam state": re.compile(r"bparam\s*>>\s*2"),
    }
    found = sorted(name for name, pattern in forbidden_patterns.items() if pattern.search(text))
    if found:
        failures.append(
            "MB64 conveyor bparam decoding belongs in libmb64, not CoopDx "
            f"mb64_objects.c: {', '.join(found)}"
        )

    return failures


def verify_noteblock_libmb64_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_NOTEBLOCK_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 noteblock adapter must keep portable timing, velocity, and "
            "bounce predicates owned by libmb64; missing calls in "
            f"mb64_objects.c: {', '.join(missing_calls)}"
        )

    body_match = re.search(
        r"void\s+bhv_mb64_noteblock_loop\s*\([^)]*\)\s*\{(?P<body>.*?)\n\}",
        text,
        re.DOTALL,
    )
    body = body_match.group("body") if body_match else text
    forbidden_literals = sorted(
        literal
        for literal in ("5000", "0.95f", "50.0f", "95.0f", "0x100")
        if re.search(rf"\b{re.escape(literal)}\b", body)
    )
    if forbidden_literals:
        failures.append(
            "MB64 noteblock behavior constants belong in libmb64, not "
            f"CoopDx mb64_objects.c: {', '.join(forbidden_literals)}"
        )

    return failures


def verify_onoff_libmb64_boundary(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing_calls = sorted(call for call in REQUIRED_ONOFF_LIBMB64_CALLS if call not in text)
    if missing_calls:
        failures.append(
            "MB64 on/off button/block adapter must keep portable scale and "
            "state predicates owned by libmb64; missing calls in "
            f"mb64_objects.c: {', '.join(missing_calls)}"
        )

    return failures


def verify_showrunner_adapter_uses_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing = sorted(symbol for symbol in REQUIRED_SHOWRUNNER_LIBMB64_SYMBOLS if symbol not in text)
    if missing:
        failures.append(
            "MB64 Showrunner adapters must keep portable action ids, flame "
            "timing, and predicates owned by libmb64; missing symbols in "
            f"mb64_objects.c: {', '.join(missing)}"
        )

    if re.search(r"\benum\s+Mb64Showrunner", text):
        failures.append(
            "MB64 Showrunner portable action enums belong in libmb64, not "
            "CoopDx mb64_objects.c"
        )

    return failures


def verify_static_hitbox_payloads_use_libmb64(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_objects.c"
    text = read_text(path)
    failures: list[str] = []

    missing = sorted(call for call in REQUIRED_HITBOX_LIBMB64_CALLS if call not in text)
    if missing:
        failures.append(
            "MB64 Bullet Bill, Pokey body part, and reinforced-box hitbox "
            "payloads must come from libmb64; missing calls in mb64_objects.c: "
            f"{', '.join(missing)}"
        )

    for symbol in ("sMb64BulletBillHitbox", "sMb64PokeyBodyPartHitbox", "sMb64RfboxHitbox"):
        match = re.search(
            rf"static\s+struct\s+ObjectHitbox\s+{symbol}\s*=\s*\{{(?P<body>.*?)\n\}};",
            text,
            re.DOTALL,
        )
        if match is None:
            continue
        body = re.sub(r"/\*.*?\*/", "", match.group("body"), flags=re.DOTALL)
        body = re.sub(r"\.[A-Za-z0-9_]+\s*=\s*", "", body)
        numeric_literals = re.findall(r"(?<![A-Za-z0-9_])(?:[1-9][0-9]*|0x[0-9A-Fa-f]+)(?![A-Za-z0-9_])", body)
        if numeric_literals:
            failures.append(
                f"{symbol}: numeric hitbox payloads belong in libmb64, not "
                f"CoopDx static initializer: {', '.join(sorted(set(numeric_literals)))}"
            )

    return failures


def verify_required_libmb64_symbols_are_exported(coop_root: Path) -> list[str]:
    libmb64_header = coop_root.resolve().parent / "Mario-Builder-64" / "libmb64" / "mb64.h"
    if not libmb64_header.exists():
        return [f"{libmb64_header}: missing libmb64 header for MB64 behavior ownership proof"]

    header = read_text(libmb64_header)
    failures: list[str] = []
    for group, symbols in REQUIRED_LIBMB64_SYMBOL_GROUPS:
        missing = sorted(symbol for symbol in symbols if symbol not in header)
        if missing:
            failures.append(
                "MB64 behavior architecture verifier requires libmb64-owned "
                f"{group} symbols that are not exported by libmb64/mb64.h: "
                f"{', '.join(missing)}"
            )
    return failures


def verify_mb64_host_load_boundary(coop_root: Path) -> list[str]:
    smlua_path = coop_root / "src/pc/lua/smlua_functions.c"
    loader_path = coop_root / "mods/mb64-loader/main.lua"
    smlua = read_text(smlua_path)
    loader = read_text(loader_path)

    failures: list[str] = []
    required_smlua_fragments = {
        "host/client load guard": "smlua_mb64_client_load_allowed",
        "server-or-host-sync predicate": "network_is_server() || hostSynced",
        "direct load uses hostSynced=false": "return smlua_mb64_load_file_common(L, false);",
        "host-synced load uses hostSynced=true": "return smlua_mb64_load_file_common(L, true);",
        "direct request uses hostSynced=false": "return smlua_mb64_request_load_file_common(L, false);",
        "host-synced request uses hostSynced=true": "return smlua_mb64_request_load_file_common(L, true);",
        "direct load binding": '"mb64_load_file", smlua_func_mb64_load_file',
        "direct request binding": '"mb64_request_load_file", smlua_func_mb64_request_load_file',
        "host-synced load binding": '"mb64_load_host_synced_file", smlua_func_mb64_load_host_synced_file',
        "host-synced request binding": '"mb64_request_host_synced_load_file", smlua_func_mb64_request_host_synced_load_file',
    }
    for label, fragment in required_smlua_fragments.items():
        if fragment not in smlua:
            failures.append(f"{smlua_path}: missing MB64 host-load boundary proof: {label}")

    if re.search(r"static\s+int\s+smlua_func_mb64_(?:load|request_load)_file\s*\([^)]*\)\s*\{[^}]*mb64_integration_", smlua, re.S):
        failures.append(
            f"{smlua_path}: direct MB64 Lua load APIs must go through the shared host/client guard"
        )

    required_loader_fragments = {
        "Lua direct load host gate": "if not hostSynced and not is_host_authority() then",
        "host publishes selected path": "publish_host_level(gCurrentPath)",
        "client applies host sync through queued load": "local requestFn = mb64_request_host_synced_load_file or mb64_request_load_file",
        "E2E command loads through queued load": "mb64_request_load_file(gCurrentPath)",
        "host sync version callback": 'hook_on_sync_table_change(gGlobalSyncTable, "mb64ActiveLevelVersion"',
    }
    for label, fragment in required_loader_fragments.items():
        if fragment not in loader:
            failures.append(f"{loader_path}: missing MB64 host-load boundary proof: {label}")

    if re.search(r"if\s+gShouldAutoLoad\s+then\s*\n\s*do_load\(\"host\"\)", loader):
        failures.append(f"{loader_path}: MB64 autoload must be host-gated, not run on clients")

    return failures


def verify_mb64_e2e_lua_focus_boundary(coop_root: Path) -> list[str]:
    smlua_path = coop_root / "src/pc/lua/smlua_functions.c"
    loader_path = coop_root / "mods/mb64-loader/main.lua"
    smlua = read_text(smlua_path)
    loader = read_text(loader_path)

    failures: list[str] = []
    required_smlua_fragments = {
        "narrow focus file read hook": "smlua_func_mb64_e2e_read_focus_file",
        "focus file read binding": '"mb64_e2e_read_focus_file", smlua_func_mb64_e2e_read_focus_file',
        "narrow focus request hook": "smlua_func_mb64_e2e_request_focus",
        "focus request binding": '"mb64_e2e_request_focus", smlua_func_mb64_e2e_request_focus',
        "narrow focus clear hook": "smlua_func_mb64_e2e_clear_focus",
        "focus clear binding": '"mb64_e2e_clear_focus", smlua_func_mb64_e2e_clear_focus',
        "narrow gameplay release hook": "smlua_func_mb64_e2e_release_focus_to_gameplay",
        "gameplay release binding": '"mb64_e2e_release_focus_to_gameplay", smlua_func_mb64_e2e_release_focus_to_gameplay',
    }
    for label, fragment in required_smlua_fragments.items():
        if fragment not in smlua:
            failures.append(f"{smlua_path}: missing MB64 E2E Lua focus boundary proof: {label}")

    forbidden_smlua_fragments = {
        "obsolete focus source reader": "smlua_func_mb64_e2e_read_focus_request",
        "obsolete focus reader binding": '"mb64_e2e_read_focus_request"',
        "obsolete C camera spin command hook": "smlua_func_mb64_e2e_start_camera_spin_once",
        "obsolete C camera spin binding": '"mb64_e2e_start_camera_spin_once"',
    }
    for label, fragment in forbidden_smlua_fragments.items():
        if fragment in smlua:
            failures.append(f"{smlua_path}: {label} must stay in mb64-loader Lua, not SMLua C")

    required_loader_fragments = {
        "Lua records focus file env": 'mb64_get_env("MB64_E2E_FOCUS_FILE")',
        "Lua records focus target env": 'mb64_get_env("MB64_E2E_FOCUS_TARGET")',
        "Lua passes focus path to narrow reader": "mb64_e2e_read_focus_file(gE2eFocusFile)",
        "Lua polls focus request": "read_e2e_focus_request()",
        "Lua owns idle focus release": 'target == "e2e-idle"',
        "Lua owns gameplay focus release": 'target == "gameplay"',
        "Lua calls narrow focus clear": "mb64_e2e_clear_focus()",
        "Lua calls narrow gameplay release": "mb64_e2e_release_focus_to_gameplay()",
        "Lua forwards narrow focus request": "mb64_e2e_request_focus(target, serial)",
        "Lua dedupes focus requests": "gLastE2eFocusSerial",
        "Lua owns camera spin primitive": "update_lua_camera_spin()",
    }
    for label, fragment in required_loader_fragments.items():
        if fragment not in loader:
            failures.append(f"{loader_path}: missing MB64 E2E Lua focus boundary proof: {label}")

    mb64_e2e = read_text(coop_root / "src/game/mb64_e2e.c")
    forbidden_c_focus_release = {
        "C focus resolver must not own e2e-idle command dispatch": re.compile(
            r"strcmp\s*\(\s*target\s*,\s*\"e2e-idle\"\s*\)"
        ),
        "C focus resolver must not own gameplay command dispatch": re.compile(
            r"strcmp\s*\(\s*target\s*,\s*\"gameplay\"\s*\)"
        ),
    }
    for label, pattern in forbidden_c_focus_release.items():
        if pattern.search(mb64_e2e):
            failures.append(f"{coop_root / 'src/game/mb64_e2e.c'}: {label}; route through mb64-loader Lua release hooks")

    return failures


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--coop-root", required=True, type=Path)
    args = parser.parse_args()

    failures = verify_level_update_boundary(args.coop_root)
    failures.extend(verify_core_e2e_boundary(args.coop_root))
    failures.extend(verify_mb64_behavior_port_allowlist(args.coop_root))
    failures.extend(verify_mb64_theme_boundary(args.coop_root))
    failures.extend(verify_mb64_e2e_command_surface(args.coop_root))
    failures.extend(verify_mb64_e2e_lua_command_dispatch(args.coop_root))
    failures.extend(verify_mb64_e2e_uses_named_object_types(args.coop_root))
    failures.extend(verify_woodplat_engine_gap_inventory(args.coop_root))
    failures.extend(verify_looping_platform_libmb64_boundary(args.coop_root))
    failures.extend(verify_exclamation_box_libmb64_boundary(args.coop_root))
    failures.extend(verify_floor_switch_libmb64_boundary(args.coop_root))
    failures.extend(verify_conveyor_libmb64_boundary(args.coop_root))
    failures.extend(verify_noteblock_libmb64_boundary(args.coop_root))
    failures.extend(verify_onoff_libmb64_boundary(args.coop_root))
    failures.extend(verify_crablet_adapter_uses_libmb64(args.coop_root))
    failures.extend(verify_bro_adapters_use_libmb64(args.coop_root))
    failures.extend(verify_aux_behavior_adapters_use_libmb64(args.coop_root))
    failures.extend(verify_collectible_adapters_use_libmb64(args.coop_root))
    failures.extend(verify_phantasm_adapter_uses_libmb64(args.coop_root))
    failures.extend(verify_reinforced_box_adapter_uses_libmb64(args.coop_root))
    failures.extend(verify_fire_spinner_adapter_uses_libmb64(args.coop_root))
    failures.extend(verify_showrunner_adapter_uses_libmb64(args.coop_root))
    failures.extend(verify_static_hitbox_payloads_use_libmb64(args.coop_root))
    failures.extend(verify_required_libmb64_symbols_are_exported(args.coop_root))
    failures.extend(verify_mb64_host_load_boundary(args.coop_root))
    failures.extend(verify_mb64_e2e_lua_focus_boundary(args.coop_root))
    if failures:
        print("MB64 architecture check failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    print("MB64 architecture check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
