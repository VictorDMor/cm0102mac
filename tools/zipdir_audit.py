"""ZIPDIR.CPP archive members, directory and transfer routines.

The seven references to its source pool lie between the last UTILS return
and FILE_LLIST's first routine. All fourteen starts have direct callers,
including directory enumeration and name matching inside this family.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x107475b0, 0x10748bb0)
# Entry, exclusive end, reachable instruction count and original digest.
ROUTINES = (
    (0x107475b0, 0x10747900, 210, "37802ceb6df925d3"),
    (0x10747900, 0x10747a80, 96, "817247be053372a8"),
    (0x10747a80, 0x10747cc0, 143, "b66b7de248b865af"),
    (0x10747cc0, 0x10747fdc, 199, "1c94aa5d7097faf3"),
    (0x10747fe0, 0x10748150, 92, "feff6a88a704a48d"),
    (0x10748150, 0x107481c8, 30, "fb6f409722d21cd8"),
    (0x107481d0, 0x107482f4, 73, "1ea7313a606cda8a"),
    (0x10748300, 0x1074845c, 87, "70683c63b0d25028"),
    (0x10748460, 0x107485e8, 98, "2a14c71f84609ffb"),
    (0x107485f0, 0x10748804, 131, "d2d56a076bacecef"),
    (0x10748810, 0x10748960, 84, "dea08851e463c777"),
    (0x10748960, 0x10748aa8, 81, "58587eb72f58f1f5"),
    (0x10748ab0, 0x10748b74, 49, "67c58cec02145726"),
    (0x10748b80, 0x10748bb0, 12, "abd90b1eeca3cd00"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x10747fe0, 0x10747): (8, "e29da41e84437ed9"),
    (0x10747fe0, 0x10748): (84, "eb960c33e2c63265"),
}


def require_zipdir_index(db):
    require_index(db, "ZIPDIR.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_zipdir_index, ROUTINES)
