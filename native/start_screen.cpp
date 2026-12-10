#include "start_screen.hpp"
#include "adaptive_gui.hpp"
#include "guest_abi.hpp"
#include "gui_guest_scope.hpp"
#include "host_additions.hpp"
#include "platform.hpp"
#include "save_catalog.hpp"
#include <algorithm>
#include <cctype>
#include <ctime>
#include <string>
#include <string_view>
#include <system_error>

namespace cm::aot::start_screen {
namespace {
constexpr std::uint32_t game_toc = 0x108bba90;
constexpr std::uint32_t startup_builder = 0x10334550, startup_handler = 0x10334940, file_handler = 0x100ee9d0;
constexpr std::uint32_t add_label = 0x10744390, add_button = 0x10744430, short_date = 0x107168a0;

// Words the game's pool lacks (Windows-1252, the controls' encoding), by the language byte at TOC-0x35ac.
struct Words { const char *play, *manage, *extras, *resume, *saved; };
constexpr std::array<Words, 11> words{{
    {"Play", "Manage", "Extras", "Continue", "saved"},
    {"Play", "Manage", "Extras", "Continue", "saved"},
    {"Jouer", "G\xe9rer", "Extras", "Continuer", "sauvegard\xe9"},
    {"Spielen", "Verwalten", "Extras", "Fortsetzen", "gespeichert"},
    {"Gioca", "Gestisci", "Extra", "Continua", "salvato"},
    {"Jugar", "Gestionar", "Extras", "Continuar", "guardada"},
    {"Spil", "Administrer", "Ekstra", "Forts\xe6t", "gemt"},
    {"Spelen", "Beheren", "Extra's", "Doorgaan", "opgeslagen"},
    {"Spill", "Administrer", "Ekstra", "Fortsett", "lagret"},
    {"Jogar", "Gerir", "Extras", "Continuar", "gravado"},
    {"Spela", "Hantera", "Extra", "Forts\xe4tt", "sparat"}}};
const Words& words_for(const State& s) {
    const auto language = s.memory.read<1>(game_toc - 0x35ac);
    return words[language < words.size() ? language : 0];
}
// UTF-8 to the controls' Windows-1252 (Latin-1 range; anything else becomes '?').
std::string latin1(std::string_view utf8) {
    std::string out;
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        const auto b = std::uint8_t(utf8[i]);
        if (b < 0x80) { out += char(b); continue; }
        unsigned code = '?', extra = 0;
        if ((b & 0xe0) == 0xc0) { code = b & 0x1f; extra = 1; }
        else if ((b & 0xf0) == 0xe0) { code = b & 0x0f; extra = 2; }
        else if ((b & 0xf8) == 0xf0) { code = b & 0x07; extra = 3; }
        for (unsigned k = 0; k < extra && i + 1 < utf8.size(); ++k) code = code << 6 | (std::uint8_t(utf8[++i]) & 0x3f);
        out += char(code < 0x100 ? code : '?');
    }
    return out;
}

// The card's control and the save it loads, for the start screen being shown.
struct Card {
    std::uint32_t display = 0;
    std::int16_t control = -1;
    std::string name;   // MacRoman
} card;
// A Continue in flight: the name for the Load dialog, then the press of its Load button.
struct Pending {
    std::string name;
    bool named = false, confirm = false;
} pending;
std::optional<Newest> newest;   // found by prepare_continue (the layout pass), used by the additions of the same build

// A label (add_label, style 2: the medium left-aligned text of the save browser's details) or a button drawn as the
// original choices are (flags 0x22, style 3: large, centred).
std::int16_t make(guest::Cpu& c, ScreenRect box, const std::string& text, bool button, std::uint32_t colour, unsigned font) {
    const auto manager = c.toc(-0x7bb0);
    const auto at = c.sp() + 0x100;
    const auto bytes = text.substr(0, 240);
    for (std::size_t i = 0; i <= bytes.size(); ++i) c.put8(at + std::uint32_t(i), i == bytes.size() ? 0 : std::uint8_t(bytes[i]));
    c.put32(c.sp() + 0x38, button ? 3 : 2);
    c.put32(c.sp() + 0x3c, colour);
    c.put32(c.sp() + 0x40, at);
    c.put32(c.sp() + 0x44, button ? 0x7101 : 0);
    c.put32(c.sp() + 0x48, 0);
    unsigned reg = 3;
    for (const auto value : {manager, unsigned(box.left), unsigned(box.top), unsigned(box.right), unsigned(box.bottom),
                             // The choice list's (0x1074a650) background, the colour at TOC-0x7bdc: its edge is the blue border.
                             button ? 0x22u : 1u, button ? unsigned(c.u16(c.toc(-0x7bdc))) : 0u, font})
        c.set(reg++, value);
    c.call(button ? add_button : add_label, 0xfffffff0);
    return std::int16_t(c.r(3));
}
std::string two(int value) { return (value < 10 ? "0" : "") + std::to_string(value); }
// The game date as the Load list shows it ("9 Set 2008"): the game's own short_date over a date record.
std::string game_date(guest::Cpu& c, const save_catalog::Summary& summary) {
    const auto record = c.sp() + 0x300, out = c.sp() + 0x310;
    c.put16(record, summary.day);
    c.put16(record + 2, summary.year);
    c.put8(record + 4, summary.leap);
    c.put8(out, 0);
    unsigned reg = 3;
    for (const auto value : {record, out, 100u, 255u}) c.set(reg++, value);
    c.call(short_date, 0xfffffff0);
    std::string text;
    for (unsigned i = 0; i < 100 && c.u8(out + i); ++i) text += char(c.u8(out + i));
    return text;
}
}

