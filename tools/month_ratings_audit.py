"""MONTH_RATINGS.CPP monthly history, player selection and sort callback."""
from adapter_contract import inspect_index, require_index

# The national award manager owns the history. The selector sorts its
# 12-byte rows via the sole transition vector within these boundaries.
MODULE = (0x10443850, 0x10444390)
ROUTINES = (
    (0x10443850, 0x104438a4, 21, "b8daaf23d011fbcf"),
    (0x104438b0, 0x1044390c, 23, "8155482644d31e53"),
    (0x10443910, 0x10443c1c, 195, "c415770c19889ec2"),
    (0x10443c20, 0x10443e20, 128, "6741943ff5a11fed"),
    (0x10443e20, 0x10443ef8, 54, "b2ee98a96bafc11e"),
    (0x10443f00, 0x10443f6c, 27, "5ac41baa480db48e"),
    (0x10443f70, 0x10444180, 131, "1ca40bfd1f249af3"),
    (0x10444180, 0x104442a4, 73, "619361af0b6936cf"),
    (0x104442b0, 0x10444390, 56, "ea7909bb6db0ad27"),
)
FRAGMENTS = {
    (0x10443f70, 0x10443): (35, "e61339af44f9bf3d"),
    (0x10443f70, 0x10444): (96, "5421e154cf3e5f6e"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_month_ratings_index(db):
    require_index(db, "MONTH_RATINGS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_month_ratings_index, ROUTINES)
