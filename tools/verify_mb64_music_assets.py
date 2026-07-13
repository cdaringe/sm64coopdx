#!/usr/bin/env python3
"""Verify packaged MB64 music bytes and their compatible compiled CoopDx banks."""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path


MUSIC_ASSETS = (
    {
        "label": "Red-Hot Reservoir",
        "sequence_name": "28_redhot",
        "source_bank": "19",
        "host_bank_file": "19.json",
        "sequence_fragment": "RED_HOT_RESERVOIR = 0x28",
        "bank_fragment": "MB64_RED_HOT_RESERVOIR",
        "registration": "RED_HOT_RESERVOIR",
    },
    {
        "label": "Bubblegloop Swamp",
        "sequence_name": "37_bk_bubblegloop_swamp",
        "source_bank": "11",
        "host_bank_file": "11.json",
        "sequence_fragment": "BK_BUBBLEGLOOP_SWAMP = 0x37",
        "bank_fragment": "MB64_BUBBLEGLOOP_SWAMP",
        "registration": "BUBBLEGLOOP_SWAMP",
    },
    {
        "label": "Forever Forest",
        "sequence_name": "72_pm_forever_forest",
        "source_bank": "25",
        "host_bank_file": "25.json",
        "sequence_fragment": "PM_FOREVER_FOREST = 0x72",
        "bank_fragment": "MB64_FOREVER_FOREST",
        "registration": "FOREVER_FOREST",
        "used_instruments": (0, 3, 4, 7, 12),
    },
)


def verify_bank_compatibility(
    asset: dict[str, object],
    source_sequence: Path,
    source_bank: dict[str, object],
    host_bank: dict[str, object],
    decoder: Path,
) -> None:
    used_instruments = asset.get("used_instruments")
    if used_instruments is None:
        if source_bank != host_bank:
            raise SystemExit(
                f"CoopDx bank {asset['host_bank_file']} differs semantically from "
                f"MB64 source bank {asset['source_bank']}"
            )
        return

    decoded = subprocess.run(
        [sys.executable, str(decoder), str(source_sequence)],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    decoded_instruments = tuple(sorted({int(value) for value in re.findall(r"chan_setinstr\s+(\d+)", decoded)}))
    if decoded_instruments != used_instruments:
        raise SystemExit(
            f"{asset['label']} instrument reachability changed: "
            f"expected {used_instruments}, got {decoded_instruments}"
        )

    for instrument_index in used_instruments:
        source_name = source_bank["instrument_list"][instrument_index]
        host_name = host_bank["instrument_list"][instrument_index]
        if source_name != host_name:
            raise SystemExit(
                f"{asset['label']} instrument {instrument_index} name differs: "
                f"source={source_name!r} host={host_name!r}"
            )
        source_instrument = source_bank["instruments"][source_name]
        host_instrument = host_bank["instruments"][host_name]
        if source_instrument != host_instrument:
            raise SystemExit(f"{asset['label']} instrument {instrument_index} definition differs")
        envelope_name = source_instrument["envelope"]
        if source_bank["envelopes"][envelope_name] != host_bank["envelopes"][envelope_name]:
            raise SystemExit(f"{asset['label']} instrument {instrument_index} envelope differs")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mb64-root", required=True, type=Path)
    parser.add_argument("--coop-root", required=True, type=Path)
    args = parser.parse_args()

    source_catalog = json.loads((args.mb64_root / "sound" / "sequences.json").read_text())
    bank_files = sorted((args.coop_root / "sound" / "sound_banks").glob("*.json"))
    loader = (args.coop_root / "mods" / "mb64-loader" / "main.lua").read_text()
    decoder = args.coop_root / "tools" / "seq_decoder.py"
    receipts = []
    for asset in MUSIC_ASSETS:
        sequence_name = asset["sequence_name"]
        source_bank_name = asset["source_bank"]
        host_bank_file = asset["host_bank_file"]
        source_sequence = args.mb64_root / "sound" / "sequences" / "us" / f"{sequence_name}.m64"
        packaged_sequence = args.coop_root / "mods" / "mb64-loader" / "sound" / f"{sequence_name}.m64"
        if source_sequence.read_bytes() != packaged_sequence.read_bytes():
            raise SystemExit(f"packaged {asset['label']} sequence differs from MB64 source bytes")

        source_bank = args.mb64_root / "sound" / "sound_banks" / f"{source_bank_name}.json"
        host_bank = args.coop_root / "sound" / "sound_banks" / host_bank_file
        source_bank_data = json.loads(source_bank.read_text())
        host_bank_data = json.loads(host_bank.read_text())
        verify_bank_compatibility(asset, source_sequence, source_bank_data, host_bank_data, decoder)

        source_dependencies = source_catalog.get(sequence_name)
        if source_dependencies != [source_bank_name]:
            raise SystemExit(
                f"MB64 {sequence_name} dependency changed: expected [{source_bank_name!r}], got {source_dependencies!r}"
            )

        host_bank_id = next((index for index, path in enumerate(bank_files) if path.name == host_bank_file), None)
        if host_bank_id is None:
            raise SystemExit(f"missing host music bank {host_bank_file}")
        expected_fragments = (
            asset["sequence_fragment"],
            f"{asset['bank_fragment']} = 0x{host_bank_id:02X}",
            f'file = "{sequence_name}"',
        )
        missing = [fragment for fragment in expected_fragments if fragment not in loader]
        if missing:
            raise SystemExit(f"{asset['label']} loader registration mismatch: missing {missing}")
        registration_pattern = (
            rf"{asset['registration']}\s*=\s*\{{[^\n]*"
            rf"bank\s*=\s*bank\.{asset['bank_fragment']}"
        )
        if not re.search(registration_pattern, loader):
            raise SystemExit(f"{asset['label']} registration does not use its verified source bank")
        receipts.append(
            f"{sequence_name}=0x{int(sequence_name[:2], 16):02X}/"
            f"source-bank-0x{int(source_bank_name, 16):02X}/host-bank-0x{host_bank_id:02X}/"
            f"{source_sequence.stat().st_size}-bytes"
        )

    print(f"[MB64_MUSIC_ASSETS] {'; '.join(receipts)} status=PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
