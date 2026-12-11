# CM 01/02 native port: how we work

Championship Manager 01/02 for Apple Silicon. The original 32-bit PowerPC Mac
executable is statically translated to C++ (Ghidra export → `tools/compile_recomp.py`
→ Clang), runs on native macOS bridges (`native/platform.cpp` and friends), and
hand-written C++23 replacements gradually take over generated routines. README.md
has the overview; `docs/aot-port.md` explains the pipeline.

**The goal is the complete C++23 port**: every routine the game runs gets a
hand-written replacement, and the generated bodies leave production. Native
performance comes first for now (decided 2026-10-20); where a slow path can be
rewritten rather than tuned, rewriting serves both.

## Working style

When a step doesn't need my input, keep going. Put status notes in the same message as your next action.
Stop and ask only when you can't continue without me, or before anything destructive: deleting data, force-pushing, or changing anything outside this repository. Installing the app with `tools/dev.sh install` is routine and doesn't need asking.

- If a task has no finish line, state the one you'll use in one line, then start.
- On a run with several steps, keep the work list in `TASKS.md`: tick items when done, add what you find, and move decisions you need from me to its top section.
- Split audits and broad reviews across subagents, and check each subagent's evidence before you accept it.
- Before committing a change to the generator, the runtime, a semantic replacement, or file/save handling, run a review pass (the code-review skill) and fix what it finds. Pass it the paths you changed, never the whole diff: the tree often holds other sessions' work. Use `low` where a checker compares every changed entry with the original, and `medium` otherwise (lowered from `medium`/`high` on 2026-11-20, for cost). No review for a diff that doesn't reach production code (checkers, test wiring in CMake, docs, `TASKS.md`; decided 2026-11-09), nor for screens, texts and host UI code that touch no simulation, RNG or save: I find those errors in play (decided 2026-11-20).
- Mark anything you couldn't confirm, and say where you looked.
- Talk to me in the language I write in. Code, comments, docs and commit messages are in English.
- End every run with four headings: **Blocked on me**, **Changed**, **Found**, **Next step**. Under Changed, say how each change was verified and what wasn't. Under Next step, name the one concrete thing that comes next and whether it waits on me.

## Rules that don't bend

- When modularizing a domestic or international competition, follow the “Optional historical rule changes” section of `docs/season-competition-rules-plan.md`. Each league or cup can have zero or more verified rule changes, each effective from a competition season. Use the shared timeline resolver with the career's “Regras realistas” setting. The UEFA Cup in 2004/05 illustrates one format change; the same design must support changes to qualification, promotion, calendars and match rules.

