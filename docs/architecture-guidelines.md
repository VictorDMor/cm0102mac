# ReCM architecture guidelines

**Goal** — Make a football rule understandable, changeable and testable without
booting the PowerPC runtime, while retaining the original Mac program as an
executable reference.

Use this guide when choosing a reconstruction block, introducing a native type,
changing dispatch, or reviewing a refactor. Apply it to the boundary being
changed. Existing code can migrate one tested caller at a time. The fidelity
and delivery rules in [CLAUDE.md](../CLAUDE.md) and the comparison contracts in
[cpp-rewrites.md](cpp-rewrites.md) still govern acceptance.

**Production routes** — The [route registry](../tools/production_routes.toml)
verifies 20 match-event starts, six Croatian Cup starts, 32 training
manager starts, 15 schedule starts, 12 edit session starts, the shared
forward byte copy, 14 archive starts, seven record-list starts, 15
virtual staff starts, 16 squad manager starts, 26 key nation starts,
three fixture filters, 16 stadium routines, 15 host country routines, two shared
file helpers, six file-backed list routines, six screen builders, 15 area routines,
eight control routines, three attendance routines, 23 shared rulebook starts,
14 record utilities, eight linked text starts and 22 match official
manager starts.
The 27th key nation entry retains its engine initialization owner.
The other families still rely on registration as an estimate. Use
`tools/dev.sh equivalence` to check test availability before selecting work.

## 1. Measure what actually runs

The 11 December 2026 review found that an entry can have a C++ implementation
while production still executes generated instructions. The reverse also occurs.
A fresh run of [game_inventory.py](../tools/game_inventory.py) on 29 December
using the local export and generated metadata reproduced these counts.

| Question | Snapshot | What the number establishes |
| --- | ---: | --- |
| How many routine starts have a registered C++ owner? | 4,142 / 7,742 (53.5%) | Metadata coverage across all C++ styles |
| How many starts lack that registration? | 3,600 | Entries to classify, including special dispatch paths |
| How many are at layer zero? | 2,277 | The static graph reports no generated callee outside their dependency group |
| How many fully owned modules still reach generated routines? | 55 / 121 | Potential dependencies along the original call graph |
| How many modules have been signed off in the [workbook](recompilation-progress.xlsx)? | 110 / 391 | Delivery status under the workbook's own module definitions |

The inventory treats the intervals of a named, audited unit as closed.
A call to a shared helper beyond those intervals still counts as a
dependency. It cannot add a routine to that unit. Run
`game_inventory_controls` to check the bounds and source-name handling.

The static graph shows no generated routines below `MATCH_ENG`, `MATCH_PL`
or `OFFICIALS_MANAGER`. With the two file helpers in C++, the same holds for
`STADIUM`, `HOST_COUNTRY`, `MATCH_STATS`, `WEATHER` and `HALL_OF_FAME`.
The file-backed lists clear the last generated dependencies of `CLUB_HISTORY`,
`INJURY` and `PLAYER_STATS`. There are 16 below `MANAGER_MANAGER` and 40 below `DISCIPLINE`.
These sets can overlap.
Typed calls can bypass old edges, and unresolved indirect calls can hide others.
Do not sum the counts or infer the fraction of a match spent in generated code.
Record the export, generation inputs and build used for each new measurement.

### Classify the implementation and the route separately

| Implementation | How to recognize it | Next useful change |
| --- | --- | --- |
| Generated AOT | The recompiler emits the executable body from the original instructions. | Establish the contract and an independent comparison. |
| Semantic C++ retaining the PPC image | Handwritten code reconstructs guest registers, stack operations or instruction sequences, often through a builder. | Name the decisions and isolate the effects that callers observe. |
| Native-first C++ | Ordinary control flow and typed helpers express the algorithm, but it still reads guest memory or invokes guest callees. | Extract one decision or data contract and migrate a real caller. |
| Architecture-independent C++ | A standalone test can compile and exercise the rule without the guest runtime, generated pages, macOS or a save image. | Reuse the same rule from other callers and retire redundant implementations. |

Classify at function or decision level. A portable rule inside a guest-bound
routine does not promote the whole module. For each changed entry, record the
default route, any conditions that cause a decline or fallback, the reference
route, and the paths observed by tests. Keep unobserved paths **unknown**.
Report a module as independent only when its domain code and required callees
pass the standalone test and its production callers actually use that code.

## 2. Put football decisions behind typed interfaces

**Rules** decide what happens. **Bindings** translate between those decisions
and the legacy program. A binding can call a rule. A rule cannot include a
binding, read an address or choose a platform service.

