#!/usr/bin/env python3
"""Isolate stadium routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from stadium_audit import ROUTINES, require_stadium_index


def render(db, userops):
    require_stadium_index(db)
    return isolated_reference(db, userops, "stadium", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
