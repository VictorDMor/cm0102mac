"""TEAM_AWARD.CPP formation, selection, history and news."""
from adapter_contract import inspect_index, require_index

# The constructor writes the same vtable as the destructor. Its other
# slots save the award, use the base hook and describe a published team.
MODULE = (0x1044a5d0, 0x1044c0b0)
ROUTINES = (
    (0x1044a5d0, 0x1044a6c4, 61, "d7239b17256468f5"),
    (0x1044a6d0, 0x1044a72c, 23, "f8e107241c648434"),
    (0x1044a730, 0x1044aa2c, 191, "e0f844c2b486f7da"),
    (0x1044aa30, 0x1044ac94, 153, "72a7343adabf36fd"),
    (0x1044aca0, 0x1044b0d4, 265, "c9528b44ad6029c4"),
    (0x1044b0e0, 0x1044b158, 30, "8ba8ed3557a5e248"),
    (0x1044b160, 0x1044b214, 45, "8604ed13068d254d"),
    (0x1044b220, 0x1044b3c4, 105, "a33de95cd11aaeaa"),
    (0x1044b3d0, 0x1044b41c, 19, "08fcf30b85b1a576"),
    (0x1044b420, 0x1044b4b0, 36, "de7f49401029a4ae"),
    (0x1044b4b0, 0x1044b650, 103, "5847ce0599aafc7a"),
    (0x1044b650, 0x1044b6e4, 37, "f18927f2e4ebf77d"),
    (0x1044b6f0, 0x1044b910, 136, "a9a8584f640097ba"),
    (0x1044b910, 0x1044bcd4, 241, "f8999f465234e0c2"),
    (0x1044bce0, 0x1044c0a4, 241, "1ff62ff84e904bb8"),
)
FRAGMENTS = {
    (0x1044aca0, 0x1044a): (213, "f3346582a66c5692"),
    (0x1044aca0, 0x1044b): (52, "d5fde5538fad9cb7"),
    (0x1044bce0, 0x1044b): (200, "61401c841cb5754e"),
    (0x1044bce0, 0x1044c): (41, "b3184c4eb1656ab7"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_team_award_index(db):
    require_index(db, "TEAM_AWARD.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_team_award_index, ROUTINES)
