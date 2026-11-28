// GAME.CPP block `helpers` (game_unit_helpers.cpp): the callers of the leaves and the small passes over the human managers, the
// competitions, the clubs and the ranking rows. Only 0x1011b330 returns a value (r3); the others are void.
GAME_UNIT_ROUTINE(0x1013ae50, 0x1013afbc, NONE, "a40c964284c19810", [](Cpu& c) { game_unit::announce_human_competitions(c); })
GAME_UNIT_ROUTINE(0x1013afc0, 0x1013b03c, NONE, "813dac8adb38653a", [](Cpu& c) { game_unit::run_competition_chain(c, c.r(3)); })
GAME_UNIT_ROUTINE(0x1013edd0, 0x1013ef3c, NONE, "fdfc80976b42e5f3", [](Cpu& c) { game_unit::settle_squad_dislikes(c, c.r(3)); })
GAME_UNIT_ROUTINE(0x1011b680, 0x1011b70c, NONE, "7668a7664b62f9d5", [](Cpu& c) { game_unit::notify_competitions(c, c.r(3)); })
GAME_UNIT_ROUTINE(0x1011b710, 0x1011b920, NONE, "c09630f88e526e9b", [](Cpu& c) { game_unit::rescale_club_reputations(c); })
GAME_UNIT_ROUTINE(0x1011b330, 0x1011b678, R3, "b9b201186f38f0c0", [](Cpu& c) { c.set(3, game_unit::review_human_news(c, c.r(3))); })
GAME_UNIT_ROUTINE(0x10131520, 0x101317c0, NONE, "9416c3dad3a8f010", [](Cpu& c) { game_unit::update_ranking_history(c); })
GAME_UNIT_ROUTINE(0x101317c0, 0x10131dc8, NONE, "5a94bea2aed509b5", [](Cpu& c) { game_unit::show_splash(c); })
