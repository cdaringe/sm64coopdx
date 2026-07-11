#!/usr/bin/env python3
"""Verify packaged MB64 music bytes and their compatible compiled CoopDx bank."""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path


SEQUENCE_NAME = "37_bk_bubblegloop_swamp"
SOURCE_BANK_NAME = "11"
HOST_BANK_FILE = "11.json"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mb64-root", required=True, type=Path)
    parser.add_argument("--coop-root", required=True, type=Path)
    args = parser.parse_args()

    source_sequence = args.mb64_root / "sound" / "sequences" / "us" / f"{SEQUENCE_NAME}.m64"
    packaged_sequence = args.coop_root / "mods" / "mb64-loader" / "sound" / f"{SEQUENCE_NAME}.m64"
    if source_sequence.read_bytes() != packaged_sequence.read_bytes():
        raise SystemExit("packaged Bubblegloop Swamp sequence differs from MB64 source bytes")

    source_bank = args.mb64_root / "sound" / "sound_banks" / f"{SOURCE_BANK_NAME}.json"
    host_bank = args.coop_root / "sound" / "sound_banks" / HOST_BANK_FILE
    if json.loads(source_bank.read_text()) != json.loads(host_bank.read_text()):
        raise SystemExit("CoopDx bank 0x11 differs semantically from MB64 source bank 0x11")

    source_catalog = json.loads((args.mb64_root / "sound" / "sequences.json").read_text())
    source_dependencies = source_catalog.get(SEQUENCE_NAME)
    if source_dependencies != [SOURCE_BANK_NAME]:
        raise SystemExit(
            f"MB64 {SEQUENCE_NAME} dependency changed: expected [{SOURCE_BANK_NAME!r}], got {source_dependencies!r}"
        )

    bank_files = sorted((args.coop_root / "sound" / "sound_banks").glob("*.json"))
    host_bank_id = next((index for index, path in enumerate(bank_files) if path.name == HOST_BANK_FILE), None)
    if host_bank_id is None:
        raise SystemExit(f"missing host music bank {HOST_BANK_FILE}")

    loader = (args.coop_root / "mods" / "mb64-loader" / "main.lua").read_text()
    expected_fragments = (
        "BK_BUBBLEGLOOP_SWAMP = 0x37",
        f"MB64_BUBBLEGLOOP_SWAMP = 0x{host_bank_id:02X}",
        'file = "37_bk_bubblegloop_swamp"',
    )
    missing = [fragment for fragment in expected_fragments if fragment not in loader]
    if missing:
        raise SystemExit(f"Bubblegloop Swamp loader registration mismatch: missing {missing}")
    if not re.search(r"BUBBLEGLOOP_SWAMP\s*=\s*\{[^\n]*seq\s*=\s*sequence\.BK_BUBBLEGLOOP_SWAMP[^\n]*bank\s*=\s*bank\.MB64_BUBBLEGLOOP_SWAMP", loader):
        raise SystemExit("Bubblegloop Swamp registration does not pair its source sequence with source bank 0x11")

    print(
        "[MB64_MUSIC_ASSETS] sequence=0x37 source_bank=0x11 "
        f"host_bank=0x{host_bank_id:02X} bytes={source_sequence.stat().st_size} status=PASS"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
