# New Screens framework

Status: **step 1 delivered, 2026-11-30** (uncommitted when written). Victor accepted section 6's recommendations the same day:
one 35-high footer button of 150-190 (equal in a row), buttons never reordered with utility ones in a leading cluster,
centered capped panels on wide canvases, classic 800x600 untouched for original builders, the spacing tokens, declines logged
only, no review for geometry and `low` for binding/commit. What exists now:

- `native/ui_kit.{hpp,cpp}` (in `cm_form_layout`): tokens, a pooled Yoga solver (`form_tracks` now uses it), `buttons()` and
  `dialog()` with their `problem()` validators. `native/ui_kit_screen.{hpp,cpp}` (in `cm_aot`): `bind_grids`,
  `bind_standalone`, `Decline` with `note_decline` (stderr with `CM_UI_DECLINES=1`, last one kept for the checker), the
  `Commit` object (the only writer, so nothing is written before it) and `Stopwatch`.
- `layout_holiday` and the calendar state are rebuilt on them (`holiday_layout.{hpp,cpp}`); God Mode's and the club picker's
  footers use `ui::buttons`, so every footer is 35 high with 150-190 wide cells (the picker's shrink on a narrow panel).
- `native/ui_kit_checks.cpp` (`cm-ui-kit-checks`, ctest `ui_kit_geometry`): pure sweep of 134 canvases (widths 800-2000 step 40
  at heights 600/770/1035/1500 plus real displays), geometry mutants, a differential test of the pooled solver against a fresh
  one (it caught a stale cross-axis minimum, and fails when that is reintroduced), geometry time and allocations.
- `native/adaptive_screen_audit.hpp` (included by `adaptive_gui_checks.cpp`): `ScreenAuditSpec`, `screen_audit` (coverage, inside,
  overlaps, button rows with text bounds inside their cells, primary present, ran-or-declined), `audit_refresh_stable`,
  `audit_canvases`, `audit_mutants` (button moved/narrowed/overlapped/past the canvas/hidden/swapped, text bounds at classic,
  panel at classic, an undeclared control hidden) and `audit_layout_time`. Holiday uses all of it.
- `native/adaptive_text_fit.hpp`: invariant 5, in every check. A checker-only hook (`layout_observer`, null in the game)
  runs after each pass of `layout_built_screen`, the classic canvas included. It publishes every grid as the draw does (at
  800x600 the cells have no rectangles until then), reads each drawn label, and puts the display table back. A control's
  label goes through the text box 0x1076e160 into the control's own rectangle, and the text box does not wrap: the first
  character that makes a line wider than `right - left + 1` cuts it and the rest of that line is lost. The reference is
  the cell, not the text (taller canvases show other rows; table rows are 20 px under font 3's 21 px lines): a label that
  would fit its cell's smallest 800x600 box must fit its box after the layout, in width, and in height with the 2 px of
  overhang the original's tables have. The cell is keyed by builder, grid count (one builder makes the club screen's five
  sections), grid, the grid's column count, whether it scrolls (AutoGrid's 22 px gutter) and column; a label whose cell was never shown at 800x600 is counted, not
  judged. Width is the game's 0x1076d1e0, height 0x1076d470. Publishing leaks a few guest blocks per pass in the checker
  (the game's object storage sub-allocates, so the heap's books cannot be rolled back with the table). Known findings (two,
  both the original's own link widths) are listed in the header and reported on every run; `adaptive_gui_text_fit_mutant` narrows every cell to a third and must
  be refused.
- Not done from section 2: a binding/decline pass for the remaining recipe screens (transfers, calendar, search) (`table`, `form`, `split` and `grid` came in steps 3-4, `tabs` and `details` in step 5); a text-measured
  button width (`ButtonSpec::text_px` exists, callers pass 0, so every footer is 150 today); the leading cluster is implemented
  in `buttons()` but unused, because the holiday footer is one AutoGrid grid whose equal cells cannot be split.
- Measured: the kit's own part (binding, geometry, validation) is 9-10 us per holiday build; `dialog()` is 1 us; a solve still
  allocates twice (Yoga's flex-line vectors), not zero. The postpass as a whole is 12 ms at 801x601, 25 ms at 2000x1500 and
  38 ms at 3200x1800, against the proposal's 1 ms: almost all of it is AutoGrid's own measure and publish, three grids per
  build, which grows with the canvas (the original routines, unchanged by the kit).

## 1. What exists

**Mechanism.** `screen_manager_monitor.cpp` rebuilds a screen and then calls `layout_built_screen` (`screen_layout.cpp`).
That function dispatches on `screen_template(builder)`, which maps 108 builders to 53 templates. The pass runs only on a
canvas that isn't the classic 800x600 and only when `adaptive_screen_available` allows it (New Screens On, plus the
screen's own gate). The pass is a postpass: it moves the controls the original builder emitted. It changes the grid's
rectangle (`+0x0`), equal-width flags (`+0xbb2`), row counts and visibility, and each control's hit rectangle (`+0x10`)
and text bounds (`+0x28/+0x2c`, `+0x30/+0x34`). It then calls AutoGrid's own `measure` (0x10714630) and `publish`
(0x10714110), all inside `GuiGuestScope`, which restores registers and 32 KB of stack. Three helpers are shared:
`ScreenLayout` (classic anchors), `paged_screen::` (ColumnMap, footer, chrome, `layout_table_screen`) and `form_tracks`
(Yoga 3.2.2, private to `form_layout.cpp`).

There are two other routes. Rewritten C++ builders (`transfer_screens_browser.cpp`, `news_screens_draw.cpp`) call
`form_tracks` while they build. Host-only screens (God Mode, club picker) compute pure geometry and emit real game
controls through the original control routines (`match_debugging.cpp`: grid 0x107198c0, cell button 0x107444e0, label
0x107445a0, text 0x10744390). God Mode's pages (the switches, history mode 4; Forced Results, mode 5; the club picker,
mode 6) are built by the preferences builder 0x1033d030, so that builder maps to `god_mode_page`: available only for
those modes (`debugging_page_adaptive`), with no layout pass, because the pages draw from `gui_canvas` themselves.
Without it the canvas dropped to 800x600 and the pages were scaled up. The switches look modal but are a page of the
screen's own group (0x1073e4b0's flag only marks the node single-instance); the screen behind them is the old image
under their dimming grid. Game Settings' modes keep the classic canvas, as before. Forced Results (`forced_results_layout`) keeps every classic rectangle at 800x600 and, on a larger canvas,
centres a panel of up to 1000x900 whose extra height becomes rows (24 px each, at most 30); the page size follows the canvas.

