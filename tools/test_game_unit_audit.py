"""Certify GAME.CPP's 30 entries, the unit's bounds and which of them are routed to C++ (the 27 of the blocks `leaves`, `helpers`, `lifecycle`, `middle`, `squad` and `chain`).

The private export is required evidence, rather than a reason to skip tests. Production ownership is asserted, not skipped:
exactly the routed entries are listed, owned and hooked, and the hook checker rejects a page that carries a hook for an entry
that is not hooked or lacks one for an entry that is.
"""
from contextlib import closing
import json
from pathlib import Path
import re
import sqlite3
import tempfile
import unittest
from unittest import mock

import game_unit_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
TOC = 0x108bba90
SLOT = re.compile(r'(-?0x[0-9a-f]+)\(r2\)')
CONTRACTS = (
    (0x10118ec0, 0x10118eec, 11, '82fd4b1e572aaa55'), (0x10118ef0, 0x10118fd4, 57, '9fa8aca72c872268'),
    (0x10118fe0, 0x1011906c, 35, '3873c0dd8d408000'), (0x10119070, 0x10119524, 301, '9e22df73216c3595'),
    (0x10119530, 0x10119e88, 598, '933d9ed099ea0a06'), (0x10119e90, 0x1011aa54, 753, '1456d32d2384cc84'),
    (0x1011aa60, 0x1011b324, 561, 'cce0d4c6067693bd'), (0x1011b330, 0x1011b678, 210, 'b9b201186f38f0c0'),
    (0x1011b680, 0x1011b70c, 35, '7668a7664b62f9d5'), (0x1011b710, 0x1011b920, 132, 'c09630f88e526e9b'),
    (0x1011b920, 0x1011c32c, 643, '3920e0be49d6b5a2'), (0x1011c330, 0x10131070, 21328, 'db31ef6f27d6c835'),
    (0x10131070, 0x1013151c, 299, 'a760bc45bbe5d1b7'), (0x10131520, 0x101317c0, 168, '9416c3dad3a8f010'),
    (0x101317c0, 0x10131dc8, 386, '5a94bea2aed509b5'), (0x10131dd0, 0x10131e08, 14, 'fd86fe899c4fe4eb'),
    (0x10131e10, 0x1013aca0, 9124, '56551ce7ea1a78bf'), (0x1013aca0, 0x1013acec, 19, '9d524f0c1447f35f'),
    (0x1013acf0, 0x1013ad04, 5, '704d70a4aa63fa7d'), (0x1013ad10, 0x1013ad48, 14, 'c96afec6ec1b9443'),
    (0x1013ad50, 0x1013ae10, 48, '9fc1785d9df642ec'), (0x1013ae10, 0x1013ae4c, 15, 'c128ec07a890da8a'),
    (0x1013ae50, 0x1013afbc, 91, 'a40c964284c19810'), (0x1013afc0, 0x1013b03c, 31, '813dac8adb38653a'),
    (0x1013b040, 0x1013cd08, 1842, 'defcfdb2146f82d6'), (0x1013cd10, 0x1013d7a0, 676, '168f065784854b33'),
    (0x1013d7a0, 0x1013edc8, 1418, '170218f29dfccb79'), (0x1013edd0, 0x1013ef3c, 91, 'fdfc80976b42e5f3'),
    (0x1013ef40, 0x1013effc, 47, 'f56e413b06644e7c'), (0x1013f000, 0x1013f02c, 11, 'db3d4cbb7bf7654a'),
)
# Calls from outside the unit, per entry: 6 sites, every one a `bl` of an entry (MAIN.CPP: the start-up, the run and the
# shut-down twice; SETUP.CPP: 0x10119070; the engine start-up table: the initializer).
INCOMING = {0x10118ec0: 1, 0x10118ef0: 1, 0x10118fe0: 2, 0x10119070: 1, 0x1013f000: 1}
# Entries other routines of the unit call (0x10119e90 also calls itself).
CROSS = {0x10119530, 0x10119e90, 0x1011aa60, 0x1011b330, 0x1011b680, 0x1011b710, 0x1011b920, 0x1011c330, 0x10131070,
         0x10131520, 0x101317c0, 0x10131e10, 0x1013aca0, 0x1013ad50, 0x1013ae10, 0x1013ae50, 0x1013afc0, 0x1013b040,
         0x1013cd10, 0x1013d7a0, 0x1013edd0, 0x1013ef40}
