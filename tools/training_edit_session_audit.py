"""TRAINING_EDIT_SESSION.CPP inventory and original entry contracts.

The screen opens an edit session after the last tactics screen routine.
Ten editable schedules and a spare share an array destructor. Its element
destructor is also used by the manager. The last entry saves the selected
schedule and records its file name. The manager constructor follows.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x103cf5f0, 0x103cfe50)
# Entry, exclusive end, reachable instruction count and original digest.
ROUTINES = (
    (0x103cf5f0, 0x103cf7ec, 126, "750c5e938113d141"),
    (0x103cf7f0, 0x103cf850, 24, "3dea0438bc709647"),
    (0x103cf850, 0x103cf88c, 15, "3eb80f801a3821c3"),
    (0x103cf890, 0x103cf9e4, 83, "39446884e0164f6b"),
    (0x103cf9f0, 0x103cfa9c, 43, "e5ac8d51ba72203c"),
    (0x103cfaa0, 0x103cfb98, 62, "38a1d0d9c9055990"),
    (0x103cfba0, 0x103cfbe4, 17, "fc9189dc3c426554"),
    (0x103cfbf0, 0x103cfc58, 26, "068c094d5caa5ab0"),
    (0x103cfc60, 0x103cfcf8, 38, "941bc0f44cf0dd1a"),
    (0x103cfd00, 0x103cfd50, 19, "fe114ad48b189b0a"),
    (0x103cfd50, 0x103cfde0, 36, "f473ba0000aca0ee"),
    (0x103cfde0, 0x103cfe50, 28, "c412eb2e4997ad7a"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {}


def require_training_edit_session_index(db):
    require_index(db, "TRAINING_EDIT_SESSION.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_training_edit_session_index, ROUTINES)
