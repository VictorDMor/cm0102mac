#!/usr/bin/env python3
"""Isolate award_screens routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from award_screens_audit import ROUTINES, require_award_screens_index


def render(db, userops):
    require_award_screens_index(db)
    return isolated_reference(db, userops, "award_screens", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
