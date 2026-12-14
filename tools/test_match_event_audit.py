"""Complete match event pipeline boundaries."""
from contextlib import closing
from copy import deepcopy
import json
from pathlib import Path
import re
import sqlite3
import unittest

from compile_recomp import OWNER_REPLACEMENTS, SEMANTIC_REPLACEMENTS, generate_page, require_unique_semantic_replacements
import inspect
from make_match_event_reference import render_reference
from make_commentary_reference import REFERENCE_BODIES, render as render_commentary
from match_event_audit import (
    CONTRACTS, FRAGMENTS, MATCH_EVENT_ENTRIES, MATCH_EVENT_ROUTES, COMMENTARY_BODIES,
    COMMENTARY_ENTRIES, require_match_event_bodies,
    require_match_event_contract, require_match_event_edges,
    require_match_event_index, require_match_event_hooks, match_event_hook,
)

ROOT = Path(__file__).resolve().parent.parent
INPUT = ROOT / '.local/current/export'


class ScopeTests(unittest.TestCase):
    def test_nine_complete_roots_and_two_match_eng_takeovers(self):
        self.assertEqual(tuple(v[2] for v in CONTRACTS), (8, 31, 263, 350, 1346, 16, 48, 810, 45))
        self.assertEqual(sum(v[2] for v in FRAGMENTS), 2917)
        self.assertEqual(MATCH_EVENT_ENTRIES, (0x101e3180, 0x101fea10, 0x101ff1d0, 0x101ff5f0, 0x101ffb70, 0x10201080, 0x102010c0, 0x10201180, 0x10201e30))
        # Global offsets change as unrelated families move to native owners.
        self.assertEqual(tuple(e for e, m in SEMANTIC_REPLACEMENTS if m == 'match_event_adapter'),
                         MATCH_EVENT_ROUTES)
        owners = dict(OWNER_REPLACEMENTS)
        self.assertEqual([owners[e] for e in MATCH_EVENT_ENTRIES],
                         ['match_eng_adapter'] * 2 + ['match_event_adapter'] * 7)

    def test_duplicate_owners_fail(self):
        for entry in MATCH_EVENT_ROUTES:
            with self.assertRaises(ValueError):
                require_unique_semantic_replacements((*SEMANTIC_REPLACEMENTS, (entry, 'duplicate')))

    def test_external_interior_edges_fail_closed(self):
        for start, end, *_ in CONTRACTS + COMMENTARY_BODIES:
            require_match_event_edges([(0, start), (start, end - 4), (end - 4, end)])
            for target in (start + 4, end - 4):
                with self.subTest(root=hex(start), target=hex(target)), self.assertRaises(ValueError):
                    require_match_event_edges([(0, target)])

    def test_named_complete_bodies_have_no_original_dispatch(self):
        for name in ('actor_address','side','qualifier','jitter','transition','actor_pair','context_pair','emit','classification'):
            source = (ROOT / f'native/match_event_{name}.cpp').read_text()
            for forbidden in ('match_event_reference', 'dispatch_page', 'run_until', 'pcode', 'goto ', 'switch (', 's.pc'):
                self.assertNotIn(forbidden, source)
        cmake = (ROOT / 'native/CMakeLists.txt').read_text()
        self.assertIn('add_executable(cm-match-event-checks match_event_checks.cpp', cmake)


