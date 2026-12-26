#include "fixture.hpp"
#include "compat/officials_manager/grades.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word row = records + 40;

void post() {
    for (Word id : {~0u, 0u, 2u, 3u, 4u, 5u}) {
        auto s = input(0x102d4590, object, match);
        guest::Cpu(*s).put32(match, id);
        check_variants(*s, owner::post_grade);
    }
    check_variants(*input(0x102d4590, object, 0), owner::post_grade);
    auto s = input(0x102d4590, object, match);
    guest::Cpu c(*s);
    c.put32(object, 0);
    check_variants(*s, owner::post_grade);
    c.put32(object, records);
    c.put32(row + 8, 0x80007ffe);
    c.put32(row + 12, 0x7fff00fe);
    check_variants(*s, owner::post_grade);
    c.put16(row + 12, 0xffff);
    c.put_f32(row + 4, 3.25f);
    const auto no_average = check_variants(*s, owner::post_grade);
    require(guest::Cpu(*no_average).f32(row + 4) == 3.25f, "Replaced average on a zero match count");
    c.put32(match + 4, 0xfbf1faff);
    c.put16(row + 12, 2);
    check_variants(*s, owner::post_grade);
    suite.compare(*s, owner::post_grade, {.on_write = replace(row + 15, match, 3)});
    suite.compare(*s, owner::post_grade, {.on_write = replace(row + 8, object, records + 20)});
    suite.compare(*s, owner::post_grade, {.on_write = replace(row + 12, row + 12, 0)});
    suite.compare(*s, owner::post_grade, {.on_write = replace(stack - 4, stack - 4, 0x80000026)});
    c.put32(toc - 0x50e0, invalid);
    suite.compare(*s, owner::post_grade, {.fault = true});
}

void reset() {
    check_variants(*input(0x102d51a0, object, 0), owner::reset_grades);
    auto s = input(0x102d51a0);
    guest::Cpu c(*s);
    for (Word at = row; at < row + 20; at += 4) c.put32(at, ~Word{});
    c.put_f32(defaults, -1.5f);
    check_variants(*s, owner::reset_grades);
    suite.compare(*s, owner::reset_grades, {.on_write = replace(row + 8, official, 3)});
    suite.compare(*s, owner::reset_grades, {.on_write = replace(row + 10, object, records + 20)});
    c.put32(object, invalid);
    suite.compare(*s, owner::reset_grades, {.fault = true});
}

void getters() {
    check_variants(*input(0x102d5880, object, 0), owner::last_grade);
    auto grade = input(0x102d5880);
    for (auto stored : {0, 7, 128, 254, 255}) {
        guest::Cpu(*grade).put8(row + 16, stored);
        check_variants(*grade, owner::last_grade);
    }
    suite.compare(*grade, owner::last_grade, {.change = replace(official, object, records + 20)});
    suite.compare(*input(0x102d5880, invalid), owner::last_grade, {.fault = true});

    auto average = input(0x102d58c0);
    guest::Cpu(*average).put_f32(row + 4, 9.125f);
    check_variants(*average, owner::average_grade);
    suite.compare(*average, owner::average_grade, {.change = replace(object, row + 4, 0x80000000)});
    suite.compare(*input(0x102d58c0, object, invalid), owner::average_grade, {.fault = true});
    const auto fallback = check_variants(*input(0x102d58c0, object, 0), owner::average_grade);
    const Image expected(*fallback);
    guest::Cpu(*fallback).set_f(1, 7.0);
    try {
        expected.compare(*fallback, "average");
    } catch (const std::runtime_error& error) {
        require(std::string_view(error.what()).contains("register byte=1640"), "Wrong average control");
        return;
    }
    throw std::runtime_error("Accepted a changed grade in f1");
}
} // namespace
void check_grades() {
    post();
    reset();
    getters();
}
} // namespace cm::checks::officials_manager
