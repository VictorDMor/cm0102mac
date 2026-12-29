#!/usr/bin/env python3
"""Isolate match_day routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from match_day_audit import ROUTINES, require_match_day_index


def render(db, userops):
    require_match_day_index(db)
    return isolated_reference(db, userops, "match_day", ROUTINES, recursive=(0x101cf8b0,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
