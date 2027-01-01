#!/usr/bin/env python3
"""Isolate award_base routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from award_base_audit import ROUTINES, require_award_base_index


def render(db, userops):
    require_award_base_index(db)
    return isolated_reference(db, userops, "award_base", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
