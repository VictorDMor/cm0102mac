"""YEAR_RATINGS.CPP histories used by the two annual award filters."""
from adapter_contract import inspect_index, require_index

# The manager constructs, updates, resets and releases the same pair of
# histories. The destructor and day check do not use the file-name pool.
MODULE = (0x1044e220, 0x1044ec90)
ROUTINES = (
    (0x1044e220, 0x1044e270, 20, "16e34bc54fbe0954"),
    (0x1044e270, 0x1044e2cc, 23, "5dd6d83a962134f8"),
    (0x1044e2d0, 0x1044e478, 106, "4653fca1fd32f2cf"),
    (0x1044e480, 0x1044e5a0, 72, "d35ae49c4d412bf1"),
    (0x1044e5a0, 0x1044e6bc, 71, "bfc816e67683aa9b"),
    (0x1044e6c0, 0x1044ec0c, 337, "d592283f2cfaac5a"),
    (0x1044ec10, 0x1044ec40, 12, "8eb6d8624f7bc36e"),
    (0x1044ec40, 0x1044ec8c, 19, "cf09486ef4c64679"),
)
FRAGMENTS = {}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_year_ratings_index(db):
    require_index(db, "YEAR_RATINGS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_year_ratings_index, ROUTINES)
