"""Shared award constructor, reputation update and four virtual methods."""
from adapter_contract import inspect_index, require_index

# The base vtable is shared by the three concrete kinds. No embedded
# filename identifies this interval, so leave source attribution open.
RANGES = ((0x10435ba0, 0x10436080),)
ROUTINES = (
    (0x10435ba0, 0x10435c00, 24, "22da14607179295d"),
    (0x10435c00, 0x10435c44, 17, "9c2701765edf3844"),
    (0x10435c50, 0x10436048, 254, "4681f07f5bedd53f"),
    (0x10436050, 0x10436054, 1, "34cd5011850fbaba"),
    (0x10436060, 0x10436064, 1, "e8497eb57c060fe0"),
    (0x10436070, 0x10436074, 1, "b632cc5df89cdc0e"),
)
FRAGMENTS = {
    (0x10435c50, 0x10435): (236, "5c8109a544edece5"),
    (0x10435c50, 0x10436): (18, "aae1e0a155276d88"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_award_base_index(db):
    require_index(db, "award base", RANGES[0], ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_award_base_index, ROUTINES)
