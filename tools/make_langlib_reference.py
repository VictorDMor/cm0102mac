#!/usr/bin/env python3
"""Isolate langlib routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from langlib_audit import ROUTINES, require_langlib_index


def render(db, userops):
    require_langlib_index(db)
    return isolated_reference(db, userops, "langlib", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
