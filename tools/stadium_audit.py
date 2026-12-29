"""STADIUM.CPP ground selection, bookings, persistence and four sort callbacks."""
from adapter_contract import inspect_index, require_index

# SQUAD_MANAGER ends at the constructor and UEFA_SEEDING starts after
# the booking comparator. The gap belongs to the match_attendance adapter.
RANGES = ((0x104aef90, 0x104b0b90), (0x104b28c0, 0x104b3880))
ROUTINES = (
    (0x104aef90, 0x104af154, 112, "e96e1d6f495f797d"),
    (0x104af160, 0x104af1cc, 27, "585597c163e5d15c"),
    (0x104af1d0, 0x104af458, 162, "a285755c4348d4ac"),
    (0x104af460, 0x104afa30, 371, "715ebe2346c04cbd"),
    (0x104afa30, 0x104aff18, 312, "efedcb881570e6cf"),
    (0x104aff20, 0x104b05e8, 434, "69200866a5deb697"),
    (0x104b05f0, 0x104b0b88, 355, "c90b991b55f49e5c"),
    (0x104b28c0, 0x104b3000, 464, "9387fce055065313"),
    (0x104b3000, 0x104b3064, 25, "6fc80f64b483ffa5"),
    (0x104b3070, 0x104b310c, 39, "fa97f990a56825ca"),
    (0x104b3110, 0x104b331c, 131, "4972472894fc0a36"),
    (0x104b3320, 0x104b36cc, 234, "7072cf4a37296564"),
    (0x104b36d0, 0x104b3718, 18, "da5b7965a72b066c"),
    (0x104b3720, 0x104b3768, 18, "6687e8f88b865390"),
    (0x104b3770, 0x104b37a0, 12, "6c88d196efc367c0"),
    (0x104b37a0, 0x104b387c, 55, "4d972e42b4ef8905"),
)
FRAGMENTS = {
    (0x104aef90, 0x104ae): (28, "0e0264ca6a34749b"),
    (0x104aef90, 0x104af): (84, "56af104b96a89c54"),
    (0x104aff20, 0x104af): (56, "43b17ef6138b0cf0"),
    (0x104aff20, 0x104b0): (378, "563fb23ef991fe38"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_stadium_index(db):
    for lo, hi in RANGES:
        rows = tuple(r for r in ROUTINES if lo <= r[0] < hi)
        entries = tuple(e for e in ENTRIES if lo <= e < hi)
        fragments = {k: v for k, v in FRAGMENTS.items() if lo <= k[0] < hi}
        require_index(db, "stadium", (lo, hi), rows, entries, fragments)
    if (tuple(sorted(ENTRIES)) != ENTRIES or tuple(row[0] for row in ROUTINES) != ENTRIES or
            any(not any(lo <= e < hi for lo, hi in RANGES) for e in ENTRIES)):
        raise ValueError("Invalid stadium inventory")
    if any(entry not in ENTRIES for entry, _ in FRAGMENTS):
        raise ValueError("Invalid stadium page contracts")


if __name__ == "__main__":
    inspect_index(__doc__, require_stadium_index, ROUTINES)
