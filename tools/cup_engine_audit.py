"""The cup engine's inventory: the English cups ENG_CHARITY.CPP (0x104c3280..0x104c3d20), ENG_FA_TROPHY.CPP
(0x104c6930..0x104c7730), ENG_CC_CUP.CPP (0x104c1d00..0x104c3280, the League Cup), ENG_FA_CUP.CPP (0x104c3d20..0x104c6930) and
ENG_AUTO_CUP.CPP (0x104bfd60..0x104c1d00, the Auto Windscreens Shield; drafts), 49 routines, 7,712 instructions: the whole English
family (.local/rewrites/eng_cups/design.md).

- Vtables (42 words each, 0xa8 bytes; the TOC word holds the vtable): CHARITY -0x6120 -> 0x108d8088, TROPHY -0x6118 -> 0x108d81d8,
  CC -0x6124 -> 0x108d7fe0, AUTO -0x612c -> 0x108d7f38. The roles' slots: destroy +0x08, new_season +0x10, daily_update +0x1c, load_extra +0x28, save_extra
  +0x2c, stage_calendar +0x44, configure +0x94. tools/test_cup_engine_audit.py decodes
  them from segment-1.bin and fails if a slot's target disagrees. The constructors are in no vtable: SETUP's England builder
  0x103510d0 calls them (0x1035147c the Charity Shield, 0x103514c8 the Trophy; the 00/01 Conference Cup's hook calls the Trophy's
  again; 0x10351400 the League Cup). select_entrants is called directly by its module's construct and new_season (the League Cup's
  by its daily_update, which sets the season up on the first morning of its year).
- No jump table, `bctr`, tail call or interior entry. The Trophy's routines carry the 00/01 generator hooks (0x104c6a00, 0x104c6db0,
  0x104c71a8, 0x104c7214: eng_conference_cup.cpp, eng_fa_trophy_2000.cpp) until the Trophy routes; the cup engine's profile runs
  the same rules from EnglishCupRules.

native/cup_engine_routines.inc lists each C++ routine with the digest of the original body (CUP_ENGINE_ROUTINE routes it,
CUP_ENGINE_DRAFT only runs it in the check tools); the generator hooks exactly the listed entries (CUP_ENGINE_HOOKED).
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULES = {"CHARITY": (0x104c3280, 0x104c3d20, -0x6120, 0x108d8088), "TROPHY": (0x104c6930, 0x104c7730, -0x6118, 0x108d81d8),
           "CC": (0x104c1d00, 0x104c3280, -0x6124, 0x108d7fe0), "FA": (0x104c3d20, 0x104c6930, -0x611c, 0x108d8130),
           "AUTO": (0x104bfd60, 0x104c1d00, -0x612c, 0x108d7f38)}
VTABLE_WORDS = 42
VTABLE_SLOTS = {"destroy": 0x08, "new_season": 0x10, "daily_update": 0x1c, "load_extra": 0x28, "save_extra": 0x2c,
                "stage_calendar": 0x44, "configure": 0x94, "advance_stage": 0x30, "record_final_places": 0x38, "club_event": 0x4c,
                "describe_fixture": 0x50, "rank_teams": 0x64, "result_points": 0x70}
PROFILE = {"CHARITY": "charity", "TROPHY": "fa_trophy", "CC": "league_cup", "FA": "fa_cup", "AUTO": "auto_cup"}
ROUTINES_WITH_ROLES = (
    (0x104c3280, 0x104c3554, "construct"), (0x104c3560, 0x104c364c, "destroy"), (0x104c3650, 0x104c37d4, "stage_calendar"),
    (0x104c37e0, 0x104c3a64, "select_entrants"), (0x104c3a70, 0x104c3cc0, "new_season"), (0x104c3cc0, 0x104c3d1c, "configure"),
    (0x104c6930, 0x104c6c00, "construct"), (0x104c6c00, 0x104c6cec, "destroy"), (0x104c6cf0, 0x104c714c, "stage_calendar"),
    (0x104c7150, 0x104c7480, "select_entrants"), (0x104c7480, 0x104c76d0, "new_season"), (0x104c76d0, 0x104c772c, "configure"),
    (0x104c1d00, 0x104c1fd4, "construct"), (0x104c1fe0, 0x104c20cc, "destroy"), (0x104c20d0, 0x104c26e4, "stage_calendar"),
    (0x104c26f0, 0x104c2940, "daily_update"), (0x104c2940, 0x104c2ee4, "select_entrants"), (0x104c2ef0, 0x104c3138, "new_season"),
    (0x104c3140, 0x104c319c, "configure"), (0x104c31a0, 0x104c3250, "load_extra"), (0x104c3250, 0x104c3280, "save_extra"),
    (0x104c3d20, 0x104c400c, "construct"), (0x104c4010, 0x104c40fc, "destroy"), (0x104c4100, 0x104c4930, "stage_calendar"),
    (0x104c4930, 0x104c584c, "select_entrants"), (0x104c5850, 0x104c5dc8, "random"), (0x104c5dd0, 0x104c6020, "new_season"),
    (0x104c6020, 0x104c607c, "configure"), (0x104c6080, 0x104c63fc, "daily_update"), (0x104c6400, 0x104c649c, "load_extra"),
    (0x104c64a0, 0x104c6510, "save_extra"), (0x104c6510, 0x104c659c, "news_action"), (0x104c65a0, 0x104c67a0, "dialog_draw"),
    (0x104c67a0, 0x104c6930, "dialog_answer"),
    (0x104bfd60, 0x104c011c, "construct"), (0x104c0120, 0x104c027c, "destroy"), (0x104c0280, 0x104c07fc, "stage_calendar"),
    (0x104c0800, 0x104c0924, "describe_fixture"), (0x104c0930, 0x104c0a50, "select_entrants"), (0x104c0a50, 0x104c0e60, "new_season"),
    (0x104c0e60, 0x104c0ebc, "configure"), (0x104c0ec0, 0x104c0ef4, "record_final_places"), (0x104c0f00, 0x104c1378, "select_pool"),
    (0x104c1380, 0x104c155c, "create_sections"), (0x104c1560, 0x104c161c, "advance_stage"), (0x104c1620, 0x104c1864, "create_final"),
    (0x104c1870, 0x104c19c4, "club_event"), (0x104c19d0, 0x104c1c68, "rank_teams"), (0x104c1c70, 0x104c1d00, "result_points"),
)
ROUTINES = tuple((entry, end) for entry, end, _ in ROUTINES_WITH_ROLES)
ROLE = {entry: role for entry, _, role in ROUTINES_WITH_ROLES}
END = dict(ROUTINES)
ENTRIES = tuple(END)
# Words inside routines the export leaves out: the compiler's alignment `ori r0,r0,0` after an unconditional branch (new_season's;
# the League Cup's daily_update and its select_entrants' five loops).
UNREACHABLE = frozenset((0x104c3ae4, 0x104c74f4, 0x104c277c, 0x104c2aa0, 0x104c2b38, 0x104c2c38, 0x104c2d38, 0x104c2e14, 0x104c2f64,
                         0x104c4bb4, 0x104c4c64, 0x104c4d74, 0x104c4e34, 0x104c4ed4, 0x104c5328, 0x104c5458, 0x104c5e44, 0x104c622c,
                         # ENG_AUTO_CUP.CPP: destroy's and new_season's stage loops, select_pool's five loops, create_final's two.
                         0x104c01c4, 0x104c0b28, 0x104c1048, 0x104c10e0, 0x104c11c0, 0x104c12cc, 0x104c16b0, 0x104c1728))
CONSTRUCTOR_CALLS = {0x104c3280: 0x1035147c, 0x104c6930: 0x103514c8, 0x104c1d00: 0x10351400, 0x104c3d20: 0x103513c0,
                     0x104bfd60: 0x10351440}


def module_of(entry):
    return next(key for key, (first, last, *_) in MODULES.items() if first <= entry < last)


OWNER = "cup_engine_adapter"
INCLUDES = ROOT / "native" / "cup_engine_routines.inc"
ROUTINE = re.compile(r'CUP_ENGINE_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*"([0-9a-f]+)"')
INCLUDE = re.compile(r'#include "(cup_engine_routines_\w+\.inc)"')


def routine_lines(path=INCLUDES):
    if not path.exists():
        return ""
    text = path.read_text()
    return text + "".join((path.parent / name).read_text() for name in INCLUDE.findall(text) if (path.parent / name).exists())


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routed routine (CUP_ENGINE_ROUTINE); with drafts also the CUP_ENGINE_DRAFT ones."""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in
                   ROUTINE.findall(routine_lines(path)) if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if END.get(entry) != end:
            raise ValueError(f"cup_engine_routines.inc: {entry:x}-{end:x} is not a routine of the cup engine's cups")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A cup engine routine is listed twice")
    return found


