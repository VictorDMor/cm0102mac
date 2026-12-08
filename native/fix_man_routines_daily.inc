// FIX_MAN.CPP block 3c (tools/fix_man_audit.py): entry, end, results, digest of the original body, hook.
FIX_MAN_ROUTINE(0x10489280, 0x104895f4, NONE, "d216f677e58a82af", [](Cpu& c) { fix_man::daily_pass(c, c.r(3)); })
FIX_MAN_ROUTINE(0x1048a020, 0x1048a138, NONE, "e3b8ee98631e2e56", [](Cpu& c) { fix_man::readd_club_fixtures(c, c.r(3), c.r(4), c.r(5)); })
FIX_MAN_ROUTINE(0x1048ce90, 0x1048d420, R3, "f13b0fbc61338e9d", [](Cpu& c) { c.set(3, fix_man::resolve_clash(c, c.r(3), c.r(4), c.r(5)) ? 1u : 0u); })
FIX_MAN_ROUTINE(0x1048d8b0, 0x1048e248, NONE, "6c60c2dd07555cf8", [](Cpu& c) { fix_man::settle_after_add(c, c.r(3), c.r(4)); })
