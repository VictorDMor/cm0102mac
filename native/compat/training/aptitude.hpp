#pragma once
#include "call.hpp"
#include "database_adapter.hpp"
#include "engine/training/aptitude.hpp"

namespace cm::aot::training {

namespace detail {
// The jump tree leaves the last signed pivot comparison in CR0 at
// every rating query, and on the error path before the first dialog.
inline int comparison_pivot(std::int16_t request) {
    if (request == 32) return 32;
    if (request < 32) {
        if (request <= 4) return request == 4 ? 4 : request < 2 ? 1 : 2;
        return request < 16 ? 8 : 16;
    }
    if (request == 512) return 512;
    if (request > 512) return 2048;
    return request < 128 ? 64 : 128;
}

class AptitudeQuery {
    Call& call;
    guest::Cpu& c;
    Person person;
    Player player;

    Word attribute(Word field) const { return c.u8(player.address + field); }
    Word query(Word field, Word back) {
        c.set(4, attribute(field));
        c.set(3, player.address);
        call.owned<try_modern_database>(0x100d2e60, back);
        return Word(std::int8_t(c.r(3)));
    }
    // The first result is extended after loading the second argument.
    Word first_pair(Word first, Word second, Word back) {
        const auto score = query(first, back);
        c.set(4, attribute(second));
        c.set({{30, score}, {3, player.address}});
        call.owned<try_modern_database>(0x100d2e60, back + 16);
        return Word(std::int8_t(c.r(3)));
    }
    Word adaptability() const { return c.u8(person.address + 0x61); }

    Word average(rules::Ratings scores) {
        const auto sum = Word(scores.sum);
        if (scores.count == 5) call.carry(Call::high(0x66666667, sum), 1);
        // The division by four ends in addze. Its carry replaces the
        // shift carry only when the shifted word plus that bit wraps.
        else if (scores.count == 4)
            c.s.wr<1>(guest::reg::xer_ca, scores.sum < 0 && scores.sum > -4);
        else
            call.carry(sum + (sum >> 31), 1);
        return Word(scores.mean());
    }

public:
    AptitudeQuery(Call& call, Person person, Player player) : call(call), c(call.cpu), person(person), player(player) {}

    Word evaluate(rules::Aptitude kind) {
        using enum rules::Aptitude;
        switch (kind) {
        case goalkeeper: {
            const auto handling = first_pair(0x39, 0x2a, 0x103d5654);
            c.set(0, attribute(0x35));
            c.set(4, handling);
            return average(rules::ratings(c.r(30), handling, c.r(0), adaptability()));
        }
        case defender: {
            const auto second = first_pair(0x32, 0x3e, 0x103d56a0);
            c.set(0, adaptability());
            c.set(5, second);
            c.set(4, attribute(0x39));
            c.set({{3, player.address}, {31, Word(std::int8_t(c.r(0)))}, {30, second + c.r(30)}});
            call.owned<try_modern_database>(0x100d2e60, 0x103d56cc);
            return average({std::int32_t(c.r(30)) + std::int32_t(c.r(31)) + std::int8_t(c.r(3)), 4});
        }
        case midfield:
        case forward: {
            const auto second =
                kind == midfield ? first_pair(0x32, 0x37, 0x103d56f4) : first_pair(0x33, 0x27, 0x103d575c);
            c.set(4, attribute(kind == midfield ? 0x3f : 0x36));
            c.set(5, second);
            c.set(0, attribute(0x40));
            c.set(3, 0x66660000);
            c.set(6, adaptability());
            const auto scores = rules::ratings(c.r(30), second, c.r(4), c.r(0), c.r(6));
            c.set({{4, second + c.r(30) + Word(std::int8_t(c.r(4)))}, {5, Word(std::int8_t(c.r(6)))}});
            return average(scores);
        }
        case left:
        case right:
            c.set(3, adaptability());
            return average(rules::ratings(c.r(3), attribute(kind == left ? 0x30 : 0x3b)));
        case centre:
            // The only path which returns the byte without sign extension.
            return adaptability();
        case invalid:
            call.report(c.r(30), c.r(29), {0x943, 0x40, 0x38, 0x103d5828});
            c.set(4, c.toc(slot::running));
            c.set({{0, 0}, {3, 0}});
            c.put8(c.r(4), 0);
            return 0;
        }
    }
};
} // namespace detail

inline void position_aptitude(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d55a0, services);
    auto& c = call.cpu;
    const Person person{c.r(4)};
    const auto request = std::int16_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.set(31, person.address);
    call.spill(30);
    c.set(30, c.toc(slot::literals));
    call.spill(29);
    c.set(29, c.toc(slot::messages));
    call.spill(28);
    call.save_link();
    c.set(0, Word(request));
    c.compare(0, request, 32);
    call.allocate_frame(0x70);
    const Player player{person.player(c)};
    c.set(28, player.address);
    c.compare(0, request, detail::comparison_pivot(request));
    detail::AptitudeQuery query(call, person, player);
    call.restore<28>(0x70, query.evaluate(rules::aptitude(request)));
}
} // namespace cm::aot::training
