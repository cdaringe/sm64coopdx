#!/usr/bin/env python3
"""Verify staged MB64 actor assets against the Mario-Builder-64 submodule.

MB64 actor geometry, model display lists, collisions, and animation value
tables are target-side N64/GBI C assets. They are not link-compatible with the
host libmb64.a parser archive, so CoopDx stages the target sources it needs and
binds them into its actor groups. This check keeps Mario-Builder-64 as the
source of truth: files must match byte-for-byte unless the CoopDx adaptation is
named here and normalized below.

Renamed MB64 actor PNGs are intentionally not staged. CoopDx builds their target
texture .inc.c files directly from Mario-Builder-64 so binary source assets keep
single ownership in the MB64 tree.
"""

from __future__ import annotations

import argparse
import difflib
import importlib.util
import re
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class AssetRule:
    path: str
    source_path: str | None = None
    mode: str = "verbatim"


@dataclass(frozen=True)
class ActorRoot:
    coop_path: str
    mb64_path: str | None = None
    mode: str = "verbatim"


@dataclass(frozen=True)
class ActorManifest:
    path: Path
    actor_roots: tuple[ActorRoot, ...]
    extra_asset_rules: tuple[AssetRule, ...]


MB64_BINDING_FILES: tuple[str, ...] = (
    "actors/group2.c",
    "actors/group2_geo.c",
    "actors/group2.h",
    "actors/mb64_maker.c",
)

MB64_ACTOR_MANIFEST = Path("libmb64/mb64_coopdx_actor_assets.tsv")

ADAPTATION_MODES: dict[str, str] = {
    "actors/chicken/anims/anim_ArmatureAction.inc.c": "coopdx-animation-abi",
    "actors/metalstar/model.inc.c": "metalstar-coopdx-symbols",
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
    ".png",
)

EXTERNAL_MB64_TEXTURE_ROOTS = (
    "actors/mb64_coin/",
    "actors/mb64_penguin/",
    "actors/mb64_toad/",
    "actors/mb64_ukiki/",
)


def read_text(path: Path) -> str:
    try:
        return path.read_text()
    except FileNotFoundError:
        raise SystemExit(f"missing asset file: {path}") from None


def read_bytes(path: Path) -> bytes:
    try:
        return path.read_bytes()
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


def parse_manifest_path(value: str, manifest_path: Path, line_number: int, field: str) -> str | None:
    if value == "":
        return None
    path = Path(value)
    if path.is_absolute() or ".." in path.parts:
        raise SystemExit(f"{manifest_path}:{line_number}: invalid {field}: {value}")
    return value


def read_actor_manifest(mb64_root: Path) -> ActorManifest:
    path = mb64_root / MB64_ACTOR_MANIFEST
    actor_roots: list[ActorRoot] = []
    extra_asset_rules: list[AssetRule] = []
    for line_number, raw_line in enumerate(read_text(path).splitlines(), start=1):
        line = raw_line.strip()
        if line == "" or line.startswith("#"):
            continue
        fields = raw_line.split("\t")
        if len(fields) != 4:
            raise SystemExit(f"{path}:{line_number}: expected 4 tab-separated fields")
        record_type, coop_path_field, mb64_path_field, mode_field = fields
        coop_path = parse_manifest_path(coop_path_field, path, line_number, "coop_path")
        mb64_path = parse_manifest_path(mb64_path_field, path, line_number, "mb64_path")
        mode = mode_field or "verbatim"
        if coop_path is None:
            raise SystemExit(f"{path}:{line_number}: coop_path is required")
        if record_type == "actor-root":
            actor_roots.append(ActorRoot(coop_path, mb64_path, mode))
        elif record_type == "extra-asset":
            if mb64_path is None:
                raise SystemExit(f"{path}:{line_number}: extra-asset requires mb64_path")
            extra_asset_rules.append(AssetRule(coop_path, mb64_path, mode))
        else:
            raise SystemExit(f"{path}:{line_number}: unknown record type: {record_type}")
    if not actor_roots:
        raise SystemExit(f"{path}: no actor-root records found")
    return ActorManifest(path, tuple(actor_roots), tuple(extra_asset_rules))


