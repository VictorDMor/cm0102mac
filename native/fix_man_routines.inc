// FIX_MAN.CPP (tools/fix_man_audit.py): entry, end, results, digest of the original body, hook.
// FIX_MAN_ROUTINE runs in production; FIX_MAN_DRAFT only in the check tools.
// Block 1a (fix_man_store.cpp): the store's core, the clubs' last fixture dates and two small queries.
FIX_MAN_ROUTINE(0x1048a430, 0x1048a574, R3, "3e91f555125c0a2a", [](Cpu& c) { c.set(3, fix_man::season_list(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7))); })
FIX_MAN_ROUTINE(0x1048d420, 0x1048d45c, R3, "0bf6d930ea07da33", [](Cpu& c) { c.set(3, fix_man::list_at_date(c, c.r(4), c.r(5), c.r(6))); })
FIX_MAN_ROUTINE(0x1048a140, 0x1048a294, R3, "843c05b05028ea32", [](Cpu& c) { c.set(3, fix_man::remove_fixture(c, c.r(3), c.r(4)) ? 1u : 0u); })
FIX_MAN_ROUTINE(0x10489600, 0x10489798, NONE, "d309ad9d7969717d", [](Cpu& c) { fix_man::add_fixture(c, c.r(3), c.r(4)); })
FIX_MAN_ROUTINE(0x1048ad10, 0x1048ae98, R3, "8fa4631034800a14", [](Cpu& c) { c.set(3, fix_man::find_fixture(c, c.r(3), c.r(4))); })
FIX_MAN_ROUTINE(0x1048e760, 0x1048e894, R3, "3954fe9bcd214d60", [](Cpu& c) { c.set(3, fix_man::day_kind(c, c.r(4), std::int16_t(c.r(5)))); })
FIX_MAN_ROUTINE(0x1048eab0, 0x1048eb7c, R3, "ae1c68b933d2d75d", [](Cpu& c) { c.set(3, fix_man::national_team_byte(c, c.r(3))); })
FIX_MAN_ROUTINE(0x1048e250, 0x1048e274, R3, "f2397859ebfacb3d", [](Cpu& c) { c.set(3, fix_man::club_last_fixture_class(c, c.r(4))); })
FIX_MAN_ROUTINE(0x1048e280, 0x1048e2a8, R3, "a811285e637a329a", [](Cpu& c) { c.set(3, fix_man::club_last_fixture_year(c, c.r(4))); })
FIX_MAN_ROUTINE(0x1048e590, 0x1048e760, NONE, "451d57649ccc61d5", [](Cpu& c) { fix_man::note_fixture_year(c, c.r(3)); })
