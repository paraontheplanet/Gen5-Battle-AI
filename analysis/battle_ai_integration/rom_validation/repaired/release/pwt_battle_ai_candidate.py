"""Apply the internal PWT AI integration candidate to a recognized Korean R16 build."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
from struct import error as StructError, pack, pack_into, unpack, unpack_from

from nds_layout import (
    RECEIPT_TYPE, RomLayout, aligned, append_padding, check_ram_ranges, copy_prefix,
    crc16, digest, open_rom, require, restore, restore_path, write_changes,
)

PACKAGE = Path(__file__).resolve().parent
READY = "R16 Emolga: ready for battle AI candidate"
INSTALLED = "R16 Emolga: battle AI candidate already applied"


@dataclass
class Plan:
    status: str
    size: int
    writes: dict[int, bytes]
    sets_extent: tuple[int, int]


def inspect_rom(rom, config, payload):
    layout = RomLayout(rom)
    require(digest(layout.read(layout.arm9_offset, layout.arm9_size)) == config["arm9_sha256"],
            "ARM9 differs from the verified R16 Emolga input.")
    require(layout.overlay_row(167) == bytes.fromhex(config["overlay167_y9"])
            and digest(layout.overlay(167)) == config["overlay167_sha256"],
            "Overlay 167 differs from R16 Emolga with Slush Rush.")
    row = layout.overlay_row(170)
    fingerprint = digest(layout.overlay(170))
    new_row = bytes.fromhex(config["patched170_y9"])
    sets_id = layout.file_id("a/2/5/6")
    file_id = layout.rows[170][6]
    require(file_id != sets_id and all(ident == 170 or value[6] != file_id
                                      for ident, value in layout.rows.items()),
            "Overlay 170 shares a FAT entry with another resource.")
    sets_extent = layout.files[sets_id]
    if row == new_row and fingerprint == config["patched170_sha256"]:
        return Plan(INSTALLED, len(rom), {}, sets_extent)
    require(any(row == bytes.fromhex(source["y9"]) and fingerprint == source["sha256"]
                for source in config["source170"]),
            f"Overlay 170 differs from both supported R16 bases (SHA-256 {fingerprint}).")

    target = unpack("<8I", new_row)
    require((target[0], target[1], *target[3:7]) ==
            (170, layout.rows[170][1], *layout.rows[170][3:7])
            and target[7] >> 24 == layout.rows[170][7] >> 24
            and len(payload) == target[7] & 0xFFFFFF
            and digest(payload) == config["patched170_sha256"], "Invalid overlay 170 payload.")
    check_ram_ranges(layout.rows, {170: target})
    # The uploaded game is trimmed: its physical EOF precedes the recorded
    # used-size field. An otherwise identical overlay placed after that gap
    # failed to load in both DeSmuME and melonDS on this image.
    start = aligned(len(rom))
    end = start + len(payload)
    output_size = aligned(end)
    recorded_size = max(layout.used_size, output_size)
    require(recorded_size <= min(layout.capacity, 0xFFFFFFFF),
            "The overlay does not fit within the declared ROM capacity.")

    header = bytearray(rom[:0x160])
    pack_into("<I", header, 0x80, recorded_size)
    pack_into("<H", header, 0x15E, crc16(header[:0x15E]))
    metadata = {
        0x80: bytes(header[0x80:0x84]),
        0x15E: bytes(header[0x15E:0x160]),
        layout.fat_offset + 8 * file_id: pack("<II", start, end),
        layout.row_offsets[170]: new_row,
    }
    ordered = sorted(metadata.items())
    require(all(a + len(data) <= b for (a, data), (b, _) in zip(ordered, ordered[1:])),
            "ROM metadata ranges overlap.")
    for offset, data in ordered:
        limit = offset + len(data)
        require(limit <= len(rom) and all(hi <= offset or limit <= lo
                                         for lo, hi in layout.files if lo < hi),
                "A metadata write would overlap an existing ROM file.")
    return Plan(READY, output_size, {**dict(ordered), start: payload}, sets_extent)


def report(plan, rom):
    start, end = plan.sets_extent
    return {"input_size_bytes": len(rom), "output_size_bytes": plan.size,
            "a256_sha256": digest(rom[start:end])}


def apply(source, output, config, payload):
    receipt_path = restore_path(output)
    require(not output.exists() and not receipt_path.exists(),
            "Output ROM or restore receipt already exists.")
    owned = []
    try:
        with open_rom(source) as rom:
            plan = inspect_rom(rom, config, payload)
            require(plan.status == READY, "Battle AI candidate is already applied.")
            values = report(plan, rom)
            original_size = len(rom)
            original_digest = digest(rom)
            original_bytes = [
                {"offset": offset, "bytes": rom[offset:offset + len(data)].hex()}
                for offset, data in plan.writes.items() if offset < original_size
            ]
            with output.open("xb") as out:
                owned.append(output)
                copy_prefix(rom, out, original_size)
            with open_rom(output) as copied:
                require(digest(copied) == original_digest, "The source changed during the copy.")
        with output.open("r+b") as out:
            out.seek(original_size)
            append_padding(out, plan.size - original_size)
            write_changes(out, plan.writes)
            out.flush()
            os.fsync(out.fileno())
        with open_rom(output) as installed:
            verified = inspect_rom(installed, config, payload)
            require(verified.status == INSTALLED and verified.size == plan.size
                    and verified.sets_extent == plan.sets_extent
                    and report(verified, installed)["a256_sha256"] == values["a256_sha256"],
                    "The output or preserved a256 failed verification.")
            output_digest = digest(installed)
        receipt = {"format": RECEIPT_TYPE, "input_bytes": original_size, "input_sha256": original_digest,
                   "output_bytes": plan.size, "output_sha256": output_digest,
                   "original_bytes": original_bytes}
        with receipt_path.open("x", encoding="utf-8") as out:
            owned.append(receipt_path)
            json.dump(receipt, out, indent=2)
            out.write("\n")
            out.flush()
            os.fsync(out.fileno())
    except BaseException:
        for path in reversed(owned):
            path.unlink(missing_ok=True)
        raise
    return {**values, "output": str(output), "sha256": output_digest,
            "restore_receipt": str(receipt_path)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("check", "apply", "restore"):
        command = commands.add_parser(name)
        command.add_argument("rom", type=Path)
        if name != "check":
            command.add_argument("output", type=Path)
        if name == "restore":
            command.add_argument("--receipt", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "restore":
            status = "PASS exact original ROM restore"
            values = restore(args.rom, args.output, args.receipt or restore_path(args.rom))
        else:
            config = json.loads((PACKAGE / "payload.json").read_text(encoding="utf-8"))
            payload = (PACKAGE / "overlay170.nds.bin").read_bytes()
            if args.command == "check":
                with open_rom(args.rom) as rom:
                    plan = inspect_rom(rom, config, payload)
                    status, values = plan.status, report(plan, rom)
            else:
                status = "PASS battle AI candidate"
                values = apply(args.rom, args.output, config, payload)
        print(status)
        print(json.dumps(values, indent=2))
    except (OSError, ValueError, IndexError, KeyError, TypeError, StructError) as error:
        parser.exit(1, f"ERROR {error}\n")


if __name__ == "__main__":
    main()
