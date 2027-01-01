#!/usr/bin/env python3
"""Isolate tournament_awards routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from tournament_awards_audit import ROUTINES, require_tournament_awards_index


def render(db, userops):
    require_tournament_awards_index(db)
    return isolated_reference(db, userops, "tournament_awards", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
