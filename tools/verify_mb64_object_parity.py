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
class GuardedBehaviorAdapter:
    mb64_behavior: str
    coop_behavior: str
    required_snippets: frozenset[str]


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
    "OBJECT_TYPE_PLATFORM_TRACK": ExceptionSpec(
        frozenset({"model"}),
        "CoopDx binds Activated platforms through MB64_NATIVE_GEO so the "
        "adapter can attach the exact checkerboard platform display list "
        "exported from libmb64. The verifier therefore sees MODEL_NONE at "
        "the macro boundary even though mb64_attach_native_geo installs "
        "MODEL_CHECKERBOARD_PLATFORM's source visual explicitly.",
    ),
    "OBJECT_TYPE_TREE": ExceptionSpec(
        frozenset({"billboard"}),
        "CoopDx uses MB64's tree model and bhvTree, but must not force the "
        "root object into the global billboard path; doing so caused distant "
        "trees to draw in front of nearer level geometry. The tree behavior "
        "and maker tree display list retain MB64/vanilla tree semantics.",
    ),
    "OBJECT_TYPE_CHILL_BULLY": ExceptionSpec(
        frozenset({"behavior"}),
        "MB64 catalogs chill bully as bhvSmallBully plus MODEL_CHILL_BULLY. "
        "In CoopDx, MODEL_CHILL_BULLY is the native chill-bully animated geo; "
        "running it through the generic bully behavior deforms into a cone. "
        "Use the native chill-bully behavior so the authored MB64 chill-bully "
        "object renders correctly while keeping the MB64 object type and model.",
    ),
    "OBJECT_TYPE_BIG_CHILL_BULLY": ExceptionSpec(
        frozenset({"behavior"}),
        "MB64 catalogs big chill bully as bhvBigBully plus a 2x "
        "MODEL_CHILL_BULLY. CoopDx preserves that MB64 model and scale, but "
        "uses the native big chill-bully behavior to load the chill animations "
        "and subtype without deforming the authored visual.",
    ),
}