@unittest.skipUnless((INPUT / 'instructions.sqlite').exists(), 'Private original source unavailable')
class ContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with closing(sqlite3.connect((INPUT / 'instructions.sqlite').resolve().as_uri() + '?mode=ro', uri=True)) as db:
            require_match_event_index(db)
            cls.records = [json.loads(row[0]) for start, end, *_ in CONTRACTS for row in db.execute(
                'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address', (start, end))]
        cls.userops = json.loads((INPUT / 'program.json').read_text())['userops']

    def test_commentary_references_are_isolated_by_root(self):
        with closing(sqlite3.connect((INPUT / 'instructions.sqlite').resolve().as_uri() + '?mode=ro', uri=True)) as db:
            code = render_commentary(db, self.userops)
            labels = [f'{pc:x}' for start, end, *_ in REFERENCE_BODIES for pc, in db.execute(
                'SELECT address FROM instructions WHERE address>=? AND address<? ORDER BY address', (start, end))]
        self.assertEqual(len(labels), 4690)
        self.assertEqual(re.findall(r'^i_([0-9a-f]+):', code, re.M), labels)
        self.assertEqual(re.findall(r'commentary_step\(s, 0x([0-9a-f]+)\)', code), labels)
        self.assertNotIn("try_modern_", code)
        self.assertNotIn("complete_context_transfer", code)
        for start, end, *_ in REFERENCE_BODIES:
            self.assertEqual(code.count(f"if (root == {start:#x} &&"), ((end - 1) >> 12) - (start >> 12) + 1)

    def test_commentary_fragments_and_default_hooks(self):
        with closing(sqlite3.connect((INPUT / 'instructions.sqlite').resolve().as_uri() + '?mode=ro', uri=True)) as db:
            rows = [json.loads(row[0]) for start, end, *_ in COMMENTARY_BODIES for row in db.execute(
                'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address', (start, end))]
        selected = {v['address'] for v in rows}
        owners = dict(OWNER_REPLACEMENTS)
        self.assertTrue(all(owners[entry] == 'match_event_adapter' for entry in COMMENTARY_ENTRIES))
        for page in sorted({pc >> 12 for pc in selected}):
            fragment = [row for row in rows if row['address'] >> 12 == page]
            require_match_event_contract(page, fragment, selected)
            for start, end, *_ in COMMENTARY_BODIES:
                if not start >> 12 <= page <= (end - 1) >> 12:
                    continue
                first = next(i for i, row in enumerate(fragment) if start <= row['address'] < end)
                changed = list(fragment)
                changed[first] = dict(changed[first], flow='altered')
                for invalid in (changed, fragment[:first] + fragment[first + 1:]):
                    with self.subTest(entry=hex(start), page=hex(page)), self.assertRaisesRegex(ValueError, "commentary"):
                        require_match_event_contract(page, invalid, selected)
            code = generate_page(page, fragment, selected, userops=self.userops)
            for entry in COMMENTARY_ENTRIES:
                if entry >> 12 != page:
                    continue
                hook = match_event_hook(entry)
                self.assertEqual(code.count(hook), 1)
                with self.subTest(entry=hex(entry)), self.assertRaisesRegex(ValueError, "misplaced"):
                    require_match_event_hooks(page, fragment, code.replace(hook, ""))

    def test_source_fields_are_pinned_for_each_fragment(self):
        for entry, page, *_ in FRAGMENTS:
            end = next(v[1] for v in CONTRACTS if v[0] == entry)
            index = next(i for i, row in enumerate(self.records) if entry <= row['address'] < end and row['address'] >> 12 == page)
            for field, value in [('address', -1), ('assembly', 'changed'), ('ops', []), ('flows', [-1]), ('fallthrough', -1)]:
                changed = deepcopy(self.records)
                changed[index][field] = value
                with self.subTest(root=hex(entry), page=hex(page), field=field), self.assertRaises(ValueError):
                    require_match_event_bodies(changed, complete=True)

    def test_absent_missing_reordered_and_duplicate_bodies_fail(self):
        for start, end, *_ in CONTRACTS:
            index = next(i for i, row in enumerate(self.records) if row['address'] == start)
            for changed in (self.records[:index] + self.records[index + 1:], self.records + [self.records[index]],
                            list(reversed(self.records)), [v for v in self.records if not start <= v['address'] < end]):
                with self.subTest(root=hex(start)), self.assertRaises(ValueError):
                    render_reference(changed, self.userops)

    def test_every_original_instruction_remains_in_independent_reference(self):
        source = render_reference(self.records, self.userops)
        expected = [f'{v["address"]:x}' for v in self.records]
        self.assertEqual(re.findall(r'^i_([0-9a-f]+):', source, re.M), expected)
        self.assertEqual(re.findall(r'match_event_step_seen\(s, 0x([0-9a-f]+)\)', source), expected)
        for forbidden in ('try_modern_', 'complete_context_transfer'):
            self.assertNotIn(forbidden, source)

    def test_page_fragments_reject_partial_input(self):
        selected = {v['address']: v for v in self.records}
        for _, page, *_ in FRAGMENTS:
            rows = [v for v in self.records if v['address'] >> 12 == page]
            require_match_event_contract(page, rows, selected)
            with self.subTest(page=hex(page)), self.assertRaises(ValueError):
                require_match_event_contract(page, rows[1:], selected)

    def test_hooks_precede_accounting_and_reject_missing_duplicate_or_late_hook(self):
        disabled = {n: False for n in inspect.signature(generate_page).parameters if n.endswith('_hooks') or n == 'guest_context_transfers'}
        disabled['match_event_hooks'] = True
        for page in sorted({v[1] for v in FRAGMENTS}):
            rows = [v for v in self.records if v['address'] >> 12 == page]
            code = generate_page(page, rows, {v['address'] for v in self.records}, userops=self.userops, **disabled)
            require_match_event_hooks(page, rows, code)
            for entry in MATCH_EVENT_ENTRIES:
                if entry >> 12 != page: continue
                hook = match_event_hook(entry); step = f's.step(0x{entry:x});'
                for changed in (code.replace(hook, '', 1), code.replace(hook, hook + '\n' + hook, 1), code.replace(hook, '', 1).replace(step, step + '\n' + hook, 1)):
                    with self.assertRaises(ValueError): require_match_event_hooks(page, rows, changed)

    def test_index_extrema_include_complete_block(self):
        # Scan both extrema, including injected external interior entrances.
        with closing(sqlite3.connect(':memory:')) as db:
            db.execute('CREATE TABLE instructions(address INTEGER PRIMARY KEY, body TEXT NOT NULL)')
            db.executemany('INSERT INTO instructions VALUES(?, ?)', [(v['address'], json.dumps(v)) for v in self.records])
            for target in (min(v[0] for v in CONTRACTS) + 4, max(v[1] for v in CONTRACTS) - 4):
                record = dict(address=0, assembly='external', ops=[], flows=[target], fallthrough=None)
                db.execute('INSERT OR REPLACE INTO instructions VALUES(0, ?)', (json.dumps(record),))
                with self.subTest(target=hex(target)), self.assertRaises(ValueError):
                    require_match_event_index(db)


if __name__ == '__main__':
    unittest.main()
