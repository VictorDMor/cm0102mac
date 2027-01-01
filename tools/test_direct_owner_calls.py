"""Production pages call C++ owners in place and continue at the return address."""
import tempfile
import unittest
from unittest import mock
from pathlib import Path

import production_routes as routes
from compile_recomp import (DirectOwnerCalls, direct_owner_entries, generate_page, owners_counting_declines,
                            plain_direct_call, render_direct_owners, direct_owner_table, require_watched_in_place,
                            CPP_IN_PLACE_WATCHED, GUARDED_LIBRARIES)

# Synthetic callers must not overlap real routines whose fragments are audited.
PAGE = 0x20001
FIRST = PAGE << 12
LAST = FIRST + 0xffc


def call(address, callee, ops=None):
    return {'address': address, 'size': 4, 'assembly': f'bl 0x{callee:x}', 'flow': 'UNCONDITIONAL_CALL',
            'flows': [callee], 'fallthrough': address + 4,
            'ops': ops or [['COPY', ['register', '2440', 4], ['register', '8', 4]],
                           ['COPY', ['register', '4128', 4], ['const', str(address + 4), 4]],
                           ['CALL', None, ['ram', str(callee), 4]]]}


def ret(address):
    return {'address': address, 'size': 4, 'assembly': 'blr', 'flow': 'TERMINATOR', 'flows': [],
            'ops': [['RETURN', None, ['register', '4128', 4]]]}