MODEL_ALIASES = {
    "E_MODEL_NONE": "MODEL_NONE",
    # MB64's maker level script binds these MODEL_MAKER_* ids to the same geo
    # symbols that CoopDx exposes as stable E_MODEL_* tokens. Keep these exact
    # same-geo aliases here so the report only carries real model/export gaps.
    "E_MODEL_PIRANHA_PLANT": "MODEL_MAKER_PLANT",
    "E_MODEL_HEAVE_HO": "MODEL_MAKER_HEAVEHO",
    "E_MODEL_THWOMP": "MODEL_THWOMP_MAKER",
    "E_MODEL_WHOMP": "MODEL_WHOMP_MAKER",
    "E_MODEL_ENEMY_LAKITU": "MODEL_LAKITU_MAKER",
    "E_MODEL_KING_BOBOMB": "MODEL_KINGBOMB_MAKER",
    "E_MODEL_MAKER_POKEY_HEAD": "MODEL_MAKER_POKEY_HEAD",
    "E_MODEL_MB64_BILL_MAKER": "MODEL_BILL_MAKER_2",
    "MODEL_PIRANHA_PLANT": "MODEL_MAKER_PLANT",
    "MODEL_HEAVE_HO": "MODEL_MAKER_HEAVEHO",
    "MODEL_THWOMP": "MODEL_THWOMP_MAKER",
    "MODEL_WHOMP": "MODEL_WHOMP_MAKER",
    "MODEL_ENEMY_LAKITU": "MODEL_LAKITU_MAKER",
    "MODEL_KING_BOBOMB": "MODEL_KINGBOMB_MAKER",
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
    "E_MODEL_BOWSER": "MODEL_MAKER_BOWSER",
    "MODEL_BOWSER": "MODEL_MAKER_BOWSER",
    "E_MODEL_BOWLING_BALL": "MODEL_BOWLING_BALL",
    "E_MODEL_BREAKABLE_BOX_SMALL": "MODEL_BREAKABLE_BOX_SMALL",
    "E_MODEL_BREAKABLE_BOX": "MODEL_BREAKABLE_BOX",
    "E_MODEL_HEART": "MODEL_HEART",
    "E_MODEL_SNUFIT": "MODEL_MAKER_SNUFIT",
    "MODEL_SNUFIT": "MODEL_MAKER_SNUFIT",
    "E_MODEL_AMP": "MODEL_AMP",
    "E_MODEL_BOO": "MODEL_MAKER_BOO",
    "E_MODEL_MR_I": "MODEL_MAKER_MRI",
    "E_MODEL_SCUTTLEBUG": "MODEL_MAKER_SCUTTLEBUG",
    "E_MODEL_BOWSER_BOMB": "MODEL_MAKER_BOWSER_BOMB",
    "MODEL_BOO": "MODEL_MAKER_BOO",
    "MODEL_MR_I": "MODEL_MAKER_MRI",
    "MODEL_SCUTTLEBUG": "MODEL_MAKER_SCUTTLEBUG",
    "MODEL_BOWSER_BOMB": "MODEL_MAKER_BOWSER_BOMB",
    "E_MODEL_RED_FLAME": "MODEL_RED_FLAME",
    "E_MODEL_BLUE_FLAME": "MODEL_BLUE_FLAME",
    "E_MODEL_SPINDRIFT": "MODEL_MAKER_SPINDRIFT",
    "E_MODEL_MR_BLIZZARD": "MODEL_MAKER_BLIZZARD",
    "MODEL_SPINDRIFT": "MODEL_MAKER_SPINDRIFT",
    "MODEL_MR_BLIZZARD": "MODEL_MAKER_BLIZZARD",
    "E_MODEL_FLYGUY": "MODEL_FLYGUY",
    "E_MODEL_MONEYBAG": "MODEL_MONEYBAG",
    "E_MODEL_SKEETER": "MODEL_MAKER_SKEETER",
    "E_MODEL_WDW_WATER_LEVEL_DIAMOND": "MODEL_MAKER_DIAMOND",
    "MODEL_SKEETER": "MODEL_MAKER_SKEETER",
    "MODEL_WDW_WATER_LEVEL_DIAMOND": "MODEL_MAKER_DIAMOND",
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
    "E_MODEL_MAKER_FIREBAR": "MODEL_MAKER_FIREBAR",
    "E_MODEL_MAKER_TOAD": "MODEL_MAKER_TOAD",
    "E_MODEL_MAKER_TUXIE": "MODEL_MAKER_TUXIE",
    "E_MODEL_MAKER_UKIKI": "MODEL_MAKER_UKIKI",
    "E_MODEL_MAKER_TREE_1": "MODEL_MAKER_TREE_1",
    "E_MODEL_MAKER_TREE_2": "MODEL_MAKER_TREE_2",
    "E_MODEL_MAKER_TREE_3": "MODEL_MAKER_TREE_3",
    "E_MODEL_MAKER_TREE_4": "MODEL_MAKER_TREE_4",
    "E_MODEL_MAKER_TREE_5": "MODEL_MAKER_TREE_5",
    "E_MODEL_MAKER_TREE_6": "MODEL_MAKER_TREE_6",
    "E_MODEL_MAKER_PIPE": "MODEL_MAKER_PIPE",
    "E_MODEL_MAKER_GRINDEL": "MODEL_MAKER_GRINDEL",
    "E_MODEL_MAKER_FLAMETHROWER": "MODEL_MAKER_FLAMETHROWER",
    "E_MODEL_MAKER_IMBUE_TRIGGER": "MODEL_MAKER_IMBUE_TRIGGER",
    "E_MODEL_LLL_ROTATING_BLOCK_FIRE_BARS": "MODEL_MAKER_FIREBAR",
}


ALLOWED_RUNTIME_MODEL_FALLBACKS: dict[str, str] = {}

# MB64's own levels/scripts.c binds these maker model ids to the same geo
# symbols as the vanilla ids: MODEL_MAKER_TOAD -> toad_geo,
# MODEL_MAKER_TUXIE -> penguin_geo, and MODEL_MAKER_UKIKI -> ukiki_geo.
# Treat these as exact same-geo aliases, not visual fallbacks.
SAME_GEO_RUNTIME_MODEL_ALIASES: dict[str, str] = {
    "MODEL_MAKER_TOAD": "MODEL_TOAD",
    "MODEL_MAKER_TUXIE": "MODEL_PENGUIN",
    "MODEL_MAKER_UKIKI": "MODEL_UKIKI",
}

MB64_GOOMBA_BEHAVIOR_ALIASES: dict[str, tuple[str, str]] = {
    "OBJECT_TYPE_BIG_GOOMBA": ("bhvBigGoomba", "bhvGoomba"),
    "OBJECT_TYPE_TINY_GOOMBA": ("bhvTinyGoomba", "bhvGoomba"),
}

MB64_KOOPA_BEHAVIOR_ALIASES: dict[str, tuple[str, str]] = {
    "OBJECT_TYPE_KOOPA": ("bhvScaredKoopa", "bhvKoopa"),
}

