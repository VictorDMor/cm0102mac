"""VIRTUAL_STAFF.CPP supplies temporary squad members to matches and club screens.

Its TOC group and source pool sit between TRANSFER_SCREENS and WEATHER.
All fifteen functions are direct call targets. The eight computed destinations
in player generation are internal cases of one function.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x1042fe10, 0x10432540)
ROUTINES = (
    (0x1042fe10, 0x10430030, 135, "981c9ec0f1e093ad"),
    (0x10430030, 0x10430088, 22, "19419d2fe67405c3"),
    (0x10430090, 0x10430324, 165, "4722bc64eee8765e"),
    (0x10430330, 0x10430548, 133, "8fb8932d1e3a41a8"),
    (0x10430550, 0x10430788, 140, "2e6d5704289d2235"),
    (0x10430790, 0x10430878, 58, "3999f09368a53b3a"),
    (0x10430880, 0x10430908, 33, "4ee7d6b58303bc3c"),
    (0x10430910, 0x10430bc0, 171, "d63fa6c646e5333f"),
    (0x10430bc0, 0x10431258, 420, "d29a8f5f6635e658"),
    (0x10431260, 0x10431370, 68, "4b8a09096fe6b3d3"),
    (0x10431370, 0x10431e28, 684, "a635de0842a3e967"),
    (0x10431e30, 0x10431ff4, 113, "15a9937c977bebbd"),
    (0x10432000, 0x1043244c, 275, "39c4085505ed64e3"),
    (0x10432450, 0x10432498, 18, "61b744b2b782142e"),
    (0x104324a0, 0x10432538, 38, "e3f52b434cc1385f"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x1042fe10, 0x1042f): (123, "d9c446119a7d7edd"),
    (0x1042fe10, 0x10430): (12, "367012fd637082c3"),
    (0x10430bc0, 0x10430): (271, "f864773c4d65aab8"),
    (0x10430bc0, 0x10431): (149, "7bb58e370200cf08"),
}


def require_virtual_staff_index(db):
    require_index(db, "virtual staff", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_virtual_staff_index, ROUTINES)
