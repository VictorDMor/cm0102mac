"""Area records, control lists and scrolling."""
from adapter_contract import inspect_index, require_index

MODULE = (0x10713d10, 0x107156a0)
ROUTINES = (
    (0x10713d10, 0x10713f68, 150, "aa79208eb30c19ce"),
    (0x10713f70, 0x10713ff8, 34, "5f55649cf8caa999"),
    (0x10714000, 0x10714108, 66, "4fc033e74db38c76"),
    (0x10714110, 0x10714434, 201, "a3d00934ee3d1b80"),
    (0x10714440, 0x107144bc, 31, "dd97c60c55c4996f"),
    (0x107144c0, 0x107145a4, 57, "a40779f0f3e23589"),
    (0x107145b0, 0x107145e8, 14, "b79b66984047133f"),
    (0x107145f0, 0x10714624, 13, "b47be91ca0b8f7b9"),
    (0x10714630, 0x10714a8c, 277, "6e95cc8226c7b252"),
    (0x10714a90, 0x10714c28, 102, "e61be775ce99bd71"),
    (0x10714c30, 0x10714ee4, 173, "9eb704f5495e1677"),
    (0x10714ef0, 0x10715108, 134, "10b0c27eeb867b36"),
    (0x10715110, 0x10715340, 140, "9c7bb31e3467a4e4"),
    (0x10715340, 0x10715648, 191, "cded372882c2d77c"),
    (0x10715650, 0x1071569c, 19, "97c733d7868185b8"),
)
FRAGMENTS = {
    (0x10714ef0, 0x10714): (68, "5f1985d2ccfda308"),
    (0x10714ef0, 0x10715): (66, "4b8a61e71e2c3bef"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_area_index(db):
    require_index(db, "AREA.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_area_index, ROUTINES)