MB64_PLATFORM_BEHAVIOR_ALIASES: dict[str, tuple[str, str]] = {
    "OBJECT_TYPE_PLATFORM_LOOPING": ("bhvLoopingPlatform", "bhvPlatformOnTrack"),
}

GUARDED_LIBMB64_BEHAVIOR_ADAPTERS: dict[str, GuardedBehaviorAdapter] = {
    "OBJECT_TYPE_BBOX_SMALL": GuardedBehaviorAdapter(
        "bhvBreakableBoxSmall",
        "bhvMb64BreakableBoxSmall",
        frozenset({
            "bhv_breakable_box_small_init()",
            "bhv_breakable_box_small_loop()",
            "add_obj_to_physics_list(o)",
            "mb64_adapter_scale(&sAdapters[MB64_OBJECT_TYPE_BBOX_SMALL])",
        }),
    ),
    "OBJECT_TYPE_PLATFORM_LOOPING": GuardedBehaviorAdapter(
        "bhvLoopingPlatform",
        "bhvMb64LoopingPlatform",
        frozenset({
            "mb64_looping_platform_config()",
            "MB64_PLATFORM_ON_TRACK_TYPE_LOOPING",
            "bhv_platform_on_track_update",
            "loopingp_collision",
        }),
    ),
    "OBJECT_TYPE_BIG_PIRANHA_PLANT": GuardedBehaviorAdapter(
        "bhvFirePiranhaPlantBig",
        "bhvMb64FirePiranhaPlantBig",
        frozenset({
            "MB64_FIRE_PIRANHA_BIG_BEH_PARAMS",
            "GOTO(bhvFirePiranhaPlant",
        }),
    ),
    "OBJECT_TYPE_BADGE": GuardedBehaviorAdapter(
        "bhvBadge", "bhvMb64Badge", frozenset({"mb64_badge_config()"}),
    ),
    "OBJECT_TYPE_CHICKEN": GuardedBehaviorAdapter(
        "bhvChicken", "bhvMb64Chicken", frozenset({"mb64_chicken_config()"}),
    ),
    "OBJECT_TYPE_COBIE": GuardedBehaviorAdapter(
        "bhvCobie", "bhvMb64Cobie", frozenset({"mb64_cobie_config()"}),
    ),
    "OBJECT_TYPE_CRABLET": GuardedBehaviorAdapter(
        "bhvCrablet", "bhvMb64Crablet", frozenset({"mb64_crablet_config()"}),
    ),
    "OBJECT_TYPE_CROWBAR": GuardedBehaviorAdapter(
        "bhvCrowbarPower", "bhvMb64CrowbarPower", frozenset({"mb64_powerup_config()"}),
    ),
    "OBJECT_TYPE_FIRE_BRO": GuardedBehaviorAdapter(
        "bhvFireBro", "bhvMb64FireBro", frozenset({"mb64_fire_bro_config()"}),
    ),
    "OBJECT_TYPE_FLAMETHROWER": GuardedBehaviorAdapter(
        "bhvFlamethrower", "bhvMb64Flamethrower", frozenset({"mb64_flamethrower_config()"}),
    ),
    "OBJECT_TYPE_HAMMER_BRO": GuardedBehaviorAdapter(
        "bhvHammerBro", "bhvMb64HammerBro", frozenset({"mb64_hammer_bro_config()"}),
    ),
    "OBJECT_TYPE_MASK": GuardedBehaviorAdapter(
        "bhvBMask", "bhvMb64BMask", frozenset({"mb64_powerup_config()"}),
    ),
    "OBJECT_TYPE_MOLEMAN": GuardedBehaviorAdapter(
        "bhvMoleman", "bhvMb64Moleman", frozenset({"mb64_moleman_config()"}),
    ),
    "OBJECT_TYPE_PODOBOO": GuardedBehaviorAdapter(
        "bhvPodoboo", "bhvMb64Podoboo", frozenset({"mb64_podoboo_config()"}),
    ),
    "OBJECT_TYPE_REX": GuardedBehaviorAdapter(
        "bhvRex", "bhvMb64Rex", frozenset({"mb64_rex_config()"}),
    ),
    "OBJECT_TYPE_SHOWRUNNER": GuardedBehaviorAdapter(
        "bhvShowrunner", "bhvMb64Showrunner", frozenset({"mb64_showrunner_config()"}),
    ),
    "OBJECT_TYPE_BULLET_BILL": GuardedBehaviorAdapter(
        "bhvBulletBillCannon",
        "bhvMb64BulletBillCannon",
        frozenset({
            "mb64_bullet_bill_config()",
            "mb64_bullet_bill_hitbox()",
            "mb64_bullet_bill_should_wake(",
            "mb64_bullet_bill_should_launch(",
            "mb64_bullet_bill_should_timeout(",
            "mb64_bullet_bill_should_reset_after_explosion(",
        }),
    ),
    "OBJECT_TYPE_BUTTON": GuardedBehaviorAdapter(
        "bhvOnOffButton",
        "bhvMb64OnOffButton",
        frozenset({
            "mb64_onoff_button_pressed_scale(",
            "mb64_onoff_button_scale_step(",
            "mb64_onoff_button_collision_min_scale(",
            "mb64_onoff_button_initial_anim_state(",
            "mb64_onoff_button_is_pressed(",
            "mb64_onoff_button_should_rise(",
        }),
    ),
    "OBJECT_TYPE_CONVEYOR": GuardedBehaviorAdapter(
        "bhvConveyor",
        "bhvMb64Conveyor",
        frozenset({
            "mb64_conveyor_shape(",
            "mb64_conveyor_state(",
            "mb64_conveyor_effective_bparam(",
            "mb64_conveyor_has_vertical_push(",
            "mb64_conveyor_should_flip_state(",
        }),
    ),
    "OBJECT_TYPE_EXCL_BOX": GuardedBehaviorAdapter(
        "bhvExclamationBox",
        "bhvMb64ExclamationBox",
        frozenset({
            "mb64_exclamation_box_config()",
            "mb64_exclamation_box_content(",
            "mb64_exclamation_box_should_explode(",
            "mb64_exclamation_box_should_respawn(",
        }),
    ),
    "OBJECT_TYPE_FIRE_SPINNER": GuardedBehaviorAdapter(
        "bhvLllRotatingBlockWithFireBars",
        "bhvMb64FireSpinner",
        frozenset({
            "mb64_fire_spinner_config()",
            "mb64_fire_spinner_flames_per_arm(",
        }),
    ),
    "OBJECT_TYPE_GREEN_COIN": GuardedBehaviorAdapter(
        "bhvGreenCoin",
        "bhvMb64GreenCoin",
        frozenset({
            "mb64_green_coin_config()",
        }),
    ),
    "OBJECT_TYPE_NOTEBLOCK": GuardedBehaviorAdapter(
        "bhvNoteblock",
        "bhvMb64Noteblock",
        frozenset({
            "mb64_noteblock_config()",
            "mb64_noteblock_graph_angle(",
            "mb64_noteblock_next_velocity(",
            "mb64_noteblock_should_bounce(",
        }),
    ),
    "OBJECT_TYPE_MOTOS": GuardedBehaviorAdapter(
        "bhvMotos",
        "bhvMb64Motos",
        frozenset({
            "mb64_motos_config()",
            "mb64_motos_should_search(",
            "mb64_motos_should_stop_searching(",
            "mb64_motos_should_throw(",
            "mb64_motos_escape_succeeds(",
            "mb64_motos_should_leave_recover_wait(",
        }),
    ),
    "OBJECT_TYPE_ON_OFF_BLOCK": GuardedBehaviorAdapter(
        "bhvOnOffBlock",
        "bhvMb64OnOffBlock",
        frozenset({
            "mb64_onoff_state_from_bparam(",
            "mb64_onoff_block_is_active(",
        }),
    ),
    "OBJECT_TYPE_PHANTASM": GuardedBehaviorAdapter(
        "bhvPhantasm",
        "bhvMb64Phantasm",
        frozenset({
            "mb64_phantasm_config()",
            "mb64_phantasm_initial_health(",
            "mb64_phantasm_should_wander(",
            "mb64_phantasm_should_attack(",
            "mb64_phantasm_should_throw_fireball(",
            "mb64_phantasm_should_die_after_hit(",
        }),
    ),
    "OBJECT_TYPE_POKEY": GuardedBehaviorAdapter(
        "bhvPokey",
        "bhvMb64Pokey",
        frozenset({
            "mb64_pokey_config()",
            "mb64_pokey_body_part_hitbox()",
            "mb64_pokey_alive_flags(",
            "mb64_pokey_part_spawn_y(",
            "mb64_pokey_should_regrow(",
            "mb64_pokey_should_die_in_quicksand(",
        }),
    ),
    "OBJECT_TYPE_BBOX_NORMAL": GuardedBehaviorAdapter(
        "bhvBreakableBox",
        "bhvMb64BreakableBox",
        frozenset({
            "mb64_breakable_box_config()",
            "mb64_breakable_box_hitbox()",
        }),
    ),
    "OBJECT_TYPE_PURPLE_SWITCH": GuardedBehaviorAdapter(
        "bhvFloorSwitchHiddenObjects",
        "bhvMb64FloorSwitchHiddenObjects",
        frozenset({
            "mb64_floor_switch_config()",
            "mb64_floor_switch_should_press(",
            "mb64_floor_switch_scale_done(",
            "mb64_floor_switch_should_timeout(",
        }),
    ),
    "OBJECT_TYPE_RFBOX": GuardedBehaviorAdapter(
        "bhvBreakableBoxRF",
        "bhvMb64BreakableBoxRf",
        frozenset({
            "mb64_reinforced_box_config()",
            "mb64_reinforced_box_hitbox()",
            "mb64_reinforced_box_should_clank(",
        }),
    ),
    "OBJECT_TYPE_TIMED_BOX": GuardedBehaviorAdapter(
        "bhvHiddenObject",
        "bhvMb64HiddenObject",
        frozenset({
            "mb64_floor_switch_hidden_box_timer(",
            "mb64_floor_switch_should_timeout(",
            "mb64_hidden_box_should_blink(",
        }),
    ),
    "OBJECT_TYPE_TIMEDBLOCK": GuardedBehaviorAdapter(
        "bhvTimedBlock",
        "bhvMb64TimedBlock",
        frozenset({
            "mb64_floor_switch_hidden_box_timer(",
            "mb64_timed_block_config(",
            "mb64_timed_block_state(",
        }),
    ),
    "OBJECT_TYPE_TOAD": GuardedBehaviorAdapter(
        "bhvMakerToad",
        "bhvMb64Toad",
        frozenset({
            "mb64_toad_config()",
            "bhv_bobomb_buddy_init",
            "bhv_bobomb_buddy_loop",
            "INTERACT_TEXT",
            "toad_seg6_anims_0600FB58",
        }),
    ),
    "OBJECT_TYPE_TUXIE": GuardedBehaviorAdapter(
        "bhvMakerTuxie",
        "bhvMb64Tuxie",
        frozenset({
            "mb64_tuxie_config()",
            "bhv_bobomb_buddy_init",
            "bhv_bobomb_buddy_loop",
            "INTERACT_TEXT",
            "penguin_seg5_anims_05008B74",
        }),
    ),
    "OBJECT_TYPE_UKIKI": GuardedBehaviorAdapter(
        "bhvMakerUkiki",
        "bhvMb64Ukiki",
        frozenset({
            "mb64_ukiki_config()",
            "bhv_bobomb_buddy_init",
            "bhv_bobomb_buddy_loop",
            "INTERACT_TEXT",
            "ukiki_seg5_anims_05015784",
        }),
    ),
    "OBJECT_TYPE_WOODPLAT": GuardedBehaviorAdapter(
        "bhvWoodPlat",
        "bhvMb64WoodPlat",
        frozenset({
            "mb64_woodplat_config()",
            "mb64_woodplat_stack_height(",
            "mb64_woodplat_should_stack(",
            "mb64_woodplat_water_velocity(",
            "mb64_woodplat_should_use_simple_wall_checks(",
            "mb64_woodplat_should_die_on_death_barrier(",
        }),
    ),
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
    "OBJECT_TYPE_PODOBOO",
    "OBJECT_TYPE_CRABLET",
    "OBJECT_TYPE_HAMMER_BRO",
    "OBJECT_TYPE_FIRE_BRO",
    "OBJECT_TYPE_CHICKEN",
    "OBJECT_TYPE_PHANTASM",
    "OBJECT_TYPE_BADGE",
    "OBJECT_TYPE_TREE",
    "OBJECT_TYPE_WARP_PIPE",
    "OBJECT_TYPE_GRINDEL",
    "OBJECT_TYPE_FLAMETHROWER",
    "OBJECT_TYPE_TRIGGER",
    "OBJECT_TYPE_SHOWRUNNER",
    "OBJECT_TYPE_CROWBAR",
    "OBJECT_TYPE_MASK",
    "OBJECT_TYPE_MOLEMAN",
    "OBJECT_TYPE_COBIE",
})

