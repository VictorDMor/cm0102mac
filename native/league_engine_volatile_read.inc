// Italian series entries whose callers read only some of r4-r10 after the call: the checker compares those registers and no others (bit n of
// the mask is r(4+n): 0x60 is r9 and r10). One line each: {0xENTRY, 0xMASK},  // the proof (tools/register_contract.py --after ENTRY)
