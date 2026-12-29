#!/usr/bin/env python3
"""Isolate area routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from area_audit import ROUTINES, require_area_index


def render(db, userops):
    require_area_index(db)
    return isolated_reference(db, userops, "area", ROUTINES, recursive=(0x10714000,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
