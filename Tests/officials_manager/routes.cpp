#include "fixture.hpp"
#include "compat/officials_manager/access.hpp"
#include "support/consumer_routes.hpp"
#include "game_unit_detail.hpp"

namespace cm::checks::officials_manager {
void check_consumers(bool profile) {
    auto state = input(0x10119930);
    auto& s = *state;
    guest::Cpu c(s);
    c.put32(toc - 0x7428, output);
    c.put32(output, object);
    game_unit::Kept kept(c);
    kept[13] = 0x124816;
    kept[31] = 0xdeb;
    for (Word back : {0x101192c0u, 0x10119934u}) {
        c.put32(duties, 0x04030201);
        c.set({{13, 0}, {31, 0}});
        game_unit::clear_official_duties(c, kept, back);
        require(!c.u32(duties) && c.lr() == return_sentinel && s.pc == back &&
                    c.r(13) == kept[13] && c.r(31) == kept[31], "Daily caller context");
    }

    constexpr Word second = output + 16;
    const auto grades = [&] { return owner::Grades{c, owner::current(c), {c.u32(count + 4)}}; };
    c.put_f32(records + 44, 5.25f);
    c.put8(records + 56, 7);
    require(grades().average(0x101be4b4) == 5.25 && grades().last(0x101be4d8) == 7, "First grade");
    c.put32(output, second);
    c.put32(second, records + 100);
    c.put32(count + 4, other);
    c.put8(records + 136, 0xfe);
    c.put16(records + 132, 4);
    require(grades().last(0x101c02e8) == -2, "Signed grade or stale row");
    grades().reset(0x101be808);
    require(!c.u16(records + 132) && c.f32(records + 44) == 5.25f, "Updated stale manager");
    const auto& d = officials_manager_diagnostics(s);
    require((profile ? d.profile_original_calls : d.returns)[owner::Index::find(0x102d15d0)] == 2,
            "Daily route count");
}

void verify(bool profile) {
    check_consumers(profile);
    check_persistence();
    const auto diagnostics = [](State& s) -> auto& { return officials_manager_diagnostics(s); };
    const auto check = [&](routes::Invocation site, auto invoke) {
        routes::check_consumer<owner::Index>(
            site, profile, [](Word pc) { return input(pc); }, diagnostics,
            [&](guest::Cpu& c) { invoke(c, site.back); });
    };
    for (Word back : {0x101192c0u, 0x10119934u})
        check({0x102d15d0, back, {object}},
              [](guest::Cpu& c, Word site) { owner::begin_day(c, {object}, site); });

    const auto grades = [](guest::Cpu& c) { return owner::Grades{c, {object}, {official}}; };
    check({0x102d58c0, 0x101be4b4, {object, official}},
          [&](guest::Cpu& c, Word site) { grades(c).average(site); });
    for (Word back : {0x101be4d8u, 0x101be844u, 0x101be554u, 0x101c02e8u})
        check({0x102d5880, back, {object, official}},
              [&](guest::Cpu& c, Word site) { grades(c).last(site); });
    check({0x102d51a0, 0x101be808, {object, official}},
          [&](guest::Cpu& c, Word site) { grades(c).reset(site); });
    routes::check_routes(owner::entries, diagnostics, try_modern_officials_manager, 0x102d5b30, 8, 110, profile,
                         {0x102d58f0, 0x102d5970, 0x102d59e0}, routes::Probes::all);
}
} // namespace cm::checks::officials_manager
int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::officials_manager::verify(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
