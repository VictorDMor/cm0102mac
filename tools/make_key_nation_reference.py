#!/usr/bin/env python3
"""Isolate key nation routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from key_nation_audit import ROUTINES, require_key_nation_index


def render(db, userops):
    require_key_nation_index(db)
    return isolated_reference(db, userops, "key_nation", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
