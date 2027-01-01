#!/usr/bin/env python3
"""Isolate year_ratings routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from year_ratings_audit import ROUTINES, require_year_ratings_index


def render(db, userops):
    require_year_ratings_index(db)
    return isolated_reference(db, userops, "year_ratings", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
