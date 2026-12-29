"""Network sessions, discovery, framing and the two shared buffers in NETWORK.CPP."""
from adapter_contract import inspect_index, require_index

MODULE = (0x10739f70, 0x1073af50)
ROUTINES = (
    (0x10739f70, 0x1073a0b4, 81, "13559172b32819d2"),
    (0x1073a0c0, 0x1073a120, 24, "6c5b060c54d75927"),
    (0x1073a120, 0x1073a214, 61, "f330e43e48040188"),
    (0x1073a220, 0x1073a298, 30, "d37984a42b3ee267"),
    (0x1073a2a0, 0x1073a47c, 118, "e30ada6ab242db25"),
    (0x1073a480, 0x1073a4c0, 16, "cc179a21847bf163"),
    (0x1073a4c0, 0x1073a7e4, 200, "663a42a0cccb7a9d"),
    (0x1073a7f0, 0x1073ae04, 387, "74c2e5e949212a25"),
    (0x1073ae10, 0x1073aed4, 49, "feea7fe0cc077e49"),
    (0x1073aee0, 0x1073af44, 25, "a1a04000e8a79121"),
)
FRAGMENTS = {
    (0x10739f70, 0x10739): (36, "0c66960f29bb6510"),
    (0x10739f70, 0x1073a): (45, "bd799737c3d6771d"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


class Production:
    # The existing utility owner retains its allocation and budget observers.
    RANGES = ((MODULE[0], 0x1073ae10),)
    SHARED = {0x1073ae10: "utility_object", 0x1073aee0: "utility_object"}
    ROUTINES = ROUTINES[:-2]
    ENTRIES = ENTRIES[:-2]
    FRAGMENTS = FRAGMENTS


def require_network_index(db):
    require_index(db, "NETWORK.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_network_index, ROUTINES)
