"""FILE_LLIST.CPP stores variable-length chains of fixed-size history records."""
from adapter_contract import inspect_index, require_index

MODULE = (0x10748bb0, 0x1074a350)
ROUTINES = (
    (0x10748bb0, 0x10748c78, 50, "649091b1979aad93"),
    (0x10748c80, 0x10748cdc, 23, "8a14fcf131b7e013"),
    (0x10748ce0, 0x107495ac, 563, "655017e4df2cb5c0"),
    (0x107495b0, 0x10749fc0, 637, "5b6785bf95ba0edd"),
    (0x10749fc0, 0x10749fcc, 3, "5a2aa3bcf5bef4d1"),
    (0x10749fd0, 0x1074a348, 220, "535bc51336814a33"),
)
FRAGMENTS = {
    (0x10748ce0, 0x10748): (200, "4d65ff0abc22d820"),
    (0x10748ce0, 0x10749): (363, "f08eb3529e5329e7"),
    (0x10749fd0, 0x10749): (12, "634804a968b5d247"),
    (0x10749fd0, 0x1074a): (208, "8c8e029e53666c83"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_file_llist_index(db):
    require_index(db, "FILE_LLIST.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_file_llist_index, ROUTINES)
