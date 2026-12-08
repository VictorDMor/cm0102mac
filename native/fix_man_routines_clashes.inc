// FIX_MAN.CPP block 3a (tools/fix_man_audit.py): entry, end, results, digest of the original body, hook.
FIX_MAN_ROUTINE(0x1048bea0, 0x1048c358, R3, "cb794770f97f20ed", [](Cpu& c) { c.set(3, fix_man::fixture_clashes(c, c.r(3), c.r(4), c.r(5), c.r(6))); })
FIX_MAN_ROUTINE(0x1048c360, 0x1048ce84, NONE, "8be0f8b89d1faa2d", [](Cpu& c) { fix_man::scan_clashes(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10)); })
