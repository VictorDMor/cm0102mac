#!/usr/bin/env python3
"""Isolate year_award routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from year_award_audit import ROUTINES, require_year_award_index


def render(db, userops):
    require_year_award_index(db)
    return isolated_reference(db, userops, "year_award", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
