#!/usr/bin/env python3
"""Isolated reference for SETUP.CPP's start screen."""
from isolated_reference import isolated_reference, write_reference
from setup_start_audit import ROUTINES, require_setup_start_index


def render(db, userops):
    require_setup_start_index(db)
    return isolated_reference(db, userops, "setup_start", ROUTINES, recursive=(0x10342c80,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
