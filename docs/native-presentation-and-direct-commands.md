# Native presentation and direct commands

## Delivery status

The candidate now includes native text and control drawing, explicitly added to
scope by the user on October 5 after rejecting bitmap-only enlargement. The user
confirmed physical clicks and legibility, and reported that mouse selections in
Game failed. The menu exception is fixed and covered by a mouse-event regression.

**Validated and installed.** Native 200% drawing was observed on
an external 1x display; 100%, 125% and Fit were subsequently observed on the
built-in Retina display. The user accepted the result. A stale Return key from
Load was found to close the next Save filename editor; accepted host commands
now clear both previous original keyboard fields. Live Load-to-Command-S editing
passed in the corrected candidate. The same final candidate completed normal
Save/exit/reopen/Load at 125%. The protected installer ran once after acceptance;
the installed executable and personal-file preservation were verified.

## Controls

There is no interface scale (removed 2026-11-30). The user owns the window (2026-12-01): it fills the usable screen at
first launch, is always resizable (minimum content 800x600), zooms with option-click on the green button or a title-bar
double-click, and enters native full screen with the green button or View > Enter Full Screen (Control-Command-F;
current macOS shows it as Globe-F and keeps Control-Command-F as a hidden alias). The game never resizes or moves it.
An adaptive screen's canvas is the view's size in whole points (the whole screen in full screen), bounded to
800x600–3200x1800, drawn 1:1 once the rebuild lands. Legacy screens and New Screens off keep the 800x600 canvas,
scaled up to fit the window, aspect kept, letterboxed in dark grey. One fit (`presentation_fit`: centred; 1:1 when an
adaptive canvas fits, otherwise the largest size that fits; offset snapped to device pixels) places the drawing and
inverts every click and pointer reading, so a click on the letterbox maps outside the canvas, and between a resize and
the game's rebuild the old canvas is drawn reduced or centred where clicks expect it (the rebuild waits for the next
game event, normally the next mouse movement). The raster is drawn nearest-neighbour when one canvas pixel is a whole
number of device pixels, filtered (medium) otherwise so 1-pixel lines and glyph stems keep an even weight; the vector
text is drawn afterwards and stays crisp. The original nonactivating desktop backdrop remains a logical
engine window, but its host window is hidden; it no longer covers the desktop
around the game. Repeated original ShowWindow requests retain that policy.
Overlays keep their relative position and scale.
The October 11 installed build verified 100%, 125% and 150% window extents,
chooser/cancel and normal exit; the existing 100% preference was restored. Its
AppKit regression also checks repeated desktop ShowWindow suppression and exact
game frame/content dimensions. Save/Load was not retested for this change.

