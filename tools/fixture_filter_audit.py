"""Three fixture predicates. Each owns just its own aligned body."""
from adapter_contract import inspect_index, require_index

ROUTINES = (
    (0x10494d20, 0x10494d58, 14, "095a1f74c23f3a23"),
    (0x104aba30, 0x104aba84, 21, "9d427831429d4bf5"),
    (0x104abf40, 0x104abfbc, 31, "e846afa928b3e4f4"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {}
RANGES = ((0x10494d20, 0x10494d60), (0x104aba30, 0x104aba90), (0x104abf40, 0x104abfc0))


def require_fixture_filter_index(db):
    if len(ROUTINES) != len(RANGES):
        raise ValueError("Invalid fixture filter interval count")
    if ENTRIES != tuple(row[0] for row in ROUTINES):
        raise ValueError("Incomplete fixture filter inventory")
    for bounds, row in zip(RANGES, ROUTINES, strict=True):
        require_index(db, "fixture filter", bounds, (row,), (row[0],), FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_fixture_filter_index, ROUTINES)
