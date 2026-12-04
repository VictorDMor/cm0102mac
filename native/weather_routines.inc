// WEATHER.CPP, the match-day weather (tools/weather_audit.py): entry, end, results, digest of the original body, hook.
// WEATHER_ROUTINE runs in production; WEATHER_DRAFT only in the check tools. Five of the unit's sixteen routines are C++: the daily drift, the weather of a
// fixture with its zone value, the postponement decision and the pitch code. The constructor and destructor, the file parse, the texts and the news stay
// generated until their block.
WEATHER_ROUTINE(0x10433080, 0x10433404, NONE, "a1dd98e1cff750a5", [](Cpu& c) { weather::drift(c, c.r(3)); })
WEATHER_ROUTINE(0x10433410, 0x104339b0, NONE, "cb6a9754532cb1b2", [](Cpu& c) { weather::fixture_weather(c, c.r(3), c.r(4), c.r(5)); })
WEATHER_ROUTINE(0x104339b0, 0x10433b7c, R3, "6efbecf38e5c858e", [](Cpu& c) { c.set(3, std::uint32_t(weather::zone_temperature(c, std::int8_t(c.r(4)), c.r(5)))); })
WEATHER_ROUTINE(0x10433da0, 0x10434ad0, R3, "be03b03f88f4a872", [](Cpu& c) { c.set(3, weather::postponement(c, c.r(3), c.r(4))); })
WEATHER_ROUTINE(0x10434ad0, 0x10434ea4, R3, "82b9fd7064202c36", [](Cpu& c) { c.set(3, weather::pitch_code(c, c.r(3), c.r(4), c.r(5))); })