| Stable identifier | Native control / shortcut | Supported context |
| --- | --- | --- |
| `continue_game` | Game > Continue Game; Command-Return | Enabled original Continue control on a career screen |
| `save_game` | File > Save; Game > Save Game… | Enabled original Save action on a career screen |
| `quick_save` | Game > Save to Last File; Command-S | A previously loaded or saved career outside a human-controlled match |
| `load_game` | Game > Load Game…; Command-O | Start screen only |
| `open_game_options` | Game > Game Options…; Command-comma | Start screen and supported career screens |
| `back_or_cancel` | Game > Back or Cancel; Command-[ | Original Back control, file/options dialog Cancel, or confirmation No |
| `best_xi` | Game > localized Best XI; Command-A | Managed Squad with the enabled Lineup → Best XI item; unavailable in other sections, locked lists and dialogs |
| `recover_players` | Game > the God Mode drop-down's Recover Players (+ Remove Unhappiness) item; Command-H | Managed Squad whose God Mode drop-down has an enabled Recover Players or Remove Unhappiness item (debugging features on); same limits as `best_xi` |
| `extend_contracts` | Game > the God Mode drop-down's Extend All Contracts item; Command-E | Managed Squad whose God Mode drop-down has the enabled item; same limits as `best_xi` |

Command-H and Command-E activate the drop-down's own controls through the same preselected-input path as
Best XI, so the squad handler (`dispatch_best_xi_control`) runs them. Command-H runs Recover Players and then
Remove Unhappiness (each only if its feature is on); a click on either item still runs just that item. The
handler tells the shortcut from a click by a host-side note (`take_squad_shortcut`), and only the shortcut
shows a message (`DebugText::toast_players_recovered`, `toast_contracts_extended`) for about 1.6 seconds
at the left of the God Mode button, right-aligned to it and drawn over the game view by the host
(`NativeUI::show_toast`; the button's rectangle comes from `CommandContext::god_mode_rect`, read from its
grid area, so the message follows the adaptive layout). The squad menu button, once "Debugging", is "God Mode"
in every language. No other menu uses Command-H or Command-E: the original menu bar is Apple, File (S, Q) and
Edit (Z, X, C, V) (its Debug menu, with an E, is not in the bar), and the app menu has no Hide item, so
Command-H does nothing elsewhere either. As with Command-A, the key is removed from the menu item whenever the
squad has no such item, so nothing is captured outside it.

Load deliberately remains unavailable inside a career. The Mac original Restart
control (action 1071) opens a confirmation, but its confirmed restart only calls
`0x1076f880`, an empty original routine, so the original's Restart does nothing.
Since 2026-11-24 the host takes those two calls (`native/restart_game.cpp`, hooked
through `tools/restart_game_audit.py`): the game closes through its own exit
routine, as on Quit, and the application opens again at the start screen. As the
confirmation says, an unsaved career is not kept.

The Manager menu's Go on holiday dialog (builder `0x101c9eb0`) has an optional return date
(`native/holiday_return.cpp`, hooks in `tools/holiday_return_audit.py`). Two rows after the
original's seven: the date (a link, +1 day per click, tomorrow first) followed by a Calendar link, and
the shortcuts None, +1 week, +2 weeks, +1 month, End of season. They are action-3 links with the values
7 to 13 in the control's +0x48, which the original handler ignores, so the host takes them first (the
value is read as a signed byte, so host values stay below 128; a text line holds five links). Yes binds
the date to the manager as a `holiday_return <day> <year> <staff id>` line of the career's
`native_rules.tmp`; GAME's per-slot routine (`0x1011b330`) ends the holiday on that date through the
original's own way back, `set_away(humans, 0, manager)`, and drops the line when the manager is no longer
away (any other way back first). With no date nothing differs from the original. End of season is the
next 30 June after today for a manager whose nation's season goes across two years, the next 29 December
for one whose season is within a calendar year (Brazil, the Nordic nations): the manager's club's nation
is looked up in the game's 34 nation calendars (TOC `-0x7b44`, record +0x2c start day, +0x3c end day); a
season that ends before it starts goes through the new year. A manager with no club, or a nation not in
the table, gets 30 June. (One row of the table, start day 81 and end day 5, reads as two-year; which
nation it is was not identified.)

The Calendar link turns the same screen into a month calendar (the builder hooks at the intro text, the
list grid's creation and the first settings row, and the handler's No/Yes/links): a grid of seven columns
by eight rows made with the game's own cells (navigation `<<` `<` title `>` `>>`, the weekday names, six
weeks), the days after today as links, the chosen one framed, and a footer of None, Cancel and OK. A day
only sets a draft; OK commits it to the dialog's choice, Cancel (or the handler's No) leaves the choice as
it was, and the seven settings are untouched either way. The month title and weekday names come from the
date unit's own short-name routines, so they follow the game's language. The layout (`holiday_layout.cpp`)
treats the list as a grid of seven equal columns and the footer as three equal buttons.

