#include "club_squad_screen.hpp"
#include "club_squad_binding.hpp"
#include "adaptive_gui.hpp"
#include "injury_unit_status_detail.hpp"
#include <algorithm>
#include <vector>

namespace cm::aot {
namespace {
using namespace ui::squad;
using Word = std::uint32_t;

int width(guest::Cpu& c, Address at, int font = 1) {
    c.set({{3, Word(font)}, {4, at}});
    c.call(0x1076d1e0, 0xfffffff0);
    return std::int16_t(c.r(3));
}

void set_label(guest::Cpu& c, Address at, std::string_view value) {
    const unsigned n = std::min<std::size_t>(value.size(), 254);
    for (unsigned i = 0; i < n; ++i) c.put8(at + i, std::uint8_t(value[i]));
    c.put8(at + n, 0);
}

int fit(guest::Cpu& c, Address string, int room, int preferred) {
    while (preferred > 1 && width(c, string, preferred) > room) --preferred;
    return preferred;
}

int label_width(guest::Cpu& c, const std::string& value, int font) {
    set_label(c, c.sp() + 0x100, value);
    return width(c, c.sp() + 0x100, font);
}

// Text measurement uses the game's active fonts. Isolate scratch
// registers and text buffers even if the requested layout cannot fit.
void measure(const Page& p, Binding& b) {
    auto& c = p.c;
    GuiGuestScope scope(c.s);
    c.set(1, c.sp() - 0x400);
    if (b.shortcut.action) b.spec.shortcut_text = label_width(c, b.shortcut.label, 1);
    for (unsigned i = 0; i < b.spec.filters; ++i) b.spec.filter_text[i] = label_width(c, b.filters[i].label, 1);
    // The original yellow title now includes the squad count.
    const auto count = " (" + std::to_string(b.spec.players) + ")";
    b.title_text += count;
    b.short_title += count;
    b.spec.title_text = label_width(c, b.title_text, 3) + 12;
    for (unsigned group = 0; group < b.menus.size(); ++group) {
        if (!b.menus[group]) continue;
        p.cells(b.menus[group], [&](Address at) {
            const auto caption_text = menu_caption(p, b, at, group);
            b.spec.menu_text[group] =
                std::max(b.spec.menu_text[group], label_width(c, caption_text, 1) + (p.action(at) ? 12 : 23));
        });
    }
    if (p.split()) return;
    for (const auto area : {b.header, p.body()})
        p.cells(area, [&](Address at) {
            const auto col = c.u32(at + 0x20);
            auto& pixels = b.spec.detail_text[col];
            if (col == 2)
                pixels = 155;
            else if (col == 0 || col == 1)
                pixels = 32;
            else if (c.u8(at + 0x78))
                pixels = std::max(pixels, width(c, at + 0x78, 1) + 4);
        });
}

// Leave the builder's controls in their own colours. Additional controls
// use the displayed club tab and menu, plus the data inks CLUB_SCREENS
// uses for a secondary field and the condition percentage.
struct Face {
    Word text, font = 1, paper = 0, style = 1;
};

struct Palette {
    Word text, highlight, data, condition, menu, tab;
    Palette(const Page& p, const Binding& b) {
        const auto& c = p.c;
        const auto view = p.cell(b.menus[0], 0);
        text = c.u16(view + 0x70);
        highlight = c.u16(b.title + 0x70);
        data = c.u16(c.toc(-0x7bd8));
        condition = c.u16(c.toc(-0x7bf4));
        menu = c.u16(view + 0x6a);
        tab = b.tab ? c.u16(b.tab + 0x6a) : menu;
    }
    Face button() const { return {text, 1, menu, 0x30}; }
    Face filter(bool active) const { return {active ? highlight : text, 1, tab, active ? 0x830u : 0x30u}; }
};

Address add(const Page& p, ScreenRect box, const Command& item, Face face, int grid = -1, unsigned col = 0,
            unsigned row = 0) {
    auto& c = p.c;
    const auto buffer = c.sp() + 0x100;
    set_label(c, buffer, item.label);
    Word off = 0x38;
    for (auto v : {face.style, face.paper, face.paper, 12u, face.font, face.text, buffer, 0u, item.action, item.value,
                   Word(grid)}) {
        c.put32(c.sp() + off, v);
        off += 4;
    }
    c.set({{3, p.display},
           {4, item.action ? 2u : 1u},
           {5, Word(box.left)},
           {6, Word(box.top)},
           {7, Word(box.right)},
           {8, Word(box.bottom)},
           {9, col},
           {10, row}});
    c.call(0x10719740, 0xfffffff0);
    return p.control(c.r(3));
}

void across(guest::Cpu& c, Address at, ScreenRect box) {
    c.put32(at + 0x28, box.left);
    c.put32(at + 0x2c, box.right);
}

// The split view asks DATABASE for layout 4 ("Surname, F"). Use
// layout 1 like the selection view when there is room. Keep any suffix
// the club builder added, and never expand a nickname on our own.
void expand_name(guest::Cpu& c, Address at, Address staff, int room) {
    const auto old = cell_text(c, at + 0x78);
    if (old.find(',') == std::string::npos) return;
    const auto formatted = [&](unsigned mode) {
        const auto buffer = c.sp() + 0x100;
        c.set({{3, staff}, {4, buffer}, {5, 255}, {6, mode}});
        c.call(0x100caeb0, 0xfffffff0);
        return cell_text(c, buffer);
    };
    const auto brief = formatted(4);
    if (brief.empty() || !old.starts_with(brief)) return;
    auto full = formatted(1);
    if (full.empty() || full == brief) return;
    full.append(old, brief.size());
    if (full.size() <= 254 && label_width(c, full, 2) <= room) set_label(c, at + 0x78, full);
}

// The position formatter can raise a rating on otherwise empty records.
// Give it a private record, text buffer and work space below the caller.
std::string position_text(guest::Cpu& c, Address player) {
    if (!player) return "-";
    const auto record = c.sp() + 0x200, buffer = c.sp() + 0x100;
    for (unsigned i = 0; i < 0x1b; ++i) c.put8(record + i, c.u8(player + i));
    c.set({{3, record}, {4, buffer}, {5, 255}, {6, 1}});
    c.call(0x100cc4a0, 0xfffffff0);
    return cell_text(c, buffer);
}

// CLUB_SCREENS asks for an injury stage for every displayed person.
// The percentage routine can otherwise run a daily update. Only use
// the already initialized, current row that the builder has prepared.
std::string current_condition(guest::Cpu& c, Address staff) {
    using namespace injury_unit;
    const auto index = c.i32(staff);
    if (index < 0) return "-";
    // 0x101878d0 returns 100 for temporary players outside the status table.
    if (index >= c.i32(c.toc(toc::people_count))) return "100%";
    const auto medical = c.u32(c.toc(-0x7ba0));
    if (!medical || !c.u32(medical + manager::status_rows)) return "-";
    const auto row = status_row(c, medical, staff);
    if (c.u32(row) != c.u32(c.toc(toc::today))) return "-";
    namespace guards = status_detail::statics;
    for (const auto offset : {guards::init_a, guards::init_b, guards::init_c, guards::init_d, guards::init_cache})
        if (!c.u8(c.r(2) + offset)) return "-";
    if (c.u32(row + status::injury) != no_injury) {
        c.set({{3, medical}, {4, staff}});
        c.call(0x10187680, 0xfffffff0);
        if (std::int8_t(c.r(3)) == 2) return "-";
    }
    c.set({{3, medical}, {4, staff}, {5, 1}});
    c.call(0x101878d0, 0xfffffff0);
    return std::to_string(std::int16_t(c.r(3))) + "%";
}

std::string detail(guest::Cpu& c, Address staff, Word key) {
    switch (key) {
    case position:
        return position_text(c, c.u32(staff + 0x14));
    case age:
        return std::to_string(c.i8(staff + 0x5d));
    case nationality: {
        const auto nation = c.u32(staff + 0xc);
        if (!nation) return "-";
        return cell_text(c, nation + 0xa4, 3);
    }
    case condition:
        return current_condition(c, staff);
    default:
        return {};
    }
}

// DISPLAY draws these arrows in its symbol font from the control flags.
// Numeric columns start descending. Lineup order and text start ascending.
void heading(const Page& p, const Palette& palette, Address at, int room, bool active) {
    auto& c = p.c;
    if (c.u32(at + 0x3c) == 1) {
        const auto padded = "  " + cell_text(c, at + 0x78);
        if (label_width(c, padded, 1) <= room - 3) set_label(c, at + 0x78, padded);
    }
    if (!active) return;
    c.put32(at + 0x38, c.u32(at + 0x38) | 0x800);
    c.put16(at + 0x6a, palette.tab);
    c.put16(at + 0x6c, palette.tab);
    c.put16(at + 0x70, palette.highlight);
    if (width(c, at + 0x78) + 22 > room) return;
    const auto action = p.action(at), key = p.value(at);
    const bool high_first =
        action == 13 || action == 14 || (key >= 0x80 && key != 0x1000 && key != nationality && key != 0x40000);
    const bool descending = high_first != ((p.setting(8) & reverse) != 0);
    c.put32(at + 0xc, (c.u32(at + 0xc) & ~0x60000u) | (descending ? 0x40000 : 0x20000));
}

constexpr int name_gutter = 7;
void fold(const Page& p, const Binding& b, const Plan& plan, const Palette& palette) {
    auto& c = p.c;
    const auto area = p.body();
    const auto fields = b.spec.fields;
    c.put8(area + 0xbb0, fields);
    for (unsigned col = 0; col < fields; ++col) {
        const auto box = plan.fields[col];
        c.put8(area + 0xbb2 + col, std::max(1, box.width() / 8));
        const auto& header = b.headers[col];
        const auto at = add(p, box, header, palette.button());
        if (col == 2) c.put32(at + 0x3c, 1);
        heading(p, palette, at, box.width(), header.active);
    }
    // Rebuild only AutoGrid's display order. Original indices (including
    // every player, status, slot and transfer link) keep their meanings.
    // The position formatter also uses the game's global word buffer.
    // Preserve it once around the whole table, including exceptional exits.
    struct Restore {
        guest::Cpu& cpu;
        Address address;
        std::vector<std::uint8_t> saved;
        ~Restore() {
            if (!saved.empty()) cpu.s.memory.copy_in(address, saved);
        }
    };
    const auto scratch = c.toc(-0x7bb8);
    Restore restore{c, scratch, {}};
    if (b.criterion != 3 && b.spec.players) restore.saved = c.s.memory.copy_out(scratch, 256);
    std::vector<unsigned> order;
    order.reserve(b.spec.players * fields);
    for (unsigned row = 0; row < b.players.size(); ++row) {
        const auto& data = b.players[row];
        for (unsigned col = 0; col < fields; ++col) {
            const auto box = plan.fields[col];
            Address at;
            if (col < 3 || col == b.criterion) {
                const unsigned index = data.original[col < 3 ? col : 3];
                if (!index) continue;
                at = p.control(index - 1);
                if (col == 2) expand_name(c, at, data.staff, box.width() - name_gutter - 2);
                c.put32(at + 0x20, col);
                c.put32(at + 0x24, row);
            } else {
                const auto value = detail(c, data.staff, b.headers[col].value);
                const auto ink = col == 6 ? palette.condition : palette.data;
                at = add(p, {}, Command{0, 0, value}, {ink, 2}, p.setting(11), col, row);
            }
            order.push_back((at - p.control(0)) / GuestScreen::control_size);
        }
    }
    for (unsigned i = 0; i < order.size(); ++i) c.put16(area + 0x212 + 2 * i, order[i]);
}

void commit(const Page& p, const ui::Commit& edit, const Binding& b, const Plan& plan) {
    auto& c = p.c;
    const auto area = p.body();
    const auto players = b.spec.players;
    const Palette palette(p, b);
    const auto top = plan.title;
    const auto& caption = label_width(c, b.title_text, 1) <= top.width() - 4 ? b.title_text : b.short_title;
    set_label(c, b.title + 0x78,
              label_width(c, caption, 1) <= top.width() - 4 ? caption : "(" + std::to_string(players) + ")");
    c.put16(b.title + 0x6e, fit(c, b.title + 0x78, top.width() - 4, top.height() < 26 ? 2 : 3));
    edit.move(b.title, top);
    if (plan.switch_view.width()) add(p, plan.switch_view, b.shortcut, palette.button());

    for (unsigned i = 0; i < b.menus.size(); ++i) {
        if (!b.menus[i]) continue;
        const auto menu = b.menus[i];
        p.cells(menu, [&](Address at) {
            set_label(c, at + 0x78, menu_caption(p, b, at, i));
            if (p.size(menu) == 1) across(c, at, plan.menus[i]);
        });
        edit.grid(menu, plan.menus[i], true);
    }
    if (b.lineup) edit.grid(b.lineup, plan.lineup, true);

    if (p.split())
        fold(p, b, plan, palette);
    else {
        const auto frame = b.header - GuestScreen::grid_size;
        if (p.size(frame) == 0 && p.columns(frame) == 1 && c.u32(frame + 0x18) == 2)
            edit.grid(frame, {plan.list.left, plan.header.top, plan.list.right, plan.list.bottom});
        p.cells(b.header, [&](Address at) {
            const bool active = p.sorted_by(at);
            const auto col = c.u32(at + 0x20);
            set_label(c, at + 0x78, b.numbers && !col ? "#" : cell_text(c, at + 0x78));
            across(c, at, plan.fields[col]);
            heading(p, palette, at, plan.fields[col].width(), active);
        });
        edit.grid(b.header, plan.header);
    }
    p.cells(area, [&](Address at) {
        const auto col = c.u32(at + 0x20);
        const bool roomy = plan.list.width() >= 860;
        auto box = plan.fields[col];
        if (col == 2) box.left += name_gutter;
        across(c, at, box);
        if (col == 0 && b.numbers) set_label(c, at + 0x78, std::to_string(c.u32(at + 0x24) + 1));
        if (col == 0 && p.action(at) == 11 && !c.u8(at + 0x78)) set_label(c, at + 0x78, "+");
        if (col == 2)
            c.put16(at + 0x6e,
                    fit(c, at + 0x78, box.width() - 3, roomy && plan.list.height() >= int(plan.rows) * 24 ? 3 : 2));
        else if (col >= 3 && p.split()) {
            c.put32(at + 0x3c, 12);
            // Only a position or an optional sort field can outgrow the
            // minimum tracks. Avoid probing the font for every number.
            if (col == 3 || col == 7) c.put16(at + 0x6e, fit(c, at + 0x78, box.width() - 2, 2));
        }
    });
    const auto scroll = std::min(p.setting(10), players > plan.rows ? players - plan.rows : 0);
    c.put32(area + 0x1fc, scroll);
    c.put8(area + 0xbef, players > plan.rows);
    edit.rows(area, plan.list, plan.rows, players ? ui::Commit::UsedRows{0, players - 1} : edit.used_rows(area));
    if (!players) {
        auto empty = plan.list;
        empty.bottom = empty.top + 80;
        add(p, empty, {0, 0, b.empty}, {palette.highlight, 3});
    }
    for (unsigned i = 0; i < b.spec.filters; ++i) {
        const auto& filter = b.filters[i];
        add(p, plan.filters[i], filter, palette.filter(filter.active));
    }
}
} // namespace

bool layout_club_squad(State& s, Address display, GuiCanvas canvas) {
    guest::Cpu c(s);
    const auto manager = c.toc(-0x7bb0);
    if (!manager) return false;
    const auto history = c.u32(manager + 0x10);
    const Page page{{c, display}, history};
    if (!history || !display || canvas.original() || page.setting(4) != 1 || (page.setting(7) & ~0x40u) == 0x800)
        return false;
    Binding items;
    if (const auto problem = ui::squad::bind(page, items)) {
        ui::note_decline("club squad", problem);
        return false;
    }
    measure(page, items);
    const auto plan = arrange(canvas, items.spec);
    if (!plan.fits) {
        ui::note_decline("club squad", {"too small", "layout"});
        return false;
    }
    ui::Commit edit(s, c, page);
    commit(page, edit, items, plan);
    return true;
}
// A real resize can cross the 800x600 boundary. In the original
// overview one logical row contains two people. In the list it contains
// one. Only carry an identity inside this rebuild, never a saved row
// number, a guest pointer across events, or a second history setting.
unsigned visible_club_player(State& s, Address display, Address history) {
    guest::Cpu c(s);
    const Page p{{c, display}, history};
    if (!display || !history || p.setting(4) != 1 || (p.setting(7) & ~0x40u) == 0x800 ||
        p.setting(11) >= ui::grid_count(p))
        return 0;
    const auto area = p.body();
    if (!p.valid_cells(area, p.setting(11), ui::control_count(p))) return 0;
    const auto index = c.u16(area + 0xb76);
    if (index >= p.size(area)) return 0;
    // Use the row of the first published cell, as 0x107145b0 does.
    const int first = c.u8(area + 0xbef) ? c.i32(p.cell(area, index) + 0x24) : 0;
    for (unsigned i = 0; i < p.size(area); ++i) {
        const auto at = p.cell(area, i);
        if (c.i32(at + 0x24) == first && c.u32(at + 0x20) == 2 && p.profile(at)) return p.value(at);
    }
    return 0;
}

void restore_club_player(State& s, Address display, Address history, Address player) {
    guest::Cpu c(s);
    const Page p{{c, display}, history};
    if (!player || !display || !history || p.setting(4) != 1 || p.setting(11) >= ui::grid_count(p)) return;
    const auto area = p.body();
    if (!p.rows(area) || !p.size(area) || !p.valid_cells(area, p.setting(11), ui::control_count(p))) return;
    const auto last = c.u32(area + 0x14);
    if (last >= p.size(area) || last + 1 <= p.rows(area)) return;
    for (unsigned i = 0; i < p.size(area); ++i) {
        const auto at = p.cell(area, i);
        if (!p.profile(at) || p.value(at) != player) continue;
        const auto offset = std::min(c.u32(at + 0x24), last + 1 - p.rows(area));
        if (offset != c.u32(area + 0x1fc)) {
            ui::Commit edit(s, c, p);
            c.put32(area + 0x1fc, offset);
            // Measurement recomputes the first published index (+0xb76)
            // from the pending offset. Publishing alone uses the old one.
            edit.grid(area, p.rect(area));
        }
        return;
    }
}
} // namespace cm::aot
