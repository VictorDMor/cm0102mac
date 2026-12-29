"""Language selection, phrase modifiers and catalogue comparator in LANGLIB.CPP."""
from adapter_contract import inspect_index, require_index

# The contiguous block in between already belongs to the localization
# catalogue, lookup and formatter. Keep their independent contracts.
MODULES = {"LANGLIB": (0x10726be0, 0x10738b20)}
RANGES = ((0x10726be0, 0x10726cc0), (0x10728ac0, 0x10738b20))
ROUTINES = (
    (0x10726be0, 0x10726c20, 16, "56059c7e1ce0aac2"),
    (0x10726c20, 0x10726cb8, 38, "12d4fff1a283c79a"),
    (0x10728ac0, 0x10738840, 16224, "f033c73862daca32"),
    (0x10738840, 0x10738868, 10, "86c7bbb126582964"),
    (0x10738870, 0x1073895c, 59, "c7aabf4c66d1d25b"),
    (0x10738960, 0x10738a28, 50, "aa203699cb22a412"),
    (0x10738a30, 0x10738b1c, 59, "df5bb2e7e0707c6c"),
)
FRAGMENTS = {
    (0x10728ac0, 0x10728): (336, "a7fd0498c8fb0db4"),
    (0x10728ac0, 0x10729): (1024, "44436f8fc524e33a"),
    (0x10728ac0, 0x1072a): (1024, "dd500f0ab516f883"),
    (0x10728ac0, 0x1072b): (1024, "108e0886bbeecf42"),
    (0x10728ac0, 0x1072c): (1024, "9187efddf45c48c4"),
    (0x10728ac0, 0x1072d): (1024, "71c647cd2582c915"),
    (0x10728ac0, 0x1072e): (1024, "e3dbf76772f46c2f"),
    (0x10728ac0, 0x1072f): (1024, "88c7029e7829483a"),
    (0x10728ac0, 0x10730): (1024, "6666ca288a4c02cd"),
    (0x10728ac0, 0x10731): (1024, "17b046723297a351"),
    (0x10728ac0, 0x10732): (1024, "298aa0245cd92c3b"),
    (0x10728ac0, 0x10733): (1024, "06978535da996137"),
    (0x10728ac0, 0x10734): (1024, "09ef3adf8811dfc3"),
    (0x10728ac0, 0x10735): (1024, "f8c1a60585f3aeac"),
    (0x10728ac0, 0x10736): (1024, "c98eb004edbe9ee7"),
    (0x10728ac0, 0x10737): (1024, "88ae02296b2d7c56"),
    (0x10728ac0, 0x10738): (528, "77d232c54129ddc8"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_langlib_index(db):
    require_index(db, "LANGLIB.CPP startup", RANGES[0], ROUTINES[:2], ENTRIES[:2], {})
    require_index(db, "LANGLIB.CPP modifiers", RANGES[1], ROUTINES[2:], ENTRIES[2:], FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_langlib_index, ROUTINES)