Command-S takes precedence over the original sound toggle and requests a save to
the full path of the most recently completed career load or save. A failed save
or final rename does not replace that path. When no destination is known, use
Save Game to choose one, and after a failed load, which may have replaced part of
the world. Requests are rejected while a match is live, managed or watched. They
are consumed at a screen-manager boundary or by the original save dispatcher,
under the dispatcher's own conditions; a request during a low-level alert, or
in Preferences, waits until it closes. Those conditions and the writer depend on
the current row at root+0x2c58, which event waits leave at 16: read it only at a
boundary, and do not run the writer from inside an event wait. A failed save
keeps the game marked as unsaved and shows the original's dialog or a host alert.
Ordinary letters, Return, Escape and filename editing retain original input.
The original file dialog accepts a typed name, Return to finish editing and
Return to confirm. Existing names can be edited with End and Backspace. The
original overwrite confirmation is retained. Command-[ cancels without requiring
pointer coordinates. Command-Q retains the original quit confirmation.

Automation targets the selected application's accessible menu title/identifier
or shortcut. It checks enabled state before one invocation and observes the
original dialog/result afterward. It must not retry uncertain Continue or Save
requests. There is no socket, server, arbitrary memory/function interface or
hidden fixed-coordinate click. The bitmap's other buttons remain ordinary game
controls, not a semantic automation API.

The disabled status item in Game distinguishes queued input, dispatch, original
file/options/confirmation interaction, return to an interactive screen, processing
and refusal. Dispatch is not proof of a completed save: confirm the original UI,
closed output file and subsequent Load. Commands are unavailable during processing
and incompatible modals. Enqueue immediately disables duplicates; autorepeat,
stale context and command key events older than one second are rejected. This
bounded interface supports the original single active UI frame; additional active
frames fail closed.

## Original dispatch contract

At the original interactive WaitNextEvent boundary (`LR 0x1076ff7c`, mask `ffff`),
`direct_commands.cpp` reads the active frame descriptor and its live control
count/table. It uses action identities and enabled flags, never text labels or
screen positions. Processing's `0400` poll does not accept commands. The context
identity covers handler, screen, action identities and flags; delivery rechecks
that context and refuses an occupied original input slot.

Continue, startup Load, Options and Back/Cancel select the original control index
at screen `+0x12a904` and its matching pressed-input flag. These are the same
input slots populated by the original control registration/input routines
`0x107232bc` and `0x107705cc`. Original picker `0x107193cc` consumes and clears the
selection exactly once, returning it to the existing screen handler. The native
callback only queues an identity; the engine is never reentered from AppKit.

Save Game uses the original File menu identity 2/item 1. The native menu bridge latches
that selection and returns a reserved EventRecord Point token through the normal
FindWindow/menu preparation/MenuSelect path. It is a dispatch token, not a physical
position. The original `0x107708c0` menu handler and original save serialization
execute normally. MenuSelect verifies installed/enabled identities after original
menu preparation and consumes the latch once. Enable/DisableMenuItem and HiliteMenu
support that path. GetMenu resolves the already installed menu for this narrow
preparation path; this does not implement general menu-resource loading.

Quick save tracks the complete original-game path at the load and save boundaries;
the saved preference's folder and basename are insufficient because a failed
Save As can change the basename and an external load can use another folder.
Only successful load or save completion with a successful final rename establishes
the destination. A host request invokes the original career serializer using a
private staged file, followed by an atomic promotion to the selected destination.
Once the promotion is confirmed (the new file synced and its identity checked) the
file it replaced is deleted, as an ordinary save leaves no earlier copy either, and
folders left by earlier failed or interrupted saves go with it. Until 2026-11-14 the
replaced file stayed until the next quick save; an ordinary save in between then
left it for good. A promoted file that another writer changed keeps the replaced
save. A save that is written without error but is wrong in content therefore has
no recovery copy. Failures not reported by the original serializer are not all
observable. The original game's 256-byte path buffers limit guest paths to 255
bytes. A human manager's linked fixture and live match engine prevent a save
during match play. The original Save Game dialog remains available separately.

An ordinary save runs the original writer (`0x1034ba30`, mode 0x16) against the
chosen path. The writer deletes the old save (`0x1034ddd0`), then renames its
temporary file over the name (`0x1034de4c`, same folder: its rename helper
refuses two parents). It ignores the rename's result and marks the career saved,
so a failed rename lost the old save and reported success. In interactive play
the bridge holds that one delete back, and the rename replaces the old file in
one `renamex_np` after a full sync of the new one. If the replace fails, the old
save and the temporary file stay, the writer returns failure (the dispatcher's
own dialog) and the saved markers go back to their earlier values. Replays and
the quick save's staged writer keep the original's delete and rename.

The original Save/Quit global action is withdrawn at the next event boundary
only if it still equals the value owned by that native event. This prevents a
held global action from masking keyboard input in its nested dialog. Other UI
commands use the consumed control slot, avoiding action-number collisions between
parent and nested screens. Deleted original menu items tolerate later text updates.
Repeated SetMenuBar detaches reused AppKit submenus before rebuilding the bar and
restores the native scale/command menus.

## Coordinate and sampling model

Legacy screens retain the original 800×600 bitmap and logical global rectangles.
The first activating 800×600 panel anchors the scene. Related windows are placed
by the primary view's fit (same origin and scale); the larger nonactivating
desktop background stays hidden. Native z-order is retained. Drawing ports,
regions and window_bounds remain in original logical coordinates.

The primary panel has a native title bar, close/minimize controls and a shadow.
Close queues the existing game quit event and leaves the window alive for the
original save/quit prompts. Dragging or resizing refreshes the fit and
positions related panels, which attach as child windows when shown so they
follow minimization and full screen.

### Adaptive tactics pilot (2026-11-15)

Game Settings → **New Screens** (Portuguese: **Novos Écrãs**) controls the shared
adaptive-screen registry. It defaults to On; Off restores original tactics
geometry and prevents any registered screen from adapting. All eleven languages
have localized labels. Changes are pending until OK; Cancel/Escape discards them,
and Reset selects the default without applying it early. The host-only
`Screens.plist` beside `Presentation.plist` persists the choice without extending
the original preferences record or career format. Future adapted screens must
register through `adaptive_screen_enabled`, retaining this single gate.

The local tactics builders (`103b3c50` and its `103baec0` wrapper) accept a
resizable logical canvas, bounded to 800×600–3200×1800. First entry uses the
window's view in points; resizing the window (after a live resize settles) or
entering full screen gives the next rebuild the new size.
Other screens and network sessions retain the legacy canvas. The full club
roster page is not converted by this pilot.

The original fonts, palette, localized labels, beveled buttons and pitch drawing
remain in use. Wider tactics show up to three additional existing player views
(positions, average rating, goals or form); during matches only the extra
positions view is eligible. One original translucent backdrop covers the names
and all added columns, ending at the pitch gutter. The selected View column
stays functional. Taller windows enlarge the table while the pitch keeps its original 330:400 aspect
ratio. The Edit menu and editable footer keep their original widths and align
to the right. Pitch fitting takes precedence over extra columns on tall windows;
the twenty formation slots remain unchanged.
Additional position text uses a scratch record because the original formatter
can repair a position byte; extra Condition queries are deliberately excluded
because they can update injuries and consume RNG.

AppKit only records a resize request. The local screen manager applies it after
clearing old controls and before rebuilding: it replaces both pixel buffers,
updates PixMaps/strides/mouse bounds, invalidates size-dependent background caches
and rebuilds the original controls. The preceding raster and vector drawing is
retained for dialogs that capture their backdrop. Original background images
cover the larger canvas without changing their source dimensions. Failed guest
allocation retains the old canvas and suppresses identical automatic retries.
`adaptive_gui_checks` covers grow/shrink, padded strides, allocation failure,
the 39 audited instruction sites, real tactics controls and RNG/roster preservation.
Grid construction, popup anchoring and movement have independent canvas clamps:
updating only individual controls can invert grids beyond x799 or clip a footer
below y599. The fixture checks positive grid extents and both footer hit targets
at 800×600, 1200×680, 1280×900 and 1600×1000, then restores the legacy size.

The default window frame is the main screen's `visibleFrame` (menu bar and Dock
excluded). Move, resize, full-screen and screen/backing notifications recompute
the fit from the primary view. Negative screen origins are valid.

