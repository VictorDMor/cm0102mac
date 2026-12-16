#!/usr/bin/env python3
"""Isolated original pages and call contracts for ZIPDIR.CPP."""
from isolated_reference import isolated_reference, write_reference
from zipdir_audit import ROUTINES, require_zipdir_index


def render(db, userops):
    require_zipdir_index(db)
    return isolated_reference(db, userops, "zipdir", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