| Responsibility | Proposed home | Allowed dependencies |
| --- | --- | --- |
| Domain values, match decisions, competition and staff rules | `native/engine/<domain>/` | Standard C++23, domain types, explicit inputs and narrow service contracts |
| Guest layouts, ABI, dispatch, original bodies and save codecs | `native/compat/` | Engine interfaces, guest runtime and generated entry points |
| Files, windows, event loop and native services | `native/platform/macos/` | macOS APIs and service contracts |
| Presentation, layout and user commands | `native/ui/` | Read models and command interfaces |
| Comparison runners, controlled fixtures and negative controls | `Tests/<domain>/` | Public rule interfaces and the adapters being tested |
| Entry declarations, validation and page emission | `tools/recompiler/` | Export data, audited metadata and build inputs |

These are target locations. Establish the dependency boundary before moving
files. Keep existing command paths stable. The application wires the layers
together. A gameplay rule should have one implementation regardless of whether
the caller is a generated page, a typed C++ caller, a screen or a test.

### Worked example — a disciplinary ban

The C++23 [review rule](../native/engine/discipline/review.hpp) determines
which flags trigger review and whether the signed date gap calls for a 90-day
or 180-day suspension. Build and test it without a PowerPC export, a save or
the macOS host.

```sh
cmake -S native/engine/discipline -B .local/discipline-rules
cmake --build .local/discipline-rules
ctest --test-dir .local/discipline-rules --no-tests=error --output-on-failure
```

The [binding](../native/discipline_review.cpp) reads the second flag only if
the first does not trigger review. It writes 90 days before looking up the
key dates. A signed gap below 80 triggers a second write of 180 days. At 80
and above, any value left by a callback must survive. Registration, news and
random draws stay in the binding.

The [standalone cases](../Tests/discipline/review.cpp) check both sides of
the threshold and detect an inclusive comparison. The [binding cases](../native/discipline_checks_review.cpp)
record what the two date calls see and leave 91 days in the frame to expose
a redundant write. Run `discipline_equivalence` and `discipline_production`
for the original comparison and route checks. Reverting this extraction
requires no save migration.

The [suspension rules](../native/engine/discipline/suspension.hpp) share
the same start-date decision between match service, the news and the ban
description. Their counter view preserves the order of writes and reloads
at signed byte or halfword width. Serving a match ends a ban on equality.
A default reduction ends it at or below the number served. An explicit
match reduction can leave a zero limit in force.

The [standalone counter tests](../Tests/discipline/suspension.cpp) cover
wraparound, cancellation and expiry. The [guest fixtures](../native/discipline_checks_bans.cpp)
sample the record at history insertion and at release, before clearing
can hide a wrong value. The news fixtures check the two date arguments
even when the screen is absent.

### Worked example — match tendencies and random draws

The [side calculation](../native/match_eng_shots_tendencies.cpp) calls the
[tendency rules](../native/engine/match/tendencies.hpp) for the rating bands,
role priorities and team adjustments. The [binding](../native/compat/match/tendencies.hpp)
translates nominal percentages into table slots. It reads the live coefficients
at their original precision. A borrowed range of player attributes ends before
the next draw. A read observer or a partial record requires individual loads.

The match draw and the side calculation use the same [pool](../native/compat/match/draw.hpp)
and [signed arithmetic](../native/engine/random/draw.hpp). A zero bound leaves
the cursor alone. A bound of minus one consumes a sample and returns zero.
Large bounds can consume a second sample after the tenfold product wraps.
The [work cost](../native/engine/match/condition.hpp) also has two callers,
the full player entry and the native side calculation.

Build `native/engine/match` on its own to run `match_space_rules` and
`match_tendency_rules`. With the saved play state, run
`match_eng_tendencies_world_equivalence` and `match_eng_draw_world_equivalence`.
The [access checks](../Tests/support/match_accesses.hpp) compare ordered reads
and then repeat selected cases with production callees and only a write observer.
This second comparison exercises the optimized path that read tracing disables.
Neither extraction changes the saved record layout.

### Data ownership and persistence

- Give each record layout one owner. Reuse a checked view for repeated fields
  such as those in [match_eng_fields.hpp](../native/match_eng_fields.hpp).
  Convert signedness, byte order, sentinel values and units there. Distinguish
  a person ID, a club ID, a guest address and a host pointer in public APIs.
- Keep guest memory authoritative while legacy callers can mutate the record.
  Start with a scoped view or immutable inputs. After a callback that may
  mutate them, reread the affected fields. Avoid a second writable copy.
- Before transferring ownership to a native record, list every reader, writer,
  alias, callback and serializer. Prove when data crosses the boundary, how
  partial failure behaves and which bytes survive a round trip. Compare actual
  serialized bytes, sizes, ordering and observable padding. Never dump a host
  struct into a legacy save.
- Separate database edition, simulated season and rules already materialized in
  a career. Resolve the applicable profile at setup or rollover. Preserve the
  active season on load. Follow the [season rules plan](season-competition-rules-plan.md)
  for optional historical changes. Reuse the [Croatian Cup profile](../native/croatia_cup_profile.hpp)
  for shared round mechanics. Its [binding](../native/croatia_cup.cpp) owns
  the different failure values expected by construction and rollover.

