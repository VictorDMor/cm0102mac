"""HOST_COUNTRY.CPP host calendar, nominations, announcements and persistence."""
from adapter_contract import inspect_index, require_index

RANGES = ((0x1049ba30, 0x1049e4f0),)
ROUTINES = (
    (0x1049ba30, 0x1049bc00, 116, "377c0e242628f410"),
    (0x1049bc00, 0x1049bc5c, 23, "b3265d7bf3883589"),
    (0x1049bc60, 0x1049cc40, 1016, "33340e809486335a"),
    (0x1049cc40, 0x1049d1b8, 350, "242020303cebc7b6"),
    (0x1049d1c0, 0x1049d328, 87, "3f0f841d7f3c3ce2"),
    (0x1049d330, 0x1049d428, 60, "5c9195ea4f2d2469"),
    (0x1049d430, 0x1049d7b4, 221, "85c2b618396c6fb8"),
    (0x1049d7c0, 0x1049d7f4, 13, "c7e1d46f5246fade"),
    (0x1049d800, 0x1049db40, 208, "de5a805bb7d53b8c"),
    (0x1049db40, 0x1049dba0, 24, "86623ca5a3d92f39"),
    (0x1049dba0, 0x1049df6c, 242, "484ad8ba2a6f93e0"),
    (0x1049df70, 0x1049e1f0, 160, "6f5e77f2e152fad8"),
    (0x1049e1f0, 0x1049e3d0, 120, "8af8827a67c12ae0"),
    (0x1049e3d0, 0x1049e4bc, 59, "b23786830ad09190"),
    (0x1049e4c0, 0x1049e4e8, 10, "0c6d4a2b9d65b869"),
)
FRAGMENTS = {
    (0x1049bc60, 0x1049b): (232, "f64253372e52eb96"),
    (0x1049bc60, 0x1049c): (784, "b94c0929bb2c75f1"),
    (0x1049cc40, 0x1049c): (240, "60e3d0cd7ce3285b"),
    (0x1049cc40, 0x1049d): (110, "00cef2275f0c272e"),
    (0x1049df70, 0x1049d): (36, "0248247cefed960c"),
    (0x1049df70, 0x1049e): (124, "ea4f094705aa452d"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_host_country_index(db):
    require_index(db, "host_country", RANGES[0], ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_host_country_index, ROUTINES)
