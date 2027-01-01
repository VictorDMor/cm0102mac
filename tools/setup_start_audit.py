"""Start screen, shared appearance and New Game setup. The source range belongs to setup_audit."""
from adapter_contract import inspect_index, require_index
import setup_audit

ENTRIES = (0x103342b0, 0x103344c0, 0x10334550, 0x10334940, 0x10335330, 0x10335500, 0x103366f0,
           0x10337360, 0x103373a0, 0x10337620, 0x10337850, 0x10337890, 0x103379f0, 0x10337c00,
           0x10337ca0, 0x10337e20, 0x10338300, 0x10338370, 0x10338750, 0x10338a90, 0x10338b40,
           0x10339690, 0x10339920, 0x10339b80, 0x1033a2d0, 0x1033a6e0, 0x1033a780, 0x1033b0a0,
           0x1033b2e0, 0x1033b370, 0x1033bb70, 0x1033bd50, 0x1033bdc0, 0x1033bfd0, 0x1033c2a0,
           0x1033c330, 0x1033c5b0, 0x1033c900, 0x1033c970, 0x1033cc20, 0x1033fc60, 0x1033fcf0,
           0x103408d0, 0x10340d40, 0x10340db0, 0x10340f90, 0x103410b0, 0x10341120, 0x10341340,
           0x103414d0, 0x10341730, 0x103417b0, 0x10341cb0, 0x10341f50, 0x10342c80, 0x10343200,
           0x10343630, 0x10346bc0, 0x1034ba30, 0x1034dea0, 0x1034e550, 0x1034e8a0, 0x10354eb0,
           0x10354fe0, 0x103551f0, 0x10355450, 0x103554f0, 0x103556e0, 0x103557e0, 0x10355820,
           0x103558e0, 0x103559a0, 0x10355c90, 0x10355cf0, 0x10355d30, 0x10355d60, 0x10355f70,
           0x10356180, 0x10356220)
ROUTINES = tuple(row for row in setup_audit.ROUTINES if row[0] in ENTRIES)
FRAGMENTS = {k: v for k, v in setup_audit.FRAGMENTS.items() if k[0] in ENTRIES}
RANGES = tuple((start, (end + 15) & ~15) for start, end, *_ in ROUTINES)


def require_setup_start_index(db):
    for lo, hi in RANGES:
        rows = tuple(r for r in ROUTINES if lo <= r[0] < hi)
        entries = tuple(e for e in ENTRIES if lo <= e < hi)
        fragments = {k: v for k, v in FRAGMENTS.items() if lo <= k[0] < hi}
        require_index(db, "setup_start", (lo, hi), rows, entries, fragments)
    if (tuple(sorted(ENTRIES)) != ENTRIES or tuple(row[0] for row in ROUTINES) != ENTRIES or
            any(not any(lo <= e < hi for lo, hi in RANGES) for e in ENTRIES)):
        raise ValueError("Invalid setup_start inventory")
    if any(entry not in ENTRIES for entry, _ in FRAGMENTS):
        raise ValueError("Invalid setup_start page contracts")


if __name__ == "__main__":
    inspect_index(__doc__, require_setup_start_index, ROUTINES)
