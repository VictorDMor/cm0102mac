"""AWARD_SCREENS.CPP award histories, nominated players and navigation."""
from adapter_contract import inspect_index, require_index

# Between initialization and AWOL. The source pool, paired screen
# callbacks and their private calls identify the builders and handlers.
# Include the adjacent shared return and deleting destructors without
# assuming exclusive ownership by either screen.
MODULE = (0x10000070, 0x100031b0)
ROUTINES = (
    (0x10000070, 0x10000178, 66, "187b6e25df138d5f"),
    (0x10000180, 0x100006f4, 348, "3d6c5d95de650f68"),
    (0x10000700, 0x10000704, 1, "ba49d72e2eca888b"),
    (0x10000710, 0x100011c4, 685, "f8bdf9a0957491a0"),
    (0x100011d0, 0x100014fc, 203, "38be4db1937f102f"),
    (0x10001500, 0x10002068, 729, "9ff6b274ad4ecbc1"),
    (0x10002070, 0x100020ac, 15, "180004115aed35e9"),
    (0x100020b0, 0x10002388, 182, "fa663aeb215fbe61"),
    (0x10002390, 0x10002398, 2, "e246b1261765c6f4"),
    (0x100023a0, 0x100023a8, 2, "9c706f0958dd9a3a"),
    (0x100023b0, 0x100024c8, 70, "a630283a8d0a1b5b"),
    (0x100024d0, 0x1000256c, 39, "ad1fc352671eca22"),
    (0x10002570, 0x100025ac, 15, "9ff0f103b9e4e45a"),
    (0x100025b0, 0x100026cc, 71, "c76133ce33d3ffea"),
    (0x100026d0, 0x10002c68, 357, "278d68cf8f7c0061"),
    (0x10002c70, 0x10002e08, 102, "63c1c37c326b1f30"),
    (0x10002e10, 0x100031b0, 232, "8abf090859564762"),
)
FRAGMENTS = {
    (0x10000710, 0x10000): (572, "36f301c3bbb89618"),
    (0x10000710, 0x10001): (113, "fe38ba4c7a0e07de"),
    (0x10001500, 0x10001): (703, "a00493b1cd6e763b"),
    (0x10001500, 0x10002): (26, "38f0245da7412a16"),
    (0x10002e10, 0x10002): (124, "3633af7f09525c47"),
    (0x10002e10, 0x10003): (108, "710c843a56dc2eb0"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_award_screens_index(db):
    require_index(db, "AWARD_SCREENS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_award_screens_index, ROUTINES)