Geometry geometry(GuiCanvas canvas, bool continue_card) {
    Geometry g;
    const ScreenLayout shell{canvas};
    const auto content = shell.content();
    const bool compact = content.width() < 900 || content.height() < 520;
    const int width = std::min(1200, compact ? content.width() - 10 : content.width());
    const int button = compact ? 36 : std::clamp(content.height() / 14, 40, 56);
    const int label = compact ? 18 : 24, inner = compact ? 6 : 8, section = compact ? 10 : 20, gap = compact ? 12 : 28;
    // The right column: three sections of 1, 2 and 2 rows.
    const int right_height = 3 * label + 5 * button + 2 * inner + 2 * section + 3 * 4;
    const int height = std::min(content.height() - 10, std::max(right_height, compact ? 0 : content.height() * 55 / 100));
    g.area = {content.left + (content.width() - width) / 2, content.top + (content.height() - height) / 2, 0, 0};
    g.area.right = g.area.left + width;
    g.area.bottom = g.area.top + height;
    const int hero_width = width * (compact ? 36 : 40) / 100;
    const ScreenRect hero{g.area.left, g.area.top, g.area.left + hero_width, g.area.bottom};
    const ScreenRect side{hero.right + gap, g.area.top, g.area.right, g.area.bottom};
    // The hero: Continue (when a save exists) 40 %, then the two primary choices.
    int top = hero.top;
    const int tile_gap = compact ? 8 : 12;
    if (continue_card) {
        const int h = (hero.height() - 2 * tile_gap) * 40 / 100;
        g.continue_card = {hero.left, top, hero.right, top + h};
        top = g.continue_card.bottom + tile_gap;
    }
    const int tile = (hero.bottom - top - tile_gap) / 2;
    g.new_game = {hero.left, top, hero.right, top + tile};
    g.resume = {hero.left, g.new_game.bottom + tile_gap, hero.right, hero.bottom};
    // The side: label, then rows of two buttons.
    const int column = (side.width() - inner) / 2;
    const int side_top = side.top + (side.height() - right_height) / 2;
    int y = side_top;
    const std::array<std::array<int, 2>, 3> rows_of{{{0, 1}, {2, 2}, {5, 2}}};   // first slot, rows
    for (unsigned s = 0; s < 3; ++s) {
        g.labels[s] = {side.left, y, side.right, y + label};
        y += label + 4;
        const auto [first, rows] = rows_of[s];
        for (int r = 0; r < rows; ++r) {
            for (int k = 0; k < 2; ++k) {
                const int slot = first + r * 2 + k;
                if (slot > 7 || (s == 0 && slot > 1) || (s == 1 && slot > 4) ) continue;
                const int left = side.left + k * (column + inner);
                g.buttons[std::size_t(slot)] = {left, y, left + column, y + button};
            }
            y += button + (r + 1 < rows ? inner : 0);
        }
        y += section;
    }
    return g;
}

ScreenRect choice_box(const Geometry& g, unsigned action) {
    if (action == new_game) return g.new_game;
    if (action == resume) return g.resume;
    for (std::size_t i = 0; i < secondary.size(); ++i)
        if (secondary[i] == action && action) return g.buttons[i];
    return {};
}

unsigned choice_at(int column, int row) {
    if (column < 0 || column > 1 || row < 0 || row > 4 || (row == 4 && column != 0)) return 0;
    return unsigned(row * 2 + column + 1);
}

