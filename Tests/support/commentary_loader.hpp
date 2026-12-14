#pragma once
#include "commentary_source.hpp"
#include "compat/match/commentary_loader.hpp"

namespace cm::checks::commentary::loading {
using match_event::native::load_catalog;
inline const std::string row = "=3,1,2,3,4,5,6,7,8\n";
inline const std::string variant = row + ">5,700, tone\n";
inline const std::string message = variant + "G One <P>\nR Two <T>\n";

inline auto check(const Source& source, Plan plan = {}) {
    plan.reply = source;
    return compare(*source.prepare(), load_catalog, plan);
}

inline void languages() {
    for (auto lang : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 127u, 128u, 255u, 0x10002u}) {
        const Source same{.first_language = lang, .previous = std::uint8_t(lang), .loaded = 0x80};
        auto unchanged = check(same, {.mutation = true});
        require(unchanged->memory.read<4>(language_calls) == 1 && !unchanged->memory.read<4>(opened) &&
                unchanged->memory.read<4>(catalog) == 0xabababab, "Reopened loaded catalog");
        for (const bool missing : {false, true}) {
            const Source changed{.first_language = lang ^ 1, .language = lang, .previous = lang, .loaded = 1,
                                 .missing_local = missing, .empty = true};
            const auto state = check(changed, {.mutation = true});
            auto& m = state->memory;
            const bool localized = std::uint8_t(lang) >= 2 && std::uint8_t(lang) <= 10;
            require(m.read<4>(language_calls) == 2 && m.read<1>(toc - 0x390c) == std::uint8_t(lang) &&
                    m.read<1>(toc - 0x3903) == 1 && m.read<4>(opened) == 1u + (missing && localized),
                    "Language reload or fallback order");
            require(m.read<4>(catalog + 8) == fallback && m.read<2>(catalog + 12) == 1 &&
                    m.read<2>(catalog + 14) == 0xabab && m.read<4>(catalog + 16) == 0 &&
                    m.read<4>(event_row(676) + 8) == fallback, "Default line or untouched padding");
        }
    }
    auto absent = check({.empty = true, .all_missing = true});
    require(absent->memory.read<4>(notifications) == 677, "Missing event warning count");
    check({.language = 2, .missing_local = true, .missing_default = true}, {.stop_on = 0x1076f7d0});
    check({.missing_default = true}, {.fault = true});
    auto close = check({.fail_close = true});
    require(close->r<4>(12) == UINT32_MAX, "Lost catalog close error");
}

inline void records() {
    const std::string first = "# comment\n\r\n?ignored\n= \r3, 0, 1, 1, 3, 14, 7, 1, 0,0\n"
                              "> \r5, 100, \rabc\nG \r<X> <A> <M>\nr \r<d> <Q>\n";
    auto state = check({.data = first + ">2,4,\ng a,b\nR trail\n=676,1,3,5,2,-9,7,8,9\n>21,4,xx\nG cc",
                        .first_language = 3, .language = 6, .missing_sound = true});
    auto& m = state->memory;
    const auto table = Word(m.read<4>(event_row(3) + 8));
    require(table != line_heap && m.read<2>(event_row(3) + 12) == 2 && m.read<4>(event_row(3) + 16) == 35 &&
            m.read<2>(table) == 10 && m.read<2>(table + 0x10c) == 25, "Moved variant weights");
    require(m.read<1>(event_row(3) + 4) == 11 && m.read<1>(event_row(676) + 4) == 0, "History depth clamp");
    require(value_at(m, table + 4) == "abc" && value_at(m, m.read<4>(table + 0x104)) == "<X> <A> <M>" &&
            value_at(m, m.read<4>(table + 0x108)) == "<d> <Q>" &&
            value_at(m, m.read<4>(table + 0x10c + 0x104)) == "a,b", "Catalog text after realloc");
    require(!m.read<4>(exits), "Valid records terminated");
    auto no_sound = check({.data = message, .check_sound = false});
    require(no_sound->memory.read<4>(notifications) == 12, "Disabled sound validation");
    std::string letters;
    for (int i = 'C'; i <= 'y'; ++i) letters += std::string("<") + char(i);
    letters += "<B<z<\xff<";
    auto tokens = check({.data = variant + "g" + letters + "\nR" + letters + "\n"});
    require(tokens->memory.read<4>(notifications) == 12 + 2 * (55 - 18 + 4), "Live/report token tables");
    for (auto tail : {"", "#", "\n", "\r", "!", "%\nH\nz", "=", "=2", "=676,1,2,3,4,5,6,7,8", "=4, , , , , , , , ",
                      "=4,1,1,1,1,1,1,1,1,more", "=0,1,2,3,4,255,6,7,0\r\n"})
        check({.data = tail}, {.mutation = true});
    for (auto tail : {">6", ">7,3", ">7,3, ", ">-1,2,xyz", ">32767,123, \r\nG\nR\n", ">-32768,65535,x\nG one\n"})
        check({.data = row + tail}, {.mutation = true});
    for (auto tail : {"G", "R", "G \r\nR ", "g first|second", "r no newline", "G <a", "R \x80\xff"})
        check({.data = variant + tail}, {.mutation = true});
    for (auto freq : {"-32768", "-1", "1", "2", "1024", "32767", "65535"}) {
        const auto result = check({.data = message + ">" + freq + ",5,\nG ok\n"}, {.mutation = true});
        require(!result->memory.read<4>(exits), "Unexpected frequency error");
    }
    for (auto tail : {">", ">0,4,\n", ">65536,4,\n", ">bad,4,"})
        check({.data = row + tail}, {.zero_divisor = true});
}