**Inventory.** There are 44 screen layout files; `form_layout`, `screen_layout` and `shortlist_manager_squads_layout`
(game data, not a screen) are excluded.

| Pattern | Files | Builders | Examples | How rectangles are made |
| --- | --- | --- | --- | --- |
| Message / confirmation dialog | 8 | ~56 | message_screen (39 builders), holiday, text_entry, bid_rejection, disciplinary, negotiation_dialog, centered_dialog, previous_offers | Hand arithmetic: `min(800,…)`, `N*190`, `35`, `gap 10`. Only message_screen and negotiation use tracks, and only for cells |
| List/table with paging (Back/Next) | 15 | ~20 | paged_table, board_confidence, manager_statistics, world_rankings, hall_of_fame, job_information, friendly (3), head_to_head, latest_scores, daily_fixtures | Mostly `paged_screen::layout_table_screen` + `ColumnMap` (the cleanest family). latest_scores and daily_fixtures are hand-computed |
| Form of rows | 6 | ~8 | search_filter, contract_negotiation, transfer_proposal, transfer_status, training_dialog, setup (Game Settings, Enter Name) | `form_layout`/`form_tracks`, mostly clean |
| Tabbed profile / multi-tab page | 8 | ~15 | staff_profile (17 KB), match_report (14 KB, 9 live tabs), tabbed_page, club_information, competition_fixtures, league_standings, next_match, nations_and_clubs | `ScreenLayout::anchor`, `DetailsLayout` proportional rows, ad-hoc tracks. The largest and most bespoke |
| Grid / palette / calendar | 3 (+2) | ~5 | squad_numbers (numbers 1-50), startup and setup choice grids, training schedule. Holiday calendar content is emitted by `holiday_return.cpp`; tactics is its own pilot | Hand arithmetic (squad_numbers) or tracks (startup) |
| List plus reading pane | 2 (+1) | 3 | news_inbox (`reading_layout`), load_browser; transfer history is built in `transfer_screens_browser.cpp` | Tracks |
| Host-only modal | 3 | — | debug_options (God Mode), debug_club_picker, forced results | Pure geometry over `form_tracks`, named rectangles, `layout_problem` validator with mutants |

