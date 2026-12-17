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
    b.spec.title_text = label_width(c, b.title_text, 3) + 3;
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

Address add(const Page& p, ScreenRect box, const Command& item, Word colour, Word font = 1, int grid = -1,
            unsigned col = 0, unsigned row = 0) {
    auto& c = p.c;
    const auto buffer = c.sp() + 0x100;
    set_label(c, buffer, item.label);
    Word off = 0x38;
    for (auto v : {1u, 0u, 0u, 12u, font, colour, buffer, 0u, item.action, item.value, Word(grid)}) {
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

void style(guest::Cpu& c, Address at, Word colour, Word font = 1, Word alignment = 12) {
    c.put32(at + 0x38, 1);
    c.put32(at + 0x3c, alignment);
    c.put16(at + 0x6e, font);
    c.put16(at + 0x70, colour);
}

void across(guest::Cpu& c, Address at, ScreenRect box) {
    c.put32(at + 0x28, box.left);
    c.put32(at + 0x2c, box.right);
}

// A visual cue for the displayed percentage only. Do not query the
// medical manager a second time or turn a missing value into zero.
constexpr Word condition_colour(std::string_view label) {
    if (label.size() < 2 || label.size() > 4 || label.back() != '%') return ink::muted;
    label.remove_suffix(1);
    int percent = 0;
    for (char ch : label) {
        if (ch < '0' || ch > '9') return ink::muted;
        percent = percent * 10 + ch - '0';
    }
    if (percent > 100) return ink::muted;
    return percent >= 95 ? ink::mint : percent >= 80 ? ink::gold : rgb(255, 151, 147);
}
static_assert(condition_colour("-") == ink::muted && condition_colour("95%") == ink::mint &&
              condition_colour("90%") == ink::gold && condition_colour("79%") == rgb(255, 151, 147));

// The split view asks DATABASE for layout 4 ("Surname, F"). Use
// layout 1 like the selection view when there is room. Keep any suffix
// the club builder added, and never expand a nickname on our own.
void expand_name(guest::Cpu& c, Address at, Address staff, int room) {
    const auto old = cell_text(c, at + 0x78);
    if (room < 200 || old.find(',') == std::string::npos) return;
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

void fold(const Page& p, const Binding& b, const Plan& plan) {
    auto& c = p.c;
    const auto area = p.body();
    const auto fields = b.spec.fields;
    c.put8(area + 0xbb0, fields);
    for (unsigned col = 0; col < fields; ++col) {
        const auto box = plan.fields[col];
        c.put8(area + 0xbb2 + col, std::max(1, box.width() / 8));
        const auto& header = b.headers[col];
        const auto at = add(p, box, header, header.active ? ink::mint : ink::muted);
        if (col == 2) c.put32(at + 0x3c, 1);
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
                if (col == 2) expand_name(c, at, data.staff, box.width() - 2);
                c.put32(at + 0x20, col);
                c.put32(at + 0x24, row);
            } else {
                const auto value = detail(c, data.staff, b.headers[col].value);
                at = add(p, {}, Command{0, 0, value}, ink::text, 1, p.setting(11), col, row);
            }
            across(c, at, box);
            order.push_back((at - p.control(0)) / GuestScreen::control_size);
        }
    }
    for (unsigned i = 0; i < order.size(); ++i) c.put16(area + 0x212 + 2 * i, order[i]);
}

// Only the club's two tab strips and history buttons participate here.
// The title retains its club colours. Popup entries and the career menu
// have their own palettes and mouse states.
void navigation(const Page& p, GuiCanvas canvas) {
    auto& c = p.c;
    const ScreenLayout shell{canvas};
    for (unsigned i = 0, n = ui::grid_count(p); i < n; ++i) {
        const auto area = p.grid(i);
        if (p.parent(area) != -1 || p.rows(area) != 1) continue;
        const auto bounds = p.rect(area);
        if (bounds.left != shell.tabs_left() || (bounds.right != 790 && bounds.right != shell.tabs_right()) ||
            bounds.height() != 35)
            continue;
        const bool tabs = bounds.top == 80 || bounds.top == canvas.height - 90;
        if (tabs && !p.size(area) && p.columns(area) == 1) {
            c.put32(area + 0x18, 1);
            continue;
        }
        if (tabs ? p.columns(area) != 5 : (bounds.top != canvas.height - 45 || p.columns(area) != 2)) continue;
        p.cells(area, [&](Address at) {
            const bool active = p.action(at) == 2 && p.value(at) == 1;
            const bool enabled = (c.u32(at + 12) & 2) != 0;
            const auto paper = active    ? rgb(16, 68, 77)
                               : tabs    ? rgb(27, 47, 70)
                               : enabled ? rgb(34, 57, 84)
                                         : rgb(18, 34, 51);
            const auto colour = !enabled ? ink::dim : active ? ink::mint : bounds.top == 80 ? ink::text : ink::blue;
            c.put32(at + 0x38, 0x10);
            c.put16(at + 0x6a, paper);
            c.put16(at + 0x6c, paper);
            c.put16(at + 0x70, colour);
            if (tabs)
                c.put16(at + 0x6e, fit(c, at + 0x78, (shell.tabs_right() - shell.tabs_left()) / 5 - 20,
                                       canvas.width >= 980 ? 2 : 1));
            else {
                c.put32(at + 0x3c, 12); // the classic embossed shadow assumes a light button
                c.put16(at + 0x6e, 2);
            }
        });
    }
    const auto title = p.control(0);
    if (p.owner(title) == -1 && c.i32(title + 0x14) == 10 && c.i32(title + 0x1c) == 70 && !p.action(title))
        c.put32(title + 0x38, 0x10);
    for (unsigned i = 1, n = ui::control_count(p); i < n; ++i) {
        const auto at = p.control(i);
        if (p.owner(at) != -1 || c.i32(at + 0x14) != 15 || c.i32(at + 0x1c) != 35 || p.action(at)) continue;
        if (c.i32(at + 0x10) != 710 && c.i32(at + 0x10) != 105) continue;
        c.put32(at + 0x38, 0x10);
        c.put16(at + 0x6a, rgb(163, 199, 231));
        c.put16(at + 0x6c, rgb(163, 199, 231));
        c.put16(at + 0x70, ink::night);
    }
}

void commit(const Page& p, const ui::Commit& edit, const Binding& b, const Plan& plan, GuiCanvas canvas) {
    auto& c = p.c;
    const auto area = p.body();
    const auto players = b.spec.players;
    navigation(p, canvas);
    auto top = plan.title, count = plan.count;
    const auto& caption_text = label_width(c, b.title_text, 1) <= top.width() ? b.title_text : b.short_title;
    set_label(c, b.title + 0x78, label_width(c, caption_text, 1) <= top.width() ? caption_text : "");
    const auto font = fit(c, b.title + 0x78, top.width(), top.height() < 26 ? 2 : 3);
    style(c, b.title, ink::text, font, 1);
    top.right = top.left + std::min(top.width(), width(c, b.title + 0x78, font));
    edit.move(b.title, top);
    count.left = top.right + (top.width() ? ui::token::gap + 3 : 0);
    count.right = count.left + plan.count.width();
    add(p, count, Command{0, 0, std::to_string(players)}, ink::mint, top.height() < 26 ? 1 : 3);
    if (plan.switch_view.width()) add(p, plan.switch_view, b.shortcut, ink::blue);

    for (unsigned i = 0; i < b.menus.size(); ++i) {
        if (!b.menus[i]) continue;
        const auto menu = b.menus[i];
        p.cells(menu, [&](Address at) {
            set_label(c, at + 0x78, menu_caption(p, b, at, i));
            const int space = plan.menus[i].width() / int(p.size(menu)) - (p.action(at) ? 8 : 22);
            const bool side = i == 3 && !p.action(at) && !b.side.empty();
            style(c, at,
                  p.action(at) == 0x25 ? rgb(255, 190, 185)
                  : side               ? ink::mint
                                       : ink::text,
                  fit(c, at + 0x78, space, 2));
            if (p.size(menu) == 1) across(c, at, plan.menus[i]);
        });
        edit.grid(menu, plan.menus[i], true);
    }
    if (b.lineup) {
        p.cells(b.lineup, [&](Address at) {
            const bool occupied = (c.u32(at + 0x38) & 0x40) != 0;
            style(c, at, !occupied ? ink::dim : p.value(at) < 11 ? ink::mint : ink::blue);
        });
        edit.grid(b.lineup, plan.lineup, true);
    }

    c.put32(area + 0x18, 1);
    if (p.split())
        fold(p, b, plan);
    else {
        const auto frame = b.header - GuestScreen::grid_size;
        if (p.size(frame) == 0 && p.columns(frame) == 1 && c.u32(frame + 0x18) == 2) c.put32(frame + 0x18, 1);
        p.cells(b.header, [&](Address at) {
            const bool active = p.sorted_by(at);
            const auto col = c.u32(at + 0x20);
            set_label(c, at + 0x78, b.numbers && !col ? "#" : cell_text(c, at + 0x78));
            across(c, at, plan.fields[col]);
            style(c, at, active ? ink::mint : ink::muted, 1, col == 2 ? 1 : c.u32(at + 0x3c));
        });
        edit.grid(b.header, plan.header);
    }
    p.cells(area, [&](Address at) {
        const auto col = c.u32(at + 0x20);
        const bool roomy = plan.list.width() >= 860;
        if (!p.split()) across(c, at, plan.fields[col]);
        if (col == 0 || col == 1) {
            if (b.numbers && !col) set_label(c, at + 0x78, std::to_string(c.u32(at + 0x24) + 1));
            const bool selected = p.action(at) == 10, starter = selected && p.value(at) < 11;
            const auto paper = col         ? rgb(71, 52, 32)
                               : !selected ? rgb(30, 49, 70)
                               : starter   ? rgb(12, 70, 69)
                                           : rgb(21, 56, 98);
            style(c, at, col ? ink::gold : starter ? ink::mint : ink::blue, roomy ? 2 : 1);
            if (p.action(at)) {
                c.put32(at + 0x38, 0x10);
                c.put16(at + 0x6a, paper);
                c.put16(at + 0x6c, paper);
                if (plan.fields[col].width() >= 38) {
                    auto box = plan.fields[col];
                    const auto inset = std::min(roomy ? 10 : 3, (box.width() - 32) / 2);
                    box.left += inset;
                    box.right -= inset;
                    across(c, at, box);
                }
                if (!col && p.action(at) == 11 && !c.u8(at + 0x78)) set_label(c, at + 0x78, "+");
            }
        } else if (col == 2)
            style(c, at, ink::text,
                  fit(c, at + 0x78, plan.fields[2].width() - 2,
                      roomy && plan.list.height() >= int(plan.rows) * 24 ? 3 : 2),
                  1);
        else if (col == 6 && (p.split() || (p.setting(7) & ~0x40u) == selection))
            style(c, at, condition_colour(cell_text(c, at + 0x78)), roomy ? 2 : 1);
        else if (p.split())
            style(c, at, col == 3 ? ink::blue : ink::text, roomy ? 2 : 1);
        else
            style(c, at, p.action(at) ? ink::blue : ink::text, 1, c.u32(at + 0x3c));
    });
    const auto scroll = std::min(p.setting(10), players > plan.rows ? players - plan.rows : 0);
    c.put32(area + 0x1fc, scroll);
    c.put8(area + 0xbef, players > plan.rows);
    edit.rows(area, plan.list, plan.rows, players ? ui::Commit::UsedRows{0, players - 1} : edit.used_rows(area));
    if (!players) {
        auto empty = plan.list;
        empty.bottom = empty.top + 80;
        add(p, empty, {0, 0, b.empty}, ink::muted, 3);
    }
    for (unsigned i = 0; i < b.spec.filters; ++i) {
        const auto& button = b.filters[i];
        add(p, plan.filters[i], button, button.active ? ink::night : ink::text, plan.list.width() > 940 ? 2 : 1);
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
    commit(page, edit, items, plan, canvas);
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