inline void errors() {
    for (auto data : {row + row, variant + row, std::string("=-1"), std::string("=677"), std::string(">1,4,\n"),
                      std::string("G"), std::string("R"), row + "G", row + "R", message + "G", message + "R"}) {
        const Source bad{.data = data};
        check(bad, {.stop_on = 0x1076f7d0});
    }
    for (auto data : {row + row, variant + row, std::string("=-1"), std::string("=677"), std::string(">1,4,\n"),
                      message + "G", message + "R"}) {
        auto state = check({.data = data}, {.mutation = true});
        require(state->memory.read<4>(exits), "Missing controlled catalog termination");
    }
    for (const Source& source : {Source{.data = variant, .fail_table = true},
                                 Source{.data = variant + "G a", .fail_text = true},
                                 Source{.data = variant + "R b", .fail_text = true}}) {
        check(source, {.stop_on = 0x1076f7d0});
        check(source, {.fault = true});
    }
    for (auto target : {0x10727880u, 0x10746280u, 0x10739de0u, 0x10775c10u, 0x1077f6a0u, 0x1077f670u,
                        0x107751b0u, 0x1077dda0u, 0x10739d60u, 0x1077dbd0u, 0x10775130u, 0x1077dbf0u,
                        0x10727890u, 0x1077b720u, 0x10739890u, 0x10768810u, 0x10769b60u, 0x107766f0u})
        check({.data = variant + "G <E>\nR record\n"}, {.stop_on = target});
    check({.first_language = 1}, {.stop_on = 0x101fee90});
    frame_faults(entry, load_catalog);
}

inline void live_changes() {
    const auto replace_depth = [](State& s, Effects& log, Word at, unsigned) {
        if (!log.mutated && at == event_row(3) + 4) {
            log.mutated = true;
            s.memory.write<1>(at, 32);
        }
    };
    auto depth = check({.data = message}, {.change = replace_depth});
    require(depth->memory.read<1>(event_row(3) + 4) == 11, "Depth not reloaded after lower clamp");

    const auto move_weights = [](State& s, Effects& log, Word at, unsigned) {
        if (!log.mutated && at == line_heap && std::ranges::any_of(log.log, [](const auto& item) {
                return item.kind == 2 && item.address == event_row(3) + 16 && item.value == 50;
            })) {
            log.mutated = true;
            s.memory.write<4>(event_row(3) + 8, weights);
            s.memory.write<2>(weights, 0xfffb);
        }
    };
    auto moved = check({.data = message}, {.change = move_weights});
    require(moved->memory.read<2>(line_heap) == 10 && moved->memory.read<4>(event_row(3) + 16) == 0xfffffffbu,
            "Stale table or unsigned weight");
    const auto change_language = [](State& s, Effects& log, Word at, unsigned) {
        if (!log.mutated && at == toc - 0x390c) {
            log.mutated = true;
            s.memory.write<1>(toc - 0x3903, 1);
        }
    };
    auto skipped = check({.data = message}, {.change = change_language});
    require(!skipped->memory.read<4>(opened), "Catalog ignored the live loaded flag");

    Source source{.data = message, .language = 3};
    // A redirected bctr follows its new target with the current frame.
    // The epilogue must return without opening or closing another file.
    for (const Word slot : {language_table + 3 * 4, playback_table + ('P' - 'C') * 4, history_table + ('T' - 'C') * 4}) {
        auto s = source.prepare();
        s->memory.write<4>(slot, 0x102061f8);
        compare(*s, load_catalog, {.reply = source, .mutation = true});
    }
    // A target aligned to the language arm stride can still be outside
    // the table. The first instruction there reads the unmapped 12(r18).
    auto beyond = source.prepare();
    beyond->wr<4>(18 * 4, 0);
    beyond->memory.write<4>(language_table + 3 * 4, 0x10205b5c);
    compare(*beyond, load_catalog, {.reply = source, .fault = true});
    const Source redirected{.data = variant + "G <P> <Q>\nR <T>\n"};
    auto swapped = redirected.prepare();
    swapped->memory.write<4>(playback_table + ('P' - 'C') * 4, 0x10205d6c);
    swapped->memory.write<4>(playback_table + ('Q' - 'C') * 4, 0x10205dc8);
    compare(*swapped, load_catalog, {.reply = redirected, .mutation = true});
    for (const auto slot : {0x5298u, 0x52b4u, 0x52b8u, 0x52bcu, 0x7bb8u}) {
        auto s = source.prepare();
        s->memory.write<4>(toc - slot, slot == 0x5298 ? fixture + 0x90000 - 10 : 0);
        compare(*s, load_catalog, {.reply = source, .fault = true});
    }
}
inline void cases() {
    languages();
    records();
    errors();
    live_changes();
    // At 0x102059ec r6 can only be a space or CR. It cannot also be
    // EOF without an intervening read, so the branch at 0x102059f0
    // always skips 0x102059f4. The other 1,297 sites must be reached.
    const auto& result = totals.at(entry);
    require(result.reached.size() == 1297 && !result.reached.contains(0x102059f4) &&
            result.faults && result.interrupted && result.changed >= 3, "Incomplete catalog boundaries");
    report(entry, 1121, {0x101fee90, 0x10727880, 0x10727890, 0x10739890, 0x10739d60, 0x10739de0,
                         0x10746280, 0x10768810, 0x10769b60, 0x1076f7d0, 0x10775130, 0x107751b0,
                         0x10775c10, 0x107766f0, 0x1077b720, 0x1077dbd0, 0x1077dbf0, 0x1077dda0,
                         0x1077f670, 0x1077f6a0});
    require(result.called == result.dependencies, "Unverified dependency on a catalog stop");
    std::cout << "Catalog sites including matched stops=" << result.reached.size() << '\n';
}
} // namespace cm::checks::commentary::loading
