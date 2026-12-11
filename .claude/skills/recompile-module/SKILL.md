---
name: recompile-module
description: Reconstruct a whole original CM 01/02 module (X.CPP) as handwritten C++23 in this repo, from a closed routine inventory through production routing, original-versus-rewrite checks, delivery and evidence cleanup. Use whenever Victor asks to recompile, rewrite, reconstruct, port, finish or resume a module, names a .CPP module from the progress sheet, or asks to pick the next module, including in Portuguese ("recompila o NEWS.CPP", "reconstrói esse módulo", "pega um módulo", "próximo módulo"). Not for one-off bug fixes, isolated performance tuning or gameplay features.
---

# Reconstructing a module

Deliver the module, not a plan or a set of hooks: ordinary C++23 that leaves
everything the game can observe exactly as the generated reference does.

`CLAUDE.md` owns project policy and overrides this workflow. `docs/cpp-rewrites.md`
is the technical contract: read it through "Checking one" before the first block,
plus the sections of any subsystem this module touches.

## Pick the target

Use the module Victor names. If he asks you to pick, or names none, take the next
one by routine layer and day weight (decided 2026-11-06, replacing the random draw
of 2026-10-30). `TASKS.md` names the current pick. After a delivery, rerun
`tools/game_inventory.py` with fresh day and week profiles (its docstring lists the
inputs) and read `report.md`: modules are sorted by generated self samples, then
by generated instructions, and "Ready" counts the routines at layer 0, which call
nothing generated. Skip modules with uncommitted work
(`git status --short -- 'native/<module>*'`) and say which one you picked and why.

State the module and finish line in one sentence, then start.

## What Victor owns

Career testing, visual and gameplay checks, manual save/reload and new gameplay
captures are his (confirmed 2026-10-30). Don't launch or drive a career, inspect
game screens or record new gameplay captures unless he asks for it on this task.
These are outside your completion gates, so their absence never blocks "complete".
Mention them once in the commit message as not retested, and not as open work.

Your evidence is existing captures plus controlled fixtures and synthetic calls.

## What "complete" means

Report these four separately, with exact counts once the inventory is closed:

- **Inventory:** closed set of original entries with justified module bounds.
- **Implementation:** every entry is complete handwritten C++23, including error,
  legacy, callback and resume paths.
- **Production:** every entry routes to it in the normal app; no owned path falls
  back to a generated body or instruction builder.
- **Verification:** each entry and its reachable behaviors have valid evidence.

Say "100% complete" only when all four close. An unchecked reachable path or a
failing focused check prevents it; the one exception is an unexercised screen or
text path under step 3's rule, which you report instead. Completion describes this audited scope and
evidence, not a proof over every possible execution.

Before you touch anything, note the current `git status`. The tree often holds
someone else's unfinished work, and it must survive your commits untouched.

## 1. Close the inventory

Prove the bounds before quoting any percentage. Reconcile source and string-pool
evidence, TOC, neighboring modules, direct calls, transition vectors, callbacks,
tail calls and reachable interior entries. Separate jump-table labels and shared
code from functions. An address interval or the sheet's estimate alone proves
nothing: its ranges are heuristics, and it says so.

Write the module's audit (`tools/<module>_audit.py` and its test) pinning entries,
ends, digests and production ownership. An audit that skips without its private
export is not a pass.

The closest template is SIPRINT: `native/siprint*`, `tools/siprint_audit.py`,
`tools/test_siprint_audit.py`, `tools/make_siprint_reference.py`, the `CM_SIPRINT`
block in `native/CMakeLists.txt` and its hook in `tools/compile_recomp.py`. Copy
its integration shape. Don't copy an older module's architecture merely because
it is hooked, since builder code is what this work replaces.

## 2. Implement in functional blocks

Read [fidelity.md](references/fidelity.md) before the first block. Group routines
that call each other and share records; keep per-entry characterization inside
the block, and the work list in `TASKS.md`.