**Why God Mode and the club picker came out well.** Each one is a pure function `layout(GuiCanvas, metrics) -> struct of
named ScreenRects`, with no guest access. It is built only from Yoga tracks. The panel is clamped to `area` and capped
(640/1000 wide, 660 high). One rule chooses between a narrow and a wide arrangement. A `layout_problem()` validator runs
at five canvases, and mutants (overlap, missing group, squeezed row, outside panel) must fail it. Drawing and actions
live elsewhere. The framework generalizes this.

**Recurring defects, from the code:**

1. **Slots found by classic coordinates.** 22 layout files compare against the literal `{100,555,790,590}`, and 35 tests
   require exact column counts (`columns(grid) == N`). A builder variant declines silently. The holiday calendar's
   3-button footer had to change the matcher, the layout and the checker together.
2. **Four footers.** `paged_screen::place_footer` uses a 340 block and equal flags and leaves text bounds to AutoGrid.
   message_screen writes track cells with text bounds at ±1 insets, then flags. holiday, bid_rejection, disciplinary
   and text_entry use `N*190` arithmetic and flags only. God Mode uses a fixed 300 block, 30 high. The same constants
   are copied across files: 190 in 15 files, 35 in 6, a panel cap of 800 in 6 and 960 in 8.
3. **Hit rectangle and drawn text bounds diverge.** Passes update `+0x10` and `+0x28/+0x2c` inconsistently. The "mirrored"
   rule (move the text bounds only when they equal the rectangle) is written separately in message_screen and in
   `move_chrome`. The holiday checker checks footer *hit* rectangles only, so a stretched label passes it. That could
   explain the "Nenhuma" footer, but I haven't confirmed it; the fix is in progress elsewhere.
4. **Canvas sweep gap.** Screen checks use six canvases (`transfer_canvases()`: 800x600, 801x601, 800x900, 1440x600,
   1280x900, 3200x1800). None is between 801 and 1280 wide, which is where the holiday bug shows (~1000).
5. **Clamps are hand-written per file.** Dialogs decline when `rows*21+16+gap+35 > available.height()`. Holiday tests
   `body.bottom+gap+35 > canvas.height-10`. Message screens shrink rows down to 21 first. These are three formulas for
   one rule, with no shared horizontal clamp.
6. **Late declines.** message_screen and `layout_table_screen` call the guest `measure` and only then `ColumnMap::read`,
   which may return. Measuring the unchanged classic rectangle is presumably harmless, but nothing makes "no write before
   commit" structural.
7. **Duplicated checkers.** 50 check headers (~13.8k lines) each rediscover their shape by classic rectangles and rewrite
   the same invariants and mutants. TASKS.md notes that most `adaptive_gui_*` ctests point at the lost
   `ui/tactics-views` snapshot; `.local/benchmarks/ui` doesn't exist here.

## 2. The framework

One header pair, `native/ui_kit.{hpp,cpp}`, over the existing private Yoga unit. It adds no new dependency. It has three
layers that never mix: (1) **Geometry**, pure: `GuiCanvas` + tokens + content counts give a struct of named
`ScreenRect`s, a `fits` flag and `problem()`, with no guest access, testable in microseconds (God Mode already works this
way). (2) **Binding**, postpass only: one read-only scan of the display's grids and controls fills named slots, or
returns a `Decline`. (3) **Commit**, postpass only: inside `GuiGuestScope`, write rectangles, text bounds, flags and
rows, then call `measure`/`publish`. A commit cannot fail.

Host screens use layer 1 plus an emitter. Rewritten C++ builders use layer 1 and pass the rectangles straight to their
control calls.

**Building blocks.** Each takes a `ScreenRect` and a small spec, returns a fixed-capacity struct (`std::array`, at most
N slots, no heap) and has `problem(const X&, GuiCanvas) -> std::string_view`.

