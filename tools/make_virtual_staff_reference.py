#!/usr/bin/env python3
"""Isolated virtual staff generation and call contracts."""
from isolated_reference import isolated_reference, write_reference
from virtual_staff_audit import ROUTINES, require_virtual_staff_index


def render(db, userops):
    require_virtual_staff_index(db)
    return isolated_reference(db, userops, "virtual_staff", ROUTINES, recursive=(0x10430090,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
