# Competition rules by database edition

Requested by Victor on 2026-11-17 after the CM00/01 FA Trophy initialization failure.
Status: the rules registry exists (global rules, inherited and customized per
edition) and carries the competition rules the port decides today. England's 2000/01
pilot (Conference, FA Trophy, Conference Cup) runs through it. Career-level
overrides, their persistence and the remaining league exclusions are open.

## Authoring seasons from historical sources (2026-11-26)

An authored pack such as 2003/04 starts from dated football records. An original
CM executable is an optional reference for a recreation. Community update
patches are outside the input set for authored packs.

- Identify the pack by a stable ID and revision, with an explicit start date
  and data cutoff. Keep stable club, person and competition IDs across seasons
  and record dated changes such as transfers, appointments and renamings.
  Materialize the snapshot for a new game from these records. The snapshot
  includes the preceding season's standings and cup winners where qualification
  requires them. Results after the cutoff belong in verification fixtures.
- Source squads, staff, contracts, division memberships and eligibility from
  contemporary records. Cite each source and the date it supports. Keep
  unknowns explicit and label estimates separately (especially CM-style
  playing attributes and potential). Carry a prior value forward only with a
  stated basis. Use association regulations for formats and cross-check
  against published participant lists, fixture dates and tables.
- Give each competition a stable identity and effective-season rules. Authors
  describe entry sources, stages, advances, tiebreaks, leg counts, draw
  restrictions and calendar constraints using reusable native policies.
  Implement a missing mechanism once in C++ and expose it to every pack.
  When a competition changes format, one effective-season entry supplies both
  a new game's starting rules and the reform for older careers following
  historical changes. Save the pack ID and pinned rule revision with the career.
- Compile and validate authored inputs before listing a pack in New Game.
  Check missing IDs, memberships at the cutoff, qualification dependencies,
  entrant and bye counts, dates and balanced division movements. Use published
  historical outcomes to test the opening field and known rules. During a
  career subsequent qualifiers come from the simulated results. Exercise one
  season transition and save/reload as well as the first draw.

