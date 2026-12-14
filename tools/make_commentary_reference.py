#!/usr/bin/env python3
"""Independent original pages for MATCH_EVENTS commentary and its catalog."""
import argparse
import inspect
import json
from pathlib import Path
import re
import sqlite3

from compile_recomp import generate_page
from match_event_audit import COMMENTARY_BODIES, require_event_inventory


def render(db, userops):
    require_event_inventory(db)
    # Keep the independent emission oracle and the existing MATCH_ENG
    # catalog cleanup. All remaining calls cross an explicit dependency
    # boundary, including calls to another commentary routine.
    disabled = {arg: False for arg in inspect.signature(generate_page).parameters
                if arg.endswith("_hooks") or arg == "guest_context_transfers"}
    units, routes = [], []
    for start, stop, *_ in COMMENTARY_BODIES:
        records = [json.loads(row[0]) for row in db.execute(
            "SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address", (start, stop))]
        selected = {r["address"] for r in records}
        if any("CALL" in (r.get("flow") or "") and selected.intersection(r.get("flows") or ()) for r in records):
            raise ValueError(f"Internal commentary call at {start:#x}")
        for page in sorted({pc >> 12 for pc in selected}):
            part = [r for r in records if r["address"] >> 12 == page]
            code = generate_page(page, part, selected, userops=userops, **disabled)
            name = f"commentary_reference_{start:x}_{page:x}"
            code = code.replace(f"page_{page:x}", name).replace(f"{name}_impl<true,", f"{name}_impl<false,")
            if f"bool {name}(State& s)" not in code or "try_modern_" in code:
                raise ValueError(f"Missing isolated commentary reference at {start:#x}")
            units.append(code)
            routes.append(f"if (root == {start:#x} && s.pc >= {max(start, page << 12):#x} && s.pc < {min(stop, (page + 1) << 12):#x}) "
                          f"return {name}(s);")
    units.append("namespace cm::aot { bool commentary_reference(State& s, std::uint32_t root) {\n" +
                 "\n".join(routes) + "\nreturn false; } }\n")
    source = "\n".join(units).replace('#include "aot_runtime.hpp"',
        '#include "aot_runtime.hpp"\nnamespace cm::aot { void commentary_step(State&, std::uint32_t); }')
    return re.sub(r'(s|counter)\.step\((0x[0-9a-f]+)\);', r'commentary_step(s, \2); \1.step(\2);', source)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with sqlite3.connect((args.input / "instructions.sqlite").resolve().as_uri() + "?mode=ro", uri=True) as db:
        source = render(db, json.loads((args.input / "program.json").read_text())["userops"])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(source)


if __name__ == "__main__":
    main()
