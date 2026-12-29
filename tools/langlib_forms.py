"""Extract private pool references for the phrase dictionaries. No text or code bodies."""
import re

from tactics_audit import routine_records

# Ordered groups of markers. Some languages apply a second suffix pass.
GROUPS = (
    (0x1072a030, 0x1072a6a0, 9, 53), (0x1072a6dc, 0x1072b444, 32, 99),
    (0x1072b510, 0x1072be54, 11, 110), (0x1072be90, 0x1072cc70, 18, 165),
    (0x1072ce98, 0x1072f940, 84, 373), (0x1072f958, 0x10732ddc, 106, 450),
    (0x10732de0, 0x10733ba4, 36, 111), (0x10733c74, 0x10734478, 12, 72),
    (0x107344b4, 0x107349d4, 8, 48), (0x10734a9c, 0x10734f84, 7, 41),
    (0x10734fc0, 0x10737e34, 110, 348), (0x10737e38, 0x107386f0, 21, 65),
)


def dictionary(ops, lo, hi, rows, copies):
    def literal(site):
        match = re.fullmatch(r"addi r4,r30,(0x[0-9a-f]+)", ops[site - 4])
        if not match:
            raise ValueError(f"Expected phrase pool offset near {site:#x}")
        return f"{{{match[1]}, {site + 4:#x}}}"

    result = []
    total = 0
    while lo < hi:
        first = lo + 8
        last = first + 20 if ops[first + 8].startswith("beq ") else first
        if (ops[first] != "bl 0x1077dc90" or ops[last] != "bl 0x1077dc90"
                or not ops[last + 8].startswith("bne ")):
            raise ValueError(f"Expected phrase marker near {lo:#x}")
        stop = int(ops[last + 8].split()[1], 16)
        if not lo < stop <= hi:
            raise ValueError(f"Invalid phrase bounds at {lo:#x}")
        alias = literal(last) if first != last else "{}"
        choices = []
        table = "0"
        for pc in range(last + 12, stop, 4):
            if ops[pc] == "bl 0x1077dbf0":
                choices.append(literal(pc))
            elif match := re.fullmatch(r"lwz r3,(-0x[0-9a-f]+)\(r2\)", ops[pc]):
                table = match[1]
        total += len(choices)
        result.append(f"    {{{literal(first)}, {alias}, {table}, {len(choices)}, "
                      + "{" + ", ".join(choices) + "}},")
        lo = stop
    if (len(result), total) != (rows, copies):
        raise ValueError("Changed phrase dictionary")
    return result


def render(db):
    ops = {r["address"]: r["assembly"] for r in routine_records(db, GROUPS[0][0], GROUPS[-1][1])}
    lines = ['#include "compat/langlib/forms.hpp"', 'namespace cm::aot::langlib {']
    for i, group in enumerate(GROUPS):
        lines.extend([f"constexpr Form group{i}[] = {{", *dictionary(ops, *group), "};"])
    lines.append("const std::span<const Form> forms[] = {")
    lines.extend(f"    group{i}," for i in range(len(GROUPS)))
    return "\n".join([*lines, "};", "}", ""])
