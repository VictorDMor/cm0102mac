"""Build private, per-entry originals that return control at each call."""
import argparse
from contextlib import closing
import inspect
import json
from pathlib import Path
import re
import sqlite3

from compile_recomp import generate_page
from tactics_audit import routine_records


def write_reference(description, render):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    index = (args.input / "instructions.sqlite").resolve().as_uri() + "?mode=ro"
    with closing(sqlite3.connect(index, uri=True)) as db:
        source = render(db, json.loads((args.input / "program.json").read_text())["userops"])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(source)


def shape(start, records):
    """Only the test binary sees the private list of instructions and branch destinations."""
    sites = ",\n".join("    " + ", ".join(f'{r["address"]:#x}' for r in records[i:i+8])
                       for i in range(0, len(records), 8))
    branches, calls = [], []
    for record in records:
        flow = record["flow"]
        if "CALL" in flow:
            if flow != "UNCONDITIONAL_CALL" or len(record["flows"]) != 1:
                raise ValueError(f"Unsupported call at {record['address']:#x}")
            calls.append(f'    {{{record["address"]:#x}, {record["flows"][0]:#x}, {record["fallthrough"]:#x}}}')
            continue
        if not flow.startswith("CONDITIONAL_"):
            continue
        if flow == "CONDITIONAL_JUMP" and len(record["flows"]) == 1:
            taken = hex(record["flows"][0])
        elif flow == "CONDITIONAL_TERMINATOR":
            taken = "aot::return_sentinel"
        else:
            raise ValueError(f"Unsupported conditional transfer at {record['address']:#x}")
        branches.append(f'    {{{record["address"]:#x}, {taken}, {record["fallthrough"]:#x}}}')
    def table(kind, name, rows):
        return f"static constexpr {kind} {name}[]{{\n" + ",\n".join(rows) + "\n};\n" if rows else ""

    fields = ["sites", "branches" if branches else "{}", "calls" if calls else "{}"]
    return (f"case {start:#x}: {{\nstatic constexpr Word sites[]{{\n{sites}\n}};\n" +
            table("Branch", "branches", branches) + table("CallSite", "calls", calls) +
            "return {" + ", ".join(fields) + "};\n}")


def isolated_reference(db, userops, name, bodies, *, recursive=(), coverage=False, competition_retirement=False):
    # A selected page may have direct, same-page or nested calls in production.
    # The oracle can only execute addresses in the current audited body.
    disabled = {arg: False for arg in inspect.signature(generate_page).parameters
                if arg.endswith("_hooks") or arg == "guest_context_transfers"}
    # The menu lists apply the same historical rule on both sides. This
    # enables the policy at the original site without routing any callee.
    disabled["competition_retirement_hooks"] = competition_retirement
    units, routes, shapes = [], [], []
    observed = set()
    for start, stop, *_ in bodies:
        records = routine_records(db, start, stop)
        selected = {r["address"] for r in records}
        if start not in selected:
            raise ValueError(f"Missing {name} root {start:#x}")
        internal = {pc for r in records if "CALL" in r["flow"] for pc in r["flows"] if pc in selected}
        if internal:
            if internal != {start} or start not in recursive or any(
                    start in r["flows"] and "CALL" not in r["flow"] for r in records):
                raise ValueError(f"Unexpected internal {name} call at {start:#x}")
            observed.add(start)
            # An inner call back to this entry must surface as a dependency.
            # The incoming LR is arbitrary, even if it equals an internal continuation.
            routes.append(f"if (!first && root == {start:#x} && s.pc == root) return false;")
        if coverage:
            shapes.append(shape(start, records))
        for page in sorted({pc >> 12 for pc in selected}):
            part = [r for r in records if r["address"] >> 12 == page]
            code = generate_page(page, part, selected - internal, userops=userops, **disabled)
            symbol = f"{name}_reference_{start:x}_{page:x}"
            code = code.replace(f"page_{page:x}", symbol).replace(f"{symbol}_impl<true,", f"{symbol}_impl<false,")
            if f"bool {symbol}(State& s)" not in code or "try_modern_" in code or "complete_context_transfer" in code:
                raise ValueError(f"Missing isolated {name} reference at {start:#x}")
            units.append(code)
            routes.append(f"if (root == {start:#x} && s.pc >= {max(start, page << 12):#x} && "
                          f"s.pc < {min(stop, (page + 1) << 12):#x}) return {symbol}(s);")
    if observed != set(recursive):
        raise ValueError(f"Stale recursive {name} call list")
    units.append("namespace cm::aot { bool " + name +
                 "_reference(State& s, std::uint32_t root, [[maybe_unused]] bool first) {\n" +
                 "\n".join(routes) + "\nreturn false; } }\n")
    if coverage:
        units.append('#include "support/isolated_shape.hpp"\nnamespace cm::checks::isolated { Shape ' + name +
                     '_shape(Word root) {\nswitch (root) {\n' + "\n".join(shapes) +
                     '\ndefault: throw std::logic_error("Unknown isolated reference");\n}\n} }\n')
    source = "\n".join(units).replace('#include "aot_runtime.hpp"',
        '#include "aot_runtime.hpp"\nnamespace cm::aot { void ' + name + '_step(State&, std::uint32_t); }')
    return re.sub(r'(s|counter)\.step\((0x[0-9a-f]+)\);', name + r'_step(s, \2); \1.step(\2);', source)
