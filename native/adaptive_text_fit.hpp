// Invariant 5 of the New Screens checker (docs/new-screens-framework.md, section 4): no label is clipped by the layout.
//
// A control's label is drawn by GUIO's draw (0x10725ec0, at 0x107266e0) through the text box 0x1076e160 into the control's
// own rectangle (+0x10..+0x1c) with the style at +0x3c and the font number at +0x6e; flag 0x400 skips it, flag 0x800 ends
// the text at its first 0x01 byte, a font number of -1 draws nothing. The text box does not wrap: on each line (the text
// between newlines, characters below 0x20 skipped) the first character that makes the line wider than right - left + 1
// cuts it and the rest of the line is lost. Lines go a font height apart, centred in the box unless style bit 2.
//
// The hook runs after every layout pass of every check (layout_observer, null in the game), reads each drawn label and
// measures its lines with the game's own text width 0x1076d1e0 and font height 0x1076d470 inside a GuiGuestScope (registers
// and the stack below the caller restored; at the font level the outline fonts' glyph cache may gain entries, which no
// check compares). A label is cut when a line is wider than its box, or overflows it when its lines are taller than the box.
// The original cuts some labels itself (narrow columns, and table rows of 20 px under a 21 px font), and a taller canvas
// shows rows the classic one did not, so the reference is the cell, not the text: the smallest box of the label's screen
// (builder, grid count: one builder makes the club screen's five sections), grid, grid's column count and column at
// 800x600. A label that would fit that box must fit its box after the layout, in width and in height (2 px of overhang
// allowed, as the original's tables have). A label whose cell the check never showed at 800x600 is counted, not judged.
//
// The cells get their rectangles when AutoGrid publishes (0x10714110, after its measure 0x10714630); the hook publishes
// every grid, reads, and puts the display table back. Publishing allocates a few blocks each pass that the restored table
// no longer points at: a small leak in the checker only (the game's object storage sub-allocates, so the heap's books
// cannot be rolled back with the table). The audit's instructions do not count against the check's budget.
#include "screen_layout.hpp"
#include "gui_guest_scope.hpp"
#include <map>
#include <set>