Write native C++ inside and keep the guest ABI at the edge with generated code
(decided 2026-11-06): named record views, typed functions with native parameters
and locals, plain control flow, and a narrow ABI adapter per entry. Call rewritten
routines directly in C++, in other modules too, through their typed headers; use
`c.call` only for a routine that is still generated, and keep those on an explicit
dependency list. Write a frame or set a register at a call only where the stack
audit shows a reader (fidelity.md). A builder transcription or a register-array
algorithm does not count, and neither does a call to a generated routine this
module owns.

## 3. Check each block against the original

Read [verification.md](references/verification.md) when preparing the first
checks. Run original and C++ from identical states, including at least one
deliberate wrong result the checker must catch. Once a block's comparisons pass,
run a coverage build to find the behaviors they missed.

How much of that you must close depends on who can see the error (decided 2026-11-09):

- **Simulation, RNG, records and saves.** A wrong result here looks plausible in
  play, so each outcome needs a check or a proof that the original can't reach it.
  A block with one still open stays a draft: committed and checked, with the game
  still running the original (`<MODULE>_DRAFT` lines in the `.inc`).
- **Screens, texts, dialogs and printing.** Victor sees these errors in play.
  Compare what existing captures and fixtures reach, write the rest from the
  listing, review it and route it. List the paths nothing exercised in the ledger
  and the commit; they don't hold the block back. An outcome of a screen routine
  that draws RNG or writes records or saves belongs to the first group.

When a check differs, reduce it to the earliest observable difference and read
the reference, the implementation and the fixture's preconditions before editing.
Never weaken the checker, drop a valid case or refresh an expected snapshot from
the rewrite. If the reference itself differs from PowerPC hardware, fix generator
and rewrites together as `CLAUDE.md` describes. Anything that would change
simulation results or RNG order goes to Victor first; keep working on the rest.

## 4. Integrate

Hook every entry through the generator, regenerate, and check that the changed
page list is what you meant. Never edit generated pages. Remove superseded owned
builder paths from normal routing; reference paths stay for the checks.

Prove normal-app routing, not just checker routing: callbacks, same-page and
direct calls, interior resumes and observer-enabled paths. `--only` and diagnostic
hooks can hide a production gap. `production_mode` and `ownership_mode` in
`native/siprint_checks.cpp` show the pattern: exhaust the instruction budget so
that any generated execution fails.

Find the captures that reach the module, then run the original/C++ pairs
(`CM_<MODULE>_ORIGINAL=1` for the original side) from them, and require identical
final states. Use the sweep rather than a loop of your own; it runs in parallel:

```sh
python3 tools/<module>_audit.py --entries > ENTRIES
python3 tools/replay_sweep.py census ENTRIES
python3 tools/replay_sweep.py pair CM_<MODULE>_ORIGINAL --captures CAPTURE...
```

One `MATCH` from a capture that reaches the module is the required pair. `STALE`
means the capture fails even with the module forced to original, and `SAME` that
the C++ may not have run: count neither. A census misses same-page and in-place
calls and can't see into a capture that fails, so before relying on the fixtures
try `--check-routines` (`references/verification.md`) on likely captures, then say
that no existing capture reaches the module.

## 5. Test only what changed

Run the module's audit and equivalence tests plus whatever your diff can affect:

| The diff touched | Add |
| --- | --- |
| Generated pages, or code watching an exact PC | `generated_block_accounting` |
| A new module hook or index audit in the generator | `generator_workers` |
| Direct calls between owners | `generated_direct_owner_calls` |
| Another module's files | that module's tests |
| The engine or a runtime hot path | `-R match_engine` |

```sh
tools/dev.sh test -R '^(siprint_equivalence|siprint_audit|generated_block_accounting)$'
```