One acceptance case for 2003/04 is the Champions League: 32 clubs in eight
groups of four, followed by a 16-team, two-leg knockout round. The UEFA
announcement specifies the effective season and the preceding format.
[UEFA announcement, 11 July 2002](https://www.uefa.com/uefachampionsleague/news/025a-0eab034a2393-c36661944dab-1000--new-format-for-champions-league/)

The Croatian Cup is the first authored competition. Edit
[`rules/competitions/croatian-cup.json`](../rules/competitions/croatian-cup.json)
and rebuild. The three editions select named profiles. All use the same six
rounds; each profile can override individual round fields. First and second
division places cover every club in those divisions. Lower places select the
front of the ranked, partly shuffled domestic pool. New entrants join in the
order lower division, second division, first division; the bracket adds each
preceding round's winners. Calendar anchors use month-day and the nearest
named weekday; a leading `+` selects the next calendar year. The gap is the
number of days between legs. The compiler checks the draw, fixtures and leg
spacing across the Gregorian cycle before embedding the profiles in the app.
The runtime uses the existing seasonal resolver and serialized cup records.

Deferred work for authored databases: use catalog IDs and rule revisions
through pack validation, New Game and saves, retaining recognition of existing
saves. Prove the authoring flow with a small 2003/04 pack before populating a
whole season. Today the pack publisher and native catalog only accept
2000–2002, and the rules registry uses three compiled-in editions. The existing
TOML competition-value overrides do not yet define a full tournament.

### Localities and stadiums in authored seasons

Map each pack's federations, localities and grounds to stable IDs before
listing it in New Game. The [legacy attendance lookup](../native/compat/match_attendance/geography.hpp)
expects 213 nations and uses England's position to recognize the ordering.
In a synthetic table with England still at index 60, moving Bolivia to Chile's
slot gave Bolivia's Santa Cruz the Chilean coordinates. With 214 nations the
lookup skipped all supplemental coordinates. Test both cases and flag any
unresolved grounds used by playable clubs.

Date each club's use of a ground and check the ground's locality separately.
In 2001/02 the same city record covers two grounds in different cities,
[Kashima Soccer Stadium in Kashima](https://www.antlers.co.jp/en/pages/mercari-stadium)
and [Gofuku Park in Toyama](https://www.pref.toyama.jp/sportslink/facility/00048.html).
Changing that record's coordinates alone would still misplace a ground.

## The registry (2026-11-17)

`native/season_competition_rules.hpp` declares `CompetitionRules`: one struct
with every rule the port decides, each field holding its global value.
`global_rules` is that set. `native/competition_rules.cpp` defines the three
editions by inheritance:

| Edition | Database | Definition |
| --- | --- | --- |
| `cm0102` | 2001/2002 (Mac 3.9.62) | the global rules, unchanged |
| `si_3968` | 2002/2003 (SI 3.9.68) | inherits `cm0102`; no change yet |
| `cm0001_389` | 2000/2001 (CM00/01 3.89) | inherits the global rules; changes the Conference, FA Trophy qualification, adds the Conference Cup and lists the seven unavailable countries |

To add a rule: add a field with its global value to the struct; every
edition inherits it. To customize a season: assign the field in that
edition's `inherit(...)` block. Code asks `competition_rules(state)` and never
tests the edition or the year itself.

The career's edition comes from the database names it embeds (SHA-256 of the
English names file, also after loading a save), not from the calendar year.

Rules carried today: English promotion places and Premier League named
reserves, the Conference league's kickoff slots, playoff calendar and club
payment, FA Trophy qualification, the Conference Cup, Série B as a single
table, the Inter-American Cup's last edition, and unavailable countries.

The Inter-American Cup ends with the 1998 edition under either setting
(Victor, 2026-12-17). In the original calendar the October draw precedes
the two January legs. A season starts in the draw year. A fixture or host
announcement carries the edition year. Historical databases for 1996/97
and 1997/98 should retain the competition definition and its ID. The same
rule then admits those two draws and prevents the 1998/99 draw.

`CM_ENGLISH_RULES_ORIGINAL` and `CM_BRA_NAT_SECOND_RULES_ORIGINAL` restore the
shipped game's values for the equivalence checks, applied after the edition.

Still outside the registry, decided by the 00/01 release itself in
`database_season_compatibility.cpp`: the optional symbolic indexes that data
lacks and the Brazilian top-flight alias. They describe the data, not a rule.

Between the moment a load replaces the database and the moment the loaded
names are inspected, the edition reads as `cm0102`. No rule that differs by
edition is read in that window today; the Premier bench hooks on league and
fixture load are the ones to check when an edition first overrides them.

Not there yet: user overrides per career, their place in the save, and
declared mid-career transitions (see Persistence below). A season configured
under one rule keeps it in its serialized fields, as before.

## Goal and completion criteria

Selecting a database must select its competition definitions, participant
selection, calendars and season-transition rules as well as its football data.
Every country playable in the source edition should eventually be playable in
its corresponding pack, with that edition's actual divisions. Do not invent
competitions or move clubs between divisions just to satisfy CM01/02 constants.

A pack is complete when all of its source-supported countries and their required
domestic and international competitions can initialize, resolve qualification
and promotion/relegation, and save/reload with the same rules. Countries genuinely
absent from the source edition are outside that pack's scope.

## What the current code establishes

- `tools/season_databases.py` imports tables and names; `DatabaseSeasons` chooses
  the data source and starting year. These do not supply a competition engine
  for the older edition.
- `native/database_season_compatibility.cpp` currently excludes Argentina,
  Brazil, Finland, Ireland, Italy, Northern Ireland and Turkey in CM00/01 because
  CM01/02 constructor dependencies do not fit. It also maps a historical
  Brazilian competition identity used by continental qualification. An inactive
  country can still be a dependency of a global competition.
- England's CM01/02 FA Trophy selector requires ten additional clubs outside
  its excluded divisions. The imported CM00/01 data yields zero. The unchanged
  original reports `COMP_UTIL.CPP 241`; continuing then consumes invalid list
  entries. The England pilot replaces the temporary four-division mode.
- `native/english_competition_rules.hpp` already separates some rule values,
  but its current preset is global. Victor's seven-player Premier League bench
  and promotion changes are deliberate customizations that must remain explicit
  policies rather than silently becoming historical defaults or disappearing.
- Premier League, First Division, Third Division and Conference already have
  C++ implementations. Reuse those and their guest-record contracts. The Second
  Division and relevant cup construction still include generated code.
- Conversion and country-dispatch checks alone did not detect the FA Trophy
  mismatch. Validation must reach participant selection inside each competition.

## Proposed boundaries

| Component | Responsibility |
| --- | --- |
| `SeasonPack` | Immutable database release identity, data digest, starting season and default rules profile. |
| `CompetitionBindings` | Map stable competition/nation/club identities to this pack's actual guest records; record semantic aliases with evidence. |
| `CompetitionRules` | Typed parameters for a competition edition: participants, stages, calendar, tie rules, qualification, squad limits and finances where applicable. |
| `CompetitionPolicy` | C++ strategies for selection, draws, scheduling and transitions that differ algorithmically. |
| `CountryRules` | Domestic dependency graph and balanced movement between divisions; which competitions the source edition supports. |
| `CareerRules` | The profile revision and explicit user overrides selected for this career, plus any declared future rule transitions. |
| `GuestCompetitionAdapter` | Construct/read/write existing guest objects and call their existing services without exposing host pointers to the game or save format. |

Use one shared implementation for equivalent competitions across editions.
Start from built-in defaults, apply typed edition-specific overrides, and apply
the career's user overrides last. Keep distinct algorithms behind named
policies. A future editor can expose the validated fields and compatible
policies. Store a stable profile revision and the user overrides in the save,
so a later update to the defaults cannot change an existing career's rules.
The initial three editions use checked-in C++23 definitions. Authored seasons
require a validated data format for reusable competition policies as described above.

A rule profile is keyed by **source edition, logical competition and revision**,
not by the current calendar year or raw database ordinal. A career beginning
in 2000 must not accidentally switch to another database's rules in 2001.

### Optional historical rule changes

“Regras realistas” (working title) is a per-career switch for historical
changes. The database edition supplies the starting rules. With the switch
on, each competition also follows its own timeline of changes, keyed by the
first competition season in which each change applies. The pinned profile
revision includes this timeline. Explicit user overrides still apply last.
With the switch off, resolve the edition rules and explicit overrides alone.

Use the same resolver for domestic leagues, domestic cups and international
competitions. A timeline can be empty or contain several successive reforms.
Each entry identifies its competition, effective season and the rule fields
or policy it changes. Carry other fields forward. Adding a reform that uses
existing fields or policies should require only a timeline entry and its
tests. Record the source for the rule and its first applicable season.

For example, in a career started with the 2001/02 database, the UEFA Cup
uses knockout rounds throughout 2003/04. With the switch on, the 2004/05
edition includes a group stage and subsequent editions keep it until another
change applies. With the switch off, 2004/05 keeps the knockout format.
Select the format when configuring that competition's season, before its
first draw. Toggling mid-tournament affects its next edition. Loading a
save restores the current tournament, including draws and results.

The resolver exists (2026-11-17): `RuleChange` entries in the `timeline`
table of `competition_rules.cpp`, resolved by
`competition_rules(state, RuleCompetition, season)`. A season is the calendar
year it starts in, taken from the competition object being configured. An
edition's starting rules normally cover its first season. An opt-in
historical addition that the baseline engine omitted can explicitly include
that season. To add a change:

1. Wire the competition's season setup to the seasonal call, as
   `english_rules::new_season` does for English promotion and relegation,
   and list it in `wired`; the build refuses an
   entry for a competition nothing reads seasonally.
2. Add the entry with its source and cover the seasons before, at and after
   the change in `check_rule_timelines` (`database_seasons_checks.cpp`).
3. Raise `rules_revision` and keep the previous revision resolvable
   (`career_rules.hpp`).

A reform that reaches simulation results needs Victor's approval first, like
any other change of rules.

#### Croatian Super Cup

SI 3.9.68 (2002/03) contains the `Croatian Super Cup` definition (id 197).
The Mac database resolver (`0x10160080`, TOC slot `-0x6adc`) finds it by name.
The Croatian constructor (`0x10350bb0`) creates A1, A2A, A2B and the domestic
cup. A focused run with the 2002/03 database confirmed those four objects,
no Super Cup fixture, and an A1 opening date of 27 July 2002. The 2002/03
database gives NK Zagreb and Dinamo Zagreb the 2001/02 league and cup titles
respectively. Its Super Cup results stop at rows labeled 1998.

- The integration reuses the resolved Super Cup definition and the cup and fixture-manager
  storage. On New Game, schedule after A1 supplies its opening date. On a
  career's annual transition, capture both completed-season winners before
  the country loop resets the competitions (`0x101312ac`–`0x101313b0`), and
  publish the tie after rebuilding the calendar. Imported history labels the
  prior season by its start year. The native history appender (`0x10463990`)
  uses the game's current date year. Use the exact prior-season history for a
  fresh start and completed competition state on rollover to avoid mixing
  those conventions or falling back to a stale winner.
- The first official fixture is one match at the league winner's ground,
  seven days before the first league round (20 July 2002 for SI 3.9.68).
  Golden goal applies to the 2002/03 and 2003/04 editions. From 2004/05,
  the match uses regular extra time, then penalties if needed. A club holding both titles leaves no
  fixture or winner for that edition. Missing qualifiers leave the edition
  unscheduled. [HNL history](https://hnl.hr/news/11213/superkup-najavio-sjajnu-novu-nogometnu-sezonu/) ·
  [Dinamo match record](https://gnkdinamo.hr/en/timeline/664) ·
  [IFAB 2004 minutes](https://downloads.theifab.com/downloads/annual-general-meeting-2004-minutes?l=en).
- Choose **Historical rules** on the New Game league-selection screen. The
  toggle adopts revision 2, which can apply the Super Cup from the starting
  season of SI 3.9.68. Revision 1 saves retain their previous timeline. The
  archived cup member and the fixture manager restore an already scheduled
  edition independently of the switch. Loading without that member does
  not create a fixture for the current season.

## Rule contents and validation

1. **Participants:** counts, eligible divisions, regional groups, prior-season
   positions, reserves, invitations and byes. Distinguish missing identities
   from insufficient candidates and from a genuinely absent competition.
2. **Format:** round-robin legs, groups, knockout rounds, seeded draws, replay
   rules, extra time, penalties, venues and standings tiebreakers.
3. **Calendar:** season-relative dates, weekday constraints, winter breaks and
   cup windows. Use the existing Gregorian date layer, including year 2000.
4. **Transitions:** promotion/relegation, playoffs, eligibility restrictions and
   continental qualification. Validate both sides of every division exchange.
5. **Other rules:** named reserves/substitutions, registration/discipline and
   financial settings where the original competition actually specifies them.

Run preflight before constructing the career: resolve dependencies, enumerate
entrant pools and check counts, uniqueness and the compatibility of connected
competitions. Diagnostic output should identify the competition, expected and
available participants, and missing dependency. Never continue with an
undersized list or silently substitute unrelated clubs. An unresolved case is
a tracked implementation gap, not a reason to permanently drop its country.

The authoritative starting point is the corresponding original edition's code
and data, inspected privately under `.local/`. Historical federation sources
can clarify intent but do not automatically establish the original game's
behavior. Do not assume today's rules or infer a format from competition names.
If correcting an original simulation behavior is desired, treat it as a
separate, explicit customization.

## Persistence and compatibility

- Retain current-season rule values in the original serialized competition
  fields wherever those fields already represent them. The engine continues to
  consume the same records through the guest adapter.
- Persist a profile ID, revision and user overrides with the career. The first
  persistence milestone must audit the existing archive/container and prove a
  supported metadata location. Do not append bytes speculatively or rely on a
  filename sidecar as the sole source of truth.
- If the original container cannot safely retain native metadata, introduce an
  explicitly versioned native container while preserving legacy save reading.
  Old-application readability must be demonstrated before being promised.
- Existing careers retain their current-season serialized rules. For migration,
  use embedded database provenance and the saved rule values; an ambiguous
  source must not be guessed from the year. Do not reinterpret existing careers
  merely because the installed pack or registry was updated.
- Bind references again after loading, without persisting host pointers. A
  copied save must carry enough information to load the same policy elsewhere.
- At the next season boundary, use the career's pinned profile and declared
  transitions. Applying a later rule revision to an existing career is a
  distinct migration, not an automatic side effect of updating the app.

### Container audit (2026-11-17)

A career file is an archive: one type byte (3 plain, 4 run-length packed), a
count, a 1000-entry directory (offset, size, 256-byte name) and the members.
The 2001 reference save has 120. Besides the fixed `.dat` members, the
original writer bundles **every `*.tmp` file in the game's temporary folder**
(`Runtime/Files`), which is how the per-competition files travel. The original
loader deletes every `*.tmp` there, then extracts the save's.

Checked on an isolated copy of the game driven by `tools/game_driver.py`, with
a copy of the reference save:

- A 35-byte `native_rules.tmp` placed in the temporary folder before a quick
  save became member 121 of the written file, bytes intact.
- After a restart with the file removed, loading that save restored it,
  identical.
- A stale `.tmp` left in the folder was gone after loading a save that does
  not contain it. Temporary files otherwise survive quitting the game.

So a native member needs no change to the container and no new bytes in any
existing member; the game's own save and load code carries it. Not checked: a
save through the Save dialog (the quick save shares its writer, 0x1034ba30),
what a new game does with the folder, and the original Mac or Windows
applications reading such a file (the Mac one runs the same loader code).

### Career rules member (2026-11-17)

Victor approved the member; every career save written by the port carries it.
`native/career_rules.hpp` holds the format and the list of rules a career may
override.

- **Name and lifecycle:** `native_rules.tmp`, in the folder the game resolves
  for `CM3_TEMP`. Written at the career writer's entry (0x1034ba30, mode
  0x16) from the running career's state, so the original code bundles it.
  Read at 0x10346ee8, right after the loader's second pass extracts the
  save's temporary members (0x10346ee4); the running career's rules are
  dropped earlier, where its world is released (0x10346dd4). A new career
  (0x10345bb0) or a database indexed outside a load forgets the rules and
  removes the file.
- **Content:** short text, one statement per line:
  `CM-NATIVE-RULES 1`, `edition cm0001_389`, `revision 1`,
  `historical_rules on|off`, then one `set <field> <value>` per override (for
  example `set england.promotion.conference_promoted 1`).
- **Meaning:** `edition` pins the career's edition from the extraction on,
  replacing the names-hash guess (which still decides for saves without the
  member, and during the part of a load that precedes the extraction).
  `revision` names the checked-in rules of that edition. `historical_rules`
  is the “Regras realistas” switch; missing means off. Nothing reads it until
  the timeline resolver exists. The `set` lines apply after the edition and
  any enabled historical changes; the test presets still apply last.
- **Overridable now:** `england.promotion.conference_promoted` and
  `england.promotion.third_relegated` (1 or 3, and equal),
  `england.premier_named_reserves` (0 or 7), `brazil.serie_b_single_table`
  (0 or 1): the values existing checks already run. Other fields wait for
  their engine paths to be checked with other values.
- **Unknown input:** an unknown format version, edition or revision keeps the
  whole text and writes it back unchanged, applying nothing. An unknown
  field or value is kept and ignored the same way. Each case leaves a status
  line and a log line. A member that cannot be read never blocks a load; an
  empty one counts as absent. A build that raises an edition's revision must
  keep the previous revision's rules and resolve members that name it.
- **Old saves and old builds:** a save without the member behaves as before
  and gains the member on its next save. An older build of the port carries
  the member through untouched, as it does any `.tmp`.
- **No editor yet:** nothing in the game sets the switch or an override. A
  Game Settings row for the switch existed for one commit (f3da8ebd) and was
  removed at Victor's request (2026-11-18) until the competition editor
  exists; `NativePlatform::career_present` and
  `edit_career_historical_rules` remain for that editor, which is to be
  reachable both at New Game and during a career.

Checked with `cm-database-seasons-checks` (format, round trip, ignored and
unknown input, load and save hooks, new career) and on an isolated copy of
the game with a copy of the reference save: the quick save's archive carries
the member, and a member patched inside the save is what the next load reads
and the next save writes. Not checked: the Save dialog path (same writer), a
writer mode other than 0x16 bundling the file, and the original Mac or
Windows applications reading such a save.

## Delivery sequence

| Milestone | Concrete work | Acceptance |
| --- | --- | --- |
| 1. England 2000/01 audit | Compare the original CM00/01 Conference/FA Trophy selection and format with the imported club classifications and CM01/02 call chain. Record exact dependencies and algorithm differences. | An evidenced participant/format specification; no guessed replacement entrants. |
| 2. Minimal registry and pilot | Add stable bindings and an England 2000/01 profile; adapt the differing selection/format in C++ and route only this profile. Keep ordinary 2001/02 and 2002/03 paths and explicit custom rules. | Restore Conference and FA Trophy; construct every required English competition with valid entrants. Remove the temporary English exclusion. |
| 3. Career identity and transitions | Audit/save profile metadata, rebind after load, and test a bounded promotion/relegation/next-season transition with controlled states. | Same rules, participants and fixture representation after reload; balanced division sizes. |
| 4. Recover excluded countries | Inventory actual source support and dependencies for Italy, Ireland, Northern Ireland, Finland, Turkey, Argentina and Brazil; deliver coherent domestic competition groups, ordered by audited dependencies. Include continental consumers. | Re-enable each country only after its competition constructors and transitions are supported. No blanket dependence on a missing CM01/02 award or division. |
| 5. Consolidate packs | Move applicable 2001/02 and 2002/03 definitions and existing English customizations behind the same resolver. Replace scattered compatibility exceptions once equivalent profiles cover them. | Every source-supported country available in its pack; season switching cannot leak bindings, rules or customizations. |

The England pilot needs only the smallest common abstraction justified by its
differences. Do not postpone it for a complete generic engine, and do not claim
all-country support from the pilot. Conversely, restoring a cup's constructor
alone does not finish its save or season-transition behavior.

## Focused verification

- A negative fixture reproduces the original FA Trophy failure with the real
  imported data; the profile must eliminate the invalid input, not suppress
  the error check.
- Check actual participant lists and resulting competition objects, not just
  country callbacks or dispatcher visit counts. Direct C++ calls can bypass
  dispatcher probes.
- For unchanged rules, compare original and C++ guest-visible state and RNG
  order on existing captures and controlled fixtures. For edition-specific
  rules, use that edition's original behavior where executable evidence is
  available, and name any limits of a static audit.
- Check calendar boundaries, progression, balanced division exchange,
  qualifying dependencies and exact existing serialized fields. Include unknown
  profile revisions and failed/partial reads in persistence tests.
- Exercise the shared resolver with successive changes in one competition
  and an independent change in another (for example, format and promotion
  places). Check seasons before, at and after each boundary with the switch
  on and off. Include a competition with an empty timeline. Reload on both
  sides of a transition and preserve the current edition's fixtures when
  toggling after a draw.
- Test 2000 -> 2001 -> 2002 switching and loading a career with another pack
  selected. Preserve Victor's explicit custom-rule policy.
- Live gameplay, visual checks and full-season QA remain Victor's; they are not
  automatic delivery gates or an excuse to skip the focused constructor tests.

The England pilot identifies the 3.89 rules from the embedded database digest.
The Trophy takes up to 50 English A Lower Division candidates in database order,
sorts by descending reputation with the Windows CRT tie order, and swaps within
the first tenth of the pool. It then takes the first ten and appends the 22
Conference clubs. Its semifinal leg rule is the same in both releases, so the original calendar is used unchanged. The Conference calendar
shares the nominal round dates with CM01/02 and uses only default kickoff times.
The 3.89 league has no playoff calendar or CM01/02 club payment. The existing
three-place promotion customization still applies.

The 3.89 profile also enables the Conference Cup with 22 Conference entrants
ordered by prior division and position. The first two rounds admit 12 and 10
clubs respectively. The last two rounds have two legs. The second-leg rules
word is undefined in the Windows constructor and takes a deterministic zero
in the port. The Trophy and Conference Cup share the PowerPC knockout object
and its save routines, with separate competition identities. Careers whose
archive predates the Conference Cup continue without it.

The career's edition, rules revision, historical-rules switch and explicit
overrides are persisted (Career rules member) and the shared timeline
resolver exists, with no entry yet. Next: the advanced competition editor
(TASKS.md), starting from an inventory of what one rewritten league sets at
season setup.

## Competition editor: what a league sets at season setup (2026-11-18)

First inventory for the advanced competition editor (TASKS.md), read from the
rewritten English and Brazilian state league setups (`eng_prm_lifecycle.cpp` and
`eng_first`, `eng_third`, `eng_conf`, all now the league engine's English profiles; `bra_reg_*`). “Value” means the setup
stores a number in the competition record and shared engine code reads it
later; “structure” means code or tables shaped around the number.

Values written into the competition record (meanings marked * are inferred
from how the values differ between leagues, not traced to their readers):

| Field | Premier | Seen elsewhere | Meaning |
| --- | --- | --- | --- |
| +0xc0 | 0 | First 2, Third 3, Conference 1 | automatic promotion places |
| +0xc1 | 0 | First and Third 4 | promotion playoff clubs |
| +0xc3 | 3 | Third 1, Paraná 4 | relegation places |
| +0xc4, +0xc5 | 3, 1 | same everywhere read | points for a win and a draw * |
| +0xc7..+0xc9 | 1, 2, 3 | Brazilian states 3, 1, 0 | tie-break order * |
| +0x46, +0x47 | unset (7 with the named-reserves rule) | Brazilian states 7, 3 | bench size and substitutions * |
| +0x3c | 2 | | meetings per pair * |
| +0x4a, +0x4c, +0x42, +0xc6, +0xe2/+0xe4 | 9, 2, 1, 2, 10000 | | not identified |
| prize calls 0x1049f540, 0x1049f6d0 | 250000; 12000000 from 2000, else 5000000 | | money amounts, purpose not traced |

Structure:

- **Number of clubs** (+0x3e = 20): the setup also sizes the standings by it
  and takes the clubs whose division is the Premier League in the database,
  failing unless it finds exactly that many. Changing it means choosing which
  clubs come or go, and a calendar with the matching number of rounds.
- **Calendar**: 38 rounds as a checked-in table of dates, weekdays and TV
  kick-off options (`eng_prm_calendar_rules.inc`), with eight December
  variants picked by the weekday of Christmas.
- **Promotion playoffs, cups and group stages**: separate routines per
  competition.

Not in the league setup at all, so not located yet: suspension thresholds and
lengths, extra time and penalties, squad registration.

Next: trace the readers of the starred and unidentified fields in the shared
league code, so each becomes a named field of `CompetitionRules`; then the
first editable set is the value table above for every rewritten league.

## Competition editor, stage 1: the editable values (2026-11-19)

From the field map of the three base classes (COMP, LEAGUE, CUP in C++) and the readers found in the export. Only
fields whose meaning a reader confirms are listed; six fields stay unknown and twelve likely, and are not editable.

| Value | Where | Takes effect |
| --- | --- | --- |
| Automatic promotion places, playoff clubs, relegation places | league +0xc0, +0xc1, +0xc3 | at once on screens; decides at the season's end |
| Points for a win and for a draw | league +0xc4, +0xc5 | results after the edit; earlier points are not recomputed |
| Tie-break order (up to four criteria) | league +0xc7..+0xca | at once: the table is re-sorted from stored statistics; head-to-head needs its blocks, allocated at placement |
| Bench size and substitutions | league and cup +0x46, +0x47 | fixtures made after the edit (copied into each fixture's +0x4e): next season for a league, next round for a cup. The match engine caps each at 9 |
| Prize pool and how it is shared | league and cup +0x28, +0xe1 | at the season's end; a cup's pool is paid out tie by tie |
| Ruling body (discipline tables) | +0x4a | at once, but it is not saved: the constructor restores it on every load, so the override belongs in `governing_body` |
| Cup round: legs, extra-time and replay kind, prize per round | round row +0x22, +0x23, +0x24, +0x6c, +0x70, +0x74 | rounds whose fixtures are not made yet |

Not plain values, so stage 2: the number of clubs (+0x3e: the setup collects exactly that many clubs of the division
and sizes the table and calendar by it), meetings per pair (+0x3c must match the calendar's round count +0xa6), the
calendar tables, the stage structure. Suspensions are code in the per-body rulebooks; the only value is the ruling
body. Extra time and penalties of a league are a flag word (+0xa8) every setup leaves at 0. Squad registration limits
were not found as competition fields.

Apply point. Every value above except +0x4a is saved with the competition, and `configure` never runs on load, so an
override written into the record once persists. For leagues the common point is the entry of `set_up` (0x104a00a0,
native, 202 call sites: every derived league at construction and rollover and the league stages of cups), which runs
after `configure` and `collect_clubs` and before anything consumes the values; the return of `configure` would be too
early for +0x28 and +0xe1. For cups it is the entry of vt+0x9c (0x10479100, native, shared by 60 vtables). CUP_STAGE
(0x104bd8c0) and six vtables without +0x9c are not covered. Setup is not idempotent (`collect_clubs` pays every club),
so an edit during a season writes the record directly and never re-runs a setup.

## Competition overrides: from a custom database to the game (2026-11-19)

No user interface yet. `native/competition_overrides.hpp` holds the entries (competition key, parameter of the
registry, value, optional first season), their validation, the custom database file (`competition_values.hpp`
differences mode, UTF-8: header `format`, `base`, `name`, then only the changed keys; `[kind.key.from.SEASON]`
tables for a later first season) and the apply points: the entry of LEAGUE.CPP `set_up` and of CUP.CPP's tree
(vt+0x9c) write the values in force at the object's season into the record; `governing_body` reads the ruling body
from the entries (+0x4a is not saved); the Premier League's named-reserves rule yields to a bench entry after a
load. With no entry none of these touches guest memory or registers. A league stage is keyed by its record id and
its +0x44, which the stage constructor sets before set_up. A cup's stages are not editable in this version: their
keys are refused, and the cup hook skips CUP_STAGE objects by their vtable (TOC -0x613c), since that constructor
calls the tree directly (0x104bc6cc) and its +0x44 is a competition type. At set_up, a league's promotion and
relegation entries are skipped (log line) when one of the three counts, or their sum, would exceed its club count;
balance against the neighbouring divisions is not checked.

The career's entries travel in `native_rules.tmp` as `value league|cup <key> <parameter> <int> [from <season>]` and
`value round <cup key> <round> <parameter> <int> [from <season>]`, under the same format and revision. Older builds
keep the lines but do not apply them (setups rewrite the values, the ruling body is the constructor's, the
Premier bench rule rewrites that league and its fixtures on load). The writer never writes a member above the
reader's 1 MiB: it keeps the previous one and logs it. `NativePlatform::select_custom_database` (or
`CM_CUSTOM_DATABASE=<path>` at start-up) chooses the file; the New Game entry (0x10345bb0, inside the world build
0x10343630, after the setup screens indexed the database) copies its entries if that database's names are a
recognised release (the Mac 3.9.62 `eng.lng` is now recognised as `cm0102_3962`) of the file's base edition and the
member stays within its limit; otherwise a log line and no entries. A loaded career uses what its save carries.
`apply_now` writes a running career's record directly (never a setup, which pays the clubs); a cup's prize pool and
its round rows wait for the next setup. Checked by `cm-competition-overrides-checks` and, with the real packs, by
`check_custom_database` in `cm-database-seasons-checks`.

## Competition editor: defaults and the screen (2026-11-20)

A competition's original values are written by code (its `configure`), so no file holds them. `at_setup` offers each
league and cup it reaches, before any entry is written, to `CompetitionDefaults` (`native/competition_defaults.hpp`),
which appends it once per key to `<writable>/Competition Defaults/<edition>.toml` in the full-dump format. It records
only in a career started in this session on a recognised release, with no `set` rule, no test preset and no entry for
that competition; it reads the guest and writes a host file, nothing else, and does nothing without a platform. Each
record is a dump of its own: a reader skips one that does not parse (a torn append, a registry that has grown) and
the game records it again.

The editor is a screen of the game's own interface (`native/competition_editor_screen.cpp`, decided by Victor on
2026-11-20; the AppKit window it replaced lasted one day). The start screen gains one button; while the editor is
open the same screen is rebuilt with the editor's controls in place of the nine choices. As the season selector, the
controls are made by the game's own routines after the original builder (`competition_editor_after_build`), a click
is taken before the original handler and answered with a rebuild (`competition_editor_event`), and nothing is drawn
by the host except the darkened picture under the panel (`competition_editor_backdrop`, frame buffer pixels only).
The nine choices are moved off the canvas and lose their pick flag, so neither a click nor the Game menu's commands
reach them. Its logic is `CompetitionEditorDocument`, checked without a screen.

It edits with steppers and choosers (no text entry): the base season, the database, a nation filter, the
competitions in pages (a competition's stages sit behind it), and the registry's values of the selected one. Every
change is saved at once to `Custom Databases/custom-N.toml`; the first change to the original rules starts a
database. "Use for new careers" writes the file's path to `Custom Databases/selected.txt`, which the platform reads
at start-up, and calls `select_custom_database` directly (the screen runs on the game worker). Entries that start in
a later season, or belong to a competition that is not listed, are kept as read.

The values it shows are complete without a New Game: `tools/install_native.py` installs
`.local/competition-bases/<edition>.toml` as `<support>/Competition Bases/`, one full dump per base season, made
by `tools/competition_bases.py`: New Games in an isolated copy with every nation and extra division selected, seven
nations at a time, joined (the recorder above writes each; private game-derived data, never in Git). The batches
keep a New Game with all 26 nations on the 2002/03 database away from the original's "no more people" message
(`database::refuse_more_people`, inside `generate_extra_staff`), which stops it before any competition is set up.
As of 2026-11-20 only the 2001/02 base exists: 2002/03 also stalled in a batch (TASKS.md), so that season and
2000/01 show what a New Game recorded. The editor reads the installed file first and adds what a New Game
recorded. Names are in the language the dump was made in (Portuguese), whatever the game's language.

The editor's texts follow the language chosen in the game (`native/competition_editor_text.*`: the eleven language
IDs of the live language byte, English for an unknown one), converted to the game's Windows-1252.
