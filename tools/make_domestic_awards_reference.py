#!/usr/bin/env python3
"""Isolate domestic_awards routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from domestic_awards_audit import ROUTINES, require_domestic_awards_index


def render(db, userops):
    require_domestic_awards_index(db)
    return isolated_reference(db, userops, "domestic_awards", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
