#!/usr/bin/env python3
"""Isolate file_llist routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from file_llist_audit import ROUTINES, require_file_llist_index


def render(db, userops):
    require_file_llist_index(db)
    return isolated_reference(db, userops, "file_llist", ROUTINES, recursive=(0x107495b0,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
