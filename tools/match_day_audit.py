"""Day queue, presentation, advancement, results and reports in MATCH_DAY.CPP."""
from adapter_contract import inspect_index, require_index

MODULE = (0x101cb060, 0x101d16a0)
ROUTINES = (
    (0x101cb060, 0x101cb780, 454, "fb7fd7dd366d42b6"),
    (0x101cb780, 0x101cb8d0, 83, "31480a1f289a20d3"),
    (0x101cb8d0, 0x101cb9c4, 61, "644eeed018423fcf"),
    (0x101cb9d0, 0x101cc80c, 910, "0255ce87b26e7c42"),
    (0x101cc810, 0x101cca38, 138, "3c1bda915e787c27"),
    (0x101cca40, 0x101ccdac, 218, "acd096d798211c20"),
    (0x101ccdb0, 0x101cd250, 296, "4045713042b9afb1"),
    (0x101cd250, 0x101cd350, 62, "aa78719864a66e09"),
    (0x101cd350, 0x101cd5bc, 155, "b270c2be447550ab"),
    (0x101cd5c0, 0x101cd87c, 174, "13d4b4c14f681fc0"),
    (0x101cd880, 0x101cdd98, 326, "be6b40661190ac14"),
    (0x101cdda0, 0x101ce278, 307, "4a7228a469894f21"),
    (0x101ce280, 0x101ce348, 50, "ff1ec428c40f366e"),
    (0x101ce350, 0x101ce4cc, 95, "5aba7d8124902669"),
    (0x101ce4d0, 0x101cea04, 331, "8dee1ea7a8c2e3de"),
    (0x101cea10, 0x101ced84, 220, "f92701d455e946db"),
    (0x101ced90, 0x101cf8ac, 710, "fc3ed6e4a9985713"),
    (0x101cf8b0, 0x101cfe28, 350, "1ac970c3ef242255"),
    (0x101cfe30, 0x101d0ddc, 1002, "035820cd0f274306"),
    (0x101d0de0, 0x101d1414, 397, "5dc9e2f8e00dea89"),
    (0x101d1420, 0x101d1694, 157, "1a7919452aaff91c"),
)
FRAGMENTS = {
    (0x101cb9d0, 0x101cb): (396, "af605360ac30701b"),
    (0x101cb9d0, 0x101cc): (514, "d33c5df6428ca3dc"),
    (0x101ccdb0, 0x101cc): (148, "b39c5f7cf0d73106"),
    (0x101ccdb0, 0x101cd): (148, "8016ad269e10de96"),
    (0x101cdda0, 0x101cd): (151, "fcb4d74b58d8cb14"),
    (0x101cdda0, 0x101ce): (156, "ab02bdd09c6e5f44"),
    (0x101ced90, 0x101ce): (156, "157b6f25a1ebe5d7"),
    (0x101ced90, 0x101cf): (554, "e6ea47fbbcea774e"),
    (0x101cfe30, 0x101cf): (115, "16389fbd95d972b8"),
    (0x101cfe30, 0x101d0): (887, "d759bf8aab8b79ac"),
    (0x101d0de0, 0x101d0): (136, "f3c2ce968d27655d"),
    (0x101d0de0, 0x101d1): (261, "4f34db76ccf58ec2"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


class Production:
    # Retain the two established match-engine selectors and their observers.
    RANGES = ((MODULE[0], 0x101ccdb0), (0x101cd250, 0x101cd5c0), (0x101cd880, MODULE[1]))
    SHARED = {0x101ccdb0: "match_engine", 0x101cd5c0: "match_engine"}
    ROUTINES = tuple(row for row in ROUTINES if row[0] not in (0x101ccdb0, 0x101cd5c0))
    ENTRIES = tuple(row[0] for row in ROUTINES)
    FRAGMENTS = {k: v for k, v in FRAGMENTS.items() if k[0] != 0x101ccdb0}


def require_match_day_index(db):
    require_index(db, "MATCH_DAY.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_match_day_index, ROUTINES)
