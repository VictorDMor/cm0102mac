#!/usr/bin/env python3
"""Isolate the disciplinary rulebook routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from ruling_body_audit import ROUTINES, require_ruling_body_index


def render(db, userops):
    require_ruling_body_index(db)
    return isolated_reference(db, userops, "ruling_body", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