EXACT_NATIVE_MODEL_TYPES = frozenset({
    "OBJECT_TYPE_BBOX_NORMAL",
    "OBJECT_TYPE_BUTTON",
    "OBJECT_TYPE_CONVEYOR",
    "OBJECT_TYPE_EXCL_BOX",
    "OBJECT_TYPE_GREEN_COIN",
    "OBJECT_TYPE_NOTEBLOCK",
    "OBJECT_TYPE_ON_OFF_BLOCK",
    "OBJECT_TYPE_PLATFORM_LOOPING",
    "OBJECT_TYPE_RFBOX",
    "OBJECT_TYPE_TIMEDBLOCK",
    "OBJECT_TYPE_WOODPLAT",
})

BEHAVIOR_OWNED_MODEL_TYPES = frozenset({
    "OBJECT_TYPE_FIRE_SPINNER",
})

# Keep temporary static behavior ports as a shrinking, reviewed inventory. These
# rows already have exact/accepted visuals; gameplay parity still needs
# MB64-owned behavior exports instead of CoopDx bhvStaticObject stand-ins.
STATIC_BEHAVIOR_STANDIN_TYPES = frozenset({
})

MAX_ALLOWED_GAPS = 5
MAX_RUNTIME_MODEL_FALLBACKS = 0
MAX_MODEL_ONLY_GAPS = 1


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