### Play, reference and performance

Keep verified historical behavior independently selectable for comparisons.
Put approved gameplay changes behind an explicit policy at the decision point.
Test the historical and intended outcomes separately. Obtain Victor's approval
before changing simulation results or RNG order. UI and debug commands must go
through the responsible game operation so they preserve its invariants.

Keep candidate scoring parallel. Define who owns every mutable input and when
workers publish results. Preserve ordering and tie breaks wherever they affect
the result. Keep the original order available to the reference runs. Exercise
the parallel path independently, including worker failure. A serial replay alone
cannot establish thread safety.

For a cache, document the key, its lifetime, invalidation and skipped side
effects. [RatingCacheScope](../native/match_man_rating_c_cache.hpp) bounds reuse
to a single setup and excludes ratings that consumed RNG. Its approved stack
exception applies only there. Measure at least five alternating baseline and
candidate pairs on identical inputs. Report the median and spread for the hot
operation and the wait the player experiences. Retain only reproducible gains.

[paired_replay.py](../tools/paired_replay.py) alternates the order of two
builds. Keep a copy of the baseline under `.local/`. For a long recording
use one run per process and no discarded warmups, for example

```sh
python3 tools/paired_replay.py .local/replay-before .local/current/build/cm-world-replay \
  6 .local/benchmarks/world/ref-week --timing --relaxed --runs 1 --warmups 0
```

The default requires the recorded end state. Use `--relaxed` only for a
transcript where the builds can agree with each other despite a common
difference from the recording. Every run, including each warmup, must agree
on imports, state outside the stacks, file writes and the reported first
difference. Compare `--phase advance` or `--phase set_up` separately using
two `cm-world-replay-phases` builds. Replay time includes verification work.
Keep it separate from time measured in the running application.

## 3. Make the build and the inventory agree

### Extend the production route registry

The version 1 registry selects hooks and supplies the CMake sources for seventeen
families. Full generation writes the resolved entries and their reference,
checker, fallback and caller metadata under `productionRoutes` in
`compilation.json`. The legacy `semanticReplacements` list stays unchanged.
Run `tools/dev.sh generate` after a registry edit. Both CMake configuration
and the inventory reject stale pilot metadata or incompatible emitted entries.

For a standard adapter, register its imported audit and probe policy in
[`production_routes.py`](../tools/production_routes.py). The generator checks
the whole source unit with `require_<family>_index`. Select a production
subset only when another owner retains a shared entry. Keep the explicit
`<family>_hooks` option for reference generators. Partial generation disables
these adapters. Check index coverage with `production_route_registry` and the
emitted guards with `generated_direct_owner_calls`.

