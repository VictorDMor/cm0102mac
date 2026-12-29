"""GUI control storage, drawing and state changes."""
from adapter_contract import inspect_index, require_index

MODULE = (0x10725a00, 0x10726be0)
ROUTINES = (
    (0x10725a00, 0x10725db8, 238, "99f373d02323bcb8"),
    (0x10725dc0, 0x10725ec0, 64, "2d0496187f62e745"),
    (0x10725ec0, 0x1072670c, 530, "2e1c66ad3eb4428f"),
    (0x10726710, 0x107267d4, 49, "12eee5ef0033e1b0"),
    (0x107267e0, 0x107268b4, 53, "88b2d9f0fd4b0c69"),
    (0x107268c0, 0x10726a4c, 99, "bb8b44736645172b"),
    (0x10726a50, 0x10726adc, 35, "b7ff6bf60621216c"),
    (0x10726ae0, 0x10726be0, 64, "b0eec82a915b8e12"),
)
FRAGMENTS = {
    (0x10725ec0, 0x10725): (80, "37b6ee7d134eb687"),
    (0x10725ec0, 0x10726): (450, "dc3b3a7998627b4a"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_guio_index(db):
    require_index(db, "GUIO.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_guio_index, ROUTINES)
