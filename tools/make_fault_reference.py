#!/usr/bin/env python3
"""Build exact instruction PCs for runtime-library fault comparisons."""
import argparse
import inspect
import json
from pathlib import Path
import re
import sqlite3

from compile_recomp import generate_page
import allocator_audit
import file_controller_audit
import file_path_audit
import floating_input_audit
import formatted_output_audit
import integer_parsing_audit
import stream_buffer_audit
import stream_io_audit
import string_core_audit

FAMILIES = {
    "allocator": allocator_audit,
    "floating_input": floating_input_audit,
    "integer_parsing": integer_parsing_audit,
    "string_core": string_core_audit,
    "formatted_output": formatted_output_audit,
    "stream_buffer": stream_buffer_audit,
    "stream_io": stream_io_audit,
    "file_controller": file_controller_audit,
    "file_path": file_path_audit,
}


def render(db, userops, family):
    audit = FAMILIES[family]
    disabled = {name: False for name in inspect.signature(generate_page).parameters
                if name.endswith("_hooks") or name == "guest_context_transfers"}
    bodies = {}
    for (start, end, _), count in zip(audit.CONTRACTS, audit.INSTRUCTION_COUNTS, strict=True):
        rows = [json.loads(row[0]) for row in db.execute(
            "SELECT body FROM instructions WHERE address >= ? AND address < ? ORDER BY address", (start, end))]
        if len(rows) != count:
            raise ValueError(f"Missing original {family} body at {start:#x}")
        for row in rows:
            bodies.setdefault(row["address"] >> 12, []).append(row)
    if family != "string_core":
        check_bodies = getattr(audit, f"require_{family}_bodies")
        check_bodies([r for page in bodies.values() for r in page])
    check_page = getattr(audit, f"require_{family}_contract")
    units, cases = [], []
    selected = {r["address"] for rows in bodies.values() for r in rows}
    for page, rows in sorted(bodies.items()):
        check_page(page, rows)
        code = generate_page(page, rows, selected, userops=userops, block_accounting=False, **disabled)
        fun = f"{family}_faults_{page:x}"
        code = code.replace(f"page_{page:x}", fun)
        steps = [int(v, 16) for v in re.findall(r"s\.step\((0x[0-9a-f]+)\);", code)]
        if (steps != [row["address"] for row in rows] or "try_modern_" in code or
                "s.charge(" in code or f"bool {fun}(State& s)" not in code):
            raise ValueError(f"Unexpected dispatch or accounting on {family} page {page:#x}")
        units.append(code)
        cases.append(f"case {page:#x}: return {fun}(s);")
    units.append("namespace cm::aot { bool instruction_fault_reference(State& s) { switch (s.pc >> 12) {\n" +
                 "\n".join(cases) + "\ndefault: return false; } } }\n")
    return "\n".join(units)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("family", choices=FAMILIES)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with sqlite3.connect((args.input / "instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True) as db:
        source = render(db, json.loads((args.input / "program.json").read_text())["userops"], args.family)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(source)


if __name__ == "__main__":
    main()
