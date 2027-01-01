#!/usr/bin/env python3
"""Isolate staff_records routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from staff_records_audit import ROUTINES, require_staff_records_index


def render(db, userops):
    require_staff_records_index(db)
    return isolated_reference(db, userops, "staff_records", ROUTINES, recursive=(0x10384e50, 0x103883d0), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
