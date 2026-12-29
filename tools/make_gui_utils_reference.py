#!/usr/bin/env python3
"""Isolate gui_utils routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from gui_utils_audit import ROUTINES, require_gui_utils_index


def render(db, userops):
    require_gui_utils_index(db)
    return isolated_reference(db, userops, "gui_utils", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
