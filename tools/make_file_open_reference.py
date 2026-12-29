#!/usr/bin/env python3
"""Isolate file_open routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from file_open_audit import ROUTINES, require_file_open_index


def render(db, userops):
    require_file_open_index(db)
    return isolated_reference(db, userops, "file_open", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
