#!/usr/bin/env python3
"""Isolate fixture filter routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from fixture_filter_audit import ROUTINES, require_fixture_filter_index


def render(db, userops):
    require_fixture_filter_index(db)
    return isolated_reference(db, userops, "fixture_filter", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