The original raster buffer remains byte-identical. Backgrounds, pictures, tiny
bitmap masks and deliberately blurred shadows use direct nearest-neighbor Quartz
sampling, without an intermediate enlarged image. Text and geometric controls
are drawn separately into the actual backing context, at the selected scale.
There is no second multiplication by backingScaleFactor. Fractional and Retina
scales resolve new vector edge coverage instead of enlarging the old text pixels.

Window mouse down/up/move, right/other buttons, drag and wheel positions pass
through the same inverse as continuous pointer queries. FindWindow tests logical
half-open rectangles in native front-to-back order. The native menu bar has
explicit host-coordinate precedence. Margins map outside the scene and are never
clamped to an edge button. Carbon event parameters retain their original button,
modifier and signed wheel contracts. The original cursor art/mask/hotspot remain
unchanged in host points; its location follows the inverse transform.

`CM_AOT_VALIDATION_EVENT_POINTER=1` remains an explicit test device. Its synthetic
pointer and the physical pointer use the same logical space, but their observations
are separate evidence. An isolated bundle can set `CMValidationEventPointer=false`
to exercise the production continuous pointer. Production does not need Validation.

## Native text and control drawing

`native_drawing.cpp` observes audited generated destination labels before the
original instructions execute. It never replaces the original routine or writes
game memory/registers. All original raster instructions and CopyBits conversions
still run. An optional memory observer tracks surface writes, including writes
which store the same value, so repainting correctly removes old vector ink.
Existing fixture observers retain exclusive ownership and disable this optional
presentation layer. The host display list and clean background are never saved
in the original career format.

