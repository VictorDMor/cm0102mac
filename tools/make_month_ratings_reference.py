#!/usr/bin/env python3
"""Isolate month_ratings routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from month_ratings_audit import ROUTINES, require_month_ratings_index


def render(db, userops):
    require_month_ratings_index(db)
    return isolated_reference(db, userops, "month_ratings", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
