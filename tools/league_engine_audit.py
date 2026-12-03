"""The league engine's inventory: the seven Italian series ITA_SER_A/B/C1A/C1B/C2A/C2B/C2C.CPP and the English leagues (ENG_SECOND.CPP and
ENG_THIRD.CPP so far: ENGLISH_ROUTINES_WITH_ROLES below). What follows describes the Italian family.

95 routines at 0x105413d0..0x10569fdc, 41,507 instructions, 44 distinct shapes (copies differ only in immediates, TOC slots and the
callee of a family helper). The modules are contiguous in the code, in this order, after HOL_PRM.CPP and before JAP_J1.CPP. Each is
named by the assertion file name at the start of its string pool (TOC -0x44e0 A, -0x44d4 B, -0x44d0 C1A, -0x44cc C1B, -0x44c8 C2A,
-0x44c4 C2B, -0x44c0 C2C: "ITA_SER_A.CPP\\0v%s %s.%s %d\\0Error\\0..."); every routine that asserts prints its module's name and a
source line (sprintf 0x1077b720, line in r8) that rises with the address inside a module and starts again low at each module's
constructor (A 83..1551, B 75..922, C1A 73..1021, C1B 74..1028, C2A 73..974, C2B 73..979, C2C 73..973), so the boundaries between
modules lie exactly at the constructors. The previous module HOL_PRM.CPP ends with the routine 0x10541340 (its vtable's +0x70; vtable
0x108dafa8, TOC -0x5ff4) and the next, JAP_J1.CPP, starts at 0x10569fe0 (pool slot -0x44bc, vtable 0x108db588, TOC -0x5fd0): neither
is called from the span, and the span is called only by SETUP.CPP's seven `bl` of the constructors (0x10352848, 0x10352884,
0x103528c0, 0x103528fc, 0x1035294c, 0x10352988, 0x103529c4).

- The modules' TOC blocks. Each module has a vtable word (-0x5fec A, -0x5fe8 B, -0x5fe4 C1A, -0x5fe0 C1B, -0x5fdc C2A, -0x5fd8 C2B,
  -0x5fd4 C2C, two loads each: its constructor and its destroy), its pool slot (above) and, for A and B, two descriptor slots
  (-0x44e8 and -0x44e4 for A, -0x44dc and -0x44d8 for B: the daily update and the playoff creator). Each C module loads two
  halfword cells (-0x36e0/-0x36de C1A, then C1B..C2C at +4) once each, in its playoff creator. The slot -0x5ff0 holds the descriptor
  0x108baeec of the shared callback 0x10548210 (PRESET_CALLBACK), loaded by the seven preset_fixtures and nothing else.
- Descriptors. Every virtual entry is named by a function descriptor (code, TOC) in the data run 0x108baec4..0x108bb0d4 (each
  module's descriptors in descending address order, the shared callback's first, before A's), and the vtables name the
  descriptors, 47 words each (0xbc bytes), at 0x108db064 (A), 0x108db120 (B), 0x108db1dc (C1A), 0x108db298 (C1B), 0x108db354 (C2A),
  0x108db410 (C2B), 0x108db4cc (C2C). tools/test_league_engine_audit.py decodes them from the export and fails if a slot's target
  disagrees with VTABLE_SLOTS and ROUTINES_WITH_ROLES. The constructors are named by no table: SETUP calls them directly.
- The calls. No tail call, no branch out of a routine, no jump table or `bctr`, no fallthrough from outside, no symbol. Every call
  into the span is a `bl` of an entry; the family helpers (collect_clubs, create_playoff_stages, preset_fixtures, the sorts and the
  A-only passes) are called from one or two routines of their own module (CALLERS in the test).
- Words inside routines the export leaves out (UNREACHABLE: 34, each the compiler's alignment `ori r0,r0,0` (0x60000000) after an
  unconditional branch) and the zero words that pad each routine's end to a multiple of 16.
- One thing the 95 do not own: 0x10548210 (12 instructions, between A's last routine and B's constructor). It is a compiler-made
  out-of-line destructor-like helper (`bl 0x10715880` on its argument, returns it) that only the seven preset_fixtures reach, as a
  function pointer: TOC -0x5ff0 -> descriptor 0x108baeec. It carries no module name or assertion. The inventory attributed it to no
  module ('boundary'); it stays generated (PRESET_CALLBACK, never hooked). A rewrite of preset_fixtures must pass the descriptor
  0x108baeec to 0x104aab30 exactly as the original does.
- Not in the brief's table: A's vtable +0xb8 is 0x10544120 (193 instructions, role 'link_divisions': four league_base 0x104a9210
  calls that join divisions), a routine of this module. In B and the C modules +0xb8 belongs to league_base.

Production: all 95 entries (2026-12-03). native/league_engine_routines.inc lists each C++ routine with the digest of the original body it replaces
(LEAGUE_ENGINE_ROUTINE routes it, LEAGUE_ENGINE_DRAFT only runs it in the check tools); the generator hooks exactly the listed entries
(LEAGUE_ENGINE_HOOKED), so every other entry runs its generated body. COMPLETE makes the generator
require them all. tools/test_league_engine_audit.py pins the digests, the roles, the profiles and the shape groups.
"""
import hashlib
import json
import re
import struct
from pathlib import Path

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
MODULE = (0x105413d0, 0x10569fdc)
# The neighbours: HOL_PRM.CPP's last routine and JAP_J1.CPP's first.
PREVIOUS_LAST = 0x10541340
NEXT_FIRST = 0x10569fe0
# Per module: key, source file name, profile (the C++ name), vtable, the TOC word that holds it, pool slot, pool address.
MODULES = (
    ("A", "ITA_SER_A.CPP", "serie_a", 0x108db064, 0x108b5aa4, -0x44e0, 0x1083ecec),
    ("B", "ITA_SER_B.CPP", "serie_b", 0x108db120, 0x108b5aa8, -0x44d4, 0x1083ede0),
    ("C1A", "ITA_SER_C1A.CPP", "serie_c1a", 0x108db1dc, 0x108b5aac, -0x44d0, 0x1083eec4),
    ("C1B", "ITA_SER_C1B.CPP", "serie_c1b", 0x108db298, 0x108b5ab0, -0x44cc, 0x1083eff8),
    ("C2A", "ITA_SER_C2A.CPP", "serie_c2a", 0x108db354, 0x108b5ab4, -0x44c8, 0x1083f144),
    ("C2B", "ITA_SER_C2B.CPP", "serie_c2b", 0x108db410, 0x108b5ab8, -0x44c4, 0x1083f29c),
    ("C2C", "ITA_SER_C2C.CPP", "serie_c2c", 0x108db4cc, 0x108b5abc, -0x44c0, 0x1083f3e4),
)
# The virtual roles and their vtable slot (None: SETUP calls the constructor directly).
VTABLE_SLOTS = {
    "construct": None, "destroy": 0x08, "new_season": 0x10, "daily_update": 0x1c, "load_extra": 0x28, "save_extra": 0x2c,
    "advance_stage": 0x30, "stage_calendar": 0x44, "club_event": 0x4c, "describe_fixture": 0x50, "result_points": 0x70,
    "configure": 0x94, "prepare_moves": 0xac, "link_divisions": 0xb8,
}
# The family's helpers, called from the module's own routines (not through a vtable).
HELPER_ROLES = ("collect_clubs", "preset_fixtures", "create_playoff_stages", "rank_pass_1", "rank_pass_2", "news_report",
                "sort_pass", "sort_clubs")