| Family | C++ implementation | Default production route |
| --- | --- | --- |
| `MATCH_EVENTS.CPP` | Independent references cover all 21 source entries. Two additional emission helpers belong to `MATCH_ENG`. | Seven emission, nine commentary, two history and two initialization routines dispatch to `match_event`. Catalog cleanup keeps its `MATCH_ENG` hook. The component builders are test-only. |
| `cro_cup.cpp` | Six audited entries with three original direct call sites and four vtable slots. | All six dispatch to `croatia_cup`. The generated reference is separate. |
| `TRAINING_MANAGER.CPP` | 32 entries, 97 direct call sites and a comparison callback. Portable weekly and assignment rules live in `engine/training`. | All 32 dispatch to `training_manager`. Select the original for the entire nested manager call tree with `CM_AOT_TRAINING_MANAGER_ORIGINAL=1`. |
| `TRAINING_SCHEDULE.CPP` | 15 entries, 44 direct call sites and two callback descriptors. The file filter has no direct caller. | All 15 dispatch to `training_schedule`. Use `CM_AOT_TRAINING_SCHEDULE_ORIGINAL=1` for this family, independently of the manager selector. |
| `TRAINING_EDIT_SESSION.CPP` | 12 entries and 23 direct call sites. Both destructors are reached through descriptors. The manager also uses the element destructor. | All 12 dispatch to `training_edit_session`. Use `CM_AOT_TRAINING_EDIT_SESSION_ORIGINAL=1` for the original routines. |
| `ZIPDIR.CPP` | 14 entries and 1,634 direct calls, including 18 within the family. Portable directory, name, transfer and run-length rules live in `engine/archive`. | All 14 dispatch to `zipdir`. Use `CM_AOT_ZIPDIR_ORIGINAL=1` to select the original family. |
| Record lists | Seven operations and 739 direct calls. Portable removal and assignment rules live in `engine/records`. | `record_list` owns the cursor, append, removal and assignment. Select `CM_AOT_RECORD_LIST_ORIGINAL=1` for these seven and `CM_AOT_UTILITY_OBJECT_ORIGINAL=1` for the node and list lifetimes. |
| `VIRTUAL_STAFF.CPP` | 15 entries and 46 direct calls, including 28 within the family. The standalone rules in `engine/virtual_staff` cover reservations, eligibility, squad quotas and player generation. | `virtual_staff` owns all 15. The match-day and simulated-statistics callers use `MatchSquads`. Select the original family with `CM_AOT_VIRTUAL_STAFF_ORIGINAL=1`. |
| `SQUAD_MANAGER.CPP` | 16 entries, 136 direct caller sites and two league calls through descriptors. `engine/squad_manager` separates number assignment, registration and notice rules from club and contract storage. | `squad_manager` owns all 16. Temporary player creation calls the numbering query directly. `CM_AOT_SQUAD_MANAGER_ORIGINAL=1` selects the original family independently of ZIPDIR. |
| `KEY_NATION.CPP` | 27 entries and 203 direct caller sites. The [standalone rules](../native/engine/key_nation) cover calendar setup, date windows, season labels and nation ordering. | `key_nation` owns 26. The shared table initializer remains in `engine_initialization`. `CM_AOT_KEY_NATION_ORIGINAL=1` covers all 27 without changing other startup routines. |
| Fixture filters in `FRIENDLY.CPP` (partial) | 3 predicates and 123 direct caller sites. The [standalone rules](../native/engine/fixture_filter) distinguish friendly cup IDs, daily candidates and statistics exclusions. | `fixture_filter` reads competition IDs in the original order and shares the calls with `COMP`, `COMP_UTIL` and `RULING_BODY`. `CM_AOT_FIXTURE_FILTER_ORIGINAL=1` selects all three originals. |
| `RULING_BODY.CPP` | 20 base methods and three shared virtual defaults, with 145 direct call sites. The [rules](../native/engine/ruling_body) cover cards, referrals, hearings and eligibility. | `ruling_body` owns all 23. Eight methods have only indirect callers. `CM_AOT_RULING_BODY_ORIGINAL=1` selects the originals without changing country rules. |
| `RECORD_UTILS.CPP` | 14 entries and 260 direct call sites. The [record rules](../native/engine/records) cover scores, venues and durations. | `record_utils` owns all 14. Club and competition records share [summary and news calls](../native/compat/record_utils/query.hpp). `CM_AOT_RECORD_UTILS_ORIGINAL=1` selects the originals. |
| `comp_text.CPP` | 8 entries and 2,879 direct calls. The [layout rules](../native/engine/linked_text) cover line breaks, centering and the scrollbar retry. | `linked_text` owns all eight. Club and squad notices use the same [writer](../native/compat/linked_text/writer.hpp). `CM_AOT_LINKED_TEXT_ORIGINAL=1` selects the originals. |
| Match attendance | Three routines and eight direct calls. [Match rules](../native/engine/match/attendance.hpp) cover demand, travel and capacity. | `match_attendance` runs during setup. `CM_AOT_MATCH_ATTENDANCE_ORIGINAL=1` selects the originals in replay. The venue score shares its random draw. |
| `FILE_LLIST.CPP` | Six history routines and 70 call sites, including a recursive batch write. | `CM_AOT_FILE_LLIST_ORIGINAL=1` selects all six. The [world test](../Tests/file_llist/world.cpp) checks the serialized links and the input list after reuse. |
| `GUI_UTILS.CPP` | Six screen builders with 164 direct incoming calls. | `CM_AOT_GUI_UTILS_ORIGINAL=1` selects all six. The [world test](../Tests/gui_utils/world.cpp) builds panels, a grid, tabs and navigation on a fresh display table. |
| `AREA.CPP` and `GUIO.CPP` | 15 panel routines and eight control routines, with 100 and 47 direct call sites respectively. | `CM_AOT_AREA_ORIGINAL=1` and `CM_AOT_GUIO_ORIGINAL=1` select the two families separately. The [world test](../Tests/area_guio/world.cpp) also selects both together, including nested layout and recursive close. |
| `LANGLIB.CPP` | 15 direct entries in four registered families. The comparator is also reached through a descriptor. Generated callers dispatch the variadic formatter by PC so observers can see it. | `CM_AOT_LANGLIB_ORIGINAL=1` selects all 15 entries, including catalogue, lookup and formatting. |
| Shared file opening | Two independent entry points outside named units, with 137 opens and nine string conversion call sites. | `CM_AOT_FILE_OPEN_ORIGINAL=1` selects both originals. The [world check](../Tests/file_open/world.cpp) opens and closes streams with simulated filesystem imports. |
| `HOST_COUNTRY.CPP` | 15 entries, 48 direct calls and a date comparison vector shared by search and sort. [Host rules](../native/engine/match/hosts.hpp) define which bids are visible and when decisions are due. | `CM_AOT_HOST_COUNTRY_ORIGINAL=1` selects the originals. The [world check](../Tests/host_country/world.cpp) starts without a calendar and round-trips all 57 seeded editions. |
| `STADIUM.CPP` | 16 additional entries, 36 direct calls and four comparison callbacks. [Venue rules](../native/engine/match/venue.hpp) cover co-host rotations, eligibility and target crowd. | `CM_AOT_STADIUM_ORIGINAL=1` selects these 16 in replay. Set both switches to run all 19 original entries. The [world test](../Tests/stadium/world.cpp) exercises both groups and compares the archive bytes. |
| `OFFICIALS_MANAGER.CPP` | 22 entries, 118 direct calls and three sort callbacks. Standalone [rules](../native/engine/officials_manager) cover ratings, appointment ranges and retirement. | `officials_manager` handles all 22, including the daily fixture and staff vacancy callers. `CM_AOT_OFFICIALS_MANAGER_ORIGINAL=1` selects the originals. |
| Forward byte copy | One leaf with 63 direct calls. When the destination starts inside the source, later loads see earlier writes. | `forward_copy` uses a bulk move only when byte order, observers, mappings and instruction limits permit. Use `CM_AOT_FORWARD_COPY_ORIGINAL=1` for the original loop. |

