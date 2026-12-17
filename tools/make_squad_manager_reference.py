#!/usr/bin/env python3
"""Isolate squad manager routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from squad_manager_audit import ROUTINES, require_squad_manager_index


def render(db, userops):
    require_squad_manager_index(db)
    return isolated_reference(db, userops, "squad_manager", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