| Block | Output | Replaces |
| --- | --- | --- |
| `Dialog dialog(GuiCanvas, DialogSpec)` | backdrop, panel, title, body, footer band. Centered in the content area, capped width, body height from content rows, clamped to the canvas or `fits=false` | the dialog arithmetic in 8 files, `form_layout` |
| `ButtonRow buttons(ScreenRect band, ButtonSpec)` | 1–6 cells of equal width (±1), height token, flush right. An optional leading cluster (pager, utility buttons, "None") stays separate from the trailing primary group | the four footers |
| `Table table(ScreenRect, span<const Column>, TableSpec)` | heading row, column tracks (fixed, grow, max), `rows_per_page` ≤ 30 (AutoGrid's limit), pager cells. `Column::from(ColumnMap)` keeps the original's measured insets | `layout_table_screen`, the club picker table |
| `FormRows form(ScreenRect, FormSpec)` | shared label/value/control column tracks and the row boxes. Two columns of groups above a width threshold | search filters, Game Settings, God Mode groups |
| `CellGrid grid(ScreenRect, rows, cols, GridSpec)` | equal cells, optional header row, optional aspect lock | calendar, squad numbers palette, choice grids |
| `Split split(ScreenRect, SplitSpec)` | list plus pane, stacked below a width and side by side above it, with a bounded list | `reading_layout` |
| `Tabs tabs(ScreenRect band, count, TabSpec)` | equal or measured tab cells, body below | tabbed_page, staff and club tabs |

The blocks compose: `dialog()` gives a body, `form()`, `table()` or `grid()` fill it, and `buttons()` fills the footer.
Narrow and wide variants are chosen by width thresholds in tokens, never by canvas literals.

**Tokens** (`ui_kit.hpp`, `constexpr`, one place) start from today's values. The values that disagree are a decision
in §6.

Spacing: outer margin 10, inner gap 6, section gap 10, canvas inset 10; the content area runs from x 110 (the career
menu) to w-20. Sizes: title 45, row 24 (host) or 21–28 (postpass rows), button height 35 (the classic footer 555–590),
button cell 190 (minimum 100). Panel caps: dialog 800, table 960, form 1000 (forms up to 1320).

Typography: in postpass screens the original controls keep their fonts. Host screens get roles (title, heading, body,
button, muted), each a font size (12 today) plus a TOC colour slot: the slots God Mode reads (toc-0x7bc8, -0x7bc4,
-0x7bd4) and the panel colour from 0x1076bb20(0,0x38,0). Each slot still needs a name, taken from its uses in the
original; I haven't checked them yet.

**Skeleton and binding.** A screen declares its slots once:

```cpp
constexpr SlotSpec holiday_slots[]{
  {Role::panel,   grid({110,145,780,535}).columns(1)},
  {Role::list,    grid({130,250,760,535}).columns(1, 7)},
  {Role::footer,  grid_row_of_buttons().columns(2, 3)},      // classic band 555-590, any 1-6 columns
  {Role::intro,   control().standalone().text_span({110,165,780,200}), optional},
  {Role::primary, control().action(/*Yes/OK*/ …)},             // by action (+8) and payload (+0x48), not by position
};
```

Binding matches by action/payload (`+8`, `+0x48`), owner role and column range first, and uses classic rectangles only
to tell apart grids with nothing else to distinguish them. Every slot is exactly-one, optional or 1..N. Duplicates, a
missing required slot, an unexpected scrollbar, more than 30 rows, or an unknown control inside a claimed grid return
`Decline{reason, slot}`. Every control must end up in a slot, in the set the skeleton keeps in place (title, chrome) or
in a declared hidden set; a control that fits none of them is a decline, never a guess.

Binding and geometry, and their `problem()`, run before `GuiGuestScope` opens. The only guest call allowed before
commit is the `measure` of the unchanged classic rectangle that `ColumnMap` needs, and its failure still declines. Once
commit starts nothing returns early, so there are no half layouts: a decline leaves the screen exactly as the builder
built it. Debug builds log the reason, and the checker asserts it per scenario.

**Commit helpers** encode rules that are scattered today. `place(control, rect)` moves the text bounds with the
rectangle when they mirrored it, and `place_cell(control, cell, insets)` handles grid cells. `ButtonRow::commit(grid)`
sets the equal flags, writes the rectangle, measures and publishes, then rewrites each button's text bounds into its
cell (defect 3). `move_with(edge)` keeps chrome on the panel side it belongs to.

**Host-only screens** use the same blocks for geometry and a small `GameControls` emitter: the four control routines
God Mode calls today, plus a text cell and an edit field, with token typography. The controls they create are real game
controls, so the generic checker (§4) audits them the same way. `debug_options_layout` and `club_picker_layout` become
thin compositions of `dialog`, `form`, `table` and `buttons`, keeping their output and `layout_problem` checks.

**Rewritten builders.** When the C++ port rewrites a screen builder, the builder calls the blocks directly and the
postpass entry for it goes away. At 800x600 (or with New Screens Off) it must pass the original's own constants
(`Skeleton::classic()`), and its equivalence check compares those bytes.

## 3. Performance

- **When layout runs.** Only when a screen is built or the canvas changes. Nothing runs per frame. In-place refreshes
  that the original draws with classic bounds (such as `live_match_update_rect`) stay O(1) lookups of the placed
  rectangles and never re-layout.
- **Measured** (a throwaway bench, since deleted; -O2, the build's `libcm_form_layout.a`, Apple Silicon): `form_tracks`
  costs 1.1 µs per call with 3 tracks and 3.7 µs with 12. Whole geometry costs 14–15 µs for God Mode and 16.5 µs for the
  club picker. The canvas size makes no difference (800x600 and 2000x1500 match). Each call creates a `YGConfig` and its
  nodes, which is presumably most of the cost; I didn't profile it.
- **Plan.** Blocks return fixed-capacity arrays. `ui_kit.cpp` keeps one `thread_local` Yoga config and a node pool,
  reset for each solve, so after the first build geometry allocates nothing. No layout cache: rebuilding costs less
  than validating a cache key. `GuiGuestScope`'s 32 KB stack copy stays (it is the stack contract), but it can reuse one
  buffer.
- **Budget, enforced by the checker.** Geometry ≤ 50 µs per build at any canvas up to 3200x1800. The whole postpass
  (scan, bind, commit, guest measure/publish) ≤ 1 ms at 2000x1500; this is not measured yet, and step 1 measures it.
  Zero allocations in steady-state geometry. The checker reports the median of 50 rebuilds per scenario at 800x600,
  2000x1500 and 3200x1800, and fails at 4x the budget so timing noise can't break it. A
  `CM_PROFILE_ZONE("New Screens layout")` around `layout_built_screen` shows the cost in real play.
- **Speed changes.** Any change justified by speed follows CLAUDE.md: at least 5 alternating pairs, and only measured
  wins are kept.

## 4. The checker

`ScreenAudit` in `adaptive_gui_checks.cpp` takes the display and the skeleton's binding. Every screen gets it for free at
every canvas:

1. **Coverage:** every control the builder emitted is still there (same count, owner, action, payload, row and column),
   either placed, kept or in the declared hidden set.
2. **Inside:** every visible hit rectangle and text bound lies inside the canvas, 10 px from the edge, and inside its
   panel when it belongs to one.
3. **No overlaps** between interactive siblings (controls with an action). Declared layers (disciplinary's twin grids,
   backdrops) are exempt.
4. **Button rows:** equal widths (±1), shared top and bottom, original order, each text bound inside its own cell (this
   catches defect 3), and at least the minimum width.
5. **Text not clipped:** each label's `font::string_width` is no more than its text bounds. This runs after the state
   comparison, because I haven't confirmed whether the font cache is observable.
6. **Primary present:** the skeleton's primary action (OK, Yes, Confirm, Next) is visible, inside the canvas and in the
   trailing group.
7. **Ran, or declined on purpose:** above 800x600 with the gate open, the layout either ran or declined with the
   scenario's expected reason.
8. **Classic identity:** at 800x600 and with New Screens Off, the display is byte-identical to the build without the
   framework.
9. **Refresh-stable and deterministic:** calling `measure` and `publish` on every grid again leaves the bounds unchanged
   (holiday checks this today), and two builds at the same canvas give the same bytes.

**Canvas sweep:** the current six canvases, plus widths 800 to 2000 in steps of 40 at heights 600, 770, 1035 and 1500,
plus 1000x770, 1024x768, 1800x1035 and 3200x1800. The pass is cheap, so the cost is the builder's.

**Generic mutants**, each applied to the laid-out display, must be refused: a button moved 5 px; a button 10 px
narrower; a control's right edge at w+5; two buttons overlapping; the primary hidden (rectangle zeroed); the panel left at
its classic rectangle; a button's text bounds reset to the classic ones (the holiday class); an undeclared control
hidden; two buttons swapped. Pure blocks get geometry mutants as God Mode's checks do.

**Records and RNG, as today.** Build with New Screens off and on, and compare game records, RNG state, history and
commands. The primary and secondary actions are clicked and their outcomes compared. A per-screen check keeps only what
is specific to that screen: its opener, its states and its expected decline reasons.

**Fixture prerequisite.** Point the adaptive checks at a capture that exists, such as `world/ref-week/initial.snapshot`.
The holiday fix in progress shows which capture works; I haven't confirmed it here.

## 5. Migration

**Order** (worst first; the first consumers serve the most builders):

1. Holiday (Yes/No and the 3-button calendar), the first consumer.
2. The remaining dialogs: message_screen (39 builders in one file), then text_entry, bid_rejection, disciplinary,
   negotiation_dialog, centered_dialog and previous_offers. **Delivered 2026-12-08.** All bind, decline (`note_decline`)
   and commit (`ui::Commit`) through the kit; all but centered_dialog take panel, footer and button row from `ui::dialog`
   (centered_dialog translates a fixed-size dialog, so it keeps its own geometry). Previous offers is now a message screen
   with a subtitle grid (`previous_offers_layout.cpp` is gone). Negotiation dialogs and previous offers lost their 960 panel
   and canvas-bottom buttons: 800 cap, buttons under the panel. `Commit::rows` compacts a grid's rows.
3. The paged-table family: `paged_screen::` is rebuilt on `table` and `buttons`, so 15 files move with little work each.
   **Delivered 2026-12-09.** `ui::table` (ui_kit.hpp: centered, capped at 960, at least the builder's height and as tall as
   the rows can use, Back/Next in the canvas's bottom band, right-aligned) with `problem()`, sweep and mutants;
   `paged_screen::bind_table`/`table_for`; `layout_table_screen` (now in paged_table_layout.cpp) and board confidence,
   manager statistics, world rankings and head-to-head on them. Latest scores (1320) and daily fixtures (1440, rows grow)
   keep their list geometry and take the kit's binding, commit and Back/Next row. The footer is two 150 cells (300) in
   place of the 340 block. `paged_screen::body` is gone; `footer_box`/`place_footer` stay for Game Settings, squad
   numbers and tabbed pages until steps 4-5, as do the 340 footers of competition tabs/fixtures, nations and clubs and
   the load browser.
4. Forms, then list plus pane, then grids (squad numbers, choice grids, the calendar content in `holiday_return.cpp`).
   **Forms, first part, delivered 2026-12-09.** `ui::form` (ui_kit.hpp): a panel centered in the screen's own area and
   capped, title 45, an optional toolbar (leading cell aligned with the body, trailing cell at the panel's right margin),
   the body 20 in from the panel's sides with the fields 5 inside it, and the buttons 10 above the panel's bottom,
   right-aligned. `ui::map` carries the pitch the builders draw behind their fields (decorations on the footer grid, with
   explicit bounds) from the classic body to the new one; `Commit::button_row` leaves decorations alone. Search filters
   (cap 1320), Game Settings (760) and both training dialogs (the whole canvas, no toolbar) are on it; `form_layout` is
   gone. Their footers are two 150 cells (Search filters' Cancel/OK were a 490/162 split across the panel). The New Game
   setup screens bind, decline and commit through the kit with its rows (Enter Name on `ui::dialog`; the choice grid and
   the lists keep their own geometry).
   Contract negotiation and transfer proposal keep their field tracks and take the kit's binding, declines, commit and
   row (150 cells in the bottom band, right-aligned to the fields, in place of 190s).
   **List plus pane, delivered 2026-12-09.** `ui::split` (ui_kit.hpp): below a 1350 area (a 1480 canvas's content area;
   until the text-fit audit it was 1150, where the side-by-side list cut the original's headlines)
   the list is a band at the top, 90 to 360 high, and the pane is full width under it, sharing extra height with the
   list 2:1 (exactly the old `reading_layout`, which the sweep checks and which is gone); from 1150 the list is a column
   at the left, 42% of the width clamped to 670-760 (never narrower than the classic list) and as tall as the area, with the pane 10 to its right. The pane holds
   the toolbar (20), heading (35) and body. The news builder (news_screens_draw.cpp) places the list table, the
   toolbar's buttons and filter, the headline and the story from it; classic keeps the original's constants. The news
   postpass (news_inbox_layout.cpp) binds and declines through the kit and writes through `Commit`; its headline column
   needs 200, not 518. The load browser, the other screen of this family, still has no fixture.
   **Grids, delivered 2026-12-09.** `ui::grid` (ui_kit.hpp): `rows` by `columns` equal cells (the first ones a pixel
   larger when the width does not divide), row and column gaps, rows bounded by `row_min`/`row_max`, the block capped and
   centered across its area and optionally down it; `problem()` checks counts, fill, equality, order, gaps, centring and
   the minimums. The setup choices take their cells from it (1120 cap, rows 44-66, centered; the same tracks as before
   to a pixel); squad numbers take the palette's two rows from it and now bind, decline and commit through the kit; the
   tabbed pages check their tab bars with it; the holiday calendar is gated by it (seven columns of at least 60). AutoGrid
   still divides the palette rows, tab bars and calendar into cells (equal flags). Squad numbers and tabbed pages take the
   kit's Back/Next row (two 150 cells in the bottom band, right-aligned to the panel) in place of the 340 block, so
   `paged_screen::footer_box`/`place_footer` are gone; `paged_screen::bottom_row` is the shared row. The other 340 footers
   (competition fixtures, nations and clubs, league selection, startup, training, match report, staff profile, transfer
   history) took the kit's row in step 5 through `ui::place_row` (what `Commit::button_row` does, for passes that hold
   their own guest scope): two 150 cells right-aligned in the band each already used.
   **Tabs, delivered 2026-12-09.** `ui::tabs` (ui_kit.hpp) is a one-row `grid` of `token::tab_height` (35) with a minimum
   tab width, `problem_tabs()` adding the height and the canvas; `upper_tab_bar` (80-115), `lower_tab_bar` (the canvas's
   lower band, h-90 to h-55) and `tab_bar_under` (10 under a panel) are where the original's bars go. AutoGrid still
   sizes the tabs (by text, or equal where the screen flags them: tabbed pages). The bars of club information,
   competition fixtures, league standings, next match, nations and clubs, training, match report, staff profile and the
   tabbed pages are placed by them, at the same pixels as before; the tabbed pages decline on `problem_tabs`.
   **Profile pages, delivered 2026-12-09.** `ui::details` (ui_kit.hpp) replaces `DetailsLayout::rows`: a panel centered
   and capped at 1500, the tables stacked from the first one's top in their classic order and gaps, every row one
   pitch (the room the rows share after `reserve`, at most 32), the line (job title, positions) under the last table and
   the button row 10 under it, right-aligned. Staff pages and Compare Players are on it at the same pixels (staff pages
   reserve 40, Compare 30 plus the classic gap above its line). The player profile (all four sections, `apply_player_details`)
   moved from proportional full-width stretching to it: capped and centered like the staff profiles, rows at most 32,
   the positions strip and the kit's Back/Next row under the summary, the tabs and the Action menu at the panel; it binds,
   declines and commits through the kit. `DetailsLayout` keeps only `centered_text`. The staff profile's Info page takes
   its panel and pitch from `ui::details` too: narrow, two tables (ratings, then preferences 5 under); wide (a 1020
   panel), one stack of the taller side's lines (two tables past 30) that the ratings and the descriptions-then-
   preferences columns share. Identical to its former arithmetic in 12,450,900 swept cases. A player who is also staff
   (player-manager or coach) has the same Info page in his staff view (history value 4 = 1), with his seven-row season
   summary 5 under the preferences: it closes the stack (wide, 10 under the shared stack), the job title under it.
   Sections 2-4 of that view build the player pages. The profiles' title is the panel's width, so its history arrow, the
   Staff/Player arrow at the birth line and the History tab's View menu keep their classic offsets from the panel's left.
   **Club and competition pages, 2026-12-09.** Their bodies were already capped (1600; the match report 1420) and
   centered; what still reached the canvas's edges were their tab bars and the club screen's squad, transfers and
   calendar, which the old anchor recipe (`apply_recipe`) stretched across the whole canvas. `ScreenLayout::page(cap)`
   (the content columns narrowed and centered) and `anchor_in(panel, …)` (`anchor` with the horizontal axis taken from
   a panel; with the content area as the panel it is `anchor`) now give the club sections 1, 2 and 4 the same 1600
   panel as Next Match and Club Information. Every club and competition tab bar (upper and lower, and Search's lower
   tabs) spans the title bar (`ScreenLayout::tabs_left/right`), as Back/Next does (Victor, 2026-12-10; it had spanned
   the page, 10 past it each side), and the left toolbars (View, Criteria, season) follow the page's left edge
   (`LayoutAxis::leading`). The title bar's controls (Print, the club action, Force Results) and the areas covering the
   whole canvas still follow the canvas. Search (player and staff search, shortlist, scouting) takes the same page:
   its tables, toolbars, pager row and lower tabs follow it, the funds line stays in the title bar, and Back/Next is the
   kit's row in the bottom band, right-aligned to the page. `apply_recipe` stays as the rule table for these two screens
   (club sections 1, 2, 4 and search): with a panel it is the kit's page in all but name.
   **Club squad, 2026-12-17.** Section 1 now binds the builder's controls before measuring text or changing the display.
   `club_squad_layout` fits one player per row, using the original profile, selection and status indices. Quick filters
   mirror the popup's current commands. DISPLAY draws the selected photograph and the builder's existing controls.
   New headings and filters take their colours from the club menu, tab and data inks, with the game's selection border
   and symbol-font arrows. Leave a pixel outside that border for the scrolling area to restore. Check both the guest
   bitmap and the composed Mac image after a scroll and after dismissing a popup.
   The detail views keep their visible columns and measured widths. Only the tabs
   use the anchor recipe after a successful bind. Unsupported shapes and the penalties view keep the earlier recipe.
   A resize remembers one player within that rebuild because classic rows can hold two people. The history record stays
   unchanged. `adaptive_gui_roster_input` checks hit targets, filters, drag, scrolling, redraws and the classic boundary.
   `adaptive_gui_roster_state` checks bindings and the guest records, and the geometry checks cover both column layouts.
5. Tabbed profiles and match pages last: they are the largest and need `tabs` plus `DetailsLayout`.

The host modals move onto the blocks as soon as `form` and `table` exist; their checks already cover them.

**Coexistence.** `layout_built_screen` keeps dispatching each template to its current function until that screen's
skeleton lands, and the commit that migrates a screen deletes its old function. There is never a dual path in
production and no runtime switch beyond New Screens On/Off. `ScreenAudit` runs over unmigrated screens in report mode,
with their violations listed in TASKS.md as known issues, and is enforced for migrated screens. Classic 800x600 and Off
stay untouched throughout.

**Rough token cost.**

| Work | Tokens |
| --- | --- |
| A dialog on the scaffold | 40–70k each |
| message_screen | ~150k |
| Paged family | ~150k for the helper port, then 10–20k per screen to verify |
| A form | 80–120k |
| A grid or split pane | 100–150k |
| A tabbed or profile page | 150–250k each |
| Framework and audit | ~350k |
| Dialogs and paged tables together (~76 of the 108 builders) | ~1M |
| The whole migration | ~4M |

**First step: one commit of about 120–150k tokens, after the holiday footer fix lands.** It contains `ui_kit.{hpp,cpp}`
(tokens, `dialog`, `buttons`, the pooled track solver and the `problem()` validators), pure checks (canvas sweep and
geometry mutants), and `ScreenAudit` with the coverage, inside, button-row and text-bounds invariants and their generic
mutants. In the same commit, `layout_holiday` is rewritten on `dialog` + `buttons` with binding by action. Holiday's own
checker keeps only its states, and the commit records the measured postpass time.

## 6. Decisions for Victor

1. **One button size for every footer?** Today there are four: 190x35, 170x35 (the paged 340 block), 150x30 (God Mode)
   and 100x30 (picker). *Recommend:* height 35 (the original footer, sized for its font); cell width = measured text
   plus 24 px each side, clamped to 150–190, equal within a row. God Mode moves to it.
2. **Button order.** *Recommend:* never reorder. Keep the original order (Cancel/OK, No/Yes, Back/Next, affirmative
   last), right-aligned. Utility buttons ("None", All On/All Off, the pager) go in a separate leading cluster.
3. **How adventurous on wide canvases.** *Recommend:* centered panels at the token caps. Extra height shows more rows,
   up to AutoGrid's 30. Extra width reveals only data the original already computed (as the tactics pilot shows extra
   views). Never add new queries, which could reach RNG. Side-by-side split panes start at width >= 1480.
4. **Should classic 800x600 use the skeleton too?** *Recommend:* no for original builders, since classic stays
   byte-identical to the original (the equivalence target); yes for host-only screens. A rewritten builder's classic
   profile must reproduce the original rectangles exactly.
5. **Spacing tokens.** *Recommend:* outer 10, inner 6, rows 28 in game tables (bounded by what fits), rows 24 in host
   lists.
6. **Which screens are "bad" by your eye?** *Recommend:* send me the list. Without it, I use the order in §5.
7. **Visible declines.** *Recommend:* log only, in debug builds, plus the checker's expected-reason assertion. No on-screen
   marker.
8. **Review level.** *Recommend:* none for geometry and screen code, per the 2026-11-20 rule. `low` for the
   binding/commit layer, because it writes guest memory under the stack contract.
