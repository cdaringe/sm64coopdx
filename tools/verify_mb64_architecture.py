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
        "bhv_mb64_breakable_box_rf_init",
        "bhv_mb64_breakable_box_rf_loop",
        "bhv_mb64_bullet_bill_init",
        "bhv_mb64_bullet_bill_loop",
        "bhv_mb64_badge_loop",
        "bhv_mb64_chicken_init",
        "bhv_mb64_rex_init",
        "bhv_mb64_moleman_init",
        "bhv_mb64_cobie_init",
        "bhv_mb64_cobie_loop",
        "bhv_mb64_conveyor_init",
        "bhv_mb64_exclamation_box_init",
        "bhv_mb64_exclamation_box_loop",
        "bhv_mb64_floor_switch_hidden_objects_loop",
        "bhv_mb64_hidden_object_loop",
        "bhv_mb64_noteblock_init",
        "bhv_mb64_noteblock_loop",
        "bhv_mb64_onoff_block_init",
        "bhv_mb64_onoff_block_loop",
        "bhv_mb64_onoff_button_loop",
        "bhv_mb64_podoboo_loop",
        "bhv_mb64_pokey_body_part_update",
        "bhv_mb64_pokey_update",
        "bhv_mb64_timed_block_init",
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

ALLOWED_C_MB64_E2E_COMMAND_PREFIXES: frozenset[str] = frozenset(
    {
        # Existing C-owned proof commands. Do not add to this set by default:
        # move new orchestration into mods/mb64-loader/main.lua or expose a
        # narrow C query hook for Lua to drive.
        "bottom-collision-probe",
        "camera-spin-once",
        "cliff-audit",
        "death-bubble-probe",
        "death-plane-probe",
        "death-respawn-probe",
        "death-state-reset-probe",
        "exclamation-box-content-probe",
        "fence-ground-probe",
        "flat-seam-probe",
        "material-surfaces-probe",
        "noteblock-bounce-probe",
        "pole-climb-probe",
        "purple-switch-hidden-box-probe",
        "quicksand-death-probe",
        "red-coin-star-probe",
        "seam-audit",
        "traversal-nudge",
        "walk-off-cliff-probe",
        "water-behavior-probe",
        "woodplat-collision-child-probe",
    }
)

REQUIRED_WOODPLAT_LIBMB64_CALLS: frozenset[str] = frozenset(
    {
        "mb64_woodplat_config",
        "mb64_woodplat_stack_height",
        "mb64_woodplat_should_stack",
        "mb64_woodplat_water_velocity",
        "mb64_woodplat_should_die_on_death_barrier",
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


def verify_mb64_e2e_command_surface(coop_root: Path) -> list[str]:
    path = coop_root / "src/game/mb64_e2e.c"
    text = read_text(path)
    found = set(re.findall(r'\bstrncmp\s*\(\s*command\s*,\s*"([^"]+)"', text))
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
            "the mb64-loader Lua mod owns command-file polling and forwards "
            "decoded commands through mb64_e2e_apply_command()."
        )
    return failures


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
    failures.extend(verify_woodplat_engine_gap_inventory(args.coop_root))
    if failures:
        print("MB64 architecture check failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    print("MB64 architecture check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
