#!/usr/bin/env python3
"""Independent original pages for MATCH_EVENTS commentary and its catalog."""
from isolated_reference import isolated_reference, write_reference
from match_event_audit import COMMENTARY_BODIES, ROUTINES, require_event_inventory

# Include catalog cleanup without changing its MATCH_ENG hook.
REFERENCE_BODIES = ROUTINES[:1] + COMMENTARY_BODIES


def render(db, userops):
    require_event_inventory(db)
    return isolated_reference(db, userops, "commentary", REFERENCE_BODIES)


if __name__ == "__main__":
    write_reference(__doc__, render)
