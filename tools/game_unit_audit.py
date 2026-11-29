"""GAME.CPP: the application's game object (start-up, shut-down, new-game set-up, the daily loop and its helpers).

30 routines at 0x10118ec0..0x1013f02c, 38,963 instructions. (The files are named game_unit; game_config_* is GAME_CONFIG.CPP,
another unit that starts right after this one.) The unit is named by its assertion file name: its string pool (TOC -0x54ec,
0x107a7524) holds a zero byte, "nomemcheck", "Initialising Leagues", "Updating game data", "GAME.CPP" at +0x34 (0x107a7558),
the version format, "Error" and the unit's texts ("SI_DATA", "logo.rgn", "feral.rgn", "savechip.rgn", "kio.rgn", "CM3_SOUNDS",
"intro1.wav", "intro2.wav", "exit_splash.rgn"). Six routines load the pool slot, the first at 0x10118f04 (routine 0x10118ef0)
and the last at 0x10131e68 (0x10131e10); the eight assertion sites that print a source line (sprintf 0x1077b720 with the
version format, line in r8, in the three routines 0x10131520, 0x101317c0 and 0x10131e10) read 5347, 5453, 5463, 5472, 5481,
5739, 5754 and 5781 and rise with the address. The routines before 0x10131520 assert nothing, so the lines only fix the unit's
middle; the bounds come from the TOC slot block and the descriptors below. The previous unit, FORMATION.CPP (pool TOC -0x550c,
0x107a6c2c, "FORMATION.CPP" at +0xe), has its last assertion (line 251) at 0x10118e50 and its last pool-slot load at 0x10118a58,
both in the routine that ends at 0x10118ebc; the next, GAME_CONFIG.CPP (pool TOC -0x54e8), its first assertion (line 84) at
0x1013f0b8 and its first slot load at 0x1013f048.
The 2026-11-22 inventory gave the unit 27 routines, 38,933 instructions, 0x10118ec0..0x1013effc (graph 11, evidence 6, filled
10); the audit keeps those 27 and adds three: the two qsort comparators 0x1013acf0 and 0x1013ad10 (the inventory calls them
"boundary", unattributed) and the closing static initializer 0x1013f000 (below). tools/test_game_unit_audit.py checks it.

- The unit's TOC slots form one block -0x5508..-0x54ec (8 slots, every load inside the unit; first load 0x10118f04, last
  0x1013d7b0): -0x5508 (0x108c99c0, packed 16-bit tables, three loads, all in 0x10131e10), three descriptor slots (-0x5504,
  -0x54fc, -0x54f0; below), -0x5500 (0x1091ed94, one global), the float and double constant tables -0x54f8 (0x107a75d8; 39
  loads) and -0x54f4 (0x107a7644; ten loads, in ten routines) and the pool -0x54ec. The previous block ends at -0x550c
  (FORMATION's; 34 loads, all in FORMATION.CPP, the last at 0x10118a58) and the next starts at -0x54e8 (GAME_CONFIG's pool,
  first load 0x1013f048). Routines that load no slot of the block are placed by position between routines that do (the
  compiler keeps a unit's functions together and in source order): 0x10118fe0 (the shut-down, between the start-up and
  0x10119070), 0x1011b330, 0x1011b680 and the helpers 0x1013aca0..0x1013afc0 lie between pool users, and all but the
  shut-down (called from MAIN.CPP) are called only from this unit's routines.
- Descriptors. Three function descriptors point into the span: 0x108b8aac -> 0x1013acf0 and 0x108b8ab4 -> 0x1013ad10 (the
  qsort comparators; slots -0x5504, loaded once in 0x10131e10, and -0x54fc, loaded once in 0x1011c330) and 0x108b8abc ->
  0x10131dd0 (slot -0x54f0, loaded once in 0x10119530). They are consecutive in the data run, between FORMATION's last
  (0x108b8aa4 -> 0x10110c80) and HALL_OF_FAME's first (0x108b8ac4 -> 0x10143180), and each slot is loaded by this unit's
  routines only. No other word in data points into the span.
- The calls. The code is reached through direct calls only: 240 call sites target the unit, every one a `bl` of an entry
  (233 from other routines of the unit, one recursive call of 0x10119e90, six from outside: MAIN.CPP calls the start-up
  0x10118ef0, the run 0x10118ec0 and the shut-down 0x10118fe0 twice, SETUP.CPP calls 0x10119070, the engine's start-up
  table calls the initializer 0x1013f000). No tail call, no branch out of a routine, no fallthrough from outside, no
  jump table or `bctr` (so no labels to exclude), no symbol. Every word between the first and last entry is an export
  instruction or zero padding: UNREACHABLE is empty (no alignment no-ops inside routines).
- 0x10118ec0 (11 instructions: the application's run, `bl 0x107474a0; bl 0x10119530`) loads no slot and asserts nothing, so
  slots and lines cannot place it; it is the weakest bound. It follows FORMATION's last routine directly, and the unit before
  it is FORMATION.CPP, whose routines never call into this span; its one callee 0x10119530 (the unit's driver, loading the
  unit's descriptor slot -0x54f0) has it as its only caller, and MAIN.CPP calls it right after 0x10118ef0, this unit's
  start-up (the same order as the source's run, start-up, shut-down). A formation unit that called the game's driver would
  invert the layers, so it is this unit's (the inventory's "graph" attribution agrees); proved by that graph evidence only.
- 0x1013f000 (11 instructions) is the unit's closing static initializer: two `bl 0x10715880` on the globals at TOC -0x7b80
  and -0x7434, the second read by this unit's 0x10119070 and 0x10119530 (8 of its 11 loads; the others are SETUP.CPP's). The
  compiler puts a unit's initializer at its end (tools/database_audit.py: DATABASE.CPP's 0x100de3b0, CONTRACT_MANAGER.CPP's
  0x100939b0, HALL_OF_FAME.CPP's 0x10143240, KEY_NATION.CPP's 0x101935b0), GAME_CONFIG.CPP's pool user follows it at
  0x1013f030 and nothing else between this unit's last routine and that one is code. It is also an entry of
  tools/engine_initialization_audit.py (called from the start-up table at 0x10000018, owned by the engine-initialization
  adapter), so routing it here must not double-hook it; the attribution is by convention and position, not by a slot or line.
- The tail 0x1013aca0..0x1013ef40: 0x1013b040, 0x1013cd10 and 0x1013d7a0 load the unit's constant slot -0x54f4; 0x1013edd0 and
  0x1013ef40 (called only from 0x1013d7a0 and each other) lie between that last slot user and the initializer.

AMBIGUOUS_NEIGHBOURS is empty: every routine between FORMATION.CPP's last (0x10118ebc) and GAME_CONFIG.CPP's first (0x1013f030)
is an entry above, and the words between them are zero padding.

Production: 0x1013b040 (the block chain; 1,842 instructions), 0x1013d7a0 (the block squad; 1,418 instructions), the 4 of the block middle (0x10119530, 0x1011aa60, 0x1011b920, 0x1013cd10; 2,478 instructions), the 7 entries of the block leaves (0x1013aca0, 0x1013acf0, 0x1013ad10, 0x1013ad50, 0x1013ae10, 0x10131dd0, 0x1013ef40;
162 instructions) and the 8 of the block helpers (0x1013ae50, 0x1013afc0, 0x1013edd0, 0x1011b680, 0x1011b710, 0x1011b330, 0x10131520,
0x101317c0; 1,144 instructions) and the 6 of the block lifecycle (0x10118ec0, 0x10118ef0, 0x10118fe0, 0x10119070,
0x10131070, 0x10119e90; 1,456 instructions) are C++ (native/game_unit*.cpp). native/game_unit_routines.inc (with its block files) lists each C++ routine
with the digest of the original body it replaces (GAME_UNIT_ROUTINE routes it, GAME_UNIT_DRAFT only runs it in the check tools);
the generator hooks exactly the listed entries (GAME_UNIT_HOOKED), so every other entry runs its generated body. COMPLETE stays
False until all 30 are routed, and the closing initializer 0x1013f000 is never listed: engine_initialization_adapter owns it
(ENGINE_INITIALIZER). ROUTED in tools/test_game_unit_audit.py pins the set.
"""
import re
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x10118ec0, 0x1013f02c)
ROUTINES = (
    (0x10118ec0, 0x10118eec), (0x10118ef0, 0x10118fd4), (0x10118fe0, 0x1011906c),
    (0x10119070, 0x10119524), (0x10119530, 0x10119e88), (0x10119e90, 0x1011aa54),
    (0x1011aa60, 0x1011b324), (0x1011b330, 0x1011b678), (0x1011b680, 0x1011b70c),
    (0x1011b710, 0x1011b920), (0x1011b920, 0x1011c32c), (0x1011c330, 0x10131070),
    (0x10131070, 0x1013151c), (0x10131520, 0x101317c0), (0x101317c0, 0x10131dc8),
    (0x10131dd0, 0x10131e08), (0x10131e10, 0x1013aca0), (0x1013aca0, 0x1013acec),
    (0x1013acf0, 0x1013ad04), (0x1013ad10, 0x1013ad48), (0x1013ad50, 0x1013ae10),
    (0x1013ae10, 0x1013ae4c), (0x1013ae50, 0x1013afbc), (0x1013afc0, 0x1013b03c),
    (0x1013b040, 0x1013cd08), (0x1013cd10, 0x1013d7a0), (0x1013d7a0, 0x1013edc8),
    (0x1013edd0, 0x1013ef3c), (0x1013ef40, 0x1013effc), (0x1013f000, 0x1013f02c),
)

