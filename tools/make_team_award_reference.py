#!/usr/bin/env python3
"""Isolate team_award routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from team_award_audit import ROUTINES, require_team_award_index


def render(db, userops):
    require_team_award_index(db)
    return isolated_reference(db, userops, "team_award", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
