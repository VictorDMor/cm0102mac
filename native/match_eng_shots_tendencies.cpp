// MATCH_ENG.CPP, 0x101df110: a side's attacking tendencies, written native-first (2026-12-05; CLAUDE.md's
// per-reader contract). For every player on the pitch eight ratings from his record (position flags,
// attributes, fitness, random draws) feed the side's seven tendency halfwords by his flag pattern; then the
// competition and the two teams' ratings scale them. Plain control flow and native locals. The guest sees
// what a reader reads: the match object's halfwords, each player's morale and condition, the pooled
// generator's cursor and salt, the calls out with their arguments, and the FPSCR (setjmp stores it; kept
// exact through tendency_detail::Arithmetic, published at every call out). The frame keeps the original's
// size so callees' frames fall where they did; nothing in it is read again (ref-week stack audit: no reader
// of bytes left during this routine). Same operations in the same order as the instruction-level rewrite it
// replaced (the 2026-11-04 NativeKernel version, in git history).
#include "match_eng_shots.hpp"
#include "match_eng_tendency_kernel.hpp"
#include "match_pl_adapter.hpp"
#include "match_phase_timing.hpp"
#include <bit>

namespace cm::aot::match_eng {
namespace {
using guest::Cpu;
using guest::Frame;

constexpr std::uint32_t tendencies_at = 0x1f4, morale_at = 0x36, condition_at = 0x50, record_at = 0x70, person_at = 0x6c;
// Table (doubles, TOC -0x52c4) and pool (singles, TOC -0x52c8) offsets used more than once.
constexpr std::uint32_t magic_at = 0x60, fitness_scale = 0x28, lowered = 0x44;

struct Tendencies {
    Cpu& c;
    tendency_detail::Arithmetic fp;
    const std::uint32_t match;
    const std::int32_t side;
    const std::uint32_t table, pool, assertion_text;
    const std::uint32_t rng_salt, rng_start, rng_end, rng_cursor;
    std::uint32_t player = 0;
    Tendencies(Cpu& cpu, std::uint32_t m, std::uint32_t s)
        : c(cpu), fp(cpu), match(m), side(std::int8_t(s)), table(cpu.toc(-0x52c4)), pool(cpu.toc(-0x52c8)),
          assertion_text(cpu.toc(-0x52cc)), rng_salt(cpu.toc(-0x7b90)), rng_start(cpu.toc(-0x7b8c)), rng_end(cpu.toc(-0x7b88)),
          rng_cursor(cpu.toc(-0x7b84)) {}

    double T(std::uint32_t at) const { return c.f64(table + at); }
    double P(std::uint32_t at) const { return double(c.f32(pool + at)); }
    double F(std::uint32_t at) const { return double(c.f32(player + at)); }
    std::uint32_t record() const { return c.u32(player + record_at); }
    std::int32_t record_byte(std::uint32_t at) const { return std::int8_t(c.u8(record() + at)); }
    // The compiler's int-to-double idiom: 0x43300000 over the integer with its sign flipped, less 2^52+2^31.
    static double biased(std::uint32_t value) { return std::bit_cast<double>(std::uint64_t(0x43300000u) << 32 | (value ^ 0x80000000u)); }
    double from_int(std::uint32_t value) { return fp.fsub(biased(value), T(magic_at)); }
    double from_int_single(std::uint32_t value) { return fp.fsubs(biased(value), T(magic_at)); }
    std::uint32_t tendency_address(std::uint32_t stat) const { return (std::uint32_t(side) << 1) + tendencies_at + 4 * stat; }

