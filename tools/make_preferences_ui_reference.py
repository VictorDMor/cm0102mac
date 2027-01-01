"""Give the preference UI check exact PCs without changing game accounting."""
import argparse
import json
from pathlib import Path
import sqlite3

from compile_recomp import generate_page
from preferences_actions_audit import CONTRACTS as ACTIONS, require_preferences_actions_bodies
from preferences_screen_audit import CONTRACTS as SCREEN, require_preferences_screen_bodies


def render(export):
    # Keep the entry hooks and the rest of each page. The same executable
    # exercises profile, explicit original and default owner dispatch.
    userops = json.loads((export / 'program.json').read_text())['userops']
    pages = sorted({page for start, end, *_ in ACTIONS + SCREEN
                    for page in range(start >> 12, ((end - 1) >> 12) + 1)})
    with sqlite3.connect((export / 'instructions.sqlite').resolve().as_uri() + '?mode=ro',
                         uri=True) as db:
        bodies = {page: [json.loads(row[0]) for row in db.execute(
            'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address',
            (page << 12, (page + 1) << 12))] for page in pages}
    records = [r for body in bodies.values() for r in body]
    require_preferences_actions_bodies(records, complete=True)
    require_preferences_screen_bodies(records, complete=True)
    return '\n'.join(generate_page(page, body, {r['address'] for r in body}, userops=userops,
                                    block_accounting=False) for page, body in bodies.items())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('export', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.write_text(render(args.export))