def parse_c_constants(text: str) -> dict[str, str]:
    constants: dict[str, str] = {}
    model_pattern = re.compile(
        r"(?:#define\s+|\b)(MB64_EXPECTED_[A-Z0-9_]+_MODEL)\s*(?:=\s*)?((?:E_)?MODEL_[A-Z0-9_]+)"
    )
    for match in model_pattern.finditer(text):
        name, value = match.groups()
        constants[name] = value

    numeric_pattern = re.compile(
        r"#define\s+(MB64_[A-Z0-9_]+)\s+(-?\d+(?:\.\d+)?f?)\b"
    )
    for match in numeric_pattern.finditer(text):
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


def parse_coop_adapters(
    path: Path,
    extra_constants: dict[str, str],
    mb64_specs: dict[str, Mb64ObjectSpec],
) -> dict[str, CoopAdapterSpec]:
    adapters: dict[str, CoopAdapterSpec] = {}
    source = path.read_text()
    constants = {**extra_constants, **parse_c_constants(source)}
    pattern = re.compile(r"\[((?:MB64_)?OBJECT_TYPE_[A-Z0-9_]+)\]\s*=\s*(MB64_[A-Z_]+)\((.*)\),")
    for line in source.splitlines():
        m = pattern.search(line)
        if not m:
            continue
        type_name, macro, body = m.groups()
        if type_name.startswith("MB64_OBJECT_TYPE_"):
            type_name = "OBJECT_TYPE_" + type_name[len("MB64_OBJECT_TYPE_"):]
        fields = split_fields(body)
        catalog_spec = mb64_specs.get(type_name)
        support = "spawn"
        behavior = model = None
        y_offset = catalog_spec.y_offset if catalog_spec is not None else None
        scale = catalog_spec.scale if catalog_spec is not None else None
        billboard = catalog_spec.billboard if catalog_spec is not None else False
        if macro == "MB64_LEVEL_MODEL":
            raise ValueError(
                f"{type_name}: MB64 adapter must not use level-local MODEL_* ids; "
                "bind a stable E_MODEL_* or MB64-owned generated model instead"
            )
        if macro == "MB64_EXT_MODEL":
            if len(fields) != 3:
                raise ValueError(f"{type_name}: expected 3 adapter fields, got {len(fields)}")
            model = constants.get(fields[0], fields[0])
            behavior = fields[1]
        elif macro == "MB64_NATIVE_GEO":
            if len(fields) != 2:
                raise ValueError(f"{type_name}: expected 2 adapter fields, got {len(fields)}")
            model = "MODEL_NONE"
            behavior = fields[0]
        elif macro == "MB64_NATIVE_GEO_MODEL":
            if len(fields) != 3:
                raise ValueError(f"{type_name}: expected 3 adapter fields, got {len(fields)}")
            model = constants.get(fields[0], fields[0])
            behavior = fields[1]
        elif macro == "MB64_SKIP_OBJECT":
            support = "skip"
        elif macro == "MB64_UNSUPPORTED_OBJECT":
            support = "unsupported"
        else:
            raise ValueError(f"{type_name}: unknown adapter macro {macro}")
        if fields and "MB64_OBJ_TREE_VARIANT" in fields[-1]:
            billboard = False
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


