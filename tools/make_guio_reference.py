#!/usr/bin/env python3
"""Isolate guio routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from guio_audit import ROUTINES, require_guio_index


def render(db, userops):
    require_guio_index(db)
    return isolated_reference(db, userops, "guio", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