# The routines between FORMATION.CPP and this unit and between this unit and GAME_CONFIG.CPP, attributed to none of the
# three (entry, end, instructions, digest): none (see the docstring).
AMBIGUOUS_NEIGHBOURS = ()
ROUTINE = re.compile(r'GAME_UNIT_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*([\w|]+(?: \| [\w]+)*),\s*"([0-9a-f]+)"')
INCLUDE = re.compile(r'#include "(game_unit_routines_\w+\.inc)"')
INCLUDES = ROOT / "native" / "game_unit_routines.inc"
# Words inside routines that the export leaves out because nothing reaches them (the compiler's alignment no-op after an
# unconditional branch): none in this unit.
UNREACHABLE = frozenset()
# The adapter (compile_recomp.OWNER_REPLACEMENTS will name it for each hooked entry).
OWNER = "game_unit_adapter"
# The one entry that another audit already owns in production: the engine start-up table's initializer.
ENGINE_INITIALIZER = 0x1013f000


def routine_lines(path=INCLUDES):
    """The text of game_unit_routines.inc with the block files it includes (empty while the file
    does not exist: nothing is routed)."""
    if not path.exists():
        return ""
    text = path.read_text()
    return text + "".join((path.parent / name).read_text() for name in INCLUDE.findall(text)
                          if (path.parent / name).exists())


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routine whose C++ is verified and routed (GAME_UNIT_ROUTINE), with
    drafts also the GAME_UNIT_DRAFT ones, which only check tools run."""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in
                   ROUTINE.findall(routine_lines(path)) if drafts or stage == "ROUTINE")
    bounds = dict(ROUTINES)
    for entry, end, _ in found:
        if bounds.get(entry) != end:
            raise ValueError(f"game_unit_routines.inc: {entry:x}-{end:x} is not a routine of GAME.CPP")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A GAME.CPP routine is listed twice")
    return found


# The entries of the unit's inventory, and those the generator hooks: the ones game_unit_routines*.inc lists (an
# unlisted entry keeps its generated body and carries no hook; a draft declines outside a checker).
GAME_UNIT_ENTRIES = tuple(entry for entry, _ in ROUTINES)
GAME_UNIT_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True))


# Whether the generator requires every entry routed (GAME_UNIT_ROUTINE); False while the unit is not written.
COMPLETE = False


def require_game_unit_index(db, path=INCLUDES, complete=None):
    """Every listed routine's original instructions are still the ones its C++ follows."""
    complete = COMPLETE if complete is None else complete
    registered = rewritten(path, drafts=True)
    if complete and tuple((entry, end) for entry, end, _ in rewritten(path)) != ROUTINES:
        raise ValueError(f"GAME.CPP requires all {len(ROUTINES)} complete production entries")
    for entry, end, expected in registered:
        body = routine_records(db, entry, end)
        if [r['address'] for r in body] != [a for a in range(entry, end, 4) if a not in UNREACHABLE]:
            raise ValueError(f"Missing GAME.CPP instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"GAME.CPP routine {entry:x} changed in the export (digest {actual}, "
                             f"game_unit_routines.inc pins {expected})")


def game_unit_hook(address):
    return f"if (try_modern_game_unit(s, 0x{address:x})) return true;"


# Splice points of the daily pass over the people 0x1011c330 (native/game_unit_daily_sections.inc, read here and by the C++): the
# section entries where a check tool's C++ driver (native/game_unit_daily.cpp) takes control back from the generated body. The page
# tests one global flag first, false in the app and in every original run, so production never leaves the generated code there.
# Section agents fill C++ bodies only; the table is fixed with the section map.
SPLICES_PATH = ROOT / "native" / "game_unit_daily_sections.inc"
SPLICE_LINE = re.compile(r'^GAME_UNIT_DAILY_ENTRY\((0x[0-9a-f]+), *(\w+)\)', re.M)
DAILY_PASS = (0x1011c330, 0x10131070)


def daily_splices(path=SPLICES_PATH):
    if not path.exists():
        return frozenset()
    text = path.read_text()
    found = [int(address, 16) for address, _ in SPLICE_LINE.findall(text)]
    # Every uncommented use must parse: a reformatted line would otherwise drop its hook silently.
    uses = [line for line in text.splitlines() if "GAME_UNIT_DAILY_ENTRY" in line and not line.lstrip().startswith("//")]
    if len(uses) != len(found) or not found:
        raise ValueError("game_unit_daily_sections.inc: a GAME_UNIT_DAILY_ENTRY line does not parse, or the table is empty")
    if len(set(found)) != len(found) or not all(DAILY_PASS[0] < a < DAILY_PASS[1] and a % 4 == 0 for a in found):
        raise ValueError("game_unit_daily_sections.inc: a splice point is repeated or outside 0x1011c330's body")
    return frozenset(found)


GAME_UNIT_SPLICES = daily_splices()


def game_unit_splice_hook(address):
    return f"if (game_unit_splicing) [[unlikely]] if (game_unit_splice(s, 0x{address:x})) return true;"


def require_game_unit_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r['address'] for r in instructions}
    for entry, _ in ROUTINES:
        if entry >> 12 != page or entry not in addresses:
            continue
        hook, step = game_unit_hook(entry), f's.step(0x{entry:x});'
        fragment = code.split(f'i_{entry:x}:', 1)[-1].split(f'i_{entry + 4:x}:', 1)[0]
        if entry not in GAME_UNIT_HOOKED:
            if hook in code:
                raise ValueError(f'Unexpected GAME.CPP hook at {entry:x}')
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f'Missing or misplaced GAME.CPP hook at {entry:x}')
    for point in GAME_UNIT_SPLICES:
        if point >> 12 != page:
            continue
        if point not in addresses:
            raise ValueError(f'GAME.CPP splice point {point:x} is not an instruction of its page')
        hook, step = game_unit_splice_hook(point), f's.step(0x{point:x});'
        fragment = code.split(f'i_{point:x}:', 1)[-1].split(f'i_{point + 4:x}:', 1)[0]
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f'Missing or misplaced GAME.CPP splice hook at {point:x}')


def main():
    """Print each routine's digest, for new lines of game_unit_routines*.inc."""
    import argparse
    import sqlite3
    parser = argparse.ArgumentParser()
    parser.add_argument("entries", nargs="*", help="routines to print (default: all)")
    parser.add_argument("--export", type=Path, default=ROOT / ".local/current/export")
    parser.add_argument("--entries", dest="list_entries", action="store_true",
                        help="print every entry alone (for cm-world-replay --census)")
    args = parser.parse_args()
    if args.list_entries:
        for entry, _ in ROUTINES:
            print(f"0x{entry:x}")
        return
    db = sqlite3.connect((args.export / "instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    wanted = {int(e, 16) for e in args.entries}
    done = {entry for entry, _, _ in rewritten()}
    drafted = {entry for entry, _, _ in rewritten(drafts=True)} - done
    total = 0
    for entry, end in ROUTINES:
        if wanted and entry not in wanted:
            continue
        records = routine_records(db, entry, end)
        total += len(records)
        stage = " (C++)" if entry in done else " (draft)" if entry in drafted else ""
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5}{stage}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
