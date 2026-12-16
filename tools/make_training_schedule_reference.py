#!/usr/bin/env python3
"""Independent original pages and branch destinations for TRAINING_SCHEDULE.CPP."""
from isolated_reference import isolated_reference, write_reference
from training_schedule_audit import ROUTINES, require_training_schedule_index


def render(db, userops):
    require_training_schedule_index(db)
    return isolated_reference(db, userops, "training_schedule", ROUTINES, coverage=True)


if __name__ == "__main__":
    write_reference(__doc__, render)