def guarded_adapter_source(path: Path) -> str:
    source = path.read_text()
    coop_root = path.parent.parent.parent
    behavior_data = coop_root / "data" / "behavior_data.c"
    if behavior_data.exists():
        source = f"{source}\n{behavior_data.read_text()}"
    behavior_scripts = coop_root / "src" / "game" / "mb64_behavior_scripts.inc"
    if behavior_scripts.exists():
        source = f"{source}\n{behavior_scripts.read_text()}"
    return source


def validate_child_model_dependencies(coop_adapter: Path) -> list[str]:
    coop_root = coop_adapter.parent.parent.parent
    manifest_path = coop_root / "lib" / "mb64" / "mb64_object_types.h"
    failures: list[str] = []
    if not manifest_path.exists():
        return ["MB64 child-model dependency catalog is missing"]
    manifest = manifest_path.read_text()
    adapter = coop_adapter.read_text()

    enum_match = re.search(
        r"typedef\s+enum\s*\{(?P<body>.*?)\}\s*mb64_child_model_t\s*;",
        manifest,
        re.DOTALL,
    )
    if enum_match is None:
        return ["MB64 child-model dependency catalog has no mb64_child_model_t enum"]
    child_models = set(re.findall(r"\b(MB64_CHILD_MODEL_[A-Z0-9_]+)\b", enum_match.group("body")))
    child_models.discard("MB64_CHILD_MODEL_NONE")
    dependencies = set(
        re.findall(r"\{\s*(MB64_CHILD_MODEL_[A-Z0-9_]+)\s*,\s*[01]\s*\}", manifest)
    )
    dependencies.discard("MB64_CHILD_MODEL_NONE")
    mapped_models = set(
        re.findall(
            r"case\s+(MB64_CHILD_MODEL_[A-Z0-9_]+)\s*:\s*return\s+E_MODEL_[A-Z0-9_]+\s*;",
            adapter,
        )
    )
    named_models = set(
        re.findall(
            r"case\s+(MB64_CHILD_MODEL_[A-Z0-9_]+)\s*:\s*return\s+\"[a-z0-9_]+\"\s*;",
            manifest,
        )
    )
    for dependency in sorted(dependencies):
        if dependency not in child_models:
            failures.append(f"child-model dependency uses undeclared catalog model {dependency}")
        if dependency not in mapped_models:
            failures.append(f"child-model dependency has no CoopDx model binding: {dependency}")
        if dependency not in named_models:
            failures.append(f"child-model dependency has no diagnostic name: {dependency}")
    for child_model in sorted(child_models - dependencies):
        failures.append(f"child-model catalog entry is never declared by an object: {child_model}")

    for token in (
        "mb64_prepare_child_models_for_type(src->type)",
        "mb64_child_model_extended_id(dependency->model)",
        "mb64_object_matches_declared_child_dependency(obj)",
        "mb64_objects_audit_render_rejection(obj)",
        "mb64_objects_get_render_guard_diagnostics",
        "[MB64_RENDER_GUARD] error=%s",
    ):
        if token not in adapter:
            failures.append(f"MB64 child-model runtime audit missing {token}")
    return failures