namespace text_fit {
// Known findings (TASKS.md, "Text-fit findings"): reported on every run, not failed, until their layouts are fixed. Each is
// a screen (builder), a grid (-2: any), a column (-1: any) and a text prefix ("": any).
struct Known { std::uint32_t builder; int owner; int column; const char* prefix; const char* why; };
inline constexpr Known known_findings[] = {
    {0x102cea30, 6, 1, "", "news inbox: the subject column is 519 px at 800x600, 369-387 at 1280x900"},
    {0x1031af20, 29, 7, "", "search: a club column 1 px short at 1280x900 (\"Milan\" loses its last letter)"},
    {0x10096c60, 4, 2, "", "contract: the bonus label column 10 px short at 801x601"},
    // One finding: the negotiation dialogs' rows (the loan terms, the confirmations) are 17-18 px under font 3's 21 px lines
    // at 600 px heights (801x601, 1440x600); 20 at 800x600.
    {0x1042ca40, -2, -1, "", "negotiation dialogs: rows of 17-18 px under font 3's 21 px lines at 600 px heights"},
    {0x1009dc00, -2, -1, "", "negotiation dialogs: rows of 17-18 px under font 3's 21 px lines at 600 px heights"},
    {0x1041eb10, -2, -1, "", "negotiation dialogs: rows of 17-18 px under font 3's 21 px lines at 600 px heights"},
    {0x1042efa0, -2, -1, "", "negotiation dialogs: rows of 17-18 px under font 3's 21 px lines at 600 px heights"},
    {0x1001e2b0, 25, 0, "  Manuten", "club information: the facilities column 5 px short at 800x900"},
    {0x1001e2b0, 25, 0, "Mineir", "next match: rich-text link spans keep the builder's widths (21, 51 px; the layout moves them "
                                  "only); not shown at 800x600, so not proved the original's"},
};

struct Key {
    // One builder can make several screens (the club screen's five sections): the grid count and the owner's column count
    // tell them apart.
    std::uint32_t builder; unsigned grids; int owner; unsigned columns; std::uint32_t column;
    auto operator<=>(const Key&) const = default;
};
struct Room { int width, height; };
struct Audit {
    std::map<Key, Room> classic;                      // at 800x600: the cell's smallest box
    std::map<std::pair<int, std::string>, int> widths;
    std::map<int, int> heights;
    std::vector<std::string> failures;
    std::set<const Known*> known_seen;
    std::set<std::pair<int, int>> canvases;
    unsigned passes = 0, classic_passes = 0, labels = 0, cut_by_original = 0, unreferenced = 0;
};
inline Audit audit;

inline std::string hex(std::uint32_t v) { char b[16]; std::snprintf(b, sizeof b, "0x%08x", v); return b; }

// The guest's text width and font height for a font number, each asked once per (font, line).
inline int measure_width(cm::aot::guest::Cpu& c, int font, const std::string& line, std::uint32_t scratch) {
    const auto key = std::make_pair(font, line);
    if (const auto found = audit.widths.find(key); found != audit.widths.end()) return found->second;
    for (std::size_t k = 0; k < line.size(); ++k) c.put8(scratch + std::uint32_t(k), std::uint8_t(line[k]));
    c.put8(scratch + std::uint32_t(line.size()), 0);
    c.set(3, std::uint32_t(font)); c.set(4, scratch);
    c.call(0x1076d1e0, 0xfffffff0);
    const int width = std::int16_t(c.r(3) & 0xffff);
    audit.widths.emplace(key, width);
    return width;
}
inline int measure_height(cm::aot::guest::Cpu& c, int font) {
    if (const auto found = audit.heights.find(font); found != audit.heights.end()) return found->second;
    c.set(3, std::uint32_t(font)); c.call(0x1076d470, 0xfffffff0);
    const int height = std::int32_t(c.r(3));
    audit.heights.emplace(font, height);
    return height;
}

inline void observe_pass(cm::aot::State& s, std::uint32_t display, std::uint32_t builder) {
    using namespace cm::aot;
    guest::Cpu c(s);
    const auto canvas = gui_canvas(s);
    const bool classic = canvas == GuiCanvas{800, 600};
    GuiGuestScope preserve(s);
    const auto sp = c.sp();
    c.set(1, sp - 0x1000);
    const auto scratch = sp - 0xc00;                  // above the callees' frames, below the caller's
    ++audit.passes; audit.classic_passes += classic; audit.canvases.insert({canvas.width, canvas.height});
    // The cells get their rectangles from AutoGrid when it draws (at 800x600 no layout has run it yet): measure and publish
    // every grid as the draw does, read the labels, and put the display table back as it was.
    const auto saved = s.memory.copy_out(display, 0x12a950);
    struct Restore {
        State& s; std::uint32_t display; const std::vector<std::uint8_t>& bytes;
        std::uint64_t budget = s.budget, executed = s.executed;   // the audit's instructions are not the check's
        ~Restore() { s.budget = budget + (s.executed - executed); s.memory.copy_in(display, bytes); }
    } restore{s, display, saved};
    s.budget = s.executed + 4000000000ull;
    for (unsigned k = 0, grids = std::min<unsigned>(250, c.u16(display + 0x129da4)); k < grids; ++k) {
        const auto grid = display + 4 + k * 0xbf0;
        c.set(3, grid); c.call(0x10714630, 0xfffffff0);
        c.set(3, grid); c.set(4, 0); c.call(0x10714110, 0xfffffff0);
    }
    // The mutant (CM_TEXT_FIT_MUTANT=1, its own test): after the layout, every cell a third of its width; it must be refused.
    if (!classic && std::getenv("CM_TEXT_FIT_MUTANT") != nullptr)
        for (unsigned i = 0, count = std::min<unsigned>(1200, c.u16(display + 0x129da6)); i < count; ++i) {
            const auto at = display + 0xba864 + i * 0x17c;
            if (c.i16(at + 0x72) >= 0) c.put32(at + 0x18, c.i32(at + 0x10) + (c.i32(at + 0x18) - c.i32(at + 0x10)) / 3);
        }
    for (unsigned i = 0, count = std::min<unsigned>(1200, c.u16(display + 0x129da6)); i < count; ++i) {
        const auto at = display + 0xba864 + i * 0x17c;
        const auto flags = c.u32(at + 0xc);
        const int font = c.i16(at + 0x6e);
        const ScreenRect box{c.i32(at + 0x10), c.i32(at + 0x14), c.i32(at + 0x18), c.i32(at + 0x1c)};
        if ((flags & 0x400) || font < 0 || box.right <= box.left || box.bottom <= box.top) continue;
        std::string text;
        for (unsigned k = 0; k < 0x100; ++k) {
            const auto ch = c.u8(at + 0x78 + k);
            if (!ch || ((flags & 0x800) && ch == 1)) break;
            text.push_back(char(ch));
        }
        const auto style = c.u32(at + 0x3c);
        std::vector<std::string> lines(1);
        for (std::size_t k = 0; k < text.size(); ++k) {
            const auto ch = std::uint8_t(text[k]);
            if (ch == '\n') { if (k + 1 < text.size()) lines.emplace_back(); continue; }
            if (ch >= 0x20) lines.back().push_back((style & 0x80) ? '*' : char(ch));
        }
        bool any = false;
        for (const auto& line : lines) any |= !line.empty();
        if (!any) continue;
        const Room room{box.right - box.left + 1, box.bottom - box.top + 1};
        std::string widest; int widest_width = 0;
        for (const auto& line : lines) {
            const int width = measure_width(c, font, line, scratch);
            if (width > widest_width) { widest_width = width; widest = line; }
        }
        const int needed = int(lines.size()) * measure_height(c, font);
        const int owner = c.i16(at + 0x72);
        const unsigned grids = c.u16(display + 0x129da4);
        const unsigned columns = owner >= 0 && unsigned(owner) < grids ? c.u8(display + 4 + unsigned(owner) * 0xbf0 + 0xbb0) : 0;
        const Key key{builder, grids, owner, columns, c.u32(at + 0x20)};
        ++audit.labels;
        if (std::getenv("CM_TEXT_FIT_TRACE") != nullptr) std::cerr << "fit " << hex(builder) << ' ' << canvas.width << 'x' << canvas.height << " i" << i << " g" << key.owner << " c" << key.column << " f" << font << " box " << box.left << ',' << box.top << ',' << box.right << ',' << box.bottom << " w" << widest_width << " h" << needed  << " " << text << '\n';
        if (classic) {
            auto [entry, inserted] = audit.classic.try_emplace(key, room);
            entry->second.width = std::min(entry->second.width, room.width);
            entry->second.height = std::min(entry->second.height, room.height);
            if (widest_width > room.width || needed > room.height) ++audit.cut_by_original;
            continue;
        }
        // The reference: the label's cell at 800x600. A label without one (a row only a taller canvas shows in a cell the
        // check never showed there, a screen not built at 800x600) is counted, not judged.
        const auto reference = audit.classic.find(key);
        const bool known = reference != audit.classic.end();
        const Room expected = known ? reference->second : Room{};
        audit.unreferenced += !known;
        const bool cut = known && widest_width > room.width && widest_width <= expected.width;
        // The text box does not clip vertically, and the original hangs a line a pixel over its row in its own tables (font 3's
        // 21 px in 20 px rows, font 2's 18 in 17): only lines taller than the box by more than that overhang overflow it.
        constexpr int overhang = 2;
        const bool overflow = known && needed > room.height + overhang && needed <= expected.height + overhang;
        if (!cut && !overflow) continue;
        const Known* listed = nullptr;
        for (const auto& item : known_findings)
            if (item.builder == builder && (item.owner == -2 || item.owner == key.owner) && (item.column < 0 || std::uint32_t(item.column) == key.column) &&
                text.starts_with(item.prefix)) { listed = &item; break; }
        if (listed) { audit.known_seen.insert(listed); continue; }
        if (audit.failures.size() < 40) {
            audit.failures.push_back(
                "screen " + hex(builder) + " at " + std::to_string(canvas.width) + "x" + std::to_string(canvas.height) +
                ", control " + std::to_string(i) + " (grid " + std::to_string(key.owner) + ", column " + std::to_string(key.column) +
                ", font " + std::to_string(font) + ") \"" + widest + "\": " +
                (cut ? std::to_string(widest_width) + " px wide in a " + std::to_string(room.width) + " px box"
                     : std::to_string(needed) + " px of lines in a " + std::to_string(room.height) + " px box") +
                " (its cell at 800x600 was " + std::to_string(expected.width) + "x" + std::to_string(expected.height) + ")");
        } else if (audit.failures.size() == 40) audit.failures.push_back("...");
    }
}

// A guest fault in the audit's own calls is reported as the audit's, not as the layout's.
inline void observe(cm::aot::State& s, std::uint32_t display, std::uint32_t builder) {
    try { observe_pass(s, display, builder); }
    catch (const std::exception& e) {
        throw std::runtime_error(std::string("text fit (after the layout of ") + hex(builder) + "): " + e.what());
    }
}
// CM_TEXT_FIT=0 runs a check without the audit.
inline void install() {
    if (const char* value = std::getenv("CM_TEXT_FIT"); value && std::string_view(value) == "0") return;
    cm::aot::layout_observer = &observe;
}
// Called once the check has run: throws with the labels the layout cut.
inline void report() {
    if (!audit.passes) return;
    std::cout << "text fit: " << audit.labels << " labels in " << audit.passes << " layout passes (" << audit.classic_passes
              << " at 800x600) at " << audit.canvases.size() << " canvases; " << audit.cut_by_original
              << " cut by the original at 800x600; " << audit.unreferenced << " with no 800x600 cell (not judged); "
              << audit.failures.size() << " cut or overflowing only after the layout" << std::endl;
    std::set<std::string> reasons;
    for (const auto* item : audit.known_seen) reasons.insert(item->why);
    for (const auto& why : reasons) std::cout << "text fit, known: " << why << std::endl;
    if (audit.failures.empty()) return;
    std::string message = "Labels the layout cuts:";
    for (const auto& line : audit.failures) message += "\n  " + line;
    throw std::runtime_error(message);
}
}
