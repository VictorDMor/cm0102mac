// FIX_MAN.CPP block 1b (tools/fix_man_audit.py): entry, end, results, digest of the original body, hook.
FIX_MAN_ROUTINE(0x1048a2a0, 0x1048a430, R3, "f409f6c6ab8c0535", [](Cpu& c) { c.set(3, fix_man::copy_day_fixtures(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10))); })
FIX_MAN_ROUTINE(0x1048aea0, 0x1048b174, R3, "d6ba8ffb527eb980", [](Cpu& c) { c.set(3, fix_man::find_fixture_near(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u32(c.sp() + 0x38))); })
FIX_MAN_ROUTINE(0x1048d460, 0x1048d644, R3, "1c381745d731f515", [](Cpu& c) { c.set(3, fix_man::date_has_competition(c, c.r(4), c.r(5)) ? 1u : 0u); })
FIX_MAN_ROUTINE(0x1048d650, 0x1048d8a4, R3, "198afeeec74bbe0e", [](Cpu& c) { c.set(3, fix_man::date_has_stadium_fixture(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7)) ? 1u : 0u); })
FIX_MAN_ROUTINE(0x1048b180, 0x1048b4dc, R3, "24b0529c44693520", [](Cpu& c) { c.set(3, fix_man::copy_range_fixtures(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f))); })
FIX_MAN_ROUTINE(0x1048b4e0, 0x1048be9c, R3, "0aec56aa7749b69f", [](Cpu& c) {
    const auto sp = c.sp();
    const fix_man::NeighbourFilters filters{c.u32(sp + 0x38), c.u32(sp + 0x3c), c.i16(sp + 0x4e), c.u32(sp + 0x50), c.u8(sp + 0x57), c.u8(sp + 0x5b), c.u8(sp + 0x5f), c.u8(sp + 0x63)};
    c.set(3, fix_man::club_neighbour_fixture(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), filters));
})
