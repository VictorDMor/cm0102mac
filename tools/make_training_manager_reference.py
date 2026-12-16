#!/usr/bin/env python3
"""Independent original pages and branch destinations for TRAINING_MANAGER.CPP."""
from isolated_reference import isolated_reference, write_reference
from training_manager_audit import ROUTINES, require_training_manager_index


def render(db, userops):
    require_training_manager_index(db)
    return isolated_reference(db, userops, "training", ROUTINES, recursive={0x103d2110}, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
