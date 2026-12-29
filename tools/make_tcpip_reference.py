#!/usr/bin/env python3
"""Isolate tcpip routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from tcpip_audit import ROUTINES, require_tcpip_index


def render(db, userops):
    require_tcpip_index(db)
    return isolated_reference(db, userops, "tcpip", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