The original outline-font engine decodes its own T2K fonts. At `0x107620d0`, the
observer retains the decoded quadratic contours, then associates them with the
original glyph cache and blit metrics. Quartz renders those original curves,
including their original advances, baselines, clipping and symbols. No original
font file, decoded contour payload or replacement font package enters Git.

The separate bitmap FNT branch has no native outline. It uses Core Text Arial /
Arial Narrow outlines fitted to the original glyph ink boxes and spacing. This
is an intentional presentation-only font substitution for that branch; it is
not a claim that a vector version of the original bitmap artwork was recovered.
The underlying original text, hit targets and line layout remain unchanged.
The original-font branch retains its own curves rather than using this fallback.

Euro money prefixes now display as `€` when the selected original currency symbol
is `E`. Both font paths use a Core Text euro outline fitted to the original E ink
box; guest strings, advances, currency conversion and saved data stay unchanged.
The substitution recognizes an E prefix followed by an amount (including spaces,
`|` and negative signs), and leaves ordinary words and other currencies alone.

Lines, filled rectangles and circular controls use Quartz paths. CopyBits carries
the host display list alongside the unchanged original pixels, respecting clips,
nonzero port origins and overlapping copies. Original saved-under dialogs,
startup fades, grayscale and modal dimming retain the vector layer. Saved image
objects are checked against their original dimensions, pixel pointer and bytes
before reuse: the game can overwrite an object without freeing it. A stale host
copy must be discarded, or text from a prior screen would reappear in Save.

The generator pins each observation instruction to a digest of the private
original export. Tests verify hooks are at destination labels (including same-page
calls), preserve original instructions and reject altered observation points.
These are presentation observations, not additions to the semantic manifest.

Native menu callbacks query `NSEvent.isARepeat` only for keyboard events. AppKit
raises an exception for this property on mouse events, which explained why the
user's Game-menu clicks failed while keyboard shortcuts worked. Both menu paths
are covered by a real `NSEventTypeLeftMouseUp` regression. Host shortcuts consume
both key-down and matching key-up, even if Command is released first.
Accepted commands also clear the preceding original character and hardware-key
fields after validation. The original file handler can consume Return while
leaving hardware code 36, which would immediately end the next filename editor
at `0x1071b70c`. Rejected commands retain both fields, and subsequent queued
keyboard events are preserved. A fresh Load followed immediately by Command-S
and the first typed letter reproduces the regression and verifies the correction.

## Preference and isolation

`Presentation.plist` (in `~/Library/Application Support/CM 01-02 Native/`, next to Runtime) keeps the window frame
outside full screen and whether the game was in full screen (Version 2: `Frame`, `FullScreen`), written shortly after
each change. A frame that is corrupt, smaller than 800x600 content or not inside a screen's usable area falls back to
the default. A Version 1 file (an old `InterfaceScale`) is ignored.

No calendar, RNG, match, scheduler, serialization, background selector or semantic
replacement was added or changed. The manifest remains 37 entries: 34 Date and
three RNG. The original asymmetric leap-year difference contract is retained.
The previously waived long Date campaign is not reopened or represented as passed.

## Live presentation and input evidence

Private evidence is under `.local/presentation-commands`; screenshots, run logs,
saves and proprietary inputs are excluded from Git. The pre-change installed app
was copied to a fresh private reference before any replacement. Its source bitmap
captures are not treated as physical presentation evidence.

