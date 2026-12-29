"""GUI_UTILS.CPP text panels and screen control builders."""
from adapter_contract import inspect_index, require_index

# The first two entries wrap linked text in the same panel. Neither
# participates in the preceding history chain or owns a text record.
MODULE = (0x1074a350, 0x1074b6e0)
ROUTINES = (
    (0x1074a350, 0x1074a4fc, 107, "d5c37c5c9815c9e8"),
    (0x1074a500, 0x1074a64c, 83, "32945316092dd2c5"),
    (0x1074a650, 0x1074aa84, 268, "1712f5d287c863f3"),
    (0x1074aa90, 0x1074b094, 384, "79b30a36e3a5d258"),
    (0x1074b0a0, 0x1074b268, 114, "3a5b85a40a5499e4"),
    (0x1074b270, 0x1074b6dc, 283, "e231df8962e25898"),
)
FRAGMENTS = {
    (0x1074aa90, 0x1074a): (347, "a2f6d92d405a9d2b"),
    (0x1074aa90, 0x1074b): (37, "1004da6b9a20a59f"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_gui_utils_index(db):
    require_index(db, "GUI_UTILS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_gui_utils_index, ROUTINES)
