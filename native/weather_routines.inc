// WEATHER.CPP, the match-day weather (tools/weather_audit.py): entry, end, results, digest of the original body, hook.
// WEATHER_ROUTINE runs in production; WEATHER_DRAFT only in the check tools. All sixteen routines of the unit are C++: the set-up (the constructor and destructor,
// the file load and its two parsers), the daily drift, the weather of a fixture with its zone value, the texts, the postponement decision, the pitch code and the
// two postponement news posters.
WEATHER_ROUTINE(0x10432540, 0x10432684, R3, "f9469cde024e3ef3", [](Cpu& c) { c.set(3, weather::construct(c, c.r(3))); })
WEATHER_ROUTINE(0x10432690, 0x1043270c, R3, "68e8617b098b7435", [](Cpu& c) { c.set(3, weather::destroy(c, c.r(3), c.r(4))); })
WEATHER_ROUTINE(0x10432710, 0x10432d8c, NONE, "d971290b84550ca4", [](Cpu& c) { weather::load(c, c.r(3)); })
WEATHER_ROUTINE(0x10432d90, 0x10432e98, R3, "13c30731b8077373", [](Cpu& c) { c.set(3, weather::parse_region(c, c.r(3), c.r(4), c.r(5))); })
WEATHER_ROUTINE(0x10432ea0, 0x10433080, R3, "417736e481555d0f", [](Cpu& c) { c.set(3, weather::parse_season(c, c.r(3), c.r(4), c.r(5))); })
WEATHER_ROUTINE(0x10433080, 0x10433404, NONE, "a1dd98e1cff750a5", [](Cpu& c) { weather::drift(c, c.r(3)); })
WEATHER_ROUTINE(0x10433410, 0x104339b0, NONE, "cb6a9754532cb1b2", [](Cpu& c) { weather::fixture_weather(c, c.r(3), c.r(4), c.r(5)); })
WEATHER_ROUTINE(0x104339b0, 0x10433b7c, R3, "6efbecf38e5c858e", [](Cpu& c) { c.set(3, std::uint32_t(weather::zone_temperature(c, std::int8_t(c.r(4)), c.r(5)))); })
WEATHER_ROUTINE(0x10433b80, 0x10433da0, NONE, "187fbb644b8b6af8", [](Cpu& c) { weather::weather_text(c, c.r(3), c.r(4), c.r(5)); })
WEATHER_ROUTINE(0x10433da0, 0x10434ad0, R3, "be03b03f88f4a872", [](Cpu& c) { c.set(3, weather::postponement(c, c.r(3), c.r(4))); })
WEATHER_ROUTINE(0x10434ad0, 0x10434ea4, R3, "82b9fd7064202c36", [](Cpu& c) { c.set(3, weather::pitch_code(c, c.r(3), c.r(4), c.r(5))); })
WEATHER_ROUTINE(0x10434eb0, 0x10434fc4, NONE, "30033841abed3f5f", [](Cpu& c) { weather::condition_text(c, c.r(3), c.r(4), std::int8_t(c.r(5))); })
WEATHER_ROUTINE(0x10434fd0, 0x104350f4, NONE, "b802581042b8dbbe", [](Cpu& c) { weather::post_postponement(c, c.r(3), c.r(4), c.r(5)); })
WEATHER_ROUTINE(0x10435100, 0x104353e4, NONE, "138685985700207d", [](Cpu& c) { weather::news_text_a(c, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6)); })
WEATHER_ROUTINE(0x104353f0, 0x10435514, NONE, "4813b79cd6b11377", [](Cpu& c) { weather::post_postponement_alt(c, c.r(3), c.r(4), c.r(5)); })
WEATHER_ROUTINE(0x10435520, 0x10435878, NONE, "844429499124bff0", [](Cpu& c) { weather::news_text_b(c, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6)); })
