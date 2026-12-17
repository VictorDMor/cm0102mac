#pragma once
#include "call.hpp"
#include "layout.hpp"
#include "engine/records/result.hpp"

namespace cm::aot::record_utils {
namespace scores {
using engine::records::Score;
enum class Margin { win, defeat };

// For the heaviest defeat, compare both results from the opponents'
// perspective. The previous record is read only after a qualifying result.
inline bool better(Call& call, Margin kind) {
    auto& c = call.cpu;
    constexpr auto goals = MatchRecord::scored, against = MatchRecord::conceded;
    const bool win = kind == Margin::win;
    const auto first = c.r(3), second = c.r(4);
    c.set(win ? 5 : 0, c.u8(first + goals));
    c.set(win ? 0 : 5, c.u8(first + against));
    const Score candidate{std::int8_t(c.r(5)), std::int8_t(c.r(0))};
    c.set({{5, Word(candidate.scored)}, {3, Word(candidate.conceded)}});
    if (win)
        c.compare(0, candidate.scored, candidate.conceded);
    else
        c.compare(0, candidate.conceded, candidate.scored);
    if (!candidate.won()) return false;

    c.set(0, c.u8(second + (win ? against : goals)));
    c.set(6, Word(candidate.margin()));
    c.set(4, c.u8(second + (win ? goals : against)));
    const Score held{std::int8_t(c.r(4)), std::int8_t(c.r(0))};
    c.set({{0, Word(held.scored)}, {3, Word(held.margin())}});
    c.compare(0, candidate.margin(), held.margin());
    if (candidate.margin() == held.margin()) c.compare(0, candidate.scored, held.scored);
    return candidate.beats(held);
}
} // namespace scores

inline void bigger_win(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1030d860, services);
    call.small_frame();
    if (!call.cpu.r(3) || !call.present(call.cpu.r(4))) return call.missing(0xa9, 0x1030d8a4);
    call.restore<30>(0x70, scores::better(call, scores::Margin::win));
}
inline void heavier_defeat(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1030d960, services);
    call.small_frame();
    if (!call.cpu.r(3) || !call.present(call.cpu.r(4))) return call.missing(0xd8, 0x1030d9a4);
    call.restore<30>(0x70, scores::better(call, scores::Margin::defeat));
}
inline void more_goals(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1030da60, services);
    call.small_frame();
    auto& c = call.cpu;
    const auto first = c.r(3), second = c.r(4);
    if (!first || !call.present(second)) return call.missing(0x107, 0x1030daa4);
    c.set(6, c.u8(first + MatchRecord::scored));
    c.set(5, c.u8(second + MatchRecord::conceded));
    const auto scored = std::int8_t(c.r(6)), held_against = std::int8_t(c.r(5));
    c.set({{6, Word(scored)}, {5, Word(held_against)}, {0, Word(scored + held_against)}});
    call.record(c.r(0));
    if (!engine::records::compare_totals(scored, held_against)) return call.restore<30>(0x70, 0);
    c.set(3, c.u8(first + MatchRecord::conceded));
    const scores::Score candidate{scored, std::int8_t(c.r(3))};
    const scores::Score held{c.i8(second + MatchRecord::scored), held_against};
    c.set(4, Word(candidate.total()));
    // The signed comparison leaves a carry from its intermediate shift.
    call.carry(Word(candidate.total() ^ held.total()), 1);
    call.restore<30>(0x70, candidate.total() > held.total());
}
inline void result_code(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x1030e790, services);
    call.small_frame();
    auto& c = call.cpu;
    if (!c.r(3)) return call.missing(0x25a, 0x1030e7cc);
    c.set(5, c.u8(c.r(3) + MatchRecord::scored));
    c.set(4, c.u8(c.r(3) + MatchRecord::conceded));
    const scores::Score score{std::int8_t(c.r(5)), std::int8_t(c.r(4))};
    c.compare(0, score.scored, score.conceded);
    if (score.level() && score.scored > 0) call.record(Word(score.scored));
    call.restore<30>(0x70, Word(score.result_code()));
}
} // namespace cm::aot::record_utils