Don't run the full suite (`tools/dev.sh test` with no arguments) and don't build
other modules' checkers: neither says anything about this diff, and each checker
binary costs about 170 MB on a nearly full disk. A failure in a selected test
blocks the push unless `TASKS.md` lists it as known; anything unlisted counts as new.

## 6. Deliver

In this order:

1. **Normal build.** Reconfigure with the coverage option you added OFF, then build
   and rerun the selected tests. A leftover coverage build must not reach production.
2. **Review.** Run the `code-review` skill on the owned paths, not the whole tree,
   and ask it to compare with the generated reference: at `low` where the checker
   compares every entry with the original, at `medium` for entries it doesn't
   (lowered on 2026-11-20, for cost). Later
   commits that touch only checkers, CMake test wiring, docs or `TASKS.md` need no
   review (decided 2026-11-09). Fix what it finds and rerun what those fixes
   affect. Past module reviews caught real ABI and return-state defects, so this
   is worth its cost.
3. **Install.** `tools/dev.sh install`. The installer signs and verifies the
   bundle, so don't add your own signature checks. If the game is running it
   refuses: leave that under **Blocked on me** and never stop his session.
4. **Progress workbook.** Edit `docs/recompilation-progress.xlsx` with openpyxl
   (load `anthropic-skills:xlsx` first). It is the local copy of Victor's Google
   Sheet and the record since 2026-11-09; he refreshes the Google Sheet from it.
   In `Módulos C++`, fill the module's row as the `CASH.CPP` row is filled: status
   `Concluído`, new routines, audited total, reliability and a short note in
   Portuguese. In `Resumo`, update the date and note. Read it back: formulas and
   neighboring rows unchanged. Then run `python3 tools/progress_sheet.py refresh`,
   which rebuilds the `Visão Geral` tab and prints the totals: completed modules
   up by one, routines up by this module's count.
5. **Docs.** A few lines in `docs/cpp-rewrites.md` for each quirk or contract
   worth knowing; `README.md` only if user-visible status changes.
6. **Commit and push.** Stage owned changes only. Where a shared file also holds
   someone else's hunks, stage yours with `git apply --cached <patch>`, since
   interactive staging isn't available. The commit message is the record: what
   changed, why, how it was verified and what wasn't. Remove your ticked items
   from `TASKS.md` in that same commit, and don't copy evidence into it.
7. **Clean up.** This is part of delivery, because the disk is nearly full and
   evidence piles up fast (9 GB by 2026-10-30, almost all raw coverage profiles):

   ```sh
   python3 .claude/skills/recompile-module/scripts/clean_evidence.py MODULE          # shows what would go
   python3 .claude/skills/recompile-module/scripts/clean_evidence.py MODULE --delete
   ```

   It removes profiles, logs, baselines, the coverage output and the module's
   checker binary, which `tools/dev.sh build cm-<module>-checks` recreates. It
   keeps the ledger and small notes, and refuses a module with uncommitted work.

If a module takes several blocks, each block that passes its checks lands as its
own reviewed commit, even while another gate is still open. Don't mark the module
complete early.

## Accurate, and careful with weekly usage

Victor pays for this from a weekly limit (his request, 2026-11-02). media.cpp took
19 points of it or more. Save tokens by not repeating work, never by checking less.

**Not negotiable, whatever the usage:** original/C++ comparison of every entry, one
run of all entries together, mutated inputs, the call trace with arguments, a negative
control, a review before a production commit, and a report that says what wasn't
verified. If something has to give, land less and say so. Don't weaken a check to finish.

Machine time is free, tokens aren't, so prefer a long local run to an agent:

- **Say the cost first.** A block costs about 80-200k tokens per 1,000 instructions,
  and a `high` review 350-500k for about 15 files. For a module over 20,000
  instructions, or a block you expect to pass about 500k tokens, state the
  estimate and wait for his answer (2026-11-09). Below that, state it and go on.
