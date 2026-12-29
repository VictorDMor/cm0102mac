"""Two shared file and string helpers with no proven source unit."""
from adapter_contract import inspect_index, require_index

# Separate boundaries. Neither neighboring source attribution follows
# from this helper being in the caller's dependency graph.
RANGES = ((0x10739de0, 0x10739ef0), (0x1074c5d0, 0x1074c610))
ROUTINES = (
    (0x10739de0, 0x10739ef0, 68, "7840876aee4e40e6"),
    (0x1074c5d0, 0x1074c608, 13, "34495afd2d946c03"),
)
FRAGMENTS = {}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_file_open_index(db):
    if FRAGMENTS:
        raise ValueError("Unexpected file_open page contracts")
    for lo, hi in RANGES:
        rows = tuple(r for r in ROUTINES if lo <= r[0] < hi)
        entries = tuple(e for e in ENTRIES if lo <= e < hi)
        require_index(db, "file_open", (lo, hi), rows, entries, {})
    if ENTRIES != tuple(lo for lo, _ in RANGES) or ENTRIES != tuple(r[0] for r in ROUTINES):
        raise ValueError("Invalid file_open inventory")


if __name__ == "__main__":
    inspect_index(__doc__, require_file_open_index, ROUTINES)
