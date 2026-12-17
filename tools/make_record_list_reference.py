#!/usr/bin/env python3
"""Isolated record-list operations and call contracts."""
from isolated_reference import isolated_reference, write_reference
from record_list_audit import ROUTINES, require_record_list_index


def render(db, userops):
    require_record_list_index(db)
    return isolated_reference(db, userops, "record_list", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
