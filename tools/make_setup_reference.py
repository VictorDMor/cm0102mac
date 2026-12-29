#!/usr/bin/env python3
"""Isolated reference for SETUP.CPP's competition lists and lookup table."""
from isolated_reference import isolated_reference, write_reference
from setup_audit import Production, require_setup_index


def render(db, userops):
    require_setup_index(db)
    return isolated_reference(db, userops, "setup", Production.ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