For [family dispatch](../native/compat/runtime/family_dispatch.hpp) the
original-body marker belongs to one activation. A direct caller can try
the owner and then enter its fallback page. Both must decline the same
marker. Only the generated page consumes it, after its entry hook and
before its first step. Leave markers for other addresses intact. The
[route controls](../Tests/support/adapter_routes.hpp) check both root
dispatchers, every direct call and the following activation, including
the profiling path.

The [club date query](../native/compat/key_nation/club_query.hpp) accepts
a club address and issues both null date outputs explicitly. A lookup can
borrow the calendar table for one search when all 34 keys are readable,
no observer needs the reads and the budget permits a complete scan.
The [boundary tests](../Tests/key_nation/lookups.cpp) exercise every
possible interruption and incomplete mappings for all four users.

Build `cm-ruling-body-verification` and run `ruling_body_.*` for the
[discipline interface](../native/compat/ruling_body/query.hpp). A booking
query takes a person ID. A suspension check takes a staff record. Serving
a ban can retire it, so [reload the row base](../Tests/ruling_body/eligibility.cpp)
after serving and use the index obtained before the call. The [world
check](../Tests/ruling_body/world.cpp) exercises the compressed book with
the real list and virtual extension calls.

Build `cm-record-utils-verification` and run `record_utils_.*` for
[record notices](../native/compat/record_utils/notice.hpp). The world
check transfers 22 fields with both implementations of the NEWS word
accessors. The [route check](../Tests/record_utils/routes.cpp) also
covers the fallback when a probe, checker or instruction limit intervenes.

Build `cm-linked-text-verification` and run `linked_text_.*`. The
[world test](../Tests/linked_text/world.cpp) lays out repeated links
with the captured fonts. It checks the line and destination of each
control before releasing the original and its independent copy.

Build `cm-officials-manager-verification` and run `officials_manager_.*`.
The [world check](../Tests/officials_manager/world.cpp) rebuilds the
officials list and exercises the three sort callbacks. The [archive
check](../Tests/officials_manager/persistence.cpp) writes and reads
grade records and national groups through ZIPDIR.

The graph reports eleven generated dependencies below `ZIPDIR`, one
below `TRAINING_MANAGER`, three below `TRAINING_SCHEDULE` and none below
`TRAINING_EDIT_SESSION`, `SQUAD_MANAGER`, `VIRTUAL_STAFF`, `KEY_NATION`,
`RECORD_UTILS`, `comp_text`, `OFFICIALS_MANAGER`, `RULING_BODY` or
`TACTICS`. Keep inferred module membership separate from audited totals.
For families outside the registry, `production` remains `unknown`.

Build `cm-training-manager-verification`, `cm-training-schedule-verification`
and `cm-training-edit-session-verification`
with `tools/dev.sh build` and run `training_.*`. Each adapter table binds
audited addresses to typed routines. Full generation verifies
each page fragment, including pages with no entry. A bounded translation
leaves the adapter disabled. The route checker exercises page entry, direct
dispatch and every known direct call site with and without PC profiling.
For a full edit comparison, select all three training families and the
forward copy on the reference side. Build `cm-forward-copy-verification`
and run `forward_copy_.*` and `training_edit_session_world.*` to cover the
copy, its callers and a complete edit. The portable
[edit rules](../native/engine/training/edit_session.hpp) apply all ten
personal schedules even on a clean draft. The spare eleventh slot only
participates in array construction and destruction. The
[schedule format](../native/engine/training/schedule_file.hpp) stages the
108-byte header until it passes validation. A short read after publication
leaves the transferred prefix in place.