def is_exact_mb64_reserved_slot(expected: str | None, actual: str | None) -> bool:
    if expected is None or actual is None:
        return False
    if not actual.startswith("MODEL_MB64_"):
        return False
    return actual.removeprefix("MODEL_MB64_") == expected.removeprefix("MODEL_")


def field_allowed(type_name: str, field: str) -> bool:
    exception = PARITY_EXCEPTIONS.get(type_name)
    return exception is not None and field in exception.fields


def goomba_alias_allowed(type_name: str, expected: str | None, actual: str | None, adapter_source: str) -> bool:
    alias = MB64_GOOMBA_BEHAVIOR_ALIASES.get(type_name)
    if alias is None or (expected, actual) != alias:
        return False
    return (
        "mb64_goomba_size_param_for_type(src->type)" in adapter_source
        and "MB64_OBJECT_TYPE_BIG_GOOMBA" in adapter_source
        and "MB64_OBJECT_TYPE_TINY_GOOMBA" in adapter_source
    )


def koopa_alias_allowed(type_name: str, expected: str | None, actual: str | None, adapter_source: str) -> bool:
    alias = MB64_KOOPA_BEHAVIOR_ALIASES.get(type_name)
    if alias is None or (expected, actual) != alias:
        return False
    return (
        "mb64_koopa_behavior_param_for_type(src->type, src->bparam)" in adapter_source
        and "MB64_OBJECT_TYPE_KOOPA" in adapter_source
    )

def platform_alias_allowed(type_name: str, expected: str | None, actual: str | None, adapter_source: str) -> bool:
    alias = MB64_PLATFORM_BEHAVIOR_ALIASES.get(type_name)
    if alias is None or (expected, actual) != alias:
        return False
    return (
        "mb64_looping_platform_config()" in adapter_source
        and "mb64_objects_platform_on_track_collision(" in adapter_source
        and "mb64_objects_platform_on_track_activate(" in adapter_source
        and "mb64_objects_platform_on_track_speed(" in adapter_source
        and "PLATFORM_ON_TRACK_BP_RETURN_TO_START" in adapter_source
        and "PLATFORM_ON_TRACK_BP_DONT_DISAPPEAR" in adapter_source
    )


