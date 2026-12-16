"""Mac C++ object-storage body, fragment and interior-flow negatives."""
from contextlib import closing
from copy import deepcopy
from pathlib import Path
import json
import hashlib
import os
import sqlite3
import unittest

from cpp_object_storage_audit import (CONTRACTS, CPP_OBJECT_STORAGE_ENTRIES, INSTRUCTION_COUNTS,
    PAGE_FRAGMENTS, require_cpp_object_storage_contract, require_cpp_object_storage_bodies,
    require_cpp_object_storage_edges, require_cpp_object_storage_index, require_cpp_object_storage_hooks)
from compile_recomp import SEMANTIC_REPLACEMENTS, generate_page
from turbo_pages import page_hook

DEFAULT_EXPORT = Path(__file__).resolve().parents[1] / '.local/current/export'
INDEX = Path(os.environ.get('CM_ORACLE_DIR', DEFAULT_EXPORT)).resolve() / 'instructions.sqlite'


class ScopeTests(unittest.TestCase):
    def test_exact_coherent_object_storage_scope(self):
        self.assertEqual(len(CONTRACTS), 12)
        self.assertEqual(CPP_OBJECT_STORAGE_ENTRIES, tuple(sorted(set(CPP_OBJECT_STORAGE_ENTRIES))))
        self.assertEqual(sum(INSTRUCTION_COUNTS), 335)
        self.assertEqual(PAGE_FRAGMENTS, {})
        for entry in (0x10771640, 0x10773710, 0x10773eb0, 0x10773f30, 0x10778d50, 0x10778d80):
            self.assertNotIn(entry, CPP_OBJECT_STORAGE_ENTRIES)

    def test_twelve_production_entries_follow_the_library_prefix(self):
        self.assertEqual(len({entry for entry, _ in SEMANTIC_REPLACEMENTS}), len(SEMANTIC_REPLACEMENTS))
        self.assertEqual(tuple(entry for entry, owner in SEMANTIC_REPLACEMENTS
                               if owner == 'cpp_object_storage_adapter'), CPP_OBJECT_STORAGE_ENTRIES)
        self.assertEqual(SEMANTIC_REPLACEMENTS[161:173], tuple(
            (entry, 'cpp_object_storage_adapter') for entry in CPP_OBJECT_STORAGE_ENTRIES))
        prior = [{'entry': f'0x{entry:x}', 'module': module} for entry, module in SEMANTIC_REPLACEMENTS[:161]]
        self.assertEqual(hashlib.sha256(json.dumps(prior, sort_keys=True, separators=(',', ':')).encode()).hexdigest(),
                         '700aa39a78a9ec3020ee562208c1fe0a8782861d8a87451e86c9994074679a3f')


