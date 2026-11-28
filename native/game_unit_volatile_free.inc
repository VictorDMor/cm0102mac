// GAME.CPP entries exempt from the r4-r10 comparison at return (game_unit_checks.cpp compares them for every
// other entry). An entry goes here only with the listing's proof that no caller can read them: no direct
// caller reads them (tools/register_contract.py --after ENTRY), and no virtual, comparator or qsort path can
// hand them on. One line each: 0xENTRY,  // the proof
0x1013ae50,  // its one caller 0x101195e0 reads nothing after the call (register_contract.py --after); reached by direct calls only (the audit)
0x1013edd0,  // its one caller 0x1013ed88 reads nothing after the call (register_contract.py --after); direct calls only
0x1011b680,  // its four callers (0x1011918c, 0x10119278, 0x101196bc, 0x10119848) read nothing after the call; direct calls only
0x1011b710,  // its one caller 0x101197f4 reads nothing after the call; direct calls only
0x10131520,  // its two callers (0x10119290, 0x10119868) read nothing after the call; direct calls only
0x101317c0,  // its one caller 0x10119590 reads nothing after the call; direct calls only