- **Fix the checker before fanning out.** Start from `native/media_checks.cpp` and
  `tools/call_arguments.py`, the strongest checker so far: a gap found after the blocks
  are written means rerunning them all. Pilot one or two blocks and read their code
  before launching the rest.
- **Compress before reading.** A script may draft repetitive routines from the
  listing, and a data table may replace them, as long as what lands reads as source
  (`native/media_text_b_*`: 6,228 instructions, about 1,100 lines, 339k tokens).
  Agents read a routine in parts, once.
- **Agents read Ghidra's decompiled C, with the listing as the reference**
  (2026-11-11). `tools/DecompileSelected.java` writes one `.c` per routine (run it
  as `tools/dev.sh export` runs `analyzeHeadless`, with `-readOnly -noanalysis`); a
  1,610-instruction routine is about 700 lines of structured C. It gets wrong or
  hides: registers a callee leaves besides r3 (`extraout_r4`), implicit arguments,
  jump tables, single against double precision, the sense of 64-bit compares. The
  brief sends the agent to the listing for those, and gives it the call sites with
  their return addresses. `.local/rewrites/manager_manager/brief-native.md` is the
  template. The first block written this way cost 135 tokens per instruction;
  the register-by-register blocks before it about 240.
- **One agent per block, `sonnet` by default.** No more than about six at once, none
  waiting on timers or monitors, and stop finished ones that keep notifying.
- **Get the design right in the brief.** Names, shared helpers and record views cost
  least when written the first time: a later naming pass rewrites the block and repeats
  its runs. Lessons go into the brief as soon as a block teaches them.
- **Review in batches, once.** Review several finished blocks together. Don't repeat
  a review after mechanical fixes; the checker covers those.
- **Run the expensive checks once, on final code,** in one command: all entries,
  mutations, trace and coverage on the instrumented binary, then pairs and tests. Do
  this before spawning anything for coverage gaps, because mutations close many.
- **Shard the full run, and let the test be the run** (decided 2026-12-11). Use
  `native/check_shards.hpp` in the checker (`--shard i/N` over the cases' ordinals, seeds
  and sampling from the case alone via `case_random`, `--reached`/`--require-reached`)
  and `cm_add_sharded_test(... REACHED ...)` in CMake, as `manager_manager_equivalence`
  does. Prove once that the shards' totals equal an unsharded run's. `tools/dev.sh test`
  runs at most a third of the RAM's worth of shards at once (each ~1.5 GB; 12 at once ran
  the machine out of memory), so never launch shards by hand in parallel beyond that.
  While fixing, run the affected blocks (`CM_<MODULE>_BLOCK`), not the full run, and run
  the full check once, through ctest.
- **Close coverage in one pass, by risk.** Paths that reach simulation, RNG or saves
  first. Before spending on cases, sort out what a proof or a compiler mapping settles.
- **Read reports, not transcripts.** Keep status notes to a line, and don't poll.

If he says usage is tight, stop the agents and validate what they left with local
runs. Then commit what passes, list the rest in `TASKS.md` and don't call the module
complete. A draft block stays out of production until its open outcomes close, and
the report says which blocks are routed and which are drafts.

## Using subagents

Small modules don't need any. For larger ones, split independent blocks and match
the model to the work: `haiku` for searches and reading tool output, `sonnet` for
well-specified blocks, `opus` for hard equivalence reasoning. Give each block
exclusive ownership of its files, and check returned evidence yourself: a
subagent's confidence is not proof of equivalence.

Get a fresh `opus` read when targeted inspection leaves competing interpretations
of stack, ABI, memory, floating point, RNG or save behavior, or when the same
divergence survives two distinct evidence-based fixes. Size or compiler errors
are not reasons to escalate.

## Ending the run

Finish with **Blocked on me**, **Changed**, **Found** and **Next step**. Under Changed give the
exact implementation and production counts, which tests passed, what wasn't
verified and whether all four dimensions closed. Don't write separate reports.
