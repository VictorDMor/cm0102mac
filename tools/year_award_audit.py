"""YEAR_AWARD.CPP annual results, podium, shortlist and news."""
from adapter_contract import inspect_index, require_index

# The constructor writes the same vtable as the destructor. Its other
# slots save the award, return immediately or describe a published result.
MODULE = (0x1044cad0, 0x1044e220)
ROUTINES = (
    (0x1044cad0, 0x1044cbd4, 65, "c5afe80ef26ae970"),
    (0x1044cbe0, 0x1044cc54, 29, "0c0c8fb3da0cd0fb"),
    (0x1044cc60, 0x1044ce60, 128, "88de00d3ab3de100"),
    (0x1044ce60, 0x1044cf8c, 75, "a4a46e2ee9171717"),
    (0x1044cf90, 0x1044d208, 158, "45c4301e526ee2d4"),
    (0x1044d210, 0x1044d244, 13, "344df874fb79c6c4"),
    (0x1044d250, 0x1044d684, 269, "0a417aba684e02b4"),
    (0x1044d690, 0x1044e208, 734, "dfbe4855666a8ee2"),
    (0x1044e210, 0x1044e214, 1, "964b47512b7b5daa"),
)
FRAGMENTS = {
    (0x1044cf90, 0x1044c): (28, "2e7be3d533438799"),
    (0x1044cf90, 0x1044d): (130, "b400335831ee55f6"),
    (0x1044d690, 0x1044d): (604, "04318eddf2df3d7a"),
    (0x1044d690, 0x1044e): (130, "42b83b1a6139e610"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_year_award_index(db):
    require_index(db, "YEAR_AWARD.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_year_award_index, ROUTINES)
