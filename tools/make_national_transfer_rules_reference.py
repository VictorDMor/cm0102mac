#!/usr/bin/env python3
"""Isolate national_transfer_rules routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from national_transfer_rules_audit import ROUTINES, require_national_transfer_rules_index


def render(db, userops):
    require_national_transfer_rules_index(db)
    return isolated_reference(db, userops, "national_transfer_rules", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
