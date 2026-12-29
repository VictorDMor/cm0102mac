#!/usr/bin/env python3
"""Isolate network routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from network_audit import ROUTINES, require_network_index


def render(db, userops):
    require_network_index(db)
    return isolated_reference(db, userops, "network", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