VTABLE_WORDS = 47
# The routines (entry, end, role), in address order, module by module. The role is the slot's name, or the helper's.
ROUTINES_WITH_ROLES = (
    # A
    (0x105413d0, 0x10541714, 'construct'), (0x10541720, 0x105417b4, 'destroy'), (0x105417c0, 0x10542b00, 'stage_calendar'),
    (0x10542b00, 0x10542c74, 'collect_clubs'), (0x10542c80, 0x10542d64, 'configure'), (0x10542d70, 0x105431d8, 'new_season'),
    (0x105431e0, 0x1054329c, 'advance_stage'), (0x105432a0, 0x10543774, 'create_playoff_stages'),
    (0x10543780, 0x10543c10, 'club_event'), (0x10543c10, 0x10543e68, 'rank_pass_1'), (0x10543e70, 0x10544120, 'rank_pass_2'),
    (0x10544120, 0x10544424, 'link_divisions'), (0x10544430, 0x105445a0, 'news_report'), (0x105445a0, 0x10544704, 'sort_pass'),
    (0x10544710, 0x10544a8c, 'daily_update'), (0x10544a90, 0x10544b74, 'sort_clubs'), (0x10544b80, 0x10544bb4, 'load_extra'),
    (0x10544bc0, 0x10544bf0, 'save_extra'), (0x10544bf0, 0x1054820c, 'preset_fixtures'),
    # B
    (0x10548240, 0x10548584, 'construct'), (0x10548590, 0x10548624, 'destroy'), (0x10548630, 0x10549be0, 'stage_calendar'),
    (0x10549be0, 0x10549d40, 'collect_clubs'), (0x10549d40, 0x10549e28, 'configure'), (0x10549e30, 0x1054a0bc, 'new_season'),
    (0x1054a0c0, 0x1054a17c, 'advance_stage'), (0x1054a180, 0x1054a46c, 'create_playoff_stages'),
    (0x1054a470, 0x1054a8e4, 'club_event'), (0x1054a8f0, 0x1054aa6c, 'daily_update'), (0x1054aa70, 0x1054ab54, 'sort_clubs'),
    (0x1054ab60, 0x1054ab94, 'load_extra'), (0x1054aba0, 0x1054abd0, 'save_extra'),
    (0x1054abd0, 0x1054eea4, 'preset_fixtures'),
    # C1A
    (0x1054eeb0, 0x1054f1e4, 'construct'), (0x1054f1f0, 0x1054f2e4, 'destroy'), (0x1054f2f0, 0x10550104, 'stage_calendar'),
    (0x10550110, 0x10550254, 'collect_clubs'), (0x10550260, 0x1055033c, 'configure'), (0x10550340, 0x105505d8, 'new_season'),
    (0x105505e0, 0x1055069c, 'advance_stage'), (0x105506a0, 0x10550a38, 'create_playoff_stages'),
    (0x10550a40, 0x10550c6c, 'club_event'), (0x10550c70, 0x10550dcc, 'describe_fixture'),
    (0x10550dd0, 0x10550ef8, 'result_points'), (0x10550f00, 0x10550fd0, 'prepare_moves'),
    (0x10550fd0, 0x105545ec, 'preset_fixtures'),
    # C1B
    (0x105545f0, 0x10554924, 'construct'), (0x10554930, 0x10554a24, 'destroy'), (0x10554a30, 0x10555844, 'stage_calendar'),
    (0x10555850, 0x10555994, 'collect_clubs'), (0x105559a0, 0x10555a94, 'configure'), (0x10555aa0, 0x10555d38, 'new_season'),
    (0x10555d40, 0x10555dfc, 'advance_stage'), (0x10555e00, 0x10556198, 'create_playoff_stages'),
    (0x105561a0, 0x105563cc, 'club_event'), (0x105563d0, 0x1055652c, 'describe_fixture'),
    (0x10556530, 0x10556658, 'result_points'), (0x10556660, 0x10556730, 'prepare_moves'),
    (0x10556730, 0x10559d4c, 'preset_fixtures'),
    # C2A
    (0x10559d50, 0x1055a084, 'construct'), (0x1055a090, 0x1055a184, 'destroy'), (0x1055a190, 0x1055afa4, 'stage_calendar'),
    (0x1055afb0, 0x1055b0f4, 'collect_clubs'), (0x1055b100, 0x1055b1dc, 'configure'), (0x1055b1e0, 0x1055b478, 'new_season'),
    (0x1055b480, 0x1055b53c, 'advance_stage'), (0x1055b540, 0x1055b894, 'create_playoff_stages'),
    (0x1055b8a0, 0x1055bacc, 'club_event'), (0x1055bad0, 0x1055bc2c, 'describe_fixture'),
    (0x1055bc30, 0x1055bd58, 'result_points'), (0x1055bd60, 0x1055f37c, 'preset_fixtures'),
    # C2B
    (0x1055f380, 0x1055f6b4, 'construct'), (0x1055f6c0, 0x1055f7b4, 'destroy'), (0x1055f7c0, 0x105605d4, 'stage_calendar'),
    (0x105605e0, 0x10560724, 'collect_clubs'), (0x10560730, 0x1056080c, 'configure'), (0x10560810, 0x10560aa8, 'new_season'),
    (0x10560ab0, 0x10560b6c, 'advance_stage'), (0x10560b70, 0x10560ec4, 'create_playoff_stages'),
    (0x10560ed0, 0x105610fc, 'club_event'), (0x10561100, 0x1056125c, 'describe_fixture'),
    (0x10561260, 0x10561388, 'result_points'), (0x10561390, 0x105649ac, 'preset_fixtures'),
    # C2C
    (0x105649b0, 0x10564ce4, 'construct'), (0x10564cf0, 0x10564de4, 'destroy'), (0x10564df0, 0x10565c04, 'stage_calendar'),
    (0x10565c10, 0x10565d54, 'collect_clubs'), (0x10565d60, 0x10565e38, 'configure'), (0x10565e40, 0x105660d8, 'new_season'),
    (0x105660e0, 0x1056619c, 'advance_stage'), (0x105661a0, 0x105664f4, 'create_playoff_stages'),
    (0x10566500, 0x1056672c, 'club_event'), (0x10566730, 0x1056688c, 'describe_fixture'),
    (0x10566890, 0x105669b8, 'result_points'), (0x105669c0, 0x10569fdc, 'preset_fixtures'),
)
ROUTINES = tuple((entry, end) for entry, end, _ in ROUTINES_WITH_ROLES)
ROLE = {entry: role for entry, _, role in ROUTINES_WITH_ROLES}
END = dict(ROUTINES)
ENTRIES = tuple(entry for entry, _ in ROUTINES)