CALLS_INTO_UNIT = 240  # 6 from outside, 233 from other routines, 1 recursive (0x1011a5b8 -> 0x10119e90)
ASSERT_LINES = (
    (0x10131628, 5347), (0x10131850, 5453), (0x1013191c, 5463), (0x1013198c, 5472),
    (0x101319fc, 5481), (0x10131ef0, 5739), (0x10131fb0, 5754), (0x10132078, 5781),
)
ASSERT_ROUTINES = (0x10131520, 0x101317c0, 0x10131e10)
ENTRIES = tuple(a for a, _, _, _ in CONTRACTS)
# The routed entries: the block `leaves` (the qsort comparators 0x1013acf0 and 0x1013ad10, 0x1013aca0, 0x1013ae10, 0x1013ad50,
# the descriptor target 0x10131dd0 and 0x1013ef40) the block `helpers` (the eight callers and passes) and the block `lifecycle` (the run, start-up and shut-down, the day loop, the daily
# schedule and the pooled generator's draw), the block `middle` (the game driver and the three passes over clubs and people), the block `squad` (0x1013d7a0) and the block `chain` (0x1013b040), the block `develop` (0x10131e10) and the block `daily` (0x1011c330).
ROUTED = {0x1013aca0, 0x1013acf0, 0x1013ad10, 0x1013ad50, 0x1013ae10, 0x10131dd0, 0x1013ef40,
          0x1013ae50, 0x1013afc0, 0x1013edd0, 0x1011b680, 0x1011b710, 0x1011b330, 0x10131520, 0x101317c0,
          0x10118ec0, 0x10118ef0, 0x10118fe0, 0x10119070, 0x10131070, 0x10119e90,
          0x10119530, 0x1011aa60, 0x1011b920, 0x1013cd10, 0x1013d7a0, 0x1013b040, 0x10131e10, 0x1011c330}
# Written but not routed: GAME_UNIT_DRAFT entries run in the check tools only (their page carries the hook, which declines outside a checker). None now: the
# daily pass 0x1011c330, written in sections, was the last.
DRAFTS = set()
# The pool (TOC -0x54ec): a zero byte, "nomemcheck", the texts, then the name and the version format.
POOL = 0x107a7524
NAME = 0x107a7558
POOL_USERS = (0x10118f04, 0x10119210, 0x10131148, 0x10131544, 0x101317f0, 0x10131e68)
POOL_USER_ENTRIES = (0x10118ef0, 0x10119070, 0x10131070, 0x10131520, 0x101317c0, 0x10131e10)
# The unit's TOC slot block -0x5508..-0x54ec: 8 slots, every load inside the unit, with their loads' number and range.
SLOT_BLOCK = (-0x5508, -0x54ec)
SLOT_LOADS = {-0x5508: (3, 0x1013357c, 0x101335ac), -0x5504: (1, 0x10131f58, 0x10131f58), -0x5500: (1, 0x10131080, 0x10131080),
              -0x54fc: (1, 0x10130fa0, 0x10130fa0), -0x54f8: (39, 0x1011cf84, 0x10131e48),
              -0x54f4: (10, 0x10119e9c, 0x1013d7b0), -0x54f0: (1, 0x1011955c, 0x1011955c),
              -0x54ec: (6, 0x10118f04, 0x10131e68)}
# Three of them are function descriptors (the comparators and the destructor-like callback); their data words and codes.
DESCRIBED = (0x108b8aac, 0x1013acf0), (0x108b8ab4, 0x1013ad10), (0x108b8abc, 0x10131dd0)
DESCRIPTOR_SLOTS = {-0x5504: (0x10131f58, 0x108b8aac, 0x1013acf0), -0x54fc: (0x10130fa0, 0x108b8ab4, 0x1013ad10),
                    -0x54f0: (0x1011955c, 0x108b8abc, 0x10131dd0)}
# The descriptor run's neighbours: FORMATION.CPP's last, HALL_OF_FAME.CPP's first.
RUN_NEIGHBOURS = (0x108b8aa4, 0x10110c80), (0x108b8ac4, 0x10143180)
# The neighbours' pools and slots: FORMATION.CPP (-0x550c, name at +0xe, last load 0x10118a58) and GAME_CONFIG.CPP (-0x54e8,
# name at +0x16, first load 0x1013f048); their last and first assertion lines.
PREVIOUS = (-0x550c, 0x107a6c2c, b'FORMATION.CPP\0', 0xe, 0x10118a58)
NEXT = (-0x54e8, 0x107a78bc, b'GAME_CONFIG.CPP\0', 0x16, 0x1013f048)
PREVIOUS_LAST_LINE = (0x10118e50, 251)
NEXT_FIRST_LINE = (0x1013f0b8, 84)
# Entries the 2026-11-22 inventory did not attribute to the unit.
ADDED = {0x1013acf0, 0x1013ad10, 0x1013f000}
REMOVED = set()
# The unit's globals set by its closing initializer: TOC -0x7b80 (shared by the whole program) and -0x7434 (read by the
# unit and SETUP.CPP).
INITIALIZER_SLOT = (-0x7434, 0x1091edc8, 11, 8)


def require_export(path):
    if not (path / 'instructions.sqlite').is_file():
        raise RuntimeError('Private GAME.CPP export unavailable; inventory cannot be certified')


