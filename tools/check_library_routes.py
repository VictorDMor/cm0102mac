"""Exercise both kinds of guarded library call in the current build."""
from pathlib import Path
import re
import subprocess
import sys

from compile_recomp import GUARDED_LIBRARIES, direct_owner_entries


TARGET = r"try_library_owner<0x([0-9a-f]+), (\w+)_entries, try_modern_(\w+)>"
TABLE = re.compile(r"case 0x([0-9a-f]+): return " + TARGET)
CALL = re.compile(r"i_([0-9a-f]+): // bl 0x([0-9a-f]+)\n(?:(?!i_)[^\n]*\n){0,12}?(?:if \()?" + TARGET)


def routes(generated):
    owners = (generated / "direct_owners.cpp").read_text()
    expected = {entry: family for entry, family in direct_owner_entries().items() if family in GUARDED_LIBRARIES}
    entries = {}
    for key, entry, slots, owner in TABLE.findall(owners):
        address = int(key, 16)
        if key != entry or slots != owner or address in entries:
            raise ValueError(f"Invalid library table entry at {key}")
        entries[address] = owner
        yield owner, address, 0
    if entries != expected or set(entries.values()) != GUARDED_LIBRARIES:
        raise ValueError("Guarded library table does not match the eligible entries")

    seen, families = set(), set()
    for page in sorted(generated.glob("page_*.cpp")):
        text = page.read_text()
        count = text.count("try_library_owner<")
        if not count:
            continue
        calls = CALL.findall(text)
        if count != len(calls):
            raise ValueError(f"Unrecognized library call in {page.name}")
        for site, target, entry, slots, owner in calls:
            pc, address = int(site, 16), int(entry, 16)
            if pc in seen or target != entry or slots != owner or owner != entries.get(address):
                raise ValueError(f"Incorrect library target at {site}")
            seen.add(pc)
            families.add(owner)
            yield owner, address, pc
    if families != GUARDED_LIBRARIES or not any(pc % 4096 == 4092 for pc in seen):
        raise ValueError("Incomplete library families or no cross-page return")


if __name__ == "__main__":
    generated, binary = sys.argv[1:]
    actual = list(routes(Path(generated)))
    cases = "".join(f"{family} {entry:x} {site:x}\n" for family, entry, site in actual)
    subprocess.run([binary], input=cases, text=True, check=True)

    # Lie about the destination using another eligible slot in the same
    # family. A malformed request or a coverage failure would be too late.
    family, entry, site = next(row for row in actual if row[0] == "allocator" and row[2])
    wrong = next(pc for name, pc, caller in actual if name == family and pc != entry and not caller)
    control = subprocess.run([binary], input=f"{family} {wrong:x} {site:x}\n", text=True, capture_output=True)
    if control.returncode != 1 or not control.stderr.startswith("Wrong library entry boundary at "):
        raise RuntimeError(f"Incorrect library destination control failed: {control}")
