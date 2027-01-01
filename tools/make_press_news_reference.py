#!/usr/bin/env python3
"""Isolate press_news routines and their call contracts."""
from isolated_reference import isolated_reference, write_reference
from press_news_audit import ROUTINES, require_press_news_index


def render(db, userops):
    require_press_news_index(db)
    return isolated_reference(db, userops, "press_news", ROUTINES, recursive=(0x100e94a0,), coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