# ---- The English leagues (ENG_CONF/FIRST/SECOND/THIRD.CPP; .local/rewrites/eng_leagues/design.md) ---------------------------------
# ENG_CONF.CPP and ENG_FIRST.CPP (0x10524600..0x10529840: 17 routines, 5,232 instructions) before ENG_PRM.CPP; ENG_SECOND.CPP and
# ENG_THIRD.CPP after it (0x1052c9d0..0x10531c70, before FRA_FIRST.CPP: 22 routines, 5,241 instructions). Their vtables (47 words, TOC word -0x601c SECOND, -0x6018 THIRD) are decoded by tools/test_league_engine_audit.py like
# the Italian ones. The constructors are SETUP's direct calls (0x10351334 SECOND, 0x10351370 THIRD); collect_clubs and
# create_playoff_stages are each called from their module only. Each calendar has one 7-way jump table (the December blocks: SECOND
# 0x108da860, THIRD 0x108da938), interior targets and not entries. SECOND's result_points 0x1052f190 is named only by its descriptor (the
# 2026-12-02 inventory left it unowned).
ENGLISH_MODULES = (
    ("CONF", "ENG_CONF.CPP", "english_conference", 0x108da5f4, 0x108b5a68, -0x4530),
    ("FIRST", "ENG_FIRST.CPP", "english_first", 0x108da6cc, 0x108b5a6c, -0x4528),
    ("PRM", "ENG_PRM.CPP", "english_premier", 0x108da7a4, 0x108b5a70, -0x451c),
    ("SECOND", "ENG_SECOND.CPP", "english_second", 0x108da87c, 0x108b5a74, -0x4514),
    ("THIRD", "ENG_THIRD.CPP", "english_third", 0x108da954, 0x108b5a78, -0x450c),
)
# Each module's span.
ENGLISH_SPANS = {"CONF": (0x10524600, 0x105267c0), "FIRST": (0x105267c0, 0x10529840), "PRM": (0x10529840, 0x1052c9d0),
                 "SECOND": (0x1052c9d0, 0x1052f300),
                 "THIRD": (0x1052f300, 0x10531c70)}
