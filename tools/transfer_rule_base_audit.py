"""Transfer windows and common national transfer-rule methods."""
from adapter_contract import inspect_index, require_index

# Shared by 27 national constructors. The vtable, not a source file
# string, separates this class from the adjacent national overrides.
RANGES = ((0x105c4120, 0x105c5800),)
ROUTINES = (
    (0x105c4120, 0x105c41bc, 39, "a249f2bc3f4d73ee"),
    (0x105c41c0, 0x105c4224, 25, "61ba9bce2b3c9d6b"),
    (0x105c4230, 0x105c454c, 198, "7da59d4efb8efe49"),
    (0x105c4550, 0x105c47cc, 158, "82fc092bc4ec1a0a"),
    (0x105c47d0, 0x105c49a8, 118, "43f2e861193004d0"),
    (0x105c49b0, 0x105c4a6c, 47, "d2e6b699d20c84d2"),
    (0x105c4a70, 0x105c4d08, 166, "64325efe403bbb4c"),
    (0x105c4d10, 0x105c5024, 197, "994f133db9f068ae"),
    (0x105c5030, 0x105c54a8, 286, "9bc2586b7acf950e"),
    (0x105c54b0, 0x105c55dc, 75, "deb01c9a6c4c47e3"),
    (0x105c55e0, 0x105c57fc, 135, "ec73c81d82ad6078"),
)
FRAGMENTS = {
    (0x105c4d10, 0x105c4): (188, "e270688bed344218"),
    (0x105c4d10, 0x105c5): (9, "a80b631a0c867abd"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_transfer_rule_base_index(db):
    require_index(db, "transfer rule base", RANGES[0], ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_transfer_rule_base_index, ROUTINES)
