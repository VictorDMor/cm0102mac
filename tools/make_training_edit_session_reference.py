#!/usr/bin/env python3
"""Isolated original pages and call contracts for TRAINING_EDIT_SESSION.CPP."""
from isolated_reference import isolated_reference, write_reference
from training_edit_session_audit import ROUTINES, require_training_edit_session_index


def render(db, userops):
    require_training_edit_session_index(db)
    return isolated_reference(db, userops, "training_edit_session", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