ENGLISH_ROUTINES_WITH_ROLES = (
    # ENG_CONF.CPP
    (0x10524600, 0x10524940, 'construct'), (0x10524940, 0x10524a44, 'destroy'), (0x10524a50, 0x105262e8, 'stage_calendar'),
    (0x105262f0, 0x10526460, 'collect_clubs'), (0x10526460, 0x1052651c, 'configure'), (0x10526520, 0x105267b8, 'new_season'),
    # ENG_FIRST.CPP
    (0x105267c0, 0x10526aec, 'construct'), (0x10526af0, 0x10526bf4, 'destroy'), (0x10526c00, 0x10528c60, 'stage_calendar'),
    (0x10528c60, 0x10528e4c, 'collect_clubs'), (0x10528e50, 0x10528f1c, 'configure'), (0x10528f20, 0x105291b8, 'new_season'),
    (0x105291c0, 0x1052927c, 'advance_stage'), (0x10529280, 0x10529464, 'create_playoff_stages'),
    (0x10529470, 0x105295ec, 'club_event'), (0x105295f0, 0x105296c8, 'describe_fixture'), (0x105296d0, 0x10529834, 'result_points'),
    # ENG_PRM.CPP
    (0x10529840, 0x10529b7c, 'construct'), (0x10529b80, 0x10529c14, 'destroy'), (0x10529c20, 0x1052bbc0, 'stage_calendar'),
    (0x1052bbc0, 0x1052bd5c, 'collect_clubs'), (0x1052bd60, 0x1052be10, 'configure'), (0x1052be10, 0x1052c188, 'new_season'),
    (0x1052c190, 0x1052c41c, 'rank_pass_1'), (0x1052c420, 0x1052c768, 'rank_pass_2'), (0x1052c770, 0x1052c9c8, 'link_divisions'),
    # ENG_SECOND.CPP
    (0x1052c9d0, 0x1052ccfc, 'construct'), (0x1052cd00, 0x1052ce04, 'destroy'), (0x1052ce10, 0x1052e770, 'stage_calendar'),
    (0x1052e770, 0x1052e908, 'collect_clubs'), (0x1052e910, 0x1052e9dc, 'configure'), (0x1052e9e0, 0x1052ec78, 'new_season'),
    (0x1052ec80, 0x1052ed3c, 'advance_stage'), (0x1052ed40, 0x1052ef24, 'create_playoff_stages'),
    (0x1052ef30, 0x1052f0ac, 'club_event'), (0x1052f0b0, 0x1052f188, 'describe_fixture'), (0x1052f190, 0x1052f2f4, 'result_points'),
    # ENG_THIRD.CPP
    (0x1052f300, 0x1052f644, 'construct'), (0x1052f650, 0x1052f754, 'destroy'), (0x1052f760, 0x105310c0, 'stage_calendar'),
    (0x105310c0, 0x10531258, 'collect_clubs'), (0x10531260, 0x10531348, 'configure'), (0x10531350, 0x105315e8, 'new_season'),
    (0x105315f0, 0x105316ac, 'advance_stage'), (0x105316b0, 0x10531894, 'create_playoff_stages'),
    (0x105318a0, 0x10531a1c, 'club_event'), (0x10531a20, 0x10531af8, 'describe_fixture'), (0x10531b00, 0x10531c64, 'result_points'),
)
ENGLISH_ROUTINES = tuple((entry, end) for entry, end, _ in ENGLISH_ROUTINES_WITH_ROLES)
ENGLISH_ENTRIES = tuple(entry for entry, _ in ENGLISH_ROUTINES)
# Alignment words the export leaves out inside the English routines (as UNREACHABLE for Italy).
ENGLISH_UNREACHABLE = frozenset((0x1052499c, 0x10526588, 0x10526b4c, 0x10528d18, 0x10528f88, 0x10529570,
                                 0x1052c250, 0x1052c3a4, 0x1052c658, 0x1052c680, 0x1052c6e4,
                                 0x1052cd5c, 0x1052ea48, 0x1052f030, 0x1052f6ac, 0x105313b8, 0x105319a0))
