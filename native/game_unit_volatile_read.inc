// GAME.CPP entries whose callers read only some of r4-r10 after the call: the checker compares those registers (bit n of
// the mask is r(4+n): 0x60 is r9 and r10) and no others. One line each: {0xENTRY, 0xMASK},  // the proof
