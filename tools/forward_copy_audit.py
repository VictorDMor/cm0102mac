"""Forward byte copy shared by training, contracts and player management.

This is a single unlabelled runtime leaf between two aligned routines.
Overlapping destinations above the source feed later loads.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x10771110, 0x10771150)
ROUTINES = ((0x10771110, 0x10771144, 13, "5b5ca946b3c43385"),)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {}


def require_forward_copy_index(db):
    require_index(db, "forward byte copy", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_forward_copy_index, ROUTINES)
