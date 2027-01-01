"""STAFF_RECORDS.CPP staff histories, manager records and honours."""
from adapter_contract import inspect_index, require_index

# The final callback sorts clubs by their managers' season results.
# A transition vector supplies it to the ranking pass at 0x10388b80.
MODULE = (0x10381110, 0x10389660)
ROUTINES = (
    (0x10381110, 0x10381580, 284, "efc7b14969a468e9"),
    (0x10381580, 0x10381624, 41, "af63f2698b361adc"),
    (0x10381630, 0x10381b68, 334, "d18583cd89c3374e"),
    (0x10381b70, 0x103822e0, 476, "97b2bae85671f0ec"),
    (0x103822e0, 0x10382884, 361, "c91cf77ce20deb87"),
    (0x10382890, 0x10382d68, 310, "d69bfb5092e921ab"),
    (0x10382d70, 0x10382e4c, 55, "699dc0ef3a7ab6b7"),
    (0x10382e50, 0x10383408, 366, "83bdb70ff172e5e6"),
    (0x10383410, 0x10383b64, 468, "c0766471a9872cb2"),
    (0x10383b70, 0x10384018, 298, "50de41802fe96024"),
    (0x10384020, 0x103844fc, 311, "0392d16665fc0f81"),
    (0x10384500, 0x103846dc, 119, "afe0537bf365c5a0"),
    (0x103846e0, 0x10384820, 80, "5a1219b5061744a8"),
    (0x10384820, 0x1038494c, 75, "2727224ab98d496e"),
    (0x10384950, 0x10384e50, 320, "8615a0c29921e166"),
    (0x10384e50, 0x103853c8, 350, "453d1d669f63e044"),
    (0x103853d0, 0x103854e8, 70, "3cfad2ece680373a"),
    (0x103854f0, 0x103859d8, 314, "20a2cb77cb2659ec"),
    (0x103859e0, 0x10385a98, 46, "442d63fa4bd7af32"),
    (0x10385aa0, 0x103861dc, 463, "21f298a5f7c64617"),
    (0x103861e0, 0x10386354, 93, "90ebf3795c01dadd"),
    (0x10386360, 0x103864ac, 83, "286635836d64efc1"),
    (0x103864b0, 0x103865ac, 63, "8404e233e739c6bd"),
    (0x103865b0, 0x103868c0, 196, "499ce192d7d8b3ca"),
    (0x103868c0, 0x103869a0, 55, "63096500acc91ea9"),
    (0x103869a0, 0x10386a34, 37, "285e72d4f5600c75"),
    (0x10386a40, 0x10386be0, 104, "fcd9cba92a4cb4d6"),
    (0x10386be0, 0x10386d80, 104, "d3ac4fbc3153490f"),
    (0x10386d80, 0x1038805c, 1207, "0f7d7c85da71c3f9"),
    (0x10388060, 0x103883c8, 218, "5f86783f54d192f4"),
    (0x103883d0, 0x10388854, 289, "aadfa4b73d3e185b"),
    (0x10388860, 0x1038891c, 47, "43bf61702a21dcb9"),
    (0x10388920, 0x103889dc, 47, "e8ca533a2293dd0d"),
    (0x103889e0, 0x10388b74, 100, "49c540d4d5ea9270"),
    (0x10388b80, 0x10388cc0, 79, "fd898cfbf468a70c"),
    (0x10388cc0, 0x10388d88, 50, "f8255d4ca6f252ee"),
    (0x10388d90, 0x10388df0, 24, "7dad83abbbac32b1"),
    (0x10388df0, 0x10388e7c, 35, "3637336f67a41fed"),
    (0x10388e80, 0x10389268, 249, "e9cff7a33a7e95e3"),
    (0x10389270, 0x10389574, 193, "dc503b218d99224f"),
    (0x10389580, 0x10389660, 56, "21d359ab6c21e3ed"),
)
FRAGMENTS = {
    (0x10381b70, 0x10381): (292, "cdeae40333c00181"),
    (0x10381b70, 0x10382): (184, "c696cc1b427e87ef"),
    (0x10382e50, 0x10382): (108, "7e15721a1770262c"),
    (0x10382e50, 0x10383): (258, "d2ea9118893d6644"),
    (0x10383b70, 0x10383): (292, "ca04b1d49328fff9"),
    (0x10383b70, 0x10384): (6, "4a7667fe02106215"),
    (0x10384e50, 0x10384): (108, "86b2a0bf94f06bbe"),
    (0x10384e50, 0x10385): (242, "115418cdaf4a6591"),
    (0x10385aa0, 0x10385): (344, "9ad0e094dabe02d4"),
    (0x10385aa0, 0x10386): (119, "9ecbb983e162f601"),
    (0x10386d80, 0x10386): (160, "746605d1103e226a"),
    (0x10386d80, 0x10387): (1024, "4c45deb8efd831dd"),
    (0x10386d80, 0x10388): (23, "1088a05ceff1687f"),
    (0x10388e80, 0x10388): (95, "f80168f6446de906"),
    (0x10388e80, 0x10389): (154, "9b9c47ebd6f4cb7a"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_staff_records_index(db):
    require_index(db, "STAFF_RECORDS.CPP", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_staff_records_index, ROUTINES)
