"""MATCH_OFFICIAL.CPP's inventory: the match's referee object (0x1021b010..0x10223894), 10 routines, 8,725 instructions
(.local/rewrites/match_readers/design.md).

- Unit: TOC slots -0x5270..-0x5264 (the doubles of the unit's copy of Random at -0x5264), bounds 0x1021b010 (the clear constructor;
  MATCH_MAN.CPP ends there) to 0x10223894 (MATCH_PL.CPP's 0x102238a0 follows). No vtable, jump table (but 0x1021c260's 98-word table at
  TOC -0x526c), tail call or interior entry.
- Owners: all ten routines are C++ in native/match_official_routines.inc (MATCH_OFFICIAL_ROUTINE routes, MATCH_OFFICIAL_DRAFT only runs in
  the check tools): the referee object's (the clear and the ordinary constructor, the unit's Random, the destructor, the foul or
  advantage decision, the foul judgement 0x1021c260 and the offside call 0x10222290) and the three discipline routines 0x1021bec0,
  0x10221e00 and 0x10223100, which took over (block 8, 2026-12-04) from the older match_discipline builder owners. Those builders still
  build for their own checker; the generator skips their hooks at these three entries (compile_recomp.MATCH_OFFICIAL_TAKEOVERS).
- The generator hooks exactly the listed entries (MATCH_OFFICIAL_HOOKED).
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x1021b010, 0x10223894)
# (entry, end after the final blr, owner): the ends skip the compiler's alignment words.
ROUTINES_WITH_OWNER = (
    (0x1021b010, 0x1021b020, "match_official"), (0x1021b020, 0x1021b29c, "match_official"), (0x1021b2a0, 0x1021b818, "match_official"),
    (0x1021b820, 0x1021b85c, "match_official"), (0x1021b860, 0x1021beb4, "match_official"),
    (0x1021bec0, 0x1021c254, "match_official"), (0x1021c260, 0x10221e00, "match_official"), (0x10221e00, 0x10222290, "match_official"),
    (0x10222290, 0x10223100, "match_official"), (0x10223100, 0x10223894, "match_official"),
)
ROUTINES = tuple((entry, end) for entry, end, _ in ROUTINES_WITH_OWNER)
OWNER = {entry: owner for entry, _, owner in ROUTINES_WITH_OWNER}
END = dict(ROUTINES)
ENTRIES = tuple(END)
# The alignment words the export leaves out inside 0x10222290.
UNREACHABLE = frozenset((0x10222b08, 0x10223044))
INCLUDES = ROOT / "native" / "match_official_routines.inc"
ROUTINE = re.compile(r'MATCH_OFFICIAL_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (MATCH_OFFICIAL_ROUTINE); with drafts also the MATCH_OFFICIAL_DRAFT ones."""
    text = path.read_text() if path.exists() else ""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in ROUTINE.findall(text)
                   if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end or OWNER[entry] != "match_official":
            raise ValueError(f"match_official_routines.inc: {entry:x}-{end:x} is not a routine this unit's C++ owns")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A MATCH_OFFICIAL routine is listed twice")
    return found


MATCH_OFFICIAL_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The entries the generator requires routed: all ten.
REQUIRED = frozenset(entry for entry, owner in OWNER.items() if owner == "match_official")


def require_match_official_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows, and all ten are routed."""
    routed = {entry for entry, _, _ in rewritten(path)}
    if not REQUIRED <= routed:
        raise ValueError("MATCH_OFFICIAL requires all ten entries routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing MATCH_OFFICIAL instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"MATCH_OFFICIAL routine {entry:x} changed in the export (digest {actual}, match_official_routines.inc pins {expected})")


def match_official_hook(address):
    return f"if (try_modern_match_official(s, 0x{address:x})) return true;"


def require_match_official_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = match_official_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in MATCH_OFFICIAL_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected MATCH_OFFICIAL hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced MATCH_OFFICIAL hook at {entry:x}")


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
