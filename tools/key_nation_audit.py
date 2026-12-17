"""KEY_NATION.CPP owns the 34 competition calendars and country selection.

The INJURY pointer ends at 0x10190180. The final two transition vectors
in descending address order refer to the calendar row constructor and
the selection comparator. MANAGER_MANAGER starts at 0x10193630.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x10190180, 0x10193630)
ROUTINES = (
    (0x10190180, 0x10191c40, 1712, "1a0ce22160416332"),
    (0x10191c40, 0x10191cd0, 36, "aa1d187652f50cf5"),
    (0x10191cd0, 0x10191e18, 82, "ec940f84a1ef6391"),
    (0x10191e20, 0x10191edc, 46, "dbaa215bcfc84c9f"),
    (0x10191ee0, 0x10191f78, 38, "1f69d9fd77beada6"),
    (0x10191f80, 0x10191fc4, 15, "3bcfd9646b778794"),
    (0x10191fd0, 0x10192130, 86, "7f87cfa2b04447cb"),
    (0x10192130, 0x10192250, 71, "9ee48d141c7b1ce2"),
    (0x10192250, 0x101922d8, 34, "17d327d5ad958f35"),
    (0x101922e0, 0x10192350, 28, "628c49bee106b6bd"),
    (0x10192350, 0x101924ac, 87, "0ac8cf642a97fbc8"),
    (0x101924b0, 0x10192604, 85, "322956d909f3ef3f"),
    (0x10192610, 0x101926b0, 40, "784dbcb2fad23fb3"),
    (0x101926b0, 0x10192740, 34, "fbc55f0c170e3434"),
    (0x10192740, 0x10192858, 70, "d9e50c1e2870e5f8"),
    (0x10192860, 0x101929a8, 82, "f74e2275110013f4"),
    (0x101929b0, 0x10192d58, 233, "a59cf39cc977ce0f"),
    (0x10192d60, 0x10192f24, 113, "ca834406a0b3e178"),
    (0x10192f30, 0x10193008, 54, "4e71c5b7c6bc1879"),
    (0x10193010, 0x101932e8, 182, "44e02c626831f4cf"),
    (0x101932f0, 0x101933f0, 64, "538799eb886c161a"),
    (0x101933f0, 0x10193418, 10, "1e3e2bb1eb11e917"),
    (0x10193420, 0x101934ec, 51, "6aeeb52c3c2b1239"),
    (0x101934f0, 0x1019354c, 23, "85937bcd71355ebd"),
    (0x10193550, 0x101935ac, 23, "eb3a8ebaf0aa341e"),
    (0x101935b0, 0x101935e4, 13, "51503319b72485ea"),
    (0x101935f0, 0x1019362c, 15, "ba17060cd1d0861e"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x10190180, 0x10190): (928, "940eafa363c4e109"),
    (0x10190180, 0x10191): (784, "c47bf2d44baee6c9"),
    (0x10191fd0, 0x10191): (12, "f5ca925657714f8e"),
    (0x10191fd0, 0x10192): (74, "40b11069a0eea003"),
    (0x10192f30, 0x10192): (52, "b4db91a299a0c84c"),
    (0x10192f30, 0x10193): (2, "9e5f3fe97df818a7"),
}

# The startup group already owns this call. Keep its diagnostics, budget
# and original-body selector. The component oracle covers the entire unit.
INITIALIZER = 0x101935b0


class Production:
    MODULE = MODULE
    SHARED = {INITIALIZER: "engine_initialization"}
    ROUTINES = tuple(row for row in ROUTINES if row[0] != INITIALIZER)
    ENTRIES = tuple(row[0] for row in ROUTINES)
    FRAGMENTS = FRAGMENTS


def require_key_nation_index(db):
    require_index(db, "key nation", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_key_nation_index, ROUTINES)
