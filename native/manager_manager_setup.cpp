// MANAGER_MANAGER.CPP setup block (manager_manager_setup.hpp): the object's construction (0x10193630) and
// destruction (0x10193a20). The save reader, writer and the start-of-game pass are in the other
// manager_manager_setup_*.cpp files.
#include "manager_manager_setup.hpp"
#include "manager_manager_setup_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace setup;
namespace {
// The return addresses of the original's calls that release the members (rows, then the lists at +8, +4, +0xc,
// +0x10, +0x14) and make them: they differ by call site (the construction's two copies and the destructor).
struct Releases {
    std::uint32_t rows, lists[5];
};
struct Makes {
    std::uint32_t first_new, first_constructor, stride;
};
constexpr std::uint32_t list_order[5] = {object::offers, object::queue, object::deals, object::extras, object::news};
constexpr Releases construction_release = {0x10193878, {0x10193894, 0x101938b0, 0x101938cc, 0x101938e8, 0x10193904}};
constexpr Releases destructor_release = {0x10193a50, {0x10193a6c, 0x10193a88, 0x10193aa4, 0x10193ac0, 0x10193adc}};

// `if (*p) { free(*p); *p = 0 }` for the rows, `if (list) { delete list (0x10738c20, 1); member = 0 }` for the lists.
void release_members(Cpu& c, std::uint32_t object, const Releases& back) {
    if (const auto rows = c.u32(object + object::rows)) {
        out(c, 0x10775170, back.rows, {rows});
        c.put32(object + object::rows, 0);
    }
    for (unsigned n = 0; n < 5; ++n) {
        const auto list = c.u32(object + list_order[n]);
        if (!list) continue;
        out(c, 0x10738c20, back.lists[n], {list, 1});
        c.put32(object + list_order[n], 0);
    }
}
// The five lists: a 0x10-byte block each (0x10773520), made empty by 0x10738c00 when the block exists.
void make_lists(Cpu& c, std::uint32_t object, const Makes& back) {
    for (unsigned n = 0; n < 5; ++n) {
        const auto list = out(c, 0x10773520, back.first_new + back.stride * n, {0x10});
        c.set(22, list);
        if (list) out(c, 0x10738c00, back.first_constructor + back.stride * n, {list});
        c.put32(object + list_order[n], list);
    }
}
// The rows' block (count * 0x4c bytes); when it can't be had, the assertion, the shared flag and the game's exit.
void make_rows(Cpu& c, std::uint32_t object, std::uint32_t back_alloc, std::uint32_t assertion, std::uint32_t name,
               std::uint32_t extension, std::uint32_t line, std::uint32_t back_exit) {
    const auto count = c.u32(c.toc(cell::club_count));
    c.put32(object + object::rows, out(c, 0x10775130, back_alloc, {count * object::row_size}));
    if (c.u32(object + object::rows) != 0) return;
    report(c, assertion, name, extension, line);
    out(c, 0x1076f7d0, back_exit, {0xffffffff});
}
}

std::uint32_t create_club_object(Cpu& c, std::uint32_t object, std::uint32_t file) {
    guest::Frame frame(c, 0x10193630, 0x3b0, {.first_gpr = 22});
    // The data file's name: the two texts' characters interleaved (the first text's end ends it), as a Pascal
    // string whose length byte is the sum of the two length bytes. The retry loop runs until FSMakeFSSpec
    // (0x1077fee0, with the volume and directory 0) finds it.
    const auto first_text = frame.at(0x98), second_text = frame.at(0x48), name = frame.at(0xf4), spec = frame.at(0xac);
    // The OS sees the name cursor and the file context at FSMakeFSSpec.
    // The caller keeps that context through the subsequent archive read.
    const auto source_a = c.toc(cell::file_name_a), source_b = c.toc(cell::file_name_b);
    const auto pool = c.toc(cell::pool_string);
    c.set({{23, file}, {25, source_b}, {26, source_a}, {27, c.toc(cell::club_count)},
           {28, pool}, {29, c.toc(cell::success)}, {30, c.toc(cell::message)}, {31, object}});
    for (bool found = false; !found;) {
        for (unsigned word = 0; word < 16; word += 4) {
            c.put32(first_text + word, c.u32(source_a + word));
            c.put32(second_text + word, c.u32(source_b + word));
        }
        c.put8(first_text + 16, c.u8(source_a + 16));
        std::uint32_t from_a = first_text + 1, from_b = second_text + 1, to = name + 1;
        while (c.u8(from_a) != 0) {
            const auto a = c.u8(from_a++), b = c.u8(from_b++);
            c.put8(to, a);
            c.put8(to + 1, b);
            to += 2;
        }
        c.put8(name, c.u8(first_text) + c.u8(second_text));
        c.set({{22, from_b}, {24, 0}});
        out(c, 0x1077fee0, 0x1019370c, {0, 0, name, spec});
        c.set(2, c.u32(frame.at(0x14)));  // the glue saves the table of contents there; the original reloads it
        found = std::int16_t(c.r(3)) == 0;
        if (found) {
            c.set(24, 1);
            break;
        }
        out(c, 0x10727890, 0x10193730, {frame.at(0x2bc), pool});
        out(c, 0x10727890, 0x1019373c, {frame.at(0x1f4), pool + 10});
        out(c, 0x10769b60, 0x1019374c, {frame.at(0x2bc), frame.at(0x1f4), 1});
    }
    make_lists(c, object, {0x1019375c, 0x10193768, 0x18});
    if (file == 0) {
        make_rows(c, object, 0x101937e0, 0x10193804, frame.at(0x78), frame.at(0x40), 0x69, 0x10193848);
        c.link(0x10193850);
        start_club_rows(c, object);
        return guest::result(c, object);
    }
    c.link(0x10193860);
    if (std::int8_t(load_club_object(c, object, file)) != 0) return guest::result(c, object);
    release_members(c, object, construction_release);
    make_rows(c, object, 0x10193918, 0x1019393c, frame.at(0x58), frame.at(0x38), 0x9f, 0x10193980);
    make_lists(c, object, {0x10193988, 0x10193994, 0x18});
    c.link(0x10193a00);
    start_club_rows(c, object);
    return guest::result(c, object);
}

std::uint32_t destroy_club_object(Cpu& c, std::uint32_t object, std::uint32_t flag) {
    guest::Frame frame(c, 0x10193a20, 0x40, {.first_gpr = 30});
    if (object) {
        release_members(c, object, destructor_release);
        if (std::int16_t(flag) > 0) out(c, 0x107735a0, 0x10193af4, {object});
    }
    return guest::result(c, object);
}
}
