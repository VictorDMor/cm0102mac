"""Linked record-list operations above the audited utility-object lifetime routines.

These seven call targets share the node and list layouts. No source-name
reference in this range assigns them to a particular translation unit.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x10738d10, 0x107390e0)
ROUTINES = (
    (0x10738d10, 0x10738e00, 60, "964dd11a519d475a"),
    (0x10738e00, 0x10738e28, 10, "e3c7915b2ce2c5ae"),
    (0x10738e30, 0x10738e58, 10, "2eecece59520c863"),
    (0x10738e60, 0x10738f4c, 58, "e9b5890b19fce31a"),
    (0x10738f50, 0x10738fe4, 37, "e8c9fe6ca74fd16c"),
    (0x10738ff0, 0x1073900c, 7, "3e8e70e46e634694"),
    (0x10739010, 0x107390d4, 47, "40e8a720443853e2"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x10738ff0, 0x10738): (4, "24c2bc7a1ca3c671"),
    (0x10738ff0, 0x10739): (3, "5081d92f6fd5eaa8"),
}


def require_record_list_index(db):
    require_index(db, "record list", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_record_list_index, ROUTINES)
