#!/usr/bin/env python3
"""Verify staged MB64 actor assets against the Mario-Builder-64 submodule.

MB64 actor geometry, model display lists, collisions, and animation value
tables are target-side N64/GBI C assets. They are not link-compatible with the
host libmb64.a parser archive, so CoopDx stages the target sources it needs and
binds them into its actor groups. This check keeps Mario-Builder-64 as the
source of truth: files must match byte-for-byte unless the CoopDx adaptation is
named here and normalized below.
"""

from __future__ import annotations

import argparse
import difflib
import re
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class AssetRule:
    path: str
    mode: str = "verbatim"


MB64_BINDING_FILES: tuple[str, ...] = (
    "actors/group2.c",
    "actors/group2_geo.c",
    "actors/group2.h",
    "actors/mb64_maker.c",
)

MB64_ACTOR_ROOTS: tuple[str, ...] = (
    "actors/Rex",
    "actors/badge",
    "actors/Hammerbro",
    "actors/billmask",
    "actors/blaster",
    "actors/chicken",
    "actors/cobie2",
    "actors/crab",
    "actors/crowbar",
    "actors/hammer",
    "actors/maker",
    "actors/moleman3",
    "actors/motos",
    "actors/onoffblock",
    "actors/onoffblock1",
    "actors/onoffblock2",
    "actors/onoffbutton",
    "actors/onoffswitch",
    "actors/showrunner",
    "actors/srball_1",
    "actors/srball_2",
    "actors/srspike",
)

ADAPTATION_MODES: dict[str, str] = {
    "actors/chicken/anims/anim_ArmatureAction.inc.c": "coopdx-animation-abi",
    "actors/blaster/geo_header.h": "const-gfx-header",
    "actors/maker/header.h": "maker-minecraft-header",
    "actors/maker/model.inc.c": "maker-minecraft-include",
    "actors/onoffblock1/geo_header.h": "const-gfx-header",
    "actors/onoffblock2/geo_header.h": "const-gfx-header",
    "actors/onoffbutton/model.inc.c": "strip-trailing-blank-lines",
    "actors/onoffswitch/geo_header.h": "const-gfx-header",
    "actors/onoffswitch/model.inc.c": "strip-trailing-blank-lines",
}

ACTOR_ASSET_SUFFIXES = (
    ".c",
    ".h",
)


def read_text(path: Path) -> str:
    try:
        return path.read_text()
    except FileNotFoundError:
        raise SystemExit(f"missing asset file: {path}") from None


def parse_bound_actor_dirs(coop_root: Path) -> set[str]:
    dirs: set[str] = set()
    include_re = re.compile(r'^\s*#include\s+"([^"]+)"')
    for binding in MB64_BINDING_FILES:
        path = coop_root / binding
        text = read_text(path)
        for line in text.splitlines():
            match = include_re.match(line)
            if match is None:
                continue
            include = match.group(1)
            if include.startswith("actors/"):
                parts = include.split("/")
                if len(parts) >= 3:
                    dirs.add("/".join(parts[:2]))
                continue
            parts = include.split("/")
            if len(parts) >= 2:
                dirs.add(f"actors/{parts[0]}")
    return dirs


def discover_asset_rules(mb64_root: Path, coop_root: Path) -> list[AssetRule]:
    rules: list[AssetRule] = []
    bound_dirs = parse_bound_actor_dirs(coop_root)
    for actor_dir in MB64_ACTOR_ROOTS:
        if actor_dir not in bound_dirs:
            raise SystemExit(f"configured MB64 actor root is not bound by CoopDx actor sources: {actor_dir}")
        coop_dir = coop_root / actor_dir
        mb64_dir = mb64_root / actor_dir
        if not mb64_dir.is_dir():
            raise SystemExit(f"bound MB64 actor dir is missing in Mario-Builder-64: {actor_dir}")
        for coop_file in sorted(p for p in coop_dir.rglob("*") if p.is_file()):
            if coop_file.suffix not in ACTOR_ASSET_SUFFIXES:
                continue
            rel = coop_file.relative_to(coop_root).as_posix()
            if (mb64_root / rel).is_file():
                rules.append(AssetRule(rel, ADAPTATION_MODES.get(rel, "verbatim")))
    return rules


def normalize_const_gfx_header(text: str) -> str:
    return re.sub(r"extern const Gfx ", "extern Gfx ", text)


def normalize_maker_minecraft_header(text: str) -> str:
    lines = text.splitlines()
    extra = {
        "extern Gfx mat_maker_MakerMCWater[];",
        "extern Gfx mat_maker_MakerMCLava[];",
        "extern Gfx mat_maker_MakerMCFlowingLava[];",
    }
    return "\n".join(line for line in lines if line not in extra) + "\n"


def normalize_maker_minecraft_include(text: str) -> str:
    return text.replace('\n#include "actors/maker/minecrafttex.inc.c"\n', "\n")


def normalize_coopdx_animation_abi(text: str) -> str:
    text = re.sub(r"\bstatic const s16 ([A-Za-z0-9_]+_values\[\])", r"static const u16 \1", text)
    text = re.sub(
        r"\bstatic const struct Animation ([A-Za-z0-9_]+) = \{",
        r"static const struct Animation \1[] = {",
        text,
    )
    return text


def normalize(text: str, mode: str) -> str:
    if mode == "verbatim":
        return text
    if mode == "const-gfx-header":
        return normalize_const_gfx_header(text)
    if mode == "maker-minecraft-header":
        return normalize_maker_minecraft_header(text)
    if mode == "maker-minecraft-include":
        return normalize_maker_minecraft_include(text)
    if mode == "strip-trailing-blank-lines":
        return text.rstrip() + "\n"
    if mode == "coopdx-animation-abi":
        return normalize_coopdx_animation_abi(text)
    raise SystemExit(f"unknown asset parity mode: {mode}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mb64-root", required=True, type=Path)
    parser.add_argument("--coop-root", required=True, type=Path)
    parser.add_argument(
        "--print-deps",
        action="store_true",
        help="print generated verifier dependencies for Makefile use",
    )
    args = parser.parse_args()

    rules = discover_asset_rules(args.mb64_root, args.coop_root)
    if args.print_deps:
        deps = [args.coop_root / path for path in MB64_BINDING_FILES]
        for rule in rules:
            deps.append(args.mb64_root / rule.path)
            deps.append(args.coop_root / rule.path)
        print(" ".join(str(path) for path in deps))
        return 0

    failures = 0
    for rule in rules:
        mb64_path = args.mb64_root / rule.path
        coop_path = args.coop_root / rule.path
        mb64_text = normalize(read_text(mb64_path), rule.mode)
        coop_text = normalize(read_text(coop_path), rule.mode)
        if mb64_text == coop_text:
            continue
        failures += 1
        print(f"MB64 actor asset drift: {rule.path} ({rule.mode})", file=sys.stderr)
        diff = difflib.unified_diff(
            mb64_text.splitlines(),
            coop_text.splitlines(),
            fromfile=f"MB64/{rule.path}",
            tofile=f"CoopDx/{rule.path}",
            lineterm="",
        )
        for line in list(diff)[:80]:
            print(line, file=sys.stderr)

    if failures:
        print(f"{failures} MB64 actor asset file(s) diverged", file=sys.stderr)
        return 1
    print(f"verified {len(rules)} generated MB64 actor asset bindings")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
