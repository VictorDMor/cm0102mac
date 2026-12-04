// MATCH_OFFICIAL.CPP, the referee object (tools/match_official_audit.py): entry, end, results, digest of the original body, hook.
// MATCH_OFFICIAL_ROUTINE runs in production; MATCH_OFFICIAL_DRAFT only in the check tools. All ten routines of the unit are listed.
MATCH_OFFICIAL_ROUTINE(0x1021b010, 0x1021b020, NONE, "6391a0a684049c56", [](Cpu& c) { match_official::clear(c, c.r(3)); })
MATCH_OFFICIAL_ROUTINE(0x1021b020, 0x1021b29c, NONE, "5bf7a789bc21d6ab", [](Cpu& c) { match_official::construct(c, c.r(3), c.r(4), c.r(5)); })
MATCH_OFFICIAL_ROUTINE(0x1021b2a0, 0x1021b818, R3, "ef4506279fd7480f", [](Cpu& c) { c.set(3, std::uint32_t(match_official::random(c, std::int32_t(c.r(3))))); })
MATCH_OFFICIAL_ROUTINE(0x1021b820, 0x1021b85c, R3, "9c18376e691f1af1", [](Cpu& c) { c.set(3, match_official::destroy(c, c.r(3), std::int16_t(c.r(4)))); })
MATCH_OFFICIAL_ROUTINE(0x1021b860, 0x1021beb4, R3, "047d04ed6e88f6e9", [](Cpu& c) { c.set(3, match_official::foul_decision(c, c.r(3), c.r(4), std::int16_t(c.r(5)), c.r(6), c.r(7)) ? 1u : 0u); })
MATCH_OFFICIAL_ROUTINE(0x10222290, 0x10223100, R3, "b061ac83df8c2d6d", [](Cpu& c) { c.set(3, match_official::offside_call(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7))); })
MATCH_OFFICIAL_ROUTINE(0x1021c260, 0x10221e00, R3, "38cecbb8600ca08a", [](Cpu& c) { c.set(3, match_official::foul_judgement(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10))); })
MATCH_OFFICIAL_ROUTINE(0x1021bec0, 0x1021c254, NONE, "fc71f695e43ec643", [](Cpu& c) { match_official::single_actor_penalty(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9)); })
MATCH_OFFICIAL_ROUTINE(0x10221e00, 0x10222290, NONE, "5bb2036f60f948b6", [](Cpu& c) { match_official::contact_penalty(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(8), c.r(9), c.r(10), c.u8(c.sp() + 0x3b)); })
MATCH_OFFICIAL_ROUTINE(0x10223100, 0x10223894, NONE, "02fe150331f36e34", [](Cpu& c) { match_official::referee_response(c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(7), c.r(28)); })
