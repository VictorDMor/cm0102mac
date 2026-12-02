# The original's logic quirks: a catalogue (2026-12-02)

Behaviour of CM 01/02 that looks like a bug in the game's own terms, not the port's. The port reproduces all of it,
because the original order must stay identical (CLAUDE.md). This list is for choosing which quirks, if any, a later
option could correct, as "Regras realistas" does for competition rules. The original order stays the reference
for every check. Nothing here is changed yet, and every fix is Victor's call.

Two sources:

- **A. Reads of memory the game never wrote** (stale stack): `cm-world-replay --stack-audit-all` on the reference
  week, then one run per reader with its bytes replaced, first by noise and then by zero (`--scramble-stack 7`,
  `CM_STACK_SCRAMBLE_PCS`, `CM_STACK_SCRAMBLE_ZERO`). A reader matters when the end state (digest outside the
  stacks) changes.
- **B. Logic quirks the rewrites kept on purpose**, from `docs/cpp-rewrites.md`; only those that can reach
  simulation, money, contracts or what the player knows.

The effect of a B quirk is not measured yet: that needs a fix variant of each, run against the original over the
same captures.

## A. Decisions on stale stack

There are 125 reader sites in the reference week. Noise on a single site changes the end state for 28 of them,
and the RNG stream for 4 of those. The other 97 read leftovers that nothing downstream uses. "Values" is the
number of distinct leftovers the site saw (12 means at least 12). The reader's PC is the last guest call before
the read, because native owners leave the PC there.

