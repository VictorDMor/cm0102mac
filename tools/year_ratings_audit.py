"""YEAR_RATINGS.CPP histories used by the two annual award filters."""
from adapter_contract import inspect_index, require_index

# The manager constructs, updates, resets and releases the same pair of
# histories. The destructor and day check do not use the file-name pool.
# Both selectors use these 24-byte rows. The national award callers
# pass the same history as the receiver. The six descriptors follow
# YEAR_AWARD's last descriptor and precede COMP's first descriptor.
MODULE = (0x1044e220, 0x1044fed0)
ROUTINES = (
    (0x1044e220, 0x1044e270, 20, "16e34bc54fbe0954"),
    (0x1044e270, 0x1044e2cc, 23, "5dd6d83a962134f8"),
    (0x1044e2d0, 0x1044e478, 106, "4653fca1fd32f2cf"),
    (0x1044e480, 0x1044e5a0, 72, "d35ae49c4d412bf1"),
    (0x1044e5a0, 0x1044e6bc, 71, "bfc816e67683aa9b"),
    (0x1044e6c0, 0x1044ec0c, 337, "d592283f2cfaac5a"),
    (0x1044ec10, 0x1044ec40, 12, "8eb6d8624f7bc36e"),
    (0x1044ec40, 0x1044ec8c, 19, "cf09486ef4c64679"),
    (0x1044ec90, 0x1044efac, 198, "858b00756314d10e"),
    (0x1044efb0, 0x1044f2b0, 190, "c74238107c745329"),
    (0x1044f2b0, 0x1044f4c8, 134, "e6e877d1f1700e72"),
    (0x1044f4d0, 0x1044f6e8, 134, "70d3ddaad51540cb"),
    (0x1044f6f0, 0x1044f970, 160, "5d16869d92bd89c8"),
    (0x1044f970, 0x1044fba0, 140, "c1db809cae1ba610"),
    (0x1044fba0, 0x1044fc80, 56, "66b8a68ba4030d7f"),
    (0x1044fc80, 0x1044fec4, 145, "e72fa7fdea16544f"),
)
FRAGMENTS = {
    (0x1044efb0, 0x1044e): (20, "8bf7f7ddab541c7d"),
    (0x1044efb0, 0x1044f): (170, "fb1723c4826fd473"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_year_ratings_index(db):
    require_index(db, "YEAR_RATINGS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_year_ratings_index, ROUTINES)
