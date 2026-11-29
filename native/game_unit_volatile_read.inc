// GAME.CPP entries whose callers read only some of r4-r10 after the call: the checker compares those registers (bit n of
// the mask is r(4+n): 0x60 is r9 and r10) and no others. One line each: {0xENTRY, 0xMASK},  // the proof
{0x1011b330, 0x78},  // its one caller 0x10119b30 reads r3 and r7-r10 after the call; r4-r6 are dead (register_contract.py --after)
{0x1011b920, 0x70},  // its one caller 0x10119850 reads nothing, but the next callee HOST_COUNTRY 0x1049d430 reads r8-r10 (call_arguments.py mask e3); r4-r7 are dead
