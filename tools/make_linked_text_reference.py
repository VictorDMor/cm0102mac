#!/usr/bin/env python3
"""Isolate linked text and its call contracts."""
from isolated_reference import isolated_reference, write_reference
from linked_text_audit import ROUTINES, require_linked_text_index


def render(db, userops):
    require_linked_text_index(db)
    return isolated_reference(db, userops, "linked_text", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
