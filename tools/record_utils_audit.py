"""Original match, player and notice record utilities (RECORD_UTILS.CPP)."""
from adapter_contract import inspect_index, require_index

# The preceding date initializer writes two PRINTOUTS globals. The first
# SCOUT_MANAGER routine starts after the final duration formatter.
MODULE = 0x1030d4a0, 0x1030eb80
ROUTINES = (
    (0x1030d4a0, 0x1030d6e0, 144, "fcd4227d9e646581"),
    (0x1030d6e0, 0x1030d858, 94, "7bdf87b5c2e17e28"),
    (0x1030d860, 0x1030d960, 64, "2357ec96f592f21c"),
    (0x1030d960, 0x1030da60, 64, "f64dc0a3b81f27ac"),
    (0x1030da60, 0x1030db50, 60, "141aa047dfd0aefb"),
    (0x1030db50, 0x1030dcc4, 93, "2ef750eade516d01"),
    (0x1030dcd0, 0x1030dee0, 132, "af064e7b92eac9d3"),
    (0x1030dee0, 0x1030e104, 137, "d9a9d9e620244918"),
    (0x1030e110, 0x1030e29c, 99, "5e6d9c0b06bb4ae3"),
    (0x1030e2a0, 0x1030e44c, 107, "c30b68f1649579c8"),
    (0x1030e450, 0x1030e5c4, 93, "33450877c2840926"),
    (0x1030e5d0, 0x1030e788, 110, "54f037f25b73b7ea"),
    (0x1030e790, 0x1030e878, 58, "80a471f92cbbb5b8"),
    (0x1030e880, 0x1030eb74, 189, "cfe83d2b6050e047"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x1030dee0, 0x1030d): (72, "f41e116701f7cc12"),
    (0x1030dee0, 0x1030e): (65, "c28ceca0fa9bc5f0"),
}


def require_record_utils_index(db):
    require_index(db, "record utilities", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_record_utils_index, ROUTINES)