| Reader | Module, routine | Values | Noise | Zero | What it is (as far as read) |
| --- | --- | --- | --- | --- | --- |
| 0x101de39c, 0x101debac, 0x101dee8c | MATCH_ENG 0x101de340/0x101deb50/0x101dee30: the simulated events' per-player match-rating adjusters | 1 (0x1097) | RNG | RNG | Always the same leftover, from the word sort 0x107684c0. Deterministic in practice; a fix would change every simulated match from that point on. |
| 0x1011cdfc | GAME 0x1011c330 (daily pass over people, s2) | 1 (0) | RNG | same | Always 0 in practice. Inert. |
| 0x1029fa38 | MATCH_STATS 0x1029f920 | 2 (0x10be, 0x8288) | state | state | Sort leftovers. |
| 0x1043355c | WEATHER 0x10433410 (called by the match set-up) | 1 (0x8288) | state | state | Sort leftover. |
| 0x1007f448 | CONTRACT_MANAGER 0x1007f200 | 12 | state | state | The terms struct a caller passes is copied whole into a heap offer record; one word still holds a register that `register_club_interest`'s prologue saved there. Garbage stored in contract offers. |
| 0x1008198c | CONTRACT_MANAGER 0x10080d30 (proposal copy) | 12 | state | state | A proposal copied into a record together with bytes its builder never wrote. |
| 0x103750e4, 0x103751f0 | STAFF_CONTRACTS 0x10374f50 (proposal) | 8, 12 | state | state | Read-modify-writes a bitfield byte of an uninitialised local struct, keeping the garbage bits, and copies it into heap records (seen 8 vs 10). Contract flags carry noise. |
| 0x10372454 | STAFF_CONTRACTS 0x103723b0 (prepare) | 2 | state | state | Not read yet. |
| 0x1035f5d0 | SHORTLIST_MANAGER scan 0x1035e9f0: "is the candidate under contract to us" | 12 | state | state | The contract lookup (0x10082f20) reads a leftover; 178,504 reads a week. Can change which candidates a club considers. |
| 0x1035eabc | Same scan: the transfer-window test | 12 | state | state | The window's start date comes back through a struct with unwritten bytes. |
| 0x1035eb34 | Same scan, the window's end | 12 | state | same | Zero is harmless here. |
| 0x10369e54 | SHORTLIST_MANAGER 0x10369080 (interest score) | 12 | state | state | Date-struct padding copied into records. |
| 0x103e286c | TRANSFER_MANAGER 0x103e25d0 (a manager's approaches) | 12 | state | state | Inside a new offer's construction. Not read yet. |
| 0x10412954 | TRANSFER_OFFER 0x104126d0 (building an offer row) | 4 | state | state | The row's last byte (sp+0x53) is never written; the copy keeps what was there. |
| 0x104163d0, 0x1037f0e8, 0x104a0248, 0x1047ef50 | TRANSFER_OFFER, STAFF_CONTRACTS, LEAGUE season setup, CUP | 1-2 | state | same | Harmless when zeroed. LEAGUE: a fixture record's column 0 is never written. |
| 0x1048d000 | FIX_MAN 0x1048ce90 | 1 | state | state | Constant leftover. |
| 0x107769a4, 0x10776a40, 0x1074acd4, 0x1076b748, 0x105c5134, 0x10bf7bbc | MAIN file controller, GUI_UTILS, graph drawing, import glue | 12 | state | state | Screens and files, not the simulation. |

In practice, the readers whose leftover varies feed **contract offers, staff contract flags, the shortlist scan
and transfer offers**. Those are the decisions that today depend on what ran before them, not on football. In the
reference week none of them changed a draw: the effect stays in records and may grow over a season.

## B. Logic quirks the rewrites kept

| # | Where | Quirk | Likely intent | Reach |
| --- | --- | --- | --- | --- |
| 1 | MATCH_MAN 0x10210c50, computer lineups (`PlaceSelection::fill_by_rating`) | The best score is not reset for each person. **No effect** (checked 2026-12-02): it is only consulted once the person has a place (`r26 != -1`), and then it is the person's own; the same holds per place in `assign_best_per_place`. | - | None. |
| 2 | Same routine | The occupant of a place is rated with the candidate's side record (match condition, minutes, match rating). **No effect in practice** (measured 2026-12-02 with a count variant): the comparison ran 256-511 times in the reference week and 2,048-4,095 times in the driven multi-league holiday to day 250, never with two different records: this phase runs without a side (pre-match), where both are 0. | Rate each player with his own record. | None seen. |
| 3 | MATCH_MAN 0x102102d0 (`best_person`) | Uses the staff pointer itself as a number. | Not clear; read the listing. | Lineup choice. |
| 4 | GAME 0x10131e10, daily development of a person | Age is the signed low byte of +0x5c (128+ reads as negative and ends a pass). In the 33-34 band the 0x3d test loses a point on a sample that is *not* a multiple of three, unlike the other bands. Else-if chains and independent ifs differ per rating (0x36 above 15 and above 5 both applied; 0x1b exclusive in the 35-37 band). 0x100c2800 reads r9/r10 that no instruction of the last pass writes. | Consistent bands, so veterans decline evenly. | Every person, every day. |
| 5 | GAME 0x1013d7a0, squad dislikes | The first pass leaves r22 at 10, and the third uses it as a squad slot: the dislike is checked for squad slot 10, not the person. | The person's own slot. | Daily. |
| 6 | GAME 0x1013b040, competition money chain | The block that spreads a row's money exists twice and the copies differ: one multiplies by the competition factor, the other does not. Then the club's floor wins over its ceiling. | One rule for both. | No capture reaches it (end-of-season money). |
| 7 | SHORTLIST_MANAGER 0x10361490 (`assess_candidate_contribution`) | Takes the running best of the scan as its budget argument, so a candidate's value depends on the candidates listed before him (database order). | Value each candidate on his own. | Every shortlist scan. |
| 8 | fog_of_war 0x106fe820, the daily floor of what a human manager knows | A manager with no club knows everyone without a contract fully, because club 0 equals club 0. | Unemployed managers know nothing special. | Human managers between jobs. |
| 9 | DATABASE 0x1009fd98, virtual staff | The "clamp" sets the count to count + 0x52d + kept instead of clamping. Two resolve clears hit the neighbouring field. | A clamp. | Generated staff. |
| 10 | PLAYER_REGEN | The appender of list C tests list D's count. List A's removal leaves byte +0x19 of the vacated entry. Registration accepts an id equal to the people count. | Bounds and clean removals. | Retirements and newgens. |
| 11 | MANAGER_MANAGER 0x101af7cc | One conversion is `fsubs`, so that rule rounds the score to single precision first. A path with a null person+0xc reads the caller's r26. | Double precision; a guard. | Manager ratings. |
| 12 | media (the press) | Two history searches have no loop increment and look only at row 0. The managers-list loop compares a rating with itself plus 750 and never passes. 0x10698f50 keeps the previous row's manager for a person with no club. | Search all rows; a working comparison. | News stories (text, not simulation). |
| 13 | AWOL | `training_event` reads the staff id again after its calls. `fitness_event` retries forever when no reporter exists. | Read once; give up. | Staff absences. |

Left out as not affecting play: file, path and save-dialog quirks (UTILS, FILE_SCREENS), the French "d'" rule
(NEWS_SCREENS), copies that skip padding (CLUB_HISTORY, MATCH_MAN 0x1020d7d0), and unreachable code (MATCH_MAN
0x10209d10, EUROPEAN_CUP's first draw, DISPUTE's wide-range sampler).

## Next, if a quirk is chosen

1. Build its fix as a variant that the original order never takes.
2. Run both over the same captures: the reference week, the multi-week capture and the driven holiday with a
   fixed clock.
3. Compare what the player would see: lineups (players in their best positions), ratings and ages over a season,
   contract terms, and shortlist picks.
4. Only then put it behind a setting.

Ranked by how visible each one should be in play: B4 (player development by age), B7 with A's shortlist readers
(transfer targets), A's contract readers with B9 (contract and staff terms). B1 and B2, first on the list, turned
out inert.
