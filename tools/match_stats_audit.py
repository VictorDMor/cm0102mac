"""MATCH_STATS.CPP's inventory: the ring of match records and its index (0x1029e610..0x102a1064), 12 routines, 2,690 instructions
(.local/rewrites/match_readers/design.md).

- Unit: TOC slots -0x5184..-0x516c (the unit's strings at -0x5174, the default date at -0x517c, the jump table at -0x5178, the
  comparator's transition vector at -0x5180, the rating scale at -0x5184), bounds 0x1029e610 (the constructor; MATCH_SCREENS.CPP's 0x1029e470
  precedes it) to 0x102a1064 (MENUBAR.CPP's 0x102a1070 follows). One jump table (0x1029f320's bctr at 0x1029f49c, ten words at TOC -0x5178),
  one function-pointer entry: the incidents' qsort comparator 0x102a0f80, reached only through its descriptor at 0x108b8cdc (TOC -0x5180),
  which 0x1029f920 loads and passes to QSORT4X 0x10768300. No vtable, tail call or interior entry.
- Owners: the record build (0x1029f920), the store (0x1029eec0), the bucket (0x1029f320), the entry after a match (0x1029e9e0) and the
  comparator are C++ in native/match_stats_routines.inc (MATCH_STATS_ROUTINE routes, MATCH_STATS_DRAFT only runs in the check tools); the other
  seven (the constructor and destructor, the slot query, the record reader, the fixture lookup, the index's load and save) stay generated until
  their own blocks.
- The generator hooks exactly the listed entries (MATCH_STATS_HOOKED).
"""
import re
import struct
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x1029e610, 0x102a1064)
TOC = 0x108bba90
# (entry, end after the final blr, owner): the ends skip the compiler's alignment words.
ROUTINES_WITH_OWNER = (
    (0x1029e610, 0x1029e964, "generated"), (0x1029e970, 0x1029e9d8, "generated"), (0x1029e9e0, 0x1029eb20, "match_stats"),
    (0x1029eb20, 0x1029ec3c, "generated"), (0x1029ec40, 0x1029eebc, "generated"), (0x1029eec0, 0x1029f314, "match_stats"),
    (0x1029f320, 0x1029f5f4, "match_stats"), (0x1029f600, 0x1029f918, "generated"), (0x1029f920, 0x102a07b0, "match_stats"),
    (0x102a07b0, 0x102a0bcc, "generated"), (0x102a0bd0, 0x102a0f7c, "generated"), (0x102a0f80, 0x102a1064, "match_stats"),
)
ROUTINES = tuple((entry, end) for entry, end, _ in ROUTINES_WITH_OWNER)
OWNER = {entry: owner for entry, _, owner in ROUTINES_WITH_OWNER}
END = dict(ROUTINES)
ENTRIES = tuple(END)
# The alignment words the export leaves out inside the constructor and the record build.
UNREACHABLE = frozenset((0x1029e92c, 0x1029fc58))
# The unit's TOC slots, and the one function-pointer entry.
SLOTS = range(-0x5184, -0x516c + 1, 4)
COMPARATOR = 0x102a0f80
COMPARATOR_DESCRIPTOR = 0x108b8cdc  # {code, toc}; TOC -0x5180 holds its address
SWITCH = (0x1029f49c, -0x5178, 10)  # bctr, the table's TOC slot, its words
INCLUDES = ROOT / "native" / "match_stats_routines.inc"
ROUTINE = re.compile(r'MATCH_STATS_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (MATCH_STATS_ROUTINE); with drafts also the MATCH_STATS_DRAFT ones."""
    text = path.read_text() if path.exists() else ""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in ROUTINE.findall(text)
                   if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end or OWNER[entry] != "match_stats":
            raise ValueError(f"match_stats_routines.inc: {entry:x}-{end:x} is not a routine this unit's C++ owns")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A MATCH_STATS routine is listed twice")
    return found


MATCH_STATS_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The entries the generator requires routed (the record build and its callers' five).
REQUIRED = frozenset(entry for entry, owner in OWNER.items() if owner == "match_stats")


def require_match_stats_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows, and the five are routed."""
    routed = {entry for entry, _, _ in rewritten(path)}
    if not REQUIRED <= routed:
        raise ValueError("MATCH_STATS requires the entry after a match, the store, the bucket, the record build and the comparator routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing MATCH_STATS instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"MATCH_STATS routine {entry:x} changed in the export (digest {actual}, match_stats_routines.inc pins {expected})")


def match_stats_hook(address):
    return f"if (try_modern_match_stats(s, 0x{address:x})) return true;"


def require_match_stats_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = match_stats_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in MATCH_STATS_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected MATCH_STATS hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced MATCH_STATS hook at {entry:x}")


def main():
    """Print each routine's owner, digest and instruction count; with --entries the entries alone (cm-world-replay --census)."""
    import sqlite3
    import sys
    if "--entries" in sys.argv:
        print("\n".join(f"0x{entry:x}" for entry in ENTRIES))
        return
    db = sqlite3.connect((ROOT / ".local/current/export/instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    total = 0
    for entry, end in ROUTINES:
        records = routine_records(db, entry, end)
        total += len(records)
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5} {OWNER[entry]}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
