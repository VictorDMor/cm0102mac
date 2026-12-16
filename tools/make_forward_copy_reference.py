#!/usr/bin/env python3
"""Isolated original and branch contract for forward byte copy."""
from forward_copy_audit import ROUTINES, require_forward_copy_index
from isolated_reference import isolated_reference, write_reference


def render(db, userops):
    require_forward_copy_index(db)
    return isolated_reference(db, userops, "forward_copy", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
