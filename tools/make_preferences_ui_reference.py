"""Give the preference UI check exact PCs without changing game accounting."""
import argparse
import json
from pathlib import Path
import re
import sqlite3

from compile_recomp import generate_page
from setup_start_audit import ROUTINES
from preferences_actions_audit import CONTRACTS as ACTIONS, require_preferences_actions_bodies
from preferences_screen_audit import CONTRACTS as SCREEN, require_preferences_screen_bodies


def render(export):
    # Keep the entry hooks and the rest of each page. The same executable
    # exercises profile, explicit original and default owner dispatch.
    userops = json.loads((export / 'program.json').read_text())['userops']
    # Changing the language refreshes the default country when a database
    # is present. This child also belongs to SETUP and loses its step charges.
    country = next(row for row in ROUTINES if row[0] == 0x10343200)
    measured = (*ACTIONS, *SCREEN, country)
    pages = sorted({page for start, end, *_ in measured
                    for page in range(start >> 12, ((end - 1) >> 12) + 1)})
    with sqlite3.connect((export / 'instructions.sqlite').resolve().as_uri() + '?mode=ro',
                         uri=True) as db:
        bodies = {page: [json.loads(row[0]) for row in db.execute(
            'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address',
            (page << 12, (page + 1) << 12))] for page in pages}
    records = [r for body in bodies.values() for r in body]
    require_preferences_actions_bodies(records, complete=True)
    require_preferences_screen_bodies(records, complete=True)
    source = '\n'.join(generate_page(page, body, {r['address'] for r in body}, userops=userops,
                                    block_accounting=False) for page, body in bodies.items())

    # The native form has no step accounting. Keep an independent count of
    # the reference instructions executed within each completed UI root.
    def watch(match):
        pc = int(match[1], 16)
        if any(start <= pc < end for start, end, *_ in measured):
            return f'{match[0]} preference_reference_step({match[1]});'
        return match[0]

    declaration = ('#include <cstdint>\n'
                   'namespace cm::aot { void preference_reference_step(std::uint32_t); }\n')
    return declaration + re.sub(r's\.step\((0x[0-9a-f]+)\);', watch, source)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('export', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.write_text(render(args.export))
