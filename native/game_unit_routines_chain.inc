// GAME.CPP block `chain` (game_unit_chain.cpp): the chain step of a competition. No result (r3 is the heap free's); its caller 0x1013afc0 hands r4-r10 on.
GAME_UNIT_ROUTINE(0x1013b040, 0x1013cd08, NONE, "defcfdb2146f82d6", [](Cpu& c) { game_unit::run_chain_step(c, c.r(3)); })
