#include "fixture.hpp"
#include "compat/news/word.hpp"
#include "compat/record_utils/query.hpp"
#include "support/consumer_routes.hpp"
namespace cm::checks::record_utils {
void check_word_services(bool original) {
    // On an exhausted budget only the registered C++ hooks can return.
    // A selection override or a checker filter must reach the first
    // instruction of the actual NEWS page instead.
    enum class Mode { complete, boundary, filtered, probe };
    for (bool writing : {false, true}) {
        const Word entry = writing ? 0x102cb4b0 : 0x102cb570, back = writing ? 0x1030ddcc : 0x1030dfd4;
        const Word parent = writing ? 0x1030dcd0 : 0x1030dee0;
        for (auto mode : {Mode::complete, Mode::boundary, Mode::filtered, Mode::probe}) {
            constexpr Word value = 0xf004c018, slot = 4, field = notice + 8 + slot * 4;
            auto state = input(parent, notice, slot, value);
            auto& s = *state;
            guest::Cpu c(s);
            c.put32(field, writing ? 0 : value);
            if (mode != Mode::complete) s.budget = 0;
            RoutineChecker reject([](Word) { return false; }, 0, 0);
            Scope<RoutineChecker> filter(routine_checker, mode == Mode::filtered ? &reject : nullptr);
            const auto probe = +[](State& target) {
                guest::Cpu cpu(target);
                cpu.set(3, target.pc);
                cpu.finish();
                return true;
            };
            Scope<bool(State&)> intercept(dispatch_probe, mode == Mode::probe ? probe : nullptr);
            bool stopped = false;
            try {
                owner::Call call(s, parent, nullptr);
                if (writing) news::PayloadWord::write(call, back);
                else news::PayloadWord::read(call, back);
            } catch (const std::runtime_error& error) {
                if (std::string_view(error.what()) != "Native instruction budget exhausted") throw;
                stopped = true;
            }
            require(stopped == (mode == Mode::filtered || (original && mode == Mode::boundary)),
                    "Wrong news word owner");
            require(c.sp() == stack && c.r(2) == toc && c.lr() == back && !s.dispatch_scope && !s.native_scope &&
                        reject.totals().empty(), "News field continuation");
            if (stopped || mode == Mode::probe) {
                require(s.pc == (stopped ? entry : back) && s.executed == unsigned(stopped) &&
                            c.r(3) == (stopped ? notice : entry) && c.u32(field) == (writing ? 0 : value),
                        "News field stop or probe");
            } else {
                require(s.pc == back && bool(s.executed) == original && c.r(3) == (writing ? 1 : value) &&
                            c.u32(field) == value, "News field round trip");
            }
        }
    }
}
void verify(bool profile) {
    const auto diagnostics = [](State& s) -> auto& { return record_utils_diagnostics(s); };
    const auto check = [&](routes::Invocation site, auto invoke) {
        routes::check_consumer<owner::Index>(
            site, profile, [](Word pc) { return input(pc); }, diagnostics,
            [&](guest::Cpu& c) { invoke(c, site.back); });
    };
    // Expected words are independent of the order in query.hpp.
    check({0x1030d4a0, 0x1000ee1c, {source, club, record}},
          [](guest::Cpu& c, Word back) { owner::summarize(c, source, club, {record}, back); });
    check({0x1030d6e0, 0x1045559c, {source, record}},
          [](guest::Cpu& c, Word back) { owner::identify(c, source, {record}, back); });
    check({0x1030e790, 0x10453934, {record}}, [](guest::Cpu& c, Word back) { owner::outcome(c, {record}, back); });
    const auto compare = [&](Word entry, Word back, owner::Comparison by) {
        check({entry, back, {record, previous}},
              [&](guest::Cpu& c, Word ret) { owner::compare(c, by, {record}, {previous}, ret); });
    };
    compare(0x1030d860, 0x10453f68, owner::Comparison::win);
    compare(0x1030d960, 0x1000f624, owner::Comparison::defeat);
    compare(0x1030da60, 0x10455240, owner::Comparison::goals);
    const owner::NewsFields news{notice, cursor};
    const auto pair = [&](auto row, Word write, Word read, Word put, Word get) {
        check({write, put, {record, notice, cursor}}, [&](guest::Cpu& c, Word back) { news.write(c, row, back); });
        check({read, get, {notice, cursor, record}}, [&](guest::Cpu& c, Word back) { news.read(c, row, back); });
    };
    pair(owner::MatchRecord{record}, 0x1030dcd0, 0x1030dee0, 0x1001c498, 0x1001cd38);
    pair(owner::PersonRecord{record}, 0x1030e110, 0x1030e2a0, 0x10461ca8, 0x104624b8);
    pair(owner::DatedTotal{record}, 0x1030e450, 0x1030e5d0, 0x10461bcc, 0x104623e0);
    routes::check_routes(owner::entries, diagnostics, try_modern_record_utils, 0x1030eb80, 0, 260, profile, {},
                         routes::Probes::all);
}
} // namespace cm::checks::record_utils
int main(int argc, char** argv) try {
    if (argc == 2 && std::string_view(argv[1]) == "--original-news") {
        cm::checks::record_utils::check_word_services(true);
        return 0;
    }
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::record_utils::check_word_services(false);
    cm::checks::record_utils::verify(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
