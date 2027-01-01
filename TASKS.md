# Tasks

The live work list. Claude keeps it current during a run; read this instead of
the scrollback. Remove ticked items once their commit is pushed.

## Decisions for Victor

(none)

## Gameplay bug roadmap (2026-12-29)

Keep reconstruction moving. These are separate changes for a future decision.
The A numbers refer to the 20 December audit, the B numbers to the
[original logic catalogue](docs/original-logic-quirks.md). Check the current
code before using a historical observation as a reproduction.

1. [ ] **A02, late injury checks** — Compare both team visits and injury marks
   with a fixed draw stream. The original visited one team twice in all 512 trials.
2. [ ] **A03, away chance creation** — Vary the home tendency independently.
   Check which competition adjustments replace the away side's own value.
3. [ ] **A20 / B10, regeneration** — Check the staff list's capacity against
   its own count. Protect the first record beyond 250 in a controlled fixture.
4. [ ] **Transfer request refusal** — Reproduce the signed-byte wrap at loyalty
   14 and 15 in `contract_screens_transfer_command.cpp`. Compare the contract
   indicator and negotiation value before deciding the intended adjustment.
5. [ ] **A11 / B5, squad disputes** — Check both the fortnight test and the
   contract selected for the disagreement, including players outside slot 10.

### Other open findings

The 29 December review listed 41 groups including the five priorities
above. Later investigations added the findings below. The seven fixes
approved on 1 January are now in the [original logic catalogue](docs/original-logic-quirks.md#b30-visiting-managers)
as B30–B36. Keep symptoms and reproduction status together for open cases.

#### Matches, squads and contracts

- [ ] **Portugal can count the departing player once per occupied slot.**
  In the [outgoing exchange check](native/compat/national_transfer_rules/exchanges.hpp)
  each valid squad ID triggers the nationality and exemption tests on
  the same offered player. The other club's division sets the cap.
  [Both captured worlds](Tests/national_transfer_rules/world.cpp) have
  Portuguese clubs with suitable contracts. With a cap of four, two
  restricted players coming back for one, and the departing player
  alongside two locals, the offer passes. Adding one local returns
  reason 21. Returning only one player makes it pass again. Both
  original and C++ give those results on the controlled rosters.
  Check the other stages of a real bid before deciding on a correction.

- [ ] **The first squad slot can change a zero-quota registration.** The
  [common rule](native/compat/transfer_rule_base/registration.hpp) tests
  equality after each slot. In both [captured worlds](Tests/transfer_rule_base/world.cpp),
  a controlled lower-division Turkish club has one counted teammate and
  the same incoming player. Slot two returns refusal 20. Slot one takes
  the count straight past zero and the registration check succeeds.
  The offer test uses a different comparison. Confirm the effect of the
  other transfer checks before deciding whether to change the rule.

- [ ] **Third prize can shield a manager in the board review.** The
  [common adjustment](native/compat/award_base/reputation.hpp) gives every
  placed manager with a club 1000 extra points and lifts low values to
  6500, even when both weights are zero. In a controlled
  [English award](Tests/award_base/league.hpp), all three move from
  1800 to 6500. The fourth stays at 1800. The [review](native/manager_manager_review.cpp)
  checks tenure at 4275 and returns before that check at 4276. Other
  departure paths still apply. On 30 May 2002 an appointment on
  14 November 2001 wins with the top score. Moving just that appointment
  to 15 November misses the strict 28-week cutoff and gives the previously
  fourth-ranked club the last place and bonus. Decide the board effect
  separately from the reputation weights and the eligibility rule.
- [ ] **Recognition depends on the first nationality.** In the English
  weekly team test, 4000 local and 500 global move a player's home
  reputation from 7450 to 7850. Changing only his nationality to a foreign
  one yields 7562. Current and world reputation reach 7850 and 3025 in
  both cases. A manager's foreign home floor also differs. Second place
  in the English annual vote gives 4124 instead of 5625 from a 1000
  baseline. The two halves truncate separately. Check the use of second
  nationality and the intended effect on career mobility before changing
  any award. The tests measure reputation, not job offers.
- [ ] **Team awards lose club zero from individual history.** The
  [registration loop](native/compat/team_award/publication.hpp) passes a
  club pointer only for positive keys. In the controlled
  [weekly team](Tests/team_award/world.cpp), Jens Keller represents
  1. FC Köln (key zero) in the article and team record. His individual
  record gets -1. Kieron Dyer at Newcastle (key 1580) retains the club in
  all three places. Check the nonnegative case separately, keeping negative
  keys absent. Reservists can appear in news without individual honours.
- [ ] **Team award follow-ups.** A repeated nomination keeps the first
  club and shirt even if a higher rating replaces the first one. Check
  whether callers can supply different clubs for a single player. The
  weekly sorter visits the highest ratings first. A full pending team
  also attempts an append after failed list allocation. The latter
  requires an induced failure in the component test.
- [ ] **Only the South American award also tests the player's club
  continent.** The [regional filter](native/compat/year_ratings/selection.hpp)
  requires a South American club in addition to the nation check. On
  [the recorded standings](Tests/tournament_awards/podiums.hpp), running
  June 16 in both international formats gives third place to Rogério Ceni.
  Move only Amoroso's club pointer from Dortmund to São Paulo and he takes
  third. Moving Cyril Chapuis from Rennes to São Paulo leaves him first
  in both European rankings, overall and forward. Review eligibility by
  prize before treating this distinction as an error.
- [ ] **Annual winners can depend on a recycled podium.** Both
  [selectors](native/compat/year_ratings/selection.hpp) look for duplicates
  in every requested slot before filling the first one. The
  [French calendar test](Tests/year_ratings/french_calendar.hpp) sets up
  nine players on a disposable copy and runs the four actual elections on
  20 December. The allocator returns the same 12 bytes each time. The second
  and third pointers survive the third election. The fourth reorders the
  table in place by card points per appearance. For equal 30-game records,
  10, 7 and 6 points get the places instead of 10, 9 and 8. If a 20-game
  leader sorts ahead but misses the 25-game cut, the stale pointers now
  exclude the best two eligible players. Eight points win instead of ten.
  Clearing just those two slots before the fourth vote restores all three
  places in the news, annual history and staff records. The player statistics
  are controlled. Frequency over a full career is unknown. Proposed separate
  fix: compare only slots filled by this vote, keeping the previous-team
  exclusion list, sorting, minimum games and RNG intact.
- [ ] **The legacy Irish second division repeats the first division's
  manager podium.** With the old prize set selected by a missing key
  at TOC -0x70f0, the last May 1 call in 0x106b3b60 passes the top
  league again for title 262. The [two-table test](Tests/domestic_awards/ireland.hpp)
  keeps the Irish prizes and borrows distinct English standings. The
  first three managers repeat in order, including Manchester United's
  manager in first place twice. The current 0x106b0ab0 instead records
  Manchester City's manager first for title 262 and two different
  podiums. Limit any correction to the legacy selector.
- [ ] **Check the Croatian weekly lookup in the 3.89 rules.** The port's
  national second division registers six awards instead of nine. Its
  May 30 selectors correctly stop at index 5. The original weekly
  callback still compares indices 0, 3 and 6 on a miss. A [forced annual
  candidate](Tests/domestic_awards/croatia.hpp) reaches that extra read
  in the generated and direct routes. Valid weekly awards at 0 and 3
  already match earlier. No spontaneous out-of-range read or crash was
  observed. Establish whether a real caller can supply a miss before
  changing the edition-specific lookup.
- [ ] **Converted Norwegian prizes can point to the wrong award.** In
  [save formats](Tests/domestic_awards/archive.hpp) with absolute version
  0x3e007 or 0x3e008 and Norway loaded, four discarded annual awards still
  advance the ordinal. The group reads the following ratings correctly.
  The top-flight player prize is at index 7 but sends index 9 to NEWS.
  A [controlled monthly award](Tests/domestic_awards/norway.hpp) records
  title 237 in the staff history. Both versions of the story link to
  title 238, the other division's manager award. Changing just the index
  to 7 in a copy of the message restores both links. The second pair
  stores 13 and 14 in a group of 11. Do not assume a crash from that
  alone. Fresh construction and 0x3e006, 0x3e009 and the current writer's
  0x3e046 do not show the gap. Tested with synthetic compressed members,
  not a complete historical career. Review ordinal allocation and old
  inbox references separately before changing the conversion.
- [ ] Monthly rating follow-ups (additional to the 41 groups above). The
  [selection check](Tests/month_ratings/world.cpp) uses the actual sort.
  Two players on two games each average 9 and 5. Both compare equal and
  repeated selections reverse their order. With three games each, 9 wins
  both times. The monthly match scan does credit substitutes who played.
  The [award check](Tests/month_award/world.cpp) confirmed the lower
  average reaches both the inbox and staff history. A forced second
  selection after a reload replaces the winner, sends another story and
  keeps both staff records. Verify whether a normal month can trigger a
  second selection for the same award. English manager awards use a
  different lookup.
- [ ] Monthly calendar. In controlled inputs a date outside the active
  count still receives an award. A request for 2005 with a first slot
  dated 2001 advances it to 2002. Check the reachability of stale slots
  and skipped years in the national schedules.
- [ ] Monthly age limit. With a limit of 21 a lone 20-year-old is rejected.
  One higher-ranked 27-year-old suffices for the younger player to become
  eligible because the same older row is counted across three passes.
  The English junior call and German division two use 20. Scotland and
  Australia use 21. The German title is the regular monthly award.
- [ ] Monthly division. The first appearance fixes the division on the row.
  When the current club is now in division 12 and the row says 11, neither
  division can select that player. The unrestricted search still can.

- [ ] Annual award histories (additional to the 41 groups above). The
  [match scan](native/compat/year_ratings/ratings.hpp) checks only slots
  1–11 for credit. Two reserves entered at minutes 65 and 73, with ratings
  7 and 6. Both passed the first award predicate when called separately.
  The first remained on six appearances and the second still had no row.
  Check downstream award selection before deciding how to credit substitutes.
- [ ] Annual award weight. With a live indexed competition but a missing
  assignment at match +0x14, 0x1044e6c0 inherits the row offset in r28.
  A controlled grade 10 in category 4 scored 0 or 38 with offsets 0 or 76.
  Neither replay sample established this combination in an actual fixture.

- [ ] Match day follow-up (additional to the 41 groups above). Both branches at
  0x101cda78 and 0x101cda80 look up the away club. In the isolated fileResult
  case with values 2 and 5, both calls to 0x101d0de0 receive 5. A qualifying
  winner uses this as a draw bound. Verify what the league lookup represents
  and the impact in a career before deciding whether to use each club once.

- [ ] A05. High-potential youth advice always picks first-team minutes in the affected case.
- [ ] A10 / B8. An unemployed manager sees a free agent's hidden attributes when both club fields are empty.
- [ ] A12. Removing two consecutive expired disputes skips the second.
- [ ] A13. The AI interest list can order two tied players after each other.
- [ ] A14. A reserve check compares a signed byte with 3,250. Identify the intended field.
- [ ] A15. Finland occurs twice in the missing-wage rules. Only the first band applies.
- [ ] A16. A preparation check sets the flag it tests and always deducts five points on that path.
- [ ] A21 / B9. Virtual staff allocation increases the request when space runs out.
- [ ] A22 / B10. Regeneration accepts a person ID equal to the record count.
- [ ] A23 / B9. Cleaning up an invalid staff index clears a neighbouring link.
- [ ] A24. After an allocation failure, the language reader can use the club count.
- [ ] A25. Contract offers can inherit stale flag bits. Check each copy site.
- [ ] A26. Two financial calculations can reverse the sign when narrowing to 32 bits.
- [ ] B11. A missing record can leave manager assessment dependent on a caller value.
- [ ] B21. Stadium selection omits the final entry, including a one-stadium list.
- [ ] B26. Match contact with only the second player present reads the missing first player.

#### Scouting, screens and news

- [ ] **Menu commands can outlive the selection they need.**
  With control index -1 the [shortcut handler](native/compat/menubar/shortcut.hpp)
  still accepts a pending command. Its payload is zero. Both versions
  fault on a competition read at 0 for 0x7d0 or a club read at 44 for
  0x7d5 with the [controlled replies](Tests/menubar/shortcut.hpp).
  [Switching managers](Tests/menubar/navigation.hpp) through 0x3fd also
  faults at 36 if the missing screen is reported as flagged, or at
  245 if the current session is absent. Determine which command sources
  can actually leave these combinations in play before changing them.

- [ ] **A protected standalone search includes the manager password.**
  The [setter](native/compat/player_search/assignment.hpp) copies the
  same field used by [manager setup](native/compat/setup_start/identity.hpp).
  The [writer](native/compat/player_search/files.hpp) exports it intact.
  On both [recorded worlds](Tests/player_search/world.cpp) a synthetic
  password survived byte for byte, and changing one byte changed the
  category check from a match to a mismatch. This was a controlled
  in-memory export. Confirm which export commands use it before
  deciding how to protect shared searches and read older files.

- [ ] **A single midfielder's description can depend on an unused slot.**
  With only one eligible midfielder marked 0x1400, the
  [opponent report](native/compat/player_search/opponent_players.hpp)
  tests bit 0 of the second midfielder's flags at 0x10300e94.
  [Changing only that bit](Tests/player_search/opponent_text.hpp)
  changes the phrase offset from 0x79a9 to 0x7962 in both versions.
  Both still link only player 15. Check the intended trait and how often
  the slot differs across reports before changing the text choice.

- [ ] **An opponent report can pass a stale club address to the transfer check.**
  The [shortlist](native/compat/player_search/opposition.hpp) reads the
  last team visited on this update, even with no pending visits. In the
  [controlled case](Tests/player_search/daily.hpp) one already observed
  player qualifies. Both versions pass the value left in the stack slot
  to the [transfer check](native/transfer_manager_permissions.cpp).
  A nonzero unmapped value faults on the club's nation at offset 44.
  Check when this can happen during play and which club is intended.

- [ ] **The opponent report can use a row it did not fill.** If the second
  eligibility check drops the only player, the original and the
  [rewrite](native/compat/player_search/opposition.hpp) both signal an
  error but still sort one row. The [test](Tests/player_search/daily.hpp)
  sees the allocator's old first word copied to the news item. It changes
  the eligibility response between passes. Check whether the real
  dependencies can change that response before deciding on a fix.

- [ ] **A stale scout identity can fault in the individual report.**
  After a negative ID or failed identity check, the [report](native/compat/player_search/individual.hpp)
  reads the club through a null pointer at 0x102f5958 (address 0x24).
  [Both implementations](Tests/player_search/recommendations.hpp) fault
  before the no-club diagnostic. The three match paths validate the
  scout earlier and both other callers require a successful nation
  coverage check. No normal-play trigger has been established. Verify
  whether an intervening call can invalidate the assignment before
  deciding on a guard.

- [ ] **A missing search history can shift the career stream.** The
  [career writer](native/compat/player_search/save_game.hpp) requires
  both a club and a history pointer. The reader expects 22,604 bytes
  whenever the club is set. In the [controlled sequence](Tests/player_search/save_game.hpp)
  the standalone loader's history allocation returns null for club 0.
  The import and career write both succeed. The next read consumes
  22,604 bytes from the following data and reports success in both
  implementations. This establishes the mismatched conditions, not the
  frequency or reachability of allocation failure during play. Establish
  that separately before deciding how to handle an incomplete assignment.

- [ ] **Standalone search files accept a truncated club history.**
  The [writer](native/compat/player_search/files.hpp) ignores a failed
  quiet write, marks the file and reports success. On import the
  [reader](native/compat/player_search/load_file.hpp) still installs the
  partial history and reports success, though the history reader skipped
  registration. A [round trip in memory](Tests/player_search/reader.hpp)
  accepts 11,302 of 22,604 bytes in both original and C++. The first word
  changes to the saved one while the last keeps its prior value. This
  concerns standalone search files. Check short I/O separately before
  changing the original success or cleanup behavior.

- [ ] **One staff attribute can decide two other scouting strengths.**
  [The report](native/compat/player_search/traits.hpp) tests the player's
  byte at +68 and the staff byte at +103 against the high threshold. For
  both positive flags (16 and 32) it passes staff +100 to the judgment
  routine. The negative flags use their respective inputs. In a
  [controlled comparison](Tests/player_search/traits.hpp) both tested
  attributes stay at 19. Changing only staff +100 from 1 to 19 switches
  both highlights on, with identical results in the original and C++.
  The assessment runs the original judgment with controlled database
  values. Confirm the displayed descriptions and intended inputs before
  deciding whether to change the arguments.

- [ ] **Going back to the 129th team can hang the award screen.** The
  [previous button](native/compat/award_screens/team.hpp) is disabled on
  the 128th team with 128 records. With one more record it is enabled,
  and the [handler](native/compat/award_screens/actions.hpp) correctly
  requests index 128. The loop at 0x1000161c compares that full index
  with a signed byte. After 127 the counter reads as -128. Even after the
  cursor empties, the loop keeps asking for a previous record. The
  [two week fixtures](Tests/award_screens/world.cpp) append 128 and then
  one more team through the game's file writer. Both implementations
  walked all 129 and attempted another 172 empty reads before the test
  stopped them. These are controlled histories. Neither recording showed
  a career reaching that length on its own. Consider a full-width
  comparison and a stop at the end of the list, separately from the port.
- [ ] **An award command without a selection can read address 8.**
  In the [controlled case](Tests/award_screens/navigation.hpp), control
  index -1 and pending command 1 make 0x100020b0 use a null award at
  0x10002154. Both routes fault on its subject. A real button supplies
  the missing item. No user input sequence known to produce this state.

- [ ] **The scout alert looks for the player in the interested club's team.**
  The [candidate scan](native/shortlist_manager_candidates_value.cpp) at
  0x10360cfc passes the buying club after the age, reputation and seller
  checks. The [notice](native/compat/press_news/scout.hpp) checks its
  selection before sending 4029 to the player's current club. In the
  [week copy](Tests/press_news/world.cpp) Dyer was in Newcastle's team.
  All 20 reads were from Arsenal, none from Newcastle. No alert arrived.
  Putting him in Arsenal's last slot produced one alert with working links.
  Adding him again to Newcastle had no effect. Both paths used one draw.
  The same controlled contrast held with Deportivo and Bayern. No natural
  trigger in the two weeks checked. Decide which match and club to check,
  including loans, before changing the rule.

- [ ] **Training criticism assumes a current contract.** The negative
  [report](native/compat/press_news/training_report.hpp) can read address
  0x50 at 0x100ebe64 when the contract lookup returns zero. Reproduced
  with a controlled missing dependency only. Check if the contract guard
  in the daily loop can actually admit this case.

- [ ] **News distribution rules to review.** In the [world checks](Tests/press_news/world.cpp)
  the transfer denial 4030 reaches a manager at Corinthians at world
  reputation 8001. At 8000 only selected recipients get it. The shortlist
  was empty but the nationality and club filters still included Newcastle.
  Praise uses current reputation above 7250 for the national press.
  A club above 6250 makes an extra wording draw for a first-team chance.
  Check whether these different audiences and thresholds should stay.

- [ ] Annual news (additional to the 41 groups above). Changing the
  winner's first-name key from 12719 to 2440 in a [captured copy](Tests/year_award/world.cpp)
  selects a shorter article in all three variants. Third place is absent
  from the text but remains in the inbox fields, link list, annual history
  and individual staff history. A key divisible by ten is one of several
  ways to select this form. Decide if all stories should include the podium.

- [ ] A04. Sorting scouting reports tests the left date twice and can read an absent right date.
- [ ] A06. A match-screen marker cannot clear through a signed byte compared with −911.
- [ ] A07. Automatic League tab selection requires two different values for one index.
- [ ] A08. A goal celebration line requires an impossible value above 7,250.
- [ ] A09. An interruption message tests bits already removed from the choice.
- [ ] A17 / B12. A news candidate must beat their own reputation plus 750.
- [ ] A18 / B12. Two news history queries stop on the first item. One mixes up type and club ID.
- [ ] A19 / B12. A clubless person can inherit the previous news candidate's manager.
- [ ] B27. A missing tab ID can inherit the caller's selected action.
- [ ] B28. Tab and grid builders still copy after a failed allocation.

#### Files and recovery

- [ ] **A failed save can suppress the save prompt on exit.**
  The menu updates the last save date on failure in both the
  [timed](native/compat/menubar/commands.hpp) and manual paths.
  In the [two-step comparison](Tests/menubar/answers.hpp) an existing
  save is dated day 59 of 2002, today is day 60 and the dirty flag is
  clear. Confirming exit offers to save. After the writer returns zero
  on Save As, the date becomes 60 and both versions call exit directly.
  Setting the dirty flag restores the prompt. Check how often the flag
  stays clear in play and distinguish failure backoff from the date
  of a completed write before changing recovery.

- [ ] Annual award recovery. When a forced second offset read fails, the
  first offset survives. Construction can then allocate a fresh shortlist
  with the first offset present and the last absent. Check actual callers
  and the error flag before deciding how to recover incomplete records.

- [ ] Monthly award recovery. The constructor ignores a failed load.
  A forced count of 13 in the 145-byte archive makes the next rollover
  overwrite the count and write past the 180-byte object. A normal
  constructor caps the count at 12. A forced news variant of 255 causes
  division by zero on the headline path. Ordinary draws produce 0–2.
- [ ] Monthly ratings. A failed resize publishes capacity 303 after three
  rows and loses the array pointer. Read errors retain partial data and
  return failure, which the monthly constructor ignores. Trace callers
  before changing recovery or the archive format.
- [ ] Annual rating history. Forced reallocation failure after three rows
  publishes capacity 403, loses the old pointer and leaves the count at
  three while stopping the game. Check recovery before changing storage.
- [ ] B22. Detect short writes of the host calendar.
- [ ] B23. Check paths longer than 255 bytes.
- [ ] B24. Release the history stream on failed writes.
- [ ] B25. A partial next offset can redirect the reader to another valid record.
- [ ] File copy can loop on allocation failure or a read without progress.
- [ ] Knowledge file errors can leak an open stream or leave stale table references.
- [ ] Version 1 database conversion can leak resources and produce negative reputation.
- [ ] Legacy save browsing can close the same file twice or show cleared playing time.
- [ ] Partial media loads can leave an open stream and an incomplete object.
- [ ] Mac quick-save cleanup does not establish which career supersedes each temporary copy.

### Game settings

- [ ] A custom autosave period can display the wrong caption. The setter
  accepts every period from 7 to 365 days. The menu only names 7, 14,
  30, 90, 180 and 360. When no row matches, the label at 0x1033ef08
  uses the last font name or currency symbol. With the [original
  services](native/preferences_ui_production_checks.cpp) the 360-day
  caption was "Every Year" and the 365-day caption was "$". With two
  [simulated devices](native/preferences_screen_checks.cpp) the latter
  was the second device's name. Both periods were supplied through the
  setter. The ordinary menu does not offer 365. No evidence of a change
  to the actual saving schedule.
- [ ] Both opening paths publish the edit slot and mode even when the
  336-byte allocation returns null. Accept and Cancel also close and
  destroy the edit after a failed apply. The [controlled preference
  checks](native/preferences_actions_checks.cpp) force these failures.
  Check actual allocation and write failure handling before deciding
  how to report errors or retain the user's edits.

### Career and quick start archives

- [x] During a quiet quick save the C++ database writer still sent 24
  progress calls to the screen. The generated path sent zero. The port now
  observes the same flag in both serializers. The [paired archive test](native/adaptive_setup_writer_checks.hpp)
  checks 24 database updates plus 37 outer updates for a normal save,
  silence during a quick save and refusal of a nested write.
- [x] The original proceeds after a failed final rename. The Mac
  transaction already checks that result. Moving the temporary output
  just before replacement returned failure, kept the prior file intact
  and restored the previous date and both saved-state flags.
- [ ] **A successful load can leave the next save unable to finish.**
  The loader checks media after constructing manager knowledge
  (0x1034b2f4). The writer checks media again at 0x1034d8e4. In a
  [paired ref-week round trip](native/adaptive_setup_loader_checks.hpp),
  refusing just the 64-byte knowledge allocation left media present
  and the knowledge table null. Both loaders reported success and
  restored the manager. With attribute masking on, the next save read
  address zero at step 31 of 37. With masking off, saving finished.
  The fault was reproduced with both versions of the table writer.
  Refusing media itself failed the load at step 40. A separate
  controlled case with only knowledge present skipped that table on
  save. The [new career pair](native/setup_creation_checks.hpp) also
  completed with a null table after refusal at 0x10346590 in step 40.
  The builder reads the media pointer at 0x103465a8 after allocating
  knowledge. Allocation failures were injected. Their ordinary frequency
  is unknown. Decide how to abort incomplete creation or loading and
  protect the next save before changing any of these guards.
- [ ] The staff converter tests for versions below 0x3e042 before
  testing for versions below 0x3e038 and 0x3e034. With a stable version
  it cannot select either 16-byte layout. The [loader checks](Tests/setup_start/load_world.hpp)
  exercise both using a changed dependency result. Establish which
  historical releases actually emitted these layouts before altering
  the thresholds. There is no demonstrated corruption of a real save.
- [ ] The fines step requires two units of free memory and leaves the
  incomplete archive in place after a disk or memory failure. Other
  steps check one unit and request removal. The [controlled tests](Tests/setup_start/save_world.hpp)
  cover both failures at each step. Check recovery for direct saves
  separately from the protected Mac replacement path.
- [ ] The database serializes 460 bytes of incoming stack in `index.dat`.
  Repeated quick saves on independent copies differed in 12 bytes of
  that area in one run. A chosen byte pattern survived compression and
  extraction intact. Keep this contract until the effects of changing
  the reserved data on old readers are known.

### Club defaults and attendance after the 31 December review

- [ ] The 2001 database gave Kettering Town a minimum of 8,000 and
  a maximum of 1,000. The [club bounds test](Tests/match/attendance.cpp)
  shows the intermediate crowd dropping from 8,000 to 1,000 when
  demand rises from 1,000 to 1,001. Coritiba had an average of 55,000
  above its 50,000 maximum. Both triplets already existed. Check the
  source data and downstream attendance before deciding on a fix.
- [ ] At 0x1034e550 the initialiser fills only missing values. Meda
  in Italy had a minimum of 1,500 and got an average of 500. In the
  [pack comparison](native/database_seasons_checks.cpp), 108 ordinary
  clubs in 2001 ended with averages outside the limits, 89 after at
  least one default. This was before filtering for playable divisions.
  Recheck the final career versions and identify the affected leagues.
- [ ] A draw from 1 to 4,000 for missing reputation is narrowed to
  a signed byte. Each of the three packs had eight missing ratings
  in the second national-team table and none among ordinary clubs.
  Some draws became negative. Check team eligibility and in-season
  effects before changing the rating or consuming different draws.

### Regional selection and division sizes after the 31 December review

- [ ] At 0x103559a0, mixed groups such as `ASIA, EUROPE` match the
  European group only. [Paired automatic configuration files](native/adaptive_setup_auto_checks.hpp)
  selected 14 European leagues and none from Asia. `FOOTBALL` matched
  `ALL` and enabled all 26 available countries. `OTHER,ENG` selected
  England but failed to set a primary country, blocking startup.
- [ ] In automatic setup at 0x10341f50, a second instruction for the
  same country reverses its mode only if the old flag is exactly 1 or
  2. Both orders for Brazil confirmed that the last instruction wins
  with the minimum database and the first with the normal database.
  Check the intended handling of duplicate entries and lower divisions.
- [ ] With only a quick-start batch file, a failed save can still lead
  to a normal exit request. Simulated zero free space in the real
  writer set the disk flag and requested removal of the new target.
  The automatic reader still requested teardown and reported success.
  The batch succeeded and the menu requested exit code 0 without its
  failure alert. Creation, teardown, removal and exit were intercepted
  on temporary volumes. Check recovery before changing the contract.
- [ ] At 0x10356180, active Greece and Australia use fixed targets of
  14 regardless of year. A later season needs an explicit decision on
  these targets. In a temporary ref-week copy with both flags forced,
  division one in Greece gained four clubs including one from division
  two. Division two finished with 11. The Australian league grew to 14.
  Overflow kept the first 14 in database order. [Paired evidence](native/adaptive_setup_regions_checks.hpp).
  This fixture was already running a season. Check the pre-season
  database and later calendar rules before inferring a playable defect.

### Archive selection and FIFA rules after the 31 December review

- [ ] A file containing only the eight-byte signature passes the saved
  game filter at 0x10355820 if version and kind match. The picker uses
  bit zero of this result. Check how far such an entry gets in the load
  flow. The [paired fixture](native/adaptive_setup_archive_checks.hpp)
  tested the callbacks directly, outside a full career load.
- [ ] A truncated compressed FIFA rules member can reuse its first byte
  at EOF. With the switch and duration saved as 2 and 9, dropping the
  last byte gave 2 and 2 with no failed read at 0x10355f70. A switch
  of 1 still forced five years. The values were injected. Check realistic
  damage and recovery separately before changing archive error handling.

### Hall of Fame file errors after the 31 December review

- [ ] When export or import reports failure at 0x103408d0, the handler
  releases the selected path before its alert and again if it returns.
  A failed import also asks to save the current table after clearing
  the running flag. The [controlled test](Tests/setup_start/fame.hpp)
  counted both calls with simulated file, alert and release services.
  The successful [file comparison](native/adaptive_hall_of_fame_checks.hpp)
  used a real temporary directory. Verify the effect of the error on
  the guest allocator and the auxiliary file before changing recovery.

### Language findings after the 29 December review

These additional cases are preserved in the phrase formatter. Reproduce
them in actual messages before deciding on a change.

- [ ] French articles. With a vowel at the start of a name and suffix code
  zero, two team-name prefixes choose an elision and then overwrite it.
  Two other prefixes copy a second article for code 2. Check names, article
  choice and spacing in both cases.
- [ ] Repeated markers. In a single pass the first match shadows 13 later
  comparisons. Six later rows have different choices (one Italian and five
  German). The remaining seven use the same choices. Check the grammatical
  codes and the affected messages before merging or changing rules.
- [ ] Nordic possessives. A longer exception than the supplied name can
  make the suffix comparison start before the source. Confirm whether a
  real name can trigger the read and whether the preceding bytes affect it.
- [ ] Empty lookup key. Removing spaces and braces can leave a zero-length
  key. The trim loop reads the preceding stack byte before testing the
  index. The controlled case with a preceding space returned normally.
  Check whether any shipped key reaches this path.
- [ ] Fallback affixes. Both opening delimiters require a closing brace in
  the second pass. A missing brace can take the scan beyond the terminator.
  When a substitution expands the text, the next trailing affix can also
  rewind into the previous result. The controlled expansion reproduced
  partial overwriting. Check actual language files and messages.

### Network findings after the 29 December review

Reproduced against the original in controlled sessions. The current Mac
bridge reports Open Transport unavailable, so these are dormant in local play.

- [ ] A departure from an unknown address increments the server count.
  Starting with two servers, the client reported three without adding a
  name or address. A known departure correctly reduced the count to one.
- [ ] A broadcast with no recipients returns the caller's previous r29.
  With identical empty slots and no writes to the transport, two callers
  received zero and a value ending in 0x01. The display tests the low byte.

- [ ] When creating a network session leaves the session pointer null,
  the game list uses the caller's signed low half of r20 as its row
  count. With an empty name buffer, inputs 0 and 3 gave zero and three
  selectable blank rows respectively on both routes in the
  [controlled test](Tests/setup_start/network.hpp). Verify that a real
  session failure can reach this builder before changing the fallback.

### Network setup before Open Transport

- [ ] If allocation of the connection table fails and the error dialog
  returns, the constructor clears the running flag and still tries to
  zero the slots. With three slots the first write faulted at address zero
  in both the original and C++ [controlled test](Tests/tcpip/component.cpp).
  Zero slots returned normally. Check whether the real allocation failure
  can return through the dialog before changing cleanup or startup.

### Adaptive start screen regression (fixed in the port)

- [x] Native controls and grids clipped wide layouts to the original 799 and
  599 limits. At 1440×600 the editor button ran from column 990 back to 799.
  Restored the existing adaptive bounds, popup placement and sidebar rendering.
  The original 800×600 layout keeps its dimensions. This regression came from
  the port and is separate from the original-game findings.

### Text clipping in the original layout

- [ ] Identify which labels matter in play. The 800×600 reference checks
  counted 8 clipped labels in News and 214 across the message scenarios.
  These counts include repeated controls and synthetic cases. The adaptive
  layout introduced no additional cuts in comparable cells. Another 70 News
  observations had no reference cell. See `adaptive_gui_news_state` and
  `adaptive_gui_message_screens_state`.

### Full manager list after the 31 December review

- [ ] The last 16 staff slots can all be occupied. In that case the
  free-slot search returns null. Feeding this result to the identity
  opener with no current manager makes both versions read the name
  pointer at 0x28 in the [controlled case](Tests/setup_start/managers.hpp).
  The menu checks for space at 0x102a1494 and 0x102a3f28. Establish
  whether a real caller can still reach the opener at capacity before
  considering a change.

### Manager control after the 31 December review

- [ ] An unprotected local manager already marked away can be assigned
  directly by 0x10354eb0 without clearing the absence. In the
  [paired case](native/adaptive_manager_assignment_checks.hpp), the
  manager query still returned away and the list offered Continue and
  a club link but no resume link. The test supplied the flag and opened
  the list explicitly. Check whether a normal load can keep the flag
  through to play and whether it affects decisions for the club.

- [ ] The original manager dialog includes an additional comparison
  after a mismatch with the manager's own password. A synthetic test
  with placeholder data confirms that either match resumes control.
  Keep any actual value private. Decide separately whether to require
  the manager's own password and how to handle legacy saves.

### Nationality selection after the 31 December review

- [ ] When asked to centre a nationality absent from the filtered list,
  the builder uses the incoming r14 as a row (0x1033aff8). In the
  [paired check](native/adaptive_setup_checks.hpp), forcing a new centre
  request after switching back to the major list produced -8 or 37.
  Both clamped to row 0 at 800×600 because all 16 rows fit. Switching
  filters alone does not request centring. Check for a visible case before
  deciding on a change.
- [ ] A future database with more than 250 nations linked to continents
  trips the original list capacity alert. The tested world has 205 of 213.
  Check the count when adding historical data or new packs.

### League selection after the 30 December review

- [ ] Moving the primary country to background uses an exact comparison
  with 2 at 0x10337174. Removing it by name or by the playable button
  tests the playable bit instead. In the [two-country case](Tests/setup_start/leagues.hpp),
  the only remaining playable country has optional divisions enabled (6).
  Both implementations return one playable country and a null primary.
  [Disposable pack tests](native/database_seasons_checks.cpp) reproduce a
  one-day difference. Start with Germany as primary and Spain playable
  with lower divisions in 2001/02. Move Germany to background. Spain alone
  now gives September 2 and a preseason start of August 5. Choosing Spain
  explicitly gives September 1 and August 4. This was the only difference
  in 71 country/pack pairs.
  The [team screen test](native/adaptive_setup_checks.hpp) applies that
  same league action to a temporary copy of the 26-country world and opens
  team selection directly. Both routes show zero clubs, no country filter,
  an inactive Next and a working Back. Restoring only the Spain primary
  pointer gives 42 clubs. Check if the intervening screens preserve the
  null primary in a career. Decide separately whether to use the playable
  bit for background replacement as well.
- [ ] With several playable countries and no primary, the season picker
  builds its highlight mask from the incoming value of r22 (0x10337560
  and 0x103375a0). [Controlled cases](Tests/setup_start/season.hpp) exercise
  both a stray highlight bit and a zero mask. The displayed order differs
  from the descriptor order used for the fallback date. Check whether a
  real user can see a misleading selection before changing the default.
- [ ] With no selected control (index -1), fallback commands 12, 13, 14 and
  56 read a null nation's flags at 0x120 in both implementations. These
  are injected cases. Check whether a keyboard or menu path can send such
  commands without a row before treating this as a player-facing crash.

### New Game error handling after the 30 December review

- [ ] The default nation selector clears the running flag and returns
  failure on a missing nation table or invalid language byte. After a
  successful database load the opener calls league initialization even
  when selection failed. The [controlled cases](Tests/setup_start/component.cpp)
  verify each side of that boundary. Determine if valid installations
  can reach it and what the player sees before changing the flow.

### Command-line loading after the 29 December review

- [ ] The original `-load` path tests whether the extension contains
  `.sav` or `.qst`, with case-sensitive matching. The [controlled cases](Tests/setup_start/component.cpp)
  reached the loader for `Test.savx` and `Test.qst2` and skipped it for
  `Test.SAV`. The option is marked consumed even if the extension is rejected.
  Check how the launcher supplies this option before changing matching.
  This finding concerns the command line only.

### Competition setup findings after the 29 December review

- [ ] Five list allocation errors name another region or country. Oceania
  reports Asia, Brazil reports Norway, Greece reports Germany, and both
  Turkey and Wales report Spain. The [allocation cases](Tests/setup/component.cpp)
  check the original formatter arguments when the list allocation returns
  zero. This affects the diagnostic text. It does not select a different league.
- [ ] Investigate failure of an individual competition allocation. When the
  storage service returns null, the constructor is skipped, the slot stays
  empty and setup can still report success. In the controlled Brazil case
  all 17 slots were null and the original returned success. The index skips
  empty slots.
  Check whether the real failure handler returns in play and how the first
  consumer handles the gap before deciding on recovery.

### Investigations and design questions

The following 16 investigations need a reachability check, a player-visible
example or a decision about the intended rule before promotion to the list above.

- Referee selection excludes the last candidate from the initial draw.
- German promotion can run with fewer than four candidates.
- German regional allocation may use a negative quota or a stale reserve destination.
- Test an empty Champions League draw and failure to allocate draw storage.
- Check Italian A/B tie-break ownership and the C1 report's fixed 36 slots.
- Test monthly award load failure and the no-candidate path.
- Check toggled absence bits and the staff identity read after removal.
- A human manager without a list may end the scan of all remaining lists.
- Check attribute adjustment when fewer than 12 slots can accept changes.
- Check retained allocations in absence, legacy officiating and dispute loaders.
- H1. Simulated penalties store a third draw after comparing two others.
- H2. Man of the match can depend on iteration order across rating bands.
- H3 / B4. Review pace at 35–37 and the strength and position tests at 33–34.
- H4 / B6. Competition revenue uses different factors and conflicting bounds.
- One database loader changes zero club reputation to one.
- Recheck stale reads that change simulation state or the order of random draws.

Three board rules remain separate design questions. Review truncation of
away points per game, the shared counter for different requests including
refusals, and the confidence cost of applying elsewhere while employed.

Keep B1/B2 (line-up identities), B7 (early exit), B13 (inevitable hang)
and the date and injury padding hypotheses closed unless new evidence appears.
The [catalogue](docs/original-logic-quirks.md) records the original checks and
approved rules. Preserve the 14 groups of fixes already in play, including
date intervals, call-ups, injury news, safe overwrite and debugger reset.

## Equivalence reliability (2026-12-11)

- [x] Finish the five outstanding GAME shards. All twelve cover the 29 GAME checker entries. Five focused daily cases on god84 also passed.
- [x] Restore all 37 DISCIPLINE comparisons on multi-week with inactive ruling bodies. Require all listed cases to finish.
- [x] Reject incomplete negative controls and unexpected checker child exits.
- [x] Trace the DISCIPLINE save-load failure and verify against the existing captures.
- [x] Compare file writes in relaxed replays and restore GAME's two date words on ref-week.
- [ ] The historical save-load recording predates the r25 fix. Both implementations stop at FSMakeFSSpec
  in strict mode. Keep this check intact for a future recording.

## FIX_MAN.CPP (done 2026-12-08: 35/35 in production; what stays open)

- [ ] No capture reaches 0x1048aea0, 0x1048d460, 0x1048d650, 0x1048a020, the allocation-failure assertions or code 0x15
  of the clash checks: synthetic calls only. date_has_stadium_fixture keeps its kinds natively (the original fills 11 bytes
  at sp+0x38): no reader is known.

## COMP_STATS.CPP (done 2026-12-08: 68/68 in production; what stays open)

- Risk, noted: the reset's kept-records entry (0x2c0 bytes to the store 0x10748ce0) carries 158 padding bytes of
  stack leftovers from earlier code, in the original as in the rewrite; a native-first routine that ran earlier at
  that depth can change them (the struct-padding class).
- [ ] Captures started mid-session (automation `capture start`) are not yet shown to replay since host additions
  stand still while recording (2026-12-07; launch captures are). Open from the review: Parallel Matches still plays
  in parallel during such a recording unless the order is forced (CM_MATCH_DAY_ORDER=original); an Options screen
  open when recording starts keeps rows whose availability changed; the adaptive canvas stays as it was (by design:
  restoring it would change the heap). Test with one session capture before relying on them.

## Native data, after the inventory (Victor, 2026-12-04: "sim, prossiga")

Plan agreed after the data-type inventory (`.local/rewrites/data_types/inventory.md`): 1 whole-week replays as a safety
net, 2 a stack audit for the match engine, 3 MATCH_STATS + rest of MATCH_OFFICIAL + WEATHER (~1-1.5M tokens: ask
first), 4 the match object as native data (measured in pairs).
- [x] 1. Whole-game equivalence (2026-12-04): `cm-world-replay --relax` (imports compare only their order; import
  digest and end-state difference printed) replays ref-week's whole week: 52,881 imports, 7 day changes, background
  matches, the save. `tools/whole_game_equivalence.py check` (test `whole_game_equivalence`, ~25 s): every
  CM_*_ORIGINAL switch on (103) gives the all-C++ import inputs and memory outside the stacks, bit for bit.
  `scan`: only CM_NEWS_SCREENS_ORIGINAL changes the result alone, and only on screen: of 52,881 imports one SetRect
  gets other coordinates (the adaptive layout), and the end state differs in widget tables (one widget more: the Read
  All button; IDs shifted by one), the "Todas"/"Próxima" label, rectangles, a 960,000-byte 800x600 pixel buffer and
  a 64 KB pixmap; allocations and every other heap block are equal. It is the check's negative control.
  Neither the league engine nor the cup engine is reached by any capture, even relaxed (census of 5 captures):
  an English or Italian career week captured by Victor would put both engines under this check.
- [x] 2. Match-engine stack audit (2026-12-04): `stack_contract.py build` now audits relaxed (139 sites, 5
  captures) and `effects` measures each site alone (ref-week: 88 none, 24 memory only, 4 RNG, 23 not reached).
  Scrambling every byte MATCH_ENG/MAN/PL leave changes no RNG draw and no import, only 135 bytes of record padding
  and unset fields; no RNG-changing reader reads the engine's bytes (`docs/cpp-rewrites.md`, "The match engine's
  leftover-stack contract"). Not covered: the match the human watches (no capture).
- [x] Stack rule (Victor, 2026-12-04: approved): code background matches run follows the per-reader contract; full
  image only for code only the watched match runs (CLAUDE.md updated).
- [x] 3. MATCH_STATS + rest of MATCH_OFFICIAL + WEATHER (Victor, 2026-12-04: all three, ~1-1.5M tokens; pilot first and
  warn if the projection passes 1.5M). Phase 1 done (~251k tokens): `.local/rewrites/match_readers/design.md`, 35
  routines / 13,655 instructions in 7 blocks, estimate 1.15-1.45M (central ~1.3M; with phase 1 ~1.55M).
  - [x] Block 1 (pilot, 2026-12-04): referee core 0x1021b010/b020/b2a0/b820/b860 in production + checker infra
    (`--snapshot-at`, the adapter in `--check-routines`, `cm-match-readers-checks`, states under
    `.local/benchmarks/world/match-states/`). ~302k tokens against 160-200k estimated.
  - [x] Block 2 (2026-12-04): offside 0x10222290 in production. ~318k tokens.
  - [x] Block 3 (2026-12-04): foul judgement 0x1021c260 in production (`match_official_foul.cpp`, a `Row` table per case body;
    `foul.snapshot` at 0x1021c260#300; `CM_MATCH_READERS_COVERAGE` builds the checker instrumented).
  - [x] Block 4 (2026-12-04): match record 0x1029e9e0/eec0/f320/f920 and the comparator 0x102a0f80 in production
    (`match_stats*.cpp`, `tools/match_stats_audit.py`, `stats_after.snapshot` and `stats_build.snapshot`).
  - [x] Block 5 (2026-12-04): the store's lifecycle, queries and the index in the save (7 routines): MATCH_STATS.CPP complete,
    12/12 (`match_stats_index.cpp`, `match_stats_persist.cpp`; no capture reaches them, controlled cases only).
  - [x] Block 6 (2026-12-04): match-day weather 0x10433080/3410/39b0/3da0/4ad0 in production
    (`weather*.cpp`, `tools/weather_audit.py`, `weather_postpone.snapshot` at 0x10433da0#1 and `weather_drift.snapshot` at 0x10433080#1,
    the latter cut with `CM_WEATHER_ORIGINAL=1` because game_unit calls the routine in place). `--check-routines-corrupted` on 0x10433da0 alone
    is not caught: its first call only writes dead stack, where the spoil lands; the family checker's `--corrupt` catches it.
  - [x] Block 7 (2026-12-04): weather set-up, texts and news, the other eleven routines of WEATHER.CPP (16/16): `weather_setup.cpp`,
    `weather_texts.cpp`, `weather_news.cpp`, `match_readers_checks_weather_setup.cpp` (3,005 cases; no capture reaches any of the eleven,
    census 0 on ref-week and derby-squad). All routed; WEATHER.CPP complete. The checker's
    `weather.cfg` is read from `.local/benchmarks/world/weather.cfg` (a copy of the installed game's Data/weather.cfg, via CM_WEATHER_CFG).
  - [ ] Typed calls from the C++ callers of MATCH_OFFICIAL/MATCH_STATS/WEATHER (they still go through the dispatcher; their checkers
    answer these targets by address, so each caller's checker changes with it).
    The three discipline routines' callers are `match_eng_contact_forward.cpp` (`c.call` at 0x101f5170, 0x101f51d0, 0x101f5220; its checker
    `match_eng_contact_checks.cpp` answers 0x10221e00 and 0x1021bec0 by address) and the debugger's `match_debugger_cards.cpp` (`invoke`).
  - [x] Block 8 (2026-12-04): the three match_discipline builder owners (0x1021bec0, 0x10221e00, 0x10223100) as native C++
    (`match_official_discipline.cpp`, `match_readers_checks_discipline.cpp`; `disc_bec0`, `disc_1e00`, `disc_3100` snapshots at each entry's
    first ref-week dispatch). MATCH_OFFICIAL.CPP complete, 10/10 routed; the generator skips match_discipline's hooks at them
    (`MATCH_OFFICIAL_TAKEOVERS`). Only 71 calls in ref-week (25, 44, 2): the checker's cases carry the coverage.
  - multi-week relaxed faults at 0x8 after ~1.4 s (the same point the 2026-12-03 inventory saw; not a regression).
- [ ] 4. The match object as native data (Victor, 2026-12-05: "ok, vamos lá" for phase 1). Phase 1: design in
  `.local/rewrites/match_native/design.md` (struct Match layout, boundary with guest memory, checkers, a paired-timed
  pilot, total estimate); ask before building past the pilot.
  - [x] Design and pilot (2026-12-05): 0x101df110 native-first, tendencies -36.5%, match ticks -10.0% (6 pairs). Next tier
    estimated in the design (top 10 routines: 73% of the object's accesses, 19.5 K instr., 0.7-1.0 M tokens).
  - [ ] Top-10 tier, approved 2026-12-05 ("proceed"), in blocks of 2-3 routines timed in pairs, by host inclusive time.
    - [x] Block 1 (2026-12-05): the role lookups (0x10289560/0x102895a0/0x102895e0, 0x101e3d50/0x101e3de0/0x101e3e70)
      and the engine draw 0x101d3c90. Match ticks -6.8%, event simulation -6.7%, replay wall -2.9% (6 pairs).
      Found: the draw's LR word and back chain have a reader `--stack-audit` does not list (a mixed run faulted at
      0xffff without them; the frame is kept). Find that reader: every native-first block needs a mixed run per entry
      (`--check-routines 0 0 --only X`) until the audit's gap is understood.
    - [x] FPSCR status bits out of the target for native-first code (Victor, 2026-12-05: "Yes, drop status bits"):
      `native/native_fp.hpp`; the tendencies use it (-28.3% tendencies, -6.3% match ticks, 6 pairs).
    - [x] Block 2 (2026-12-05): MATCH_MAN rating_c 0x10211e70 native-first. Set-up -13.2%, replay wall -2.3% (6 pairs);
      most of set-up's remaining time is in its callees (judged ability, 0x10303560's measures, dates, opinions).
      Limit: the match_man_equivalence/_answered/_production inputs (season-day, match/2262) are gone since the
      `.local` rebuild; cm-match-man-checks ran by hand on ref-week's initial snapshot with r2 patched to the TOC.
    - Tried, not kept (2026-12-05): rating_c's call-outs through `call_in_place` (owner in place of its page): set_up
      799/789/795 vs 790/792/792 ms, no gain; the dispatcher is not where set-up's time goes.
    - [x] Block 3 (2026-12-05): judged_ability 0x10219e40, refresh_condition 0x102393c0, compare_actors 0x101d91b0,
      nearest_distance 0x101e3f10, count_nearby_players 0x101e4020. Match ticks -5.7%, set-up -3.1%, wall -2.4%.
    - Measured in the game (2026-12-05): multi-league holiday career (Multi-Arsenal-Aug2001-holiday.sav), days
      236->244, 5 alternating pairs, this morning's build (cd1c5e1d) vs 0c5b0b9b: 38.9 -> 35.5 s, -9.4% (7.5..21.0),
      5/5. Host profile of the game thread (12,237 samples): match-day driver 34% (set-up 20%, of which rating_c
      16%; waiting for the parallel match workers 8.5%), daily pass 16% (club shortlist refresh), qsort4x 12%
      (league tables after results, league/cup load_save, player relations, shortlist categories), drawing
      observer 2.6%. In the game, match play hides behind 8 workers: serial set-up is the critical path.
    - [x] Rating cache per set-up (Victor: "do what you think is best, I don't mind changing the rules", 2026-12-05):
      72% of set-up's rating_c calls repeat (ref-week 817,864 of 1,133,543); verify mode 0 differences (ref-week,
      multi-week), negative control (key without the stack words) 105,715. ref-week set-up 808 -> 450 ms (-44.4%),
      wall -5.3%, 6/6 pairs. Not proven: game memory a rating reads never changes within one set-up (no write guard;
      a memory write counter would slow every write). Spot-check with CM_RATING_CACHE=verify.
    - [x] Daily club shortlist (2026-12-05, Victor: "proceed with the daily club shortlist"). Profile of this morning's
      e2e (game thread 12,237 samples): `refresh_club_shortlist` 14.8% (Scan::value 9.5%: contribution 4.9%, staff
      context 3.4%; assess_squad 3.3%; waiting for verdicts 2.1%), flat below that. On the workers, 17% of judging was
      one `ldadd`: the list search's global answer counter, shared by eight workers (and in the cache line of
      `verify_index`). Counted per thread now: the walk's verdict waits 1.1-1.4 s -> ~0.67 s per run (57K -> 18K
      waits), wall 34.25 -> 33.05 s median (-3.5%, 5/6; the sixth overlapped Victor's game). Fixed-clock scan/match logs
      identical to the old build. `CM_SHORTLIST_WAIT_STATS=FILE` measures the waits.
      - Tried, not kept: short first slices (8/8/16/32): first-slice wait 430 -> 55 ms but later slices took it back,
        total unchanged. Loan rows exclusive only just before 0x103fa290 (exact: fixed-clock logs identical over
        315,008 loan-row calls; negative control 2,863/3,253 scans differ): no change in waits or wall (6 pairs).
      - Found: `check_candidate` sprintf-formats every staff candidate's name three times (Gradi, Nevin, Keegan),
        1.6% of the game thread with distribute_staff_interest; skipping it must keep 0x100caeb0's stack bytes for the
        reader at 0x10bf7bbc (stack contract, "memory" effect) or prove that path never feeds it.
      - Found: file opens are 4.7% of the game thread (match stats after each match, player-stats archives, injury
        history); ~80% of each open is host path resolution (realpath/getattrlist/stat, FSPathMakeRef), not the
        open. Host-only: no guest-visible change if directory resolution is cached with invalidation on create,
        rename and delete.
    - Profile after the path cache (2026-12-06, build 3f856a7d, multi-league holiday days 236-241, game thread 17,548
      samples): shortlist refresh 27.1% (walk 26.1%: `Scan::value` 17.1% = player contribution 0x10361490 10.0%, of
      which rating_b 4.8%, context 5.3%, negotiation 1.3%; verdict waits 5.0%; assess_squad 6.2%), match-day driver
      26.6% (set-up 13.7%, rating_c 7.4% with the cache; joining the play workers 8.7%), `distribute_staff_interest`
      16.9% (daily pass s4 6.7%, morale s7 4.7%, shortlist 3.5%, daily contracts 1.0%; inside: row/contract gate
      5.3%, flat), qsort4x 8.3%, file opens 3.8%. Flat below: rating_b's own code is 1%, the rest small callees.
      MATCH_PL response/influence: 3.0% of the game thread (set-up), 5.3% of a match worker.
      - Player score ahead: dropped (Victor, 2026-12-11: option c; the leftovers it moves can't come back cheaply).
        Measured on ref-week (`--club-sharing`, player phases 7/8/9;
        `.local/logs/club-sharing-player-score.txt`): 95,568 scores, the best still the scan's minimum in 41,059.
        81% write outside the stack only the contract scratch word and DATE's buffers (per worker already; nothing
        reads what a score leaves there before rewriting it, and the score reads DATE's buffers only after writing
        them). The rest run the condition record refresh 0x10187a40 (with KEY_NATION's words and all 65 drawing
        calls) or close an injury (allocator). `Scan::condition_current` (the candidate's record already at today,
        the refresh's one-time bytes set) predicts it: 67,313 safe, 0 of them wrote; safe and unmoved 25,450
        (27%). A record can be refreshed for the same person earlier in the scan (7,533 reads), so safety would be
        decided on the game thread before the batch. Blocker: the leftovers. Emulated in the replay (the score's
        stack and registers put back, then a hand-back laid down): registers do not matter, the 0x10369080 reader
        words alone are not enough, bytes 0xc0-0x1c0 below the scan are (digest equal), and moving the stack
        addresses among them changes one byte (112/113). Decision at the top.
    - [x] Block 4 (2026-12-06): MATCH_PL PlayerResponse 0x1022ba10 + PlayerInfluence 0x10227460 native-first. set-up
      -8.1%, match ticks -1.9%, wall -1.3% (ref-week, 6/6 pairs). `cm-match-pl-checks` now compares native-first
      entries under the native contract; `match_pl_equivalence`/`_production` pass again (they had failed since block
      3 on refresh_condition's register image, a checker contract mismatch: the binary was not built then).
    - [x] Sorts' native stretch (2026-12-06): qsort4x was 8.3% of the game thread, mostly the heap's own register
      image and comparator calls. For seven call-free C++ comparators (relations, shortlist value/key and pairs, the
      game unit's record pairs and halfwords) the comparisons between the first and the last run natively on a copy
      of the rows; the last comparison and the final swaps run on the guest, so rows, registers, stack and memory end
      as the original's. ref-week: 835 stretches, guest instructions -11.8%, digests identical with stacks; game
      (multi-league holiday 236-244) -1.8% median pair, -2.7% mean, 5/5. `CM_QSORT4X_GUEST_ORDER=1` turns it off.
      COMP_STATS' comparators joined with that module's block 1 (NativeOrder `ready`).
    - [ ] Later candidates: update_line_limits 0x101e4130 (824), refresh_attributes 0x10235ea0 (1,344). In the
      replay most of refresh_attributes' time is the replay observer's write reports (2.16 of 2.7 points), and both
      run on the match workers in play: little to gain on the game thread.
    - [ ] Then: MATCH_MAN place rating's callees, space queries (line limits, nearest distance, nearby count),
      compare_actors 0x101d91b0, judged ability, refresh condition/attributes 0x102393c0/0x102393f0.

## League engine (Italian series done 2026-12-03)

The seven Italian series run on `native/league_engine*` in production (95 routines; `docs/cpp-rewrites.md`, "The league engine"). Left over:
- [ ] Revisit: the engine calls other modules' owners in place (`run_owner_in_place`) or through the dispatcher, not through typed headers, because under the checker LEAGUE/CUP/CUP_STAGE decline and their generated bodies differ from their C++ in fault-path read order and delete[]'s registers. Switch once those modules' C++ is the checker's reference too.
- [ ] `cm-world-replay --check-routines` does not know the adapter (`world_replay_main.cpp`); no capture reaches the family anyway (ref-week and multi-week stop at their SetRect screen).
- [x] England block 1 (2026-12-03): ENG_SECOND and ENG_THIRD on the engine, in production; old eng_third deleted. Phase 1 ~130k, block ~230k tokens (estimate was 150k).
- [x] England blocks 2-3 (2026-12-03): ENG_FIRST (with the `expanded` alternate) and ENG_CONF (with the cm0001_389 edition rules) on the engine, in production; old eng_first/eng_conf deleted. ~180k tokens.
- [x] England block 4 (2026-12-03): ENG_PRM on the engine, in production; old eng_prm deleted. All 48 English league routines on the engine (COMPLETE includes "england"). ~150k tokens. Installed.
- [ ] English cups (Victor agreed 2026-12-03): design done (`.local/rewrites/eng_cups/design.md`): 49 routines, 7,712 instructions; a separate cup engine sharing the league engine's machinery; entry rules by pyramid level (a league added below the Conference joins by data). Blocks: 1 Charity Shield + FA Trophy + core (running), 2 League Cup, 3 FA Cup, 4 Auto Windscreens. Estimate 450-750k tokens in all; decide after block 1 is measured. ITA_CUP derives from the league class: it belongs to the league engine.
- [x] Cups block 1a (2026-12-03): the shared machinery moved to `competition_engine_common` / `competition_engine_checks` (league results identical). ~147k tokens, more than planned.
- [x] Cups block 1b (2026-12-03): cup engine core, ENG_CHARITY and ENG_FA_TROPHY (with the 00/01 Conference Cup) in production. ~294k tokens (estimate 120k).
- [x] Cups block 2 (2026-12-03): ENG_CC_CUP (League Cup) in production. ~217k tokens (estimate 75k).
- [x] Cups block 3 (2026-12-03): ENG_FA_CUP in production. ~210k tokens (estimate ~450k).
- [x] Cups block 4 (2026-12-03): ENG_AUTO_CUP in production; all five English cups (49 routines, 7,712 instructions) on the cup engine. ~270k tokens. English cups in all: ~1.3M tokens (design 140k, shared base 151k, pilot 294k, League Cup 217k, FA Cup 210k, Auto 270k).
- [ ] Run comp_util_equivalence where world/season-day exists: the FA Cup block changed comp_util::pooled_draw (a routine-copy descriptor; the default path is identical by construction, --production 35/35 on multi-week); its checker could not run here.
- Future (Victor, 2026-12-03): the division below the Conference as a playable league in the 01/02 and 02/03 bases (a profile with authored Rules; plugs into the Conference feeder exchange policy).
- [x] Rules-on regression test that survives the old modules: `--verify-rewrite` (tests `league_engine_english_rules`, `_389`).
- [ ] Later candidates: Germany (26 routines, 3,924 of 7,840 instructions still generated), Brazil national (44, 5,935 of 7,851), Brazil regional (83, 5,732 of 11,619). Estimate 1.7-2.8M tokens for all four families.

## Original logic quirks (Victor, 2026-12-02: "monte o catálogo")

- [ ] Victor: choose which quirks of `docs/original-logic-quirks.md`, if any, get a fix variant and a measured comparison (suggested next: the staff-contract flag bits read from stack, with B9). Nothing changes in the game until then. Evidence (audit, per-site noise and zero runs): session scratchpad `quirks/`.
- [x] B4's peak age fixed in play, by default and with no setting (Victor, 2026-12-02: "pode corrigir de vez"): `native/rule_fixes.hpp`. Replays, checkers and recorded sessions keep the original rule.
- [ ] Victor to see in play: attackers and midfielders peak at 28-30 and decline from about 30 (they used to keep rising to 31). Careers already under way change from the next development pass.
- [x] B5 measured 2026-12-02 with a count variant (not kept): the squad-dislike consequence fires only for person 0 (id + day % 14 == 0), so slot 10 never matters. With both fixed: about 20 unhappy-contract flags a year across the world. Left as is unless Victor wants it.
- [x] B7 and the shortlist scan's stale readers read 2026-12-02: B7 is an intended pruning floor (0x10216830 stops below it), and the readers copy a date's padding without deciding anything. No change.
- [x] B4 (player development) measured 2026-12-02 with a count/fix variant (not kept). The peak-age `defender != 0` gives 57% of attackers and midfielders a peak of 31: at 30 they gain ~5 CA a year where their peers lose ~5. The 33-34 gate, strength test, pace double and r9/r10 are small or inert.
- [x] B1/B2 (computer lineups) measured 2026-12-02 and found inert: B1 by reading (the stale best score is never consulted for another person), B2 with a count variant (the occupant comparison never had two different records: ref-week 256-511 comparisons, driven holiday to day 250 2,048-4,095). The variant is not kept; the catalogue and the code comment are corrected.

## God Mode and news answers (Victor, 2026-11-30)

- Move Player's wage (Victor, 2026-11-30): the destination squad's pay scale. The moved player's rank by current ability among the club's own players sets the wage, as the mean of the two neighbours' wages; it replaces the game's drafting (0x10374f50), whose flat ceilings gave 6,000 -> 250,000 on ref-week.
- [ ] Victor to check in play: the news-screen answers (type 40's Yes/No order is read from its draw routine, the least certain), the club picker's look and typing in its search, "Free" on the history screen after a move, a save/reload after a move.
- [ ] Remove the dormant Nations & Clubs path of Add team (`choosing_club`, `append_forced_club_control`, the Force Results header button): the generator still calls them; needs `tools/dev.sh generate`.
- Known red, same at HEAD 509e6691: `debugging_best_xi` ("Recover Player clobbered caller"). `debugging_options` is not registered (its ui/game-save snapshot is gone); run `cm-debug-options-checks .local/benchmarks/world/ref-week/initial.snapshot` directly. It passes there (2026-12-10).

## GAME.CPP: pilot (Victor, 2026-11-28: "piloto primeiro")

- [ ] The C++ day loop (0x10119530, block `middle`) does not call `season_day_boundary` at 0x101195e8, a generator hook: season-reference captures (`CM_AOT_SEASON_REFERENCE`) no longer stop at the day boundary there. Add the call and a check.
- [ ] Run cm-game-unit-checks on `.local/captures/god84/initial.snapshot` (Victor's career, day 84 of 2003) with each future GAME.CPP change: it reaches paths ref-week does not.
The whole module is 27 routines, 38,933 instructions by the inventory heuristic, estimated at 4-6 M tokens; Victor chose a pilot first: the module's audit (closed inventory), its checker and the small routines (the nine at layer 0, 1,507 instructions, then those under ~300), with the cost per instruction measured before deciding the four large ones (0x1011c330 21,328; 0x10131e10 9,124; 0x1013b040 1,842; 0x1013d7a0 1,418). Prefix `game_unit` (`game_config_*` is GAME_CONFIG, another module).

- [x] Inventory closed: `tools/game_unit_audit.py` and its test. 30 entries, 38,963 instructions (the heuristic's 27 plus the qsort comparators 0x1013acf0, 0x1013ad10 and the closing initializer 0x1013f000, already C++ under engine_initialization). Not searched: function addresses built with lis/addi.
- [x] Stack contract table rebuilt from ref-week and multi-week (both partial, `d2b7876d`): 141 reader sites. GAME.CPP: 0x10119e90 leaves bytes the import area reads at 0x10bf7bbc; 0x10131070 leaves bytes NATIONAL_TEAMS 0x102abbc0 reads; 0x1011c330 leaves bytes for HOST_COUNTRY 0x1049d430 and the import area, and reads leftovers itself at six sites. No capture's census reaches the module (both stop at their SetRect screen); evidence will come from --check-routines on ref-week and the module's own fixtures.
- [x] Scaffold (adapter, checker cm-game-unit-checks, CMake, generator hook, CM_GAME_UNIT_ORIGINAL) and the `leaves` block (7 entries, 162 instructions) in production. Cost: about 326k tokens for the agent, mostly the scaffold.
- [x] The `helpers` block (8 entries, 1,144 instructions) in production: 15 of 30. Cost: 555,700 tokens for the agent, about 486 per instruction (the skill's estimate is 80-200), plus about 66k for the review. Reached by ref-week's --check-routines: 0x1011b330, 0x1011b680, 0x1011b710, 0x10131520; the other four only by the checker's cases.
- [x] The `lifecycle` block (6 entries, 1,456 instructions) in production: 21 of 30. Reached by ref-week's --check-routines: 0x10119e90 (27,043 calls) and 0x10131070 (7); the other four (run, start-up, shut-down, day loop) only by the checker's cases (the captures stop at their SetRect screen before the day loop). The r15/r17/r19 the day loop holds at its call of 0x10131070 (NATIONAL_TEAMS' stale bytes) are checked by a case's expectation on the stack words, not by a capture. Cost: 448k tokens for the agent, about 308 per instruction (Ghidra's decompiled C first), plus about 57k for the review.
- [x] The `middle` block (4 entries, 2,478 instructions) in production: 25 of 30: the game driver 0x10119530 and the passes 0x1011aa60, 0x1011b920, 0x1013cd10. Reached by ref-week's --check-routines: the three passes (7 calls each, 0 differ); the driver only by the replay running it as the rewrite (it never returns: the state outside the stacks is identical to the original's in ref-week and multi-week, and `--stack-audit-all` gives identical values at the NATIONAL_TEAMS, HOST_COUNTRY and glue readers). Cost (an estimate, the session's own count is not exposed): about 0.8 M tokens, about 320 per instruction, plus the review.
- [x] The `squad` block (1 entry, 1,418 instructions) in production: 26 of 30: 0x1013d7a0, the daily pass over the squads' dislikes (16 refill sites, two reachable large arms; its callees read r3-r5 only and nothing reads its leftovers). Reached by ref-week's --check-routines (7 calls, 0 differ); state outside the stacks and `--stack-audit-all` identical to the original in ref-week and multi-week. Cost: about 330k tokens for the agent, about 235 per instruction, no review yet.
- [x] The `chain` block (1 entry, 1,842 instructions) in production: 27 of 30: 0x1013b040, the competition chain step (nine inlined pooled draws and one sample modulo, all with the large arm, ten refill sites; the pointer glue's mask is ff, so r4/r5 and the large arm's r4-r8 are mirrored; 0x1013afc0 now calls it directly). No capture reaches it (ref-week and multi-week: 0 calls of 0x1013b040 and 0x1013afc0); evidence is the checker (2,652 cases of its own and five of 0x1013afc0's on the career's competitions with the real glue, heap and stats) and `--production`; state outside the stacks and `--stack-audit-all` identical to the original in both captures (they do not run it). Cost: about 600k tokens for the agent, about 330 per instruction, no review yet.
- [x] The `develop` block (1 entry, 9,124 instructions) in production: 28 of 30: 0x10131e10, the daily development of one person (144 refill sites, 44 inlined pooled draws of which six large arms can run, all in part B; written in three passes A/B/C: `game_unit_develop.cpp`). Pass C (0x10138a00..0x1013ac84: the ratings and ability by age band, 0x100c2800 and 0x100da5b0, the return byte): 58 refill sites, all paired in the call trace; seven pooled draws with halfword or byte limits (large arm unreachable); 0x1013aca0 typed. Reached by ref-week's --check-routines (292 calls, 200 checked, 0 differ); state outside the stacks identical to the original in ref-week and multi-week; `--stack-audit-all` identical in multi-week and, in ref-week, with the same values at every reader (the writer of the three bytes 0x10363d8c reads moved from 0x10773800 to the rewrite's own frame save).
- [x] The `daily` block (1 entry, 21,328 instructions) in production: 30 of 30, GAME.CPP complete: 0x1011c330, the daily pass over the people, written in seven sections by parallel agents (its commit is the record).
- [ ] Trim the `daily` case blocks: with them game_unit_equivalence takes about 45 minutes (s4 and s5 about 7-8 each); drop windows no mutant needs, rerun the mutants of the trimmed block.
- [ ] 0x1011c330 open mutants (s5): the large arm's r5-r8 leftovers at 0x10128dc8 (no reader found among the next callees' masks, no all-paths proof) and the equality edge f26 == single 0x28 at 0x10127e70 (the code's sense matches the listing's `bge`; no case reaches equality).
- [x] Day share measured (2026-11-30, host `sample` of three ref-week replays, 7,453 samples; `--profile` can't write here because the replay stops at its SetRect screen): 0x1011c330 9.5% inclusive, 0x10131e10 0.1%. Inside the daily pass: generated callees through `owner` 6.3%, of which 0x10363ca0 (distribute_staff_interest, page 10363) 3.7%; transfer_manager_native::process_offer 2.1%; the pass's own C++ about 1%. For scale: match engine 58%, shortlist 31% (overlapping). Options went to Victor.
- [x] Option 1 restated (2026-11-30, same ref-week sample): inside the daily pass (705 samples, 9.5%) generated code is 28 samples (0.4%), dispatch/glue/memory checks 138 (1.9%), replay IO 37, C++ 502 (6.7%) spread over many routines. 0x10363ca0 is 456 samples overall (6.1%), almost all in `register_club_interest` (contract gate, negotiated value, candidate contribution, transfer price). Nothing generated is left to rewrite.
- [x] Victor chose (b) (2026-11-30). In the multi-league holiday (game thread, parallel matches, 8 workers) the daily pass is 13.0% and 0x10363ca0 10.3% (shortlist 50%, match engine 22.4%). Study: the gate, funds, the offer class and move_value are safe ahead (`.local/rewrites/staff_interest_ahead/measure.patch`, `.local/logs/club-sharing-staff-walk.txt`). Built exact: check 8.13M steps, 0 differing; negative control 4.8M of 8.0M differ; replay digests unchanged. A measured loss: six pairs, 64.85 s median without, 80.75 s with, every pair slower; the exact capture of each call's stack leftovers costs about 10 us per op against about 1 us of work. Not kept; the code is in `.local/rewrites/staff_interest_ahead/`. A lighter variant needs the per-reader leftover contract relaxed for these calls (Victor's call). (a) is still open.
- [ ] game_unit.hpp still calls block `daily` "a draft written in sections": fix the comment with the next change to that header (it recompiles many pages).
- [x] Victor decided the large four (33,712 instructions): squad, chain, develop and daily are in production.
- Not verified in `middle`: the driver's own loop is compared on the memory written up to the nth pass (the registers at its end are not: it never returns); every callee of the driver is answered (the generated 0x1011c330 never ran under it in the checker, only its call arguments and the registers the driver holds were compared; 0x1013d7a0 now runs for real under the driver's cases, with its own callees answered by the script); the clubs-wide case of 0x1011aa60 faults alike on both sides at a club of the real career (counted apart); the human announcement pass runs with every human out of play.
- Not verified in `squad`: the contract manager's lookups and 0x100eb5e0 are answered in the first pass's and third pass's cases (a poke marks that each was reached; the real contract manager runs only in the career-wide cases and the settle cases); a club count above 0xfffff (and 0x7fffffff) faults alike on both sides in the first pass; 0x1037fa80 runs for real on scratch contracts in the third pass; no coverage build; the large arm's dead copies (nine of eleven) are unreachable by argument, not checked.
- Not verified in `chain`: no capture runs the routine (the real glue targets, the real heap free and the real stats rows only in those five cases of 0x1013afc0, three competitions and two chains); the virtual +0xa0 and +0xa4 are answered in the synthetic cases (their targets run for real only in those five); the non-volatile registers kept at the calls (r17, r18, r21...) are compared by the replay only, which never reaches the routine, so they are checked against the listing (tools/call_registers.py); the pooled second level's return addresses are not observable to the checker (a direct call below the entry stack pointer): compared with the listing by hand (nine sites); the first path's clamp of a negative gap (0x1013b2a4) is unreachable (the first figure is a byte and the second is 1); no coverage build; not retested in play.
- Not verified in `develop`: the first call's table build runs in only three cases and its allocation-failure assertions (0x1013166b, 0x1013167a) cannot be made in the checker (written from the listing); the 26 pooled-draw second levels of part B and the 7 of C are never paired by the trace (an in-place owner on the original side; 6 of B's are reached with the large arm and compared by the end state, the other 27 are unreachable); the non-volatile registers r13/r16 the rewrite mirrors are not compared by the call trace (it compares only the argument registers); the return byte tests the halfword of r14 (the word's test is equivalent by the bounds of the raw writers, not by a case); no review yet; not retested in play.
- Not verified in `helpers`: holiday_return's stop_for and stop_screen inside 0x1011b330 (no-ops without career rules in the checker states); the non-volatile registers kept at calls are compared only by the replay (21 calls); the answered callees (files, sound, graphics, screens) never ran for real in the checker.

## New Screens framework, step 2: the dialogs on the kit (Victor, 2026-12-08: "ok, let's go")

Finish line: the dialog layouts of docs/new-screens-framework.md §5 step 2 (message_screen and report requests, text_entry,
bid_rejection, disciplinary, negotiation_dialog, centered_dialog, previous_offers) bind, decline and commit through the kit
(`ui_kit_screen.hpp`), with `dialog`/`buttons` geometry where they are dialogs, their old code gone, and their
`cm-adaptive-gui-checks` options passing on ref-week's snapshot (the registered ctests point at the lost
ui/tactics-views snapshot).
- [x] message_screen (36 builders) and the report requests (3).
- [x] text_entry, bid_rejection, disciplinary (and the role choice that shares it), negotiation_dialog, centered_dialog,
  previous_offers (folded into message_screen).
- [x] Step 3 (Victor, 2026-12-09: "proceed"): the paged-table family on `ui::table`/`buttons` (docs/new-screens-framework.md §5).
  Left for steps 4-5: `paged_screen::footer_box`/`place_footer` (setup, squad numbers, tabbed pages) and the 340 footers of
  competition tabs/fixtures, nations and clubs, load browser.
- Step 4, forms (Victor, 2026-12-09: "proceed"). Finish line: `ui::form` in the kit; search filters, Game Settings and the
  training dialogs on it (bind, decline, commit), `form_layout()` gone; the New Game setup screens and the contract and
  transfer proposal forms bind, decline and commit through the kit with its button rows; `--filters --setup --training
  --training-coaches --training-schedule --contract --proposal` pass on ref-week.
  - [x] `ui::form` (+ `problem`, sweep, mutants, `ui::map`), `Commit::move`/`bounds`, decorations skipped by `button_row`;
    search filters, Game Settings, training coaches and schedule on it; `form_layout`/`FormMetrics` deleted.
  - [x] Setup screens (choices, name entry, lists) on the kit's binding, commit and rows (name entry on `ui::dialog`);
    `place_footer`/`footer_box` left to squad numbers and tabbed pages.
  - [x] Contract negotiation and transfer proposal on the kit's binding, commit and rows.
  - Fixtures (Victor, 2026-12-09: "you can take captures if you want"): the 49 adaptive_gui ctests that pointed at the
    lost ui/tactics-views snapshot all pass on world/ref-week and now point there; startup runs on a new capture of the
    start screen (`.local/benchmarks/ui/start-screen`, taken at 800x600 with tools/game_driver.py). Still without a
    fixture: debugging options
    (ui/game-save), archived commentary (Perf-Pre-Match-10Feb.sav), the ui_replay_* sessions.
    - Daily fixtures: done on world/multi-week (also passes on match-states/setup). The check now picks its groups by
      content (two competitive groups with an unplayed fixture of no human club, plus one other) instead of indexes 0, 4
      and 7, opens the screen twice so Back is live on a capture taken outside the game's navigation, and accepts
      overlays scrolled out of view in its overflow builds (the resize keeps the original's scroll there).
    - Live match: done on a new capture, `.local/benchmarks/ui/live-kickoff` (Rosenborg v Moss, 6 April 2002, at
      kickoff), from a new career (Victor, 2026-12-09: "you can create a new save"; Norway only, Rosenborg, saved as
      `.local/benchmarks/saves/New-Rosenborg-17Mar2002.sav`, the day it starts). Its first half is goalless, so the check
      now restarts the match at the break through the start button ("Recomeçar Jogo", phase 3) before looking for
      the first goal. The earlier stalls were two original messages, not driver faults: 0x1029cd10 is the match-day
      notice handler for any message (here "only ten outfield players chosen": Ok, then `command best_xi`; then "no
      captain chosen, Proceed to the match?": Sim), and Continue stays disabled while the squad numbers request is
      unanswered (Responder, Auto, Enviar, Sim). Transfer bids also hold Continue until answered (Rejeitar).
    - The load browser now uses the start-screen capture when game-load is missing.
      The classic grid check needs the original file screens. The native browser
      builds different controls and has its own Load and Delete checks on the
      same input, plus all three modes on ref-week. Both use synthetic file lists.
  - [x] List plus pane: `ui::split` (stacked below 1280, side by side from it) and the news inbox on it; `reading_layout`
    gone.
  - Fixtures still missing, found on the way: `news_screens_equivalence` needs ui/contract-offer (lost); run by hand on
    world/ref-week it reports the same 100 case differences at HEAD and with the split (the fixture's shape, not the
    split; not diagnosed). `adaptive_gui_group_stage_state` needs world/daily-sort and All-Leagues-21Dec.sav (lost).
  - [x] Grids: `ui::grid` (+ `problem`, sweep, mutants); setup choices, the squad numbers palette, the tabbed pages' tab
    bars and the holiday calendar on it; squad numbers and tabbed pages bind, decline and commit through the kit with its
    Back/Next row (300 in place of 340); `place_footer`/`footer_box` gone. `--setup --squad-numbers --tabbed-pages
    --holiday` pass on ref-week.
  - Step 4 has fixtures for both browser layouts.
- Step 5 (Victor, 2026-12-09: "proceed"). Finish line: the remaining 340 footers on the kit's row; `ui::tabs` in the kit
  and the hand-placed tab bars on it.
  - [x] Footers: competition fixtures, nations and clubs, league selection, startup, training, match report, staff
    profile and transfer history on `ui::buttons` + `ui::place_row` (300 in place of 340). Checks pass; six of them fail
    with the old 340 expectation (`--staff-profile` reaches no footer assertion; `--staff-pages` covers the profile
    footers). Training's and the match report's footers have no geometry assertion (the checks pass; the rows are the
    kit's, validated by `ui::buttons`); league selection runs under database_season_new_game_defaults_layout and
    database_season_conversion_and_persistence (ABI/stack/RNG kept).
  - [x] Tabs: `ui::tabs` (+ `problem_tabs`, bar helpers, sweep, mutants); the tab bars of club information, competition
    fixtures, league standings, next match, nations and clubs, training, match report, staff profile and the tabbed
    pages placed by it at the same pixels (13 adaptive_gui checks pass).
  - [x] Profile pages: `ui::details` (+ sweep, mutants); staff pages and Compare Players on it at the same pixels; the
    player profile (four sections) on it, capped at 1500 and centered with rows at most 32, positions strip and kit row
    under the summary; `DetailsLayout::rows` gone. `--player --player-injuries --player-tabs --player-history
    --staff-pages --staff-profile --compare-players` pass (the player checks' expectations rewritten to the page; they
    failed on the new layout with the old ones).
  - [x] Club and competition pages: their bodies were already capped (my earlier note that they stretched was wrong);
    the club squad, transfers and calendar (old anchor recipe) now take the same 1600 page as Next Match and Club
    Information (`ScreenLayout::page`, `anchor_in`), and the club and competition tab bars span the page. club-lists,
    club-info, next-match, league-standings, competition-fixtures/tabs/history, knockout-rounds and search pass.
  - [x] Search (Victor, 2026-12-09: "yes, proceed"): the 1600 page and the kit's Back/Next row; search and recruitment
    pass.
  - [x] Text-clipping check (invariant 5; Victor, 2026-12-09: "proceed with the text-clipping check"): every
    adaptive check measures each drawn label against its cell's classic box (`adaptive_text_fit.hpp`); mutant test added.
  - Text-fit findings (2026-12-09, Victor: "proceed"):
    - [x] News inbox: side by side only from a 1480 canvas, each pane at least the classic 670 (d11626fe).
    - [x] Contract: the scrollbar gutter comes out of the last column, not the clause labels (9e859daf).
    - [x] Negotiation dialogs: the panel never shorter than the original's 405 (32bf6ec3).
    - [x] Club information ledger: not a cut. The check's overflow state scrolls (22 px gutter) and was compared with a
      non-scrolling reference; the audit now keys cells by scroll state.
    - Kept as known, the original's own widths (the layout moves both edges by the same amount): the search report's
      club links ("Milan", 39 px for 40) and Next Match's rich-text spans ("Mineirão").
  - [x] Staff profile Info page on `ui::details` (pixel-identical; declines logged).
  - Left of the plan: the two recipe screens (club tables, search) still match by rule, with no binding/decline; the
    remaining screens without fixtures.
  - [x] God Mode's switches, Forced Results and club picker pages were drawn at 800x600 and scaled up (Victor's
    screenshots, 2026-12-10): their builder 0x1033d030 had no template. Now `god_mode_page` for history modes 4-6; Forced Results
    has its own geometry (`forced_results_layout`, classic rectangles at 800x600, rows follow the height).
  - [x] A player who is also staff (player-manager/coach): Info's staff view (view 1) was declined by the gate and drawn
    at 800x600 (Victor's screenshot, 2026-12-10). It is the staff Info page plus the player's 7-row season summary;
    `layout_staff_profile` stacks the summary 5 under the preferences. The Staff/Player arrow by the birth line now
    follows the panel on both views. Sections 2-4 in view 1 build the player pages and were already adaptive.
  - [x] Controls left at classic x beside a centred panel (Victor's screenshot, 2026-12-10): the profiles' title arrow
    (105) and the History tab's View menu (110..360) now follow the panel's left edge (player pages, staff pages, Compare
    Players); the holiday summary's pager ("<", "1 / N", ">") was drawn at 110..256 and now starts at the story pane's left.
  - [x] Club pages (Victor's screenshot, 2026-12-10): the tab bars (Plantel..., Tácticas...) stopped at the 1600 page
    while the title and Back/Next spanned the window; every club/competition/search tab bar now spans the title bar.
    The left toolbars (View/Criteria, View/season) had no rule and stayed at 110; they follow the page's left edge.
  - [x] Xcode update (macOS 27 SDK): AVAudioEngine `connect:to:format:` deprecated -> `connect:to:format:error:`; clang now
    errors on out-of-order designated initializers (2 production files, 10 check files fixed).

## New Screens: the screens still classic, in parallel (Victor, 2026-11-28: "quais telas faltam... vamos redesenhando em paralelo")

Inventory (read-only agent; the repo has no address-to-name table, so unnamed builders are identified by each agent first). One agent per family, each committing its own work; shared brief in the session scratchpad.
- [x] COMP_SCREENS (5c38db92; team comparison 0x10073d00 stays classic: its chart is painted into the canvas): the competition tabs other than Table/Results/Calendar/Match Dates/History (sub-builders 0x100710a0..0x10072860), team comparison 0x10073d00.
- [x] SETUP (45eea149; the two network screens 0x10337ca0, 0x10338370 stay classic: they open the network session while building): Game Settings 0x1033d030 (Yoga form), the New Game screens 0x103373a0, 0x10337890, 0x10337ca0, 0x10338370, 0x10339b80, 0x1033a780, 0x1033b370, 0x1033c330.
- [x] STAFF_SCREENS (b568fc88, gate fixed in dc7500f7; the dual-role profile view and Compare Players' text view stay classic): Player Form profile views, non-playing profile tabs other than Info, Compare Players 0x1038e350.
- [x] MATCH_SCREENS (1ce55ee5, routing completed in dc7500f7: Latest Scores 0x1028ee30; the rest are sub-builders and handlers): unidentified 0x1028fe50, 0x10292f00, 0x10295bf0, 0x1029d2c0, 0x1028ee30 and the module's 500-700-instruction routines.
- [x] The rest (code in 1ce55ee5, record b5415547: Choose Club, Add Player to Proposal, friendly invitation, report requests, saved game Info; the managers' chat 0x102aa490 stays classic; the others are handlers or helpers): CLUB_SCREENS 0x10054810, 0x100465c0, 0x10048e00 and unidentified club routines; FILE_SCREENS 0x100ee9d0, 0x100ef840, 0x100f0d70; MENUBAR 0x102aa490; 0x105c6250, 0x106b6f70, 0x106bc020, 0x10701690; MANAGER_SCREENS 0x101c6ed0, 0x101c9bc0; NATIONAL_TEAMS_SCREENS 0x102bcbb0, 0x102bd4a0.
- Open: the competition team comparison, the managers' chat and the dual-role profile could get layouts of their own if Victor wants. Most adaptive_gui_* ctests still point at the lost ui/tactics-views snapshot.
- Stay classic by design: modal groups, network sessions. Out of scope: PRINTOUTS (print jobs).

## New Game: no waiting while the game works (Victor, 2026-11-28: "slower as soon as I leave the window"; take the waits out)

Finish line: a one-league New Game (2001/02, isolated copy, production pointer) no slower behind another app than in front, the host waits it still does measured and the next one removed.

- [x] The idle-screen wait decided "idle" by guest instructions; native rewrites charge few, so the load looked idle and took 8 ms waits (about 18 of 40 s). Behind another app the original asks for 30 ticks of sleep per poll (suspend event) and the host honoured it: the load did not finish in 10 minutes. Now wall time between polls counts as work too, and no poll waits while the game works. Five alternating pairs, game never activated: 39.6-40.8 s against 30.4-30.9 s; one pair behind another app: over 578 s (unfinished) against 30.6 s; idle CPU on the manager-name screen unchanged (0.47-0.50 s per 10 s in both).
- [x] Frames presented from the game thread no longer wait for main to draw them (about 70 a second while loading; a fifth to a quarter of the game thread waited). One slot per window, latest frame wins, order with other main-thread requests kept by the main queue. Five alternating pairs: 30.6-31.1 s against 24.3-24.9 s; idle CPU unchanged. Regression check in `native_thread_host_ui` (fails on the old code).
- [x] Path checks remember accepted paths (`b4eb41da`): 24.3-24.8 s against 22.3-22.6 s. Pointer readings serve 50 ms while the game works (`0263db24`; with frames drawn asynchronously each fresh reading waited behind them, a quarter of the game thread): 17.9-18.0 s. Shortlist workers' shared-record locks spin instead of parking in the kernel (`39e3e932`; the workers spent most of their judging time in lock/unlock): 17.9-18.2 s against 16.6-16.9 s.
- Profile after these (game thread, one-league load): progress messages 21% (the original's own panel drawing, plus the frame snapshot, 7%), file opens 10% (many small syscalls), shortlist scan 24% (half waiting for the workers, half `Scan::value` in order), database generation 10% (of which `attribute_distance_all` 8%), `qsort4x` 6%.
- [ ] Next, parallel without changing results: in `Gen::player_attributes` the 250 rows drawn for "the closest other player" do not depend on the distances, so the distances (`attribute_distance_all`, 8%) can be computed natively and in parallel, keeping the draws, the choice and the static slot arrays as the original leaves them. Needs the season database checks (memory, registers) and a stack audit of the New Game. About 1 s of 16.7.
- [x] `Scan::value` on the workers (Victor approved 2026-12-03): built and not kept, no measured gain. Patch, design and pairs: `.local/rewrites/scan_value_parallel/`. Split into before_draw (on workers, per-entry stream, the scan's starting best; used only while the best is unchanged) / offered / after_draw (in order). Original order byte-identical (ref-week digest 730557849e72272c); under Parallel Matches the picks barely move (one seed byte-identical; pick rate 31.05% vs 30.94%). Timing with the installed game running (~1.5 cores): faster in 4 of 8 clean pairs, median 43.9 s vs 43.0 s; the 8 workers became the bottleneck (the walk still waits 3-3.8 s for slices). Re-timing on an idle machine is possible but unlikely to change the verdict.
- [x] Possible race in INJURY's catch-up under Parallel Matches: not real (2026-12-03). Driven multi-league holiday days 236-245, fixed clock: plays on workers 4.4M update calls, 0 rows not dated today, 0 club checks (each match's set-up dates every participant); judging workers 0 calls; shared vs per-worker dates identical over 10 days (matches, picks, daily injury digests). It would be real if a worker reached the club check (its cached club with another thread's key dates). Optional hardening (each worker its own copy of the three dates, as DATE's buffers): `.local/rewrites/injury_race/injury_dates_per_worker.patch`, not applied; needed only if a first-of-day injury query moves onto workers.
- [ ] Under Parallel Matches, one driven run stopped at day 244 got different results for that day's first matches than runs to day 246 (injury digest at the day's start identical): probably the driver's stop landing mid-day, not confirmed.
- Option, host only: pace frame snapshots while the game works (7%); cost: the progress panel can show the previous step until the next message.
- Not verified: a game animation that relied on the blocking present for its pace (drawing frames in a loop without a clock) would now run faster; none seen in the New Game.
- Found: during the load `commands.ready` is true (the league screen's context), since the "fewer than 2 million instructions between polls" test no longer sees native work either; automation and the direct-command menus treat the loading screen as interactive. Not changed.
- Found: one driven New Game stopped at the original's "Erro no Espaço em Disco" box (FILE_LLIST.CPP 161, add_node: Cannot open file) with 107 GB free; it did not happen again in 13 later runs. Not explained.
- Known failures, not caused by this: `main_program_launch_events` and `ui_replay_launch_events` ("Cannot open private match snapshot": a capture lost with the `.local` rebuild); `cm-event-checks` does not link (AppKit/CoreGraphics symbols undefined) with or without this change.

## New Game: player relations sorted natively (Victor, 2026-11-27)

Why: the "Historial de Jogadores" stage of a New Game takes minutes, and the season checks' Super Cup run (148 s) is that stage. `seed_relations` appends every person's group relations unsorted, and each non-player at a club abroad goes through `add_to_relation(..., sort=1)`, which heapsorts the whole global relations array (hundreds of thousands of entries). Finish line: Super Cup check well under 60 s; guest memory and RNG identical to the original sort through New Game creation (check plus negative control); stack-contract evidence; paired timing.

- [x] Fast path in `add_relation`, only while `seed_relations` runs: sort natively when the order is unique (distinct (person, target) keys, no -1 target, persons in range), else the original qsort. `CM_RELATION_SORT_ORIGINAL=1` forces the original.
- [x] Equivalence: relations arrays byte-identical in both modes (93,383 rows, 2000/01; 165,403, 2002/03); whole-memory dumps differ only in the TickCount word and its derived bytes; registers identical; negative control (two rows swapped) changes the digest.
- [x] Stack audit of the New Game creation, both bases, both modes: the same 53 stale-stack readers with the same writers, counts and values.
- [x] Paired timing: Super Cup check (2002/03 New Game), five alternating pairs, native 54.4-56.7 s against original 138.9-142.0 s, median difference -84.6 s. Review (medium) done.
- [x] Career import (Victor, 2026-11-28: no felt difference in the app). A one-league New Game on the 2001/02 data spends its "Historial dos jogadores" wait in `import_careers`, not `seed_relations`: `score_groups` adds each player's relations with `sort=1`. `import_careers` now runs under its own `RelationSeeding`. Equivalence (2002/03 Super Cup check, 38 import sorts): relations identical, memory identical but TickCount, registers identical; stack audit: the same stale reads (offsets and values) in both modes, only labelled with a different last guest PC (0x1030999c bsearch instead of 0x1030983c qsort; native code leaves the PC where the last guest call was). Review (medium): guard now hands over to the qsort when rows were removed (`sorted > count`), empty tail refused.
- [x] Paired timing in the app (isolated copy via game_driver, one nation, from Next on the league screen to the manager-name screen), five alternating pairs with the display off: native 122.9-123.2 s against original 133.7-134.9 s (-10.8 s each); two earlier pairs with the display on: 38.1-38.9 s against 49.0-49.8 s.
- Found: with the display off (idle display sleep, 10 min here) every thread of the game drops to priority 20 and the load takes ~3x as long (123 s against 38 s); with the display on and another app in front, priorities stay 46/31 (the existing user-initiated activity holds). The "slower in the background" report was mostly the original's background sleep (see "no waiting while the game works").
- Follow-up: in-game callers (player regen 0x102e29a8/0x102e4bac, pages 0x1012e/0x1012f) also heapsort the whole array per insertion; out of scope here.

## Manager news (2026-11-26)

- [x] Show a Dock badge for each scheduled human holiday return and clear it on activation or game input.

- [x] Place Read All after Read Next, bind R, and open the newest visible headline while keeping decisions pending.
- [x] Collect first-team results and holiday events and keep the full report in a single saved inbox item.
- [x] Verified the inbox command across all eight tabs, both holiday return paths, three-page navigation on the reference career capture and the optional save member’s round trip.

## Screens asked for alongside (Victor, 2026-11-24)

- [x] New Screens layout for the generic message box of FILE_SCREENS.CPP (every opener: quit, restart, notices) and for the line-up confirmation before the match (commit 3b7df280, by a subagent; Victor's answers of 2026-11-24). The line-up confirmation is its own screen in MATCH_SCREENS: render 0x1029ad50, handler 0x1029cd10, opener 0x1029ab60 ("Proceed to the match ?", No = action 2, Yes = action 3). Both have the shape of the existing message screens and map to `ScreenTemplate::message_screen` (the shared Yoga recipe); two faults of that shared layout with long messages were fixed (hidden padding rows, buttons pushed off the canvas). Check: `cm-adaptive-gui-checks --message-screens`, 52 scenarios, run on the reference week's snapshot. Open: the `adaptive_gui` ctests cannot run since `.local` was rebuilt (their snapshot `ui/tactics-views/initial.snapshot` is gone); the Yes answers and the look are Victor's to see in play; the line-up check uses a synthetic match record (the fewest lines the builder gives).

- [x] Restart Game did nothing (Victor, 2026-11-24): the Mac original's confirmed restart calls an empty routine (0x1076f880, from the menu bar handler at 0x102a67b0 and 0x102a6a74). The host now takes those calls: the game closes through its exit routine and the application reopens at the start screen (native/restart_game.cpp). Checked in the driven game: Restart from the game's menu, Yes, the process ends normally and a new one starts. Not checked: the installed app (the same code path), a restart during a network game.

## The shortlist manager's 37% (Victor, 2026-11-24: attack it, in parallel with the calendar screen)

Where the week's largest block goes (the multi-league week's profile, `.local/logs/sample-multi.txt`; `.local/tools/sample_tree.py` and `sample_self.py` read it):

- [x] Inclusive, game thread: `try_modern_shortlist_manager` 37.2%; under it `scan_candidates` (0x1035e9f0, `candidates::Scan`) 28.4%, reached mostly from `daily::refresh_club_shortlist` 24.5% -> `daily::share_out_budget` 22.1%; in the scan `Scan::eligible` 16.8% (common checks 7.1%, staff checks 3.7%, player checks 2.9%, sampling 2.3%) and `Scan::value` 10.8%. Beside it: `transition_staff_links` 6.4%, `distribute_staff_interest` 6.3%, `register_club_interest` 5.9%, `assess_candidate_contribution` 4.2%, `approach_targets` 2.5%.
- [x] Self time under the shortlist manager is flat: no symbol above 2.5% of the thread (the owner's entry 2.5%, the scan's entry 1.7%, `dispatch_until` 1.6%, `Scan::eligible` 1.4%, `date::days_between` 1.3%, `Frame::leave` 1.1%, then dozens of small callees: human-control tests, contract lookups, database gates, binary searches). So the cost is the number of candidates times a long chain of small calls, not one slow routine.
- [x] How often the same work is repeated (reference week's replay, a counter in `Scan::consider`, not committed): 1,041,924 candidates considered in seven days, 351,992 of them eligible (34%), for 7,646 distinct persons (one person up to 691 times) and 330,847 distinct (club, person) pairs: a person is judged about 136 times a week, a (club, person) pair about 3 times.
- [x] Calls the shortlist manager makes, by callee and call site (reference week's replay, a counter in `call_rewritten`, not committed; `.local/logs/shortlist-calls-ref-week.txt`): 9.8M in the 70 busiest sites. From the scan (0x1035e9f0) per week: 642,785 human-control tests of the candidate's club (HUMAN_MANAGER 0x1014c2e0 at 0x1035f390), 920,478 primary-contract lookups of the candidate (CONTRACT_MANAGER 0x10082f20 at three sites), 437,508 + 435,027 at 0x1035f738/0x1035f758 (SHORTLIST 0x1036f590, TRANSFER 0x103ecef0), 342,115 and 256,424 of MANAGER_MANAGER 0x101b1620 and 0x101ad080; the offer cap 0x1036fbf0 (355,894 calls from 0x10363f60) makes four calls each time into TRANSFER_MANAGER and STAFF_CONTRACTS (380K each); the squad assessment 0x10366470 (76,643) makes about 25 DATABASE/FINANCE calls each time.
- [x] `cm-world-replay --stack-audit` now prints its listing on the way out when the capture's last screen does not replay (the reference week ends that way), marked as partial. Reference week: 115.8M frames freed, 128 sites that read stale stack, 119 of them a byte that is not zero (`.local/logs/stack-audit-ref-week.txt`). The frames of the human-control test 0x1014c2e0 are among what at least 15 of those sites read (the listing names it on 15 lines; its own source says so), and the scan's contract lookups at 0x1035f5d0 and 0x1035fc44 are themselves readers (178,504 and 69,357 stale reads). So an answer kept for the pass must still leave the stack bytes those readers read: the saving is the lookups, not the frames.
- [x] Tried and discarded (2026-11-25): calling the two busiest foreign routines of the module directly (the human-control test 0x1014c2e0 through `human_manager::call`, the primary contract 0x10082f20 through `contract_manager::detail::call_rewritten`), past the dispatcher's lookups and scopes. Same digest and instruction count on the reference week; seven alternating pairs of `--timing` runs gave -0.58% median user time, 5 of 7 (other builds were running on the machine). Not a clear win: reverted. The glue between modules is not where the time is.
- [x] Why keeping answers is not the lever either: the human-control test's usual path is a frame, one database call and a return (about 1% of the thread with its callees, for all callers), and its frames are read as stale stack by later code, so a kept answer would still have to write them. Each kept answer buys about a percent at most, against the risk of a missed reader.
- [x] Victor chose threads (2026-11-25: "bloco de 37% -> várias threads"); CLAUDE.md records the exception. The native rewrite stays a later option.
- [x] Threads, step 1: what two clubs' daily work shares (`cm-world-replay --club-sharing`, native/club_sharing.cpp; calls seen by the saved return address, as the world loop calls the owners in place). The per-club loop is in the world loop (GAME 0x10119530, generated), 0x10119c04-0x10119e24: for each club a test (0x103660b0), draws from the game's RNG that decide whether to refresh, `refresh_club_shortlist` (0x10357cb0) and `approach_targets` (0x1036d6e0). Reference week (8 game days): 100 refresh calls, 4,092 approach calls, 200,198 RNG draws and 14,762 allocator calls inside them, 224.6M accesses outside stack, own blocks, RNG and allocator. Conflicts between two clubs of the same day: 24,235 words one club reads after another wrote them, 8,244 both write, over about 400 pairs of routines (`.local/logs/club-sharing-ref-week.txt`, named by `.local/tools/play_conflicts.py`). The large ones: the manager's candidate lists, sorted in place and inserted into as clubs go (QSORT4X 0x10768660/0x107684c0 with SHORTLIST 0x10365590, 0x10366410, 0x103663b0, 0x1036d240: about 15,000 words); the injury status rows filled on first query of the day (INJURY 0x10187a40 read by 0x1018c340: 5,400 words); the links a pick makes (0x103632f0, 0x10363f60); what 0x1035a9f0 writes for a club and contract/database routines read; the transfer manager's offers (0x103e25d0, 0x103fdc20); contracts (0x10080120); the generic list routines. So, unlike the matches' play phases (three held-back calls), whole clubs cannot simply run side by side: they edit the same lists.
- [x] Threads, step 2, measured (`--club-sharing`, section "judging writes"; the scan tells the diagnostic through `shortlist_candidate_hook`, null in the game): the reference week has 563 scans judging 1,041,924 list entries, 1,850 a scan on average and 4,700 at most. Judging draws from the RNG 244,444 times (outside judging the scans draw 202 times). What judging one entry writes outside its stack is little and of four kinds:
  - scratch that a worker can own, as in the matches (private TOC cells and small data): the "current contract" word 0x1091e154 (written from the scan and seven callees), DATE's static buffers, the C runtime's statics at 0x1091c6f8-0x1091c724, one KEY_NATION static (0x10973ee6), COMP_STATS' small-data word, a MANAGER_MANAGER cache word (0x101b1620), list cursors of the transfer manager (0x103ed520, 0x103eaea0, 0x103f83c0);
  - the injury status rows filled on a person's first query of the day (INJURY 0x10187a40: 12,320 words, and the source of most of the draws): a shared, lazily filled table;
  - nodes appended to a list while judging (the generic list routines 0x10738b20/0x10738d10: 1,735 words in 16-byte nodes, with 27,551 allocator writes) and a sort (QSORT4X 0x107684c0, 882 words): which list is not identified yet;
  - rare writes of real records from the valuation's `approach` step (the interest registration 0x10698bb0: 9 accesses in the week).
- [x] Judging's own blocks (refined measurement): 5,049 blocks are allocated while judging in the reference week, every one released before that judging ends, and none from elsewhere is released; the list nodes seen earlier were such temporaries. What judging still writes that is not its own: scratch statics (DATE's buffers, the "current contract" word 0x1091e154, the C runtime's statics, one KEY_NATION static, COMP_STATS' small-data word), the cursors embedded in about 110 shared list objects (written inline by MANAGER_MANAGER 0x101b1620, TRANSFER_MANAGER 0x103ed520/0x103eaea0/0x103f83c0 and by the generic `next` 0x10738e00), fills made on first query (the injury status rows of INJURY 0x10187a40, an injury ended by 0x1018b9f0, a sort by QSORT4X 0x107684c0), and the interest registration of the valuation's `approach` step (9 accesses, in the part that stays on the game thread).
- [ ] Threads, step 3, design: **judging on copy-on-write views.** Each worker runs on its own view of the game's memory made with `mach_vm_remap(copy = TRUE)`: reads see the game's memory as it stood when the scan began, and every write (scratch, list cursors, lazy fills, temporary blocks) lands on a private copy of the page and is thrown away after the scan. Nothing a worker does can reach the game's memory, so no routine needs a held-back variant and no list cursor can be raced. A microbenchmark of a game-sized layout (73 MiB mapped in four ranges of an 8 GiB reservation): 236 us to make a view, about 5 us per page a view writes, about 2.5 us per page the game writes afterwards (the copy the snapshot armed).
  - The scan splits where `Scan::value` draws: workers do the costly part for each entry (eligibility, the score, the negotiation, the transfer manager's check) with the scan's starting best score and one RNG stream per entry, and return for each entry that reaches the draw its registers (r13, r14, r18, r20-r23, r25, f29, f30) and frame locals (0x38-0x110). The game thread then goes through those in list order with the real running best: the `best - 10000` cut, the draw, `evaluate` (with `approach` and `affordable`) and `surprise`, then `take` as now.
  - Differences from the original order, accepted under the exception: the draws; an entry's score is computed against the starting best rather than the running one (0x10361490 takes it as an argument: to read what it does with it); fills made on first query happen on the views and are discarded, so the first query on the game thread makes them for real.
  - Measured (2026-11-25, multi-league week in the driven game, original order, a timer in the scan, not committed): about 3,600 scans in the week, 31 s in all (23% of the 134 s), 8.5 ms a scan on average, 62 ms the longest; the walk over the lists is 95% of a scan. So a view per worker per scan (8 x 0.24 ms, plus the pages each side copies) would eat most of what eight workers save on the eligibility part (about 5 ms of the 8.5): **copy-on-write views per scan do not pay.**
  - What follows from that: the workers' views must cost nothing per scan. A read-only alias of the game's memory made once per worker (re-made only when the game maps more), with the worker's own stack, scratch heap and TOC copy writable as in the matches' workers, the list cursors redirected to the worker, and a stray write to shared memory caught by the processor (the alias is read-only) and answered by giving that one entry back to the game thread. Nothing a worker does can then reach the game's memory, and nothing is paid per scan but waking the workers. Not built: the fault has to unwind the worker out of the entry it was judging.
  - And the split is at eligibility, not at the draw: `assess_candidate_contribution` (0x10361490) takes the running best as its budget argument, so the valuation of an entry depends on the entries before it. First version: workers run `Scan::eligible` for slices of the lists (16.8% of the week, independent of the running best) and hand back, for each eligible entry, the registers and frame locals it leaves; the game thread runs `Scan::value` for those, in list order, as now.
- [x] Eligibility alone (the measurement split at the point an entry passes): 351,992 of the 1,041,924 entries pass; eligibility draws 21,127 times; outside its stack and its own temporary blocks it writes only DATE's buffers and the "current contract" word (both already private in a worker's TOC copy) and the cursors of shared lists: the listing lookup MANAGER_MANAGER 0x101b1620 (one word, saved and restored around each call, 684,230 writes), and about 11,400 writes a week in the transfer manager's lists (0x103ed520, 0x103eaea0, 0x103f83c0, 0x1007f7b0) and the generic `next` 0x10738e00. No lazy fill and no sort happens in eligibility: those are in the valuation.
- [x] First version, experimental (`CM_SHORTLIST_PARALLEL=1`, native/shortlist_manager_candidates_parallel.cpp): before the walk the game thread lists the scan's entries; guest workers (the matches' pool, native/guest_worker_pool.cpp) judge `Scan::eligible` for slices of 64 entries, each worker with the matches' private context, a copy of the scan's frame and registers and one RNG stream per entry, and return for each eligible entry the registers and frame locals the judging leaves; `Scan::consider` takes the verdicts in list order and runs `Scan::value` on the game thread. Scans of fewer than 256 entries are judged in place. Multi-league week in the driven game, with the parallel matches on. A first build gave 83-86 s against 100-108 s, but it left the "current contract" scratch word stale on the game thread, so part of the valuation's work was being skipped: not a valid number. After the review's fixes (that word and the frame locals handed back properly), three alternating pairs: 101.0 / 98.9 / 99.0 s without, 93.6 / 92.6 / 92.6 s with: about -6.5%. No fault in any run. With the variable unset the reference week's replay keeps its digest. A sample of the game thread with it on (`.local/logs/sample-shortlist-parallel.txt`): the wait for the workers' verdicts is 5.7% of the thread, `Scan::value` 18.8% (in order, on the game thread), and 30% is the host's event polling and redraws (`NativePlatform::next_event` 20%, message panels and flushes 10%), which in a driven run go through the main thread on every poll (the driven game's event-coordinate pointer mode), so that share is not the installed game's until measured there.
- Review (medium) of the first version, fixed: a failure on the workers falls back to judging in place (said once); the scratch word and only the locals around the quote object are handed back; the worker's copy of the frame takes the locals and the excluded-person word, not the register saves; the streams' seed comes from the game's RNG state and the row, not from a process counter; no judging on workers under a diagnostic that watches memory or the judging; verdicts are forgotten when the walk ends.
- [x] First comparison of the scans' outcomes (2026-11-25; `CM_SHORTLIST_LOG`, one line per scan; the same holiday week four times each, parallel matches on in both; logs in `.local/logs/shortlist`): 13,961 scans in the original order of judging against 13,520 with judging on workers. A scan picks someone in 31.3% against 31.4% (z +0.2); the best score of the picks 10,409 against 10,334 (z -0.4); by row kind the pick rates are within noise (kind 8: 49.2 / 50.0%, kind 9: 43.5 / 44.3%, kind 11: 21.8 / 21.0%, |z| up to 1.1). Scans per week looked about 3% fewer with judging on workers after four pairs; with eight pairs it is 3,444 (sd 75) against 3,392 (sd 131), a difference of 1.5% that is within the runs' spread: chance, not an effect. Not compared: which offers and transfers follow over weeks.
- [x] Eligibility's writes measured live on the multi-league career (2026-11-25; `CM_SHARING_CLUBS=1` makes the automation's `sharing start` / `sharing stop NAME` run the clubs' diagnostic; six game days, original order; `.local/logs/club-sharing-multi-live.txt`): 1,720 scans judging 19,668,720 entries (11,400 a scan, 30,245 at most), 1,929,199 passing, 3.57M draws. Outside its stack and its own temporary blocks (27,899, all released within their judging) eligibility writes: DATE's buffers and the "current contract" word (private on a worker), the cursors of shared lists (the generic `next`, the listing lookup, three transfer-manager and one contract-manager site), and one thing the reference week barely showed: `person_refused` (TRANSFER_MANAGER 0x103ed520) catching up a row's level and history in the transfer manager's table (438 words, 3,686 writes), a read-shift-write that two workers could apply twice to one row. That catch-up now takes a lock on workers.
- [x] Victor's decision (2026-11-25, "sim, ligue"): the judging on workers is on with the Parallel Matches setting, limit accepted. `CM_SHORTLIST_PARALLEL=0` turns it off alone. Replays, checkers and sessions that record a capture from launch stay in the original order; a capture started mid-session through the automation channel records whatever the setting gives (as the parallel matches already do), so record captures with the setting off. Measured with it on: the multi-league holiday week in the installed game's pointer mode 71.0-72.1 s, against 78.5 s with the scan in order and 134 s before any of this work.
- [x] Keep candidate eligibility and advance staff scoring parallel after the 2026-11-26 16:15 crash. The macOS report shows a shortlist worker entering the manager-list assertion and faulting while measuring the dialog. A batch now uses one lock for that list and one for the shared transfer lists and offer-status byte. The native assertion box returns worker failures to the game thread. The focused fixture ran two real workers over the same list 256 times, verifying every verdict and cursor restoration.
- [x] Fixed the 2026-11-26 18:16 day-advance fault at 0x10459bb4, also seen at 16:50. The caller now uses its existing no-form path when the registered competition has no stats object. The focused fixture faults at 0x5cc with the previous build and verifies both missing and present stats after the fix.
- [ ] Investigate the separate 2026-11-26 16:37 fault while building a club squad on 30 June 2003. Guest fault 0x33ab0910 from a training record lookup at 0x103d4638 (reported block 0x103d4628) on the game thread. The index was 0x10821080 from the player record. The log and window images establish the failed lookup. Reloaded a preserved copy of the 16:33 Reading save with the installed 14:00 executable. Opening each club directly from the First Division table reached all 24 squad screens on 30 June 2003. A separate capture starts on the table before the Derby click and reaches the first rendered Derby screen. Its offline replay stops on an input-register difference at HGetVol. The trigger needs more of the original sequence or the live state before the failed lookup.
- [x] **The workers queued on the shortlist locks** (found 2026-12-01 in the multi-league holiday sample of 2026-11-30): the game thread waited 16.9-22.5% in `Scan::judge_on_workers` (5.7% on 2026-11-25, before the locks of 25d4597e/39e3e932), and about 64% of the workers' judging was spinning or yielding on `SharedRecords::transfers` and `manager_list`. Now a readers-writer lock: sections hold shared and go exclusive only for loan rows or a set offer marker; on workers the native list search holds `manager_list` shared and skips its same-value cursor write. Wait 10.6%; six alternating pairs to day 244, 60.8 s -> 55.15 s median, every pair faster. Left: readers waiting behind the rare writers (loan rows could go exclusive only just before 0x103fa290).
- [x] Next levers studied (2026-12-01, build 3460b1cf, driven multi-league holiday, `CM_REAL_POINTER=1`; evidence in the session scratchpad `next/`). Game thread: shortlist 39.4% (judging wait 11.3%, `Scan::value` 11.4%), match driver 35.0% (flush wait 13.1%), daily pass 13.2%; match workers idle 78-80%. (A) Driver: set-up of 32 matches with idle workers (0x101d1760, 7.5 ms a match), then the wait (pure play / 8 plus ~0.9 s tail); 641 full matches ~110 ms, 1,003 quick ~2.4 ms; hand each match to the workers as its set-up returns: simulated -6% of the game thread; changes Parallel Matches results (seeds from the stretch start; set-up beside play must share nothing, unmeasured). (B) Player score 0x10361490: the budget is a floor for 0x10216830, a 10000 cutoff and the young-prospect scale (1.05x budget); the best still equals the scan's starting minimum in 75.3% of calls, and then 904,191 of 904,191 scores match: score ahead on workers with the minimum, use it only if the best has not moved: ~3-4%; 0.13% of scores draw (first injury status query of the day), KEY_NATION's cache word 0x10973ede needs a per-worker copy, readers 0x10369e54/0x10369ce0/0x1036ce48 need the score's stack window back. (C) `register_club_interest` is entirely inside `distribute_staff_interest` (10%); no cheap exact angle. Side finding: driven timings without `CM_REAL_POINTER=1` spend ~15% asking the main thread for the pointer; always time with it.
- [x] Victor (2026-12-01): (A) approved, (B) exact variant. (A) blocked by the slot -2 finding below. (B) built and not kept: neither exact nor faster. Check (`CM_SHORTLIST_SCORE_CHECK=1`, 650,000 scores) 0 differing on price, score, registers, FPSCR, DATE, contract word, small data, but the stack bytes read by 0x10369e54/0x10369ce0/0x1036ce48 differed 4,261 times: the worker's score copies stale stack bytes (date-struct padding) into a shared location outside its private copies (not found). Declines 17% (injury rows not dated today); 20% of scores ahead fall back because the best moved. Two clean pairs 49.0/52.3 s and 50.1/54.4 s: about 7-8% slower (saving and diffing a 6 KB stack window per score lengthens the judging wait). Patch and logs in `.local/rewrites/player_score_ahead/`.
- [x] **Parallel Matches: slot -2 shared by every set-up** (found 2026-12-01 by lever A's sharing measurement). `prepare` (VIRTUAL_STAFF 0x10431370) calls 0x10430090 with slot -2 for every background fixture, regenerating both clubs' squads into one fixed record range (table count + 800 home / + 825 away); the parallel driver sets up a whole stretch before any play. Driven multi-league holiday, checksums of those records after each match's set-up vs at its play start: parallel 720 of 752 differ (the last of each stretch never), in_order 0 of 757; all competitions. Victor (2026-12-01): keep the default on, study then fix (per-match relocation); he saw nothing wrong in his save, so the study first establishes the observable effect (foreign players in outcomes, or what the differing words do). The fix would also unblock lever A.
  - Observable effect (study, driven holiday days 236-244): no real player is ever on the wrong club. The slot holds the generated fill-in players (25 a side, people 0x70 + attributes 0x48) of clubs short of loaded players; plays reach them through pointers copied into the match object. Parallel: 431 of 449 plays with generated sides started with another club's fill-ins (4,131 of 4,445 persons; e.g. Lugano fielded Den Bosch's), mean attribute shift 3.05 on ~60; in_order 0 of 415. Affected: reserves, lower divisions, cups and friendlies against unloaded clubs. Fix in progress: per-match relocation of the slot for the play, the real slot restored for each match's post-match work.
  - Fixed 2026-12-01 (see the commit). Lever A is unblocked as far as slot -2 goes; still open for it: snapshotting the game's TOC at hand-off, the event pump running beside plays, re-measuring set-up vs play on the multi-league week. Not covered: id-to-address conversions in play code no run reached (static audit: 92 routines reachable from the play load the people-table base, none read it in 744 plays).
- [x] **Lever A: plays overlap the set-ups** (2026-12-01, see the commit). Each match goes to the workers as its set-up returns, from a hand-off of the TOC and small data, DATE's buffers and MATCH_ENG's word; post-match stays in fixture order. Driven multi-league holiday to day 244, six alternating pairs vs cf3876ae: 48.34 s -> 45.84 s median, every pair faster.
- [x] **Two static words "pointing into the slot copies" after plays** (2026-12-01): a false positive of the failure injection's scan by value. 0x108f67bc and 0x108fa0ac are entries of the 16-bit random table (0x108e3140..0x108fbfae, cursor toc(-0x7b84), end toc(-0x7b88)) whose constant values 0x72a60c24 / 0x72a74df4 happen to fall in `slot_copies` (about 4 such words expected by chance). Watched in ref-week and multi-week (original order): no write to the table, 31,353 reads, all 2-byte draws. Not found: the routine that fills the table at start-up.
- [ ] **The live slot check is incomplete** (found 2026-12-01): `CM_MATCH_SLOT_CHECK=1` in the live career throws "slot check: 24d30ad0 holds 232a93e0" at HEAD too; the flagged words are 5 in one 110,144-byte block and many in 64 KiB arena blocks (some later zeroed by plays: stale or freed, unconfirmed). The live in_order sharing run shows no play reading the real slot. The check should skip freed blocks.
- [x] Profile after lever A (2026-12-01, HEAD 3cac7433, driven multi-league holiday, 46.4 s to day 244): game thread shortlist 30.8% (`share_out_budget` walk 17.2%, `Scan::value` 11.8%, judging wait 9.0%), match driver 26.7% (set-up 50% of its window, flush wait 5.2% of the thread, was 13.1%), simulated stats 15.5% (set-up 6.4%, play 6.9%, one at a time), daily pass 14.3%; lineup `rating_c` (0x10211e70) ~16% inside the set-ups; workers idle 82%.
- [x] **Lever D: simulated-stats plays on the workers** (Victor approved 2026-12-01; changes Parallel Matches results like the driver's plays; original order unchanged). Done, see the commit; the stretch machinery now lives in `play_stretch.{hpp,cpp}`, shared with the match-day driver.
  - [x] Clean timing pairs (game closed), six alternating vs 3cac7433 (s): 44.17/40.96, 44.30/42.08, 44.36/42.55, 44.54/41.98, 43.43/42.31, 44.64/41.55; median 44.33 -> 42.03 (-5.2%), every pair faster, median paired difference -2.39 s. Installed 2026-12-01.
  - Watch: draws at z -1.67 after six runs (-2.10 after five).
- [x] **Stream the shortlist verdicts** (2026-12-02, see the commit): workers judge 64-entry slices in walk order and `Scan::value` starts as soon as the slice it needs is done. Exact against batch mode (fixed clock, scan and match logs byte-identical), except a scan whose slice fails on a worker: the rest of that scan is judged in place, where batch mode redid the whole scan (Victor accepted 2026-12-02; seen once in ~800 scans). Final build: 42.46 -> 41.48 s median, 5 of 6 pairs faster.
  - Driven runs are not run-to-run deterministic: the game seeds from the clock. `CM_FIXED_DATE_TIME=SECONDS` fixes it for comparisons.
- [x] **Exact lever: memo of `rating_c` per lineup** (studied 2026-12-01, ref-week): 1,409,479 calls in 808 lineups, 73.6% repeat a key (args + stack words) in the same lineup (`fill_by_rating` re-rates every candidate for every place each pass); no draw, scratch writes only (0x1091e154, DATE-like buffers, KEY_NATION statics). Not pure: stale-stack readers inside it (0x102128f0, 0x10213384, 0x10213030) and record/side words the caller changes (+0x36, +0x50, side-356/-572) still give 5,764 mismatches with the stale slots keyed; keying the whole 0x200 bytes below sp is exact but hits only 20%. A validated read-set memo would save up to ~10%, ~150k tokens; the full-window one ~3%.
  - Tried and dropped (2026-12-02, Victor chose the exact version): each rating recorded through the memory's access hooks (the bytes it read before writing them, the bytes it wrote, the registers around it) and reused when the registers and every read byte are equal. Exact: ref-week full digest unchanged (730557849e72272c, stacks included), 312,595 reuses each run again and identical. But only 23.5% of the 1,332,953 selection ratings reuse with the full register key (r13-r27, f0/f1, CR0, XER CA and FPSCR bits differ between calls; the callee-saved ones land in the saved-register slots), 42% at most with r1-r10 and LR alone, and recording costs more than reuse saves: ref-week 9.9 -> 13.5 s. A rating reads only ~76 words and writes ~79 before/without reading, so a cheap exact memo would need its read-set known without recording (static), not attempted. Patch: session scratchpad `memo/memo.patch`.
- [x] Profile after the streaming verdicts (2026-12-02, HEAD 4d19455c, driven multi-league holiday, `sample` 30 s from day 237; 42.4/43.2 s unsampled): game thread: match driver 33.8% (set-ups 16.1%, waiting for the stretch's last plays 7.4%), simulated stats 12.3% (set-ups 7.4%, waiting 2.4%), `refresh_club_shortlist` 24.3% (walk 21.2%, of it `Scan::value` 13.2%; the judging wait is gone: 0.8%), daily pass 15.1%; `select_places` 18.6% and `rating_c` 19.8% inclusive (inside the set-ups). The only wait left on the game thread is `PlayStretch::finish_plays` (9.8%). Match workers 73-76% idle. Evidence: session scratchpad `prof50/`.
- [x] Exact set-up levers tried after that profile (2026-12-02), both dropped for no measured gain (ref-week replay, 6 alternating pairs, median s):
  - `call_in_place` for the 37 dispatcher calls of `rating_c`, `rating_b_parts` and the selection: digest unchanged, 9.64 -> 9.62 (4 of 6 faster).
  - A per-thread memo of DATABASE's attribute ratings (0x100d2f50, 0x100d2e60, 0x100d2d70; pure: the 16-bit value, the argument, the pool's address and constants and FPSCR's read bytes in, r0/r3-r6, f0-f7, CR0, FPSCR and the 24 bytes below r1 out): 99.3% reuse (1,423,623 of 1,433,252), full digest unchanged, `check` mode (each reuse run again, whole register file and stack bytes compared) clean, negative controls caught; but 9.59 -> 9.62: building the key and leaving the effects costs about what the rating does. Patch: session scratchpad `attr/attr.patch`.
- [x] Match plays on the workers, same profile (2026-12-02, `prof50/`): plays are 21,912 of the workers' 146,208 samples (15%; idle 74%, shortlist judging the rest). Self time inside plays: `match_pl::role_from` 9.1% (the native fast path's preconditions, of which `dynamic_cast` on the memory observer 2.8% across the engine), dispatch glue 13.8%, FPU emulation and `fctiwz` 6.1%, `nearest_distance` 5.0%, `update_tendencies` 3.4%. The plays only reach the game thread through the stretch's tail (`finish_plays`, 9.8% of it): an engine 10% faster saves about 1% of the holiday.
- [ ] Lever A, not verified: the heap-growth restart path (0 restarts in 37 stretches), exact-bounds mode with plays in flight, a human manager's own match day.
- [ ] Known red, not from that change (same at HEAD): `cm-manager-manager-checks` on ref-week stops at "Case difference at 0x101c3860 (assess limit rep -32768 ...)", original faulting at 0xffff8458 and rewrite at 0xffff8480. Its registered tests (`manager_manager_equivalence`/`_production`) are not registered because `world/season-day` is gone since the `.local` rebuild.
- [ ] Next for this block: the valuation's costly part (`Scan::value`, 18.8% of the game thread with eligibility on workers) still runs in order because the score takes the running best as its budget; and the offers and transfers that follow over weeks are not compared between the two orders.
  - **A native rewrite of the scan** (0x1035e9f0): measured 2026-11-25 and not a speed lever. In the holiday profile (`.local/logs/sample-holiday-realpointer5.txt`, judging in order) the scan is 31.2% of the game thread, its own body 4.8% and its callees 26.4% (staff score `manager_manager::assess` 5.3%, player score `assess_candidate_contribution` 3.9%, interest 2.0%; self time flat inside each, nothing above 0.5%). With eligibility on workers the body left on the game thread is well under 1%. Worth doing only for the port itself (300-500k tokens).
  - [x] **The staff score on the workers** (Victor, 2026-11-25: option 1). A staff row's score 0x101ad080 does not take the running best: the workers compute it right after the entry's eligibility (`Verdict::score`) and `Scan::value` takes it. Measured first (`--club-sharing`, new phases 5/6; `.local/logs/club-sharing-staff-score.txt`, reference week): 256,424 scores, no draw, no allocation, no write outside the stack, no read of a word the scan wrote earlier in the walk; no stale-stack reader inside its closure in `.local/logs/stack-audit-ref-week.txt` (the reader at 0x1035fc44 is the scan's own `offer_cap` local, which `restore` hands back). Check in the driven game (`CM_SHORTLIST_SCORE_CHECK=1`, multi-league holiday week to day 244): 2.9M scores from the workers computed again in place, 0 differing; negative control (`=2`, the workers score with the row's kind altered): 395,425 of 750,000 differ. Replays cannot run any parallel mode: they follow the recording event by event, and the reference week stopped at its first import even with judging on workers forced on alone (tried and removed). Review (medium): the call's leftovers on the game thread (volatile registers, stack below the scan's SP) are gone with the score ahead; the only stale-stack readers on the staff path after the score, 0x1035fc44 and 0x1035fd88, read the scan's own `offer_cap` local (sp+0x40, above the scores' frames), and no reader lies in 0x10366470, 0x1036f170, 0x1018c340 or 0x10082f20 in the audited week. Timing (driven game, multi-league holiday week to day 244, parallel matches, 8 workers, six alternating pairs, `.local/logs/staff-ahead-pairs.txt`): 67.0 s median without, 61.65 s with; every pair faster, median paired difference -5.45 s (about 8%). Original order unchanged: the reference week's replay gives the same state digest before and after (d39c51f9029e1c12, same instruction count, to its usual SetRect stop). Left: the player score (`assess_candidate_contribution`, 3.9%) takes the running best, so it stays in order. Timing: in progress.
  - **The clubs' daily scans on several threads**, each club with its own RNG stream, as was done for the matches: results would differ from the original's for the same save (the scan draws when it takes a candidate), so it needs the same kind of approval, and first the measurement of what two clubs' scans share (interest registrations, links, the transfer manager's records).
- Threads here are a second step, and only if the per-club work proves independent (the scan draws from the game's RNG in `take`, so order matters): measure sharing first, as for the matches.

## Turbo match speed (Victor, 2026-11-25)

- [x] Two check marks in the speed menu (864bc1d3, subagent): since HUMAN_MANAGER.CPP became C++ (918c3be0) the speed field's getter and setter (0x10147bc0, 0x10147d20) no longer ran the hooks that sat inside their original bodies, so the original items read the record's speed while Turbo read the native preference, and a click on an original speed never reached the preference. The generated entries of the two routines now go through `native_match_speed_through_human_manager` (native/match_speed.cpp; `tools/match_speed_audit.py` pins the bodies). Check: `native_match_speed` covers the 36 transitions and a fresh load, one entry marked each time, and fails without the hook; seen in the driven game.
- [x] Turbo faster (36fa35d7, subagent), presentation only: at Turbo the match screen presents at most one frame per 40 ms and skips the 8 ms idle wait while frames are being asked for (native/platform.cpp, native/turbo_presentation.hpp). Measured in the driven game, first half of the day-201 friendly, three runs each: 43.2 s before, 8.3 s after (the two parts alone gave 34.3 and 42.1 s). Where the time was: about 55% the event loop's timed waits, 26% redraws, the simulation a few percent. The five original speeds wait as before (a speed-125 run used 1.7 s of CPU in 15 s). The measuring session sat at the login window, where waits stretch (8 ms asked, about 53 ms taken), so the ratio in a normal session will be smaller: to be timed by Victor in play. Reference week's replay keeps its digest.
- [ ] Left by that work: the career loader's speed hook (0x1014a854, inside HUMAN_MANAGER's `read_humans`) is skipped for the same reason, so a save written between 2026-11-14 and 2026-11-24 with Turbo's 0 in the record keeps the 0 until the next speed choice. Not run: second half and full time at Turbo, the human-manager replay checks (captures gone).

## Debugging: remove unhappiness, and the options screen (Victor, 2026-11-25)

- [x] "Remove Unhappiness" / "Remover Insatisfações" on the human's squad screen (cee28abf, subagent): its own switch (the 19th), action 30035. Unhappiness is in each player's primary contract with the club: the grievance bits at +0x50 (cleared through 0x1037f830, with the person's own record of them), the "Unsettled" mark (+0x48 bit 0x800, through 0x1037fa50), a negative happiness at +0x44 raised to 15 (the level the game's own resolution uses), the counters at +0x45/+0x46 zeroed. Morale, the transfer list and squad status are left alone. Check: `cm-debug-options-checks` (each kind cleared, a second pass changes nothing, other clubs and RNG untouched, a mutant refused). Not verified: the action on a really unhappy squad in play; whether the next daily review files a new request for a player whose morale is still low.
- [x] The Debugging options screen regrouped (b2bbee3e, subagent; native/debug_options_layout.cpp, Yoga tracks): headings Squad, Player, Contracts & Transfers, Match, Results; on the classic canvas one column in two pages (Previous / Page n / Next), two columns from 960 px of width; footer All On, All Off, the pager, Cancel, OK. The modal group always runs on the classic 800x600 canvas today, so the two-column form does not occur in the game yet. Seen by the subagent in a driven run (page 1).

## Debugging: recover one player (Victor, 2026-11-25)

- [x] "Recover Player" / "Recuperar Jogador" in the player screen's Debugging drop-down (bb616283, subagent): its own switch in the Debugging options (the 18th; action 30034), shown only for an injured or suspended player, any club's. It shares the per-person body of "recover all players": the injury retired through 0x1018b9f0 with the queued medical updates drained and the medical row reset; each active ban cleared (0x105bc2b0, 0x100e0090) and deferred bans cancelled (0x100df950); disciplinary history kept. Check: `cm-debug-options-checks` on the reference week's snapshot (injured, banned, both, healthy, switch off, a stale action refused, neighbours and RNG unchanged). Not verified: the look on screen; `cm-best-xi-checks` cannot run here (no original database on this machine). With a saved Debugging preference the new switch starts off until enabled in the Debugging options.

## Squad numbers screen (Victor, 2026-11-25)

- [x] New Screens layout for the squad numbers screen (418f8b91, subagent; native/squad_numbers_layout.cpp). The screen is CLUB_SCREENS: builder 0x1004a4a0, handler 0x10052740 (one builder for squad numbers and the European squad). As built: a centred panel of at most 960 px, the menus and Auto/Clear in one header row, the fifty numbers as one palette of two rows under it, the list with even rows showing as much of the squad as the canvas holds (all forty at 1800x1035, no scrollbar then), Back/Submit at the panel's right. Two players a row, as the builder's grid has it (three columns would mean moving cells between rows: not done). Check: `cm-adaptive-gui-checks <snapshot> --squad-numbers` (six states at seven canvases, nine mutants refused). Seen in a driven run by the subagent and in its snapshot by me.
- [x] Dragging a number onto a player in the new layout works (Victor, in play, 2026-11-25). Still not verified: Submit, the opener before a match, other languages.

## Holiday mode (Victor, 2026-11-24)

Asked while the parallel play phase was in progress; both wait for it to land.

- [x] Holiday mode's speed (2026-11-25). Profiled in the installed game's pointer mode (the validation copy's `CMValidationEventPointer` set false; `CM_REAL_POINTER=1` in `.local/tools/live_order.sh`): about a sixth of a holiday week was the game sitting in the screen manager's loop. The cause is the original's own rule: a manager on holiday continues by himself from a screen only 2,000 ms after his last step (the menu bar's handler, 0x102a6048: `addi r16,r3,0x7d0`), at every stop of every game day. The host now makes it 150 ms (`holiday_return::pause`, a hook in tools/holiday_return_audit.py; only page_102a6 regenerated): the multi-league holiday week went from 102.6-104.6 s to 77.0 / 79.1 s (parallel matches on), about -25%. The reference week's replay keeps its digest; the dated return still hands control back on its day. Two wrong turns on the way, both reverted: not sleeping in the event wait while away (it only turned the pause into a spin), and reading who is away from inside an import with the import's r2.
- [x] The 150 ms holiday pause is right (Victor, in play, 2026-11-25). Still open: the redraws of the screens that go by on holiday (message panels and flushes, about 5% of the game thread).
- [ ] An optional return date in the holiday dialog (Victor, 2026-11-24: in the dialog itself, optional, with no date the holiday is the original's; each click adds a day, shortcuts, and a date picker that looks like the game's GUI). Delivered by a subagent in ba2e6a1a: row "Return date" (+1 day per click, first click tomorrow), a row of shortcuts None / +1 week / +2 weeks / +1 month, the date kept per manager in the save's host member `native_rules.tmp` (no original byte changes), bound at Yes, ended through `set_away(0)` from GAME 0x1011b330, cleared by any other way back (native/holiday_return.cpp, tools/holiday_return_audit.py; its review fixed two faults). Seen in the driven game (14 July 2001 career): the rows show, a shortcut and two clicks give "16 Jul 2001", Yes starts the holiday. Open:
  - Fixed (2026-11-24): the game used to stop two days after the date. The holiday did end on the day, but GAME 0x1011b330 hands a manager the screen only when he has news, and opens his news as the screen that goes on by itself when nothing needs reading. Two more hooks in that routine (0x1011b540, 0x1011b574): the manager whose holiday the date ended in this pass is treated as having news and gets the news screen that waits. Driven game: return date 16 July, control back on 16 July, first slot. The list of returning managers lives for one pass of the routine (review).
  - Delivered in 4bd4da54 (subagent): the shortcut "End of season" (the next 30 June, or 29 December where the manager's club's nation has a calendar-year season; the style is read from the game's own table of 34 nation calendars, TOC-0x7b44, start day +0x2c against end day +0x3c; no club or an unknown nation gives 30 June), and the calendar: a link "Calendar" beside the date opens a calendar mode of the same screen, a grid of 7 by 8 built with the game's own cells (month title and weekday names from the date unit's routines, past days grey, the draft day framed), with None / Cancel / OK; OK commits, Cancel keeps the earlier choice, the settings are untouched. Seen in a driven game by me (July 2001, Portuguese, 1800 wide): the look is the game's. Checks: `--holiday` passes with the calendar's states at six canvases. Not verified: Yes with a date picked in the calendar through to the holiday's end; the other ten languages; the classic 800x600 look in the real game; one row of the nation table (start day 81, end day 5) that reads as a two-year season and was not identified.
  - Not verified: the dated rows at every canvas, two human managers, the menu bar hook through the real menu path (the driven run above did go through it).
  Survey it was built from:
  - The dialog: opener 0x101c9e70, builder 0x101c9eb0 (522 instructions), handler 0x101ca6e0 (245), MANAGER_SCREENS, no C++ yet (only the layout pass native/holiday_layout.cpp); opened by the menu bar for action 1007. Seven setting rows (value links, action 3, row index at control+0x48) over five flag bytes of the human record (+0x9ab8); No = action 1, Yes = action 2. Yes is carried out in the menu bar (0x102a62a0-0x102a6410): `set_away(humans, 1, 0)`, the start tick stored in the record's setting word.
  - "On holiday" is the human record's `away` byte (+0x9984; records of 0xa65c bytes in the table of TOC-0x7a54); every return of the original goes through `set_away(..., 0)` (native/human_manager_schedule.cpp:85): the menu's "Return from holiday ?", Manager Status, a booked fixture in the match day, low disk or memory.
  - Where the date can live without touching the save's original bytes: the career's host member `native_rules.tmp` (native/career_rules.hpp, travels in the save archive, cleared on load or new career). Chosen unless Victor objects.
  - The daily hook: GAME 0x1011b330 (per slot, from the world loop at 0x10119b30; generated): there the date (TOC-0x7b80 is the date record: day of year, year, slot) is compared and `set_away(humans, 0, manager)` called. The date is cleared inside `set_away(0)`, so it joins the original's own ways back.
  - A control added to an original screen has one model here: `SettingsToggle::append` (native/settings_toggle.cpp:29-74), a host row built with the original cell routines and a host action. The original has no date-entry control.
  - Open for Victor: how the date is chosen in the row (a link that steps through dates, or presets such as +1 week / +1 month / end of season).


## Matches on several threads: what they share (Victor, 2026-11-24)

Victor asked to measure before deciding on the parallel mode (it changes RNG order, so it stays his decision; a mode switch, sequential by default, is the proposal).

- [x] `cm-world-replay <capture> --match-sharing` (native/match_sharing.cpp): per match, reads and writes outside its stack and object, RNG draws, allocator calls, and the words another match (or the day driver after one) wrote. First run, reference career (one country), seven days from 11 January 2002, 404 matches (49 from the day driver 0x101cb9d0, 355 quick ones built by construct/set_up, the simulated-statistics path):
  - RNG: matches make 17.8M of the week's 18.9M draws; a full match 580-680K, a quick one about 20K. One cursor, so each match starts where the previous stopped.
  - Game data a match reads that another match wrote directly: 2,999 distinct words in the week, 18 (writer PC, reader PC) pairs (0x10738b60-0x10738e0c, 0x10186cd0-0x10186dc8, 0x103af2b4 -> 0x1020e470/0x1020dd74, 0x103b19a4).
  - Memory a match overwrites without reading what another left: 4.27M words (temporary blocks reused: per-thread scratch, no dependence).
  - Allocator: 25,643 calls inside matches (1,150-1,460 per full match, 13 per quick one); 5,459 words of heap bookkeeping flow from match to match.
  - What the day driver wrote after one match and the next read: 69,107 words. The measurement cannot tell the next match's own set-up from results of the previous one; that needs the writes traced back to their inputs.
- [x] Second pass (same capture): the tag "written after a match" now covers all code between matches of the same game day (the day changes at the date write; the quick matches' caller is not the day driver), and each heap word carries the match after which its block was allocated (C facades malloc/realloc/calloc; 45,605 dated blocks, none unsized). PCs named with `tools/game_inventory.py` (script: `.local/tools/sharing_names.py`). Read by a match, in memory older than the previous match:
  - Written by code between matches: 462,694 words. 430,575 of them VIRTUAL_STAFF.CPP -> MATCH_MAN / FORMATION / MATCH_PL / DATABASE / NATIONAL_TEAMS: the generated squads of the quick matches, rebuilt in the same long-lived buffers before each match (reading: set-up in shared scratch; not checked that nothing in it comes from the previous match). The rest, about 11,000 words, is shared game state: INJURY.CPP -> INJURY.CPP 3,447; GAME.CPP -> MATCH_MAN/MATCH_ENG/MATCH_PL 2,397; PLAYER_STATS.CPP -> MATCH_ENG/MATCH_MAN/PLAYER_STATS 2,377; TRAINING_MANAGER.CPP -> match code 899; DATABASE.CPP -> match code about 900; MATCH_DAY.CPP 394; TACTICS 276; WEATHER 142.
  - Written directly by another match: 1,650 words: TACTICS.CPP 0x103af130 -> MATCH_MAN.CPP 0x1020d7d0 (754), the list routines at 0x10738b20/0x10738d10/0x10738e00 (about 600, inventory files them under NETWORK.CPP), INJURY.CPP 0x10186cd0 (about 250).
  - In blocks allocated after the previous match (the next match's own set-up): 70,995 words through code between matches, 1,349 direct. Scratch overwritten unread: 4.27M words, all but 2,387 in such blocks (those: MATCH_EVENTS.CPP 0x101fef60 1,408 and DATE.CPP 0x10718130 696, static buffers).
- [x] Routines behind the shared state read (four Sonnet readers over the rewrites and the listing, 2026-11-24; spot-checked: `record_result` and its call at match_eng_advance_loop.cpp:396, the candidates loop of match_man_match_pick.cpp, `draw_sample` in injury_unit_status_update.cpp, the training catch-up call in actor_construction.cpp:65, the two `srand` calls of 0x10430bc0, `result_decides_title`). What two matches of different clubs on one day share:
  - **Real dependencies.** (1) The match RNG's one cursor. (2) The formation results table (TACTICS 0x103af130 `record_result`, called at full time inside the engine's advance for matches with no human club): one global record per formation, read by the AI's formation choice of every later match (MATCH_MAN 0x1020d7d0); the measurement shows it, 35K words a week. (3) `result_decides_title` (0x104a26b0, from the engine's lineup balance, rounds_played >= 24 only) reads the league's points after earlier results of the day; whether its message changes play is not confirmed.
  - **RNG drawn during set-up or post-match, outside the engine's loop:** training catch-up per player (0x103d0990, from actor construction), the first injury-status query of a person each day (0x10187a40), the generated squads (one game draw per side, then `srand`/`rand` of the C runtime), attendance (0x104b0b90), contract review after the match (0x1007c4e0), ratings with morale (0x101f9470 -> 0x100d3570).
  - **Shared containers a match only adds its own clubs' entries to (mergeable in the original order):** the day's contact-note list (INJURY manager+0x28, the generic list of 0x10738b20/0x10738d10/0x10738e00, which is the utility-object list and not NETWORK.CPP; its cursor lives in the header) and the injury record slots, the season-record pool of PLAYER_STATS (first free slot, grows by 100), COMP_STATS rows with their lazy re-sort before a lookup, the referee table, the fixture list, news.
  - **One buffer for all:** the generated squad of AI-against-AI matches (slot -2, rebuilt whole per match), the C runtime's `rand` state, the sort's context globals, the list cursor, static scratch (MATCH_EVENTS, DATE, FIX_MAN), the allocator.
  - **Not a dependency:** what GAME 0x1011c330 and the day routine write (the daily pass, once, before the quick matches; identical for every match of the day), DATABASE 0x100c2800/0x100d3570 from it, and post-match updates of the two clubs' own players and contracts (a club plays once a day).
  - Not confirmed: that no person appears in two matches of one day; the writers of the injury club-check cache; what TACTICS 0x103b1960 reads of a block copy; the meaning of the byte tested at 0x101197cc; anything on a 26-country career.
- [x] Time share of the play phase (2026-11-24): `sample` at 1 ms over the same week of the multi-league career in the driven game, unobserved, on holiday (118 s for seven game days; plain build, no PGO profile). Game thread, 84,588 samples, inclusive: `match_eng::advance` 32.2% (the play phase), all match-engine entries 41.4% (set-up of matches 8.9% of the thread), SHORTLIST_MANAGER entries 37.2%, waiting 11.0%. So a parallel play phase removes at most 32% of the week on this career (about 36% of the busy time), and the daily shortlist work is the larger block. One run; the share on match days alone was not separated. Script: `.local/tools/sample_inclusive.py`.
### Parallel play phase: approved, to become the default (Victor, 2026-11-24)

Victor first approved it as an option, then the same day as the default ("vamos trocar para processamento paralelo como default"), with a backup: tag `sequential-reference-2026-11-24` (pushed) and the original order kept in the code as a mode of "Definições do Jogo", which the equivalence checks use and which stays identical to the original. The default flips to parallel only after step 6 passes. He cited Tapani's Windows patches as precedent; not verified here that they run matches on several threads. With it on, scores differ from the original for the same save (his decision, after the explanation of what that means). Finish line of the first version: with the option on, the full matches the day driver plays (178 of 223 in the measured week) run their play phase on several threads; with it off, every existing check is unchanged; and a statistical comparison of the two modes over simulated seasons shows no shift beyond noise.

- [x] Where blocks allocated during the play phase are freed (reference week, `--match-sharing`): 10,550 blocks, 10,331 freed inside the same advance call, 219 by code outside matches (8 and 16 bytes: the contact-note list's nodes and rows), none by another match, and no block born elsewhere is freed inside advance. So the play phase can allocate from a private scratch arena, and the contact notes are the only blocks to hand over.
- [x] 1a. A second execution context over the same guest memory (`GuestWorker`, native/guest_worker.cpp; `Memory::share` makes a State's memory a view of another's bytes). Check: `cm-world-replay <capture> --advance-on-worker --state-digest` runs the 449 advance calls of the reference week on the worker's State and thread, the caller waiting, on the caller's guest stack: same digest of memory and registers as the run in line (d39c51f9029e1c12), RNG writes checked by the replay as usual; a flipped byte changes the digest. Instruction counts differ (the probe changes how calls are charged; a diagnostic).
- [x] 1b. The worker's own guest stack (1 MiB per index from 0x71000000), its scratch heap (`GuestScratch`, native/guest_scratch.cpp: 16 MiB per index from 0x74000000, mapped whole, one pool context of the original allocator inside; the allocator's three core routines switch pool for a worker's calls and for blocks of a scratch range), main's configuration copied at each call (`copy_configuration`), and hardware bounds (a fault on the worker's thread reports the worker's context; not exercised by a deliberate fault). Evidence, reference week:
  - `--worker-stack` (own stack, game's heap): all 449 advance calls, the replay's RNG check passes, same instruction count as on the caller's stack, also under `--timing` (hardware bounds). Outside the stacks one word of the end state differs from the run in line: 0x22200474 holds 0x03140000 in line and 0x0314000e on the worker's stack, a 16-bit field some routine copies from stack bytes it never wrote. Not traced to its reader; it is the stack-leftover class step 6 has to judge.
  - `--worker-heap` (own stack and scratch heap) cannot be judged by a session replay: the replay applies the recorded host block records of the original run, so once the match's allocations leave the game's pool the pool and the records drift apart (the run stops in the game's allocator after the 8th call, arena 0x22cd8760). Those 8 calls ran their allocations in the scratch pool without error (one 64 KiB arena). The scratch heap gets its real check in the live game, with step 2.
  - Static mutable host state reachable from the play phase (audit by object symbols of the match, actor, ball, tactics, injury and runtime-core files, source read at each hit): nothing plain on the production path; atomics and thread-locals only (`active_scores` in match_eng_tactics_a_queue.cpp and the cached exception counter are per thread, sound while a call stays on one thread). Diagnostic switches are process-wide and would race: `match_eng_declining`, `match_man_declining`, match_pl's `declining`, `tactics_declining`, `injury_unit_declining` (flipped by `run_original_body`), `dispatch_probe`, `routine_checker`, the match PC profile, the guest profiler, the stack audit's bulk reader. So original/rewrite comparisons, profiles and audits run in original order only (the rule already), and the live `sharing` request must refuse while workers run. Shared boundary observers are sound only one call at a time.
  - Left for step 2: per-call cost of the worker hand-off (copies of registers, block records without a scratch heap, the diagnostics), which a pool of workers should set up once per day.
- [ ] `modern_allocator_equivalence` fails before this work too: "access-prefix fault 0/19 PC expected=0x107743e0 actual=0x107743ec" (initialize_block; looks like the stale fault-PC expectation of block accounting, as stdlib_core had). The `match_engine_*` tests are Not Run since `.local` was rebuilt (their captures are gone).
- [x] 2. The day driver 0x101cb9d0 in C++ (native/match_day_driver.cpp, written from the listing; hook through tools/match_day_driver_audit.py), with three orders (`MatchDayOrder`, for now from `CM_MATCH_DAY_ORDER`): `original` declines to the generated routine (the default and the reference), `in_order` runs the C++ match by match, `phases` sets up every match of a stretch of the day, plays them, then runs the post-match work in fixture order (a stretch ends at a fixture of a human manager's club, which restarts the day through 0x101cd5c0, and at the end of the list).
  - `in_order` on the reference week: same digest of memory, stacks included, and registers as the generated routine (d39c51f9029e1c12), every replay check passing; a first version with wrong loop counters in r22/r23 was caught at the first import. The week enters the driver 21 times: 44 matches set up and played, 12 result lines (competition form without penalties), 49 results filed, the screen pump 49 times. Not reached there: fixtures a human manager plays or watches (part 1), the restart for a human club, result lines with penalties or without a competition, the notification of a human club, the redraw, the out-of-memory reports.
  - `phases` in the live game (multi-league career on holiday, 24 August to 1 September 2001, one thread, the game's own RNG): the week runs to the end, nothing in the log. Results not compared with anything: the order of draws differs by design, and the comparison is step 6.
  - What `phases` still does on one thread and in the game's heap: step 3 moves the play to workers.
- [x] 3. The play phase on workers (`CM_MATCH_DAY_ORDER=parallel`, `CM_MATCH_WORKERS=N`; native/match_play.cpp, the driver's `play_on_workers`). Measured first (`--match-sharing`, new sections "play conflicts" and "small data"; `.local/tools/play_conflicts.py` names the routines): what the play phases of two matches of one game day both touch outside their stack, their match object, the blocks their own match allocated, the RNG and the allocator. Reference week (44 full matches of the day driver among 404): 210M such accesses, and only these conflicts:
  - the formation results table: TACTICS 0x103af130 `record_result` (once per match, at full time, match_eng_advance_loop.cpp:396) writes it, MATCH_MAN 0x1020d7d0 reads it during play (108 words read, 77 written by two plays);
  - the contact-note list of the injury manager (+0x28): INJURY 0x10186cd0 `note_entry` (from match_eng_contact_injury.cpp:35) through the list routines 0x10738d10/0x10738e00 (16-byte nodes; 23 + 8 words);
  - static scratch: DATE 0x10717b20, 0x10718130, 0x10717dd0 at 0x1098dba8-0x1098dbc4 (TOC cells -0x3fc0, -0x3fbc and neighbours), MATCH_ENG 0x101d6a90 with MATCH_MAN 0x10211e70 at 0x1091e154 (cell -0x7b78), MATCH_ENG 0x101e4130/0x101d3c90 at 0x108b8180 and COMP_STATS 0x10459b50 at 0x108b8320 (both small data inside the TOC's own 64 KiB), INJURY 0x10186cd0's list cursor (2 words).
  - Small data (r2 - 0x8000 to r2 + 0x8000): a play writes 10 distinct words there (the two above), and code outside the play phases reads none of what a play wrote.
  - Not seen in that week, so not on the list yet: the referee record, the title check, a person in two matches. The live measurement on the multi-league career decides.
  Design, as built:
  - **A private TOC per worker.** The game reaches its RNG through four TOC cells (-0x7b90 salt cell, -0x7b8c pool start, -0x7b88 end cell, -0x7b84 cursor cell; the draw is inline in 167 files, always through r2), and its statics through TOC cells too. r2 is loaded from memory only by the 260 glue stubs (`lwz r2,4(r12)`; owner native/import_descriptor.cpp:29), native/callbacks.cpp:21 and the comparator glue; everything else restores its own r2 from its frame. So a worker runs with r2 on a copy of the TOC's 64 KiB (refreshed before each match), in which the salt and cursor cells point at the worker's own words (one stream per match, seeded from the game's cursor and salt at set-up and the fixture's index, so results do not depend on the number of threads) and the cells of the scratch statics point at private copies; the three TOC loads keep a worker's r2 when the vector names the game's TOC. The pool of 51,000 samples stays shared (read only; to confirm that no draw writes it).
  - **Deferred to the post-match phase, in fixture order:** `record_result` (its owner queues the call on a worker), and the contact notes (on a worker `note_entry` merges into a per-match list on the host with the same rule and returns the same bytes; the real list gets the entries afterwards). A stale entry for the same person in the real list would change the bytes returned during play: accepted, noted.
  - **Scratch heap** per worker (step 1b), which gets its live check here.
  - The main thread only waits while workers play: the event pump runs between stretches, never during one.
  - Live measurement on the multi-league career (25 August to 1 September 2001, original order, `sharing start`/`stop`) added to the list: the referee table (OFFICIALS_MANAGER 0x102d4590, the grade at the end of a match: 320 words two plays write) and the league's standings buffers (LEAGUE 0x1049eb30 sorting, the title check 0x104a26b0 with its copy of the standings, read by COMP 0x10452ed0 and LEAGUE 0x104a6440; small-data scratch at 0x108b833c/0x108b8340). Built for them: the grade is held back like the two others; `LeagueTurn` lets one play at a time into the sort and the title check (the standings do not change during a stretch, so the answer does not depend on the turn). Not measured again after the change: a diagnostic run with workers is not possible (the observer is one thread's).
  - Result, live, same career and week (236 to 244, eight game days, one run each, twice; the owner was playing on the machine): original 133.2 / 135.5 s, phases 136.4 s, parallel with 1 worker 171.1 (first round, taken as noise) / 135.4 s, parallel with 8 workers 102.3 / 101.3 s: about a quarter less, which is the measured ceiling for the day driver's full matches. No fault, nothing in the log. The scratch heap, the private TOC and the three held-back calls ran here for the first time.
  - Not verified: that two runs give the same results (the driven game is not reproducible run to run); the results themselves (step 6); a human manager's own match day in this order (the holiday career has none); a stale contact note for a player (the bytes `note_entry` returns during play would differ).
  - `tools/game_driver.py prepare` copies the player's own saves into the run, and the newest is the file dialog's first row: `.local/tools/live_order.sh` deletes all but the test career from the copy before loading (three earlier "runs" of this afternoon had loaded a copy of Victor's current career instead and measured nothing).
  - A fault of a guest access under hardware bounds prints the faulting thread's host frames when CM_AOT_FAULT_FRAMES is set.
  - After each play the worker's TOC copy is compared with the game's: the week with 8 workers reports three small-data words a play wrote (0x108b8180, 0x108b8320, 0x108b8340), the scratch the measurement had found, and no other. A play that ends with another r2 than its copy's throws.
  - Review (medium), left as stated limits: the game thread does not pump events while a stretch plays (at most 32 matches); `LeagueTurn` covers the two league routines the measurement saw a play enter, not every league routine; the three held-back routines return without the original's registers (their callers in the engine use none).
- [ ] 4. Per-context copies: list cursors, the sort's context globals, the C runtime's `rand` state, static scratch (MATCH_EVENTS, DATE, FIX_MAN). Quick matches and the human's match day stay sequential in the first version (their generated squads share one buffer).
- [x] 5. The row "Parallel Matches" ("Jogos em Paralelo") in Game Settings, after Debugging and New Screens (native/parallel_matches.cpp, the `SettingsToggle` mechanism), stored in `ParallelMatches.txt` beside `Presentation.plist`; on by default (Victor, 2026-11-24, after step 6). Off is the original's order (the generated day driver). `CM_MATCH_DAY_ORDER` in the environment wins over it, a session that records a capture runs in the original order, and checkers and replays, which never initialise the preference, stay in the original order. Checked in the driven game: the row shows, Off/On are saved on OK and read back, the default plays the holiday week in 100.4 s (parallel), the reference week's replay keeps its digest.
- [x] 6. Statistical validation. First comparison done (2026-11-24): the same eight game days of the multi-league career (25 August to 1 September 2001, on holiday) played eight times in each order in the driven game, every background match the driver finishes logged (`CM_MATCH_LOG`, `.local/tools/compare_results.py`, logs in `.local/logs/results`). `in_order` (the original's order, one thread) against `parallel` with 8 workers, 6,040 and 6,016 matches:
  - goals per match 2.738 ±0.024 against 2.718 ±0.024 (z -0.6); home goals 1.417 against 1.381 (z -1.4); away goals 1.321 against 1.337 (z +0.7);
  - home wins 40.2% against 39.6%, draws 22.9% against 23.5%, away wins 36.9% against 36.9% (|z| below 0.8);
  - goalless 7.7% against 7.9%, five goals or more 16.1% against 16.3%; penalty shoot-outs 1.29% against 1.63% (z +1.5);
  - the same 752 fixtures paired: total goals -0.019 ±0.031 (z -0.6), home minus away -0.050 ±0.030 (z -1.7);
  - the table of scores: chi-square 32.4 on 34 degrees of freedom.
  Nothing beyond noise at this sample size (a shift of 0.07 goals per match, or of 2 points in a result's share, would have shown). The largest of the differences, home advantage (z -1.7 paired) and shoot-outs (z +1.5), are the ones to watch with more data. `in_order` logged up to 5 more fixtures in some runs (752 to 757): matches that exist only after certain results, not looked into.
  Second comparison (2026-11-24, Victor: this much is enough, no whole seasons): the same week six times per order with more columns in the log (`.local/tools/compare_extra.py`, logs in `.local/logs/results2`), 4,519 and 4,512 matches, `in_order` against `parallel`:
  - the four counters of the match the referee's grade is made from (taken to be sendings-off and cautions; the names are not confirmed): counter a, both sides, 0.2005 against 0.2006 per match (z 0.0); counter b 1.733 against 1.696 (z -1.2); per side all within |z| 1;
  - contact notes a play adds (what becomes injuries after the match): 2.437 against 2.491 per match (z +0.9); matches with at least one, 65.1% against 65.3%;
  - each side's formation in the tactics object as the match ends: 45 distinct, chi-square 40.2 on 44 degrees of freedom; the eight most used within 0.6 points.
  Nothing beyond noise. With the first comparison this closes step 6 as Victor scoped it. Not compared: substitutions, ratings, whole seasons, and the formation results table's drift over many weeks (the held-back results reach it one stretch later).
- Open risks: the stack-leftover readers of the match engine (no stack audit for match replays yet); `result_decides_title`; a person in two matches of one day (not excluded).

- [x] Career with several leagues (created through the driven game, 2026-11-24: Arsenal, 2001/02; Brazil, England and Portugal full, Germany, Argentina, Spain, France, Netherlands, Italy as background; "Jogos de Fundo" in the game settings was "Não"; saves `.local/benchmarks/saves/Multi-Arsenal-14Jul2001.sav` and `...-Aug2001-holiday.sav`, the second on holiday at 25 August). Measured live in the driven game (automation requests `sharing start` / `sharing stop NAME`, report under `<run>/Automation/sharing/`), seven game days from 25 August 2001, 318 s under observation:
  - 1,792 matches: 223 full (178 from the day driver, 45 from the path of the human's own match day, sliced through 0x101ccdb0/0x101cd5c0), 1,569 quick (1,111 simulated statistics, 422 day driver, 36 others).
  - RNG: 185.4M draws in the week; full matches 138.8M (75%, about 620K each), quick ones 34.2M (18%), code outside matches 12.3M (7%).
  - Allocator: 348,132 calls inside matches (about 1,430 per full match).
  - Read by a match in memory older than the previous match, written by code between matches of the day: 2.22M words; 1.87M of them the generated squads (VIRTUAL_STAFF.CPP). Shared state behind the rest, largest first: INJURY 120K, GAME -> MATCH_MAN 75K, DATABASE 31K, MATCH_DAY 30K, PLAYER_STATS 21K, CONTRACT_MANAGER 15K, the sort over COMP_STATS/COMP 14K, MATCH_ENG -> MATCH_MAN 12K, TRAINING_MANAGER 4K.
  - Written directly by another match: 158K words in older memory (list routines 0x10738b20/0x10738d10 69K, TACTICS -> MATCH_MAN 33K, INJURY 29K, COMP_STATS through the sort 7K, TRAINING_MANAGER 10K, LEAGUE 1K) and 119K in blocks allocated after that match (the same list routines and INJURY: nodes a later match walks).
  - Scratch overwritten unread: 21.5M words in new blocks, 86K in old memory (FIX_MAN, MATCH_EVENTS, MATCH_PL, DATE, TACTICS buffers).
  - Two runs of the same week gave 1,791 and 1,792 matches: the driven game is not reproducible run to run (known), so the numbers are one sample.
- [x] In the app the dispatcher's probe is not asked on the in-place owner paths (the first live run attributed 26M of 183M draws): calls are now also recognised by the callee's prologue saving one of the 34 known return addresses (from the export's `bl` sites) in its caller's frame. The reference week's replay gives the same 404 matches either way.
- The November 24 sessions (`multi-week`, 20–28 August, and `ref-week`) need
  [`--legacy-session-ui`](docs/cpp-rewrites.md#november-24-sessions) for the recorded controls and holiday delay.
  The sidebar changed guest allocations before the fourth history read. Keep the original input and final-state checks.
- Limits of the original measurement: the capture's last screen did not replay at the time, so the report was printed on the way out and `--match-sharing` relaxes the register comparison; "written after a match" cannot tell set-up from carried results in old memory; module names are `tools/game_inventory.py`'s (the list routines show as NETWORK.CPP).

## `.local` rebuilt from scratch (2026-11-24)

Victor deleted `.local` whole. Rebuilt: Ghidra project from the original executable (SHA-1 a767c5b8), export (1,953,365 instructions), oracle, generation (1,922 pages, 0 missing), build of the app and `cm-world-replay` (6 minutes). `generated` and `build` are real directories under `.local/current`. Gone for good: every capture, the benchmark saves, timing baselines, the PGO profile (the build is plain until `tools/dev.sh pgo` runs on new captures: its training list names captures that no longer exist). New: `.local/benchmarks/world/ref-week` (session capture, reference career, seven days) and `saves/` copy.

- [ ] New captures for PGO training and for the replay-based checks (day, week, save-info, database, two match intervals), or point `tools/dev.sh pgo` at what exists.

## Background fixtures in the seven-day Continue

- [x] Profiled side tendencies on the January 11–18 replay. Of 73,840 calls, 1,118 sampled calls spent 97.6% inside the roster loop. Timed floating-point/rating publication and reload around external calls extrapolate to roughly 9 ms per week after subtracting the measured clock overhead. This estimate excludes other register/stack operations interleaved with the calculations.
- [x] Two separately seeded samples (551 and 584 calls) attributed 67.7% and 68.0% of total tendency time to the first three per-player rating sections, including their helpers, random draws, register traffic and arithmetic. The first section includes player-condition and role preparation.
- [x] Tested using C++ values for conversion results immediately available after their PowerPC stack writes (about 11 million reloads per week, estimated from the sample). The candidate preserved the original writes and observer path. Across eight alternating full-week pairs it won 4/8 on elapsed time and CPU (median paired improvements 0.41% and 0.007%). It won 3/6 within tendencies. Discarded. Strict replays matched final state and ordered RNG; corrupting a forwarded result caused a detected RNG divergence. The focused conversion/observer checks and 10,000 arithmetic sequences passed. Experimental source and measurements: `.local/tendency-week-intermediates/`.

- [x] Measured the current seven-day replay on the game worker. Immediate background matches dispatched 209,482 player actions; scheduled background matches dispatched 53,688. Together their action calls took 1.06 s inclusive in the diagnostic run. The simulated-statistics caller separately sent 355 matches through the minute-by-minute engine. Within minute-by-minute simulation across all callers, side tendencies accounted for 821 ms over 73,840 calls; the next largest timed child took 73 ms.
- [x] Tried the existing in-place owner dispatch at the action call site in an isolated build. Both strict replays matched ordered RNG writes and the final state. Over eight alternating pairs the candidate won three on elapsed time and one on CPU, with median paired regressions of 0.84% elapsed and 1.02% CPU. Discarded the candidate. Raw results and the exact experimental sources are in `.local/background-week-nov18/`.

## Zstandard replay snapshots

- [x] Verified streaming Zstandard level 1 and legacy snapshots, corruption detection and interrupted writes. The seven-day replay reached the same final state with both formats. Its snapshots shrank from 122,346,140 to 20,811,529 bytes. Across 11 runs per format, median load time for both snapshots was 62 ms raw and 103 ms compressed.

## Disk cleanup (Victor's request, 2026-11-23): 20 GB -> 53 GB free

Deleted with his go-ahead: the 29 stale captures of `.local/benchmarks/ui` (only `save-info` still replayed; the `ui_replay_*` and other tests over the deleted captures now lack their input and need new recordings), every `.local/performance` run except `bases`, `editor` and `club-interest-continue-base` (the source of `world/same-save-continue`), old work areas (`tendency-week-intermediates`, `season-databases`, `zstd-replay`, `tracy-analysis`, `background-week-nov18`, `match-phase-work`, `staff-profile`, `force-purchase-fix`), delivered modules' bulky evidence under `.local/rewrites`, and 13 checker binaries of the build (`tools/dev.sh build <target>` recreates one). `.local/rewrites/perf-frames` and the PGO baselines are gone too: timing baselines must be saved again before the next comparison.

## Now: speed is architecture, not remaining PowerPC (measured 2026-11-23)

- [x] `modern_stdlib_core_production` and `original_stdlib_core_profile` failed at the abs leaf 0x10775540 and at the division fault of 0x10775560 (2026-11-23). Both were stale expectations of native/stdlib_core_integration_checks.cpp, not production defects: abs/labs are leaves (INLINE_OWNER_MODULES), so `run_until` runs them through `run_leaf` without their hook (the owner's counters miss those calls by design, 075a855f of 2026-10-21); the check now enters the page's hook as the dispatcher does (`dispatch_page`) for leaf entries. A zero divisor stops the original inside the run charged at the divw (block accounting, dcf330fb), seven instructions ahead of the C++; the check pins that difference.

Host sampling (`sample`, 60 s) of the game thread during a week's Continue on the 26-country career (isolated copy, `tools/game_driver.py`; timing script `.local/performance/week_pairs.py`): the thread is 100% busy. Self time: game logic in C++ owners 49.6%, dispatch and call glue 16.6% (`dispatch_until`, `run_leaf`, `Cpu::call`, `try_modern_*`, dispatch scopes), the memory write observer 10.5%, system libraries 8.1%, guest stack frames (`guest::Frame`) 7.2%, sort/search 4.2%, generated pages 3.9%. By subsystem in that minute: match engine about 30%, daily contracts with club interest about 18%, shortlist approach targets about 12%.

- [x] Write observer: the HD drawing layer is the session's `Memory::observer` and every guest store called `report_write` out of line; the interval test is now inline (about 10% of the week, measured).
- [x] Profile-guided optimisation (2026-11-23): `tools/dev.sh pgo` trains on the day, week, save-info, database and two match captures; `tools/dev.sh build` uses `.local/current/pgo/cm.profdata` when its marker names the compiler. Day -11.7%, week -15.0%, matches about -18% (5 of 5 pairs each), identical instruction counts and end states. Refresh the profile after large rewrites (about 30 minutes). Open: weight the training inputs (a day+week-only profile gave day -15.9% but matches only -6.4%); the all-in-one `pgo` command and a build with no profile were not exercised end to end; ThinLTO not tried.
- [ ] Call glue in the hottest chains (match_eng/match_pl, contract_manager -> shortlist_manager, shortlist `Program::call`/`call_rewritten`): direct C++ calls instead of the dispatcher, no `guest::Frame` where the stack audit shows no reader.
  - Comparator glue (2026-11-23, uncommitted): qsort/bsearch call 0x10781320 45.2M times a season day, 39.4M into PLAYER_STATS' relation order and SHORTLIST_MANAGER's comparators; `call_glue_directly` (native/comparator_glue.cpp) runs the glue and asks the comparator's owner without the dispatcher. After review fixes (owner asked every call, no typed table): day -2.36% median pair (5/5), A/A -0.07%; instruction counts unchanged, strict replays and both pair sweeps MATCH. A typed comparator cache gave -3.3% but bypassed the owner's per-call choice; it would need the owners to export their comparator. Not run: `--stack-audit`.
  - Remaining Frame cost on the day: `Frame::Frame` 6.5%, `leave` 2.5%, `uncaught_exceptions` 2.8% (both calls per frame), `GuestNativeScope` 1.1%.
  - Frame (2026-11-23, uncommitted): about 105M frames a season day (native-scope census; top 0x100cab10 9.0M, 0x100ce0a0 5.5M, 0x100ce250 5.4M, 0x1014c2e0 5.4M, 0x101d3c90 5.1M). (1) The unwinding test reads the thread's libc++abi `__cxa_eh_globals` count in place, looked up once per thread, after a once-per-process self-check (one throw/catch, about 5-13 us) proves the field tracks `std::uncaught_exceptions()`; otherwise every frame calls `std::uncaught_exceptions()` (tested by forcing it): day -2.17% median (5/5, second set; first set under load -2.70%, 5/5), week -1.49% median over 10 pairs (7/10). (2) The constructor is inline at each site, so the save layout folds: day -1.10% (5/5), week -1.28% (5/5) against (1). Both against HEAD: day -3.76% (5/5), week -3.03% (5/5). Instruction counts, strict replays, both stack audits (byte-identical listings) and 8 module pair sweeps unchanged. Tried and reverted: inline `GuestNativeScope` ctor/dtor, day 0.00% (2/5); patch in `.local/rewrites/perf-frames/inline-native-scope.patch`.
  - Found while testing it: `native_memory_bounds` expected no callback for an empty write interval, stale since 16d2078a (empty counts as unrestricted); expectation fixed. Known red, same on the HEAD binary: 49 replay-based contract_manager/shortlist checks (first divergence at an import's r20 on ui/tactics-continue and ui/contract-offer, or a heap difference). `modern_utility_object_transfer` fails at 0x10738b20 jump, r0 0x7f.. vs 0x10.., identically with HEAD's guest_abi.hpp (checker rebuilt at HEAD): pre-existing.
  - A no-frame path for routines whose frame no reader reads is not started: the stack audit attributes a store to `s.pc`, which for C++ owners called in place is the caller's PC, so "no reader" cannot yet be proved per routine; and the guest exception runtime/longjmp walk live frames (not stale reads, so the audit does not list them).
- [ ] `__ulock_wait` (1,785 samples) and `__cxa_get_globals_fast` (442) on the game thread: find the lock and the exception-state lookups.
- [ ] Then native data per type (decided 2026-11-06): the larger work.
- A week's Continue is not reproducible run to run in the driven copy (it stops on day 357, 360 or 361): compare runs that reach the same day, or find the time-dependent input.

## Now: the text drawing floor (Victor's pick, 2026-11-22)

- [ ] **HD drawing regression (Victor, 2026-11-23): fixed 2026-11-23 by passing the points, awaiting Victor's eye.** The host's HD layer observes or patches instructions inside rewritten routines (`tools/native_drawing_audit.py`, `tools/adaptive_gui_audit.py`, the profiler's markers); a C++ replacement that skips them loses HD text and the adaptive bottom bar. Now: `tools/host_observed.py` lists every address where the host runs code; the audits of FONT.CPP, graph_carbon.cpp, the font engine and the assertion helpers refuse a routed entry holding one that `HANDLED_POINTS` does not list for it, and a routed entry that calls a host-observed entry `HANDLED_CALLS` does not list (`tools/test_host_observed.py` removes each listing in turn and flips drafts). The seven drafts are routed again: the C++ passes `native_drawing_boundary` at 0x1074fb58, 0x107500b4, 0x107500e8 (and the outline recursion's entry), 0x10750740, 0x107509f0 (and the string width's entry call of the cache) and calls the adaptive hook (`loaded` in graph_carbon_detail.hpp) at the 21 instructions of the message panel, ellipse and assertion box. The checkers' boundary logs (`native/native_drawing_log.hpp`) compare what the observer reads at each point, and `graph_carbon_adaptive` (CM_GUI_CANVAS=1280x800) the hook's questions and answers on a wider canvas. Open: the screen itself (Victor's eye); the font engine's checker has no boundary log (0x107620d0 is reached by one `c.call`, pinned in test_host_observed); other modules' routed owners hold host points too (list in the 2026-11-23 report: DISPLAY.CPP's adaptive `li`s, the exception runtime's, allocator 0x10774c24, formatted_output 0x10779ed8, league_base 0x104a8518, cup_base 0x10482ca0, human_manager, match_engine: `python3 tools/host_observed.py scan <inventory.json>`), unreviewed here.

Every finished module still reaches the same generated code through the game's assertion box (0x10739890 -> 0x10768810 / 0x10769b60): the font engine and the drawing layer. Rewriting it is what lets a module run with no PowerPC under it. `.local/inventory/2026-11-22/floor.json` lists the closure from DATE.CPP followed through C++ owners (234 routines, 42,798 instructions; the inventory report counts 154 / 22,259 without them). The font engine is rewritten, not replaced by Core Text (decided 2026-11-06).

- [x] Font engine: delivered 2026-11-23, 263 of 263 routines in production (`tools/font_engine_audit.py`, `COMPLETE`; brief `.local/rewrites/font_engine/brief.md`). Open, none blocking:
  - `font_engine_equivalence` takes about 20 minutes: move sweeps behind `CM_FONT_ENGINE_EXHAUSTIVE`.
  - `tools/register_contract.py --after` follows registers only to the direct caller's return and treats every `bl` as writing r4-r10: twenty exemptions fell in review. Fix the tool or stop using it for exemptions.
  - Settled 2026-11-23: the callback FONT.CPP calls at 0x1074f9d0 is 0 or 0x1076ca20, which reads r3 only, so the r4-r8 exemption of 0x10755930 stands (pinned in tools/test_font_cpp_audit.py).
  - Dead stack under non-leaver callees (the byte move in 0x10754990, the allocator in the hint handle's constructor and 0x10754cd0) holds the caller's registers, not the original's: free under the per-reader contract, no reader known.
  - A case that enters an inner routine directly runs with the jump buffer an earlier API call left: a mutated run that raises resumes on a dead frame. The direct renderer cases poison the buffer; do the same where it shows up.
  - Unreproduced: one t2ktt_head run showed a leaver-log difference (byte 0x600e0023, original 0x88, rewrite 0x8c) while other agents were rebuilding the checker; later runs were clean.
  - The call trace pairs only the first 32 cases of an entry: rare-site cases must come first, or lift the limit.
  - The fixed-point helpers carry r4-r8 through each call for generated callers (`Leftovers`); drop that once every caller is C++.
  - `tools/game_inventory.py` turns a `MODULES` key into `<KEY>.CPP`: its next report will show AUTOGRID.CPP beside AUTOGRID.C.
- [x] FONT.CPP: delivered 2026-11-23, 19 of 19 routines in production (`tools/font_cpp_audit.py`). Open, none blocking: FONT.CPP calls the engine and its own routines through `c.call` (the checker's original side runs the engine generated, and typed engine calls leave r4-r8 differently): convert to direct calls when the checker can run both sides typed; the pilot's wrappers 0x10750a00..0x10750b60 do not hold r26-r31 as the original does at the builder call (dead stack only); `toc::bold_style`/`italic_style` in `font_cpp_detail.hpp` are misnamed (outline and advances functions); no capture reaches the font file and loader routines (startup captures `launch-*` are stale: re-record one).
- [x] graph_carbon.cpp (`tools/graph_carbon_audit.py`; brief `.local/rewrites/graph_carbon/brief.md`): delivered 2026-11-23, 54 of 54 owned entries in production (`COMPLETE = True`; 0x1076ea20 stays with engine_initialization). Open, none blocking:
  - The message panel's profiling markers: `PROFILE_BOUNDARIES` entries are kept out of the in-place owner table, the page emits the entry marker and the C++ the two interior ones; the checker cannot observe them (no Tracy build).
  - The box's callees, the text box's and the panel's are `c.call`ed (the checker's original side runs them generated); the in-place owners (printf, the list object's constructor and destructor) are not in the call trace.
  - No capture reaches the assertion box, the window/surface/cursor creation, the `.rgm` files, the fade table (0x10769460), 0x107697c0, 0x1076a8f0, 0x107698d0 or 0x10769920: cases only. The pump is answered in the box cases (no Toolbox imports of its own).
  - Of the floor's 44 unattributed routines: 17 are font engine (done), 3 graph_carbon's inline instances, 1 UTILS (0x107390e0), 9 single-module helpers, 14 shared library/inline with no owner.
  - Same masks file for `font_cpp_equivalence` and `font_engine_equivalence` if they lack one.
- [x] The path splitter 0x10739890 (called at every assertion site to split the file name; 170 instructions, 6,486 callers) and the C assertion reporter 0x107755c0 (15): the tiny module `assertion` (`tools/assertion_audit.py`), delivered 2026-11-23. They were the last generated code under 18 modules.
- Inventory 2026-11-23 (`.local/inventory/2026-11-23b/report.md`): 23 modules now run with no PowerPC under them: CASH, CUP_STAGE, DATE, MATCH_EVENTS, NETWORK, SIPRINT, BACKGROUND, SEARCH_SCREENS, QSORT4X and the font engine's 14 units. Next smallest: MATCH_OFFICIAL (1 routine, 350 instructions), rb_ireland and rb_northern_ireland (1 each, in INDEX.CPP, 28,085), AWARD_SHORTLIST, HALL_OF_FAME, SETUP, STAFF_CONTRACTS (2 each).
- [x] LANGLIB.CPP. The audit resolved 15 entries, including the comparison callback. All 15 now use direct C++.
- [ ] The 44 unattributed routines (2,750) and the single routines of other modules in the closure: find why the closure reaches them.
- Other candidates by weight, from `.local/inventory/2026-11-22/report.md`: GAME.CPP (27 routines, 38,933 instructions, 195 of the day's 335 generated samples; needs Victor's go-ahead for the cost), MENUBAR.CPP 9,939, VIRTUAL_STAFF.CPP 2,378, TRAINING_MANAGER.CPP 6,282, KEY_NATION.CPP 3,276, WEATHER.CPP 3,246.

## PLAYER_REGEN.CPP: delivered 2026-11-22 (47 of 47 in production)

Retirements and newgen players and staff: 47 entries, 0x102d8230..0x102eb6f8, 19,660 instructions, all handwritten C++ in production (`tools/player_regen_audit.py`; `cm-player-regen-checks`; the record is in the commits and `docs/cpp-rewrites.md`).

- [ ] Callees outside the module go through `invoke` (`c.call` at the original return address) even when they are C++: equal results, but not the direct typed calls the port wants. Convert, or decide to keep.
- [ ] `player_regen_equivalence` takes 46 minutes, 35 of them the cases of newgen_staff. Move its random sweep behind an option like the later blocks' (`CM_NEWGEN_PLAYER_FULL`, `CM_REGEN_PENDING_FULL`, `CM_RETIREMENT_FULL`) if the time gets in the way.
- Limits: the seven neighbours 0x102d5b30..0x102d8224 stay without a proven owner (for whoever audits OFFICIALS/the player-config loader). No capture reaches newgen_staff 0x102e27e0, the retirement decisions or the lifecycle entries: cases and line-by-line reviews only, no stack audit. The exemptions in `player_regen_volatile_free.inc` rest on `tools/register_contract.py`, which treats every `bl` as writing r4-r10; four were removed after reviews followed the callers by hand (`.local/rewrites/player_regen/pending/leftover_flow.py` does it properly for one start address).

## COMP_UTIL.CPP: delivered 2026-11-21 (35 of 35 in production)

Record in the commits and `docs/cpp-rewrites.md` ("COMP_UTIL.CPP: competition utilities"). What stays open:

- [ ] Captures reach 6 of the 35 entries; the rest rests on fixtures, with no stack audit. A capture that publishes cup result news (0x10464d00) and fixture-round news would close that. Victor's to record, if he wants it.
- [ ] The round_text cases answer the news appenders 0x1074b830 / 0x1074bab0; the result_headline cases run them for real against a scratch item and the round_text cases could do the same.
- [ ] The code-review skill returned nothing three times on 2026-11-21 (six seconds, no file read); this module's reviews ran as plain Sonnet agents with the reference paths. Check the skill before relying on it again.
- [ ] `season-day` pairs need `CM_ENGLISH_RULES_ORIGINAL=1` (STALE without it, a known issue older than this module).

## Deferred: 2000/01 league structures (Victor, 2026-11-20: after the recompilation)

A New Game on the 2000/01 database raises the original's error boxes while the career is set up, one per competition whose 2001/02 code does not fit the 2000/01 data (seen on screen: `BEL_THIRD.CPP 81`, then `cro_a1.cpp 87`). Only England was adapted to the edition so far. Finish line: a 2000/01 New Game with every selectable country sets up every competition with no error box. The reference for each league's 2000/01 format is the CM 00/01 3.89 Windows executable already in `.local/season-databases/cm00_389.exe` (as for England).

- [x] List every dialog, headless: `tools/check_season_databases.py <checker> <program> <game> --survey-2000` runs the new-world routine from its staff-record stage through the competition dispatcher with everything selected and prints each dialog with its caller (about a minute; fixture insertion stubbed). 14 dialogs: Belgium `BEL_THIRD 81`; Croatia `cro_a1 87`, `cro_a2a 87`, `cro_a2b 87`; France `FRA_FIRST 108`, `FRA_CUP 76`; Germany `GER_REGIONAL 81`; Japan `JAP_J2 77`, `JAP_J_CUP 69`; Portugal `POR_SECOND_B 78`; Spain `SPA_SECOND_B 79`; Sweden `SWE_SECOND 646`; and two under the global competitions, `COMP_STATS 1664` and `asia_super_cup 201`, which the real game did not show first and may be artefacts of the skipped stages. Read so far: Belgium wants 16 clubs in one Third Division and the 2000/01 data has two groups of 16 (A and B) and none in the single one; Croatia's first division wants 16 and has 12. The run ends after the dispatcher in a later stage (unmapped read at 0x5cc): dialogs after that point are not listed.
- Deferred (Victor, 2026-11-20): the leagues that fail are still generated PowerPC, so each real 2000/01 format would be a set of hooks now and a few rows of data once the league is rewritten. The competition editor's further work waits with it. When the league modules come up for rewriting, take these eight countries first.
- Croatia, A1 pilot resumed: the 3.89 edition selects 12 clubs, 22 opening rounds, then two six-team groups with ten further rounds. The table carries all points; the position at match 22 fixes group membership. A2 now uses the national division definition, 18 clubs in a double round robin, two promoted, five relegated and five replacements. The two regional A2s remain specific to the later bases. The port registers A1, A2 and the domestic cup for the 2000/01 Croatia pilot. The domestic cup now chooses its 48 entrants and builds its six rounds in native C++ by edition. In 3.89 it shares the original lower-division ranking and draw with the five promotions to A2. The official Super Cup is a future season change, first effective when a career reaches July 2002. Reference notes are private in `.local/rewrites/season-2000/croatia.md`. Method for the other seven: the 00/01 game executable is `.local/season-databases/cm0001-sections/0` (`cm00_389.exe` is only the installer), virtual address = file offset + 0x400000; start from the strcmp dispatcher that names the divisions (Mac 0x1015d900, x86 0x5db5a0); about 40 minutes a country.
- [x] Drive the Croatian Cup from one checked-in authoring file. Validate entrants, bracket progression, edition bindings, seeds and nearest-weekday calendar dates at build time. Verify the resolved 3.89 and Mac profiles with the independent game checks.
- [ ] Deferred: pass stable pack IDs and revisions through the catalog and career save for authored seasons. Acceptance: a small, independently researched 2003/04 pack reuses native policies, loads through New Game and reopens the same rules on save/load. See [season competition rules](docs/season-competition-rules-plan.md).
- [x] Replaced Croatian Cup construction (0x106bf0f0), destruction (0x106bf3d0) and season transition (0x106bfbe0) with native C++. The production page retains just six ABI entries for the module. Only the database checker links its original instruction bodies. The differential fixture checks save restoration, season rollover, partial construction, allocation and release order, RNG, full round records and the appended competition history.
- [x] Validated the Croatian pilot in a private 2000/01 career (Croatia Zagreb, Croatian start date). The current build reached manager creation past the earlier simulated-stats media fault and `NATION_AWARDS.CPP 737` dialog. The A1 calendar opened on 29 July with 12 clubs, A2 on 26 August with 18 clubs, and the Cup on 13 August with 48 entrants. On 28 August the game had recorded 30 A1 matches, 9 A2 matches and all 16 first-round Cup results. Saved, restarted the application, and reopened on the same date. The league calendars and per-club matches and points, Cup calendar, entrants and first-round scores matched before and after loading. All seven focused tests passed (`database_season_2000_croatian*`, `croatian_cup_*`, `simulated_stats_equivalence`, `original_day_advance_arithmetic`).
- [x] Verify the Croatian Super Cup's football rules for a historical career. The proposed 1999, 2000 and 2001 editions were never played. The first official edition was played on 20 July 2002. From that season, use one match with the league champion hosting the cup winner seven days before the first league round. A domestic double leaves the edition without a fixture or trophy. The 2002 match used golden goal. [HNL history](https://hnl.hr/news/11213/superkup-najavio-sjajnu-novu-nogometnu-sezonu/) · [Dinamo match record](https://gnkdinamo.hr/en/timeline/664).
- [x] Mapped the Croatian Super Cup definition and scheduling boundaries. SI 3.9.68 resolves definition 197. A focused 2002/03 run confirmed that the Mac constructor leaves it unscheduled and opens A1 on 27 July. The packed history supplies the 2001/02 qualifiers, NK Zagreb and Dinamo Zagreb.
- [x] Add the Croatian Super Cup to opt-in Historical rules. The focused SI 3.9.68 fixture schedules NK Zagreb vs Dinamo Zagreb on 20 July 2002, restores the native cup member with the switch off, records both final places after a golden-goal result and exercises annual qualification, including a domestic double. The [rules plan](docs/season-competition-rules-plan.md#croatian-super-cup) records the season boundary and winner sources.
- [ ] Per competition on the list: the condition that fails, what 3.89 does, the edition rule that adapts it.

## Now: competition editor, stage 1 (Victor, 2026-11-19)

Victor's shape for it (2026-11-19): **a separate editor, as Football Manager's, opened from the start screen, saving into a custom database**; competitions only for now, almost everything later. Inside a career the user may change rules too, **choosing the future season from which they apply**. Stage 1 edits the plain values listed in `docs/season-competition-rules-plan.md` ("the editable values"); structure (clubs, stages, calendar) is stage 2, after COMP_UTIL.CPP.

- [x] Field map: confirmed values, when an edit takes effect, what the save carries, the apply points (rules plan; working notes in `.local/rewrites/editor/fields.md`).
- [x] Parameter registry and extraction (`native/competition_values.*`, `cm-competition-values`): each editable value is one declared row (id, record kind, offset, range, when an edit takes effect); reading a world, writing and parsing TOML all iterate it. On the 2001/02 reference world: 261 leagues and 90 cups (stage objects included).
- [x] Original values, taken at the apply point (`native/competition_defaults.*`): the game records each league and cup as its setup is reached in a career started in that session on a recognised database (no `set` rule, no test preset, no entry for it), once per competition, into `Competition Defaults/<edition>.toml` in the writable folder. The editor lists what was recorded, so a competition appears after the first New Game whose world builds it. Still open from the extraction: 16 cup rounds with 0 legs; the round's days between legs (+0x24) is only LIKELY and was left out.
- [x] Custom database and apply points (`native/competition_overrides.*`, `cm-competition-overrides-checks`): a TOML file with only the changed values (UTF-8, `[kind.key.from.SEASON]` for a later first season), validated by the registry; the save member carries the resolved entries as `value` lines; applied at the entry of league `set_up` and of the cup tree, and read by `governing_body`. No entry: no guest write (paired replays MATCH). Chosen by `CM_CUSTOM_DATABASE=<path>` until the editor exists. Limits are in the rules plan ("Competition overrides").
- [ ] Open from that delivery: no capture reloads a career with entries (load order of the member against competitions and fixtures is read from the loader's call order only); whether New Game always indexes a database after a load in the same session (if not, the custom database is refused with a log line, never misapplied); a non-stock or translated `eng.lng` is an unrecognised release and refuses custom databases; `apply_now` exists for the in-career screen and nothing calls it yet.
- [x] The editor, inside the game's interface (Victor, 2026-11-20: not a macOS window, and no New Game to fill it): `native/competition_editor_screen.cpp` over `competition_editor_document.*`. A button on the start screen opens it; base season, database, nation filter, paged competitions, steppers for each value; every change saved at once to `Custom Databases/custom-N.toml`; "use for new careers" on the same row. Complete values per base season come from `<support>/Competition Bases/` (installed from `.local/competition-bases`, generated by a New Game with every nation in an isolated copy). Texts in the game's eleven languages.
- Not pending (Victor, 2026-11-20: his own QA): complete bases for 2002/03 and 2000/01. As found on 2026-11-20: only 2001/02 was generated (275 competitions). On those two the editor shows what a New Game recorded. A New Game on the 2002/03 database in the isolated copy stalled twice, both times redrawing without reaching an event boundary, so the automation channel could not look or click: with all 26 nations the game thread sat in `database::generate_extra_staff` -> `refuse_more_people` (the original's "no more people" message); with seven nations and their extra divisions it set up 15 competitions (up to Argentina's second division) and then sat in a screen callback's `main_program::pump_events` -> `track_mouse`, a modal message of the game's. With nine nations and no extra division it was setting up normally when stopped. Needs the screen unlocked to read the two messages; `tools/competition_bases.py --season 2002` is the generator. Not looked at: 2000/01 beyond one stalled attempt (8 KB recorded), and whether Windows 3.9.68 shows the same messages.
- [ ] Editor, open: the in-career screen that schedules a change for a future season (`apply_now` is ready, nothing calls it); the choice of database on the New Game screens next to the season (today it is the editor's "use for new careers"); no text entry, so a database cannot be renamed ("Custom database N") and there is no delete; competition names are in the language the bases were generated in (Portuguese); the classic 800x600 canvas was laid out but not looked at; the value labels are centred (the game's label control), not left-aligned.
- Victor's answers (2026-11-19): promotion and relegation that do not balance with the neighbouring division are **warned about, not refused** (the editor shows the warning; the game applies them); head-to-head as a tie-break waits for **stage 2**; cup rounds edited during a career apply **only from the following season** for now.

## CUP.CPP delivered (2026-11-19)

The base cup class: 47 entries (0x10478f20..0x104866f0, 13,700 instructions), all in production. Files `native/cup_base_*`. COMP_UTIL.CPP followed (delivered 2026-11-21).

- [ ] From the review, open: `process_fixture` (0x1047bfb0) hands the fixture manager copy bytes it never writes on outcomes 1 and 2 (stale stack; `docs/cpp-rewrites.md`). No stack reader is catalogued there; a capture through a cup round would settle it (Victor's to record).
- [ ] Style, from the review: `process_fixture` and the rounds draw still call this module's own routines and DATE.CPP through the dispatcher; the rounds block is close to register transcription (`o.v[n]`); the slot gather and two-pass placement are written three times in the draws; the memory-error report four times; the date-order test four times.
- [ ] Tests that are "Not Run" for lack of a built checker can hide old failures: `cup_stage_production` had been failing since 2026-11-07 (a one-unit leaf budget, after the generator split that leaf in two runs) and was only seen when its checker was built for this delivery. Fixed. Worth one pass over the unbuilt checkers when disk allows.

## Now: LEAGUE.CPP (2026-11-18, after COMP.CPP)

The base league class: 67 entries (0x1049e4f0..0x104aac14, 12,587 instructions), all in production (2026-11-19). Files `native/league_base_*`. Next module: CUP.CPP (`native/cup_base_*`).

- [ ] **Unexplained save difference (Victor, 2026-11-18: let it pass, he reports errors from play).** Loading the reference career and quick-saving at once, five runs with `CM_LEAGUE_ORIGINAL=1` wrote saves 80-106 bytes apart; of four C++ runs two were in that range and two were 6,823 and 47,725 bytes apart, spread over the whole file and each byte off by 6. Not investigated: it may be timing noise that happened to fall on C++ runs, or memory the C++ loader or writer reads that varies between runs. The script is in the session scratchpad (`league_load.sh`); the paired replays and the checker do not show it.
- [x] Code review (medium, 2026-11-18): loader, writer and RNG code equal to the listing, the three proofs hold. Fixed: the two drafts ran as C++ through direct calls (now through the dispatcher), r19 after the candidate loop of 0x104a28d0, an added null test in 0x1049f780, two duplicated helpers.
- [ ] From that review, open: `prize_money` (0x1049f320) throws on a zero divisor because the generated runtime does, where the PowerPC `divw` does not trap and the original runs a zero-iteration loop (a league with standings and no clubs; none known). Fix generator and rewrite together. Also the history-size settle written eight times and the settle lambda of `exchange_clubs` duplicated from `set_division`.
- [ ] Hypothesis for the save difference above (review, unconfirmed): the format writes raw heap pointers (each standings row's +8 and +0xc words, the league's +0x18), so a heap shift before the save moves one byte of each by the same amount. Check whether the differing offsets fall on those words.
- [ ] `comp::news_competition_year` direct call: retry it from `league_base_news.cpp` now that it sets r4/r5.
- [ ] The loader's cases set `stream_io_entry_original[4]` on the shared scenario state, so every later case of a checker run sees fread dispatched on the generated side; a per-case flag on `Case` would stop the leak.

## Now: COMP.CPP (Victor's pick, 2026-11-18)

The base competition class, chosen ahead of the day-weight order because the competition editor needs its field readers in C++. 53 entries (0x1044fed0..0x10453394, 3,269 instructions): all in production (2026-11-18). Next module: LEAGUE.CPP.

- [ ] `tools/stack_contract.py module COMP.CPP` prints "no reader" because it uses the 2026-11-07 inventory; the reader under 0x10453190 came from the table directly.

## vImage presentation pilot (2026-11-18)

- [x] Compared all 32,768 colors with both values of the unused bit. The vImage RGB555 converter needs a rounding correction and lost to bulk C++ in the same redraw. Use C++ for dense RGB555 rows and limit sparse redraws to the affected rows. Use Accelerate's in-place vImage table lookup for large fades and modal dimming.
- [x] Built arm64 and passed native drawing, presentation frame, platform and live match checks. Twelve alternating pairs rendering a captured 1280×900 live match into Quartz gave these median milliseconds (old → release): full repaint 1.596 → 1.276, 21×21 score change 0.763 → 0.198, fade 2.704 → 1.483, modal dim 2.068 → 1.406. Each improved in every pair. These timings cover offscreen drawing, not gameplay or screen refresh.
- [x] Committed and installed on 2026-11-22 by the main session, at Victor's request.

## Decisions for Victor: landing the uncommitted backlog (2026-11-17)

The whole backlog is on `main` as of 2026-11-17: dates/Call Up (dfe35ae6), MEDIA injury counts (baa1d4c8), forced-result pairs and underdog reset (4d2a5565), Premier bench (f3a1acf6), tendency site cache and phase scopes (7c174838), host threads/presentation frames/Tracy (3866d288), Z for Continue (f99d5376), adaptive screens (1a2a4677, 96e00afe), season databases and English edition rules (d89deb42), Force Staff Signing (5cf39e5c). f3a1acf6, 7c174838, 1a2a4677 and 96e00afe were not built on their own (f3a1acf6 and 7c174838 do not generate pages); bisect across them with care.

- [x] **Competition rules registry (Victor, 2026-11-17: "a global set of rules that can be inherited and customized per season").** `season_competition_rules.hpp` holds `CompetitionRules` with `global_rules`; `competition_rules.cpp` defines 2001/02 (global), 2002/03 (inherits, no change yet) and 2000/01 (overrides) and resolves the career's edition from its embedded database names (SI 3.9.68 is now recognised too). English promotion and Premier reserves, Conference, FA Trophy, Conference Cup, Série B, the Inter-American Cup and unavailable countries are read through it. No value changed. How to add a rule or customize a season: `docs/season-competition-rules-plan.md`.
  - [x] Career layer (Victor approved the member, 2026-11-17): every career save carries `native_rules.tmp` with the edition, rules revision, the historical-rules switch and `set` overrides; a load reads it after the loader extracts the save's temporary members. Format, lifecycle and what was checked: “Career rules member” in the rules plan.
  - [ ] **Advanced competition editor (Victor, 2026-11-18).** What he meant by “regras realistas”: edit a competition's format in full (number of teams, stages, calendar, substitutes, suspensions, prize money), competitions first, the rest later. He declined a small screen for the four `set` fields. The editor is reachable at New Game and during a career (his answer, 2026-11-18); the Game Settings switch row was removed until it exists. First step: inventory every parameter one rewritten league sets at season setup (start with `eng_prm_*`), and say which are plain values the engine already reads from the competition record and which are code.
  - [x] Shared resolver for optional historical rules (“Regras realistas”): independent timelines per competition, successive changes, edition lower bound, career overrides last. English promotion and relegation read it at season setup. The checked-in timeline is empty; how to add a change: “Optional historical rule changes” in the rules plan.
  - [ ] First verified historical change (needs its source, the competition's reader wired, and Victor's approval where it reaches simulation results).
  - [ ] The edition reads as 2001/02 between a load replacing the database and the loaded names being inspected; check the Premier bench load hooks when an edition first overrides a rule they read.
- [ ] **Open from the season reviews (high, 2026-11-17), none reproduced:**
  - [x] A refused load no longer changes the running career's season state: the loader's entry only suspends pack routing, a hook at 0x10346dd4 (past the last exit that returns to the career) forgets the loaded pack and the 00/01 edition, and the exit resumes routing otherwise. Still cleared at loader entry although the career may continue: match-result choices, forced purchases and staff signings, a queued quick save, and the quick-save target after a failed load.
  - [x] The England restore is recognised by a `career_loading` flag set by the loader bracket, with the stack links kept for states captured inside the loader. The flag is reset when a new career starts. No case covers a loader abandoned without reaching its exit. The `sp+0x238 == 0x104c756c` test in `eng_conference_cup.cpp`/`eng_fa_trophy_2000.cpp` remains: it tells the constructor from the rollover caller, not load from new world.
  - [x] Removed `apply_cm0001_fa_trophy_rounds`, its hook at 0x104c7124 and `semifinal_leg_rule`: the Mac calendar already stores 2 in the semifinal's leg byte (`stb r11,0x18b(r31)` at 0x104c7078), as Windows 3.89 does.
  - [x] The 00/01 Trophy selector follows Windows 3.89 for the Conference count (Victor's choice, 2026-11-17): it sorts, draws and stores the ten qualifiers, appends Conference clubs up to 32 and returns whether it reached them; more than 22 Conference clubs take the first 22. **Rollover changed 2026-11-18 (Victor: best judgement):** with fewer than 22 Conference clubs the next-season caller now gets a negative result before any draw, reports the engine error and skips the season's setup, as the Conference Cup hook does; the constructor path keeps the Windows order. The selector's exit is checked with the rollover return address; the caller 0x104c7480 itself running that branch, and 23+ clubs, have no fixture. Fewer than ten lower-division clubs still fails before drawing (Windows reads uninitialised stack there). The Conference Cup hook still returns -1 for the same state.
  - The 00/01 profile is recognised only by the SHA-256 of `eng.lng`; a pack revision touching it switches every hook off silently.
  - The season selector controls are added even when `layout_league_selection` matched no rectangle.
  - The cleared-pointer fix for a Conference Cup abandoned during load has no fixture with a dirty heap block.
- [ ] **Open from the adaptive reviews:** a competition results/fixtures variant whose list is not one of the three known grid shapes now gets its title, tab bars and footer moved while its own grids keep the builder's position and width (5th item fixed 2026-11-17; no fixture reaches such a variant); `adaptive_screen_available` now shares one prelude (`open_screen`), and player details and the search tables gained the descriptor check the others had (2026-11-17); the fourteen `layout_*` files now share `GuestScreen` (`guest_screen.hpp`) for grid/control access and the AutoGrid calls, while `screen_layout.cpp` still spells them out (2026-11-17); Z on a match screen does nothing when play/pause is absent and Continue is enabled.
- [ ] `news_screens_equivalence` and `news_screens_controls` stop at "Missing argument masks" (evidence cleaned after delivery); the NEWS draw change of 1a2a4677 has no original/rewrite run.
- [ ] **Host-thread group committed** with four review fixes (modal session end/re-entry, input queue coalescing, busy-shortcut refusal, host failures logged). Still open from that review, unverified by any run:
  - Worker requests can run `apply_window_frames`/menu rebuilds inside a live resize or an open menu.
  - Print/page-layout/alert modals run inside a `dispatch_sync` main-queue block, where the main queue does not drain (effect on the panels not confirmed).
  - Validation event-pointer mode pays two cross-thread round trips per `WaitNextEvent`; timings from validation bundles are not comparable with production.
  - About 140 profiling boundaries are isolated/special in production pages although the events compile to nothing; a plain pre-body statement would do.
  - A queued command can be re-enabled by the worker's next `update_commands` while still in flight.
  - The modal and shortcut fixes have no automated case; watch dialog dismissal and Cmd+Return during Continue in play.
- The Gregorian date change is reflected in the transfer schedule and valuation checks. The old `season-day` capture predates the English promotion and bench changes. Its 18 November replay needed `CM_ENGLISH_RULES_ORIGINAL=1` (allocation 0x29084f20 otherwise).
- [ ] **Call Up:** the squad cap is enforced only on locked lists (its value outside tournaments was not found), and a refused Call Up shows no message.

## Live match layout (2026-11-18)

- [x] Adapt the nine live match tabs, including Latest Scores and the live league table, using the shared report layout. Apply incoming possession rectangles to the current overview or pitch without changing the original match data.
- [x] Replay the first goal in Cruzeiro–Uberlândia. Check the scorer link, score, possession update packets, play/pause/resume and tab navigation, with original 800×600 and disabled fallbacks. The app was rebuilt for arm64.
- [x] Installed and landed with the other adaptive competition and match screens (2026-11-18).

## Competition history layout (2026-11-18)

- [x] Adapt all seven Historial tabs. The winners list allocates space for the season, placings and host. Links within record descriptions follow the text column.
- [x] Rebuild for arm64 and run six focused CTests. The history replay pages through 89 Mineiro editions to the earliest winner, checks embedded club links and tab navigation, and opens both a five-column World Cup history and an empty qualifying history.
- [x] Installed and landed with the other adaptive competition and match screens (2026-11-18).

## Archived match report layout (2026-11-18)

- [x] Adapt the archived scoreboard, Overview, Match Statistics and Player Ratings. Summary-only archives also adapt the four unavailable-detail messages.
- [x] Rebuilt the game and verified five focused CTests. The group-stage replay opens Juventus–Real Madrid from its score, switches all seven tabs, exercises player, club and competition hit areas, and checks both Bayern–Spartak goal rows. Classic and disabled layout preserve the original display.
- [x] Archived Commentary uses a compact minute column and up to 28 visible lines. The February replay loads both original event files, checks text and style, and pages through Uberlândia–Cruzeiro (169 rows) and Fluminense–Friburguense (98 rows) to the final whistle. A shortened event log verifies that expansion clears the scrollbar when everything fits. Six focused CTests passed.
- [x] Archived Action Zones scales the pitch, markings and possession bars together. The February replay verifies both captured matches, period selection through the original menu, unavailable extra time and classic fallbacks. Six focused CTests passed. Inspected the original renderer's output at 1280×900.
- [x] Adapted both Team Data tabs for full-detail archives. The two February match replays exercise both pages on each side, compare original values and player links, and check column alignment and page navigation. All six focused CTests passed. Inspected Cruzeiro's table at 1280×900.
- [x] Installed and landed with the other adaptive competition and match screens (2026-11-18).

## Now: adaptive knockout round (2026-11-17)

- [x] Adapt section 1 knockout pairings, pending-draw messages, round headings and live draw controls using the shared competition-stage layout.
- [x] Rebuilt the app and passed the knockout, league standings and competition fixtures checks. The knockout fixture covers original team/score links, two legs, switching from playoff to groups, live draw controls, a 40-tie overflow and classic fallback. The captured playoff is World Cup European qualifying; the UEFA Cup itself was not exercised.
- [x] Installed and landed with the other adaptive competition and match screens (2026-11-18).

## Now: adaptive competition results and fixtures (2026-11-17)

Victor approved adapting the competition results and fixtures screen. Its
original Results, Calendar and Match Dates tabs share the adaptive layout.

- [x] Trace the original competition tab routing, date controls and fixture links.
- [x] Added shared Yoga tracks for the three tabs, up to 30 visible rows, aligned date controls and group labels, and compact equal footer buttons. Original cache, view selection and fixture navigation still own the content and commands.
- [x] App and checker built. All five focused CTests passed: competition fixtures (2.21s), league standings (25.85s), Games of the Day (8.24s), memory (0.77s) and generated block accounting (5.07s). Captured calendar/dates and an empty Results tab plus a controlled 36-result cache verify geometry, scroll, date and tab commands, fixture/date link hit boxes, text/styles/actions, unchanged history/cache/RNG and guest ABI. Archived report opening was source-reviewed, with no archived report present in the fixture.
- [x] Installer stopped at `Cannot check whether the game is running`; scoped staging failed at `.git/index.lock` (`Operation not permitted`). The recompiled app is ready for `tools/dev.sh install` in Victor's terminal.

## Now: adaptive transfer history (2026-11-17)

Victor asked to choose the next screen to redesign and recompile. Update the
transfer history browser's existing C++ builder, including page capacity and the
date, filter and navigation controls.

- [x] Audit the original browser, calendar controls, page state and empty message.
- [x] Added a centered Yoga panel with up to 30 records per page, aligned date and nation controls and compact Back/Next buttons. The native builder clamps an out-of-range page before drawing its records and pager.
- [x] Scoped code review and the full transfer screens equivalence checker pass (33,406 comparisons, including 667 browser-builder and 767 browser-command production cases). The focused adaptive fixture passes on the compiled code with six canvases, empty/short/multipage lists, resize clamping, real pager/date/menu and club/player link hits, identical record text and actions, unchanged career/cache records and RNG effects relative to classic. Original background selection consumes RNG, so each comparison starts with a controlled cursor and background name.
- [x] App and checker rebuilt with four final focused CTests passing. Two missing signed-halfword conversions in the concurrent Conference Cup source were replaced with explicit conversions to unblock the shared build. The installer stopped at `Cannot check whether the game is running` and scoped staging could not create `.git/index.lock`. The rebuilt app is ready for `tools/dev.sh install` in Victor's terminal.

## Now: adaptive Nations & Clubs (2026-11-17)

Victor asked to select the next screen to redesign and recompile. Adapt the
Nations & Clubs browser in C++ using the shared Yoga layouts, keeping its
original links, filters, selection flows and New Screens fallback.

- [x] Inspect the original builders and verify the six tabs and two restricted browser modes on a controlled career fixture.
- [x] Compiled the shared Yoga layout with a 1400px panel, up to 30 visible rows, original list columns and scroll, aligned continent/country filters and tabs, and equal Back/Next buttons. The original builder and handlers own content and navigation.
- [x] Scoped production review and app/checker builds pass. All five focused checks pass: browser, shared memory, career chrome, Debugging options and generated block accounting. The browser check covers all six tabs, two restricted modes, five canvases, scroll clamping, classic fallback, actual continent menu/tab/club clicks and unchanged labels, styles, history, RNG, records and guest ABI. Existing captures and controlled fixtures only.
- [x] Routine installer stopped at `Cannot check whether the game is running`; scoped Git staging failed at `.git/index.lock` (`Operation not permitted`). The app is ready for `tools/dev.sh install` in Victor's terminal. Unrelated work is preserved.

## Now: 2002 competition database history (2026-11-17)

Victor requests the missing 2002 World Cup history in the 2002/2003 base, then asks to check the Champions League and UEFA Cup too. Both also lack 2002; UEFA confirms Real Madrid/Leverkusen and Feyenoord/Dortmund.

- [x] Confirm FIFA's podium (Brazil, Germany, Turkey) and Ronaldo's Golden Shoe (eight goals); audit the original 26/58-byte history layouts. The fourth team field is the host, not fourth place. Joint hosts and tied Silver Shoe runners-up cannot be represented by those single/ordered fields; leave those optional fields empty.
- [x] Add an idempotent installation-copy correction, preserving the imported source, older history fields, original 2001/2002 base and saved careers. Appending club history renumbers national row IDs in the combined table; fixtures check all other existing bytes stay intact.
- [x] Scoped manual production review completed (no exact code-review skill available). Checker build and `database_season_pack_validation`/`database_season_history_2002` pass (0.11s/10.26s): append counts and combined IDs, untouched existing fields, conflicting/wrong references, idempotence/partial completion, 2001↔2002 isolation, original Windows conversion and packed database reload of all three results and Ronaldo's eight goals. No live career or visual QA. The first broader three-season run encountered the concurrent 00/01 work's missing `COLOUR_GREEN_4`; it is not counted as a pass here. The focused `--history-2002` mode isolates this delivery.
- [x] Routine installer attempted but stops at `Cannot check whether the game is running`. Git intent-to-add is denied at `.git/index.lock` (`Operation not permitted`); no commit/push or installed-app change. Correction is ready for `tools/dev.sh install` in Victor's terminal, applies only to new 02/03 careers, and retains unrelated concurrent 00/01 work.

## Now: global Continue shortcut (2026-11-17)

Victor requested extending the match Z shortcut to Continue Game everywhere.

- [x] Route Z outside matches through the existing enabled Continue command and original control picker. Preserve match play/pause, text editing, modal/busy guards, modifiers and held-key suppression.
- [x] Scoped manual diff review and app/checker builds pass; no exact code-review skill is available. Expanded `native_direct_commands` passes (0.52s): ordinary/squad/daily-fixtures Continue, match play/pause precedence, original picker consumption, uppercase, held keys, modifier/text-focus/modal/busy/disabled/stale guards and unchanged career data. The existing full `match_debugging_injury_shortcuts` check could not bootstrap (`No connected native display is available`); it is not counted as a pass. No live gameplay or new capture.
- [x] Routine installation stopped at `Cannot check whether the game is running`; staging the three scoped source/check files failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. Built app is ready for `tools/dev.sh install` in Victor's terminal; unrelated adaptive-screen work is preserved.

## Now: CM 00/01 database season (2026-11-17)

Victor requests the CM 00/01 data as 2000/2001, starting in 2000. Keep 2001/2002 as default and expose only leagues supported by that data; no league backfill or Bosman assets.

- [x] Restored the English Conference Cup for new CM00/01 3.89 careers with the Conference enabled. It shares the existing knockout lifecycle and save member layout with the FA Trophy. The 3.89 schedule has 22 Conference clubs, five rounds, two-legged semifinals and final, and the original previous-division and position ordering. The Windows executable leaves its second-leg rule word uninitialized, so the port defines that word as zero. A saved career with no Conference Cup member continues without it.
- [x] Centralized the English rules in shared defaults with typed edition overrides. Kept the existing career provenance resolver. Explicit revision and user override persistence are the next step before a GUI editor.
- [x] Built the app and passed all six selected checks. Focused fixtures exercised 11 English constructors, both cup rollovers, the original save member round trip, old-save absence, and the shared Conference implementation on later packs. Fixture insertion was stubbed. Database conversion and generated-code checks passed. The installer stopped at `Cannot check whether the game is running`. Run `tools/dev.sh install` from Victor's terminal.

- [x] Victor requested competition rules by edition so countries are recovered rather than permanently excluded. Plan: `docs/season-competition-rules-plan.md`. Separate pack identity/bindings, typed competition policies, country dependencies and career-pinned revisions; preserve existing explicit English customizations. First implementation: audit CM00/01 Conference/FA Trophy and build the smallest restoring pilot. This is a plan, not a completed rules engine.

- [x] Reproduced Victor's `COMP_UTIL.CPP 241` in the original FA Trophy selector `0x104c7150`: zero eligible additional clubs versus ten required at `0x104c72d0`. Continuing uses uninitialized candidate entries, consistent with the installed run's later FA Trophy roster fault. Existing conversion tests stubbed country constructors and missed this dependency. Temporary CM00-only fix makes the original optional-division query return unavailable for England and clears its extra-division flag before construction, using the existing four-professional-division mode. Conference/FA Trophy will return through the edition-rules plan above; original tables and error checks are unchanged.
- [x] Scoped manual production review completed (no code-review skill available), app/checker built, and five focused checks pass: pack validation (0.10 s), conversion/persistence (23.62 s), 2002 history (9.07 s), generated accounting (4.94 s), and new English competition regression (2.36 s). The regression reproduces the unchanged original error, then constructs all eight supported competition objects and league participant lists; only fixture insertion into a full-career manager is stubbed (2,036 calls in the diagnostic run). Three modern constructors bypass dispatcher probes, so coverage checks their resulting identities, years and roster counts. Also checks Select All, absent Conference control, unchanged other seasons/countries, ABI/stack/RNG and persisted database provenance. Early broad initialization fixture attempts were interrupted and are not counted; no live gameplay or full-season QA.
- [x] Delivery attempted after verification: installer again stops at `Cannot check whether the game is running`, and Git intent-to-add fails at `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. The corrected app is ready for `tools/dev.sh install` in Victor's terminal. Unrelated backlog remains intact.

- [x] Victor installed the corrected build and confirmed on 2026-11-17 that creating a CM00/01 career works. Owner QA confirms the reported `COMP_UTIL.CPP 241` startup failure is resolved with the temporary Conference/FA Trophy exclusion; full-season behavior is not covered by this confirmation.

- [x] Replaced the temporary English exclusion with the CM00/01 3.89 rules. The original selector takes 22 Conference clubs and ten English A Lower Division clubs. It caps the lower pool at 50, sorts by reputation with the original CRT tie order, then draws twice for each swap in the first tenth of the pool. The Conference uses its original default kickoff settings and skips the later club payment. FA Trophy keeps the Mac calendar; its semifinal leg rule is the same in 3.89. The pack identity is recovered from embedded names, including on reload, and survives later calendar years.
- [x] Built the app and passed English competition construction and Trophy rollover (fixture insertion stubbed), selection failure and equal-reputation draw count, database conversion and packed provenance reload, Conference equivalence for CM01/02, and generated block accounting. The separate English Conference Cup still needs an implementation. Install again stopped at `Cannot check whether the game is running`. The compiled app is ready for `tools/dev.sh install` in Victor's terminal.

- [x] Imported the audited CM00/01 3.89 patch (SHA256 pinned), extracting 30 data files with the same 22 packed layouts. Original source remains private and unchanged. Installer supplies the missing Danish names from this season's English names and appends the original Mac UI's Green 4 colour, preserving existing IDs and every football record.
- [x] Bounded original-code audits confirmed Gregorian 2000 dates and identified unavailable constructor dependencies. Native C++ compatibility keeps 19 playable countries; Argentina, Brazil, Finland, Ireland, Italy, Northern Ireland and Turkey retain their data but are excluded from selection/initialization. Keep descriptor nations/dates, clear callbacks and selection flags, filter only local UI rows, and resolve the existing historical Brazilian top flight for continental qualification. Five missing German reserve identities already have original -1 guards. An exact embedded-English SHA identifies the release after loader extraction; only 105 audited validation call sites may retain absent optional indexes.
- [x] Built the app and passed all six focused checks: pack validation (14 Python cases), conversion/persistence, 2002 history persistence, generated block accounting, DATABASE wrapper equivalence (294 cases) and UTILS equivalence. Controlled fixtures cover chronological switching/default reuse, all 19 selectable countries and constructor gating, localized Brazilian identity, Gregorian leap/preseason dates, pointer/ABI/RNG invariants, and original packed save/read bytes. Independent reviews corrected localized-nation matching and temporary-language provenance; final review is clear.
- [x] Follow the original loader's resolved CM3_TEMP directory (including the empty/current-directory fallback) and inspect names after extraction at INDEX. Both plain and packed loads use that source; no additional guest calls or save-format fields. Fixtures seed conflicting Data/eng.lng and exercise an explicit Temp destination configured through the original folder cache and the untouched current-directory fallback separately; both final persistence checks pass (24.43 s / 9.31 s).
- [x] Attempted routine delivery: installer stopped at `Cannot check whether the game is running`; scoped Git staging failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. The built app and private season pack are ready for `tools/dev.sh install` from Victor's terminal; unrelated work is preserved.

## Now: season database selection (2026-11-17)

Victor requests original 2001/2002 by default and the official Windows 3.9.68 database as 2002/2003, selectable with arrows above leagues. The 2002/2003 career must start in 2002 (explicit correction); do not use Bosman assets. Also redesign league selection with Yoga and the adaptive canvas, preserving original fonts/colors/actions and unrelated screen work.

- [x] Obtain/extract the official patch, validate all 22 index/table layouts and ten language tables against the existing Windows-to-Mac readers; retain game data privately under `.local/season-databases/` and `.local/database-packs/`.
- [x] Audit new-game database switching and initial-year/date contracts (bounded Astra diagnosis). Route before the cold opener, defer warm source replacement until controls are cleared, and preserve the historical August 2001 contract cutoff. Brazil's January competition starts four preseason weeks earlier, in December of the selected base year. The original INDEX mapper needs the sole additional nation synonym Chinese Taipei/Taiwan; display data remains unchanged.
- [x] Implement content-addressed private packs, chronological catalog with independent 2001 default, native previous/next controls and Yoga league layout. A cold default opener retains its single original load; switches occur after control destruction, with preflight and recovery. Save loading disables pack routing and clears provenance. Installer preserves recognized archived 2002 language files and verifies existing inventories.
- [x] Production review complete; importer/installer and runtime/layout findings corrected. App and focused checkers build. Seven required checks pass: pack validation (7 cases), fresh conversion/persistence (9.41s), generated block accounting, native filesystem, quick-save destination, UTILS equivalence, and database-wrapper equivalence (294 comparisons,0.85s). The fresh fixture covers 01→02→01→02, missing-pack preservation, default no-reload/RNG, 800/1280/3200-wide layouts/actions/picking/ABI, Brazil/England preseason starts in 2002, actual packed database and language round-trip, and exact serialized Date bytes. Eight existing save-language parser checks also pass. No live career/visual QA or new gameplay capture.
- Broader `contract_screens_equivalence` stops at unchanged bonuses handler `0x1009c020`, case3488: both original and rewrite request unmodeled service `0x10374b40`. This is outside the database wrappers; the separate existing wrapper cases now have a focused `--database` mode and all pass. The full checker was not reported as passing.
- Delivery attempted: routine installer stops at its running-game check because process enumeration is denied in this session; git staging cannot create `.git/index.lock` (Operation not permitted), so no commit/push or installed-app change. Built app and imported private pack are ready; with the game closed, run `tools/dev.sh install` from the project.

## Now: adaptive saved-game browser (2026-11-17)

Victor requested the Load Saved Game screen next. Preserve original fonts, colors, localized labels, file selection and loading semantics; keep classic fallback behind New Screens. Existing captures/controlled fixtures only.

- [x] Added shared Yoga filename/list tracks bounded to 1120px, up to 30 visible rows with original font metrics, retained/clamped scroll and compact equal Cancel/Info/OK buttons. Read-only eligibility selects only the saved-career Load workflow; existing localized labels, editing buffer and file/loader semantics remain intact. Info still opens its original separate screen. No new hooks or FILE_SCREENS reconstruction.
- [x] Independent scoped production review is clear; app/checker build passes. Controlled catalog check passes (1.69s): 0/3/12/40 saves across six canvases, selection/scroll, original filename editing and 30-character limit, Cancel/Info/OK routing, excluded modes, New Screens Off transition and guest memory/ABI/RNG preservation. The fixture's classic rebuild needed the normal AutoGrid refresh before checking its picker; no production fix was needed. Shared memory (0.27s) and startup (0.79s) checks pass. Catalog/header I/O is stubbed; no career load, live gameplay or new capture occurred.
- [x] Routine installation stopped with `Cannot check whether the game is running`; normal staging failed at `.git/index.lock: Operation not permitted`. No install/commit/push occurred. Built app is ready for `tools/dev.sh install` in Victor's terminal. Existing unrelated and staged work preserved.

## Now: adaptive start screen (2026-11-17)

Victor requested redesign/recompilation of the initial Prepare Game screen. Preserve original fonts/colors/background, translated labels and actions, with New Screens Off restoring the classic screen. Reuse existing captures and the shared layout framework.

- [x] Audited SETUP.CPP opener/builder/handler (0x103344c0/0x10334550/0x10334940), shared choice helper, disabled entries, sidebar and first-run overlay. Added a bounded centered 2-column/5-row layout with spacing, centered Web Sites item and compact equal footer; existing chrome/header helpers are reused. Gate excludes first-run/network/secondary groups and does not require a career. No new hooks or SETUP workflow reconstruction.
- [x] Independent scoped production review is clear. App/checker build passes. Startup check passes (5.12s) using genuine initialized startup controls and the real builder with missing file paths across six sizes: labels/styles/actions/owners, original picker hits, disabled choices/footer, expanded sidebar, first-run/network/secondary gates, New Screens Off transition, config/history/RNG and guest ABI/stack. No gameplay/new capture or file action executed. Shared memory (0.28s) and chrome (0.55s) checks also pass.
- [x] Normal installation stopped with `Cannot check whether the game is running`; normal staging could not create `.git/index.lock` (`Operation not permitted`). No install/commit/push occurred. The app is built and ready for `tools/dev.sh install` in Victor's terminal. Unrelated changes preserved.

## Now: squad Best XI shortcut (2026-11-17)

Victor requested Command-A on the squad screen to invoke Lineup → Best XI. Preserve the existing selector, localization and classic/adaptive availability.

- [x] Route the new named command through the existing enabled squad popup item and original one-shot input picker; include club/manager/fixture/view/lock identity to reject stale contexts. Native menu reuses the game label and queues work to the game thread.
- [x] App and focused checkers built. Native direct-command (7.81s), existing lineup-loan (2.76s), debugging/options (7.95s) and native Best XI menu (1.56s) checks pass. The native-menu test initially demonstrated that AppKit consumes even disabled/hidden key equivalents; unavailable contexts now remove Command-A entirely. Verified localized title/encoding, stale club/manager/fixture/view/lock rejection, nested-dialog rejection, original picker consumption, command queue identity and repeat suppression. Independent scoped production review is clear. No gameplay or new capture; physical keyboard/window interaction remains owner QA.
- [x] Normal installation stopped with `Cannot check whether the game is running`; normal staging failed at `.git/index.lock: Operation not permitted`. No installation/commit/push occurred. Built app is ready for `tools/dev.sh install` in Victor's terminal; unrelated work preserved.

## Now: adaptive daily fixtures (2026-11-17)

Victor selected the Games of the Day screen next. Preserve original fonts, colors, background, localized text, fixture/debugging actions and New Screens fallback; use existing captures only.

- [x] Audited MATCH_SCREENS.CPP opener/builder/handler (0x1028ad60/0x1028ae80/0x1028bc90), real queue/history ownership, normal/grouped/neutral/result variants and original debug integration. Gate is read-only and excludes network/secondary groups and invalid sublists. No new exact-PC hook or module reconstruction.
- [x] Added a bounded nine-column panel with up to 30 visible rows, original font metrics/weights, aligned title link/subtitle/Competition/Debugging, measured stage/venue text and compact equal Back/Next buttons. Original localized text, styles, commands, queue processing and New Screens fallback remain intact. Independent review caught the relative AutoGrid venue-column origin; corrected and reviewed.
- [x] App and adaptive checker build. Focused daily-fixtures check passes (8.57s): three genuine queue groups, six sizes, debug on/off, classic fallback, original left/right-click menus and footer commands, queue/fixture/club/history/date/RNG/ABI preservation. Controlled fixtures cover 22/39-row overflow, friendly top145 and normal/penalty/postponed/abandoned results. Fixed test assumptions about optional title links, offscreen rectangles and sidebar-vs-footer navigation selection. Correction review is clear. Positive archived-report navigation remains source-reviewed; no gameplay or new capture.
- [x] Final four selected checks pass: daily_fixtures_state (7.32s), league_standings_state (24.79s), debugging_options (0.37s) and memory (0.26s). Normal installation stopped with `Cannot check whether the game is running`; normal staging could not create `.git/index.lock` (`Operation not permitted`). No install/commit/push occurred. Built app is ready for `tools/dev.sh install` in Victor's terminal; unrelated work preserved.

## Now: adaptive league standings (2026-11-16)

Victor authorized adapting Competitions → League Table with shared layout components, preserving original fonts, colors, localized text, commands and New Screens fallback.

- [x] Audited COMP_SCREENS.CPP opener/builder/handler, all three views, indexed-stage selection, scrolling and separators. The current-stage virtual query can finalize league records; eligibility therefore uses pure reads and never calls it again. Small groups paired with fixtures and knockout tables retain legacy geometry.
- [x] Added bounded shared tracks, up to 30 visible rows, original font metrics/column weights, full-width separators, aligned tabs/View/Print/stage controls, and future/unavailable messages. All localized text and actions remain original behind New Screens. No new exact-PC hook or whole-module reconstruction.
- [x] Independent production/correction reviews clear; app/checker builds pass. Four focused checks passed: league_standings_state (24.44s), club_tables_state (10.41s), chrome_state (1.41s), memory (0.94s). Existing short/28-club leagues cover three views at six sizes, menu/link hit tests, retained/removed scrollbar, original state/RNG and ABI. Controlled fixtures cover indexed-stage gates, original action5 reset and unavailable/future messages with/without headings. Actual multi-stage menu interaction remains source-reviewed; no gameplay or new capture.
- [x] Final focused standings rerun passes (23.63s) after requiring observed tabs, View/Print and optional message headings; no production changes after the reviewed build. Normal installation stopped with `Cannot check whether the game is running`; normal staging could not create `.git/index.lock` (`Operation not permitted`). No install/commit/push occurred. The built app is ready for `tools/dev.sh install` in Victor's terminal; unrelated work preserved.

## Now: Force Staff Signing (2026-11-17)

- [x] Added the independent **Force Staff Signing** option and profile action. The game's current employment record identifies the club, including managers without a primary contract row. Managers negotiate as assistant managers. Other eligible staff keep their current role.
- [x] The original negotiation records the submitted revision, and the override applies to that revision's contract decision. The original confirmation and squad capacity checks handle completion. Pending overrides are scoped to the current session, as with Force Purchase.
- [x] The focused UI snapshot check exercises all five roles, the stale disabled action, ordinary proposals, a changed employer, and a manager's full transfer into an available assistant-manager slot. The pending contract review equivalence and generator checks pass. The broader contract screen checker still hits the known unmodeled service `0x10374b40` in the bonuses handler.
- [ ] Install `tools/dev.sh install` with the game closed. The session's process check denied installation.

## Now: Force Purchase native-path regression (2026-11-16)

Victor reported some forced purchases failing. Finish line: reproduce the bypassed force checks, restore the selected offer's existing semantics in native transfer paths, verify ordinary offers remain unchanged, and build/deliver within session permissions. Preserve unrelated work; existing fixtures only.

- [x] Reproduced with the current native transfer path: the existing zero-fee end-to-end test fails at seller acceptance; the same rebuilt checker passes with `CM_TRANSFER_MANAGER_ORIGINAL=1`. Three generated force hooks (0x103ee4c0, 0x103e4910, 0x103f9f20) were absent from their new native owners.
- [x] Restored the selected bid's seller acceptance (including flag-only review mode), player willingness and final seller-board override at the original branch boundaries. Kept rating/RNG effects, buyer checks and ordinary completion behavior. The expanded feature test compares forced, stale-revision and buyer paths with the existing generated overrides, and completes the zero-fee/zero-wage transfer. An external board-refusal fixture exercises the otherwise accepting seller-board path; generated and native callers both receive that boundary fixture.
- [x] Scoped manual review and final `debugging_options` check pass (2.20 s). Independently restoring each of the three old native objects makes the regression checker fail. Ordinary-offer reference checks report 7,002 completed comparisons, 862 matching-fault cases reported separately, zero timeouts, and zero findings in 13,372 call-trace pairs. Final strict game-worker `same-save-continue` replay matches RNG writes and final state, with `CM_ENGLISH_RULES_ORIGINAL=1` for the separate bench-rule change. Evidence stays in `.local/force-purchase-fix/`; no new gameplay capture or save changes.
- [x] App, replay and focused checkers build with Tracy ON. Normal installation was attempted and stopped at `Cannot check whether the game is running`; no installation completed. Existing unrelated changes remain preserved.
- [ ] Delivery outside this restricted session: with the game closed, run `tools/dev.sh install`. Separate existing limitation: pending force markers are session-only and cleared on loading a save; this fix does not add marker persistence.

## Now: production-path match phase timing (2026-11-16)

Victor approved measuring match internals and optimizing the largest bounded cost, using existing captures. Finish line: routing-preserving phase attribution, a verified candidate retained only after five alternating timing pairs, focused equivalence/RNG checks and a final profiling-enabled app. Preserve all unrelated edits; no new gameplay capture.

- [x] Added `cm-world-replay-phases --timing --match-phases` aggregation without guest sampling, probes or added memory observers. Detailed clocks live only in the separate diagnostic executable; app/normal replay erase scopes at compile time. All four production owner objects have no phase clock/TLS/scope symbols. Erased/disabled clocks, sequential/inclusive scopes, nesting, exception cleanup and thread isolation pass; CLI rejects unavailable/conflicting modes. The diagnostic replay retains the original phase counts and expected final state.
- [x] Normal-path `same-save-continue` attribution: advance 3.451 s, actor turns 1.489 s, event simulation without the pitch view 1.148 s; the bounded tendency routine accounts for 0.774 s across 73,840 calls (inclusive scopes overlap). The native paths remain eligible. A deferred-result-classification candidate passed equivalence but was discarded: matched instrumentation showed median paired tendency regression 1.61% (four of five pairs slower), despite a noisy apparent whole-replay improvement.
- [x] A compile-time FMA metadata candidate passed equivalence and showed a small instrumented tendency improvement (785.829 -> 773.700 ms; median paired reduction 1.041%, 4/5 wins). Full uninstrumented replay pairs did not establish a reliable improvement: two five-pair comparisons had median paired wall regressions of 6.20% and 3.45%, with large outliers. A further comparison rebuilt both binaries from identical objects/link order except the tendency routine; replay times ranged roughly 12–24 s. Discarded the candidate and its build helper rather than shipping an unconfirmed optimization. The previous verified runtime FMA cache remains unchanged. Private experiment evidence stays in `.local/match-phase-work/`.
- [x] Final scoped manual review and nine `match_engine` tests pass (5.44 s), with the prior arithmetic kernel/checker restored byte-for-byte. Strict game-worker replay matches RNG writes and final state; the separate phase replay matches final state and all 11 previous phase call counts. No phase clock/TLS/scope symbols remain in any of the four production owner objects. Invalid CLI combinations are rejected, and deliberately enabling an erased scope makes the regression checker fail (negative control). Final verification held the shared build lock. No new production speedup claimed.
- [x] Final app, regular/diagnostic replays and focused checkers build with Tracy ON. Normal installation was attempted and stopped at `Cannot check whether the game is running`; no installation completed. Staging the three new timing files was denied at `.git/index.lock: Operation not permitted`, so no commit/push was made. Task-scoped diff checks pass; unrelated changes remain preserved.
- [ ] Delivery outside this restricted session: with the game closed, run `tools/dev.sh install`; review/stage the task hunks and commit when Git writes are available.

## Now: UI geometry snapshots and match-day hot paths (2026-11-16)

Victor approved both measured follow-ups. Finish line: eliminate repeated synchronous geometry queries using consistent host-published values, investigate/optimize a bounded match-day hot path, preserve simulation/RNG/stack contracts, and retain only measured wins. Existing captures and controlled fixtures; no new gameplay capture.

- [x] Publish immutable logical bounds and requested adaptive canvas from AppKit after creation/disposal/commit, mode/scale/resize/display changes and native event service. Worker reads retain a shared snapshot under a short mutex; only mode transitions dispatch to main. No new dependency. Requested canvas stays separate from committed guest bounds. Independent production review found no actionable issues; actual screen-size transitions remain outside the available fixture.
- [x] Main-paused regression, lifecycle/token reuse/invalid-token/committed-bound checks pass. The identical checker linked to the original UI fails specifically because reads wait for main (negative control). Five alternating Tracy-OFF pairs, 10,000 canvas/bounds reads each: adaptive median 185.212 -> 0.138208 ms; classic 176.874 -> 0.137667 ms. These are isolated getter costs, not measured whole-game or click-to-completion gains. Evidence: `.local/geometry-match-work/`.
- [x] Independent MATCH_DAY audit found immutable multiply-add metadata being searched repeatedly in native tendency updates. Cache each of 11 fixed sites once while retaining generated instruction precision and every arithmetic operation. Coordinator review confirms immutable-table/lifetime and unchanged operands/order. All 8 `match_engine` tests pass; 10,000 arithmetic sequences compare 120,777 operations and 3,402 exceptions across all 11 sites. Focused 0x101df110 reference checks pass: 2,190 returned/6 matching fault cases, 451 mutated returned/13 matching faults, no mutation timeouts.
- [x] Five alternating `same-save-continue` replay pairs without guest sampling (Tracy build ON) match final state: median wall 9.129975 -> 9.033726 s, CPU 9.156855 -> 9.058028 s; median paired reductions 1.051%/1.058%, with candidate faster in all five pairs. Strict worker replay also passes recorded RNG writes and final state. Existing references require `CM_ENGLISH_RULES_ORIGINAL=1` for the separate bench-rule change. No new capture, simulation/RNG/stack behavior change or broader speedup claim.
- [x] Corrected profiling interpretation: the existing native match-player role fast path disables itself during guest-PC sampling, so sampled role costs overstate normal production cost. Do not prioritize those sampled shares without unprofiled evidence.
- [x] OFF host/bootstrap/geometry/presentation math checks pass. AppKit exposes no fixture window/display here; native resize/delegate/style and accepted display-size changes are explicitly unexercised. Both input checks fail at unavailable native events; the identical checkers linked to the original UI reproduce the same failures (kinds 3/13, inactive/no key window), so these are environmental, not counted as passes.
- [x] Independent production review and final app/replay/host/adaptive/input builds complete. All five final focused checks pass (3.69 s): presentation geometry, adaptive memory including failed allocation, headless host, bootstrap and geometry snapshots. Final profiling configuration remains ON. Task-scoped diff checks pass; unrelated edits preserved.
- [x] Routine installation stopped with `Cannot check whether the game is running`; staging only the three engine files failed creating `.git/index.lock` (`Operation not permitted`). No installation, commit or push occurred. Built app is ready for `tools/dev.sh install` from Victor's terminal with the game closed. Native input/window coverage limits are recorded above.

## Now: optional Tracy boundary profiling (2026-11-16)

Victor approved the next library/architecture step. Finish line: optional Tracy CPU instrumentation for Continue, frame preparation and worker/AppKit waits, verified in normal and profiling builds. Preserve event/display ordering, simulation, RNG and save semantics; use existing captures and controlled fixtures.

- [x] Vendored Tracy 0.15.0's public client and license at commit f2a4f2529e7e71844c9e434b877770a21ecf7587; all 89 files match their upstream Git blob hashes. Private optional client, local/on-demand CPU zones, no sampling/crash-handler conflict. Normal macros erase even unevaluated arguments; configured-header isolation avoids per-source flag changes invalidating the entire Makefile target.
- [x] Instrumented Continue requested/accepted, screen exit, world begin/end and progress begin/submit/end, plus pixel/snapshot/Quartz work, host round trip/execution and input waits. Regeneration changed only pages 10119, 102a6 and 1076e. All seven original instructions and isolated entries were verified; seven mutated-instruction negative controls reject. Initial normal/profile host/pixel/bootstrap checks and generated_block_accounting pass; independent production and configuration-correction reviews are clear.
- [x] Final app/replay/host/frame builds pass with Tracy ON and OFF. Both modes pass native_thread_host, native_thread_host_bootstrap, native_presentation_frames and generated_block_accounting (4/4 each). Strict game-worker season-day and same-save-continue replays pass ON; same-save-continue also passes OFF. Replays use CM_ENGLISH_RULES_ORIGINAL=1 because these existing references predate the separate seven-bench change. No new gameplay capture or performance claim.
- [x] OFF/ON Makefile flags are byte-identical. Switching OFF rebuilt the nine instrumented units plus one concurrently edited transfer-manager unit, without rebuilding other generated pages. The restored normal app has no exported Tracy symbols or selected instrumentation strings. Task-scoped diff checks and independent reviews pass; docs/aot-port.md documents collection and interpretation.
- [x] At initial delivery, direct collector verification was blocked by local socket binding EPERM. The normal installer stopped with `Cannot check whether the game is running`; git staging failed creating `.git/index.lock` (`Operation not permitted`). That delivery restored CM_ENABLE_TRACY=OFF and did not install, commit or push. Evidence: `.local/tracy-work/verification.json` and adjacent logs.
- [x] Victor subsequently installed the profiling build and supplied `~/Downloads/continue.tracy`. Tracy 0.15.0 exports 507,629 CPU zones and 94 messages. The observed interval from screen-monitor Continue exit (88.980981008 s) to the next input-queue wait (93.641827687 s) is 4.660846679 s, not an exact click-to-completion measure. Its 58 presentations take 88.811956 ms inclusive; synchronous main dispatch totals 274.306766 ms, overlapping presentation. After the last progress-end message, 19,019 dispatch round trips take 169.669159 ms within 366.269233 ms before input waiting resumes. No performance change or speedup is claimed. Derived data: `.local/tracy-analysis/continue-20261116/summary.json` and CSV exports.
- [x] Named all 57 production UI dispatch sites with separate caller/main scopes; added 65 guarded daily call/post-call markers, day-loop iterations, screen entry/rebuild and Continue cleanup. The original callable bodies/order are unchanged; OFF erases all new arguments. Finish line: focused host/marker/replay checks in both modes and a profiling app ready for the next owner capture.
- [x] Independent review matched all 130 instruction guards and verified native service names, callable lifetime/qualification, exceptions, config/link coverage and every UI label. It found post-call addresses shared by bypass branches; these now say `after`, with attribution requiring a matching begin. Correction review is clear. Generator guard tests and the OFF undefined-argument smoke pass.
- [x] App/replay/host/frame builds and all five focused checks pass with Tracy OFF and ON: native_thread_host, native_thread_host_bootstrap, native_presentation_frames, generated_block_accounting and generated_profiling_boundaries. Both strict worker captures (season-day and same-save-continue) pass in each mode, using CM_ENGLISH_RULES_ORIGINAL=1 for references predating the separate bench change. OFF has no selected Tracy strings/symbols; ON contains the new labels. Final configuration is ON. No new gameplay capture or performance claim.
- [x] Generation changed only page_10119. Initial verification canonicalized the build-directory alias, invalidating Makefile flags and triggering excess compilation; interrupted it, restored the normal .local/current/build path and completed the required rebuild. Subsequent OFF/ON flags are byte-identical and switching ON rebuilt only the eleven configured units. Evidence: .local/tracy-detail-work/verification.json and adjacent logs.
- [x] Final normal installer stopped with `Cannot check whether the game is running`; task-only staging failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. Built profiling app is ready for `tools/dev.sh install` from Victor's terminal with the game closed; all unrelated work is preserved.
- [x] Owner supplied `~/Downloads/continue-v2.tracy` (30 MiB).
- [x] Analyzed 6,006,270 zones and 2,345,531 messages from the detailed capture. Five explicit Continue-command-to-next-input-wait intervals lasted 1.789, 2.323, 3.104, 4.464 and 10.481 s. These cover different advances, not repeat benchmarks. Paired markers ignore unmatched branch-join `after`s and group equal timestamps: Tracy's message insertion can reverse ties, so a naive stack invents long nested date-difference calls. Corrected parsing leaves no ambiguous begins; only expected join markers and one capture-end pending UI service remain. Evidence: `.local/tracy-analysis/continue-v2-20261116/summary.json`, raw CSVs and analyzer.
- [x] The generated driver 0x101cb9d0 (MATCH_DAY.CPP source-pool evidence; calls match-engine 0x101d3f60 and background driver 0x101cd5c0) accounts for 29.7–71.3% of these observed intervals, including 6.438 s of the longest 10.481 s. This is inclusive elapsed time, not pure CPU or a promised speedup. A single existing same-save-continue replay with guest sampling passes its final-state check (CM_ENGLISH_RULES_ORIGINAL=1): 5,952 samples, 36.4% inclusive in this driver and 33.8% in match-engine entry 0x101d3f60. Native-PC self attribution remains unreliable; 28.2% lands on the generic import bridge. No new gameplay capture.
- [x] First three return-to-screen tails show 10,067–10,317 requests each to adaptive_canvas and window_bounds; combined cost 152.311–167.968 ms in 314.435–374.699 ms tails. The fourth tail has only one pair; the fifth also contains 132 presentations and is not an equivalent tail. Independent raw-data review confirms the first tail and longest driver sum. Caller/main/request/presentation durations overlap and must not be summed as separate costs.
- [x] Read-only code audit identifies monitor -> request_adaptive_screen -> adaptive_canvas on every group-0 loop before dirty-screen checks, and pump_events -> track_mouse -> GetMouse -> window_bounds despite the existing pointer cache. No production code changed during analysis.
- [x] Geometry snapshot and bounded match-day follow-ups were approved and implemented; measured results and remaining environment limits are recorded in the work section above. The driver's entire inclusive time is not removable overhead.



## Now: save-phase timing and safe background work (2026-11-16)

Victor approved profiling save preparation/compression/IO and separating only work that can own complete consistent data. Preserve serialized bytes, synchronous success/error semantics and recovery. Use existing captures and disposable fixtures, no new gameplay capture.

- [x] Added `cm-save-io-benchmark` using already serialized opaque save bytes, 64 KiB native writes and disposable staging. Five runs each of 18,667,999 and 85,358,577-byte existing saves preserve all output bytes. Final median total native IO/confirmation/cleanup: 20.962/42.235 ms; cleanup alone 0.214/0.230 ms. These measure clean staged IO, not serialization/compression, actual game write sizes, large stale-folder sweeps or full save latency. Logs: `.local/save-io-final-{small,large}.jsonl`.
- [x] Independent audit confirms promotion must complete before original r3/save markers/companion persistence are committed. A background promotion with early return would require a pending-save protocol and could restore stale markers after simulation. NativeDataForks is not shared-thread safe. Post-confirmation cleanup is transferable but its measured ~0.2 ms cost does not justify a new worker/lifecycle.
- [x] Retained production save behavior: no measured background change justified. Found a diagnostic use-after-free while profiling a stale capture: SIGPROF could read State during Memory destruction on exception. Added a local ProfileStop guard to cm-world-replay, stopping sampling before State unwinds. The same failing capture now returns exit 1 with its divergence instead of SIGSEGV; independent correction review is clear.
- [x] Benchmark/checker builds pass. native_filesystem and native_quick_save_destination pass (4.63 s); the complete existing season-day replay with profiling passes in 23.977 s and writes its samples, validating normal profiler completion as well as failure cleanup. No simulation/save-format change or new gameplay capture.
- [ ] Remaining phase distribution is unmeasured: existing ui/game-save2 stops at SetRect input r20 (PC 0x10bf7b88), including with original screen/display/main overrides; ui/game-save stops at import PC 0x10bf7c34. These captures cannot establish a current full-save profile and were not counted as passes. No new capture was made. The initial unrelated transfer-manager link inconsistency cleared after concurrent objects/archive were rebuilt; no transfer-manager source was edited.
- [x] Normal staging of the new diagnostic tool failed creating `.git/index.lock` (`Operation not permitted`); no commit/push occurred. No game installation is needed because this turn changes no production game code. Unrelated edits preserved.

## Now: prepare presentation frames off main (2026-11-16)

Victor approved measuring and reducing presentation waits. Finish line: move immutable raster preparation out of AppKit's event thread, retain frame/display order and exact rendered pixels, and keep only measured improvements. No new gameplay capture.

- [x] Independent read-only audit identified the bounded extraction: game-owned pixel/vector snapshots already exist, while both CFData copies and CGImage construction were on main. Keep vector drawing and its font cache on main to retain backing-scale detail. Apple drawing documentation and the local CGDataProvider release-callback contract support this ownership boundary.
- [x] Added RAII Quartz frames and data providers owning transferred raster vectors/aliased immutable drawing backgrounds. Prepare on the existing game worker, synchronously install/display on main. No extra worker, queued/dropped frame, guest-memory alias, renderer or simulation change. Independent review caught an optional-background provider-failure fallback; corrected and reviewed.
- [x] New headless checker passes raw bytes/metadata/padded stride and rendered pixels at 1x/2x/4x against the prior CFData construction, including a deliberate pixel-change negative control, lvalue isolation, 24 ordered worker/main handoffs, post-worker image lifetime, retained-background release and invalid geometry/buffers. Allocation-failure fallback remains source-reviewed.
- [x] Five alternating timing pairs per case on existing 800x600 native and 1280x900 search captures. Median preparation (including existing guest copy/drawing snapshot): 0.105308 -> 0.0496422 ms and 0.269551 -> 0.130916 ms (52.86%/51.43% reduction). Including forced background rasterization: 0.477021 -> 0.419044 ms and 1.11553 -> 0.949062 ms (12.15%/14.92%). These isolated measurements exclude AppKit/window latency and do not imply a whole-game speedup. Evidence: `.local/presentation-frame-bench-{native,wide}.jsonl`. No new gameplay capture.
- [x] Independent production/correction reviews clear. Final app/checker builds pass; all four focused checks pass (6.46 s): native_presentation_frames, native_vector_drawing, native_thread_host, native_thread_host_bootstrap. Explicitly link the existing vector checker to CoreGraphics (its shared-runtime linkage had dropped that framework). Logs: `.local/presentation-frame-final-build.log` and `.local/presentation-frame-final-tests.log`.
- [x] Optional AddressSanitizer checker compiled but hung without output and was interrupted. A separate minimal ASan executable also timed out before reaching main; sanitizer evidence is unavailable in this environment and is not counted as a pass. Native window timing/interaction remains outside these headless checks.
- [x] Normal installer stopped with `Cannot check whether the game is running`; normal git staging failed creating `.git/index.lock` (`Operation not permitted`). No installation, commit or push occurred. App is built for `tools/dev.sh install` in Victor's terminal with the game closed; unrelated edits preserved.

## Now: independent AppKit and game threads (2026-11-16)

Victor authorized keeping the native interface responsive while a dedicated thread owns the game. Prefer modern library facilities where they help; preserve sequential simulation, RNG, saves and original event dispatch boundaries.

- [x] Audited the UI boundary and dispatched a separate read-only host-service audit. Use Apple's main dispatch queue for AppKit requests and C++ synchronization for ownership/lifetime. A dedicated worker needs the existing main-thread stack budget: original callback snapshots alone can exceed 300 KiB, so the default secondary-thread stack is insufficient.
- [x] Implemented the main-thread executor, continuous host event service, copied presentation/input boundary and worker lifecycle, including print dialogs, shared preference state and pre-UI Finder message buffering. Guest state/callbacks/save handling remain on one worker. Pointer/layout invalidation and command revisions avoid stale cached host state; modal sessions are served and closed in stack order.
- [x] Controlled 250 ms busy-worker fixture keeps the main run loop active, preserves FIFO input/flush masks, wakes blocked input consumers and propagates exceptions. Callback ABI and worker hardware-fault/main-thread diagnostics checks pass. A captured-owner regression caught callable retention: the worker now directly owns the function, clears the unspecified moved-from parameter and releases captures before main stops servicing requests; the promise owns only the result/error. Final consolidated tests below.
- [x] Strict worker replays reach the expected state for `season-day` and `same-save-continue`, using `CM_ENGLISH_RULES_ORIGINAL=1` because those references predate the separately requested seven-player bench. Five alternating main/worker timing pairs per capture also match expected state: medians day 16.068/15.636 s, week 9.337/9.413 s. Some day runs overlapped other checks, so these are throughput diagnostics, not a speedup claim or a live UI-overhead measurement. No new gameplay/career capture.
- [x] WindowServer access limits native window/input tests in this session (unavailable fixture window, no active/key window); the original HEAD input checker rebuilt separately fails with the same `missing event kind 3, active=0, keyWindow=0`. Native modal/window interaction and click-to-first-progress latency were not confirmed here. This is separate from the passing headless responsiveness/ABI checks.
- [x] Independent read-only boundary audit and concurrency diff/correction reviews completed; no remaining concrete findings. No exact code-review skill was available. Documented ownership, stack budget, captured-state checks and the `CM_AOT_COOPERATIVE_UI=1` diagnostic fallback.
- [x] Final app and focused checker builds pass. All six selected checks pass (4.34 s): native_thread_host, native_thread_host_bootstrap, native_worker_fault, native_worker_callback_abi, native_filesystem and english_premier_bench. Strict day/week worker replays pass again. Logs: `.local/thread-final-build.log`, `.local/thread-final-tests.log`, `.local/thread-final-day.log`, `.local/thread-final-week.log`. Native AppKit fixtures remain limited: native_thread_host_ui cannot access its window, and native_worker_callbacks cannot receive a real launch notification; the cooperative callback path fails the same launch check. These are not counted as passes.
- [x] Normal installation stopped with `Cannot check whether the game is running`; normal staging failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. The built app is ready for `tools/dev.sh install` from Victor's terminal with the game closed. Unrelated changes preserved.

## Investigation: Continue startup responsiveness (2026-11-16)

- [x] Traced the Continue action (1000 in common handler 0x102a54b0), original screen manager 0x1073c730 and phase loop 0x10119530. The game executes synchronously on the AppKit main thread; `NativeUI::poll` services host events only at cooperative boundaries. A long interval between these boundaries can leave the window unresponsive before visible progress. The native idle throttle itself is only up to 8 ms; its budget does not explain seconds of delay.
- [x] Replayed the existing `same-save-continue` capture once with timing and guest profiling: completed in 10.66 s wall / 10.38 s CPU, 4,180 samples. Evidence: `.local/continue-investigation.log` and `.local/continue-investigation.samples`. This measures the whole captured week, not click-to-first-progress latency, and does not reproduce or attribute Victor's reported 2–3 s pause. No live game, new gameplay capture or production change.
- [ ] If pursuing a fix, measure accepted Continue, screen exit, first progress presentation and longest AppKit-poll gap separately; identify the blocking routine before choosing optimization or safe presentation/event-service boundaries. Main-thread architecture explains the beachball mechanism; the dominant routine in the reported pause remains unconfirmed.

## Now: Premier League seven-player bench (2026-11-16)

Victor requested seven named substitutes instead of five in Premier League matches; keep the three-substitution allowance.

- [x] Located the league's serialized bench byte (+0x46), substitution byte (+0x47), and packed fixture byte (+0x4e). Pending fixtures are persisted separately from league rules.
- [x] Configure new seasons and migrate successfully loaded Premier League rules/pending fixtures; retain played fixtures, other competitions and the existing save layout. The three-substitution allowance is unchanged. Only generated pages 1048a and 104a8 changed.
- [x] Manual production diff review against the original load/fixture boundaries is clear (no exact code-review skill was available). App and focused checkers build. Passed english_competition_rules (3.47s), eng_prm_equivalence with the original-rule override (4.24s), generated_block_accounting (4.52s), and english_premier_bench (0.47s). Native serializer checks use an existing capture and disposable backing: all 16 substitution nibbles, played/other-competition exclusions, lazy year loading, byte-exact fixture save/reload, full league readers, original override, failed-load exclusion and a one-byte league writer delta. No live gameplay/career QA.
- [x] Corrected test setup to initialize the caller-owned I/O success flag. The original league serializer writes transient standings pointers, so a full file comparison across different allocations is invalid; the league writer delta now compares the same loaded object at 5/7, while both complete readers verify their respective policies. Fixture serialization remains byte-exact across reloads. No production correction was needed.
- [x] Normal installation stopped with `Cannot check whether the game is running`; normal staging failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. Built app is ready for `tools/dev.sh install` from Victor's terminal with the game closed. Unrelated changes preserved.

## Now: adaptive club Next Match (2026-11-16)

Victor authorized adapting the remaining main club section with shared layout components, keeping original fonts, colors, localized text, controls, simulation and New Screens fallback.

- [x] Audited original copied-fixture history, true tab navigation and actions 38/39, normal/national/empty branches and rich-text emission. Reused the existing capture; its absent player-history archives use the existing temporary size=-1 fixture convention, restored before layout checks.
- [x] Added bounded Next Match panels using shared Yoga tracks, all local main club sections now opt in, preserving original construction before layout. More body rows initialize their original unit weights and clamp scroll. Independent review identified same-row left/value rich groups; fixed by following each base and its link emission order. Correction review is clear. No new exact-PC hook or module reconstruction.
- [x] Independent production review and correction review complete. App/checker builds pass. Four focused checks pass: adaptive_gui_next_match_state (8.30s), club_tables_state (13.58s), club_info_state (13.86s), memory (3.70s). The new check covers genuine tab/date commands, own/opponent club builds, national eligibility, six sizes, classic/off, empty messages, controlled same-row rich groups and >30-row overflow, link hit bounds and fixture/player/statistics/history/time/RNG/ABI preservation. Corrected the test's non-universal body-link assumption: the opponent's original competition branch is plain text; its separate heading link is now explicitly hit-tested. No gameplay/new capture; archive-dependent rows remain limited to captured current-season data.
- [x] Normal installer stopped with `Cannot check whether the game is running`; normal git staging failed creating `.git/index.lock` (`Operation not permitted`). No install, commit or push occurred. The app is built and the user terminal can run `tools/dev.sh install`. Unrelated edits preserved.

## Now: club information and shared adaptive chrome (2026-11-16)

Victor authorized General Info and Stats next, and reported the left sidebar and bottom day/match-processing bar still using legacy bounds. Preserve original typography, colors, translations, commands, simulation and New Screens fallback.

- [x] Audited General Info/Stats public branches, original staff scroll and whole-cell links; identified sidebar builder 0x102a1070 and processing 0x1076e5f0, including history-free Continue intervals and partial repaints.
- [x] General Info/Stats share bounded Yoga tracks with finance, preserving original values and commands; staff capacity grows up to 30 rows with the original scroll clamp. Added 38 audited sidebar/status/progress constants and one narrowly gated sidebar bitmap extension. Independent review caught fixed-size artwork and a row-buffer type mismatch; both corrected and reviewed. Regeneration changed only pages 102a1/4/5, 1076e and 10726.
- [x] Independent production review and focused checks complete; app/checker builds pass. All seven selected checks pass: adaptive_gui_club_info_state (10.98s), chrome_state (4.55s), finances_state (8.61s), club_tables_state (13.83s), tactics_state (1.54s), memory (0.05s), generated_block_accounting (4.80s). Checks use the existing disposable capture, own/foreign/national branches, original View/link commands, staff scrolling, record/RNG/ABI preservation, actual partial repaint rectangles/pixels, a synthetic sidebar image and classic fallback. No gameplay or new capture.
- [x] Tests caught and resolved two presentation defects: status top preserves original 0x226=550 via H-50, and newly exposed staff rows receive original unit row weights before refresh. Reviewed both fixes. Corrected a test-only assumption about Stats' original -1 scroll sentinel; visibility now follows the renderer's first visible control. All 38 geometry constants reproduce their original values at 800x600.
- [x] Normal installation stopped with `Cannot check whether the game is running`. Normal git staging failed creating `.git/index.lock` (`Operation not permitted`); no commit/push or installation occurred. The app is built; user terminal can run `tools/dev.sh install`. Unrelated changes preserved.

## Now: adaptive club finances (2026-11-16)

Victor authorized expanding club Finances with the shared adaptive components. Preserve fonts, colors, localized labels, original commands and accounting behind New Screens.

- [x] Mapped club section 5, history27 low-bit views 2/4/8, builder 0x1002f1e0, View command32 and original account/budget queries. General Info/Stats and unavailable finance remain excluded.
- [x] Added bounded Yoga tracks for both five-column financial layers, original column weights/14-row capacity, separator, heading/View/Print and section tabs. Existing read-only club-control helper preserves ownership/absence gates; the already-hooked club bottom keeps original finance construction geometry. No new generator hook or module reconstruction.
- [x] Independent production review found no issue; app/checker builds pass. Three focused checks pass: adaptive_gui_finances_state (5.87s), adaptive_gui_memory (0.59s), adaptive_gui_club_tables_state (10.61s). Finance coverage compares original values/styles/actions at six sizes, original View popup/commands, disabled/ownership/holiday/away/national/network gates, pre-refresh overflow, ledger/budget-cache/history/RNG and presentation guest ABI/stack. The fixture was corrected to use DISPLAY's nested pointer pass for open menus; no production change was needed. No new gameplay capture.
- [x] Attempted normal installation: stopped with `Cannot check whether the game is running`. Normal staging of the two new finance files failed creating `.git/index.lock` (`Operation not permitted`). Installation and commit/push remain undone; use `tools/dev.sh install` in the user terminal. Unrelated changes were preserved.

## Open: TRANSFER_MANAGER.CPP follow-ups (2026-11-16)

All 214 routines are C++ in production; 127 native-first, 87 in the earlier instruction-by-instruction style (`transfer_manager_routines.inc`), to move to the native family when touched.

- The valuation and schedule checks now follow the Date owner. The `season-day` input is absent from the current capture set. Use the available reference and league weeks for transfer rules.
- `transfer_manager_native_equivalence` takes ~45 min (all 127 entries, mutations, call trace); consider a lighter CTest and keep the full run for deliveries.

## Now: Yoga contract negotiation form (2026-11-16)

Victor authorized adapting contract negotiation next. Reuse Yoga form components; preserve original fonts, colors, localized text, commands, negotiation rules and the New Screens fallback.

- [x] Audited original negotiation opener/builder/handler (0x100960d0/0x100965c0, 0x10096c60, 0x10097b70), all three tab builders/commands, the embedded manager draft and separate requested-terms object. Reproduced private Basic/Bonuses/Clauses renders from the existing capture. No negotiation rule or original builder changed.
- [x] Added bounded Yoga field tracks, original title/subtitle/tab/footer anchors and compact buttons for local playing roles/tabs. Preserve text/font/color/actions, popup ownership, control order/history indices, visible rows and independent scroll positions. Off/800x600, staff forms and confirmation screens retain their existing layout. Independent production review found and corrected the 22px overflow gutter and the clauses overlay's 8px vertical inset; the correction review is clean.
- [x] Built the official app and shared checker. Three focused CTests pass: adaptive_gui_contract_state (15.77s), adaptive_gui_memory and adaptive_gui_proposal_state (16.28s together). Contract coverage includes all three tabs at six sizes, overflow before the first AutoGrid refresh, original hit tests/menus/incremental edits, original/adaptive byte-identical renewal/outfield/keeper/new/linked outcomes and confirmation-entry/Cancel behavior. Layout passes preserve draft/requested terms, records/history, RNG and guest ABI/stack. Linked coverage uses a separately constructed unpublished offer; independent source review confirms its ownership. Submission to the persistent ledger and published/accepted-transfer flows are outside this layout check. Corrected fixture assumptions about available keeper controls, independent grid scrolling and requested-term cleanup on confirmation are not production changes. No new module reconstruction or gameplay capture.
- [x] Normal installer could not check whether the game was running; Victor subsequently visually approved the result ("Ficou ótimo!"), confirmed 2026-11-16.
- [ ] Commit/push: staging the two new contract files cannot create `.git/index.lock` (`Operation not permitted`). No commit/push was made; all changes remain in the working tree and unrelated work is preserved.

## Now: Yoga transfer proposal form (2026-11-16)

Victor authorized adapting the transfer proposal first, extending the reusable Yoga form components. Preserve original fonts, colors, localized text, negotiation behavior and the New Screens compatibility toggle.

- [x] Audited the existing C++ proposal builder/opener/handler (0x10417b60/0x10417590/0x1041b600), fee/clauses, rich links, exchange lists, amount menus and 2/3/4-button footers using the existing disposable capture. No original builder or negotiation command changed.
- [x] Added reusable Yoga tracks for sections/columns and a proposal adapter behind New Screens. Forms cap their width/row spacing, retain measured text/link offsets, expose wrapped introduction rows and use compact footers. Original control order/history indices, fonts/colors/localized labels and popup ownership remain intact; explicit bounds survive incremental redraw. Off/800x600 are unchanged.
- [x] Built the final official app and shared checker. All three focused CTests passed in 28.35s: adaptive_gui_memory, adaptive_gui_filter_state and adaptive_gui_proposal_state. Proposal coverage includes seven states: new discard/confirmation, existing, pending, incoming with/without delay, and five-player exchange/removal; six sizes, active conditional links, incremental redraw, original menu input/commands and transaction outcomes. Layout preserves draft/records/history/list headers, RNG and guest ABI/stack. Manual production source review and private capture renders checked the geometry; negotiated reset/competing-bid flows remain source-reviewed. No new module reconstruction or gameplay capture.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-16.
- [ ] Commit/push: staging the two new proposal files cannot create `.git/index.lock` (`Operation not permitted`). Changes remain in the working tree; no commit/push was made and unrelated work was preserved.

## Now: Yoga pilot for search filters (2026-11-15)

Victor authorized a native Yoga layout pilot for the Search Filters form, behind New Screens. Keep original fonts, colors, localized labels, field values and Apply/Cancel behavior. Use the existing renderer and publish identical drawing/input bounds.

- [x] Audited the original filter opener/builder/handler (0x10329ea0/0x10329fd0/0x103308c0), seven overlay grids, conditional fields and draft transaction. Player filters have 14/16 rows; Staff uses seven and different age bands. No new exact-PC hook or module reconstruction.
- [x] Vendored the unmodified MIT-licensed Yoga v3.2.2 native core at commit 8e31207cf5d5e6bd9ec06b55a5a5b2d492dde2d9. Its isolated static targets expose only form bounds to the game; the license is packaged with both apps. Added the reusable form shell, bounded panel growth and original drawing/input adapter behind New Screens.
- [x] Reviewed the new production layout and integration against the original builder/handler. Yoga nodes/config use scoped ownership (including vector-allocation failure), pixel rounding stays at one logical pixel, and guest refresh calls preserve registers/stack. No renderer, font, color, translation or simulation change. No code-review skill was available; this was a manual source review.
- [x] Inspected private Player General and Staff Attributes 1280x900 renders from the existing capture. Checked the vendored core against the pinned upstream byte-for-byte and verified the MIT notice in the built app. Finite forms cap width/row spacing; no gameplay capture was created.
- [x] Built the final app and shared checker with the reviewed Yoga ownership implementation. Focused checks passed: adaptive_gui_memory, adaptive_gui_search_state, adaptive_gui_recruitment_state and adaptive_gui_filter_state. The final filter/memory run passed in 17.36s. Filter coverage uses all five presets, both tabs, seven sizes, conditional text/range/job/nation/base fields, original popup input, tab changes, attribute increment, Clear and byte-identical original/adaptive Apply/Cancel outcomes. Layout passes retain query/draft, persisted presets, registers/stack and RNG. Initial fixture assumptions were corrected to the original Staff age bands and Scout's deliberate absence of a text field; those failures are not counted as passes.
- [x] Installed and visually approved by Victor (screenshot of Player Search Filters; "Ficou ótimo!"), confirmed 2026-11-16.
- [ ] Commit/push: staging the new form/Yoga files cannot create `.git/index.lock` (`Operation not permitted`). Changes remain in the working tree; no commit/push was made and unrelated changes were preserved.

## Now: adaptive Shortlist and Scout tabs (2026-11-16)

Victor authorized completing the recruitment screen family with Shortlist and the Scout tabs. Reuse the search layout while preserving original fonts, colors, translations, reports, selection and actions; New Screens off retains the original experience.

- [x] Audit original mode-specific geometry, rich-text descriptions, reports and empty/locked/disabled states. Scout club assignments add a centered rich-text grid with staff/club links and a pager-dependent right edge; other descriptions use the existing standalone recipe. No new generator hook or module reconstruction.
- [x] Extend the existing gate to all four recruitment modes and stretch the linked description exactly once, moving its measured text/link spans together. Keep original rows, handlers, Report layout, locked badges and disabled-control semantics. Independent production review has no findings; Player/Staff descriptions remain on their existing path.
- [x] Extend the shared checker with original empty Shortlist/Scout sessions, unavailable Scout8, transient lock markers and independent copies of 35 original query results. Exercise General/Notes, ordering/pagination, selection/filter input and the original club-assignment description with/without a pager, including odd width 801. Compare full control semantics, registers/stack, query/cache, records/RNG and persisted SEARCH_MGR presets. No add/remove/assignment/save handler runs.
- [x] Inspected private 1280x900 Shortlist and Scout renders from the same temporary records. Original fonts/colors, description links, pagination, tabs and footer are aligned. Populated career scouting reports remain source-reviewed; the shared Report geometry retains its existing controlled coverage. No new gameplay capture or saved career mutation.
- [x] Diagnosed a stale shared layout object during the parallel runtime build: a private freshly compiled copy passed the same Scout description fixture without changing production or expectations. Forced the official layout object to rebuild and relinked the app/checker before final verification.
- [x] Final official app/checker builds pass, and all three selected CTests pass: adaptive_gui_memory, adaptive_gui_search_state and adaptive_gui_recruitment_state. This rerun uses the rebuilt shared layout object; the earlier stale-object failure is not counted as a pass.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-15.
- [ ] Commit/push: staging `native/adaptive_search_checks.hpp` cannot create `.git/index.lock` (`Operation not permitted`). No commit or push was made; unrelated concurrent changes remain intact.

## Now: adaptive Player & Staff Search (2026-11-15)

Victor authorized adapting the search results with the shared table layout. Keep original fonts, colors, localized labels, filtering, sorting, selection and actions; New Screens off retains the original layout.

- [x] Audit the original search opener/builder, Player and Staff views, filters, result cache, pagination, selection overlays and rich-text report links. Shortlist, scout tabs, filter dialogs, secondary groups and network sessions remain outside the adaptive gate.
- [x] Extend the shared table layout and eligibility gate. Expand columns, anchor funds/pagination/toolbars and the direct footer, and expose additional rows using the original pagination capacity (up to 30 body rows). Preserve original text, search data, sorting/filtering and actions. Regenerated only the two pages containing the new audited height/capacity hooks.
- [x] Independent production review found and corrected a footer/tab collision at height 645; no remaining production findings. App and checker builds pass. Inspected Player and Staff renders at 1280x900 and the short-window Player render at 1200x645 from the existing capture; all retain the original appearance and aligned controls. No new gameplay capture or module reconstruction.
- [x] Five focused checks pass: adaptive buffers, squad state, club-table state, generated block accounting, and the registered Search command run directly after correcting fixture expectations. Search covers seven Player and three Staff primary views at 800/1280, General at seven sizes, original result-list order and page membership, ascending/descending Name sort, real menu/result/pager/selection/filter input, and unchanged text/style/actions, query/cache, registers/stack, records and RNG around the added layout pass. The capture's font-two height is 18px, giving 28 body rows at height 900; tall windows cap at 30.
- [x] Controlled Report cells validate expanded base text and clickable club links against independent bounds; populated original scouting reports remain source-reviewed. No shortlist edit, filter application, profile action or persistent-search Save action was dispatched. Final checker and app builds pass after the concurrent runtime recompilation. Existing translations are reused; no new labels.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-16.
- [ ] Commit/push: staging `native/adaptive_search_checks.hpp` cannot create `.git/index.lock` (`Operation not permitted`). No commit or push was made; unrelated concurrent changes are preserved.

## Now: adaptive player Injuries and History tabs (2026-11-15)

Victor authorized adapting Injuries & Bans and History to complete the player's main tabs. Keep original fonts, colors, localized text, data, actions and New Screens fallback.

- [x] Audit Injuries & Bans (10397aa0) and History (103a3e00), including all five History selectors, conditional Manager Stats, career headers, event filters/pagination, explicit text/link bounds and distinct status gates.
- [x] Extend the shared details layout and eligibility gate to both tabs. Preserve original rows, localized text, fonts/colors and actions. History menus/headings keep their height while tables and summary share extra space; event pagination follows the right edge. No new module reconstruction or generator hooks.
- [x] Independent production review: corrected the rare >100-event pager so arrows and counter follow the right edge; no remaining production findings. Existing-capture renders of Injuries and four History views at 1280x900 retain original appearance and coherent geometry.
- [x] Final app/checker builds and all nine focused checks pass after the concurrent runtime rebuild: eight CTests (Injuries, existing adaptive families/settings and generated block accounting), plus the exact registered History command run directly with exit 0. History covers outfield/GK players, four views and six sizes, full text/style/action semantics, registers/stack/RNG/records/cache/scroll preservation, original View-menu and club-link hits, disabled preference and selector/status guards.
- [x] Rare presentation cases use controlled fixtures: injury club/match links, event rich text with/without a scrollbar, the original pager helper (including disabled arrows), and a private twelve-season display cache exercising the career header's 20px gutter with scroll 3. Current-season career rows come from captured records; missing archives are explicitly modeled and restored, and Bans is empty. Conditional Manager Stats and unpopulated formatters are source-reviewed, not positively exercised. No saved career or new gameplay capture was created. Canonical popup refresh and independent ownership of cloned GUIO render caches were corrected in the checker only.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-15.
- [ ] Commit/push: staging cannot create `.git/index.lock` (`Operation not permitted`). No commit or push was made; unrelated concurrent changes are preserved.

## Now: adaptive player Contract and Transfer tabs (2026-11-15)

Victor authorized the next details-layout consumers: the player's Contract and Transfer tabs. Preserve original fonts, colors, localized text, actions and New Screens fallback. Negotiation modals and other tabs remain outside this delivery.

- [x] Audit original Contract (103985a0) and Transfer (103998e0): both use two-column details above the shared summary. Preserve their distinct role/status exclusions, original fields/actions/scroll and conditional data builders. Contract loan rich text is left-aligned, including hyperlink offsets with the scrollbar gutter.
- [x] Generalize the shared details recipe for two- and six-column bodies; extend the local/preference/player gate to tabs 3 and 4. Preserve the original visible-row counts and text wrapping. App build passes; independent production review has no findings. No full module reconstruction or generator hooks were needed.
- [x] All seven focused CTests pass: adaptive buffers/settings, tactics, squad, club tables, Profile, Contract/Transfer and generated block accounting. New cases cover both tabs, goalkeeper/outfield players and six canvases, unchanged text/styles/actions/records/RNG, stack/register/scroll preservation, section/status/role gates, Action/history/value clicks, Contract loan text/links with and without overflow (scroll 3), and three offer-cell actions with private payloads. No negotiation handler or saved offer/loan is created.
- [x] Independent production/checker reviews are clean; inspected both 1280x900 renders from the existing capture. Original conditional contract/offer formatting remains source-reviewed; controlled GUIOs exercise the changed geometry/input paths. No new live gameplay capture.
- [x] Final app and checker build passed after the concurrent runtime changes triggered a full recompilation. Fixed only the missing `cm::aot::` qualification on `close_date_subsystem_audit()` in the concurrently moved failure reporter; that one-line integration fix was reviewed, and the rest of the parallel work was preserved.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-15.
- [ ] Commit/push: staging still cannot create `.git/index.lock` (`Operation not permitted`). No commit or push was made; parallel runtime changes remain untouched apart from the reviewed qualification fix above.

## Now: adaptive player attributes profile (2026-11-15)

Victor authorized the player's main attributes screen as the first consumer of a reusable details layout. Preserve original fonts, colors, localization, actions and New Screens fallback; other profile tabs stay outside this delivery.

- [x] Audit the original profile shell, playing-role gate, six-column attributes, seven-row summary and explicit rich-text/link rectangles. Goalkeepers share the playing layout; other tabs/roles and network sessions stay original.
- [x] Add a reusable details layout that shares extra height by panel row count, preserves fixed-height metadata and centers rich-text fragments with their links. Adapt the player's main profile, including Action and the loan row, without rebuilding the STAFF_SCREENS module or changing any labels.
- [x] Build the app/checker and pass all six focused checks: adaptive buffers/options, tactics, squad, club tables, new player profile and generated block accounting. The profile fixture covers outfield/GK records, six canvases, unchanged text/styles/actions/payloads and records/RNG, stack/register preservation, unsupported roles/status/sentinel IDs, disabled preference, actual Action/history clicks and an equivalent loan rich-text/link control with a real hit test. Fixed expected geometry catches incorrect shared helpers.
- [x] Independent production and checker reviews have no outstanding findings. Inspected the 1280x900 render from the existing capture. Conditional generation of an actual loan message and positively masked attributes remain original/source-reviewed; the fixture exercises equivalent loan controls without inventing any saved loan or dispatching its action. No new live gameplay capture or simulation change.
- [x] Installed and visually approved by Victor ("Ficou ótimo!"), confirmed 2026-11-15.
- [ ] Commit/push: `git add` again failed creating `.git/index.lock` (`Operation not permitted`); no commit or push was made.

## Now: runtime overhead of rewritten routines (2026-11-15)

Victor asked what can speed the game up now. Host sample of `season-day` (2026-11-15): generated PowerPC is ~4% of the day; `Memory::write<4>` 13.6% top of stack (about half from `guest::Frame`'s prologue), `Frame` itself ~6.5%, dispatcher/scope/glue layers ~11%, `std::uncaught_exceptions` ~1.4%.

- [x] `guest::Frame` saves GPRs in one copy and FPRs directly when the save area is certified and no observer wants the writes (same bytes; scalar path otherwise). `cm-memory-checks` covers bytes, path choice, restricted/Date observers and holes in either area. Strict replays of `season-day` and `same-save-continue` reach the recorded end state. 5 alternating `--timing` pairs: day -3.54% wall (4/5), week -5.80% wall (5/5). Commit afe0e1d4, pushed.
- [x] Hardware bounds (Victor approved 2026-11-15): cf91d7cd, pushed. Same-binary pairs vs `CM_AOT_EXACT_BOUNDS=1`: day -4.43% (4/5), week -4.60% (5/5). The hardware stop path was exercised only by forked tests, not in the app.
- [ ] Shrink the hot `ExactBounds` regions (list search, contract queries, match_eng_space, match_pl_context) to their preflight reads, each after showing the C++ reads only what the original reads.
- [ ] A non-throwing `Memory::mapped(address, size)` for preflights and host probes would replace most regions (review suggestion).
- [x] Frame copies (77b0d405): inline constant-size copies, direction-aware spans, bulk FPR restore. Day -3.25% (4/5), week -4.38% (5/5).
- [x] Inline guest stores (06ef9cc7): day -3.80% (5/5), week -2.02% (4/5). Not installed: the game was open; Victor installs with `tools/dev.sh install` after quitting.
- [x] `uncaught_exceptions` in every `Frame`: done 2026-11-23 with a per-thread pointer to the ABI count (see "speed is architecture" above). Earlier note: Exact alternatives need the running thread's `__cxa_eh_globals` (Itanium ABI layout) cached per run, or a thread-local lookup; risk and gain did not justify it yet.
- [ ] Calls between C++ owners (finding, 2026-11-15). A throwaway census in `run_until_from` (day capture, top 400 edges): ~135M dispatcher entries/day, nearly all C++ owner -> C++ owner: CFM glue 0x10781320 29.0M (bsearch/qsort comparators from stdlib_core and qsort4x), contract_manager 0x10082f20 14.6M, date 0x10715880 6.3M, club control 0x1014c2e0 5.3M, 0x10082f90 4.3M, transfer_manager 0x103ecef0 4.1M. Host-sample cost of the layers ~17% (try_modern_* 6.6%, dispatch_until 3.5% (mostly generated page-to-page dispatch), GuestDispatchScope 2%, run_leaf 1.5%, wrappers/switches the rest).
  - A direct path that skips `GuestDispatchScope` is exact only if nothing in the callee's extent records a context into the current scope: the exception runtime (0x10772698, 0x10772780, 0x10772810), setjmp/longjmp (0x10773eb0, 0x10773f30), and the quick save (screen_manager boundary owners and the hook at 0x102a5690). Imports can reach the last through guest callbacks, which the static graph does not show. With "no import, no indirect call, none of those routines in the original's closure", 36.6% of the census calls qualify (0x10082f20 and 0x10715880 among them); most others reach the assertion alert, which calls imports.
  - Keeping the scope (exact without analysis) saves only run_leaf and the wrappers (~2-3%).
  - Tried 2026-11-15 and reverted (no measured gain): the generator emitted `run_owner_directly` for the transfer-free in-place owners (674 of 2,754, closure computed from the export by `game_inventory.routine_graph`), `Cpu::call_in_place` took it without check instrumentation, and borrowed dispatch scopes refused recordings/transfers (abort). Strict replays reached their end states with 14.6M direct calls on season-day and 3.5M on the week, but 5 pairs gave day +1.11% and week +0.56% (2/5 faster each): only `call_in_place` callers (SHORTLIST, CONTRACT_MANAGER) use it, and ~6 ns saved per call is ~0.6% of the day. Most calls to transfer-free targets go through `c.call` (TRANSFER_MANAGER, STAFF_CONTRACTS, DATABASE). Patch, tools and tests kept in `.local/rewrites/direct-calls/`. Worth revisiting only together with typed direct calls (no `try_modern` lookup, no adapter) or by moving those callers to `call_in_place`.
  - Also tried and reverted 2026-11-16: C++ callers of the generic CFM glue (bsearch/qsort comparators, 29M calls/day) ran `try_modern_import_descriptor` directly in `run_until_from` and entered the destination owner-first, skipping the glue page's dispatch. Replays reached their end states with identical instruction counts, but 5 pairs gave day +2.54% (2/5) and week -0.58% (5/5): no measured win. Patch in `.local/rewrites/direct-calls/glue-fast-path.patch`. Pair-to-pair noise is now +-3-4% of a 14 s day, larger than these effects; the remaining layer costs need typed calls inside rewritten modules, not runtime shortcuts.
- [ ] Next candidates (unmeasured): bulk FPR restore in `Frame::leave`; LR/CR/back-chain stores; `uncaught_exceptions` in every `Frame`; direct calls between rewritten modules.

## Now: adaptive club calendar and transfers (2026-11-15)

Victor authorized adapting the Calendar and Transfers club pages with the shared layout. Preserve fonts, colors, localized labels, actions and the New Screens compatibility path.

- [x] Map both builders against the original: Transfers has seven views, season navigation and cached history; Calendar has fixture rows, explicit row-wide hit overrides and a full-canvas Cancel control. Both retain AutoGrid's 30-row limit and original scroll restoration.
- [x] Extend shared table/header/tab recipes to club sections 2 and 4, preserving the local/offline/preference gate and original 800x600 path. Calendar's explicit cell X overrides are updated before grid refresh; standalone anchoring now excludes grid-owned children.
- [x] All four adaptive GUI CTests and `generated_block_accounting` pass. New cases cover seven transfer views in current/previous seasons, both Calendar modes, six sizes (including 822px and 3200x1800), an actual Cancel click in the expanded corner, row/menu geometry, unchanged actions/payload order, records/RNG and stack/register preservation. Headless fixture I/O uses a disposable Files directory and the real file bridge; no mock I/O success or live gameplay capture.
- [x] Independent source review has no outstanding findings; app and checker build. Original handlers and localized labels remain unchanged.
- [x] Inspected private 1280x900 renders of both screens. The captured transfer history is empty, so populated transfer rows remain source-reviewed; Calendar uses 49 real rows. A separate controlled cell exercises the explicit-X form used by cancellable friendlies/tours without creating a saved event. No actual transfer or cancellation was submitted.
- [ ] Install: the final app is built; `tools/dev.sh install` stopped with `Cannot check whether the game is running`. Victor can run the same command with the game closed from his terminal.
- [ ] Commit/push: staging the layout files still cannot create `.git/index.lock` (`Operation not permitted`). Changes remain in the working tree; no commit or push was made.

## Now: shared adaptive screen layout and club squad (2026-11-15)

Victor authorized extracting the shared layout from tactics and adapting the full club squad page as its second consumer. Keep original fonts/colors/actions/localization and New Screens; original geometry remains the compatibility path.

- [x] Extract shared bounds, fixed/stretch/trailing/center anchors, footer and proportional panels (`screen_layout.hpp`); tactics v2 and the common title/subtitle use them. Register screen families centrally, keeping unsupported sections and network sessions at 800x600.
- [x] Apply the table recipe to the club squad's tabs, roster, headings and menus, republishing child drawing/hit rectangles. Taller windows reveal more rows within AutoGrid's original 30-row capacity; the original collection, sorting/filtering and actions remain.
- [x] `adaptive_gui_memory`, `adaptive_gui_tactics_state`, `adaptive_gui_roster_state` and `generated_block_accounting` pass. The roster fixture covers seven views, five canvas sizes, nonzero scroll, Name/Position sorting, menu clicks and unchanged actions/payload order, settings, player/club records and RNG. The added layout calls preserve registers, PC, temporaries and the touched stack including caller linkage. Original SCRMAN title/subtitle/monitor comparisons pass (37 cases plus corruption controls). Built the app and inspected a private controlled-fixture render; no new live gameplay capture.
- [x] Independent source review completed with no outstanding findings after isolating AutoGrid's caller-linkage writes on a scratch stack. Modal transitions were source-traced rather than played; owner gameplay QA remains with Victor.
- [x] Installed by Victor and visually approved, confirmed 2026-11-15 ("Ficou ótimo. Já instalei.").
- [ ] Commit/push: `git add native/screen_layout.hpp native/screen_layout.cpp` cannot create `.git/index.lock` (`Operation not permitted`). No commit or push was made.

## Now: tactics screen v2 (2026-11-15)

Victor requested the next adaptive tactics layout after DISPLAY.CPP, keeping the original fonts, colours and design, localized labels and the New Screens compatibility switch.

- [x] Balance the pitch and squad panels; keep at least 400 logical pixels for the primary list before adding supplementary columns. Use column-specific widths and reserve only columns available in the current view/match.
- [x] Align list rows and full-width backdrops; use compact equal footer buttons with matching click targets. Preserve the 800x600 layout when New Screens is off.
- [x] `adaptive_gui_memory` and `adaptive_gui_tactics_state` pass: seven canvas transitions, average-rating and instruction views, read-only screen, actual footer clicks, unchanged saved records/RNG, localization and the preference switch. Independent production review has no findings; runtime and app build.
- [x] Controlled 800x600 comparison against the pre-v2 builder passes with strict registers/full written memory and a corruption control (`.local/tactics-v2/baseline-comparison.log`). The historical `tactics_routines_ui` capture stops on r20 at `CarbonLib::GetDateTime`; running with `CM_TACTICS_ORIGINAL=1` reproduces the same stop. This replay is not counted as a pass.
- [x] Installed by Victor, confirmed 2026-11-15. Concurrent platform/save work was left untouched.
- [ ] Commit: repository staging remains restricted (`.git/index.lock: Operation not permitted`).

## Now: four simulation and feature fixes (2026-11-15)

Victor authorized correcting the injured-roster counts, year-boundary date intervals, locked national call-ups and underdog plans surviving career loads, including their simulation changes.

- [x] Fix both media injury queries. The focused checker passes 40 corrected-reference cases and rejects the raw-original bug in four controls; a deliberate medical-row corruption proves memory observation. Covers sparse/mixed rosters, the four-injury reaction threshold, pending medical updates and ordered RNG writes.
- [x] Fix signed day differences and year/day intervals; use accurate elapsed injury days for national call-ups. `date_equivalence` and `date_original_override` pass; strict comparisons amend only the authorized result fields, with independent calendar and old-bug controls.
- [x] Respect original national-squad lock/deadline permissions before changing the roster. `national_callup` passes, including atomic refusal, reserve/add-only locks, permitted replacements, capacity, deadlines, no-op and injury-date boundaries.
- [x] Clear armed underdog plans on load/new career, preserving active-scope restoration and inactive state. `debugging_club_results_fixture` passes for both modes, unchanged guest bytes and no allocation on an empty reset.
- [x] Review production changes and build the four checkers and `cm-native-prototype`. The date, national-call-up and club-result CTests pass. Final MEDIA fixture verification uses a separately linked checker against the successfully built runtime; a later shared rebuild was blocked by concurrent unfinished DISPLAY code, which was left untouched.
- [x] Included in the tactics-v2 app installed by Victor, confirmed 2026-11-15.
- [ ] Commit: staging is blocked by sandbox permissions (`.git/index.lock: Operation not permitted`).

## Now: complementary forced club results (2026-11-15)

- [x] Honor Win/Loss and Loss/Win when both opponents have recurring rules; other pairs still cancel only their club rules. Keep manual results and All Draw above club rules (Victor's request).
- [x] Replace the club-list hint with the new rule, translated for all 11 language IDs.
- [x] Reviewed the rule resolver, its eligibility/priority callers and localization indexing. The nine paired choices (original, queued and future fixtures), both quick-match outcomes, manual/day priority, inactive guest state/ordered RNG and persistence pass in `debugging_club_results_fixture`; `debugging_options` passes too. Built `cm-debug-match-results-checks`, `cm-debug-options-checks` and `cm-native-prototype`; no DISPLAY source changes.
- [x] Installed by Victor, confirmed 2026-11-15.
- [ ] Commit/push: staging is blocked by sandbox permissions (`.git/index.lock: Operation not permitted`); changes remain in the working tree.

## Now: DISPLAY.CPP (delivered 2026-11-15)

All 32 entries (13,178 instructions, 0x10718b40..0x10725a00) are C++ and routed (`native/display_*.cpp`, `tools/display_audit.py`, `cm-display-checks`), taking 0x10718b40/0x10718ba0 over from aggregate_object and 0x107259a0 from engine_initialization. Contract: `docs/cpp-rewrites.md`; open outcomes: `.local/rewrites/display/ledger.json`.

- [ ] 19 entries have no dispatched call in captures (network send, the table's lifecycle, drags, 0x1071aa10, 0x1071a1c0): fixtures only. Network games are not captured.
- [ ] Old owners' tests, not from this work: `test_aggregate_object_audit` / `test_engine_initialization_audit` pin a stale `SEMANTIC_REPLACEMENTS` length (963) and miss an isolated reference; the engine one also misses the hook at 0x103810d0 (taken over earlier).

## Now: HUMAN_MANAGER.CPP (delivered 2026-11-15)

All 62 entries (7,746 instructions, 0x10145af0..0x1014d560) are C++ and routed (`native/human_manager*.cpp`, `tools/human_manager_audit.py`, `cm-human-manager-checks`). Contract and quirks: `docs/cpp-rewrites.md`; open outcomes and proofs: `.local/rewrites/human_manager/ledger.json`.

- [ ] The census sees 10 entries dispatched in captures (plus the four they call); the rest rest on fixtures only.
- [ ] Text paths: the folder path routine 0x10746300 is answered in every case, so the paths 0x10147150, 0x10147310 and 0x10145af0 build are not compared with real folder output.

## Open after the 2026-11-15 commits (adaptive interface, Debugging features, substitutions, opening)

- [ ] Adaptive interface: tactics and the club squad/calendar/transfers now share layout rules; remaining screen families need their own explicit recipes. Remaining club sections and network sessions keep 800x600.
- Known failures, not caused by these changes: `ui_replay_tactics_views` stops at import PC `0x10bf7c34` (as on 2026-11-11); `main_program_fixtures` has 99 failures outside the changed bounds-event case (that case and its negative control pass alone).
- Bug audit of 2026-11-14 (evidence in `.local/audits/2026-11-14/` and `.local/audit-features-20261114/`):
  - Four findings were authorized and corrected on 2026-11-15; verification and delivery status are in the four-fix section above. The remaining position finding affects an event probability; a direct on-pitch performance penalty is not established.
  - [x] Date intervals: corrected the zero-day/two-day New Year error and national-call-up injury-day calculation.
  - [x] Convocar respects its own squad's lock; underdog plans clear at load/new-career boundaries.
  - [x] Ordinary saves delete before renaming and can report success after a failed rename (Victor chose it 2026-11-15). The bridge holds the writer's delete of the save back and the rename replaces it in one `renamex_np`; a failed replace keeps the old save, returns failure and restores the saved markers. `native_filesystem` (both File Manager paths, failure, another file's delete, name case; fails without the fix), `native_file_references`, `native_quick_save_destination`.
  - [x] Victor checked it in play (2026-11-15): ordinary save, save under a new name, and a failed save over a locked file (failure dialog, old save kept). Still untested: the case-sensitive volume branch and a nested writer between delete and rename (not reachable per the listing).
  - [x] Two media loops now query each occupied roster member's injury.
  - [ ] Out-of-position assessment uses always-true OR bit tests (the intended replacement is a behaviour decision); staging cleanup is not bound to the career that superseded a recovery file.

## Now: FINANCE.CPP (delivered 2026-11-14)

All 58 entries (18,706 instructions, 0x100f1000..0x10103600) are C++ and routed (`native/finance*.cpp`, `tools/finance_audit.py`, `cm-finance-checks`). Victor chose it from the 2026-11-13 inventory: the most generated time on the day. Contract and quirks: `docs/cpp-rewrites.md`; what was not compared to a return and the unreachability proofs: `.local/rewrites/finance/ledger.json`.

- [ ] Install: `tools/dev.sh install` refused because the game was running (2026-11-14). The build is ready.
- [ ] 33 of the 58 entries have no real call in any capture (fixtures only), among them the manager's constructor, the opening balances of a new game and the accounts read from a saved game. (The commit message says 36: it left out 0x100fefa0, 0x100ffec0 and 0x101006a0, which run inside the 28 real calls of 0x10101400.)
- [x] 0x101030c0 no longer reads address 0x10 (asked by Victor 2026-11-15): with no ground row, or a row that names no ground, the C++ posts no item and logs once. Neither state happens with the game's own data (the review traced both callers). The generated body is not guarded, so a pair with `CM_FINANCE_ORIGINAL=1` would differ on such a state.
- [ ] 0x100f84e0 (the CD folder check in the manager's constructor) stops its name merge on whatever the frame holds at +0x81 onward; not in the stack contract because no capture reaches it. The C++ reads the real frame, as the generated body did.
- [ ] For the native-first pass (review, no effect on results): the sample-table draw, the draw below a limit and the division helpers are written once per block (`finance_detail.hpp`, `finance_setup.hpp`, `finance_board_engine.cpp`, `finance_daily_day.cpp`, `finance_season_*.cpp`, `finance_matchday.cpp`), with two conventions for a zero divisor at sites no real value reaches; the ledger line names in `finance_ledger.hpp` marked (inferred) are guesses.
- [ ] Coverage left open: the negative-limit result of `draw_below` in `finance_daily_day.cpp` is reached in one instantiation of the template and not in the other (same source line).
- A case's answer for a routine of the unit fires only while that routine is not under check, so the run of all entries and the nine block runs (`--only`) take different paths; coverage is measured over both (`.local/rewrites/finance/covrun.sh`).

## Now: the rb_*.cpp rulebooks (2026-11-14)

Picked as the cheapest family after NATIONAL_TEAMS: 43 units of one shape (`docs/cpp-rewrites.md`, "The rb_*.cpp rulebooks").

- [x] Found while closing the inventory: a unit is constructor, report, text, query, and ends at the text that names its file. The 2026-11-05 "rb_greece" delivery is half rb_greece.cpp, half rb_ireland.cpp; workbook and doc corrected, file names kept.
- [x] Family `native/ruling_bodies*` with rb_ireland.cpp's text 0x106abe20 and query 0x106abee0 (rb_ireland.cpp is now 4 of 4 in C++) and all five routines of rb_northern_ireland.cpp (constructor 0x106abf60, report 0x106abfe0, text 0x106ac220, query 0x106ac2e0, points reset 0x106ac3a0). `cm-ruling-bodies-checks`: 15,196 comparisons with a reference copy of the original (half through the production pages), corruption and ownership controls.
- [ ] No existing capture reaches these seven routines (census of 2026-11-14; 20 of 76 captures replay), so the evidence is fixtures only. No coverage build was made; the cases were chosen from the listing's branches.
- [ ] The report's ban record carries never-initialised stack (six flag bits and seven bytes, see the doc) into the discipline manager. Not established: whether anything reads them back.
- [ ] From the review (medium; listing compared instruction by instruction, no difference): the three date routines run in the checker unscripted, so the return addresses and r24/r27-r29 held at those calls are checked by reading only; the two DISCIPLINE.CPP routines are called through the dispatcher so the checker can script them (direct typed calls exist); the family is not in `cm-world-replay`'s live check; the audit has no volatile-register check (run by hand: empty) and no "every routine registered" rule; `nation_text` and `construct` could take over the Greek text 0x106ab7d0 and the Irish constructor 0x106ab8f0 from `rb_greece.cpp`; the yellow-card loop with 128 or more cards spins in native code without the budget stop the generated body has.
- [ ] rb_greece.cpp is 2 of 4: constructor 0x106ab390 and report 0x106ab410 are generated. `rb_greece_equivalence` still fails as listed under "Now: DATE.CPP" (stale fixture), so the two Irish routines it covers rest on the 2026-11-05 run.
- [ ] From the second review (medium, no difference from the listing): the points reset is not checked with an aliased count that stays positive (needs a megabyte of mapped records), and the 20/32/42/51 ladder is written in both the report and the query.
- [ ] Next in the family: rb_oceania.cpp (constructor 0x106ac3d0, report 0x106ac450, text 0x106ac5c0, query 0x106ac670), then the 39 other units: one description line each for constructor and text, one function each for report and query. `tools/game_inventory.py` still attributes these routines by the text routine alone.

## Now: NATIONAL_TEAMS.CPP on main, 49 of 73 (2026-11-14)

Victor asked for the quickest next recompilation step; it was the branch `codex/national-teams-cpp23` (paused 2026-11-05, never merged), now merged.

- [x] 49 entries (6,125 of 17,621 instructions) are C++ and routed: `native/national_teams.cpp`, `tools/national_teams_audit.py`, `cm-national-teams-checks`. 101 pages regenerated (22 of the module, the rest callers that now enter the owners in place).
- [x] The branch's checker observed dependency calls at the dispatcher, and since 2026-11-06 generated code enters other modules' C++ owners in place, so the original side recorded none. The checker now installs a routine checker that wants only this module's range, which makes those owners decline and the call dispatch on both sides. Production code unchanged.
- [x] Verified on main: the checker's 27 groups, the audit, `national_callup`, `generated_block_accounting`, `generated_direct_owner_calls`; real calls compared with the original on `season-day`, `same-save-continue` and `nation-awards/original-save` (11 entries reached, 71,708 calls, 2,034 checked, 0 differ; the corrupted run fails). The paired sweep says SAME on all 20 captures that replay, which proves nothing here: this module charges the original's instruction counts.
- [ ] 38 of the 49 entries have no real call in any capture (fixtures only).
- [ ] From the review (medium; no defect found, listing cross-checked for the simulation and save routines, not for the notice queue/publish/render 0x102bacc0, 0x102bad10, 0x102bb050 and the status text 0x102b7aa0): `call_national_owner`'s native branch, the one the game takes, runs in the fixtures at 2 of its 15 call sites; fixtures and `--check-routines` force the dispatcher branch. The two read as equivalent; whether the production-path replays reach the other 13 sites was not established.
- For the native-first pass (review): `duty_conflict` inlines the list constructor 0x10738c00 a second time (also in `initialize_calendar_list`); the checker's `module_boundary` repeats the audit's module range, and under it unstubbed dependencies run as generated originals on both sides, so only the three `real_dependencies` fixtures use the owners the game ships.
- [ ] Left: 24 entries, 11,496 instructions (`python3 tools/national_teams_audit.py`), the largest 0x102b2840 with 4,591. The 49 are in the old instruction-by-instruction style and wait for the native-first pass.
- [ ] `rb_greece_equivalence` is registered but `cm-rb-greece-checks` is not built here (not run).

## Now: names and paths longer than the original's buffers (2026-11-14)

- [x] Read from the listing, not reproduced in the game: the full-path builder (`0x1076ec60`) reads each ancestor folder's name into the 64 bytes of a spec name on its stack, and its callers copy the built path unchecked into 256-byte stack buffers (`0x10770c20`, `0x10739340`). The bridge handed over names of up to 255 bytes and paths of any length. Listings already hid names over 63 bytes, so the way in was a save opened from the Finder inside such a folder, or a deep enough tree.
- [x] `native/platform.cpp`: a catalog lookup by directory ID refuses a name over 63 MacRoman bytes before writing anything; listings leave out entries whose whole path passes 255 bytes; a document from the Finder with such a name or path is not opened (one log line). The first version only had the name guard at the last consumer; the review (high) found the path overflow, the block written before the refusal and the comment's wrong call site.
- [x] `native_filesystem`: folders of 63, 64 and 200 bytes and one of 40 accented letters by ID, block and buffer intact on refusal, a deep tree whose listing keeps only the file that fits. The name check fails without the guard.
- [ ] Not established: the helper at `0x1076f130` passes a 32-byte buffer when given an empty name, so a folder name of 32 to 63 bytes could still overrun it; whether the game ever calls it that way was not traced. Capping at 31 would break paths that work today.
- [ ] Not established: after a refusal the resolver at `0x10739324` still registers whatever its path buffer holds (review). The Finder route is not exercised by a check (the rule is shared with the listing, which is). No second review pass on the final version.

## Now: idle CPU on the career screen (2026-11-14)

- [x] Measured on an isolated copy without automation, career loaded by opening the save, window without focus: about 34% of a core idle on the main career screen (about 5% at the start menu). A probe showed about 22,700 event polls a second, one pass over 200,000 instructions each second, and the idle wait applying to only about 72 polls a second.
- [x] `native/platform.cpp`: a heavy pass resets the idle wait only when another came within the previous half second. Idle career screen: about 8%. Installed.
- [x] Continue not slowed, as far as two runs show: day 354 to 361 in 173 s (194 s once on the earlier build); the other run stopped at day 356 after 39 s, the same pace.
- [ ] Not verified: the installed app (the isolated copy turns on a performance trace the installed app does not have, so the once-a-second pass may belong to it), a window with focus, match screens, and where the remaining 8% goes. No regression test: the wait sits inside the AppKit event loop.
- [ ] From the same runs: the same save and the same Continue requests ended on day 356 once and on day 361 once, so these timings are not runs of identical work.

## Now: Continue behind another application (2026-11-14)

- [x] Measured with `tools/game_driver.py` on an isolated copy, the 26-country career from the same save, day 361 to 364 of 2001: 196 s in front; hidden or without focus 355, 722, 769 s (and 475, 675, 688, 709 s with a first fix that turned out to be a no-op).
- [x] Cause: App Nap stretches the waits of the AppKit pump (70% of the hidden main thread blocked under `nextEventMatchingMask`). `NativeUI::poll` begins a user-initiated activity at launch; hidden or without focus then takes 192, 201, 197, 197, 201 s. Text in `docs/aot-port.md`. Installed.
- [x] Ruled out: the original's 30-tick background sleep. Its global stays 0 (no suspend event reaches the game), so the first fix, which skipped that sleep while working, changed nothing and was dropped.
- [ ] Only one timing in front without the fix, none in front with it; the order was not alternated pair by pair (three rounds of runs, one build each). Not measured: battery use of an idle game left behind, which no longer naps.

## Now: Turbo's zero no longer reaches the save (2026-11-14)

- [x] Confirmed from the listing: the setter `0x10147e50` stored Turbo's 0 in the manager record (+0x9a66 of each 0xa65c-byte record) and the career writer `0x1014b0a0` (called from `0x1034c854`) writes that field; the original holds only 20 to 150 there, 125 by default.
- [x] With the native speed on, the setter leaves 20 in the record for Turbo and the career loader turns a saved 0 into 20 (generator hooks at `0x10147e50` and `0x1014a854`); nothing changes with it off. The writer is untouched. Review (high) rejected my first version, a hook at the writer's field write: it ran in reference mode, changed the record as a side effect of saving and would vanish with the writer's rewrite.
- [x] `native_match_speed`: setter with all six choices, loader with 0, 1, the five speeds and 0xffff plus neighbours, both off-mode cases; fails with the store removed. Audit contract for the loader range; `generated_block_accounting` passes. Pages changed: 10147 and 1014a.
- [ ] Not verified: the bytes of a save written by the game, and a real load of a career saved with 0 (God Mode.sav is one if it was saved with Turbo). The redesign after the review had no second review pass.
- [ ] A capture that loads a career holding 0 with the native speed on would now end with 20; none checked.

## Now: quick save deletes the save it replaced (2026-11-14)

Asked by Victor after the check below: the kept copies should go.

- [x] Found first: the log line `Quick save previous file retained: promoted save changed` (51 times) was by design. An ordinary save between two quick saves replaced the promoted file, so the next quick save kept the backup it could not vouch for (529 discards with no save in between, 50 of 51 retentions with one). That backup then stayed as "the newest leftover" for good: two `Runtime/.cm-quicksave-*` folders, about 115 MB each.
- [x] A confirmed quick save now deletes the file it replaced at once and removes its staging folder, then removes leftovers of earlier failed or interrupted saves (not folders marked for recovery, not the folder a career was loaded from). A promoted file changed by another writer still keeps the replaced save. Review (high) found the leftover that would never rotate out, a discard that fails after its unlink, the missing failure-path check, the stale doc and a dead accessor; all fixed.
- [x] `native_filesystem`: no staging folder after each of three quick saves (fails on the old code), the full sweep and its exception, a discard refused after the promoted file changed. `native_quick_save_destination` passes.
- [ ] Cost, accepted with the request: a quick save written without error but wrong in content has no recovery copy, as with an ordinary save.
- [ ] The two folders already in `Runtime` go at the first quick save with the new build; not observed yet.

## Now: sound after an output device change (2026-11-14)

- [x] A stopped output engine left its sounds unfinished: the channel never drained, an immediate buffer command stopped the game and a blocking channel disposal waited forever (read from `native/audio_bridge.mm` and `native/sound_bridge.cpp`; not seen in a run log). `finished()` restarts the engine; without an output, sounds count as played. Text in `docs/aot-port.md`.
- [x] `native_audio` covers interruption mid-buffer, no output, and return of the output; it fails without the restart. A one-off device-mode run (silent buffer, engine stopped by hand) resumed and finished on the real output. Installed 2026-11-14.
- [ ] Victor checks in play: plug or unplug headphones (or switch output) during a match with sound. Not established: that macOS stops the engine on every kind of device switch; if sound still dies, the run log will not have `Native audio output unavailable`.
- [ ] `cm-sound-checks` (`original_sound_callbacks`, not registered here) fails with `Native completion did not run the actual recompiled original sound callback`, the same with and without this change.
- Removed the stale "idle at the start menu uses 100% of a core" item: fixed by `d4b29a12`.

## Now: national Call Up in Lineup (2026-11-13)

- [x] Add Call Up / Convocar to the normal Lineup menu for managed national teams only; no debugging toggle.
- [x] Select up to 23 eligible nationals by current ability, retaining selected incumbents and using original call-up/release operations for changes. Respect the selected senior/reserve/youth side and the original permission to leave another squad.
- [x] `national_callup` and `debugging_options` pass: exact original manual mutation bytes, unchanged retained players, repeat-click no-op, eligibility/current ability/ties, short/empty pools, senior/reserve separation, U21 age, locked and exact-deadline sibling permissions, injury-date boundaries, caller/RNG preservation, normal-menu placement, positive dispatch and domestic/unmanaged rejection. Read-only high review has no remaining findings; `cm-native-prototype` builds. Existing snapshot and controlled records only; no gameplay QA or new captures.
- [x] Committed and pushed 2026-11-13 from a session with repository permissions, after `national_callup` and `debugging_options` passed again on a fresh build (the session that wrote it could not create `.git/index.lock`).
- [ ] Not installed: the game was running. The installed app holds an earlier state of this feature (as built with 5eb44a37). Run `tools/dev.sh install` once the game is closed.
- [ ] Victor checks in play: the Call Up item on a managed national team, the 23 chosen, and the senior/reserve/U21 views.

## Now: INJURY.CPP (delivered 2026-11-14)

All 47 entries (12,259 instructions, 0x101840e0..0x10190180) are C++ and routed (`native/injury_unit_*.cpp`, `tools/injury_unit_audit.py`, `cm-injury-unit-checks`). Victor chose it as the next module. The files are named `injury_unit` because `native/injury_*` and `actor_attributes` are the older transcriptions it replaces. Contract and quirks: `docs/cpp-rewrites.md`; what was not compared to a return: `.local/rewrites/injury/ledger.json`.

- [x] Installed 2026-11-14 (commit 394371ee).
- [ ] Open risk, as TRANSFER_OFFER's exchange row: 0x10186cd0 appends an 8-byte note row from its frame with the last two bytes never written, and the save writer writes all eight, so stale stack reaches a saved game as row padding (in the original too). The C++ copies the real frame bytes, which can differ from the original's now that callers are native. 170 real calls matched; no check compares a saved file.
- [ ] 0x10186fc0 passes its caller's r18 on as a severity; the caller at 0x101cdc60 passes on its own caller's and that chain was not traced.
- [ ] Not compared to a return (both sides fault, or the checker cannot build the state): the notes list failing to allocate (reader, 0x10186cd0), the notes list freed in the destructor, the event buffer failing to grow, the allocator-failure report of 0x10188cc0, the second report after exit in 0x1018fdf0.
- [ ] No real call in any capture for 21 entries (cases and mutations only): the constructor, destructor, reset and reader (0x101840e0, 0x10184310, 0x101843d0, 0x10184530), 0x101885f0, 0x10186e10, 0x10187a20, 0x1018b6e0 and 0x1018aed0 by dispatch, 0x1018b9f0, the comparators 0x1018ff10 and 0x1018ffe0, and the texts 0x1018c1a0, 0x1018c2f0, 0x1018c450, 0x1018c560, 0x1018d140, 0x1018d950, 0x1018dab0, 0x1018f340, 0x1018fbe0. Victor checks in play: the injury texts on the player and club screens, physio reports, injury news, a save and reload with injured players.
- [ ] The reviews did not read `injury_unit_text.cpp` 1-191 and `injury_unit_status_update.cpp` 313-389 against the listing (the checker compares both).
- [ ] The old owners are still compiled and no page calls them for these entries: `native/injury_{record,progression,club_events,readouts,reporting,bootstrap,persistence,daily}*`, the 16 unit entries of `actor_attributes`, their diagnostics in `runtime_diagnostics.cpp` and `tools/injury_*_audit.py`. `native/actor_attributes_production_checks.cpp` and `actor_attributes_transfer_checks.cpp` are in the tree, unregistered. `tools/test_actor_action_audit.py` fails on `len == 963` and a duplicate-owner test (reported as stale before this change; not confirmed).
- For the native-first pass (no effect on results): the "draw below a limit" expansion exists once per block (`random_below`, `bounded_draw`, `remainder_in`); manager +0x14/+0x18/+0x20/+0x24 are named count and capacity the opposite way round in the file and course detail headers; `status::flag` (+0x22) is the "form" byte; calls out of the unit go through the dispatcher.
- Process note: five agents in parallel; one wrote a 33 GB dump to the scratchpad and filled the disk. The brief now forbids unbounded output (`.local/rewrites/injury/brief-common.md`, last section); carry that section into the next module's brief.

## Blocked on Victor

- [x] **Replace the software bounds check?** Approved by Victor 2026-11-15; delivered in cf91d7cd (hardware bounds in the game, exact in checkers and decline paths; -4.4% day, -4.6% week).

- [ ] **Host process id on the guest's stack** (found 2026-10-31, FILE_SCREENS.CPP): `native/file_reference_bridge.cpp` copies native FSRefs into guest memory, and +0xc holds the host's process id, so it varies per launch and reaches the stack in production. Whether the game ever reads it isn't confirmed. Masking it there and restoring `getpid()` on the way back would remove the variation, but it changes stack bytes the game could read, so it waits for your decision. Nothing depends on it; `cm-file-screens-checks` handles it with a marker.

- [ ] **Stop-hook goal against captures you own** (found 2026-10-31, delivery timing): on FILE_SCREENS.CPP the goal hook kept the run going for 2 h 51 min after the delivery commit because no capture reached 0x100ef840, while `CLAUDE.md` makes new captures yours. It also fired 12 times on AWOL.CPP and 10 on UTILS.CPP. Decide whether a goal may require evidence only you can produce; if not, word the goal so that gap is reported rather than chased.

- [x] **Re-record `season-day`** (found and re-recorded 2026-11-06). The 10-22 capture had stopped replaying for two reasons. (1) The Inter-American Cup retirement (`f543e57`) changes the day on purpose. (2) The capture had recorded a non-equivalent rewrite: the 10-12 `player_decision` C++ for `0x102836a0` drew differently from the generated original in a nested call (draw 2,031,292). `a64ca26` replaced it with the MATCH_PL reconstruction, which matches the original, and turning the old rewrite off on `366b5e2` reproduces today's behaviour exactly. Re-recorded at Victor's request with `tools/game_driver.py` from `All-Leagues-21Dec.sav` on `b2b5f83`: day 354 to 355 of 2001, 10,827,379 RNG writes. The strict replay reaches the recorded end state in 23.5 s. The old capture is kept as `.local/benchmarks/world/season-day-20261022` and can be deleted.

- [x] **Uninitialised stack decides results** (found 2026-10-23). Decided by Victor 2026-10-23: option A, keep exact results and the full stack image. Replaced by Victor 2026-11-06 with the per-reader contract (CLAUDE.md): results stay exact, but a rewrite only leaves the stack bytes an audited reader reads, and calls a callee at the original stack pointer where a reader reads that callee's residue.

- [x] In-game check of the file fixes: new save, overwrite and reload work (confirmed by Victor, 2026-10-21).

- [ ] **Commentary crash fix: delay 0, and what you click** (2026-11-13). The fix gives an empty commentary event a presentation delay of 0; the original read that value from page zero, which I can't know, so 0 is my choice (display timing only; no RNG, no save). Say if you'd rather keep the previous line's delay. Also: every one of the 10 crash logs has a click near 560,405 in the window right before the stop, during a match at speed Turbo or 20. If you know what you click there, tell me and I trace why the screen draws before an event exists.

## Now: commentary crash on an empty event (2026-11-13)

Found by reading the installed run logs: 10 of the runs since 2026-10-27 stopped at `0x102036b0` reading address 2 (once 0xb86), all on the stack `0x102021e0` <- `0x1028fe50` <- `0x1028c430` <- `0x101cb9d0`, and none was listed here.

- [x] Diagnose: the match screen draws with an empty event (code 0), the commentary routine's tail reads the line table of row -8000 (null) and then the pace word through it. Text in `docs/aot-port.md`.
- [x] Generator guard at the routine's two unchecked line-table reads (`0x10203580` sound flag, `0x102036bc` pace): an event whose row is outside the table or has a null line table gets no sound and pace 0. `cm-match-presentation-checks` runs both reads and fails on the generator without the guard. Review (high) found the sound read, the guard testing the symptom, and a test loop that never ran the non-native mode; all three fixed.
- [x] Installed 2026-11-13 (commit fc4ed78a).
- [ ] Not established: what makes the event empty when the screen draws, and so whether a commentary line goes missing there (question in the top section). When it happens again the run log has one line starting `Commentary event without lines`.
- [x] Club-list stop of `app.4A24Y9` (2026-11-12 21:03, address 0x115 at `0x10104ce4`): the FIND_SCREENS.CPP builder `0x10104b90` lists the clubs of a nation taken from the screen's history record and got none. Victor did not remember the navigation and asked for the fix (2026-11-13). Generator guards `FIND_LIST_BUILDERS` in that builder and its sibling `0x101050f0` (same unchecked read at `0x10105220`): without a nation the title byte is 0 and the filter keeps no club, so the list is empty. `cm-find-screens-checks` (24 cases) fails on the generator without the guards. The review (high) corrected my first reading (I had taken the record for a club and the list for people) and found the sibling and the rows read through a null nation. Text in `docs/aot-port.md`.
- [x] Installed 2026-11-13 (commit e44533f5).
- [ ] Not established for those lists: the navigation that opens them without a nation. The review read the screen as the friendly-team picker (League / Non-League tabs) from its title strings; I did not confirm it. The run log says `Club list opened without a nation` once when it happens; Victor checks the screen in play.
- [ ] `tools/test_background_selection_audit.py` fails `test_71_entries_preserve_existing_modules`: its pinned first 37 `SEMANTIC_REPLACEMENTS` still list `calendar_adapter` entries that DATE.CPP removed. Stale test, not caused by this change.
- [ ] `page_10413.cpp` in `.local/current/generated` was older than the committed generator (a plain `tools/dev.sh generate` rewrote it to the same content the committed generator gives). Whether the app installed at b96aab20 was built from the stale page was not checked; this build and install use the fresh one.

## Now: player-profile crash on an ended transfer offer (2026-11-13)

Found by tabulating every installed run log that did not end in a normal exit (31 since 2026-10-20): seven of the eight stop signatures already had fixes; this one was never listed.

- [x] Diagnose: run `app.noCga5` (2026-10-28) stops reading address 8 at `0x1038aaf4`, in the profile builder `0x10389ce0` (STAFF_SCREENS.CPP, generated), after a click in the profile's Action menu. The screen keeps its list of offer indices across redraws and reads each offer through its slot untested; an offer ended meanwhile leaves the slot null. Text in `docs/aot-port.md`.
- [x] Generator guard `PROFILE_OFFER_READS` at both loads of that walk and of the same walk in `0x103998e0` (`0x1039a4b4`, `0x1039a4bc`): a null slot or offer is skipped. `cm-staff-screens-fixups-checks` (28 cases). Review (high) added the slot load and the per-site log line.
- [x] Installed 2026-11-13 (commit 5eb44a37). The installed build also holds the other session's uncommitted `national_callup` work as it stood when this was built.
- [ ] Not established: which Action item ends the offer (the log has only the click; next time it says `Player profile kept an ended transfer offer: skipped at 0x...`), whether the second walk is ever reached with an ended offer (its skip drops the row; read from the listing only), and what the original drew.
- [ ] Left as the original has it (review): the kept list is never refreshed while the screen lives, so a kept index whose slot a later offer takes is read as that offer; in the first walk only the club is compared, so the Action menu could then act on another player's offer. Not confirmed that a screen lives long enough. Fixing it would rebuild the list on each redraw, a change beyond the original.
- [ ] The other 52 callers of `0x103eb440` were not read for the same gap.
- [ ] `find_screens_checks.cpp` and `staff_screens_fixups_checks.cpp` share a copied one-instruction harness (review); a common header would do.
- Not checked: the two stops of 2026-10-26 with `Original injury registration did not assign the selected injury` (`native/match_debugging.cpp:224`, a debugging feature); no later run repeats them.

## Now: TRANSFER_OFFER.CPP (delivered 2026-11-13)

All 17 entries (5,545 instructions, 0x10411e60..0x10417590) are C++ and routed (`native/transfer_offer_unit*.cpp`, `tools/transfer_offer_unit_audit.py`, `cm-transfer-offer-unit-checks`). Victor chose it as the quickest module to close. Contract and quirks: `docs/cpp-rewrites.md`.

- [ ] Open risk, no capture reaches it: when a human club repeats an offer with players in exchange, 0x104126d0 appends an 8-byte row whose last byte is frame byte sp+0x53, never written. It reaches the heap list and, through the writer, the row's padding in a saved game. What earlier frames left there can differ from the original now that this unit's conversion temporaries are native locals. A capture of that path (yours to record) would settle it.
- [ ] No real call in any capture: the save reader 0x10411fa0, 0x10411ea0, 0x10416e10 and 0x104170f0 (cases and mutations only). Not exercised at all: the list allocation failing in the reader and in 0x104126d0 (the original then faults on the null list).
- [ ] The old owners are still compiled and no page calls them: `native/transfer_record_*`, `transfer_valuation_*`, `transfer_synthesis_*`, their diagnostics in `runtime_diagnostics.cpp` and `tools/transfer_{record,valuation,synthesis}_audit.py` (`tools/test_club_shortlist_storage_audit.py` reads `transfer_valuation_sampling.cpp`). Their own checks, references and audit tests are deleted.
- [ ] Old production checks that set `transfer_record_diagnostics(s).original` / `transfer_valuation_diagnostics(s).original` to get original bodies now compare C++ with C++ for these 17 routines (review, 2026-11-13; none is built here): `cm-transfer-offer-production-checks`, `cm-contract-production-checks` and the shortlist, club-shortlist-storage, profile-qualification and contract-draft production checks. `CM_TRANSFER_OFFER_ORIGINAL=1` is the switch now.
- For the native-first pass (review, no effect on results): calls out of the unit go through the dispatcher although most callees have C++ owners; the draw below a limit, `divide`, the int-to-double helpers and the club-of-contract lookup exist once per block under different names; the TOC cells and callees are named three ways across the three blocks; `world_replay_main.cpp` needs four hand edits per module.

## Now: native game window frame (2026-11-13)

- [x] Give the primary game window native title-bar chrome, dragging, minimization and a close action routed through the original quit flow. Keep guest geometry and source pixels unchanged, reserve room for the title bar when fitting, and move related windows with the game. Review fixed Fit refreshes recentering dragged windows; explicitly choosing Fit still recenters.
- [x] Build `cm-native-prototype`, presentation/UI/input checkers and pass `native_presentation_geometry`; final read-only review has no findings. Native UI/input checks cannot complete in this session: the presentation fixture rejects 125% on its reported display, and input lacks an active/key window with WindowServer/XPC errors. Separately compiling HEAD's original bridge reproduces both failures before any new assertions. Added chrome/content bounds, Fit movement, child lifetime and close-flow checks remain unexecuted beyond that environment boundary. Existing All Draw and concurrent GAME_CONFIG/world-replay changes preserved.
- [x] Committed 2026-11-13 after `native_presentation_ui`, `native_input_queue` and `native_presentation_geometry` passed in a session with WindowServer access. Installed 2026-11-13 with the TRANSFER_OFFER.CPP build.

## Now: All Draw match-day action (2026-11-13)

- [x] Add an independent All Draw toggle and fixture Debugging action; scope by competition/date, retain individual-result priority, and reuse simulated-match score bookkeeping.
- [x] Verify menu wiring, independent toggle, scope isolation, cancellation, manual priority, load/new-career reset and actual quick/background simulation. `debugging_options` and `debugging_club_results_fixture` pass, including seven draw-day inactive controls with identical guest state and ordered RNG writes. Read-only production diff review has no findings; `cm-native-prototype` builds. Existing captures only; no new career or visual QA.
- [x] Committed 2026-11-13 (8c6142eb). Installed 2026-11-13 with the TRANSFER_OFFER.CPP build.

## Now: recurring club results UI follow-up (2026-11-13)

- [x] Match the tactics-instructions presentation: pitch backdrop, row typography and selected/available outcome colors.
- [x] Make Add open a populated Nations & Clubs browser and match Force Results to the club header colors. Add now supplies separate original default continent/nation values; the header uses the original Apply for Job colors and vertical bounds.
- [x] Verify original UI controls/navigation with the existing fixture and review. `debugging_options` passes, including populated browser rows and exact choice/header colors. Preserved concurrent date/shortlist work.
- [x] Build `cm-debug-options-checks` and `cm-native-prototype`; focused checks pass and the read-only diff review has no findings.
- [x] Committed (it is in 7cf8754b). Installed 2026-11-13.

## Now: recurring club results (2026-11-12)

- [x] Add the Debugging Options submenu and club list, browser selection, outcome cells and confirmed removal.
- [x] Apply recurring win/draw/loss rules to simulated matches only, persisted per career. Explicit fixture choices override rules; two listed clubs cancel their club rules except complementary Win/Loss pairs (Victor's updated decision, 2026-11-15).
- [x] Verify focused UI/state, simulation and persistence paths; review and build. `debugging_options`, `debugging_club_results_fixture`, `native_filesystem` and `generated_block_accounting` pass. Existing match capture avoids WindowServer-only bootstrap; no new gameplay capture. Reviews corrected history navigation/title and new-career reset.
- [x] Review (high, 2026-11-13) fixed before the commit: resetting the choices at a load or a new career no longer creates runtime diagnostics in a state that has none (it would have moved replays and check tools onto the rewritten empty-transfer-filter path); the first-advance test of a background match now runs before the rule lookup; the options modal reads its mode once.
- [ ] Open from that review, for Victor in play (not fixed, not confirmed):
  - Add is a sticky mode: leaving the Nations browser through the sidebar instead of going back keeps Force Results on every club screen in place of Apply for Job and the header menu, until the list is opened again. Clearing it at the squad builder would be the fix if a club never opens on its squad view during the Add flow; I could not establish that from the listing.
  - A fixture forced only by a club rule shows no marker on the fixture list, and a manual choice cannot set such a fixture back to normal (clearing it returns to the rule).
  - The second club-page builder 0x1003b7f0 calls the same header routine and has no Force Results hook; which navigation reaches it is not established.
  - The `.forced-results` companion sits in the save folder; whether the game's load list filters strictly on `.sav` was not found in the listing.
  - Each successful Add pushes a new list page, so Back walks through older copies; the removal question is Portuguese/English only.
- [x] Installed 2026-11-13 (commit e7e9b692).


## Now: GAME_CONFIG.CPP (delivered 2026-11-13)

All 12 entries (1,444 instructions, 0x1013f030..0x10140724) are C++ and routed (`native/game_config.cpp`, `native/game_config_file.cpp`, `tools/game_config_audit.py`, `cm-game-config-checks`). Victor chose it as the quickest module to close: every routine had a register-level owner (`preferences_*`). Contract and quirks: `docs/cpp-rewrites.md`.

- [ ] No capture that replays reaches the unit (census over the 20 that do, and `--check-routines` on `database` and `daily-transition`: 0 calls), so there is no paired replay that counts and no stack contract for it; the evidence is the fixture. A start-up capture that replays would give both. Victor checks in play: the options screens, a changed language, currency, sound and display mode surviving a restart, and the `-windowed`, `-nosound` and `-defaultfont` switches.
- [ ] The old owner is still compiled, and no page calls it: `native/preferences_{lifecycle,options,setters,apply,adapter}.cpp`, `preferences.hpp`, `tools/preferences_audit.py`, `tools/make_preferences_reference.py` and `PreferencesDiagnostics` in `runtime_diagnostics.cpp`. `cm-preferences-screen-checks` links its reference and calls `preferences::video_mode`; they go when SETUP.CPP is rewritten.
- [ ] Old checks that no longer do what they say (none is built here): `cm-preferences-ui-production-checks` requires return counters of the old adapter, which stay 0, and the `PreferencesDiagnostics` switches are ignored; `CM_GAME_CONFIG_ORIGINAL=1` is the switch now. `tools/test_money_configuration_audit.py`, `test_preferences_actions_audit.py` and `test_preferences_screen_audit.py` pin positions and a length (963) of `SEMANTIC_REPLACEMENTS` that were already stale after DATE.CPP (931) and are 919 now.
- [ ] `cm-world-replay` checks a nested call between two routines of the unit only through the outer routine (the adapter has no `call` through the hook, as `date::call` is); the fixture checks every entry on its own.

## Now: DATE.CPP (delivered 2026-11-13)

All 32 entries (3,320 instructions, 0x107156b0..0x10718b38: the unit's 31 routines and the leaf 0x10718af0) are C++ and routed (`native/date.cpp`, `native/date_text.cpp`, `tools/date_audit.py`, `cm-date-checks`). Victor chose it as the quickest module to close: every routine already had a register-level owner from the earlier process. Contract and quirks: `docs/cpp-rewrites.md`.

- [ ] The old owners are still compiled, and nothing in the game calls them for these entries: `native/date_subsystem_adapter.cpp`, `date_subsystem_audit.cpp`, the DATE part of `calendar_adapter.cpp` (it keeps 0x103317f0 and 0x10331860, which belong to another unit), the cutoff cache API, and their `State` fields in `aot_runtime.hpp`. Removing them edits `aot_runtime.hpp` (about 1,900 pages recompile), so it waits for a change that touches that header anyway.
- [ ] Tools built on the old owners' switches no longer do what they say (found by the review, 2026-11-13; none is built here): `State::calendar_original`, `date_subsystem_original` and `date_entry_original[]` are ignored for these 32 entries, so `cm-season-reference` (`season_reference_main.cpp`), `aot_probe.cpp`'s date audit and `engine_initialization_production_checks` mode 1 would compare C++ with C++ or fail on the `calendar_calls` counters, which stay 0. `CM_DATE_ORIGINAL=1` is the switch now. `tools/test_background_selection_audit.py` and `tools/test_contract_display_audit.py` (neither is a CTest) still expect the old owner names, and `tools/calendar_audit.py` still pins a second set of digests for the DATE bodies; nothing asserts the `try_modern_calendar` hooks of 0x103317f0 and 0x10331860 since `tools/test_calendar_audit.py` went.
- [ ] `rb_greece_equivalence` fails (found 2026-11-13; its binary is not normally built, so the 2026-11-11 baseline has it under "did not run"): its fixture answers other units' routines from the dispatch probe, and pages call C++ owners in place, past the probe. With `CM_DATE_ORIGINAL=1` it stops in DISCIPLINE's 0x100dfb30 (in place since 2026-11-12); with the date C++ it stops earlier, at 0x10717890, where the fixture has no static date. Any fixture check that stubs a routine by dispatch has this once that routine becomes an in-place owner; no adapter declines for a dispatch probe. Not fixed.
- The shortlist scan's 200-day cutoff cache went with the old owner (`native/shortlist_manager_candidates_filter.cpp` calls the C++ routine). Timing on the new build, three processes of 12 runs each, not paired with the old build: season-day 14.96 s (about 15.20 s on 2026-11-12), same-save-continue 9.38 s (about 9.51 s).

## Now: the sort family (delivered 2026-11-12)

The game's sort (0x10768300 and its three heapsorts: `qsort4x.c`, `qsort8x.c` and the byte sort; 4 routines, 314 instructions) is C++ and routed (`native/qsort4x.cpp`, `tools/qsort4x_audit.py`, `cm-qsort4x-checks`). Victor chose it as the quickest next step, by day weight.

- MANAGER_MANAGER.CPP is complete (2026-12-11).
- [ ] Typed comparators (idea, not started): the heapsort still reaches each comparator through the glue and the dispatcher, and the fused 8-byte sort (`tools/native_sort8.py`) stays the first hook at 0x10768660 for the three comparators it inlines. Calling C++ comparators directly from `qsort4x.cpp` would replace that fusion and is where the rest of the sort's time is: the day gained 1.28% and the week nothing, although the strict replay runs 2.46 billion fewer generated instructions on the day.
- [ ] Next module (inventory of 2026-11-15 after DISPLAY, `.local/inventory/2026-11-15-after-display`). Victor chose fog_of_war.cpp on 2026-11-15; it is delivered (24 routines, the inventory's 23 plus 0x106fe280; its commit is the record). Next by day weight: YEAR_RATINGS.CPP (5 routines, 606 instructions, 19 day / 3 week self samples, called only by AWARD_MANAGER), then TRANSFER_MANAGER.CPP's layers 0-2 (53 routines, 10,530 instructions, 43 of its 50 day samples). The whole of TRANSFER_MANAGER.CPP (127 entries, 41,313 instructions) and GAME.CPP (27 routines, 38,933; the top of the call graph, so last) exceed 20,000 instructions: their cost estimate waits on Victor.
- [ ] fog_of_war.cpp: the load and new-game paths (reader, constructors, initial levels) rest on fixtures; no capture loads a saved game or starts a career. Owner play covers them.

## Now: award screens crash (2026-11-12)

- [x] Diagnose: runs `app.NmZYDm` and `app.WoO0fN` stop at `0x100d50e0` reading address 0, from the award screens (0x10000180 / 0x100026d0) through the background selector 0x10713400, which passes a null object to the category-4 wrapper (0x10713514). Same class as the FIFA rankings fix of 2026-10-30; the category-2 wrapper (null from 0x1071367c, match/tactics screens) had the same gap.
- [x] Extend the generator's null-object guard to 0x10713b8c and 0x10713bdc; checker, audit test, doc.
- [x] `original_background_selection` had gone stale when DATABASE.CPP's getters became C++ owners (fault reported at the getter's entry); updated in the same change.
- [ ] Victor checks in play: FIFA World Player / South American Player of the Year screens, and a match or tactics screen with a default background.

## Now: Force Purchase (2026-11-11)

- [x] Add an independent debugging toggle and open the standard bid screen from a CPU club's player profile.
- [x] Carry the selected bid through the original club response, contract review and transfer confirmation.
- [x] Verified the independent toggle, a zero-fee bid, a zero-wage contract and the completed move on a career fixture. Transfer screens and contract review also pass original-equivalence checks.

## Now: lighter rules (2026-11-09)

Decided with Victor on 2026-11-09 and now in `CLAUDE.md` and the skill: lighter reviews, coverage by risk, the local progress workbook. The canonical stack was tried and shelved (`docs/aot-port.md`, "Uninitialised stack reads").

- [ ] A first-run log for unexercised screen paths does not exist yet. Add it with the first screens block that ships such paths: it would say that an uncompared path ran, not that its result was right.
- [ ] **Full suite baseline (2026-11-11):** `tools/dev.sh test` ends with 117 failing tests; all 117 fail the same way with the check binaries linked statically (before the shared cm_aot), so none is new. 36 diverge at an import (the stale captures below, mostly `SetRect`), 34 miss a file, 7 report a routine differing from the original on a stale capture (`shortlist_manager_take_control`, `main_program_launch_*`, `tactics_routines_ui`, `player_stats_ps_newgame`), about 25 CONTRACT_MANAGER capture and detect-difference tests fail on the same captures. 518 tests did not run (binary not built, or a failed dependency). The list with first messages is in `.local/test-baselines/2026-11-11-full-suite-failures.txt`.
- [ ] **56 of the 76 existing captures no longer replay** on the current build (found 2026-11-09 while building the stack contract table; the list with each first divergence is in `.local/stack-contract/report.md`). Most are UI session captures that diverge in a register passed to an import (`SetRect`, `HGetVol`, `Microseconds`); `ui/game-save2` (recorded 2026-10-23) fails the same way without the audit and with `CM_MANAGER_MANAGER_ORIGINAL=1`, so it is neither the audit nor that rewrite; UI and host features added since are the likely cause. Not looked into: which change, capture by capture. A stale capture never counts as a pass, so the UI rewrites have little replay evidence until these are re-recorded (Victor's to record).

## Now: Lineup drop-down (2026-11-10)

- [x] The squad screen's Best XI button is a **Lineup** drop-down (Victor's request): Best XI, Best U23 (players under 23 on the game date, by the original age routine 0x10717dd0) and B Team (the best eleven once the Best XI's starters are removed). `docs/native-best-xi.md`.
- [ ] Victor checks in play: the label, the popup and the three selections.
- [x] The match-debugger world factory called the date constructor 0x107156b0 with (year, day) instead of (day, year), so "today" and the start date were swapped in every factory world (fixed 2026-11-10 at Victor's request). The swap also hid a cost: with the real start date the player-statistics service's new-game seeding (0x10301540) does not finish within 100 times the factory's budget, so the factory still builds its records and services under the swapped numbers and sets the real dates right after. Match Debugger and tactic-lab worlds now run on day 194 of 2001 with real ages: results there may differ from runs before this change.

## Now: Match Results by right-click (2026-11-09)

- [x] Replace the Match Results modal with right-clicks on the fixture list (Victor's request): home name = home win, "v" = draw, away name = away win; the same cell again clears, another switches; the chosen name is drawn light green, a draw shows the localized word in place of "v". Right-only invisible controls over the three cells (the original's pattern from 0x103b5ab8), added by a new hook at 0x1028bb08 after the rows are built; the press is consumed so a held button doesn't toggle again. Modal, menu item and their tests removed. Verified by `debugging_options` (`check_fixture_results`: real fixtures screen, original mouse-down/hit-test/dispatch) and the debugging tests.
- [ ] Victor checks in play: the colours and the draw word, a physical right-click, the list keeping its scroll position, and that the invisible controls don't paint over the names. Known limit: rows past the control table's reserve (0x4af controls, on a very long list) get no right-click cells.

## Now: individual fixture outcomes (2026-11-08)

- [x] Fix selected outcomes being ignored for unobserved matches that the original assigns to detailed simulation. Route only selected, unstarted background fixtures through the controlled quick engine at all three original background call sites. Include occasional 4–0 and 4–1 wins while keeping narrow scores more common. Verified two home wins and home/draw through both scheduler branches with original report publication and cleanup, the immediate caller boundary, watched exclusions and unmarked state/RNG equivalence. All 12 focused tests and 6,391 returned original/rewrite comparisons plus 9 matching faults pass; source/caller review completed and app installed.
- [x] Add an independent Normal / Home win / Draw / Away win selection for each upcoming unobserved fixture.
- [x] Generate plausible goals through the quick simulation's normal goal bookkeeping; preserve ordinary matches and cup qualification rules. Session-only choices clear on load; official forfeits retain original rules.
- [x] Verified independent selections through the real UI callbacks and production simulation, clearing, eligibility, scorer/keeper totals, load cleanup and rare scorer/forfeit paths. Final checks: 12 focused tests and 6,391 returned original/rewrite comparisons plus 9 matching fault cases, no timeouts; reviewed the diff and installed the app.

## Now: loan-offer reply crash (2026-11-08)

- [x] Diagnose the reported Reply failure: both recent app logs stop in `open_offer_contract_terms` with a zero salary divisor (original division at `0x1042c7ec`).
- [x] Handle zero-wage loan percentages in the reply/open/edit paths, retaining existing arithmetic for nonzero wages.
- [x] Verified 20 zero-wage regression cases (the generated reference still reproduces the crash), 4,206 focused original/rewrite comparisons and the module audit; reviewed the diff, built and installed the app.

## Now: removing the PowerPC (inventory 2026-11-06)

Victor asked for the next step toward the complete port and the removal of the generated PowerPC code; the answer was a whole-game inventory, which he approved. `tools/game_inventory.py` (tests: `tools/test_game_inventory.py`) writes `.local/inventory/<date>/inventory.json` and `report.md`; the run below used the 2026-11-06 day and week profiles (`.local/performance/2026-11-06-day-modules/{day,week}.prof`).

- [x] **Inventory** (2026-11-06). Routine bodies follow control flow from each entry, through jump tables; glue (250 entries) is left out.

  | Routines | Count | Instructions |
  | --- | ---: | ---: |
  | All | 7,742 | 1,951,899 |
  | C++ owner (any style; 230 of them outside the audited modules, mostly older builder work) | 2,203 | 600,825 |
  | Generated | 5,539 | 1,351,074 |

  - Boundaries check out against the audits: all 1,678 routines that 46 audits list are found, each derived body inside its audited extent; the only extra entries were 16 discovery roots that are cases of jump tables the pattern can't read (MAIN.CPP's event loop, MANAGER_MANAGER), now folded into their routine. 141 orphan instructions are the cases of the 3 unresolvable tables (`0x10210944`, `0x102272cc`, `0x104318a4`).
  - No dead code: Ghidra exports only what entries and pointers reach, and every exported routine is reached from `main`, a function pointer or a root. So everything generated has to be rewritten (or replaced).
  - Modules: audited ranges 1,922 routines; source-name evidence 2,393 and filling between two routines of one unit 1,727 (both agree with all 1,742 audited routines they name); call-graph votes 477 (77 of 87 right on the audited modules); 1,223 routines (16%) stay unnamed at module boundaries.
  - Order: layer 0 (calls no generated code) 1,591 routines, 108,978 instructions; deepest layer 34; only 5 recursive groups (20 routines). The jump from 8 routines at layer 12 to 565 at layer 13 is the error-message path over the font engine (Blocked on Victor).
  - Generated time on the day (self samples of 7,146; generated code 2,038): DATABASE.CPP 663, MANAGER_MANAGER.CPP 363, MATCH_MAN.CPP 236 (week: 307 of 4,797, the most), qsort4x.c 134, HUMAN_MANAGER.CPP 116, FINANCE.CPP 99, DISPLAY.CPP 98. The rest of the day is C++ and the OS: 1,884 samples sit on import stubs.
  - Not established: what a C++ owner calls is judged by the original's calls; owners that decline in some states run their generated body, which this static view can't see; ownership counts include older builder-style replacements.
- Decided by Victor 2026-11-06: (1) rewrite by routine layer and day weight instead of a random module, starting with DATABASE.CPP; (2) the original font engine is rewritten in C++, not replaced (read as the equivalence-preserving choice; Core Text drawing would change guest-surface pixels and needs his explicit approval).
- [x] **DATABASE.CPP complete (2026-11-07):** all 189 routines in C++ and hooked; inventory in tools/database_audit.py; agent brief in .local/rewrites/database/brief.md.
  - Open for Victor: the saver writes uninitialised stack into index.dat (see docs/cpp-rewrites.md); fixture-only evidence for the load/save/new-game routines.
- [x] **MANAGER_MANAGER.CPP complete (2026-12-11):** all 105 routines (49,690 instructions) in C++ and in production;
  inventory `tools/manager_manager_audit.py`, briefs in `.local/rewrites/manager_manager/`. The last 54 (setup, move,
  news_a, news_b, transfer, leaves, rematch) are native-first; the 26 older full-image routines stay so. Open:
  - Risk, noted (the struct-padding class, as COMP_STATS): 0x101aaa90 copies its 0x28-byte offer record from its
    frame to the heap with the date padding unwritten, and on the club-slot path the score word too (B15: 0 in play).
    Native-first callees leave other bytes there, so replays and recorded sessions (original rules) can file another
    score on that path; no capture reaches it. The checker gives both sides the same record bytes
    (`manager_manager_record_probe`).
  - [ ] For the native-first pass: the 26 full-image routines (daily, weekly, review, update, texts, ...) and their
    `Kept<N>`/register-image code; `sbyte()`/`word()`/row layouts defined in several files.
  - [ ] Decide with Victor (not blocking): callees that copy their own uninitialised stack into game memory
    (0x1074bab0's 0xd0-byte link row is one; the import bridge reader 0x10bf7bbc in the stack contract is the same
    family) force native callers to set registers just to reproduce garbage that nothing reads back. Rewriting such a
    callee to write zeros instead would free every caller, but it changes heap and save bytes relative to the original
    and makes the captures that reach it stale.
- [x] **MATCH_MAN.CPP complete (2026-11-07):** all 23 routines (21,056 instructions) in C++ and hooked; inventory in `tools/match_man_audit.py`; agent brief in `.local/rewrites/match_man/brief.md`. Profiles used to pick it: `.local/inventory/2026-11-07`, `.local/performance/2026-11-07-after-database`.
  - Measuring: guest-PC self samples count native time at the entry of a native lowering whose PC doesn't move: `try_native_list_search` (0x101b1620, MANAGER_MANAGER) and 0x1014c2e0 (HUMAN_MANAGER). Without `--timing` the replay installs an RNG observer, which turns off `try_native_sort8` and other fast paths: profile and time with `--timing`.
  - Open (review, 2026-11-07; no effect on results): calls into DATABASE.CPP's C++ (0x100cdef0, 0x100d2f50, 0x100c7d00, ...) still go through the dispatcher; lineup_a, the pick and the substitutions keep register-named locals (`Kept<13> r13`...); the RNG step, the int-to-double idiom and the assertion pool layout are written in several files. For the native-first pass.
  - Timing (5 alternating pairs each, `--timing`, 2026-11-07): season-day 16.93 s C++ against 16.81 s original (+0.7%, 2/5 faster), same-save-continue 9.85 s against 9.84 s; guest instructions 9.32G against 10.29G and 1.41G against 2.77G. Neutral: the C++ still calls through the dispatcher.
  - Open (coverage): squad_a 0x1020b000's early-out when the player has role bit 0x10 but none of 0x700 while the rival has them (line 548) needs a case with per-position role tables (match + 0x7934); not covered.

## Now: native-first rewrites (decided 2026-11-06)

Approved by Victor on 2026-11-06. The rewrites so far still speak the PowerPC ABI inside: guest addresses, register copies, stack frames, and calls through the dispatcher. That is why SHORTLIST_MANAGER gained 2.9% and CONTRACT_MANAGER 0.8% at delivery. From now on:

- **Code.** Native C++ inside, guest ABI only at the edge with generated code. Rewritten routines call each other directly in C++, across modules too, with native parameters and locals. No frames or register copies except where `--stack-audit-all` shows a reader (the per-reader contract in `CLAUDE.md`). Data stays in guest memory behind named views and remains the only truth.
- **Data, one record type at a time.** Once every writer of a record type is C++, the type may move to native structs behind the same views. Saving and loading still produce and read the original format. Victor's own career saves may be discarded; the reference save and the benchmark careers stay.
- **Derived native indexes for hot paths are allowed.** For this case this replaces the "no host-owned shadow world" line in the skill's fidelity guide. Guest memory stays the source of truth. The index must stay correct when generated code writes its inputs. The game's writes, RNG draws, iteration order and allocations stay identical. Check with a paired replay: identical end state and RNG.

Evidence is in `.local/performance/2026-11-06-day-modules/host-modules/`: native samples of the full production day and week, the module split (`host_modules.py`), and SHORTLIST call paths (`shortlist_paths.py`, `shortlist_callees.py`, `sl_targets.txt`).

- **The production day.** Native sample of the 26-country `season-day`. Where the time goes, day / week:

  | Bucket | Day | Week |
  | --- | ---: | ---: |
  | C++ rewrites | 54% | 50% |
  | Generated code | 31% | 29% |
  | Dispatcher | 6.1% | 4.1% |
  | Replay overhead | 9.2% | 16.7% |

- **SHORTLIST_MANAGER is on the stack for 68.9% of the day.**
  - Its own C++ is 11.0%, and helpers it calls directly (`Memory::write`, `Frame`) another ~5.5%.
  - 52.4% is in calls through `Program::call` → `Cpu::call` → dispatcher: generated code 20.9%, other modules' C++ 20.7%, the native list search `0x101b1620` 5.0%, the dispatcher itself 5.2%.
  - It is entered in place from GAME.CPP's day loop (`page_10119`) for 41.7%, and through `Cpu::call` from CONTRACT_MANAGER's daily review for 20.8%.
- **What its C++ calls.** 119 distinct targets: 20 inside the module, called directly, and 99 outside, through the dispatcher (57 with C++ owners, 42 generated). The hottest, by checked-mode census counting all callers:

  | Target | Module | Calls/day |
  | --- | --- | ---: |
  | `0x10082f20` | CONTRACT_MANAGER (C++) | 15.3M |
  | `0x100cab10` | DATABASE (generated) | 9.0M |
  | `0x1014c2e0` | HUMAN_MANAGER (generated) | 5.4M |
  | `0x10082f90` | CONTRACT_MANAGER (C++) | 4.6M |
  | `0x103ecef0` | TRANSFER_MANAGER (C++) | 4.1M |
  | `0x103f43b0` | TRANSFER_MANAGER (C++) | 3.7M |

- **What imitating the PowerPC costs, as known so far** (share of the production day):

  | Cost | Share | Source |
  | --- | ---: | --- |
  | Registers in the byte array | ~1% | 2026-10-22 experiment |
  | CFM glue pass | ~1% | item below |
  | Dispatcher | ~6% | native sample |
  | Frames | ~2% | native sample |
  | `Memory::write<4u>` (self) | 10.5% | native sample |
  | `check_scalar<4u>` (self) | 4.1% | native sample |

  How much of the last two is the format and how much the stores themselves is unknown.

Steps:

- [x] **Measure the software bounds check** (2026-11-06). Throwaway build on `2bd40ea`: `check_scalar` returned at once and `Memory::write<4>` skipped its page-end test (the fast path is out of line, so both had to go). Seven alternating pairs (`tools/paired_replay.py --runs 3`, every run reaching the recorded end state): `season-day` 11.41% faster wall (11.43% CPU, base median 22.79 s, 7/7 faster); the week capture 11.50% (11.50% CPU, base 11.55 s, 7/7). The week capture is `.local/performance/club-interest-continue-base/Automation/captures/same-save-continue` (days 10 to 17 of 2002, the one the 11-06 host samples used); the 10-22 `week-capture/SeasonFixture` no longer replays (first divergence at `PBWriteForkSync`). Base medians were higher than a lone run earlier the same day (16.0 s for `season-day`), so the machine was busier; the alternation protects the ratio, not the absolute times. Reverted; binaries were in the session scratchpad only.
  - Proposal, not done: the check is one load and compare per access, but it is what turns a stray access into the C++ exception the equivalence checks compare (a fault on both sides stops both at the same place). The 4 GB reservation is already `PROT_NONE` outside mappings, but `mprotect` works in 16 KB host pages while the check is exact to the byte of each range, so hardware faults alone would miss an access past a range's end within its last page. Replacing the check needs page-aligned ranges (or accepting that difference) and a fault handler that raises the same error; your call.
- [ ] **Recruitment pilot, native-first.** The candidate scan and interest registration (`scan_candidates`, `register_club_interest`, `distribute_staff_interest`), and their calls into CONTRACT_MANAGER, STAFF_CONTRACTS, TRANSFER_MANAGER and DATE, become direct C++ calls. Drop the frames and register copies the stack audit doesn't require. Then add a derived index if the volume justifies it (see the recruitment item under Now: 1.76M registrations a day, 76% stop at an inactive entry). One measured, reviewed commit per step.
  - Victor, 2026-11-06 (mid-run): correctness first, speed is not the concern right now. Each step is gated on equivalence evidence and review; timing is recorded but secondary.
  - [x] (a) In-place owner calls (committed at Victor's request despite no gain). The generator emits `direct_owners.cpp` (`run_owner_in_place`: 2,200 entries whose page holds only the standard `try_modern_*` hook behind a plain `case`; owners that count before declining are left out; leaves may be listed, but `run_leaf` still runs first). `guest::Cpu::call_in_place` is `Cpu::call` with `run_owner_until`, which is `run_until` except that the first instruction's owner runs in place of its page: same leaf shortcut, same `GuestDispatchScope` (context transfers resume where they did), and the old path whenever a probe or routine checker is active. SHORTLIST's `Program::call` uses it except under its fixture call hook. The two CONTRACT_MANAGER queries that checks watch by PC (`0x10082f20`, `0x10082f90`) are listed through `CPP_IN_PLACE_WATCHED`; production pages keep the dispatcher for them. A first draft without the dispatcher scope was wrong for context transfers and was replaced before any build.
    - Verified: generation changes no page; strict replays of the 10 world captures that replay on `2bd40ea` reach their end states (season-day instruction count unchanged, 12,247,499,814); 21,044,225 in-place calls on season-day (8,179,296 contract queries); flipping one in 1,000 `0x103ecef0` verdicts diverges (`native import order`), zeroing `0x10082f20` results faults; generator tests 8/8. Three review passes, findings fixed or answered. After the commit (`7f755d1`, whose message wrongly says match checks were unneeded: `dispatch_until` is a runtime hot path), `tools/dev.sh test -R match_engine` passed 8/8, `match_engine_nonlocal_transfer` included.
    - Timing (5 alternating pairs, `--runs 3`, against `2bd40ea`): `season-day` -1.48% wall (1/5 faster, base 21.51 s), week -0.20% (0/5, base 11.48 s): no gain. The page path is already two jump tables before the same `try_modern_*`; the cost of a C++-to-C++ call is in the hook layers (`try_modern`, `listed`, the lambda, the register traffic), which only typed direct calls remove.
    - Stale on `2bd40ea` too, identical message: `background-fixture`, the four `sl-save` captures, and the `shortlist_manager_*` checker tests on `ui/` captures (`tactics_continue`: routine 0x103b3c50 differs from the original; `take_control`: 0x10746a30 differs; `game_save2`, `swap_offer`, `contract_offer`: `SetRect` r20; `game_load`, `detect_difference`: heap at `PBReadForkSync`). Under `--check-routines` the in-place path is off by design, so these tests could only show check mode unchanged, which they do. The two "differs" results are stale captures too, not rewrite faults: in both, the original and the rewrite stop at the same replay divergence (`GetDateTime` r20 in `tactics-continue`, as the 11-04 tactics baseline did; `native import order` in `take-control`), which the checker reports as a difference. Re-recording the `ui/` captures is Victor's (new captures).
  - (b) and (c) not started (2026-11-06, Victor left the next step to Claude after the speed-is-secondary note): they exist only for speed, and the audit below leaves (b) little (int-to-double temporaries, register and CR copies, estimated under 1%) while (c) needs a deferred stack image whose proof is delicate. The pilot so far gains nothing, under the 3% bar, so step 3 waits for Victor. The (c) idea, for when speed matters again: every registration in the distribution loop runs at the same stack pointer and overwrites the same prefix bytes (frame, draft, two `0x1014c2e0` images), so only the last image before a read survives; skipped inactive calls could write just that last one, provided nothing reads the stack between iterations (`0x100c7d00`'s frame writes are the same bytes every iteration).
  - Stack-audit facts for (b)/(c), from `--stack-audit-all` on `season-day` with `CM_SHORTLIST_MANAGER_ORIGINAL=1` (exact writer PCs): readers read the prologue images of `register_club_interest` (writer 0x10363f60: 0x1007f448 x2099, 0x103750e4 x110) and of the scan (0x1035e9f0: six readers), plus scan blocks 0x1035edf0, 0x1035f270, 0x1035f4b0, 0x1035fc04, 0x103601f0, 0x103609b0, 0x10361164. Those frames stay. Writers are run starts, so a listed PC covers its whole straight-line run.
- [ ] **Rewrite the `recompile-module` skill** and its fidelity guide for native-first rewrites, from the results above.

## Now

- [ ] **Route the generic CFM glue in place** (measured 2026-11-06). Generated `bl 0x10781320` sites return to the dispatcher, which then dispatches the glue page. The glue is left out of in-place owner calls only because 12 checker files compare the PC with 0x10781320 (`observed_instructions`). A throwaway variant without that exclusion (468 pages regenerated, then restored) removed that pass: 29.5 million per production `season-day`, out of 290 million page dispatches. Over nine alternating `--timing` pairs, it was 0.97% faster (median 0.149 s of 15.32 s, MAD 0.36 pp, faster in 9/9). The strict replay reached the recorded end state with the same 12,247,499,814 instructions. To ship it, those checkers must watch the import-descriptor observer instead of the PC, and the change needs the usual review. The passes to the destination and back to the caller remain, as for any cross-page call. Evidence: `.local/performance/2026-11-06-day-modules/glue/`.

- [ ] **Season replay checks draw counts, not draw sites** (found 2026-11-06). Each recorded RNG event is a cursor step, so the strict replay only proves how many draws happen between two OS calls. A match makes almost no OS calls, so a divergence can run for ~600,000 draws before it shows. Proposed tooling change: commit the import-order detail (expected event, pending RNG writes, matched count, caller) and an opt-in `CM_SEASON_RNG_TRACE=from:to` that prints each draw's guest call chain. The patch is in the session scratchpad. It has to be reviewed before it goes into `native/season_reference.cpp`.

- [ ] **Install the verified Hall of Fame and Greek rulebook build.** The installer found the game running. The verified ARM64 build includes all 20 Hall of Fame routines, all four Greek rulebook routines and the checked frame restore. Retry the guarded installer after the game closes and update both installation notes in the tracker.

- [x] **HALL_OF_FAME.CPP reconstruction.** All 20 entries and 2,736 original instructions are accounted for. The default C++23 owners pass 476 focused returned comparisons, a shared file lifecycle, ten focused CTests and four strict calls in the recorded startup. All 82 functions are measured by the owner-only coverage run. Three broader engine initialization tests fail with both the previous and current initializer implementations. Private evidence is in `.local/rewrites/hall_of_fame/`.

- [x] **BRA_NAT_SECOND.CPP reconstruction.** All 13 entries and 1,916 reachable original instructions are covered by handwritten owners. 521 focused returned comparisons and the complete owned competition sequence match the reference. The January replay reaches the recorded state and matches all 28 strict fixture-placement calls. Four focused normal tests pass. Private evidence is in `.local/rewrites/bra_nat_second/`.
  - [x] Single-round Série B for new seasons. The focused checks cover the 27-round calendar, table champion and runner-up, four-club exchange, and rollover from a saved playoff season.

- [x] **AFRICAN_NATIONS.CPP reconstruction complete (2026-11-05).** All 15 audited entries and 2,309 original instructions are accounted for, with handwritten owners on the default application route. 728 complete comparisons, 124 seeded mutations, 1,190 budget stops, four separately classified partial faults and 34 corruption controls pass. Four controlled sequences match complete final state, including tournament startup and a repeated update with identical RNG. The January week reaches the recorded end state on the original, C++ and production routes. A separate strict pass checks all 28 reached daily updates. All 43 functions and 1,644/1,646 lines are measured, with 277/282 raw branch outcomes. The original/export/ABI exclusions and one unwind artifact are recorded privately. Four focused CTests pass in the normal configuration. ARM64 installed and UUID verified. Tracker confirms 15/15 and 45 completed modules with 1,657 routines. Private evidence is in `.local/rewrites/african_nations/`.

- [x] **Native recruitment valuation in Continue.** A clean ARM64 Release build of `7937550` matches the recorded operation state and ordered RNG for the complete January 11–18 Continue. Three native profiles (28,598 processing samples) put the scan at 24.16% inclusive and `Scan::value` at 19.26% inclusive. The bodies of `Scan::value` and the contribution assessment it calls account for 0.54% combined (0.46–0.74% per run), including arithmetic and frame work. Of the 5.79% inclusive in that assessment, 1.87 percentage points are transcript reads. Seven alternating pairs with the same binary on both sides show paired variation (median absolute deviation) of 2.12 percentage points elapsed and 0.80 CPU. Close this register and temporary lowering hypothesis at profiling. The volatile audit and daily transition pass, including 401 original comparisons at the two target entries. The baseline tactics replay stops at the recorded `GetDateTime` input check (r20). Private evidence is in `.local/performance/2026-11-04-recruitment-valuation/`.

- [x] **Native Continue chain experiment.** The dominant sampled path is match simulation. A private native interior for side tendencies, condition consumption and small RNG draws preserves serialized final snapshots, ordered RNG, and 8,756,593 ordered match-record writes across the complete reference-save Continue. Nine alternating full pairs improve elapsed time by 1.41% and CPU by 1.49%, winning 9/9 on both clocks. Two narrower native-arithmetic variants stayed within timing variation. Production integration with diagnostic qualification is now installed as ARM64 and published in 5138d8f from the isolated native-chain-release/source worktree, preserving concurrent root edits. Seven final alternating full-Continue pairs improve elapsed time by 3.48% and CPU by 3.06%, with exact final state/RNG and all seven focused Match Engine tests passing. Evidence: `.local/performance/2026-11-04-native-chain/results.md`.

- [x] **Club interest registration performance experiment.** Installed ARM64 route profiled on `interest-pass/1` and `/3`. Checked row gate and transfer frame copies plus direct Date construction preserve final states, club order, decisions and RNG. Eleven alternating pairs improve elapsed time by 5.70% and 4.18%. A complete Continue from January 11 to 18, 2002, captured from the immutable reference save, replays with checked inputs and final state in both builds. The prototype wins all seven complete pairs, improving elapsed time by 0.65% and CPU by 0.53%. The isolated candidate app also reaches the interactive news screen from the same save. Evidence: `.local/performance/2026-11-04-club-interest/results.md`.

- [x] **Player movement performance experiment.** The installed ARM64 code path took 26.29 ms and 26.17 ms in instrumented Arsenal and Cruzeiro replays. Neighbour reaction took 7.71 and 9.36 ms inclusive, partly from recursive movement. Pre-movement contact called the existing draw routine about 52,000 times per replay. Eleven alternating Release pairs per candidate and capture showed no repeatable gain from direct possession queries, batched contact-draw frame copies, or reusing match and player fields during facing. All three variants matched the final snapshots and ordered position, possession, action and RNG writes. Keep the installed baseline. Evidence: `.local/performance/2026-11-04-player-movement/results.md`.

- [x] **Targeted ball-action completion performance experiment.** In the Arsenal and Cruzeiro 600-advance replays, ball-action resolution accounted for 91.3% and 92.2% of completion time. The ball route took 1.14 and 0.95 ms per replay, including probes. Eleven alternating Release pairs per replay showed no repeatable gain from an empty-cell fast return or checked bulk register copies for the route and occupancy frames. Both candidates matched final guest snapshots, ordered action, possession and RNG writes, and the RNG boundary digest. Keep the installed baseline. Evidence: `.local/performance/2026-11-04-targeted-action/results.md`.

- [x] **Primary action performance experiment.** On the installed receiver-release baseline, seven instrumented 600-advance replays per capture attributed 35.56/30.25 ms to primary selection, including 20.71/16.88 ms in receiver selection and 2.19/1.89 ms in cell selection (Arsenal/Cruzeiro). The two direct spatial call sites produced no repeatable gain. Specializing the nearest-distance scan called by cell selection improved median wall time by 2.67%/2.10% across eleven alternating Release pairs. Same-process pairs corroborated the result. Final snapshots, ordered action and RNG writes, and the RNG boundary digest matched on both captures. Evidence and prototype: `.local/performance/2026-11-04-primary-action/`.

- [x] **Pass receiver spatial experiment.** Checked two 600-advance match captures against the same Release baseline, including the actor queue change. Across 12 balanced rounds per capture, live-validated role/distance memoization with specialized spatial calls reduced median paired wall time by 4.23% (Arsenal) and 4.33% (Cruzeiro). The same specialization without memoization reduced it by 5.53% and 4.02%. The cache added cost in the Arsenal control and was within variation in Cruzeiro. Both prototypes match complete replay snapshots, including the profiling fallback. The cache also matches 32 focused query comparisons with changes to live positions and role tables. Evidence: `.local/performance/2026-11-04-receiver-opposition/`.

- [ ] **TRANSFER_MANAGER.CPP reconstruction.** Inventory closed, with 87 of 214 entries verified and routed in production. Paused after the offer notification block. Per-entry status, replay limits and reproducible checks are in `.local/rewrites/transfer_manager/ledger.json`.
  - [ ] Reconstruct and verify the remaining functional blocks, including transfer processing, valuation, callbacks and persistence.
  - [ ] Verify combined routing and replays, review, build and install the app, push the owned changes, and update the progress tracker.

- [x] **Daily and match performance investigation (2026-11-03):** host-only profiling of a completed reference-career week identified MATCH_ENG (60.1%) and SHORTLIST_MANAGER (24.4%) as the largest disjoint inclusive processing paths. A separate current 600-advance match profile identified action selection, role/position queries and receiver scans, with substantial dispatch/memory/guest-frame overhead. Six repeat-state checks on each of two match snapshots and five recorded-end-state checks on each of two daily operation captures passed. No optimization or Windows speed comparison is claimed. Details and limits: `docs/native-background-performance.md`, current hotspot diagnosis; compact private evidence: `.local/performance/2026-11-03-hotspots/`. Removed task-owned diagnostic app/runtime/save copies and probe binary (~1 GB); retained ~11 MB. No production or installation changes.
  - [ ] Measure remaining invariant candidate/contract lookup reuse in SHORTLIST_MANAGER. The spatial/role experiments are delivered; use current profiles and paired evidence for further optimization rather than repeating the completed work.
  - [x] Checked four-byte writes are frameless on the normal ARM64 path in `6cded09`. Nine focused memory and match-engine tests pass. Five alternating stock/Release pairs reduce median January replay elapsed time by 3.91%, with matching recorded state and ordered RNG. Published and installed. Private evidence is in `.local/rewrites/bra_nat_second/performance/runtime-word-store/`.
  - [ ] Diagnostic limitation: old full season-day replay fails GetPort input validation (r19); fresh All-Leagues-21Dec Continue stops on an invalid cursor hotspot (selector 0xff, code pointer passed to SetCursor). Origin unresolved. Neither supplies a completed day timing; the reference-career week succeeds. No separate complete no-fixture-day timing was established.

  - [x] Reduce repeated reads and dispatch in MATCH_ENG–MATCH_PL receiver and distance scans. Seven alternating timing pairs on each capture reduced median paired wall time by 10.76% (677) and 11.35% (2262). Both 600-advance captures agree byte for byte with and without diagnostics. The Release app passed guarded installation. Commit `9cb0bba`.
  - [x] Measure repeated candidate work in SHORTLIST_MANAGER and test direct primary-contract calls. The checked `daily-transition` replay reaches one internal `scan_candidates` call from `transition_staff_links` even though the dispatch census reports zero. It visits 7,176 candidates, evaluates 1,146 and makes 4,123 primary-contract queries (150 absent) and 3,470 joined-date cutoff calls. Instrumented medians are about 0.19 ms for the queries and 0.33 ms for the cutoff calls, including clock overhead. The interest-pass control does not enter the scan.
    - The two Release variants retain each lookup and publication. Seven and nine alternating pairs for the first variant give 2.18% and 0.87% median wall gains (1.99% and 0.90% CPU). Eleven pairs for the dedicated direct call give 0.42% wall and 0.41% CPU, below the paired variation (1.58 and 1.54 percentage points MAD). The player fixture favors the variants, but the captured operation does not show a repeatable gain above variation. Interest-pass timings fluctuate in both directions.
    - Checked original/default/direct replays agree on final state and RNG. Full-scan fixture comparisons cover missing and changed contract indices, ordered contract publications and RNG, and the relaxed second pass. The routine checker detects deliberate corruption. Both variants were discarded. The day and week captures fail at native import order, so there is no full Continue timing. Private logs and timing samples: `.local/performance/shortlist-scan/`.
  - [x] Re-measure the installed 95-entry MATCH_PL build. The reference career and England-only preseason both exercised match construction on all observed complete days. Retain the match-day and detailed-match timings and the separate non-match processing profile in `docs/native-background-performance.md`. A complete match-free day remains unmeasured.
  - [x] Optimize the MATCH_ENG role-table leaf and its MATCH_PL callers. Seven alternating pairs per capture reduced median paired wall time by 9.20% (677), 10.34% (2262) and 2.50% (background fixture). Both detailed captures agree byte for byte with/without diagnostics and match the original routes for observed state. Five focused original-entry checks returned 10,467 matching cases. The Release app builds.
  - [x] Recover a checked background-fixture benchmark. The old snapshot ended inside the original wrapper; running its original epilogue to the saved caller continuation normalizes the expected state. The completed fixture consumes all 41 native calls and agrees with the recorded game state. Private timing and verification: `.local/performance/2026-11-04-residual/`.
  - [x] Replace repeated routine searches in CONTRACT_MANAGER and SHORTLIST_MANAGER with sparse address tables, and cache the exceptional-conversion trace setting used during MATCH_ENG tendencies. The integrated Release candidate improves median paired wall time by 9.45% and 10.06% on the two detailed matches, 6.85% on the background fixture, 1.08% on daily transition and 1.25% on the interest pass (seven alternating pairs each). The staff scan gain of 0.89% is within variation. Eight focused CTests and both original/default detailed replays pass. The runtime continues to emit exceptional conversion traces when enabled at launch.
  - [x] Reject tendency attribute-read reuse and contract negotiation FPR republish experiments. Their checked operations show no repeatable gain. Recreate the controlled 32,093-visit staff scan and verify it against the original with its void ABI and ordered RNG/contract publications.
  - [x] Pack guest FPSCR class and summary accesses. Seven alternating pairs improved detailed match wall time by 2.56% and 3.66% and background by 7.22% in isolation. Recruitment controls were within variation. The scalar differential matched 100,000 cases and the focused regression exercises all 1,024 status/enable combinations, including neighboring byte preservation.
  - [x] Index the 95 MATCH_PL entries with one-byte sparse slots. The isolated wall gains were 1.01% and 1.28% over seven pairs on both detailed captures. The 95-entry route sweep, six focused CTests, and both captured original/default replays passed. Packed FPSCR and routing together also produced byte-identical full snapshots versus the previous Release baseline.
  - [x] Isolate lineup setup in the match factory. A private display fixture allows the real setup code to run here. Five controlled returns agree in game-observable state and complete both starting elevens. The dispatch probe sees 2,015 suitability entries at 0x10211e70, formation choice twice and position assignment four times per match. Full stack comparison saw a differing byte below the restored stack pointer; the setup baseline uses the operation comparator.
  - [x] Count valuation reach on checked captures. The interest pass reaches 467 contract negotiations/base valuations. The staff scan reaches 28,471 familiarity queries at 0x100ce0a0 and the daily transition reaches 10,352. Controlled benchmark and test evidence: `.local/performance/2026-11-04-hot-paths/`.
  - [x] Validate the combined FPSCR and MATCH_PL routing changes in seven additional alternating pairs. Detailed-match wall gains were 2.37% and 2.04% versus the preceding Release baseline. Reject the stack reload experiment for candidate contribution and contract base value. It slowed the checked daily transition by 0.66% and interest pass by 0.47%.
  - [x] Separate warm lineup setup from cold commentary I/O. The original resource initializer issued 370 imports on the first call and none on the second. Seven warm Arsenal–Manchester United runs agreed in game-observable state and had a median of 18.56 ms, 13,580,385 instructions and 838 imports. Cold I/O dominated the isolated cold run. The reference and England-only career samples placed about half of the setup samples in suitability pages and showed no sustained commentary reads. The 2,015 scorer entry dispatches are a lower bound. The scorer's unconditional rating child completes 9,851 calls per warm match.
  - [x] Compare the familiarity prefix and rating return against their generated bodies. The guarded candidate passes 576 familiarity, 2,560 rating and 370 budget and dispatcher boundary comparisons, plus five focused CTests. Its median paired wall gains were -0.03% on staff scan (nine pairs), -0.42% on daily transition and +0.96% on interest pass (seven pairs each). The interest gain did not repeat the earlier series, and the prefix alone gained about 0.4% on staff scan in two series with comparable variation. Two warm setup fixtures gained about 0.6% within variation. Discard both variants. Private inputs, source and results: `.local/performance/2026-11-04-valuation/`.
  - [x] Classify condition refresh in warm lineup setup. The scorer calls fitness and current injury 9,851 times each in Arsenal–Manchester United. The complete refresh census, including same-page calls, sees 21,098 calls per Arsenal–Manchester United setup and 19,586 per Cruzeiro–Manchester United setup. All take the same-date return at `0x10187ba0` in three repetitions per fixture. Setup work counts and game-observable state agree. Refresh itself holds 16 of 238 samples in the independent warm Arsenal profile. Private evidence: `.local/performance/2026-11-04-suitability/`.
  - [x] Lower the condition refresh's 19-GPR stack spill and reload as two checked byte copies at `0x10187a44` and `0x10188480`. The routine keeps its original same-date, initialization and update branches. Each instruction retains its scalar path for overlapping observations, locks, fragmented mappings and partial faults. The warm setups matched final state and instruction/import counts. Eleven alternating pairs per setup with a native drawing observer gave 8.10% and 8.46% median wall gains, with 11/11 wins each. The initial observer-free pairs gave 11.45% and 9.62%. Same-process daily transition and background controls were within variation. The generated-body differential matched 116 cases, including stale-date record updates, initialization, budgets, partial faults and callback traces. ARM64 app builds and all five focused CTests pass. Evidence: `.local/performance/2026-11-04-register-frame/`.
  - [x] Lower the four audited frame pairs in generated suitability, player valuation and staff assessment. All eight sites match their scalar forms in 248 exact comparisons. Against the condition-frame baseline, eleven alternating pairs per workload gave 7.86% and 7.80% gains in the two warm setups, 1.18% in staff scan and 1.38% in interest pass. Daily-transition timings stayed within variation. Direct comparison against the pre-frame baseline with native drawing observation gave 15.66% and 16.18% paired wall gains in eleven of eleven pairs each. The six affected pages were regenerated, the ARM64 app builds, and six focused CTests pass. Evidence: `.local/performance/2026-11-04-valuation-frames/`.
  - [x] Measure handwritten contract valuation frames and live register binding separately. All four checked interest passes reach negotiated valuation (467, 436, 444 and 420 dispatches). The bulk-frame and redundant-register-write variants agree with all recorded end states. The initial smaller pass gained about 1.9% with either variant, but its second series regressed 1.94% for frames and 0.32% for register binding. The larger controls stayed within variation. Discard both. Evidence: `.local/performance/2026-11-04-handwritten-frames/`.
  - [x] Attribute finance classification `0x100f55b0` in interest-pass/1. Seven instrumented replays match their recorded end state and find 1,787 calls per pass (1,110 from Shortlist, 668 from Contracts, nine from the club caller). The classifier including its child and probe took about 0.235 ms per pass, around 0.4% of the measured operation. The smaller pass reaches 27 calls. Defer this low-share leaf.
  - [x] Reprofile the two drawing-observed match captures and the larger `interest-pass/1` and `/3` recruitment operations. The private timed census found 7,554 and 3,303 interest registrations per replay, including 3,469 and 1,316 contribution assessments. In `/1`, 5,357 dispatched protected-player checks took 0.61 ms including instrumentation, and 872 release-term queries took 0.04 ms. Two row-scan variants changed the two workloads in opposite directions. The plain club-control bulk spill and the match commentary frame copy stayed within paired variation. Discard all four experiments.
  - [x] Call the verified MATCH_PL position predicates and strategy query directly from pass-receiver scoring. Keep dispatch for diagnostic routes and observed strategy-frame writes. Nine separate-binary alternating pairs per 600-advance fixture gave 0.66% and 0.99% median wall gains with eight wins each. Full guest snapshots matched byte for byte. The ARM64 build, three focused CTests, both observed/unobserved match replays, and the focused receiver and MATCH_PL comparisons pass. Evidence under `.local/performance/2026-11-04-residual-profile/`.
  - [x] Split candidate contribution time by phase and charge the dispatched valuation dependencies by call site in interest passes `/1` and `/3`. The generated estimate takes 9.46 ms and 1.63 ms inclusive in the phase profile. The judge scan takes 3.20 ms and 1.51 ms. In the separate dispatch profile, negotiated valuation takes 2.79 ms and 2.12 ms and the funds query takes 1.74 ms and 1.42 ms. The judge scan, direct rating, rating cache, finance frame, duplicate price subtraction and dual club-control experiments showed no repeatable gain. Evidence under `.local/performance/2026-11-04-contribution/`.
    - The finite-input rating arithmetic group passed 7,000 exact comparisons and gave +0.45% and −0.18% in nine separately linked pairs. Discard it. The estimate's signed attribute block at `0x10217c58` is the largest single block by charged instructions on `/1` (3,273 visits and 225,837 instructions), with 298 visits on `/3`. Its direct sum saved about 0.10 ms per instrumented `/1` operation, but was 1.98% and 0.24% slower in the whole paired replays. Discard it.
  - [x] Time the typed pass-receiver phases and original commentary/relationship entries. Reachability and exposure together account for 14.3 ms in 677 and 12.3 ms in 2262, including their callees and probes. Commentary takes about 1.0–1.2 ms and the two staff relationship entries together take less than 0.07 ms per replay. The receiver's direct relationship variant had no repeatable gain.
  - [x] Inline the memory-free absolute-value leaf in MATCH_PL geometry. Preserve both guest budget blocks, return registers and the signed-shift carry. Nine separately linked alternating pairs per capture with drawing observation gave 3.55% and 3.41% median wall gains, with nine wins each. All 7,168 full register and budget comparisons matched. Evidence under `.local/performance/2026-11-04-estimate-block/`.
  - [x] Attribute negotiated valuation by caller and phase. Preparation takes 0.93 ms and 0.87 ms in interest passes `/1` and `/3`, of which the base quote takes 0.50 ms and 0.48 ms. The first league-table lookup inside club relationship takes 0.30 ms and 0.08 ms. Three virtual predicates together take under 0.01 ms per replay. Discard the direct club classification, native potential tail and two record-swap variants. None confirmed a full-replay gain.
  - [x] Compare default C++ against forced original one module at a time in the checked world replays. Seven pairs per module and capture gave Contracts median wall gains of 0.81% and 0.93% on interest passes `/1` and `/3`. Shortlist Manager gained 5.07% and 2.86%. The daily-transition estimates varied by pair. The recorded operation states and import counts match. Evidence under `.local/performance/2026-11-04-valuation-stages/`.
  - [x] Compare the current match routes with Match Engine, Match PL and both modules forced original in turn. The normal drawing observer stays attached. Seven alternating pairs per control and capture matched live game state, RNG, clocks and import counts. Default C++ reduced 600-advance wall time by 18.79% and 18.01% against original Match Engine, by 9.36% and 7.35% against original Match PL, and by 20.07% and 19.46% against both original routes. Evidence under `.local/performance/2026-11-04-valuation-stages/`.
  - [x] Use checked bulk spills and reloads in MATCH_PL `MovementFrame`. The differential preserves the live guest stack, scratch, instruction and import counts in both 600-advance captures. In eleven alternating pairs, wall time improved 0.71% in 2262 (10/11 wins) and 0.50% in 677 (7/11 wins, within variation). Both focused movement modes returned 18/18 comparisons. The two full captures agree with and without diagnostics.
  - [x] Allow the direct MATCH_ENG/MATCH_PL role and distance calls when a drawing observer covers a disjoint interval. Guard the complete stack span, including nested lookup frames, and keep dispatch for overlapping writes and other diagnostic routes. With native drawing observation, eleven alternating pairs improved 600-advance wall time by 19.22% in 677 and 19.05% in 2262, with 11/11 wins each and exact state/accounting agreement. The ARM64 build, three focused CTests, 252 role/distance comparisons and both captured replays pass. Evidence: `.local/performance/2026-11-04-handwritten-frames/`.
  - [x] Rebase note (2026-11-06): this working-tree line and upstream implemented the same MATCH_ENG/MATCH_PL role and spatial shortcuts differently. The rebase kept upstream's published versions (7937550, 9e62dfa, 3182749, 384bdd4) in `match_eng_space.cpp` and `match_pl_context.cpp` and dropped this line's `direct_spatial_scan`/`scan_direct` and templated `role_from` variants; the item above and its measurements describe the dropped variant. It also removed this line's debug-lock checks, since upstream removed the lock (c004319). The original commit is `backup/wip-dc00746-before-rebase`.
  - [x] Compare the optional bulk frames for the action dispatcher, primary selection and pass receiver. The same-process prototype improved 677 by 1.26%, but the integrated build was 0.35% slower in 677 and 0.27% slower in 2262 in nine alternating pairs, within variation. Both final snapshots agree byte for byte. The candidate passes 10,845 focused action comparisons and the full replays. Discard the opt-ins and the shared Frame refactor.
  - [x] Reuse the direct-call routing decision in five MATCH_ENG spatial routines. Nine matched pairs reduce detailed-advance wall time by 3.88% and 3.83%, with byte-identical final snapshots. A late observer still intercepts all role and distance calls. The separate background fixture improves by 2.00% over seven pairs.
  - [x] Use checked bulk register transfers in the resolver reached by Contracts club lookups. Nine pairs reduce recruitment wall time by 3.09% and 2.08%, and daily transition by 1.50%. The secondary-index reuse prototype fails to repeat its incremental gain and is discarded.
  - [x] Reuse saved register values on early club-contract returns. Nine alternating pairs replaying 99,190 captured inputs against a fixed initial snapshot give a 17.62% median wall gain with exact results and final state. Two warm lineup setups gain 1.10% and 0.51%, the latter within variation. Recruitment and daily-transition controls stay within variation. The fixed-state replay exercises more resolver calls than the observed day prefix. Evidence: `.local/performance/2026-11-04-lineup-contract/`.
  - [x] Isolate Shortlist staff name costs. In the controlled scan, 288 calls spend about 0.45 ms in name formatting and 0.01 ms in comparison, including timing probes. The sampled reference week puts 124 of 5,035 processing samples in this path. The direct string calls, bulk formatter frames, their combination and allocation-free BlockMoveData preserve the checked operation state but show no repeatable staff-scan gain. Discard these variants.
  - [x] Complete the flag-clear transfer-status return directly from the candidate scan. It preserves the two guest frames, return registers, destructor accounting and original instruction charge. The controlled staff scan exercises 28,286 such calls and gains 3.29% median wall time in nine separately linked pairs, with nine wins. Daily-transition and interest-pass gains do not repeat above variation. The focused differential matches 144 cases and four decline controls. Evidence: `.local/performance/2026-11-04-shortlist-names/`.
  - [x] Forward 44 scratch loads in the staff score role block from their still-live guest registers. Keep every stack write, the original arithmetic and instruction accounting. Nine alternating pairs of normal Release builds give 1.69% wall and 1.53% CPU gains on the controlled staff scan, with eight wins on both clocks. The final snapshots match byte for byte. All 125 focused comparisons and nine CTests pass. Discard the conversion and arithmetic-flag variants. Evidence: `.local/performance/2026-11-04-staff-score/`.
  - [x] Measure actor queue comparison and descriptor dispatch in both detailed match captures. The comparator makes about 78,000 calls and takes about 10 ms per replay including probes. Descriptor dispatch takes about 1.6 ms separately. Discard the scratch, GPR, priority-read, descriptor-fusion and arithmetic-status variants after alternating pairs show no gain above variation in both captures. Evidence: `.local/performance/2026-11-04-match-intensity/` and `.local/performance/2026-11-04-match-callback/`.
  - [x] Attribute the Shortlist row contract gate on four interest passes and daily transition. Passes 1 and 3 reach 29,835 and 7,088 calls per replay and time the gate at 15.17 and 3.96 ms inclusive of probes. All calls in these captures reach the expiry-band branch. The transfer price and start-date window dependencies are the two most expensive children on both passes. Evidence: `.local/performance/2026-11-04-shortlist-gates/`.
  - [x] Remove default Date dispatch from the transfer price, eligibility and contract start-date window calls. Copy the window's five saved GPRs on the guarded path. Eleven paired Release overlays per capture give 2.61% and 1.97% wall gains with 9/11 and 8/11 wins. The normal ARM64 build matches both baseline snapshots byte for byte. Both dispatch-probe controls and six focused CTests pass. Evidence: `.local/performance/2026-11-04-shortlist-gate-frames/`.
  - [x] Integrate the guarded stack span for the contract expiry-band routine. The normal ARM64 Release build gains 2.74% wall and 2.63% CPU on interest pass 1 in nine pairs. Pass 3 and daily transition stay within variation. Both interest snapshots match byte for byte. Five focused CTests pass, including 50 production expiry comparisons and the debug-lock guard. The signed build is ready for installation. Evidence: `.local/performance/2026-11-04-contract-expiry/`.
  - [ ] Continue with the high-cost valuation branches in SHORTLIST_MANAGER, CONTRACT_MANAGER negotiated valuation, and the residual MATCH_ENG setup/tendency and MATCH_PL action/movement work. Keep a separate checked timing per path and distinguish a fixture from a complete Continue.
    - Five controlled staff scans time 15,551 calls to score staff at `0x101ad080` per replay (16.20 ms inclusive) and 32,093 eligibility checks (25.01 ms inclusive, including probes). The latter makes 29,229 listing checks and 28,286 transfer-status checks at `0x103f43b0`. The staff scorer reaches the existing familiarity path 28,471 times and rarely reaches the date-construction branch.
  - [ ] Deliver the verified performance diff when the Git index is writable. The sandbox refused the index lock. The installed ARM64 executable matches Release build UUID `23A435FD-7354-3C80-BD13-AB9852DFD95A` and passes strict signature verification.
  - [ ] Full Continue timing remains pending. The older full season-day replay failed GetPort input validation (r19), and the current replay stops at native import order. The fresh All-Leagues-21Dec run stopped on an invalid cursor hotspot (selector 0xff, code pointer passed to SetCursor). The reference-career week previously completed. Its pre-frame baseline app is frozen privately, but a fresh isolated launch exited in AppKit registration and Launch Services and Computer Use could not open the copy in this session. No separate complete no-fixture-day timing was established.

- [x] **Custom English promotion rules (2026-11-02):** three automatic First Division promotions, ranks 4–11 in a fixed single-leg playoff with higher-seeded quarterfinal/semifinal hosts and neutral final, and four Premier relegations. Existing saved seasons retain their format until next-season configuration. Original source and both installed/built app snapshots preserved privately in `.local/backups/english-rules-original-20261102/`. Seven focused CTests pass: custom rules (16 quarterfinal /64 final combinations, original home sorter, stage save/load bytes, classification, four-club transfer, all place bytes, legacy transition and negative control), retained original-policy module equivalence/routing/audits and CUP_STAGE equivalence. Static Astra field diagnosis and independent read-only diff review pass; code-review skill unavailable. Normal ARM64 app installed, signature verified and build/install UUID `783567D4-B927-308E-980A-EC0E604E092D` matches. Tests model allocation/I/O/news and sorted-table boundaries; no career/full-season gameplay run. User-editable competition rules are documented as future work.

- [x] **Codex reconstruction skill refresh (2026-11-03):** updated the installed skill and repository source with explicit overtesting guidance: focused routine/affected-caller checks, combined checks at coherent block/module closure, reuse of valid evidence, behavior-driven case selection and retirement of redundant prefixes. Retained original/rewrite fidelity, meaningful coverage and final module closure gates. Both copies validate and their edited files match.

- [x] **Restore debug player attributes (2026-11-02):** the player Debugging menu restores all 50 pre-maximize bytes and releases the lock. Repeated maximization preserves the first snapshot; version 2 native metadata retains snapshots across saves and reads legacy locks without inventing originals. Record reuse clears snapshots. Strict compilation, scoped manual diff review (code-review skill unavailable), and three focused CTests pass: debugging contract/attribute integration, Best XI/localization and generated block accounting. Tests cover exact bytes, RNG, repeated cycles, Save As, multiple players, malformed metadata and the final-lock tombstone. Normal ARM64 app built and installed; strict signature and matching build/install UUID verified. Gameplay/manual career QA remains owner-run. Preexisting maximizations have no recoverable snapshot.

- [x] **Recompiled-module review (2026-11-02):** completed a directed review of match/tactics, management and other reconstructed modules plus shared guest infrastructure; no new gameplay divergence established in the inspected paths. All 100 selected structural tests passed. An additional legacy `test_match_engine_audit` test still expects `try_modern_match_engine` at `0x101d3f60`, now owned by `try_modern_match_eng`; the generated production route is correct. The known non-single FMA rounding limitation was reproduced with `(1 + 2^-24) * 1 + 2^-54`: actual 1, correctly rounded binary32 1 + 2^-23. Private reproducer: `.local/reviews/2026-11-02/fma-rounding.cpp`. No production edits, gameplay runs, dynamic module equivalence campaign or performance measurements.
  - [ ] Fix checker routing in `contract_manager_adapter.cpp:94` and `shortlist_manager_adapter.cpp:82`: direct internal hooks bypass `wants()` and parent per-entry checks; preserve the normal direct-call path and follow MEDIA's checker-aware routing. Update the stale legacy match-engine hook test.
  - [ ] Consider deliberate I/O hardening of original-preserved behavior: `utils_files.cpp:184-201` can retry forever and ignores write/close failures; `player_stats_files.cpp:144-150` deletes the source after the unchecked copy. `db_files.cpp:228-234` similarly ignores cache write/close failures. Existing UTILS fixtures model writes as complete. Any change must explicitly account for the original behavior rather than claim to be an equivalent reconstruction.
  - [ ] Measure candidates before adoption: direct MATCH_ENG-to-MATCH_PL calls in player scans; avoid the temporary vector in BlockMoveData while preserving overlap/observers/locks; reduce repeated full sorting in MEDIA while preserving tie order and observable effects. Consolidate adapter/checker policy and equivalent FPU/integer helpers; retain the original RNG order and stack/ABI contracts.

- [x] **Isolated manager checker routing (2026-11-02):** CONTRACT_MANAGER and SHORTLIST_MANAGER `Program::call` paths now return to the dispatcher in the checker parent and for excluded entries in checker children. Normal direct calls and fixture-hook precedence are preserved. The pre-fix adapters each fail the new regression because internal calls never reach the checker. Four representative entries cover register-only results, record writes and stack frames; real generated/C++ comparisons, selected/excluded parent and child routing, original overrides, fixture refusal/context transfers and deliberate corruption controls pass. Eight existing structural tests and both new CTests pass; strict ARM64 compilation and scoped manual diff review pass (code-review skill unavailable). Built only the two changed adapters and focused executable, linked against private snapshots of existing libraries; no full application build or gameplay run. No changes to the main checkout, its generated/build directories or installed app.
  - [x] Integrated `7e3ba85` on top of NEWS_SCREENS.CPP (`3a869fc`) on 2026-11-02. The current production library, focused checker and app build successfully; all four selected CTests pass (two routing checks plus eight structural cases in the two module audits). The adapters and regression source match the isolated commit exactly. Scoped manual diff review and whitespace checks pass. Existing local review notes are preserved separately. No regeneration, shared adapter abstraction, gameplay run or installation was needed.

- [ ] **media.cpp, what's left (2026-11-02):** all 75 entries run in C++ and are installed. Stopped at Victor's request to save weekly usage. Coverage without mutations: 13,379/13,425 lines, 7,652/7,718 branch outcomes. To reach "complete": match those 66 outcomes against the 61 proofs and mappings in `.local/rewrites/media/ledger.json`, give each remaining one a case or a proof, and run all 75 together at `--mutate 8 --call-trace --argument-masks` (the last such run predates the final cleanup). `.local/rewrites/media/cov_all.sh` reruns coverage; `tools/call_arguments.py 0x10646d90 0x106a8a50` remakes the masks.

- [ ] **Older match families after MATCH_ENG.CPP (found 2026-11-01):** the builder sources of the 19 families whose 79 entries left production at the takeover still build for checks but no page calls them, so they are candidates for deletion. Five family tests were retired with entries remaining outside the module (`spatial_role`, `marking_pressure`, `pitch_distance`, `ball_contact`, `match_discipline`): those entries get checks when their modules are reconstructed. (2026-12-04: `match_discipline`'s three big routines are now MATCH_OFFICIAL.CPP's C++ and its three facades are MATCH_ENG's, so the family is only a specification; `ball_contact_facades.cpp` and `tools/test_ball_contact_audit.py` still use its builder facades, so delete the two families together.)

- [x] **SIPRINT.CPP complete C++23 reconstruction (2026-10-30):** all four completion dimensions closed: 9/9 audited entries, complete handwritten implementations, default production routing and verified delivery. Private per-entry ledger: `.local/rewrites/siprint/ledger.json`.
  - [x] Close 634 indexed instructions, source/TOC/neighbors, 8 incoming calls, 2 direct owned calls, the destructor transition vector, 12 zero padding words and one unreachable alignment NOP. Ten structural tests and seven retained engine-initialization audit tests pass.
  - [x] Reconstruct printer lifetime, page-format resource persistence, signed availability, setup, text pagination and static initialization. All 9 exclusive production owners are active; the old initializer builder leaves normal routing. Exactly 7 module/caller pages regenerate; final regeneration changes none.
  - [x] All 4,424 final returned original/C++ comparisons agree (2,212 controlled +2,212 observed production), with zero differences, partials or internal faults. All 9 production budget controls and their original-exhaustion controls pass; memory corruption is detected. Ordered dependency arguments, ABI/stack/CR/FPSCR, resource handles/bytes, cancellation/errors, signed dimensions and numerical edges are checked.
  - [x] Exercise all 346 counted body/helper lines and 113/116 branch outcomes; three remaining outcomes have independently reviewed fixed-target and original-CFG reachability proofs. Coverage uses 4,426 distinct checked child/PID profiles. Independent fidelity/oracle/coverage review and scoped diff review pass; code-review skill unavailable, explicit reviews performed.
  - [x] Original, default C++ and combined checked launch/quit replays match the immutable recorded state and 4,096,760 native calls; all 5 reached entries compare without differences. Other entries have controlled evidence. Strict syntax, normal coverage-OFF ARM64 build and 4/4 selected CTests pass.
  - [x] Install the normal app with strict deep signature verification, matching UUID F4C6848C-41A5-3364-98C2-B15B8313AB97, all 9 routine symbols and no LLVM profile runtime. Existing data and unrelated work preserved. Existing spreadsheet updated/read back and visually checked: 9/9, Concluído, 100% production; summary 25 modules /921 routines, formulas and neighbor rows preserved.
  - Limits: scripted OS boundaries establish caller contracts, not service internals or reachability of arbitrary null-success outputs. Manual career/visual/save-reload QA not retested; performance not measured. Victor owns gameplay QA outside these agent gates.

- [x] **AWARD_SHORTLIST.CPP complete C++23 reconstruction (2026-10-30):** all four dimensions closed: 14/14 audited entries, complete handwritten implementations, normal production routing and verified delivery. Private per-entry ledger: `.local/rewrites/award_shortlist/ledger.json`.
  - [x] Audit 2,224 original instructions, source/numeric pools and AWARD_MANAGER/BELGIUM_AWARDS boundaries, 16 incoming calls, three callback vectors, seven switch labels, five unreachable NOPs and every reference digest. Ten structural tests pass; no interior resume, draft or owned generated/builder fallback remains.
  - [x] Reconstruct lifecycle/serialized records, candidate insertion, ballot eligibility/recording, publication, automatic voting and three comparators. Direct nested load and actual sort callbacks are verified. Preserve the original regional-field asymmetry, signed limits, guest ABI/CR/FPSCR and RNG order.
  - [x] All 1,868 final returned comparisons agree (934 controlled +934 observed normal production); zero differences, partials or internal faults. All 14 normal-route controls and their original-exhaustion controls pass; result/memory/RNG corruptions are detected. Exercise all 445 body/helper lines and 265/266 branch outcomes; the sole zero-divisor outcome and original deeper wide/recursive sampling arms have independently reviewed reachability proofs.
  - [x] Strict syntax, independent source/oracle/coverage and scoped-diff review, and 4/4 final focused CTests pass. A representative original/C++ save replay pair reaches identical recorded final states; combined checking compares its one reached save entry without differences. Other entries have controlled evidence. Code-review skill unavailable; explicit reviews performed.
  - [x] Normal ARM64 app installed with strict deep signature verification, matching build UUID 5959C58F-2D22-308A-8640-D0D81E6E4FB0, all 14 routine symbols and no LLVM coverage runtime. Existing progress spreadsheet read back and visually verified: 24 completed modules /912 routines; formulas and neighboring rows preserved. Performance not measured. Unrelated work preserved and excluded from the commit.
  - Victor owns career, visual/gameplay and manual save/reload QA; no native reload was performed after his clarification. Updated the reconstruction skill and its delivery reference to exclude those activities from agent completion gates; skill validation passes.

- [x] **Player Debugging menu and locked maximum attributes (2026-10-30):** consolidate player actions into a Debugging submenu, maximize and persistently lock the selected player's positive and negative attributes, and place Turbo first in the match-speed menu. Preserve unrelated work.
  - Victor reported that the installed feature worked in play on 2026-10-30. His message did not separately describe a career save/reload test.
  - At Victor's follow-up request to investigate disk space, removed 77 stale CTest executables after verifying their sources, registered targets, build recipes and lack of open handles. The current app, libraries, active work, saves and captures were preserved. Free space increased from 18.05 GB to 32.09 GB. Rebuilt the small `cm-resource-checks` target and passed `resource_forks`, confirming on-demand recreation; the other 76 remain removed. Private receipt: `.local/cleanup-stale-test-binaries-20261030.json`.
  - [x] At Victor's request, free disk space by deleting 439 old, reproducible debugger/spatial-role/contract test scratch runs after checking their contents and language-file hashes against the read-only original. Kept at least three recent runs per group and 25 runs with other content. Private audit receipts: `.local/debug-attribute-cleanup-audit*.json`; free space rose from 1.72 GB to 18.33 GB. Original game data, saves, captures and the active build were not deleted.
  - [x] Characterize player lifetime and career-specific persistence; original display conversion, personal attributes, multiple direct normalization writers and comparison submenu construction were inspected. Astra found no proven free guest save field; lock storage follows the saved career and invalidates known recycled records. Proposed values produce 20 for all 31 original profile getter IDs at CA 0, 1, 100 and 200 and goalkeeper ratings 0, 15 and 20; hidden and negative bytes are included in lock-write checks.
  - [x] Debugging submenu and Turbo-first construction are implemented. Selected-speed predecessor cases pass; the enabled submenu and rendered menu order have not been exercised, as Victor will test them in play.
  - [x] The maximum action, attribute write policy, content/path-bound per-save metadata and guest lifetime hooks build successfully. Ten focused CTests pass, including original profile values, normalization with the lock active, scalar/vector/block/clear writes, another player's isolation, synthetic metadata round trips and failures, localization, selected speed predecessors, generated accounting and six match-engine checks. The enabled UI, actual career save/reload and all lifetime/exception paths have not been retested.
  - Victor will test the feature in his own career; do not prepare or run an isolated career for this task. Native career save/reload is not retested unless he later requests it.
  - Astra identified and the worktree now clears attribute-save tracking when an interrupted quick save is abandoned. All ordinary writer returns share `0x1034de8c`; a recoverable nonlocal transfer from a normal save is not established and is not claimed as covered.
  - Astra traced ordinary new-career creation through database teardown and reload; the in-career Selected Leagues screen does not invoke the creation entry. A direct artificial call to the creation entry while retaining an old database could reuse its maximized bytes; that is not established as a supported UI path.
  - [x] The normal ARM64 build was installed after Victor closed the game; strict deep signature verification passes and UUID DBE0658E-CD84-380C-8087-F4FD70BC7B61 matches the validated build. No LLVM coverage runtime is present. Existing game data and unrelated worktree changes were preserved.

- [x] **INTERNATIONAL_AWARDS.CPP complete C++23 reconstruction (2026-10-30):** inventory, implementation, default production and verification/delivery closed for all 3 entries /397 indexed instructions. Private per-entry evidence: `.local/rewrites/international_awards/ledger.json`.
  - [x] Reconstruct derived construction, six-prize allocation/initialization and dated publications as typed C++23. Exact source/TOC neighbors, two transition vectors, incoming/interior flows, zero padding and digests close the boundary; 10 structural tests pass. Normal constructor uses the owned initializer directly through the original TOC/LR boundary.
  - [x] Complete 5,274 returned original/C++ comparisons (2,637 controlled +2,637 observed production), with zero differences, partials or internal faults. All allocation masks, signed-byte load status, assertion reporting, signed dates, unsigned years and publication outcomes are covered. Actual calendar dependencies test deadline neighbors in common/leap/century years. Wrong-memory corruption is detected; all 3 zero-budget production controls and original negative controls pass.
  - [x] Exercise 35/36 body branch outcomes and 149/150 lines; the alternate virtual target requires noncanonical vtable/descriptor mutation, with an independently reviewed reachability proof. Source coverage uses only the valid run profile. Independent read-only diff review and follow-up, strict syntax and all 5 selected CTests pass. A fixture leaf-routing discrepancy was corrected without relaxing comparison requirements; the initializer retains the original assertion suffix's r3 result.
  - [x] Replay the recent recorded career reload with original, default C++ and checked C++ routes, all matching the immutable expected state and 530,950 native calls; constructor and nested initializer each have one returned real-state comparison. Older ui/game-load has the same preexisting allocation-transcript mismatch on both module routes; its inputs/expectations remain unchanged.
  - [x] Build and install the normal ARM64 app, UUID E902A4F3-2FDB-32B3-B9A1-0A0A136A963E, with strict deep signature verification, active production adapter and no LLVM coverage runtime. Existing game data preserved. Existing tracker updated/read back: 3/3, 100% production, Concluído; summary 23 modules /898 routines. Affected note row resized to avoid clipping.
  - Limits: modeled external boundaries establish caller contracts, not service internals. No module-owned serializer; native career save/reload not retested. Performance not measured. Gameplay QA belongs to Victor and is outside these gates.


- [x] **CASH.CPP complete C++23 reconstruction (2026-10-29):** all four completion dimensions are closed: 12/12 audited entries, complete typed C++23, normal production and verified installation/delivery. Private per-entry evidence: `.local/rewrites/cash/ledger.json`.
  - [x] Close 12 entries /2,847 indexed instructions, source/TOC/neighbors, 868 incoming calls, six owned calls, four switch banks, no callbacks/interior entries and all 21 skipped words. Nine structural tests and 33 retained legacy source/data audits pass.
  - [x] Reconstruct all 12 entries as typed C++23: conversions/editing/presets, 25 currency profiles, labels and full/compact formatting. All 12 exclusive `cash_adapter` owners replace the three legacy builder families, including direct callers; 89 module/caller pages regenerated and audited.
  - [x] Complete 9,354 returned comparisons (4,677 controlled +4,677 observed production), zero differences/partials/internal faults. Three result/amount/text corruptions are detected; all 12 no-owned-instruction-budget production controls pass while the originals fail their negative controls. Actual arithmetic/string/printf dependencies run; alert and transitive BlockMoveData boundaries are explicitly modeled.
  - [x] Close behavioral coverage: 197/208 body outcomes plus2/2 shared helper outcomes exercised; all 11 remaining outcomes have independently reviewed immutable-bank, decimal-loop, format-layout or enum reachability proofs. LLVM fork coverage uses a locked merge pool with checked explicit child flushes. Independent source/oracle/coverage and scoped diff reviews pass; code-review skill unavailable.
  - [x] Final normal ARM64 app/checker/replay build (CASH coverage OFF), strict syntax and all 4 selected CTests pass. Original/default-C++ game-save2 replay pair reaches the recorded state; combined checked replay compares three actual calls plus12 completed real-state synthetic calls, all without differences. Old game-load fails HGetVol r27 on both routes and is excluded. Save/reload not retested; CASH owns no serialization. Performance not measured.
  - [x] Existing tracker row 13 certified Concluído and read back with 12/12 C++23 and 100% normal production. Formulas/neighbors are preserved; summary verifies 22 completed modules /895 routines. Native Google Sheets visual inspection confirms the final note and summary fit.
  - [x] After Victor closed the game, ordinary installation and strict deep signature verification pass. Installed ARM64 UUID 878C5AF0-5031-33AF-9E15-1437E4E21A64 matches the validated build, contains all 12 CASH symbols and no LLVM coverage runtime. Existing game data were verified/preserved; the earlier running-game guard was respected. Unrelated quick-save/MATCH_PL/bridge work is preserved and excluded from this scoped delivery.

- [x] **FIFA_RANKINGS.CPP complete C++23 reconstruction (2026-10-29):** all 15 audited entries implemented, active in normal production and installed; all four completion dimensions are closed. Private per-entry evidence: `.local/rewrites/fifa_rankings/ledger.json`.
  - [x] Close inventory: 15 entries / 1,575 indexed instructions, 0x104866f0–0x10487ff0. Neighbor/source and numeric pools, all incoming/cross-entry flows, both comparator transition vectors, 77 instruction-byte pointer coincidences and 25 skipped padding words audited. Eight structural tests pass, including stale-digest/duplicate/disabled-owner controls.
  - [x] Reconstruct lifecycle/storage, match points, signed-period queries, expiry/annual shifting, six-year weighting, sorting and positions as typed handwritten C++23. All 15 default entry guards and direct owned calls are active, without owned builder/generated fallback or observer gate. Exactly seven module/caller pages regenerated.
  - [x] Complete 1,688 returned comparisons (844 controlled +844 observed normal production), zero differences/partials/internal faults. Output, returned-count and serialized-byte corruptions are detected. All 15 zero-instruction-budget production controls pass while original bodies fail their corresponding negative controls. External calls compare ordered arguments, CR and preserved FPRs; partial-item reads/writes preserve byte prefixes.
  - [x] Close behavioral coverage: 249/250 domain outcomes and all 501 source lines exercised; the remaining repeated world-cup equality is dominated by an earlier inequality across read-only queries. The compiler-only constant-loop 0/0 record is excluded explicitly. Independent source/oracle/final-diff review and strict syntax pass; code-review skill unavailable, explicit reviews performed.
  - [x] Original/C++ native-save replay pair and exhaustive combined module replay reach the recorded state; the real capture reaches one owned save call, compared without differences. Final coverage-OFF ARM64 build and 4/4 focused CTests pass (module audit/equivalence, generated direct-owner calls and block accounting); strengthened bytewise-pointer audit also passes after its final refinement.
  - [x] Save an isolated all-leagues career through the original File menu, quit normally, restart and load the new file through document-open. All 213 rows (8,520 nonpointer bytes), 12 header bytes, 107 populated histories /2,964 bytes and the date are preserved; Continue remains available. Original files and the user's running session were preserved.
  - [x] Guarded installation and strict deep signature verification pass; installed UUID DBE26C2B-42B0-3E60-B1E5-518C1E71883D matches the normal build, with no LLVM coverage runtime. Existing progress spreadsheet updated/read back and visually checked: 15/15, 100% production, Concluído; formulas/neighbor rows preserved, summary 21 completed modules /883 routines.
  - Limits: external fixture models establish caller boundaries, not dependency internals. Append retains the original unchecked allocation-null access; no returned recovery comparison is claimed for that fault. Performance not measured; Victor owns gameplay QA. Unrelated quick-save/MATCH_PL changes are preserved and excluded from the scoped delivery.

- [ ] **Command-S quick save (2026-10-29):** identify the original career-save destination and safe dispatch boundaries; implement saving to the last saved file outside a human-managed match, and verify isolated persistence and exceptional cases. Preserve concurrent reconstruction work.
  - [ ] Candidate built and installed. Full successful load/save paths are tracked separately from the original autosave preferences, and the shortcut uses the original save dispatcher while rejecting a running human match. Victor chose to test the candidate himself; the original active-history guard is bypassed for an explicit quick-save request outside a running human match, so pre-match/modal persistence remains unconfirmed.
  - [x] Victor confirmed that saving with Cmd+S and loading the resulting save worked (2026-10-29). This confirms the path he exercised; it does not characterize the other screens or the in-match restriction.
  - [ ] Static review found tactics subdialogs whose handlers call only the fallback dispatcher (0x102a83a0), not the quick-save dispatcher (0x102a54b0); requests could remain queued until the dialog closed in the previous candidate. The new monitor route targets these dialogs, but has not been played.
  - [ ] Astra read-only analysis: calling the entire 0x102a54b0 dispatcher from those dialogs has unrelated UI/network effects and is not safe solely by preserving registers; its save branch uses a 0x1620-byte original frame. The current bypass of active-history count also permits saves while tactics edits exist only in screen-local objects; the original serializer writes global CTACTICS, so the saved career may contain earlier applied values. Applying drafts before save would alter Cancel semantics. A dedicated serialization path after a handler boundary may address routing, but the monitor boundary and separate modal loop are not yet proven universal or safe. No game or test was run for this analysis.
  - [x] Victor chose to save the already-confirmed state while tactics edits are open, retaining the ability to cancel those edits. Do not apply drafts for quick save; Victor owns gameplay testing.
  - [ ] The 255-byte quick-save destination limit is not only a host-side buffer choice: original writer 0x1034ba30 also assembles a path at stack +0x4f8 before the neighboring +0x5f8 buffer. Do not remove the limit or claim longer-path support without establishing the original writer's path-construction bounds.
  - [ ] Astra confirmed an existing original-writer data-loss path affecting the previous quick-save candidate: 0x1034ba30 removes the requested destination in several disk/memory failure paths, and removes it before the final rename. With the temporary-save option disabled, failure cleanup can also remove the destination as the working path. The final rename can fail after the old file is removed. The updated app uses staging and atomic promotion; not all serialization failures are observable. Victor was advised to retain a separate save copy. No failure-path game or test was run.
  - [ ] The quick-save writer disables native command delivery and invalidates its cached screen context while active; raw Carbon/Apple-event callbacks can still occur.
  - [ ] Astra's static IO audit found no single existing error signal for a safe promotion: the writer ignores some subserializer and archive close/write returns; fork IO and Classic IO return through separate dispatch paths; `make_durable` currently ignores flush errors. A staging transaction must retain operation/path/ref-specific write, seek, flush and close failures, check durability and promotion separately, and avoid mistaking input EOF or existence probes for errors. The Hall of Fame is a separately written auxiliary file and is not protected by a main-save-only transaction. No game or tests were run.
  - [ ] Staging creates private output on the destination volume, audits file writes and atomically exchanges it only after the writer reports success. The previous main save is retained; ignored serializer-level errors, interrupted guest contexts and raw event reentrancy remain unresolved. Corrected the writer's success tracking for the option that skips the final rename. No game or test was run for this version.
  - [ ] The staged writer now restores the original destination text before the dispatcher's error dialog, and file creation/open/rename exceptions on a resolved staged path latch an audit failure. The game first checks existence before its normal pre-rename delete, so a new staged destination does not itself cause a delete-not-found audit failure. Other IO paths and ignored higher-level serializer failures still prevent a complete IO-safety claim.
  - [ ] Failed mutating File Manager requests whose paths cannot be resolved now conservatively fail the staged-write audit; an unrelated concurrent failed mutation could also reject the quick save. Strict syntax and diff whitespace checks pass. No game or automated test was run; IO and serializer coverage remain incomplete.
  - [ ] Staging prefers a private directory directly under the writable-volume root when it shares the destination device, avoiding extra guest path length for deeply nested saves; it falls back to the destination parent on another device. Both parent identities and syncs are tracked before atomic promotion. The preparation API accepts a caller-owned guest buffer for modal routing. Cross-directory promotion has not been run.
  - [ ] A quick-save request queued before another career starts loading is canceled instead of being applied to the old destination after the world changes. A request arriving during a normal load is not consumed until the loader returns and updates the destination; cancellation is reported in the command status. Normal-return hooks are known; an abandoned loader can still leave the host flag set. No game or tests were run.
  - [ ] Astra identified local monitor tail 0x1073d4cc as a candidate after the handler, history event processing and cycle callback, specifically for team and individual tactics handlers. A direct writer call there would require independent guest path storage, full caller ABI preservation on normal return, propagation of guest context transfers, and presentation restoration via 0x10742ec0. The separate client loop uses a different screen root and remains unproven. Neither route establishes universal coverage or safety against raw event reentrancy; no code or tests were run for this analysis.
  - [ ] Reject a nested original writer while a staged quick save is in progress so it cannot replace that transaction's tracking. This is a source-only guard; its guest return behavior has not been run. Astra found that a dedicated nested dispatcher alone does not prove correct abandonment: an ancestor continuation may be absorbed by the semantic-caller or unknown-scalar fallback. Do not infer writer lifetime from stack-pointer comparisons or assume nested dispatch resolves all transfers.
  - [ ] The original autosave-dispatcher route has a guard around the quick-save writer call at 0x102a5690, preserving the original guest call state on return and abandoning only host staging state on a transferred exception. Nested writers remain refused without abandoning the parent. Astra's focused read-only review found no demonstrated association or ABI error; unknown foreign scalar contexts remain unproven. The native app was regenerated, built and installed; Victor declined tests.
  - [ ] During an active quick save, quit and open/print/launch document events are held until it returns, while ordinary input remains available for writer error dialogs. A read-only review found no demonstrated queue failure; `FlushEvents` can still remove held events according to the game's requested mask. The updated app is installed; the change has not been run.
  - [ ] The new route consumes queued saves at the local monitor tail and in the client loop, using an independent guest buffer and restoring the caller's guest registers on normal return. Known progress calls (37 writer + 24 base-save) are quiet only for this route, preserving the open screen; original error dialogs remain active. A scoped dispatcher guard prevents the identified ancestor-frame case and abandons the staged save if a context transfer escapes. Unknown scalar-context fallbacks and other transitive event pumps are not fully characterized. Victor explicitly declined further tests and will report problems himself.
  - [ ] Astra's scoped read-only review found no additional demonstrated ABI, stack, transfer or quiet-progress error. It did not establish every transitive serializer or foreign scalar context.
  - [ ] Monitor routing reaches original file, confirmation and options histories. The separate Carbon Preferences dialog now selectively consumes Cmd+S, suspends its AppKit modal session, calls the writer with the game TOC and restores the panel on normal return; the specialist reviewed this by reading only. A low-level alert can run during an in-progress mutation and suppress nested error alerts, so a shortcut received there can remain pending until the alert closes. Do not run the writer blindly inside that loop.
  - [ ] Read-only alert inventory: 6,508 direct sites in the export; ordinary Yes/No uses a different screen-manager history. The 6,475 sites with an immediately recognizable `r5=0` include 6,467 with a nearby formatter, and the eight other inspected sites report failures; the 33 recognizable `r5=1` sites have nearby file probes, with sampled cases waiting for the CD. This is syntactic triage, not exhaustive control-flow or indirect-call proof. No known stable-career confirmation was identified, and a handler origin alone does not prove a safe save state during these alerts.
  - [ ] Feedback distinguishes a request queued during a low-level alert: it uses the game TOC saved by the WaitNextEvent import glue and says that the save is queued until a safe screen. It does not run the writer in an unstable alert. The updated app was built and installed; no test was run.
  - [ ] To limit disk use, retain the latest successful quick-save backup in the current process and discard the previous managed backup only when another quick save targets the same promoted file and both saved file identities/versions still match; remove only a verified empty staging directory. If a user loads the retained backup, it is never discarded by this cleanup. Astra's read-only review found no other demonstrated deletion problem. Backups retained across restarts or after any cleanup uncertainty are not automatically removed. No cleanup was run.
  - [x] Review findings closed (2026-10-30). Checked on isolated copies with `tools/game_driver.py`: repeated Cmd-S, Options, Preferences (queued until the dialog closes), a provoked promotion failure and retry, and reloading a quick-saved file. Controlled in `cm-platform-checks`: each save condition, markers after failed promotion and rename, a save that cannot start, a failed load and staging cleanup.
    - Failed saves restore the writer's saved/dirty/date markers and, where no original dialog answers, show an alert. Disk flags are cleared as the dispatcher does.
    - Boundary saves apply the original dispatcher's conditions, read at the screen boundary because event waits leave the row at 16 (the writer depends on it, which is why it cannot run inside Preferences). `0x10744020` stays skipped: saving from sub-screens is the feature.
    - A live watched match counts as a match; `+0xec` is set and cleared around the monitor in `0x101cb9d0`, so no stale pointer was found. Not run with a real watched match.
    - Failed load disables Cmd-S until the next save or load. Reachability over an active career is still untraced; the guard is conservative.
    - Staging: failed output removed, a complete save whose promotion failed kept, an uncertain exchange marked `keep-for-recovery` (never removed automatically), the rest swept at the first load and each save, keeping the newest. In-game alert appearance was not looked at; the driver logs the alert instead.
  - [x] Built `cm-native-prototype` and installed the updated signed app on 2026-10-29 using the ordinary installer. No game, automated test or save/reload was run for this version, as requested by Victor; his earlier successful save/reload applies to the previous installed candidate only. The low-level-alert delay above means the full requested coverage is not yet established.

- [x] **TRANSFER_SCREENS.CPP complete C++23 reconstruction (2026-10-29):** all four completion dimensions closed: 75/75 audited entries, 25,003 indexed instructions, complete handwritten C++23, normal production routing and verified delivery. Private per-entry evidence: `.local/rewrites/transfer_screens/ledger.json`.
  - [x] Close boundaries with source/TOC/neighbors, direct calls, 51 callback vectors, alignment and reference digests. Ten structural audits and the full production-owner gate pass; zero DRAFT entries or owned generated fallbacks remain.
  - [x] Reconstruct offers, rejection/completion, status/listing, comparison/shortlist, transfer history, release/trial and loan screens/commands in reviewed functional blocks. The final six entries add 5,861 instructions; browser helper names now reflect the actual Transfers screen. Guest data, ABI, arithmetic, RNG order and external call ordering are preserved.
  - [x] All 33,406 final returned comparisons agree: 16,703 controlled and 16,703 observed production, across all 75 entries, with zero partials/internal faults. All 75 ownership controls and deliberate corruption controls pass. Valid final controlled coverage closes every reachable outcome; the final six bodies exercise 543/544 outcomes and all 1,183 lines, with one independently proved dominated outcome. Earlier block exclusions retain their specific nonreturning/unreachable proofs.
  - [x] Independent source/fixture/scoped-diff review, strict syntax and 4/4 normal focused CTests pass. Original/C++ swap-offer replays reach recorded states; combined checking compares 9,465 calls across four captured entries without differences. Other entries are fixture-verified; external models and noncanonical mutations are explicitly classified. The code-review skill was unavailable; explicit independent reviews were performed.
  - [x] Guarded normal ARM64 installation passes strict deep signature verification, matches build UUID 74337415-C43D-30BE-A120-7D62C1A14B4B, contains all 75 symbols and no LLVM coverage runtime. Existing progress spreadsheet updated and summary totals verified. Save/reload not retested; no serialization implementation changed. Performance not measured. Unrelated quicksave/MATCH_PL changes preserved and excluded from commits.

- [x] **DISPUTE.CPP complete C++23 reconstruction (2026-10-29):** all 13 audited entries implemented, active in normal production and installed; all four completion dimensions are closed. Private per-entry ledger `.local/rewrites/dispute/ledger.json`.
  - [x] Close inventory: 13 entries / 2,063 indexed instructions, 0x1070bd00–0x1070dd80; source/numeric pools and neighbors, all incoming/cross-entry calls, traceback false pointer, five unindexed words and original digests audited. Ten structural tests pass, including negative controls.
  - [x] Reconstruct storage/lifecycle, dispute queries/daily expiration, RNG/attribute/peer updates and news construction/rendering as handwritten C++23; 13/13 normal entry guards and direct owned calls, no owned builder/generated fallback. Initial generation changes 19 module/caller pages; the final watched-boundary refresh changes only page_10738.
  - [x] Complete 1,132 returned comparisons (566 controlled +566 observed normal-production) across all 13 entries, zero differences/partials/internal faults. Explicit result, flag, actual-sample cursor and reseeded-bias corruptions are detected. Two expected fatal dependency-boundary prefixes match separately; two matching null-list faults are diagnostic only, never counted as equivalence. Partial IO mutates only its transferred prefix; list models preserve actual linked-node layout and live count/cursor effects.
  - [x] Close behavioral coverage: 305/310 module-body/shared-helper outcomes exercised; five have specific dominated-read, null-address or nonzero-divisor proofs. Wide sampling unroll/recursion is excluded by exact original arithmetic. Independent source/oracle/coverage review and explicit owned-diff review pass; code-review skill unavailable.
  - [x] Final coverage-OFF ARM64 app/checker build, strict syntax and 4/4 selected CTests pass (module audit/equivalence, generated direct-owner calls and block accounting). Original/C++ native-save replay pair and combined checked replay reach recorded states; combined replay checks one reached save entry without differences.
  - [x] Native original save, normal quit/restart and default C++ reload of an isolated all-leagues career preserve all 101,016 flag bytes, empty record list and date exactly. Populated streams, legacy versions, allocation/IO errors and rare branches have controlled original/C++ evidence.
  - [x] Existing progress spreadsheet updated/read back and visually verified: 13/13 C++ routines, 100% production, status Concluído. Formulas and neighboring rows preserved; completed-module summary is 17 modules / 767 routines. Only the affected note row was enlarged to prevent clipping.
  - [x] Guarded installation completed after Victor closed the game. Installed ARM64 app passes strict deep signature verification; UUID 5B42C78D-C833-310A-B2F9-794C591544C5 matches the validated build, DISPUTE production adapter is present and LLVM coverage runtime is absent. Game data preserved. The earlier running-app guard was respected.
  - Limits: external boundary fixtures prove caller contracts, not service internals. Wide-bias and mapped malformed-index/payload cases are explicitly noncanonical characterization. Performance not measured. Gameplay QA belongs to Victor, outside this delivery's gates.

- [ ] **MATCH_PL.CPP complete C++23 reconstruction (2026-10-28):** private per-entry evidence and pending contracts in `.local/rewrites/match_pl/`; overall module remains incomplete.
  - [ ] Close the remaining focused behavior checks for the typed ball action (0x1023cd20, 8,142 indexed instructions). Ordinary and profile controls, 14 nonlocal transfers, three selected CTests and a captured 600-advance replay with 395 action calls per route pass. Twenty-two additional original/C++ cases exercise the stored-coordinate fallback, team role exemptions and restart/contact outcomes. Measured body and dispatch coverage reaches 841/948 outcomes.
  - [ ] Close the remaining branch and delivery checks for the final recursive shot/event routine (0x102576e0, 19,124 indexed instructions). Normal production routes 95/95 entries. Twenty complete routed activations, six shared debugger interventions, seven nonlocal comparisons, two isolated 600-advance shot replays and one combined MATCH_PL replay pass. Fifty additional goal reaction, keeper save and commentary cases match. Measured body and dispatch coverage reaches 1,918/2,230 outcomes. The 95-entry Release build passed the guarded installation for Victor's testing. Finish branch review, tracker and scoped delivery.
  - [x] Reconstruct, promote and install player movement (0x1022e7e0, 7,537 indexed instructions). Focused direct and production comparisons, original route controls, corruption detection and 14 nonlocal transfer cases pass. Typed phase coverage exercises 966 of 974 branch outcomes and documents the eight remaining original-code constraints. A 600-advance captured match reaches 10,586 movement activations per route with identical memory, ABI, RNG and clock consumption. The guarded ARM64 installation passed strict signature verification (AD31266F-9ABC-3126-BDFC-D51479DBD39C). Production reaches 93/95 entries and 78,384 indexed instructions.
  - [x] Reconstruct and promote the cell-occupant pressure verdict (0x10239f10, 2,948 indexed instructions): 644 focused original/C++ full returns agree. Exercise 308 of 310 branch outcomes and exclude the remaining two from the original restart and typed continuation invariants. Four budget-limited production cases pass, including two real ball acquisitions. A 600-advance captured replay reaches the actual MATCH_ENG occupant caller 1,249 times per route with equal memory, ABI, RNG and clock consumption. Production reaches 92/95 entries and 70,847 indexed instructions.
  - [x] Verify all 95 production routes. The sweep passes for 90 general fixtures, both goal-line entries and the pressure entry using their existing production fixtures, plus 51 legacy original and 13 budget controls. The ball-action and recursive shot roots use their dedicated captured production comparisons.
  - [x] Check the simulation-sensitive shot gaps selected for the installed test build. Eight focused original/C++ comparisons agree for the credited goal reset, match-state publication and action 0x3a saved-shot RNG gates. Both outcomes of the targeted branches are exercised. Reused the existing match snapshot and left the remaining commentary permutations outside this pass.
  - [x] Reconstruct and promote both goal-line actions (0x1026a1b0 and 0x1026d660, 6,231 indexed instructions): 880 focused full returns and 32 controlled exit boundaries match. Exercise 538 of 542 branch outcomes and account for the four unreachable event/null-keeper outcomes. Four budget-limited production comparisons and both deliberate publication corruption controls pass. A 600-advance original/C++ replay reaches each goal-line entry once per route and matches memory, ABI, RNG and clock consumption. Production reaches 91/95 entries and 67,899 indexed instructions.
  - [x] Reconstruct and promote the obstruction verdict (0x10272240, 1,995 indexed instructions): 776 focused returned comparisons match, with 234 of 236 instrumented outcomes exercised and the two remaining outcomes excluded by the original control flow and fixed shifts. Two budget-limited production cases pass, including the real ball-acquisition child. A changed publication is detected. A 600-advance original/C++ replay reaches the actual cell-obstruction caller 28 times per route and matches memory, ABI, RNG and clock consumption. The current build was reused and temporary coverage outputs cleaned. Production reaches 89/95 entries and 61,668 indexed instructions.
  - [x] Reconstruct and promote the player influence/response block (0x10227460 and 0x1022ba10, 7,120 indexed instructions): 1,820 returned comparisons pass, including targeted live-read and callback mutations, actual nested influence and refresh, ordered normalization-table reads, and deliberate corruption controls. Of 836 branch outcomes, 833 are exercised and three have original-code reachability proofs. Six additional budget-limited production comparisons pass. The original/C++ replay matches over 600 advances with 150 response/influence calls per route. The existing build was reused and temporary coverage outputs cleaned. Production reaches 88/95 entries and 59,673 indexed instructions.
  - [x] Reconstruct, promote and install parameterized construction (0x10223ac0, 2,712 original instructions): complete typed body and production route. All 6,970 constructor and 89,882 combined returned comparisons pass; 332/332 constructor branch outcomes exercised, including 22 exact-once RNG refill mutations. Existing capture passes parent construction plus 600 match advances (one constructor, 106 shots and 12,958 balance calls per route); 14 explicit legacy nonlocal cases preserve surviving/abandoned continuations. Normal coverage-OFF app built; all 86 production routes, 51 legacy-original controls, ten forced-original budget controls and eight selected engine/generator CTests pass. Reused valid semantic/replay evidence instead of repeating the full corpus or superseded prefix suites. Guarded installation and signature verification pass; 86/95 integrated, nine entries remain.
  - [ ] Resumed 2026-11-03: finish all remaining 14 entries before performance changes. Work through keeper/shot support, movement/contact dependencies, construction/effects and the recursive shot routine with typed host-resume phases. Reuse the current build; retain compact evidence and clean completed raw profiles. Current disk baseline: about 12 GiB available. Preserve concurrent BRA_REG_GAUCHO work. Re-profile only after the complete module is validated.
  - [x] Close inventory: 95 entries / 105,650 indexed instructions, 0x102238a0–0x1028ad60. Source/TOC neighbors, incoming/cross-entry flows, two TVs, 30 switch tables / 1,166 words, false pointers, padding and every original digest audited. All 14 structural tests pass; the older inferred inventory omitted the default constructor.
  - [x] Reconstruct and promote 81 entries (40,584 original indexed instructions): player state, spatial/role/strategy queries, geometry, RNG, transient attributes, condition/recovery, coordinates, heading, facing, marking, readiness, incidents, action bias, morale, contact failure, response acceptance, decision sampling, peer contacts, incident responses, event filtering, action dispatch, all three action selectors, pass completion/destination selection, direct contests and the common ball-action core. Calls between promoted entries use typed C++ directly; pending owned dependencies remain inventoried. Forty-nine old builder hooks across 16 families are superseded; direct legacy original/profile modes retain their original execution scope.
  - [x] All 81 bodies return 68,264/68,264 controlled and 68,264/68,264 normal-production comparisons, with zero differences/partials/internal faults. Wrong-result, wrong-memory, wrong-RNG and matching-nonreturn controls are detected. All 4,831 reachable instrumented body branch outcomes are exercised; 35 additional outcomes and diagnostic tails have independently reviewed reachability proofs. Fixtures include signed/FP extremes, exact shifts, RNG wraps, callback-mutated live state and coefficients, duplicate contacts, roster aliases, movement and recursion. Sixteen cases execute the actual candidate-population query and verify complete list cleanup. Eight expected fatal-boundary prefixes also match ABI/CR/FPSCR/memory at exact PC/SP/LR; these are separate from normal returns.
  - [x] Positive observer/budget controls prove 81 normal C++ routes; 49 direct legacy-original controls prove generated execution and global decline-scope restoration. Five additional original-budget exhaustion controls distinguish the action/pass/core bodies and their primary caller from generated execution. Independent source/oracle and scoped diff review, strict syntax, 14 structural tests and all 12 selected CTests pass. The pass-selection allowance includes its actual external abs/column queries and still rejects its original body. The normal ARM64 app is built with coverage OFF. The code-review skill is unavailable; explicit review was used.
  - [x] Close the coherent action/pass block: three complete bodies at 0x10245220, 0x10245870 and 0x10274170 (5,268 original instructions), sharing frame-free pass sampling. All 2,917 dedicated block comparisons return identically; 705 branch outcomes are exercised and five are proved unreachable. Parent comparisons execute the actual pass/core and receiver bodies; external services remain modeled at their real boundaries.
  - [x] The 81-entry build passes 600 actual-match advances on both original/rewrite routes, preserving memory, ABI, RNG and clock consumption. The earlier 76-entry checkpoint also passed five alternating timing pairs; no new timing or whole-game performance claim. Gameplay and full-season QA belong to Victor.
  - [x] Installed the validated 81-entry ARM64 build, UUID B6B00B55-9723-33AA-B999-F1E6C84B257A, with strict deep signature verification and preserved game data. Per Victor's 2026-10-29 guidance, develop larger coherent blocks and batch integrated verification and installation at block closure.
  - [ ] Reconstruct/integrate the remaining three entries after the cell-occupant pressure verdict: two have builder owners and one uses generated bodies (34,803 original instructions). Preserve the host-created interior phases of the large shot/event routine at 0x102576e0 through typed resumable phases, retaining the full live activation until liveness is proven. The progress spreadsheet is not marked complete.
  - [x] Reconstruct, promote and install periodic balance (0x10237b50, 1,563 instructions): 5,927 dedicated returned comparisons pass, including 768 seeded mutations, 11 exact-once refill mutations and 13 exact-once role/coefficient mutations. Result/memory/RNG/argument-trace corruptions are detected. 229/230 body outcomes are exercised; the remaining negative byte-derived bound and three original wide sampler arms have independently reviewed machine-width proofs. All 85 entries pass 82,912/82,912 direct and normal-production comparisons; all 16 selected CTests pass. The existing 600-advance match replay reaches balance 13,068 times on each route and preserves memory/ABI/RNG/clocks. All 85 observer/budget routes, 50 legacy-original routes and nine forced-original budget controls pass. Coverage-OFF ARM64 app installed and strictly signature-verified; source/checker/replay reviews and scoped diff review pass. Transient checker binaries and merged raw profiles cleaned; current build reused. No timing claim; whole module remains incomplete at 85/95 (49,841/105,650 indexed instructions).
  - [x] Characterize and integrate the full shared action core (0x10247030, 10,370 instructions), including four jump tables, actual disciplinary-list allocation/payloads, signed RNG paths, trajectory publication and terminal callbacks. All 13,778 dedicated core comparisons return identically; 1,174 body branch outcomes are exercised and eight have independently reviewed reachability proofs. Six expected fatal-boundary prefixes match separately; typed callers, RNG/result/memory corruption controls and normal production routing are verified.
  - [x] Close the keeper-response helper (0x10251270, 897 instructions): promoted with the action-rating block; 2,178/2,178 direct and normal-production comparisons pass, including 128 seeded mutations and 16 callback mutations. Fresh coverage reaches all 108 branch outcomes; return/memory/RNG/call-argument corruptions are detected. Observer/budget controls distinguish C++ from the forced original; audit, generated routing/accounting and the 600-advance original/C++ replay pass. All 82 current entries pass 70,442/70,442 direct and 70,442/70,442 normal-production comparisons, with eight expected fatal prefixes recorded separately. Six selected CTests pass. Independent source/oracle and scoped diff review found no blocker. Delivery is batched with the action-rating block below.

  - [ ] Before whole-module closure, reconcile per-entry checker routing and argument traces for typed same-owner calls, callbacks and host-created resumes; rerun the final combined verification and update/read back the existing progress spreadsheet.
  - [x] Reconstruct, promote and install shot selection (0x10252080, 5,528 instructions): all 4,908 dedicated comparisons return identically, including 512 seeded mutations, 64 power-service mutations and three tail refill mutations. 451/452 body outcomes are exercised; the remaining defensive table target is outside the original table's 14 unique destinations, independently proved. Five typed primary call sites and actual nested-shot fixtures pass 9,704 primary and 1,141 dispatch comparisons. All 84 entries pass 76,985/76,985 direct and normal-production comparisons, with nine expected fatal prefixes separate. All 15 selected module/generator/engine CTests pass; 84 observer/budget routes and eight forced-original controls pass. The 600-advance actual-match replay preserves memory/ABI/RNG/clocks and reaches shot selection 91 times on each route. Coverage-OFF ARM64 app installed and strictly signature-verified. Independent source/checker/integration review and scoped diff review pass (code-review skill unavailable). External fixture services remain modeled; no new timing claim. Whole module remains incomplete at84/95.
  - [x] Reconstruct and promote action rating (0x10270c70, 1,269 instructions): all 1,635 controlled cases pass, including 256 seeded mutations, two original tables, ordered output aliases, callback mutations, split condition reads and wide/zero-converted sampling. 209/210 body branch outcomes are exercised; one has an independently verified null-holder/non-null-actor proof. One expected fatal prefix and its corruption control are separate from returns. No original body or builder fallback remains for this entry.
  - [x] Verify and install the 83-entry keeper/action-rating block: 72,077/72,077 direct and normal-production comparisons pass; nine expected fatal prefixes match separately. All 12 selected module/generator/engine CTests pass. The normal coverage-OFF ARM64 app is built; the 600-advance original/C++ replay preserves memory, ABI, RNG and clocks, with 133 action-rating calls on each route. All 83 observer/budget routes and seven forced-original controls pass; action rating's 10-instruction allowance includes the actual two-instruction diagnostic leaf. Independent source/checker review and scoped diff review pass (code-review skill unavailable). Guarded installation succeeded and preserved existing game data. The complete module and its progress-sheet completion remain open.

- [x] **Retire the Inter-American Cup (2026-10-28, user-authorized gameplay change):** disable post-1998 editions in new and existing careers while retaining historical data and save compatibility; leave other competitions unchanged.
  - [x] Audit creation/load, daily/annual updates and FIX_MAN ownership. Astra resolved the persistence ambiguity: cup+8 owns statistics, while pending fixtures live in the separate year-based FIX_MAN; preserve the former and filter only validated pending rows in the latter.
  - [x] Implement the new-career scope and daily/annual guards separately from all six faithful C++23 entries. Native tests pass through generated new/load factories, preserve definition/registration/history and daily RNG, and compare retained FIX_MAN rows with the original reader. Real writer/reader checks preserve played results, another competition and 1998, filter pending 2001/2002 rows, and retain byte-identical repeated saves; lazy loading passes.
  - [x] Suppress independent future host announcements without dropping other competitions from mixed lists. The original real-news publication is a positive control; retired-only publication is absent, and the mixed list still publishes the other competition. Schedule history and RNG seed/pool/cursor remain intact.
  - [x] Independent source/diff review passes; code-review skill unavailable, explicit review used. Strict syntax, 12 original module audits, 5 retirement audits and all 6 focused CTests pass, including actual generated new-career/annual gates and native constructor services. Seven deliberate source fixups leave the six faithful C++23 entries intact. Normal ARM64 app built, installed and strictly signature-verified. Tracker M192 updated/read back/visually checked; formulas, adjacent rows and totals 15 modules/723 routines preserved. Scoped commit excludes concurrent EURO_CHAMP_QUAL, world-replay and pre-existing task changes.
  - Limits: calendar file persistence and native news publication were tested directly; full-career UI save/reload not retested, performance not measured. New careers intentionally change the RNG trajectory by omitting the retired competition. Gameplay QA belongs to Victor.

- [x] **EURO_CHAMP_QUAL.CPP complete C++23 reconstruction (2026-10-28):** all 31 audited entries implemented and active in normal production; private per-entry evidence in `.local/rewrites/euro_champ_qual/`.
  - [x] Close inventory: 31 entries / 8,590 instructions, 0x104f9fa0–0x105026c0; source/TOC neighbors, incoming/direct flows, 20 TVs, false data pointers, alignment and volatile dependencies audited. Per-entry contracts/path maps remain private.
  - [x] Implement and promote all 31 handwritten C++23 entries through normal production guards/direct calls; no owned builder/generated fallback. Named domain state separates ABI preservation from control flow. Eleven module-related generated pages changed.
  - [x] Complete 798 returned comparisons across all 31 entries with strict F1, zero differences/partials/internal faults; four wrong-result/RNG-cursor/RNG-seed/serialized-byte controls detected. Coverage closes 582/600 exercised domain outcomes plus 18 individually proved unreachable outcomes and 2/2 shared call boundaries.
  - [x] Original-native save capture accepts both original and C++ end states; combined all 31 configuration checks the reached save routine (one complete comparison, zero differences). Native original save, quit/restart and default C++ reload preserve module scalars/date and empty history. Populated/legacy streams and IO errors are covered by returned controlled cases.
  - [x] Independent source/oracle reviews and explicit owned-diff review pass; code-review skill unavailable. Final strict syntax passes. No bounded ambiguity required Astra. The old season-day capture fails even with this module forced original at PBWriteForkSync r29; it is retained privately and not counted as equivalence. The fresh original-native save capture supplies representative integration evidence.
  - [x] Final normal coverage-OFF build and 4/4 selected CTests pass (module equivalence/audit, generated direct-owner calls and block accounting). ARM64 app installed; strict deep signature passes and LLVM coverage runtime is absent.
  - [x] Existing spreadsheet updated to 31/31 complete and 100% production; formulas and adjacent rows preserved. Summary recalculates to 16 complete modules / 754 routines; exact readback and native Google Sheets visual checks pass. Scoped delivery is recorded in Git history.
  - Limits: boundary fixtures establish caller contracts, not external service internals. Native persistence checks an empty custom history; populated/legacy and short/error IO paths have controlled original/C++ evidence. Performance not measured. Gameplay QA belongs to Victor, outside delivery gates. Concurrent retirement/debugging changes and pre-existing TASKS content are preserved.

- [x] **INTER_AMER_CUP.CPP complete C++23 reconstruction (2026-10-28):** all six audited entries implemented and active in normal production; private per-entry ledger `.local/rewrites/inter_amer_cup/ledger.json`.
  - [x] Close inventory: six entries / 794 instructions, 0x106ebdd0–0x106eca50; source pools/neighbors, full incoming and cross-entry flows, four TVs/vtable, one skipped NOP and alignment audited. Twelve structural tests pass, including stale/duplicate/disabled/missing-owner controls.
  - [x] Implement lifecycle, one-round calendar and continental entrant selection as handwritten C++23; all 6/6 default entry guards and three direct-call hooks verified, no owned generated/builder fallback or observer gate. Exactly three generated pages changed.
  - [x] Complete 417 returned controlled comparisons across all six entries and five returned real-career-state comparisons (constructor/destructor/calendar/selection/configuration), zero differences or internal faults in the final cases. Wrong-result, RNG cursor/seed and entrant-pointer controls detected. All 98/98 instrumented domain branch outcomes and 2/2 shared call-boundary outcomes exercised.
  - [x] Independent source/oracle review and explicit final diff review pass; code-review skill unavailable. Preserve the original first-continent fallback writing slot two and the callers continuing on selector result zero. No correctness ambiguity or repeated divergence required Astra escalation.
  - [x] Original/C++ day replay pair and combined four-call real-state replay accept their recorded end states. The ordinary day reaches zero owned calls; per-entry coverage comes from the complete focused cases. The interrupted constructor experiment is superseded by a complete comparison using real NativePlatform services without a day transcript.
  - [x] Native constructor closure: original and default C++ hook return successfully with the captured 2001 definition, two entrants, one round and initialized fixture/calendar storage. All 22 actual imports across nine services match, including two HGetVol calls; observable memory/ABI, allocator, RNG and file effects match. The shared assertion flag starts with a fresh canary, and FSRefs are unified only after real native identity validation. Exact corrupted-r3 control is detected after complete returns; empty disk-baseline guard prevents cross-run contamination. Three focused CTests pass, including the registered native-constructor regression. Independent review passes. Tracker now records 422 complete comparisons (417 controlled + five real-state), with formulas, adjacent rows and totals 15/723 preserved and native visual readback checked.
  - [x] Final normal coverage-OFF build and 4/4 selected tests pass (module equivalence/audit and generated direct-call/block-accounting checks); strict syntax passes. ARM64 app installed and strict deep signature verified, without LLVM coverage runtime symbols. Existing spreadsheet reads 6/6 complete and 100% production, summary 15 modules/723 routines; formulas and neighboring rows preserved, native visual check passed.
  - Limits: boundary fixtures establish external call contracts, not service internals. No owned serialization changed; native save/reload not retested, performance not measured. Gameplay QA belongs to Victor and is outside delivery gates. Concurrent Best XI changes and pre-existing TASKS content are preserved and excluded from this module's scoped commit.

- [x] **Best XI v2 (2026-10-28):** compare available players' role-specific attributes, positional familiarity and condition against current tactical instructions; optimize the entire starting XI without duplicate players, then choose the fixture's bench from unused players.
  - [x] Original Mac profile getter decodes technical attributes and goalkeeper exceptions. Explicit role/instruction weights and deterministic global assignment replace the original positional selector; availability and squad publication still use original services.
  - [x] Focused `debugging_best_xi` passes: 960 enumerated alternatives, attribute/tactic-driven fullback changes in an original database world, versatile-player allocation, identity ties, condition, depleted/empty squads, bench limits, caller/formation/player preservation and unchanged RNG pool/seed/cursor; existing recovery and localization checks also pass. Scoped diff reviewed; code-review skill unavailable, explicit review used. ARM64 app built and installed with signature verification. Save/reload and performance not retested; weights are a selection heuristic, not measured match-outcome superiority.

- [ ] **Debug contract extension persistence:** save/reload of a career containing a cancelled accepted pre-contract was not retested; focused original-service checks cover its removal from the future-transfer queue and query.
  - Investigate conditional stale NEWS 4011 actions after deleting status 17/18 offers; the original action can dereference an empty slot, but no such news was established in the reported career. Check recipient and offer identity before any targeted cleanup.

- [x] **CLUB_RECORDS.CPP complete C++23 reconstruction (2026-10-28):** all 92 audited entries implemented and active in normal production; private per-entry ledger `.local/rewrites/club_records/ledger.json`. Unrelated debugging changes preserved.
  - [x] Close inventory: 15,473 indexed instructions, 0x1000e6b0–0x1001dae0; source pools/neighbors, direct/indirect entries, CFG closure, two transition vectors, six switch tables and digests audited. Ten structural tests pass, including stale/duplicate/disabled/missing-owner controls. The apparent extra code pointer is RNG sample data.
  - [x] Implement record layouts/date initialization, storage/lifecycle, transfers/totals, league/archive/player selection, notices/presentation and post-match records as handwritten C++23; 92/92 generated default hooks and direct-call ownership, no owned generated/builder fallback.
  - [x] Complete 6,388 returned original/C++ comparisons over all 92 entries, zero partial/import-stopped/fault/different comparisons; wrong-result/RNG-cursor/RNG-seed/serialized-byte controls detected. Malformed index -2 is an explicit returned error case, distinct from -1 creation and ordinary career data.
  - [x] Close behavioral coverage: 1,644/1,668 instrumented domain branch outcomes exercised; 24 have specific gate, immutable-table, dominated-test or host-selector proofs. Source/oracle reviews fixed observable ABI/FP leftovers, including the reputation arguments seen by RNG reseeding. Code-review skill unavailable; explicit diff and independent source/coverage reviews used.
  - [x] Final original/C++ day pair reaches recorded end state; all-module combined replay checks all 20,072 reached calls over eight entries, including 12 match updates, without differences. Original/C++ save pair and combined serialization comparison also pass.
  - [x] Private career save, normal quit/restart and reload preserve 947,580 modern-record bytes, 338,640 season-record bytes, 282,744 index bytes, scalar headers and date exactly. Pending queue was empty; populated serialization and IO failures are covered by focused fixtures.
  - [x] Normal coverage-OFF ARM64 app build, installation and strict signature verification pass; installed executable has no coverage runtime dependency. Four selected tests pass (module equivalence/audit, generated direct calls and block accounting), plus all 6,388 comparisons in the normal build; strict syntax passes. Existing progress spreadsheet reads 92/92 complete and 100% production, summary 14 modules/717 routines; formulas and neighboring rows are unchanged. Scoped delivery is recorded in Git history. Gameplay QA belongs to Victor.
  - Limits: external service fixtures establish caller boundaries and modeled effects, not those services' internals. Invalid/malformed-memory characterization is distinguished from ordinary career states; matching faults are not equivalence. Performance not measured. Victor will verify the spreadsheet visually; agent readback verifies exact cells, preserved formulas and summary totals.

- [x] **OCEANIA_NATIONS.CPP complete C++23 reconstruction (2026-10-28):** 15/15 handwritten entries active in production; private per-entry ledger `.local/rewrites/oceania_nations/ledger.json`.
  - [x] Close inventory: 15 entries / 2,315 instructions, 0x106e9940–0x106ebdd0; source/TOC neighbors, flows, 11 TVs and two unreachable NOPs audited. Eleven structural tests pass; four generated pages changed and all 15 production guards verified.
  - [x] Implement lifecycle/calendar, national selection/RNG, stages, events and record updates; no owned generated/builder fallback. Independent source/oracle reviews found two ABI defects, fixed before final comparisons. Code-review skill unavailable; explicit final diff review used.
  - [x] Complete 1,038 returned comparisons across all 15 entries, zero partial/fault/different comparisons; four wrong-result/RNG-cursor/RNG-seed/group-payload controls detected. All 304/304 instrumented domain branch outcomes exercised. Original duplicate formatter branch is proved unreachable; coverage evidence matches final sources/configuration.
  - [x] Original/C++ normal day replay pair reaches the recorded state; separate combined checked day returns four real update comparisons, zero differences. Final selected CTest run passes 4/4 (module equivalence/audit and generator direct-call/block-accounting checks). Normal ARM64 app build, installer and strict signature verification pass.
  - [x] Existing progress spreadsheet reads 15/15 complete, 100% production; formulas preserved, neighboring rows unchanged, summary 13 modules/625 routines verified by readback and native visual inspection. Scoped delivery is recorded in Git history.
  - Limits: scripted external services prove caller boundaries, not those services' internals; injected allocation/virtual failures are distinguished from ordinary play. Underfilled national pools characterize the original's untouched spare stack slots, not ordinary-career reachability. No owned serialization changed; live career persistence not retested. Performance not measured. Victor owns gameplay QA, outside delivery gates.

- [x] **NEWS.CPP complete C++23 reconstruction (2026-10-28):** all 33 inventoried entries implemented and active in production; private per-entry ledger `.local/rewrites/news/ledger.json`. Verification follows Victor's reduced scope of 2026-10-28; gameplay QA belongs to him.
  - [x] Close original inventory: 33 entries, 16,819 indexed instructions; source pools, neighbors, direct/indirect targets and alignment audited. Ten structural tests pass, including exact production closure.
  - [x] Implement and route all 33/33 entries as handwritten C++23; 144 external message delegates and 27 local type heads, direct owned calls, no owned builder/generated fallback. All 33 entry guards and 5,273 direct-call hooks verified.
  - [x] Final focused checks: 42,903 returned comparisons, zero partial/fault/different comparisons; 6,387 item/priority, 68 storage, 787 sampling, 475 queue/action integration, 9,488 actions and 25,698 messages. Wrong result/RNG/cursor controls are detected. Storage includes 45 explicitly injected fatal-return boundaries; mapped/noncanonical memory cases are distinguished from ordinary career states.
  - [x] Close behavioral coverage: 1,833/1,860 domain branch outcomes exercised; remaining 27 have inspected gate, immutable-table or stable-read proofs. INJURY has 82 valid table records (0..81); code82 is separately documented adjacent-memory characterization. Independent reviews found and fixed three observable call/return-state defects; explicit final diff review passed (code-review skill unavailable).
  - [x] Original/C++ day pair reaches the recorded end state. Combined sampled replay: 12 reached entries, 131,413 calls / 1,264 checked, zero differences. Real text capture: 646,924 calls / 1,513 checked over seven entries; native save capture: 2,512 calls / 224 checked over seven entries, including save_queue; both reach their recorded states.
  - [x] Normal ARM64 build and signed installation pass. Isolated all-leagues career save, quit/restart and reload preserve all 22,800 news-record bytes, 192 inbox bytes, scalar headers and date exactly; original Continue returns. Localized type13 calendar text and managed links were visually checked.
  - [x] Required focused verification passes, including NEWS audit and equivalence in the final suite run. Before Victor reduced the scope, 219/221 available tests passed with no failures; the two unrelated `shortlist_manager_contract_offer` / `shortlist_manager_swap_offer` replays were stopped at his request and are not claimed as passes. No full-suite completion is claimed or required. Existing progress spreadsheet reads 33/33 and 100% production, with preserved formulas and unchanged neighboring rows; summary 12 completed modules / 610 routines, verified by readback and native visual inspection. Scoped delivery is recorded in Git history.
  - Limits: external service internals are outside NEWS ownership; boundary fixtures do not prove those services. The separately invoked 4011 missing-offer diagnostic faults at0x34 in both implementations and is never counted as equivalence. Astra did not prove its external lifetime invariant; the original unconditional access remains unchanged. Performance not measured. Victor owns full-season gameplay QA, outside this delivery's gates.

- [x] **POL_CUP.CPP complete C++23 reconstruction (2026-10-27):** private per-entry evidence in `.local/rewrites/pol_cup/ledger.json`; pre-existing code changes preserved.
  - [x] Close original inventory: six entries, 0x106cd810–0x106ce820, 1,018 indexed instructions; neighboring pools, every direct/TV target and absence of interior resumes audited. Eight structural tests pass, including negative controls.
  - [x] Implement calendar, entrant selection and lifecycle as ordinary C++23; all 6/6 entries hook production, no owned generated/builder fallback. Generation changes exactly three pages.
  - [x] Complete 263 returned controlled fixtures plus six returned calls over registered real-career competition state, zero partial/fault/different comparisons; corrupted output detected. Native imports and private files match, including 708 history bytes written by reset.
  - [x] Close behavioral coverage: 125/126 instrumented branch outcomes exercised; the one missing constructor selection==0 outcome is impossible because the owned selector returns only 1/-1. Preserve that original branch. Injected virtual failures remain distinguished from ordinary concrete-vtable behavior.
  - [x] Review source and host-input oracle. Bounded Astra diagnosis proves native FSRef bytes contain the issuer PID; a preparatory child supplies common natively-equivalent references after per-run validation. No comparison bytes ignored and no production/runtime behavior changed. The unavailable code-review skill was replaced by explicit diff reviews.
  - [x] Original/C++ day replay pair and combined checked replay reach the recorded final state. The day reaches zero owned entries; it is integration evidence, not per-entry coverage or a performance claim.
  - [x] Normal ARM64 build and strict signed installation; 218/218 available full-suite tests (2352.03s), then 3/3 focused tests after final identifier/coverage-output refinements. Progress spreadsheet reads 6/6 complete and summary 11 modules/577 routines; native visual verification passed. Scoped commit/push evidence is repository history.
  - [x] Save, quit/restart and reload an isolated all-leagues career through original menus/document-open. Date, cup year, all 52 entrant IDs/classes, seven round headers and budget retained exactly; normal career commands return.
  - Verification scope: all six owned entries and reachable behaviors are exercised or specifically proved unreachable. Reset returns with matching native IO over real career state. Full-season gameplay QA belongs to Victor and is outside module-delivery acceptance; no annual campaign is required. Performance not measured.
  - Baseline artifact incident: the pre-existing root `default.profraw` was overwritten by this run's implicit LLVM profile output. Exact previous bytes were not recovered (no local snapshots); other `.local/` shortlist profiles remain intact. Do not treat the root profile as prior-run evidence. Coverage now instruments the checker only, with a private default output path; the no-environment-variable regression preserves the root profile.

- [x] **CONTRACT_MANAGER.CPP complete C++23 rewrite (goal set 2026-10-26):** preserve guest memory/stack/register effects, simulation, RNG ordering and file formats. Private evidence and per-entry limits: `.local/contract-manager/progress.json`.
  - [x] Audit exact module bounds and census: 95 entries, 0x10077ee0–0x10093a50, 28,209 indexed instructions; comparators, initializer and unindexed interior branch accounted for.
  - [x] Implement and enable all 95 complete semantic C++23 bodies; direct internal calls, zero drafts and no original-body fallback. Source census/digest/ownership audit passes.
  - [x] Generate production95 (exactly two final pages changed), build the ARM64 app and all 79 existing test executables.
  - [x] Complete focused equivalence/edge checks and whole-goal source/proof review. Final 20-news fixture: 38,718 comparisons, 28,954 returns (54 explicitly injected-bound cases), 9,734 dependency interruptions, nine separate FP guards, 21 negative controls and 767 continuations (three injected-only). Last renderer: 4,563 normal returns, 64 continuations, 128 returned real-callee cases, zero partial/differences; ordinary capture reaches zero calls, not coverage. Other per-entry evidence retains its own limits.
  - [x] Prove pending news cleanup effects: eight completed original/rewrite pairs with final queue count/payload postconditions; wrong-count and unmapped-memory negative controls rejected with exact diagnostics. Discarded stale-binary runs are excluded.
  - [x] Final full available suite: 212/212 tests passed (676.86s). Ownership-aware bootstrap and 135 legacy nonlocal initializer comparisons pass; instruction accounting remains diagnostic.
  - [x] Save and reload a copy of a career through the real app: original File menu save, process restart and document-open reload; 11 January 2002 retained, normal career commands available. Protected reference and installed runtime preserved.
  - [x] Five alternating timing pairs, 30 runs accepting the recorded end state: reference median 21.4348s, C++23 median 21.2528s, median paired wall reduction 0.80%, faster in 5/5 pairs. Scope: one captured day on this machine.
  - [x] Final source/proof reviews and scoped delivery; ARM64 app installed and strict signature verification passed. Commit/push evidence is the repository history. Unrelated dirty changes and private game-derived evidence preserved.

- [x] **Pending prior-work spreadsheet audit (2026-10-26):** checked all 21 flagged modules and reproduced all 84 historical/production percentage cells without differences. CASH's candidate count tightens from 11–12 to 12/12 with audited neighbours. Strict new-style review confirms three DATE entries; five more DATE candidates and one possible LANGLIB boundary entry remain unresolved. CONTRACT_MANAGER's two full direct fast paths still use register-array algorithm state and do not qualify as modern. Private evidence: `.local/module-audit-20261026/audit-summary.json`. Spreadsheet unchanged; module denominator envelopes remain heuristic, no exact modern percentage established, runtime equivalence/save-load/performance not retested.

- [x] **CLUB_HISTORY.CPP plain C++ rewrite (2026-10-26):** all 11 routines (1,702 indexed instructions, 0x1000cbc0-0x1000e6b0) implemented and hooked in production; audit checks pass. Existing game-load/game-save2/ps-newgame captures compare without differences; a deliberately corrupted save result is detected. 62 basic synthetic cases pass (56 returned, six stopped at an uncaptured import); populated competition archival cases are compared separately. The exploratory archival set included nine absent competition pointers: invalid setup writes at 0x44, excluded from the valid set, not counted as passes. Live career save/reload and performance are not retested; Victor will play-test.
- [x] CLUB_HISTORY delivery: the 25 valid archival/destruction cases pass (four returned, 21 matched at uncaptured imports); both synthetic parent replays reach their recorded end states. Final ARM64 app built and installed, signature verified; both CLUB_HISTORY and SHORTLIST_MANAGER hooks are present. Five focused CTest entries registered; no general suite, live career or performance run.

- [x] Debugging Best XI: select available starters for the current formation and reserves within the competition's bench limit. Localize Best XI, Add Goal, repeat-goal and Debugging On/Off controls in the 11 original languages. Actual-database checks cover gating, availability, formation changes, bench limits and depleted/empty squads; isolated Reading UI verified with Debugging off and in Portuguese/English. Career save/reload and performance not retested.

- [x] **Fused multiply-add (decided 2026-10-20).** One rounding at all 1,049 sites, in generated code and in the 41+ builder call sites of rewritten routines. Two 600-advance matches: state differs transiently after 4 and 1 advances, final state identical.
- [x] Track 1, first measurements (2026-10-20, 600-advance pairs): big-endian accessors as one load/store + byte swap: **5.3% / 8.3% faster** (Arsenal / Cruzeiro), identical final state; kept. Partial-page bounds entries for globals: 1.6% / 0.3% *slower* in match play; reverted.
- [x] Plumbing (2026-10-21): scope chains per State (3.6%), inline PC-profile flag (1.5%). With byte-swap: **13.9% / 13.5% faster** match intervals than before today's speed work.
- [ ] Next plumbing: per-call diagnostics accessors (`spatial_role_diagnostics` ~2%), what dominates `spatial_role::invoke` (~12%), owner→generated calls re-entering `run_until` (track 2 removes these).
- [x] World replays work again (2026-10-21): `cm-world-replay` runs pure imports (pow, BlockMoveData, NewPtr…) live and replays OS imports from the transcript; the import check compares only registers the import reads or its caller keeps. Interest pass ×4, daily transition, attribute world, database and daily sort reach their recorded end states and are ctest checks (`world_replay_*`). `background-fixture` is invalid since single rounding: its match now calls an OS import the capture never recorded (match play is covered by the 677/2262 intervals).
- [x] Profiled world processing (guest profiler, 2026-10-21); see Profile notes. The time is spread thin and dominated by mechanism: per-instruction accounting, dispatcher round trips, builder methods, slow global bounds checks.
- [x] Add-link keeps its link indexes sorted by insertion instead of append + full heapsort, when that provably equals the sort (see commit).
- [x] **Block accounting** in generated pages, fused sort and lowered leaves: one step per straight-line run. Measured: attribute world 28.9% faster, interest passes 7.6–9.5%, daily transition 8.4%, match intervals 4.5%/2.9%.
- [ ] Builder-based owners still step every instruction (`SemanticGuestCall::step`); they dominate the interest pass, where removing all accounting was worth 16–27%. Cheaper builder steps, or real C++ rewrites of the hot owners.
- [x] ~~Bridge the loader padding in the fast bounds table~~ — rejected 2026-10-21. It does remove the slow path for the whole TOC page (interest pass 1: 3.65M slow checks → 5.5k), but paired timing showed no gain (world −2.2…+2.9%, match +1.2%/+0.3%, mixed pairs): a slow check costs about a nanosecond, and the host profile overstated it.
- [x] ~~Force-inline `Memory::write`/`check_scalar` in generated pages~~ — rejected 2026-10-21: binary +16%, world ±1% (attribute +3.4%), match 1.7%/2.4% slower.
- [x] Inline leaf routines at their call sites in generated code (197 leaves): attribute world 12.1% faster, match 2.2%/3.9%, recruitment flat.
- [x] Owner→leaf calls run directly in `run_until` (`run_leaf`): match 5.4%/5.1% faster, world neutral.
- [ ] Production/transfer checks of other owner families with leaf entries (marking_pressure, actor_order, contract_terms/review, stdlib_core, utility_object, actor_effects, …; not built here) expect their hook to run when `run_until` enters a leaf, like the spatial-role checks did; use `is_leaf_entry` as those were updated.
- [x] Production pages call C++ owners in place (693 owners, ~37,000 call sites): `bl X` runs the owner's hook and continues at the return address unless the innermost dispatcher stops there. Day replay 23.43 -> 22.81 s (-2.6%, 5/5 pairs). Owners whose hook counts before declining (string_core, file_path, ...) keep the dispatcher.
- [x] Builder routines count instructions in batches when nothing watches them (f493033): day replay -2.1%. Routines with a host-watched PC keep stepping.
- [x] Player contract lookups in plain C++ (438e283): 17.0M first-contract, 4.6M club and 1.3M second-contract lookups per game day; -0.3..-1.2%. The club lookup declines to the builder when it needs the club resolver (1.0M/day).
- [x] ~~Force-inline the builder's instruction methods~~ — rejected 2026-10-22: day replay 1.6% slower (5/5 pairs), binary +8 MB.
- [ ] FP status bookkeeping: 210M updates per game day in generated pages (~25 byte operations each). Dropping it is not an option: the flags reach setjmp's jmp_buf (the only `mffs`, 0x10773ecc) and from there game memory and FP registers, and the replay diverged. An exact cheaper helper might save ~2-3%.
- [x] Registration shortcut: inactive recruitment entries return at once, writing the original's stack image (2.8%); rejected shortlist rows skipped natively (0.6%). Club control `0x1014c2e0` in C++ (`native/club_control.cpp`), checked against the original for every club.
- [x] Globals and TOC on the fast bounds path: a block where a mapping starts part-way has a second entry (the data segment starts in the block where the code ends). Day replay -1.4% (6/6). The 2026-10-21 attempts (bridging the gap, a begin offset) had measured nothing.
- [x] Builder transcriptions are slower than the generated code they replace: with production hooks off for actor_attributes, contract_terms, shortlist_assessment, shortlist_policy and transfer_offer (`GENERATED_FASTER_FAMILIES`), day replay 21.56 -> 20.19 s (-6.4%, 6/6). Owners stay, with their checks, as specifications. Screening the other families in original mode on the day was confounded by machine drift; on the week, original mode took the actor families 255 -> 247 s and 15 other match families 255 -> 238 s; all 23 now run generated code too (day 20.34 -> 19.16 s). A word-level FPSCR summary helper measured 2% slower than the generated byte chain and was dropped. `player_decision` in original mode diverges at an import (r19), so its owner and original differ somewhere: investigate.
- [ ] **The original reads uninitialised stack** (136 sites/day, `cm-world-replay --stack-audit`; see docs/aot-port.md). Under the per-reader contract (2026-11-06) a rewrite reproduces only what audited readers read; `--stack-audit-all` lists every site, offset and writer.
  - The contract table exists (2026-11-09): `tools/stack_contract.py build` audits every capture and `module X.CPP` prints a module's readers and the routines that leave their bytes (184 reader sites from the 20 captures that replay).
  - [ ] Add the stack audit to the match replays (`.local/benchmarks/match`); until then MATCH_ENG/MATCH_PL rewrites keep the full stack image.
  - [ ] A definedness tracker (which bytes of game memory come from leftovers) would separate readers that only copy padding from those that change results, and shrink the contract further. First data, 2026-11-09 (`.local/stack-contract/effects.json`): one reader at a time reading zero, 23 of about 150 change the day or week end state; with noise on all the others, 100-200 live bytes still differ.
- [ ] Recruitment is ~53% of the 26-country day (guest profile): daily interest registration `0x10079050` -> `0x10363ca0` -> `0x10363f60` 24%, candidate scans `0x1035e9f0` from shortlist links 17% and `0x10359020` 9%, plus 4% from `0x1011c330`. Registration runs per (distributed player x club in order): per day 261 players x ~6,700 clubs = 1.76M `register_club_interest` calls, 76% stop at the club's inactive recruitment entry, 16.9M shortlist rows scanned, 477K rows available, 326K evaluated (two assessments each), 255 registrations.
- [ ] Recruitment speed (after SHORTLIST_MANAGER.CPP in C++): the module's own time is small; its share of a day is in the routines it calls (contract and club lookups, generated callees).
- [ ] Direct cross-page calls between generated routines (skip two dispatcher round trips per call); page frames are 48–96 bytes, so nesting is cheap.
- [ ] FPSCR: the only reader is `setjmp` (0x10773ecc), which stores it into the jmp_buf; status bits are never used for a decision. Find a way to stop computing them that keeps jmp_buf memory identical.
- [x] **All-leagues benchmarks (2026-10-22).** Captures of the 26-country career in format 2: the 21->28 Dec week in `.local/performance/week-capture/SeasonFixture` (937 MB, ~300 s per replay) and 21->22 Dec in `.local/performance/day-capture/SeasonFixture` (91 MB, ~23 s). `cm-world-replay <capture> 1 --timing` replays to the recorded end state; use the day for quick pairs and the week for headline numbers. Real-game Continue times vary run to run (the game's results differ), so time with replays and find costs with `profile start/stop` through the driver.
- [x] Host overhead while the game works (732b5c0): cached snapshot env check (was 29% of samples), event polls (~20% -> 0.2%), import names as views.
- [x] List search `0x101b1620` in C++ (bc4abba): week replay -9.9% / -9.4%.
- [x] Fast paths ran only in benchmarks: the app's drawing observer made them step aside (b6c121e). Real-game week now ~290 s (two runs), against 350-372 s for the previous build's recent runs; not a paired measurement.
- [ ] Real-game profile now (current build, 2026-10-22): match simulation 32% inclusive; candidate scan `0x1035e9f0` 30% inclusive / 6.3% self; system calls 11%, of which file-system path work ~7.4% (`FSMakeFSSpec` 2.2%, `FSGetCatalogInfo` 1.4%, `FSOpenFork` 1.2%, `ResolveAliasFile` 1.1%); actor role wrapper `0x10289560` 4.5% self; list search 3.8% self (linear scans).
- [x] File opens during processing: `0x10308350` -> `0x10748ce0` -> `0x10739de0` -> stdio open (`0x107768f0`/`0x10776940`/`0x10776da0`) resolves the same host path again on each open. Cache path resolution in the bridge (`allowed()` canonicalizes per component; `directory_id()` stats every known directory), invalidated on create/delete/rename/copy-on-write. Needs a save and reload on a career copy.
  - Done 2026-12-06: `directory_id()` answers and canonical paths are remembered in the bridge, forgotten on every bridge delete/rename and host-side removal (career members, quick save transaction). Multi-league holiday days 236-244, 8 pairs with Victor's game open: median 33.5 -> 32.9 s (-1.8%, 8/8). Fixed-clock scan/match logs identical (3,253 / 752); fixed-clock saves differ from the old build only in words that differ between two old-build runs too; the save reloads and continues.
  - Left: per open, `FSOpenFork`'s own open (~1/7), `FSPathMakeRef` (~1/8; an FSRef names the file object, so a cache would need inode checks), the directory catalog's two stamp stats per lookup and its rescans after real writes, `FSGetCatalogInfo`.
- [x] The dispatcher asks import_name only for PCs inside the import stubs (generated bounds): day replay -2.4% (5/5).
- [ ] Import dispatch: resolve each import stub to a handler once and switch on it (names are views now).
- [x] Capture format 2 (6458137): week 34 GB -> 937 MB, replay 563 s -> ~300 s.
- [x] Idle screens no longer spin a core (d4b29a1): start screen 99% -> ~5% CPU.
- [ ] Real-game runs differ (the game seeds randomness from the clock at startup). A fixed-clock validation mode would make real-game timing and save comparisons deterministic.

## Done: SHORTLIST_MANAGER.CPP in C++23 (goal set 2026-10-25)

Finish line: every routine of the original's `SHORTLIST_MANAGER.CPP`
(0x10356410-0x1036ff60, 57 routines, 26,197 instructions;
`tools/shortlist_manager_audit.py`) runs as hand-written C++ in production,
checked against the generated reference (synthetic calls where no capture
reaches), replays at their end states, suite passing, reviewed commit, one
save/reload on a career copy, paired timing on the 26-country day.

- [x] Bounds (pool slot -0x4dd8; SETUP.CPP before, SIMULATED_STATS.CPP from
      0x1036ff60), audit tool, adapter, generator hook on every entry, the
      shortlist builder families out of production.
- [x] 11 groups (compare, storage, links, policy, recruitment, assessment,
      interest, context, candidates, squads, daily), all 57 ROUTINE; calls
      inside the module run the callee's C++ in place.
- [x] Final checks, all families together: season-day, launch-restart,
      game-load, game-save, game-save2, launch-sav, daily-transition,
      tactics-continue, ps-newgame: 0 differ, end states reached; also with
      --compare-f1 (every routine leaves f1 as the original). Synthetic sets
      per group pass.
- [x] Review (high): legacy-save copy fixed (+0, not +2); divisions follow the
      reference (divide/modulo with the divw site); one random draw, shared
      record views and sign helpers.
- [x] A shortlist_links builder owner differed from the reference (heap byte);
      tactics-continue and ps-newgame expected states rewritten from the
      generated reference (old ones kept as expected.snapshot.builder-owners).
- [x] Real game: All-Leagues copy, Continue 21->24 Dec, saved over it, quit,
      relaunched, loaded (24 Dec). Save size matches the generated code's.
- [x] Timing, season day, 6 alternating pairs on the final build: generated
      19.52 s vs C++ 18.95 s mean (-2.9%, 6/6).
- [x] Captured calls for the screen paths (2026-10-26): ui/contract-offer (a
      new contract and transfer status for a Cruzeiro player:
      0x1036f670/0x1036f7e0/0x1036f920) and ui/swap-offer (a bid with a part
      exchange: 0x10364d00, 34 calls), every call checked, f1 too. A week of
      the 26-country career (its expected state rewritten from the reference
      as above): 645M calls, 69,939 checked, 0 differ.
- [x] 0x1036ec30 (a club's shortlist rebuilt for a human manager: the router
      0x102a54b0 when he accepts a job, 0x1019dd00 when a board appoints a
      human, i.e. one of the last 16 persons): ui/take-control (Options >
      add a manager mid-game, choose KAA Gent, take control), its one call
      checked, 0 differ; plus 639 synthetic calls.
- [x] Error and legacy paths: the eight builder families' fixture programs
      now also run the SHORTLIST_MANAGER C++ on every case (~32,000: legacy
      save versions 0x3e015/0x3e016, short and partial IO, allocation
      failures, fatal exits, assertion reports), 0 differ; they found 11
      bugs (nine wrong return addresses, the rand order at a table wrap in
      mark_primary_contract, f1 across a call in registration), fixed.
- [x] Builder families: kept as specifications (as the GENERATED_FASTER
      families); out of production, their fixtures now check the C++.
- [ ] Branch coverage (2026-10-26, in progress): clang coverage of the C++
      (CMake CM_SHORTLIST_COVERAGE) over every capture, fixture case and
      synthetic call; each region no check reaches gets a checked synthetic
      call (memory writes for the state it needs) or a proof from the listing
      that the original cannot reach it.
- [x] Resume after Claude's limit (2026-10-26): all 57 production routines
      were already converted at cc91da2. Recovered the unfinished groups'
      individual successful comparisons into `.local/shortlist/recovery/`
      with log provenance; these are historical results, not new test runs.
      There are 4,110 unique returned calls across seven capture-specific
      sets. Stopped calls and failures remain separate in `recovery.json`;
      the context probes deliberately stopped their parent replays early.
      No combined coverage percentage is claimed from these mixed profiles.
- [x] Review of the pending checker change: matching internal faults must
      fail the equivalence check instead of returning success without
      comparing memory or imports. Matching import stops still compare
      state. The interest probe's 0x4 vs 0x50 fault was caused by its own
      diagnostic dereference, absent from production; no gameplay change
      was justified by that probe. Corrected assessment proof addresses.
- [x] Lightweight verification of this resumption: four
      `test_shortlist_manager_audit.py` checks passed, changed C++ translation
      units passed Clang's syntax-only check, and all recovered call lines
      matched the copied source logs. The changed fault-handling behavior
      has not been executed in a rebuilt checker; no new runtime-equivalence
      claim is made.
- [ ] Remaining verification: complete branch coverage for links, daily,
      squads, candidates, interest and context is not established. Review
      the recovered cases before any future coverage merge; internal faults
      previously reported as `ok (both stopped)` are not equivalence passes.
      Per Victor's current scope, stay in SHORTLIST_MANAGER and leave game
      testing to him; no app build, installation, career replay, save/reload
      or performance run in the initial recovery (not retested).
- [x] Authorized build/install follow-up (2026-10-26): built the Release
      app with CM_SHORTLIST_COVERAGE=OFF and installed it through
      `tools/dev.sh install`. The first link exposed the pending weak LLVM
      profile symbol in normal builds; compile the child profile flush only
      when coverage is enabled. Normal build/link passed; coverage-enabled
      checker syntax passed. Installed ARM64 architecture, strict code
      signature and the modern shortlist adapter symbol verified. All 57
      C++ routines remain production hooks. Career save/reload, gameplay
      and performance not retested; Victor will test in the game.

## Done: PLAYER_STATS.CPP in C++23 (goal set 2026-10-25)

Finish line: every routine of the original's `PLAYER_STATS.CPP` (0x10301540-
0x10309ee0, 36 routines, 8,759 instructions; `tools/player_stats_audit.py`)
runs as hand-written C++ in production, each checked against the generated
reference on captured calls (synthetic calls where no capture reaches),
replays reaching their end states, suite passing, reviewed commit, and one
save/reload on a career copy.

- [x] All 36 hooked (PLAYER_STATS_ROUTINE), six groups (relations, queries,
      text, records, daily, files); cross-group calls are direct C++.
- [x] Checks, all 36 together on 12 captures (season-day, daily-transition,
      ps-profile, ps-profile2, ps-newgame, drag-pitch, tactics-views,
      tactics-continue, game-load, game-save2, launch-sav, launch-restart):
      0 differ; corrupted runs caught. ps-newgame: the constructor's whole
      new-game import matches.
- [x] Captures ps-profile, ps-profile2, ps-newgame (.local/benchmarks/ui);
      ctests player_stats_*, ui_replay_ps_*.
- [ ] Only synthetic calls reach 0x103058f0 and 0x10305ae0 (match-actor
      construction's "ordinary eligibility" branch: a real Cruzeiro match
      start ran 0x10223ac0 1,440 times, never that branch) and 0x10309cc0
      (transfer-rule predicates 0x106ff490/0x106ff4f0; neither a new game nor
      a week reaches them). Error paths (assertion alerts, allocation
      failures, old-save conversion in load_stats) are compared only up to
      the alert, or not at all.
- [x] Volatile audit (ctest player_stats_volatile_audit): no reads of r0,
      r11, r12, CTR, the carry, f0, f2-f13, or r3 after the NONE/F1
      routines, around the module or after the comparators' callbacks.
- [x] CR at calls: only the exception throw's context save reads it.
- [x] Timing, neutral (the module is <1% of a day): season day 5 pairs,
      original 18.998 s mean vs C++ 19.140 s (2/5 faster); new game 3 pairs,
      54.4 vs 53.5 s (mixed).
- [x] Save/reload: Reading career copy, Continue 3 days, save over it,
      quit, relaunch, load: 25 Aug 2001 intact.
- [ ] Speed lead: the comparator runs 26M times a day (906M in a new game)
      through bsearch/qsort's pointer glue and the dispatcher; a C++ bsearch
      calling it directly is the next step if the module ever shows in a
      profile. The adapter's per-call table lookup was not measured apart.
- [ ] Unconfirmed names (marked in the code): Person::joined, adaptability,
      CareerRow status/other_club, Match::rated, the history import flags.

## Done: MAIN.CPP in C++23 (goal set 2026-10-24, accepted by Victor 2026-10-25)

Finish line: every routine of the original's `MAIN.CPP` (0x1076f2b0-0x10771110,
44 routines, 1,869 instructions; `tools/main_program_audit.py`) runs as
hand-written C++ in production, each checked against the generated reference
on captured calls (fixtures where no capture can reach), replays reaching their
end states, suite passing, reviewed commit.

- [x] Module bounds: main() (called by the runtime start) to the runtime's byte
      copy; MAIN's TOC pool and globals; the MoreFiles helpers before main()
      are a separate unit.
- [x] Launch captures (`CM_AOT_LAUNCH_CAPTURE`, `game_driver.py launch
      --capture-launch`): from the first instruction to ExitToShell, so main()
      and run() are checked whole.
- [x] C++ for all 44 (`native/main_program_*.cpp`), hooked; native_service's
      0x10770a80 taken over. The quit runs fatal_exit -> longjmp into run(),
      which the C++ catches (traced once).
- [x] Checker: a call the session capture ends inside compares at the end of
      the transcript (both runs stop at the same import).
- [x] Per-routine checks (--only each, every call up to 2000 then 1 in 100)
      on 2 launch captures and the 13 UI sessions: 0 differ. Launch captures
      in .local/benchmarks/ui: launch-quit (start screen quit) and
      launch-menus (keys, command-S, wheel, Apple menu, File > Save dialog,
      AppKit quit).
- [x] Automation verbs `menu M I`, `wheel N`, `quit`.
- [x] Fixture checks (`cm-main-program-checks`, 608 cases + a spoiled one):
      every routine, the paths the port never reaches included (open
      documents, its callbacks, the script, speech, the Preferences dialog,
      the exit path); each Toolbox call's arguments and r13-r31 compared.
- [x] Static audit (`main_program_audit.py --volatiles`, ctest
      main_program_volatile_audit): no code around MAIN.CPP reads r0, r11,
      r12, CTR, the carry, or r3 after a routine that returns nothing,
      before writing it.
- [x] Plain C++ (2026-10-25): typed views (Field, EventRecord, FSSpec,
      Globals, Shared) and one Toolbox call per Carbon routine; jump tables as
      switches; registers mirrored only where the game or the replay contract
      observes them (r13-r31 at calls, results, r4-r10 at returns, cr0).
      Import contract: the arity of 26 more Toolbox calls. Fixtures: 608
      cases, digest of each Toolbox call's arguments and r13-r31; 23 planted
      faults all caught. Captures: 675 runs (each routine alone and all
      together on 15 captures), 0 differ.
- [x] DLOG 128 is the Preferences dialog (sound, speech), not an About box:
      routine renamed preferences_dialog; the original reads none of its
      controls.
- [x] Host Dialog Manager (2026-10-25): GetNewDialog/ModalDialog/DisposeDialog
      over DLOG/DITL as an AppKit panel; automation `dialog N`. Capture
      launch-dialog (Edit > Preferences twice, OK and Cancel).
- [x] Finder document opens (2026-10-25): one 'odoc' event with a real AE list
      of FSSpecs (AEGetParamDesc, AECountItems, AEGetNthDesc, AECoerceDesc,
      AEGetDescData), no 'oapp' after a launch with documents; EqualString
      bridged. `game_driver.py launch --open DOC`. Captures launch-sav (loads
      the save at start), launch-cfg (quick start, then exits), launch-rgn
      (setup script, then exits). Host checks in cm-platform-checks.
- [x] Calls into the rest of the program typed too (`Program`: the game, its
      settings, the C library); no raw guest calls left in the routines.
- [x] Automation drags arrive as clicks do (the window's Carbon click handler,
      then the event queue); capture launch-click reaches click_event.
- [x] Checks on the final code: 900 capture runs (each routine alone and all
      together on 20 captures), 0 differ, 40 of 44 routines reached;
      fixtures 609/609; suite: known match_debugger_actual_lineup only (114; fixed since).
- [x] Live tactics drag: skipped (Victor, 2026-10-25); drags take the real
      click path, and the start-screen drag is verified.
- [x] Readable register state (2026-10-25): `Kept<R>` locals, `keep()`,
      `enter()`, `leave()` name what the original keeps in r13-r31 and leaves
      in r3-r10; the raw writes left are the original's own loads and stores.
- [x] Automation `activate` and `print PATH` (as AppKit queues them); 'pdoc'
      delivered with its document list. Capture launch-events reaches
      activate_event and print_documents.
- [x] Speech, opt-in (CM_AOT_SPEECH=on|silent; off by default, so play is
      unchanged): the Speech Manager bridged; capture launch-speech speaks
      news headlines and disposes the channel at quit.
- [x] Speech stays off for players (Victor, 2026-10-25); CM_AOT_SPEECH=on
      or silent for those who want it.
- [x] Stack rule kept for MAIN.CPP (Victor left it to whichever is better,
      faster and more robust, 2026-10-25): its own code is ~0.3% of a
      season day (pump_events 0.2%, track_mouse 0.1% self), so giving up
      exact stack images would buy nothing measurable.
- [ ] Speed lead: 10.9% of a season day is under pump_events, almost all of
      it in the host's WaitNextEvent/GetMouse bridges during Continue
      (track_mouse alone 3.0% inclusive). Measure the host side first.
- [x] nothing() is the Restart hook (not error returns, as noted before):
      capture launch-restart (Game Options > Restart, Yes; the game goes on)
      checks it. Automation `popup N` chooses a closed pop-up's item.
- [x] debug_menu unreachable, now a ctest (main_program_volatile_audit): one
      GetNewMBar(1) and one SetMenuBar in the program, no menu added, MBAR 1
      = menus 1-3 in the installed original.
- [x] Fixture-only, accepted: fatal_exit's exit() for a fatal error before
      the game started (an empty eng.lng in a copy's overlay did not reach it;
      the language file is read after start).
- [x] Automation `control N` refuses an item of a closed pop-up (kind 0x10,
      no rectangle): activating one directly crashed the game once (null
      read at PC 0x100d4ea0); a user reaches those only through the open
      pop-up. Live: two such items refused; a tab, a list row and Continue
      still work.
- [x] Real game: load a copy of the reference career, Continue (a week),
      save over it, quit through the game, relaunch, load: day 17 of 2002.
- [x] Suite: known match_debugger_actual_lineup only (106 tests).
      main_program_detect_difference needed a checker fix (the spoil wrote a
      partly mapped page).
- [x] Review: native_service keeps 0x10770a80 in SEMANTIC_REPLACEMENTS (the
      audits pin that list) and MAIN.CPP takes it over in OWNER_REPLACEMENTS,
      as tactics did; native_service's runtime tests skip it on the paths that
      now reach MAIN.CPP's hook; its event checks were removed (that facade is
      checked by main_program_*).
- [ ] native_service_component_equivalence and modern_native_service_production
      fail before any MAIN.CPP change (the NewPtr entry, which nothing here
      touched, fails the same "ordered effects/PC/register prefixes" check):
      the old instruction-exact rule. Binary removed again; rework with the
      reference test set below.

## Now: optimal tactics (goal set 2026-10-24)

Finish line: two .tct tactics, (1) an exploit that uses what only a
hand-edited file or an engine flaw allows, (2) an honest one (every value
settable in the tactics screens), each the best found by measured search,
validated on held-out matchups against the best community tactics.

- [x] `cm-tactic-lab`: full detailed matches between two original clubs with a
      .tct injected into one side's AI team setup (after the formation choice
      and the manager's adjustments), in-match AI tactic changes undone; ~0.45 s
      per match. Factory split into prepare_match/start_match for it.
- [x] Engine reading of tactics (static, two agents): spots -> 9x12 zone grid ->
      targets; positional penalty from position codes; which option/instruction
      bits the engine reads (see docs once written).
- [x] Baselines: AI choice 1.09 ppg on the panel; top community tactics
      1.6-2.0 (community benchmark: 3,526 tactics, .local/community-tactics-full).
      Hand-placed spots are worth ~0.4 ppg (respot drops 1.80 -> 1.36).
- [x] Measured exploit probes (all <= base): code 0 (no positional penalty;
      ~500 assertion dialogs per match in the real game), Att+Def mentality,
      multi-bit fields, free-role bit, roles; spots y >= 36 crash the engine.
      Promising: decoupled central codes for wide midfielders (+0.16 +- 0.12).
- [x] Race of the 150 best community tactics plus the best probe on 16
      matchups (successive halving, 2,016 matches each at the end): the top
      five are within 0.06 ppg (4132 Marc 2.085, scemoka 2.089, ...).
- [x] Honest search: coordinate rounds from 4132 Marc over every team option
      (11), instruction (230) and spot shift (240), each screened on 128
      matches and the best six confirmed on 1,024 paired matches; no single
      change beat 2 SE (local-optimality certificate). The three best
      near-misses combined (+0.04 +- 0.04 on train and on holdout) give the
      honest candidate.
- [x] Exploit search: coordinate rounds over codes (251), instructions and
      team options from the honest candidate with central codes for the wide
      midfielders; accepted both strikers coded F-RC (+0.114 +- 0.039), then
      a full cycle with nothing better.
- [x] Validation on 8 unseen matchups, 2,048 matches each, paired with Marc:
      exploit +0.167 +- 0.035 ppg, honest +0.077 +- 0.035. Files in
      .local/tactics-optimal (Lab Exploit.tct, Lab Honest.tct).
- [x] Certificates on fresh seeds for the final files: the honest file over
      team, instructions and spots (nothing passed); the exploit's spots
      accepted the left back's column 1 three rows up (+0.112 +- 0.039), then
      spots, codes, instructions and team passed nothing. Validation again:
      exploit +0.219 +- 0.035, honest +0.052 +- 0.035 vs Marc.
- [x] The game's own loader (`load:FILE`): the exploit raises 10 assertion
      reports and keeps its codes; same matches as the lab build.
- [x] In the app (isolated validation copy `tactics-exploit`, driven through
      its automation channel): Tácticas -> Carregar -> Lab Exploit -> Ok shows
      "Error v3.9.62 FORMATION..CPP 712" ten times; after the tenth the
      screen's record and, after Ok, the club's record hold the file's codes
      (M-C, DM-C, M-C, F-RC, F-RC, M-C), instructions, team options and all
      528 spots (read from guest memory). Saving the career and loading it
      again in a fresh launch: no dialogs, the club's record still identical.
- [x] Multi-start: the honest search from 4-1-2-1-2 scemoka and 262 MMJ
      accepted nothing in a full cycle (both are single-change optima of their
      own). Validation, third seed set, paired with Lab Honest: scemoka
      -0.046 +- 0.035, Marc -0.057, MMJ -0.112, exploit +0.152. Both final
      files stand. How to run another loop: docs/tactic-lab.md, "Running
      another search".
- [x] Commit the lab (review pass done earlier), tools/tactic_lab.py, a short doc.

## Done: the tactics system in C++23 (goal set 2026-10-23, all 234 hooked)

Finish line: every routine of the original's `FORMATION.CPP`, `TACTICS.CPP` and
`TACTICS_SCREENS.CPP` (234 routines, 43,152 instructions; `tools/tactics_audit.py`)
runs as hand-written C++ in production, each checked against the generated
reference on captured calls and by end-to-end replays, suite passing, one
reviewed commit per block. Method: docs/cpp-rewrites.md.

- `FORMATION.CPP` 0x10110c80-0x10118ec0 (47): formation record (0x18e0 bytes),
  positions, zones, shape code, staff slots, instruction bits (+0x1888), `.tct`
  files. Called by the match engine, recruitment (0x10117490, 29 callers), screens.
- `TACTICS.CPP` 0x103acf80-0x103b3830 (30): CTACTICS, per-team records (0x94
  bytes at +0x5c4), set pieces, captain, presets, `tactics.dat`, AI choices.
- `TACTICS_SCREENS.CPP` 0x103b3830-0x103cf5f0 (157): the tactics, team
  instructions and penalty-taker screens.
- The 26-country day reaches 33 routines (`.local/tactics/census-day.txt`); the
  rest need session captures of the screens and file dialogs.

- [x] Inventory and pins: `tools/tactics_audit.py`, `native/tactics_routines*.inc`
      (TACTICS_ROUTINE hooked, TACTICS_DRAFT check tools only).
- [x] Guest ABI layer (`native/guest_abi.hpp`), `tools/call_registers.py`.
- [x] Fork-based routine checker (`cm-world-replay --check-routines`, `--only`,
      `--census`, `--strict-volatile`, `--synthetic`), with a negative control test.
      Exit rule: r4-r10 and every CR field as the original (they leak through
      later varargs spills and `mfcr`).
- [x] Session captures (automation `capture start/stop`, `drag FROM TO`): 13 UI
      sessions in `.local/benchmarks/ui` (game-save2 reaches the career save's
      tactics write; game-save stops before it), all replaying to their end state.
- [x] All 234 routines hooked (TACTICS_ROUTINE), every captured call equal to
      the original on 14 captures plus 845 synthetic calls; reviewed per group.
      The tactics hook replaces the builder hooks at 0x10113e10, 0x10117360,
      0x10117490. Save and reload on a career copy with the C++ save: OK.
- [ ] Not replayed (reviewed against the listings only): assertion paths (the
      error dialog's imports aren't in transcripts), national-team paths, the
      handler branches listed in 2a9e3a7, construct's AI-club path, old-save
      conversion, the preset dialog callback 0x10118210 (only with the presets
      flag at TOC -0x6330 set; same code as 0x10118180 apart from r6).
- [ ] Cleanups: one shared tactics helper header (fail/in_range/compare and the
      FPSCR model repeated in 4-5 files); direct C++ calls between the rewritten
      routines instead of `c.call` through the dispatcher (the performance step).

## Next: native lowering (decided 2026-10-22)

Victor's target: identical in-game results (same RNG seeds and draws) and the highest speed possible, well beyond 10x; the code may differ completely. The generated pages emulate the PowerPC: registers live in `State::registers`, a byte array the compiler must reload after every guest-memory store (both are `uint8_t`, so they may alias); every access is bounds-checked; every run is counted; every call goes through `run_until`/`dispatch_page`. Lowering each routine to a C++ function removes that:

- [x] ~~Registers as C++ locals inside a routine~~ — tried 2026-10-22 and not kept. 51 of the 60 hottest generated routines (34% of the week's self time) lowered to functions with registers in locals, rewritten from their page code: identical end states and instruction counts on every capture, but only ~1% faster (day capture, 5/5 pairs: 23.33 -> 23.08 s). Generated code already runs ~750M guest instructions/s (~1.3 ns each); register traffic is not the cost. Review also found that `run_until(s, return)` stops on a PC match alone, so a recursive re-entry that falls back to page mode can return to the outer lowered frame early; a lowering needs a frame check and should render from the IR, not reparse page C++. Sources kept outside the repo.
- [ ] **Where the time is (day capture, native sample):** the game's own work (billions of guest instructions per game day), builder-based owners stepping per instruction (`SemanticGuestCall::load/store/multiple`, ~10%), dispatcher round trips (`run_until`/`dispatch_page`/`run_leaf`, ~8%). The 10x path is algorithmic: rewrite hot subsystems so they execute fewer instructions for the same reads, writes and RNG draws (the list search did this: -10% of the week), starting with the recruitment candidate scan (30% of the week: own loop 6.3%, list search 3.8%, assessment 3.5%, `0x101ad080` 2.8%, contract terms 2.2%, transfer offer 2.2%).
- [ ] Condition and XER/FPSCR bits computed only where something reads them (liveness in the generator).
- [ ] Direct C++ calls between lowered routines (no dispatcher); indirect calls through one table.
- [ ] No instruction accounting in production builds (counts are diagnostics); keep it for checks.
- [ ] Guest memory: hardware guard pages instead of software bounds checks where a fault is a bug anyway.
- [ ] Then the hand-written C++ subsystems call each other directly (named types), replacing lowered routines by measured cost.

## Next: rewrite track

The end goal is every routine in C++ (see CLAUDE.md). Start where speed and rewriting overlap.

- [ ] Recruitment distribution and staff-link callees behind the 8-minute Continue: rewrite the hot generated callees (`0x1035e9f0` candidate scan, `0x101b1620` list search, `0x1014c2e0`) as real C++ called directly from their rewritten parents.
- [x] Sorted insertion in production Shortlist add-link for strictly ordered, unique nonnegative pairs. Preserve the final qsort register and frame bytes using the two smallest pairs. Seven alternating Release pairs give 10.57% and 46.74% median wall reductions on the two interest captures and 14.04% on the daily transition. Full-Continue savings remain unmeasured.
- [ ] Rebuild a runnable reference test set: only 63 of 298 tests run here. The old component tests (e.g. `shortlist_links_component_equivalence`, not built here) require identical dependency calls, instruction counts and budget cuts — the rule replaced on 2026-10-20 — so they fail on add-link's skipped sort and will fail on block accounting. Rework them to compare what the game observes (as `cm-world-replay` and `cm-shortlist-links-insert-checks` do).

## Next: speed

From the 2026-10-20 review. Estimates are unmeasured.

- [ ] Global-variable (TOC) reads miss the inline bounds check (`native/aot_runtime.cpp:54-63`). A begin-offset entry was slower in match play (extra compare on every access); re-test on world processing, where generated code dominates.
- [x] Native sort accepts the relation comparator `0x10309a00`. Seven pairs per real-table input reduce wall time 50.09–50.76%, preserving tie order and full final state. The existing staff-club sort control costs about 0.02 ms more. The old weekly estimate remains unmeasured.
- [ ] FPSCR bookkeeping is about half the statements on FP-heavy pages; emit one helper, or compute it lazily for its three readers.
- [ ] Fuse the candidate-scan helpers (`0x101b1620` + iterator `0x10738e00`, `0x1036f590` at `0x1035f734`, `0x10362d70`), est. 8–15 s.
- [ ] Generator: per-block instruction accounting; switch cases only at entry points; direct calls to known cross-page targets.
- [ ] Re-profile the weekly Continue with a cheaper counter: the current probe inflates per-entry seconds and ~160 s is unattributed.

## Later: fixes from the review

- [ ] `divw` INT_MIN / -1 guard never fires (returns `0x80000000`). Divide by zero now continues at the 1,385 quotient-free sites; the other 446 still stop (what the hardware returns there is undecided).
- [ ] `lfs` quietens signalling NaNs.
- [ ] Unknown intrinsics compile and throw at runtime; fail generation instead.
- [ ] `native_record_fields` promotion accepts calls that read `State` (latent).
- [ ] Copy-on-write of an original data file isn't atomic (`native/platform.cpp`, `writable_file`).
- [ ] The installer writes the Game manifest after moving Game into place.
- [ ] Run logs accumulate in `Runtime/Runs`; input tracing is on by default.
- [ ] Mouse-moved events pile up while the game is busy; every small `CopyBits` redraws a full frame.
- [ ] Three jump tables don't match `check_jump_tables.py`'s pattern; inspect them by hand.
- [ ] Single-precision multiply-add with non-single operands rounds to double, then single (`native/fused_multiply_add.hpp`); exact would need round-to-odd. Rare.
- [ ] Builder multiply-adds look up their kind per call (binary search over 1,049 sites); resolve per call site if it ever shows in a profile.
- [ ] 250 of 288 tests can't run here: their binaries aren't built or their inputs were deleted by earlier cleanups. Restore the ones that matter.

## Later: DB_FILES.CPP quirks (found 2026-10-30, to discuss with Victor)

All kept as the original has them; recommendation so far is to change none. Read from the installed `index.dam` and table files; effects not measured. Contract in `docs/cpp-rewrites.md`.

- [ ] **Club reputation 0 becomes 1 on every current-version load** (`native/db_files.cpp`, `+0x1ec`). The only one reaching the game: 2,501 of 10,593 clubs in `clubs club.dam`. Changing it alters simulation and possibly RNG order, so it is a gameplay decision for Victor. Not checked: the effect of 0 versus 1, and whether anything divides by this field.
- [ ] **Version 1 readers leak** an open `.dam` or the conversion buffer until the game closes (about 6 MB for clubs). A real bug, but it needs a version 1 table file without the end marker; the four tables with such a reader ship as version 2 with the marker. A fix changes the guest heap on that path and needs a checker exception.
- [ ] **Version 1 reputation times 500** (`native/db_files_legacy.cpp`) looks like a scale conversion, but a byte above 65 overflows the 16-bit field and turns negative. Same reachability as above; only worth limiting if the game should accept old databases.
- [ ] **`convert_staff` clears `+0x6d`** after copying it; contract code reads that byte as a status, so this looks intentional. Only Windows files reach it, and `staff.dat` is listed with 0 records and doesn't exist.
- [ ] **`clubs nat_club.dam` has odd values at `+0x1ec`** (-32,630 to 31,076, 100 zeros in 426 records). Not established whether the field is reputation there or whether this file goes through the same repair.

## Profile notes

- Match play (600 advances, Arsenal, 2026-10-20): ~12% generated pages; ~28% routine-to-routine plumbing (`run_until`, `dispatch_page`, dispatch/native scopes, thread-local lookups, hook entry, diagnostics checks); ~15% `SemanticGuestCall` instruction methods; `spatial_role::invoke` 12.6%; rewritten bodies ~11%; guest memory ~8%.
- World processing, interest pass (`cm-world-replay --profile`, 9,208 guest samples over the four captures, 2026-10-21): register club interest `0x10363f60` (builder-based owner) 91.5% inclusive / 39.1% self; generated callees `0x1014c2e0` 10.8%, `0x100f5770` 10.7%, `0x100c7d00` 8.4%, `0x100d9580` 4.4%; contract query `0x10082f90` 6.4%; assessment `0x10361490` 21.3% inclusive.

## Known test state

- `tools/dev.sh test`: 94/95 runnable tests pass (2026-10-23, Best XI/localization build); `debugging_best_xi`, actual goals and injury shortcuts pass. `match_debugger_actual_lineup` failed from ed7749e to 2026-10-25: it required the `match_actor` owner's call count, and production pages run that family's generated code. It now requires each lineup edit's effects to be non-empty and equal to the original setter's on the control, whichever implementation runs. `match_engine_live_equivalence` and most others lack a built binary or inputs.
- Stale UI captures (2026-11-12): 56 tests that replay `ui/` and tactics captures fail with the same replay divergence whether the sort runs as C++ or with `CM_QSORT4X_ORIGINAL=1` (`SetRect` r20, `HGetVol` r23): every `contract_manager_*` synthetic, capture and real-callee test listed by `ctest -R contract_manager_` except the component and equivalence ones, `player_stats_ps_profile`, `_ps_profile2`, `_ps_newgame`, `_detect_difference`, the `shortlist_manager_*` capture tests and `ui_replay_contract_offer`. Re-recording those captures is Victor's.
- Python audits: every `tools/test_*.py` passes against `.local/current/export`; `test_generated_temporaries.py` (needs a build dir) not run.

## Euro symbol (2026-10-23)

- [x] Locate the original E currency prefix and both native font paths.
- [x] Render the euro prefix as € with unchanged guest text and layout; both font paths, other currencies and 1x/2x/4x raster checks pass. Built and installed.