    // A call out: the FPSCR is the guest's for the callee.
    std::uint32_t call(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) {
        unsigned n = 3;
        for (const auto value : arguments) c.set(n++, value);
        fp.publish();
        c.call(entry, back);
        fp.reload();
        return c.r(3);
    }
    // 0x101d3c90: the pooled draw below `limit` (|limit| < 0x10000 here: 20 or a signed byte).
    std::int32_t draw(std::int32_t limit) {
        if (limit == 0) return 0;
        const auto next = c.u32(rng_cursor) + 2;
        c.put32(rng_cursor, next);
        if (next > c.u32(rng_end)) {
            c.put32(rng_cursor, rng_start);
            fp.publish();
            {
                Frame frame(c, 0x101d3c90, 0x70, {.lr = false});
                c.call(0x1077b770, 0x101d3ce4);
            }
            fp.reload();
            c.put32(rng_salt, c.r(3) & 0xffff);
        }
        const auto sum = std::uint32_t(c.u16(c.u32(rng_cursor))) + c.u32(rng_salt);
        const auto rest = std::int32_t(sum - std::uint32_t(std::int32_t(sum) / limit) * std::uint32_t(limit));
        return limit > 0 ? rest : -rest;
    }
    // 0x10239590: the work of the turn wears the player's condition (+0x50), not below the pool's floor.
    void consume_work(double work) {
        // A dispatch probe or a check run that wants the original sees the call itself.
        if (dispatch_probe || !match_pl_route_allowed(0x10239590)) {
            c.set(5, 0xffffffffu);  // the action: none
            c.set_f(1, work);
            call(0x10239590, 0x101df294, {player});
            return;
        }
        GuestNativeScope scope(c.s, 0x10239590);
        const auto singles = c.u32(c.r(2) - 0x51e0);
        unsigned factor = 0xcc;
        for (const auto [threshold, coefficient] : {std::pair{0xb8u, 0x64u}, std::pair{0xc0u, 0x5cu}, std::pair{0xc4u, 0xc8u}}) {
            const double condition = c.f32(player + condition_at), limit = c.f32(singles + threshold);
            fp.fcmp(0, condition, limit);
            if (condition > limit) { factor = coefficient; break; }
        }
        const double scaled = fp.fmuls(c.f32(singles + factor), work);
        const double before = c.f32(player + condition_at);
        const double cost = fp.fdivs(scaled, c.f32(singles + 0xbc));
        c.put_f32(player + condition_at, float(fp.fsubs(before, cost)));
        const double after = c.f32(player + condition_at), floor = c.f32(singles);
        fp.fcmp(0, after, floor);
        if (after < floor) c.put32(player + condition_at, c.u32(singles));
    }
    double fitness_share() { return fp.fdiv(F(condition_at), T(fitness_scale)); }
    void scale(double& rating, std::uint32_t at) { rating = fp.fmuls(rating, P(at)); }
    // Two draws, 20 and the record's byte 0x21: the second below the first lowers the rating.
    void lucky(double& rating) {
        const auto first = draw(20);
        const auto second = draw(record_byte(0x21));
        if (second < first) scale(rating, lowered);
    }
    // The stat term: the player's stat (halfword +4 of the record) times the coefficient the flags chose.
    void add_stat(double& rating, std::uint32_t coefficient_at) {
        const double coefficient = T(coefficient_at);
        const double converted = from_int(std::uint32_t(std::int32_t(c.i16(record() + 4))));
        rating = fp.fadds(rating, fp.frsp(fp.fmul(coefficient, converted)));
    }
    // A ladder of record bytes: above 15, below 6, below 10 (the order varies), each with its factor.
    struct Rung { std::uint32_t at; char test; std::int32_t limit; std::uint32_t factor; };
    void ladder(double& rating, std::initializer_list<Rung> rungs) {
        for (const auto& r : rungs) {
            const auto value = record_byte(r.at);
            const bool hit = r.test == '>' ? value > r.limit : r.test == 'L' ? value <= r.limit : value < r.limit;
            if (hit) { if (r.factor) scale(rating, r.factor); return; }
        }
    }
    std::int32_t byte_sum(std::initializer_list<std::uint32_t> offsets) {
        std::uint32_t total = 0;
        for (const auto at : offsets) total += c.u8(record() + at);
        return std::int8_t(total);
    }
    // += trunc(coefficient * rating) into tendency `stat` (coefficient 0: the rating itself).
    void bump(std::uint32_t stat, std::uint32_t coefficient_at, double rating) {
        const auto address = match + tendency_address(stat);
        const auto old = std::uint32_t(std::int32_t(c.i16(address)));
        const double term = coefficient_at ? fp.fmul(T(coefficient_at), rating) : rating;
        const auto low = std::uint32_t(fp.fctiwz(0, term));
        c.put16(address, old + low);
    }
    // A tendency halfword at `from` written, scaled, at `to`: trunc(coefficient * stat).
    void scale_half(bool double_coefficient, std::uint32_t from, std::uint32_t to, std::uint32_t coefficient_at) {
        const auto old = std::uint32_t(std::int32_t(c.i16(match + from)));
        const double coefficient = double_coefficient ? T(coefficient_at) : P(coefficient_at);
        const double raw = biased(old), magic = T(magic_at);
        const double product = double_coefficient ? fp.fmul(coefficient, fp.fsubs(raw, magic))
                                                  : fp.fmuls(coefficient, fp.fsubs(raw, magic));
        c.put16(match + to, std::uint32_t(fp.fctiwz(0, product)));
    }
    std::uint32_t indexed(std::uint32_t offset) const { return (std::uint32_t(side) << 1) + offset; }
    void scale_double(std::uint32_t at, std::uint32_t coefficient_at) { scale_half(true, at, at, coefficient_at); }
    void scale_single(std::uint32_t from, std::uint32_t to, std::uint32_t coefficient_at) { scale_half(false, from, to, coefficient_at); }

