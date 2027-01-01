#!/usr/bin/env python3
"""Isolate player_search routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from player_search_audit import ROUTINES, require_player_search_index


def render(db, userops):
    require_player_search_index(db)
    return isolated_reference(db, userops, "player_search", ROUTINES, recursive=(0x102ec510,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
