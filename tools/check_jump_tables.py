#!/usr/bin/env python3
"""Verify the target of every recognized switch in the audited export.

Ghidra leaves `bctr` flows empty, so the generator cannot see switch cases.
An unexported case compiles fine and stops the game with "Uncompiled original
address" only when play reaches it. This resolves the compiler's TOC-relative
tables (lwz table,d(r2) / cmplwi bound / lwzx / mtctr / bctr) and checks that
every case target was exported. Add missing targets to discovery_roots.txt.
"""
import argparse
import json
from pathlib import Path
import re
import sqlite3
import struct

AUDITED_EXECUTABLE = "91692f95df17cf851e7c1d6dbdecd0bd0a5809ce1937133e209aee859a6b516b"
TOC = 0x108bba90  # r2 of the audited executable
TABLE_BASE = re.compile(r"lwz (r\d+),(-?0x[0-9a-f]+|0|-?[1-9][0-9]*)\(r2\)")
BOUND = re.compile(r"cmplwi (?:cr0,)?(r\d+),(0x[0-9a-f]+|0|[1-9][0-9]*)")


def preserves_guard(line, index):
    """Non-recording instructions the compiler schedules after the compare."""
    if re.fullmatch(r"(?:lfd|fsub|fdiv|fadd) f\d+,.+|stbx? r\d+,.+", line):
        return True
    if update := re.fullmatch(r"(lwzu|stwu) (r\d+),-?0x[0-9a-f]+\((r\d+)\)", line):
        # Both update RA. Only a load also replaces the data register.
        return update[3] not in (index, "r2") and (update[1] == "stwu" or update[2] not in (index, "r2"))
    write = re.fullmatch(r"(?:add|addi|addze|extsb|extsh|li|lwz|mulhw|mulli|or|rlwimi|rlwinm|srawi) (r\d+),.+", line)
    return bool(write and write[1] not in (index, "r2"))


def table_bound(assembly, address, index):
    # The longest scheduled gap in this executable has eight instructions.
    # Never borrow a bound on another register, even within the short window.
    for distance in range(6, 15):
        line = assembly.get(address - 4 * distance, "")
        if match := BOUND.fullmatch(line):
            bound = int(match[2], 0)
            return bound if match[1] == index and bound <= 0xffff else None
        if not preserves_guard(line, index):
            return None
    return None


def table_cases(assembly, word, address):
    """Return ordered destinations (None per unreadable word), [] for an
    unresolved table dispatch or None for another kind of indirect jump."""
    move, load, scale, base, guard = (assembly.get(address - 4 * k, "") for k in range(1, 6))
    if not (move.startswith("mtspr CTR") and load.startswith("lwzx")):
        return None
    access = re.fullmatch(r"lwzx (r\d+),(r\d+),(r\d+)", load)
    source = TABLE_BASE.fullmatch(base)
    if not access or not source:
        return []
    if guard != "bgtlr":
        branch = re.fullmatch(r"bgt (0x[0-9a-f]+)", guard)
        if not branch:
            return []
        default = int(branch[1], 16)
        if default % 4 or address - 20 <= default <= address:
            return []
    target, base_register, offset = access.groups()
    if move != f"mtspr CTR,{target}" or source[1] != base_register:
        return []
    if shift := re.fullmatch(r"rlwinm (r\d+),(r\d+),0x2,0x0,0x1d", scale):
        if shift[1] != offset:
            return []
        index = shift[2]
    elif address == 0x1020dac0 and scale == "lwz r0,0x130(r1)" and offset == "r0":
        # MATCH_MAN keeps a byte offset in the frame. Its loop advances
        # r21 by one and the saved offset by four in the same back edge.
        if base_register == "r1" or assembly.get(address - 24) != "cmplwi r21,0x6":
            return []
        index = "r21"
    else:
        return []
    # In lwzx, RA=0 denotes a zero base. The table load must not overwrite
    # the index, and the scale must leave the base and TOC intact.
    if base_register in ("r0", "r2", index, offset) or "r2" in (offset, index):
        return []
    bound = table_bound(assembly, address, index)
    if bound is None:
        return []
    table = word((TOC + int(source[2], 0)) & 0xffffffff)
    if table is None:
        return []
    return [word(table + 4 * case) for case in range(bound + 1)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("export", type=Path)
    args = parser.parse_args()
    metadata = json.loads((args.export / "program.json").read_text())
    if metadata["executableSHA256"] != AUDITED_EXECUTABLE:
        raise SystemExit("Jump-table check supports only the audited CM 01/02 Mac executable")
    segments = [(s["address"], (args.export / s["file"]).read_bytes()) for s in metadata["segments"]
                if s.get("initialized") and "file" in s and (args.export / s["file"]).exists()]

    def word(address):
        for start, data in segments:
            if start <= address and address + 4 <= start + len(data):
                return struct.unpack_from(">I", data, address - start)[0]
        return None

    with sqlite3.connect(f"file:{args.export / 'instructions.sqlite'}?mode=ro", uri=True) as db:
        assembly = dict(db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions"))
    resolved = targets = 0
    unresolved = []
    missing = []
    for address, text in assembly.items():
        if text != "bctr":
            continue
        cases = table_cases(assembly, word, address)
        if cases is None:
            continue
        if not cases:
            unresolved.append(address)
            continue
        resolved += 1
        for case, target in enumerate(cases):
            targets += 1
            if target is None or target not in assembly:
                missing.append((address, case, target))
    print(f"Jump tables: {resolved} resolved, {len(unresolved)} not resolvable by pattern, {targets} case targets")
    for address in unresolved:
        print(f"  bctr 0x{address:x} has no verified index, bound or table")
    for address, case, target in missing:
        shown = "unreadable" if target is None else f"0x{target:x}"
        print(f"  bctr 0x{address:x} case {case}: {shown} is not in the export")
    if unresolved:
        raise SystemExit("Unresolved jump-table dispatch in the audited export")
    if missing:
        raise SystemExit(f"{len(missing)} jump-table targets are missing; add them to tools/discovery_roots.txt and re-export")


if __name__ == "__main__":
    main()