Build `cm-zipdir-verification` and run `archive_rules|zipdir_.*`. The
[member reader](../native/compat/zipdir/read.hpp) can borrow the second
buffer of a member for extraction. The compressed input, output and cursor
fields must stay disjoint. Observed, partially mapped or overlapping spans
keep the ordered byte accesses. A refill can occur between a marker and
its value, so no borrowed span survives a file call. The original consumes
a partial compressed item and retains the last run on an exact boundary.
The [archive checks](../Tests/zipdir/archive_flow.cpp) compare the serialized
directory, padding, payload and file calls through close and reopen.

Build `cm-record-list-verification` and run `record_list_.*` alongside the
utility-object checks. A null payload still advances a live cursor. Assignment
clears the destination before reading the source, including on self-assignment.
The [list tests](../Tests/record_list/production.cpp) exercise the two
selectors independently. Constructors, destructors and mutators invalidate
the search index before the first possible partial write. Cursor changes
alone keep the index valid. A constructor that can notify an observer
enters its own dispatcher before the first store. Even matching return
addresses can belong to different calls. A probe within that dispatcher
may explicitly run the leaf in its current scope.

Build `cm-virtual-staff-verification` and run `virtual_staff_.*`. The
[world check](../Tests/virtual_staff/world.cpp) clones an existing week,
empties two rosters and compares real draws, registration, reassignment,
relocation and release. Keep profile classification separate from template
selection. A keeper rating of 15 qualifies for the squad count, but only 20
accepts a template. After 1,000 misses the last sample is still copied.
The [search](../native/compat/virtual_staff/template_search.hpp) checks
the live jump table. It can use the portable selection loop when the
target is unchanged, the pool is mapped, its inputs cannot alias the
generator state and the full retry limit fits the remaining budget. Each
draw still advances the generator in order. Selectors, probes, observed
accesses and partial mappings retain individual calls and reads. The
[boundary tests](../Tests/virtual_staff/template_search.cpp) compare
the final attempt with the original generator, including a first match
on attempt 1,000 and a complete miss.

Attribute assignment copies 70 of 72 bytes. A higher overlapping destination
can feed a later load, so it keeps the scalar field order. An observed or
partly mapped record also needs individual accesses.

Build `cm-squad-manager-verification` and run `squad_manager_.*`. The
[season rules](../native/engine/squad_manager/season.hpp) force profile
seeding in 1998 and otherwise follow the caller’s request. The [archive tests](../Tests/squad_manager/archive.cpp)
check the whole compressed member. Save the year as a zero-extended
four-byte word and restore only the low halfword. A failed transfer
reports the error without closing the member. The
[numbering query](../native/compat/squad_manager/numbers.hpp) keeps all
stack stores. It reuses the saved registers only when no calls or stores
can intervene and no observer can see the omitted reads.

Build `tools/dev.sh build cm-match-event-verification` after changing event
routes. The diagnostics arrays are sized by the route list, so every checker
that reads them must be rebuilt together with the shared runtime.
Run `production_route_registry`, `production_route_dispatch`,
`production_route_profile`, the `match_commentary_*` checks and both family checkers. Use
`CM_AOT_MATCH_EVENT_ORIGINAL=1` to replay the twenty generated event bodies.
The cleanup at `0x101fee90` follows the `MATCH_ENG` selector.
The PC profiler also selects the original. Reverting the registry and its
consumers requires regeneration. No career migration is involved.

For each extension keep the same contract. Each entry needs a stable identity,
audited entry set, implementation family, production
selection, fallback conditions, reference mechanism, build sources and checker.
Refer to existing audited sets by name. Keep algorithms and audit code in their
own modules. Keep competition content in its existing rules files.

1. Validate duplicate owners, unknown entries, missing symbols and ambiguous
   takeovers before emission. Make any precedence rule explicit.
2. Generate a resolved route manifest, CMake source lists and inventory input
   from one declaration. Keep the existing metadata available during migration.
3. Compare declarations with emitted code and observed dispatch independently.
   A test that reads the same declaration twice cannot detect a broken emitter.
   Cover direct, same-page, indirect, callback and fallback paths where present.
4. Switch one family at a time. For the metadata-only pilot, require unchanged
   executable routes, corrected classifications for all 13 starts and a failing
   test for a deliberately incorrect route. Delete duplicate lists only after
   agreement. Roll back the consumer if the two sources disagree.

### Make incremental builds reproducible

Use [dev.sh](../tools/dev.sh) for ordinary and instrumented builds. It checks
the configured export and generated directory, then verifies the full generation
under the same lock used for compilation and export switching. The first build
via [build_aot.sh](../tools/build_aot.sh) also verifies its generation.
Direct `cmake --build` calls bypass this protection.

