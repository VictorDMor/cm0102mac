"""WEATHER.CPP's inventory: the weather of the match days (0x10432540..0x10435878), 16 routines, 3,246 instructions
(.local/rewrites/match_readers/design.md).

- Unit: TOC slots -0x4aa4..-0x4a90 (the unit's text pool at -0x4a98, the doubles at -0x4a9c: 0.5 and the integer bias 0x4330000080000000), bounds 0x10432540 (the constructor; VIRTUAL_STAFF.CPP's 0x104324a0 precedes it) to 0x10435878
  (ARGENTINA_AWARDS.CPP's constructor 0x10435880 follows). Two jump tables: 0x104339b0's bctr at 0x104339f8 (seven words at TOC -0x4aa0) and
  0x10433b80's at 0x10433c54 (ten words at TOC -0x4aa4). No vtable, tail call or interior entry.
- Owners: all sixteen are C++ in native/weather_routines.inc (WEATHER_ROUTINE routes, WEATHER_DRAFT only runs in the check tools): the set-up (constructor 0x10432540,
  destructor 0x10432690, the file load 0x10432710 and its parsers 0x10432d90/0x10432ea0), the match-day routines (the daily drift 0x10433080, the weather of a fixture
  0x10433410, its month/zone switch 0x104339b0, the postponement decision 0x10433da0 and the pitch/condition code 0x10434ad0), the texts (0x10433b80, 0x10434eb0, the
  news item texts 0x10435100 and 0x10435520) and the two postponement news posters (0x10434fd0, 0x104353f0).
- The generator hooks exactly the listed entries (WEATHER_HOOKED).
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x10432540, 0x10435878)
TOC = 0x108bba90
# (entry, end after the final blr, owner): the ends skip the compiler's alignment words.
ROUTINES_WITH_OWNER = (
    (0x10432540, 0x10432684, "weather"), (0x10432690, 0x1043270c, "weather"), (0x10432710, 0x10432d8c, "weather"),
    (0x10432d90, 0x10432e98, "weather"), (0x10432ea0, 0x10433080, "weather"), (0x10433080, 0x10433404, "weather"),
    (0x10433410, 0x104339b0, "weather"), (0x104339b0, 0x10433b7c, "weather"), (0x10433b80, 0x10433da0, "weather"),
    (0x10433da0, 0x10434ad0, "weather"), (0x10434ad0, 0x10434ea4, "weather"), (0x10434eb0, 0x10434fc4, "weather"),
    (0x10434fd0, 0x104350f4, "weather"), (0x10435100, 0x104353e4, "weather"), (0x104353f0, 0x10435514, "weather"),
    (0x10435520, 0x10435878, "weather"),
)
ROUTINES = tuple((entry, end) for entry, end, _ in ROUTINES_WITH_OWNER)
OWNER = {entry: owner for entry, _, owner in ROUTINES_WITH_OWNER}
END = dict(ROUTINES)
ENTRIES = tuple(END)
# The alignment words the export leaves out inside the file parse (two) and the constructor (one), and inside the fixture's weather (three).
UNREACHABLE = frozenset((0x104325bc, 0x10432a44, 0x10432a7c, 0x104338d8, 0x10433928, 0x10433978))
# The unit's TOC slots, and its two jump tables: (the bctr, the table's TOC slot, its words).
SLOTS = range(-0x4aa4, -0x4a90 + 1, 4)
SWITCHES = ((0x104339f8, -0x4aa0, 7), (0x10433c54, -0x4aa4, 10))
INCLUDES = ROOT / "native" / "weather_routines.inc"
ROUTINE = re.compile(r'WEATHER_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (WEATHER_ROUTINE); with drafts also the WEATHER_DRAFT ones."""
    text = path.read_text() if path.exists() else ""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in ROUTINE.findall(text)
                   if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end or OWNER[entry] != "weather":
            raise ValueError(f"weather_routines.inc: {entry:x}-{end:x} is not a routine this unit's C++ owns")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A WEATHER routine is listed twice")
    return found


WEATHER_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The entries the generator requires routed (all sixteen).
REQUIRED = frozenset(entry for entry, owner in OWNER.items() if owner == "weather")


def require_weather_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows, and all sixteen are routed."""
    routed = {entry for entry, _, _ in rewritten(path)}
    if not REQUIRED <= routed:
        raise ValueError("WEATHER requires all sixteen routines routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing WEATHER instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"WEATHER routine {entry:x} changed in the export (digest {actual}, weather_routines.inc pins {expected})")


def weather_hook(address):
    return f"if (try_modern_weather(s, 0x{address:x})) return true;"


def require_weather_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = weather_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in WEATHER_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected WEATHER hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced WEATHER hook at {entry:x}")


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
