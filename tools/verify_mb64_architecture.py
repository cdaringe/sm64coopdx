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


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--coop-root", required=True, type=Path)
    args = parser.parse_args()

    failures = verify_level_update_boundary(args.coop_root)
    failures.extend(verify_core_e2e_boundary(args.coop_root))
    if failures:
        print("MB64 architecture check failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    print("MB64 architecture check passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
