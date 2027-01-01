"""Construction and publication of World Cup, European and legacy international awards."""
from adapter_contract import inspect_index, require_index

# The manager calls the constructors directly. Their vtables identify
# the overrides and the registration method identifies the source pool.
MODULES = {
    "WORLD_CUP_AWARDS": (0x1044c7d0, 0x1044cad0),
    "EUROPEAN_AWARDS": (0x105e4dc0, 0x105e51f0),
    "old_international_awards": (0x106b2d30, 0x106b32f0),
}
RANGES = tuple(MODULES.values())
ROUTINES = (
    (0x1044c7d0, 0x1044c870, 40, "c989260266f858b7"),
    (0x1044c870, 0x1044c9d4, 89, "a35d11648d0f57c8"),
    (0x1044c9e0, 0x1044cacc, 59, "5f968a2a6f727b8a"),
    (0x105e4dc0, 0x105e4e60, 40, "a5ebcb81e0877089"),
    (0x105e4e60, 0x105e5074, 133, "9274119e726ad956"),
    (0x105e5080, 0x105e51e8, 90, "cc81bf6d88a5b32c"),
    (0x106b2d30, 0x106b2dd4, 41, "e3803dd2dad577fe"),
    (0x106b2de0, 0x106b3070, 164, "beaf1971d8815478"),
    (0x106b3070, 0x106b32ec, 159, "355ae0107cc614c0"),
)
FRAGMENTS = {
    (0x105e4e60, 0x105e4): (104, "196bd413e9eb9f6f"),
    (0x105e4e60, 0x105e5): (29, "fed06e2030239c1b"),
    (0x106b2de0, 0x106b2): (136, "4708b108e5c3882c"),
    (0x106b2de0, 0x106b3): (28, "839a90f94e2be754"),
}

ENTRIES = tuple(row[0] for row in ROUTINES)


def require_tournament_awards_index(db):
    for name, (lo, hi) in MODULES.items():
        rows = tuple(row for row in ROUTINES if lo <= row[0] < hi)
        entries = tuple(pc for pc in ENTRIES if lo <= pc < hi)
        fragments = {key: value for key, value in FRAGMENTS.items() if lo <= key[0] < hi}
        require_index(db, name, (lo, hi), rows, entries, fragments)
    if ENTRIES != tuple(row[0] for row in ROUTINES) or any(
            not any(lo <= entry < hi for lo, hi in RANGES) for entry in ENTRIES):
        raise ValueError("Incomplete tournament award inventory")
    if any(entry not in ENTRIES for entry, _ in FRAGMENTS):
        raise ValueError("Inconsistent tournament award page contracts")


if __name__ == "__main__":
    inspect_index(__doc__, require_tournament_awards_index, ROUTINES)
