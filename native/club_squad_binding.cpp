#include "club_squad_binding.hpp"
#include <algorithm>

namespace cm::aot::ui::squad {
namespace {
using Word = std::uint32_t;
struct Copy {
    const char* slot;
    const char* status;
    const char* empty;
};
// GUIO strings in the same single-byte encoding as the menu entries.
constexpr Copy copy[] = {{"Pick", "Info", "No players match these filters"},
                         {"Pick", "Info", "No players match these filters"},
                         {"S\xE9l.", "Info", "Aucun joueur ne correspond aux filtres"},
                         {"Elf", "Info", "Keine Spieler mit diesen Filtern"},
                         {"Sel.", "Info", "Nessun giocatore con questi filtri"},
                         {"Sel.", "Info", "No hay jugadores con estos filtros"},
                         {"Valg", "Info", "Ingen spillere med disse filtre"},
                         {"Keus", "Info", "Geen spelers met deze filters"},
                         {"Valg", "Info", "Ingen spillere med disse filtrene"},
                         {"Esc.", "Info", "Nenhum jogador corresponde aos filtros"},
                         {"Val", "Info", "Inga spelare med dessa filter"}};
Copy labels(const guest::Cpu& c) {
    const auto lang = c.u8(c.r(2) - 0x35ac);
    return copy[lang < std::size(copy) ? lang : 0];
}

Command command(const Page& p, Address at) {
    return {p.action(at), p.value(at), cell_text(p.c, at + 0x78), (p.c.u32(at + 0xc) & 0x2000) != 0};
}
// Other entries belong to submenus such as side of the pitch. Only
// mirror options the original popup offers for this particular squad.
bool quick_option(Word value) {
    switch (value) {
    case 1:
    case 2:
    case 4:
    case 8:
    case 16:
    case 0x1000:
    case 0x2000:
    case 0x800: // available, unavailable, both
    case 0x400:
    case 0x200: // reserves in/out
        return true;
    default:
        return false;
    }
}

} // namespace
std::string cell_text(const guest::Cpu& c, Address data, unsigned limit) {
    std::string value;
    for (unsigned i = 0; i < limit; ++i) {
        auto ch = c.u8(data + i);
        if (!ch) break;
        if (ch != ' ' || !value.empty()) value.push_back(char(ch));
    }
    return value;
}

// Captions come from the running game's own menus. Give the two
// one-click views distinct, descriptive names in the Portuguese UI.
std::string menu_caption(const Page& p, const Binding& b, Address at, unsigned group) {
    auto& c = p.c;
    if (group == 3 && !p.action(at) && !b.side.empty()) return b.side;
    if (b.portuguese) {
        if (group == 0 && !c.u32(at + 0x20)) return "Ver";
        if (group == 0 && p.split()) return "Ordenar";
        if (group == 3 && !p.action(at)) return "Mais filtros";
    }
    return cell_text(c, at + 0x78);
}

Decline bind(const Page& p, Binding& b) {
    const auto& c = p.c;
    const auto count = ui::control_count(p), grids = ui::grid_count(p);
    const auto body = p.body();
    const bool folded = p.split();
    if (p.setting(11) >= grids || p.columns(body) != (folded ? 8 : 13) || p.parent(body) != -1)
        return {"unknown shape", "squad"};
    if (count != c.u16(p.display + 0x129da6) || grids != c.u16(p.display + 0x129da4)) return {"capacity", "display"};
    for (unsigned i = 0; i < grids; ++i) {
        const auto area = p.grid(i);
        if (p.parent(area) < -1 || p.parent(area) >= int(count) || !p.valid_cells(area, i, count))
            return {"invalid index", "grid"};
    }
    const auto view = p.setting(7) & ~0x40u;
    const auto sort = p.setting(8) & ~reverse;
    const auto lang = labels(c);
    b.headers[0] = {sort_action, 1, lang.slot};
    b.headers[1] = {sort_action, 2, lang.status};
    constexpr std::array<Word, 5> keys{name, position, age, nationality, condition};
    b.spec.fields = folded ? 7 : 0;
    for (unsigned i = 0; i < grids; ++i) {
        const auto area = p.grid(i);
        if (p.parent(area) != -1 || p.rows(area) != 1 || p.size(area) == 0) continue;
        const auto box = p.rect(area);
        if (box.top == 80 && p.columns(area) == 5) {
            p.cells(area, [&](Address at) {
                if (p.action(at) == 2 && p.value(at) == 1) b.tab = at;
            });
        } else if (box.top == 125 && box.left >= 110) {
            if (p.size(area) > 2 || p.columns(area) > 2) return {"unknown shape", "menu"};
            unsigned group = 1;
            p.cells(area, [&](Address ctl) {
                for (unsigned child = 0; child < grids; ++child) {
                    const auto list = p.grid(child);
                    if (p.parent(list) != int((ctl - p.control(0)) / GuestScreen::control_size) || !p.size(list))
                        continue;
                    const auto action = p.action(p.cell(list, 0));
                    if (action == view_action) group = 0;
                    if (action == filter_action) group = 3;
                }
            });
            if (group == 1 && b.menus[1]) group = 2;
            if (b.menus[group]) return {"duplicate", "menu"};
            b.menus[group] = area;
            b.spec.menus[group] = p.size(area);
        } else if (box.top == 190 && p.columns(area) == 20) {
            b.lineup = area;
            b.spec.lineup = true;
        } else if (!folded && i > 0 && p.columns(area) == 13 && i + 1 == p.setting(11))
            b.header = area;
    }
    if (!b.menus[0] || !b.menus[3] || (!folded && !b.header)) return {"missing", "toolbar or headers"};
    for (unsigned i = 0; i < count; ++i) {
        const auto at = p.control(i);
        if (p.owner(at) == -1) {
            if (c.i32(at + 0x14) == 150 && c.i32(at + 0x10) >= 110 && !p.action(at)) b.title = at;
            continue;
        }
        if (!p.valid_owner(p.owner(at))) return {"invalid owner", "control"};
        const auto parent = p.parent(p.grid(p.owner(at)));
        if (parent < 0) continue;
        const auto action = p.action(at), value = p.value(at);
        if (action == filter_action &&
            p.owner(p.control(parent)) == int((b.menus[3] - p.grid(0)) / GuestScreen::grid_size)) {
            if (!quick_option(value)) {
                if ((value == 0x40 || value == 0x80 || value == 0x100) && (c.u32(at + 0xc) & 0x2000))
                    b.side = cell_text(c, at + 0x78);
                continue;
            }
            if (b.spec.filters == max_filters) return {"unknown option", "filters"};
            const unsigned n = b.spec.filters++;
            b.filters[n] = command(p, at);
            if (n < position_filters && value != (1u << n)) return {"unexpected order", "positions"};
        } else if (action == view_action) {
            if (value == view) {
                b.short_title = command(p, at).label;
                if (folded) b.title_text = b.short_title;
            }
            if (value == (folded ? selection : traditional)) b.shortcut = command(p, at);
        } else if (folded && action == sort_action) {
            for (unsigned k = 0; k < keys.size(); ++k)
                if (value == keys[k]) b.headers[k + 2] = command(p, at);
            if (value == sort && std::ranges::find(keys, value) == keys.end()) b.headers[7] = command(p, at);
        }
    }
    if (!b.title || b.spec.filters < position_filters) return {"missing", "title or filters"};
    b.empty = lang.empty;
    b.portuguese = c.u8(c.r(2) - 0x35ac) == 9;
    if (b.portuguese) {
        if (folded) b.title_text = "Vis\xe3o geral";
        if (view == selection) b.title_text = "Forma e condi\xe7\xe3o";
        if (b.shortcut.action) b.shortcut.label = folded ? "Forma e condi\xe7\xe3o" : "Vis\xe3o geral";
    }
    if (b.title_text.empty()) b.title_text = cell_text(c, b.title + 0x78);
    if (folded && !b.headers[7].action && sort != 1 && sort != 2 && sort != name) {
        // A previous statistics page can leave a combined key. The
        // builder's actual caption identifies what its fourth cell holds.
        const auto source = cell_text(c, b.title + 0x78);
        bool matched = false;
        for (unsigned i = 3; i < 7; ++i)
            if (b.headers[i].value == sort || (!source.empty() && b.headers[i].label == source)) {
                b.criterion = i;
                matched = true;
                break;
            }
        if (!matched && !source.empty()) {
            b.headers[7] = {0, 0, source, true};
            b.criterion = 7;
        }
    }
    if (folded) {
        if (!b.headers[7].label.empty()) ++b.spec.fields;
        for (unsigned i = 0; i < b.spec.fields; ++i) {
            if (b.headers[i].label.empty()) return {"missing", "column"};
            if (i >= 3 && sort == b.headers[i].value) b.criterion = i;
            b.headers[i].active = b.headers[i].active || sort == b.headers[i].value;
        }
    }
    for (unsigned i = 0; i < p.size(body); ++i) {
        const auto index = c.u16(body + 0x212 + 2 * i);
        if (index >= count) return {"invalid index", "player"};
        const auto at = p.control(index);
        const auto col = c.u32(at + 0x20), row = c.u32(at + 0x24);
        if (col >= p.columns(body) || row >= count || p.owner(at) != int(p.setting(11)))
            return {"invalid cell", "player"};
        const auto record = folded ? row * 2 + col / 4 : row;
        const auto field = folded ? col % 4 : col;
        if (record == b.players.size()) b.players.emplace_back();
        if (record + 1 != b.players.size()) return {"out of order", "player"};
        auto& data = b.players.back();
        if (folded || field == 0) {
            if (data.original[field]) return {"duplicate", "field"};
            data.original[field] = index + 1;
        }
        if (field == 2) {
            if (data.staff || !p.profile(at) || !p.value(at)) return {"unknown link", "profile"};
            data.staff = p.value(at);
        }
    }
    for (const auto& player : b.players)
        if (!player.staff) return {"missing", "profile"};
    b.spec.players = b.players.size();
    if (!b.lineup) {
        // An unmanaged club has no slot actions. Use the vacant gutter
        // as a row number, never as a new way to change its lineup.
        b.numbers = std::ranges::all_of(b.players, [&](const Player& row) {
            if (!row.original[0]) return false;
            const auto at = p.control(row.original[0] - 1);
            return !p.action(at) && !c.u8(at + 0x78);
        });
        if (b.numbers) b.headers[0] = {0, 0, "#"};
    }
    if (!folded) {
        for (unsigned col = 0; col < detail_fields; ++col) b.spec.detail_weight[col] = c.u8(body + 0xbb2 + col);
        if (!b.spec.detail_weight[2]) return {"missing", "name width"};
        for (const auto area : {b.header, body}) {
            for (unsigned i = 0; i < p.size(area); ++i) {
                const auto at = p.cell(area, i);
                const auto col = c.u32(at + 0x20);
                if (col >= detail_fields || !b.spec.detail_weight[col]) return {"unknown field", "detail view"};
            }
        }
    }
    const auto added = b.spec.filters + unsigned(b.shortcut.action != 0) + unsigned(!b.spec.players) + b.spec.fields +
                       (folded ? b.spec.players * (b.spec.fields - 4) : 0);
    if (count + added > 1199 || (folded && p.size(body) + added > 1200)) return {"capacity", "squad"};
    return {};
}

} // namespace cm::aot::ui::squad
