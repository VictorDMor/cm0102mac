// The cup engine's FA Cup extras outside the season roles: its copy of the game's Random(n) (0x104c5850, reached only from
// select_entrants' scaled draws) and its screen tier, the 1999 withdrawal dialog: NEWS.CPP's action 0x104c6510 opens it, 0x104c65a0
// draws it, 0x104c67a0 takes the answer (keeping the club in sets the FA Cup's flag byte to 2: select_entrants then keeps it).
#include "comp_util.hpp"
#include "cup_engine_detail.hpp"

namespace cm::aot::cup_engine {
namespace {
// The game's cells these routines read (TOC slots): the screen manager, the text buffer, the competition records and table, the
// FA Cup's competition id, the manager list, the dialog's two handler descriptors, the module's strings.
namespace cell {
inline constexpr std::int32_t screens = -0x7bb0, text = -0x7bb8, colour = -0x7bc4, font = -0x7bc8, records = -0x7bbc,
                              table = -0x7b5c, fa_cup = -0x6918, managers = -0x7bf0, draw_handler = -0x465c,
                              answer_handler = -0x4660, strings = -0x4650, style = -0x3724;
}
namespace screen {
inline constexpr std::uint32_t open = 0x1073e4b0, set_argument = 0x1073f1e0, button_text = 0x1073ef70, set_record = 0x10713260,
                               set_mode = 0x102a1070, record_size = 0x100c7bc0, begin = 0x10744250, format = 0x10727890,
                               title = 0x107442f0, frame_box = 0x1074a350, panel = 0x107198c0, button = 0x107444e0,
                               reply = 0x102cd0c0, default_answer = 0x102a54b0, close_answer = 0x102a83a0;
}
// The dialog's chosen answer: the screen manager's current list row `button` (its word at +0xbA86c), 0 for none; 0 reads the
// manager's default (+0x25819e).
std::int16_t choice(Cpu& c, std::uint32_t screens, std::uint32_t button) {
    const auto list = c.u32(screens + std::uint32_t(c.i16(screens + 0x2c58)) * 0x2c0 + 0x24);
    const auto row = std::int16_t(button);
    std::int16_t chosen = row == -1 ? 0 : std::int16_t(c.u32(list + 0xc0000 + std::uint32_t(std::int32_t(row) * 0x17c) - 0x5794));
    if (chosen == 0) chosen = c.i16(screens + 0x260000 - 0x7e62);
    return chosen;
}
}

std::int32_t random(Cpu& c, const Profile& p, std::int32_t bound) {
    return comp_util::pooled_draw(c, bound, {p.binding.entry(Role::random), p.binding.random_constants});
}

void news_action(Cpu& c, const Profile& p, std::uint32_t first, std::uint32_t second) {
    const auto frame = role_frame(c, p, Role::news_action);
    const Calls k{c, p, Role::news_action};
    const auto screens = c.toc(cell::screens);
    if (std::int8_t(k(screen::open, 0, {screens, c.toc(cell::draw_handler), c.toc(cell::answer_handler), 1, 0, 0})) == 0) return;
    k(screen::set_argument, 0, {screens, 0, first, 0});
    k(screen::set_argument, 1, {screens, 1, second, 0});
}

void dialog_draw(Cpu& c, const Profile& p, std::uint32_t) {
    const auto frame = role_frame(c, p, Role::dialog_draw);
    const Calls k{c, p, Role::dialog_draw};
    const auto record = c.u32(c.toc(cell::records)) + c.u32(c.toc(cell::fa_cup)) * 0x6c;
    const auto screens = c.toc(cell::screens), text = c.toc(cell::text), strings = c.toc(cell::strings);
    const auto font = [&] { return std::uint32_t(c.u16(c.toc(cell::font))); };
    const auto stack = [&](std::initializer_list<std::uint32_t> words) {
        std::uint32_t at = 0x38;
        for (const auto word : words) c.put32(frame.at(at), word), at += 4;
    };
    c.put16(frame.at(0x50), c.u16(c.r(2) + std::uint32_t(cell::style)));
    k(screen::set_record, 0, {record, 0, 0});
    k(screen::set_mode, 0, {4, 0});
    k(screen::record_size, 0, {record, frame.at(0x56), frame.at(0x54)});
    k(screen::begin, 0, {screens, c.u16(frame.at(0x54)), c.u16(frame.at(0x56)), record + 0x1a});
    k(screen::format, 0, {text, strings + 0x22});
    k(screen::title, 0, {screens, text});
    const auto colour = std::uint32_t(std::int32_t(c.i8(record + 0x6a)));
    k(screen::format, 1, {text, strings + 0x31, colour, colour, record + 0x1a});
    stack({font(), text, record + 0x1a, 0x7d0, record, 0});
    k(screen::frame_box, 0, {0x6e, 0x91, 0x30c, 0x217, 2, 0, 0x10, 4});
    stack({0, 1, 0, 0xffffffffu});
    const auto list = c.u32(screens + std::uint32_t(c.i16(screens + 0x2c58)) * 0x2c0 + 0x24);
    const auto panel = k(screen::panel, 0, {list, 100, 0x22b, 0x316, 0x24e, 2, frame.at(0x50), 1});
    k(screen::format, 2, {text, strings + 0x63});
    stack({font(), text, 2, 0});
    k(screen::button, 0, {screens, panel, 0, 0, 0x30, c.u16(c.toc(cell::colour)), 0xc, 3});
    k(screen::format, 3, {text, strings + 0x66});
    stack({font(), text, 1, 0});
    k(screen::button, 1, {screens, panel, 1, 0, 0x30, c.u16(c.toc(cell::colour)), 0xc, 3});
}

std::uint32_t dialog_answer(Cpu& c, const Profile& p, std::uint32_t button) {
    const auto frame = role_frame(c, p, Role::dialog_answer);
    const Calls k{c, p, Role::dialog_answer};
    const auto screens = c.toc(cell::screens), manager = c.u32(c.toc(cell::managers));
    const auto first = k(screen::button_text, 0, {screens, 0});
    const auto second = k(screen::button_text, 1, {screens, 1});
    if (choice(c, screens, button) == 1) {
        // Keep the club in: the FA Cup's flag byte 2 (HeldEntrants::stays).
        const auto cup = c.u32(c.u32(c.toc(cell::table)) + c.u32(c.toc(cell::fa_cup)) * 4);
        c.put8(cup + p.binding.flag_byte, 2);
        k(screen::reply, 0, {manager, first, second, 0, 2, 0});
        return 0xfffffff7u;
    }
    if (choice(c, screens, button) == 2) {
        k(screen::reply, 1, {manager, first, second, 0, 3, 0});
        return 0xfffffff7u;
    }
    if (const auto handled = k(screen::default_answer, 0, {button})) return handled;
    const auto closed = k(screen::close_answer, 0, {button});
    return closed & std::uint32_t(std::int32_t(0u - closed | closed) >> 31);
}
}