def guarded_libmb64_adapter_allowed(
    type_name: str,
    expected: str | None,
    actual: str | None,
    adapter_source: str,
) -> bool:
    guard = GUARDED_LIBMB64_BEHAVIOR_ADAPTERS.get(type_name)
    if guard is None or (expected, actual) != (guard.mb64_behavior, guard.coop_behavior):
        return False
    return all(snippet in adapter_source for snippet in guard.required_snippets)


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
    parser.add_argument("--mb64-api", type=Path)
    parser.add_argument("--coop-adapter", type=Path, required=True)
    parser.add_argument(
        "--report",
        type=Path,
        help="write a TSV report of all explicitly allowed MB64 adapter gaps",
    )
    args = parser.parse_args()

    mb64_specs = parse_mb64_specs(args.mb64_data)
    mb64_api_constants = parse_c_constants(args.mb64_api.read_text()) if args.mb64_api else {}
    coop_adapters = parse_coop_adapters(args.coop_adapter, mb64_api_constants, mb64_specs)
    coop_adapter_source = args.coop_adapter.read_text()
    guard_source = guarded_adapter_source(args.coop_adapter)
    native_model_bindings = parse_native_model_bindings(args.coop_adapter)
    dynamic_model_fallbacks = parse_dynamic_model_fallbacks(args.coop_adapter)
    failures: list[str] = []
    failures.extend(validate_child_model_dependencies(args.coop_adapter))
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
                    exact_reserved_slot = is_exact_mb64_reserved_slot(
                        expected_runtime_model, actual_runtime_model
                    )
                    same_geo_alias = (
                        SAME_GEO_RUNTIME_MODEL_ALIASES.get(expected_runtime_model or "")
                        == actual_runtime_model
                    )
                    if exact_reserved_slot or same_geo_alias:
                        pass
                    else:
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
            if field == "model" and type_name in EXACT_NATIVE_MODEL_TYPES and coop.macro == "MB64_NATIVE_GEO":
                continue
            if field == "model" and type_name in BEHAVIOR_OWNED_MODEL_TYPES:
                continue
            if field == "behavior" and goomba_alias_allowed(type_name, expected, actual, coop_adapter_source):
                continue
            if field == "behavior" and koopa_alias_allowed(type_name, expected, actual, coop_adapter_source):
                continue
            if field == "behavior" and platform_alias_allowed(type_name, expected, actual, coop_adapter_source):
                continue
            if field == "behavior" and guarded_libmb64_adapter_allowed(type_name, expected, actual, guard_source):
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

    used_exceptions = {row.type_name for row in exception_rows}
    unused_exceptions = sorted(set(PARITY_EXCEPTIONS) - used_exceptions)
    for type_name in unused_exceptions:
        failures.append(
            f"{type_name}: stale parity exception, no current report row uses it; "
            "remove the exception or restore the verifier check that needs it"
        )

    static_behavior_standins = {
        row.type_name for row in exception_rows if row.category == "static_behavior_standin"
    }
    runtime_model_fallbacks = {
        row.type_name for row in exception_rows if row.category == "runtime_model_fallback"
    }
    model_only_gaps = {
        row.type_name for row in exception_rows if row.field == "model"
    }
    if len(exception_rows) > MAX_ALLOWED_GAPS:
        failures.append(
            f"MB64 object parity gap budget regressed: {len(exception_rows)} "
            f"allowed gaps exceeds budget {MAX_ALLOWED_GAPS}. Reduce debt or "
            "explicitly lower existing gaps before raising this budget."
        )
    if len(runtime_model_fallbacks) > MAX_RUNTIME_MODEL_FALLBACKS:
        failures.append(
            f"MB64 runtime model fallback budget regressed: "
            f"{len(runtime_model_fallbacks)} fallbacks exceeds budget "
            f"{MAX_RUNTIME_MODEL_FALLBACKS}: {', '.join(sorted(runtime_model_fallbacks))}"
        )
    if len(model_only_gaps) > MAX_MODEL_ONLY_GAPS:
        failures.append(
            f"MB64 model-only gap budget regressed: {len(model_only_gaps)} "
            f"model gaps exceeds budget {MAX_MODEL_ONLY_GAPS}: "
            f"{', '.join(sorted(model_only_gaps))}"
        )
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
