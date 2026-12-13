"""Shared source discovery for generation, host audits and replay selection."""
import os
from pathlib import Path
import re


SOURCE_SUFFIXES = frozenset({".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".m", ".mm"})
EXCLUDED = {"vendor", "third_party", "third-party", "external", "generated", "build", "cmakefiles", "__pycache__"}
DIAGNOSTIC_DIRS = {"test", "tests", "testdata", "checks", "benchmarks", "characterization"}
DIAGNOSTIC_FILE = re.compile(r"(?:^|[._-])(?:tests?|checks|characterization|bench|benchmark)(?:[._-]|$)", re.I)
# Many production sources implement football fixtures, including league_base_fixtures.hpp.
# Only these legacy helpers live alongside the bindings without a test/check marker.
CHECK_SUPPORT = {
    "actor_action_check_fixtures.hpp", "aggregate_object_fixtures.hpp", "ball_contact_check_support.hpp",
    "check_shards.hpp", "compiler_arithmetic_fixtures.hpp", "engine_initialization_fixtures.hpp",
    "exception_search_fixtures.hpp", "file_controller_fixture.hpp", "record_group_fixtures.hpp",
    "record_history_fixtures.hpp", "record_query_fixtures.hpp", "register_context_fixtures.hpp",
    "shortlist_rewrite_fixture.hpp", "stdlib_core_fixtures.hpp", "time_runtime_fixtures.hpp",
    "transfer_manager_check_coverage.hpp", "tree_mutation_fixtures.hpp", "utility_object_fixtures.hpp",
}
PC_COMPARISON = re.compile(r"\bpc\s*[!=]=\s*(0x[0-9a-fA-F]{8})\b|\b(0x[0-9a-fA-F]{8})\s*[!=]=\s*[\w>.-]*\bpc\b")


def _unreadable(error):
    raise error


def source_files(native, *, checks=False, suffixes=SOURCE_SUFFIXES):
    """Walk below native without following directory links or descending into dependencies."""
    for parent, dirs, names in os.walk(native, onerror=_unreadable):
        dirs[:] = sorted(name for name in dirs
                         if not name.startswith((".", "cmake-build-"))
                         and name.lower() not in EXCLUDED
                         and (checks or name.lower() not in DIAGNOSTIC_DIRS))
        for name in sorted(names):
            if name.startswith(".") or (not checks and (DIAGNOSTIC_FILE.search(name) or name in CHECK_SUPPORT)):
                continue
            path = Path(parent) / name
            if path.suffix in suffixes and not path.is_symlink():
                yield path


def literal_pcs(paths):
    return frozenset(int(m[1] or m[2], 16) for path in paths
                     for m in PC_COMPARISON.finditer(path.read_text(errors="replace")))


# Only a literal environment read creates a replay switch. Skip comments and
# quoted examples so a checker, log message or obsolete note cannot opt in.
ORIGINAL_READ = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"'
    r'|\b(?:getenv|original_requested)\s*\(\s*"(CM_[A-Z0-9_]+_ORIGINAL)"\s*\)', re.S)


def original_switches(native):
    names = set()
    for path in source_files(native):
        text = path.read_text(errors="replace")
        if "_ORIGINAL" in text:
            names.update(m[1] for m in ORIGINAL_READ.finditer(text) if m[1])
    return sorted(names)