class InPlaceOwnerCalls(unittest.TestCase):
    def setUp(self):
        self.callee, self.family = min(direct_owner_entries().items())

    def generate(self, instructions, calls, **hooks):
        return generate_page(PAGE, instructions, {i['address'] for i in instructions}, block_accounting=True,
                             direct_owner_calls=calls, **hooks)

    def test_turbo_page_owners_keep_their_counter_boundary(self):
        from turbo_pages import TURBO_PAGES
        self.assertTrue(all(entry >> 12 not in TURBO_PAGES for entry in direct_owner_entries()))

    def test_production_continues_at_the_return_address_unless_the_dispatcher_stops_there(self):
        calls = DirectOwnerCalls()
        code = self.generate([call(FIRST, self.callee), ret(FIRST + 4)], calls)
        self.assertIn(f'if (try_modern_{self.family}(s, 0x{self.callee:x}) && continues_after_owner(s, {FIRST + 4:#x})) '
                      f'goto i_{FIRST + 4:x};\nreturn true;', code)
        self.assertIn(f'#include "{self.family}_adapter.hpp"', code)
        self.assertIn('#include "direct_owner_call.hpp"', code)
        self.assertEqual(calls.called, {self.callee: self.family})

    def test_probes_before_direct_entry(self):
        from compile_recomp import PROBED_OWNER_FAMILIES
        # New standard adapters must route symbolic probes unless a
        # direct-only contract is independently justified here.
        direct_only = {"training_manager", "training_schedule", "training_edit_session", "forward_copy"}
        self.assertLessEqual(direct_only, routes.ADAPTERS.keys())
        expected = routes.ADAPTERS.keys() - direct_only
        self.assertSetEqual(PROBED_OWNER_FAMILIES, expected)
        watched = {
            "file_open": {0x10739de0},
            "file_llist": {0x10748ce0},
            "setup_start": {0x10355820},
            "staff_records": {0x10383410, 0x10383b70},
            "zipdir": {0x107475b0, 0x10747900, 0x10747a80, 0x10747cc0, 0x10748150, 0x107485f0},
            "record_list": {0x10738d10},
            "key_nation": {0x10191cd0},
            "officials_manager": {0x102d46c0},
        }
        self.assertLessEqual(watched.keys(), expected)
        for name, audit in routes.ADAPTERS.items():
            self.check_probes(name, audit.ENTRIES, watched.get(name, set()), name in expected)

    def check_probes(self, family, entries, watched, probed):
        self.assertEqual(CPP_IN_PLACE_WATCHED.intersection(entries), watched)
        for target in entries:
            for site in (FIRST, LAST):
                with self.subTest(target=hex(target), site=hex(site)):
                    calls = DirectOwnerCalls()
                    body = [call(site, target)]
                    if site == FIRST:
                        body.append(ret(site + 4))
                    code = self.generate(body, calls)
                    owner = f'try_modern_{family}(s, 0x{target:x})'
                    if target in watched:
                        self.assertNotIn(owner, code)
                        self.assertEqual(calls.called, {})
                    else:
                        guard = f's.pc = 0x{target:x};\n'
                        if probed:
                            guard += 'if (dispatch_probe) return true;\n'
                        self.assertEqual('#include "routine_check.hpp"' in code, probed)
                        self.assertIn(guard + ('if (' if len(body) == 2 else '') + owner, code)
                        self.assertEqual(calls.called, {target: family})

                    disabled = DirectOwnerCalls()
                    reference = self.generate(body, disabled, **{f"{family}_hooks": False})
                    self.assertNotIn(owner, reference)
                    self.assertEqual(disabled.called, {})

    def test_a_return_address_off_the_page_goes_back_through_the_dispatcher(self):
        calls = DirectOwnerCalls()
        code = self.generate([call(LAST, self.callee)], calls)
        self.assertIn(f'try_modern_{self.family}(s, 0x{self.callee:x});\nreturn true;', code)
        self.assertNotIn('continues_after_owner', code)

    def test_references_and_unusual_call_shapes_keep_the_dispatcher(self):
        code = self.generate([call(FIRST, self.callee), ret(FIRST + 4)], None)
        self.assertNotIn(f'try_modern_{self.family}', code)
        odd = call(FIRST, self.callee, [['COPY', ['register', '4128', 4], ['const', str(FIRST + 4), 4]],
                                             ['CALL', None, ['ram', str(self.callee), 4]]])
        self.assertIsNone(plain_direct_call(odd))
        calls = DirectOwnerCalls()
        self.assertNotIn(f'try_modern_{self.family}', self.generate([odd, ret(FIRST + 4)], calls))
        self.assertEqual(calls.called, {})

    def test_archive_progress_remains_direct_for_unobserved_cpp_calls(self):
        entry = 0x10743120
        self.check_probes("screen_manager", (entry,), {entry}, False)
        hooks = {entry: [f'if (try_modern_screen_manager(s, {entry:#x})) return true;']}
        plain = f'case {entry:#x}: goto i_{entry:x};'
        self.assertEqual(direct_owner_table(hooks, lambda page: plain), ({entry: "screen_manager"}, []))

    def test_every_callee_must_keep_its_single_standard_hook(self):
        calls = DirectOwnerCalls()
        calls.called[self.callee] = self.family
        with self.assertRaises(ValueError):
            calls.require_standard()
        calls.entry_hooks[self.callee] = [f'if (try_modern_{self.family}(s, 0x{self.callee:x})) return true;']
        calls.require_standard()
        calls.entry_hooks[self.callee].append('if (try_modern_other(s, 0x1)) return true;')
        with self.assertRaises(ValueError):
            calls.require_standard()

    def test_cpp_callers_get_only_entries_with_the_single_standard_hook(self):
        standard = lambda entry, family: [f'if (try_modern_{family}(s, 0x{entry:x})) return true;']
        plain = lambda page: ''.join(f'case 0x{entry:x}: goto i_{entry:x};\n' for entry in range(page << 12, (page + 1) << 12, 0x100))
        with mock.patch('compile_recomp.owners_counting_declines', return_value=frozenset({'counted'})):
            owners, charged = direct_owner_table({0x10002000: standard(0x10002000, 'alpha'),
                                                  0x10003000: standard(0x10003000, 'beta') + ['if (try_modern_x(s, 0x1)) return true;'],
                                                  0x10005000: standard(0x10006000, 'delta'),
                                                  0x10007000: [],
                                                  0x10008000: standard(0x10008000, 'counted')}, plain)
        self.assertEqual((owners, charged), ({0x10002000: 'alpha'}, []))
        table = render_direct_owners(owners)
        self.assertIn('case 0x10002000: return try_modern_alpha(s, 0x10002000);', table)
        self.assertIn('#include "alpha_adapter.hpp"', table)
        self.assertIn('default: return false;', table)

    def test_in_place_regions_keep_exact_entry_checks(self):
        from production_routes import verify_owner_regions
        owners = {0x10000200: 'beta', 0x100001fc: 'alpha', 0x10000000: 'beta', 0xfffffffc: 'alpha'}
        table = render_direct_owners(owners)
        verify_owner_regions(table)
        verify_owner_regions(render_direct_owners({}))
        self.assertEqual(table.count("default: return false;"), 4)
        for pc, family in owners.items():
            self.assertEqual(table.count(f"case {pc:#x}: return try_modern_{family}(s, {pc:#x});"), 1)

        for old, new in (("entry >> 9", "entry >> 8"),
                         ("case 524288:", "case 524290:"),
                         ("switch (entry)", "switch (entry & 511)"),
                         ("default: return false;", "default: return true;")):
            with self.subTest(old=old), self.assertRaisesRegex(ValueError, "owner"):
                verify_owner_regions(table.replace(old, new, 1))

    def test_malformed_owner_labels_do_not_hide_destinations(self):
        from production_routes import verify_owner_regions
        table = render_direct_owners({0x8000: 'alpha', 0x8004: 'alpha'})
        first = "case 0x8000: return try_modern_alpha(s, 0x8000);\n"
        for bad in (table.replace("case 64:", "case 064:"),
                    table.replace(first, first + "default: return false;\n}\ncase 64: switch (entry) {\n"),
                    table.replace(first, first * 2)):
            with self.assertRaisesRegex(ValueError, "owner"):
                verify_owner_regions(bad)

    def test_an_owner_entered_through_a_charged_case_stays_off_the_table(self):
        hooks = {self.callee: [f'if (try_modern_{self.family}(s, 0x{self.callee:x})) return true;']}
        plain = f'case 0x{self.callee:x}: goto i_{self.callee:x};'
        self.assertEqual(direct_owner_table(hooks, lambda page: plain), ({self.callee: self.family}, []))
        charged = f'case 0x{self.callee:x}: s.step(0x{self.callee:x}); s.charge(2); goto i_{self.callee:x};'
        self.assertEqual(direct_owner_table(hooks, lambda page: charged), ({}, [self.callee]))

    def test_the_watched_contract_queries_follow_their_rules(self):
        table = {entry: 'contract_manager' for entry in CPP_IN_PLACE_WATCHED}
        require_watched_in_place(table, table, frozenset())
        require_watched_in_place({}, {}, frozenset())  # a bounded run that generated neither
        first = min(CPP_IN_PLACE_WATCHED)
        with self.assertRaisesRegex(ValueError, 'lost a watched entry'):
            require_watched_in_place({}, {first: []}, frozenset())
        with self.assertRaisesRegex(ValueError, 'Host code compares the PC'):
            require_watched_in_place(table, table, frozenset({first}) | set())
        with mock.patch('compile_recomp.SPECIAL_LOWERINGS', {first: None}):
            import compile_recomp
            compile_recomp.owner_entries_in_place.cache_clear()
            try:
                with self.assertRaisesRegex(ValueError, 'break an in-place owner rule'):
                    require_watched_in_place(table, table, frozenset())
            finally:
                compile_recomp.owner_entries_in_place.cache_clear()

    def test_owners_that_count_before_declining_keep_the_dispatcher(self):
        with tempfile.TemporaryDirectory() as directory:
            Path(directory, 'hooks.cpp').write_text(
                'bool try_modern_counted(State& s, std::uint32_t entry) {\n'
                '    ++s.original_calls;\n    if (s.original) return false;\n    return true;\n}\n'
                'bool try_modern_plain(State& s, std::uint32_t entry) {\n'
                '    if (s.original) return false;\n    ++s.calls;\n    return true;\n}\n')
            self.assertEqual(owners_counting_declines(Path(directory)), {'counted'})
        self.assertIn('string_core', owners_counting_declines())
        self.assertNotIn('string_core', set(direct_owner_entries().values()))

    def test_decline_detection_handles_spacing_nested_blocks_and_resume_only(self):
        with tempfile.TemporaryDirectory() as directory:
            Path(directory, 'hooks.cpp').write_text('''
                bool try_modern_compact(State& s,std::uint32_t entry){
                    if(s.original){++s.calls;return false;} return true;
                }
                bool try_modern_resume (
                    State &s, std::uint32_t pc) noexcept {
                    if (pc == s.test_original_resume) {
                        s.test_original_resume = 0;
                        return
                          false;
                    }
                    return true;
                }
                bool try_modern_one_line(State&s,uint32_t pc){s.calls+=1;return false;}
                bool try_modern_clean(State& s,std::uint32_t pc){
                    // ++s.calls; return false; }
                    if (s.test_original_resume == pc) return false;
                    ++s.calls; log("} return false"); return true;
                }
            ''')
            self.assertEqual(owners_counting_declines(Path(directory)), {'compact', 'resume', 'one_line'})

    def test_counted_libraries_check_selection_before_either_in_place_call(self):
        self.assertLessEqual(GUARDED_LIBRARIES | {'date_subsystem'}, owners_counting_declines())
        self.assertEqual(GUARDED_LIBRARIES, {'allocator', 'stream_io', 'stream_buffer', 'floating_input', 'formatted_output'})
        for family in GUARDED_LIBRARIES:
            with self.subTest(family=family):
                entry = next(address for address, name in direct_owner_entries().items() if name == family)
                call_text = (f'try_library_owner<0x{entry:x}, {family}_entries, try_modern_{family}>('
                             f's, s.{family}_original, s.{family}_original_resume')
                if family != "floating_input":
                    call_text += f', s.{family}_entry_original'
                call_text += ')'
                for code in (self.generate([call(FIRST, entry), ret(FIRST + 4)], DirectOwnerCalls()),
                             self.generate([call(LAST, entry)], DirectOwnerCalls()),
                             render_direct_owners({entry: family})):
                    self.assertIn('#include "compat/runtime/library_owner.hpp"', code)
                    self.assertEqual(code.count(call_text), 1)
                    self.assertNotIn(f'try_modern_{family}(s, 0x{entry:x})', code)


if __name__ == '__main__':
    unittest.main()
