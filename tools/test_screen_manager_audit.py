"""SCRMAN source census, distinct production ownership and original-only oracle."""
from contextlib import closing
import inspect
import json
from pathlib import Path
import re
import sqlite3
import unittest

from screen_manager_audit import MODULE, ROUTINES, rewritten, require_screen_manager_index, volatile_reads
from compile_recomp import generate_page, OWNER_REPLACEMENTS, SEMANTIC_REPLACEMENTS, SCREEN_MANAGER_TAKEOVERS

ROOT=Path(__file__).resolve().parent.parent
INPUT=ROOT/'.local/current/export'

@unittest.skipUnless((INPUT/'instructions.sqlite').exists(),'Private export unavailable')
class ScreenManagerTests(unittest.TestCase):
    def test_complete_module_inventory_and_digests(self):
        self.assertEqual(len(ROUTINES),85)
        self.assertEqual((ROUTINES[0][0],ROUTINES[-1][1]),MODULE)
        self.assertTrue(all(a[1]==b[0] for a,b in zip(ROUTINES,ROUTINES[1:])))
        self.assertEqual([(a,b) for a,b,_ in rewritten()],list(ROUTINES))
        with closing(sqlite3.connect(INPUT/'instructions.sqlite')) as db:
            require_screen_manager_index(db)
            total=db.execute('select count(*) from instructions where address>=? and address<?',MODULE).fetchone()[0]
            self.assertEqual(total,8946)
    def test_no_unmodelled_scratch_inputs(self):
        with closing(sqlite3.connect(INPUT/'instructions.sqlite')) as db:
            self.assertEqual(volatile_reads(db),[])
    def test_single_modern_owner_and_24_superseded_owners(self):
        # Changes in other modules must not weaken or invalidate this census.
        prior = {
            'aggregate_object_adapter': (0x1073c1b0, 0x1073c460, 0x1073c4e0, 0x1073f4e0),
            'engine_initialization_adapter': (0x10744640,),
            'record_group_adapter': (0x1073edb0, 0x1073ede0, 0x1073ee30, 0x1073ef70,
                                     0x1073f0a0, 0x1073f1e0, 0x1073f530, 0x1073f700,
                                     0x1073f7a0, 0x1073f860, 0x1073f900),
            'record_history_adapter': (0x1073e350, 0x1073e4b0),
            'record_query_adapter': (0x1073e990, 0x1073e9b0, 0x1073ea20, 0x1073eb00,
                                     0x1073ec00, 0x1073ecd0),
        }
        entries = {a for a, _ in ROUTINES}
        expected = sorted((a, owner) for owner, group in prior.items() for a in group)
        self.assertEqual(len(expected), 24)
        self.assertEqual(sorted((a, m) for a, m in SEMANTIC_REPLACEMENTS if a in entries),
                         expected)
        self.assertEqual(SCREEN_MANAGER_TAKEOVERS, frozenset(a for a, _ in expected))
        self.assertEqual([(a,m) for a,m in OWNER_REPLACEMENTS if a in entries],
                         [(a,'screen_manager_adapter') for a,_ in ROUTINES])
    def test_hooks_replace_prior_owners_and_reference_disables_all(self):
        with closing(sqlite3.connect(INPUT/'instructions.sqlite')) as db:
            records=[json.loads(row[0]) for row in db.execute(
                'select body from instructions where address>=? and address<? order by address',MODULE)]
        userops=json.loads((INPUT/'program.json').read_text())['userops']
        selected={r['address'] for r in records}
        disabled={name:False for name in inspect.signature(generate_page).parameters
                  if name.endswith('_hooks') or name=='guest_context_transfers'}
        for page in sorted({a>>12 for a,_ in ROUTINES}):
            part=[r for r in records if r['address']>>12==page]
            code=generate_page(page,part,selected,userops=userops)
            for a,_ in ROUTINES:
                if a>>12!=page:continue
                fragment=code.split(f'i_{a:x}:',1)[1].split(f'i_{a+4:x}:',1)[0]
                hooks=re.findall(r'try_modern_(\w+)\(s,',fragment)
                self.assertEqual(hooks,['screen_manager'])
            reference=generate_page(page,part,selected,userops=userops,**disabled)
            self.assertNotIn('try_modern_',reference)
    def test_no_instruction_builder_or_original_body_fallback_in_algorithms(self):
        for path in (ROOT/'native').glob('screen_manager*.cpp'):
            if path.name.endswith(('_adapter.cpp','_checks.cpp')):continue
            code=path.read_text()
            for token in ('SemanticGuestCall','dispatch_page(','run_original_body(','goto i_'):
                self.assertNotIn(token,code,str(path))

if __name__=='__main__':unittest.main()
