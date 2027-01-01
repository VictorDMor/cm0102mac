"""MENUBAR.CPP. The global array initializer stays with engine initialization."""
from adapter_contract import inspect_index, require_index

MODULES = {"MENUBAR": (0x102a1070, 0x102aadb0)}
INITIALIZER = 0x102aac90
RANGES = ((0x102a1070, INITIALIZER), (0x102aace0, 0x102aadb0))
ROUTINES = (
    (0x102a1070, 0x102a50d8, 4122, "628c44f7cca5d8f8"),
    (0x102a50e0, 0x102a54a8, 242, "7056bb54421d5ad2"),
    (0x102a54b0, 0x102a8398, 3001, "e9dcd8364d5019d4"),
    (0x102a83a0, 0x102a91b4, 900, "3bea0e8fcb8cbeef"),
    (0x102a91c0, 0x102a9420, 152, "708e1398622c3313"),
    (0x102a9420, 0x102a97a8, 226, "fe5b4f2efe1d7a94"),
    (0x102a97b0, 0x102aa3c8, 773, "3c8d04e5150bf836"),
    (0x102aa3d0, 0x102aa42c, 23, "e74c853c28e999d0"),
    (0x102aa430, 0x102aa490, 24, "fda7811f3ccf358a"),
    (0x102aa490, 0x102aa848, 237, "55ca0ed7afa9bcfa"),
    (0x102aa850, 0x102aac0c, 239, "0d520a9bfb6eab7e"),
    (0x102aac10, 0x102aac88, 30, "fef8b115fb84bbcf"),
    (0x102aace0, 0x102aad10, 12, "7ed196ffb2166865"),
    (0x102aad10, 0x102aad4c, 15, "e0d10b93ccd5d7d8"),
    (0x102aad50, 0x102aada4, 21, "9bc363cabe014aec"),
)
FRAGMENTS = {
    (0x102a1070, 0x102a1): (996, "9108de22a67add75"),
    (0x102a1070, 0x102a2): (1024, "42bb25dcc1ac2383"),
    (0x102a1070, 0x102a3): (1024, "88b45f16e1a40e62"),
    (0x102a1070, 0x102a4): (1024, "9ee44948c47c7178"),
    (0x102a1070, 0x102a5): (54, "9d2edf2068580c65"),
    (0x102a54b0, 0x102a5): (724, "f67a8a30f5cd2030"),
    (0x102a54b0, 0x102a6): (1023, "4edb9b97d3e95628"),
    (0x102a54b0, 0x102a7): (1024, "dbcd7054d4b99e23"),
    (0x102a54b0, 0x102a8): (230, "0ba26eb5a169a389"),
    (0x102a83a0, 0x102a8): (791, "b910c00ef8799637"),
    (0x102a83a0, 0x102a9): (109, "d8da3f437eea9dda"),
    (0x102a97b0, 0x102a9): (531, "8af4254cdf2dc945"),
    (0x102a97b0, 0x102aa): (242, "4b64704af016eb4c"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_menubar_index(db):
    require_index(db, "menubar", RANGES[0], ROUTINES[:12], ENTRIES[:12], FRAGMENTS)
    require_index(db, "menubar", RANGES[1], ROUTINES[12:], ENTRIES[12:], {})


if __name__ == "__main__":
    inspect_index(__doc__, require_menubar_index, ROUTINES)
