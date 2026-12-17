#!/usr/bin/env python3
"""Isolate the record utilities and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from record_utils_audit import ROUTINES, require_record_utils_index


def render(db, userops):
    require_record_utils_index(db)
    return isolated_reference(db, userops, "record_utils", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
