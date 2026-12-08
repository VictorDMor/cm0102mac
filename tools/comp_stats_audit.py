"""COMP_STATS.CPP's inventory: a competition's statistics object (0x104533a0..0x10462b78), 68 routines, 15,744 instructions.

- Unit: named by its assertion file name, "COMP_STATS.CPP" at +0x22 of its string pool (TOC -0x4984, 0x1082ea3c, which also
  holds "comp records history.tmp" and "comp_stats.out"). Its TOC slots are the block -0x49bc..-0x4984 (pool, the constants
  -0x4988 (singles -1, 0, 35, 100) and -0x498c (doubles 65535, the two integer biases, -1, 0.5, 100, 1.5), the descriptor of
  0x10462a30 at -0x4990 and the jump tables) and the private slots -0x3778..-0x3770 (small data: -0x3770 holds the object the
  comparators read) and -0x6194/-0x6198 (the comparators' descriptors); every load of them lies in the unit. The neighbours'
  blocks: COMP_UTIL.CPP's starts at -0x4980.
- Bounds: COMP.CPP's routine 0x10453390 precedes 0x104533a0. The last routine proven ours is 0x10462a40 (it loads the
  constants -0x498c); 0x10462a30, a four-instruction comparator of the first words, is ours too: its descriptor sits at the
  end of the unit's run and only our code loads its slot -0x4990 (0x104571c8, 0x10457220; tools/comp_util_audit.py). Not
  decided here: 0x10462b80 (84 instructions, no slot, no assertion, callers in CLUB_SCREENS, PLAYER_SEARCH, PRINTOUTS and
  RECORD_UTILS), which tools/comp_util_audit.py records as AMBIGUOUS_NEIGHBOUR before COMP_UTIL.CPP's 0x10462cd0 and,
  since 2026-12-08, claims (CLAIMED).
- Words inside routines that nothing reaches (the compiler's alignment no-ops after an unconditional branch): 0x104543c4,
  0x10454748 and 0x104628ac.
- Owners: the routines native/comp_stats_routines.inc lists (COMP_STATS_ROUTINE routes them, COMP_STATS_DRAFT runs them in
  the check tools only); the generator hooks exactly the listed entries (COMP_STATS_HOOKED). Routed: block 1, the statistic
  values of club and player rows (0x10457dc0, 0x10458340), the statistics of a record (0x10457d00, 0x10458280), the
  lookups (0x10459b50, 0x10459cb0), the comparators (0x10460e70, 0x10460f50) and the leaders (0x10461530, 0x104615e0).
  Block 2a: what a result changes (0x10456290, 0x1045a7f0, 0x10461390), new rows (0x10460b60, 0x10460ce0, 0x104571f0,
  0x10457490), a match's totals (0x10457540) and the records' news (0x104573c0, 0x10461800, 0x10462020).
  Block 3a: the lifecycle (constructor 0x104533a0, destructor 0x104536c0, reset 0x104564a0), the 22 record copies
  0x10456750..0x10456f10, the history table 0x10456f30, the cleared record block 0x104616f0, the comparator 0x10462a30.
  Block 3b: the persistence routines (the history export 0x1045ec10, a history row's copy 0x1045efd0, the load 0x1045f6a0
  and the save 0x10460230).
  Block 2b: the result update 0x104537b0 (a competition's statistics after one match result).
  Block 4a: the tables other modules read (club table 0x10459db0 with its group copy 0x1045a060, player table 0x1045a0a0
  with its person class 0x10462a40, the chain's club bytes 0x10462870) and the news text 0x1045c9e0.
  Block 4b: the screens' and printouts' texts (titles 0x10457800, 0x10457a80, 0x1045a3c0, 0x1045a510; statistic texts
  0x10458c10, 0x104591e0; the record text 0x1045a8a0 and its teller 0x1045a9d0).
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x104533a0, 0x10462b78)
TOC = 0x108bba90
# (entry, end after the final blr), in address order.
ROUTINES = (
    (0x104533a0, 0x104536bc), (0x104536c0, 0x104537a8), (0x104537b0, 0x10456290), (0x10456290, 0x1045649c),
    (0x104564a0, 0x1045674c), (0x10456750, 0x10456804), (0x10456810, 0x104568c4), (0x104568d0, 0x1045692c),
    (0x10456930, 0x10456984), (0x10456990, 0x104569ec), (0x104569f0, 0x10456a44), (0x10456a50, 0x10456af4),
    (0x10456b00, 0x10456b54), (0x10456b60, 0x10456ba4), (0x10456bb0, 0x10456bf4), (0x10456c00, 0x10456c44),
    (0x10456c50, 0x10456c94), (0x10456ca0, 0x10456d04), (0x10456d10, 0x10456d74), (0x10456d80, 0x10456d9c),
    (0x10456da0, 0x10456e0c), (0x10456e10, 0x10456e7c), (0x10456e80, 0x10456ea4), (0x10456eb0, 0x10456ecc),
    (0x10456ed0, 0x10456eec), (0x10456ef0, 0x10456f0c), (0x10456f10, 0x10456f24), (0x10456f30, 0x104571f0),
    (0x104571f0, 0x104573b8), (0x104573c0, 0x10457490), (0x10457490, 0x10457540), (0x10457540, 0x104577f8),
    (0x10457800, 0x10457a78), (0x10457a80, 0x10457cf8), (0x10457d00, 0x10457dbc), (0x10457dc0, 0x10458274),
    (0x10458280, 0x1045833c), (0x10458340, 0x10458c04), (0x10458c10, 0x104591e0), (0x104591e0, 0x10459b50),
    (0x10459b50, 0x10459ca4), (0x10459cb0, 0x10459db0), (0x10459db0, 0x1045a05c), (0x1045a060, 0x1045a09c),
    (0x1045a0a0, 0x1045a3b8), (0x1045a3c0, 0x1045a508), (0x1045a510, 0x1045a7ec), (0x1045a7f0, 0x1045a8a0),
    (0x1045a8a0, 0x1045a9c4), (0x1045a9d0, 0x1045c9d4), (0x1045c9e0, 0x1045ec0c), (0x1045ec10, 0x1045efcc),
    (0x1045efd0, 0x1045f694), (0x1045f6a0, 0x10460230), (0x10460230, 0x10460b58), (0x10460b60, 0x10460ce0),
    (0x10460ce0, 0x10460e64), (0x10460e70, 0x10460f50), (0x10460f50, 0x10461384), (0x10461390, 0x10461524),
    (0x10461530, 0x104615d8), (0x104615e0, 0x104616e8), (0x104616f0, 0x104617f4), (0x10461800, 0x10462018),
    (0x10462020, 0x1046286c), (0x10462870, 0x10462a28), (0x10462a30, 0x10462a40), (0x10462a40, 0x10462b78),
)
END = dict(ROUTINES)
ENTRIES = tuple(END)
UNREACHABLE = frozenset((0x104543c4, 0x10454748, 0x104628ac))
# The unit's TOC slots: the block and the private ones elsewhere.
SLOTS = tuple(range(-0x49bc, -0x4984 + 1, 4)) + (-0x3778, -0x3774, -0x3770, -0x6198, -0x6194)
INCLUDES = ROOT / "native" / "comp_stats_routines.inc"
ROUTINE = re.compile(r'COMP_STATS_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (COMP_STATS_ROUTINE); with drafts also the COMP_STATS_DRAFT ones."""
    text = path.read_text() if path.exists() else ""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in ROUTINE.findall(text)
                   if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end:
            raise ValueError(f"comp_stats_routines.inc: {entry:x}-{end:x} is not a COMP_STATS routine")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A COMP_STATS routine is listed twice")
    return found


