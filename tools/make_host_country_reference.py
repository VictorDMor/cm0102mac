#!/usr/bin/env python3
"""Isolate host_country routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from host_country_audit import ROUTINES, require_host_country_index


def render(db, userops):
    require_host_country_index(db)
    return isolated_reference(db, userops, "host_country", ROUTINES, recursive=(0x1049cc40,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
