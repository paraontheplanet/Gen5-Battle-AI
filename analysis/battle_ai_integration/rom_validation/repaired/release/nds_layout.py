"""NDS layout and byte-exact copy/restore helpers from the CP05 installer."""

from contextlib import contextmanager
from hashlib import sha256
import json
import mmap
import os
from struct import iter_unpack, unpack_from

CHUNK_SIZE = 4 * 1024 * 1024
RECEIPT_TYPE = "PWT-BATTLE-AI-CANDIDATE-1"
RECEIPT_SUFFIX = ".battle-ai-candidate-restore.json"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return sha256(data).hexdigest()


def crc16(data):
    checksum = 0xFFFF
    for byte in data:
        checksum ^= byte
        for _ in range(8):
            checksum = (checksum >> 1) ^ (0xA001 if checksum & 1 else 0)
    return checksum


def aligned(offset, size=0x200):
    return (offset + size - 1) & -size


def find_file(fnt, path):
    parts = [part.encode("ascii") for part in path.split("/")]
    require(len(fnt) >= 8, "Invalid ROM filename table.")
    num_dirs = unpack_from("<H", fnt, 6)[0]
    require(num_dirs > 0 and 8 * num_dirs <= len(fnt), "Invalid ROM directory count.")
    directory = 0
    for level, part in enumerate(parts):
        require(0 <= directory < num_dirs, "Invalid ROM directory reference.")
        offset, file_id = unpack_from("<IH", fnt, 8 * directory)
        require(8 * num_dirs <= offset < len(fnt), "Invalid ROM filename offset.")
        child = None
        while offset < len(fnt):
            entry = fnt[offset]
            if entry == 0:
                break
            length = entry & 0x7F
            offset += 1
            end = offset + length
            require(length > 0 and end <= len(fnt), "Invalid ROM filename entry.")
            name = fnt[offset:end]
            offset = end
            if entry & 0x80:
                next_directory = unpack_from("<H", fnt, offset)[0] - 0xF000
                offset += 2
                if name == part and level < len(parts) - 1:
                    child = next_directory
                    break
            else:
                if name == part and level == len(parts) - 1:
                    return file_id
                file_id += 1
        require(child is not None, f"Required ROM file is missing: {path}.")
        directory = child
    raise ValueError(f"Required ROM file is missing: {path}.")


class RomLayout:
    def __init__(self, rom):
        self.rom = rom
        require(len(rom) >= 0x200 and rom[12:16] == b"IREO",
                "Expected a Korean Pokémon Black 2 ROM (IREO).")
        self.capacity = (128 * 1024) << rom[0x14]
        require(rom[0x14] <= 15 and len(rom) <= self.capacity, "Invalid ROM capacity.")
        self.used_size = unpack_from("<I", rom, 0x80)[0]
        require(self.used_size <= self.capacity, "Invalid declared ROM used size.")
        require(unpack_from("<H", rom, 0x15E)[0] == crc16(rom[:0x15E]),
                "Input ROM header CRC is invalid.")
        self.arm9_offset, _, _, self.arm9_size = unpack_from("<4I", rom, 0x20)
        self.fnt_offset, fnt_size, self.fat_offset, fat_size, self.y9_offset, y9_size = (
            unpack_from("<6I", rom, 0x40)
        )
        self.fnt = self.read(self.fnt_offset, fnt_size)
        fat = self.read(self.fat_offset, fat_size)
        self.y9 = self.read(self.y9_offset, y9_size)
        require(fat and len(fat) % 8 == 0 and self.y9 and len(self.y9) % 32 == 0,
                "Invalid ROM FAT or ARM9 overlay table.")
        self.files = list(iter_unpack("<II", fat))
        require(all(0 <= start <= end <= len(rom) for start, end in self.files), "Invalid ROM file range.")
        nonempty = sorted((lo, hi) for lo, hi in self.files if lo != hi)
        require(all(hi <= next_lo for (_, hi), (next_lo, _) in zip(nonempty, nonempty[1:])),
                "Overlapping file ranges in ROM FAT.")
        self.rows = {}
        self.row_offsets = {}
        for index, row in enumerate(iter_unpack("<8I", self.y9)):
            ident = row[0]
            require(ident not in self.rows and row[6] < len(self.files), "Invalid overlay row.")
            self.rows[ident] = row
            self.row_offsets[ident] = self.y9_offset + 32 * index
        for ident in (167, 170):
            require(ident in self.rows, f"Missing overlay {ident}.")
        header_size = unpack_from("<I", rom, 0x84)[0]
        self.read(0, header_size)
        self.read(self.arm9_offset, self.arm9_size)
        arm7_offset, _, _, arm7_size = unpack_from("<4I", rom, 0x30)
        self.read(arm7_offset, arm7_size)
        y7_offset, y7_size = unpack_from("<II", rom, 0x58)
        self.read(y7_offset, y7_size)
        banner_offset = unpack_from("<I", rom, 0x68)[0]
        if banner_offset:
            self.read(banner_offset, 0x840)

    def read(self, offset, length):
        require(0 <= offset <= offset + length <= len(self.rom), "A ROM resource points past EOF.")
        return self.rom[offset:offset + length]

    def file_id(self, path):
        ident = find_file(self.fnt, path)
        require(0 <= ident < len(self.files), f"Invalid ROM FAT ID for {path}.")
        return ident

    def resource(self, ident):
        start, end = self.files[ident]
        return self.read(start, end - start)

    def overlay(self, ident):
        row = self.rows[ident]
        data = self.resource(row[6])
        require((row[7] & 0xFFFFFF) == len(data), f"Stored overlay {ident} size differs from y9.")
        return data

    def overlay_row(self, ident):
        return self.read(self.row_offsets[ident], 32)


