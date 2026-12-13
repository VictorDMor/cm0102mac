"""Account for literal equivalence declarations and run required names with fresh CTest evidence."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".local/current/build"
DECLARATION = re.compile(r"(add_test|cm_add_sharded_test)\(NAME\s+(\w+_equivalence)\s")


def declaration_source(native):
    """Expand explicit project fragments in place so surrounding guards survive."""
    source = (native / "CMakeLists.txt").read_text()
    return re.sub(r'^[ \t]*include\(([\w/-]+\.cmake)\)[ \t]*$', lambda m: (native / m[1]).read_text(),
                  source, flags=re.M)


def missing_inputs(condition, cache):
    """Recognize only the project's simple, conjunctive EXISTS guards."""
    missing = []
    for term in condition.split(" AND "):
        match = re.fullmatch(r'EXISTS "\$\{(\w+)\}([^"]*)"', term)
        if not match or match[1] not in cache:
            return []
        path = cache[match[1]] + match[2]
        if not path or not Path(path).exists():
            missing.append(match[1] + match[2])
    return missing


def declarations(source, cache):
    guards, declared = [], {}
    for raw in source.splitlines():
        line = raw.strip()
        if line.startswith("if("):
            guards.append(missing_inputs(line[3:-1], cache) if line.endswith(")") else [])
        elif line.startswith(("else(", "elseif(")):
            guards[-1] = []
        elif line.startswith("endif("):
            guards.pop()
        elif match := DECLARATION.match(line + " "):
            row = declared.setdefault(match[2], {"guards": [], "shards": 0})
            row["guards"].append([path for group in guards for path in group])
            if match[1] == "cm_add_sharded_test":
                count = re.search(r"\bSHARDS (\d+)\b", line)
                row["shards"] = int(count[1] if count else cache["CM_CHECK_SHARDS"])
    return declared


def prop(test, name):
    return next((p["value"] for p in test.get("properties", []) if p["name"] == name), [])


def unavailable(tests, build):
    """Headless preflight shared with dev.sh. Shard records are outputs."""
    blocked, setup = {}, defaultdict(set)
    outputs = (build / "shards").resolve()
    for name, test in tests.items():
        for fixture in prop(test, "FIXTURES_SETUP"):
            setup[fixture].add(name)
        cmd = test.get("command", [])
        if prop(test, "DISABLED"):
            blocked[name] = "disabled"
        elif not cmd:
            blocked[name] = "no executable in CTest"
        elif any(".app/" in arg for arg in cmd):
            blocked[name] = "requires a window"
        else:
            for arg in cmd:
                if not arg.startswith("/"):
                    continue
                path = Path(arg)
                if path.parent == build and path.name.endswith("_coverage.txt"):
                    continue  # Component checkers create their own coverage reports.
                if not path.exists() and not path.resolve().is_relative_to(outputs):
                    blocked[name] = f"missing path: {arg}"
                    break
    changed = True
    while changed:
        changed = False
        for name, test in tests.items():
            if name in blocked:
                continue
            for fixture in prop(test, "FIXTURES_REQUIRED"):
                if not setup[fixture] or setup[fixture].intersection(blocked):
                    blocked[name] = f"unavailable fixture: {fixture}"
                    changed = True
                    break
    return blocked


def members(name, count):
    if not count:
        return [name]
    return [name + "_setup", *(f"{name}_shard{i}" for i in range(count)), name]


def inventory(declared, tests, blocked):
    rows = {}
    for name, spec in sorted(declared.items()):
        expected = members(name, spec["shards"])
        missing = [n for n in expected if n not in tests]
        reason = ""
        # A registered test can lose its inputs after configuration. Multiple
        # declarations can also be alternative branches of the same test.
        guards = spec["guards"]
        if all(guards):
            reason = "missing input: " + ", ".join(sorted({x for group in guards for x in group}))
        elif name not in tests:
            reason = "unresolved registration"
        elif missing:
            reason = "unregistered: " + ", ".join(missing)
        elif spec["shards"] and set(prop(tests[name], "DEPENDS")) != set(expected[1:-1]):
            reason = "incomplete shard dependencies"
        elif failures := [n for n in expected if n in blocked]:
            reason = f"{failures[0]}: {blocked[failures[0]]}"
        rows[name] = dict(registered=name in tests, enabled=name in tests and not prop(tests[name], "DISABLED"),
                          runnable=not reason, reason=reason, shards=spec["shards"], executed=False, passed=False)
    return rows