# Entries another C++ owner still holds while the engine's lines are drafts (none: the old English modules were deleted when the
# engine took their entries, 2026-12-03). An entry has one owner, so the generator does not hook these.
OWNED_ELSEWHERE = frozenset()


def english_module_of(entry):
    """The key of the English module an address lies in ("CONF", "FIRST", "SECOND", "THIRD"), or None."""
    return next((key for key, (start, end) in ENGLISH_SPANS.items() if start <= entry < end), None)


# The families the engine runs: their entries, and the ones whose every entry the generator requires routed.
FAMILIES = {"italy": ENTRIES, "england": ENGLISH_ENTRIES}
FAMILY_NAMES = {"italy": "The Italian series", "england": "The English leagues"}
ALL_ROUTINES = ROUTINES + ENGLISH_ROUTINES
ALL_END = dict(ALL_ROUTINES)
ALL_ROLE = {**{entry: role for entry, _, role in ROUTINES_WITH_ROLES},
            **{entry: role for entry, _, role in ENGLISH_ROUTINES_WITH_ROLES}}


def family_of(entry):
    """The family ("italy", "england") an entry belongs to."""
    return "england" if entry in ENGLISH_ENTRIES else "italy"
MODULE_KEYS = tuple(key for key, *_ in MODULES)
_FIRSTS = (0x105413d0, 0x10548240, 0x1054eeb0, 0x105545f0, 0x10559d50, 0x1055f380, 0x105649b0)