class GameUnitAuditTests(unittest.TestCase):
    slot_loads = None

    @classmethod
    def setUpClass(cls):
        require_export(EXPORT)
        cls.program = json.loads((EXPORT / 'program.json').read_text())
        cls.segments = [(s['address'], (EXPORT / s['file']).read_bytes())
                        for s in cls.program['segments'] if 'file' in s]
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            cls.records = routine_records(db, *audit.MODULE)
        cls.by_address = {r['address']: r for r in cls.records}

    def original_bytes(self, address, count):
        for start, contents in self.segments:
            if start <= address and address + count <= start + len(contents):
                return contents[address - start:address - start + count]
        self.fail(f'Original bytes unavailable at {address:x}')

    def word(self, address):
        return int.from_bytes(self.original_bytes(address, 4), 'big')

    def loads(self, slot):
        """Addresses of the instructions that use `slot(r2)`, in order (one scan of the export)."""
        if GameUnitAuditTests.slot_loads is None:
            found = {}
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                for address, body in db.execute("SELECT address, body FROM instructions WHERE body LIKE '%(r2)%' "
                                                'ORDER BY address'):
                    match = SLOT.search(json.loads(body)['assembly'])
                    if match:
                        found.setdefault(int(match.group(1), 16), []).append(address)
            GameUnitAuditTests.slot_loads = found
        return GameUnitAuditTests.slot_loads.get(slot, [])

    def entry_of(self, address):
        return next((s for s, e in audit.ROUTINES if s <= address < e), None)

    def assertion_sites(self, start, end, assembly=None):
        """(call address, line) of each `bl 0x1077b720` (the assertion's sprintf) whose `li r8,line` precedes it."""
        assembly = assembly or self.by_address
        found = []
        addresses = sorted(a for a in assembly if start <= a < end)
        for address in addresses:
            if assembly[address]['assembly'] != 'bl 0x1077b720':
                continue
            for back in range(address - 4, address - 80, -4):
                text = assembly.get(back, {}).get('assembly', '')
                if text.startswith('bl '):
                    break
                match = re.fullmatch(r'li r8,(-?0x[0-9a-f]+|-?\d+)', text)
                if match:
                    found.append((address, int(match.group(1), 0)))
                    break
            else:
                found.append((address, None))
        return found

    def test_exact_entries_and_original_digests(self):
        self.assertEqual(audit.MODULE, (0x10118ec0, 0x1013f02c))
        self.assertEqual(audit.ROUTINES, tuple((a, b) for a, b, _, _ in CONTRACTS))
        self.assertEqual(audit.GAME_UNIT_ENTRIES, ENTRIES)
        self.assertEqual(len(ENTRIES), 30)
        self.assertEqual(len(self.records), 38963)
        self.assertEqual(sum(count for _, _, count, _ in CONTRACTS), 38963)
        for start, end, count, expected in CONTRACTS:
            body = [r for r in self.records if start <= r['address'] < end]
            self.assertEqual(len(body), count)
            self.assertEqual(digest(body), expected)
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            audit.require_game_unit_index(db, complete=False)

    def test_exactly_the_routed_blocks_are_routed_and_hooked_and_the_hook_checks_fail_when_they_should(self):
        from compile_recomp import OWNER_REPLACEMENTS, SEMANTIC_REPLACEMENTS, generate_page
        pinned = {a: (b, d) for a, b, _, d in CONTRACTS}
        self.assertTrue(audit.COMPLETE)
        listed = audit.rewritten(drafts=True)
        for entry, end, expected in listed:
            self.assertEqual(pinned[entry], (end, expected))
        self.assertEqual({entry for entry, _, _ in listed}, ROUTED | DRAFTS)
        self.assertEqual({entry for entry, _, _ in audit.rewritten()}, ROUTED)
        self.assertEqual(set(audit.GAME_UNIT_HOOKED), ROUTED | DRAFTS)
        self.assertNotIn(audit.ENGINE_INITIALIZER, ROUTED)
        # The adapter owns exactly the routed entries. The one entry another audit owns is the engine initializer, which
        # this unit never hooks: its owner stays the engine-initialization adapter.
        for entry in ENTRIES:
            owners = [owner for at, owner in OWNER_REPLACEMENTS if at == entry]
            semantic = [owner for at, owner in SEMANTIC_REPLACEMENTS if at == entry]
            other = ['engine_initialization_adapter'] if entry == audit.ENGINE_INITIALIZER else []
            self.assertEqual(owners, ([audit.OWNER] if entry in ROUTED | DRAFTS else []) + other, hex(entry))
            self.assertEqual(semantic, other, hex(entry))
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            # Every entry but the engine initializer is routed, so the completeness check passes.
            audit.require_game_unit_index(db)
        selected = set(self.by_address)
        # Every page of the unit: its hooked entries carry the hook once, before the first step; the others none.
        for page in sorted({entry >> 12 for entry in ENTRIES}):
            part = [r for r in self.records if r['address'] >> 12 == page]
            normal = generate_page(page, part, selected, userops=self.program['userops'])
            audit.require_game_unit_hooks(page, part, normal)
            on_page = [entry for entry in ENTRIES if entry >> 12 == page]
            hooked = [entry for entry in on_page if entry in ROUTED | DRAFTS]
            # The adapter header is included by every page that carries one of the unit's hooks (and by the callers' pages,
            # where the call sites reach the owner in place).
            if hooked:
                self.assertIn('#include "game_unit_adapter.hpp"', normal, hex(page))
            for entry in on_page:
                hook = audit.game_unit_hook(entry)
                step = f's.step(0x{entry:x});'
                if entry not in ROUTED | DRAFTS:
                    self.assertNotIn(hook, normal)
                    # An entry that carries an owner's hook of its own (the engine initializer) has no plain step.
                    if step not in normal:
                        continue
                    # An unrouted entry given a hook is rejected.
                    with self.assertRaisesRegex(ValueError, 'Unexpected'):
                        audit.require_game_unit_hooks(page, part, normal.replace(step, hook + '\n' + step, 1))
                    # A hooked entry (simulated) without its hook, or with it misplaced, is rejected.
                    with mock.patch.object(audit, 'GAME_UNIT_HOOKED', audit.GAME_UNIT_HOOKED + (entry,)):
                        with self.assertRaisesRegex(ValueError, 'Missing or misplaced'):
                            audit.require_game_unit_hooks(page, part, normal)
                    continue
                fragment = normal.split(f'i_{entry:x}:', 1)[-1].split(f'i_{entry + 4:x}:', 1)[0]
                self.assertEqual(normal.count(hook), 1)
                self.assertIn(hook, fragment)
                self.assertLess(fragment.index(hook), fragment.index(step))
                moved = normal.replace(hook, '').replace(step, step + '\n' + hook, 1)
                for broken in (normal.replace(hook, ''), normal.replace(hook, hook + '\n' + hook), moved):
                    with self.assertRaisesRegex(ValueError, 'Missing or misplaced'):
                        audit.require_game_unit_hooks(page, part, broken)
                # An entry that is not hooked is simulated: its hook is then unexpected.
                with mock.patch.object(audit, 'GAME_UNIT_HOOKED', tuple(e for e in audit.GAME_UNIT_HOOKED if e != entry)):
                    with self.assertRaisesRegex(ValueError, 'Unexpected'):
                        audit.require_game_unit_hooks(page, part, normal)

    def test_unit_bounds_are_its_pool_assertion_lines_slots_descriptors_and_neighbours(self):
        pool = self.word(TOC - 0x54ec)
        self.assertEqual(pool, POOL)
        self.assertEqual(self.original_bytes(NAME, 9), b'GAME.CPP\0')
        self.assertEqual(NAME - pool, 0x34)
        self.assertEqual(self.original_bytes(pool, 0x35), b'\0nomemcheck\0Initialising Leagues\0Updating game data\0GAME.CPP\0'[:0x35])
        self.assertEqual(self.original_bytes(NAME + 9, 13), b'v%s %s.%s %d\0')
        self.assertEqual(self.original_bytes(NAME + 0x16, 6), b'Error\0')
        self.assertIn(b'Updating game data\0GAME.CPP\0', self.original_bytes(pool, 0x60))
        for text in (b'SI_DATA\0', b'logo.rgn\0', b'exit_splash.rgn\0'):
            self.assertIn(text, self.original_bytes(pool, 0xc0))
        # The pool's six users lie inside the span, in six routines, first and last as in the docstring.
        users = self.loads(-0x54ec)
        self.assertEqual(tuple(users), POOL_USERS)
        self.assertEqual(tuple(self.entry_of(a) for a in users), POOL_USER_ENTRIES)
        # The assertion lines (the sprintf of the version format, line in r8) rise with the address; every sprintf is
        # one of them, in three routines, each preceded by the splitter 0x10739890 and a load of the name (+0x34).
        found = self.assertion_sites(*audit.MODULE)
        self.assertEqual(found, list(ASSERT_LINES))
        lines = [v for _, v in ASSERT_LINES]
        self.assertEqual(lines, sorted(set(lines)))
        self.assertEqual((lines[0], lines[-1]), (5347, 5781))
        self.assertEqual(tuple(sorted({self.entry_of(a) for a, _ in ASSERT_LINES})), ASSERT_ROUTINES)
        splitters = [a for a, r in self.by_address.items() if r['assembly'] == 'bl 0x10739890']
        self.assertEqual(len(splitters), len(ASSERT_LINES))
        for address, _ in ASSERT_LINES:
            self.assertIn('bl 0x10739890', [self.by_address[a]['assembly'] for a in range(address - 0x40, address, 4)
                                            if a in self.by_address])
            self.assertTrue(any(re.fullmatch(r'addi r3,r\d+,0x34', self.by_address[a]['assembly'])
                                for a in range(address - 0x40, address, 4) if a in self.by_address), hex(address))
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            previous = {r['address']: r for r in routine_records(db, 0x10118e00, 0x10118ec0)}
            following = {r['address']: r for r in routine_records(db, 0x1013f0a0, 0x1013f0c0)}
        self.assertEqual(self.assertion_sites(0x10118e00, 0x10118ec0, previous), [PREVIOUS_LAST_LINE])
        self.assertEqual(self.assertion_sites(0x1013f0a0, 0x1013f0c0, following), [NEXT_FIRST_LINE])
        # The slot block: 8 slots, every load inside the unit, each slot loaded, first and last as in the docstring.
        slots = range(SLOT_BLOCK[0], SLOT_BLOCK[1] + 4, 4)
        self.assertEqual(len(slots), 8)
        all_loads = []
        for slot in slots:
            found_loads = self.loads(slot)
            count, first, last = SLOT_LOADS[slot]
            self.assertEqual((len(found_loads), found_loads[0], found_loads[-1]), (count, first, last), hex(slot))
            self.assertTrue(all(audit.MODULE[0] <= a < audit.MODULE[1] for a in found_loads), hex(slot))
            self.assertTrue(all(self.entry_of(a) for a in found_loads), hex(slot))
            all_loads += found_loads
        self.assertEqual((min(all_loads), max(all_loads)), (0x10118f04, 0x1013d7b0))
        # The neighbours' blocks: the previous unit's pool and its last slot (-0x550c) are loaded by FORMATION.CPP alone,
        # the next unit's first slot (-0x54e8) from 0x1013f048 on; neither load lies in this unit.
        for (slot, target, name, offset, edge), side in ((PREVIOUS, 'previous'), (NEXT, 'next')):
            self.assertEqual(self.word(TOC + slot), target)
            self.assertEqual(self.original_bytes(target + offset, len(name)), name)
            found_loads = self.loads(slot)
            self.assertFalse(any(audit.MODULE[0] <= a < audit.MODULE[1] for a in found_loads), side)
            self.assertEqual(max(found_loads) if side == 'previous' else min(found_loads), edge)
        self.assertLess(self.loads(PREVIOUS[0])[-1], audit.MODULE[0])
        self.assertGreater(self.loads(NEXT[0])[0], audit.MODULE[1])
        # Three slots name descriptors, loaded by the unit's routines alone; the descriptors' words are (code, TOC).
        for address, code in DESCRIBED:
            self.assertEqual(self.word(address), code)
            self.assertEqual(self.word(address + 4), TOC)
            self.assertIn(code, ENTRIES)
        for slot, (load, address, code) in DESCRIPTOR_SLOTS.items():
            self.assertEqual(self.loads(slot), [load])
            self.assertTrue(self.entry_of(load))
            self.assertEqual(self.word(TOC + slot), address)
            self.assertEqual(self.word(address), code)
        # They are consecutive in the data run, after FORMATION.CPP's last and before HALL_OF_FAME.CPP's first.
        for address, code in RUN_NEIGHBOURS:
            self.assertEqual((self.word(address), self.word(address + 4)), (code, TOC))
            self.assertNotIn(code, ENTRIES)
        self.assertEqual(RUN_NEIGHBOURS[0][0] + 8, DESCRIBED[0][0])
        self.assertEqual([b - a for (a, _), (b, _) in zip(DESCRIBED, DESCRIBED[1:])], [8, 8])
        self.assertEqual(DESCRIBED[-1][0] + 8, RUN_NEIGHBOURS[1][0])
        # The first entry and the last are routine starts and ends.
        self.assertEqual(self.by_address[0x10118ec0]['assembly'], 'mfspr r0,LR')
        self.assertEqual(self.by_address[0x1013f028]['assembly'], 'blr')
        self.assertEqual(self.word(0x1013f02c), 0)

    def test_all_incoming_edges_are_calls_of_entries_and_no_external_fallthrough(self):
        incoming = {}
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            for address, body in db.execute(
                    "SELECT DISTINCT i.address,i.body FROM instructions i,json_each(i.body,'$.flows') f "
                    'WHERE f.value>=? AND f.value<? ORDER BY i.address', audit.MODULE):
                if audit.MODULE[0] <= address < audit.MODULE[1]:
                    continue
                record = json.loads(body)
                for target in record['flows']:
                    if audit.MODULE[0] <= target < audit.MODULE[1]:
                        self.assertEqual(record['flow'], 'UNCONDITIONAL_CALL', hex(address))
                        self.assertIn(target, ENTRIES)
                        incoming[target] = incoming.get(target, 0) + 1
            fallthroughs = list(db.execute(
                "SELECT address FROM instructions WHERE json_extract(body,'$.fallthrough')>=? "
                "AND json_extract(body,'$.fallthrough')<? AND (address<? OR address>=?)",
                (*audit.MODULE, *audit.MODULE)))
            # Every call into the span, whoever makes it, targets an entry (no function hides inside a routine).
            calls = [(address, target) for address, body, target in db.execute(
                "SELECT i.address,i.body,f.value FROM instructions i,json_each(i.body,'$.flows') f "
                "WHERE f.value>=? AND f.value<? AND json_extract(i.body,'$.flow')='UNCONDITIONAL_CALL'",
                audit.MODULE)]
        self.assertEqual(incoming, INCOMING)
        self.assertEqual(sum(incoming.values()), 6)
        self.assertEqual(fallthroughs, [])
        self.assertEqual(len(calls), CALLS_INTO_UNIT)
        self.assertTrue(all(target in ENTRIES for _, target in calls))
        # The callers outside: MAIN.CPP, SETUP.CPP and the engine start-up table, none of them FORMATION.CPP or
        # GAME_CONFIG.CPP.
        outside = sorted(a for a, t in calls if not audit.MODULE[0] <= a < audit.MODULE[1])
        self.assertEqual(outside, [0x10000018, 0x10346b80, 0x1076f340, 0x1076f3ac, 0x1076f74c, 0x1076f814])
        self.assertEqual(sum(1 for a, t in calls if a == 0x1011a5b8 and t == 0x10119e90), 1)

    def test_cross_edges_are_calls_of_entries_jumps_stay_inside_and_no_table_names_the_unit(self):
        cross = set()
        for start, end in audit.ROUTINES:
            for record in self.records:
                if not start <= record['address'] < end:
                    continue
                targets = record['flows'] + ([record['fallthrough']] if record.get('fallthrough') is not None else [])
                # No jump table: no computed branch anywhere in the unit.
                self.assertNotIn('COMPUTED', record['flow'], hex(record['address']))
                self.assertNotIn(record['assembly'], ('bctr', 'bctrl'), hex(record['address']))
                for target in targets:
                    if not start <= target < end:
                        # No tail call and no branch out of a routine: only calls leave it.
                        self.assertEqual(record['flow'], 'UNCONDITIONAL_CALL', hex(record['address']))
                        if audit.MODULE[0] <= target < audit.MODULE[1]:
                            self.assertIn(target, ENTRIES)
                            cross.add(target)
        self.assertEqual(cross, CROSS)
        self.assertEqual([s for s in self.program['symbols']
                          if audit.MODULE[0] <= s['address'] < audit.MODULE[1]], [])

    def test_every_entry_is_called_by_a_descriptor_or_another_entry_or_a_caller_outside(self):
        named = {code for _, code in DESCRIBED}
        for entry in ENTRIES:
            self.assertTrue(entry in INCOMING or entry in CROSS or entry in named, hex(entry))
        # The three that only a descriptor names: the comparators and the callback.
        self.assertEqual(named - CROSS - set(INCOMING), named)

    def test_every_instruction_and_unreachable_word_accounted(self):
        addresses = set()
        for start, end in audit.ROUTINES:
            records = [r for r in self.records if start <= r['address'] < end]
            self.assertEqual([r['address'] for r in records],
                             [a for a in range(start, end, 4) if a not in audit.UNREACHABLE])
            self.assertEqual(records[-1]['assembly'], 'blr')
            addresses.update(range(start, end, 4))
        self.assertEqual(audit.UNREACHABLE, frozenset())
        # Between routines only zero padding; nothing between FORMATION.CPP's last word and GAME_CONFIG.CPP's first.
        for address in set(range(*audit.MODULE, 4)) - addresses:
            self.assertEqual(self.word(address), 0)
            self.assertNotIn(address, self.by_address)
        self.assertEqual(self.word(0x10118eb8), 0x4e800020)
        self.assertEqual(self.word(0x10118ebc), 0)
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            self.assertEqual(routine_records(db, 0x10118ebc, 0x10118ec0), [])
            self.assertEqual([r['assembly'] for r in routine_records(db, 0x10118eb8, 0x10118ebc)], ['blr'])
            self.assertEqual([r['assembly'] for r in routine_records(db, 0x1013f030, 0x1013f034)], ['mfspr r0,LR'])

    def test_no_other_pointer_names_the_unit(self):
        code_end = self.segments[0][0] + len(self.segments[0][1])
        found = {}
        for base, contents in self.segments:
            for offset in range(0, len(contents) - 3, 4):
                target = int.from_bytes(contents[offset:offset + 4], 'big')
                address = base + offset
                if audit.MODULE[0] <= target < audit.MODULE[1] and address >= code_end:
                    found[address] = target
        self.assertEqual(found, {address: code for address, code in DESCRIBED})

    def test_the_weakest_bounds_the_first_run_and_the_closing_initializer(self):
        # 0x10118ec0, the application's run: loads no slot of either block and asserts nothing; its callee is the unit's driver.
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            first = [r['assembly'] for r in routine_records(db, 0x10118ec0, 0x10118eec)]
        self.assertEqual(first[:6], ['mfspr r0,LR', 'li r3,0x0', 'stw r0,0x8(r1)', 'stwu r1,-0x40(r1)',
                                     'bl 0x107474a0', 'bl 0x10119530'])
        self.assertFalse(any('(r2)' in text for text in first))
        driver = [a for a in self.loads(-0x54f0)]
        self.assertEqual(self.entry_of(driver[0]), 0x10119530)
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            callers = [a for a, in db.execute(
                "SELECT i.address FROM instructions i,json_each(i.body,'$.flows') f WHERE f.value=? "
                "AND json_extract(i.body,'$.flow')='UNCONDITIONAL_CALL' ORDER BY i.address", (0x10119530,))]
            # MAIN.CPP calls the start-up, the run and the shut-down from its own routines (0x1076f2e0, 0x1076f730, 0x1076f7d0).
            main_calls = {a: t for a, t in db.execute(
                "SELECT i.address,f.value FROM instructions i,json_each(i.body,'$.flows') f WHERE i.address IN (?,?,?,?) "
                "AND json_extract(i.body,'$.flow')='UNCONDITIONAL_CALL'", (0x1076f340, 0x1076f3ac, 0x1076f74c, 0x1076f814))}
        self.assertEqual(callers, [0x10118ed4])
        self.assertEqual(main_calls, {0x1076f340: 0x10118ef0, 0x1076f3ac: 0x10118ec0, 0x1076f74c: 0x10118fe0,
                                      0x1076f814: 0x10118fe0})
        # No routine of FORMATION.CPP (below 0x10118ec0) or GAME_CONFIG.CPP calls into the unit: the callers are outside both.
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            below = list(db.execute(
                "SELECT i.address FROM instructions i,json_each(i.body,'$.flows') f WHERE f.value>=? AND f.value<? "
                "AND i.address>=0x10110c80 AND i.address<0x10118ec0", audit.MODULE))
        self.assertEqual(below, [])
        # 0x1013f000, the closing static initializer: the engine start-up table owns it, the compiler puts a unit's
        # initializer at its end (the other audited units agree), and it sets a global the unit reads.
        from engine_initialization_audit import CONTRACTS as INITIALIZERS
        self.assertIn((audit.ENGINE_INITIALIZER, 0x1013f02c), [(a, b) for a, b, *_ in INITIALIZERS])
        self.assertEqual(audit.ROUTINES[-1][0], audit.ENGINE_INITIALIZER)
        import database_audit
        import hall_of_fame_audit
        self.assertEqual(database_audit.ROUTINES[-1][0], database_audit.INITIALIZER)
        self.assertEqual(hall_of_fame_audit.ROUTINES[-1][0], hall_of_fame_audit.ENGINE_STARTUP_ENTRY)
        self.assertEqual([self.by_address[a]['assembly'] for a in (0x1013f004, 0x1013f010, 0x1013f014, 0x1013f018)],
                         ['lwz r3,-0x7b80(r2)', 'bl 0x10715880', 'lwz r3,-0x7434(r2)', 'bl 0x10715880'])
        slot, address, total, ours = INITIALIZER_SLOT
        self.assertEqual(self.word(TOC + slot), address)
        found_loads = self.loads(slot)
        self.assertEqual(len(found_loads), total)
        self.assertEqual(sum(1 for a in found_loads if self.entry_of(a) in (0x10119070, 0x10119530)), ours)
        self.assertEqual(sum(1 for a in found_loads if self.entry_of(a) == audit.ENGINE_INITIALIZER), 1)
        self.assertEqual(sorted(a for a in found_loads if not self.entry_of(a)), [0x10347640, 0x1034c234])

    def test_inventory_matches_the_audit_or_the_known_pre_audit_gap(self):
        inventory = ROOT / '.local/inventory/inventory.json'
        if not inventory.exists():
            self.skipTest('no local inventory')
        data = json.loads(inventory.read_text())
        records = {int(r['entry'], 16): r for r in data['routines']}
        attributed = {entry for entry, r in records.items() if r['module'] == 'GAME.CPP'}
        ranges = [(int(row['start'], 16), int(row['end'], 16))
                  for row in data.get('audited', []) if row['module'] == 'GAME.CPP']
        if ranges:
            self.assertEqual(ranges, [audit.MODULE])
            self.assertEqual(attributed, set(ENTRIES))
            for entry, _, count, _ in CONTRACTS:
                self.assertEqual(records[entry]['attribution'], 'audited')
                self.assertEqual(records[entry]['instructions'], count, hex(entry))
            return
        # The 2026-11-22 inventory predates the audited module boundaries.
        self.assertEqual(len(attributed), 27)
        self.assertEqual(sum(records[e]['instructions'] for e in attributed), 38933)
        self.assertEqual(set(ENTRIES) - attributed, ADDED)
        self.assertEqual(attributed - set(ENTRIES), REMOVED)
        self.assertEqual(sum(count for _, _, count, _ in CONTRACTS) - 38933, 5 + 14 + 11)
        for entry in ADDED - {audit.ENGINE_INITIALIZER}:
            self.assertIsNone(records[entry]['module'])

    def test_no_routine_is_left_ambiguous_between_the_neighbours(self):
        self.assertEqual(audit.AMBIGUOUS_NEIGHBOURS, ())
        for entry, end, count, expected in audit.AMBIGUOUS_NEIGHBOURS:
            self.assertNotIn(entry, ENTRIES)

    def test_missing_export_stale_digest_and_bad_lines_are_failures(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(RuntimeError, 'cannot be certified'):
                require_export(Path(directory))
            candidate = Path(directory) / 'routines.inc'
            start, end, _, pinned = CONTRACTS[10]
            line = f'GAME_UNIT_DRAFT(0x{start:x}, 0x{end:x}, R3, "{pinned}", name)\n'
            candidate.write_text(line)
            self.assertEqual(audit.rewritten(candidate), [])
            self.assertEqual(audit.rewritten(candidate, drafts=True), [(start, end, pinned)])
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                audit.require_game_unit_index(db, candidate, complete=False)
                candidate.write_text(line.replace(pinned, '0000000000000000'))
                with self.assertRaisesRegex(ValueError, 'changed in the export'):
                    audit.require_game_unit_index(db, candidate, complete=False)
            with closing(sqlite3.connect(':memory:')) as db:
                db.execute('CREATE TABLE instructions(address INTEGER PRIMARY KEY, body TEXT NOT NULL)')
                candidate.write_text(line)
                with self.assertRaisesRegex(ValueError, 'Missing GAME.CPP instructions'):
                    audit.require_game_unit_index(db, candidate, complete=False)
            candidate.write_text(line + line)
            with self.assertRaisesRegex(ValueError, 'listed twice'):
                audit.rewritten(candidate, drafts=True)
            candidate.write_text(line.replace(f'0x{end:x}', f'0x{end + 4:x}'))
            with self.assertRaisesRegex(ValueError, 'is not a routine'):
                audit.rewritten(candidate, drafts=True)
            # A routed line counts without drafts, and the completeness check still fails while the rest is unlisted.
            candidate.write_text(line.replace('DRAFT', 'ROUTINE'))
            self.assertEqual(audit.rewritten(candidate), [(start, end, pinned)])
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                with self.assertRaisesRegex(ValueError, 'requires all 29'):
                    audit.require_game_unit_index(db, candidate, complete=True)
            # A block's own .inc, included from the main list, is read too.
            block = Path(directory) / 'game_unit_routines_block.inc'
            block.write_text(line)
            candidate.write_text('#include "game_unit_routines_block.inc"\n')
            self.assertEqual(audit.rewritten(candidate, drafts=True), [(start, end, pinned)])



def unhooked_review_calls(text):
    """The direct C++ calls of 0x1011b330 (review_human_news) not preceded, within their statement's neighbourhood, by the
    holiday-return hook that the generated page's entry runs (HOLIDAY_RETURN_HOOKS)."""
    sites = []
    for match in re.finditer(r'\breview_human_news\(c\b', text):
        if 'holiday_return::slot(c.s);' not in text[max(0, match.start() - 300):match.start()]:
            sites.append(text.count('\n', 0, match.start()) + 1)
    return sites


class EntryHookTests(unittest.TestCase):
    def test_direct_calls_of_the_news_review_run_the_holiday_hook_of_its_page_entry(self):
        # bbc5d6f3 called 0x1011b330 from the rewritten driver in C++, which skips the generated entry and its hook: a
        # holiday no longer ended on the date chosen in the calendar.
        from holiday_return_audit import HOLIDAY_RETURN_HOOKS
        self.assertEqual(HOLIDAY_RETURN_HOOKS[0x1011b330][1], 'holiday_return::slot(s);')
        calls = 0
        for path in sorted((ROOT / 'native').glob('game_unit*.cpp')):
            if 'checks' in path.name:
                continue
            text = path.read_text()
            calls += len(re.findall(r'\breview_human_news\(c\b', text))
            self.assertEqual(unhooked_review_calls(text), [], path.name)
            if 'holiday_return::slot(c.s);' in text:
                mutant = text.replace('holiday_return::slot(c.s);', '')
                self.assertNotEqual(unhooked_review_calls(mutant), [], f'{path.name}: the mutant without the hook passed')
        self.assertGreaterEqual(calls, 1, 'the driver\'s call')


if __name__ == '__main__':
    unittest.main()