@unittest.skipUnless(INDEX.is_file() or 'CM_ORACLE_DIR' in os.environ, 'Private Mac export unavailable')
class ContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not INDEX.is_file():
            raise FileNotFoundError(f'Configured object storage export is missing {INDEX}')
        with closing(sqlite3.connect(INDEX.as_uri() + '?mode=ro', uri=True)) as db:
            cls.records = [json.loads(row[0]) for row in db.execute(
                'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address',
                (CONTRACTS[0][0], CONTRACTS[-1][1]))]

    def test_all_complete_bodies_and_page_fragments(self):
        require_cpp_object_storage_bodies(self.records, complete=True)
        for (start, end, _), count in zip(CONTRACTS, INSTRUCTION_COUNTS):
            records = [r for r in self.records if start <= r['address'] < end]
            self.assertEqual(len(records), count)
            self.assertEqual(records[0]['address'], start)
            self.assertEqual(records[-1]['address'], end - 4)
            self.assertEqual(records[-1]['assembly'], 'blr')
            for page in range(start >> 12, ((end - 1) >> 12) + 1):
                require_cpp_object_storage_contract(page, [r for r in self.records if r['address'] >> 12 == page])

    def test_changed_fields_missing_and_duplicate_instructions_reject(self):
        for start, end, _ in CONTRACTS:
            records = [r for r in self.records if start <= r['address'] < end]
            for key, value in (('address', start - 4), ('assembly', 'changed'), ('ops', []), ('flows', [-1]), ('fallthrough', -1)):
                changed = deepcopy(records); changed[0][key] = value
                with self.assertRaises(ValueError): require_cpp_object_storage_bodies(changed)
            for victim in (start, start + 4, end - 4):
                changed = [r for r in records if r['address'] != victim]
                with self.assertRaises(ValueError): require_cpp_object_storage_bodies(changed)
                with self.assertRaises(ValueError): require_cpp_object_storage_contract(victim >> 12, [r for r in changed if r['address'] >> 12 == victim >> 12])
            with self.assertRaises(ValueError): require_cpp_object_storage_bodies(records + [records[0]])

    def test_completely_missing_bodies_and_fragments_reject(self):
        for start, end, _ in CONTRACTS:
            with self.assertRaisesRegex(ValueError, 'Missing complete'):
                require_cpp_object_storage_bodies([r for r in self.records if not start <= r['address'] < end], complete=True)
        for (start, page), _ in PAGE_FRAGMENTS.items():
            with self.assertRaises(ValueError):
                require_cpp_object_storage_bodies([r for r in self.records if r['address'] >> 12 != page], complete=True)

    def test_actual_index_and_external_interior_flow_negatives(self):
        with closing(sqlite3.connect(INDEX.resolve().as_uri() + '?mode=ro', uri=True)) as db:
            require_cpp_object_storage_index(db)
        for start, end, _ in CONTRACTS:
            for target in (start + 4, end - 4):
                with self.assertRaisesRegex(ValueError, 'External cpp_object_storage interior edge'):
                    require_cpp_object_storage_edges([(start - 4, target)])
            require_cpp_object_storage_edges([(start - 4, start), (start, start + 4)])

    def test_each_storage_access_keeps_its_fault_pc(self):
        # Classify the source instructions separately from the p-code scan.
        memory = {'lwz', 'lbz', 'lmw', 'stw', 'stwu', 'stmw'}
        expected = {r['address'] for r in self.records if r['assembly'].split()[0] in memory}
        self.assertEqual(len(expected), 141)
        page = 0x10773
        self.assertEqual(require_cpp_object_storage_contract(page, self.records), expected)
        code = generate_page(page, self.records, {r['address'] for r in self.records}, block_accounting=True)
        for pc in sorted(expected):
            with self.subTest(pc=hex(pc)):
                body = code.split(f'\ni_{pc:x}:', 1)[1].split('\ni_', 1)[0]
                self.assertIn(f'counter.step({pc:#x});', body)
                self.assertNotIn('counter.charge(', body)

    def test_destination_hooks_and_missing_duplicate_misplaced_negatives(self):
        for page in (0x10773,):
            records = [r for r in self.records if r['address'] >> 12 == page]
            for local in (True, False):
                code = generate_page(page, records, {r['address'] for r in records}, local_temporaries=local)
                require_cpp_object_storage_hooks(page, records, code)
                self.assertIn('#include "cpp_object_storage_adapter.hpp"', code)
                for entry in CPP_OBJECT_STORAGE_ENTRIES:
                    if entry >> 12 != page: continue
                    hook = page_hook(page, entry, f'try_modern_cpp_object_storage(s, 0x{entry:x})')
                    step = f'counter.step(0x{entry:x});' if f'counter.step(0x{entry:x});' in code else f's.step(0x{entry:x});'
                    self.assertIn(f'case 0x{entry:x}: goto i_{entry:x};', code)
                    for bad in (code.replace(hook, ''), code + hook,
                                code.replace(hook, '').replace(step, step + '\n' + hook)):
                        with self.assertRaisesRegex(ValueError, 'cpp_object_storage hook'):
                            require_cpp_object_storage_hooks(page, records, bad)


if __name__ == '__main__':
    unittest.main()