- The game must behave as the original: the memory the game reads, RNG draw order, save format and screens. That is the whole equivalence target. Instruction counts are diagnostics; rewrites and optimizations may change them (decided 2026-10-20).
- One approved exception (decided 2026-11-24): the play phase of background matches runs on several threads, each match with its own RNG stream. It is the game's default since its results were compared with the original order's (`TASKS.md`, “Parallel play phase”); the Game Settings row “Parallel Matches” turns it off. The original order stays in the code; every equivalence check, replay and capture runs in it (they never initialise the setting, and `CM_MATCH_DAY_ORDER` overrides it), and it must stay identical to the original. Nothing else may change results without asking. Tag `sequential-reference-2026-11-24` is the last state before this work.
- Rating cache (decided 2026-12-05): within one match set-up, a repeated rating_c call with the same arguments and stack words returns the stored result (`native/match_man_rating_c_cache.hpp`). It skips the call's stack bytes and callees; memory outside the stacks and RNG stay identical on the captures. On in play; replays, checkers and recorded sessions run the original calls; `CM_RATING_CACHE=0/1/verify` overrides.
- New-game defaults (decided 2026-12-05): England, once selected, always plays its Conference, and the league selection screen offers no Conference toggle for it (`native/new_game_defaults.cpp`). On in play; replays, checkers and recorded sessions keep the original's choices; `CM_NEW_GAME_DEFAULTS=0/1` overrides.
- Corrected rules (decided 2026-12-02): logic errors of the original that Victor approves are fixed in play, with no setting (`native/rule_fixes.hpp`, `docs/original-logic-quirks.md`). Replays, checkers and recorded sessions keep the original rules, which stay in the code and identical to the original; `CM_RULE_FIXES=0/1` overrides. Each fix needs his yes.
- Parallel Matches also runs candidate eligibility and advance staff scoring on workers. Each batch locks shared manager-list traversals and transfer queries in separate domains. A worker that reaches an assertion returns an error for the game thread to handle (`TASKS.md`, “The shortlist manager's 37%”).
- Leftover stack follows a per-reader contract (decided 2026-11-06; it replaces the exact stack image of 2026-10-23). The original reads stack bytes it never wrote, and some of those reads change RNG and records. A rewrite must leave the bytes that a known reader reads, where it reads them: `cm-world-replay --stack-audit` lists each reader with the code that left its bytes. Where a reader reads what a callee left, the rewrite calls that callee with the original stack pointer. Every other stack byte is free (native locals, no spills, no frame filling), and results must stay identical. A reader that no capture reaches is the remaining risk, so each rewrite's commit names the captures its contract came from. Background matches are audited on ref-week's relaxed week (`tools/stack_contract.py`; decided 2026-12-04), so code they run follows this contract too; code that only the watched match runs (match screens, live commentary) has no capture and keeps the full image.
- FPSCR status bits (decided 2026-12-05): native-first code doesn't keep the FPSCR's status bits (0-23: sticky exceptions, FX/FEX/VX, FR/FI, FPRF). The game reads the FPSCR only through setjmp's `mffs`, into a jmp_buf word only longjmp reads. Every value, the rounding mode and the enables stay exact; checkers under the native contract compare FPSCR bits 24-31 only (`native/native_fp.hpp`).
- For rewrites the generated code is the reference. Where the reference differs from PowerPC hardware, fix the generator and the rewrites together, as done for multiply-add: one rounding, as on the PowerPC (decided 2026-10-20). Rewritten code uses the builder's multiply-add methods, which take precision from the original instruction.
- Ask before a change that alters simulation results or RNG order relative to the reference. Keep working on other items while you wait.
- Fix the generator or runtime; never hand-edit generated pages, which are regenerated.
- Don't touch original game files, the reference save in `saves/` (Git LFS; test on copies), or `~/Library/Application Support/CM 01-02 Native` except through the installer and normal play.
- Never commit original game content, exports, generated C++, binaries, saves other than the LFS reference, logs or captures. They live in `.local/`.
- No `-ffast-math` or anything else that relaxes floating point.

## Build, test, install

Everything uses `.local/current/{export,generated,build}`; machine settings (Ghidra, JDK) are in `.local/current/env`.
Benchmark inputs live in `.local/benchmarks`: `match/` (600-advance snapshots), `world/` (captured world operations), `saves/` (the 26-country career and a pre-match save) and `harness/` (benchmark sources).
`cm-world-replay <capture> [runs]` times a world capture and checks its end state; `--profile <file>` plus `tools/guest_profile.py <file>` shows which original routines the time goes to.
`tools/replay_sweep.py census <entries>` lists which existing captures reach a set of routines, and `tools/replay_sweep.py pair CM_X_ORIGINAL [--captures ...]` runs original/C++ pairs, in parallel; a stale capture or a timeout never counts as a pass.
`tools/game_driver.py` drives an isolated copy of the real game through its own commands, controls and keys (no coordinates): `prepare NAME --save PATH`, `launch`, `send NAME "command load_game" "control 11" "snapshot x"`, `advance --days N`, `stop`. Use it for paths tests can't reach and for end-to-end timing.

| Command | When |
| --- | --- |
| `tools/dev.sh export` | After editing `tools/discovery_roots.txt` or `tools/ExportRecomp.java`. A few minutes. |
| `tools/dev.sh generate` | After changing the generator or its audits. Rewrites only changed pages and lists them; check the list matches what you meant to change. |
| `tools/dev.sh build [targets]` | Incremental build of the app and every test binary already built. Name a target (`cm-platform-checks`) to build one more. |
| `tools/dev.sh test [ctest args]` | No arguments: every test that can run here without opening an app window. Use `-R` while iterating; the Match Debugger protocol tests open the debugger, so run them (`-R match_debugger`) only when debugger code changes. Sharded checker runs (`cm_add_sharded_test`) get a memory budget of a third of the RAM (`CM_TEST_MEMORY_GB`); plain `ctest -j` has none, so don't use it for them. |
| `tools/dev.sh install` | Installs the built app; refuses while the game runs; saves and game data are preserved. |

Generated pages count instructions per straight-line run, so the PC is exact only at run starts. Code that watches an exact guest PC (compares `pc` with a literal address) needs `tools/dev.sh generate` afterwards, which gives that instruction a run of its own; `generated_block_accounting` fails until then.
Editing `native/aot_runtime.hpp` or another header the generated pages include recompiles ~1,900 pages. Don't build every test target: each test binary is ~170 MB and the disk is nearly full.

## How much verification

| Change | Verify with |
| --- | --- |
| Docs, scripts, tooling | Run the script, or its tests if it has them |
| macOS bridges, installer, UI host code | Build; the area's tests; add a regression test when the bug can be reproduced without the game |
| Generator, runtime, semantic replacements | Regenerate if the generator changed; build; the area's equivalence/profile tests; `-R match_engine` when the engine or a runtime hot path changed |
| Performance | All of the above, plus alternating paired timing on the same captured input (at least 5 pairs). Keep only measured wins; put the numbers in the commit message |
| File or save handling | Focused original/rewrite checks of serialized bytes, counts and failure paths; native persistence checks when needed to establish compatibility |

Victor owns gameplay QA while playing (confirmed 2026-10-28). Limit automated
verification to properties ordinary play cannot reliably establish: original/
rewrite equivalence, guest memory/ABI, RNG ordering, binary save compatibility,
and relevant error or rare paths. Run the focused checks for changed code and
only the integration checks needed to prove those properties. Do not require
the full available suite, repeat unrelated module checks, or make routine UI
and gameplay checks a delivery gate. Use career copies for any necessary
native checks. Report the selected scope and any interrupted checks accurately.
A new failure in required checks blocks the push; known failures are listed
in `TASKS.md`.

Victor owns long-running gameplay and full-season QA (confirmed 2026-10-27).
Do not run a full-season campaign or require an end-to-end annual recording
for routine module delivery unless he explicitly requests it. This owner-run
QA is outside the agent's completion gates; do not present it as a blocker or
missing verification for a completed module. Keep focused original/rewrite
checks and the necessary integration/persistence checks above.

Career testing, visual checks, manual save/reload and new gameplay captures are
his too (confirmed 2026-10-30): do them only when he asks on the task. Existing
captures and controlled fixtures supply the evidence for module delivery.

## Rewriting the game

- Rewrite one coherent subsystem per block: routines that call each other and share data. Victor names the module, or it is the next one by routine layer and day weight (`tools/game_inventory.py`; decided 2026-11-06, replacing the random pick of 2026-10-30). Whole-module reconstructions follow the `recompile-module` skill.
- Write real C++: named types for game records, plain control flow, direct calls to other rewritten routines rather than through the dispatcher. The instruction-level builder (`SemanticGuestCall`) is a stepping stone, not the target.
- Check each block against the generated reference: run both from the same captured states (real match and daily-update captures plus edge cases from the code) and compare what the game can observe. Include one case that shows the check fails when it should.
- Coverage follows who can see the error (decided 2026-11-09). Every outcome that reaches simulation, RNG, records or saves needs a check or a proof that the original can't reach it; until then the block stays a draft and the game runs the original. For screens, texts, dialogs and printing, compare what existing captures and fixtures reach, write the rest from the listing, review it and route it; list the unexercised paths in the commit. Victor finds those errors in play.
- Then hook it in the generator, regenerate, run the area's tests, and run one paired replay with identical final state.
- Independent subsystems can be worked in parallel by subagents. Each block still lands as its own reviewed commit.

## Recording work

- Whenever a module's C++23 reconstruction is completed, update the progress
  workbook `docs/recompilation-progress.xlsx` as part of the same delivery. It is
  a local copy of the
  [Google Sheet](https://docs.google.com/spreadsheets/d/1nAl1ojgAi6lJlIAllCFNSPQ-I-HfGgG155MeNJ85Fd4/edit)
  and the record since 2026-11-09; the Google Sheet is Victor's to refresh from it.
  Record verified routine counts, production status, checks and remaining limits,
  then run `python3 tools/progress_sheet.py refresh` and check the totals it prints.
- The commit message is the record: what changed, why, how it was verified, and what wasn't verified. Don't write separate delivery reports.
- Commit each verified change to `main`. Push normally once the required focused checks pass. Never force-push or rewrite history.
- After delivering a rewrite, delete its bulky evidence so the disk doesn't fill (`.claude/skills/recompile-module/scripts/clean_evidence.py`; decided 2026-10-30).
- Update a doc only when the behaviour it describes changes, or when you learn something non-obvious (a quirk of the original, a contract). A few lines in that subsystem's doc. Update README.md when user-visible status changes.
- Skip the old rituals: hash inventories of protected files, per-delivery install scripts, Mach-O section comparisons, handoff prompt files, and repeating the same status paragraph across several docs.

## Older material

`docs/features/*-prompt.md` and the long `docs/native-*.md` reports come from the earlier process. Read them for background on a subsystem; their acceptance rules no longer apply.
