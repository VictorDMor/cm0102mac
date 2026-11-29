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
0x10118ec0,  // its one caller 0x1076f3ac reads r3 only after the call (register_contract.py --after); reached by direct calls only (the audit)
0x10118ef0,  // its one caller 0x1076f340 reads r3 only; direct calls only
0x10118fe0,  // its two callers (0x1076f74c, 0x1076f814) read nothing after the call; direct calls only
0x10119070,  // its one caller 0x10346b80 reads nothing after the call; direct calls only
0x10131070,  // its two callers (0x1011928c, 0x10119864) read nothing after the call; direct calls only
0x10119530,  // its one caller 0x10118ed4 reads nothing after the call (it never returns but on a failed first query); direct calls only
0x1011aa60,  // its one caller 0x101197f8 reads nothing after the call, and the next callee 0x10433080 reads r3 only (call_arguments.py); direct calls only
0x1013cd10,  // its one caller 0x10119984 reads nothing after the call, and the callees after it read r3-r5 (explicit) only (call_arguments.py); direct calls only
0x1013d7a0,  // its one caller 0x10119530 reads nothing after the call (register_contract.py --after 0x1013d7a0), and the callee after it (0x1013cd10) takes no arguments; direct calls only
0x10131e10,  // its one caller 0x1011c330 (at 0x10130ac4) reads r3 only after the call (register_contract.py --after 0x10131e10); direct calls only (the audit)
0x1011c330,  // its one caller 0x10119530 (at 0x1011984c) reads nothing after the call (register_contract.py --after 0x1011c330); the loop end leaves r5 from the progress sort, which nothing reads
