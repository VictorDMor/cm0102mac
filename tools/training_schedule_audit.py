"""TRAINING_SCHEDULE.CPP inventory and original entry contracts.

The manager ends with a comparison callback. The next vector initializes
one schedule. Presets and load queries operate on that same record. The
last file probe serves the screen's callback. The next entry builds the
screen and its edit session.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x103d5f10, 0x103d6cc0)
# Entry, exclusive end, reachable instruction count and original digest.
ROUTINES = (
    (0x103d5f10, 0x103d5f6c, 23, "546bdd2726f12c84"),
    (0x103d5f70, 0x103d60a8, 78, "208f31cbaf792b15"),
    (0x103d60b0, 0x103d60c8, 6, "87485e20df44362d"),
    (0x103d60d0, 0x103d60e0, 4, "f20d93d68c23ea1b"),
    (0x103d60e0, 0x103d61fc, 71, "d1e8dd936c254b83"),
    (0x103d6200, 0x103d62ec, 58, "e874bfc3de312a37"),
    (0x103d62f0, 0x103d6320, 12, "c9bea403af73f44a"),
    (0x103d6320, 0x103d6350, 12, "bd15ec5eae26b424"),
    (0x103d6350, 0x103d64b0, 88, "6b170ae761cbf97c"),
    (0x103d64b0, 0x103d66a0, 124, "585e429ffc5dfffc"),
    (0x103d66a0, 0x103d6840, 104, "21aa36d11199029f"),
    (0x103d6840, 0x103d69cc, 99, "2b3a45c1cc7cede5"),
    (0x103d69d0, 0x103d6b40, 92, "9824d7853f8ff905"),
    (0x103d6b40, 0x103d6b80, 16, "20515b82de8f6fa4"),
    (0x103d6b80, 0x103d6cbc, 79, "b26194f8559570ee"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)

# The preset switch dispatches to bodies on two pages.
FRAGMENTS = {
    (0x103d5f70, 0x103d5): (36, "3d065f945301a316"),
    (0x103d5f70, 0x103d6): (42, "401561b29116c31d"),
}


def require_training_schedule_index(db):
    require_index(db, "TRAINING_SCHEDULE.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_training_schedule_index, ROUTINES)