CUP_ENGINE_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))
# The modules whose every entry the generator requires routed.
COMPLETE = frozenset({"CHARITY", "TROPHY", "CC", "FA", "AUTO"})


def require_cup_engine_index(db, path=INCLUDES):
    """Every listed routine's original instructions are still the ones its C++ follows."""
    routed = {entry for entry, _, _ in rewritten(path)}
    for key in COMPLETE:
        if not {e for e in ENTRIES if module_of(e) == key} <= routed:
            raise ValueError(f"The cup engine's {key} requires every entry routed")
    for entry, end, expected in rewritten(path, drafts=True):
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing English cup instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"English cup routine {entry:x} changed in the export (digest {actual}, cup_engine_routines.inc pins {expected})")


def cup_engine_hook(address):
    return f"if (try_modern_cup_engine(s, 0x{address:x})) return true;"


def require_cup_engine_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = cup_engine_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in CUP_ENGINE_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected cup engine hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced cup engine hook at {entry:x}")


def main():
    """Print each routine's module, role, digest and instruction count."""
    import sqlite3
    db = sqlite3.connect((ROOT / ".local/current/export/instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    total = 0
    for entry, end in ROUTINES:
        records = routine_records(db, entry, end)
        total += len(records)
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5} {PROFILE[module_of(entry)]} {ROLE[entry]}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
