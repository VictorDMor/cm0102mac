"""RULING_BODY.CPP and the three shared defaults in its virtual table."""
from adapter_contract import inspect_index, require_index

# The three default methods are emitted together after Argentina's book,
# away from the main translation unit. Their table slots are audited too.
RANGES = ((0x105b3360, 0x105b3390), (0x105bb3e0, 0x105bd570))
ROUTINES = (
    (0x105b3360, 0x105b3368, 2, "af8935203a2e2e20"),
    (0x105b3370, 0x105b3378, 2, "624503ff68f24b97"),
    (0x105b3380, 0x105b3384, 1, "a5eb2d5f77e33b52"),
    (0x105bb3e0, 0x105bb4c0, 56, "7becb3591d59fbdb"),
    (0x105bb4c0, 0x105bb538, 30, "b7c251b6becf7ee3"),
    (0x105bb540, 0x105bb89c, 214, "6704a2cc2d282775"),
    (0x105bb8a0, 0x105bbb04, 152, "1e8d3de9e0e0fd7c"),
    (0x105bbb10, 0x105bbd40, 140, "343e084db66f4266"),
    (0x105bbd40, 0x105bbed8, 102, "4fbf924ce7ca1951"),
    (0x105bbee0, 0x105bc29c, 239, "b325b0a0b4f6bfc0"),
    (0x105bc2a0, 0x105bc2a4, 1, "b9d7031a095b9002"),
    (0x105bc2b0, 0x105bc4f0, 144, "3f8db66c7e271297"),
    (0x105bc4f0, 0x105bc5c0, 52, "e116828b366a30df"),
    (0x105bc5c0, 0x105bc5f4, 13, "4f574b7d9c4679b1"),
    (0x105bc600, 0x105bca08, 258, "4dc7ca38d9ad03ab"),
    (0x105bca10, 0x105bced4, 304, "a68666a36dd5da22"),
    (0x105bcee0, 0x105bcee8, 2, "ce68b7cd90de529c"),
    (0x105bcef0, 0x105bcf74, 33, "1f1eceb99743d084"),
    (0x105bcf80, 0x105bd008, 34, "be5d09e2d212bdfc"),
    (0x105bd010, 0x105bd318, 194, "5cb5d9d518d18b22"),
    (0x105bd320, 0x105bd480, 88, "c0add1168a71d2da"),
    (0x105bd480, 0x105bd4e8, 25, "0e2303e4cd2f4dcf"),
    (0x105bd4f0, 0x105bd564, 28, "a42580488af2f110"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x105bbee0, 0x105bb): (72, "9cd96b892fa8dc68"),
    (0x105bbee0, 0x105bc): (167, "584c407c66b402bd"),
    (0x105bcf80, 0x105bc): (32, "8969f89728ea4d38"),
    (0x105bcf80, 0x105bd): (2, "97d87419ce94243b"),
}


def require_ruling_body_index(db):
    require_index(db, "rulebook defaults", RANGES[0], ROUTINES[:3], ENTRIES[:3], {})
    require_index(db, "ruling body", RANGES[1], ROUTINES[3:], ENTRIES[3:], FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_ruling_body_index, ROUTINES)
