#!/usr/bin/env python3
"""Isolate attendance routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from match_attendance_audit import ROUTINES, require_match_attendance_index


def render(db, userops):
    require_match_attendance_index(db)
    return isolated_reference(db, userops, "match_attendance", ROUTINES, recursive=(0x104b21b0,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