After changing generator inputs, run `tools/dev.sh generate`, review the changed
pages and repeat the focused build. Changes to discovery roots still require
`tools/dev.sh export` first. If verification reports an unexpected C++ file,
inspect it and move it outside the generated directory before regenerating.

[Generation checks](../tools/generation_freshness.py) cover the indexed export
and segment bytes, local Python imports, entry definitions, route registry,
generation options, observed PCs and hooks that count declined calls. Extend
the input list when adding another data source or a dynamic import. Ordinary
UI edits leave the generation valid when the observed sets stay the same.

Generation removes the old completion marker before updating C++ and preserves
identical files. It checks the emitted bytes and the input snapshot again
before atomically publishing `compilation.json`. The `generation_freshness`
test covers interrupted publication, stale inputs, damaged units, repeated
builds and clean rendering after a watched PC changes.

### Split dependencies before directories

Follow [discipline.cmake](../native/discipline.cmake) for a typed rules
target, a binding in `cm_aot` and the domain's test declarations. Include
the fragment explicitly so the equivalence inventory retains its guards.
Keep shared runtime headers small. Extract a macOS service from
[platform.cpp](../native/platform.cpp) only with its callers and regression test.

[Source discovery](../tools/native_sources.py) walks the native tree for the
generator, host audit and both replay tools. Use a test directory or a
`_checks` suffix for new diagnostics. Football fixture lists are production
code. Preserve the host classification of drawing, debugger and platform
sources when moving them. Compare the discovered sources, watched PCs,
original switches and registered tests before and after each move. Test
nested paths and exclude vendor, generated and test code from production.

The replay tools discover literal `getenv("CM_…_ORIGINAL")` reads and the
application's [per-state selectors](../native/compat/replay/original_routes.cpp).
Use `original_requested` there for `CM_AOT_*_ORIGINAL`. The replay applies them
on every clone and reports their names. The runners reject a missing, extra or
duplicate state selection, including a binary built before the selector was
wired in. Only the recording app forces Date and RNG for a season reference.
The two Croatian Cup reference switches belong to the checker alone.
Selection establishes configuration. Use the specific checker or a trace
to prove execution. The whole-game scan lists equal instruction counts
separately for that reason.

For an adapter with per-entry counters, run
`python3 tools/replay_sweep.py pair CM_AOT_RECORD_LIST_ORIGINAL --verify-routes`
with the relevant selector and captures. This checks the existing counters
after execution without installing a probe. It requires equal call counts for
each audited entry across the original, checked C++ and production runs. A
profile override, incomplete C++ return or missing report fails the pair.
A family with zero calls supplies no evidence. A relaxed pair still reports
any shared difference from the historical capture.

## 4. Make verification failures visible

The December fixes added child-exit checks, completed-replay requirements and
file-write comparisons. Preserve those controls whenever a runner changes.
The historical strict save/load recording still stops at `FSMakeFSSpec` on
both paths, as recorded in [TASKS.md](../TASKS.md). Keep that limitation visible.

| Observation | Verdict | Required response |
| --- | --- | --- |
| Both runs complete, exercise the intended route and agree on the contract | Pass for the covered case | Record the route, inputs and limits. |
| A deliberate mutation produces the expected mismatch | Valid negative control | Verify both runs completed and the intended field or effect changed. |
| Crash, timeout, unexpected child exit, truncated output or missing digest | Incomplete comparison | Fail the required check and identify the side. Never count a crash as detection. |
| Reference cannot finish a recording | Stale or unsupported recording | Preserve it for investigation. Use a valid fixture for the claim. |
| No calls, same instruction count alone, missing fixture or omitted test | Coverage unproven | Prove routing through instrumentation or a controlled fixture. |
| Completed runs disagree | Divergence | Find the first differing read, effect or decision before changing code. |

A modeled guest fault can be a valid expected outcome. The harness must finish
and compare the fault and observable effects up to that point. A host crash
does not meet that condition.

For reconstruction, compare original and replacement from identical input
states. Preserve the ABI, callbacks, imports, RNG draws and applicable stack
and floating-point contracts. Keep the full stack image on watched-match-only
paths pending evidence. Exercise a mixed route and the normal production route.
A relaxed replay compares import order during execution. Check its import
digest, state outside the stacks and, when a transcript exists, file-write
digest and byte count. It cannot replace a strict check of individual inputs.

### Count tests at each stage

Track declared, registered, enabled, runnable, executed and passed separately.
Run `tools/dev.sh equivalence` for the current build or add `--json` for
per-name reasons. The inventory counts literal `*_equivalence` names once
across conditional branches. It lists additional registered names separately.
It recognizes simple one-line `EXISTS` guards joined with `AND`. Unexplained
absences remain unresolved. The headless preflight checks commands, visible
file arguments and fixture dependencies. Only execution can validate the data.

