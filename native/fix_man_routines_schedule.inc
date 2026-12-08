// FIX_MAN.CPP block 3b (tools/fix_man_audit.py): entry, end, results, digest of the original body, hook.
FIX_MAN_ROUTINE(0x104888f0, 0x10488fec, R3, "d9bed6c59744155e", [](Cpu& c) { c.set(3, fix_man::schedule_fixture(c, c.r(3), c.r(4), (c.r(5) & 0xff) != 0) ? 1u : 0u); })
FIX_MAN_ROUTINE(0x10488ff0, 0x10489274, NONE, "653f61b4ace32ff2", [](Cpu& c) { fix_man::note_clash(c, c.r(3), c.r(4), c.r(5), c.r(6)); })
FIX_MAN_ROUTINE(0x104897a0, 0x104898f8, NONE, "9c43ef57397b6e6c", [](Cpu& c) { fix_man::note_national_absences(c, c.r(4)); })
FIX_MAN_ROUTINE(0x10489900, 0x1048a014, NONE, "5fa06fb9def09ba8", [](Cpu& c) { fix_man::replan_fixture(c, c.r(3), c.r(4)); })