std::optional<Newest> newest_save(State& s) {
    if (!s.platform) return std::nullopt;
    guest::Cpu c(s);
    // The folder Retomar Jogo Gravado's Load lists: the preferences record's folder (the handler passes record + 0xc,
    // 0x10334f40-0x10334fa4; the record is the word at the preferences slot, TOC-0x7ac8).
    const auto preferences = c.toc(-0x7ac8);
    const auto record = preferences ? c.u32(preferences) : 0;
    if (!record) return std::nullopt;
    const auto folder_address = record + 0xc;
    std::string folder;
    for (unsigned i = 0; i < 255 && s.memory.read<1>(folder_address + i); ++i) folder += char(s.memory.read<1>(folder_address + i));
    if (folder.empty()) return std::nullopt;
    const auto directory = s.platform->guest_file_path(folder);
    std::error_code error;
    if (!directory || !std::filesystem::is_directory(*directory, error)) return std::nullopt;
    std::optional<Newest> best;
    std::int64_t best_time = -1;
    for (const auto& item : std::filesystem::directory_iterator(*directory, error)) {
        const auto& path = item.path();
        auto extension = path.extension().string();
        std::ranges::transform(extension, extension.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
        if (extension != ".sav" || !item.is_regular_file(error)) continue;
        save_catalog::Entry entry;
        entry.path = path;
        entry.modified = save_catalog::modification_time(path);
        entry.summary = save_catalog::cached_summary(path);
        if (!entry.summary) continue;   // not a save the Load dialog can show
        const auto when = entry.saved_at();
        const auto name = s.platform->guest_name(path.stem().string());
        if (!name || name->empty() || name->size() > 30 || when <= best_time) continue;
        best_time = when;
        best = Newest{*name, path};
    }
    return best;
}

void start_screen_after_build(State& s, std::uint32_t builder) {
    card = {};
    // As the layout pass (lay_out_built_screen): New Screens on a canvas other than the original 800x600.
    if (builder != startup_builder || !s.platform || host_additions_suspended() || gui_canvas(s).original() ||
        !adaptive_screen_available(s, builder)) {
        newest.reset();
        return;
    }
    guest::Cpu c(s);
    const auto manager = c.toc(-0x7bb0);
    if (!manager || c.u16(manager + 0x2c58) || c.u32(manager + 0x2c64) || c.u32(manager + 4) || c.u8(c.toc(-0x79e4))) return;
    const auto g = geometry(gui_canvas(s), newest.has_value());
    const auto& w = words_for(s);
    GuiGuestScope preserve(s);
    c.set(1, c.sp() - 0x400);
    const auto ink = c.u16(c.toc(-0x7bc8)), highlight = c.u16(c.toc(-0x7bd0));
    for (unsigned i = 0; i < 3; ++i) make(c, g.labels[i], i == 0 ? w.play : i == 1 ? w.manage : w.extras, false, highlight, 1);
    if (!newest || g.continue_card.width() <= 0) return;
    // The card: "Continue", the save's name and club, its game date and when it was saved.
    const auto summary = save_catalog::cached_summary(newest->path);
    std::string text = std::string(w.resume) + "\n" + latin1(newest->path.stem().string());
    if (summary && !summary->managers.empty()) text += "  -  " + summary->managers.front().club;
    if (summary) {
        text += "\n" + game_date(c, *summary);
        save_catalog::Entry entry;
        entry.path = newest->path;
        entry.modified = save_catalog::modification_time(newest->path);
        entry.summary = summary;
        if (const auto seconds = std::time_t(entry.saved_at()); seconds > 0) {
            std::tm when{};
            gmtime_r(&seconds, &when);   // the save time is local wall-clock seconds
            text += "  -  " + std::string(w.saved) + " " + std::to_string(when.tm_mday) + "/" + two(when.tm_mon + 1) + " " +
                    two(when.tm_hour) + ":" + two(when.tm_min);
        }
    }
    const auto display = c.u32(manager + 0x24);
    card = {display, make(c, g.continue_card, text, true, ink, 12), newest->name};
}

std::optional<std::int16_t> remap_click(State& s, std::uint32_t handler, std::int16_t control) {
    if (handler != startup_handler || control < 0 || control != card.control || card.name.empty()) return std::nullopt;
    guest::Cpu c(s);
    const auto display = c.u32(c.toc(-0x7bb0) + 0x24);
    if (display != card.display) return std::nullopt;
    // Retomar Jogo Gravado: the original choice with action 3, enabled.
    for (int i = 0; i < std::min<int>(1200, c.i16(display + 0x129da6)); ++i) {
        const auto at = display + 0xba864 + std::uint32_t(i) * 0x17c;
        if (c.u32(at + 8) == resume && (c.u32(at + 0xc) & 2)) {
            pending = {card.name, false, false};
            return std::int16_t(i);
        }
    }
    return std::nullopt;
}

void continue_load(guest::Cpu& c, std::uint32_t name_buffer, std::uint32_t mode) {
    if (pending.name.empty() || pending.named) return;
    if ((mode & 0xff) != 0 || !name_buffer) { pending = {}; return; }
    for (std::size_t i = 0; i < 0x1f; ++i) c.put8(name_buffer + std::uint32_t(i), i < pending.name.size() ? std::uint8_t(pending.name[i]) : 0);
    c.put8(name_buffer + 0x1e, 0);
    pending.named = pending.confirm = true;
}

bool prepare_continue(State& s) {
    newest.reset();
    if (!s.platform || host_additions_suspended()) return false;
    newest = newest_save(s);
    return newest.has_value();
}

bool continue_boundary(std::uint32_t handler) {
    if (pending.name.empty()) return false;
    if (pending.confirm && handler == file_handler) { pending = {}; return true; }
    // The dialog never came (another screen), or came and went: nothing is pressed later.
    if ((handler != startup_handler && handler != file_handler) || (handler == startup_handler && pending.named)) pending = {};
    return false;
}
}
