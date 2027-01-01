"""Construction and publication of the sixteen domestic award groups."""
from adapter_contract import inspect_index, require_index

# The manager calls the constructors directly. Their vtables identify
# the overrides and the registration method identifies the source pool.
MODULES = {
    "ARGENTINA_AWARDS": (0x10435880, 0x10435ba0),
    "BELGIUM_AWARDS": (0x10439fe0, 0x1043a840),
    "BRAZIL_AWARDS": (0x1043a840, 0x1043c980),
    "DENMARK_AWARDS": (0x1043c980, 0x1043d160),
    "ENGLAND_AWARDS": (0x1043d160, 0x1043e5b0),
    "FRANCE_AWARDS": (0x1043e5b0, 0x1043f350),
    "GERMANY_AWARDS": (0x1043f350, 0x1043fe40),
    "HOLLAND_AWARDS": (0x1043fe40, 0x10440620),
    "ITALY_AWARDS": (0x10440c70, 0x104422a0),
    "JAPAN_AWARDS": (0x104422a0, 0x10442920),
    "NORWAY_AWARDS": (0x10446d90, 0x10447af0),
    "PORTUGAL_AWARDS": (0x10447af0, 0x104483a0),
    "SCOTLAND_AWARDS": (0x104483a0, 0x10449710),
    "SPAIN_AWARDS": (0x10449710, 0x10449de0),
    "SWEDEN_AWARDS": (0x10449de0, 0x1044a5d0),
    "USA_AWARDS": (0x1044c0b0, 0x1044c7d0),
}
RANGES = tuple(MODULES.values())
ROUTINES = (
    (0x10435880, 0x10435938, 46, "a5d70820f4737f71"),
    (0x10435940, 0x10435aa4, 89, "cc7c9c988e0b5cf1"),
    (0x10435ab0, 0x10435b14, 25, "b27a37917283de4d"),
    (0x10435b20, 0x10435b40, 8, "c041773f3db2ecca"),
    (0x10435b40, 0x10435b88, 18, "ef7009bf61b2d78b"),
    (0x10435b90, 0x10435b94, 1, "ef963b06b68a061b"),
    (0x10439fe0, 0x1043a098, 46, "a1a31619924f0531"),
    (0x1043a0a0, 0x1043a518, 286, "43ed17b685a6d310"),
    (0x1043a520, 0x1043a7dc, 175, "eb568f2376498423"),
    (0x1043a7e0, 0x1043a834, 21, "2b47d4dd46a632d0"),
    (0x1043a840, 0x1043a8f8, 46, "c0b292dd0be09076"),
    (0x1043a900, 0x1043bda8, 1322, "89ceba727bdd2068"),
    (0x1043bdb0, 0x1043be14, 25, "17dc153cf4e0e0e7"),
    (0x1043be20, 0x1043c898, 670, "b94afce652f95f28"),
    (0x1043c8a0, 0x1043c978, 54, "1a9f3f9e69519753"),
    (0x1043c980, 0x1043ca38, 46, "4ff2011e4ed48475"),
    (0x1043ca40, 0x1043ce64, 265, "9fce47ab9ea3fd16"),
    (0x1043ce70, 0x1043d0fc, 163, "ef44e46ffb478dc2"),
    (0x1043d100, 0x1043d154, 21, "741fb53ba5f2a3e8"),
    (0x1043d160, 0x1043d2c0, 88, "05ba3a9ee65ee6fc"),
    (0x1043d2c0, 0x1043dec4, 769, "b567e79179a8c47b"),
    (0x1043ded0, 0x1043df34, 25, "6645cba91e230058"),
    (0x1043df40, 0x1043e2d0, 228, "026ddb5695392d51"),
    (0x1043e2d0, 0x1043e52c, 151, "42ba946e302fe1fa"),
    (0x1043e530, 0x1043e5ac, 31, "d63e7d44ed5c3383"),
    (0x1043e5b0, 0x1043e684, 53, "1b3336c9d892e8ee"),
    (0x1043e690, 0x1043ee6c, 503, "8e611f3e01ca0a92"),
    (0x1043ee70, 0x1043f2e8, 286, "4b0c1ade3cc6b867"),
    (0x1043f2f0, 0x1043f344, 21, "9bf8620e9537684d"),
    (0x1043f350, 0x1043f4b0, 88, "ab8b7d1a23a871dd"),
    (0x1043f4b0, 0x1043fa44, 357, "a80e3658ede64812"),
    (0x1043fa50, 0x1043fab4, 25, "b3f763b9330b9290"),
    (0x1043fac0, 0x1043fd94, 181, "bc3df8e3cab8594d"),
    (0x1043fda0, 0x1043fdf0, 20, "319b47a3005c6478"),
    (0x1043fdf0, 0x1043fe38, 18, "714d250c33c25e68"),
    (0x1043fe40, 0x1043fef8, 46, "5de7f4b3e082c266"),
    (0x1043ff00, 0x10440320, 264, "135f62fc5749bbc2"),
    (0x10440320, 0x104405d0, 172, "fe708592771bada9"),
    (0x104405d0, 0x10440618, 18, "22c424cab59c4d01"),
    (0x10440c70, 0x10440d28, 46, "b522f884c811a6f9"),
    (0x10440d30, 0x10441bbc, 931, "3bb435fd0c9d02fa"),
    (0x10441bc0, 0x10442200, 400, "5f86fffcd35f9326"),
    (0x10442200, 0x10442294, 37, "6da41fbf159ca422"),
    (0x104422a0, 0x10442358, 46, "e1c9a90881023357"),
    (0x10442360, 0x104426c8, 218, "a1868d9e318b4359"),
    (0x104426d0, 0x10442734, 25, "a23a80fa4f4f5a9b"),
    (0x10442740, 0x104428d0, 100, "39e027b9faa91d5a"),
    (0x104428d0, 0x10442918, 18, "cec6136385d2085d"),
    (0x10446d90, 0x10446ef0, 88, "bd667dd601427265"),
    (0x10446ef0, 0x104476fc, 515, "cb7e9fb9b9064abf"),
    (0x10447700, 0x10447764, 25, "b768c29d3ce0f377"),
    (0x10447770, 0x104479b4, 145, "28e69d2ae53344a7"),
    (0x104479c0, 0x10447a9c, 55, "915fa356180d376d"),
    (0x10447aa0, 0x10447ae8, 18, "943275a91d9f88c5"),
    (0x10447af0, 0x10447ba8, 46, "94dbb1bab949d9ca"),
    (0x10447bb0, 0x10448074, 305, "2829cf442d723364"),
    (0x10448080, 0x104480e4, 25, "bef796f1d8274a33"),
    (0x104480f0, 0x10448348, 150, "f6d4fc8be123c9ec"),
    (0x10448350, 0x10448398, 18, "711d138e9c6807c1"),
    (0x104483a0, 0x10448500, 88, "834db3be76863f44"),
    (0x10448500, 0x10448f1c, 647, "2b39d178f5761db3"),
    (0x10448f20, 0x10448f84, 25, "3f9677553c760440"),
    (0x10448f90, 0x10449274, 185, "f1b741e93ee3af32"),
    (0x10449280, 0x104496b0, 268, "76732c60f88698d8"),
    (0x104496b0, 0x10449710, 24, "5f9ade0b53ddd64f"),
    (0x10449710, 0x104497c8, 46, "38aa5aef6157187f"),
    (0x104497d0, 0x10449b40, 220, "98fdb3ed516663c1"),
    (0x10449b40, 0x10449ba4, 25, "648850bd31a83be0"),
    (0x10449bb0, 0x10449d90, 120, "e6eecc309ea33a13"),
    (0x10449d90, 0x10449dd8, 18, "4af6206f90e8b043"),
    (0x10449de0, 0x10449e98, 46, "6a93844ad7c3e9f0"),
    (0x10449ea0, 0x1044a2c0, 264, "0a0b2f34fee45f60"),
    (0x1044a2c0, 0x1044a324, 25, "c27919805222766c"),
    (0x1044a330, 0x1044a57c, 147, "156154172e378e94"),
    (0x1044a580, 0x1044a5c8, 18, "40bd89e1502a2e11"),
    (0x1044c0b0, 0x1044c210, 88, "261548208166c355"),
    (0x1044c210, 0x1044c534, 201, "963ebb41d7db567e"),
    (0x1044c540, 0x1044c5a4, 25, "4e237a178f4eddb8"),
    (0x1044c5b0, 0x1044c798, 122, "080780f6427fe74b"),
    (0x1044c7a0, 0x1044c7d0, 12, "70117625d3741209"),
)
FRAGMENTS = {
    (0x10439fe0, 0x10439): (8, "107c99dd87cb8eab"),
    (0x10439fe0, 0x1043a): (38, "1e406a3032d74757"),
    (0x1043a900, 0x1043a): (448, "3dd2f47ecb671f47"),
    (0x1043a900, 0x1043b): (874, "ce677962c6ab7692"),
    (0x1043be20, 0x1043b): (120, "9f2ad0b435274f22"),
    (0x1043be20, 0x1043c): (550, "e7c15e1b9e270162"),
    (0x1043ce70, 0x1043c): (100, "12b5da96b70adc9a"),
    (0x1043ce70, 0x1043d): (63, "c22f4ed2d7c43ae6"),
    (0x1043df40, 0x1043d): (48, "c6109d4d6a456a7d"),
    (0x1043df40, 0x1043e): (180, "2f6acc150c0628b7"),
    (0x1043ee70, 0x1043e): (100, "08090bfa6b08f881"),
    (0x1043ee70, 0x1043f): (186, "971d72ee263e6d61"),
    (0x1043ff00, 0x1043f): (64, "e0adec54961ae966"),
    (0x1043ff00, 0x10440): (200, "0ee00877533c00a3"),
    (0x10440d30, 0x10440): (180, "19b4f2436eeffc7c"),
    (0x10440d30, 0x10441): (751, "e09141b0e35d56b5"),
    (0x10441bc0, 0x10441): (272, "d257b9e2598e6d3e"),
    (0x10441bc0, 0x10442): (128, "170aff0ff7893e19"),
    (0x10446ef0, 0x10446): (68, "76236bb4ad87112e"),
    (0x10446ef0, 0x10447): (447, "e46dc229dc2d36ba"),
    (0x10447bb0, 0x10447): (276, "c77df9b862a20ab9"),
    (0x10447bb0, 0x10448): (29, "3c6f9548d51d0194"),
    (0x10448f90, 0x10448): (28, "dcaf14ceda16a624"),
    (0x10448f90, 0x10449): (157, "78dcf7ac5f069d3c"),
    (0x10449ea0, 0x10449): (88, "4fd979c907f3b1a3"),
    (0x10449ea0, 0x1044a): (176, "602d54edf32f56e6"),
}

ENTRIES = tuple(row[0] for row in ROUTINES)


def require_domestic_awards_index(db):
    for name, (lo, hi) in MODULES.items():
        rows = tuple(row for row in ROUTINES if lo <= row[0] < hi)
        entries = tuple(pc for pc in ENTRIES if lo <= pc < hi)
        fragments = {key: value for key, value in FRAGMENTS.items() if lo <= key[0] < hi}
        require_index(db, name, (lo, hi), rows, entries, fragments)
    if ENTRIES != tuple(row[0] for row in ROUTINES) or any(
            not any(lo <= entry < hi for lo, hi in RANGES) for entry in ENTRIES):
        raise ValueError("Incomplete domestic award inventory")
    if any(entry not in ENTRIES for entry, _ in FRAGMENTS):
        raise ValueError("Inconsistent domestic award page contracts")


if __name__ == "__main__":
    inspect_index(__doc__, require_domestic_awards_index, ROUTINES)
