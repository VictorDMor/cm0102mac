#!/usr/bin/env python3
"""Isolate the match officials manager and its call contracts."""
from isolated_reference import isolated_reference, write_reference
from officials_manager_audit import ROUTINES, require_officials_manager_index


def render(db, userops):
    require_officials_manager_index(db)
    return isolated_reference(db, userops, "officials_manager", ROUTINES, recursive=(0x102d23b0,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
