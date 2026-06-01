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


ASSET_RULES: tuple[AssetRule, ...] = (
    AssetRule("actors/Hammerbro/anim_header.h"),
    AssetRule("actors/Hammerbro/anims/anim_ArmatureAction.inc.c"),
    AssetRule("actors/Hammerbro/anims/anim_ArmatureAction_001.inc.c"),
    AssetRule("actors/Hammerbro/anims/anim_Throw.inc.c"),
    AssetRule("actors/Hammerbro/anims/anim_jumpanim.inc.c"),
    AssetRule("actors/Hammerbro/anims/data.inc.c"),
    AssetRule("actors/Hammerbro/anims/table.inc.c"),
    AssetRule("actors/Hammerbro/geo.inc.c"),
    AssetRule("actors/Hammerbro/geo_header.h"),
    AssetRule("actors/Hammerbro/model.inc.c"),
    AssetRule("actors/billmask/geo.inc.c"),
    AssetRule("actors/billmask/geo_header.h"),
    AssetRule("actors/billmask/model.inc.c"),
    AssetRule("actors/blaster/collision.inc.c"),
    AssetRule("actors/blaster/collision_header.h"),
    AssetRule("actors/blaster/geo.inc.c"),
    AssetRule("actors/blaster/geo_header.h", "const-gfx-header"),
    AssetRule("actors/blaster/model.inc.c"),
    AssetRule("actors/maker/header.h", "maker-minecraft-header"),
    AssetRule("actors/maker/minecrafttex.inc.c"),
    AssetRule("actors/maker/model.inc.c", "maker-minecraft-include"),
    AssetRule("actors/onoffblock/collision.inc.c"),
    AssetRule("actors/onoffblock/collision_header.h"),
    AssetRule("actors/onoffblock1/geo.inc.c"),
    AssetRule("actors/onoffblock1/geo_header.h", "const-gfx-header"),
    AssetRule("actors/onoffblock1/model.inc.c"),
    AssetRule("actors/onoffblock2/geo.inc.c"),
    AssetRule("actors/onoffblock2/geo_header.h", "const-gfx-header"),
    AssetRule("actors/onoffblock2/model.inc.c"),
    AssetRule("actors/onoffbutton/collision.inc.c"),
    AssetRule("actors/onoffbutton/collision_header.h"),
    AssetRule("actors/onoffbutton/geo.inc.c"),
    AssetRule("actors/onoffbutton/geo_header.h"),
    AssetRule("actors/onoffbutton/model.inc.c", "strip-trailing-blank-lines"),
    AssetRule("actors/onoffswitch/geo.inc.c"),
    AssetRule("actors/onoffswitch/geo_header.h", "const-gfx-header"),
    AssetRule("actors/onoffswitch/model.inc.c", "strip-trailing-blank-lines"),
)


def read_text(path: Path) -> str:
    try:
        return path.read_text()
    except FileNotFoundError:
        raise SystemExit(f"missing asset file: {path}") from None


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
    raise SystemExit(f"unknown asset parity mode: {mode}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mb64-root", required=True, type=Path)
    parser.add_argument("--coop-root", required=True, type=Path)
    args = parser.parse_args()

    failures = 0
    for rule in ASSET_RULES:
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
    print(f"verified {len(ASSET_RULES)} MB64 actor asset bindings")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
