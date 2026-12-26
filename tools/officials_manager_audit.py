"""Match officials, appointments and grade records (OFFICIALS_MANAGER.CPP)."""
from adapter_contract import inspect_index, require_index

# NEWS_SCREENS ends immediately before the constructor. The age query is
# the last routine using the officials source pool. Keep the seven adjacent
# player_setup.cfg routines outside both this family and PLAYER_REGEN.
MODULE = (0x102d0a50, 0x102d5b30)
ROUTINES = (
    (0x102d0a50, 0x102d0dbc, 218, "2b05a9a6d3f4ed57"),
    (0x102d0dc0, 0x102d0e54, 37, "ddc69f7453660725"),
    (0x102d0e60, 0x102d11c4, 217, "cb3e0bf7b711734e"),
    (0x102d11d0, 0x102d15d0, 256, "82d0c759d7043c2f"),
    (0x102d15d0, 0x102d15fc, 10, "d0ee5131e3b2d113"),
    (0x102d1600, 0x102d1e2c, 522, "30a9ab6c71d39f32"),
    (0x102d1e30, 0x102d23b0, 351, "299a975e3ed5ddd2"),
    (0x102d23b0, 0x102d2928, 350, "d160f042d816bc56"),
    (0x102d2930, 0x102d36b0, 863, "35b01b8715e3bb12"),
    (0x102d36b0, 0x102d36c0, 4, "d431610e9e31a374"),
    (0x102d36c0, 0x102d458c, 947, "beecf75d4e603b55"),
    (0x102d4590, 0x102d46b8, 74, "c1f2621eaa27d00d"),
    (0x102d46c0, 0x102d51a0, 695, "2aaabf899b88e3e2"),
    (0x102d51a0, 0x102d521c, 31, "1019f5ec0ae6426c"),
    (0x102d5220, 0x102d55ec, 243, "51d217e5d60090b2"),
    (0x102d55f0, 0x102d587c, 162, "7e48dd6d22b8bccf"),
    (0x102d5880, 0x102d58c0, 16, "0d82e27504600293"),
    (0x102d58c0, 0x102d58ec, 11, "a2528e8107b080e7"),
    (0x102d58f0, 0x102d5964, 29, "757db70476f77dcb"),
    (0x102d5970, 0x102d59e0, 28, "d17be2018bdf1851"),
    (0x102d59e0, 0x102d5a50, 28, "1003db454f7b6903"),
    (0x102d5a50, 0x102d5b24, 53, "38da66818f0b706b"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x102d0e60, 0x102d0): (104, "bcb6c08091936720"),
    (0x102d0e60, 0x102d1): (113, "9f2e0beead2f4c28"),
    (0x102d1e30, 0x102d1): (115, "53ac7116b3be1e16"),
    (0x102d1e30, 0x102d2): (236, "01db02ebcf252ac3"),
    (0x102d2930, 0x102d2): (436, "3935e0d4cff2725a"),
    (0x102d2930, 0x102d3): (427, "18cab529b6efdbfc"),
    (0x102d36c0, 0x102d3): (592, "82e3d50e629674ee"),
    (0x102d36c0, 0x102d4): (355, "ef3ebf3a48893dff"),
    (0x102d46c0, 0x102d4): (591, "a43d320110c1790e"),
    (0x102d46c0, 0x102d5): (104, "c83228d3ba317a91"),
}


def require_officials_manager_index(db):
    require_index(db, "officials manager", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_officials_manager_index, ROUTINES)