def record_results(rows, selected, report):
    """Count a logical run only with the aggregate, setup and every shard."""
    cases = {}
    for case in ET.parse(report).iter("testcase"):
        name = case.attrib["name"]
        if name in cases:
            raise ValueError(f"Duplicate CTest result for {name}")
        cases[name] = case
    for name in selected:
        row = rows[name]
        expected = members(name, row["shards"])
        absent = [n for n in expected if n not in cases or cases[n].get("status") not in ("run", "fail")
                  or cases[n].find("skipped") is not None]
        row["executed"] = not absent
        failed = [n for n in expected if n in cases and
                  (cases[n].get("status") == "fail" or cases[n].find("failure") is not None
                   or cases[n].find("error") is not None)]
        row["passed"] = not absent and not failed
        if absent or failed:
            row["reason"] = "missing, skipped or failed: " + ", ".join(absent + failed)


def selection(names):
    return "^(" + "|".join(re.escape(n) for n in sorted(names)) + ")$"


def run_required(rows, names):
    if not names:
        raise ValueError("No equivalence test selected")
    unavailable_names = [n for n in names if n not in rows or not rows[n]["runnable"]]
    if unavailable_names:
        for name in unavailable_names:
            print(f"{name}: " + (rows[name]["reason"] if name in rows else "not a literal equivalence test"),
                  file=sys.stderr)
        return False
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        report = Path(tmp) / "results.xml"
        result = subprocess.run([str(ROOT / "tools/dev.sh"), "test", "-R", selection(names),
                                 "--output-junit", str(report)], stdout=sys.stderr)
        if not report.is_file():
            print("Missing current CTest results", file=sys.stderr)
            return False
        record_results(rows, names, report)
    for name in names:
        if not rows[name]["passed"]:
            print(f"{name}: {rows[name]['reason']}", file=sys.stderr)
    return result.returncode == 0 and all(rows[n]["passed"] for n in names)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--run", nargs="+", metavar="NAME", help="require all named literal tests to run and pass")
    mode.add_argument("--runnable", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    listing = json.loads(subprocess.check_output(["ctest", "--test-dir", str(BUILD), "--show-only=json-v1"]))
    tests = {t["name"]: t for t in listing["tests"]}
    blocked = unavailable(tests, BUILD)
    if args.runnable:
        names = tests.keys() - blocked.keys()
        print(f"Running {len(names)} of {len(tests)} registered tests with available headless inputs.", file=sys.stderr)
        if not names:
            raise ValueError("No runnable headless tests")
        print(selection(names))
        return 0
    cache = dict(re.findall(r"^(\w+):\w+=(.*)$", (BUILD / "CMakeCache.txt").read_text(), re.M))
    cache["CMAKE_SOURCE_DIR"] = cache["CMAKE_CURRENT_SOURCE_DIR"] = cache["CMAKE_HOME_DIRECTORY"]
    declared = declarations(declaration_source(ROOT / "native"), cache)
    if not declared or not tests:
        raise ValueError("Empty equivalence declarations or CTest listing")
    rows = inventory(declared, tests, blocked)
    ok = args.run is None or run_required(rows, args.run)
    extra = sorted(n for n in tests.keys() - rows.keys() if n.endswith("_equivalence"))
    counts = {key: sum(bool(row[key]) for row in rows.values())
              for key in ("registered", "enabled", "runnable", "executed", "passed")}
    if args.json:
        print(json.dumps(dict(declared=len(rows), **counts, other_registered=extra, tests=rows), indent=2))
    else:
        print(f"Literal equivalence names: declared={len(rows)}", *(f"{k}={v}" for k, v in counts.items()))
        print(f"Other registered equivalence names: {len(extra)}. Execution counts cover this invocation only.")
        groups = defaultdict(list)
        for name, row in rows.items():
            if row["reason"]:
                groups[row["reason"].removeprefix(name + ": ")].append(name)
        for reason, names in groups.items():
            detail = ", ".join(names) if len(names) <= 20 else "use --json for the full list"
            print(f"{reason} ({len(names)}):", detail)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