def module_of(entry):
    """The key of the module an address lies in ("A".."C2C"), or None outside the span."""
    if not MODULE[0] <= entry < MODULE[1]:
        return None
    return MODULE_KEYS[max(i for i, first in enumerate(_FIRSTS) if first <= entry)]


PROFILE = {key: profile for key, _, profile, *_ in MODULES}
# The profile (C++ name) of each entry and the entries of each (module, role).
PROFILE_OF = {entry: PROFILE[module_of(entry)] for entry in ENTRIES}
ALL_PROFILE_OF = {**PROFILE_OF, **{entry: {key: name for key, _, name, *_ in ENGLISH_MODULES}[english_module_of(entry)]
                                   for entry in ENGLISH_ENTRIES}}
BY_ROLE = {}
for _entry, _role in ROLE.items():
    BY_ROLE.setdefault((module_of(_entry), _role), []).append(_entry)
# The shared callback: a 12-instruction helper reached only through the TOC slot -0x5ff0 (descriptor 0x108baeec) by the seven
# preset_fixtures. Not one of the 95; never hooked.
PRESET_CALLBACK = (0x10548210, 0x10548240, 0x108baeec, -0x5ff0)
# Words inside routines the export leaves out (alignment no-ops after an unconditional branch).
UNREACHABLE = frozenset((
    0x105434a8, 0x10543b34, 0x10543b64, 0x10543ce8, 0x1054401c, 0x1054448c, 0x10544614, 0x10544690, 0x10544954, 0x105449e8,
    0x1054a1dc, 0x1054a808, 0x1054a838, 0x1054a988, 0x1054f24c, 0x105503a8, 0x10550b40, 0x10550ba0, 0x1055498c, 0x10555b08,
    0x105562a0, 0x10556300, 0x1055a0ec, 0x1055b248, 0x1055b9a0, 0x1055ba00, 0x1055f71c, 0x10560878, 0x10560fd0, 0x10561030,
    0x10564d4c, 0x10565ea8, 0x10566600, 0x10566660,
))
UNREACHABLE_WORD = 0x60000000
ALL_UNREACHABLE = UNREACHABLE | ENGLISH_UNREACHABLE


def vtable_slots(segment, base, vtable):
    """The code address each of a vtable's 47 words resolves to through its function descriptor (0 for an empty word, None for
    a word that names no descriptor in the segment). `segment` is the data segment's bytes (segment-1.bin) at `base`."""
    def word(address):
        return struct.unpack(">I", segment[address - base:address - base + 4])[0]
    resolved = {}
    for slot in range(0, VTABLE_WORDS * 4, 4):
        descriptor = word(vtable + slot)
        if descriptor == 0:
            resolved[slot] = 0
        elif base <= descriptor and descriptor + 4 <= base + len(segment):
            resolved[slot] = word(descriptor)
        else:
            resolved[slot] = None
    return resolved


def expected_vtable_entries(key):
    """{slot: entry} the roles pin for one module: its virtual routines (not the constructor, which no table names)."""
    return {VTABLE_SLOTS[role]: entry for entry, role in ROLE.items()
            if module_of(entry) == key and VTABLE_SLOTS.get(role) is not None}


