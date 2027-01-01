#!/usr/bin/env python3
"""Isolate menubar routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from menubar_audit import ROUTINES, require_menubar_index


def render(db, userops):
    require_menubar_index(db)
    return isolated_reference(db, userops, "menubar", ROUTINES, coverage=True, competition_retirement=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