COMP_STATS_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The entries the generator requires routed (grows with each block).
REQUIRED = frozenset((
    0x104533a0, 0x104536c0, 0x10456290, 0x104564a0, 0x10456750, 0x10456810, 0x104568d0, 0x10456930,
    0x10456990, 0x104569f0, 0x10456a50, 0x10456b00, 0x10456b60, 0x10456bb0, 0x10456c00, 0x10456c50,
    0x10456ca0, 0x10456d10, 0x10456d80, 0x10456da0, 0x10456e10, 0x10456e80, 0x10456eb0, 0x10456ed0,
    0x10456ef0, 0x10456f10, 0x10456f30, 0x104571f0, 0x104573c0, 0x10457490, 0x10457540, 0x10457d00,
    0x10457dc0, 0x10458280, 0x10458340, 0x10459b50, 0x10459cb0, 0x1045a7f0, 0x10460b60, 0x10460ce0,
    0x10460e70, 0x10460f50, 0x10461390, 0x10461530, 0x104615e0, 0x104616f0, 0x10461800, 0x10462020,
    0x10462a30, 0x1045ec10, 0x1045efd0, 0x1045f6a0, 0x10460230, 0x104537b0,
    0x10459db0, 0x1045a060, 0x1045a0a0, 0x10462a40, 0x10462870, 0x1045c9e0,
    0x10457800, 0x10457a80, 0x10458c10, 0x104591e0, 0x1045a3c0, 0x1045a510, 0x1045a8a0, 0x1045a9d0,
))


def require_comp_stats_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows, and the required ones are routed."""
    routed = {entry for entry, _, _ in rewritten(path)}
    if not REQUIRED <= routed:
        raise ValueError("COMP_STATS requires its finished blocks routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing COMP_STATS instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"COMP_STATS routine {entry:x} changed in the export (digest {actual}, comp_stats_routines.inc pins {expected})")


def comp_stats_hook(address):
    return f"if (try_modern_comp_stats(s, 0x{address:x})) return true;"


def require_comp_stats_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = comp_stats_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in COMP_STATS_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected COMP_STATS hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced COMP_STATS hook at {entry:x}")


def main():
    """Print each routine's digest, instruction count and owner; with --entries the entries alone (cm-world-replay --census)."""
    import sqlite3
    import sys
    if "--entries" in sys.argv:
        print("\n".join(f"0x{entry:x}" for entry in ENTRIES))
        return
    db = sqlite3.connect((ROOT / ".local/current/export/instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    hooked = set(COMP_STATS_HOOKED)
    total = 0
    for entry, end in ROUTINES:
        records = routine_records(db, entry, end)
        total += len(records)
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5} {'comp_stats' if entry in hooked else 'generated'}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
