"""STADIUM (inferred): match attendance and its two helpers."""
from adapter_contract import inspect_index, require_index

# Only the bounds of this block are audited. The file name is inferred
# from the surrounding stadium routines.
# The preceding stadium search returns at 0x104b0b84. The next routine
# (0x104b28c0) shares the draw helper and remains a generated caller.
RANGES = ((0x104b0b90, 0x104b28c0),)
ROUTINES = (
    (0x104b0b90, 0x104b21ac, 1414, "e89cdb602708ab22"),
    (0x104b21b0, 0x104b2728, 350, "5ec913e252c6db62"),
    (0x104b2730, 0x104b28c0, 100, "0c6ece7034dc39aa"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x104b0b90, 0x104b0): (283, "0991b323b329020e"),
    (0x104b0b90, 0x104b1): (1024, "167ad5932de9252a"),
    (0x104b0b90, 0x104b2): (107, "13eb11cbffa889be"),
}


def require_match_attendance_index(db):
    require_index(db, "match attendance", RANGES[0], ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_match_attendance_index, ROUTINES)
