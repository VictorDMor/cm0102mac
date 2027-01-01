# Rewriting original routines as plain C++

How a routine of the original becomes hand-written C++ that the game runs in
place of its generated body, and how it is checked. The tactics system
(`FORMATION.CPP`, `TACTICS.CPP`, `TACTICS_SCREENS.CPP`) is the first
subsystem done this way; `tools/tactics_audit.py` lists its 234 routines.

## What must stay identical

The rewrite may compute however it likes, but must leave everything the game
can observe exactly as the original does (CLAUDE.md):

- **Guest memory**, written through `guest::Cpu` (big-endian, checked; memory
  observers see each write). Order of writes does not matter at a return, where
  final values do; a fault on both sides compares memory where each one stopped, so
  writes before a load that can fault stay before it.
- **Stack leftovers that a reader reads.** The original reads stack bytes it
  never wrote (docs/aot-port.md, "Uninitialised stack reads"). Under the
  per-reader contract (CLAUDE.md, 2026-11-06), a rewrite leaves the bytes that
  a reader listed by `--stack-audit` reads: saved registers, LR, back chain,
  locals or callee residue. Where a reader reads a callee's residue, the
  rewrite calls that callee at the original stack pointer. Any other byte
  below the stack pointer is free. Routines written before 2026-11-06 still
  leave the full image; that is allowed, but no longer required.
- **Registers that reach memory later**: r1, r2, r13-r31, f14-f31 and the
  results (r3, f1), and also r4-r10 and every CR field as the original leaves
  them at return: a caller's next varargs call (`sprintf`) stores r3-r10 into
  its frame, and a callee that saves cr2-cr4 stores the whole CR (`mfcr`).
  The checker compares all of these; r0, r11, r12, XER and CTR only with
  `--strict-volatile`.
- **Calls and their order**, so RNG draws, allocations and imports happen in
  the same sequence with the same arguments.

## Lessons from Bosman Edition

Bosman Edition statically recompiles the Windows 3.9.68 executable to C and
extends it through checked hooks and native code. The reCM goal is to
reconstruct every module of the Mac 3.9.62 executable in C++23 while improving
performance in parallel. The faithful implementation gives future gameplay
and simulation changes a reference to compare against.
[Bosman recompilation design](https://github.com/maxevans60/cm0102-bosman-edition/blob/v0.6.1/docs/specs/2026-10-14-recompile-spec.md#bulk-recompile)

- **Keep gameplay rules in one place.** Bosman's 48-team World Cup uses
  separate hooks for entrant slots, the draw, and predicted places. Keep the
  legacy offsets and calling conventions at the boundary where practical, and
  let typed C++ callers share the rule for entrants, phases, or rankings.
  [Bosman World Cup implementation](https://github.com/maxevans60/cm0102-bosman-edition/blob/ec04eb8983b42d68312b93b561458849458fceff/src/recomp_rt/win/season_wc48.c)
- **Check fidelity and gameplay changes separately.** Bosman documents a
  staff routine that reads an unwritten stack slot whose contents can depend
  on event timing. Preserve observable stack, register, memory, and RNG
  effects in rewrites and optimizations. Compare both bodies from the same
  state, with a replay at the affected boundary. For a deliberate gameplay
  change, retain the original behavior as a test reference and assert the
  intended new outcomes separately.
  [Bosman same-save checks](https://github.com/maxevans60/cm0102-bosman-edition/blob/ec04eb8983b42d68312b93b561458849458fceff/docs/TESTING.md#same-save-checks)
- **Measure the work the player waits for.** Bosman tracks Continue and
  holiday performance with all leagues loaded. Our `MATCH_ENG.CPP` takeover
  also showed that fewer guest instructions can leave elapsed time unchanged.
  After `MATCH_PL.CPP` closes, try direct typed role and position queries in
  the spatial and pass-receiver scans. Compare paired match replays for
  equivalence and timing, then measure the complete Continue separately.
  [Bosman performance issue](https://github.com/maxevans60/cm0102-bosman-edition/issues/76) ·
  [reCM performance notes](native-background-performance.md)
- **Treat rules and save compatibility as one change.** Bosman 0.6.1 fixed a
  save failure that could leave a career without its season data. The reCM
  English playoff keeps the rules of the current saved season and adopts the
  new preset at the next rollover. When a feature adds persistent state,
  version it with the career, check the transition from older saves, and
  verify that an interrupted write leaves the previous save usable.
  [Bosman 0.6.1](https://github.com/maxevans60/cm0102-bosman-edition/releases/tag/v0.6.1) ·
  [reCM English playoff](native-competition-rules.md)

## Writing one

Since 2026-11-06 a rewrite is native C++ inside: frames and the registers at
calls matter only where the per-reader contract above names a reader. The pieces
below are for those places, and for the ABI adapter at the edge.

`native/guest_abi.hpp` has the pieces:

- `Frame frame(c, entry, size, {.first_gpr = 29})` writes the prologue's image
  (saved GPRs/FPRs at their slots relative to the caller's stack pointer, LR
  at +8, CR at +4 when saved, back chain) and runs the epilogue on return
  (registers reloaded from their slots). Read the original's prologue for the
  size and the saved registers; `stw r31,-4(r1); stw r30,-8(r1)` is the same
  layout as `stmw r30,-8(r1)`. Frameless routines that store below r1 (red
  zone: `stmw r27,-0x14(r1)` without `stwu`) must write those bytes too.
- `c.call(target, return_address)` calls a routine that still runs generated
  code (or any routine through the dispatcher). `return_address` is the
  address after the original `bl`: the callee saves it as its LR.
- `c.link(return_address)` before a direct C++ call to another rewritten
  routine, for the same reason.
- `guest::report_assertion` replays the game's assert macro (split file name,
  version text, `sprintf`, error dialog, clear the success flag), used by
  almost every routine for out-of-range arguments.

**Registers at calls.** A callee's prologue saves the non-volatile registers
it uses, so the stack image holds whatever the caller had in r13-r31 (and
f14-f31) at the call. Before each call, set every non-volatile register the
original routine has changed by then to the value the original holds there.
Callers of varargs routines (`sprintf` 0x1077b720) and routines that spill
their arguments also leave r3-r10 in the stack image, including registers the
call does not use: leave those as the previous callee left them, or set them
as the original does. `tools/call_registers.py ENTRY` prints, for every call
of a routine, which instructions define each argument and non-volatile
register there ("entry" means the caller's value); per-path differences
(a register set only on one branch) need reading the listing.
CR at a call does not reach memory for the tactics modules: none of their
380 callees reaches an `mfcr` (prologue CR saves, `setjmp`) before writing
cr0 itself (checked 2026-10-23, following calls and jumps six deep), so only
the CR left at return has to match.

**Arithmetic.** Use 32-bit wrapping arithmetic as the PowerPC does
(`std::uint32_t(index) * 8` for a signed byte index), sign extension where the
original uses `extsb`/`extsh`/`lha`, and the original's exact comparisons.
Reproduce the original's quirks (a shared bit, an off-by-one) and say so in
a comment. Floating point must round as the PowerPC does (single-precision
results rounded to single, multiply-add with one rounding) and leave FPSCR
as the original does; prefer a helper in `floating_point.hpp`.

**Shape of the code.** Named record views (`formation::Record`), plain
control flow, one C++ function per original routine with a typed signature,
and a hook lambda in the routine's `tactics_routines_<group>.inc` line that
reads the arguments from the registers and sets the results. Uninitialised
inputs are part of the contract: if the original returns a register it only
sets on some paths, take its entry value.

## Checking one

1. Add the routine's line to its group's `.inc` with the digest
   `python3 tools/tactics_audit.py ENTRY` prints.
2. Compile-check the file alone, then build (builds are serialized by a lock;
   a file that does not compile breaks everyone's build):

   ```sh
   DEVELOPER_DIR=/Library/Developer/CommandLineTools xcrun clang++ -std=c++23 -arch arm64 \
       -Wall -Wextra -Werror -Wpedantic -ffp-contract=off -fsyntax-only -I native native/FILE.cpp
   tools/dev.sh build cm-world-replay
   ```
3. Run it on a capture that calls it, comparing each call with the original:

   ```sh
   .local/current/build/cm-world-replay .local/benchmarks/world/season-day 1 \
       --timing --check-routines 200 500 --only 0xENTRY,0xENTRY
   ```

   At each checked call two forked children run the original and the C++
   from the same live state; the parent compares every page either wrote,
   the heap tables and the registers above, prints the differing bytes
   (stack addresses relative to the entry sp) and stops. The routine runs as
   C++ even before the generator hooks it: the check tool asks the adapter at
   every dispatch. `--only` limits that to the listed routines (others not yet
   hooked keep their generated originals); without it every listed C++
   routine runs and is checked. `--census FILE` counts which routines a
   capture calls.
4. The replay must still reach the capture's recorded end state.

Routines the captures never call (screens, file dialogs, error paths) need a
session capture of their own (automation `capture start NAME` / `capture
stop`, with `drag FROM TO` for mouse drags between two controls), or
synthetic calls: `--synthetic FILE` lists lines such as
`trigger=0x10111310#3 call=0x10114ba0 r3=@r3 r4=0x5`, and when the replay
dispatches the trigger for that time, the target runs with those registers
(`@rN`, `@rN+off`: the trigger's registers) in two forked children, original
and C++, compared like a checked call; the replay itself is untouched. A
synthetic call's frame lies below the trigger's, so its imports see other
inputs than the recording: its children only require the recorded import
order (not the recorded heap state), and both sides get the recorded
outputs. `from=0xRETURN` counts only the trigger's dispatches from one call
site; `m8=`/`m16=`/`m32=ADDRESS:VALUE` sets memory the call sees (undone
after it), with `[EXPR]` for the word at EXPR, e.g.
`m32=[@r2-0x7b74]:0x3e015` for an older save version (terms join with `+ - * &`
left to right, no precedence, `(EXPR)` groups: `[B]+([@r4+0x10]&0xffff)*0x4c`);
`rng=free` lets a path draw from the game's RNG where the recording didn't (its
two runs aren't held to the recorded RNG order; the RNG state they leave is
compared with the rest of memory); `contract=native`
compares a native-first target under the native contract, as the routine
checker does for it. When both children
stop at the same import with the same message (the first import the
recording has no output for, such as an error alert),
their states are compared, the condition register aside, and
the line reports `ok (both stopped ...)`. Matching internal faults fail the
check: an equal exception message does not establish equivalent memory,
imports or results, and the C++ need not mirror intermediate registers.
`expect8=`/`expect16=`/`expect32=ADDRESS:VALUE` additionally require the
specified final memory in both completed children. Expressions use the
trigger registers and initialized input memory; partial stops and unmapped
expectations fail, even if both runs would otherwise compare equally.
A routine is done
when its checks pass on every capture that reaches it, including the error
paths someone can reach in play.

**The whole game against the original** (2026-12-04). `cm-world-replay --relax` compares nothing at the imports
but their order, so ref-week runs its whole week (7 day changes, background matches, the save) past the screen
where strict inputs stop it; `--relax-trace FILE` lists each import's own input hash, `--write-expected` and
`--expected FILE --live-diff` list every byte two runs' end states differ in. `tools/whole_game_equivalence.py
check` (test `whole_game_equivalence`) turns on every CM_*_ORIGINAL switch and requires the all-C++ result; `scan`
names a switch that changes it alone. Screen-only differences by design are listed in its SCREEN_ONLY, with what
differs. `replay_sweep.py pair --relaxed` and `census --relaxed` do the same per module and capture.

### November 24 sessions

For the old holiday capture, run
`tools/replay_sweep.py pair CM_AOT_FILE_LLIST_ORIGINAL --captures .local/benchmarks/world/multi-week --legacy-session-ui --verify-routes`.
The same UI option works with `cm-world-replay` and with an explicit census.
It restores the sidebar row and its two-line label, the original two-second
holiday pause and the news toolbar before Read All. It never enables debug
actions or relaxes a check. Leave the option off for newer recordings.
The OS sees the club archive registers during creation, loading and saving.
The session can also end inside the news screen, with the two date words
of the caller at 0x1011b330 still live.

## Instructions the host observes (2026-11-23)

The host draws text and shapes in HD and resizes parts of the GUI by running its own code at specific original instructions while the generated pages
execute them (`tools/host_observed.py` lists them: `NATIVE_DRAWING_BOUNDARIES`, `ADAPTIVE_GUI_INSTRUCTIONS`, `PROFILE_BOUNDARIES`, the capture
hooks, the host sources that compare the PC, the generator's `SPECIAL_LOWERINGS`). A routine whose body holds one skips it when its C++ replaces the
body: HD text and the adaptive bottom bar were lost this way, and no equivalence check sees it (they compare the guest, not what the host draws).
Rules for a routed entry: every host-observed address inside it is listed in its audit's `HANDLED_POINTS`, which says its C++ passes the point
itself (`native_drawing_boundary(c.s, pc)` with the registers and memory the observer reads in the guest state; `adaptive_gui_instruction(c.s, pc)`
for an adaptive instruction, the same hook the page calls, then the original instruction if it declines) or, for the entry's own address, that
every caller reaches the entry through its page (the generator keeps such an entry out of the in-place owner table); every host-observed entry it
calls is listed in `HANDLED_CALLS` (a typed C++ call skips the page's point: pass it, or call through the dispatcher with `c.call`). The audits
refuse the rest. The checkers log every point and what the observer reads there (`native/native_drawing_log.hpp`, derived from
`NativeDrawingObserver::boundary`; the adaptive hook's questions and answers too) and compare the two sides; the adaptive hook sees the checker's
canvas (`CM_GUI_CANVAS=WxH`; `graph_carbon_adaptive` runs the whole comparison on 1280x800). `python3 tools/host_observed.py scan INVENTORY.json`
lists the host points inside every owned routine and the owned routines that call host-observed entries.

## The match engine's leftover-stack contract (2026-12-04)

ref-week plays a week of background matches, so its audit (`tools/stack_contract.py build`, relaxed since 2026-12-04)
covers the match engine as the world runs it; the match a human watches, with its screens, has no capture. Two
measurements on ref-week, each against a run that scrambles nothing (which gives the C++ end state exactly):
- **What the engine leaves.** `CM_STACK_SCRAMBLE_WRITERS` set to MATCH_ENG, MATCH_MAN and MATCH_PL turns every stale
  byte they left into noise as it is read (1.7 million reads): the RNG draws and every import's inputs stay the same,
  and the end state differs in 135 bytes of five 64 KB pool blocks: struct padding and fields never set, copied from
  the stack into records with dates, and one stack address kept in a record. Two seeds agree.
- **Which readers matter** (`stack_contract.py effects`, each of 139 sites scrambled alone): of 116 sites ref-week
  reaches, 88 change nothing, 24 change only memory and 4 change the RNG. None of the 4 reads bytes the match engine
  left: three are MATCH_ENG sites (0x101de39c, 0x101debac, 0x101dee8c, after its call to 0x10289560) reading what
  QSORT4X left at sp+688, and one is GAME.CPP (0x1011cdfc) reading CUP and DATE bytes. The engine's own bytes reach
  eight memory-only readers: the import bridge (0x10bf7bbc, BlockMoveData), MAIN's 0x10776940/0x10776a40, SHORTLIST
  0x10369e54, CONTRACT_MANAGER 0x1008198c, STAFF_CONTRACTS 0x103750e4, GUI_UTILS 0x1074acd4 and 0x105c5134.
So a match-engine rewrite owes the per-reader contract: call 0x10289560's sort at the original stack pointer where
those three sites read, and leave the bytes `stack_contract.py module MATCH_*.CPP` lists for the eight memory readers
(or show their bytes are padding nothing reads). The rest of its frames is free on this evidence.

## MATCH_OFFICIAL.CPP: the referee (2026-12-04, blocks 1-3 and 8: complete, 10 of 10)

The referee object sits at match+0xe030: {match, competition, strictness halfword at +8}. Its routines draw from the pooled
generator inline (cursor +2, refill and new salt past the pool's end, sample + salt modulo the bound, sign of the bound);
0x1021b2a0 is an instruction-for-instruction copy of COMP_UTIL's Random (`comp_util::pooled_draw` with its own TOC constants).
In 0x1021b860 a zero first bound (competition bias -15) draws nothing and lowers strictness by 250; the bounds stay within
-113..142 and 1..255, so the original's scaled arm for bounds of 0x10000 and more is unreachable there. Checks:
`cm-match-readers-checks` on states cut from ref-week (`cm-world-replay --snapshot-at 0xENTRY#N FILE`) and every reached call
compared under `cm-world-replay --relax --check-routines`.

The foul judgement 0x1021c260 (`native/match_official_foul.cpp`, block 3) is a prefix of 813 instructions, a jump through the
98-word table at TOC -0x526c on the signed byte of the contact kind (anything else takes the default ending), and 19 case bodies
that follow two templates, one `Row` of constants and sites per body (the numbers were derived from the listing; `row_of` is
the table, checked against the original's 98 words). The prefix draws, in this order: the competition's rating (bound +15; 0
costs 250 of strictness), its attack byte (bound 50 minus it; 0 adds 25 to the 175 every contact adds, so +200), a sum
modulo 3 for the goal-area kinds, the hurt draw (the target's skill to the power 1.5, scaled by position and marker: 0 hurts it
by 4), then the competition's and the pitch band's modifiers into f30, the fixture rules (FRIENDLY.CPP, one tier less) and f31 =
f30 held between 0.1 and 10.0 (NaN passes). Each body's gate draws below `constant * f31` (a draw of 0 stops it) or
`constant / f31` (a draw other than 0 stops it); a pooled draw whose bound truncates to 0 divides by zero, which the generated
pages lower to a zero quotient (tools/compile_recomp.py quotient_free_divisions: the quotient only multiplies the divisor), so
the draw is the sum negated (`oriented_remainder`). Cases 43 and 12 answer 7, the others 1. Bounds from a byte, or a byte plus
a constant, can't reach the scaled arm (0x10000 and more); the gate draws and the hurt draw can (NaN, 10000/0.1) and run both
arms. The only unreachable branch is a null match after the entry's own check. Stack contract: no reader of this routine's
bytes in the ref-week audit, so the frame is the original's size (callees fall where the original's do) and every local is native.

### MATCH_OFFICIAL.CPP, the discipline routines (2026-12-04, block 8: the module's last three, 10 of 10)

`native/match_official_discipline.cpp` replaces the builder transcriptions of the older `match_discipline` family, which production never ran (its
family is in `GENERATED_FASTER_FAMILIES`); the generator skips that family's hooks at these entries (`MATCH_OFFICIAL_TAKEOVERS`, like the other
takeovers) and the family's builder code, audit and checker stay as the specification they were. After the foul judgement has found a foul the
game asks the referee: 0x1021bec0 for a foul by one actor alone, 0x10221e00 for a foul in a contact (an incident of 7 is a team foul; an actor
off the pitch gets the off-pitch effect), 0x10223100 for the response to a card. Each branches on a strict path (a draw below 3000: above 475/375
a red, up to 50 a red unless the actor stands outside the goal area of his side, else a booking) and a regular path (draws below 15 and 5 or 6
against the caller's `chance`: a red for a flat 1000, a booking whose cost scales with the match clock, or 25 off the discipline halfword); they
write the incident cell (2 first yellow, 3 second yellow, 4/5/6 red, 9 none), the effect single at the out pointer, the actor's reason bytes
(+0x25, +0x26) and discipline halfword (+0x36), and the team's foul counters.

What the equivalence needed beyond the listing:
- **0x10221e00 reads a byte of its caller's parameter area** (`lbz r25,0xbb(r1)`, the ninth argument, caller sp + 0x3b): the hook reads it and
  passes it in. It sets the actor's flag byte (+0x16) only on its flagged regular red.
- **0x10223100 returns its live-in r28** as the reason byte for an incident kind outside 1..6 (the original never sets r28 there:
  `register_contract.py` lists r28 as the one register it reads); the hook passes r28 in and the checker runs kinds 0, 7, 0x80, 0xff, 0x101,
  0x102 with several r28 values. Callers pass 1..6.
- **No scaled arm.** Each of the three `divw` draws (below the actor's foul count, the competition's signed byte, and 3 * the actor's cards + 5) also
  has the unit's scaled arm for bounds of 0x10000 and more in magnitude; a byte, a signed byte and 3x + 5 (-379..386) are all inside, so it is not
  written. The test of 3x + 5 for 0 is dropped (3x + 5 is 0 for no signed byte; the branch was the one the coverage build showed unreached).
- The compiler's multiplications by a magic number for the modulo by 15, 5, 3000, 6 and the clock / 11 equal C++'s `%` and `/` for every int32
  (exhaustive run); the three `divw` are in `quotient_free_divisions` and follow `oriented_remainder`.
- Stack contract: `stack_contract.py module MATCH_OFFICIAL.CPP` still names only 0x10222290; the frames are the originals' (0x80 with r21..r31, 0x80
  with r19..r31, 0x90 with r17..r31) so the callees fall where the original's do, the conversion words are native, and ref-week's complete stack
  audit with the rewrite is identical to the original's line for line except the attribution of the offside call's eight bytes (written at 0x10222290
  with the rewrite, at its second instruction in the generated run: the frame is stored whole).
- The three facades that call them (0x101f5110, 0x101f5180, 0x101f51e0) are MATCH_ENG's C++; they and the generated callers call the new
  routines in place or through the dispatcher.

Checks: `cm-match-readers-checks` on `disc_bec0`, `disc_1e00` and `disc_3100` (the first dispatch of each in ref-week; `match_readers_checks_discipline.cpp`):
9,151, 9,271 and 6,965 cases (every gate, the strict thresholds against the goal-area test and the position table, the regular draws against the
chance, the booking's clock and the table's singles and bias at their extremes, the response over kinds, tiers, fouls, cards, flag and r28, the
pool refilled before each draw, extreme salts, random worlds, the call as the game made it), mutated runs, the call trace with argument masks (every
refill site of the three is traced), `--production`, `--corrupt`; ref-week relaxed `--check-routines` on every call (25, 44 and 2: 0 differences,
`--check-routines-corrupted` caught; all ten entries of the unit together, 19,643 calls, 0 differences; paired original/C++ ref-week run MATCH); the coverage build shows 100% of lines and every branch of the file but the dropped test of 3x + 5 (measured
before the test was dropped); 29 deliberate wrong rewrites (thresholds, moduli, reasons, signs, float precision, the r28 leftover, the flag byte...) were each caught by the checker.

## MATCH_STATS.CPP: the match record (2026-12-04, block 4 of the match readers)

The unit keeps a ring of 0xdfc-byte match records in a scratch file and a 12-byte index entry per record ({club ids, the fixture's
date halfwords}; `native/match_stats.hpp` names the record, its two team blocks, the 20-slot players, the incidents and the index).
Five of its twelve routines are C++ (`match_stats_record.cpp`, `match_stats_store.cpp`): the entry after a match 0x1029e9e0 (build, then
store unless a human club's match has the record's kind byte set), the store 0x1029eec0 (events summary, open, seek to the fixture's slot
or to its bucket's next slot, write, close, the index entry), the bucket 0x1029f320 (0..3 by human managers, the flagged run, the played
byte, the database's answer and the competition kind through a ten-word table), the record build 0x1029f920 and its sort's comparator
0x102a0f80 (reached only through the descriptor at 0x108b8cdc that TOC -0x5180 holds). The other seven (constructor and destructor, slot
query, record reader, fixture lookup, index load and save) are block 5.

What the equivalence needed beyond the listing:
- **Imports observe the non-volatile registers.** The checkers hash r13-r31 (and every register the import's contract names) at each
  import, so a C++ routine whose callee chain reaches one (the store's seek, write and close) must hold the registers the original holds
  there: r23-r31 as the original's locals (r28 is the bucket's place among the cursors, index + 4 * bucket, not the cursor), and
  r6-r8 as the bucket leaves them (the store's seek reads r6-r10: `volatile_read` 0x7c). A relaxed trace of each side
  (`--relax-trace`) names the first import whose inputs differ; a temporary dump of the registers at that import index found the one
  byte (r28) in a minute.
- **The sort.** 0x1029f920 calls QSORT4X at the original's stack pointer (its frame is the original's 0xf0 with the stmw r13 image) with r7-r10
  as the incident loop leaves them (the glue passes r3-r10 on; the call trace compares them). The one stale-stack reader of the module
  (0x1029fa38, 710 reads at sp+480/482, left by QSORT4X) reads two never-set halfwords of the match object, which lies in a caller's frame:
  the rewrite reads the same fields, and ref-week's complete stack audit with the rewrite is identical to the original's, line for line
  (the site is attributed to 0x1029f920).
- **The caller's parameter area.** The build stores its flag byte at sp+0x117, in the caller's frame, and the checkers see the byte.
- C++ owners the original calls in place (TACTICS 0x103b0a00, FORMATION, FINANCE...) cannot be answered on both sides of a check; a case
  needs the real callee or another poke.
- Two redundant tests of the bucket are dropped (the played byte again after the database call, and the rating against 0x157c when twice
  the rating already passed 10,000); the second is a proof by arithmetic, the first by 0x100c7d00 storing nothing but its own frame.
- A coverage build with the checker's sanitizers caught `bound - 0x10` overflowing at INT_MIN (the original wraps; the C++ now does).

Checks: `cm-match-readers-checks` on `stats_after` (0x1029e9e0#1) and `stats_build` (0x1029f920#1, the nested call): 17,661 and 9,479 cases
(the bucket's every test in order against a model written from the Ghidra C, the store's every failure with the index entry, cursor and
wrap checked, the build over every incident code around every cut and over random team and player fields, floats at the conversion's
limits, the comparator over every category pair), mutated runs, the call trace with argument masks, the production proof and the negative
control; ref-week relaxed `--check-routines` on every call (49, 355 and 1,780 dispatched; the in-place builds, stores and buckets are
the checker's); the checker's C++ coverage is 100% of lines and branches. Not verified: the match the human watches (no capture), and the
file layer's real answers (the checker answers fopen, fseek, fwrite and fclose, the original reaches them in play).

### MATCH_STATS.CPP, the store's lifecycle (2026-12-04, block 5: the unit's other seven routines, 12 of 12)

`native/match_stats_index.cpp` (the constructor 0x1029e610, the destructor 0x1029e970, the slot query 0x1029eb20, the record reader 0x1029ec40,
the fixture lookup 0x1029f600) and `native/match_stats_persist.cpp` (the index's load 0x102a07b0 and save 0x102a0bd0, one routine over two
`Plan` tables: they are 93% the same listing). The index object is `{entries, count, four cursors, saved word, capacity}`; a new one has
count = capacity and cursors at 0, a quarter, a half and three quarters of it (the shifts and carries are truncating divisions, wrapping
for a negative capacity); the save writes the member (name at pool +0x85) as count, entries (12 bytes each), cursors, capacity, saved word.

What the equivalence needed beyond the listing:
- **No capture reaches any of the seven** (`tools/replay_sweep.py census` on ref-week and multi-week; `stack_contract.py module MATCH_STATS.CPP`
  still names only the record build's one reader), so the stack contract of this block comes from no capture. Each frame keeps the original's
  size and save image; two things are read from the stack as the original does: the constructor's name walk (below) and the fixture lookup's
  iterator, which lives at the frame's sp+0x50 with the ninth and tenth arguments of FIX_MAN's lookup at sp+0x38/0x3c (the callee reads them)
  and the iterator's word +4 copied to +0xc (the cursor) before the walk.
- **The scratch file's name** is two pascal strings interleaved (TOC -0x516c and -0x5170, 16 + 15 characters, length byte 31). The original copies
  them into its frame (17 and 16 bytes) and walks the first copy to its first zero byte; the copy ends one byte short of that byte (sp+0xd1), which
  nobody writes, so the walk, and r22 (which the callees save), follow the stack's leftover. The rewrite makes the copies and the walk as the
  original does. The CD is asked for in a loop until `FSMakeFSSpec` (the glue 0x1077fee0, whose result is a short; the original reloads r2 from sp+0x14,
  where the glue saved it) answers 0.
- **Registers the callers read.** SETUP spills r5-r10 after the constructor and destructor, screens after the slot query (r5-r10), the record reader
  (r6-r10) and the fixture lookup (r9, r10): `volatile_read` masks 0x7e, 0x7e, 0x7e, 0x7c, 0x60 in `match_readers_checks.cpp`. Each routine sets
  every r3-r10 the original sets, where it sets it, so the leftovers (r9 = the capacity of the query, r8-r10 = the pool words the constructor
  loads for its copy) match. The load's and save's callers read nothing (r3 only, for the constructor's call).
- **The checker's environment.** The generated original reaches some callees without a dispatch: `fread` (0x10775fe0 inlines its wrapper, so only
  0x10776000 is dispatched), the file-spec glue (only its import name `CarbonLib::FSMakeFSSpec` shows, so `Case::import_service` serves it by name) and
  the list iterator's constructor, `next` and destructor (run in place, with each node's release answered by the harness). The lifecycle's cases serve
  the file layer, the zip layer, the glue and FIX_MAN's lookup per case (`Case::service`: `match_readers_checks_index.cpp`), record what the routine
  passes (arguments, written bytes, stack words) and check the serialization against a model of the member's bytes.
- 0x10739de0's modes: the constructor opens "wb" (pool +0x7b), the reader "rb" (+0x7e), the store "r+b" (+0x81).
- A failed allocation in the constructor, and a save whose member cannot be opened, end in the game's exit (0x1076f7d0): the harness compares the
  memory and the calls up to the exit, and the case's own expectation does not run.
- The family harness compares the arguments a callee reads, not r13-r31, at each call (the replays' import comparison does, and no capture reaches
  these seven). The lifecycle's service therefore writes r13-r31 at every call it serves into guest scratch memory, which the two sides' memory
  comparison sees (a sabotaged r22, r26, r28, r29 or r27 is caught; 20 deliberate wrong rewrites were each caught).

Checks: `cm-match-readers-checks` on `stats_after`: 1,679 cases for the seven (slot query 542, record reader 810, fixture lookup 98, destructor 40,
constructor 48, load 46, save 95), every outcome class reached: each slot-query result and its date and club-order variants, the reader's every
failure, the lookup's rows found first or later or none, the constructor's CD retries, load that fails at each transfer and then makes a new
index, allocation, open and write failures and the stack's leftover lengthening the name's walk, every short transfer of the load and the save with
the serialized bytes compared with a model; mutated runs, the call trace with argument masks, the production proof and the negative controls.
Coverage build: 100% of lines, regions and branches of `match_stats_index.cpp` and `match_stats_persist.cpp`. ref-week: the pair MATCH. Real
calls: multi-week (3 slot queries) and derby-from-table (1 record read) reach the lifecycle before both routes stop. The checker found 0
differences in those calls. Both captures remain incomplete. Not verified: the file layer's and the zip layer's real behaviour (answered), FIX_MAN's real
lookup (the harness answers it), the callers' own typed calls (the C++ callers still reach these through the dispatcher).

## MAIN.CPP: start-up, the event loop and paths no capture reaches

`MAIN.CPP` (44 routines, `tools/main_program_audit.py`, `native/main_program_*`)
is the second subsystem done this way. Its routines read as plain C++ over
typed views (`main_program_detail.hpp`): `Field<T>` for a value in guest
memory, `EventRecord`, `FSSpec`, MAIN.CPP's `Globals`, the game objects it
reaches through the TOC (`Shared`), one `Toolbox` call per Carbon routine
and one `Program` call per routine of the rest of the game or the C
library, each setting exactly that call's arguments. What the game can
observe stays in step, under names: `Kept<R>` is a local the original keeps
in non-volatile register R (the routines it calls save R in their frames,
so the value reaches the stack image), `keep()` the same for values the C++
needs no name for, `enter()` the original's `bl` into another MAIN.CPP
routine, `leave()` what it leaves in r3-r10 at return (a caller's varargs
call stores them), and cr0 through `compare()`.
r0, r11, r12, CTR and XER are not reproduced (nothing reads them before
writing them). A Toolbox import is checked on the argument registers it
reads (`import_contract` in season_reference.cpp lists each one's arity).
Three things it needed:

- **Launch captures.** `CM_AOT_LAUNCH_CAPTURE=DIR` (or `game_driver.py launch
  NAME --capture-launch CAPTURE`) records a session from the program's first
  instruction; any session capture ends before ExitToShell, so quitting
  through the game gives a capture that holds main()'s return. Checking
  0x1076f2b0 there compares the whole run, original against C++. A checked
  call that the capture ends inside is compared where both runs stop.
  A replay has no host, so the host's additions to the original's screens
  stand still in any run that reproduces the original and while a capture
  records (`host_additions.hpp`): the Match Debugger's sidebar row, Turbo
  match speed, New Screens (the adaptive canvas resized guest buffers with
  heap changes no import logged), the competition editor's start button and
  the Database Seasons selector. Each one, left on, made every launch capture
  diverge at start-up (found 2026-12-07).
  Import inputs show only a file write's parameter block, so a replay with a
  transcript also prints `written digest: D over N bytes`, FNV-1a over every
  PBWrite*'s buffer, count, fork and position: the saved bytes, which a run
  with `CM_X_ORIGINAL=1` must share. Both `replay_sweep.py pair --relaxed`
  and `whole_game_equivalence.py` require matching write digests and lengths
  on transcripts. Even a screen control must complete and match the writes.
  For `PBReadForkSync`, each recorded data block must fit the live buffer at
  the next offset. A matching parameter-block pointer can hide a different
  destination. The old derby-from-table session included sidebar and squad
  layout changes on a 1800 × 1035 canvas. Its relaxed replay stops at the
  second file read before copying the image to a stale guest address.
  The mixed `--relax --check-routines` run now reaches the end of save-load.
  Relaxed replay hashes the live inputs of FSMakeFSSpec and preserves the
  caller's nonvolatile registers across this callback-free import. Restoring
  the recording's r29 instead lost DISCIPLINE's pool pointer in the original.
  Pair a rewrite on ref-week this way too, and compare the whole end state
  (`--write-expected` from the original's run, then `--expected FILE
  --live-diff`): `stack_contract.py module` credits a leftover to the routine
  that wrote it, so bytes a dropped callee would have left (bsearch and its
  comparator glue, a leaf like DATE 0x10715880) are listed under the callee,
  not under the rewrite that stopped calling it. COMP_STATS' lookups showed it
  (2026-12-07): with a native search, 417 bytes of 139 file writes and one byte
  of a live frame differed, and the audit named no COMP_STATS writer.
- **setjmp in a C++ routine.** run() calls setjmp, and fatal_exit()'s
  longjmp (quitting from the start screen takes it) lands back in run()'s
  frame. The transfer runtime would resume the generated body at the setjmp
  return; run() catches that one transfer (pc at the return, sp at its own
  frame) and goes on in C++.
- **Host paths for the rest.** The host now has a small Dialog Manager
  (GetNewDialog/ModalDialog/DisposeDialog over DLOG and DITL, shown as an
  AppKit panel centred on the game window; automation `dialog N` picks an
  item, observation requests still run, and a `quit` waits for the dialog to
  close) and delivers Finder
  document opens as one 'odoc' event, with real Apple Event Manager lists of
  FSSpecs behind AEGetParamDesc/AECountItems/AEGetNthDesc/AECoerceDesc/
  AEGetDescData. A launch with documents sends no 'oapp', as the original
  system did. A document outside the game's folders, or one whose name has
  no FSSpec (over 63 MacRoman bytes), is left out with a line in the log; the
  game still starts. Since 2026-11-14 the same holds for a document under a
  folder with such a name or whose whole path passes 255 bytes: the original's
  full-path builder (`0x1076ec60`) and its callers keep names and paths in
  64- and 256-byte stack buffers without checking. Listings leave such
  entries out, and a catalog lookup by directory ID refuses such a name. `game_driver.py launch NAME --open DOC` launches that way.
- **What no capture can reach.** `debug_menu` handles menu 4, which is only
  in MBAR 2: the program installs one menu bar, MBAR 1 (menus 1-3), and adds
  no menu, so neither MenuSelect nor MenuKey can return it (a ctest checks
  the calls in the export and MBAR 1 in the installed original). fatal_exit's
  exit() runs only for a fatal error before the game has started.
- **Capture paths added for the rest.** `nothing()` is the original's Restart
  hook, empty in this build: Game Options > Restart, Yes, reaches it, and
  the game carries on. Automation `popup N`
  chooses item N of a closed pop-up (`control N` refuses those), `activate`
  and `print PATH` queue what AppKit's windowDidBecomeKey and print-files
  queue, so nothing, activate_event and print_documents are capture-checked.
- **Speech.** `CM_AOT_SPEECH=on` (or `silent`, volume 0, for validation)
  makes Gestalt('ttsc') report the Speech Manager and bridges its channel
  calls to macOS's; unset, the game sees none, as before. The original
  speaks each news headline it shows, and Cmd-S or Option-S toggles speech
  before the menus see the key, so Cmd-S never reaches File > Save from the
  keyboard (Option-S types 'ß' on a Mac, so only Cmd-S toggles in practice).
- **Fixture checks** (`cm-main-program-checks`): for the paths the game
  itself cannot reach and for every
  branch of the pump and the menus, each case runs the original and the C++
  from a real snapshot with the Toolbox imports replaced by scripted
  stand-ins, compared as the routine checker compares (the volatile scratch
  registers aside), plus each Toolbox call's arguments and r13-r31. That the
  scratch registers and a void routine's r3 are never read is a static audit
  over the original (`tools/main_program_audit.py --volatiles`, a ctest).
  Under `--check-routines --only`, MAIN.CPP
  routines left out run their originals, so a nested routine is checked at
  every call from the original's callers.

## PLAYER_STATS.CPP: season records, histories, the stats screens

`PLAYER_STATS.CPP` (36 routines, 8,759 instructions, 0x10301540-0x10309ee0;
`tools/player_stats_audit.py`, `native/player_stats_*`) is the third
subsystem, written in six groups (relations, queries, text, records, daily,
files) with one routine list per group (`player_stats_routines_<group>.inc`)
and the shared views in `player_stats_detail.hpp`. What it added:

- **Finding a module's bounds.** The assert's file name lives in the
  module's string pool; the TOC slot pointing at the pool is loaded only by
  the module's code, so the first and last routines loading it (and the next
  module's first routine loading its own pool) bound it. Entries are every
  `bl` target and transition-vector target inside; TOC words pointing into
  the code are often jump-table case labels, not routines.
- **guest_values.hpp** holds MAIN.CPP's typed values (Field, Kept, enter,
  leave, compare...), shared now; **guest_fpu.hpp** computes each PowerPC FP
  operation and its FPSCR bits exactly as the export's p-code does (fsub and
  fsubs do not fold FI into XX; divisions set ZX and VXZDZ; multiply-adds
  round once).
- **A census misses same-page calls.** `--census` counts dispatches, and a
  generated page reaches a routine on the same page without the dispatcher
  (0x10305700 -> 0x10305c60), so a routine can be reached where the census
  shows none. A direct C++ call from a hooked caller makes the checker see it.
- **Callbacks.** The sort comparators return through the pointer glue
  (0x10781320) into qsort and bsearch; the volatile audit also scans after
  those glue calls (CALLBACK_SITES).
- **CR at calls.** Following each external callee six calls deep, the only
  instruction that reads condition-register fields before writing them is
  the exception runtime's context save (mfcr at 0x10772d28), reached only
  when something throws; so CR is reproduced at returns only.
- **Captures** in `.local/benchmarks/ui`: ps-profile and ps-profile2 (a
  player's profile and Historial screens, column arrows), ps-newgame (a new
  game, Scotland: the real-world history import, ~40 s creation, 367 MB).
  Match-actor construction's branch into 0x103058f0/0x10305ae0 was not
  reached by a real match start, and 0x10309cc0 (the transfer-rule
  predicates) by none; those three are checked by synthetic calls.
- **New Game relations.** The stats object keeps one relations array for
  every person. `seed_relations` appends each person's group rows unsorted,
  and each non-player at a club abroad goes through `add_to_relation(...,
  sort=1)`, which heapsorts the whole array (880 times over 165,403 rows on
  the 2002/03 data): most of the "Historial de Jogadores" wait. While seeding,
  `add_relation` sorts natively when the comparator is a strict total order
  (distinct keys, no -1 target, persons in [0, 2^30)), where any sort gives
  the heapsort's rows, and falls back to the qsort otherwise
  (`RelationSeeding`; `CM_RELATION_SORT_ORIGINAL=1` forces the qsort). The
  career import (`import_careers` -> `score_groups`) does the same per player
  with a history abroad and runs under its own `RelationSeeding`; on the
  2001/02 data it was ~11 s of a one-league New Game's load. The
  in-game callers (player regen, 0x1012e/0x1012f) still sort the whole array
  per insertion. Checks: the season checker's `CM_SEASON_WORLD_DIGEST`,
  `CM_SEASON_WORLD_DUMP` and `CM_SEASON_STACK_AUDIT` compare two runs; only
  the TickCount word (0x10bf7518) and values derived from it differ between
  runs.

## SHORTLIST_MANAGER.CPP: the recruitment module

`SHORTLIST_MANAGER.CPP` (57 routines, 26,197 instructions, 0x10356410-0x1036ff60;
`tools/shortlist_manager_audit.py`, `native/shortlist_manager_*`) is the fourth
subsystem: the shortlist manager object and the daily recruitment over it
(candidate scans, assessments, interest evaluations, registrations), in eleven
groups written in parallel. What it added:

- **Bounds by pool slot.** Its string pool slot is TOC -0x4dd8; SETUP.CPP's
  (-0x4e18) is last loaded at 0x10356250 and SIMULATED_STATS.CPP's slots
  (-0x4dd0..-0x4dc4) first at 0x1036ff60. The module's strings sit in the code
  segment's constant area (the data segment starts at 0x108b3a90).
- **Taking a module over from builder owners.** Seven older builder families
  owned 33 of its routines, and production pages called them in place, so a
  draft's entry never reached the dispatcher's check probe. The generator
  therefore hooks every routine of the module from the start
  (SHORTLIST_MANAGER_ENTRIES is all of ROUTINES): the adapter runs the
  SHORTLIST_MANAGER_ROUTINE lines, drafts only under a checker, and declines
  the rest to their generated bodies. The four families wholly inside
  (SHORTLIST_MANAGER_FAMILIES) left production; quotation and
  profile_qualification are taken over at their module entries only.
- **A builder owner was not the reference.** With the builder owners out of
  production, ui/tactics-continue and ui/ps-newgame (recorded with them in)
  stopped reaching their end states with the generated code alone. Turning
  the families off one at a time showed it was shortlist_links (a heap byte
  its owner left 255 where the reference leaves 0). Both captures' expected
  states were rewritten from the generated reference.
- **Calls inside the module.** `Program::call` into another routine of the
  module runs that routine's hook in place (`call_rewritten`: the link
  register, then the hook), the same state change as the dispatcher path
  without the round trip; a check of the caller covers its callees.
- **Synthetic triggers.** A trigger fires only on a dispatch, and hooked or
  in-place-called routines never dispatch: trigger on an unhooked routine the
  same caller reaches (0x1036ff00 for the interest and context evaluations,
  0x10082f90, 0x1014c2e0 for the squad assessment).
- **Register-only loops.** Loops that only shuffle registers leave values in
  r4-r10 that pass untouched through later callees to the return; the checker
  compares r4-r10, so every such write that can reach a return is reproduced
  (`leave()`).
- **Calls reproduced natively.** register_club_interest runs the contract
  lookup leaf 0x10082f20, the draft constructor 0x103721f0 and club
  control's plain path (0x1014c2e0 with 0x100ce250) in C++, leaving their
  registers and stack frames; anything off the plain path takes the real call.
- **f1 at return.** The checker compares f1 only for routines that return
  it, and no caller reads f1 after the others (checked statically), but an
  operation capture ending at a routine's return compares r3, r4 and f1
  (world/interest-pass ends at 0x10363ca0's). Every routine therefore leaves
  f1 as the original does; `--compare-f1` makes the checker compare it for
  every routine.
- **The builder families' fixtures check the C++.** The seven fixture
  programs of the older shortlist families (cm-club-shortlist-storage-checks
  and the like) script every call a routine makes, including legacy save
  versions, short reads, allocation failures and fatal exits; each now also
  runs the SHORTLIST_MANAGER C++ on every case
  (native/shortlist_rewrite_fixture.hpp). A call hook in the adapter
  (ShortlistManagerCallHook) routes the C++'s calls, in-place reproductions
  included (Program::inlined), to the fixture's model; direct calls inside a
  group are recorded (enter_direct) so the reference runs those callees too.
  They found nine wrong return addresses on paths no capture took.
- **Driving the game to a path.** The automation's `snapshot` writes the
  game's own 800x600 surface (the second image), which shows the screen even
  where a host screenshot cannot; the status names each screen's handler and
  each control's action code, and decompiling the handler maps an action to
  what it calls. Left-bar menus are `popup` items; rows of lists inside a
  pop-up group are refused by `control`. Routes found: Offer Contract and
  transfer status on a player (ui/contract-offer), a bid with a part
  exchange (ui/swap-offer), Options > add a manager, choose a club, take
  control (ui/take-control, the only route to 0x1036ec30 without waiting
  for a board to hire the human).
- **Coverage is separate from equivalence.** `CM_SHORTLIST_COVERAGE` adds
  source coverage only to this module; forked checker children flush their
  profiles before `_exit`. A hit from a failed or faulting synthetic call
  does not prove that branch equivalent. Keep such runs separate from
  successful comparisons, and distinguish a checked call from a parent
  replay that was stopped before its end-state comparison.
- **Diagnostic reads can create false failures.** The interrupted interest
  probe read `contract_at + 4` in a logging argument after 0x1036a8e4,
  without checking for a contract. Its fault at 0x4 is absent from the
  production C++; the original later reads a null contract at 0x1036b668
  (offset 0x50) for that artificial input. Do not use the probe's profiles
  or its differing fault addresses as evidence of a production rewrite bug.

## CLUB_RECORDS.CPP: club records, notices and persistence

The 92 original entries occupy 0x1000e6b0–0x1001dae0, between CLUB_HISTORY
and CLUB_SCREENS. TOC -0x599c identifies the source pool; two transition
vectors select record destructors, and six 33-word tables select record kinds.
The apparent code pointer at 0x108eccf4 is two RNG samples, not another entry.
`club_records_adapter` owns every entry in normal generation, including direct
calls; the separate checker emits hook-free original pages.

Club records occupy 0x3fc bytes, per-club indexes 0x6c, and pending rows eight.
Assignments preserve field widths, padding, order and overlapping source reads.
Date constructors initialize only dates; clear_record resets only the original
sentinel fields. Single-precision assignment quiets signaling NaNs without
changing their sign or payload. Floating-point guards retain the actual CR-bit
tests: PowerPC `ble` also branches when a comparison is unordered.

The file format writes capacity/count/used rows for modern and season records,
then club indexes and pending rows. Preserve raw padding, signed empty checks,
mandatory index allocation/read even for zero indexes, and one warning before
clearing invalid index rows. Archive's late null-modern creation guards follow
earlier dereferences; they do not make a missing modern record safe.

Post-match recognition increments the RNG cursor before reading, wraps and
reseeds before the draw, and preserves eligible-person order. Its reputation
reduction deliberately uses integer division before clamping. News type32
loads the player id into r9 before checking the sentinel; the name formatter
consumes this seventh argument even though decompilation omits it.

## SETUP.CPP

The 34 calendar callbacks and the competition index builder and release
routine use the [setup adapter](../native/compat/setup). The selector
`CM_AOT_SETUP_ORIGINAL=1` covers only these 36 entries. The [initial setup
loop, start-screen opener, builder, handler, command-line loader, shared appearance helpers,
New Game, league, season, manager identity, nationality, team selection,
appointment, manager status, resuming control, assignment, Hall of Fame,
network setup, resource warnings, archive helpers, automatic configuration,
club draws, regional selection, division sizes, club defaults, archive loading and writing,
world creation and cleanup, game settings and season date initialization](../native/compat/setup_start)
use `CM_AOT_SETUP_START_ORIGINAL=1`. These 84 entries and the 36 above
cover all 120 entries. The engine initializer reaches the date pair
through the setup adapter, including at the original startup call site.

[Initial setup](../native/compat/setup_start/boot.hpp) keeps the clock in
milliseconds unless `-seed` parses as an integer. Zero is stored as zero.
The RNG initializer takes its own time sample for zero, missing or invalid
input. On a disk or memory error the game cleans up and reopens the menu
without reseeding. The [paired startup test](../native/adaptive_boot_checks.hpp)
compares the first eight draws and the menu history on disposable copies
with a controlled clock and screen loop.

[Automatic setup](../native/compat/setup_start/automatic.hpp) scans 34
league descriptors. A country code anywhere in the value can enable the
league. Choosing the primary country requires an initial code match or
the regional fallback. A later instruction can reverse a selection only
when the old flag byte is exactly 1 or 2. The lower divisions bit (4)
therefore makes the first selection stick. The [batch reader](../native/compat/setup_start/quick_start.hpp)
skips existing destinations, closes each search and continues with the
next line after a failure. It trusts the automatic reader's success
result even after a failed archive write. The [temporary file test](../native/adaptive_setup_auto_checks.hpp)
reaches the real free-space check and observes the menu's exit request.

Club selection retries until a playable club passes the database checks.
The first sample is inline. A wide draw calls the [setup pool](../native/compat/setup_start/draw.hpp)
for its correction, including a wrapped zero. The shared pool routine
reads the bias and divisor from its own coefficient layout. Its next
correction uses signed 32-bit wrapping before division by 65,535. The
result fits within ±32,768, so the second large-bound path cannot run.
The checker keeps its 219 instructions in the reference and rejects
any execution of them on a completed call.

[Club defaults](../native/compat/setup_start/club_defaults.hpp) fill
only nonpositive attendance fields. Each one queries the club range
and reads reputation again. The [formulas](../native/engine/setup/club_defaults.hpp)
use the square of that rating. An absent rating draws 1 to 4,000 but
the original sign-extends the low byte into the halfword. The later
maximum draw adds up to 7,499. Nothing enforces consistent limits.
The season fixture compares all rows and the RNG on copies of each
database before filtering. It does not establish the final career list.

[World cleanup](../native/compat/setup_start/release.hpp) releases the
competition index before the key nations and service tables. It captures
the first 17 cell addresses before resetting the screen. Later service
calls reload the address before clearing it. Both virtual destructors
restore the caller's table of contents. The last operation resets the
date to January 1, 2001 and clears three flags, regardless of the season.
The [paired cleanup test](../native/adaptive_setup_release_checks.hpp)
checks both screen modes, including a repeated call on the same world.

The [new career builder](../native/compat/setup_start/create_world.hpp)
shares object allocation and publication with the loader. It issues 46
progress updates on a scale of 44, repeating labels 27 and 44. At step 40
the game publishes manager knowledge but tests media again. Refusing just
that allocation lets initialization finish with the knowledge table null.
The [season checks](../native/setup_creation_checks.hpp) compare all three
starting years at the first day loop, before a human takes a job.

The independent match fixture uses the builder's staff preparation directly.
It retains guest drawing, progress and cursor allocations in offscreen
windows so that another debugger world can remain alive during a reset.
The [preferences check](../tools/check_preferences_ui.py) uses the same
fixture to compare opening, editing and closing the original options with
host additions suspended. Stepped pages in the checker measure original
instructions in the four preference entries and the default-country
refresh after a language change. Both sides must agree on the ordered
accesses, saved files, import arguments, return values and service calls.
The component checks also cover interval captions when the stored value
has no menu row. The [menu](../native/compat/setup_start/preference_screen.hpp)
labels 360 days as a year. A 365-day interval keeps the previous caption
buffer, which may still contain the last font name or currency symbol.

The [loader](../native/compat/setup_start/load_world.hpp) starts a
platform transaction before checking disk and memory. It marks the
database replaced only after the media and path checks, then imports
the career rules after extraction. Early returns still close the
transaction. The first pass counts 45 stages. The second issues 46
updates because both final services report step 45. The [legacy staff
converters](../native/compat/setup_start/load_staff.hpp) preserve the
individual field writes to a 100-byte row, including untouched bytes.

The [paired round trip](../native/adaptive_setup_loader_checks.hpp)
compares the restored club, staff, player and nation tables, three
auxiliary tables, date, RNG and heap maps. Refusing the knowledge
allocation leaves a null table while the loader checks media. With
masking enabled the next save faults on that table. The fixture
restores the current manager before testing this second save. It
compares both archives byte for byte, with the same incoming index
block on the second write as in the quiet save test below.

The [archive writer](../native/compat/setup_start/save_world.hpp) starts
the database transfer, writes the [header](../native/compat/setup_start/save_archive.hpp)
in 16 transfers, visits the resident services and packs the temporary
files. It saves the Hall of Fame separately and appends the FIFA rules.
The archive type and compression choice are independent. The settings
word is sampled several times, including before the final replacement.
The original writer ignores rename errors. The Mac transaction receives
the actual result and can restore the old date and flags and report failure.
Entry setup runs once in the selected owner or its generated fallback.
A quiet quick save skips all 24 database and 37 outer progress updates
while retaining their PowerPC link and table of contents.

The [paired archive fixture](../native/adaptive_setup_writer_checks.hpp)
compares complete serialized output, the separate Hall of Fame file,
RNG state and heap end in private temporary volumes. It also exercises
the held deletion, a missing replacement file and a nested save request.
The database routine writes an incoming 460-byte stack block after
the 22 directory entries and marker in `index.dat`. The second save
starts with an identical pattern in that area on both routes. The
fixture reads the pattern back using the guest archive service.

The [saved game and quick start filters](../native/compat/setup_start/archive.hpp)
return 1 for archive kinds 22 and 23 respectively, and 2 otherwise. This
is a type check. A valid eight-byte signature alone can pass. The file
browser probe still intercepts the saved game callback. In an unobserved
C++ call it can use the standard direct owner. The FIFA transfer rules
member contains the contract limit switch and duration, in that order.
After both reads succeed, a switch of exactly 1 forces five years. The
[paired file test](../native/adaptive_setup_archive_checks.hpp) checks
the bytes, ZIPDIR routes, legacy versions, an unsupported signature and
EOF during the second compressed byte on disposable volumes.

For the original file grids, `adaptive_gui_load_browser_state` selects
`CM_FILE_SCREENS_ORIGINAL=1` for that test alone. The native browser has
separate start-menu and in-career checks. The pre-career checks use the
start-screen capture if the game-load capture is absent. The synthetic
file list controls filter results to test the different row colours.

The [regional fallback](../native/compat/setup_start/regions.hpp) checks
ALL as a substring and then Europe, Eastern Europe, Scandinavia, the
Americas and Asia in a fixed order. It stops at the first identified
group. The nationality comparator reads the localized nationality
field and returns a positive result for an empty left slot, even if the
right is empty too. The list builder appends only populated choices.

[Division preparation](../native/compat/setup_start/divisions.hpp) targets
14 teams in each of the first two Greek divisions and the Australian
league when selected. Surplus clubs go to the lower division in database
order. The second pass takes clubs from the same country with no division,
either fallback competition or a strictly lower competition rating.
It can finish below 14. The [paired checks](../native/adaptive_setup_regions_checks.hpp)
exercise all four selection combinations, a deliberate overflow and
a complete nationality sort on copies of ref-week.

With a resident nation table, [New Game](../native/compat/setup_start/new_game.hpp)
goes straight to the league screen. Otherwise it checks for 4 MB free,
loads the database, applies preferences, selects the initial nation and
initializes the leagues. The selector clears each nation's selection byte
and sets one to 2 based on the interface language. Both English variants
select England. Portuguese selects Portugal. The choice precedes manager
creation. Preferences and season switching call the same selector.

The [disk and memory warnings](../native/compat/setup_start/warnings.hpp)
store the low byte of the mode in screen history. Modes 0 to 2 have
distinct messages. Higher values use the fourth text. Only memory
modes 2 and 3 offer Quit. Confirming either warning returns -9 for an
active history entry and -5 otherwise. The [paired check](../native/adaptive_message_screens_checks.hpp)
clicks the confirmation through the picker in both contexts.

The [network menu](../native/compat/setup_start/network_menu.hpp) opens a
host name form for New Game, Quick Start and Load, or a separate game list
for Join. The [list](../native/compat/setup_start/network_games.hpp) copies
ten 50-byte names and pads to at least six rows. It checks the advertised
count before acting on a click. Without a session, the original can inherit
the count from r20. The [offline check](../native/adaptive_network_setup_checks.hpp)
populates the session in memory and compares selections and lost-session
warnings without a transport.

The [league builder](../native/compat/setup_start/league_screen.hpp) counts
playable nations before applying the historical season filter to the display.
The optional England default still suppresses the Conference toggle. The
[event handler](../native/compat/setup_start/league_events.hpp) tracks the
number selected, the number playable and the primary nation separately.
Background, playable and lower divisions use bits 1, 2 and 4 respectively.
With no playable country the screen stays open. One skips the season picker.
With more than one, the opener requests Select Start Season.

The [season picker and date selector](../native/compat/setup_start/season.hpp)
use different orders. The menu follows the name-sorted list and passes the
country pointer with action 15. The date scan walks the 34 descriptors in
database order. A null primary takes the first playable entry. An unmatched
non-null primary leaves the date unchanged and returns zero. Only an explicit
match applies the European limit of September 1, 2001 to a date in 2001.
The caller at `0x10343990` subtracts four weeks from the resulting date
without checking the return value. The [pack tests](../native/database_seasons_checks.cpp)
compare both routes before and after that subtraction.

The [identity opener and handler](../native/compat/setup_start/identity.hpp)
reuse an attached staff record. A new one starts with a birth year of 1966.
Unlike the league default, US English suggests the United States for the
manager. Portuguese suggests Portugal. These are editable defaults.
The [form](../native/compat/setup_start/identity_form.hpp) passes sizes 26
for each staff name and 50 for each masked field. The names are required.
A blank password skips confirmation. Editing the password clears confirmation,
and a mismatch clears both buffers and returns focus to the password.

The [nationality screen](../native/compat/setup_start/nationality.hpp)
sorts either a fixed set of 32 database IDs or all nations with a continent.
Both filters skip records without a continent. A 251st eligible record
triggers an assertion and clears the running flag if the alert returns.
Selection updates the staff record immediately and survives filter changes.
The team screen starts with the primary league country even when the manager
has a different nationality. The [paired UI check](../native/adaptive_setup_checks.hpp)
exercises the two name formatting paths and the Back command on temporary copies.

The [team list](../native/compat/setup_start/team.hpp) filters clubs by the
country in screen history. Changing countries resets the scroll position.
The country menu requires more than one playable country and excludes
background leagues. Unlike the date scan, the team list has no fallback
for a null primary. On the temporary multi-country world, moving Germany
to background with Spain playable including lower divisions leaves the
list empty. Setting only the primary to Spain restores 42 clubs. The
paired check connects the league command directly to the team opener.

The [confirmation](../native/compat/setup_start/confirmation.hpp) first
checks for an existing human manager, then for either side of a queued
match. The latter check passes zero for the flag that would require a
match record at +0x5c. The [appointment](../native/compat/setup_start/appointment.hpp)
ends the previous tenure and seeds three ratings from club reputation R.
The first two get 3000 + R / 10 using signed integer division. The world
rating gets 750 + R / 2.5 truncated after addition. Hiring can change
these values. In the reference week a club rated 6000 gives initial
ratings of 3600, 3600 and 3150 and final ratings of 3600, 4326 and 3292.
With attribute masking enabled, knowledge is initialized after hiring.

[Manager Status](../native/compat/setup_start/manager_rows.hpp) scans
the last 16 staff records in reverse order. Type 0 is free, type 5
reserves a slot during setup and type 1 appears in the list. The
[handler](../native/compat/setup_start/manager_list.hpp) rechecks the
human count, inactive groups, holidays, disabled or missing screens
and away count, in that order. A mismatch requests a rebuild before
reading the clicked row. An available manager opens the password or
resume dialog. A manager already in control links to a national team
first, then to a club if there is no national team.

The [resume dialogs](../native/compat/setup_start/control.hpp) use the
selected manager's record. Opening the password form clears only the
input buffer. The [handlers](../native/compat/setup_start/control_events.hpp)
check for an active screen group before testing input. Resuming clears
holiday first and away second, then rechecks the current slot. A free
slot takes the manager and both callbacks directly. An occupied slot
goes through the screen manager. The [paired test](../native/adaptive_setup_checks.hpp)
checks both paths and the individual flags and shared counters.

[Restoring managers](../native/compat/setup_start/manager_assignment.hpp)
assigns unprotected local managers in reverse staff order. This can leave
an existing away flag set. Protected managers and network hosts go on
holiday unless already away. The return value requests the list if
one of these managers was away or if the shared holiday count is nonzero.
Closing a group releases a reservation or marks a confirmed manager
away once. The [paired check](../native/adaptive_manager_assignment_checks.hpp)
also compares the links on the resulting status screen.

The [Hall of Fame](../native/compat/setup_start/fame_rows.hpp) shows at
least 20 ranks. It stops at the first zero score after those 20 or at
100 rows. The global ranking comes first, followed by two groups of 13
categories in localized order. The [handler](../native/compat/setup_start/fame_events.hpp)
keeps the scroll position between categories. It exports text and, outside
a career, offers to merge a binary ranking. A returning file error dialog
can lead to a second release of the same path. The [paired check](../native/adaptive_hall_of_fame_checks.hpp)
compares menu actions, report bytes, table files and all 324,000 table bytes.

The start-screen builder keeps nine choices in order. One search controls Quick Start,
another controls both Resume and Delete. A disabled choice keeps its label
but gets a different colour and action zero. Network availability is
independent. The startup capture begins after construction, so the
[paired rebuild](../native/adaptive_startup_checks.hpp) also clears and
rebuilds the display from two copies before testing the host layout.

Start-screen history can reopen preferences before processing `-load`.
The command-line loader marks the option consumed before inspecting the
extension. When a file dialog returns, the handler clears the pending action,
applies preferences, then reads the selected path. A cancellation or successful
deletion still reaches the current control. A failed deletion consumes the
event after showing a message.

KEY_NATION seeds the calendars and invokes the callbacks through descriptors.
The [season table](../native/engine/setup/competitions.hpp) supplies the
replacement date fields before final weekday adjustment. For example, the
Argentine seed requests 9 August, while its callback supplies 23 August
for the final date calculation. Competition IDs come from the loaded database.
The index skips missing objects and the last object for a repeated ID wins. The [paired fixture](../Tests/setup/world.cpp)
runs both division settings on copies of the same week. It substitutes the
external competition constructors and final registration, retaining the
game's actual descriptors, dates, allocation, lists and lookup table.

The generated pages also apply edition rules between constructor calls.
Exercise these through the season and retirement tests when changing SETUP.
England reserves space for the 2000/01 Conference Cup before publishing it.
The Croatian national second division replaces both regional groups in the
single-table format. Its calendar uses the 2000 reference date. Loading
a career can also restore a saved Croatian Super Cup. The Inter-American Cup
creation rule governs both the list size and the last slot. Saved competitions
retain their IDs.

## TCPIP.CPP

The [transport](../native/compat/tcpip) owns 21 contiguous routines and two
option helpers at `0x1074ed70` and `0x1074edf0`. Only the endpoint factory
calls those helpers. Replay selects all 23 with `CM_AOT_TCPIP_ORIGINAL=1`
and counts them with `--route-counts tcpip`, independently of NETWORK.CPP.

Stream sends retry partial writes. A receive restores blocking mode before
interpreting the result. Open Transport status `-3162` means no data yet.
Other negative results close the peer if its slot is still occupied.
The [two-session test](../Tests/tcpip/world.cpp) substitutes the Open
Transport imports and runs the game's actual descriptors, packet framing
and cleanup. The normal Mac bridge still reports networking unavailable.

## NETWORK.CPP

The [network session](../native/compat/network) owns eight entries, including
the constructor at `0x10739f70` and the transport destructor reached via
a descriptor. The two packet buffer lifetimes retain their utility-object
owner. Replay selects all ten with `CM_AOT_NETWORK_ORIGINAL=1` and counts
them with `--route-counts network`.

A session has 16 peer slots. Each receives a four-byte little-endian
length one byte at a time. A negative progress word counts the header
bytes still missing. A positive word holds the full payload size while
a separate counter tracks unread bytes. Each poll delivers at most one
complete packet. The [controlled comparisons](../Tests/network) exercise
the protocol offline. The Mac bridge still reports Open Transport unavailable.

## MATCH_DAY.CPP

The [day queue](../native/compat/match_day) owns 19 entries, including the
fixture comparator at `0x101ce280`. The match engine still routes watched
and background advancement to the [two day routines](../native/compat/match_day/advance.hpp).
`CM_AOT_MATCH_DAY_ORIGINAL=1` selects all 21 original bodies in replay.
`--route-counts match_day` reports their calls together. The engine's
shared tick stays outside this selection.

The [driver](../native/match_day_driver.cpp) now runs sequential C++ for
`CM_MATCH_DAY_ORDER=original`. The existing phase and parallel options keep
their separate ordering. Filing a result copies the 80-byte fixture back
before notifying subscribers. Both sides use the away club's lookup when
determining the bound for a possible post-match reaction. The controlled
case in [results](../Tests/match_day/component.cpp) preserves that behavior.

## LANGLIB.CPP

All 15 entries use direct C++. Seven [language routines](../native/compat/langlib/entries.inc)
include the comparison callback at `0x10738840` (descriptor `0x108bd5d4`).
The [catalogue](../native/localization_catalog.cpp),
[lookup](../native/localization_lookup.cpp) and
[formatter](../native/localization_format.cpp) share a
[52-byte record](../native/compat/langlib/catalogue.hpp) with three owned
strings and ten argument indices. A version 2 catalogue can hide English
IDs 0 and 1 from the chooser. File reads still use physical column indices.

`CM_AOT_LANGLIB_ORIGINAL=1` and `--route-counts langlib` cover all four
families. The component checks compare the direct bodies with generated
references. The old instruction builders remain in tests for step and budget
checks only. The combined world check opens a two-row file through the
native platform, then checks sequential reads, sorted lookup and cleanup.

The [phrase dictionaries](../tools/langlib_forms.py) retain ordered pool
offsets, table slots and return addresses in private build data. The
[inflection rules](../native/engine/localization/inflection.hpp) select
columns. Marker strings, case conversions and jump tables stay in guest
memory. Keep both suffix passes in German and Spanish, including the
distinction between a match with an empty result and no match. For some
French team prefixes a second copy overwrites the first article.

The 550-byte stem buffer is cleared even on paths that never use a stem.
The reference week reads reused stack bytes in the shortlist manager and
in the GUI grid. The controlled comparisons retain the complete frame.

## AREA.CPP and GUIO.CPP

The [area](../native/compat/area) stores indices into the display's
[control table](../native/compat/guio). Equal row numbers keep insertion
order. Scrolling compares each candidate with the **starting** row, so a
step can skip several controls in one row. A backward move rewinds to the
first control of the destination row. A zero origin requests grid placement
on that axis. The last cell absorbs the rounding remainder.

Menu placement follows the anchor and its parent. A nested menu can open
on either side. Drawing uses the resulting rectangle to pick the arrow,
temporarily terminates the label at byte 1 when requested, then restores
the byte. Image replacement and disposal share the same reference count
for a name matching the cached image. Other images are released directly.

Two frame layouts have downstream readers. The control constructor spills
its rectangle in the caller's parameter area. The painter saves registers
13–31 and writes the ninth argument to its own frame. The reference week
reads these leftover bytes at `GRAPH_CARBON` 0x1076b748. The component
tests compare both the outgoing arguments and the complete returned frame.

A zero column count in the menu constructor leaves the column at the
previous column plus one. The quotient at 0x10725c34 only occurs multiplied
by the same zero divisor. The weighted grid and scrollbar calculations
have no such cancellation. Their tests check the translated division error
and the writes completed before it.

## GUI_UTILS.CPP

The [two text panels](../native/compat/gui_utils/panels.hpp) share a layout.
Only the first owns the document. The other borrows it from the caller.
Link arguments follow the text pointer on the caller's stack.

The [grid and tabs](../native/compat/gui_utils/choices.hpp) copy every
212-byte choice, including the bytes after the caption terminator. The
ref-week stack audit sees those bytes read at `0x1074acd4`. Sorting moves
the selection bit with its choice and leaves the caller's array intact.
Tabs highlight by ID and draw a marker by action. Multiple tabs can share
an action, as in the contract negotiation screen.

## FILE_LLIST.CPP

The [history store](../native/compat/file_llist) owns a copied path and a
payload width. Each caller keeps two signed byte offsets, the first and
last rows of its chain. A missing tail (−1) makes the history read empty
even when the head still points at reusable storage.

- A new row carries its raw payload and a four-byte successor. A single
  overwrite preserves the old link. Batch reuse writes −1 after a reused
  successor. On head reuse the batch writer removes the first input row
  before calling itself with the rest.
- The reader stops at the requested last row or the first −1 link. It
  reloads the destination from r22 after calls. Replaying the November 24
  session without its sidebar changes guest allocations. The third open
  then restores a stale r22 from the recording and the fourth read faults.
  Rebuilding the controls keeps addresses aligned without relocating a read.
- The [world comparison](../Tests/file_llist/world.cpp) verifies offsets,
  data and list ownership across both write modes. B24 and B25 in the
  [quirk catalogue](original-logic-quirks.md#b24-history-stream-left-open)
  describe failure paths preserved in both versions.

## Shared file opening

The [two file helpers](../native/compat/file_open/open.hpp) have no confirmed
source unit. For modes containing `w` or `a`, the opener prepares a Pascal
path and creates a file only on lookup error −43. Lowercase `.txt` and
`.out` select type `TEXT` and creator `CWIE`. All other names retain the
configured creator and use the last four bytes as the type, or `TEXT` for
shorter names. Lookup and creation errors still lead to a stream open
with the original path and mode. The controller supplies the return value.

## HOST_COUNTRY.CPP

The [host calendar](../native/compat/host_country) holds a signed 16-bit count
and 40-byte editions. A year of zero matches any season. The dated query
returns the first bid while bidding is open (-1) and, on request, even
before it opens (-2). The undated query skips both. A fixed host (-3)
uses the first pair. Each missing partner has ID -1.

The announcement loop applies the Inter-American Cup retirement rule
to each edition before composing the news item. It skips that row only.
Other changes in the same list still reach subscribers.

- On the decision day, the eight-year pass opens bidding and the five-year
  pass draws one of three pairs. The 57 default rows get independent day
  offsets from -35 through +34. Day zero advances expired editions by
  one cycle and sorts the table again.
- The reader checks both transfer counts. The writer still attempts the
  array after a short header, ignores both counts and returns the close
  result. See the [failure cases](../Tests/host_country/component.cpp).

## STADIUM.CPP

The [ground manager](../native/compat/stadium) and [attendance](../native/compat/match_attendance)
share a source unit. The four comparison vectors after the index builder
belong to the ground manager. The booking comparison orders dates first,
then ground IDs. The other three order the index by nation, region or
descending capacity. Selection distances use the original coordinate scale.

- The search stops **at** the last physical row, before scoring it. The
  one-row case goes straight to the fallback. The monthly cleanup copies
  from index `count - expired - 1` before shortening and sorting the list.
- Save writes capacity before length. Ground references in 16-byte index
  rows turn into IDs in place, with -1 for null. A short index write
  returns before restoring the pointers. The reader only consumes the
  temporarily closed ground ID from absolute version 0x3e029 onwards.

## OFFICIALS_MANAGER.CPP

A competition may appear more than once in the same national group.
[Appointments](../native/compat/officials_manager/appointments.hpp) keep
the last matching row. Grade queries keep the first and continue to
check the group length. A range of one skips the final draw. An empty
range still consumes a draw and checks the duty at its start.

The initial draw uses the group size minus one as its exclusive bound.
With two officials, the first always gets the first availability check.
The second gets the fixture only if the first is busy and the second is
free. When the walk exhausts the group it keeps the original pick.

The [reader](../native/compat/officials_manager/reader.hpp) compares the
archive version as a signed integer. Below 254019, expand each 16-byte
grade record to 20 bytes and set the last grade to 0xff. A short legacy
read or a failed second allocation leaves the temporary block live.
ZIPDIR returns an element count. Reload the expected count after the call.

## comp_text.CPP

The source pool spells the name with a lowercase stem and uppercase
extension. The [document](../native/compat/linked_text/layout.hpp) owns
a string and a list of destinations. Replacing the string keeps the
destinations. Appending formats both strings before releasing the old
one. Clearing releases both fields and nulls them in order. Destruction
leaves the pointers in place.

The first equal label decides whether the destination agrees. Each new
row copies all 208 bytes, including bytes after the label terminator
left by the caller and the text helpers. Zeroing that tail changes news
records. A duplicate builds its own rows through the same insertion path.

Wrapping changes spaces immediately before a question mark to `|` in
the document itself. A second pass for a scrollbar keeps this change
and reduces the inclusive right edge by 22 pixels. Each occurrence of a
label can yield several controls. Read the current table and row again
for each part.

## RECORD_UTILS.CPP

The club's signed extra-time score alone selects the pair of scores to
copy. A negative value selects the regular scores. The most-goals test
first adds the candidate's goals for to the current holder's goals
against. A zero sum ends the comparison before reading the other fields.

A [record notice](../native/compat/record_utils/notice.hpp) uses 11 words
for a match, six for a person or five for a dated total. Advance the
caller's byte cursor before each field access. NEWS validates the old
index. DATE rebuilds the leap flag from the day and year. Store the year
before the day and leave the padding untouched, even on overlapping rows.

The [duration labels](../native/engine/records/duration.hpp) have two
rounding rules. At 60 days the numeric form gives two months and the
approximate form gives three. Only days 14 through 42 reach the numeric
weeks calculation, so the singular label is unreachable.

## CASH.CPP: monetary values, currencies and presentation

`CASH.CPP` owns 12 entries / 2,847 indexed instructions between
0x10009ef0 and 0x1000cbc0 (`tools/cash_audit.py`). All incoming calls target
entries; four in-body dispatch banks are switch labels, not callbacks.
`cash_adapter` replaces the older money-value, money-text and currency-profile
builder owners in normal generation, including direct calls from other pages.
The older components remain reference/check tooling only.

Stored amounts are signed 32-bit values; displayed amounts and quantization use
signed 64-bit pairs with explicit wrapping. Flag 4 takes priority over flag 8
when choosing a quantum, and flag 32 bypasses initial alignment. Currency
configuration caches all six destination pointers before copying any text,
loads all three factors before publishing them, and retains each profile's
original load/store order. The format routine reconstructs at most 15 digits,
leaves nonpositive signed inputs with no decimal digits, trims only the two
fractional positions of compact layouts, falls back to millions when the
billions suffix is empty, and changes output spaces to the renderer's pipe
placeholder. Capacity checks and diagnostic pointer caching remain as original.
Arithmetic, string and printf services are external dependencies; CASH has no
RNG draws, callbacks or serialized IO of its own.

## CLUB_HISTORY.CPP: club league and cup archives

`CLUB_HISTORY.CPP` has 11 routines and 1,702 indexed instructions in
0x1000cbc0-0x1000e6b0 (`tools/club_history_audit.py`). Its constructor follows
CASH; CLUB_RECORDS starts at the upper bound with a different string pool.
TOC -0x59c8 points at the history pool; -0x59cc is the transition vector for
the final id comparator (0x1000e680), which belongs to this module too.
Every entry is hooked in production through `club_history_adapter`; internal
load/current-league calls are direct C++. The original comparator returns
0 for equal ids and 1 for unequal ids, including when the left id is smaller:
keep this quirk rather than substitute a conventional three-way comparator.
League rows are 24 bytes and cup rows 12; field copies leave the original
padding untouched. The fallback current-league query leaves its provisional
output byte untouched. Archive load/save retain the original short-I/O,
allocation-failure, fatal-exit and close ordering.

Focused comparisons use the existing game-load, game-save2 and ps-newgame
captures, plus `native/club_history_synthetic.txt`. Synthetic cases that stop
at an uncaptured import compare state only to that boundary; they do not
establish completed archival I/O or full branch coverage. Career save/reload
through the live app and performance are not retested by this delivery.

## GER_FIRST.CPP

The [audit](../tools/ger_first_audit.py) closes 11 entries and 3,916
structurally reachable instructions between FRA_THIRD.CPP and GER_SECOND.CPP.
All 11 entries use handwritten C++23 in the normal route, including the
next-season coordinator and geographic regional assignment. Owned direct and
virtual calls remain inside the handwritten implementation; external virtual
overrides and checker selection keep their actual targets.
`CM_GER_FIRST_ORIGINAL=1` keeps the independent original route.

Collection performs its 2001 regional reassignment before allocating the
18-club standings buffer, preserving those partial writes on allocation
failure. It excludes twice the live youth-block count in that first pass,
remembers the original definition at club+0x38 and selects clubs using the
live division ID and count after insertion callbacks.

The year read after allocation selects one of two 34-round calendars. Later
date calls reread the signed year, while retaining the chosen table. Output
flag/count/start writes preserve pointer aliasing. The final assertion compares
literal 34 against 34 with no intervening observable boundary, so its error arm
has no valid path from any audited entry. Configuration invokes the owned
calendar directly after the shared CFM descriptor owner resolves the actual
virtual target; external overrides and checker/original dispatch remain valid.

Construction returns the object after reporting a failed stage, retaining
the partial state and shared failure flag. It reloads the caller's object slot
after callbacks and stores the allocated stage pointer even when its initializer
returns another value. The deleting-destructor flag is a signed short.

Division relationships prepare both main divisions, then recheck the live
regional entry before preparing it and its first child. Promotion filters live
club/reserve state, calls the external selection service once for four slots,
and consumes exactly four slots after any nonempty scan. With fewer candidates,
the selector reports an error but this caller continues into retained list
contents. Empty scans skip relegation as well. Flagged relegation rows are
looked up again before moving the club; both inline getter reads and their
read-before-budget-charge boundary match the generated reference.

Regional-slot filling caps candidates at 200 before advancing the scan. It
rereads the live standings after relegation callbacks before clearing a club's
previous division. A 19-club regional table subtracts one vacancy even when the
result is negative; that signed quota reaches selection unchanged and the
subsequent loop consumes candidates while the remaining vacancy is nonzero.
Reserve coordination retains the incoming or previous destination row when
neither previous regional ID matches. Its real external standing lookup runs
on both comparison routes; notification callbacks can change the live source
count. These quirks preserve the original behavior rather than add defaults.

Geographic assignment requires exactly 36 entrants. It repeatedly widens the
north/south latitude thresholds using ordered double arithmetic and original
FP status, then fills two 18-club lists using previous memberships before a
capacity-only pass. A NaN latitude can leave the threshold loop incomplete;
there is no added timeout or default region. The contiguous scratch lists and
pipelined old-membership copies retain their ordered reads/writes. Pair and
three-way restoration reread prior mutations; a true three-cycle among three
mismatches needs a third proposed region and is exercised with paired memory
observers, since ordinary proposals have only two values.

The next-season coordinator checks regional presence independently before
reserve coordination, after division preparation and after the secondary
division's rollover. It resets existing resources before incrementing the
signed 16-bit year, then configures, collects and ranks clubs, stopping at the
first failed phase. The controlled create/two-rollovers/destroy comparison
reaches every owned operation, with neighboring modules and services modeled
at validated call boundaries. This is controlled integration evidence, not a
new gameplay recording or a performance measurement.

## POR_SECOND.CPP

The [audit](../tools/por_second_audit.py) closes six entries and 1,531
reachable instructions between POR_PRM.CPP and SCO_FIRST.CPP. Construction,
destruction, calendar generation, club collection, configuration and the next
season use the normal C++ owner. `CM_POR_SECOND_ORIGINAL=1` retains the
independent generated reference for comparisons.

The calendar contains 34 rounds and rereads the signed season year before
every date call. Only the low signed byte of its format argument matters;
unsupported formats return null before writing output headers. The optional
flag is written first, then the round count and starting round, including
when those pointers alias. Allocation failure keeps those writes and clears
the shared success flag after the original diagnostic.

Club collection keeps the live division IDs and club count across callbacks,
selects 18 clubs and marks qualifying first-division reserve teams with -4.
Child destruction uses an inclusive last index, reread after each callback.
The deleting-destructor flag is a signed short; season advancement wraps the
signed year through its original 16-bit store. Construction reloads the object
from its caller parameter slot after callbacks. Owned direct and virtual calls
stay in C++, with the shared CFM owner preserving descriptor/TOC semantics.

External services still own base-division and stage lifetimes, standings/date
record updates, reserve lookup, ranking/fixture generation, allocation,
diagnostics and country notification. There is no module-owned save format
or RNG call. The focused checker compares the combined lifecycle against the
original with validated scripted external services; existing daily and January
Continue captures do not reach this competition's lifecycle.

## BRA_NAT_SECOND.CPP

The [audit](../tools/bra_nat_second_audit.py) closes 13 entries and 1,916
reachable instructions between BRA_NAT_FIRST.CPP and BRA_REG_NORTH.CPP.
The normal owner covers construction, teardown, both calendars, ordered club
selection, the season transition, group creation and updates, fixture placement,
results and announcements. `CM_BRA_NAT_SECOND_ORIGINAL=1` retains the independent
generated reference for comparisons.

The original calendar writes the optional phase flag and the count/start
headers before allocation. It rereads the signed year before each date call.
Playoff seeding reads the live standings in the order first, fourth, second,
third. The group destructor rereads the inclusive last group index after each
callback. Construction retains the caller's live object home slot. Owned calls
stay in C++ with CFM descriptor and TOC semantics, including checker paths and
the two generated page boundaries.

Base competition persistence, promotion, standings updates, date builders,
group and fixture services, allocation, diagnostics and result/history services
remain external. The module owns no serialized format or RNG entry. The checker
runs the complete owned call graph against the independent reference and
validates the arguments and effects at modeled external boundaries.

New Série B seasons use the existing 27-round, single-leg calendar and four
automatic promotion places. The saved group capacity is zero, so the base
league's completion gate never creates a playoff stage. The end-of-season
callback uses the base league finalizer, whose existing history record stores
the first and second rows as champion and runner-up. The shared league
classification marks the first row as champion and the season exchange moves
the top four to the first division. An active legacy season keeps its saved
group capacity. Rollover tears down any legacy group and
releases its array before selecting the new format. The original competition
rules remain available with `CM_BRA_NAT_SECOND_RULES_ORIGINAL=1` for differential
checks.

## HALL_OF_FAME.CPP

The [audit](../tools/hall_of_fame_audit.py) closes 20 entries and 2,736
reachable instructions. The default C++23 owners cover initialization,
ranking, imports, binary storage, localized categories and text reports.
The engine startup adapter delegates the global table initializer to the
same module owner and retains its existing diagnostics. The independent
generated reference remains available with `CM_HALL_OF_FAME_ORIGINAL=1`.

The binary format uses an eight-byte header, a 324,000-byte encoded table
and a four-byte checksum. A short write after encoding can leave the live
table encoded. A short payload or checksum read clears the primary table.
Import decodes a scratch table and leaves it intact even on checksum failure.
Its silent validation mode leaves the live ranking alone.

Import checks all 120 bytes for duplicates in the first 99 rows. The ordered
field copy leaves the destination's trailing padding in place. The report
walks the original category and slot order, skips rows with zero scores and
preserves the slot number across gaps. Shared date, text, sorting and stream
services remain external.

## The rb_*.cpp rulebooks

The [base rulebook](../native/compat/ruling_body/archive.hpp) saves a
32-bit booking count followed by 16-byte rows, then a 16-bit report count
and 120 bytes per report. Reports contain both the IDs and the old pointers.
Loading reconstructs just the competition, venue and two club pointers.
The national extension follows the common data. On a short transfer both
paths stop the game. A failed read returns zero and a failed write returns
the dialog result. [Archive checks](../Tests/ruling_body/archive.cpp) cover
the partial transfers and callback order.

43 units, one per ruling body, each one class over RULING_BODY.CPP's base rulebook. In every unit
the routines come in this order: constructor, report of a match's cards, nation text, "next card
bans" query. The class's virtual table names the last three (+0x10, +0x18, +0x1c), the constructor
that stores that table is called from the rulebook factory (0x100e7xxx-0x100e8xxx), and the nation
text's assertion names the unit's source file. A unit therefore **ends** at the routine that loads
its file name; the two routines after it open the next unit.

The delivery of 2026-11-05 took the name the other way round, so `native/rb_greece.cpp`
([audit](../tools/rb_greece_audit.py)) owns two routines of rb_greece.cpp (text 0x106ab7d0, query
0x106ab890) and two of rb_ireland.cpp (constructor 0x106ab8f0, report 0x106ab970). Its files keep
their names; `CM_RB_GREECE_ORIGINAL=1` selects the generated bodies of those four. The Greek query
bans on every third card; the report it was delivered with is the Irish one (bans at 5, 8, 11 and
then every third card from 14, a hearing on the first Thursday after a dismissal).

Units written since are one family: `native/ruling_bodies*`, [audit](../tools/ruling_bodies_audit.py),
`cm-ruling-bodies-checks`, `CM_RULING_BODIES_ORIGINAL=1`. What repeats between units is a function
with a small description per unit (`NationText`, `Rulebook`); a unit's own rules are its own
function. In it so far: rb_ireland.cpp's text and query and the whole of rb_northern_ireland.cpp,
whose class also replaces the base's slot at +8 with a routine that starts every booking record's
points again.

- The queries write their optional outputs before reading the tally, which they may alias.
- A report builds the 0x18-byte ban record in its frame and never initialises all of it. In the
  Northern Irish one the flags byte at +0x14 has bit 6 cleared and bit 5 set from the match, and
  its other six bits, with the bytes +9..+0xb, +0x11 and +0x15..+0x17, stay as an earlier call left
  those stack bytes. The record goes to the discipline manager (0x100dfb30), which keeps
  it. The C++ leaves and reads the same stack bytes; what is there now that callers are native can differ from
  the original (the open risk INJURY.CPP and TRANSFER_OFFER.CPP have).
- The Northern Irish report counts yellow cards with a signed byte against the unsigned count: 128
  or more would never end, in the original too.
- The checker's script must cover the routines' whole ranges, not their entries: the original comes
  back from each call to an address inside the routine, and from there the production page would
  run, with its in-place calls to C++ owners, instead of the reference copy.

## SIMULATED_STATS.CPP

The module lies between SHORTLIST_MANAGER.CPP and STAFF_CONTRACTS.CPP.
The [audit](../tools/simulated_stats_audit.py) pins seven entries and
2,201 reachable instructions. The range sampler and its staff-contract
counterpart have identical normalized 350-instruction bodies and identical
scale and signed-conversion constants. Their shared implementation retains
each entry's live TOC slots, budget boundaries and reseed call sites.

`simulated_stats.dat` contains a four-byte big-endian count followed by
that many 68-byte rows. A short transfer leaves the original partial data
and clears the shared success flag. Only a complete transfer calls close.
The loader returns a success flag, while the saver leaves the last service's
return value in r3. The squad count scans all 50 slots in order, so a service
can change a slot before the scan reaches it.

The constructor filters live competition and club-service state, orders clubs
by signed reputation with the original pairwise swaps, and shuffles through
three distinct RNG sites. Groups retain the original 15/16-member stopping
rule. For undersized collections this can exhaust the club list before a row
ends; the diagnostic clears the shared flag and processing continues. Failure
to allocate the temporary list exits, while the row allocation is unguarded.
Supplying a file delegates to the owned loader and returns the object even
when loading fails. The constructor and sampler are direct C++ calls in
normal mode and retain independent generated bodies in checker/original mode.

The update exchanges club IDs between rows before processing the day's groups.
Scheduling compares signed remainders modulo seven, then excludes calendar
codes five and six; the second calendar query remains a separate call. Squad
counts are stored as signed bytes alongside an unavailable marker of -1,
ordered by the original swaps, and the positive prefix is shuffled with the
original ordered RNG draws. A positive first count may pair with a zero second
count. The pair index advances only after successful simulation and ordered
publication to the external result services. Allocation and simulation failure
retain that index and recheck the live row and score conditions.

## STAFF_CONTRACTS.CPP: staff terms and offers

The [module audit](../tools/staff_contracts_audit.py) assigns 47 entries and
15,214 reachable exported instructions to the contract string pool, between
`0x103721f0` and `0x10381110` (exclusive). It distinguishes the five original
switch tables from independent entry points and checks for external edges into
the bodies. The production registry is `native/staff_contracts_routines.inc`.
`CM_STAFF_CONTRACTS_ORIGINAL=1` selects the independent generated reference.

The proposal at `0x10374f50` builds the existing contract record in place.
It distinguishes the supplied destination, the primary contract's club and
the incumbent contract. Release decisions read the live competition table and
preserve the order of the CFM calls, valuation calls and record writes.
Duration uses the live role table, current date and shared random pool.
Compare the next cursor with its limit and store it before any reseed, then
read the word and salt from their updated slots. Preserve the additional null-entry read in the
transfer lookup path, including the partial state when that read faults.
Bonus and clause contributions are applied in slot order before capping the
proposal return value. The stored wage and the return value are distinct.

Renewal and terms valuation call the proposal directly in normal execution.
The proposal's reference quote still enters the shortlist observer boundary,
which selects the typed wage owner and retains its original/profile selectors.
The record layout and its readers and writers in CONTRACT_MANAGER.CPP remain
the existing save ABI. The legacy initializer and reference-quote builders
are linked only by their historical component checkers.

## CONTRACT_MANAGER.CPP: ABI and persistence quirks

Global date initialization (`0x100939b0`) now belongs to this module. The
independent database bootstrap checks its actual dispatch/return counters
here and the other nineteen initializers in their existing owner; the
retired engine-initialization counter must stay zero for this entry.

Proposal preparation (`0x10080d30`) saves GPR19..31 at caller SP minus `0x54`,
with FPR29..31 at minus `0x18` through minus `8`. Keep the eight-byte gap
between them; the usual packed-frame default would move the GPR save image.

Pending-contract review (`0x10081bd0`) uses the original FPR28..31 leaf
save/restore helpers without another stack frame. Some scoring paths retain
the incoming `r18` and `f29`; do not initialize them for convenience. Its
relation sampler uses `max(5, 40 - best_score)`, after `best_score > 10`.
The wide integer sampler is unreachable with those constants. Three isolated
fixtures explicitly alter the minimum bound to test that defensive branch;
they are not observations of normal game execution.

Daily processing (`0x10079050`) refreshes date horizons in phase zero and
prunes/scans contracts in phase two; scanning additionally requires the
signed input byte to equal one. Sorting/consuming scheduled work still runs
in every phase. Keep repeated status queries and their ordering. Date
predicates compare unsigned years and signed days, ignoring the leap byte,
while their stack snapshots retain all eight bytes, including padding.

Contract changes copy fields rather than whole records. Primary renewals
retain the old metadata; a new-club replacement or append clears `+0x42`,
while a reused free row retains it. A non-increasing term becomes four
weeks, and the nationality cutoff is 100 weeks before today. A secondary
assignment that reuses a free row returns before the final club refreshes.
Both application paths grow capacity by 100 rows. Allocation failure reports an assertion
and continues into a null-derived append; checks distinguish its matched
fault state from completed returns, retaining the pre-store arguments too.

Offer eligibility (`0x10089ea0`) narrows the stored age to a signed byte and
tests contract flags in the original order. Its owner-date cutoff is 150
days before today. Offer rebalancing (`0x1008a160`) updates only the first
pending row matching both person and club, and only when its kind is three.
It copies proposal terms into that row, copies the row's date back into the
proposal and adjusts the proposal's wage through single-precision steps.
The upper ratio branch tests GT being clear, so a zero/zero assessment
ratio stops without a wage adjustment. Preserve this unordered FP behavior.

Base player value (`0x10084be0`) uses a signed byte for age, signed 16-bit
reputation inputs, but an unsigned comparison for the 5,000 reputation cap.
Its score square wraps to 32 bits before conversion. Club-less valuation
advances the shared random cursor once, including its normal wrap/reseed.
Keep all seven fused sites and the mixed single/double rounding sequence.
After the club-contract query, load the player's attributes before assigning
the returned contract to retained state; a null-person fault distinguishes
those operations. Checks include the complete original unsigned conversion
helper and its stack/FPSCR effects, with injected helper-input boundaries
and enabled-FP stops explicitly separate from ordinary returned cases.

Negotiated player value (`0x10085860`) reuses its age multiplier while
scoring the young-player floor; the division adjustment at `0x100894b8`
rounds to single precision. Its final age table covers 29..45 only, after
subtracting three for goalkeepers: the age-31 and age-33 additions are
3,250,000 and 1,750,000. Ages outside the table bypass that cap. Preserve
the later country adjustment and final contract-clause cap in that order.

Expiry news (`0x1008c4c0`) selects its detailed text by an unsigned period
code. Zero and codes above seven emit the existing shared text without
formatting it again. Display modes use only the signed low byte. The Bosman
departure renderer (`0x1008ca50`) passes its second club-name argument at
the new frame's `+0x38`, beyond the register arguments. The expiry publisher
(`0x1008c270`) reloads both the shortlist row's club ID and the club table
after the division eligibility callback; an injected callback mutation
checks that ordering separately from ordinary game calls.

Loan-return publication (`0x10091630`) refreshes the primary-contract cache
three times on the recalled-player path. If the supplied club equals the
player's current club, delivery uses the final lookup's club; otherwise it
uses the current club retained in `r5`. Assurance-request details
(`0x1008fcf0`) append the previous buffer for role zero or unsigned roles
above seven, even after already emitting the introductory text. Preserve
those appends and distinguish whole-word status flags from byte display modes.

New-contract requests (`0x10090310`/`0x10090560`) pass the low nibble of
contract `+0x60` as the squad role. Their renderer checks raw wage and date,
copies all eight constructor bytes, resets the pending iterator from `+4`
to `+0xc`, and marks message parameter seven through `0x102cd0c0`.
Departure publication (`0x10090a00`) refreshes the global primary cache but
uses the supplied manager, without updating that cache, for its type-six
lookup. Delivery thresholds are signed and strictly greater than 7,000.
Its renderer (`0x10090f20`) tests importance as a whole word equal to one,
uses person-link type `0x7da`, and guards club links by the exact `-1` sentinel.

Offer-result details (`0x1008ab40`) store display mode/output in the caller's
argument area (`new SP +0xe73/+0xe74`). The currency conversion returns a
pair in `r3/r4`; both words feed the formatter. Term years truncate
`days / 365 + 0.5`, including negative spans. Keep the separate long/short
club-name gender fields (`+0x23b/+0x242`) and names (`+0x221/+0x1ee`), plus
the renewal templates' three or four variadic stack arguments.

Transfer-unrest publication (`0x1008cd20`) fetches the next shortlist row
before testing its 30-club cap. Preserve its pairwise reputation swaps:
a stable sort can order tied clubs differently. The reported candidate
count is capped at three; a duplicate in the second/third slot truncates
the count and places the trailing flag immediately after the retained IDs.
Both random advances retain their signed remainders and wrap/reseed order.

Transfer-unrest details (`0x1008d450`) append at most five reasons in the
original priority order. Its extended lead-club template spills six variadic
words through `SP+0x4c`; keep the currency return pair and distinct nation/
nationality grammar fields. The publisher supplies at most three candidate
IDs. Those pointers remain cached across output callbacks, while final
primary-club and person links reread their global record pools.

Transfer-request review (`0x1008e350`) retains an eight-byte gap between
its GPR save area (`caller SP-0x3c`) and `f31` (`caller SP-8`). Automatic
acceptance compares the negotiated amount with 1.5 times base value; the
later reaction change narrows the increment to a signed byte before the
`[-100,100]` clamp. Ordinary sampler bounds are `[-2588,2767]`, or signed
bytes. Three wide recursive arms are preserved and checked only with
explicit retained-bound injections, separately from normal-input coverage.
The news fixture isolates its selected body so internal news calls receive
the same scripted dependency model on both sides.

Transfer-request details (`0x1008ec00`) test reason flag `0x800` twice
for distinct texts. Each test independently respects the five-reason cap:
`0x807` includes both, while `0x907` fills the fifth slot with the first.
The own-club reputation is still loaded when the reason cap is already met.

Pending removals (`0x1007f840`/`0x1007f930`) treat only news ID `-1` as
absent. All other words are queued through `0x102dea50` with the record's
`+0x80/+0x84` payload. Synthetic final-memory expectations require a full
return from both sides and verify the queue count and all three words;
matching interrupted calls cannot satisfy these expectations.

The loader's keyed-record section exists only above save version `0x3e000`.
Its contract rows become 100 bytes above `0x3e032`; older rows are 92 bytes.
Preserve the reference's unusual legacy path: it reads into the main array,
then converts a separate temporary allocation. The conversion leaves padding
untouched and its final bit extraction clears XER/CA. Pending/deferred counts
are signed 16-bit values; only the deferred-list allocation has a null check.
Read/write error returns leave the stream open, as the original does.

The isolated persistence fixtures compare original instructions with C++ for
empty and populated sections, legacy conversion, partial I/O, allocation
failures and post-load secondary-contract repair. Their adapter call hook
intercepts before `run_until`'s native-leaf shortcut; `dispatch_probe` alone
cannot supply a scripted answer for such leaves. Modeled dependency stops
are partial checks, separate from completed returns.

## SCRMAN.CPP: screen manager, history and command transport

`native/screen_manager_*` owns all 85 entries in 0x1073c1b0–0x10744fc0,
with 8,946 indexed instructions pinned by `tools/screen_manager_audit.py`.
The first 74 entries are the screen-manager constructor, event loops,
history records, queries, command encoding, controls and global initializer.
The last 11 implement the adjacent sound support called by those routines;
source assertions do not establish its original file name, so the audited
scope includes it conservatively up to TCPIP.CPP. The old heuristic inventory
missed the constructor, destructor and reset. The monitor's eight switch
labels are internal branches, not extra routines.

All entries run direct C++23 in production and supersede 24 builder owners.
Internal calls are direct; `Frame` and named retained values preserve the
original stack image and the registers its callees save. Turbo-page entries
keep their counter boundary and are excluded from the generator's plain
in-place owner calls. The checker and `CM_SCREEN_MANAGER_ORIGINAL=1` retain
access to the original bodies for comparisons.

Command integers are little-endian inside big-endian guest memory. A bounds
assertion skips only its own field: later fields and transport still run.
Queries preserve leftover argument registers because callers' subsequent
variadic routines store them into the guest stack. Sound volume retains the
original signed multiply-high, arithmetic shift and negative increment,
including negative multiples where C++ division would round differently.

`cm-screen-manager-checks` compares every entry with isolated original pages
emitted with all replacement hooks disabled. Its deterministic dependencies
record call order, return addresses, consumed arguments, retained registers
and outgoing control arguments in compared guest memory. 657 valid cases
return and agree, including full-group scans, duplicate IDs and signed
counts, with a separate corrupted-result negative control.
Five real UI captures supply another 3,773 full comparisons and accept their
recorded end states. A paired season-day replay also accepts its recorded
state. Fixtures do not prove every possible interactive or audio-device
path; performance is not established by that single replay pair.

The independent database bootstrap requires one completed SCRMAN global
initializer and zero calls through the older initializer adapter, including
its original/profile paths. The legacy initializer transfer matrix now has
128 cases for its remaining 18 frames; those cases do not claim nonlocal
transfer coverage of the SCRMAN implementation.

The real app also saved a private career through its File menu, restarted
and reloaded that saved file on 10 February 2002 with its afternoon phase
and career commands intact. The signed ARM64 application was installed;
the existing progress spreadsheet records 85/85 production entries with
verified summary formulas. Original saves and installed game data were
preserved.

MAIN's 609 fixture cases run the transferred 0x10743590 dependency live on
both sides. A dispatcher-only fake for a new direct owner is asymmetric:
the generated caller can enter its C++ owner before the dispatcher, while
the rewritten caller's guest call still reaches that fake. The independent
SCRMAN fixtures retain the original-only comparison of that dependency.

SCRMAN's callback-free screen scans now compute their indices and stable
counts locally, then publish the original final argument/scratch registers
and CR0. Counts are not retained across calls; `copy_group_keys` still
rereads its potentially aliased count/output. Screen IDs still select the
first matching group/row, and negative counts skip their rows. Entry routing
uses aligned bitmap membership and prefix/popcount rank instead of binary
search; unlisted, out-of-range and unaligned addresses retain their prior
reject/decline behavior. Original and checker paths use the same public API.

## POL_CUP.CPP: the Polish Cup

Six entries (0x106cd810–0x106ce820, 1,018 indexed instructions) own the
constructor/destructor, seven-round calendar, entrant selection, season reset
and configuration. `pol_cup_*` uses typed guest records and a round table;
`tools/pol_cup_audit.py` pins the entry contracts. The neighboring source pools
and all direct/transition-vector targets close the inventory.

Selection uses the division/position recorded by league finalization
(0x104aa340, club +0x34/+0x23c), distinct from current division (+0x30).
Recorded lower-division clubs that changed division precede unchanged clubs
(one shared 70-candidate cap). Recorded second-division places 13–20 precede
places <=12, followed by lower-division additions up to 36 and recorded
first-division clubs. Each group retains database order before sampling.
The original sampler remains an external call, preserving its RNG order.
Allocation failure returns -1: the constructor tests exactly zero and therefore
continues on -1, while reset tests for a negative result. The configuration
wrapper stores the calendar result and returns 1 even when that result is null.
The constructor's selection==0 error block is unreachable because selection
can return only 1 or -1; it remains in the rewrite.

The differential fixture compares stack bytes too. Native FSRefs contain the
issuing PID, so a separate preparatory child supplies common native identities;
each runner first validates the actual bridge result with FSRefMakePath and
FSCompareFSRefs. Stable guest fork numbers still perform real private IO.
This gives equal external inputs without excluding any comparison bytes.

`CM_POL_CUP_COVERAGE` instruments a separate copy of the owned sources inside
`cm-pol-cup-checks`, with default profile output below the private build tree.
The normal app/world replay retain their uninstrumented library definitions.
Explicit `LLVM_PROFILE_FILE` paths still identify individual verification runs.

## NEWS.CPP: messages, actions and queues

The closed original inventory has 33 entries (16,819 indexed instructions),
from `0x102bdf90` through `0x102ce710`; `tools/news_audit.py` pins the source
pool, neighboring modules, all incoming targets and the one local switch table.
All 33 entries route to handwritten C++23. Message rendering composes 27 local
type heads and forwards 144 external service messages; owned calls use typed
C++ directly. The action-label result gates effects, retaining legacy bodies
whose labels make them unreachable. Queue IO preserves raw item padding, partial
writes and original fatal/close ordering. Module delivery verification is tracked
in `TASKS.md` and the private per-entry ledger.

Items occupy 0xe4 bytes. Their 200-byte payload starts at +8, and payload indices
are signed bytes even when passed in full-width argument registers. Text insertion
always terminates at +0xcf; its optional next index uses the source length rounded
up including the terminator, then narrows to a signed byte before clamping to 50.
The original item-copy operation preserves padding rather than copying all 0xe4
bytes, and uses forward paired-word copies on overlapping records. Queue lookup
retains zero as its loop counter when a negative global item count skips the loop.

The range sampler preserves signed wrapping arithmetic, individual floating-point
operations, draw order and inclusive pool-end handling. Its wide reduction is
bounded to [-32768,32768] by the original signed32 multiply/divide sequence, so
its deeper clone/self-call branches are unreachable. Injury text classification
uses the original 82-record table; class12 contains only codes77..81. Assertion
and missing-record paths retain the original accesses rather than introducing
new recovery behavior.

`CM_NEWS_COVERAGE` instruments only a separate object target linked into the
NEWS checker. The app and world replay use the uninstrumented library. Private
profile defaults prevent root-level artifacts; checker children flush before
`_exit`. Forked LLVM writers can append cumulative records to one cached filename,
so merged branch outcomes are meaningful while raw execution frequencies are not.

## AFRICAN_NATIONS.CPP: calendar and callback boundaries

All 15 audited entries use handwritten C++23 in the normal application.
The January week replay checks 28 actual daily updates. The controlled
tournament-start replay exercises the exact deadline, entrant draws, final
placement callback, group creation and the repeated update on the same date.

Calendar stages use the signed low byte. Every stage below three allocates
three group rows; only stages -1, zero, one and two add custom fixture policies.
Stage three builds four knockout rows, writing the final before the third-place
round despite their priorities of 150 and 140. Higher stages return null without
touching the output fields. Date builders reload the live tournament year.

For stages below three, the placement callback maps its second field's values
one/two to one, three to nine and four to thirteen. The first and third fields
instead map one to five, two/three to nine and four to thirteen. Comparisons use
the low byte; other values retain their raw low byte. Later stages bypass this
mapping. The shared stage lookup prefers its cached record without checking
the requested key. Notifications reread the event, manager and competition
definition after the award interpolation call, retaining that call's result.

Construction advances the low signed halfword year to the next even year,
including wraparound. Its object pointer is homed above the frame and reloaded
between writes and calls; these live reads cannot be cached across observers.
Configuration builds its deadline from the previous narrowed year, stores the
calendar result and returns one even when calendar allocation failed. The
constructor therefore still attempts the shared standings allocation on that
path. Assertion version getters are inlined by the reference; preserve their
call-site budget boundary rather than adding another dispatch.
Season rollover keeps the shared standings object and child-pointer array,
rereads the last-child index after each destructor, advances the stored year
by two and rebuilds the calendar through the live configuration slot.
Group creation skips the first four entrant slots, then copies four per group
through live table-pointer reads. Both phase builders retain the raw allocated
stage independently of its constructor's return value, and continue after a
null calendar. They free the temporary entrants and calendar before rereading
the stored child pointer. The knockout bracket preserves the original ordered
first/second-place reads; it does not sort the eight qualifiers again.

Event text dispatches on signed low bytes for the phase and event kind.
The detailed form forwards the original wide arguments and stack bytes.
The plain form selects the original template and reloads club and competition
names for the output annotations after formatting. The repeated equal branches
in the knockout text path consume the same CR and skip the duplicate body.

Final placement sorts a temporary entrant copy with the shared signed
reputation comparator. It publishes exactly sixteen ranks with bands
1, 2, 3, 4, 5, 9 and 13, and reloads the live standings table for each write.

Entrant selection keeps the seeded qualifiers in place and sorts only the
remaining eligible nations by signed reputation. The fallback scan caps the
pool at fifty. Four groups each draw one club from each of four pots. A draw
of an already selected slot consumes another sample. The cursor advances
before the table read and a wrap refills the salt from the shared RNG.

The daily update compares an unsigned year and a signed day, with the
low-byte mode controlling the date check. On the deadline it runs entrant
selection and publishes final placement through the live virtual slot before
creating the initial standings and three groups. It retains the original
failure handling, including proceeding after individual group failures and
skipping a second draw after the competition has started.

## OCEANIA_NATIONS.CPP

The 15 entries at `0x106e9940–0x106ebdd0` implement the Oceania Nations Cup.
The entrant selector deliberately keeps the original ten-slot pool caps and
untouched spare stack slots, then consumes three RNG-table draws around its
two external shuffle calls. Calendar stages are signed bytes; years are signed
halfwords. The event formatter's repeated equality branches at `0x106eaa10`
make the following duplicate text block unreachable; preserve its effective
message selection rather than treating it as a missing event case.

## INTER_AMER_CUP.CPP

The six entries at `0x106ebdd0–0x106eca50` implement the Inter-American Cup.
The selector uses continental champions when that continent has an active
nation or the cup year is 2001. Otherwise it scans clubs in database order,
stopping at the first club sentinel, with signed reputation thresholds above
1000 for North America and 5000 for South America, and samples one candidate.
The original first-continent empty-pool fallback writes the second entrant
slot, leaving the first untouched; the second selection can overwrite that
fallback. Missing direct champions return zero after reporting the error,
and both constructor and reset continue because they reject only negatives.
Calendar allocation failure likewise remains a null calendar with a successful
configuration result. No serialization is owned by this module.

`inter_amer_cup_native_constructor` checks full construction from the recorded
career against actual native services without a day import transcript. The
captured shared assertion flag is already zero, so the test starts a fresh
canary and requires it to remain set. As in the Polish Cup checker, real FSRef
outputs are validated against common native identities before supplying equal
host inputs to both children; every guest comparison byte remains checked.

Victor's retirement rule (2026-10-28, clarified 2026-12-17) uses the year
of the matches. The Mac calendar draws the tie in October of the object's
start year and sets both legs in the following January. The [season
rule](../native/engine/inter_amer_cup/season.hpp) therefore admits 1996/97
and 1997/98. A 1998/99 draw would create two 1999 fixtures.

The [binding](../native/inter_amer_cup_retirement.cpp) resolves the career's
last edition through the shared timeline. In a new world, `0x10345bb0`
scopes both of the factory's absent-competition decisions. The save loader
at `0x1034a8e4` restores legacy objects and statistics. The annual loop tests
the next edition before resetting the competition. Daily processing and the
sidebar use both the stored season and calendar row 2's changeover day, so
a dormant object cannot reopen the competition. The six reconstructed
entries retain their original behavior.
FIX_MAN's validated reader omits only pending games (home score -1) after
the last edition.
The object at cup+8 owns club/player statistics; it is not the pending-game
manager and must not be destroyed to cancel games.
The separate host-announcement iterator also skips future rows for this cup;
its mixed lists continue publishing news for other competitions.
Played results and historical editions retain the original reader/writer and
0x50-byte record format, including years loaded lazily. A save without a cup
archive may recreate a dormant object on load through the original constructor;
the daily and annual guards still prevent future editions. Creating a career
without this competition intentionally changes the original RNG trajectory.

## EURO_CHAMP_QUAL.CPP: European qualification

The historical initializer inserts its 220 fixtures in original order. Its two
assert expansions reload TOC strings and consequently have different return PCs
from the common assertion helper. The custom record stream keeps 80-byte records
and two scalar bytes; load reconstructs guest pointers from the stored IDs.

The private RNG helper retains wrapping 32-bit multiplication and signed
sampling. Its first wide-range reduction always lies in [-32768, 32768], so the
original's deeper inlined wide-range branches cannot run. The ordinary draw uses
nine groups and a permutation of the immutable indices 0..8. Detailed proofs and
per-entry evidence remain private; the structural inventory is
`tools/euro_champ_qual_audit.py`.

## MATCH_PL.CPP: player state and decisions

The audited module starts at `0x102238a0`, before the parameterized constructor
used by the older inferred inventory. Its default constructor preserves untouched
record bytes, saves registers below the unchanged stack pointer, and reloads
those slots on return. It reads the same floating constant twice; retaining both
loads also preserves the result when the supplied record aliases that storage.
Acquiring possession can first clear the acquiring player itself. Receiver
rewards and subsequent possession writes reload the match after external calls,
so a call that changes the match pointer must affect the later accesses.

Parameterized construction retains its incoming side for the final heading,
while kit selection rereads the live side. Its first post-power home/away
branch uses the already-computed condition field; an extra side read changes
observer-visible behavior. The final probability gate can leave the old
personality byte untouched. Legacy original construction must decline MATCH_PL
for the whole preparation parent, including its direct constructor call.

The match range sampler's nested wide arms are unreachable: after wrapping
the signed bound times ten to 32 bits, division by 65535 produces a correction
bound in [-32768,32768]. Attribute refresh likewise has only narrow draws after
its signed16 condition conversion. Preserve draw order, inclusive pool-end
checks and reseeding while replacing those unrolled arms with direct arithmetic.
PowerPC floating branches use `ble = !GT` and `bge = !LT`, including unordered
comparisons; an explicit `cror EQ,LT,EQ` has different NaN behavior.
Legacy original/profile switches must also decline the new module's hooks;
otherwise a takeover silently turns a reference run into another C++ run.

The recursive shot event at `0x102576e0` owns a 432-byte frame, all seven
child call sites and their continuations, and the common return. Both the
ordinary caller and the awarded-goal debugger use the same C++ phases. The
debugger observes the setup halfword and statistics word at their original
guest PCs, runs commentary to its exclusive stop, and resumes at score
publication. The module-wide original override and guest PC sampling still
select the generated shot body. The paired shot replay holds all other
routes constant and requires the original and C++ to consume the same number
of shot activations.

Primary action selection owns a guest linked list of player copies. The original
population query appends at most two candidates; normal destruction releases
payloads and nodes, clears the head, and retains count, tail and cursor fields.
Keep destruction explicit on normal exits. A nonzero floating sampling bound
can truncate to integer zero: its nontrapping modulo continuation can then make
the following range wide, even when the first range is provably narrow.

Pass completion keeps the action core's mutable flag in the caller's argument
slot, preserving the other bytes of that word. The two completion paths share
their ordered distance sampler without adding a guest frame; the defender's
two distance lookups remain fresh reads. In direct contests, the diagnostic
area test uses the initiating player's side with the opponent's coordinates.
Its final delay bound is `3 - (trait0 > draw0) - (trait1 > draw1)`, with signed
traits and signed remainders; both traits precede the first reseed and the
first draw precedes the second reseed.

The common ball-action core retains one guest activation across contests,
trajectory publication and commentary callbacks. Its weather adjustment
multiplies quality by the integer conversion of scaled quality, rather than
applying a linear scale. Disciplinary descriptors retain their inherited padding
bytes; their side byte belongs to the initiating player. A rejected opponent
still leaves the original signed rating arguments live before later reseeds.

Response and decision sampling can pass a nonzero floating bound that truncates
to integer zero. Their audited quotient-free divisions leave the dividend as
the residual, followed by the original sign correction; introducing a host
division error changes that continuation. Nested wide corrections also retain
the caller's incoming F1 until reseeding, where external code can observe it.

Keeper response captures its skill and attribute bound before the attribute
draw's refill callback, and captures the match's wait byte before that callback
as well. The subsequent waiting draw uses this saved byte even if the callback
changes the player's match pointer, wait byte, skill or reach. Reloading those
fields after the callback would change the original draw sequence and rating.

Action rating reads condition twice and narrows each converted value to a signed
halfword before multiplying. Its resulting fitness bound is always narrow;
the separate geometry and attribute samplers still require their wide paths.
It may replace the action byte before selecting output flags. Those flags are
written second-output first, including cases where a draw occurs between writes.

Shot selection retains its lateral coefficient across reseeding while recomputing
other live floating bounds. Its special distance adjustment rereads the action
after the power call, so a callback can change the subsequent divisor and event.
The final event table gives the lateral flag priority over distance; action 53
consumes another draw when neither flag is set. Caller outputs may alias each other,
player attributes or RNG storage, and retain the original write order.

Parameterized player setup consults the actor's old side until the name-copy
phase. Availability byte 2 changes the position but preserves the condition and
cached-role fields. The optional second eligibility-profile query runs only when
the first result is at least 3; unordered results skip it. Preference comparison
uses signed bytes, but the subsequent subtraction rereads the selected byte unsigned.
The following random preferences use bounds `35 - signed8(trait)` and
`60 - 2 * signed8(trait)`: zero consumes no second draw, and neither can reach
its wide sampler. Personality reputation is narrowed to a signed byte before
the power calculation; a missing competition descriptor replaces both the
fixture ID and its competition pointer, rereading the replacement ID after the write.

Periodic balance consumes its preliminary draw before checking the current balance,
queries the role afresh at each decision, and rereads counters after a reseed.
The keeper's three wide-sampler arms are unreachable: byte bounds are at most
65,025, and the signed-halfword clock gives `90 - trunc(time / 11)` within
`[-2888, 3068]`. Preserve the signed remainder and carry effects of the original
narrow paths. Midfield ratios use single-precision intermediate operations and
separately narrow each contribution to the balance threshold to a signed halfword.

Peer contacts update every matching contact-list record before deciding whether
to append; duplicate matches are observable. Incident responses also retain two
consecutive kind2 attempts, each consuming its own RNG draw. Request, effect and
announcement callbacks can change the match or choice byte, so later phases
reload those fields before applying their consequences.

## DISPUTE.CPP: dispute records and notifications

`dispute.dat` stores a byte-array length, the person flags, a sign-extended
16-bit list count as a word, then raw 20-byte records. Loads before version
`0x3e046` decline; a failed load retains partial allocations for the constructor
to clean up before building empty storage. The original can pass a null list to
append after allocation failure with populated input; the external append then
faults on its first list read. Caller-boundary evidence is recorded separately
from returned comparisons.

Daily expiration compares years unsigned and days signed. It excludes the final
person index (`id < count - 1`) and rereads the live list count after removal,
while still incrementing the iteration counter. Both original quirks remain.
The sampler's wrapped signed `bound * 10 / 65535` correction is always within
`[-32768,32768]`, so the original's deeper wide-range unrolling and recursive
call cannot execute. Headline rendering deliberately reads news slot six twice.

## NATION_AWARDS.CPP: national awards and monthly ratings

The base-class constructor, destructor, daily update and collection methods
precede the first source-pool reference. Three sort callbacks and a one-instruction
virtual method complete the 20-entry boundary. Selection retains the original
threshold relaxation, signed-byte age checks and cumulative count of rejected
older players across passes; it does not reset that count at each threshold.

Serialization calls each child award first, then writes one byte indicating
monthly-rating storage, followed by that external object's existing stream.
Loading invokes the virtual reset before reading the flag. A failed monthly
object allocation still returns success with a null pointer, as the original
does. The global selector also retains its allocation when no candidate survives
the initial scan. Neither quirk is silently changed by reconstruction.

## FIFA_RANKINGS.CPP: international ranking points and history

The 15 original entries (0x104866f0–0x10487ff0, 1,575 indexed instructions)
use 44-byte nation rows and six-byte match records. `fifa_rankings_*` owns
match points, expiry, six-year weighting, sorted queries and persistence;
owned calls are direct C++ and both qsort transition vectors remain original.
The original counts some histories with signed bytes, clamps goals only above
five, applies asymmetric category bonuses, and rounds at individual PowerPC
single/double operations. These rules are retained explicitly.

The save stream contains all 44-byte rows (including original pointer bytes),
then each row's live 16-bit count and match bytes, the founding-month byte and
eight date bytes. Loading replaces the serialized pointer and sets capacity
to the live count. Failed IO preserves transferred prefixes; the original
load/save assertions leave the stream open, as in the original. Append retains
the original unchecked allocation result.

## INTERNATIONAL_AWARDS.CPP: six international prizes

The three entries (0x10440620–0x10440c70, 397 indexed instructions) share
a derived award-manager vtable. Its constructor retains the original virtual
initialization boundary and existing base-class load service. Initialization
keeps six pointer slots even when a child allocation fails; only successful
allocations consume award ordinals, and only the array failure reports an
assertion. The first award receives a stack-resident age/date restriction.

The annual method skips 2001, then checks 6 May, 6 June and 16 June using the
existing zero-based calendar constructor. It compares years unsigned and days
signed. Publication retains the ratings pointer across related calls while
reloading the live award array between them. Serialization, selection, ranking
and publication services belong to the already separate NATION_AWARDS module.

## STAFF_RECORDS.CPP histories and manager standings

The [41 entries](../native/compat/staff_records/entries.inc) maintain two
linked history files and a table of 220-byte manager records. The event
mask selects four ranges of 50 codes. A zero mask accepts every event,
including numbers above 199. The [file checks](../Tests/staff_records/world.cpp)
exercise the byte offsets on temporary files, including the player with
key zero. A save from before the extra monthly field supplies 216 bytes
of each manager record. The [reader](../native/compat/staff_records/archive.hpp) initializes
the last four bytes separately for every such row.

The [result calculation](../native/compat/staff_records/result.hpp) adds
each manager's own score to the calendar year and the month. The last
two away paths reuse the home operand for the club season or international
season. With no home manager the earlier value in the same register can
survive. At Derby, Arsenal won 3–0 and earned 1944. Their manager's
season score went from 558 to 694 with Derby's 136. The national Hall of
Fame receives that season value. The world table uses the calendar year.

The monthly award uses positive monthly league points and accepts a
two-week appointment. The annual list requires more than 28 weeks and a
game played. It sorts the eligible rows through the descriptor at
0x108b9244. The [season scans](../native/compat/staff_records/calendar.hpp)
skip runs of other countries only while the mapping stays readable without
observers. The next call can change the count or the table.

A league title uses the truncated product of 0.33 and the match count
as a strict threshold for the larger player award. With 38 games, 13
appearances earn it and 12 fall into the smaller award. In a cup final
even unused substitutes on the sheet can receive a title. The club bonus
and the manager bonus take different routes through the match report.
See the [gameplay roadmap](../TASKS.md) for the two score discrepancies.
Use `CM_AOT_STAFF_RECORDS_ORIGINAL=1` to select the generated family.

## The shared award class

The [six entries](../native/compat/award_base/entries.inc) between
0x10435ba0 and 0x10436080 share a vtable and a numeric pool. The source
filename is unknown. Monthly, annual and team awards supply all eleven
direct calls. The [base object](../native/compat/award_base/lifecycle.hpp)
stores both weights and a byte selecting the recipient type. A competition
key of -1 means no competition. The three empty virtual methods preserve
the incoming registers.

For game-range inputs the [player adjustment](../native/compat/award_base/reputation.hpp)
adds 10% of the local weight to current reputation and 5% of the global
weight to world reputation. The home increase is 10% of the local weight
when the player's first nationality matches the club country. Otherwise
it is 2.5% of the sum. Results are truncated, stored as signed shorts and
capped at 10000. The current and world floors are the respective weights.
The home floor is the local weight for a match, or the sum of the two
individually truncated halves otherwise. The recruitment service receives
the player after these changes when it is present.

Managers receive the floors directly. With a club, the board value rises
by 1000 and ends between 6500 and 10000. The [English league test](../Tests/award_base/league.hpp)
follows the real award with controlled scores, appointments and starting
values. The reputation floors fall for second and third, while the same
board adjustment applies to all three. A separate review checks for the
first read of the appointment date around the 4275 cutoff.
Use `CM_AOT_AWARD_BASE_ORIGINAL=1` to select all six generated entries.

## TEAM_AWARD.CPP selection, team history and news

The [fifteen entries](../native/compat/team_award/entries.inc) cover the
team object, four formations, nominations, registration, news and display.
The [selector](../native/compat/team_award/selection.hpp) tries vacant
positions first and can move a single incumbent to make room. A second
nomination can improve a player's rating but leaves his club, number and
position unchanged. The masks used to place players and the formation
passed to the display have separate checks.

The [archive](../native/compat/team_award/archive.hpp) writes 597 bytes
in five operations. These carry the date field, all twenty places with
dates, count and padding, the bench size and two offsets. The constructor
sets up the position masks even on reload. A short read can leave some
fields restored. A complete pending team joins the historical list when
it is queried. Registration itself can write an incomplete team.

The [league fixture](../Tests/team_award/midfield.hpp) follows eighteen
players from the unsorted table through eligibility, selection and both
files. The [world checks](../Tests/team_award/world.cpp) also compare
compressed reloads, reputation, news and links. Starters receive individual
records. Reserves can feature in the news. A club key of zero survives in
the team history but becomes a missing club in the individual record.
Use `CM_AOT_TEAM_AWARD_ORIGINAL=1` to select all fifteen generated entries.

## YEAR_AWARD.CPP annual results and news

The [nine entries](../native/compat/year_award/entries.inc) receive a
podium from seven national award call sites. [Registration](../native/compat/year_award/podium.hpp)
appends a 76-byte row before optional publication, then applies the two
adjustments and registers each nonnegative staff key. The multipliers
are 1, 0.75 and 0.5, with truncation toward zero before the base call.
The individual history records include year, season span and rank.

The [archive](../native/compat/year_award/archive.hpp) stores two
four-byte offsets followed by the optional shortlist. Its configuration
comes from the caller. A failed read can leave a partial offset pair
even when construction continues with a new list. The virtual method
at offset 0x10 returns without inspecting its arguments.

The [world check](../Tests/year_award/world.cpp) compares both disk
histories, two years of results, compressed reloads and the inbox.
A first-name index divisible by ten, a nonzero staff field, a special
story type or the featured award selects a short article. Third place
can still have a link and a record even when absent from the text.
Use `CM_AOT_YEAR_AWARD_ORIGINAL=1` to select all nine generated entries.

## MONTH_AWARD.CPP monthly winners and news

The [nine entries](../native/compat/month_award/entries.inc) cover a
calendar, a fixed-size archive, selection, registration, publication and
both news formats. The 180-byte object holds 12 slots and a signed count.
The archive transfers 12 complete 12-byte slots, including padding, then
one count byte. Rollover visits active slots and increments each stored
year once when the first year differs. Registration searches all 12 dates.

The [selector](../native/compat/month_award/publication.hpp) forwards
the age limit to the rating table. The English and German young-player
calls pass 20, the Australian call passes 21. The English manager
award comes from a separate lookup. Registration writes the IDs,
invokes the base award adjustment for a nonnegative winner, sends a
type-27 news item and reloads the IDs for staff history. Reading an item
reuses the stored variation. Player links require matching name indices.

The [world check](../Tests/month_award/world.cpp) puts a captured
human manager in the candidate division on independent copies. It
checks the actual inbox, five link destinations per rendering, random
state, temporary disk records and compressed calendar round trips. The
two-game tie can put the lower average in both the news and the file.
Three appearances restore the expected order. No rule changed.
Use `CM_AOT_MONTH_AWARD_ORIGINAL=1` to select all nine generated entries.

## MONTH_RATINGS.CPP monthly award histories

The [nine routines](../native/compat/month_ratings/entries.inc) include
the table destructor, the player selector and its sort callback. The
[monthly scan](../native/compat/month_ratings/ratings.hpp) includes
reserves whose entry minute differs from -1. It records the division
and age only at the first appearance of the month. A restricted selection
checks the stored division and the current club again.

The [comparison](../native/compat/month_ratings/selection.hpp) groups
players below three appearances as equals. It compares the others by
descending single-precision average. Selection sorts once, then drops the
minimum from three through zero. When an age limit applies, the counter
of older candidates survives every pass. The [world check](../Tests/month_ratings/world.cpp)
pins the resulting order changes and the age and division filters.

A save contains the count, 12 bytes per row, a month byte and a year
halfword. Loading can leave partial state. Only a write or growth failure
clears the game's running flag here. Select the generated family with
`CM_AOT_MONTH_RATINGS_ORIGINAL=1`.

## YEAR_RATINGS.CPP annual histories and selections

Eight of the [sixteen entries](../native/compat/year_ratings/entries.inc)
maintain both tables used by the award manager. Its two filters are transition
vectors. The [match scan](../native/compat/year_ratings/ratings.hpp)
visits twenty rows per side and only calls the filter for the first eleven,
even if a later row has an entry minute and a rating. A missing assignment
with an indexed competition preserves the caller's r28 as the weight.
The three scores are truncated to signed bytes before accumulation.

A [save](../native/compat/year_ratings/archive.hpp) contains a four-byte
count followed by that many 24-byte rows, including their padding.
The manager supplies the reset day again on load. The date check compares
an unsigned stored day with the signed current day and requires equality.
Reallocation failure publishes the new capacity and clears the pointer
before issuing the alert. The [world check](../Tests/year_ratings/world.cpp)
covers the compressed round trip, first append after reload and date reset.

The two [selectors](../native/compat/year_ratings/selection.hpp) sort the
table once and retry with a minimum of 25, 20, 15, 10 and 5 appearances.
The country selector starts at 15 for 2001 with a reset day above 360.
It combines a saved nationality with the current club, division and age.
The other selector checks continent, position and an optional list of
earlier winners. Both compare row addresses against the entire requested
output, including unused slots. The [French calendar](../Tests/year_ratings/french_calendar.hpp)
test follows reused slots through four elections to news and both histories.

The six callbacks rank the three accumulated scores, two weighted attacking
scores and card points. All sort players below three appearances behind
the others and treat two such players as equal. The [average calculation](../native/compat/runtime/award_ranking.hpp)
is shared with the monthly table. Each family retains its own transition
vectors, constants and caller state. Use `CM_AOT_YEAR_RATINGS_ORIGINAL=1`
to select all sixteen generated entries.

## AWARD_SCREENS.CPP: history and ballots

The [history and nominee callbacks](../native/compat/award_screens/entries.inc)
share a control index of -1 for commands posted by the active manager. A
competition switch keeps the ordinal within the current run of awards when
the destination has that many, otherwise it takes the first prize. Missing
nominees consume a ballot position but no display row. Inspecting a nominee
stages the ballot context, leaving the vote itself untouched.

The [team history walker](../native/compat/award_screens/team.hpp) compares
a signed byte against a full page index. The [archive test](../Tests/award_screens/world.cpp)
stops both routes after 301 reads on page 128, including 172 reads past the
last team. Keep this bounded case separate from completed returns.

## AWARD_MANAGER.CPP: award groups, histories and news

The 21 manager entries (0x10436080–0x10437cc0) include two predicates
registered by transition vector. The preceding reusable base-award class
has a separate vtable and numeric pool, with no source filename established.
Group construction retains all 29 slots and chooses legacy variants from
the original sentinels. The save and load operations keep the same shared
stream, visiting groups in slot order and then the two histories.

The volume check copies an odd-byte template whose trailing NUL is read
from the guest stack beyond the copied bytes. The ballot context accepts
index 16, which reaches the notification count field. Both behaviors are
preserved as observed in the original.

## AWARD_SHORTLIST.CPP: candidates, ballots and voting

The fourteen entries include three sort callbacks and stop before Belgium's
default constructor at 0x10439fe0. The persisted stream is a four-byte
count/capacity header, sixteen-byte candidates, sixteen two-byte ballots and
an eight-byte date. Eligibility's two regional cases compare the regional ID
against the country field at +0x30, then test +0x34 for the -1 sentinel;
publication and automatic voting filter regions against +0x34 instead.
Preserve that original asymmetry. Automatic voting's signed sixteen-bit prefix
cannot reach its inlined wide random arms. The public sampler's first wide
reduction wraps bound*10 to signed32 before division by 65535; its result is
within [-32768,32768], excluding all deeper wide unrolls and recursion.

## SIPRINT.CPP: printing compatibility

The printer owns a 16-byte guest record: signed availability byte, resource-file
reference at +2, saved port at +4, session at +8 and page format at +12. The
static initializer registers its destructor; resource-file guards and filesystem
templates following that initializer belong to separate dependencies. Page
formats remain opaque `PFor`/1000 resource handles managed by the original
Printing Manager calls. Preserve the original calls that pass the address of
the session field to `PMRelease`, and its absolute line-index vertical positions
across page breaks. The zero lines-per-page remainder follows the generator
proof at `0x1074d174`; no replacement page-layout policy is introduced. Those
absolute positions put every line past the first page off the sheet (on a
QuickDraw port they would be clipped), so the host bridge subtracts the earlier
pages' length when drawing; the routine and the memory it reads are unchanged.

## DB_FILES.CPP: database tables on disk

Eighteen tables, each with a loader, and all but `oldstaff` with a saver; every
loader has a conversion from packed Windows records (little-endian, no padding) to
the Mac layout. Clubs, non-players, players and club competitions also read
version 1 files field by field. `oldstaff`'s loader keeps its values in other
registers and reads the version later, so it has its own register map.

A file ending in `0xf1fffff1` holds Mac records and is read whole. Otherwise the
loader looks for a converted `<name> <header>.dam` in `CM3_DATA`, and failing that
converts the file and writes that copy with the marker. A nonzero flag byte in `r4`
selects the pack-file stream routines and skips the marker test. The version 1
readers always read the original file, leaving an open `.dam` unclosed and a
conversion buffer unfreed. Clubs repair a zero at `+0x1ec` to 1 on every
current-version load, and the version 1 reader stores it times 500. `convert_staff`
copies byte `+0x6d` and then clears it. These are the original's behaviour.

The double-swapping conversions (continents, nations, cities) set r6-r8 before the
loop, so an empty table still leaves them. Their stack frames hold the last record's
doubles, unswapped and swapped. After a failed allocation the original calls `exit`
and has code to continue, which only the fixture's returning `exit` stub reaches.

## AWOL.CPP: staff absence records and the daily review

`AWOL.CPP` owns 21 entries / 6,958 indexed instructions between 0x100031b0 and
0x10009ef0 (`tools/awol_audit.py`), with 49 incoming calls, 48 calls between
entries and no callback vectors or computed transfers. `awol_adapter` replaces
the older `awol_records` builder owner in normal generation; those files stay
as reference tooling only.

The inline random draw appears at 31 sites with an arm for bounds beyond 65535
in size. Every bound there is a sign-extended byte or halfword, or a byte plus
ten (pinned by a test), so the C++ has no such arm, and nothing can reach
`sample` (0x10006080) in play; it is still rewritten and checked as an entry.
Quirks worth knowing: `construct` frees only the flags and the first list after
a failed load; removals XOR the flag bit behind a test of `flag | bit` that is
never zero; `remove_secondary_item` toggles bit 1 for any nonzero flag byte;
`training_event` reads the staff id again after its calls, so a callee changing
it changes which record is written; `fitness_event` retries forever when no
reporter exists and no word gives grade 0, as the original does; `notify` and
`register_absence` read through the club unguarded, so a callee clearing it is a
guest fault in both. The fixture's scripted services never see leaf routines
(0x10738c00, 0x10775550, 0x10768810, 0x1037fa70): `run_until` runs those before
the probe, so a case steers them through the memory they read.


## BRA_REG_CENTRAL.CPP: Brazilian Central regional championship

The 14 entries at 0x106d73f0–0x106d9170 (1,862 indexed instructions) live in
`native/bra_reg_central_*`; `tools/bra_reg_central_audit.py` pins them. A
15-club league of 15 rounds is followed by an eight-club knockout: the first
stage advance copies league rows 0, 7, 2, 5, 6, 1, 4, 3 into the bracket. Unlike
the English modules, destruction releases the stage array even when null and
keeps the pointer. No existing capture reaches these routines (63 censused), so
`bra_reg_central_career_state` builds the competition on a real career's
database. That check runs the real club scan, RNG, calendars and knockout record;
it scripts club history, the fixture builder, the saved-competition load and the
season route because they stop at file or dialog imports, so those calls have
their arguments compared but not their effects. Fixture slots and base-class news
are covered by fixtures only.

## BRA_REG_GAUCHO.CPP: league and knockout

The 14 entries build a 17-club league followed by a four-club knockout. The
semifinal seeds use league rows 0, 3, 1, 2. The season rollover destroys the
old knockout and reuses the stage pointer array. Both third and fourth
positions receive seed 3 in the fixture list. Calendar stage -1 supplies the
league schedule and stage 0 supplies the semifinal and final.

## BRA_REG_PARANA.CPP: two turns and an optional final

The 16 entries at 0x106f6a80–0x106f8d30 implement the 12-club Paraná
championship. Calendar stage -1 supplies 22 league rounds; stage 2 supplies a
two-leg final. Fixture round indices below 11 select the first turn, then the
second. Forwarding a fixture temporarily clears the parent's fixture pointer
and restores it after the turn callback. Equal turn winners reduce the stage
count to two, mark the title directly, and leave the original eight-byte
finalists allocation unreleased. These original behaviors are preserved.
The module owns no serialization routine; loading remains in the shared
competition service. Its checker scripts external competition/news boundaries
and also exercises the real date helpers.

## CUP_STAGE.CPP: knockout-stage records and draws

The eight entries cover construction, allocation for load, destruction, entrant
initialization, binary load/save, draw links and the stage-local RNG. The loader
deliberately tests the preceding round read's return value again after reading
entrants; the original does not test the entrant read's return value there.
Saving temporarily replaces club pointers with their database indices and
restores them afterward. Draw links fill the home feed before the away feed;
the host-country swap and RNG consumption retain that order.

`cm-cup-stage-checks` compares every entry against separately generated original
bodies, including partial IO and fatal assertion exits. Its `--production` mode
uses the normal hooks with a memory observer and no instruction budget for owned
code; only the base constructor, CFM trampoline and version-text leaf receive
an external instruction allowance. `CM_CUP_STAGE_ORIGINAL=1` retains the original
route for paired replays and the `--original-control` negative check.

## EUROPEAN_CUP.CPP: the Champions League

The 23 entries at 0x104e9fb0–0x104ef380 (5,320 indexed instructions) live in
`native/european_cup_*`; `tools/european_cup_audit.py` pins them. Thirteen stages:
stage -1 is qualifying, 0–7 and 8–11 the two group phases, 12 the knockout. The
first draw builds 32 pots from the 16 seeds plus qualifiers with status 1, pairs
same-nation clubs and swaps within each half of the draw to separate nations. The
second draw retries itself up to 20 times, then fills any free seat. Group draws
hand qualifiers with status 2 and third-placed clubs to the UEFA Cup object.
Quirks: `collect_qualifiers` reads before the entrants table when the count is 0,
and an allocation failure in a draw carries on through null, so the checker maps
page zero. The first draw's wide-range sample can't run (the bound is a sum of two
signed bytes), so `random_below` is reached only by synthetic calls. In the
checker, `check-%m.profraw` lets forked children merge coverage into one small
file, where `%p` would expand before fork and overwrite.

## UTILS.CPP: text, path and file helpers

The 23 entries at 0x10745e00–0x107475ac (1,488 indexed instructions) live in
`native/utils_*`; `tools/utils_audit.py` pins them. 0x107474a0, which seeds the RNG
and draws the sample-pool cursor and salt, stays routed through
`try_modern_rng_core` for its diagnostics and calls `utils::initialize_random`.
`rng_core_checks` pins the order of every access and the whole register file
there, so that routine writes its prologue by hand instead of using `Frame`.

Quirks worth knowing: `usable_path` never fails on a nonempty string, because its
handle stub 0x10739870 always returns 0x1e. `environment_directory` maps
CM3_TACTICS to `data`, and `-ignoreenv` in the command line skips `getenv`.
`short_name` drops spaces only once a name reaches 31 characters, and then keeps 22
characters plus the name's last eight. In `read_line` a `#` starts a comment
anywhere, also inside a line, whose text then continues on the next line; byte 0xff
reads as end of file. `copy_file` retries a failed 256-byte allocation forever, and
a read returning nothing before the recorded size spins forever. `delete_temporary_files`
lists 100 names at a time and searches again after a full listing.

## FILE_SCREENS.CPP: the file browser, save information and message boxes

The 11 entries at 0x100edf20–0x100f0ff4 (3,109 indexed instructions) live in
`native/file_screens_*`; `tools/file_screens_audit.py` pins them. 0x100f05a0, the game's
message box, has 216 callers. 0x100f1000 and 0x100f1010 sit right after the module but
belong to FINANCE.CPP, the only code reading their vectors.

Quirks worth knowing: a save from before 0x3e023 closes `general.dat` twice in the file
dialog's Info path. The summary screen reads 0xf70 bytes below version 0x3e027 and zeroes
the saved-time field, which it then still displays. Its Addictedness row appears only in
language 0 and past a full day of play. Play time accumulates in `fill_save_summary` by
wall clock, without checking for wrap. The action handlers' sign mask after 0x102a83a0
leaves r3 unchanged, so the C++ omits it.

`cm-file-screens-checks` has a second pass from `ui/game-save/initial.snapshot`: the real screen
manager, controls and text run, with only files, the clock and the error dialog scripted. The
snapshot starts with no group current (16), so the pass makes group 0 current. A screen already
in the history refuses to open again in the real manager, which is how it reaches the openers'
refused branches. The checker's scratch memory must stay off 0x60000000, the game's real heap there.

Its real-save cases read a copy of the reference save through the native file services. The native
FSRef holds the host's process id at +0xc, and `native/file_reference_bridge.cpp` copies it onto the
guest's stack, so two runs of the original differ in those bytes. The checker replaces that exact value
with a marker in the five slots these screens leave it in, so its presence is still compared. The system's file services don't survive a fork after
the parent has used them, so anything reading files in the checker's own process must run last.

`.local/benchmarks/ui/save-info` is the capture for the save information screen, recorded with
`tools/game_driver.py` on a copy of the reference save: load dialog, pick a file, Info, Ok, twice, cancel.

## WEATHER.CPP: the match-day weather, the set-up, the texts and the news (2026-12-04, blocks 6 and 7 of the match readers: 16 of 16)

The unit holds a table of 0x6e-byte regions (four seasons of 0x13 bytes: a start day, then thresholds for the sky, the precipitation and the
temperature's zone), one 4-byte state per club-or-region slot, and the region count (`native/weather.hpp` names them). Five of its sixteen
routines are C++ (`weather_daily.cpp`, `weather_fixture.cpp`, `weather_postpone.cpp`): the daily drift 0x10433080 (each state's bytes 0-2 move
by half of their sum with a draw below 100 and stay within 0..100; byte 3 is redrawn below 3 one day in ten), the weather of a fixture 0x10433410
(four bytes: sky, precipitation, temperature, wind; the locator is the stadium's, else the home club's stadium's, else its nation's; the region its
index names, else the owner's locator's, else the first; the season by the day), the zone value 0x104339b0 (the day times the zone modulo a zone
constant, then 0.8 of it from 10 for category-2 fixtures), the postponement decision 0x10433da0 (0, 5, 6, 9 or 0x12) and the pitch code 0x10434ad0.
The other eleven (constructor and destructor, the file parse, the texts and the news) are block 7, below. Callers still reach the sixteen through the
dispatcher (game_unit, match_eng_setup_run, match_stats_record and the news delegates call them with `c.call`); the C++ here calls its own routines typed.

What the equivalence needed beyond the listing:
- **Stack contract** (`tools/stack_contract.py module WEATHER.CPP`, ref-week): the unit's three readers all read the fixture row's halfword +0x2a (0x1043355c,
  0x104339bc) or byte +0x3f (0x10433b18) in a caller's frame, bytes QSORT4X left; no routine of the unit leaves bytes a reader reads. They are
  kept by reading the guest bytes at the same addresses, also when the fixture is null (address 0x3f, and 0x1c in 0x10433410). The postponement
  decision keeps the weather's four bytes at sp+0x38 of its own 0x60-byte frame as a guest buffer (the callee writes through the pointer and, with no
  regions, writes nothing, so the bytes are read as they lie). The frames keep the original's sizes and save images; every other local is native.
- **Registers the callers read.** `tools/register_contract.py --after`: the daily drift's caller reads r5-r10, the weather of a fixture's and the pitch code's
  r6-r10 (all through the screens' text routines and a string copy that reach imports, so the tool counts them as read); the zone value's and the
  postponement's callers read r3 only. So the drift leaves r5-r7 from the last slot's last draws (the cursor or the 0x55555556 product, the sum, the old byte),
  the weather of a fixture leaves r6 (the locator, then the state byte), r7 (the zone value's callee's value), and with a locator r8-r10 (the
  season's offset, the precipitation byte), the pitch code r6-r9 (the salt, the first word, the precipitation byte, the word +0xc). `volatile_read` masks
  0x7e, 0x7c, 0x7c; the zone value and the postponement are `volatile_free`.
- **Imports and callees observe r13-r31.** The pool's refill and KEY_NATION/FINANCE are called with the original's r20-r31 / r24-r31 (r26 is the nation table until
  the finance object replaces it).
- The unit inlines the pooled generator (the cursor moves two bytes, the salt is renewed past the end); a draw is tested for divisibility, a signed sum
  (the compiler's multiply-and-subtract and shifted forms are exact for it).
- The fixture row of the first postponement call in ref-week is not a match of its home club's league (its competition word differs from the club's):
  cases make it one.
- The daily drift is called in place by the C++ game_unit, so `--snapshot-at 0x10433080#1` sees no dispatch once the hook is in: the state is cut with
  `CM_WEATHER_ORIGINAL=1`.

Checks: `cm-match-readers-checks` on `weather_postpone` (0x10433da0#1: 693 + 3,193 + 1,298 + 7,323 + 6,007 cases for the five) and `weather_drift`
(0x10433080#1, 693): the drift over the real table and short tables at every place of the pool, every byte against the draw's remainder, the
conversion's saturation; the weather of a fixture over every source of the locator, every region index and owner chain, the four seasons' starts in any
order, structured thresholds checked against a model; the zone over every arm, day and category; the pitch code over every precipitation type, temperature,
size, protection and salt; the postponement over each gate, nation season, finance answer and weather branch with every code reached (play, 5, 6, 9, 0x12).
Mutated runs, call trace with argument masks, the production proof and the negative control pass; the checker's C++ coverage (sanitizers on) is 100% of lines,
regions and branches of the three files. ref-week relaxed `--check-routines` on every call (7, 808, 453, 404; the zone value is in place):
0 differences; `replay_sweep pair CM_WEATHER_ORIGINAL --relaxed` MATCH. Not verified: the match the human watches (no capture), the null-fixture reads (the
harness maps no null page, so those cases fault alike on both sides: `--null-page` is not part of the tests).

### WEATHER.CPP, the set-up, the texts and the news (2026-12-04, block 7: the unit's other eleven routines)

`native/weather_setup.cpp` (the constructor 0x10432540, the destructor 0x10432690, the file load 0x10432710 and its two parsers 0x10432d90 and 0x10432ea0),
`weather_texts.cpp` (the weather text 0x10433b80, the condition text 0x10434eb0, the two news item texts 0x10435100 and 0x10435520: one body over a
`NewsTextLayout` per routine, because they differ in registers, return addresses and the order of the bit tests) and `weather_news.cpp` (the postponement
posters 0x10434fd0 and 0x104353f0, one body shifted by 0x420 bytes). The file is `Data/weather.cfg` (pool +0x37, +0x40): a region count, then per region a line
"id name" and four "NAME: day, W.. x5, P.. x5, H.. x7" lines (the unit's pool holds the scan formats), read by the game's line reader (tab, CR and space skipped
before a line has a character, '#' to the end of the line, LF ends a line). A season is stored as a day halfword and seventeen bytes; the initial states draw
seven samples per slot (bytes 0-2: half of the two draws' remainders below 100, truncated toward zero; byte 3: one draw modulo 3). The result byte 0 the texts
switch on is the wind form (0 none, 1..4 Breezy..Gale), byte 1 the precipitation (jump table of ten: 4 is the invalid form), byte 2 the temperature: the names
`sky` and `wind` in `weather.hpp` are inferred from the thresholds and are the wrong way round for the texts.

What the equivalence needed beyond the listing:
- **No capture reaches any of the eleven** (`replay_sweep census`, and `cm-world-replay --relax --census` on ref-week, derby-squad: 0; multi-week and
  derby-from-table fail before they could), so the stack contract of this block comes from no capture. Each frame keeps the original's size and save image;
  everything a callee reads or writes through a pointer is guest memory at the original's offset: the scan's thirteen stack words and nineteen outputs in the season
  parser (sp+0x38.. and 0x70..0xe0), the line buffers, the FSSpec and the name in the constructor, the wind, precipitation and scratch buffers of the weather text
  (sp+0x420, 0x22c, 0x38) and the copy's three stack words in the news texts, the news item at sp+0x40 of the posters. The weather text tests the wind text's first
  byte also when no arm wrote it (an invalid wind byte), so a stale byte there is read where the original reads it.
- **The constructor's name walk** is the MATCH_STATS one: the two pascal strings (TOC -0x4a94, -0x4a90: 15 and 16 characters) are copied into the frame and the
  second's copy is walked to its first zero byte; it has sixteen characters and the byte after the copy (sp+0x59) was never written, so the walk and r26 follow the
  stack's leftover. The cases poke that byte; the model of the name and of r26 reads the pool's bytes.
- **Registers the callers read**: the constructor's callers read r5-r10 (`volatile_read` 0x7e), and what they see is what the load's last callee, the file's close,
  passes on: r4-r6 are the last slot's byte 3 remainder, the high word of the division by 3's product and the sum (the load sets them, which the first run of the
  family's constructor case caught); the region parser's caller (the load) reads r3 and r7-r10 (0x78), the weather text's callers r6-r10 (0x7c); the others'
  callers read nothing. The calls that take arguments past r3 (the text object's append reads r6, which holds the club's record) are set as the original does: the
  call trace compared them. The load's r18-r31 at each call (r20 the last remainder, r27-r29 the division constants once the regions are read) and the
  constructor's r26-r31 are the original's.
- **Checker environment.** The generated original reaches the file spec glue by import name only (`Case::import_service`); the game's own `fgetc` and line reader run
  for real over a FILE record the case builds in scratch (mode bits that make it readable, the buffer, the count, the error flag set so that the buffer's end reads as
  end of file; the stream routines 0x1077fa50 and 0x10775ad0 need nothing else). A failure reports and exits: the harness ends a run at the exit with no
  expectation, so the load's cases end at the report's dialog (`Case::exits` on 0x10769b60) where the expectation reads the recorded report (its line) and the file
  layer's calls, and a second flavour of each failure runs on to the exit for the call trace. The array allocator answers null for a size of zero, so a count or a
  number of slots of zero is an allocation failure. The call trace and the mutations sample the first cases of an entry: the cases are ordered so that those reach every
  call site (the failures and the pool refills first, a head of weather texts covering each arm).

Checks: `cm-match-readers-checks` on `weather_postpone` (CM_WEATHER_CFG names a copy of the game's weather file under `.local/benchmarks/world/`): 3,005 cases for the
eleven (constructor 10, destructor 60, load 69, region 63, season 238, weather text 1,743, condition text 282, the news texts 204 each, the posters 66 each), each
outcome class reached. The expectations are independent of the rewrite: the data lines of the real file by a host model of the line reader (a char machine from its
listing), host sscanf over the unit's own formats for every line (all 4 x 44 real season lines, every cut of a line, a missing colon or comma, letters, extra fields,
a null file), the region table and the initial states from a model of the draws (controlled samples, negative sums with a negative salt cell, the pool refilled at each
draw), the constructor's spec names and r26 against a model of the stack's leftover walk, every precipitation, wind, temperature and condition byte against literal texts
rendered by a host formatter, and the news calls (type, the four fields, the filing under both clubs, the copy's format and arguments over the clubs' and players'
records, the text object's calls) against the listing; real flavours run the game's own library and news routines on both sides. Mutated runs, the call trace with
argument masks (131 sites, 0 findings: the trace found two real defects while the block was written, a wrong return address and a missing r6), the production proof
(35 entries) and the negative controls pass. Dispatched call sites never seen: the file-spec glue (one side only), the destructor's two `free` calls (in place on both
sides), and the five `close` calls after an exit (the game's exit never returns). Coverage build: 100% of lines of `weather_texts.cpp` and `weather_news.cpp`, 98.6% of
`weather_setup.cpp` (the three lines are that `close` after the exit); the three branches missed are the same dead arm, the last result normalised to 0/1 after the
four season parsers all answered non-zero, and the end of the news text's choice loop, whose last row always ends it. ref-week: `replay_sweep pair CM_WEATHER_ORIGINAL
--relaxed` MATCH. Not verified: the real file layer, the real text object and the callers' own typed calls (the news delegates and the generated callers reach these
through the dispatcher or in place); the match debugger's world (`match_debugger_factory` builds the weather object with the original constructor).

## MATCH_EVENTS.CPP

The audit attributes 21 starts to `0x101fee90..0x102065e0`. The catalog
cleanup at `0x101fee90` uses the loader's private slots and retains its
`MATCH_ENG` hook. Count it once. The two actor and side helpers in the event
reference are outside that source range and keep their own engine hooks.
Seven emission owners share typed rules under `engine/match`. The adapters
re-read live weights and history bounds and preserve writes made before
faults. Check `match_event_component_equivalence` for ordered access and
dependency traces, and `match_event_production` for the composed emitter.

Playback and naming have seven additional owners. A separator can keep the
same packet active for multiple lines. The queue rereads the variant and
text pointer after string calls, and a sound can change handles between
the busy check and release. `match_commentary_equivalence` isolates each
original body, including calls into other commentary routines.
`match_commentary_routes` covers the original call sites with controlled
services and `match_commentary_world` runs the normal callees on a saved
match with a fixed clock and missing sound resources.

The last two commentary owners share the part and token rules in
`engine/match/expansion.hpp`. Reports clamp a high variant in the packet
and write to the shared text buffer. Live captions reread the selected
line after the colour call, fit it to the available width and timestamp the
sound channel. A positive part skips the sample. Both consumers honor the
writable branch tables. A wrapping signed cursor on malformed text polls
the execution budget in the native scan. Ordinary text can be copied in
bounded runs only when the mapped spans are disjoint and unobserved.

Catalog rows borrow the shared default table. Only private tables own the
live and history strings. Cleanup reloads the slot between frees and the
signed count after each pair, then frees the table even with a negative
count. The final register restore leaves the effective address at the
caller's stack pointer. The populated-catalog check runs cleanup twice.

Each match archive uses two files with a version, serial and signed match
count followed by 20-byte packets. A count of 2,500 fills a file. A
missing serial takes precedence over the oldest serial. Any nonzero item
transfer succeeds. The writer updates the header even after zero items and
the reader reloads the descriptor count after a short read. An invalid
version leaves the reader's handle open. The writer closes it.
`match_commentary_storage` compares actual private files and then checks
the full image with identical OS replies because FSRefs vary across files.

The queue constructor borrows the shared empty string and resets 16 sound
channels after loading the catalog. A language change frees the old tables.
The parser checks the previous event when the next header arrives. The
last event has no such check. A missing report is valid. The 677 rows use
inverse frequencies with a wrapping 32-bit scale and signed 16-bit stores.
The original divide-by-zero stop survives. The three switch tables are
pinned in the audit. If a write redirects a branch outside its known arms,
execution continues from that address with the existing frame.
`match_commentary_catalog` loads a private CR-delimited file and repeats
the call from the match setup site with the catalog already loaded.

## MATCH_ENG.CPP: the match object and its tick

`CM3_MATCH_ENGINE`, 235 hooks at `0x101d16a0..0x101fef60` (`tools/match_eng_audit.py`),
covering 234 source entries and the event cleanup above. All of them
are hooked in the generator from the start, and 79 older builder entries of 19 families left production
at that takeover. Their sources still build for checks but no page calls them. The 98 short routines
in `match_eng_leaves.hpp` run in line at generated call sites. C++ calls into the module go through
`match_eng::call`, which runs the hook in place and reaches the dispatcher only for a routine the module
doesn't list.

A cell has a row at 0x791d (0..8, as a player's +0x105) and a column at 0x791e (0..11, as +0x106), so an
end area is rows 2..6 and columns 0..1 or 10..11. `0x7924` is the side with the ball, -1 while it's loose,
and `0x7921` the side that touched it last. The kick-off flip never leaves 0x7924 at -1, and the
nearest-player search reads before the player table if a kick-off sees -1, so a case claiming that state
proves nothing. A draw of bound N answers 0..N-1 for a positive bound below 0xffff, which makes many of
the original's negative-result branches dead.

Argument registers matter here more than elsewhere: routines leave r3-r10 as scratch, and a caller's
next varargs call stores them on the stack, where a later callee can read them. The coverage cases
found real differences of that kind (r5 at 0x101e8b24 and 0x101eb5dc). The equivalence target for this
module is therefore registers r3-r10 at return and r13-r31, f14-f31 at every call, not just results. A
return address is part of it too, since the callee's prologue saves it in the caller's frame:
`tools/test_match_eng_audit.py` pairs each literal call's target and return address with the listing.

Some paths have no case, since a match snapshot can't produce the state; each lands on a join a covered
branch reaches, proved from the listing: `shot_state` -1 in the kick (only the actor module's 0x1022e3a0
stores it), `extra_time_flag` changing during the review's or the tick's loop, and 0x10281af0 changing
the carrier at +0x3104. Faults kept on purpose fault alike on both sides: 0x101f5350 with player A absent
and B present reads +0x70 of A (the original's quirk), and 0x101f7c10 with no grid reports its assertion
and stores through 0.

`cm-match-eng-checks` runs each entry's cases from a real 600-advance snapshot, then mutates values the
original read, then (`--call-trace`) compares r13-r31 and f14-f31 at each `bl`, and the count and order
of the calls both sides dispatch, which the end state can't show. A match snapshot lacks the discipline manager (the global at -0x7aa4 is null), so the checker answers
its suspension query, the computer's lineup choice and the dialog entry. A case's `answers` only reach a
routine dispatched on both sides, so the checker wants only the module's routines: another module's
hooks decline and its originals run on both sides. A routine wanted by the checker would run in place in
the original, past the answer, while the C++'s dispatched call received it: the difference that gives is
false. `--no-live` runs the cases at three match states, and live runs at one, so a final coverage count
needs both. Leave `LLVM_PROFILE_FILE` set on any coverage run: the default path grows by about 500 MB
per process and filled the disk once.

The module is not faster in wall time: the C++ keeps the stack image and scratch registers, so it does
about what the generated code does. Guest instruction counts drop by 45%, which shows nothing here.

## media.cpp: the press

`media.cpp` owns 75 entries / 99,976 indexed instructions in 0x10646d90-0x106a8a50, twice MATCH_ENG
(`tools/media_audit.py`). Its pool (-0x41f8) and floats (-0x41fc, -0x4200) are loaded only inside the range;
the next unit (pool -0x41e8, the pundit files) has no source name. Most of it is inline RNG sites and
text: 1,890 formatter calls and 508 refills. Those compress well: a text routine is a struct of the story's
variables and decision trees whose leaves are a phrase, a return address and named arguments
(`native/media_text_b_*`: 6,228 instructions in about 1,100 lines).

Authorized correction (2026-11-15): the injury counts in 0x10649fb0 and 0x106620b0 query each occupied
squad member instead of repeatedly querying the story's subject. This corrects the news count and the
reaction selected at the existing four-injury threshold. `cm-media-checks --injury-roster` exercises real injury updates and compares
ordered RNG writes with the original amended only at those two query arguments; `--raw-original` retains
the uncorrected oracle for diagnosis.

`cm-media-checks` compares cases and mutated inputs from the real career snapshot. Three things it adds to
MATCH_ENG's checker: `--argument-masks` compares at each call the r3-r10 the callee reads, worked out from
the export's p-code by `tools/call_arguments.py`, because a wrong argument to an answered callee shows nowhere
else; a routine under check is never answered, since its C++ doesn't reach the dispatcher; and `--null-page`
maps low memory, which the original machine could read, so a path through a null pointer returns and is
compared. `answers` can't stand in for a routine another module owns, which the original reaches past the
probe. Normal runs trace the first cases and each 64th: `--mutated-calls 1000000` traces all of them.

Quirks kept on purpose: two history searches have no loop increment and look only at row 0; the managers-list
loop in 0x106487d0 compares a rating with itself plus 750 and never passes; the draw's negative bound always
clamps to n-1; a failed data-file load never closes the file and leaves the object part filled; 0x10699d10 stops
at index 57, and a member weight above 127 reads as a signed byte; 0x10698f50 keeps the previous row's manager
for a person with no club; 0x10649fb0 reads the caller's r30 when the player has no key. The compiler overlaps
pairs of draws (`random(5) - random(5)`): the first remainder is computed before the second advance, and the
second refill sees the first's scratch in r3-r6. Non-volatile registers serve as temporaries inside stories, so
they reach callees' saved images, and the formatter spills r3-r10 including leftovers. Outgoing stack words go
before the register loads, so a wild pointer faults after those stores; the checker compares memory at such a
fault. With a negative player, a tone above 7 and no matching trait, 0x1064cf80 retries forever on both sides. The
call trace doesn't pair formatter calls (the original's page reaches that hook directly): their arguments show
through the text and spills they leave.

## NEWS_SCREENS.CPP: the news screen and the message dialog

`NEWS_SCREENS.CPP` owns 8 entries / 2,249 indexed instructions in 0x102ce710-0x102d0a50 (`tools/news_screens_audit.py`).
Its pool is -0x50f0 and its six transition vectors are the screen manager's callbacks; 0x102d0a50 already belongs to
OFFICIALS_MANAGER. `cm-news-screens-checks` is media's checker with each case in a forked child, so a case can set its
screen up through the game's own routines on their original routes. A snapshot sits outside any routine: r2 is zero, and
the screen manager's current group is 16 until a client runs, so the fixture sets r2 and selects group 0 (the human manager).

Quirks kept on purpose: the title's 57-label jump table sends only the twelve vowels (both cases, Y included) to the
French "d'" format, on the name's signed first byte; `news_command` recomputes the control's action for each test,
addressing through r4 until the last test of each chain, which uses r3; with nothing selected the screen picks the last
listed item that is unread or has an action (the item's priority byte only counts with a null filter, which play never
produces); the send-to-all loop walks the sixteen human managers, the last people in the table.

News (`0x102cea30`) opts into New Screens through shared Yoga list/reading tracks. The builder computes its visible
headline capacity before selection and scroll restoration, and reflows the original rich text at the available width;
its links therefore retain the original measured spans. The article reserves a scrollbar gutter. Extra height favors
reading, headline growth is bounded, and both capacities stay within AutoGrid's 30-row limit. The postpass keeps dates
compact and stretches the original four top/four bottom tabs; it preserves guest registers, stack, commands and history.
The original localized labels/fonts/colors and acknowledgement rules remain authoritative. Off/800x600, secondary
groups and network sessions retain the legacy layout; message composition is outside this recipe. Focused checks use
disposable existing captures to compare real inbox records/RNG and original tab, selection, filter and unread commands.

## DATABASE.CPP: records, lookups and queries (rewritten by layer)

`DATABASE.CPP` is 189 routines / 64,495 instructions in 0x1009efc0-0x100de410 (`tools/database_audit.py`; the test
re-derives every entry and body from the export). It is the first module rewritten by routine layer rather than whole
(Victor, 2026-11-06): `tools/game_inventory.py` lists the routines that call no generated code, and those go first. The
22 routines after the last DATABASE.CPP source-name load have no evidence of their own; the unit's static initializer
0x100de3b0 (already C++ under engine_initialization) closes it, as initializers close CONTRACT_MANAGER.CPP and
HALL_OF_FAME.CPP.

The first block is nine leaves: six three-slot preference lists (a club's two lists at +0x5c/+0x68; a person's
preferences record at +0x18 with lists at +0x4, +0x10, +0x1c, +0x28; the meanings are inferred from the callers' score)
and three attribute ratings that turn a signed byte into 1-20 through a 16-bit value of the same record. Called from
generated code, a leaf leaves what the original leaves: the ratings store the int-to-double words and the `fctiwz`
result below r1, set f1-f7 and the FPSCR through `guest::Fpu`, and leave cr0 from whichever `fcmpo` ran last; the lists
leave the record pointer in the register each slot reload used (r5, then r4 or r3) and cr0 from the last compare,
with XER[SO]. The ratings add 0.5 again after each compare instead of reusing it, so the FPSCR sees each add.
`cm-database-checks` compares every byte value with 17 values of the 16-bit field, and every hit position, miss,
duplicate, null record and logical extreme of the lists, with `strict_volatile` and, in process, the whole register
file (f0-f31, r0, XER, CR, LR, CTR) and FPSCR, then runs every case through the production page with no instruction
budget. A C++ variant without the leftovers waits for the first C++ caller.

Block 2 adds four routines. The contract-flag queries 0x100d3150, 0x100d3230 and 0x100d3300 share one body: with no
club they ask CONTRACT_MANAGER for the primary contract and store its answer, null included, in the shared "last
primary contract" word (TOC -0x7b78) that SHORTLIST_MANAGER reads too, then derive the club from the table (index x
0x248, 32-bit wrap); they call CONTRACT_MANAGER's C++ in place, at the original return addresses, with r0 holding the
caller's LR as `mfspr` leaves it. The checker scripts both lookups and records every call's registers in guest memory.
0x100db1b0 builds a position mask from the player's ratings: "natural" tests compare the unsigned byte with 20, the
"above 10" and "at least 15" tests the sign-extended byte, and the last test of the second pass loads into r3.

The rest of the module is written in parallel blocks (lookups, records, text, generation, search, people, the loading
parts), each owning `database_<block>*.{hpp,cpp}`, `database_routines_<block>.inc` and
`database_checks_<block>.cpp`; `cm-database-checks --only` runs one block. Its ownership pass fails when the production
route enters DATABASE.CPP's code anywhere but at a hooked entry (an instruction budget can't be used: other modules'
leaves run through `run_leaf` before any probe). Four attribute copies (0x100c5ab0, 0x100c6150, 0x100c63c0, 0x100c65d0)
were also register-promoted leaves (`native_record_fields`), whose hook ran first: a DATABASE.CPP owner now supersedes
that lowering, and the audit requires the owner's hook to be the first at its entry. Fixture stubs that compare `s.pc`
with a literal give that address a run of its own at generation, so pages change around them.

All 189 routines are C++ and hooked (2026-11-07). The whole-file loader 0x100a55a0, the saver 0x100abfb0, the index
resolver 0x100af8a0, the language loader 0x100b6050 and player initialisation 0x100b8cf0 have no capture that replays
through them except world/database (load and resolution): their evidence is the fixtures. The saver writes 0x1cc bytes
of stack it never wrote into index.dat (a stale-stack reader: keep the stack image before it). Quirks kept: the
virtual-staff "clamp" at 0x1009fd98 sets the count to count + 0x52d + kept rather than clamping; two resolve clears hit
the neighbouring field; the attribute-settling loops hang when fewer than twelve slots qualify. Checker runs need
CM_UTILS/DB_FILES/SCREEN_MANAGER/SHORTLIST_MANAGER_ORIGINAL (set by the ctest).

### MATCH_ENG.CPP native-first (2026-12-05: 0x101df110, the pilot; role lookups and the draw)

The engine's C++ was written instruction-level (original frames, register and CR writes, FPSCR per operation). Since
the 2026-12-04 audits a background-match routine may be rewritten native-first: `match_eng_adapter.cpp`'s
`native_first` list puts the checker under `routine_check_native_contract` for it. The side tendencies were first: the
same operations in the same order through `tendency_detail::Arithmetic` (FPSCR exact, published around each call out),
the pooled draw and the condition cost (0x10239590, r5 = -1, the action) inline, the morale step through
`adjust_score_toward`, the original frame size kept. The FPSCR reaches memory only through setjmp's `mffs`
(0x10773ecc), whose callers are the T2K font engine and main_program; nothing branches on it.

Then the role lookups (MATCH_PL 0x10289560/0x102895a0/0x102895e0 and their MATCH_ENG targets 0x101e3d50/0x101e3de0/
0x101e3e70; `match_pl_adapter.cpp` has its own `native_first` list) and the engine draw 0x101d3c90 (bounds within
+-0xffff; the scaled arm stays instruction-level). Stack bytes they must still leave: the role wrapper's and target's
linkage words and the target's saved r30/r31, in the original's order (r31 before r30), because BlockMoveData
(0x10bf7bbc) copies them. The draw keeps its own frame, LR word and back chain. With the
other routines original, a run without them faults at 0xffff (a reader the stack audit does not list; which one, and
why the audit misses it, is not established). A mixed run
(`--check-routines 0 0 --only X`, other routines original) is how such a reader shows.

The multi-week session also observes two saves from the draw in `describe_contact`.
The single-player draw leaves r27 (the player) in the final stack image.
The two-player loop leaves r31 (the index). Its low half and the low half of
r31 saved during the referee's restart check supply the two trailing bytes of
five injury notes. The note writer copies eight bytes after filling six.

Then the queue comparator 0x101d91b0 and the space scans 0x101e3f10/0x101e4020 (and MATCH_PL's condition refresh
0x102393c0). The comparator and the scans keep only their frame size, LR word and back chain: no reader reads their
prologue saves, argument words or conversion words, nor the distance leaf's (0x1022e760, computed in line) frame
words (`stack_contract.py` over its five captures; on ref-week leaving them out keeps the audit and both state
digests). The scans hold r30/r31 as the original at each role lookup, which saves them. The comparator's per-sort
score cache is gone: computing natively is cheaper than the cache's bookkeeping was.

The two scans use the live player views in `match_eng_space.cpp` and the standalone
[space rules](../native/engine/match/space.hpp). Nearest distance skips all odd roles.
The weighted count skips only role 1 and reads the distance limit only for a player off
the target cell. A nonnegative position can participate even when it has no role slot.
Both match and player entries use [the same role lookup](../native/compat/match/player_role.hpp).
The wrapper leaves the player in r4 on an early return and the signed position times two after
indexing the table. The full-image line scan (0x101e4130) exposes this register when
the wrapper and table are selected together. An observer can change a position between
the original's lower bound, upper bound and index reads.

In a call-free scan, the binding can check both role frames as one mapped and unobserved
span. The line scan acquires a fresh span for each side. It releases the first before
writing the first line limit. Every lookup still reads the player and table, and stores
the linkage and saved registers in order. A partial mapping, an overlapping drawing
surface, a read trace or other diagnostics keep the scalar path.

The directed MATCH_ENG checks use the same per-entry return and stack contracts as the live hook.
The space, sweep and forward world tests exercise twelve spatial routines, three actor sweeps
and six referee forwards on the mid-play snapshot at 0x1021b860. The checker verifies that the
referee and actor agree on the match. It invokes each root directly, leaving dispatched
dependencies on the original route except for explicitly scripted fixture services. The
forwards include calls through to the referee as well as narrowing cases with scripted answers.
No match is resumed.

`match_eng_world_production` and `discipline_production` separately probe all 235 and 37 routes.
Each runs a fixture in a fresh child without scripted services or generated instruction budget.
A C++ route must return to its caller or save its return address before a dependency runs out
of budget. The original control must stop at entry with the stack pointer and caller slot intact.
Faults and partial child output fail the probe. These are dispatch checks, independent of
behavioral coverage.

At the two distance and two role call sites in 0x101e3f10/0x101e4020, the trace counts differences
in native loop locals (r27-r29, f31, also f30 in nearest_distance). It compares the actual inputs
(r3 for roles, r3-r5 for distances, from `tools/register_contract.py`) and keeps r30/r31 in the
comparison. The six forwards also check the referee's argument registers and the two-actor
penalty's ninth argument on the stack. `--strict` restores full-image diagnostics. The result
and trace controls exercise corrupted data, arguments, saved registers, call counts, ordering
and return addresses.

Then MATCH_PL's PlayerResponse 0x1022ba10 and PlayerInfluence 0x10227460 (2026-12-06). Both keep their frames (0x4f0 and
0x100) with the prologue saves and every staging and fctiwz word they store: on ref-week BlockMoveData, MAIN
0x10776a40/0x107769a4 and rating_c read PlayerResponse's frame bytes stale, and rating_c and MAIN read the frames of
0x100ca010/0x100d9520, which PlayerInfluence calls. Non-volatile registers hold the original's values at every call
out, and each call gets only the argument registers its callee reads. One caller of PlayerResponse (0x102322b0) reads
r6-r10 after it returns. They are what the composites and the normalisation loop leave, as refresh_attributes,
the last callee, need not rewrite them; PlayerResponse sets r4-r10 as the original leaves them before that call.
`cm-match-pl-checks` compares native-first entries under the native contract: its call trace keeps each callee's
argument registers (`call_arguments.py` masks), f1/f2 for pow, and the non-volatile registers only at the routines'
own call outs; one pass to the response's return compares r6-r10 too. The live re-read of the profile sum is not
run against native-first influence (no call or write lies between the original's reads).

## MATCH_MAN.CPP: lineups, player ratings, team selection

`MATCH_MAN.CPP` is 23 routines / 21,056 instructions in 0x102065e0-0x1021b010 (`tools/match_man_audit.py`; the test
re-derives every entry, body and switch table from the export). Ten routines had no source-name evidence; the bounds come
from the unit's TOC slots (-0x5294..-0x5274, between MATCH_EVENTS.CPP's pool and MATCH_OFFICIAL.CPP's slots), the
function-pointer vectors (each unit's group in unit order puts the lone `blr` 0x102065e0 in this unit) and MATCH_OFFICIAL.CPP
opening with its referee constructors 0x1021b010/0x1021b020. One switch (bctr 0x10210944) keeps its bound 13 instructions
back, out of `check_jump_tables.py`'s reach, so the audit pins it; the other three tables list their cases in reverse address
order (case 0 is the last label). 0x1020e8f0 was actor_construction's builder; the MATCH_MAN.CPP hook replaces it and the
audit requires it to be the only owner hook at that entry.

The module straddles the day and the match, so its rewrites keep the full stack image, except 0x10211e70 (rating_c)
and the judged ability 0x10219e40 (the same pattern: frame 0x80 with its saves, the words at sp+0x38/0x40, r23-r31
and f31 held before each call out; readers in SPAIN_RULES, SHORTLIST_MANAGER and BlockMoveData read them),
native-first since 2026-12-05: native locals and `native_fp` arithmetic, but the original frame (0x160) with its
prologue saves, the frame slots written as the original writes them, and r13-r31/f31 written back before each call out,
because callees save them where stale readers (GUI_UTILS 0x1074acd4, memory effect) find them. `stack_contract.py
module` credits writes made in a routine reached through `match_man::call` to its caller (the PC is not set), so
only the audit's nonzero counts showed these; compare the audit's counts, not just the module table. The hottest are the judged ability
0x10219e40 (about 2 million calls on same-save-continue) and the two player appraisals 0x10216830 / 0x10211e70, which share
their date window helpers (`match_man_rating_b_parts.hpp`). `cm-match-man-checks` runs cases on the season-day career
(`--world`) and the 2262 match (`--match`, with live advances), mutations, the call trace with argument masks, and the
production proof; it fills r13-r31 and f14-f31 with distinct values before each case, because snapshot registers of 0 hid
a rewrite that cleared f28-f31 on entry. A trace that reaches its 2,000,000-call limit is still paired call by call, but its
counts are not compared. Answers only reach routines the original dispatches: generated pages call other modules' C++
owners in place, so answering one gives a false difference. A routine under check is never answered either, so the cases that answer
the classifier, the arranger or the pick run under `--only 0x10206ea0,0x102104d0` (`match_man_equivalence_answered`).
The game's random draws (halfword + seed word) are divided signed (mulhw), so remainders are taken on the int32 value.

Quirks kept: 0x10209d10's second and third levels and its self-call are unreachable (the second bound is 10n/65535 of a
32-bit n). In reference mode 0x102102d0 rolls the staff pointer. In play it uses the manager and player IDs
([B3](original-logic-quirks.md#b3-captain-selection)). 0x10210c50 doesn't reset the best score between places (no
effect: it is consulted only once the person or place has a pick) and rates the occupant with the candidate's side record
(inert in practice: both are 0 there); 0x1020d7d0 copies the lineup record piecewise around padding bytes.

Intentional simulation correction (2026-11-15, authorized by Victor): substitution comparators 0x1020ea00 / 0x1020ee00
now form a consistent ordering. The scaled comparator uses each player's own role, with weights 1.35 for role bits 2/4,
1.20 for 8 and 1.10 for 16 (the remaining conversion branches are unchanged). Both comparators tie players in the same
special-priority bucket and compare signed score keys without overflowing subtraction. This changes selection, call/stack
residues and volatile floating-point status where the corrected path differs; it is not claimed equivalent to the original.
`CM_SUBSTITUTION_ORDER_ORIGINAL=1` restores the original policy for diagnostics, and `cm-match-man-checks` explicitly selects
it for reconstruction checks. `cm-substitution-order-checks` instead tests the corrected production routes with ordering laws,
original-defect controls, ABI/record-write checks, numeric extremes and all 720 permutations of six candidates for each
comparator through the game's qsort. Equal keys have no guaranteed stable identity order. The save format is unchanged.

## MANAGER_MANAGER.CPP: manager records, jobs and the result tables

`MANAGER_MANAGER.CPP` is 105 routines / 49,690 instructions in 0x10193630-0x101c42f0 (`tools/manager_manager_audit.py`;
the test re-derives every body). KEY_NATION.CPP closes before it with its static initializer 0x101935b0 and the
row constructor 0x101935f0, which sits in KEY_NATION.CPP's transition-vector group (each unit's group runs in descending
address order); MANAGER_SCREENS.CPP opens at 0x101c42f0, whose unit slots adjoin its pool -0x5310. The module's slots are
-0x5360..-0x5420, its source pool -0x5368. Nine jump-table cases of 0x101b3c90 and 0x101b83f0 are also discovery roots;
the audit folds them into those routines.

The list search 0x101b1620 (2.8 million calls on season-day) keeps the native lowering `list_search.cpp` as its fast
path, which skips the cursor's intermediate writes; where that steps aside (observers, aliasing writes, a null element)
the owner follows the original, `list_next` 0x10738e00 inline. Written as plain C++ without the fast path, it cost 2%
of the day (5 pairs). An epilogue's `lmw` leaves Ghidra's `tea` temporary past the restored words (`lmw_leaves`); the
season replay no longer compares `tea` at day boundaries, since no game code reads it before writing it.

Every search of a day comes from SHORTLIST's candidate filter (0x1035f368), always on the same 53-element list, and
finds almost nothing (season-day: 2.84 million searches, 150 million steps, 1,990 found). The fast path answers from
a derived index (`list_search_index.hpp`): each key's first node and position, and the last node for an absent key,
so registers, the condition field and the charged instructions stay the walk's. That list is MANAGER_MANAGER's object
(`*TOC[-0x79f0]`) +8, its 0x28-byte offer records keyed by person id at +8. Its writers: the object's constructor
0x10193630 and destructor 0x10193a20, the load 0x10193b10 (appends), the daily update 0x10196390 (removes; it also
writes byte +1, not the key), 0x101aaa90 and 0x101ac280 (append, and remove then append to change a record); the cell
itself is set at 0x103463c8 and 0x1034b0f4 and cleared at 0x1034df8c. Nothing writes a linked record's key. Every
append and removal runs the utility-object node routines, which note a mutation on the State; the index is rebuilt
after one, or when the container, header, count or head differ (4,593 rebuilds on season-day). It is on in the app and
`cm-world-replay` only (`set_native_list_search_index`); `CM_LIST_SEARCH_VERIFY=1` checks every answer against the
walk, `CM_LIST_SEARCH_INDEX=0` turns it off.

The job assessment 0x101ad080 (`manager_manager_assessment.cpp`) keeps its whole 0x1f0 frame: the stack audit finds
later readers of its int-to-double and `fctiwz` slots. Quirks it reproduces: one conversion (0x101af7cc) is `fsubs`, so
that rule rounds the score to single before its `fmuls`; a path with a null person+0xc reads the caller's r26, never
written there; the three later null tests of the staff record (+0x1c) are dead, since the entry already rejects it
with -10000 and nothing in between writes it.

The manager review 0x101a8ad0, its departure check 0x101c1690 and the module's draw 0x10195e10
(`manager_manager_review.cpp`) also keep their full frames: this module's checker compares every stack byte a call
writes. The draw walks a halfword table (cursor `*TOC[-0x7b84]`, wrapping at `*TOC[-0x7b88]` with a new base from
0x1077b770). A bound beyond ±0xffff splits through floating point into a share and a next bound `bound*10/0xffff`, but
the product wraps to 32 bits, so the next bound is within ±32768: the original's third and fourth stages and its
recursive call (0x101961ec) never run. The review inlines the same draw only with byte-sized bounds, so its inlined
floating-point paths are dead too. The review reads club+0x90's record unchecked (0x101a8bc4), so callers' clubs always
have a manager; its later null tests of +0x90 are compared with `--null-page` cases.

The post-match update (0x1019e8f0, its per-club 0x1019e990 and 0x101c15f0; `manager_manager_update.cpp`) is the
module's hook in the post-match broadcast 0x101cd880. Its own inlined draw has a signed byte plus one as its bound, so
its floating-point branch (0x1019f404..0x1019f4d4, with the call of 0x10195e10) never runs. Its cases use real fixtures
found in the season-day world; where they let the review run to its end they empty the people table, since the offer
value (0x101abda0) then scans every person through nested job assessments, past the call trace's limit.

The manager news text 0x101b9b50 and its comment 0x101bfd10 (`manager_manager_news.cpp`) build the item in text
buffers of a 0xd70 frame through 105 formatter calls; the event-code dispatch is a table of 46 rules (code pairs, format
offsets, argument layout). Dead in the original: compose's paths at 0x101bb558 and 0x101bb598..0x101bb664 (they need
the actual score above the expected after it was found at most expected - 4) and the comment's cases for 2 and 3
(0x101bfe2c, 0x101bfe84, 0x101bff68, 0x101bffc4; those values are only ever 0 or 1). With its flag set, the comment
always ends with an empty text.

The board's reaction 0x101a2eb0 and its judgement 0x101a05c0 (`manager_manager_board.cpp`): the judgement fills two
halfword flag sets in the caller's frame from the person's standing against the club's reputation (single-precision
`fsubs`/`fdivs`), and the reaction moves the club's board row by a table of flag bit → steps. The judgement's first
`lfs` fallback (0x101a0794) is dead: the valuation is forced to at least 1 at 0x101a06fc. The stack audit lists a reader
(0x10bf7bbc) of bytes the judgement leaves, so its frame is kept whole.

The board's verdict on a transfer deal 0x101a0f50 (`manager_manager_deal.cpp`, called from another module): its six
inlined draws take bounds made of sign-extended bytes or a halfword, so their floating-point stages (the calls of
0x10195e10 at 0x101a111c, 0x101a131c, 0x101a1478, 0x101a161c, 0x101a19dc, 0x101a1b98) never run; only the glue number's
draw (0x101a184c) can be wide. The flag argument is stored at 0xfb(r1), in the caller's parameter area, and reloaded
before the price; the rewrite branches on the reloaded byte too. `ble`/`bge` after `fcmpo` branch when GT/LT is clear,
so an unordered compare takes them: testing only GT or LT is exact (a review suggested otherwise twice; the checker
proved the suggestion wrong).

The daily update 0x10196390 reads a stack slot it never writes (sp+0xb4 at 0x101964fc, left by its caller's earlier
callee 0x10371b2c; the stack audit lists it), so its rewrite reads that slot from guest memory in the original's frame.

The text about a club 0x101980a0 (`manager_manager_people_text.cpp`; helpers 0x10197e00, 0x10197e80, 0x10197f00) picks
one sentence by the days (under 30, under 60, more), the relation 0x100f55b0 gives, two bands of the club's row
(halfwords +6 and +0x12, seven bands each) and the kind of the club's next dated league entry: 25 jump tables of 7
cases, 336 sentences, kept as tables read from the listing. Its fallbacks for a band outside 0..6 are dead (the
helpers return 0..6). It is a leftover-stack reader that no capture reaches: for a club 0x100c7d00 flags whose
nation record (+0x2c) is null it formats sp+0x3c as a name without having written it (0x1019c28c on).

The weekly pass 0x101a3350 (`manager_manager_weekly.cpp` and its part files; called by the daily update every seventh
day) walks every club: the board row's value moves toward its target, and events, hires and the club's standing with
its manager are decided by up to 78 draws per club. Two frame bytes (sp+0xdc, sp+0xdd) are cleared once by the
prologue and set by a club's hire, so they stop the same rules for every later club of that pass. r13 (a level byte)
is read at 0x101a3f1c, 0x101a4508 and 0x101a4658 on paths where the club has not set it: it holds what an earlier club
left, or the caller's r13 for the first club to get there, and the rewrite keeps the register for that. The
floating-point stages of six inlined draws (0x101a38c0; 0x101a6a64 and four copies) are dead: their bounds are a
squared byte over 100 plus one, or a sign-extended byte; the rewrite throws if one were ever needed. It was written
in parts by handing the rest of the call to the original: a hook may set the PC to any instruction address of its
routine and run the dispatcher until the routine returns, so a long routine can be checked section by section.

The board's reply to a manager's request (`manager_manager_standing.cpp`: 0x101bb9f0 decides one of six request kinds
from the club's row, the manager's and owner's records, the employer's funds, a date window and draws; 0x101bd320
files the 0x1786 message; 0x101bd460 writes its text) is the module's first native-first block: native locals, one
`guest::Frame` per entry, registers only as the arguments of calls out of the block. The floating-point stage of its
four inlined byte draws is dead (each bound is an `extsb` byte). 0x100f5770 returns a second word in r4, which
0x101bb9f0 adds. The text routine is the one place that sets non-argument registers: 0x1074bab0 appends a 0xd0-byte
row built in its own frame, and the bytes after the name's terminator are the save area (`stmw r22`) of the
previous callee, so r22-r31 hold the original's values at the formatter calls before it.

The assessment of a manager offered to a club (0x101c3220 with its verdict 0x101c1e20 and its report 0x101c3860;
`manager_manager_assess*.cpp`) and the module's tail (`manager_manager_tail*.cpp`: the application a club weighs
0x101c0230, the queue of due moves 0x101c0fc0 and their news and texts) are native-first too. 0x101c0230 takes four of
its arguments from the caller's parameter area (sp+0x3b, +0x3e, +0x43, +0x44) and re-reads the person's word +0x1c after
a call at 0x101c0910 rather than reusing the earlier load; the rewrite does the same. Under the native contract this
module's checker leaves the dead stack below the entry free for every routine except the five whose leftovers the stack
audit lists readers for (0x10196390, 0x1019d320, 0x101a2eb0, 0x101ad080, 0x101b1620), and does not compare
non-volatile registers at calls made from native code, whichever routine is being checked.

The vacancy block (`manager_manager_vacancy*.cpp`: the board's answer to a manager's request 0x101bdf80, the news it
files and their texts, and the vacancy event 0x101b9130) is native-first. The original reads the interest table's base
(TOC -0x7ab4) and the person's index again after every call rather than keeping them; the rewrite does the same. Three
of its calls leave argument registers the original sets but the callee never reads (a format with fewer `%s` than
registers, an array constructor that reads r3-r7): `manager_manager_trace_accepted.inc` lists them with the reason.
The module's message helpers (`start_message`, `set_field`, `sext8`) live in `manager_manager_detail.hpp`.

The module is complete since 2026-12-11: the last 54 routines (set-up, load and save 0x10193630..0x10194dc0; a manager
leaving and being hired, `move`; the two news families; the transfer texts and refusals; the departures, `leaves`; the
vacancy plan, `rematch`) are native-first, the 26 written earlier to the full image stay so. Calls between the module's
routines are direct C++ calls (`c.link(back)` and the typed function with the hook's arguments). The checker's contract
for the full-image ones is narrower than "the whole image", where a later reader allows it:

- r4-r10 and f1 at the return are compared only where some caller reads them after the call (`tools/after_reads.py`
  from `register_contract.py --after`, `manager_manager_after_reads.inc`; f1 is bit 16). Their native-first callees
  leave those registers differently.
- The daily update 0x10196390 keeps its dead stack down to its own 0x170-byte frame only. Its one known reader,
  STADIUM's 0x104af270, reads sp+0x4c of 0x104af1d0's 0x70-byte frame. GAME 0x10119530 calls the two at one stack
  pointer (0x101192c8/0x101192d4, 0x10119948/0x10119958), so the byte is the daily's entry sp-0x24, its own save area.
- Under them, as under the native contract, the checker compares FPSCR bits 24-31 and cr2-cr4 only
  (`routine_check_native_callees`): FPSCR status (2026-12-05), and the volatile CR fields their native-first callees
  leave as the native C++ did.
- A native-first loop sets the walk registers where the original holds them before a callee that saves them
  (`guest::keep`): 0x101aaa90's two walks give 0x101ad080 r18-r23, whose callees leave them in stack a later reader
  reads.
- On ref-week the offer list of the transfer-news object (TOC -0x79f0, +8) is empty. The checker files 53 offers into
  it before the cases (`prepare_offer_list`).

In play the vacancy plan 0x101aaa90 scores an offer on the club-slot path as 0. The original copies an unwritten stack
word there (B15, `docs/original-logic-quirks.md`). It copies its 0x28-byte offer record (sp+0x40 of its frame) to the
heap with the padding between fields unwritten as well, and native-first callees leave other bytes below the daily
update's frame. So the checker gives both sides the same record bytes as 0x101aaa90 starts
(`manager_manager_record_probe`, null in the app). Under the original rules a replay can file another score on that
path. No capture reaches it.

## The sort family: qsort4x.c, qsort8x.c, the byte sort and their entry

Every sort in the game goes through 0x10768300, which picks one of three heapsorts by the row width: pairs of words
(0x10768660, qsort8x.c) for a multiple of 8, words (0x107684c0, qsort4x.c) for a multiple of 4, bytes (0x10768340)
otherwise. Nothing else calls the three, and no data word points at any of them (`tools/test_qsort4x_audit.py`). All
four are C++ in `native/qsort4x.cpp`: one heapsort over the three swaps.

What its callers observe besides the rows, and so what the rewrite keeps:

- The order of comparator calls and swaps. Comparators are game routines with frames of their own, and the heapsort is
  not stable, so ties end where the original's do only with the same sequence.
- The prologue image (saved r21-r31, LR, back chain). The stack contract lists fifteen readers of what 0x107684c0
  leaves, five of which change results when they read zero instead (0x101de39c in the match engine, 0x1029fa38,
  0x1043355c, 0x1076b760, the import bridge 0x10bf7bbc). Sorting changes a later leftover-stack read, so a sort cannot
  be replaced by a host sort even where the rows would come out the same.
- r21-r31 at each comparator call (a comparator's prologue saves them below that image), and r3-r8, cr0 and the carry
  as the last swap leaves them. The fixture checker compares these with `strict_volatile`, at every comparator call.

The word and pair sorts assert that the width is a multiple of their unit (0x107755c0, line 120) and then sort anyway,
moving whole units and leaving the remainder of each row where it was. The entry never sends them such a width.

The fused 8-byte sort (`tools/native_sort8.py`) stays the first hook at 0x10768660 and answers for the three comparators
it inlines; the entry's C++ calls the pair sort through its page so that it still does. A typed C++ comparator called
directly from the heapsort would replace that fusion; nothing does that yet.

The heapsorts and bsearch (`stdlib_core.cpp`) call the generic CFM glue 0x10781320 through `call_glue_directly`
(`native/comparator_glue.hpp`, 2026-11-23): the glue's five instructions in import_descriptor's order (r0, the r2 store
at sp+20, CTR, r2, its counters), then, for PLAYER_STATS' relation order and SHORTLIST_MANAGER's six comparators (39M of
the day's 45M glue calls), the owner as the destination's page asks it (`run_owner_in_place`, every call). Those
comparators make no call, so running them without a dispatcher scope is exact. Any other destination, or a declining
owner, continues in `run_until`. That scope opens after the glue, which records no context and keeps r1, so longjmp and
exception transfers resolve as on the reference path. It declines under a dispatch probe, a routine checker, an
import-descriptor observer or original switch, the PC profile, or less than five instructions of budget.
`cm-comparator-glue-checks` covers each of these, a checker appearing mid-sort, and a longjmp out of a sort and a bsearch.

The heapsort's native stretch (`qsort4x.cpp` NativeOrder, 2026-12-06) answers comparisons 2..N-1 on a copy of the rows
when a typed comparator can. A comparator that makes calls (COMP_STATS' 0x10460e70/0x10460f50) gives a `ready`
predicate instead of relying on the glue's decline: it accepts a sort only when no comparison can assert or reach the
guest. For the player ratios (kinds 13-17) that means every row has a club and the club lookup cannot re-sort the club
rows by id (a fixed club row, no club rows, or club rows already by id), since that sort would run inside a comparison.

## DISCIPLINE.CPP: bans, suspensions and their history

37 entries / 11,122 instructions at 0x100de410..0x100e92d0 (`tools/discipline_audit.py`). The unit has no source
name in its own last routines: its TOC slots are -0x5610..-0x5600, and the conversion constants at -0x5610 close its
literal data, which places 0x100e8780, 0x100e8d10 and the comparator 0x100e9290 here; 0x100e92d0 on belongs to the
unnamed scout and transfer-rumour unit. All 37 entries are native-first C++ (`native/discipline_*`).

The manager (TOC -0x7aa4) holds a *pointer to* the array of 42 ruling bodies at +0, a 0x2c-byte row per person at
+0x14 (five 8-byte slots of a body index and a word, the history position at +0x20/+0x24, a pending count at +0x28),
the history file at +0x18 and the pending list at +0x1c. 0x100e7040, the slot lookup, takes most of the module's day
time.

The one contract that reaches records: the ruling bodies build a 0x18-byte ban struct in their frames without writing
bytes +0xd..+0xf and part of +0x14, and 0x100dfb30 copies it into a ban record that goes into discipline.dat (the
BlockMoveData reader 0x10bf7bbc). Those bytes are the register save areas of earlier generated callees at that depth
(0x105bc2b0, bsearch 0x10775600, 0x10717890, the history file), so the routines on that path (0x100dfb30, 0x100e0090,
0x100e0250, 0x100e0410, 0x100e05c0, 0x100e0700, 0x100e8780) keep the original's r13-r31 at every call; the file
routines 0x100de760 and 0x100deda0 do too, as the strict replay compares them at the file imports. The case checker
cannot see this (the native contract leaves the dead stack free); the live check and the paired replays of
season-day and same-save-continue do, and found it.

The full fixture can also use multi-week's initial state (16 pending items).
Only active competitions get their optional ruling bodies. The checker uses
present bodies for generated ban examples and the actual date pointer for
0x100df2d0. Four synthetic managerless reviews answer the external key-date
lookup and date gap so the review reaches its own null test. Listed cases
must finish. Faults on mutated inputs are counted separately.

0x100e8d10 is this unit's copy of the range sampler; every bound it gets is a sum of two signed bytes, so its wide
arm and self-call are dead (as in NEWS.CPP). 0x100df500 copies frame bytes it never writes into pending items: the
C++ keeps the original's frame and calls so they are the same leftovers. The temp-folder name 0x100de410 interleaves
from 17- and 16-byte frame copies. The first copy has no terminator. The loop keeps reading the frame until
the first zero, so even though the Pascal length limits the name, the import observes a stack-dependent cursor
in r25. On the historical save-load recording strict replay stops at that register in both implementations.

The ban-news renderers (NEWS types 2002 and 2003: 0x100e0b70, 0x100e59b0) choose among about 160 formats; the C++
keeps them as tables of (pool offset, return address) per decision. Their link rows (0x1074bab0) copy the renderer's
own stack, so they and 0x100e7490, which they call, keep the original's r13-r31 and the formatter's spilled r5-r10 at
every call. 0x100e59b0 reads its caller's r28 as a format argument for a ban by date (the call that would set it,
0x100e67f8, is on a dead path); its only caller, NEWS 0x102be040, always holds the TOC cell address -0x7be8 there
(0x102be070), and NEWS is C++, so the rewrite takes that constant. 0x100e0b70 reads frame words it never writes when a
message has no fixture or an unknown kind; the C++ reads the same slots, so those texts depend on leftovers as in the
original.

## DATE.CPP: dates, their arithmetic and their texts

32 entries / 3,320 instructions at 0x107156b0..0x10718b38 (`tools/date_audit.py`): the unit's 31 routines and
0x10718af0, an 18-instruction leaf between it and DISPLAY.CPP that has no data of its own. The bounds are the unit's
data: its pool (TOC -0x3fa0, "DATE.CPP"), month starts, static dates, text buffers and jump tables (-0x3fe8..-0x3fa0)
and the guard bytes of the static dates (r2-0x35c0..-0x35bb) are used by these routines and by nothing else. All are
C++ in `native/date.cpp` (building, moving and measuring dates) and `native/date_text.cpp` (nine formatters and the
names they use); they replace the register-level owners of the earlier process (`date_subsystem_adapter`,
`calendar_adapter`), which nothing in the game calls any more for these entries.

A date is a day of the year from 0, the year, and a leap byte. Nearly every unit calls these routines (2,472 call
sites), and what they leave is read afterwards: 104 reader sites of leftover stack in the captures, among them the
import bridge copying it into game memory, and callers that go on to a varargs call with r4-r10 as a date routine
left them. So this unit is not written to the native contract: every routine leaves its prologue image, the
registers at each of its calls and every register at its return as the original does, and `cm-date-checks` compares
with `strict_volatile` (r0, r11, r12, XER and CTR too) over all of memory. The logic is plain C++; the registers are
set where a call or the return exposes them.

- Each routine that moves or measures a date works on a function-local static date, built as 1972 day 40 on first
  use and flagged by a guard byte. The static dates are game memory and are written as the original writes them.
- Adding a negative count of days calls the subtraction with the magnitude and the other way round; -32768 is its
  own magnitude, so the original recurses until the stack ends. Nothing passes it.
- Authorized correction (2026-11-15): signed day differences now use the actual year crossed, making them
  Gregorian and antisymmetric. The old ascending loop classified the preceding year instead.
- The interval routine (0x10717dd0) keeps the ordinal-year/day-remainder representation used by age records
  and contracts, but now borrows the year before the later date when its day remainder is negative. The
  original tested the later year, producing zero or two days at some one-day year boundaries. Existing leap
  calls remain to preserve unrelated registers/stack. The checker amends only the authorized result fields
  of the raw reference and separately verifies calendar boundaries and rejection of the old arithmetic.
  This interval is not a total elapsed-day count: callers needing that use `calendar::absolute_days`, as
  national call-up injury eligibility now does. The branch at 0x10717f18..0x10717ffc still needs each date
  to be later than the other from the same values: dead, and the C++ throws there.
- A calendar date with a day outside 1..31 or a month outside 0..11 is reported by the assert macro and then built
  with day 1 or month 0.
- The formatters find the month by a search that leaves the month register as the caller had it when the day is
  before every month start; the C++ leaves it alone as well, so such a date prints from the caller's register.
- Weekday 0 is Monday. The name routines switch through tables of code addresses in game memory; the C++ reads the
  table and finds the case by its address (`tools/test_date_audit.py` pins the tables).
- The 200-day cutoff cache that the shortlist scan had for 0x10717b20 went with the old owner: the scan calls the
  C++ routine directly (`date::call`).

## GAME_CONFIG.CPP: the preferences record and its file

12 entries / 1,444 instructions at 0x1013f030..0x10140724 (`tools/game_config_audit.py`), in `native/game_config.cpp`
(the record, its options and setters) and `native/game_config_file.cpp` (building the game's record from the file and
the command line; applying a record). They replace the register-level owner of the earlier process (`preferences_*`),
which no page calls any more; its sources stay compiled because the old SETUP.CPP screen checks use its reference. The
bounds: the unit's string pool (TOC -0x54e8, "GAME_CONFIG.CPP") is loaded by these routines only; the static
initializer 0x1013f000 before it closes GAME.CPP and HALL_OF_FAME.CPP starts at 0x10140730; the last two routines
(0x101406e0, 0x101406f0) load no pool and belong by the record fields they read and write. 40 outside call sites, all
calls of an entry; no pointer to the unit.

No capture that replays reaches the unit (it runs at start-up, from the options screens and from the menu bar), so
`tools/stack_contract.py` has no reader for it and the paired replays say nothing about it. The routines are compared
under the native contract, and still keep the original's frame and its non-volatile registers at every call: the
routines below reach file and display imports with them, and that costs a line per routine. `cm-game-config-checks`
scripts every routine outside the unit and traces each call with the arguments it reads and r13-r31.

- The record is 0x150 bytes: a link to the record a working copy was made from, the options word, language and
  currency bytes, a number of days (7..365, 30 at first), the save folder, a 0x1f-byte text this unit only copies,
  a "stored" byte, and the font's identifier and name. The identifier field and its two routines were called "video
  mode" by the earlier process; the callee that names it (0x10750b60) and the `-defaultfont` switch say font.
- An option is one bit, and selecting it clears the rest of its group (twelve groups). The original is a tree of
  equality tests, so a value that is not exactly one listed bit is reported by the assert macro.
- The file "CM3 Config" starts with the word 0x1553117c. Reading stops at the first short item and what was read by
  then stays; a file that is short or has another first word is deleted. The stored save folder is read into the
  frame and dropped: the record keeps the "games" folder of this run. A stored font identifier whose name is no
  longer the stored name goes back to the default (-2).
- A stored language that is not installed is skipped; a stored currency outside 0..24 is skipped.
- Applying a working copy writes its source and applies that. Applying the game's own record opens the display
  again when the font or the mode changed, and passes the option's bit itself (8 or 0) as the full-screen flag; when
  that fails it selects the other mode and tries it, and when that fails too it reports and leaves the program.
- Three sites start the sound player. The one in the constructor does not look at the cell first, and only the one
  in the option routine plays the intro. After a player that did not start, "sound off" is selected, which frees
  it; the test for a player still in the cell that follows can never succeed (the only outcome the checker's
  coverage does not reach).
- The exit routine (0x1076f7d0) is called and, were it to return, the code after it runs; the checker's scripted
  exit returns, so those continuations are compared too.

## TRANSFER_OFFER.CPP: the offer record, its terms and its value

17 entries / 5,545 instructions at 0x10411e60..0x10417590 (`tools/transfer_offer_unit_audit.py`). The files are named
`transfer_offer_unit*` because `native/transfer_offer_*` is an older owner of TRANSFER_MANAGER.CPP routines. The bounds:
the unit's three pools (TOC -0x4b88 strings starting "TRANSFER_OFFER.CPP", -0x4b8c doubles, -0x4b90 floats) are loaded
by these routines only, from 0x10411fa0 to 0x104172f0; the three routines before the first load build and destroy the
record the others work on; TRANSFER_MANAGER.CPP's audit ends where the unit starts and TRANSFER_SCREENS.CPP's starts
where it ends. 118 outside call sites, all calls of an entry, and one pointer: a transition vector of the destructor
0x10411f10. They replace the instruction transcriptions of the earlier process (`transfer_record`,
`transfer_valuation`, `transfer_synthesis`), which no page calls any more.

`native/transfer_offer_unit_record*.cpp` has the record (building, destroying, its form in a saved game, starting an
offer, its total), `_value*.cpp` what an offer is worth and how a fee is reshaped, and `_build*.cpp` the routine that
builds a club's offer for a player (0x104126d0, 3,551 instructions).

**Contract.** Native inside, compared under the native contract, with one rule the captures forced: every routine
keeps the original's frame and holds the original's non-volatile registers (r13-r31, f14-f31) at every call it makes.
Its callees save those registers in their frames, and code that runs later reads those frames as stale stack: with
r18-r28 left native in 0x104126d0, or r30/r31 in the destructor, every checked call matched and the replays of
`season-day` and `same-save-continue` still ended in another state. The routine checker cannot see this (the bytes are
dead stack at the routine's return), so `cm-transfer-offer-unit-checks` compares r13-r31 and f14-f31 at each call in
its call trace, and the paired replays are the end-to-end check. 0x104172f0 also writes its int-to-double words to
its frame as the original does (a reader in TRANSFER_MANAGER, 0x103f88c4).

- The record is 0x54 bytes, written to a saved game whole, followed by a count and the rows of its two lists. The
  reader's club rows are indices into the manager's offer slots: an offer whose row names an earlier offer shares
  that offer's club list, and the list it had built is reset and destroyed.
- 0x104126d0 reads two bytes of the record it is given before writing them (+0x38 and +0x3c keep their low
  nibbles). The record is usually on the caller's stack and not initialised; the C++ reads the same bytes.
- On the human buyer's path the 8-byte exchange row appended to the new offer's list includes frame byte sp+0x53,
  which nothing writes after entry: stale stack ends up in the list and, through the writer, in the row's padding
  in a saved game. The C++ leaves the byte alone, but what earlier frames left there can differ from the original
  (this unit's own conversion temporaries are native locals now). No capture reaches the path; open.
- 0x10415e50 (a draw below a limit) contains a call of itself that cannot run: the inner limit is the limit times
  ten over 0xffff, at most 32768 in magnitude, so the inner level always takes the small branch. The C++ has no
  recursion and throws at the dead branch.
- 0x104172f0 compares twice the fee with a 64-bit result of 0x100f5770 (r3:r4), signed, through a carry chain.
  When the buyer's contract is above 5000 and the person's profile has been cleared in between, the original reads
  through the null profile; nothing guards it and the C++ does not either.
- Two of 0x104170f0's and the reader's paths free or reset a list through routines the pages run in place
  (0x10738c20, 0x10738ca0); the checker cannot answer those, so they run for real in the cases that reach them.

## INJURY.CPP: injuries, their daily course, news and file form

47 entries / 12,259 instructions at 0x101840e0..0x10190180 (`tools/injury_unit_audit.py`). The files are named
`injury_unit*` because `native/injury_*` and `actor_attributes` are the instruction transcriptions of the earlier
process, which no page calls for these entries any more (`actor_attributes` keeps six entries of another unit). The
bounds: the unit's private TOC slots, -0x5478..-0x5430 (pools, eight jump tables, three comparator vectors, three
statics) and -0x64d4/-0x64d0 (the injury tables), which no other code loads; the string pool holds "INJURY.CPP". 302
outside call sites, all calls of an entry, and three pointers: the transition vectors of the sort comparators
0x1018ff10, 0x1018ffe0 and 0x101900b0.

`native/injury_unit_status*.cpp` has the questions asked about a person (stage, fitness, sharpness, the current
injury) and the pending update 0x10187a40 every one of them runs first; `_onset*.cpp` how a person gets an injury
(0x10188cc0) and the daily pass that hands them out; `_course*.cpp` recovery, relapse and the club's queue of
injury events; `_file.cpp` the manager's construction, its form in a saved game and a new game's starting
injuries; `_text.cpp` names, descriptions and news.

**Contract.** TRANSFER_OFFER.CPP's: native inside, the original's frame, and r13-r31/f14-f31 as the original holds
them at every call (`cm-injury-unit-checks` compares them in its call trace). On top of that, the frame stores the
stack contract lists for the unit (`tools/stack_contract.py module INJURY.CPP`), and for the eight routines the
match engine reaches (0x10186cd0, 0x10187650, 0x10187680, 0x101878d0, 0x10187a40, 0x1018c180, 0x1018c270,
0x1018c340) every store the original makes into its frame, since the match replays have no stack audit. The three
comparators are frameless and leave copies of the row's date below the stack pointer; the C++ leaves them too.
Calls between routines of the unit are direct C++ calls, so the 47 entries are routed together: a draft among
them would still run where a routed one calls it.

- A date is five bytes: a signed day halfword, an unsigned year halfword and a byte. Words read from a date in a
  frame carry three stale bytes (0x101885b0 in 0x10188490, 0x1018be38 in 0x1018bdd0); they are read from the real
  frame, and only reach registers that callees save.
- Every division and remainder in the unit is signed (the listings hold no `divwu` or `mulhwu`). A draw is the
  sample table's halfword plus the base cell's word, taken signed; three unsigned remainders were found by mutated
  runs and the review.
- The "draw below a limit" helper 0x101864a0 has four inlined levels and a call of itself for limits past
  0xffff. The limit of the next level is the limit times ten over 0xffff with the product wrapping in a word, at
  most 32768 in magnitude, so no more than two levels run; the C++ throws at the third. The same expansion is
  inlined in 0x10187a40, 0x10186a20, 0x10188930, 0x10188cc0 and 0x1018dcb0 with limits that fit a halfword, and
  those throw at the scaled branch. Only the daily pass reaches the scaled draw: its limit is the people count.
- 0x10187a40 has first-use guards (statics at TOC -0x5448..-0x5450): its first call builds the window dates and
  clears the cached club. A snapshot taken before any call runs that code on every checker case, so cases that set
  the windows also set the guards.
- 0x10186cd0 appends an 8-byte row to the manager's notes list from its frame (+0x38) after writing six of the
  bytes; the last two are stale stack. The save writer 0x10184e60 writes all eight bytes of each row, so stale
  stack reaches a saved game as row padding in the original too. The C++ copies the real frame bytes; what earlier
  frames left there can differ from the original now that callers are native. Open, as TRANSFER_OFFER.CPP's
  exchange row.
- 0x10186fc0 passes its caller's r18 to 0x10188930 as the severity when a note's strength is 0x32 or less (it
  never sets it on that path). One caller holds 0x10000 there (severity 0); the other passes on its own caller's.
  The C++ reads the register.
- The save writer writes the capacity words of the event and report tables (+0x18, +0x24) where the reader reads
  counts (+0x14, +0x20). A saved game without injury records makes the reader's zero-size allocation return null,
  which it reports as a failure, and the constructor then gives starting injuries as for a new game.
- When an allocation of the notes list fails (reader, 0x10186cd0), the original goes on and reads through the
  null list; the C++ does the same.
- 0x1018fdf0 with no person reports, calls exit, and would report and exit again; nothing guards the read through
  null that follows.

## FINANCE.CPP: club accounts, budgets, the daily and seasonal passes, finance news

58 entries / 18,706 instructions at 0x100f1000..0x10103600 (`tools/finance_audit.py`). The bounds: the unit's private
TOC slots, -0x55d0..-0x5598 (string, float and double pools, two scrambled names, eight data tables, two jump
tables), which no other code loads; the string pool starts "FINANCE.CPP"; FILE_SCREENS.CPP's audit ends where the
unit starts. 332 outside call sites, all calls of an entry, and two pointers: the transition vectors of 0x100f1000
and 0x100f1010, the constructor and destructor of an account as an array element, which only 0x100f84e0 and
0x100f8720 load.

The finance manager (the word in the cell at TOC -0x7ab8) holds one 0x168-byte account per club, indexed by the
club's index: a signed 64-bit balance at +0, the club's index at +8, budget figures at +0xc..+0x14, a ledger of
income and expense lines at +0x70..+0xbc kept twice (the second copy 0xa0 further on), and state bytes at
+0x160..+0x166. `native/finance_ledger*` has the account lookup 0x10103510, the wealth band 0x100f55b0 (-2..2 by
the balance against the club's reputation; many proofs in the unit rest on that range) and the booking routines;
`_setup*` the manager's construction, a new game's opening balances, the accounts' form in a saved game and the
draw below a limit 0x100f2100; `_value*` what a club can pay (0x100f2680, 0x100f4790, 0x100f4f80); `_bid*` the
bid limit 0x100f5770 and two bookings; `_matchday*` takings, the split of a fixture's income and ground
expansion; `_daily*` the daily pass 0x100fa6e0 and the season roll; `_season*` the club review and donations;
`_board*` the board's review with gifts, cover and bail-outs; `_news*` the nine news items and their texts.

**Contract.** INJURY.CPP's: native inside, the original's frame, r13-r31/f14-f31 as the original holds them at
every call (`cm-finance-checks` compares them in its call trace), and the frame stores the stack contract lists
(`tools/stack_contract.py module FINANCE.CPP`: 0x100f2680, 0x100f4790, 0x100f55b0, 0x100f5770 and 0x10103510
leave bytes later readers read). No routine is called by the match engine. Calls between blocks go through the
adapter (`invoke_unit`), calls inside a block are direct, so the 58 entries are routed together.

- 0x100f5770 returns 64 bits in r3:r4; every caller reads r4, some also r3. Its line's kind is `R3 | R4`.
- 0x100fd1a0 ends its pass at the first inactive club (the `bne` after 0x100c7d00 goes to the epilogue): the clubs
  after it are not refreshed. The decompiled C reads as a skip; only the call trace showed the difference, since
  the refresh was answered in the cases.
- A case's answer for a routine of the unit fires only while that routine is not under check. A run of every
  entry therefore takes other paths than a block's own `--only` run: equivalence is the run of all entries plus
  the nine block runs, and coverage is measured over both (`.local/rewrites/finance/covrun.sh`). A routine the
  original calls inside its own generated page is not dispatched and cannot be answered or poked at all.
- The daily pass has a fixed day on which two clubs move to grounds named in the unit's pool ("Falmer" and another):
  their attendance is reset by reputation tier and the fixture list's entries are relinked (0x1048b180 and the list
  routines). The two walks are one template with different registers and return addresses; each needs its own case.
- 0x100fa7ac reads eight bytes of its frame that this call did not write (after 0x107156f0, which returns its own
  buffer); the original copies the second word and never uses it.
- 0x100f84e0 merges two scrambled names for the CD's folder check. The second has 16 characters and 17 bytes are
  copied to the frame, so the merge loop stops on whatever the frame holds at +0x81 onward. The merged name's
  length byte is fixed, so the name asked for does not change; the count of merged bytes and r22 at the following
  calls do. The C++ reads the real frame bytes, as the generated body did. No capture reaches this routine.
- 0x101030c0 can read address 0x10 two ways: through a null ground row (0x1010311c; the test before it only skips
  the read for a non-null row) and through a row whose word at +0x10 is null (0x10103134). The original machine
  could read page zero; here the game stopped. The C++ posts no item then and says so once in the run log
  ("Stadium news for a club without a named ground"); the generated body is not guarded. Neither happens with the
  game's own data: both callers store the row just before the call, and the two rows they use have the word.
  `cm-finance-checks --production` checks both outcomes (the original faults at 0x10, the C++ returns).
- 0x10102660 leaves the flag byte in r5 when the stadium index is -1 and the flag is set, so the seating text
  prints the flag where the capacity would go.
- Limits of the inline draws below a limit are a signed byte, a halfword or a small product at every site outside
  0x100f2100, so their branch for limits past 0xffff throws; 0x100f2100 itself runs two levels (the third's range
  is at most 32768). The draw and its division helpers are written once per block (for the native-first pass: one
  shared draw with a per-site register callback).
- The 250,000 cap at the end of 0x100f4790 cannot act (every kind's range ends at 35,000 or below) and throws.

## HUMAN_MANAGER.CPP: the human managers' records, tactic slots, lists and file

62 routines, 0x10145af0..0x1014d560 (`tools/human_manager_audit.py`, `native/human_manager*.cpp`,
`cm-human-manager-checks`). The table at TOC -0x7a54 holds `{records, count}`: one 0xa65c-byte record per human,
indexed by `staff id - staff count + 16` (humans hold the last sixteen staff ids). A null staff argument means the
human whose turn it is (game record at TOC -0x7bb0: halfword +0x2c58, 0x2c0-byte rows, staff word at +4).

- 0x1014c2e0 (whether a human runs a club) is the hottest routine of the module (418 call sites, millions of calls a
  day). Its saved r24-r31 and those of the routines it calls (its own option readers and DATABASE.CPP's range
  tests) are read later as stale stack, so it holds the prologue's values in r24-r31 throughout and calls those
  routines directly at the original stack pointer. 0x1014c490 asks the same of the human whose turn it is and,
  unlike 0x1014c2e0, never checks that the club's manager has a human's id.
- 0x1014bf80 (is a key in a human's list) leaves r4-r8 as the original does on every path: callers read r5-r10
  after it, and the original holds r8 = record + 0x10000 across the binary search, which leaves r8 alone. Without
  it the same-save-continue capture ended with a different stack byte. The native contract's checker does not
  compare r4-r10, so only a pair finds this; `tools/register_contract.py --after` lists the callers that read them.
- 0x1014b690 (remove a key from every list) returns from inside its loop at the first record with no list, and
  after the loop sorts the list of whatever record r29 last held: when the loop never runs, the caller's r29.
- The six squad routines (0x1014c890..0x1014d300) read the tactic-slot byte unsigned and use slot 0 for slot 1.
- 0x1014a300/0x1014b0a0 read and write the records in the saved game (`human_manager.dat` inside the save): the
  saved game's version (TOC -0x7b74, through its absolute value) selects older layouts below 0x3e021 (tactic slots
  as 0x1e5c-byte images), 0x3e005 (the list as sixteen words) and 0x3e001 (the humans' staff byte +0x65 set to 20).
  They hold r13-r31 as the original at each of their ~40 file calls per human.
- A case's answer for a routine of the unit fires only while that routine is not under check, so the run of all
  entries and the six block runs take different paths (as in FINANCE.CPP); coverage is measured over both
  (`.local/rewrites/human_manager/covrun.sh`). The realloc failure of 0x1014b810 is reached by answering the heap's
  own resize 0x10774f40, which the realloc facade dispatches; the facade itself runs in place in the original.

## DISPLAY.CPP: the display table, its input, drawing and network form

32 routines, 0x10718b40..0x10725a00 (`tools/display_audit.py`, `native/display_*.cpp`, `cm-display-checks`). The main
object (TOC -0x7bb0) owns two display tables (+0x2c68, +0x12d6b0) and, per human row of 0x2c0 bytes, the one in use
(+0x24). A table addresses its fields as `addis rX,table,0x13` plus a negative displacement (`display::table` names them).

- Takes three entries over from older builder owners: the table's reset and destructor 0x10718b40 / 0x10718ba0 from
  aggregate_object and the unit's static initializer 0x107259a0 from engine_initialization (`DISPLAY_TAKEOVERS` in the
  generator, as SCRMAN took its constructor). Page 0x1071a is a turbo page: its hooks are the counter's semantic
  boundary, and the audit accepts either form.
- The adaptive interface's pins in 0x10718f60, 0x10718fc0 and 0x1071afc0 are carried by the C++: `screen_right` /
  `screen_bottom` stand where the original has 799 / 599, and 0x10718fc0 calls `draw_adaptive_background` at 0x10719120
  with r24 holding the table. The checker compares in 800x600; the adaptive checks exercise the rest.
- Search Filters (`0x10329fd0`) opt into New Screens using `form_layout.cpp` (Yoga v3.2.2's public C API) and
  `search_filter_layout.cpp`. Yoga only lays out the shell; original AutoGrid refresh publishes both drawing and
  input bounds. Its seven overlay grids share the field rectangle, while pitch decorations on the footer grid
  retain explicit overrides. Text, colors, fonts, popup ownership and `0x103308c0`'s draft/apply/cancel handlers
  remain original. Only local filter histories with a valid engine, draft and General/Attributes tab qualify.
  Yoga is isolated in static targets; upstream headers/build flags do not propagate to the simulation. Its MIT
  notice ships in the app. The focused checker compares original/adaptive transactions in disposable captures.
- Transfer proposals (`0x10417b60`) use the same Yoga layer for bounded section/column tracks, measured
  introduction rows, exchange lists and compact footers. `transfer_proposal_layout.cpp` preserves the original
  control order, history indices, rich-text links and amount-menu ownership; explicit column bounds survive
  the original in-place value refresh. New Screens off and 800x600 remain untouched. No proposal builder,
  command, negotiation or draft calculation is replaced. The focused capture check covers new/existing,
  pending and incoming footers, five-player exchanges, original edits/menus, discard and confirmation entry,
  and unchanged guest ABI, draft/records/history and RNG. Negotiated reset and competing-bid menus retain
  their original handlers; their specific flows are source-reviewed rather than exercised by this fixture.
- Playing-role contract negotiation (`0x10096c60`) reuses Yoga form tracks for Basic, Bonuses and Clauses.
  `contract_negotiation_layout.cpp` keeps original controls, indices, requested/draft terms and measured
  rich-text links; the two clause grids share an inner row rectangle despite their different insets.
  Field tracks reserve AutoGrid's scrollbar gutter from populated-row metadata, including before its
  first refresh. Visible-row capacity and scroll positions stay original. Local playing roles 11–13/15
  and tabs 1–3 opt in; staff forms retain their existing layout, while confirmations use the recipe below. New Screens
  off and 800x600 are unchanged. Original builders and negotiation rules remain responsible for terms,
  restrictions and actions; no new localization strings or generator hooks are needed.
- Loan terms (0x1042ca40) and immediate proposal/contract/loan-trial confirmations
  (0x1041eb10/0x1009dc00/0x1042efa0) reuse `negotiation_dialog_layout.cpp` behind New Screens.
  Bounded Yoga tracks align loan fields and restore buttons; a shared confirmation recipe preserves
  original text wrapping and measured hyperlink offsets in a centered column. Standalone titles and
  the contract's rich title grid retain their original styles. Scroll positions and disabled controls
  remain original; narrow overflowing confirmations retain legacy geometry when the original text
  column cannot fit beside the scrollbar. Gates distinguish person pointers, offer links (including
  the proposal's history-2 fallback), and contract roles. The message
  screens (offer decision from the news 0x10421fb0, transfer completion 0x10423270, transfer-list
  confirmation 0x1042a810, offer restriction 0x10420b50 and feedback 0x10421070, staff release
  0x1009e8f0) use their own dialog layout, `message_screen_layout.cpp`, described below. Existing-capture checks compare eight original/adaptive states, six window sizes,
  scrolling, loan edits/restoration, confirmation entry and read-only dismissal; final submission is
  hit-tested without dispatching a persistent transaction. No original builder or handler changed.
- Message screens (the six builders above) use `message_screen_layout.cpp`: their builders put a short
  message in the middle row of nineteen and size the buttons by a column specification, so the confirmation
  recipe gave a tall empty panel, and a four-button footer (completion: Back, No, Postpone, Yes) kept the
  classic geometry. The layout makes a dialog: a panel up to 800 wide centered under the title bars, as
  tall as the message rows plus one row of padding each side (at least five rows), the message rows
  compacted into it (the controls' rows keep their order and spacing; the grid's first/last row and row
  count follow), the text and its links shifted together to the new center, and the buttons (a grid
  footer of one to six columns or one standalone control) as one row of equal 190px cells under the panel,
  right-aligned to it, the block in the upper third of the content area. It declines on a scrollbar, a
  missing or duplicated grid, or a message too tall for the canvas. Gate: a career is open.
  `--message-screens` opens all six through their original openers (the loan listing too) on real records
  and checks, besides the usual ABI/records/RNG/picker/redraw/Off checks, the dialog geometry above.
  Unexercised: feedback reasons other than 1, restriction reasons other than 5, longer messages.
- Player transfer status (0x10428ab0) uses `transfer_status_layout.cpp`: the seven-column price grid and
  the two-column choices grid share one rectangle and one row table, so both get the same bounded panel
  (up to 960 wide, row height up to 28px). Only the widest label column grows; the minus, amount, plus
  and automatic cells keep their width, the intro paragraph and its links move together, the footer
  buttons are equal 190px cells right-aligned to the panel, and the price menu still opens at its
  control. Title and subtitle already follow the shell. Previous offers (0x10422600) uses
  `previous_offers_layout.cpp`: the same panel for its message grid, the subtitle grid and the single
  standalone footer button, with each centered text and its links moved by one shift. Gates: a career,
  a person in range (status) or an offer record with person and bidder in range. `--transfer-status`
  (eight price/choice states, price menu, edits, redraw) and `--previous-offers` (six message states)
  use the original openers. Unexercised: non-player persons, the Set action (hit-tested only), a
  previous offer whose person has no contract.
- Board Confidence (0x101c8fb0, MANAGER_SCREENS.CPP, opener 0x101c8ed0 from the Manager menu), Manager Statistics
  (0x101c4460, opener 0x101c42f0) and the FIFA World Rankings (0x100745f0, COMP_SCREENS.CPP, opener 0x10074550 from
  the Competitions menu) share `paged_screen_layout.hpp` and have a layout file each: `board_confidence_layout.cpp`,
  `manager_statistics_layout.cpp`, `world_rankings_layout.cpp`. All three build one content panel at the classic
  rectangle (a 16-row message grid at 110,155-780,540; a table at 110,170-780,535), optional standalone controls
  above it, and the Back/Next footer from the footer helper 0x1074b0a0, which already follows the canvas (100,H-45 to
  W-10,H-10) as one wide cell and one narrow one. The panel becomes up to 960 wide, centered in the content area, with
  row height up to 28px. Only the widest column of a table (managers, nations) takes the extra width: rank, club,
  status and points keep theirs, each cell with its original insets in its track; a one-column "no statistics"
  table keeps its measured message, shifted to the panel's center. Board lines keep their wrapping and move by
  the panel's left edge (their right bound by its right edge). The standalone controls above the panel keep their
  side: the left half (the board's two request links, the chosen-nation control of Manager Statistics) moves with the
  panel's left edge, the right half (the pager "." "*" "Pg n/m" "+" "/") with its right edge, text bounds with
  them; Manager Statistics' subtitle, which its builder lays at the classic 100,80-790,125, follows the shell like
  the others. The footer is one 340px block right-aligned to the panel, two equal cells (AutoGrid's equal-width
  flags at +0xbb2). The nation menu keeps the original popup, placed when it opens. The layout declines (classic
  geometry) on a missing, duplicated or scrolling grid; no page of these three builds a scrollbar, and the
  fixtures show the layout ran for every state the gates admit. Gates: a career for the two tables; for
  Board Confidence also a history club inside the database's club array. `--board-confidence` (the managed
  club and two others whose messages wrap differently), `--manager-statistics` (first page, a nation without
  statistics, two later pages) and `--world-rankings` (first page, a confederation with no nations, a middle and
  the last page) open them through their original openers on `tactics-views/initial.snapshot` and compare, at six
  canvases, panel centering/height, footer equality and alignment, toolbar sides, column widths (one column
  grows), text bounds, picker hits, in-place redraw, Off, and the original Back result and RNG, and each runs
  three mutants through the same checker (footer drift, classic panel, classic toolbar control). Unexercised:
  the other MANAGER_SCREENS builders and screens reached with other nations' histories in play.
- UEFA Coefficients (0x10074d80, COMP_SCREENS.CPP, opener 0x10074d00 from the Competitions menu), Hall of Fame
  (0x1033fcf0, opener 0x1033fc60 from the Game menu), Manager Status (0x10338b40, opener 0x10338a90, dispatcher
  action 0x3fc) and Job Information (0x101c74e0, opener 0x101c7370 from the Manager menu) are one more table family on `paged_screen_layout.hpp`: its `layout_table_screen` takes the table's
  classic rectangle and column count (`uefa_coefficients_layout.cpp` 110,145-780,535 with six columns;
  `hall_of_fame_layout.cpp` 110,170-780,535 with five; `manager_status_layout.cpp` 110,145-780,535 with three;
  `job_information_layout.cpp` 110,170-780,535 with five, or one column holding a centered message when there are no
  jobs) and does the same pass as the rankings: a centered panel up to 960 wide with rows up to 28px, only the widest column
  (nation, manager) taking the extra width, standalone controls above the table kept on their side (the Hall of Fame's
  year-range control on the left edge and its nation control on the right) and the compact Back/Next footer. The UEFA
  table always has a scrollbar (52 nations, 17 rows with the header as the first scrolled row; the scroll offset is
  history slot 0). The original grid keeps 24px for it at the right edge, and the layout leaves it: the last
  column's track runs to the grid's edge, so its cells stop 24px short, and the rows, last row, offset and flag are
  not touched. Manager Status owns an invisible link per row with explicit bounds spanning the row; they span the
  panel. Job Information lists the clubs of the chosen nation whose manager's job is insecure: a club enters
  the list when a short at +6 of its 0x4c-byte statistics row is below 4050, so a capture without vacancies is
  given some by writing that short for clubs the original "has a manager" test accepts; the table then grows a
  scrollbar from the seventeenth job (history slot 1 is its offset). `--uefa-coefficients` (top, offset 17, offset 35), `--hall-of-fame` (the reference table, an empty table and
  twenty or seven managers in the disposable capture copy, with the full table checked before and after layout), `--manager-status` (the capture's one
  human manager) and `--job-information` (no jobs, five, sixteen, twenty and twenty scrolled, the written rows
  compared before and after) check, at six canvases, centering, height, footer equality and alignment, toolbar sides, column
  widths, the scrollbar gutter and scroll state, text bounds, picker hits, in-place redraw, Off and the original Back
  result and RNG, with mutants (footer drift, classic panel, classic toolbar control or subtitle, a cell under the
  scrollbar, a row link at its classic span). The adaptive layout fixtures leave popup placement, the
  Job Information country selection, a Manager Status with several managers in a resized window,
  UEFA coefficients with real values (a new world
  has zeros) and the sort links' effect unchecked. The synthetic ranking dates show 1970.
- The manager's job confirmations and the holiday dialog (Manager menu). Applying for a job (builder 0x101c8730,
  opener 0x101c8650, called from a CLUB_SCREENS routine at 0x1005ea84; the menu path was not traced), rescinding the contract (0x101c8b60, opener 0x101c8a80 through the wrapper 0x101aa650, dispatcher
  actions 0x41c/0x41d, argument the club) and retiring (0x101c98c0, opener 0x101c9880, action 0x3f2) are message
  screens with their panel at 110,145-780,535 instead of 110,140-780,545 (a question, a Yes/No footer of two
  columns), so they share `message_screen_layout.cpp`, which now accepts either panel rectangle; the dialog, the
  text carried to the new center and the two 190px buttons under the panel are as described above. Holiday
  (0x101c9eb0, opener 0x101c9e70, action 0x3ef) has its own `holiday_layout.cpp`: an intro paragraph above a
  thirteen-row list of seven settings, each a text with a link measured to its current value, and a Yes/No
  footer. The panel is centered and at most 800 wide, keeps its classic height (the rows keep theirs), the
  settings' text and links move with the list's left edge (a full line also follows its right edge, a link keeps
  its measured width), the intro spans the panel and the buttons are equal 190px cells right-aligned under
  it; the layout declines on a scrollbar, a missing or duplicated grid or a canvas too short for the buttons.
  Gate: a career is open. At a width of exactly 800 the bounded panel is the classic one; the checker then
  tells that the layout ran by the footer. `--message-screens` gained the three confirmations (opened through
  their openers, answered No) and now runs mutants (classic panel, a button drifted, a button inside the
  panel, text off the panel's center) through the same checker; `--holiday` opens the dialog and flips its
  settings through the original handler (first, second, third, all), at six canvases, and compares records,
  RNG, the link texts and the No result with the original, with mutants (classic panel, footer drift, footer
  at the bottom row, a setting at classic bounds, the intro at its classic span). Unexercised: Yes (it starts
  the holiday), the confirmations' Yes (they change club or end the career), the other languages' longer
  texts, confirmation texts that wrap to more lines than the three clubs of the fixture give.
- The transfer dialogs of TRANSFER_SCREENS (all eight builders from 0x1041f8f0). Their openers' arguments, read from the
  rewritten openers in `transfer_screens_confirmations.cpp` and the callers: bid rejection 0x1041f8f0 (opener
  0x1041f830(link, link): the offer link is history 0, and history 1 when 0 is empty; history 2 holds the chosen reason; opened
  from the offer decision's Reject and the proposal screen's refused offer), remove the exchange player from a
  proposal 0x10422b50 (opener 0x10422ac0(link, person ID)), add to the shortlist 0x10424f80 (0x104248a0(person, mode)),
  set a player as the first or second to compare 0x104249e0 (0x10424930(person, _, which)), withdraw a bid 0x104265c0
  (0x10426550(link)), release a player 0x1042ae90 (0x1042ae20(person)), end a loan early 0x1042f7c0 (0x1042f670(person); it
  opens only when the original's eligibility test passes, otherwise the original shows an error dialog and no
  builder runs) and the trial period selection 0x1042b580 (0x1042b500(person); history 1 is the weeks, 1 to 4). Six
  are message screens (one-column panel at 110,140-780,545, a No/Yes footer of two columns), so they only
  joined `ScreenTemplate::message_screen`: the dialog, text carried to the new center and 190px buttons are as above.
  The trial period is the same panel as a grid of seven columns holding one row (label, minus, weeks, plus) with
  no explicit bounds, so `message_screen_layout.cpp` now accepts a seven-column panel: the cells come from the
  columns AutoGrid measured for the classic rectangle (`paged_screen::ColumnMap`, only the widest column, the
  label, takes the extra width) and are written as explicit bounds. Bid rejection has its own
  `bid_rejection_layout.cpp`: a two-column panel (a narrow marker column and a wide one) with two full-width lines
  (explicit bounds), seven choices (the first three always offered, four restricted reasons either buttons or
  disabled labels) and a footer of two buttons (No/Yes) or three when more than one offer is pending (No/All/Yes).
  The panel is centered, at most 800 wide and as tall as its last used row plus one (trailing empty rows are
  dropped through `set_rows`/`resize_rows`, keeping the used-row range and scroll), full lines follow both
  edges, links keep their measured width, the choices follow the wide column, and the footer's buttons are
  equal 190px cells right-aligned under the panel; it declines on a scrollbar, a missing or duplicated
  grid, a footer of another size or a canvas too short. Gates: a career is open; bid rejection also needs the
  offer (history 0, else 1) to name a person inside the database. `--message-screens` gained scenarios 10-21 (the
  six builders, shortlist add and remove, compare first and second, a release with and without compensation, the trial period at 2, 1 and 4
  weeks, with a cell-order/width check for the seven-column panel and a mutant that moves the plus button out of the
  panel) answered through their No or Back; `--bid-rejection` (new, `adaptive_bid_rejection_checks.hpp`) builds one
  offer, two chosen reasons, two pending offers (the manager's offer array and the first offer's chain list written
  in the scratch copy, which gives the three-button footer), and the offer in history 1, at six canvases, with
  mutants (classic panel, a drifted button, the footer at the bottom row, a line at classic bounds, overlapping choices) and the
  gate's refusals. Unexercised: the Yes and All buttons (they send offers, shortlist or release players, withdraw
  bids), the screens' text in the other ten languages, bid rejections with more than two pending offers or with reasons
  other than those the fixture's offers allow (its choices are a mix of buttons and disabled labels).
- Arranging a friendly tour, Credits, Web Sites and the text entry dialogs (a fifth batch of the legacy screens, all
  layout-only). The friendly screens are CLUB_SCREENS builders reached from the club screens' handler (control type 0xb,
  opener 0x10045800(club)): Choose Country (0x10045930; history 1 is the chosen nation, 4 the "available only" filter) is
  a four-column table, two nations per row (name, confederation, name, confederation), sixteen rows and a scrollbar, a
  Filtrar control above its right edge and Cancel(3)/Next(4); Choose Dates (0x10043b00; history 1 is the page, 1 to 20)
  is a six-column table of seventeen rows, a pager of five small controls in the subtitle's band (632-785 x 85-105) and
  Back/Next (Next becomes action 10 once an available date, action 8, is chosen). Both use
  `paged_screen::layout_table_screen` (`friendly_layout.cpp`), which gained two options: `grow_mask` (the two name
  columns of the countries share the extra width equally; every other table still grows only its widest column) and
  `pager_band` (the pager keeps its offsets and its right end follows the panel's right edge; the other chrome rules
  are unchanged). Credits (0x105e9ad0, opener 0x105e9a40, Game menu action 0x42b and the start menu) and Web Sites
  (0x1062c380, opener 0x1062c300, action 0x42c) are one-column text tables of measured text areas (`info_pages_layout.cpp`;
  Credits has a section menu at the left above a sixteen-row scrolling table, whose measured lines reach four pixels into
  the 24px scrollbar gutter in the original and keep that), with Back/Next; their gate needs no career, because the start menu opens
  them. The text entry dialogs (`text_entry_layout.cpp`) are the player's nickname (builder 0x103ac1c0, opener
  0x103ac0d0(person), Cancel(52)/Remove(53)/OK(51)) and Send Message (builder 0x102d0500, opener 0x102d02b0(person or
  instance), Cancel(7)/Send): a title, a subtitle, one edit control at 150,310-740,370 and a footer grid at 100,555-790,590 of
  two or three columns. The edit control becomes at most 800 wide, centered under the title bars and in the upper middle
  of the content area (rectangle and text bounds move together; its height stays 60), with equal 190px buttons
  right-aligned under it; any other arrangement stays classic. Gates: a career is open (friendly screens, text entry);
  none beyond the local non-modal screen for Credits and Web Sites. The checkers are `--friendly-countries`,
  `--friendly-dates`, `--credits`, `--web-sites` (the shared `paged_screen_fixture`, now with `PagedOptions`: columns that
  may grow, the pager band, the footer's back action) and `--text-entry` (`adaptive_text_entry_checks.hpp`): the countries
  in available and all-nations states, the dates on the first, fifth and last page and with a date chosen, Credits on the
  first section, the last section, scrolled and with no career, Web Sites with and without a career, the dialogs for the
  nickname (three buttons), a message to a person and to the manager (two buttons), each at six canvases (the layouts
  ran at every one: the footer is no longer at the classic strip), comparing controls, actions, records and RNG with
  the original, answering Cancel in both runs, and mutants (panel at classic coordinates, a drifted footer button, a
  toolbar or pager left behind, a cell under the scrollbar, the edit control at its classic rectangle or its text bounds left
  behind, the footer at the classic strip). Unexercised: the screens after Choose Dates (Next from the dates screen did not
  open another builder in the fixture), typing into the edit control (the original picker does not report it either,
  so only its rectangle and bounds are checked), the nickname's Remove/OK and Send (they change records or send mail), the
  other ten languages' texts, and the Credits and Web Sites text lines' look at 3200 pixels (the lines keep their measured
  extent and sit in the panel's middle).
- Eight more builders joined `ScreenTemplate::message_screen` (sixth round): have a player scouted 0x103ac810 (opener
  0x103ac780(person, flag), Yes 55 / No 54; from the person screens' action menu), the "choose two players" notice 0x103acc50
  (opener 0x103acc10(person); the Compare action 1076 opens it when fewer than two players are chosen; one OK, 56), and six
  screens opened from **news items**: the Intertoto place 0x10075410 (opener 0x10075380), a job offer 0x101c94e0 (0x101c9350),
  a player's transfer request 0x10093bd0 (0x10093ae0, three buttons, Back 34 first), the two "invalid squad" notices of the
  national teams 0x102bd090 / 0x102bd920 (0x102bcec0 / 0x102bd7f0; lines pre-wrapped at 115..775 and one Ok button
  at 110,555-780,590, which the layout now also accepts as its standalone button) and the friendly tournament invitation
  0x10049550 (0x100493c0, three buttons). A news-driven opener takes (the manager's person, the item's ID): the screen's
  history holds that pair and the builder fetches the item again through 0x102ccdd0 and reads its payload words
  (0x102cb570). Fixtures can therefore publish one with the original constructor and queue insertion (`TransferScene::news_item`:
  0x102bdf90, 0x102cb4b0 per word, 0x102cbc10; the ID the queue gives is its +0x10 field) instead of needing a real
  event; the answer handlers of these screens may mark the item or change the person, so `--message-screens` compares those
  records between the original and the adaptive run instead of requiring them unchanged. Where the club sits in the payload
  differs per screen: word 0 (job offer, the first squad notice, transfer request with the player ID in word 2), word 1
  (Intertoto, invitation) and word 4 (the second squad notice); the probed openers do not check the item type. Unexercised: the confirming buttons (they sign, answer
  or remove news), a real item of each type, other languages.
- Seventh round of New Screens: nine more builders and two new layouts. Seven joined `ScreenTemplate::message_screen`
  (`--message-screens` scenarios 30-36): the "disk full" and "not enough memory" notices 0x10340db0 / 0x10341120 (openers
  0x10340d40 / 0x103410b0 without arguments; two pre-wrapped lines and one Ok at 100,555-790,590; Ok 51 / 52), "take control of
  a club" 0x1033bdc0 (opener 0x1033bd50(club); No 32) and "reassume control" 0x1033c970 (0x1033c900(instance); No 37), and three
  news-driven questions: entering the English cup in a later round 0x104c65a0 (opener 0x104c6510(instance, item ID); the
  competition name comes from a global the news handler sets), a player's appeal against his punishment 0x106fcbb0
  (0x106fc7f0, which reads fourteen payload words: person index in value 4) and the ultimatum to the board 0x10702ba0
  (0x10702a40). `disciplinary_layout.cpp` lays out two grids that share one rectangle at 110,140-780,545 as one panel: the
  disciplinary action on a player 0x1010ff90 (opener 0x1010fef0(person), from the person action handler at 0x103a7edc /
  0x103a9e1c; a seven-column grid with the intro line, the action row "label - level +" and the reason heading, a two-column
  grid with the five reasons, Cancelar 4 / Confirmar 5), the press question 0x1067bea0 (opener 0x1067b920(instance, item ID);
  three explicit lines, three replies 5253, Cancel 4252 / Ok 4251; its seven-column grid has an empty column the column map
  would refuse, so it is only read when a control needs it) and the role in the club 0x100952b0 (opener
  0x10094ae0(person, 0, 0, 1) as the transfer-request flow calls it; two two-column grids and the Back/Choose footer). The panel
  is centered, at most 800 wide, as tall as its last used row plus one, the wide column of each grid takes the extra width, the
  intro line and name link follow the edges, and the buttons become equal 190px cells under the panel. `head_to_head_layout.cpp`
  lays out the club screen's "Last meetings" 0x10041550 (opener 0x100413b0(club, club), from the club handler at 0x100399b4):
  the eleven-column summary (one column measured empty: `ColumnMap::read` takes `allow_empty` and up to sixteen columns) and
  the meetings table become one panel of at most 960, the summary at its height and the meetings as tall as 28px rows allow, the
  View and Filter menus on their sides, the Back/Next buttons right-aligned. Checks: `--disciplinary` (six states: three levels
  and reasons, two press states, the role screen; answers compared with the original, the press ones with the news queue too;
  a reason is highlighted under the mouse, so colors are not compared between runs), `--head-to-head` (three club pairs; the world
  holds no earlier meetings, so the cells are empty) and the new message scenarios, each at six canvases with mutants refused.
  Unexercised: the confirming buttons, a real news item for the four news screens, the history cells of the head-to-head table,
  other languages. Still classic: 0x10048e00 / 0x1004a4a0 (their openers look the friendly up in a table that is empty in the
  capture), awards, competition 0x10073d00, national team 0x102bc400, the transfer-rules article 0x106ff680.
- Eighth round of New Screens: twelve more builders, three new layout files and one new test per family. The national team squad
  screen 0x102bc400 (opener 0x102bc340(person, squad, limit-notice flag) from the person action handler at 0x103a8da4 / 0x103a8e4c;
  squad 0 main, 1 reserve, 2 Under-21; it needs the manager's international side in the instance at +0x20, which the check sets on the
  disposable copy, else the builder raises its own error dialog) is a message screen: a confirmation ("remove X from the squad?",
  No 1 / Yes 2) or the "only N players may be selected" notice (Ok 1), so it joined `message_screen` (`--message-screens` scenarios
  37-40), as did the confirmation 0x10702580 (opener 0x10702470(person, flag) from the person action handler at 0x103a7b6c / 0x103a7bd8 /
  0x103a9aac: flag 1 grants the player a special two-week holiday, flag 0 sends him to a spiritual counsellor; No 2 / Yes 3; scenarios 41-42).
  The Manager menu's meetings with the board 0x105d6ac0 (opener 0x105d6a20(club), from the handler at 0x101c92a8) and with the league
  0x106ee9a0 (0x106ee900(club), 0x101c9304) have the disciplinary dialog's two grids (an intro line over seven columns, the options in two)
  and a Cancel/Confirm footer: they joined `ScreenTemplate::disciplinary` (`--disciplinary` states 6-7). `paged_table_layout.cpp` hands a table at the classic content rectangle to the shared table recipe: the awards of a competition, the award's list over the seasons 0x10000180
  (opener 0x10000070(subject), where the subject is the `+8` word of an entry of the awards table `*(toc -0x7bb4)`, 29 categories; with
  the Ver menu above the table or without it; empty in the January 2002 capture, which shows the one centered message) and the nominees
  of an award 0x100026d0 (opener 0x100025b0(entry): entry `+0x24` is {record pointer, short count} and each 16-byte record names a
  person index and a club index; the check writes 0, 3, 16 and 30 records there), and the friendly tour's invited clubs 0x10048450
  (opener 0x10048330(link to a club, 0) from the club handler at 0x1003a1d4 and the dispatcher at 0x102a880c: four columns, the managed
  club's own tournament at 170 with a disabled "invite another" button, another club's at 145; the capture invites nobody, so the cells are empty). `tabbed_page_layout.cpp` is the shape of a page
  with a tab bar (two grids over 100,T-790,T+35 plus the body at 110,<top>-780,545, optionally a second bar under the body and a
  filter pair, page controls or a summary line above it): the transfer rules article of the news 0x106ff680 (opener
  0x106ff550(instance, item ID), four tabs at 140, lines pre-wrapped at 115..775), the Historial 0x10145290 (opener 0x101451d0(tab 0-4))
  and the game database 0x10106840 (opener 0x10106530(tab 0-3): nations, clubs and staff as a three-column list of 16 rows with a
  filter pair, page controls and a summary line), and a club's Historial 0x1003b7f0 (opener 0x1003b3a0(club); tabs above, four under
  the body). The page becomes one centered panel of at most 960: the tab bar spans it with equal tabs, the body is as tall as its rows
  can use (28px each), the second bar sits under it, the filter pair and page controls keep their side, a summary line spans it and the
  Back/Next footer is right-aligned. `centered_dialog_layout.cpp` moves a fixed dialog whole to the middle of the canvas (every grid,
  standalone control and measured text area by half of the extra width and height, sizes unchanged): the friendly tour's tournament
  setup 0x10046de0 (opener 0x10046c80(club); a frame at 170,137-719,461 with the option rows and Cancelar/Ok). Checks:
  `--awards` (two lists, four nominee states), `--invited-clubs` (two states), `--tabbed-pages` (four article tabs, four Historial tabs, four database tabs, two clubs),
  `--centered-dialog` (two clubs; the options' commands are compared, Cancel and Ok leave through the screens that opened the dialog,
  which the fixture does not have), each at six canvases with mutants refused. Unexercised: populated invited clubs and a populated award list (nobody has won an
  award in the capture; the layout reads the grid's column count and hands any table of up to eight columns to the recipe), the
  Historial and club Historial bodies (a tab's sub-builder fills them from text files that the check platform does not have: the
  bodies are one empty row), real news for the article, how a player reaches the tournament setup, other languages. Still classic:
  the competition team comparison 0x10073d00, the club Historial's file-backed sibling 0x101434a0 (needs its text file), the
  0x100465c0 / 0x10048450 / 0x10048e00 / 0x10054810 and the rest of the list in
  `.local/rewrites/screens/NOTES.md`.
- Non-playing profile pages and Compare Players (STAFF_SCREENS.CPP, `staff_profile_layout.cpp`, checks `--staff-pages` and `--compare-players`
  in `adaptive_staff_views_checks.hpp`, both on `world/ref-week/initial.snapshot`). The profile builder `0x10389ce0` (opener `0x10389660`; history
  values 1 section, 4 view, 5 history view) already adapted the Info page of non-players; `layout_staff_page` now gives their other pages the same
  bounded frame (at most 1500 wide): Injuries & Bans (a message), Contract and Transfer (two-column tables, or a message without a contract), History
  (view 1 the career, view 16 the manager statistics) and the Info page of the club chairman (status 1, no attributes table). The table keeps its rows
  at most 32px, the job title sits right under it and Back/Next is compact. The gate admits them for any non-player with a staff record and view 1
  (status 2 is never opened), and History only for views 1 and 16. Compare Players `0x1038e350` (opener `0x10389bf0`; the two players are slots 1 and
  2 of the manager's comparison list, `0x103101b0`) is mapped to the player_details template and laid out by `layout_compare_players`: its tables are
  bands that share a rectangle, restacked with their classic gaps and rows up to 32px; the text spanning the last two attribute columns follows them.
  Unexercised: a career or manager-statistics page with real records (its list is read from game files that the check platform lacks, so the fixture
  takes the first person whose original page builds, whose lists are empty), the second profile view of a person who is both player and staff
  (history value 4 = 1 or 2: attributes above the player's season table) and the Compare Players text view (value 4 = 1), all still classic.
- Squad Numbers and the European Squad (CLUB_SCREENS.CPP; one builder, `0x1004a4a0`, with the handler `0x10052740` and the destructor
  `0x10054680` in the descriptor at `0x108b876c`). History 2 tells the mode: 1 is the squad numbers (history 3 is 1 for the forthcoming
  season, 0 for a change during the season), 2 the European squad. Three openers push the 19 history values: `0x10049f80(instance, news
  ID)` and `0x1004a200(instance, news ID)` from the news (the squad numbers of a news item of type 24 or another type; the European squad with
  payload words 2, 4 and 5 as histories 11-13) and `0x10049c10(slot)` from the routine at `0x1029ab28` that runs before a match. The classic
  screen is the menus (View, Sort by) at 110,145-360,165 and Auto/Clear (actions 3 and 4) at 530,145-780,165, a heading at 110,170-780,205,
  the numbers 1-25 and 26-50 as two grids of 25 buttons (110,210-780,230 and 110,515-780,535: a taken number is a disabled cell, a free one
  has action 5 and the number as payload; every number button and every player's number box is a drag source and drop target, kind 0x46, and dragging a free number onto a player's box assigns it, as the driven classic screen showed), the squad as one grid of eight columns
  (number box, marker with action 2011, name with action 2007, positions; twice) and twelve rows at 110,235-780,510, and the Back (11) and
  Submit (12) footer. The builder made the cells of every player (twenty rows for forty) and left the rows after the twelfth hidden
  behind the scrollbar, so the layout can show more of them with the same row machinery as the other lists (`show_rows`, `set_rows`,
  `resize_rows`). The European squad has no strips; its list is at 110,210-780,495 with the counter line at 110,500-780,535, and
  its other views are tables of thirteen columns that the layout does not know and leaves as built. `squad_numbers_layout.cpp`:
  a panel centered and at most 960 wide; one header row with the menus at its left edge and Auto/Clear at its right edge; the fifty numbers
  as one palette of two equal-button rows (24px each, 2px apart) directly under it; the heading and then the list, whose rows are 21 to 24px apart
  and which shows as many rows as the canvas holds, the whole squad when it fits (the scrollbar is then gone, as in the other lists);
  a half of a row keeps the classic widths of its number box (32), marker (27) and positions (89), the name takes the width the panel adds,
  and a gap of up to 24px grows between the halves; the counter of the European squad follows the list; and the shared compact Back/Submit
  footer at the panel's right edge. Rows hold two players each (the builder's grid has eight columns), so three player columns were not
  possible without moving cells between rows. The layout declines (classic geometry) when a grid, the heading or the counter is
  missing or duplicated, a list cell already has bounds of its own, a name would be under 100px or twelve rows do not fit. Gate: a career
  is open. `--squad-numbers` opens each state through its original opener on the reference week and drives the original handler: the
  forthcoming season, the current season, the European squad, another sort (a Sort by item, delivered by index as `popup N` does), Auto
  then Clear and another European view, each at seven canvases with mutants refused (list or Auto/Clear at classic coordinates, a
  drifted footer button, the heading at its classic place, a list cell at classic text bounds, a number button out of its row, the
  counter at its place, an uneven row), a screen without its heading left as built, and the records, the numbers the club gives its
  players, RNG, texts and the Back result compared with New Screens off. A driven run (`game_driver.py`, 1800x1035, the news item
  "Numeração do plantel" of 4 Aug 2001 and its Responder button) showed the layout, a changed sort and the heading following it. Unexercised: the
  drag of a number onto a player in the new layout (the check proves only that no rectangles overlap, since the click picker never
  answers for action 5; the driver's drag assigned 42 to a player at the classic 800x600 canvas, but at 1800x1035 the release landed on
  the same player name whatever the two controls, probably the real pointer, so it proves nothing), Submit (it opens a dialog and changes the club's numbers),
  the opener before a match, a squad of other sizes than the fixture's forty and other languages.
- FILE_SCREENS' generic message box and the confirmation before a match. The box (render 0x100f08c0, opened by
  0x100f05a0 and the long-text twin 0x100f0720; every opener shares the render: Exit the game, Restart the game
  and the other questions of the menu bar, the file screens, SETUP and SEARCH_SCREENS, the tactics formation
  prompts) draws its wrapped message through `add_text` into a one-column grid at 110,145-780,535 (one control
  per wrapped line, with explicit bounds) and a No(1)/Yes(2) table or a standalone Ok(3) at 100,555-790,590,
  which is the shape `message_screen_layout.cpp` already knows, so the builder maps to `ScreenTemplate::message_screen`
  and no new layout file exists. The pre-match screen (render 0x1029ad50, opener 0x1029ab60 called from
  MATCH_SCREENS' 0x1029a680 when a single-player manager's next match starts, handler 0x1029cd10) lists the
  line-up's problems (the scan of the eleven and the substitutes at 0x1029ae08...) and ends with "Proceed to the
  match ?" (string pool +0x1a2f); it builds the same grid and a No (action 2) / Yes (action 3) table, so it maps
  to the same template. 0x1029a680's other branch (network games) shows "Waiting for other players...", which stays
  classic. Gate: the generic box is adaptive in the local group with or without a career (its layout reads no
  record); the pre-match screen needs a career like the other message screens; a secondary (modal) group, a
  network session, a scrollbar in the grid or more than 30 rows leave the classic geometry. `--message-screens`
  gained nine scenarios: quit (parent 0xb), restart (0x3d), quit and a notice without a career, short and long
  Ok notices, long questions and the pre-match confirmation, answered No/Ok through the original handlers
  (the pre-match No sets the two globals at -0x7e60/-0x7e5c and returns -9, compared with the original); the
  existing mutants run on them. The pre-match fixture fills the human manager's slot (0x102aa3d0(0), +0xec the
  match record, +0xf0 its home club) the way MATCH_DAY 0x101cbbe0 does; the record is synthetic (clubs, home flag,
  five substitutes), so its text is the fewest lines the builder gives.
  Two things the box taught the shared layout: the builder makes one grid row per line, so a message of 15 or
  more lines had its padding rows hidden and its last line squeezed to nothing (the layout now shows the rows it
  adds), and rows are no longer fixed at 28 pixels: a long message takes down to 21 so its buttons stay on the
  canvas, and one that cannot is left as built (the 16-line scenario declines at 801x601 and 1440x600, runs at the
  larger canvases; the checker asserts both). Unexercised: Yes (quit calls exit, the line-up's Yes starts the
  match), the other openers' texts and colours, a pre-match screen with the problems of a real squad, a message
  with a scrollbar, the tactics prompts' parent values. The fixture is a world snapshot
  (`.local/benchmarks/world/ref-week/initial.snapshot`); the ctest line needs `ui/tactics-views`, which a rebuilt
  `.local` does not have yet.
- Club information (section 5, builder 0x1002f1e0) uses `club_information_layout.cpp`.
  Shared Yoga tracks bound table width and row spacing. Finance/Income/Expenditure (history27 low bits
  2/4/8) retain their backing/text layers, 10px inset, five column weights and 14-row capacity. Their
  read-only eligibility keeps the original human-control and holiday/away veto. General Info (1) and
  Stats (16) are public for normal and national clubs: metadata remains compact, staff gains up to 30
  visible rows with the original scroll clamp, and statistics retains its original 17-row capacity.
  Growing staff capacity also initializes the newly exposed row weights at +0xbd0; the original
  constructor initializes only its first seven weights, so changing capacity alone creates empty hit rows.
  Staff heading/underline keep their measured width; nation/person links remain whole-cell actions.
  The existing club-bottom hook preserves original construction bounds; the postpass recognizes actual
  grid shapes and moves lower tabs, heading/menu and explicit text coordinates. Original commands,
  accounting queries, records and RNG remain authoritative; network groups keep legacy geometry.
- Club Next Match (section 3, 0x1002a930) uses `next_match_layout.cpp`. The common bottom pin
  preserves original construction at 545; a postpass bounds width to 1600 and grows the original
  3:5 body up to 30 rows, initializing new row weights and using the original scroll clamp. Both
  original 500/545 bottoms and the one-column no-fixture message retain their own structure.
  Rich text emits a kind-1 base before its kind-2 links: left and value groups can share a row,
  so each base establishes the shift inherited by its links. Value bases use their actual 355/362
  origin rather than inferring the original pre-count's gutter. Typography, measured widths,
  commands and fixture queries remain original. Focused checks reuse a captured fixture and
  original date commands; missing player-history archives are temporarily marked absent through
  the reader's existing size=-1 path and restored before layout/record comparisons. Current-season
  data remains captured; archived-history rendering is outside that fixture's evidence.
- Standard league standings (COMP_SCREENS.CPP builder 0x10065340, section 1) use
  `league_standings_layout.cpp`: bounded shared tracks, original eleven column weights,
  up to 30 rows including headings and separators, and aligned tabs/View/Print/stage controls.
  Overall/Home/Away retain the original sorting and commands. Separator X overrides follow
  the actual scrollbar gutter; newly visible rows receive unit weights before the first refresh.
  Future/unavailable messages keep their original measured text, wrapping and row capacity.
  Eligibility reads the selected stage directly; unresolved stages opt in only when every
  possible stage is supported. Never call 0x10450a50 from layout: its virtual predicate can
  finalize league records. Compact groups keep their eleven-column standings at the original height. The six-column
  fixture list below uses the original font-2 row height and no frame inset, and gains up to
  30 rows. Its scroll position is independent of the standings and their qualification lines.
  Captured short/28-club leagues cover menus, scroll transitions, links, records/RNG and ABI;
  controlled fixtures cover message states, indexed-stage eligibility and stage-command reset.
  Section 1 also adapts the nine-column knockout draw built by 0x10067d50. The list starts
  below the original optional stage selector, round title and live draw toolbar. The original
  builder still formats both legs and assigns team and score actions. The Copa do Brasil
  draw-date message, friendly cup live controls and European qualifying playoff with a real
  switch back to its group stage are covered by the existing disposable UI capture.
- The competition screen's Results, Calendar and Match Dates tabs (sections
  2–4 of `0x10065340`) use `competition_fixtures_layout.cpp`. The layout
  preserves the original fixture cache, column weights and link payloads and
  expands the visible rows to 30 on taller canvases. Explicit date-group
  labels and underlines follow the list inset, while empty messages retain
  their measured width and center. Original date navigation, competition
  tabs, Print and Back/Next share the adaptive bounds. The local eligibility
  check does not query or resolve a competition stage.
- The competition screen's remaining tabs (sections 5-10 of `0x10065340`, dispatched through the builder's
  jump table at TOC-0x5778) use the same `competition_fixtures_layout.cpp` and are eligible for any
  competition: 5 and 6 (`0x1006b190`, `0x1006b510`: the two-block team lists, four equal columns, type-0 grid
  at 110,125), 7 and 8 (`0x1006c200`, `0x1006c7b0`: season statistics under the season menus at 110,125 and, for 8,
  655,125; four columns weighted 2/12/10/3), 9 (`0x1006b9d0`: the group table, seven or eight columns, with a
  stage menu and heading band only when the competition has stages) and 10 (`0x105c6250`: the club ranking, seven
  columns, or its one-column message). The body grid is recognised by its original shape (top, column count, type);
  it becomes the bounded centered panel (1600 px at most), the rows grow to 30 with the original scroll clamp and
  weights for the new rows, season menus keep their sides, the heading band follows the panel. The team lists fill
  their rows in two blocks (`half = rows` when the data fits), so they grow only up to their data (`last + 1`) and the
  panel height follows the rows. The history screen's seven sub-builders (`0x10070340` ... `0x10072860`) were
  already covered by `competition_history`. Check: `--competition-tabs` (ref-week snapshot, competitions 262/404/406;
  tab 9 is exercised on a private 40-club record in the 24-byte layout the builder reads, with and without
  stages) at five canvases, classic restored with New Screens off, game/guest state unchanged, a tab switch through
  the original handler, two mutants refused. Not exercised: tab 5 and 6 with more than two blocks of data (the snapshot
  has 17 entries), tab 7/8 season menu popups (they open from controls without an action of their own), other languages.
  Still classic: the competition team comparison `0x10073d00`. Its chart is painted into the canvas pixels by the
  builder (`0x1073b580` at 115,150-605,530, the chart object is freed before the layout runs), so moving the
  grids would leave the picture behind; adapting it needs the chart redrawn at the new rectangle.
- The stand-alone Latest Scores screen (MATCH_SCREENS.CPP builder 0x1028ee30, opener 0x1028eca0 called by MATCH_DAY 0x101cb9d0 for each
  group of the day's queue and by the menu bar, handler 0x1028ef40 with the screen's own commands in 0x10299ec0: 5 chooses a group, 6/8
  turn the page, 7 toggles automatic paging) uses `latest_scores_layout.cpp`. It builds the same list as the live match's tab 8 through
  0x10297e30/0x102988f0 (history slot 0 = 0 selects this wide variant): a 4-column list at 110,145-780,535 whose 17-row page capacity
  is fixed by the builder (history slot 15), so the layout bounds and centres the list (up to 1320 px, rows up to 28 px) and keeps the
  page; the title, the competition name with its link (145-640), the group drop-down (105-120, present when the queue marks two or more
  groups, +0x2d) and the three pager controls (666-785 at y 85-105) follow its edges, and the footer becomes the compact equal Back/Next.
  The headings' measured bounds (125...) shift with the list, and the refresh 0x102988f0 sends its bounds through the interpreter's
  `live_match_update_rect`, which now also follows this screen's list. Gate: the history's group (slot 14) must be one of the live queue's
  groups with a readable first fixture, and the queue's own entry (queue+0x38) must exist. The ref-week capture is not on a match day, so
  `--latest-scores` builds the queue with the game's constructor 0x101cb060 for the capture's date (evening slot: 3 groups, 18 fixtures;
  afternoon slot: 1 fixture) and marks the drop-down groups as 0x101cc810 would. Unexercised: a refresh after more than 17 results (page
  turns reach only one page in the fixtures), the menu bar's own call, and other languages.
- Games of the Day (MATCH_SCREENS.CPP 0x1028ae80) uses `daily_fixtures_layout.cpp`.
  Its nine-column list shares bounded tracks, retains original weights, initializes newly
  exposed rows (up to 30), and keeps its 20px navigation gap. Back/Next become equal 170px
  buttons; the title's invisible competition link, subtitle and Competition/Debugging toolbar
  follow their displayed panels. Stage headings retain measured widths; neutral venues move
  by the home-column delta, including the original scrollbar inset. AutoGrid column caches
  are relative to the panel, not absolute screen coordinates. Existing left/right-click cells
  keep their commands, fixture ownership and localized labels. Eligibility only reads the
  live match-day queue and selected sublist; no match/date processing is added.
  Existing queue checks cover normal, grouped/neutral and human fixtures, original debug
  result menus and footer commands, plus controlled GUI overflow, friendly layout and result
  variants. Scores with an archived report are source-reviewed; report navigation is not
  dispatched. Post-layout checks retain queue/fixture/club/history/date/RNG and guest ABI.
- Initial Prepare Game (SETUP.CPP builder `0x10334550`) uses `startup_layout.cpp`
  after its original builder. The shared Yoga tracks bound the original nine
  choices to two columns/five rows, preserve row-major order and update every
  explicit hit rectangle, including the odd centered Web Sites item. The
  two-cell footer stays disabled where the original disables it, with equal
  compact widths. Existing header/sidebar hooks supply the remaining chrome.
  The read-only gate requires local group zero, matching history and no
  first-run settings overlay (`history0 == 0`); it deliberately needs no career
  instance. New Screens Off and first-run/network screens retain classic
  geometry. No new exact-PC hooks or SETUP workflow reconstruction. Existing
  initialized startup captures verify choices, missing-file states, input,
  classic fallback, config/history/RNG and guest ABI preservation.
- New Game setup screens (SETUP.CPP; `setup_layout.cpp`). Identified from the decompiled builders and the pool strings: `0x103373a0` Select
  Start Season and `0x10337890` Network Play (the shared choice list `0x1074a650`, a 2- or 3-column grid at 110,145-780,535) map to
  `ScreenTemplate::setup_choices` (the startup recipe: bounded 1120 panel, 44-66px rows placed at each button's own cell, compact
  Back/Next; a list that scrolls, more cells than rows, stays classic); `0x10339b80` Enter Name (four one-row grids and Cancel/Next) to
  `setup_name` (the entry dialog's 800px block, 52px rows); `0x1033a780` Select Nationality (4 columns) and `0x1033b370` Select Team
  (6 columns) to `setup_list` (the nations-and-clubs recipe: up to 30 rows, the Filter/Nation menu at the table's edge); `0x1033c330`
  Enter Password to the text entry layout, with a gate that needs no career. `0x10337ca0` Enter Network Game Name and `0x10338370`
  Select Network Game create the network session while they build, so a gate that reads the session would flip them back to classic on
  the next frame: they stay classic. Game Settings (`0x1033d030`, a modal over the menu or the start screen) is laid out from inside its
  builder (`layout_game_settings`, called after the host rows are appended, a no-op on 800x600): the dimming grid covers the canvas,
  the panel (at most 760 wide, rows up to 28px) is centered in the area right of the menu, with the classic panel's vertical tracks (10,
  45, 10, 20, 10, body, 20, 30, 10), the pitch stripes transformed into the body and Cancel/OK compact at the right. The Debugging, New
  Screens and Parallel Matches rows are cells of the same options grid and move with it. Checked by `cm-adaptive-gui-checks --setup`.
- Load Saved Game (FILE_SCREENS builder `0x100ee220`) uses `load_browser_layout.cpp`
  after the existing native builder. Shared Yoga tracks align the filename field
  and list in a bounded 1120px panel; taller canvases expose up to 30 rows with
  original font metrics. Cancel/Info/OK retain their original actions with equal
  170px widths. Expanded lists explicitly clear AutoGrid's stale scrollbar flag
  and clamp scroll without rewriting history or filename buffers. The read-only
  gate requires a local saved-career chooser (`.sav`, the original filter, no
  folders-only or plain-cancel flag): Load, Save and Delete (modes 0-2, since
  2026-11-20), from any parent, with the three-button footer or the two-button
  one without Info. Quick Start, folder and network choosers retain classic
  geometry. The values a real Save or Delete passes (parent, Info) were not
  read from a capture: the fixture opens them with the Load call's arguments. No file I/O, save-format or loader
  semantics are replaced. Controlled catalogs exercise empty/short/overflow lists,
  editing and the original selection/Info/OK/Cancel routes without opening a career;
  layout checks preserve styles, localized text, buffers, history, RNG and guest ABI.
- Nations & Clubs (FIND_SCREENS.CPP builder `0x10103850`) uses
  `nations_and_clubs_layout.cpp` for the six tabs and restricted browser modes.
  Each tab's history stores the selection, scroll position and list index in
  consecutive slots. The layout uses that index after construction, expands the
  original two-column groupings to up to 30 visible rows, and keeps the two
  tab strips, filter, heading and Back/Next buttons aligned to the bounded panel.
  List membership, localized labels and original AutoGrid input stay in the
  existing callbacks. Classic, network and secondary screen groups keep their
  original geometry. No change to the generated FIND_SCREENS routines.
- The global Transfers browser (`0x10426aa0`) lays out the existing native
  five-column table before emitting controls. The bounded Yoga track provides
  both the panel height and the page size, so the page label, original pager
  commands and displayed records stay in sync. Enlarging the window clamps an
  unavailable page to the new last page. Date controls, nation filter, empty
  message and footer follow the same panel. Monthly/yearly selection and the
  transfer cache remain owned by the existing handlers; the classic builder
  path keeps its original capacity and coordinates.
- CLUB_SCREENS, FILE_SCREENS and person-menu screens of the third round (`--friendly-clubs`, `--report-requests`, `--proposal-players`, `--save-info`, and
  scenario 52 of `--message-screens`; `--club-file-probe MODE` dumps a screen's grids and texts for exploring). What the unidentified builders are
  (found with the decompiler and the screen's own texts on the reference week, all in Portuguese there): `0x100465c0` is the third step of the
  friendly tour, "Choose Club" (opener `0x100464b0(link {club, nation})` from the club handler's action 0x17; Cancel/Next under a six-column table, two
  clubs per row: `friendly_layout.cpp`, the two name columns share the width). `0x10048e00` is the invitation to a friendly match from the
  news (opener `0x10048c60(instance, news ID)`; it looks the friendly up in the table at +0x2860 of the friendlies, which the capture leaves empty, so
  the scenario pushes the screen with a synthetic record: +0xc the managed club, +0x10 and +0x14 two others): a one-column message and a
  Back/No/Yes footer, so it maps to `message_screen`. `0x10054810` is Add Player to Proposal (opener `0x100546e0(offer)` from the proposal handler's action
  0x19): a squad table of eight columns, two players per row, with the View/Sort menus in a two-column grid and the subtitle as a grid
  (`proposal_players_layout.cpp`: the shared table recipe, the menus keep the panel's left edge, the subtitle follows the canvas with its text
  centered). `0x106b6f70`, `0x106bc020` and `0x10701690` are the person menu's Medical Report (choose the physio), the fitness coach's report (choose
  coaches, "Select all" above the panel) and Create Note (openers `0x106b6ed0`, `0x106bbe80`, `0x107014a0` from the handler at `0x103a7...`): a message
  in a seven-column grid with two grids of three and two columns stacked over the same rectangle (the choices or fields, in the same row space), which
  `layout_message_screen` handles with its new `layered` mode (`layout_report_request`: the same row offset and centering for every grid, one column
  map per grid, a header button above the panel keeping its edge). `0x100ef840` is the saved game's Info (opener `0x100ef7d0(file name)` from the
  browser's Info button, also before a career exists): a frame over a backdrop that fills the window, so `layout_centered_dialog` now grows a window-sized
  first grid to the canvas and moves the rest. Not screens: `0x100f0d70` builds the save's Info block, `0x100ee9d0` is the Load/Save handler,
  `0x101c6ed0` / `0x101c9bc0` / `0x102bcbb0` / `0x102bd4a0` / `0x10037ef0` / `0x1005e480` are handlers, `0x1005d010` / `0x1005f520` cell helpers,
  `0x1001f6a0`, `0x10028e60`, `0x1002db60` the sub-pages of the club tables' builder `0x1001e2b0`, `0x1003be20` and the five ~380-instruction
  `0x1003dc70..0x1003faa0` the tab bodies of the club Historial `0x1003b7f0`, and `0x105c6250` a tab body of the competition screen. `0x102aa490` is the
  managers' chat (menu bar action 0x421, "Conversa Treinador", for network games): a log of 19 rows with an entry row under it that the table recipes
  do not know, left classic. The checks open each screen through its original opener on the reference week at six canvases, compare records, RNG,
  controls and the dismissal result with New Screens off, and refuse mutants (panel, stacked grid, rows, button, header, backdrop and frame left
  classic). Unexercised: a Create Note with an existing note, other languages, the Yes/No/Select all answers, the Info of a real save (the checker's file
  library answers an empty header), `--load-browser` (its snapshot `ui/game-load` is gone from `.local`), the look.
- Career sidebar (0x102a1070) and progress (0x1076e5f0) have audited geometry pins in
  `tools/adaptive_gui_audit.py`. Sidebar background/menu grids follow canvas height, and all eight
  bottom status/action branches follow its bottom edge. Progress text, fill, frame and partial repaint
  share the committed canvas, including Continue's history-free processing interval. Widths/font styles
  of the sidebar remain original; the network-only client's waiting redraw remains legacy.
- 0x1071de80 interprets screen commands (SCRMAN calls it 37 times): one dispatcher and 26 command functions
  (`display_interpreter.hpp`), two jump tables (27 and 11 entries). Every exit returns -1 except commands 4 and 6. The
  stream's halfwords and words are little-endian inside big-endian memory; a failed read reports ("network.h" as the
  file name) and leaves the destination, register or frame slot as it was, so later code reads stale values.
  Command 8 sub 1 (a control's rectangle) passes its bounds through `live_match_update_rect`: with New Screens on
  and the live match displayed, the possession bars (0x10291470, 0x10293fb0) and the Latest Scores headings
  (0x102988f0) follow the laid-out screen. Otherwise, and for every other caller, the bounds are the original's.
- The table destructor 0x10718ba0 re-reads -0x56dc after clearing it, as the original; nothing between can store there.
- In the run of all entries the interpreter's cases answer the outside routines its answered unit routines would reach
  (network send, file lookups, graph_carbon drawing): `interpreter_outside_answers` in the checker.

## Career menu bar and chat

[MENUBAR.CPP](../native/compat/menubar/entries.inc) has 15 entries selected
by `CM_AOT_MENUBAR_ORIGINAL`. The sixteenth entry, 0x102aac90, stays with
[engine initialization](../native/engine_initialization.cpp). It registers
the array of 16 sessions, each 252 bytes. The constructors, destructors and
region name comparison are reached through descriptors.

The [command handler](../native/compat/menubar/action.hpp) checks for a
Mac debugging command before creating its frame. The generated path makes
this check after the selector declines. The [host tests](../Tests/menubar/host.hpp)
exercise both routes. Restart goes through the original empty call only in
the isolated comparison. The Mac path exits at the same continuation and
lets the host reopen the app. Quick save can interrupt the normal timed save
even while a modal is open. Keep its staging and cleanup around the writer.

The [route observer](../native/compat/replay/checks/menu_exit.hpp) keeps
nonlocal exits separate from returns. The last menu command in save-load
leaves via the main loop's `longjmp`. In ref-week the recording stops
inside the command. Each exception must match the original, including the
call number, stop address, link register and stack pointer.

## COMP.CPP: the base competition class

53 routines (0x1044fed0..0x10453394, `tools/comp_audit.py`), native-first: `native/comp_*.cpp`. The audit's docstring
holds the evidence for the fifteen entries outside the span of the module's string pool (TOC -0x49c0): the object
file's run of function descriptors, the class vtable 0x108cf608 and the contiguity of an object file's code.

- 20 entries are the base class's one-instruction virtual defaults. The comparators 0x104532c0 and 0x10453300 have no
  direct caller: ARG_PRM.CPP and ARG_SECOND.CPP pass their descriptors to qsort.
- 0x10453190 keeps its 0x70 frame and the original r29-r31 at its call at 0x10453280: the BlockMoveData bridge later
  reads 417 bytes that `delete[]` leaves under that call (`same-save-continue` reaches it; the case checker cannot
  see this reader, only the paired replay).
- 0x10451f80 and 0x104530f0 can delegate through their own virtual slots. Each real dispatch keeps its guest frame
  and live receiver. Repeated forwarding no longer grows the host stack. A cycle still reaches the original guest
  memory fault. The fixture's two nibble writes each read the last byte left by the previous operation.
- 0x10450710 increments a word and compares its low signed byte with the club count. A malformed count above
  127 can run indefinitely if there is no match. The counter wraps without signed host overflow.
- 0x10452ed0 is called from MATCH_ENG, MATCH_MAN and MATCH_PL, so it keeps the original frame until the match replays
  have a stack audit.
- 0x10452ed0 and 0x10451f80 call 0x10459b50. Its r7-r10 are live across the earlier statistics and friendly filters
  (0x104abf40 and 0x10494d20), or come from the caller. The typed filters keep those registers intact. The club-row
  check observes the downstream arguments on both the original and C++ routes.
- The news texts call 0x1074bab0, which copies register save areas into the news link row; the copy reaches r13-r24,
  so those hold the original's values before each such call.
- 0x10450ee0 (the fixture calendar) reads address 0 when its date allocation fails and never bounds its 1000-row
  block, as the original. Its resize-failure assertion (line 0x495) is written from the listing and has no case: the
  checker cannot force it (the original runs `realloc` in place), and the original cannot reach it without first
  storing rows beyond the block, since the allocator's resize only fails when it must grow
  (`comp_routines_calendar.inc`).
- Loop counters over stages are `char`/`short` and wrap as in the original.
- No RNG draw and no save access in the module. The pool's "%s.tmp", "%s_%d.tmp", "CM3_TEMP" and "r" are read by no
  instruction.
- `same-save-continue` (13 entries), `season-day` (0x10450900, 0x10450b60, 0x10452ed0; it needs
  `CM_ENGLISH_RULES_ORIGINAL=1`, as every replay of that capture does since the English rule changes) and the
  nation-awards `original-save` (one) reach the module among the captures that still replay; the rest of the
  evidence is controlled cases on the season-day snapshot.

## LEAGUE.CPP: the base league class

67 routines (0x1049e4f0..0x104aac14, 12,587 instructions, `tools/league_audit.py`), native-first: `native/league_base_*.cpp`
(`league_*.cpp` already held two screen layouts), all in production.
- The allocation failure of 0x1049f030 is checked with a negative club count: the element count is a signed halfword,
  so the 32-bit size wraps past what the allocator accepts and the real allocator returns null on both sides. No
  `answers` entry can do that, because the generated original runs the allocator in place.
- Blocks: the save reader 0x104a6850 and writer 0x104a8530, fixture generation 0x104a4970 (draws `rand`, reseeds with
  `srand` twice), season setup and schedule rounds, standings and results, the daily update and season end, news.
- `english_rules::premier_bench` used to be a generator hook at 0x104a8518 inside the loader; the rewrite calls it
  after the `fclose`, before the success return.
- Generated callers read r4-r10 after 26 of these entries (`league_base_volatile_readers.inc`); the checker compares
  them at return. Four cross-block differences of that kind appeared only when all blocks ran together (a comparator's
  r5 handed up by qsort, r9 of 0x104a44f0, the pilot comparators' r4/r5, r4-r7 of 0x104aa340).
- Stack readers: 0x104a1540 keeps every frame store (GAME.CPP 0x1011d1d4 and the BlockMoveData bridge read what it
  leaves); 0x104a28d0 builds its frame at the original sp; the writer keeps its locals at sp+0x38..0x40 (MAIN.CPP
  0x107795d8) and 0x104a60e0 its frame (STADIUM.CPP 0x104affc0). 0x104a26b0 is called from MATCH_ENG.
- Left unwritten on proofs, in the RNG code: draws of 0x104a28d0 with a bound beyond +-65535 (its bounds are an int16
  rating and that plus 1500), the deeper levels of 0x104a3350 (the second level's bound is at most 32768), and a
  division by n-1 in 0x104a00a0 where n is always even (the rewrite throws there).
- A typed COMP routine called directly needs its argument registers set: `comp::news_competition_year` now puts r4/r5
  itself (the league news calls it through the dispatcher; the direct call faulted before that change and was not
  retried after it).
- `season-day` and `same-save-continue` reach 21 and 25 entries, the nation-awards `original-save` the writer; no
  capture reaches the loader.

## CUP.CPP: the base cup class

47 routines (0x10478f20..0x104866f0, 13,700 instructions, `tools/cup_audit.py`), native-first: `native/cup_base_*.cpp`
(`cup_stage*` is another module), all in production.

- Blocks: the fixture tree 0x10479100 and the draws (RNG through the buffered stream, scaled with 65535.0), a fixture's
  result 0x1047bfb0 (who goes through a tie; MATCH_DAY calls it through vt +0xc), the round's draw and fixtures, the
  save reader 0x104831a0 and writer 0x10484420, the daily update 0x10482ca0, news, prizes and ranks.
- The Inter-American Cup retirement is tested twice: the generator hook `inter_amer_cup_skip_daily` stays ahead of
  the module's hook at 0x10482ca0, and the C++ body begins with the same test, because a dispatch probe or a direct
  call does not pass the generated entry. Change the policy in both.
- Series ties (fixture flags 0x2000): the decider 0x10482640 takes 3 from the winner's mark at fixture +0x3d/+0x3e and
  answers 4 until a mark is below -5. The postponed path of 0x1047bfb0 hands the fixture copy to the fixture manager
  with those marks intact; a first version zeroed them, which only a review caught, since no case had nonzero marks.
  The checker now captures the 0x50 bytes handed to 0x104888f0 and 0x10489900 (`Case::Capture`).
- 0x1047bfb0 passes on bytes of its fixture copy at sp+0x360 that it never writes on outcomes 1 and 2 (0x38e, 0x39c,
  0x3ad-0x3af, 0x364/0x378 unless the derived cup's vt +0x84 fills them). They are whatever earlier code left at that
  depth and reach fixture records; no stack reader is listed for it and only four captured calls reach the routine.
- Stack readers: 0x1047f3a0 keeps every frame store (the BlockMoveData bridge reads them, and it reads its own stale
  byte at sp+0xe7); the daily routine calls DATE 0x107156b0 at the original stack pointer (GAME.CPP 0x1011d1d4 reads
  what it leaves). Both rest on the paired replays.
- Left unwritten on proofs the review confirmed: the floating-point arm of the tree's draw and the recursion of
  0x1047a9e0 (bounds are sign-extended halfwords; the finer bound is at most 32768), the dead assertion
  0x10481f6c..0x10481fcc, the repeated compare at 0x10482228, the dead `or r29,r3,r3` at 0x104859f4.
- Several outcomes return only with the checker's `--null-page` (a null competition record, a failed `new(8)`, a null
  fixture read before its null test): the original reads address 0 there.
- `season-day` reaches 3 entries and `same-save-continue` 14; the nation-awards `original-save` the writer. No capture
  reaches the loader, the tree or three of the four draws.

## The league engine: the Italian series and the English leagues (tools/league_engine_audit.py)

95 routines of ITA_SER_A/B/C1A/C1B/C2A/C2B/C2C.CPP (41,507 instructions, 44 distinct shapes) run on one native engine,
`native/league_engine*`, all in production. One algorithm per vtable role, parameterized by a Profile = Binding (what
ties it to the shipped binary: TOC slots, pool texts, assertion lines, call-site tables generated from the listing in
`league_engine_italy_sites.inc`, frame sizes, register values a callee reads) + Rules (the football: calendars, preset
fixtures, playoff stages, prizes, pyramid exchanges), resolved per season through `competition_rules` (Italian
timelines empty). A new league family or season joins with data; where it differs in logic, a named policy in Rules
(`PlayoffFormat`, `TieBreaks`, `Pyramid`), never a test on the profile.
- Owners of other modules (LEAGUE, CUP, CUP_STAGE) are called in place or through the dispatcher, as the generated
  page does, not through their typed headers: under the checker those owners decline, and their generated bodies differ
  from their C++ in fault-path read order and in delete[]'s registers.
- Stack readers `tools/stack_contract.py` does not list (no capture reaches them): a callee under 0x1049f780 and Serie
  A's news item read leftover stack; the engine keeps the original's r19-r31 and frame image at those calls, and
  club_event A/B leaves r13-r31 per path at its final calls. describe_fixture's 0x1074bab0 copies the register save
  area into a 0xd0 row.
- Season-end paths are checked from states built by the game's own routines (`league_engine_checks_cases_season_end.cpp`:
  synthetic final results, then the league's own day and advance_stage), never by editing derived fields.
- The frame writes the caller's LR save word as the prologue does: the production proof (`--production`) needs it to
  tell the C++ ran before a still-generated callee (fread/fwrite in load/save_extra).
- Quirks kept: news_report deals all 36 slots of its C1 list even with fewer clubs (unreachable with consistent data:
  the exchanges keep C1 at 36); A/B's new_season frees the tie-break stage array but not its objects.
- No capture reaches the family (census 2026-12-02); evidence is the checker on multi-week (live A, B, C1A, C1B; C2A/B/C
  built with the original constructors).
- England (2026-12-03): ENG_SECOND (11 routines, with result_points 0x1052f190, reached only through the vtable) and
  ENG_THIRD (11; its imitation-era module `eng_third_*` deleted) run as profiles in `league_engine_england.cpp`. Their
  promotion places are `EnglishLeagueRules`, resolved as `english_rules::new_season` does (`RuleCompetition::english_leagues`;
  `CM_ENGLISH_RULES_ORIGINAL` keeps the shipped preset). In the cm0102 edition the current preset (three clubs between
  the Third and the Conference) applies whether Regras realistas is on or off, as before the move: the English leagues
  have no timeline entry. New policies: `DecemberRounds` (a 7-way date pick of the December fixtures), the
  `PromotionField` overlay in configure, `DatedPrizeNews`, `PlayoffEvents::english`, `PlayoffMarks::offset`. Rules-on
  cases were compared with the old C++ before it was deleted; since then only the rules-off comparison with the original
  is a test (the generated Third writes the shipped byte).
- ENG_FIRST (11) and ENG_CONF (6) joined the same day; their `eng_first_*`/`eng_conf_*` modules are deleted. The First's
  playoff keeps the original seed order (sixth, third, fifth, fourth); a season configured with the withdrawn `expanded`
  preset is recognised by its stored +0xc0/+0xc1 bytes alone and ends by its own Rules (`StoredFormat`). The Conference
  (42 rounds, seven December variants) keeps a dormant three-round knockout calendar: its stage count is 0, so normal
  configuration never requests it. Its edition flags (`ConferenceLeagueRules`: TV kickoff slots, knockout calendar,
  club payment) are `EnglishLeagueRules::conference`; `competition_rules.cpp` pins the two equal per edition.
- Rules-on tests survive the old modules: `--verify-rewrite` runs the C++ side of each case that has an expectation and
  checks it (`league_engine_english_rules`, and `_389` under `CM_COMPETITION_EDITION=cm0001_389`, an edition switch only
  states without a platform, i.e. check tools, read). Each expectation was shown to fail on the generated original.
- ENG_PRM (9) completed the family the same day (old `eng_prm_*` deleted): `PlayoffFormat::none`; the Premier drives the
  English rollover (link_divisions passes its caller's mode in r7; +0x64 before the per-level limits and the lower
  seasons). Its exchanges (`league_engine_pyramid.cpp`) keep the original's frame and registers at their calls because
  move_in reads leftover stack: the Conference promotion's ground test, the exchange without the Conference, the feeder
  champions 0x1052c420, and the port-only several-places exchange (chosen by the Third's +0xc3 and the Conference's +0xc0;
  checked against the old C++ before its deletion, then pinned by `--verify-rewrite`). The original still promotes a
  lower-league club when all three remembered league slots are full, without changing that list; kept.
- Test fixtures that answer owner calls at the dispatcher (`english_rules_checks.cpp`) must decline those owners
  (`*_declining`): the engine, like the generated pages, calls LEAGUE, CUP, FINANCE, COMP, COMP_UTIL and HUMAN_MANAGER in place.

## The cup engine: the English cups (tools/cup_engine_audit.py)

A native cup engine beside the league engine (`native/cup_engine*`), on the machinery both share
(`competition_engine_common`, `competition_engine_checks`): Profile = Binding + Rules, one algorithm per role (construct,
destroy, new_season, configure, stage_calendar, select_entrants), Rules resolved per season through `competition_rules`
(`EnglishCupRules`; no English cup has a timeline entry). Entry rules name pyramid levels (1 the Premier League, 5 the
Conference, 6 and below for leagues added later), not the shipped leagues' table addresses. Design and blocks:
`.local/rewrites/eng_cups/design.md`.
- ENG_CHARITY (6) and ENG_FA_TROPHY (6) in production since 2026-12-03. The 00/01 Conference Cup is a second object of
  the Trophy's class: the Trophy profile's alternate Rules, chosen by the object's competition record.
- The generated pages' 00/01 hooks (`eng_conference_cup.cpp`, `eng_fa_trophy_2000.cpp`, registered in `compile_recomp.py`)
  no longer run in the game for these entries; they stay as the checker's reference for the 00/01 rules
  (`cup_engine_equivalence_389`), beside the `--verify-rewrite` expectations (`cup_engine_rules_389`).
- r4-r10 at return: construct and select_entrants are proved unread; stage_calendar is compared on r4-r7 (one glue site,
  0x10450fb0, reads r8-r10) and reproduces r4-r8 as the original's last format stores leave them.
- Checker cases that answer a virtual's target must answer it for the whole run: the glue 0x10781320 saves r2 at sp+0x14
  and reloads it, so answering only its nth call left each side reloading r2 from different leftover stack.
- Not reached: loading a career saved before the Conference Cup existed (`absent_from_old_saves`); the Trophy's r9 at its
  constructor's first virtual call (no `li r9` in the listing; the trace found no difference).
- ENG_CC_CUP (the League Cup, 9) joined the same day: roles daily_update and load/save_extra (one byte each way), the
  entrants' `deferred_european` rule (clubs in Europe enter later, seed 0x78, counted at +0xb4, at most 12) and rounds 1-3
  of the calendar sized by that count (`CupRound::per_extra`). Its load/save are checked with the file calls answered,
  not against real files.
- ENG_FA_CUP (13) joined next: a dated set-up policy (3 September; a failed step returns 1 and the daily draws round 0),
  38 non-league qualifiers (37 or 36 when the FA Trophy's finalists are among them), the FA Trophy's winner and runner-up
  only with the nation record's flag bit 4 or in 2001 (otherwise the original's search never advances and takes the club
  table's first club if it is in the Conference), 60 swaps among the last 24 rows, then the Premier League and the clubs
  the club world championship holds (the 1999 withdrawal of a single English club is dated Rules data, with its notice and
  dialog). 0x104c5850 is COMP_UTIL's 0x10463000 word for word but for its constants slot: `comp_util::pooled_draw` takes a
  `PooledCopy` descriptor. Per-byte extra save data (`ExtraByte`) with a save-version gate (+0xb4 reads as 3 up to 0x3e001).
  The FA Cup daily (0x104c6080) copies both words of each constructed date to sp+0x40 and sp+0x38. In multi-week the
  second copy leaves a byte at sp+0x3e that CLUB_RECORDS (0x10011bd0) writes as padding after the transfer income year.
  Comparing just the date fields changed byte 986 of 16 season records even though the final world state matched.
- ENG_AUTO_CUP (the Auto Windscreens Shield, 15) completed the English cups: a "cup with sections" policy
  (`cup_engine_sections.cpp`: section stages drawn from a club pool, a final built at stage 1, club_event,
  describe_fixture, rank_teams, result_points, record_final_places). advance_stage (the same 47-instruction shape) and
  the kept-registers helper now live in `competition_engine_common` and serve both engines. select_pool writes the
  original's r17-r31 save image above the drawn list: the list is read past its end when fewer clubs are listed than taken.
  The final's club_event is checked with fixtures made from the cup's real objects (staff records run for real).

## fog_of_war.cpp: what each human manager knows of every person

24 routines (0x106fd120..0x106ff550, `tools/fog_of_war_audit.py`), native-first: `native/fog_of_war*.cpp`,
`cm-fog-of-war-checks`. The game's table of sixteen slots (TOC -0x7978) holds one knowledge object per human
manager (slot `people - 1 - id`); an object points at one 12-byte entry per person (level byte 0-3, the date last
seen) and at its manager. "fog.dat" saves the preference byte and each present slot's manager index and entries.

- Quirks kept: the reader accepts a manager index equal to the number of people (`index > count`); a failed
  allocation while reading leaves the file open, and after any read failure the slots keep pointing at the
  objects just destroyed; a failed write leaves the file open. In the daily floor (0x106fe820) a manager with no
  club knows fully everyone without a contract: the contracted club (0) equals the manager's club (0).
- `sight` (0x106fec70) draws its roll inline below a sign-extended byte, so its wide branch and the unit's copy of
  random(n) (0x106fef10, called from there only) never run in the game; 0x106fef10 itself is checked by direct calls.
- The file and lifecycle routines and `initial_level` hold the original's r13-r31 at their calls (CallRegisters):
  a capture's replay compares every non-volatile register at each import (`observed_by_import`), and the file
  layer passes most of them through to `PBWriteForkSync`. The daily rules make no call that reaches an import.
- The generated reader inlines `labs` (0x10775550) of the saved game's version: a check sets the version cell
  rather than answering the call. The stack audit of the 20 contract captures shows no reader of this unit's frames.

## Player search and scouting

[PLAYER_SEARCH.CPP](../native/compat/player_search/entries.inc) owns 69 entries.
Four adjacent callbacks manage the same storage through descriptors but have
no file attribution. All 73 use `CM_AOT_PLAYER_SEARCH_ORIGINAL=1` for comparison.

The [standalone search](../native/compat/player_search/files.hpp) includes
the manager password verbatim at header byte 308. Its quiet history transfer
can fail without failing the export or import. The [career stream](../native/compat/player_search/save_game.hpp)
has a different contract. With a club set, the reader expects 22,604 history
bytes even if the writer had no history pointer and skipped them. Keep both
length and content checks in the [round trips](../Tests/player_search/world.cpp).

Each player's history retains the last ten observations in a ring. A repeat
search result updates the existing record. News retains the scout's identity, but the link to the
assignment depends on the current holder when the article is displayed.

## Common transfer rules

The [eleven shared entries](../native/compat/transfer_rule_base/entries.inc)
belong to the base class used by all 27 constructors in
[the transfer manager](../native/transfer_manager_nations.cpp). No filename
identifies that class. Keep the routines separate from Spain's adjacent
overrides. `CM_AOT_TRANSFER_RULE_BASE_ORIGINAL=1` selects the original family.

The base constructor clears the window pointer but leaves its signed count
alone. Zero means unrestricted. A negative count skips the scan and refuses
the date. Start and end dates are inclusive. A window crosses New Year only
when the opening month exceeds the closing month. The countdown returns
365 for both a closed window and unrestricted transfers.

[Registration](../native/compat/transfer_rule_base/registration.hpp) tests
equality after each squad slot. The offer test includes the net change in
players first, then tests for an excess. A zero limit makes the slot order
observable in the [controlled club example](../Tests/transfer_rule_base/world.cpp).

### National transfer rules

The [27 constructors and their methods](../native/compat/national_transfer_rules/entries.inc)
cover 24 named source units and three sets of overrides without a filename
(Europe, Denmark and Sweden). Each region supplies its own table. An
inherited slot still points at the shared class. The original selector is
`CM_AOT_NATIONAL_TRANSFER_RULES_ORIGINAL=1`.

The [paired world tests](../Tests/national_transfer_rules/world.cpp)
exercise both the manager's sorted date index and the methods through
the original table entries. Spain's same-division loan check uses the
season's starts, with a strict cutoff above five. Portugal's outgoing
swap tests the departing player again for each valid squad member.
It takes the quota from the destination's division on both sides.

## TRANSFER_MANAGER.CPP: the native-first family

The module's first 87 routines (`native/transfer_manager_*.cpp`, `transfer_manager_routines.inc`) were transcribed
instruction by instruction before 2026-11-06. Routines written since are native-first and live apart:
`native/transfer_manager_native_*`, lines `TRANSFER_MANAGER_NATIVE` (production) or `_DRAFT` (checkers only) in
`transfer_manager_native_routines_<block>.inc`, their own adapter and `cm-transfer-manager-native-checks` (cloned from
TRANSFER_OFFER.CPP's: world-state cases, mutations, call trace). `tools/transfer_manager_audit.py` reads both tables;
the generated hook `try_modern_transfer_manager` hands entries it doesn't list to the native table. Both tables share
one declining flag, so an original run of either side (or `CM_TRANSFER_MANAGER_ORIGINAL=1`) runs every routine of
the module as generated code.

- Same contract as TRANSFER_OFFER.CPP: native inside, the original's frame, and the original's r13-r31/f14-f31 at
  every call (`keep`), which the checker compares at each call. Calls between native routines, a block's own
  included, go through `invoke_native` so the call trace sees them on both sides.
- `tools/call_arguments.py` used to stop at the prologue's `bl` to the FPR-save millicode (0x107737f0...) and
  report mask 00 for every routine that saves FPRs, so no argument of theirs was compared. A leaf callee now
  clobbers only what it writes; the corrected masks also show many routines passing r8-r10 on unread (0x103fb840
  hands them to 0x10362ef0), which the rewrites set as the original holds them.
- Stale frame reads kept: 0x103fa8e0 (sp+0x4c) and 0x103fa290 (sp+0x50) after their 0x107156f0 call, 0x103f8cc0
  (sp+0x68), 0x103fa290's sp+0x40 on the 0x21 path, and 0x103e8d30's 50-word list at frame+0x38 for a human club,
  which it never fills (ids past the people limit there are skipped; a case writes them).
- Unreachable in the original, proved from the listing: 0x103ee1a0 is `li r3,1; blr`, so the tests of it for 0 in
  0x103e8d30 and 0x103ed520 never take; 0x103f83c0 never stores reason 0x13; the second level of 0x103e3860
  (as in 0x10415e50) can't see a range past 0xffff; 0x103e8500's draws after a count > 1 test never get range 0.
- Several news routines read through a null club or contract (a field from guest address 0). The game stops there
  (page zero is unmapped); the checker's `--null-page` maps it so the paths beyond are compared too.
- 2026-11-16: the other 74 routines (the offer pipeline from GAME.CPP's daily pass down, and 30 news-message
  renderers called from NEWS.CPP's `render_message` 0x102be040) joined the family; the module is all C++, 127 of its
  routines native-first. Some renderers are not only text: 0x10405ca0, 0x10401c90, 0x10402e70, 0x1040d0d0,
  0x1040d820, 0x10410a60 and 0x103fe1a0 write a word of the stored news item through 0x102cd0c0.
- A leftover reader no audit listed: the date words 0x103ea840, 0x103f3100 and 0x103ec0f0 copy into their frames are
  read later as stale stack; same-save-continue diverged until the rewrites stored them at the original offsets.
  0x10401c90 and 0x1040c580 copy a 400-byte text template into the frame, 0x10407a50 a 200-byte one (read by
  MAIN.CPP); all are kept although later code overwrites them.
- Checking: `Case::answers` reaches any routine, value 0 included, except those under check in the run (the `--only`
  set), so cases that steer a native callee run with `--only` limited to their block ("answered: ..." labels). An
  allocation failure is forced through a count or capacity that makes the request enormous; the growth
  allocations of 0x103f45a0, the 16-byte list headers of 0x103e25d0/0x103e3170/0x103e3410 and 0x103f3670's growth
  realloc can't be made to fail short of exhausting the heap. 0x103f3670's yearly history files are read through
  the C library's buffer, so a case supplies a file record whose buffer holds the rows. `--null-page` is part of
  the equivalence test: some case lists read page zero while building.
- The call trace caught two wrong return addresses (0x1040e2d0's field 5 call, in production since ea39c099, and
  0x103e70f0's call of 0x104ae570), and mutated cases a load order (0x103e76c0 faulted at another address); no
  replay showed any of them.

## COMP_UTIL.CPP: competition utilities

35 entries (0x10462cd0..0x10477d54, 21,480 instructions; `tools/comp_util_audit.py`), files `native/comp_util*`,
checker `cm-comp-util-checks`. The neighbour 0x10462b80 has no proof of owner and stays pinned as ambiguous.

- **Three routines are tables compiled as code** and land as generated data with a small typed function around
  it, not as transcribed branches. `tools/comp_util_tables.py` reads the jump tables of 0x1046f1f0 (a digit per
  round code, language and kind: inferred, the grammatical gender class of the round's name) and 0x10469bb0 (one
  localized format per round code) by emulating their range checks over every halfword code;
  `tools/comp_util_headline.py` walks the decision tree of 0x10464d00 (the result sentence of a news item)
  symbolically into 173 rows over 22 named facts. Both tools fail on a shape they cannot name, check that every
  table entry is reached (or that exactly one row matches each reachable combination), and have a `check` mode
  that fails when the committed `.inc` is stale. The `.inc` files hold numbers and string-pool offsets, never text.
- The language these routines switch on is the preferences record's byte +8; a case sets it through the byte at
  TOC -0x35ac.
- An error arm of 0x1046f1f0 does not return: 1,667 of them fall through into the next range test, which is why a
  code outside one stretch still answers from a later one.
- 0x10464160 passes the last converted figure in r4 and the high word of its conversion in r5 to each of the three
  virtual league calls at +0xa0. The last call reads the league size before the automatic promotion count. The
  checker includes all four promotion combinations and a callback that changes the next call's inputs.
- With language 8 and a kind no caller passes, 0x10469bb0 translates text it never initialised (leftover stack)
  and faults; the rewrite faults alike.
- r4-r10 are left as the original except for the entries listed, with their proof, in
  `comp_util_volatile_free.inc`. 0x10463990 was removed from that list: two callers reach it through a vtable.
- Captures reach only 0x10464010, 0x10464880, 0x104646d0, 0x10464160, 0x104647e0 and 0x10462cd0; everything else
  rests on fixtures built from the season-day world state, and no stack audit exists for those entries: the
  stores a callee could read were reproduced from the listing. The season-day pair needs
  `CM_ENGLISH_RULES_ORIGINAL=1`.

## FIX_MAN.CPP: the fixture manager

35 entries (0x10487ff0..0x1048eb7c, 6,790 instructions; `tools/fix_man_audit.py`), files `native/fix_man*`, switch
`CM_FIX_MAN_ORIGINAL`. A season object (0x1184 bytes) holds one year's fixtures by day, slot and competition kind; objects chain
by year through +0x112c, and walking to another year re-targets the next object (saving and loading `fixtures_<year>.tmp` in
CM3_TEMP) or creates it. Blocks: store (1a), queries (1b), lifecycle and files (2), clashes (3a), scheduling (3b), daily pass (3c).
The blocks call each other directly; the checker sees only the entries generated code dispatches.

- **Registers reach the import digest.** The relaxed replay hashes r13-r31 at every import (the CarbonLib callees save them on
  the stack). Any native routine on a path to a file import must hold the original's non-volatile registers at its calls:
  loop counters after a loop (the original leaves the exit value, e.g. r23 = 0x16e after the day loops, r24 = the count after
  the load loop), the loop registers inside the save and free loops, and the caller-held registers at every call that can
  create or re-target another year's object: copy_range_fixtures' and scan_clashes' season_list calls, and the chain walk shared
  by season_list, remove, add and find (the caller's registers before the re-target and the allocation, then with its result). The list destroy and free calls
  save the destructor's loop registers on the stack, where they remain as a later frame's leftovers (save-load's end state).
- **Prologues run before the first test** in every routine with a frame (the destructor's null test, the re-target's same-year
  test, the null-fixture and negative-id tests): the rewrites build their Frame first, so the prologue image is left on every path.
- Leftovers read through heap copies: the clash news item (0xe4 bytes, NEWS 0x102bdf90 writes only byte +4 of its word +4) copies
  bytes +5..+7 from note_clash's buffer, which hold the r31 a DATE callee saved; copy_range_fixtures holds the side byte in r31 and
  note_clash its arguments in r27-r30 and the pending list in r31, as the original. replan_fixture copies its weekday table into
  its frame at sp+0x15c for the same reason.
- COMP 0x10451800 (a fixture's competition kind) reads the fixture as its second argument (r4) besides the record in r3.
- The destructor frees the pending list without clearing the field; save removes an empty file by its bare name, not the
  CM3_TEMP path; the date and legs readers carry on after a short read. All kept as in the original.
- The generator's two hooks at 0x1048aa94 (English rules' named reserves of a loaded Premier League fixture, the retired
  Inter-American Cup's pending fixtures) are called by season_load in the same order.
- Other modules' C++ calls the entries through `fix_man::call` (fix_man.hpp): the typed function in the caller's frame while
  `fix_man_owns` (no checker, dispatch probe or CM_FIX_MAN_ORIGINAL), else `c.call`, so their checkers still answer the calls.
  Callers still set r3-r10 and the parameter area as the original does, so the registers after the call match the hook's path.
- Evidence: ref-week routine checks on the dispatched entries, 1,227 synthetic calls (`native/fix_man_*_synthetic.txt`, run with
  `--only 0x1`), and the relaxed pairs on ref-week and save-load (the only capture that saves, loads and re-targets a year).
  Calls that stop at an import compare r13-r31 there too, which is what found the registers above. No capture reaches 0x1048aea0, 0x1048d460, 0x1048d650, 0x1048a020 or the allocation-failure
  assertions; those rest on synthetic calls.

## PLAYER_REGEN.CPP: retirements, newgen players and staff

47 entries (0x102d8230..0x102eb6f8, 19,660 instructions; `tools/player_regen_audit.py`), files `native/player_regen*`, checker
`cm-player-regen-checks`, switch `CM_PLAYER_REGEN_ORIGINAL`. Pilot blocks routed: `regen_queries` (the person class, the list A
search and queued test, the two qsort comparators) and `candidate_score` (the pooled Random 0x102da630, the candidate score
0x102dc410 with 808,000 calls a season day, the pick 0x102dbf00).

- The module's draws are inline copies of the pooled Random (cursor at TOC -0x7b84, refill `bl 0x1077b770`). The checker copies the
  pool's cursor, salt, end, the generator's state word and the sample under the cursor into the compared memory after every call
  (`--corrupt-draw` is its control), and a refill is called through `c.call` with the original's return address (the call trace pairs
  calls by it) with the link register restored afterwards, because a routine finishes through it.
- The scaled form of Random (bound of 0x10000 or more in magnitude) has a second bound of `n * 10 / 65535` with the product wrapping in
  a word, so at most 32768 in magnitude: only two of the original's four inlined levels run. The scaled draw leaves r4..r9 as the
  last executed level does (r10 never); small draws leave them alone. The cubed term of 0x102dc410 reaches the scaled form (a byte
  +0x2f of 82 or more halves to 41, whose cube exceeds 65535).
- `pow` is the host's `std::pow`, as `carbon_bridge.cpp` computes it, called directly: the glue 0x10780fc0 only saves and reloads r2.
  FPSCR bits follow from the same operations in the same order (including a repeated `fctiwz` of the pow result around the scaled draw).
- No stack audit reader reads bytes these entries leave (season-day and same-save-continue: the only readers of this module's bytes are
  0x101d1900 and 0x10371b2c, of 0x102d8920's writes). 0x102dc410 and 0x102dbf00 leave r4-r10 free (`player_regen_volatile_free.inc`).
- Blocks `regen_lists`, `club_placement` and `detach` are routed too (27 of 47 entries). The regen object's lists are
  `{entries, count, capacity}` at +4/+8/+0xc (A, 0x1c-byte retirement entries), +0x10/+0x14/+0x18 (B, 0xc), +0x1c/+0x20/+0x24 (C, 0x10)
  and +0x3c/+0x40/+0x44 (D, 0x10); a full list (count = capacity - 1) reallocates 250 entries more (0x107751b0) and an absent block
  reports the assertion and ends the game. Quirks kept: the appender of C tests list D's count; list A's appender copies only some
  fields (+0 +4 +8 +0xa +0x10 +0x12 +0x18 +0x19) and its removal clears the vacated entry's id, byte +0x18 and four halfwords but not
  +0x19; the registration 0x102df1a0 accepts an id equal to the people count, and its D growth tests the list's COUNT (not its block)
  for the assertion.
- The two club scores keep their 16-bit values in 32-bit registers and truncate (extsh) only where the original does; their draw bounds
  are bytes or halfwords, so no scaled draw is reachable. 0x102e21c0 and 0x102e1f20 dispatch through TOC jump tables (-0x50b4 and
  -0x50b8 for the staff, -0x50ac and -0x50b0 for the player; read from the executable, the cases are in `player_regen_detach.cpp`).
- A routine that calls out runs inside a `Frame` of the original's size (its callees keep the original stack depth: a mutated run
  that changes a stale stack word a callee reads differs otherwise) with the callee-saved registers set as the original holds them.
  Entries whose callers read only r9 and r10 (0x102e99f0, 0x102ea3c0, 0x102dc000: `register_contract.py --after`) are compared on those
  registers (`player_regen_volatile_read.inc`, a mask the checker applies), which no routine of the block writes.

- Blocks `retire_decision` (0x102dcb20, 0x102dd910, 0x102de6e0, 0x102de470) and `persistence` (`retire.dat`: 0x102ea870, 0x102ead70) are
  routed too (33 of 47). No capture reaches the three decisions, so their cases start from the real people (season-day) and edit the fields
  over every threshold, with the contract manager's, date, competition and protect-list callees answered where a path needs a value.
  The decisions read the callee-saved r19 of their caller (a staff member with no job byte): the hooks hand it over (`incoming_r19`); the
  callers never write it. 0x102dcb20 values a player in single precision (fsubs, a fused fnmsub, frsp, fmuls) with 1.0 - 0.075 * (age -
  limit): single against double precision changes the truncated value at 1500, 3500 and 5500 (the cases of the search), while fused against
  separate never does after the frsp. 0x102dd910 truncates the fnmsub 1.0 - 0.1 * gap in double precision: fused against separate differs
  only in FPSCR (gap 10: -5.55e-17 against 0, sticky XX), so those cases clear FPSCR first (`clear_fpscr`). That truncation is 0 for every
  gap the routine can reach (1..15), so its score is always 0 and the branches after it (score >= 5000, the draw of the player with no club)
  are dead code the C++ keeps.
- The persistence file is, for lists A, B, C and D, the 4-byte count and `count` entries of 0x1c, 0xc, 0x10 and 0x10 bytes. The writer
  carries on writing after a failed call (the handle variable by address goes to the close routine); the reader fails with the alert when
  retire.dat is absent. The checker's `Case::Archive` is an in-memory stand-in for the zip entry functions, whose file bytes, call log and
  counts end in scratch memory; `Case::verify` checks the final state against an independent serialization (and a load against the image).

- Blocks `news_posting` (0x102df780, 0x102e0090, 0x102e13c0) and `news_texts` (0x102dfbc0, 0x102e0510, 0x102e15b0) are routed too (39 of 47;
  `player_regen_news*.cpp`, `player_regen_news_detail.hpp`, cases in `player_regen_checks_news.cpp`). The posting routines build a news item on their
  own frame (sp+0x38 or sp+0xb0, so its address, an argument every callee sees, is the original's), set its words one call of 0x102cb4b0 at a time
  and hand it to the news manager (0x102cc030, or by prominence 0x102cc8e0, 0x102cc400, 0x102cc280, 0x102cc140 to the club or to each interested manager
  0x103fc710 lists at sp+0x38, up to 30). The text builders read the words back (0x102cb570), build the name into a frame buffer (0x100cb590) and format
  one sentence (0x10727890). The formatter's argument list is positional: a sentence passes the gender and name values in the orders the languages need
  (up to 13 values: r5-r10 and the stack words from sp+0x38), so a site is one `say` line (pool offset, address of the original's `bl`, values); a
  site with fewer than six values leaves r6-r10 as the last callee left them. The title routines 0x100c6bf0 and 0x100c6af0 write their kind byte through
  a frame pointer only for some inputs, and the sentence reads that byte back whether or not it was written: the rewrite reads the same frame address.
- 0x102df780 draws once per coach it looks at (assistant manager +0x94, coaches +0x160...; the pooled generator, one refill site) and computes the score
  with the one `fmadd` of the news: the constant at +0x98 of the unit's table is 12.5 (0x4029000000000000), the kind byte of the club (signed) times it plus half
  the reputation plus the noise (a draw modulo 2500): all of them integers or half integers far below 2^53, so the product and the sum are exact and
  fused against separate rounding cannot differ (FPSCR included: the cases with `clear_fpscr` agree; the rewrite uses the builder's multiply-add all the
  same). The scores come from 0x10219e40 (answered per call in the scripted cases, real in the others) and are compared as signed halfwords with
  reputation / 50 + 75 (great) and reputation / 100 + 50 (good).
- Registers: every routine of the two blocks is compared on all of r4-r10 at return (no exemption, no mask). The posting routines return through the last
  callee's leftovers except where the original sets r4, r5 or r6 with no call after (the early exits of 0x102e0090 leave the club in r4; its dispatch
  leaves r4 = the player record, r5 = the club's +0x30 or +0x2c word, r6 = the club or the staff record when the readers' loop runs no call); r13-r31 are set
  as the original holds them at each call (the callees save them). The text builders end with the name appenders, so r4-r10 are theirs.
- 0x102e15b0 reads the club row's +0x23b and +0x221 for a club that is null (word -1) in the sentences of the non-human branch: the original reads the
  addresses 0x23b and 0x221, which the checker's cases fault on (both sides alike) unless `--null-page` maps low memory; both modes agree. Whether the game
  can post a staff retirement text with no club in that branch is not established.

- Block `newgen_staff` (0x102e27e0, `player_regen_newgen_staff.cpp`, cases in `player_regen_checks_newgen_staff.cpp`) regenerates a retired non-player staff
  person in place, with 61 inline draw sites whose order depends on the data. The draws in the original's order: a bound of trunc(0.75 * the staff record's
  halfword +0x26) (none when it is 0; double precision, and `|bound| <= 24576` so the scaled form of Random can never run), then below 750, 200 and 50; the age by
  the job (one draw, the jump table at TOC -0x50bc: jobs 0, 5, 9 and everything outside 0..10 take the default arm; a table of {modulus, offset, refill site});
  for a manager (job 1) with a club and a staff record the attribute bytes by the club's reputation (halfword +0x1ec: above 6250 with the flag byte +0x241 nonzero,
  above 6250 with it zero, above 3250, the rest: four constexpr tables of plain / difference (two draws below 100, the first remainder kept across the second) /
  tested (a draw below 5, 10 or 100 chooses between two draws) attributes); then below 365 (the birth day), below 125 (the personality tier by ten thresholds)
  and, with a club, a staff record and a job the contract manager's test (0x1007e4f0) passes, below 28 and below 6 (the contract end).
  One single-precision step: +0x24 is replaced by trunc(0.5f * +0x26) when it is below it (fsubs, fsubs, fmuls, fcmpo, fctiwz).
- The job byte is the club side's (+0x62), else the national side's (+0x60), else the callee-saved r20 the caller held: 0x102d8920 loads it from TOC -0x7b84
  (the address of the pool's cursor cell, 0x10be8284 in this executable) at 0x102d893c and never writes it again, so for a person with neither link the job is
  that address's low byte as a signed byte (-124: above 10 unsigned, the default arm). The hook reads r20 before the frame. r4-r10 are compared in full (no mask):
  the last callee (0x100c3870) leaves them; every call gets the registers the original sets just before it (the callee-saved r19-r22 are mirrored for the callees'
  prologues), and the path that skips the contract block sets r4 (the last draw's sum) and r5 (the cursor) as the original's arithmetic leaves them (not
  observable: the callee overwrites both). No capture reaches the entry: ~4,300 cases from the real people (the job byte over 0..255 on each of its three sources,
  reputations around 3250 and 6250, potentials around the bound's thresholds, the contract test's answers), the pool refilling at every draw (the pool's end cell set
  to its start) and at each draw position in turn, forced remainders at the tested attributes, all 61 refill sites paired by the call trace, every `if` outcome of the
  source hit (`contract != 0` after the clear only with the clear answered: a real contract is cleared by it), 15 source-level controls found. The cases with a
  null staff record run with `--null-page` (the original reads addresses 0x24..0x43 otherwise: both sides fault).

- Block `newgen_player` (0x102e4530, `player_regen_newgen_player.cpp`, cases in `player_regen_checks_newgen_player.cpp`) creates a new young player in place of a
  retired one (the caller 0x102dabb0 reads no register after it; no callee-saved register of the caller is read). 131 inline draw sites, none in a loop, the
  order data dependent. The order: the draw below 4 that may replace the person's nation (a wide Random below the nations' count; the second nation by the
  plan's third index with draws below 100 and 3), then one of two branches. A nation with no flag byte (+0x120) and a reputation word (+0x6c) under 350
  (`modest_nation`) draws the age first (a wide Random below the reputation against a draw below 1000, then below 5 plus 23 or below 7 plus 17), the ability
  (+4 of the player record = trunc(factor * potential) in one multiply-add with a wide draw below trunc(factor' * potential)) by the age (above 20: factors
  0.55 and 0.25, else 0.6 and 0.25), then +8, +0xc, +0xa and the age tier's clamps; any other nation (`strong_nation`) draws the ability by the position ratings
  (four arms: +0x15, +0x11/+0x10, +0xf = 20, else), +8, +0xc, +0xa and then the age by a draw below 10000 with the ability's cap. Both then take the birth day
  (below 365), the personality bytes (+0x1b, +0x36, +0x1d, +0x2e with a wide draw below 3 times a bonus of -5, 0 or 5, +0x34, +0x44, +0x3c, +0x3d, then +0x1e,
  +0x24, +0x2c, +0x2f by age) and the placement (a draw below 4, the club pick 0x102e99f0, the signing 0x102dc000, the youth news and a release; else draws below 15
  and 10 and the move 0x102ea3c0). The wide Random takes the scaled form only for the nations' count and the nation's reputation word (every other bound is
  below 24576 in magnitude); its second draw is a real call of 0x102da630, and the two inline copies allocate their registers differently (the registers the
  callee leaves, which the next callee reads, are set per copy). No capture reaches the entry: the checks start from the real people, player records and nations
  of season-day, edited over every byte the routine branches on, with the pool refilling at every draw, at chosen draws and with forced remainders, negative
  salts, and the callees that open files answered (0x10186ea0) or the nation count restored for the callees that loop over it. The default run is 727 cases
  (7.9 minutes serial: every site paired by the call trace with `--argument-masks`, findings 0; every operand of every `if` seen both ways but one); CM_NEWGEN_PLAYER_FULL=1
  (155,832 cases: every value of each rating and personality byte, every potential, 12,000 random setups) was run by hand in label groups on the final code, with every 8th potential
  (CM_NEWGEN_PLAYER_STRIDE=8): 35,000 cases, no difference. The routine's r7..r10 leftovers are read by
  0x1014b690, 0x10309850 and 0x100c2800: r7 and r8 are set where the original's `li` are, r9 and r10 pass through. 3 of the 131 refill sites are not
  written: the original's age-tier tree asks twice about the age (`age <= 20` then `> 26`, `> 23`, `> 20`), so three of its five ability arms (refills
  0x102e50e4, 0x102e52d0, 0x102e54bc) are dead code (proved from the listing: each entry has the one predecessor, the age register is not written between).

- Block `retirement_processor` (0x102d8920, `player_regen_retirement_processor.cpp`, cases in `player_regen_checks_retirement_processor.cpp`) is the daily walk of list A
  of the regen object: it sorts the list, then for each entry in order either drops it (a person under 30 with a club or a blocking class, one the contract manager or
  the transfer manager holds back, one on a short contract: 210 days or more away or age 38 are the limits), retires the person (announce, release the contract, shortlist,
  national and dispute bookkeeping, detach a player, then by kind: a pure player may be given a staff record from list C by three draws (the byte +0x67, % 100, a bound that is
  the cube of the ability byte plus the player's halfword, wide above 0xffff, and % 50000 with a second chance; the staff record's halfwords are then derived by pow in three
  variants and a position byte of 20 swaps two bytes), a person with both records goes to the player pool, anyone else is registered for regeneration or regenerated at once
  by job) or, for the first entry not yet due, posts the announcement once and ends the walk; last it sorts list B. The routine calls this module's routines directly
  (`remove_retirement`, `announce_retirement`, `detach_player`, `regenerate_staff` with its own r20: the address of the pool's cursor cell, which never selects a job here
  because it is called only for a person with a club, ...) and the other modules' through the dispatcher at the original's return addresses; r13-r31 are mirrored for the
  callees' prologues; r7/r8 are set where the inline arithmetic leaves them for a later callee (r8-r10 are read by 0x102df020 and 0x10365590, r7-r10 by the sorts; the caller
  reads r6-r10). 12 inline refill sites, all paired by the call trace, plus the call of 0x102da630 of the wide draws; the wide forms at the bytes' draws (+0x67, +0x63, signed
  bytes) and the first draw's wide copy at 0x102d8e10 and 0x102d980c are unreachable (a signed byte bound), and the cap at 199999 of the second chance cannot be exceeded (the
  scaled part is at most 199996 and the tenth of a draw below 30 at most 3). Real captures reach it (season-day once, 18 retirements, 8 conversions; same-save-continue 7 times). The default run is about 2,180 cases (3 minutes: real people of season-day with list A and B rewritten per case,
  dates on both sides of both thresholds, every filter, hold and short-contract combination with the deciding outside routines answered, controlled draw scripts for the
  conversion and its equalities, negative salts, a refill at each draw position, the tails by person kind and job byte): all 12 inline refill sites paired by the call trace with
  `--argument-masks`, findings 0, every operand of every `if` seen both ways but the unreachable cap; CM_RETIREMENT_FULL=12000 (random sweep, run once by hand in nine label groups): 11,436
  cases returned, no difference (563 end at a callee that reaches the file system, on both sides). 30 source-level controls were found (thresholds, moduli, refill addresses, the
  weights and limits of the three ability variants); not found, and why: the weak variant's third factor (its limit 1.0 always binds), the cap, the r20 handed to `regenerate_staff`
  (never selects a job here), and the import glue's stack word. The live check (`--check-routines`) on season-day (1 call) and same-save-continue (7 calls) and the paired
  replay (MATCH=2) agree; the stack audit lists two readers (0x10371b2c, 0x101d1900) of bytes the dispute callee leaves at this frame's depth, which every callee reached at the
  original stack pointer reproduces. With this block all 47 entries of the module are routed.


- Blocks `regen_pending_processor` (0x102dabb0, `player_regen_pending.cpp`) and `lifecycle_and_drivers` (the constructor 0x102d8230, the destructor 0x102d85c0 and
  the scans 0x102d86c0 and 0x102d8830, `player_regen_lifecycle.cpp`) are written and hooked. 0x102dabb0 regenerates the due entries of the queue (list B: its year
  halfword unsigned against the game's, then the day halfword signed, with the compiler's xor/shift compare evaluated as the original does), each by 0x102e4530 and
  0x102df6d0 (an id outside 0..the people count reports the assertion of line 0x36e and ends; the count itself is accepted), while the player pool (list D) is
  not empty; then, with more than 2 entries in list C, up to count - 2 times, the best candidate (0x102dbf00) of the nation the first entry names takes that
  entry's 0x44-byte staff record (table TOC -0x79f8). A person with no player record draws +0x28, +0x2a (below 1500) and +0x2c (below 500), each plus 1. One with a
  record may swap the staff bytes +0x30/+0x31 (signed, with a draw below 4 and one below 50), runs 0x100c3870, and takes the club's coach or assistant manager post
  by the reputation against the player's halfword +0xa (0.5 then 0.75; the coach loop does not stop at the first empty slot: every empty one of the five gets him);
  then +0x2a, +0x28, +0x2c are trunc(min(cap, factor * max(pow(role byte, 2), halfword))) (the third compares 0.75 * pow), with factor/cap 0.9/7500 for a halfword
  +0xa above 7500, else 0.75/6000 after a draw below the signed byte +0x63 (none for 0) that is nonzero, 0.5/4500 when it is zero. The maximum and the capped
  product evaluate pow and the conversions again where the original does, so FPSCR is the original's; the scaled form of the draw below the byte is unreachable
  (a signed byte). r20 and r21 are mirrored across iterations (the date's address, then the byte and the draw). No stack reader reads anything these routines
  leave (season-day and same-save-continue, `--stack-audit-all` with the originals running).
- The module's routines are called as C++ with the registers the original's `bl` sets (`Run::direct`): 0x102e4530's first callee (0x102b8180) reads r4 as a leftover
  argument, so a direct call that left r4 alone faulted (found by the first creation case; the same call through the dispatcher passed because the checker
  compares the callee in isolation from the same registers). The constructor builds a Pascal name from two obfuscated pieces of the unit's data and asks for it
  (FSMakeFSSpec through the glue 0x1077fee0) until it is found, alerting each time; `Case::lookups` (player_regen_checks.hpp) answers that import per call (a refusal
  once, twice, an OSErr whose low halfword is zero but not the word). The scans keep the retirement entry on their frame (+0x44, its dates begun by 0x10715880 at
  +0x4c/+0x54) so the decisions see the original's addresses; the daily scan reads the caller's r19 (the decisions' job byte of a staff member with no job bytes).
  The destructor frees the four blocks that exist, the per-nation club lists (read count each time) and, for a positive halfword flag, the object.
- Checks: `regen_pending` 920 cases (the queue's date and id outcomes, creation for real, a window of the real people table [base cell and count rewritten] with one edited
  candidate: player record or none, club or none, the reputation thresholds, the answered human/busy/free routines, the swap draws, every role byte class against the
  caps of the three variants), `lifecycle` 301 (scans over windows of the first real people: age, link, id, class, queued, contract flag, retirements, the staff r19 family;
  the destructor on the real object and copies; the constructor with the file refused, each allocation refused, loading retire.dat from the in-memory archive). Findings 0;
  all 6 refill sites of 0x102dabb0 and every dispatcher callee site of both blocks paired (the module's routines called as C++ and the pow glue are not traced); every operand of every `if` of both sources seen both ways; 16 + 11 source controls, all found but one
  (the r21 mirror: callee-saved registers are not compared by a native-first trace, and no stack reader reads them), `--corrupt` and `--corrupt-draw`. Two constructor cases
  fault on both sides (allocation 1 and 3 refused in a new game write through the null block): `--null-page` runs them to the assertions (301 returned, the four assertion sites
  paired). CM_REGEN_PENDING_FULL=1 (every role byte, 6,144 ability cases): no difference. Live: season-day 1 call and same-save-continue 7 calls of 0x102dabb0 checked,
  0 differ; the pair replay MATCH=2.

## GAME.CPP: the application's game object (tools/game_unit_audit.py)

30 routines (38,963 instructions); the files are `native/game_unit*` (`game_config*` is GAME_CONFIG.CPP, another unit). Native-first, shaped
as PLAYER_REGEN's: `cm-game-unit-checks`, tests `game_unit_equivalence` / `game_unit_production`, original bypass `CM_GAME_UNIT_ORIGINAL=1`.
The closing initializer 0x1013f000 belongs to the engine-initialization adapter and is never listed here (the audit's test pins it).

- Block `leaves` (162 instructions, `game_unit_leaves.cpp`): the byte clamp 0x1013aca0, the two qsort comparators 0x1013acf0 and 0x1013ad10
  (descriptors 0x108b8aac and 0x108b8ab4), the day-in-cycle test 0x1013ad50 (the word modulo 365 and plus 120 and 240; its caller 0x1011c330
  reads r7-r10 afterwards, so r4-r8 are left as the compiler's division leaves them), the marker test 0x1013ae10, the descriptor target
  0x10131dd0 and the slot-table search 0x1013ef40. All seven compare r4-r10 (no volatile-free line); the stack audit lists no reader of their bytes.
- Hooking a leaf changes the pages of its callers as well as its own (the call sites become in-place owner calls instead of the generator's inlined
  copies): 11 pages for this block, the seven entries' own and the callers of 0x1013aca0, 0x1013ad50 and 0x1013ae10.
- A callee that is an owner called in place by the original's page (the match engine's advance 0x101ccdb0, DATABASE's 0x100d9580) never reaches the
  dispatcher on the original side: a case's `answers` and the call trace apply to the rewrite only, so a case runs those callees for real on both sides
  (0x10131dd0 with an empty queue in scratch) and the call trace has no pairs for this block. The control for the callee path is
  `CM_GAME_UNIT_CONTROL_CALL=1` (the callee answered on the rewrite's side: the check must fail).
- The snapshot's r2 is not the program's TOC: a case that reads a TOC slot sets r2 to 0x108bba90.
- Block `helpers` (1,144 instructions, `game_unit_helpers.cpp`): the callers of the leaves and small passes: 0x1013ae50 (announce the pairings of the
  human managers' competitions once each), 0x1013afc0 (the chain step along a competition's +0x20 ids while active), 0x1013edd0 (squad dislikes:
  the day-modulo-14 settle), 0x1011b680 (the notification to every competition), 0x1011b710 (club reputations rescaled, double arithmetic through
  `guest::Fpu`), 0x1011b330 (the daily news review of the human managers), 0x10131520 (the ranking rows' history and its sorted scratch array,
  assertion line 0x14e3) and 0x101317c0 (the splash). Routines that call a generated callee keep its stack pointer (`Frame`) and write the original's
  non-volatile registers before each call (`Kept`, from tools/call_registers.py): a callee saves them and the replay compares them at every import
  below it (the first run without them stopped at 0x1011b330's disk query on r22).
- The generated reference is not the binary at two places the C++ keeps: 0x10131c00 skips the publisher's second picture (its display, fades and wait;
  the picture is still loaded and freed, the draw stays), and 0x1011b330 carries three holiday-return host hooks (HOLIDAY_RETURN_HOOKS: `slot` at its
  entry, `stop_for` after its first news query of the second pass, `stop_screen` before its open). The page runs `slot` before the owner's hook, so
  0x1011b330 is left out of in-place owner calls (`owner_entries_in_place` excludes HOLIDAY_RETURN_HOOKS entries) and the C++ calls the other two
  itself, with r24 and r3/r4 set as the hooks read them. The checker's states have no career rules, so those two hooks are no-ops there: they are
  unexercised by this checker (holiday_return's own checks drive the generated body).
- Callees the cases must control are called through the dispatcher even where a typed owner exists (0x1011b330's news, human-manager and date calls,
  the splash's graph and sound calls): the case's `answers` then apply to both sides, and an entry listed several times answers its successive calls in
  order (the splash's picture loads, sound answers and clock). Typed direct calls: comp_util, contract_manager, database, date::month, league_base,
  qsort4x and the unit's own 0x1013ef40.
- Block `lifecycle` (1,456 instructions, `game_unit_lifecycle.cpp`): the application's run 0x10118ec0, start-up 0x10118ef0 and shut-down 0x10118fe0, the day
  loop 0x10119070, the daily schedule 0x10131070 and the pooled generator's draw 0x10119e90. Stack contract (ref-week, multi-week): 0x10119e90's prologue
  bytes (stmw r23, link register, back chain: the import glue 0x10bf7bbc reads them) are left by building the original frame; 0x10131070's saved r15, r17 and
  r19 (the three stale bytes beside the dates NATIONAL_TEAMS 0x102abbc0 reads at 0x102abc30, 0x102abc84, 0x102abcd8, sp+124/116/108) are the day loop's r15
  (the human count), r17 (the progress step, already incremented) and r19 (the year the fixture manager last saw), which 0x10119070 holds as the original
  does at its call; 0x10131070 builds the original frame (stmw r13).
- The draw's large arm (limit beyond +-0xffff) is unrolled five levels deep in the original, but only two can run: the second draw's limit is
  (limit * 10 wrapped in a word) / 0xffff, at most 0x8000 in magnitude, so it always takes the one-draw arm and the deeper levels (and the recursive call at
  0x1011a5b8) are dead. The first level's registers r5-r8 (0xffff, the sign of the quotient, the sum, the sample) and the second's r5/r6 (its limit, its
  sum) and r4 (the sign bit of the rounding quotient) are what callers (which read r6-r10) see, so they are set where the original writes them.
- 0x10131070 carries the generated reference's three host boundaries (compile_recomp.py SUPER_CUP_BOUNDARIES at 0x101312a4/0x101313b4 and the retired
  Inter-American Cup / Croatian Super Cup skip at 0x101312b8); the C++ calls them where the page does (the checker's states have no career rules, so they
  are no-ops there). Its three virtual calls go through the import glue 0x10781320 with r12 the vtable's descriptor and r2 reloaded from sp+0x14 (a case that
  answers the glue pokes that slot at each dispatch, or a later pass reads the TOC from a clobbered frame).

- Block `middle` (2,478 instructions, `game_unit_middle.cpp`): the game driver 0x10119530 and three passes that draw from the pooled generator, 0x1011aa60 (weekly, on
  days divisible by 7: each club's squad need, the players' 0x10000000 flag, the rating row), 0x1011b920 (clubs with one draw in seven: attitude shifts through
  0x100d3570) and 0x1013cd10 (a window of count / 250 people). The driver never returns but when its first query 0x103342b0 answers 0; it calls its siblings directly
  and the generated 0x1011c330 and 0x1013d7a0 through the dispatcher at its own stack pointer with the registers it holds (`Kept`). Stack contract (ref-week and multi-week
  `--stack-audit-all`, identical values at all readers): NATIONAL_TEAMS reads the r15, r17 and r19 that 0x10131070's stmw saved, which are the driver's (r15 the end of the
  people loop, r17 and r19 the monthly pass's club and parity, or the caller's), and HOST_COUNTRY and the import glue read what 0x1011c330's prologue left, with 0x1011b920
  (frame stmw r16) between: its frame is built as the original's.
- The draws are inlined at each call site (cursor + 2, wrapping to the start with a refill 0x1077b770 called with the registers held there). Only 0x1011b920's first limit
  and 0x1013cd10's window length are words: they take the large arm and call 0x10119e90 (`pooled_draw`) directly for the second level; every other limit is a signed byte (or
  a twelfth of one), so the original's large arm cannot run there. The second draw of 0x1011b920's sign test is a draw with limit -5 (`-(sample % 5)`). `divw` by a zero
  divisor faults as the generated page does (0x1011b920's first limit divides by an attribute sum that can be 0). 0x1013cd10's first low-rating draw leaves r5 = the cursor
  (`lwz r5,0(r30)`), which the following 0x10007a50 (mask ff) reads; r15 of that routine is not re-wrapped to a byte between additions, only at its tests.
- Checker: `Case::exits` ends a loop the original never leaves at the nth dispatch of an entry (the driver's cases end at 0x10716eb0 of the nth pass, or at NATIONAL_TEAMS to
  read the three stale words); an answered 0x10781320 (the indirect-call glue) stores the caller's r2 at sp+0x14 as the stub does; an answered routine passes r4-r10
  through, so a rewrite's leftover registers reach later callees as the original's do (the splash's r8, the window width minus the picture's, and the driver's
  r5-r7 at 0x101196ec are mirrored for that; `CM_GAME_UNIT_ANSWER_JUNK=1` makes answers clobber r4-r10 instead, for diagnosis only); the pow import
  0x10780fc0 is served by the checker. A routine the rewrite calls typed, bypassing the dispatcher (0x10718360 month, 0x10718130 days between, owners called in place),
  must not be answered: the answer would reach the original only. 0x1011b920 reads r8-r10 at its return through HOST_COUNTRY (volatile mask 0x70).

- Block `squad` (1,418 instructions, `game_unit_squad.cpp`): 0x1013d7a0, the daily pass over the squads' dislikes: ten pairs of squad-mates at random clubs, then on days divisible
  by 50 a hundredth of the clubs settled (0x1013edd0), on any other day every person but the last 16 with a record, a preferences record, a club and a contract scored and
  maybe recorded (0x1013ef40, 0x100ea600, 0x1037fa80). It reads no stack and its callees read only r3-r5 (all explicit); its caller reads nothing after it, so no leftover
  register is mirrored (`volatile_free`). The shared draw code (`Pool`, `next_sample`, `draw_small`, `draw_word`) moved to `game_unit_pool.hpp`. 16 refill sites, 11
  inlined large arms of which only the two club-count draws can run (every other limit is a signed byte plus 5 or a sum of five bytes less 43).
- Quirks of 0x1013d7a0 kept: the first pass leaves `r22` at 10, and the third pass uses it as a squad slot (`10082f90(manager, club.slot[10], club)`, not the person's);
  the squad slot of a pair is the signed `divw` remainder (a salt poked beyond 0x7fffffff indexes below the slots; the refill masks the salt to 16 bits, so only a poked cell
  gets there).
- Callees: DATABASE.CPP's owners 0x100d9580, 0x100d9b80, 0x100d9960, 0x100d9e10 and 0x100d9e90 are called *in place* by the original's page (`try_modern_database`), so the
  rewrite calls them typed (a case's answer would reach the rewrite only) and the cases run them for real on scratch preferences; the contract manager's 0x10082f20 and
  0x10082f90 and 0x100ea600, 0x100eb5e0 and the builder owner 0x1037fa80 go through the dispatcher at the original's frame (`Frame` stmw r15), 0x1013ef40, 0x1013edd0 and the
  draw's second level 0x10119e90 directly. The driver now calls 0x1013d7a0 directly, and its cases run it for real with the script's answers.
- Checker: `scratch_size` is 192 MB of address space (backed only where written) so that a club table in its middle can be indexed by the large arm's draws in both directions; the
  cases pin the large arm's quotient through the salt (the sample plus the salt is 0xffff + the wanted quotient).

- Block `chain` (1,842 instructions, `game_unit_chain.cpp`): 0x1013b040, the chain step of a competition (called by 0x1013afc0, now directly): for each club's standing row in the
  competition's statistics (0x10459db0, generated; the count lands at sp+0x38 and is read back from there) the club's funds (+8 of its club row) are moved by the row's two figures
  (+0x75, +0x76), the competition's tier and the club's reputation, scaled by a factor from the competition's kind (one of four doubles of the unit's table), then limited and held
  between the club's floor and ceiling. Nine inlined pooled draws (every limit is a word from a double's truncation, so every site can take the large arm and calls
  0x10119e90 directly) and one sample modulo 0x2ee, ten refill sites (0x1077b770); the virtual +0xa0 (three tests) and +0xa4 (one) of the competition go through the pointer
  glue 0x10781320, which the checker answers. The glue's callers' argument mask is ff (an indirect call's arity is unknown), so r4 and r5 are set where the original sets them (the
  row's club index, the club table's base) and a large-arm draw leaves r4-r8 as the original's inline first level does (`draw_word(..., leave_registers)`: the second level's
  small arm leaves them as they come in; the mutant that drops it is caught). r17, r18 and r21 take the original's roles per site (limit and result registers differ: r21/r18,
  r17/r18, r18/r17, r21/r17); the stack contract lists no reader of the bytes this routine leaves.
- Quirks of 0x1013b040 kept: the block that spreads a row's money over its flag exists twice and the copies differ (0x1013bfe0 also multiplies by the factor, 0x1013c9e4 does not);
  the draw after the competition the +0x20 id names adds a raw sample modulo 0x2ee (the compiler's multiply-high division) when that competition's own +0x20 id is -1; the tail holds the
  funds at least 500 and then the floor wins over the ceiling. The clamp of a negative gap on the first path (0x1013b2a4) cannot run (the first figure is a byte, the second is 1).
- Checker (cases: `game_unit_checks_chain.cpp`): the object, its record, the two linked competitions and the club table are built in scratch (the clubs cell and two entries of the
  competitions table are poked for the case); the rows call is answered with a block the heap really owns (the career's club table, whose first bytes hold the rows), because the heap's
  free 0x10775170 is an owner the original's page calls in place (an answer would reach the rewrite only) and so runs for real on both sides; the virtual calls are answered with a script
  (`Case::glue_log` records r12 at each answered glue, so a wrong vtable slot shows in memory); a deterministic grid reaches every draw site with the cursor in the pool and at its end
  (the refill at that site), small and large limits of both signs; the rest are drawn from a fixed seed. The pooled second level's return address (`call_back`) is not observable to
  the checker (a direct call, below the entry stack pointer): it is checked against the listing instead. No capture reaches 0x1013b040 or 0x1013afc0 (ref-week and multi-week: 0 calls under
  `--check-routines`, and the same instruction count as the previous commit's run), so the real glue targets, heap and stats rows run only in the five cases of 0x1013afc0 on the career's competitions.

- Block `develop` (9,124 instructions, `game_unit_develop.cpp`, written in three passes A/B/C): 0x10131e10, the daily development of one person, called by 0x1011c330 (which reads r3 only).
  A: the character drift, the rate of progress from the peak age (the record's bytes +0x0f..+0x15), the four player values, the injury manager's and morale draws, the club's and
  staff's scaling, the rate applied to the ability, the contract review. B: the ratings move by draws bounded by the step limit (near the peak), by two or three times it, or
  by the rate. C: the ratings and the ability age by the person's band (30-32, 33-34, 35-37, 38 and over), then 0x100c2800 and 0x100da5b0, and the return byte (the rate in r14,
  as a signed halfword, is not 0). 144 refill sites (0x1077b770), 44 inlined pooled draws; the pooled second level 0x10119e90 is reachable only for 3 * r20 and r20 * (r13 + 2)
  of part B when the step table is poked above 21845 (every other limit is a byte, a halfword or a double of a bounded single), and in C never.
- Quirks of 0x10131e10 kept: the age is the signed low byte of the halfword at +0x5c (a 0x80..0xff byte is negative and ends C at once); r14 may hold a raw word (the rate's
  upper half is ignored by `extsh`, so keep the word as the instruction left it); a draw below a halfword or byte limit tests the limit against zero first (nothing is drawn
  for 0), but a draw below a double truncated to 0 takes the small arm whose `divw` by 0 does not fault (the quotient feeds a `mullw` by the same divisor); in C the 33-34 band's
  0x3d test is the only one that loses a point on a sample that is NOT a multiple of three; the else-if and the independent ifs of the bands differ per rating (`0x36` above 15 and
  above 5 are both applied, `0x1b` above 15 and above 5 are exclusive in the 35-37 band); the nudges at +0x1e and +0x39 (a sample modulo 2 through the clamp 0x1013aca0,
  held to -125..125) need the rating below 15 in the 30-32 band and not in the 33-34 band. 0x100c2800 reads r9 and r10, which no instruction of C writes: they are what the
  callees of A and B (0x10187650's among them) left, and the rewrite keeps them because it never touches them either (the typed clamp and the typed draws write r3/r4 only).
  The clamp 0x1013aca0 is called typed (`add_clamped`); every other callee goes through the dispatcher at the original's return address (`owner`), so the checks run the callee's
  generated body on both sides; the stack contract lists no reader of the bytes this routine leaves (`stack_contract.py module GAME.CPP`).
- Checker (cases: `game_unit_checks_develop.cpp`, about 23,600 cases of this routine in ref-week, 36,257 for the unit): real people with a player record, random and constant samples,
  the cursor swept so that the refill falls at every draw ordinal, the table of steps poked, the record's bytes at the thresholds' edges (`c-edge`: the draw against the level plus
  the ambition plus a bonus, one value at a time; `c-nudge`: the ratings at +0x1e and +0x39 around 15; `c-target`: sweeps that reach the six refill sites of C the random cases
  seldom do). 0x10131e10 is in the volatile-free list (its caller reads r3 only). The routine's returned byte is `extsh r14 != 0`; r14 may hold a raw word between the passes, but
  every raw writer that survives to C is a difference of two halfwords or 0.2 times one, so the word is zero exactly when its low halfword is (checked on 35,000 cases; the mutant
  that tests the whole word is therefore equivalent).
- Block `daily` (21,328 instructions, `game_unit_daily*.cpp`): 0x1011c330, the daily pass over the people (the walk over the 0x70-byte people records and each
  person's day), the unit's last routine. Written in seven sections by separate agents (`loop`: prologue, walk, filter, the progress sort; `s2`..`s7`: the body from
  the level branch 0x1011c598 to the next person 0x10130f5c), each checked alone while the rest ran generated: the generator put a checker-only hook at each
  section entry (splice points) so the C++ driver could take control back from the generated body; they were removed at integration, and the driver now calls the
  sections by entry (`run_section`). Between sections the guest state is the truth (r13-r31, f14-f31, r7-r10 leftovers and the frame's shared locals stay where the
  original holds them; `Daily::reload`/`sync` around each). Each section's checks (`game_unit_checks_daily_<section>.cpp`) are a case block of its own
  (`CM_GAME_UNIT_BLOCK="daily s4"`), most with the pool's end moved so a refill falls at each draw of the section and a marker poke on every answered callee.
- The daily pass compares dates in place. Two extra words of the original date copies reach CLUB_RECORDS 0x10011bd0 as archive
  padding on ref-week (six bytes in each of 139 records). After 0x10129b90 the second word at sp+0x50 comes from the temporary
  at sp+0xa0 with only its first byte replaced. After 0x1012a3bc the word at sp+0x48 comes directly from sp+0x70.
  The DATE.CPP readers of s4 (0x101275f8, 0x10127694) and s2's
  sp+0x294 (0x1011d1d4) keep the routine's stack pointer. A section's `club == 0` arms below a contract test cannot run: s4 begins `cmplwi r27,0; bne; b 0x1012cb38`
  and r28 is nonzero whenever r27 is. In s7, `(flags & 1) == 0x10000` at 0x1012e518 never holds, so the draw at 0x1012e540 is dead. Every second-level draw of the
  routine but 0x10121ddc (s3) and 0x10128cf0 (s5, twice the club's reputation) has a byte or halfword limit and cannot take the large arm.
- The call trace (game_unit_checks.cpp), strengthened with this block: a call the routine's own body makes in the original and the rewrite never makes is a finding
  (before, a skipped callee whose answer wrote nothing was invisible), except listed routines, the floating-point save/restore helpers that `guest::Frame` replaces
  and twelve sites where routed routines call another unit's C++ typed (`typed_sites`); a dispatch into the body of a listed routine (not its entry: a page crossing of
  a generated body, the pooled draw's 0x10119ee4/0x1011aa14) is not a call.
- Generator special cases are part of the reference. `tools/compile_recomp.py` changes some original instructions (`if a == 0x...`):
  at 0x10122b68 a competition whose statistics object (+8) is null skips 0x10459b50 and counts as no row (the original read page
  zero there). The first C++ called it and crashed in a career (2026-11-30); no ref-week club has such a competition. Before
  routing a rewrite, list the generator's special addresses inside its body and write each one; the season-reference hook at
  0x101195e8 (`season_day_boundary`) is still missing from the C++ day loop. A second career-only gap: r7 must hold the singles
  table from 0x10127184 (s4), because 0x100d5de0 in s5 reads it. Checking the day-84 world of that career
  (`.local/captures/god84`) found both.

## The font engine: T2K under the game's text (tools/font_engine_audit.py)

263 routines at 0x10751350..0x10768080 (22,909 instructions, fourteen compilation units) are the font scaler the game links:
Bitstream's T2K with its TrueType interpreter and autogridder, under FONT.CPP (the game's wrapper, not part of this audit) and
reached from the assertion box through graph_carbon.cpp. The audit pins the entries, ends and digests, the units (the pool
slots and source names AUTOGRID.C .. TSIMEM.C, link order; "FNT", "STYLE" and "UTIL" are three units without a string, named
by guess), the API (eleven entries FONT.CPP calls), the 127 entries only descriptors name and the three jump tables.
Block files: `native/font_engine_*.cpp` (`util`: the fixed-point helpers; `stream`: the input stream readers), the checker
`cm-font-engine-checks`, the brief for the next blocks in `.local/rewrites/font_engine/brief.md`.

- **Errors unwind by setjmp/longjmp**: every API entry runs `setjmp` (0x10773eb0) on the tsiMemObject's jump buffer at +0x10 and
  stores the code in its `errCode`; error sites call `longjmp` (0x10773f30) with a T2K error code (10009 = 0x2719 bad block, 0x2718
  allocation). Assertions are not errors: the game's reporter 0x107755c0 (text, file, line) returns and the engine goes on.
- **t2ktt_head and truetype_tables** (`native/font_engine_t2ktt_head.cpp`, `font_engine_truetype_tables.cpp`; 27 routines): the input stream's constructors and delete,
  the hint font (the TrueType interpreter's state: `new_hint_font`, `set_hint_size`, `load_glyph_program`, `delete_hint_font`; the last two sizes never run in the game),
  the cmap lookups, the table readers (cmap, kern, hhea, head, maxp, loca), the glyph reader and the directory lookups. The three API entries that take an error pointer call the
  generated setjmp from their C++ frame (r26-r31 and cr0 as the original holds them: the jump buffer keeps them and the checker compares it), catch the longjmp's
  `GuestContextTransfer` themselves and free the object's blocks; the checker's `font_engine_run_rewrite` runs inside a `GuestDispatchScope` so the transfer has an owner.
  The callers' reads of r9/r10 pass through chains `register_contract.py --after` does not follow: every entry is compared on r9/r10 and the routines whose original writes them
  (unrolled loops, pass and flag counters) leave them as it does.
- **Fixed-point helpers are exact transcriptions**: 16.16 multiply/divide from 16-bit halves of the magnitudes (INT_MIN keeps its sign
  through `neg`; `srawi` then mask is a logical shift; a divisor shifted in the divide loop shifts as signed). They are in
  `font_engine_util.cpp` with the registers they leave (callers' indirect calls can read r4-r8): `Leftovers`.
- The four text checkers use the save-info UI state or, if absent, the start-screen state. The cases set the game's TOC
  (r2 = 0x108bba90) at the import boundary. Read the style as a halfword at record +0x18 and the size as a byte at +0x1a.
  A word read here takes padding or the start of the next field into account.
- `--production` prepares one input per selected entry before setting the instruction budget to zero. An owner must return
  or save the return address before a generated dependency stops. The original control must stop before the first store.
  With `--only`, the stack log includes generated callees of the selected C++ routine, including same-page calls.
- Only a pair of normal returns with identical observable results can witness `--corrupt`. The checker then repeats the
  comparison with one bit of r31 changed and requires that exact diagnostic. Exits, transfers, ends of recordings and
  equal faults have separate counts. Read sampling and call tracing must reach that same stop and deliver complete
  records. A timeout, truncated trace or exhausted instruction budget fails the run. The contour tests vary
  counts, endpoints and links together. The analysis test restores a missing glyph after two empty sampling windows
  and checks the order of all 170 attempts, including the zero-step retries.
- **End to end** (`cm-font-engine-checks --world .../ui/save-info/initial.snapshot --end-to-end`, about a minute; `CM_FONT_ENGINE_EXHAUSTIVE=1`
  every style 0..0x1f and every size 6..72, minutes a file, `CM_FONT_ENGINE_E2E_FONT=n` one file): the game's own font code (FONT.CPP,
  using the same driver in both runs) drives the engine over each font file of the snapshot with a fresh font record, renders every character
  0x20..0xff at each style and size through its glyph cache and every cmap code through the engine's character entry, logs each
  glyph's metrics and bitmap hash into guest memory, and the dirty pages (the engine's heap, the caches, the log) and the allocator
  tables are compared between a run with every hook declining and the production routing. Three font files ship (small.t2k and
  medium.t2k are byte-identical); the game requests cmd = 2 only, so AUTOGRID.C, GHINTS.C and HSTRAT97.C do not run in it.
- **TSIMEM.C** (`font_engine_tsimem.cpp`, 8 routines): the allocator over the game's malloc. Each routine builds the original's frame and sets the registers
  the original holds at every call out, because the callee's prologue saves them: 0x10767bb0 (`tsi_DeAllocMem`) leaves its saved r28-r31, link register and back
  chain where the game's printf reads them. Error sites are the original's own steps (`raise`: r3 = mem + 0x10, r4 = code, the stamp 0x5500aaff at mem + 0x174, then `c.call`
  of the generated longjmp at the routine's sp); the generated longjmp owner throws `GuestContextTransfer` to the dispatch scope of the generated API entry's setjmp, and
  `guest::Frame` runs no epilogue on the way. The checks answer the longjmp (stamp, arguments, following code compared) and an end-to-end **error sweep**
  (`CM_FONT_ENGINE_E2E_FAULTS=oom:1-185,header:1-185,...`) injects allocator failures and corrupted blocks at every allocation of a short run so the
  real transfers through the generated entries run on both sides. Each requested fault kind needs a paired edit and matching
  transfer codes. The stream API also has to recover and return the intended error for that kind. A driver exit or a fault
  alone cannot establish recovery. Each returning hinted run needs a successful glyph call, even when a command omits the bitmap.
  `font_engine_stack_exact.inc` lists the entries whose dead stack is compared byte for byte
  (`routine_check_dead_stack_exact`, off elsewhere). The stack contract itself is the checker's **leaver check**: at every entry
  into one of the five leavers (original run and C++ run, through the dispatcher or by a direct call) it records the stack pointer relative to the checked
  entry's, the link register and the registers the leaver's prologue saves, and compares the two sequences in order. `font_engine_stack_exact.inc` is only an extra,
  stricter comparison, kept for entries whose engine callees are all generated or listed.
- **GLYPH.C** (`font_engine_glyph.cpp`, 6 routines): the glyph record the outlines are built in (`glyph_record`): the compact point format of the .t2k files (0x1075b970),
  a glyph read from a stream (0x1075bc90: contours and points, or a composite's component list in a buffer that grows by half), the empty glyph, the merge of a component into
  a composite (0x1075c0f0) and the release (0x1075c8c0). 0x1075c830 (the point arrays) is a stack-contract leaver: its frame is built as the original's, and the stack audit
  (`cm-world-replay CAPTURE 1 --timing --stack-audit-all`; `CM_FONT_ENGINE_ONLY=0x..,0x..` runs only those routed entries as C++, to isolate a block in a replay) finds the same values at the printf readers.
- **TRUETYPE.C, the sfnt** (`font_engine_truetype_glyph.cpp`, 12 routines): the sfnt object (a font's tables over a stream), its creation (0x10766ab0) and deletion (0x10767190) with the setjmp
  the API entries run on the memory object (the C++ catches the allocator's longjmp transfer at the setjmp's return, as main_program does, then frees what the memory object holds; setjmp stores the
  condition register, so cr0 is set as the original's last compare left it), the table loader (0x10765810), the cmap lookups, the glyph by index (T2K compact or TrueType data) and the metrics.
  The checks run on the snapshot's three real fonts, one field of the sfnt or one byte of the font file changed per case, and the end-to-end error sweep runs both catch paths for real.
- **STYLE** (`font_engine_style.cpp`): the bold style the sfnt layer calls through two function pointers (advance widths and glyph outline) and the corner
  intersection the outline routine uses; the outline routine allocates and releases a copy through `tsi_AllocMem`/`tsi_DeAllocMem` at its own frame's sp with
  the original's r14-r31 (mirrored by its loop variables). Both pointer-called routines leave r3-r10 as the original on every path and are compared in full.
  **T2KEXTRA** (`font_engine_t2kextra.cpp`): the colour (sub-pixel) bitmap conversion for command bit 0x80, dormant for the game: cases only.
- **FNT, first third** (`font_engine_fnt_a.cpp`, 62 routines): the TrueType interpreter's entry (0x10756310: the execution context on its frame, the size checks, a setjmp the illegal-opcode handler and a bad opcode table longjmp to with
  0x1101 and 0x1102, the loop called through the context's `run` word), the two loops that fetch the opcode and call `table[opcode]` through the glue, the rounding, move, project and cvt functions the context and the graphic
  state point at, and the opcodes that set vectors, reference points and zone pointers, work the stack and shift or interpolate points (ISECT, MDAP, MIAP, IUP, SHP, SHC, SHZ). Handlers are called by pointer, so each is checked from tiny
  states built around a real hint font and by programs of opcodes run through the entry against the original; every routine with a frame builds it (SHP, SHC and SHZ read stack their helper may not have written, which reaches r8/r9 and the
  entry's r9/r10), and the entry sets cr0 as the original's last compare leaves it because setjmp returns the condition register in r6. The game runs only the entry and the plain loop (symbol.ttf's fpgm, at load): the rest is cases with
  100% line coverage (an instrumented copy of the library, `.local/rewrites/font_engine/fnt_a/coverage.sh`) and a source control per routine; the end-to-end run is the equivalence for what the game runs.
- **T2KSC.C, the scan converter** (`font_engine_t2ksc.cpp`, 9 routines, the stack leavers 0x107617b0, 0x10761d50 and 0x10762e30): the converter object (`scan::`, 0x2228 bytes, the
  allocator's scratch slot 4) holds sorted edge lists by pixel row (keyed by the x of each crossing) and, for the grey bitmap or the dropout controls, by pixel column; the outline's
  lines (0x107617b0) and quadratic curves flattened by halving (0x10761d50, its halves on the frame's own stack) put nodes {key, next} into them (chunks of nodes from the allocator),
  and 0x107623c0 fills the bitmap: 8-bit coverage (0x7e a full pixel, a weighted blend along y) or one bit a pixel with the two dropout passes. Every routine builds the original's frame and
  mirrors the original's non-volatile registers in a register array (`Regs`), set before each call that saves them, so the leaver check sees the original's r15-r31 / r29-r31 at each entry
  into a leaver; r9 and r10 are left as the original (the callers read them: `font_engine_volatile_read.inc`). The checks build the converter by running the ORIGINAL constructor inside each
  compared run (`Case::prepare`, new in the checker; the mutation of such a case is applied after the preparation).
- **FNT, the TrueType interpreter's opcode handlers** (`font_engine_fnt_b.cpp`: graphic state and point movement; `font_engine_fnt_c.cpp`: flow control, definitions, jump-table
  dispatchers, MDRP/MIRP, deltas, the opcode table filler 0x1075a500 and the state tables builder 0x1075a970; the loops and the stack/arithmetic opcodes are `fnt_a`). The
  interpreter's entry (0x10756310) builds an execution context on its stack (`interpreter::` in `font_engine_detail.hpp`) and its loops call `table[opcode]` through the
  indirect glue with r3 = the context; the context's function words (move, project, dual project, run, cvt scaling, single width) and the state's (round, scale callback) are
  descriptors called the same way, never switched on in place. Each handler keeps a shadow of r3-r10 (what it leaves goes to the next handler and, at the end, to the entry's
  callers) and is compared in full. Dormant for the game except FDEF (symbol.ttf's fpgm at load), the two builders and the operand skipper: the cases run on a real hint
  font's state in the scratch area (`font_engine_checks_fnt.hpp`), and the end-to-end sweep also runs synthetic programs through the real entry on the hint font it made of
  symbol.ttf (`font_engine_checks_fnt_e2e.cpp`, off with `CM_FONT_ENGINE_E2E_NO_INTERPRETER`). Not in `font_engine_stack_exact.inc`: the generated callees save the
  caller's non-volatile registers, which these handlers do not mirror (the per-reader contract leaves those bytes free).
- **T2K.C, the scaler object** (`font_engine_t2k_core.cpp`, 9 routines; `t2k_object::` in `font_engine_detail.hpp`): the object FONT.CPP keeps per font (0x5f8 bytes: the 2x2 matrix and its identity flag, the sizes and their 16.16 scales, the glyph cache record,
  the font's metrics rotated through the matrix, the render result) and the five API entries on it: `new_t2k` 0x1075e960, `set_transformation` 0x1075eef0 (size, unit-column matrix, metrics, the hinter's setup when asked), `purge` 0x1075f980,
  `render_character` 0x10760e30 (the game's: cmd = 2 for the characters 0x20..0xff) and `delete_t2k` 0x10760f50, each under the setjmp of the memory object with the longjmp's transfer caught at its return (cr0 as the original's last compare left it).
  `render_glyph` 0x1075fa10 is the renderer: the glyph by number or by character, a composite's components rendered one level down (at the composite's own depth: the original passes the caller's r29 before its increment) and merged by
  0x1075c0f0, the points scaled to 26.6, the origin rounded to the grid, the matrix applied, then the scan converter (still its own block) and the cache of rendered bitmaps. It keeps the original's r13-r31 in an array set before every call that can
  reach a leaver. The callers read r9 and r10 of every entry, so the caret routine and the component merge leave them as their originals do and are compared on them. The hinter (dormant for the game:
  cmd = 2 asks for none) is called as the original calls it; its hint data buffer on the stack is copied unwritten for a font without a T2KG table (the original copies the stack's leftovers: not reproducible, dormant). Cases run on the snapshot's three
  real scalers with poked fields, real longjmps through each entry's setjmp and the hinter's callees answered; the end-to-end run, its error sweep and nineteen source controls are in `.local/rewrites/font_engine/brief.md`.
- **GHINTS.C, the global hint data** (`font_engine_ghints.cpp`, 5 routines: the highest and lowest y of a glyph's contours 0x1075ac40/0x1075acd0, the T2KG reader 0x1075ad60, the median height of a letter list
  0x1075ae30 and the analysis that measures the 0x6c-byte data from the font's own glyphs 0x1075af60): the font code never asks for hinting (hint = 0, cmd = 2), so they run only under the hinted end-to-end
  mode (`cm-font-engine-checks --end-to-end-hinted`, test `font_engine_end_to_end_hinted`: the same original-against-production comparison with the hinter driven through `T2K_NewTransformation` with hint = 1 and the
  grid commands of `render_glyph`; symbol.ttf has no letters to measure, so the original's own size setup divides by zero there and the run compares up to the same fault). The leaves and the reader leave r3-r10 as the
  original; the median and the analysis are compared on r9/r10 (their glyph-reader callees leave r4-r8 their own way). The analysis's two sample arrays stay in the guest frame (with no sample at all the original
  reads their first entries as the stack left them). Cases: 1,641 (stale-stack medians, random letter lists, glyph limits, answered analyses with real result arrays), mutated runs and the call trace with no finding.
- **HSTRAT97.C, the hint strategy** (`font_engine_hstrat97.cpp`, all three routines, in production, dormant for the game): the heap sift 0x1075c980 and the score polynomial 0x1075ca60 (both exact in r3-r10, 9,260 cases) and the
  strategy 0x1075cbc0 (1,338 instructions): per axis the link edges and the extremum points of the glyph become 14-byte records (a block and an array of pointers from the memory object, heap-sorted by coordinate through the
  sift, grouped, merged, kept), then the stems are placed record by record through AUTOGRID.C's callbacks (seven by pointer through the indirect glue, the rest by `bl`), the bisection of the stem width restarting the records after
  the last bisected one when it moves. `Strategy` keeps the original's r13-r31 (`g`) and r3-r10 (`v`) as its instructions leave them: the callbacks read all of r3-r10 (the glue's targets are unknown) and the release leaver is
  called with r28-r31 as the loops left them. Cases: 1,144 on synthetic handles in the scratch area (callees answered, the bisection real, all real; empty and negative last index, point -1, pairs in one group, 60 large shapes,
  flags poked away at a callee's dispatch, a glue-target marker poke), `--mutate 4 --call-trace --argument-masks`: findings 0; branch coverage 332 branches, every outcome hit but the ones proved unreachable (comment in the
  source). The hinted end-to-end run (real glyphs of the two .t2k fonts, 772,240 strategy entries) is identical and 13 of 20 source controls make it differ.

`autogrid_a` (AUTOGRID.C's first half, 9 entries, in `native/font_engine_autogrid_a.cpp`; dormant for the game): the autogridder's height and stem
analysis (the size scaling of the font's heights and stems, the band map, the nearest height, the direction normalisation, the per-point directions, the
extrema, the inflections, the point classification and the edge partners) on the object `autogrid::` of the detail header. Every routine leaves r9 and
r10 as the original does (the chain up to the hint size entry passes them on); the cases start from objects the original engine builds for a real scaler
and real glyphs (`autogrid_a/` under `.local/rewrites/font_engine`), the hinted end-to-end mode runs all nine, and 118 one-expression source controls in a
private copy of the shared library found 102 changes (the 16 not found are equivalent, unobservable or an unreached boundary: see the brief).
- **AUTOGRID.C, second half** (`font_engine_autogrid_b.cpp`, 37 routines; `autogrid::` and `hint_input::` in the detail header): the hint handle's creation (nine allocations in
  the original's order), per-glyph run (`hint_glyph`: the glyph's words copied to the originals, the flavor/data assertions, then the run of the passes: rings, edge records
  sorted by priority through the game's byte move, the strategy or the stem widths) and deletion (nine `tsi_DeAllocMem` calls at its own frame's sp), and the small
  callbacks the strategy calls directly or through the glue (edge placement, stem-width snapping, bisection, interpolation of untouched points, standard widths). Dormant for the
  game (FONT.CPP passes hint = 0): the cases and the hinted end to end are the evidence (35 of the 37 entries are reached by it; each is sensitive to a source control there
  except the two `widest_stem` callbacks, whose result nothing reads). Registers: callbacks and leaves compared in full, the five entries that call other blocks' routines on
  r3, r9, r10. Cases' `answers` cannot stand in for a routine another block has routed (the original run declines the hook): the cases run those callees for real.

## FONT.CPP: the game's layer over the font engine (tools/font_cpp_audit.py)

19 routines, 2,217 instructions: 0x1074f170..0x10751348 and the Toolbox resource-file constructor and destructor 0x1074d380 and
0x1074d450 (attributed by their only caller, 0x1074f170). Blocks: fontlist, fontfiles, record, selector, glyphs, drawer.

- Four routines are stack leavers (0x1074f800 the text drawer, 0x107500f0 the string width, 0x10750320 the style selector, 0x10750580
  the glyph cache): they build the original's frames, and `font_cpp_stack_exact.inc` lists the entries whose dead stack is compared.
  The drawer holds r14-r20 as the original does at its calls: the engine's setjmp saves them into game memory.
- `compat/fonts/glyph_list.hpp` keeps the guest array authoritative. It skips only a mapped prefix of definite misses,
  keeping the last record for eviction. Promotion can move a single span of up to 255 pointers. Observed accesses,
  partial mappings and overlap with the pointer cell keep the original loads and backwards stores. The glyph-list
  test compares all hit positions and a full miss with and without access probes, including the drawing boundary.
- The drawer's ninth argument (caller sp + 0x38) is a callback descriptor: 0 or 0x108bdaac (code 0x1076ca20, which reads r3 only).
- The module calls the engine with `c.call`, not through `font_engine.hpp`: the checker's original side runs the engine generated,
  and the typed engine leaves r4-r8 differently (dead by the engine's contract), which a comparison of r3-r10 in full sees.
- The checker scripts Toolbox imports by name (`Case::imports`) with a per-call log of arguments, return address and held registers.
  It links `libcm_aot_shared.dylib` by rpath: a copied checker binary still loads the build directory's library.
- No capture reaches the font file routines or the loader (they run at startup); their evidence is the checker's cases.

## The assertion helpers: the file-name splitter and the C assertion reporter (tools/assertion_audit.py)

Two routines that no audited module owned: 0x10739890 (170 instructions) splits a Mac path at its last ':' into volume, directory, name and
extension (CodeWarrior's splitter; its callees are strlen and strcpy, its frame holds four 256-byte buffers that start as copies of four
bss statics, TOC -0x3e78..-0x3e84) and is the first call of every assertion site (6,486 `bl`s, 6,428 followed by the version getter
0x10768810); 0x107755c0 (15 instructions) is the C library's reporter (fprintf of "Assertion (%s) failed in "%s" on line %d\n" to the
error stream, then abort; 136 callers: the font engine, FONT.CPP, POL_CUP, QSORT4X). Neither lies in UTILS.CPP, graph_carbon.cpp,
string_core or stdlib_core (the audit's docstring and `tools/test_assertion_audit.py` give the evidence), so they are a small module of
their own: `native/assertion.cpp`, the adapter, `assertion_routines.inc`, the checker `cm-assertion-checks` (cases `split`, `report`).
- The original's frames are built exactly (`guest::Frame`) and every callee is called with `c.call` at the original's return address with
  the registers the original holds there. 0x10739890's whole 0x460-byte frame is read as leftovers by MAIN's printf, the stream routines
  0x10776940 / 0x10776a40 and the import area (tools/stack_contract.py module MAIN.CPP), so both routines are compared on the dead stack
  (`assertion_stack_exact.inc`). The splitter's loops write r4-r7 as the original's do and the directory buffer is never terminated by
  the loop: its terminator is its static copy's.
- The checker compares r13-r31 at every paired call too (the trace of the graph_carbon checker does not under the native contract).
- fprintf of the reporter runs for real on both sides (the original's page calls its owner in place); abort is answered.
- A volume of 304 or more bytes smashes the saved link register: the original then returns into the text, which no run can compare.
