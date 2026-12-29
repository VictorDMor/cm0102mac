"""TCPIP.CPP transport and two private endpoint option helpers."""
from adapter_contract import inspect_index, require_index

# Between SCRMAN and UTILS. The only caller of either out-of-line option
# helper is the endpoint factory. Do not include the intervening units.
RANGES = ((0x10744fc0, 0x10745e00), (0x1074ed70, 0x1074eec0))
ROUTINES = (
    (0x10744fc0, 0x107450b0, 60, "37ba2592e87b16c5"),
    (0x107450b0, 0x10745110, 24, "8b4511f0f41ea410"),
    (0x10745110, 0x107451a0, 35, "0d727ed0eb78a88d"),
    (0x107451a0, 0x107451e4, 17, "f04fea4466f7e1e5"),
    (0x107451f0, 0x10745220, 12, "d358eb7dd086a7a5"),
    (0x10745220, 0x10745360, 80, "ae7005341017a171"),
    (0x10745360, 0x107454f8, 102, "e98595c5a92af244"),
    (0x10745500, 0x10745608, 66, "7c5cf4e2de7c9747"),
    (0x10745610, 0x10745704, 60, "b6659cf80f4f03aa"),
    (0x10745710, 0x10745808, 62, "dc5a76c36eb6acb2"),
    (0x10745810, 0x10745928, 70, "397fd204bacd2752"),
    (0x10745930, 0x10745954, 9, "c613a1d3dab58c06"),
    (0x10745960, 0x10745a28, 50, "63198e71209945c8"),
    (0x10745a30, 0x10745ae8, 46, "19cd4fa10627abbc"),
    (0x10745af0, 0x10745af8, 2, "946cebdd86e59647"),
    (0x10745b00, 0x10745b94, 37, "2b54126e21b78f67"),
    (0x10745ba0, 0x10745cf8, 86, "f9b669c0dadf1ff6"),
    (0x10745d00, 0x10745d48, 18, "10dff76904ec87e3"),
    (0x10745d50, 0x10745d78, 10, "987bde03969f0828"),
    (0x10745d80, 0x10745dac, 11, "f5c12dd71fc16479"),
    (0x10745db0, 0x10745df4, 16, "6d67396af6b3d225"),
    (0x1074ed70, 0x1074edec, 31, "73fc1eb5496a5506"),
    (0x1074edf0, 0x1074eebc, 51, "91df2bb2c12109b3"),
)
FRAGMENTS = {
    (0x10744fc0, 0x10744): (16, "93d8c9415caca7da"),
    (0x10744fc0, 0x10745): (44, "3a7ea71fa3143761"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_tcpip_index(db):
    for lo, hi in RANGES:
        rows = tuple(r for r in ROUTINES if lo <= r[0] < hi)
        entries = tuple(e for e in ENTRIES if lo <= e < hi)
        fragments = {k: v for k, v in FRAGMENTS.items() if lo <= k[0] < hi}
        require_index(db, "tcpip", (lo, hi), rows, entries, fragments)
    if (tuple(sorted(ENTRIES)) != ENTRIES or tuple(row[0] for row in ROUTINES) != ENTRIES or
            any(not any(lo <= e < hi for lo, hi in RANGES) for e in ENTRIES)):
        raise ValueError("Invalid tcpip inventory")
    if any(entry not in ENTRIES for entry, _ in FRAGMENTS):
        raise ValueError("Invalid tcpip page contracts")


if __name__ == "__main__":
    inspect_index(__doc__, require_tcpip_index, ROUTINES)