def check_ram_ranges(rows, new_rows):
    def overlaps(rows, ident):
        active = rows[ident]
        start = active[1]
        end = start + active[2] + active[3]
        return {
            other[0] for other in rows.values()
            if other[0] != ident and other[1] < end and start < other[1] + other[2] + other[3]
        }

    prospective = {**rows, **new_rows}
    for ident in new_rows:
        require(overlaps(prospective, ident) <= overlaps(rows, ident),
                f"R16 overlay {ident} would overlap another live ROM overlay range.")


@contextmanager
def open_rom(path):
    with path.open("rb") as source:
        require(os.fstat(source.fileno()).st_size > 0, "Empty ROM file.")
        with mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as rom:
            yield rom


def copy_prefix(rom, out, size):
    copied = 0
    while copied < size:
        end = min(size, copied + CHUNK_SIZE)
        out.write(rom[copied:end])
        copied = end


def append_padding(out, length):
    chunk = b"\xFF" * min(length, CHUNK_SIZE)
    while length:
        data = chunk[:length]
        out.write(data)
        length -= len(data)


def write_changes(out, writes):
    for offset, content in writes.items():
        out.seek(offset)
        out.write(content)


def restore_path(path):
    return path.with_name(path.name + RECEIPT_SUFFIX)


def restore(patched, output, receipt_path):
    require(not output.exists(), "Output ROM already exists.")
    receipt = json.loads(receipt_path.read_text(encoding="utf-8"))
    require(receipt["format"] == RECEIPT_TYPE, "Invalid battle AI candidate restore receipt.")
    original_size = receipt["input_bytes"]
    require(isinstance(original_size, int) and 0 < original_size <= receipt["output_bytes"],
            "Invalid original ROM size in restore receipt.")
    restored_writes = {}
    previous_end = 0
    for record in receipt["original_bytes"]:
        offset = record["offset"]
        data = bytes.fromhex(record["bytes"])
        require(isinstance(offset, int) and data and previous_end <= offset
                and offset + len(data) <= original_size, "Invalid byte span in restore receipt.")
        restored_writes[offset] = data
        previous_end = offset + len(data)
    created = False
    try:
        with open_rom(patched) as rom:
            require(len(rom) == receipt["output_bytes"] and digest(rom) == receipt["output_sha256"],
                    "This ROM differs from the exact output saved in the battle AI candidate restore receipt.")
            with output.open("xb") as out:
                created = True
                copy_prefix(rom, out, original_size)
                write_changes(out, restored_writes)
                out.flush()
                os.fsync(out.fileno())
        with open_rom(output) as restored:
            result = digest(restored)
            require(result == receipt["input_sha256"], "Exact Emolga checksum verification failed.")
    except BaseException:
        if created:
            output.unlink(missing_ok=True)
        raise
    return {"output": str(output), "sha256": result, "size_bytes": original_size}
