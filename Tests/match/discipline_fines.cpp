#include "comp_stats_adapter.hpp"
#include "match_replay.hpp"
#include "press_news_adapter.hpp"
#include "rule_fixes.hpp"
#include "support/isolated_oracle.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::fines {
using namespace cm::checks::isolated;
constexpr Word match = world_scratch, summary = match + 0x100, row = match + 0xf00;
constexpr Word result = 0x104537b0;

enum class Card { none, yellow, red };

// A goalless match avoids winning and losing streak draws. Keep real
// accounts and the news service, changing only the home discipline total.
void exercise(const State& base, Word tier, Word points, Word salt, bool original, Card card = Card::yellow,
              unsigned games = 1) {
    auto s = clone(base);
    guest::Cpu c(*s);
    const Word clubs = c.u32(c.toc(-0x7be8)), home = clubs + 1723 * 584, away = clubs + 550 * 584;
    const Word league = c.u32(home + 48), competition = c.u32(c.u32(c.toc(-0x7b5c)) + 4 * c.u32(league));
    const Word stats = c.u32(competition + 8), standing = c.u32(c.u32(c.toc(-0x79f0))) + 1723 * 76 + 64;
    const Word account = c.u32(c.u32(c.toc(-0x7ab8))) + 1723 * 0x168;
    require(c.u32(home) == 1723 && c.u32(league) == 7 && stats && c.u32(account + 8) == 1723, "League and account");
    c.put16(home + 492, 9047);
    c.put32(match, 7);
    c.put32(match + 20, league);
    c.put32(match + 28, home);
    c.put32(match + 32, away);
    c.put8(match + 58, 2);
    for (Word i = 69; i < 75; ++i) c.put8(match + i, -1);
    for (Word side : {0, 1})
        for (Word i = 0; i < 20; ++i) c.put32(summary + side * 0x664 + 404 + i * 76, Word(-1));
    c.put32(stats + 0x5cc, row);
    c.put32(row, 1723);
    const Word penalty = card == Card::red ? 4 : card == Card::yellow ? 1 : 0;
    c.put8(row + 0x73, points - penalty);
    if (card != Card::none) c.put8(summary + (card == Card::red ? 0x130 : 0x12f), 1);
    c.put8(standing, (tier << 5) | 0x15);
    constexpr auto notice = press_news::Index::find(0x100ed700);
    for (unsigned game = 0; game < games; ++game) {
        const Word cursor = c.u32(c.toc(-0x7b84));
        require(cursor + 2 <= c.u32(c.toc(-0x7b88)), "Pool available");
        c.put16(cursor + 2, 0);
        c.put32(c.toc(-0x7b90), salt);
        const auto before = press_news_diagnostics(*s).returns[notice];
        const auto balance = c.u64(account);
        const Word season = c.u32(account + 0x88), all = c.u32(account + 0x128);
        c.set({{3, stats}, {4, match}, {5, summary}, {6, 0}, {7, 0}});
        c.set_lr(return_sentinel);
        s->pc = result;
        s->budget = s->executed + 5'000'000;
        try {
            if (original) comp_stats_run_original(*s, result);
            else run_until(*s, return_sentinel);
        } catch (...) {
            std::cerr << "Tier " << tier << " points " << points << " original " << original
                      << " pc " << hex_address(s->pc) << " lr " << hex_address(c.lr()) << '\n';
            throw;
        }
        require(s->pc == return_sentinel && c.r(3) == 1 &&
                c.u8(row + 0x73) + 4u * c.u8(row + 0x74) == points, "Competition result and total card points");
        const bool draw = card != Card::none && tier >= 3 && points > 140 && (tier == 3 || (!original && rule_fixes_enabled()));
        const Word amount = card == Card::none ? 0 : tier == 0 && points > 65 ? 29641 : tier == 1 && points > 90 ? 55235 :
                            (tier == 2 && points > 115) || (draw && !salt) ? 115470 : 0;
        const Word next = tier + (amount && tier < 4);
        require(c.u8(standing) == ((next << 5) | 0x15), "Tier or neighbouring flags");
        require(c.u32(c.toc(-0x7b84)) == cursor + 2 * draw, "One draw per eligible match");
        require(balance - c.u64(account) == amount && c.u32(account + 0x88) - season == amount &&
                c.u32(account + 0x128) - all == amount, "Single fine in balance and both ledgers");
        require(press_news_diagnostics(*s).returns[notice] - before == (amount != 0), "One notice per fine");
        tier = next;
        points += penalty;
    }
}
} // namespace cm::checks::fines

int main(int argc, char** argv) try {
    using namespace cm::checks::fines;
    require(argc == 3 && (std::string_view(argv[2]) == "--play" || std::string_view(argv[2]) == "--original") &&
            rule_fixes_enabled() == (std::string_view(argv[2]) == "--play"), "Expected week and rule mode");
    auto s = std::make_unique<State>();
    load_match_snapshot(*s, argv[1]);
    require(comp_stats_owns(result), "Production result entry");
    cm::checks::map_world_scratch(*s, match, 4096);
    guest::Cpu(*s).set(2, toc);
    for (bool original : {false, true}) {
        for (Word tier = 0; tier < 8; ++tier) {
            const Word limit = 65 + 25 * std::min(tier, 3u);
            exercise(*s, tier, limit, 0, original);
            exercise(*s, tier, limit + 1, 0, original);
            exercise(*s, tier, limit + 1, 1, original);
        }
        // Force three successful draws in a row. Only the first
        // payment changes the tier, from three to four.
        exercise(*s, 3, 141, 0, original, Card::yellow, 3);
        exercise(*s, 4, 144, 0, original, Card::red);
        exercise(*s, 4, 144, 0, original, Card::none);
    }
    std::cout << "Discipline thresholds, draws, flags and account entries verified\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
