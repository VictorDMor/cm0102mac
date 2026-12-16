"""TRAINING_MANAGER.CPP inventory and entry contracts.

The manager follows the editor's schedule writer. Its final comparison
callback has both a direct call and a transition vector. The next vector
constructs a single 0x98-byte schedule, the start of TRAINING_SCHEDULE.CPP.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x103cfe50, 0x103d5f10)
# Entry, exclusive end, reachable instruction count and original digest.
ROUTINES = (
    (0x103cfe50, 0x103cfffc, 106, "113af1ff0f4b8a3a"),
    (0x103d0000, 0x103d0090, 36, "a14f66717c318e23"),
    (0x103d0090, 0x103d0560, 308, "3ea7d456f945c0d9"),
    (0x103d0560, 0x103d0944, 249, "0839aca4e5eab639"),
    (0x103d0950, 0x103d098c, 15, "0a18cd443da8452a"),
    (0x103d0990, 0x103d2108, 1502, "723d6edf814fb0fb"),
    (0x103d2110, 0x103d2688, 350, "9655d7e7d140935a"),
    (0x103d2690, 0x103d2794, 65, "e4f17611144e9151"),
    (0x103d27a0, 0x103d285c, 47, "8e2b6015834a92f3"),
    (0x103d2860, 0x103d2b24, 175, "f07a1e6753be5721"),
    (0x103d2b30, 0x103d30c4, 353, "3bbb6334e306f646"),
    (0x103d30d0, 0x103d3cdc, 771, "7ad31e7f48eb849b"),
    (0x103d3ce0, 0x103d3ea8, 113, "03d209ef35ef2253"),
    (0x103d3eb0, 0x103d3f64, 45, "2a21be0b2a7ee44b"),
    (0x103d3f70, 0x103d4108, 102, "d8188dbc39602ea3"),
    (0x103d4110, 0x103d42a4, 101, "84cc68d717f1e705"),
    (0x103d42b0, 0x103d4390, 56, "62b76ea486b7694f"),
    (0x103d4390, 0x103d465c, 179, "57a07fe25d473b22"),
    (0x103d4660, 0x103d47a0, 80, "8026340aaa23c315"),
    (0x103d47a0, 0x103d4818, 30, "2a64f007438fc6f7"),
    (0x103d4820, 0x103d4e40, 392, "cc8417eac1e77d03"),
    (0x103d4e40, 0x103d4fe8, 106, "c88847a7b3ae8f27"),
    (0x103d4ff0, 0x103d51cc, 118, "bfcc4ba908f40135"),
    (0x103d51d0, 0x103d5598, 242, "9a775961e80a5b07"),
    (0x103d55a0, 0x103d5888, 186, "721e3a369b756feb"),
    (0x103d5890, 0x103d5a1c, 99, "14fa30f3e7ad6c21"),
    (0x103d5a20, 0x103d5c54, 139, "18e3f2b5ef633e79"),
    (0x103d5c60, 0x103d5d08, 41, "042c5d20c7c5b2b3"),
    (0x103d5d10, 0x103d5d50, 16, "824eea37e758797b"),
    (0x103d5d50, 0x103d5e78, 74, "2c9bd61d802142ee"),
    (0x103d5e80, 0x103d5ef8, 29, "64605031720ac462"),
    (0x103d5f00, 0x103d5f10, 4, "75e8a2421b6a6343"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)


# Independent page generation must detect a changed fragment even on a
# middle page that contains no entry. The full-body pins remain authoritative.
FRAGMENTS = {
    (0x103d0990, 0x103d0): (412, "5c8c164c0ca6b1eb"),
    (0x103d0990, 0x103d1): (1024, "52d3485e9dc3fca3"),
    (0x103d0990, 0x103d2): (66, "b9e7d33e7e611275"),
    (0x103d2b30, 0x103d2): (304, "01a3400bc8fdad45"),
    (0x103d2b30, 0x103d3): (49, "070d1fcf897ad262"),
    (0x103d3f70, 0x103d3): (36, "2b8b105af169738c"),
    (0x103d3f70, 0x103d4): (66, "a1d6142c9845a080"),
    (0x103d4ff0, 0x103d4): (4, "88f2580d7aa513ed"),
    (0x103d4ff0, 0x103d5): (114, "98e7cc46922bff65"),
}


def require_training_manager_index(db):
    require_index(db, "TRAINING_MANAGER.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_training_manager_index, ROUTINES)