The external MSI display was observed at 2560×1440 AppKit points, backing 1×,
usable AppKit frame `(0,67,2560,1343)`. At 200%, the game window was 1600×1200
pixels. Native startup, career, Options, modal dimming, Save and cancellation were
observed. The reused-image defect was reproduced in candidate 04 and absent in 05.
The user accepted the native text/control result on October 5.

After the external monitor was disconnected, candidate 05 recovered its stored
200% choice to Fit on the built-in Retina display without rewriting the preference.
The built-in display is 1800×1169 AppKit points, usable frame
`(0,67,1800,1063)` in AppKit coordinates, backing 2×. Actual window captures of
the native drawing layer show:

| Effective choice | Window size in AppKit points | Screenshot pixels |
| --- | --- | --- |
| 100% | 800×600 | 1600×1200 |
| 125% | 1000×750 | 2000×1500 |
| Fit | approximately 1418×1063 | 2836×2126 |

The 200% option is disabled when it cannot fit. The scene stays proportional and
its current date/phase survives scale changes. The original Futurista preference
is retained. Live evidence covers these two displays and recovery after removal;
other screen arrangements remain covered by geometry tests rather than live proof.

The user directly confirmed physical clicks and legibility. CUA's production
pointer check remains distinct: its synthetic click can disagree with the actual
desktop pointer position. Bitmap-navigation evidence therefore uses an explicitly
signed event-pointer variant of the same source, sharing one canonical private
Runtime with only one game process active. This exercised profile and contract
tabs, manager dropdowns, squad and club calendar. Central commands use native
menus/shortcuts without the Validation coordinate helper. Neither synthetic
navigation nor a queued command is presented as physical-click proof.

## Final keyboard and persistence acceptance

Candidate `presentation-native-text-10` uses the production pointer path and the
final command-key correction. A fresh Command-O Load of the preferred reference,
Return confirmations, immediate Command-S and a typed `X` verified that the new
Save editor keeps focus. This regression was cancelled without overwriting the
reference. Menu Save had separately completed original serialization in candidate
06, creating `Native-UI-Verified.sav`.