    struct Ratings { double first, second, third, fourth, sixth, seventh, eighth; };

    // One player on the pitch; false after the assertion (a player without a person record) ends the routine.
    bool visit(Frame& frame) {
        if (std::int8_t(c.u8(player + 0x19)) < 0) return true;
        if (c.u32(player + person_at) == 0) {
            fp.publish();
            guest::report_assertion(c, {.at = 0x101df21c, .file = assertion_text + 0x45, .format = assertion_text + 0x53,
                                        .title = assertion_text + 0x60, .name = frame.at(0x41), .extension = frame.at(0x3c), .line = 0x181f});
            fp.reload();
            return false;
        }
        Ratings r{};
        // --- rating 1 ---
        consume_work(from_int_single(std::uint32_t(0x1e - record_byte(0x3c))));
        const auto flags = std::int32_t(std::int16_t(call(0x10289560, 0x101df29c, {player})));
        const auto test = [&](std::int32_t mask) { return (flags & mask) != 0; };
        {
            const double share = fitness_share();
            double sum = fp.fadds(F(0xd0), F(0xe0));
            sum = fp.fadds(F(0x80), sum);
            sum = fp.fadds(F(0xc4), sum);
            sum = fp.fadds(P(0x2c), sum);
            double blend = fp.multiply_add<0x101df2dc>(sum, P(0x54), P(0x50));
            blend = fp.fadd(blend, share);
            r.first = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        if (record() != 0) {
            r.first = fp.fadds(r.first, from_int_single(std::uint32_t(record_byte(0x2f) >> 2)));
            add_stat(r.first, test(4) || test(2) ? 0x1c0 : test(8) ? 0x1f0 : 0x1f8);
            ladder(r.first, {{0x32, '>', 0xf, 0x58}, {0x32, '<', 0x6, 0x5c}, {0x32, '<', 0xa, 0x60}});
            ladder(r.first, {{0x3c, '>', 0xf, 0x58}, {0x3c, '<', 0x6, 0x64}, {0x3c, '<', 0xa, 0x5c}});
            ladder(r.first, {{0x44, '>', 0xf, 0x68}, {0x44, '<', 0x6, 0x5c}, {0x44, '<', 0xa, 0x60}});
            ladder(r.first, {{0x3e, '>', 0xf, 0x58}, {0x3e, '<', 0x6, 0x5c}, {0x3e, '<', 0xa, 0x60}});
            ladder(r.first, {{0x1e, '>', 0xf, 0x58}, {0x1e, '<', 0x6, 0x5c}, {0x1e, '<', 0xa, 0x60}});
            ladder(r.first, {{0x2e, '>', 0xf, 0x68}, {0x2e, '<', 0x6, 0x5c}, {0x2e, '<', 0xa, 0x60}});
            ladder(r.first, {{0x2b, '>', 0xf, 0x68}, {0x2b, '<', 0x6, 0x5c}, {0x2b, '<', 0xa, 0x60}});
            const auto pair = byte_sum({0x36, 0x1b});
            if (pair > 0x23) scale(r.first, 0x68);
            else if (pair < 0xa) scale(r.first, 0x64);
            else if (pair < 0x14) scale(r.first, 0x60);
            lucky(r.first);
        }
        // --- rating 2 ---
        {
            const double share = fitness_share();
            double sum = fp.fmuls(P(0x18), F(0xc8));
            sum = fp.multiply_add<0x101df778>(P(0x18), F(0xf4), sum);
            sum = fp.fadds(F(0xa0), sum);
            sum = fp.fadds(F(0xac), sum);
            sum = fp.multiply_add<0x101df784>(T(0x1b8), F(0x90), sum);
            sum = fp.fadd(T(0x130), sum);
            double blend = fp.multiply_add<0x101df794>(sum, T(0x90), T(0x200));
            blend = fp.fadd(blend, share);
            r.second = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        if (record() != 0) {
            add_stat(r.second, test(0x40) ? 0x1c0 : test(0x20) ? 0x208 : test(0x10) ? 0x210 : test(8) ? 0x218 : 0x1f8);
            ladder(r.second, {{0x44, '>', 0xf, 0x58}, {0x44, 'L', 0x5, 0x6c}});
            ladder(r.second, {{0x3c, '>', 0xf, 0x68}, {0x3c, 'L', 0x5, 0x5c}});
            ladder(r.second, {{0x35, '>', 0xf, 0x70}, {0x35, 'L', 0x5, 0x64}});
            ladder(r.second, {{0x37, '>', 0xf, 0x74}, {0x37, '<', 0x6, 0x78}, {0x37, '<', 0xa, 0x6c}});
            ladder(r.second, {{0x43, '>', 0xf, 0x74}, {0x43, '<', 0x6, 0x78}, {0x43, '<', 0xa, 0x6c}});
            const auto four = byte_sum({0x1b, 0x26, 0x40, 0x36});
            if (four > 0x4b) scale(r.second, 0x7c);
            else if (four > 0x41) scale(r.second, 0x58);
            else if (four > 0x32) scale(r.second, 0x68);
            else if (four > 0x23) {}
            else if (four > 0x19) scale(r.second, 0x60);
            else scale(r.second, 0x6c);
            ladder(r.second, {{0x1e, '>', 0xf, 0x70}, {0x1e, '<', 0xa, 0x5c}, {0x1e, '<', 0x6, 0x64}});
            ladder(r.second, {{0x33, '>', 0xf, 0x58}, {0x33, '<', 0x6, 0x5c}, {0x33, '<', 0xa, 0x60}});
            ladder(r.second, {{0x3f, '>', 0xf, 0x68}, {0x3f, '<', 0xa, 0x5c}, {0x3f, '<', 0x5, 0x64}});
            lucky(r.second);
        }
        // --- rating 3 ---
        {
            const double share = fitness_share();
            double sum = fp.fadds(F(0x98), F(0x74));
            sum = fp.multiply_add<0x101dfca8>(T(0x1b8), F(0x80), sum);
            sum = fp.fadd(fp.fmuls(P(0x18), F(0x9c)), sum);
            sum = fp.multiply_add<0x101dfcb0>(T(0x1b8), F(0xbc), sum);
            sum = fp.fadd(F(0xac), sum);
            sum = fp.fadd(F(0xc4), sum);
            sum = fp.fadd(T(0x130), sum);
            double blend = fp.multiply_add<0x101dfcc8>(sum, T(0x90), T(0x220));
            blend = fp.fadd(blend, share);
            r.third = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        if (record() != 0) {
            add_stat(r.third, test(0x40) ? 0x168 : test(0x20) ? 0x228 : test(0x10) ? 0x230 : test(8) ? 0x238 : 0x1f8);
            ladder(r.third, {{0x44, '>', 0xf, 0x68}, {0x44, '<', 0x6, 0x5c}, {0x44, '<', 0xa, 0x60}});
            ladder(r.third, {{0x3c, '>', 0xf, 0x68}, {0x3c, '<', 0x6, 0x5c}, {0x3c, '<', 0xa, 0x60}});
            ladder(r.third, {{0x35, '>', 0xf, 0x58}, {0x35, '>', 0xa, 0x68}, {0x35, '<', 0x6, 0x6c}});
            ladder(r.third, {{0x31, '>', 0xf, 0x80}, {0x31, '>', 0xa, 0x68}, {0x31, '<', 0x6, 0x60}});
            const auto four = byte_sum({0x40, 0x26, 0x36, 0x1b});
            if (four > 0x4b) scale(r.third, 0x7c);
            else if (four > 0x41) scale(r.third, 0x58);
            else if (four > 0x32) scale(r.third, 0x68);
            else if (four < 0xa) scale(r.third, 0x40);
            else if (four < 0x19) scale(r.third, 0x84);
            else scale(r.third, 0x5c);
            ladder(r.third, {{0x1e, '>', 0xf, 0x7c}, {0x1e, '<', 0x6, 0x64}, {0x1e, '<', 0xa, 0x88}});
            ladder(r.third, {{0x33, '>', 0xf, 0x7c}, {0x33, '>', 0xa, 0x68}, {0x33, '<', 0x6, 0x6c}});
            ladder(r.third, {{0x40, '>', 0xf, 0x58}});
            lucky(r.third);
        }
        // --- ratings 4 to 8 ---
        {
            const double share = fitness_share();
            double sum = fp.fadds(F(0xa8), F(0xd4));
            sum = fp.fadds(F(0xd0), sum);
            sum = fp.fadds(P(0x2c), sum);
            double blend = fp.multiply_add<0x101e018c>(sum, P(0x54), P(0x2c));
            blend = fp.fadd(blend, share);
            r.fourth = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        {
            const double share = fitness_share();
            const auto mode = std::int32_t(std::int8_t(call(0x102875f0, 0x101e01bc, {player, 0})));
            double sum = fp.fadds(F(0x78), from_int_single(std::uint32_t(mode)));
            sum = fp.fadds(P(0x2c), sum);
            double blend = fp.multiply_add<0x101e01f8>(sum, P(0x54), P(0x2c));
            blend = fp.fadd(blend, share);
            r.sixth = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        {
            const double share = fitness_share();
            double sum = fp.fadds(F(0xac), F(0xb0));
            sum = fp.fadds(F(0xd0), sum);
            sum = fp.fadds(P(0x2c), sum);
            double blend = fp.multiply_add<0x101e0240>(sum, P(0x54), P(0x2c));
            blend = fp.fadd(blend, share);
            r.seventh = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }
        {
            const double share = fitness_share();
            double sum = fp.fadds(F(0xa8), F(0xb0));
            sum = fp.fadds(F(0xd0), sum);
            sum = fp.fadds(P(0x2c), sum);
            double blend = fp.multiply_add<0x101e0288>(sum, P(0x54), P(0x2c));
            blend = fp.fadd(blend, share);
            r.eighth = fp.frsp(fp.fsub(blend, T(fitness_scale)));
        }

        // --- the flags choose which tendencies this player feeds, and what it does to his morale ---
        struct Feed { std::uint32_t stat, coefficient; double Ratings::*rating; };
        const auto feed = [&](std::uint32_t delta, std::uint32_t factor_at, std::initializer_list<Feed> feeds) {
            const auto at = player + morale_at;
            c.put16(at, std::uint32_t(std::int32_t(c.i16(at))) - delta);
            fp.publish();
            adjust_score_toward(c, player, P(factor_at));  // 0x101e15e0
            fp.reload();
            for (const auto& f : feeds) bump(f.stat, f.coefficient, r.*f.rating);
        };
        using R = Ratings;
        if (test(1)) feed(3, 0x8c, {{0, 0x190, &R::first}, {3, 0x98, &R::fourth}, {4, 0x1c0, &R::sixth}, {6, 0x190, &R::eighth}});
        else if (test(2)) feed(0xd, 0x64, {{0, 0x198, &R::first}, {1, 0x168, &R::second}, {2, 0x1c0, &R::third}, {3, 0xe0, &R::fourth},
                                            {4, 0x90, &R::sixth}, {5, 0x118, &R::seventh}, {6, 0x90, &R::eighth}});
        else if (test(4)) feed(0xd, 0x64, {{0, 0, &R::first}, {1, 0x170, &R::second}, {2, 0x1c0, &R::third}, {3, 0x168, &R::fourth},
                                           {4, 0x90, &R::sixth}, {5, 0x118, &R::seventh}, {6, 0x90, &R::eighth}});
        else if (test(8)) feed(0xc, 0x84, {{0, 0x1a0, &R::first}, {1, 0x178, &R::second}, {2, 0x1c8, &R::third}, {3, 0x170, &R::fourth},
                                           {4, 0x90, &R::sixth}, {5, 0x118, &R::seventh}, {6, 0x90, &R::eighth}});
        else if (test(0x10)) feed(8, 0x5c, {{0, 0x1a8, &R::first}, {1, 0x118, &R::second}, {2, 0x1d0, &R::third}, {3, 0x1b0, &R::fourth},
                                            {4, 0x90, &R::sixth}, {5, 0x118, &R::seventh}, {6, 0x90, &R::eighth}});
        else if (test(0x20)) feed(0xb, 0x58, {{0, 0x170, &R::first}, {1, 0x180, &R::second}, {2, 0x1d8, &R::third}, {3, 0x1e8, &R::fourth},
                                              {4, 0x90, &R::sixth}, {5, 0x118, &R::seventh}, {6, 0x1e0, &R::eighth}});
        else if (test(0x40)) feed(0x19, 0x74, {{0, 0x1b0, &R::first}, {1, 0x188, &R::second}, {2, 0x1b8, &R::third}, {3, 0x1e8, &R::fourth},
                                               {4, 0x90, &R::sixth}, {5, 0x1b8, &R::seventh}, {6, 0x168, &R::eighth}});
        return true;
    }

    void run() {
        Frame frame(c, 0x101df110, 0x120, {});
        for (unsigned stat = 0; stat < 7; ++stat) c.put16(match + tendency_address(stat), 0);
        player = match + (std::uint32_t(side) * side_size + players_at);
        for (int index = 0; index < 20; ++index, player += player_size)
            if (!visit(frame)) return;
        scale_fixture();
    }

    // --- the fixture's tendencies are scaled by the competition and the teams' ratings ---
    void scale_fixture() {
        const auto fixture = [&] { return c.u32(match + fixture_at); };
        const auto team_one = [&] { return c.u32(fixture() + 0x1c); };
        const auto team_two = [&] { return c.u32(fixture() + 0x20); };
        const auto competition = [&] { return std::int32_t(c.u32(c.u32(team_one() + 0x2c) + 0x68)); };
        const auto is = [&](std::int32_t at) { return competition() == std::int32_t(c.u32(c.toc(at))); };
        const auto rating_of = [&](std::uint32_t team) { return std::int32_t(c.i16(team + 0x1ec)); };
        const auto flag_at = [&](std::int32_t offset) { return c.u8(match + 0x10000 + std::uint32_t(offset)); };

        // The competition: read at side 0's halfword (+0x1f8), written at this side's (the original's quirk).
        do {
            if (fixture() == 0 || team_one() == 0) break;
            const auto reference = c.u32(fixture() + 0x14);
            if (reference == 0) break;
            if (c.u32(reference + 8) != c.u32(team_one() + 0x2c)) break;
            if (c.u32(team_one() + 0x2c) == 0) break;
            if (!is(-0x7af4) && !is(-0x7a1c) && !is(-0x7510)) {
                if (is(-0x7514)) scale_single(0x1f8, indexed(0x1f8), 0x90);
                else if (is(-0x7504) || is(-0x7a10)) scale_single(0x1f8, indexed(0x1f8), 0x58);
                else if (is(-0x7a28) || is(-0x750c) || is(-0x79fc) || is(-0x7a00)) scale_single(0x1f8, indexed(0x1f8), 0x70);
                break;
            }
            scale_single(0x1f8, indexed(0x1f8), 0x74);
        } while (false);
        scale_single(indexed(0x1f8), indexed(0x1f8), 0x58);
        scale_single(indexed(0x1fc), indexed(0x1fc), 0x68);

        // A knock-out reference lets the first tendency through; otherwise FRIENDLY's 0x10494d20 decides.
        bool scaled = true;
        if (const auto reference = c.u32(fixture() + 0x14); reference != 0) {
            const auto handle = c.u32(c.toc(-0x7b54));
            if (handle == 0) scaled = false;
            else scaled = std::int8_t(call(0x10494d20, 0x101e0f98, {handle, c.u32(fixture() + 0x14)})) != 0;
        }
        if (scaled) scale_single(0x1f8, indexed(0x1f8), 0x70);

        // Two teams both rated below 2500 (the original tests the first team twice).
        if (team_one() != 0 && team_two() != 0 && rating_of(team_one()) < 0x9c4) {
            scale_single(indexed(0x1f8), indexed(0x1f8), 0x80);
            scale_single(indexed(0x1fc), indexed(0x1fc), 0x74);
        }

        // The first side's tendencies follow the gap between the two teams' ratings.
        if (fixture() != 0 && side == 0 && team_one() != 0 && team_two() != 0) {
            const auto difference = std::int32_t(std::int16_t(rating_of(team_one()) - rating_of(team_two())));
            if (difference > 0x3e8) {
                scale_double(0x1f8, 0x188); scale_double(0x1fc, 0x188); scale_double(0x1f4, 0x188);
            } else if (difference > -0xfa) {
                scale_double(0x1f8, 0x188); scale_double(0x1fc, 0x240); scale_double(0x1f4, 0x240);
            } else {
                scale_double(0x1f4, 0x188); scale_double(0x1f8, 0x248);
            }
        }

        // The same for the second side, behind the knock-out guard bytes.
        if (fixture() == 0 || team_one() == 0 || team_two() == 0) return;
        if (side == 0) {
            const auto gap = std::int32_t(std::int16_t(rating_of(team_one()) - rating_of(team_two())));
            const bool guarded = flag_at(-0x1fc3) != 0;
            if (gap > 0x4e2) {
                if (!guarded) scale_double(0x1fc, 0x188);
                scale_double(0x1f4, 0x198);
            } else if (gap > 0x2ee) {
                if (!guarded) scale_double(0x1fc, 0x188);
                scale_double(0x1f4, 0x250);
            } else if (gap > 0xfa) {
                if (!guarded) scale_double(0x1fc, 0x240);
                scale_double(0x1f4, 0x188);
            }
            return;
        }
        if (side != 1) return;
        const auto away_gap = std::int32_t(std::int16_t(rating_of(team_one()) - rating_of(team_two())));
        if (away_gap >= -0x2ee || flag_at(-0x1f8d) != 0) return;
        scale_double(0x1fe, 0x188);
        scale_double(0x1f6, 0x240);
    }
};
}

void update_side_tendencies(Cpu& c, std::uint32_t match, std::uint32_t side) {
    [[maybe_unused]] match_phase_timing::OptionalScope<CM_MATCH_PHASE_TIMING> timing(match_phase_timing::Phase::tendencies);
    Tendencies t(c, match, side);
    t.run();
    t.fp.publish();
}
}
