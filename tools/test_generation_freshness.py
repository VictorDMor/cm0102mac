"""Fail closed on stale generator inputs, incomplete publication and damaged C++."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import generation_freshness as fresh


class GenerationTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.tools = self.root / "tools"
        self.native = self.root / "native"
        self.current = self.root / ".local/current"
        self.export = self.current / "export"
        self.output = self.current / "generated"
        self.manifest = self.output / "compilation.json"
        for directory in (self.tools, self.native, self.export, self.output):
            directory.mkdir(parents=True)
        for script in ("generation_freshness.py", "native_sources.py", "dev.sh"):
            shutil.copy2(fresh.ROOT / "tools" / script, self.tools / script)
        (self.tools / "check_jump_tables.py").write_text("")
        (self.tools / "compile_recomp.py").write_text("from hooks import emit\n")
        (self.tools / "hooks.py").write_text("def emit():\n    import helper\n")
        (self.tools / "helper.py").write_text("value = 1\n")
        (self.tools / "production_routes.toml").write_text("version = 1\n")
        (self.native / "entries.inc").write_text("ENTRY(1)\n")
        (self.native / "match_eng_leaves.hpp").write_text("// leaves\n")
        (self.export / "program.json").write_text(json.dumps({"segments": [{"file": "segment.bin"}]}))
        (self.export / "instructions.sqlite").write_bytes(b"index")
        (self.export / "segment.bin").write_bytes(b"bytes")
        self.page = self.output / "page_10000.cpp"
        self.files = {self.page.name: "int answer() { return 42; }\n", "program.cpp": "int answer();\n"}
        self.metadata = dict(files=sorted(self.files), pages=1, roots=[fresh.ENTRY], allAnalyzedInstructions=True,
                             instructionLocalTemporaries=True, pendingTargets=[], missingStaticTargets=[])
        self.render()

    def render(self):
        initial = fresh.inputs(self.export, self.root)
        self.manifest.unlink(missing_ok=True)
        rendered = {name: fresh.write_unit(self.output / name, source) for name, source in self.files.items()}
        fresh.publish(self.output, self.metadata, self.export, initial, rendered, self.root)

    def verify(self):
        fresh.verify(self.export, self.output, self.root)

    def test_clean_then_incremental_and_unrelated_ui(self):
        before = self.page.stat().st_mtime_ns
        original = self.manifest.read_bytes()
        (self.native / "window.mm").write_text("// new layout")
        (self.tools / "unrelated.py").write_text("# not imported")
        self.verify()
        self.render()
        self.assertEqual(before, self.page.stat().st_mtime_ns)
        self.assertEqual(original, self.manifest.read_bytes())

    def test_content_not_time_for_export_registry_transitive_imports_and_entries(self):
        for path in (self.tools / "helper.py", self.tools / "native_sources.py", self.tools / "production_routes.toml",
                     self.native / "entries.inc", self.native / "match_eng_leaves.hpp",
                     self.export / "instructions.sqlite", self.export / "segment.bin"):
            with self.subTest(name=path.name):
                original, stamp = path.read_bytes(), path.stat().st_mtime_ns
                path.write_bytes(original.replace(b"1", b"2") if b"1" in original else original[::-1])
                os.utime(path, ns=(stamp, stamp))
                with self.assertRaisesRegex(ValueError, path.name):
                    self.verify()
                path.write_bytes(original)
        (self.native / "more.inc").touch()
        with self.assertRaisesRegex(ValueError, "more.inc"):
            self.verify()

    def test_nested_entry_file_is_an_input_but_third_party_paths_are_not(self):
        for directory in ("compat/vendor", "generated", "engine/third_party"):
            path = self.native / directory
            path.mkdir(parents=True)
            (path / "ignored.inc").write_text("pc == 0x10000004")
        self.verify()
        (self.native / "engine/entries.inc").write_text("ENTRY(2)")
        with self.assertRaisesRegex(ValueError, "engine/entries.inc"):
            self.verify()

    def test_native_observation_and_declining_owner_changes(self):
        probe = self.native / "probe_checks.cpp"
        probe.write_text("if (s.pc == 0x10000104) stop();")
        with self.assertRaisesRegex(ValueError, "allPCs"):
            self.verify()
        self.render()
        hook = self.native / "probe.cpp"
        hook.write_text(probe.read_text())
        with self.assertRaisesRegex(ValueError, "hostPCs"):
            self.verify()
        self.render()
        hook.write_text(hook.read_text() + "\nbool try_modern_probe(State& s, std::uint32_t entry) {\n"
                        "    ++calls; return false;\n}\n")
        with self.assertRaisesRegex(ValueError, "countedDeclines"):
            self.verify()

    def test_watched_page_matches_clean_render_after_invalidation(self):
        import compile_recomp as generator

        records = [dict(address=a, size=4, flow="FALL_THROUGH", flows=[], assembly="nop",
                        ops=[], fallthrough=a + 4) for a in (0x20000000, 0x20000004)]
        records.append(dict(address=0x20000008, size=4, flow="TERMINATOR", flows=[], assembly="blr",
                            ops=[["RETURN", None, ["register", "4128", 4]]]))

        def page(watched):
            with patch.object(generator, "HOST_OBSERVED_INSTRUCTIONS", watched):
                return generator.generate_page(0x20000, records, {r["address"] for r in records},
                                               block_accounting=True)

        self.files[self.page.name] = page(generator.observed_instructions(self.native))
        self.render()
        self.assertIn("s.charge(2);", self.page.read_text())
        (self.native / "platform/macos").mkdir(parents=True)
        (self.native / "platform/macos/host.cpp").write_text("if (s.pc == 0x20000004) stop();")
        with self.assertRaisesRegex(ValueError, "hostPCs"):
            self.verify()
        self.files[self.page.name] = page(generator.observed_instructions(self.native))
        self.render()
        self.verify()
        clean = page(frozenset({0x20000004}))
        self.assertIn("\ns.step(0x20000004);\n", clean)
        self.assertEqual(clean, self.page.read_text())

    def test_damaged_missing_or_extra_units_and_options(self):
        for data in (b"", b"damaged", b"\xff", None):
            with self.subTest(data=data):
                if data is None:
                    self.page.unlink()
                else:
                    self.page.write_bytes(data)
                with self.assertRaisesRegex(ValueError, self.page.name):
                    self.verify()
                self.render()
                self.verify()
        self.metadata["instructionLocalTemporaries"] = False
        self.render()
        with self.assertRaisesRegex(ValueError, "options"):
            self.verify()
        self.metadata["instructionLocalTemporaries"] = True
        self.render()
        (self.output / "unexpected.cpp").touch()
        with self.assertRaisesRegex(ValueError, "unexpected.cpp"):
            self.verify()

    def test_failed_publication_cannot_certify_partial_output(self):
        self.manifest.unlink()
        initial = fresh.inputs(self.export, self.root)
        rendered = fresh.outputs(self.output, self.metadata)
        with patch.object(Path, "replace", side_effect=InterruptedError):
            with self.assertRaises(InterruptedError):
                self.render()
        with self.assertRaisesRegex(ValueError, "Missing generation manifest"):
            self.verify()
        (self.tools / "hooks.py").write_text("def emit(): pass\n")
        with self.assertRaisesRegex(ValueError, "Inputs during generation"):
            fresh.publish(self.output, self.metadata, self.export, initial, rendered, self.root)
        self.page.write_text("partial")
        with self.assertRaisesRegex(ValueError, "Emitted C[+][+]"):
            fresh.publish(self.output, self.metadata, self.export, initial, rendered, self.root)
        self.assertFalse(self.manifest.exists())

    def test_manifest_damage(self):
        data = json.loads(self.manifest.read_text())
        data["pages"] = 2
        self.manifest.write_text(json.dumps(data))
        with self.assertRaisesRegex(ValueError, "damaged"):
            self.verify()
        self.manifest.write_text("{")
        with self.assertRaises(ValueError):
            self.verify()

    def test_dev_build_rejects_stale_inputs_before_compilation(self):
        # A clean, isolated CMake project exercises the real build entry point.
        build = self.current / "build"
        (self.native / "CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 3.28)
project(Freshness CXX)
set(CM_GENERATED_DIR "" CACHE PATH "generated")
set(CM_ORACLE_DIR "" CACHE PATH "export")
add_library(sample STATIC "${CM_GENERATED_DIR}/page_10000.cpp")
''')
        subprocess.run(["cmake", "-S", self.native, "-B", build, "-DCMAKE_BUILD_TYPE=Release",
                        f"-DCM_GENERATED_DIR={self.output}", f"-DCM_ORACLE_DIR={self.export}"],
                       check=True, capture_output=True)
        command = [self.tools / "dev.sh", "build", "sample"]
        subprocess.run(command, check=True, capture_output=True)
        library = build / "libsample.a"
        stamp = library.stat().st_mtime_ns
        subprocess.run(command, check=True, capture_output=True)
        self.assertEqual(library.stat().st_mtime_ns, stamp)
        for source in ("if (s.pc == 0x10000104) stop();", "bool try_modern_sample(State& s, std::uint32_t e) { ++calls; return false;\n}"):
            (self.native / "host.cpp").write_text(source)
            for args in (["build", "sample"], ["pgo", "select"], ["pgo", "instrument"]):
                with self.subTest(command=args, source=source):
                    result = subprocess.run([self.tools / "dev.sh", *args], text=True, capture_output=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("tools/dev.sh generate", result.stderr)
                    self.assertEqual(library.stat().st_mtime_ns, stamp)
        (self.native / "host.cpp").unlink()
        cache = build / "CMakeCache.txt"
        cache.write_text(cache.read_text().replace(f"CM_GENERATED_DIR:PATH={self.output}",
                                                   f"CM_GENERATED_DIR:PATH={self.root}"))
        result = subprocess.run(command, text=True, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Unexpected CM_GENERATED_DIR", result.stderr)


if __name__ == "__main__":
    unittest.main()