In candidate 10, one Game > Continue Game selection moved from the Brazil U21
news to Iranildo's news without changing September 4 NTE. Command-S opened the
original filename editor; End/Backspace and typing selected the new private name
`Native-Final`. Two Return confirmations completed original serialization and
the successful temporary-file rename. `Native-Final.sav` is 34,877,925 bytes,
SHA-256 `4d269a00a1ff45825819e93b9aa54d9878eef9b069a363e3e0998898d9b090e8`.
Command-Q and the original confirmation exited normally; process absence was
verified before reopening the same signed candidate. Its 125% preference returned.
Command-O and the typed filename loaded the new save, restoring September 4 NTE,
Victor Moraes and the next unread news. Game > Game Options opened the original
dialog and Command-[ cancelled. The process then exited normally again.

Before the final Save, `presentation-native-fields-11` reloaded the unchanged
reference using the same source binary and recorded these fields:

- September 4, 2002 NTE; Victor Moraes / Cruzeiro.
- Goias 0:3 on August 31; pending Coritiba, Santos and Colo Colo on September 6, 8
  and 11; Brazil 5:1 Uruguay in Alex's news.
- Luisao: born February 13, 1981, age 21, one cap, condition 85%, form 7-9-8-6-8,
  morale Bom, official 26(4), one goal, two assists, average 7.20; noncompetitive
  two appearances, average 7.50.
- Full-time contract, BRL 8,750/week, start N/D, linked, expires December 24, 2004,
  squad rotation, no bonuses or clauses.

After the final lifecycle, the same fields variant loaded `Native-Final` and
verified date/phase, manager/club, results/fixtures, birth/age/caps, condition/form,
statistics and contract. Morale was Muito Bom rather than the initial Bom. A
directed control loaded the unchanged reference again, invoked one Continue and
observed Muito Bom before any Save, matching the post-load value. The initial
pre-Continue observation is therefore not reported as an unchanged morale value.
Both comparison runs exited without saving. Screenshots and compact field records
are retained separately from the production-pointer lifecycle evidence.

The earlier scale-only build had already completed two keyboard persistence
cycles, but those are historical evidence, not a substitute for native-drawing
acceptance. The user later played its private career to September 6; that changed
save has been preserved. The current candidate starts from a separate copy of the
unchanged September 4 reference, SHA-256
`44dd1f372cf9f568f63b1f2e5942c5a68f357cb816b1b2c9b58941c32580e4a3`.
The immutable LFS reference remains SHA-256
`82c504f46ce54a723137dbf42c005d458a4d7b18a9abab4c9f92627aa94f08fb`.

## Automated checks and preservation

The final isolated run passed **44/44 CTest in 65.84 seconds**. A preceding run
made while driving the live game failed the UI fixture's empty-queue assertion;
that fixture passed alone, then the full suite passed with the game closed.
The final command-key tests verify that accepted input clears the previous Return,
rejected input preserves it, and the original picker consumes one selected control.

`native_vector_drawing` compares actual original raster execution with and without
observation: original pixels, registers and instruction counts match. It covers
same-value repaint occlusion, CopyBits clips/nonzero origins, saved-under restore,
reused-image invalidation, fades/dimming, original quadratic paths and newly
resolved antialiasing at 1×/2×/4×. Focused UBSAN passed for the observer, vector
rasterizer and checks; linked existing engine libraries were not instrumented.

Python discovery ran 42 tests with four optional skips. All four groups were then
run explicitly and passed: 5 control-cursor, 6 match presentation, 7 unsigned-division and 5 local-temporary tests, including all 1,953,157 original instructions
and 6,437,244 operations. The generator retained 37 semantic replacements, 1,922
pages and zero missing instructions. No new oracle or decompiler export was made.

Presentation/input checks cover negative origins, overlays, half-open bounds,
margins, Retina independence, constrained displays, checked menu state, repeated
menus, preference reopening/corruption/isolation, immutable original bitmap
capture, stale/modal/duplicate refusal, keyboard/menu parity and actual mouse
menu events. `cm-menu-checks` separately verified five original menus and 30 item
texts. The previously waived long Date campaign remains waived, not passed.

The final preinstall and postinstall preservation receipts passed: 809 personal Game files,
five Runtime files and 44 Runs files retain their content, resource forks,
extended attributes, modes, mtime and flags. All 664 protected private identities
and the previous installed reference's full inventory match. All 648 protected
private metadata records also match. Ten pending handoff
prompts remain excluded. Historical references, unique saves and fixtures are
retained; candidates share a canonical Runtime to avoid multiplying saves.

## Installation and publication

`tools/install_native.py` ran once on October 5, 2026, from
15:12:03.710 to 15:12:04.460 UTC (12:12 local time). It verified the existing game
data and replaced the app. The installed executable is ARM64 and its plist has
no validation keys or diagnostic environment. All four bundled original payloads
match `.local/recomp-input`. Personal Game/Runtime/Runs were not launched or edited;
no production presentation preference was created by validation.

| Artifact | Executable SHA-256 |
| --- | --- |
| Final source and installed app | `e6907400e9aa29896c061af4144efa99d5141fe39f119a025830f5b72bb24c41` |
| Signed final candidate 10 | `645402b3ced753b25bbc45202dcddb580a7b81da81949d14a40ca06e39628247` |
| Signed event-pointer field variant 11 | `055f35451f00d0549fbcce3f04cb2e45df7d0041d5bfc822cd703c4652672e01` |
| Previous installed app, retained private reference | `1b84152cc5ddad11d43fa2b3fc7c0293b20d2dcf0a8008ee0750843867a0d9b6` |

A short postinstall check used a signed copy of the installed bundle with only
private runtime/bundle isolation and the production pointer path. It exposed no
Validation menu. Game command availability, menu Options/keyboard Cancel,
125% to 100% scale change and keyboard Load/Cancel all worked. It exited normally;
the installed executable remained unchanged. This private clone's signed hash is
`9f015269dda15c2456c66c7512f8c8198477d14f7cbe4925233e0b2728ec7078`.

Signing private bundle identities changes executable hashes; those are not
confused with the unchanged source/installed identity. Repository delivery excludes
private evidence, original payloads, saves and the ten pending handoff prompts.
