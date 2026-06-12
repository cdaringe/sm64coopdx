#!/usr/bin/env python3
"""Fail the build when the MB64 object adapter silently diverges from MB64.

This intentionally runs from Makefile before src/game/mb64_objects.c compiles.
Supported MB64 objects must use the behavior/model/scale/billboard semantics
declared by Mario-Builder-64's src/mb64/data.c, unless the divergence is named
here with a reason. Unsupported objects are allowed only when explicitly marked
MB64_UNSUPPORTED_OBJECT in the adapter.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path


MB64_BILLBOARD_FLAG = "OBJ_TYPE_BILLBOARD"
COOP_BILLBOARD_FLAG = "MB64_OBJ_BILLBOARD"


@dataclass(frozen=True)
class Mb64ObjectSpec:
    type_name: str
    behavior: str | None
    model: str | None
    y_offset: str | None
    scale: str | None
    billboard: bool


@dataclass(frozen=True)
class CoopAdapterSpec:
    type_name: str
    support: str
    macro: str
    behavior: str | None
    model: str | None
    y_offset: str | None
    scale: str | None
    billboard: bool


@dataclass(frozen=True)
class ExceptionSpec:
    fields: frozenset[str]
    reason: str


@dataclass(frozen=True)
class ExceptionReportRow:
    type_name: str
    field: str
    expected: str
    actual: str
    category: str
    reason: str


# Keep every known divergence explicit. This is technical debt, not permission
# for new fallbacks: unsupported objects must stay unsupported until an MB64
# behavior/model path exists, and supported mismatches must be listed here.
PARITY_EXCEPTIONS: dict[str, ExceptionSpec] = {
    "OBJECT_TYPE_BIG_BULLY": ExceptionSpec(frozenset({"model", "scale"}), "uses coopdx boss bully model without MB64 scale semantics"),
    "OBJECT_TYPE_BIG_GOOMBA": ExceptionSpec(frozenset({"behavior"}), "coopdx lacks MB64 bhvBigGoomba symbol; scale preserves large variant"),
    "OBJECT_TYPE_TINY_GOOMBA": ExceptionSpec(frozenset({"behavior"}), "coopdx lacks MB64 bhvTinyGoomba symbol; scale preserves tiny variant"),
    "OBJECT_TYPE_PIRANHA_PLANT": ExceptionSpec(frozenset({"model"}), "uses closest loaded plant model until MB64 maker plant model is exported"),
    "OBJECT_TYPE_BIG_PIRANHA_PLANT": ExceptionSpec(frozenset({"model"}), "uses closest loaded plant model until MB64 maker plant model is exported"),
    "OBJECT_TYPE_TINY_PIRANHA_PLANT": ExceptionSpec(frozenset({"model"}), "uses closest loaded plant model until MB64 maker plant model is exported"),
    "OBJECT_TYPE_KOOPA": ExceptionSpec(frozenset({"behavior"}), "coopdx lacks MB64 bhvScaredKoopa semantics"),
    "OBJECT_TYPE_GREEN_COIN": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter animates MB64 green coin texture frames; bhvMb64GreenCoin uses libmb64-owned coin value/hitbox constants with CoopDx coin collection"),
    "OBJECT_TYPE_BIG_CHILL_BULLY": ExceptionSpec(frozenset({"model", "scale"}), "chill bully boss model not exported through MB64 model path yet"),
    "OBJECT_TYPE_CHILL_BULLY": ExceptionSpec(frozenset({"model"}), "chill bully model not exported through MB64 model path yet"),
    "OBJECT_TYPE_BIG_BOO": ExceptionSpec(frozenset({"behavior", "model"}), "MB64 balcony big boo behavior/model not exported through MB64 path yet"),
    "OBJECT_TYPE_BOO": ExceptionSpec(frozenset({"model"}), "maker Boo model not exported through MB64 model path yet"),
    "OBJECT_TYPE_BULLET_BILL": ExceptionSpec(frozenset({"behavior", "model"}), "CoopDx owns engine calls while libmb64 owns Bullet Bill portable action states, timing, and movement predicates"),
    "OBJECT_TYPE_BOWLING_BALL": ExceptionSpec(frozenset({"behavior"}), "MB64 bowling-ball spawner behavior not exported through MB64 path yet"),
    "OBJECT_TYPE_BOWSER": ExceptionSpec(frozenset({"model"}), "maker Bowser model not exported through MB64 model path yet"),
    "OBJECT_TYPE_BOWSER_BOMB": ExceptionSpec(frozenset({"model"}), "maker Bowser bomb model not exported through MB64 model path yet"),
    "OBJECT_TYPE_DIAMOND": ExceptionSpec(frozenset({"model"}), "maker water diamond model not exported through MB64 model path yet"),
    "OBJECT_TYPE_FLAMETHROWER": ExceptionSpec(frozenset({"model"}), "maker flamethrower model not exported through MB64 model path yet"),
    "OBJECT_TYPE_GRINDEL": ExceptionSpec(frozenset({"model"}), "maker Grindel model not exported through MB64 model path yet"),
    "OBJECT_TYPE_HEAVE_HO": ExceptionSpec(frozenset({"model"}), "maker Heave-Ho model not exported through MB64 model path yet"),
    "OBJECT_TYPE_LAKITU": ExceptionSpec(frozenset({"model"}), "maker Lakitu model not exported through MB64 model path yet"),
    "OBJECT_TYPE_MR_BLIZZARD": ExceptionSpec(frozenset({"model"}), "maker Mr. Blizzard model not exported through MB64 model path yet"),
    "OBJECT_TYPE_MR_I": ExceptionSpec(frozenset({"model"}), "maker Mr. I model not exported through MB64 model path yet"),
    "OBJECT_TYPE_TREE": ExceptionSpec(frozenset({"model"}), "adapter selects tree model by bparam variant"),
    "OBJECT_TYPE_EXCL_BOX": ExceptionSpec(frozenset({"behavior", "model"}), "wrapper delegates to bhvExclamationBox and reapplies MB64 maker scale/native display binding after coopdx resets scale"),
    "OBJECT_TYPE_WARP_PIPE": ExceptionSpec(frozenset({"model"}), "maker pipe model not exported through MB64 model path yet"),
    "OBJECT_TYPE_KING_BOBOMB": ExceptionSpec(frozenset({"model"}), "maker King Bob-omb model not exported through MB64 model path yet"),
    "OBJECT_TYPE_KING_WHOMP": ExceptionSpec(frozenset({"model"}), "maker Whomp King model not exported through MB64 model path yet"),
    "OBJECT_TYPE_PLATFORM_LOOPING": ExceptionSpec(frozenset({"behavior", "model"}), "uses native geo wrapper and coop path behavior until MB64 looping platform behavior is exported"),
    "OBJECT_TYPE_FLY_GUY": ExceptionSpec(frozenset({"model"}), "uses level-script model token until MB64 maker model export is unified"),
    "OBJECT_TYPE_FIRE_SPINNER": ExceptionSpec(frozenset({"model"}), "behavior owns fire-bar visuals; MB64 data uses MODEL_NONE"),
    "OBJECT_TYPE_POKEY": ExceptionSpec(frozenset({"behavior", "model"}), "libmb64 helper-backed MB64 Pokey adapter; CoopDx owns only engine calls"),
    "OBJECT_TYPE_SCUTTLEBUG": ExceptionSpec(frozenset({"model"}), "maker Scuttlebug model not exported through MB64 model path yet"),
    "OBJECT_TYPE_SKEETER": ExceptionSpec(frozenset({"model"}), "maker Skeeter model not exported through MB64 model path yet"),
    "OBJECT_TYPE_SNUFIT": ExceptionSpec(frozenset({"model"}), "maker Snufit model not exported through MB64 model path yet"),
    "OBJECT_TYPE_SPINDRIFT": ExceptionSpec(frozenset({"model"}), "maker Spindrift model not exported through MB64 model path yet"),
    "OBJECT_TYPE_THWOMP": ExceptionSpec(frozenset({"model"}), "maker Thwomp model not exported through MB64 model path yet"),
    "OBJECT_TYPE_BBOX_CRAZY": ExceptionSpec(frozenset({"model"}), "uses small box model with MB64 scale until maker model export is unified"),
    "OBJECT_TYPE_PURPLE_SWITCH": ExceptionSpec(frozenset({"behavior"}), "MB64 wrapper preserves MB64 purple-switch scale/state while converting MB64's 256-unit object world to CoopDx's 150-unit MB64 level world"),
    "OBJECT_TYPE_TIMED_BOX": ExceptionSpec(frozenset({"behavior"}), "MB64 hidden-box wrapper preserves bhvHiddenObject semantics while linking to the MB64 purple-switch wrapper instead of vanilla bhvFloorSwitchHiddenObjects"),
    "OBJECT_TYPE_BUTTON": ExceptionSpec(frozenset({"behavior", "model"}), "uses native geo/behavior wrapper for MB64 on/off switch mesh/state"),
    "OBJECT_TYPE_ON_OFF_BLOCK": ExceptionSpec(frozenset({"behavior", "model"}), "temporary wrapper for MB64 on/off block state and maker textures"),
    "OBJECT_TYPE_WOODPLAT": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter attaches exact MB64 wood/fat platform meshes and static collision until bhvWoodPlat physics can be shared"),
    "OBJECT_TYPE_NOTEBLOCK": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter attaches exact MB64 noteblock mesh/collision until bhvNoteblock bounce semantics can be shared"),
    "OBJECT_TYPE_CONVEYOR": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter selects exact MB64 conveyor shape/color meshes and collision until bhvConveyor motion semantics can be shared"),
    "OBJECT_TYPE_TIMEDBLOCK": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter attaches exact MB64 off-block mesh/collision until bhvTimedBlock timing semantics can be shared"),
    "OBJECT_TYPE_MOTOS": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Motos uses MB64-owned action ids/timing/predicates while CoopDx lacks MB64's Motos blue-coin/death-barrier/imbue shortcuts"),
    "OBJECT_TYPE_REX": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Rex uses MB64-owned Rex constants with CoopDx's multiplayer-safe Goomba engine loop"),
    "OBJECT_TYPE_PODOBOO": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; CoopDx calls engine services while libmb64 owns Podoboo action states, timing, gravity, roll, splash, and launch predicates"),
    "OBJECT_TYPE_CRABLET": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Crablet uses MB64-owned Crablet constants with a CoopDx multiplayer-safe movement adapter"),
    "OBJECT_TYPE_HAMMER_BRO": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64HammerBro uses MB64-owned Hammer Bro constants and projectile predicates while CoopDx owns engine calls"),
    "OBJECT_TYPE_FIRE_BRO": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64FireBro uses MB64-owned Fire Bro constants and projectile predicates while CoopDx owns engine calls"),
    "OBJECT_TYPE_CHICKEN": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Chicken uses MB64-owned chicken constants with CoopDx's multiplayer Fly Guy engine loop"),
    "OBJECT_TYPE_PHANTASM": ExceptionSpec(frozenset({"behavior"}), "MB64 uses Mario model; bhvMb64Phantasm uses MB64-owned action ids/timing/predicates while CoopDx lacks MB64 badge/imbue shortcuts"),
    "OBJECT_TYPE_BADGE": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; libmb64 owns Badge collect/shrink/delete predicates while CoopDx still lacks MB64 save/dialog integration"),
    "OBJECT_TYPE_RFBOX": ExceptionSpec(frozenset({"behavior", "model"}), "native display-list adapter attaches exact MB64 reinforced-box mesh/textures and a CoopDx shim preserves bhvBreakableBoxRF rules until direct behavior sharing is possible"),
    "OBJECT_TYPE_SHOWRUNNER": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Showrunner, cosmic projectile, spike, tennis, and phantasm-release child adapters use MB64-owned action ids/timing/predicates while CoopDx still owns engine-specific movement/spawn/network calls"),
    "OBJECT_TYPE_CROWBAR": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; libmb64 owns pickup constants/predicates while CoopDx lacks MB64 player powerup state"),
    "OBJECT_TYPE_MASK": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; libmb64 owns pickup constants/predicates while CoopDx lacks MB64 player powerup state"),
    "OBJECT_TYPE_MOLEMAN": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Moleman uses MB64-owned NPC constants with CoopDx's multiplayer-safe Bob-omb Buddy text loop"),
    "OBJECT_TYPE_COBIE": ExceptionSpec(frozenset({"behavior"}), "exact MB64 model is registered; bhvMb64Cobie uses MB64-owned NPC constants with CoopDx's multiplayer-safe Bob-omb Buddy text loop"),
    "OBJECT_TYPE_TOAD": ExceptionSpec(frozenset({"behavior", "runtime_model"}), "libmb64-owned maker NPC constants with CoopDx Bob-omb Buddy text adapter; MB64 maker geo currently stalls DynOS, so runtime uses the native Toad model as visible temporary debt"),
    "OBJECT_TYPE_TUXIE": ExceptionSpec(frozenset({"behavior", "runtime_model"}), "libmb64-owned maker NPC constants with CoopDx Bob-omb Buddy text adapter; MB64 maker geo currently stalls DynOS, so runtime uses the native Penguin model as visible temporary debt"),
    "OBJECT_TYPE_UKIKI": ExceptionSpec(frozenset({"behavior", "runtime_model"}), "libmb64-owned maker NPC constants with CoopDx Bob-omb Buddy text adapter; MB64 maker geo currently stalls DynOS, so runtime uses the native Ukiki model as visible temporary debt"),
    "OBJECT_TYPE_TRIGGER": ExceptionSpec(frozenset({"behavior", "model"}), "debug-visible placeholder until MB64 trigger behavior is exported"),
    "OBJECT_TYPE_TRIGGER_STAR": ExceptionSpec(frozenset({"model"}), "uses transparent star model for hidden trigger star"),
    "OBJECT_TYPE_WHOMP": ExceptionSpec(frozenset({"model"}), "maker Whomp model not exported through MB64 model path yet"),
}


MODEL_ALIASES = {
    "E_MODEL_NONE": "MODEL_NONE",
    "E_MODEL_STAR": "MODEL_STAR",
    "E_MODEL_TRANSPARENT_STAR": "MODEL_TRANSPARENT_STAR",
    "E_MODEL_GOOMBA": "MODEL_GOOMBA",
    "E_MODEL_KOOPA_WITH_SHELL": "MODEL_KOOPA_WITH_SHELL",
    "E_MODEL_YELLOW_COIN": "MODEL_YELLOW_COIN",
    "E_MODEL_RED_COIN": "MODEL_RED_COIN",
    "E_MODEL_BLUE_COIN": "MODEL_BLUE_COIN",
    "E_MODEL_BLUE_COIN_SWITCH": "MODEL_BLUE_COIN_SWITCH",
    "E_MODEL_BLACK_BOBOMB": "MODEL_BLACK_BOBOMB",
    "E_MODEL_CHUCKYA": "MODEL_CHUCKYA",
    "E_MODEL_BULLY": "MODEL_BULLY",
    "E_MODEL_BULLY_BOSS": "MODEL_BULLY_BOSS",
    "E_MODEL_BIG_CHILL_BULLY": "MODEL_BIG_CHILL_BULLY",
    "E_MODEL_CHILL_BULLY": "MODEL_CHILL_BULLY",
    "E_MODEL_BOWSER": "MODEL_BOWSER",
    "E_MODEL_BOWLING_BALL": "MODEL_BOWLING_BALL",
    "E_MODEL_BREAKABLE_BOX_SMALL": "MODEL_BREAKABLE_BOX_SMALL",
    "E_MODEL_BREAKABLE_BOX": "MODEL_BREAKABLE_BOX",
    "E_MODEL_HEART": "MODEL_HEART",
    "E_MODEL_THWOMP": "MODEL_THWOMP",
    "E_MODEL_WHOMP": "MODEL_WHOMP",
    "E_MODEL_ENEMY_LAKITU": "MODEL_ENEMY_LAKITU",
    "E_MODEL_SNUFIT": "MODEL_SNUFIT",
    "E_MODEL_AMP": "MODEL_AMP",
    "E_MODEL_BOO": "MODEL_BOO",
    "E_MODEL_MR_I": "MODEL_MR_I",
    "E_MODEL_SCUTTLEBUG": "MODEL_SCUTTLEBUG",
    "E_MODEL_BOWSER_BOMB": "MODEL_BOWSER_BOMB",
    "E_MODEL_RED_FLAME": "MODEL_RED_FLAME",
    "E_MODEL_BLUE_FLAME": "MODEL_BLUE_FLAME",
    "E_MODEL_SPINDRIFT": "MODEL_SPINDRIFT",
    "E_MODEL_MR_BLIZZARD": "MODEL_MR_BLIZZARD",
    "E_MODEL_FLYGUY": "MODEL_FLYGUY",
    "E_MODEL_KING_BOBOMB": "MODEL_KING_BOBOMB",
    "E_MODEL_MONEYBAG": "MODEL_MONEYBAG",
    "E_MODEL_SKEETER": "MODEL_SKEETER",
    "E_MODEL_WDW_WATER_LEVEL_DIAMOND": "MODEL_WDW_WATER_LEVEL_DIAMOND",
    "E_MODEL_WOODEN_SIGNPOST": "MODEL_WOODEN_SIGNPOST",
    "E_MODEL_PALM_TREE": "MODEL_SSL_PALM_TREE",
    "E_MODEL_BITS_WARP_PIPE": "MODEL_BITS_WARP_PIPE",
    "E_MODEL_BOBOMB_BUDDY": "MODEL_BOBOMB_BUDDY",
    "E_MODEL_TOAD": "MODEL_TOAD",
    "E_MODEL_PENGUIN": "MODEL_PENGUIN",
    "E_MODEL_UKIKI": "MODEL_UKIKI",
    "E_MODEL_EXCLAMATION_BOX": "MODEL_EXCLAMATION_BOX",
    "E_MODEL_CHECKERBOARD_PLATFORM": "MODEL_CHECKERBOARD_PLATFORM",
    "E_MODEL_PURPLE_SWITCH": "MODEL_PURPLE_SWITCH",
    "E_MODEL_WIGGLER_HEAD": "MODEL_WIGGLER_HEAD",
    "E_MODEL_MAKER_WOODPLAT": "MODEL_MAKER_WOODPLAT",
    "E_MODEL_MAKER_FATPLAT": "MODEL_MAKER_FATPLAT",
    "E_MODEL_MAKER_MOTOS": "MODEL_MAKER_MOTOS",
    "E_MODEL_REX": "MODEL_REX",
    "E_MODEL_PODOBOO": "MODEL_PODOBOO",
    "E_MODEL_MAKER_CRABLET": "MODEL_MAKER_CRABLET",
    "E_MODEL_HAMMER_BRO": "MODEL_HAMMER_BRO",
    "E_MODEL_MAKER_CHICKEN": "MODEL_MAKER_CHICKEN",
    "E_MODEL_MARIO": "MODEL_MARIO",
    "E_MODEL_BADGE": "MODEL_BADGE",
    "E_MODEL_MAKER_RFBOX": "MODEL_MAKER_RFBOX",
    "E_MODEL_MAKER_SHOWRUNNER": "MODEL_MAKER_SHOWRUNNER",
    "E_MODEL_MAKER_CROWBAR": "MODEL_MAKER_CROWBAR",
    "E_MODEL_MAKER_MASK": "MODEL_MAKER_MASK",
    "E_MODEL_MAKER_MOLEMAN": "MODEL_MAKER_MOLEMAN",
    "E_MODEL_MAKER_COBIE": "MODEL_MAKER_COBIE",
    "E_MODEL_MAKER_SHOWRUNNER_SPIKE": "MODEL_MAKER_SHOWRUNNER_SPIKE",
    "E_MODEL_MAKER_SHOWRUNNER_BALL": "MODEL_MAKER_SHOWRUNNER_BALL",
    "E_MODEL_MAKER_SHOWRUNNER_BALL_2": "MODEL_MAKER_SHOWRUNNER_BALL_2",
    "E_MODEL_MAKER_SHOWRUNNER_STAR": "MODEL_MAKER_SHOWRUNNER_STAR",
    "E_MODEL_MAKER_TOAD": "MODEL_MAKER_TOAD",
    "E_MODEL_MAKER_TUXIE": "MODEL_MAKER_TUXIE",
    "E_MODEL_MAKER_UKIKI": "MODEL_MAKER_UKIKI",
}


ALLOWED_RUNTIME_MODEL_FALLBACKS: dict[str, str] = {
    "OBJECT_TYPE_TOAD": "MODEL_TOAD",
    "OBJECT_TYPE_TUXIE": "MODEL_PENGUIN",
    "OBJECT_TYPE_UKIKI": "MODEL_UKIKI",
}


TYPE_ALIASES = {
    "OBJECT_TYPE_SPAWN": "OBJECT_TYPE_MARIO_SPAWN",
    "OBJECT_TYPE_TIMED_BLOCK": "OBJECT_TYPE_TIMEDBLOCK",
}

# MB64-only catalog rows must keep their exact MB64 model token or an explicit
# MB64-owned native display adapter. These rows are where visually plausible
# vanilla stand-ins are most dangerous: a future model exception must not let a
# marker, enemy, or placeholder silently masquerade as the MB64-authored asset.
EXACT_MODEL_REQUIRED_TYPES = frozenset({
    "OBJECT_TYPE_MOTOS",
    "OBJECT_TYPE_REX",
    "OBJECT_TYPE_CHICKEN",
    "OBJECT_TYPE_PHANTASM",
    "OBJECT_TYPE_BADGE",
    "OBJECT_TYPE_SHOWRUNNER",
    "OBJECT_TYPE_CROWBAR",
    "OBJECT_TYPE_MASK",
    "OBJECT_TYPE_MOLEMAN",
    "OBJECT_TYPE_COBIE",
})

EXACT_NATIVE_MODEL_TYPES = frozenset({
    "OBJECT_TYPE_RFBOX",
})

# Keep temporary static behavior ports as a shrinking, reviewed inventory. These
# rows already have exact/accepted visuals; gameplay parity still needs
# MB64-owned behavior exports instead of CoopDx bhvStaticObject stand-ins.
STATIC_BEHAVIOR_STANDIN_TYPES = frozenset({
})


def split_fields(text: str) -> list[str]:
    fields: list[str] = []
    cur: list[str] = []
    depth = 0
    in_string = False
    escape = False
    for ch in text:
        if in_string:
            cur.append(ch)
            if escape:
                escape = False
            elif ch == "\\":
                escape = True
            elif ch == '"':
                in_string = False
            continue
        if ch == '"':
            in_string = True
            cur.append(ch)
        elif ch in "({[":
            depth += 1
            cur.append(ch)
        elif ch in ")}]":
            depth -= 1
            cur.append(ch)
        elif ch == "," and depth == 0:
            fields.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    if cur:
        fields.append("".join(cur).strip())
    return fields


def normalize_expr(value: str | None) -> str | None:
    if value is None:
        return None
    return re.sub(r"\s+", "", value)


def normalize_model(value: str | None) -> str | None:
    value = normalize_expr(value)
    if value is None:
        return None
    return MODEL_ALIASES.get(value, value)


def normalize_y(value: str | None) -> str | None:
    value = normalize_expr(value)
    if value in {"0", "MB64_Y_OFFSET_NONE"}:
        return "0"
    if value in {"TILE_SIZE/2", "MB64_Y_OFFSET_HALF_TILE"}:
        return "HALF_TILE"
    if value in {"TILE_SIZE", "MB64_Y_OFFSET_TILE"}:
        return "TILE"
    if value in {"90", "MB64_Y_OFFSET_90"}:
        return "90"
    if value in {"65", "MB64_Y_OFFSET_65"}:
        return "65"
    return value


def normalize_scale(value: str | None) -> str | None:
    value = normalize_expr(value)
    if value is None:
        return None
    if value.endswith("f"):
        value = value[:-1]
    try:
        return f"{float(value):.4f}"
    except ValueError:
        return value


def parse_coop_constants(text: str) -> dict[str, str]:
    constants: dict[str, str] = {}
    pattern = re.compile(
        r"(?:#define\s+|\b)(MB64_EXPECTED_[A-Z0-9_]+_MODEL)\s*(?:=\s*)?((?:E_)?MODEL_[A-Z0-9_]+)"
    )
    for match in pattern.finditer(text):
        name, value = match.groups()
        constants[name] = value
    return constants


def parse_mb64_specs(path: Path) -> dict[str, Mb64ObjectSpec]:
    specs: dict[str, Mb64ObjectSpec] = {}
    pattern = re.compile(r"/\*\s*(OBJECT_TYPE_[A-Z0-9_]+)\s*\*/\s*\{(.*)\},")
    for line in path.read_text().splitlines():
        m = pattern.search(line)
        if not m:
            continue
        type_name, body = m.groups()
        type_name = TYPE_ALIASES.get(type_name, type_name)
        fields = split_fields(body)
        if len(fields) < 10:
            continue
        behavior = fields[2] if fields[2] not in {"NULL", ""} else None
        model = fields[4] if fields[4] not in {"NULL", ""} else None
        specs[type_name] = Mb64ObjectSpec(
            type_name=type_name,
            behavior=behavior,
            model=model,
            y_offset=fields[3],
            scale=fields[9],
            billboard=MB64_BILLBOARD_FLAG in fields[5],
        )
    return specs


def parse_coop_adapters(path: Path) -> dict[str, CoopAdapterSpec]:
    adapters: dict[str, CoopAdapterSpec] = {}
    source = path.read_text()
    constants = parse_coop_constants(source)
    pattern = re.compile(r"\[((?:MB64_)?OBJECT_TYPE_[A-Z0-9_]+)\]\s*=\s*(MB64_[A-Z_]+)\((.*)\),")
    for line in source.splitlines():
        m = pattern.search(line)
        if not m:
            continue
        type_name, macro, body = m.groups()
        if type_name.startswith("MB64_OBJECT_TYPE_"):
            type_name = "OBJECT_TYPE_" + type_name[len("MB64_OBJECT_TYPE_"):]
        fields = split_fields(body)
        support = "spawn"
        behavior = model = y_offset = scale = None
        billboard = False
        if macro == "MB64_LEVEL_MODEL":
            raise ValueError(
                f"{type_name}: MB64 adapter must not use level-local MODEL_* ids; "
                "bind a stable E_MODEL_* or MB64-owned generated model instead"
            )
        if macro == "MB64_EXT_MODEL":
            if len(fields) != 6:
                raise ValueError(f"{type_name}: expected 6 adapter fields, got {len(fields)}")
            model = constants.get(fields[1], fields[1])
            behavior = fields[2]
            y_offset = fields[3]
            scale = fields[4]
            billboard = COOP_BILLBOARD_FLAG in fields[5]
        elif macro == "MB64_NATIVE_GEO":
            if len(fields) != 5:
                raise ValueError(f"{type_name}: expected 5 adapter fields, got {len(fields)}")
            model = "MODEL_NONE"
            behavior = fields[1]
            y_offset = fields[2]
            scale = fields[3]
            billboard = COOP_BILLBOARD_FLAG in fields[4]
        elif macro == "MB64_SKIP_OBJECT":
            support = "skip"
        elif macro == "MB64_UNSUPPORTED_OBJECT":
            support = "unsupported"
        else:
            raise ValueError(f"{type_name}: unknown adapter macro {macro}")
        adapters[type_name] = CoopAdapterSpec(
            type_name=type_name,
            support=support,
            macro=macro,
            behavior=behavior,
            model=model,
            y_offset=y_offset,
            scale=scale,
            billboard=billboard,
        )
    return adapters


def parse_native_model_bindings(path: Path) -> dict[str, str]:
    source = path.read_text()
    bindings: dict[str, str] = {}
    pattern = re.compile(
        r"case\s+(E_MODEL_[A-Z0-9_]+)\s*:\s*\*model\s*=\s*(MODEL_[A-Z0-9_]+)\s*;\s*return\s+true\s*;"
    )
    for ext_model, native_model in pattern.findall(source):
        bindings[ext_model] = native_model
    return bindings


def parse_dynamic_model_fallbacks(path: Path) -> dict[str, str]:
    source = path.read_text()
    bindings: dict[str, str] = {}
    pattern = re.compile(
        r"case\s+(E_MODEL_[A-Z0-9_]+)\s*:\s*\*fallbackExtId\s*=\s*(E_MODEL_[A-Z0-9_]+)\s*;\s*return\s+true\s*;"
    )
    for ext_model, fallback_ext_model in pattern.findall(source):
        fallback_native_model = MODEL_ALIASES.get(fallback_ext_model, fallback_ext_model)
        bindings[ext_model] = fallback_native_model
    return bindings


def is_exact_mb64_reserved_slot(expected: str | None, actual: str | None) -> bool:
    if expected is None or actual is None:
        return False
    if not actual.startswith("MODEL_MB64_"):
        return False
    return actual.removeprefix("MODEL_MB64_") == expected.removeprefix("MODEL_")


def field_allowed(type_name: str, field: str) -> bool:
    exception = PARITY_EXCEPTIONS.get(type_name)
    return exception is not None and field in exception.fields


def classify_exception(field: str, expected: str | None, actual: str | None) -> str:
    if field == "behavior" and actual == "bhvStaticObject" and expected not in {None, "bhvStaticObject"}:
        return "static_behavior_standin"
    if field == "behavior":
        return "behavior_adapter"
    if field == "model" and actual == "MODEL_NONE":
        return "native_geo_or_behavior_owned_model"
    if field == "model":
        return "model_binding_gap"
    return "semantic_adapter_gap"


def write_exception_report(path: Path, rows: list[ExceptionReportRow]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)

    def cell(value: str) -> str:
        return value.replace("\t", " ").replace("\n", " ")

    lines = [
        "\t".join(["type", "field", "category", "mb64", "coopdx", "reason"]),
    ]
    for row in rows:
        lines.append("\t".join([
            cell(row.type_name),
            cell(row.field),
            cell(row.category),
            cell(row.expected),
            cell(row.actual),
            cell(row.reason),
        ]))
    path.write_text("\n".join(lines) + "\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mb64-data", type=Path, required=True)
    parser.add_argument("--coop-adapter", type=Path, required=True)
    parser.add_argument(
        "--report",
        type=Path,
        help="write a TSV report of all explicitly allowed MB64 adapter gaps",
    )
    args = parser.parse_args()

    mb64_specs = parse_mb64_specs(args.mb64_data)
    coop_adapters = parse_coop_adapters(args.coop_adapter)
    native_model_bindings = parse_native_model_bindings(args.coop_adapter)
    dynamic_model_fallbacks = parse_dynamic_model_fallbacks(args.coop_adapter)
    failures: list[str] = []
    exception_rows: list[ExceptionReportRow] = []

    for type_name, mb64 in sorted(mb64_specs.items()):
        coop = coop_adapters.get(type_name)
        if coop is None:
            failures.append(f"{type_name}: missing from sm64coopdx MB64 adapter")
            continue
        if mb64.behavior is None:
            if coop.support == "spawn":
                failures.append(f"{type_name}: adapter spawns object but MB64 has no behavior")
            continue
        if coop.support in {"skip", "unsupported"}:
            continue

        expected_model = normalize_model(mb64.model)
        actual_model = normalize_model(coop.model)
        if type_name in EXACT_MODEL_REQUIRED_TYPES and expected_model != actual_model:
            failures.append(
                f"{type_name}: exact MB64-only model required: "
                f"MB64={expected_model} coop={actual_model}; do not use vanilla stand-ins"
            )
        if type_name in EXACT_NATIVE_MODEL_TYPES and coop.macro != "MB64_NATIVE_GEO":
            failures.append(
                f"{type_name}: exact MB64-owned native display adapter required, "
                f"got {coop.macro}"
            )

        if coop.macro == "MB64_EXT_MODEL" and coop.model is not None:
            runtime_model = native_model_bindings.get(normalize_expr(coop.model) or "")
            runtime_model = dynamic_model_fallbacks.get(normalize_expr(coop.model) or "", runtime_model)
            if runtime_model is not None:
                expected_runtime_model = normalize_model(coop.model)
                actual_runtime_model = normalize_model(runtime_model)
                if actual_runtime_model != expected_runtime_model:
                    if is_exact_mb64_reserved_slot(expected_runtime_model, actual_runtime_model):
                        continue
                    allowed_runtime_model = ALLOWED_RUNTIME_MODEL_FALLBACKS.get(type_name)
                    if (
                        allowed_runtime_model is not None
                        and field_allowed(type_name, "runtime_model")
                        and actual_runtime_model == allowed_runtime_model
                    ):
                        exception = PARITY_EXCEPTIONS[type_name]
                        exception_rows.append(ExceptionReportRow(
                            type_name=type_name,
                            field="runtime_model",
                            expected=expected_runtime_model or "",
                            actual=actual_runtime_model or "",
                            category="runtime_model_fallback",
                            reason=exception.reason,
                        ))
                    else:
                        failures.append(
                            f"{type_name}: runtime native model fallback: "
                            f"adapter={expected_runtime_model} runtime={actual_runtime_model}; "
                            "use the MB64 model or add a named runtime_model exception"
                        )

        checks = {
            "behavior": (normalize_expr(mb64.behavior), normalize_expr(coop.behavior)),
            "model": (expected_model, actual_model),
            "y_offset": (normalize_y(mb64.y_offset), normalize_y(coop.y_offset)),
            "scale": (normalize_scale(mb64.scale), normalize_scale(coop.scale)),
            "billboard": (str(mb64.billboard), str(coop.billboard)),
        }
        for field, (expected, actual) in checks.items():
            if expected == actual:
                continue
            if field_allowed(type_name, field):
                exception = PARITY_EXCEPTIONS[type_name]
                exception_rows.append(ExceptionReportRow(
                    type_name=type_name,
                    field=field,
                    expected=expected or "",
                    actual=actual or "",
                    category=classify_exception(field, expected, actual),
                    reason=exception.reason,
                ))
                continue
            failures.append(
                f"{type_name}: {field} mismatch: MB64={expected} coop={actual}; "
                "use MB64 semantics or add a reasoned PARITY_EXCEPTIONS entry"
            )

    stale_exceptions = sorted(set(PARITY_EXCEPTIONS) - set(mb64_specs))
    for type_name in stale_exceptions:
        failures.append(f"{type_name}: stale parity exception, no such MB64 object")

    static_behavior_standins = {
        row.type_name for row in exception_rows if row.category == "static_behavior_standin"
    }
    unexpected_static = sorted(static_behavior_standins - STATIC_BEHAVIOR_STANDIN_TYPES)
    missing_static = sorted(STATIC_BEHAVIOR_STANDIN_TYPES - static_behavior_standins)
    for type_name in unexpected_static:
        failures.append(
            f"{type_name}: new bhvStaticObject stand-in is not in "
            "STATIC_BEHAVIOR_STANDIN_TYPES; export/share MB64 behavior or add "
            "an explicit shrinking-debt entry"
        )
    for type_name in missing_static:
        failures.append(
            f"{type_name}: listed as static behavior debt but no longer reports "
            "a static behavior stand-in; remove it from STATIC_BEHAVIOR_STANDIN_TYPES "
            "and update TASKS.md"
        )

    if failures:
        print("MB64 object parity check failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    if args.report is not None:
        write_exception_report(args.report, exception_rows)
        print(
            f"MB64 object parity report wrote {len(exception_rows)} allowed gap(s) "
            f"({len(static_behavior_standins)} static behavior stand-in(s)) to {args.report}"
        )

    print(f"MB64 object parity check passed ({len(mb64_specs)} MB64 specs checked)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
