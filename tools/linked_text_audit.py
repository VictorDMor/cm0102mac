"""Linked display text and destinations (comp_text.CPP)."""
from adapter_contract import inspect_index, require_index

# GUI_UTILS ends with a control builder. Both constructors, the destructor
# and clear share the text pointer and row list. Pascal strings follow clear.
MODULE = (0x1074b6e0, 0x1074c5d0)
ROUTINES = (
    (0x1074b6e0, 0x1074b724, 17, "078efce5e12203be"),
    (0x1074b730, 0x1074b7c0, 36, "fc9fd71ebff258ae"),
    (0x1074b7c0, 0x1074b830, 28, "f541660c192321d0"),
    (0x1074b830, 0x1074b95c, 75, "af1b021edd8440f2"),
    (0x1074b960, 0x1074bab0, 84, "313718e6721dc64e"),
    (0x1074bab0, 0x1074bcc4, 133, "d94f085296fc6924"),
    (0x1074bcd0, 0x1074c568, 548, "db1fb31342c9b4c3"),
    (0x1074c570, 0x1074c5d0, 24, "2d5022200659cd69"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x1074bcd0, 0x1074b): (202, "1c2d46b57cf312f2"),
    (0x1074bcd0, 0x1074c): (346, "9ddc74237b487e68"),
}


def require_linked_text_index(db):
    require_index(db, "linked text", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_linked_text_index, ROUTINES)