def shape_key(records):
    """The shape of a routine: its instructions with the immediates, the TOC slot offsets and the branch targets that name another
    routine of the family left out, relative offsets for local branches (copies that differ only in constants share one)."""
    IMMEDIATE = ("li", "lis", "addi", "addis", "ori", "oris", "cmpwi", "cmplwi", "andi.", "andis.", "subfic", "mulli")
    normal = []
    for record in records:
        text = record["assembly"]
        mnemonic = text.split()[0]
        if "(r2)" in text:
            normal.append(re.sub(r"-?0x[0-9a-f]+\(r2\)", "SLOT(r2)", text))
        elif mnemonic.startswith("b") and record["flows"] and mnemonic not in ("blr", "bctr", "bctrl"):
            target = int(text.split()[-1], 16)
            normal.append("bl FAM" if mnemonic == "bl" and target in END else text if mnemonic == "bl"
                          else f"{mnemonic} rel{target - record['address']}")
        elif mnemonic in IMMEDIATE:
            parts = text[len(mnemonic):].strip().split(",")
            normal.append(f"{mnemonic} {','.join(parts[:1] if mnemonic in ('li', 'lis', 'cmpwi', 'cmplwi') else parts[:-1])},#")
        else:
            normal.append(text)
    return hashlib.sha256(json.dumps(normal).encode()).hexdigest()[:10]


def shape_groups(db):
    """{shape key: [entries]} over the 95 routines."""
    groups = {}
    for entry, end in ROUTINES:
        groups.setdefault(shape_key(routine_records(db, entry, end)), []).append(entry)
    return groups


# The adapter (compile_recomp.OWNER_REPLACEMENTS names it for each hooked entry).
OWNER = "league_engine_adapter"
INCLUDES = ROOT / "native" / "league_engine_routines.inc"
ROUTINE = re.compile(r'LEAGUE_ENGINE_(ROUTINE|DRAFT)\(\s*(0x[0-9a-fA-F]+),\s*(0x[0-9a-fA-F]+),\s*([\w|]+(?: \| [\w]+)*),\s*"([0-9a-f]+)"')
INCLUDE = re.compile(r'#include "(league_engine_routines_\w+\.inc)"')


def routine_lines(path=INCLUDES):
    """The text of league_engine_routines.inc with the block files it includes (empty while the file does not exist: nothing is
    routed)."""
    if not path.exists():
        return ""
    text = path.read_text()
    return text + "".join((path.parent / name).read_text() for name in INCLUDE.findall(text)
                          if (path.parent / name).exists())


def rewritten(path=INCLUDES, drafts=False):
    """(entry, end, digest) of each routine whose C++ is verified and routed (LEAGUE_ENGINE_ROUTINE), with drafts also the
    LEAGUE_ENGINE_DRAFT ones, which only check tools run."""
    found = sorted((int(entry, 16), int(end, 16), digest) for stage, entry, end, _, digest in
                   ROUTINE.findall(routine_lines(path)) if drafts or stage == "ROUTINE")
    for entry, end, _ in found:
        if ALL_END.get(entry) != end:
            raise ValueError(f"league_engine_routines.inc: {entry:x}-{end:x} is not a routine of the league engine's families")
    if len({entry for entry, _, _ in found}) != len(found):
        raise ValueError("A league engine routine is listed twice")
    return found


# The entries the generator hooks: the ones league_engine_routines*.inc lists (an unlisted entry keeps its generated body and
# carries no hook; a draft declines outside a checker).
LEAGUE_ENGINE_ENTRIES = ENTRIES + ENGLISH_ENTRIES
# (an entry another owner still holds is not hooked here: OWNED_ELSEWHERE)
LEAGUE_ENGINE_HOOKED = tuple(entry for entry, _, _ in rewritten(drafts=True) if entry not in OWNED_ELSEWHERE)
# The families whose every entry the generator requires routed (LEAGUE_ENGINE_ROUTINE).
COMPLETE = frozenset({"italy", "england"})


