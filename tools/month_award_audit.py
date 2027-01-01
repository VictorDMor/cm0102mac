"""MONTH_AWARD.CPP winner history, announcement and linked text."""
from adapter_contract import inspect_index, require_index

# The constructor writes the same vtable as the destructor. Its other
# local virtual entries serialize the month slots and render their news.
MODULE = (0x10442920, 0x10443850)
ROUTINES = (
    (0x10442920, 0x10442a74, 85, "dd1cc342445c34f8"),
    (0x10442a80, 0x10442adc, 23, "247e3222b2b4e106"),
    (0x10442ae0, 0x10442c38, 86, "3e79e7597264eb4d"),
    (0x10442c40, 0x10442d54, 69, "8319d43d71f7e101"),
    (0x10442d60, 0x10442e08, 42, "4d83ced54f094718"),
    (0x10442e10, 0x10442f68, 84, "596f90dbdab09e69"),
    (0x10442f70, 0x10442fd0, 24, "89328049ef06a91e"),
    (0x10442fd0, 0x10443290, 176, "fa820a9b65cd59cd"),
    (0x10443290, 0x10443850, 368, "117ca7de64639719"),
)
FRAGMENTS = {
    (0x10442fd0, 0x10442): (12, "8a4886e8e16b96e6"),
    (0x10442fd0, 0x10443): (164, "d8a95b666827f3cc"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_month_award_index(db):
    require_index(db, "MONTH_AWARD.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_month_award_index, ROUTINES)