On 13 December the local build registered and enabled 155 of 177 literal
names. All five sharded groups had their aggregate and twelve shards. The 27
additional names came from two match-engine and 25 transfer-manager loop
iterations. The 22 absent names had the following unavailable inputs.

| Required input under `CM_BENCHMARK_DIR` unless stated | Absent names |
| --- | ---: |
| `world/season-day/initial.snapshot` alone | 13 |
| Season day and `match/2262` (MATCH_MAN and INJURY) | 2 |
| `match/2262` alone (MATCH_ENG) | 1 |
| `ui/save-info/initial.snapshot` | 4 |
| `ui/contract-offer/initial.snapshot` | 1 |
| Unset `CM_MATCH_ENGINE_SNAPSHOT` cache entry for the initialized live engine | 1 |

The font engine, FONT.CPP, Carbon graphics and assertion checks now use
`ui/start-screen/initial.snapshot` when the save-info snapshot is absent.
It has the three distinct font files, initialized scalers and empty slots.
On 15 December this build registered and enabled 166 of 184 literal names.
The headless preflight found 38 runnable. Recheck after rebuilding targets.

A match capture requires both `initial.snapshot` and its own `match.txt`.
If the original private inputs are restored, reconfigure with
`cmake .local/current/build` and check availability again. Keep a substitute
capture separate until its state and coverage are established.

Use `tools/dev.sh equivalence --run match_eng_equivalence match_man_equivalence`
when both results are required. An unavailable name blocks the entire selection.
The command checks fresh CTest results for each requested name, including setup
and every shard. A missing or skipped part cannot count as a complete run.
Execution counts cover only the current invocation. Ordinary `tools/dev.sh test`
also fails a selection matching zero tests.

Run only the checks relevant to the change, from the repository root.
The first group exercises synthetic cases and inspects registration.

```sh
python3 tools/test_ctest_inventory.py
python3 tools/test_game_inventory.py
python3 tools/test_whole_game_equivalence.py
python3 tools/test_replay_sweep.py
ctest --test-dir .local/current/build --show-only=json-v1
```

For runner changes, build the child checker and run its focused controls.
For an inventory comparison, supply the current export and generated metadata
through the project's usual local paths.

```sh
tools/dev.sh build cm-routine-child-checks
tools/dev.sh test --no-tests=error -R '^(routine_child_exits|whole_game_controls|replay_sweep)$'
python3 tools/game_inventory.py --out .local/inventory-review
```

For simulation changes, add the affected family checker and relevant existing
replay pairs. Run the whole-game comparison when the change crosses subsystems
and the reference week covers the behavior. Keep private inputs and generated
artifacts under `.local/`. Gameplay QA and new full-season runs remain Victor's.

## 5. Choose the next block

Correctness failures take priority. Respect an explicitly requested module and
the dependency order in [CLAUDE.md](../CLAUDE.md). For equally eligible work,
score each factor from 0 to 5 and multiply by its weight. Record unknowns as a
range and measure the uncertainty if it changes the choice.

| Factor | Weight | Evidence for a high score |
| --- | ---: | --- |
| Player-visible time | 30% | A measured share of Continue, holiday processing, match setup or another recurring wait |
| Removal of PPC dependencies | 25% | Removes the last generated edge or a common dependency for several callers |
| Native data ownership | 20% | Enables one typed record to replace repeated guest layout access |
| Reuse | 15% | Several identified callers can use the same decision or contract |
| Implementation cost | 10% | Small, well-bounded change with ready fixtures and a cheap rollback |

A low-cost block scores **high** on cost. For example, scores of 4, 5, 3, 4
and 2 give **3.85 / 5**. This is a planning aid. Keep elapsed time, dependency
counts, standalone rules and verified coverage as separate outcomes.

| Priority | First deliverable | Exit condition |
| --- | --- | --- |
| P0 — Trust the checks | Keep the repaired runner controls and DISCIPLINE comparisons green. Isolate the strict save/load gap. | Every required result has completed evidence. The unverified recording remains explicitly open until resolved. |
| P1 — Trust the inputs | Reconcile the 13 routes, classify missing tests, pilot the registry and check build freshness. | Wrong routes, missing required checks and stale generated pages each fail a focused test. |
| P2 — Extract one domain boundary | Isolate a rule such as ban duration, migrate a real caller and separate its build target. | Standalone rule tests, binding equivalence, preserved discovery and a measured cost establish the pattern for the next block. |

### Review checklist

- [ ] Name the decision, production caller, current owner and dependency removed.
- [ ] Identify the authoritative data, callbacks, serialization and failure behavior.
- [ ] Show the reference route, production route and a negative control that fails for the right reason.
- [ ] List any unobserved paths, missing inputs and deliberate gameplay differences.
- [ ] For a speed claim, include paired timings and the effect on the player's wait.
- [ ] State how to revert the change without migrating or discarding a career.
