"""FIX_MAN.CPP's inventory: the fixture manager (0x10487ff0..0x1048eb7c), 35 routines, 6,790 instructions.

- Unit: named by its assertion file name, "FIX_MAN.CPP" at +0x37 of its string pool (TOC -0x4798, 0x1083a3d4, which also
  holds "Insert CD", "fixtures_%d.tmp", "CM3_TEMP", the date formats "%d/12/%d".."%d/1/%d", "club_dates.tmp" and
  "check_fixture_legs.tmp"). Its TOC slots are the block -0x47a4..-0x4790: the two jump tables (-0x47a4, 7 cases of
  0x1048ce90; -0x47a0, 11 cases of 0x10489900), a table of ten halfwords (-0x479c), the pool and two Pascal strings
  (-0x4794, -0x4790, read by the constructor's CD check); and the private slots -0x6174 (0x1098d384) and -0x3760 (a word in
  the TOC itself). Every load of them lies in the unit. -0x47a8 and -0x6178 belong to the unit's static initialiser
  0x1048eb80 (the global fixture list at 0x1098d368, constructed with 0x10738c00), which tools/engine_initialization_audit.py
  owns; the unit's routines load -0x6178 too.
- Bounds: FIFA_RANKINGS.CPP ends at 0x10487ff0 (tools/fifa_rankings_audit.py); the static initialiser 0x1048eb80 follows the
  last routine 0x1048eab0, and FRIENDLY.CPP's code starts at 0x1048ebb0. No transition vector names a routine of the unit;
  0x104888f0 and 0x1048c360 make indirect calls through the glue 0x10781320 (a competition's callbacks).
- Words inside routines that nothing reaches (the compiler's alignment no-ops and five dead branches after an unconditional
  branch): UNREACHABLE.
- Owners: the routines native/fix_man_routines*.inc list (one file per block) (FIX_MAN_ROUTINE routes them, FIX_MAN_DRAFT runs them in the check
  tools only); the generator hooks exactly the listed entries (FIX_MAN_HOOKED).
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x10487ff0, 0x1048eb7c)
TOC = 0x108bba90
# (entry, end after the final blr), in address order.
ROUTINES = (
    (0x10487ff0, 0x104883a8), (0x104883b0, 0x10488590), (0x10488590, 0x104888ec), (0x104888f0, 0x10488fec),
    (0x10488ff0, 0x10489274), (0x10489280, 0x104895f4), (0x10489600, 0x10489798), (0x104897a0, 0x104898f8),
    (0x10489900, 0x1048a014), (0x1048a020, 0x1048a138), (0x1048a140, 0x1048a294), (0x1048a2a0, 0x1048a430),
    (0x1048a430, 0x1048a574), (0x1048a580, 0x1048a92c), (0x1048a930, 0x1048ad04), (0x1048ad10, 0x1048ae98),
    (0x1048aea0, 0x1048b174), (0x1048b180, 0x1048b4dc), (0x1048b4e0, 0x1048be9c), (0x1048bea0, 0x1048c358),
    (0x1048c360, 0x1048ce84), (0x1048ce90, 0x1048d420), (0x1048d420, 0x1048d45c), (0x1048d460, 0x1048d644),
    (0x1048d650, 0x1048d8a4), (0x1048d8b0, 0x1048e248), (0x1048e250, 0x1048e274), (0x1048e280, 0x1048e2a8),
    (0x1048e2b0, 0x1048e460), (0x1048e460, 0x1048e58c), (0x1048e590, 0x1048e760), (0x1048e760, 0x1048e894),
    (0x1048e8a0, 0x1048e9ac), (0x1048e9b0, 0x1048eab0), (0x1048eab0, 0x1048eb7c),
)
END = dict(ROUTINES)
ENTRIES = tuple(END)
UNREACHABLE = frozenset((
    0x10488274, 0x10488354, 0x10488474, 0x10488698, 0x10488898, 0x10489044, 0x10489360, 0x10489554, 0x10489e94,
    0x1048a334, 0x1048a720, 0x1048a768, 0x1048aa18, 0x1048af48, 0x1048b03c, 0x1048b280, 0x1048b2a8, 0x1048b634,
    0x1048b754, 0x1048b7a8, 0x1048b7fc, 0x1048bb1c, 0x1048bb20, 0x1048bb74, 0x1048c778, 0x1048d548, 0x1048d5a4,
    0x1048d600, 0x1048d770, 0x1048d838, 0x1048dd3c, 0x1048e198, 0x1048eb5c,
))
# The unit's private TOC slots: the block and the private ones elsewhere.
SLOTS = tuple(range(-0x47a4, -0x4790 + 1, 4)) + (-0x6174, -0x3760)
INCLUDES = ROOT / "native"  # every fix_man_routines*.inc: one per block
ROUTINE = re.compile(r'FIX_MAN_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (FIX_MAN_ROUTINE); with drafts also the FIX_MAN_DRAFT ones."""
    files = sorted(path.glob("fix_man_routines*.inc")) if path.is_dir() else [path]
    text = "".join(f.read_text() for f in files if f.exists())
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in ROUTINE.findall(text)
                   if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end:
            raise ValueError(f"fix_man_routines.inc: {entry:x}-{end:x} is not a FIX_MAN routine")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A FIX_MAN routine is listed twice")
    return found


FIX_MAN_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The entries the generator requires routed: every one (the module is complete).
REQUIRED = frozenset(ENTRIES)


def require_fix_man_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows, and the required ones are routed."""
    routed = {entry for entry, _, _ in rewritten(path)}
    if not REQUIRED <= routed:
        raise ValueError("FIX_MAN requires its finished blocks routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing FIX_MAN instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"FIX_MAN routine {entry:x} changed in the export (digest {actual}, fix_man_routines.inc pins {expected})")


def fix_man_hook(address):
    return f"if (try_modern_fix_man(s, 0x{address:x})) return true;"


def require_fix_man_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = fix_man_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in FIX_MAN_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected FIX_MAN hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced FIX_MAN hook at {entry:x}")


def main():
    """Print each routine's digest, instruction count and owner; with --entries the entries alone (cm-world-replay --census)."""
    import sqlite3
    import sys
    if "--entries" in sys.argv:
        print("\n".join(f"0x{entry:x}" for entry in ENTRIES))
        return
    db = sqlite3.connect((ROOT / ".local/current/export/instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    hooked = set(FIX_MAN_HOOKED)
    total = 0
    for entry, end in ROUTINES:
        records = routine_records(db, entry, end)
        total += len(records)
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5} {'fix_man' if entry in hooked else 'generated'}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