def require_league_engine_index(db, path=INCLUDES, complete=None):
    """Every listed routine's original instructions are still the ones its C++ follows."""
    complete = (COMPLETE if complete is None else frozenset(FAMILIES) if complete is True else frozenset() if complete is False
                else frozenset(complete))
    registered = rewritten(path, drafts=True)
    routed = {entry for entry, _, _ in rewritten(path)}
    for family in (name for name in FAMILIES if name in complete):
        if not set(FAMILIES[family]) <= routed:
            raise ValueError(f"{FAMILY_NAMES[family]} require all {len(FAMILIES[family])} entries routed")
    for entry, end, expected in registered:
        name = "English league" if family_of(entry) == "england" else "Italian series"
        body = routine_records(db, entry, end)
        if [r["address"] for r in body] != [a for a in range(entry, end, 4) if a not in ALL_UNREACHABLE]:
            raise ValueError(f"Missing {name} instructions at {entry:x}")
        actual = digest(body)
        if actual != expected:
            raise ValueError(f"{name} routine {entry:x} changed in the export (digest {actual}, "
                             f"league_engine_routines.inc pins {expected})")


def league_engine_hook(address):
    return f"if (try_modern_league_engine(s, 0x{address:x})) return true;"


def require_league_engine_hooks(page, instructions, code):
    """Each hooked entry on the page carries the hook once, before its first step; an unhooked entry carries none."""
    addresses = {r["address"] for r in instructions}
    for entry, _ in ALL_ROUTINES:
        # An entry another owner holds carries that owner's hook (its own audit checks it).
        if entry >> 12 != page or entry not in addresses or entry in OWNED_ELSEWHERE:
            continue
        hook, step = league_engine_hook(entry), f"s.step(0x{entry:x});"
        fragment = code.split(f"i_{entry:x}:", 1)[-1].split(f"i_{entry + 4:x}:", 1)[0]
        if entry not in LEAGUE_ENGINE_HOOKED:
            if hook in code:
                raise ValueError(f"Unexpected league engine hook at {entry:x}")
            continue
        if code.count(hook) != 1 or hook not in fragment or step not in fragment or fragment.index(hook) > fragment.index(step):
            raise ValueError(f"Missing or misplaced league engine hook at {entry:x}")


def role_table():
    """The lines of native/league_engine_checks_roles.inc: one `{series, Role::role, entry, end},` per routine (the checker's
    case lists look entries up by series and role; tools/test_league_engine_audit.py keeps the file equal to this output)."""
    return "".join(f"{{{ALL_PROFILE_OF[entry]}, Role::{ALL_ROLE[entry]}, 0x{entry:x}, 0x{end:x}}},\n" for entry, end in ALL_ROUTINES)


def main():
    """Print each routine's module, role, digest and instruction count, for new lines of league_engine_routines*.inc."""
    import argparse
    import sqlite3
    parser = argparse.ArgumentParser()
    parser.add_argument("entries", nargs="*", help="routines to print (default: all)")
    parser.add_argument("--export", type=Path, default=ROOT / ".local/current/export")
    parser.add_argument("--entries", dest="list_entries", action="store_true",
                        help="print every entry alone (for cm-world-replay --census)")
    parser.add_argument("--roles", action="store_true", help="print native/league_engine_checks_roles.inc")
    args = parser.parse_args()
    if args.roles:
        print(role_table(), end="")
        return
    if args.list_entries:
        for entry, _ in ALL_ROUTINES:
            print(f"0x{entry:x}")
        return
    if not (args.export / "instructions.sqlite").is_file():
        raise SystemExit("Private export unavailable: the inventory cannot be read (this is not a pass)")
    db = sqlite3.connect((args.export / "instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True)
    wanted = {int(e, 16) for e in args.entries}
    done = {entry for entry, _, _ in rewritten()}
    drafted = {entry for entry, _, _ in rewritten(drafts=True)} - done
    total = 0
    for entry, end in ALL_ROUTINES:
        if wanted and entry not in wanted:
            continue
        records = routine_records(db, entry, end)
        total += len(records)
        stage = " (C++)" if entry in done else " (draft)" if entry in drafted else ""
        print(f"0x{entry:x} 0x{end:x} {digest(records)} {len(records):5} {ALL_PROFILE_OF[entry]} {ALL_ROLE[entry]}{stage}")
    print(f"{total} instructions")


if __name__ == "__main__":
    main()