def discover_asset_rules(mb64_root: Path, coop_root: Path, actor_roots: tuple[ActorRoot, ...]) -> list[AssetRule]:
    rules: list[AssetRule] = []
    bound_dirs = parse_bound_actor_dirs(coop_root)
    for actor_root in actor_roots:
        actor_dir = actor_root.coop_path
        if actor_dir not in bound_dirs:
            raise SystemExit(f"configured MB64 actor root is not bound by CoopDx actor sources: {actor_dir}")
        mb64_dir = mb64_root / (actor_root.mb64_path or actor_dir)
        if not mb64_dir.is_dir():
            raise SystemExit(f"bound MB64 actor dir is missing in Mario-Builder-64: {actor_root.mb64_path or actor_dir}")
        for mb64_file in sorted(p for p in mb64_dir.rglob("*") if p.is_file()):
            if mb64_file.suffix not in ACTOR_ASSET_SUFFIXES:
                continue
            source_rel = mb64_file.relative_to(mb64_root).as_posix()
            rel = source_rel
            if actor_root.mb64_path:
                rel = actor_root.coop_path + source_rel.removeprefix(actor_root.mb64_path)
            mode = ADAPTATION_MODES.get(rel, actor_root.mode)
            rules.append(AssetRule(rel, source_rel, mode))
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
    if mode == "renamed-root":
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
    if mode == "metalstar-coopdx-symbols":
        return text
    raise SystemExit(f"unknown asset parity mode: {mode}")


def normalize_renamed_root_text(text: str, source_path: str, coop_path: str) -> str:
    source_dir = source_path.rsplit("/", 1)[0]
    coop_dir = coop_path.rsplit("/", 1)[0]
    return text.replace(f'include "{source_dir}/', f'include "{coop_dir}/')


def normalize_metalstar_coopdx_text(text: str, source_path: str) -> str:
    text = text.replace("actors/star/custom_metalstartex.rgba16.inc.c", "actors/metalstar/custom_metalstartex.rgba16.inc.c")
    text = text.replace("actors/star/star_eye.rgba16.inc.c", "actors/metalstar/star_eye.rgba16.inc.c")
    if source_path == "actors/metalstar/model.inc.c":
        text = text.replace("star_seg3_vertex_body", "star_seg3_vertex_0302B6F0")
        text = text.replace("star_seg3_sub_dl_body", "star_seg3_dl_0302B7B0")
        text = text.replace("metalstar_seg3_dl_0302B7B0", "metalstar_seg3_sub_dl_body")
        text = text.replace("star_seg3_vertex_eyes", "star_seg3_vertex_0302B920")
        text = text.replace("star_seg3_sub_dl_eyes", "star_seg3_dl_0302B9C0")
        text = text.replace("metalstar_seg3_dl_0302B9C0", "metalstar_seg3_sub_dl_eyes")
    return text


def is_external_mb64_texture(rule: AssetRule) -> bool:
    return (
        rule.path.endswith(".png")
        and rule.mode == "renamed-root"
        and any(rule.path.startswith(root) for root in EXTERNAL_MB64_TEXTURE_ROOTS)
    )


def load_actor_exporter(mb64_root: Path):
    path = mb64_root / "libmb64/export_coopdx_actor_assets.py"
    spec = importlib.util.spec_from_file_location("mb64_actor_exporter", path)
    if spec is None or spec.loader is None:
        raise SystemExit(f"could not load MB64 actor exporter: {path}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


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

    exporter = load_actor_exporter(args.mb64_root)
    manifest = read_actor_manifest(args.mb64_root)
    rules = discover_asset_rules(args.mb64_root, args.coop_root, manifest.actor_roots)
    rules.extend(manifest.extra_asset_rules)
    if args.print_deps:
        deps = [manifest.path]
        deps.extend(args.coop_root / path for path in MB64_BINDING_FILES)
        for rule in rules:
            deps.append(args.mb64_root / (rule.source_path or rule.path))
            if not is_external_mb64_texture(rule):
                deps.append(args.coop_root / rule.path)
        print(" ".join(str(path) for path in deps))
        return 0

    failures = 0
    for rule in rules:
        source_path = rule.source_path or rule.path
        mb64_path = args.mb64_root / source_path
        coop_path = args.coop_root / rule.path
        if is_external_mb64_texture(rule):
            if not mb64_path.is_file():
                failures += 1
                print(f"missing MB64-owned actor texture: {source_path}", file=sys.stderr)
            if coop_path.exists():
                failures += 1
                print(f"unexpected staged MB64 actor texture duplicate: {rule.path}", file=sys.stderr)
            continue
        if coop_path.suffix == ".png":
            if read_bytes(mb64_path) == read_bytes(coop_path):
                continue
            failures += 1
            print(f"MB64 actor binary asset drift: {rule.path} ({rule.mode})", file=sys.stderr)
            continue
        expected_text = exporter.adapt_text(
            read_text(mb64_path), Path(source_path), Path(rule.path), rule.mode
        )
        coop_text = read_text(coop_path)
        if expected_text == coop_text:
            continue
        failures += 1
        print(f"MB64 actor asset drift: {rule.path} ({rule.mode})", file=sys.stderr)
        diff = difflib.unified_diff(
            expected_text.splitlines(),
            coop_text.splitlines(),
            fromfile=f"MB64/{source_path}",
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
