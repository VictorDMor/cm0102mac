"""Independent controls for the production route registry."""
from collections import Counter
from copy import deepcopy
import inspect
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import compile_recomp as compiler
from croatian_cup_audit import CROATIAN_CUP_ENTRIES, DIRECT_CALLS, SLOTS
import game_inventory
from match_event_audit import MATCH_EVENT_ROUTES, match_event_hook
import production_routes as routes

GENERATED = Path(__file__).resolve().parents[1] / ".local/current/generated"


class RegistryTests(unittest.TestCase):
    def test_production_defaults_and_takeovers(self):
        manifest = routes.resolve(routes.declarations(), compiler.OWNER_REPLACEMENTS)
        flags = compiler.production_hook_options(manifest)
        self.assertTrue(flags["match_event_hooks"])
        self.assertTrue(flags["croatian_cup_hooks"])
        self.assertEqual(manifest["takeovers"], {"0x101e3180": "match_eng", "0x101fea10": "match_eng"})
        self.assertEqual(Counter(manifest["entries"].values()), {
            "localization_lookup": 3, "localization_catalog": 4, "localization_format": 1,
            "match_event": 20, "croatian_cup": 6, "training_manager": 32, "training_schedule": 15,
            "training_edit_session": 12, "forward_copy": 1, "zipdir": 14, "record_list": 7,
            "virtual_staff": 15, "squad_manager": 16, "key_nation": 26, "fixture_filter": 3, "match_attendance": 3,
            "stadium": 16, "host_country": 15, "file_open": 2, "file_llist": 6, "gui_utils": 6, "team_award": 15, "award_base": 6, "award_screens": 17, "transfer_rule_base": 11, "national_transfer_rules": 172, "player_search": 73, "menubar": 15, "tournament_awards": 9, "domestic_awards": 150, "press_news": 29, "staff_records": 41, "year_award": 9, "month_award": 9, "month_ratings": 9, "year_ratings": 16, "area": 15, "guio": 8, "langlib": 7, "match_day": 19, "network": 8, "tcpip": 23, "setup": 36, "setup_start": 84, "ruling_body": 23, "record_utils": 14, "linked_text": 8, "officials_manager": 22,
        })
        for name, audit in routes.ADAPTERS.items():
            self.assertTrue(flags[f"{name}_hooks"])
            self.assertEqual({int(e, 16) for e, owner in manifest["entries"].items() if owner == name},
                             set(audit.ENTRIES))
        self.assertEqual({tuple(int(v, 16) for v in edge) for edge in manifest["directCalls"]}, DIRECT_CALLS)
        self.assertEqual([(int(row["slot"], 16), int(row["vector"], 16), int(row["entry"], 16))
                          for row in manifest["vtable"]], list(SLOTS))

    def test_adapter_index_and_hook_coverage(self):
        params = inspect.signature(compiler.generate_page).parameters
        manifest = routes.resolve(routes.declarations(), compiler.OWNER_REPLACEMENTS)
        partial = compiler.production_hook_options(manifest, complete=False)
        indexes = []
        for name in routes.ADAPTERS:
            with self.subTest(adapter=name):
                audit = sys.modules[f"{name}_audit"]
                check = getattr(audit, f"require_{name}_index")
                self.assertEqual(compiler.INDEX_AUDITS.count(check), 1)
                indexes.append(check)
                self.assertIs(params[f"{name}_hooks"].default, True)
                self.assertIs(partial[f"{name}_hooks"], False)
        self.assertEqual(tuple(compiler.INDEX_AUDITS[-len(indexes):]), tuple(indexes))

    def test_key_nation_keeps_the_owned_engine_constructor(self):
        startup = 0x101935b0
        owners = [(pc, owner) for pc, owner in compiler.OWNER_REPLACEMENTS if pc != startup]
        for overrides in ([], [(startup, "match_eng_adapter")]):
            with self.assertRaisesRegex(ValueError, "Unresolved shared owner.*0x101935b0"):
                routes.resolve(routes.declarations(), owners + overrides)
        with self.assertRaisesRegex(ValueError, "Duplicate registered owner"):
            routes.resolve(routes.declarations(), [*compiler.OWNER_REPLACEMENTS, (startup, "key_nation_adapter")])

    def test_conflicting_or_missing_owners(self):
        owners = compiler.OWNER_REPLACEMENTS
        with self.assertRaisesRegex(ValueError, "Unknown or missing"):
            routes.resolve(routes.declarations(), [(entry, owner) for entry, owner in owners if entry != 0x101fee90])
        with patch.object(routes, "COMMENTARY_ENTRIES", routes.COMMENTARY_ENTRIES[:-1]):
            with self.assertRaisesRegex(ValueError, "Unknown commentary"):
                routes.resolve(routes.declarations(), owners)
        for extra in (owners[0], (CROATIAN_CUP_ENTRIES[0], "other"), (0x20000000, "match_event_adapter")):
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, "Duplicate|Unknown"):
                routes.resolve(routes.declarations(), (*owners, extra))
        for entry in MATCH_EVENT_ROUTES:
            with self.subTest(entry=entry), self.assertRaisesRegex(ValueError, "takeover|missing audited"):
                routes.resolve(routes.declarations(), [(e, m) for e, m in owners if e != entry])

    def test_standard_adapter_contracts(self):
        owners = compiler.OWNER_REPLACEMENTS
        for name, audit in routes.ADAPTERS.items():
            for entry in audit.ENTRIES:
                # SETUP checks ownership of its startup entries before the
                # resolver reaches setup_start in the adapter registry.
                expected = (f"Unresolved shared owner for setup at {entry:#x}"
                            if name == "setup_start" else "missing audited adapter")
                with self.subTest(entry=hex(entry)), self.assertRaisesRegex(ValueError, expected):
                    routes.resolve(routes.declarations(), [(e, m) for e, m in owners if e != entry])
            for field in ("audit", "reference", "checker", "sources", "symbol", "implementation",
                          "production", "takeover", "bindings"):
                config = routes.declarations()
                config["family"][name][field] = "unknown"
                with self.subTest(adapter=name, field=field), self.assertRaises(ValueError):
                    routes.resolve(config, owners)

    def test_bad_commentary_contracts(self):
        for field in ("audit", "reference", "checker"):
            config = routes.declarations()
            del config["family"]["match_event"]["commentary"][field]
            with self.subTest(field=field), self.assertRaises(ValueError):
                routes.resolve(config, compiler.OWNER_REPLACEMENTS)

    def test_language_services_have_one_owner_each(self):
        for name, entries in routes.LANGUAGE_SERVICES.items():
            for entry in entries:
                owners = [(pc, owner) for pc, owner in compiler.OWNER_REPLACEMENTS if pc != entry]
                with self.subTest(name=name, entry=hex(entry)), self.assertRaisesRegex(ValueError, "language service"):
                    routes.resolve(routes.declarations(), owners)

    def test_bad_declarations(self):
        for key, value in (("audit", "unknown"), ("takeover", "unknown"), ("symbol", "missing"),
                           ("reference", "absent.py"), ("checker", "missing"), ("sources", ["unknown.cpp"]),
                           ("production", "generated"), ("production", "unknown"), ("fallback", "unknown")):
            config = routes.declarations()
            config["family"]["match_event"][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                routes.resolve(config, compiler.OWNER_REPLACEMENTS)


class EmittedTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads((GENERATED / "compilation.json").read_text())
        cls.manifest = routes.verified_routes(GENERATED, cls.data)

    def verify_mutation(self, entry):
        # setUpClass checks the complete emission in production order.
        # For each damaged copy visit the changed entry first. Keep every
        # other route so an undetected change still runs the full verifier.
        entries = self.manifest["entries"]
        address = hex(entry)
        reordered = {address: entries[address], **entries}
        routes.verify_emission({**self.manifest, "entries": reordered}, GENERATED)

    def test_valid_emission_is_independent_of_entry_order(self):
        self.verify_mutation(int(next(reversed(self.manifest["entries"])), 16))

    def test_inventory_preserves_implementations_and_resolves_ownership(self):
        owners, manifest = game_inventory.production_owners(GENERATED, self.data["executableSHA256"])
        old = {int(row["entry"], 16): row["module"].removesuffix("_adapter")
               for row in self.data["semanticReplacements"]}
        changed = {e for e in owners.keys() | old.keys() if owners.get(e) != old.get(e)}
        self.assertEqual(changed, set(CROATIAN_CUP_ENTRIES))
        for entry in MATCH_EVENT_ROUTES[2:]:
            self.assertEqual(owners[entry], "match_event")
            self.assertEqual(manifest["entries"][hex(entry)], "match_event")
        for name, audit in routes.ADAPTERS.items():
            for entry in audit.ENTRIES:
                self.assertEqual(owners[entry], name)
                self.assertEqual(manifest["entries"][hex(entry)], name)
        for entry in CROATIAN_CUP_ENTRIES:
            self.assertEqual(owners[entry], "croatia_cup")

    def test_missing_or_stale_manifest_fails(self):
        data = deepcopy(self.data)
        data["productionRoutes"]["family"]["croatian_cup"]["production"] = "generated"
        with self.assertRaisesRegex(ValueError, "stale production routes"):
            routes.verified_routes(GENERATED, data)
        del data["productionRoutes"]
        with self.assertRaisesRegex(ValueError, "Missing"):
            routes.verified_routes(GENERATED, data)

    def test_in_place_selection_and_watched_emitter(self):
        direct = GENERATED / "direct_owners.cpp"
        read = Path.read_text
        table = read(direct)
        expected = {pc: "match_event" for pc in MATCH_EVENT_ROUTES[2:]}
        expected.update({pc: name for name, audit in routes.ADAPTERS.items() for pc in audit.ENTRIES})
        expected.update({pc: name for name, pcs in routes.LANGUAGE_SERVICES.items() for pc in pcs})
        for entry, name in expected.items():
            route = f"case {entry:#x}: return try_modern_{name}(s, {entry:#x});"
            if entry in (0x10201180, 0x10727890):
                self.assertNotIn(route, table)
                changed = table + route
            else:
                self.assertEqual(table.count(route), 1)
                changed = table.replace(route, "")
            with self.subTest(entry=hex(entry)), patch.object(Path, "read_text", lambda p: changed if p == direct else read(p)):
                with self.assertRaisesRegex(ValueError, name.replace("_", " ")):
                    self.verify_mutation(entry)

    def test_world_entry_setup_runs_only_after_original_selection(self):
        direct = (GENERATED / "direct_owners.cpp").read_text()
        for entry, setup in ((0x102a54b0, "dispatch_debugging_sidebar(s)"),
                             (0x10343630, "database_season_limit_leagues(s)"),
                             (0x10343630, "new_game_english_conference(s)"),
                             (0x10343630, "s.platform->career_started()"),
                             (0x1034ba30, "s.platform->quick_save_write_begin(s)"),
                             (0x10346bc0, "s.platform->quick_save_load_begin(s)"),
                             (0x10346bc0, "clear_forced_purchases(s)"),
                             (0x10346bc0, "clear_forced_staff_signings(s)")):
            name = self.manifest["entries"][hex(entry)]
            with self.subTest(setup=setup):
                page = (GENERATED / f"page_{entry >> 12:x}.cpp").read_text()
                self.assertEqual(page.count(setup), 1)
                self.assertIn(setup, routes.adapter_resume(name, entry))
                self.assertNotIn(setup, direct)
                for mutated in (page.replace(setup, "false"), page.replace(setup, setup + " && " + setup)):
                    with self.assertRaisesRegex(ValueError, name):
                        routes.verify_adapter_hooks(mutated, {entry: name})

    def test_only_the_entry_page_consumes_a_resume(self):
        read = Path.read_text
        direct = read(GENERATED / "direct_owners.cpp")
        for name, audit in routes.ADAPTERS.items():
            entry = audit.ENTRIES[0]
            page = GENERATED / f"page_{entry >> 12:x}.cpp"
            code = read(page)
            hook, resume = routes.adapter_hook(name, entry), routes.adapter_resume(name, entry)
            self.assertNotIn(resume, direct)
            self.assertEqual(code.count(hook + "\n" + resume), 1)
            for replacement in (hook, resume + "\n" + hook, hook + "\n" + resume + "\n" + resume):
                changed = code.replace(hook + "\n" + resume, replacement)
                with self.subTest(name=name, replacement=replacement):
                    with self.assertRaisesRegex(ValueError, "Missing or misplaced"):
                        routes.verify_adapter_hooks(changed, {entry: name})
                    with patch.object(Path, "read_text", lambda p: changed if p == page else read(p)):
                        with self.assertRaisesRegex(ValueError, name.replace("_", " ")):
                            self.verify_mutation(entry)

    def test_wrong_emitted_routes_fail_even_with_correct_metadata(self):
        # Intercept reads only. Never alter a generated unit on disk.
        event, cup = MATCH_EVENT_ROUTES[2], CROATIAN_CUP_ENTRIES[0]
        read = Path.read_text
        for entry, wrong, reason in (
            (event, match_event_hook(event), r"Expected C\+\+ match event"),
            (cup, "return false;", "Expected Croatian Cup dispatch"),
            *((audit.ENTRIES[0], "return false;", r"Expected C\+\+ " + name.replace("_", " "))
              for name, audit in routes.ADAPTERS.items()),
            *((pcs[0], "return false;", r"Expected C\+\+ " + name.replace("_", " "))
              for name, pcs in routes.LANGUAGE_SERVICES.items()),
        ):
            page = GENERATED / f"page_{entry >> 12:x}.cpp"
            code = read(page)
            step = f"s.step({entry:#x});"
            self.assertEqual(code.count(step), 1)
            corrupted = code.replace(step, wrong + "\n" + step)
            with self.subTest(entry=entry), patch.object(Path, "read_text", lambda p: corrupted if p == page else read(p)):
                with self.assertRaisesRegex(ValueError, reason):
                    self.verify_mutation(entry)


if __name__ == "__main__":
    if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
        GENERATED = Path(sys.argv.pop(1))
    unittest.main()
