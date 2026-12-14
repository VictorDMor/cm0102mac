// MATCH_ENG.CPP, 0x101df110. Player ratings feed seven side tendencies.
// Keep the original arithmetic precision, draws, morale and condition stores,
// frame size and outgoing arguments. Attribute bands, role weights and rating
// gaps are independent of the guest layout. FPSCR status follows native_fp.
#include "match_eng_shots.hpp"
#include "compat/match/condition.hpp"
#include "compat/match/draw.hpp"
#include "compat/match/tendencies.hpp"
#include "engine/match/space.hpp"
#include "match_pl_adapter.hpp"
#include "match_phase_timing.hpp"
#include "native_fp.hpp"
#include "routine_check.hpp"
#include <bit>

namespace cm::aot::match_eng {
namespace {
using guest::Cpu;
using guest::Frame;
namespace rules = engine::match::tendencies;

constexpr std::uint32_t tendencies_at = 0x1f4, morale_at = 0x36, condition_at = 0x50, record_at = 0x70, person_at = 0x6c;
// Table (doubles, TOC -0x52c4) and pool (singles, TOC -0x52c8) offsets used more than once.
constexpr std::uint32_t magic_at = 0x60, fitness_scale = 0x28;

struct Tendencies {
    Cpu& c;
    native_fp::Arithmetic fp;
    const std::uint32_t match;
    const std::int32_t side;
    std::uint32_t assertion_text = 0, pool = 0, table = 0;
    std::uint32_t player = 0;
    Tendencies(Cpu& cpu, std::uint32_t m, std::uint32_t s)
        : c(cpu), fp(cpu), match(m), side(std::int8_t(s)) {}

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

    // A call out.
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
        const MatchDrawPool source(c);
        if (!limit) return 0;
        const auto sum = source.take(c, limit, [&] {
            fp.publish();
            {
                Frame frame(c, 0x101d3c90, 0x70, {.lr = false});
                c.call(0x1077b770, 0x101d3ce4);
            }
            fp.reload();
        });
        return engine::match::draw::bounded(sum, limit);
    }
    // 0x10239590: the work of the turn wears the player's condition (+0x50), not below the pool's floor.
    void consume_work(double work) {
        // A dispatch probe or a check run that wants the original sees the call itself.
        if (dispatch_probe || c.s.memory.read_trace || c.s.memory.date_observer || !match_pl_route_allowed(0x10239590)) {
            c.set(5, 0xffffffffu);  // the action: none
            c.set_f(1, work);
            call(0x10239590, 0x101df294, {player});
            return;
        }
        GuestNativeScope scope(c.s, 0x10239590);
        const auto singles = c.u32(c.r(2) - 0x51e0);
        condition::consume_work<false>(c, fp, player, singles, work);
    }
    double fitness_share() {
        const double condition = F(condition_at);
        return fp.fdiv(condition, T(fitness_scale));
    }
    // The original samples each group in load order, then adds its terms
    // from the inside out. Keep the two precision paths and fused sites.
    template<unsigned Site>
    double blend_single(double sum, double share, unsigned offset) {
        const double weight = P(0x54), base = P(offset);
        const auto blend = fp.multiply_add<Site>(sum, weight, base);
        return fp.frsp(fp.fsub(fp.fadd(blend, share), T(fitness_scale)));
    }
    template<unsigned Site>
    double blend_double(double sum, double share, unsigned offset) {
        const double weight = T(0x90), base = T(offset);
        const auto blend = fp.multiply_add<Site>(sum, weight, base);
        return fp.frsp(fp.fsub(fp.fadd(blend, share), T(fitness_scale)));
    }
    template<unsigned Site>
    double three_terms(unsigned first, unsigned second) {
        const double share = fitness_share();
        const double base = P(0x2c), common = F(0xd0), left = F(first), right = F(second);
        const auto sum = fp.fadds(base, fp.fadds(common, fp.fadds(left, right)));
        return blend_single<Site>(sum, share, 0x2c);
    }
    void scale(double& rating, unsigned percent) {
        if (percent != 100) rating = fp.fmuls(rating, P(tendency_data::single_offset(percent)));
    }
    // Two draws, 20 and the record's byte 0x21: the second below the first lowers the rating.
    void lucky(double& rating) {
        const auto first = draw(20);
        const auto second = draw(record_byte(0x21));
        if (second < first) scale(rating, 75);
    }
    // The stat term: the player's stat (halfword +4 of the record) times the coefficient the flags chose.
    void add_stat(double& rating, std::uint32_t coefficient_at) {
        const double coefficient = T(coefficient_at);
        const double converted = from_int(std::uint32_t(std::int32_t(c.i16(record() + 4))));
        rating = fp.fadds(rating, fp.frsp(fp.fmul(coefficient, converted)));
    }
    // The three groups end before any draw or other write. The binding
    // can borrow a contiguous record for exactly the lifetime of a group.
    void attributes(std::uint32_t profile, double& rating, const auto& adjust) {
        tendency_data::with_attributes(c, player + record_at, profile, [&](const auto& read) {
            const auto sample = [&](unsigned at) { return [&, at] { return read(at); }; };
            const auto band = [&](unsigned at, rules::AttributeBands bands) {
                scale(rating, bands.percent(sample(at)));
            };
            const auto sum = [&](std::initializer_list<unsigned> fields) {
                int total = 0;
                for (unsigned at : fields) total += read(at);
                return std::int8_t(total);
            };
            adjust(sample, band, sum);
        });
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
        const double coefficient = double_coefficient ? T(coefficient_at) : P(coefficient_at);
        const auto old = std::uint32_t(std::int32_t(c.i16(match + from)));
        const double raw = biased(old), magic = T(magic_at);
        const double product = double_coefficient ? fp.fmul(coefficient, fp.fsubs(raw, magic))
                                                  : fp.fmuls(coefficient, fp.fsubs(raw, magic));
        c.put16(match + to, std::uint32_t(fp.fctiwz(0, product)));
    }
    std::uint32_t indexed(std::uint32_t offset) const { return (std::uint32_t(side) << 1) + offset; }
    void scale_single(std::uint32_t from, std::uint32_t to, unsigned percent) {
        scale_half(false, from, to, tendency_data::single_offset(percent));
    }

    struct Ratings { double first, second, third, fourth, sixth, seventh, eighth; };

    // One player on the pitch; false after the assertion (a player without a person record) ends the routine.
    bool visit(Frame& frame) {
        if (!engine::match::on_pitch(c.i8(player + 0x19))) return true;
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
        const auto flags = std::uint16_t(call(0x10289560, 0x101df29c, {player}));
        const auto& stat = tendency_data::stat_slots[flags & 0x7f];
        {
            const double share = fitness_share();
            const double base = P(0x2c), outer = F(0xc4), middle = F(0x80), left = F(0xd0), right = F(0xe0);
            const auto sum = fp.fadds(base, fp.fadds(outer, fp.fadds(middle, fp.fadds(left, right))));
            r.first = blend_single<0x101df2dc>(sum, share, 0x50);
        }
        if (const auto profile = record()) {
            r.first = fp.fadds(r.first, from_int_single(std::uint32_t(record_byte(0x2f) >> 2)));
            add_stat(r.first, stat.first);
            attributes(profile, r.first, [&](const auto&, const auto& band, const auto& sum) {
                band(0x32, {105, 95, 98});
                band(0x3c, {105, 90, 95});
                band(0x44, {102, 95, 98});
                band(0x3e, {105, 95, 98});
                band(0x1e, {105, 95, 98});
                band(0x2e, {102, 95, 98});
                band(0x2b, {102, 95, 98});
                scale(r.first, rules::pair_percent(sum({0x36, 0x1b})));
            });
            lucky(r.first);
        }
        // --- rating 2 ---
        {
            const double share = fitness_share();
            const double base = T(0x130), weight = T(0x1b8), outer = F(0x90);
            const double middle = F(0xac), inner = F(0xa0);
            const double first_weight = P(0x18), first = F(0xf4), second_weight = P(0x18), second = F(0xc8);
            auto sum = fp.multiply_add<0x101df778>(first_weight, first, fp.fmuls(second_weight, second));
            sum = fp.fadds(middle, fp.fadds(inner, sum));
            sum = fp.fadd(base, fp.multiply_add<0x101df784>(weight, outer, sum));
            r.second = blend_double<0x101df794>(sum, share, 0x200);
        }
        if (const auto profile = record()) {
            add_stat(r.second, stat.second);
            attributes(profile, r.second, [&](const auto& sample, const auto& band, const auto& sum) {
                band(0x44, {105, 92});
                band(0x3c, {102, 95});
                band(0x35, {110, 90});
                band(0x37, {115, 80, 92});
                band(0x43, {115, 80, 92});
                scale(r.second, rules::second_percent(sum({0x40, 0x26, 0x36, 0x1b})));
                scale(r.second, rules::low_band_last(sample(0x1e), 110, 6));
                band(0x33, {105, 95, 98});
                scale(r.second, rules::low_band_last(sample(0x3f), 102, 5));
            });
            lucky(r.second);
        }
        // --- rating 3 ---
        {
            const double share = fitness_share();
            const double base = T(0x130), outer = F(0xc4), middle = F(0xac);
            const double outer_weight = T(0x1b8), outer_term = F(0xbc);
            const double weight = P(0x18), term = F(0x9c);
            const auto scaled = fp.fmuls(weight, term);
            const double inner_weight = T(0x1b8), inner_term = F(0x80), left = F(0x98), right = F(0x74);
            auto sum = fp.multiply_add<0x101dfca8>(inner_weight, inner_term, fp.fadds(left, right));
            sum = fp.multiply_add<0x101dfcb0>(outer_weight, outer_term, fp.fadd(scaled, sum));
            sum = fp.fadd(base, fp.fadd(outer, fp.fadd(middle, sum)));
            r.third = blend_double<0x101dfcc8>(sum, share, 0x220);
        }
        if (const auto profile = record()) {
            add_stat(r.third, stat.third);
            attributes(profile, r.third, [&](const auto& sample, const auto& band, const auto& sum) {
                band(0x44, {102, 95, 98});
                band(0x3c, {102, 95, 98});
                scale(r.third, rules::high_bands_first(sample(0x35), 105, 92));
                scale(r.third, rules::high_bands_first(sample(0x31), 104, 98));
                scale(r.third, rules::third_percent(sum({0x40, 0x26, 0x36, 0x1b})));
                band(0x1e, {108, 90, 97});
                scale(r.third, rules::high_bands_first(sample(0x33), 108, 92));
                band(0x40, {105});
            });
            lucky(r.third);
        }
        r.fourth = three_terms<0x101e018c>(0xa8, 0xd4);
        {
            const double share = fitness_share();
            const auto mode = std::int32_t(std::int8_t(call(0x102875f0, 0x101e01bc, {player, 0})));
            const auto converted = from_int_single(std::uint32_t(mode));
            const auto sum = fp.fadds(F(0x78), converted);
            r.sixth = blend_single<0x101e01f8>(fp.fadds(P(0x2c), sum), share, 0x2c);
        }
        r.seventh = three_terms<0x101e0240>(0xac, 0xb0);
        r.eighth = three_terms<0x101e0288>(0xa8, 0xb0);

        // --- the flags choose which tendencies this player feeds, and what it does to his morale ---
        const auto& feed = tendency_data::contribution_slots[rules::contribution_index(flags)];
        if (feed.included) {
            const auto at = player + morale_at;
            c.put16(at, std::uint32_t(std::int32_t(c.i16(at))) - feed.loss);
            fp.publish();
            adjust_score_toward(c, player, P(feed.morale));  // 0x101e15e0
            fp.reload();
            const std::array ratings{r.first, r.second, r.third, r.fourth, r.sixth, r.seventh, r.eighth};
            for (unsigned n = 0; n < ratings.size(); ++n)
                if (feed.included & (1u << n)) bump(n, feed.coefficients[n], ratings[n]);
        }
        return true;
    }

    void run() {
        // The role query saves its caller's r30/r31. Publish the two tables
        // and restore the incoming pair from its slots in the original stmw.
        Frame frame(c, 0x101df110, 0x120, {.first_gpr = 30, .gpr_offset = -0x48});
        // The assertion globals are touched on entry even for a normal side.
        (void)c.toc(-0x7bac);
        (void)c.toc(-0x7ba8);
        assertion_text = c.toc(-0x52cc);
        pool = c.toc(-0x52c8);
        table = c.toc(-0x52c4);
        c.set(30, table);
        c.set(31, pool);
        for (unsigned stat = 0; stat < 7; ++stat) c.put16(match + tendency_address(stat), 0);
        player = match + (std::uint32_t(side) * side_size + players_at);
        for (unsigned index = 0; index < engine::match::squad_size; ++index, player += player_size)
            if (!visit(frame)) return;
        scale_fixture();
    }

    // --- the fixture's tendencies are scaled by the competition and the teams' ratings ---
    void scale_fixture() {
        const auto fixture = [&] { return c.u32(match + fixture_at); };
        const auto team_one = [&] { return c.u32(fixture() + 0x1c); };
        const auto team_two = [&] { return c.u32(fixture() + 0x20); };
        const auto competition = [&] { return std::int32_t(c.u32(c.u32(team_one() + 0x2c) + 0x68)); };
        const auto is = [&](std::int32_t at) {
            const auto id = competition();
            return id == std::int32_t(c.u32(c.toc(at)));
        };
        const auto rating_of = [&](std::uint32_t team) { return c.i16(team + 0x1ec); };
        const auto flag_at = [&](std::int32_t offset) { return c.u8(match + 0x10000 + std::uint32_t(offset)); };

        // The competition: read at side 0's halfword (+0x1f8), written at this side's (the original's quirk).
        do {
            if (fixture() == 0 || team_one() == 0) break;
            if (c.u32(fixture() + 0x14) == 0) break;
            const auto competition_ref = c.u32(c.u32(fixture() + 0x14) + 8);
            if (competition_ref != c.u32(team_one() + 0x2c)) break;
            if (c.u32(team_one() + 0x2c) == 0) break;
            if (!is(-0x7af4) && !is(-0x7a1c) && !is(-0x7510)) {
                if (is(-0x7514)) scale_single(0x1f8, indexed(0x1f8), 125);
                else if (is(-0x7504) || is(-0x7a10)) scale_single(0x1f8, indexed(0x1f8), 105);
                else if (is(-0x7a28) || is(-0x750c) || is(-0x79fc) || is(-0x7a00)) scale_single(0x1f8, indexed(0x1f8), 110);
                break;
            }
            scale_single(0x1f8, indexed(0x1f8), 115);
        } while (false);
        scale_single(indexed(0x1f8), indexed(0x1f8), 105);
        scale_single(indexed(0x1fc), indexed(0x1fc), 102);

        // A knock-out reference lets the first tendency through; otherwise FRIENDLY's 0x10494d20 decides.
        bool scaled = true;
        if (const auto reference = c.u32(fixture() + 0x14); reference != 0) {
            const auto handle = [&] { return c.u32(c.toc(-0x7b54)); };
            scaled = handle() && std::int8_t(call(0x10494d20, 0x101e0f98, {handle(), c.u32(fixture() + 0x14)})) != 0;
        }
        if (scaled) scale_single(0x1f8, indexed(0x1f8), 110);

        if (team_one() && team_two() && rules::low_rated_fixture([&] { return rating_of(team_one()); })) {
            scale_single(indexed(0x1f8), indexed(0x1f8), 104);
            scale_single(indexed(0x1fc), indexed(0x1fc), 115);
        }

        const auto gap = [&] {
            const auto away = rating_of(team_two());
            return rules::rating_gap(rating_of(team_one()), away);
        };
        const auto adjust = [&](unsigned stat, unsigned thousandths) {
            const auto at = tendency_address(stat);
            scale_half(true, at, at, tendency_data::double_offset(thousandths));
        };
        if (fixture() && side == 0 && team_one() && team_two()) rules::adjust_home(gap(), adjust);

        // The first adjustment wrote into the match. Re-check both teams
        // and the gap, then read a guard only if the new gap calls for it.
        if (!fixture() || !team_one() || !team_two()) return;
        if (side == 0) rules::adjust_guarded_home(gap(), [&] { return flag_at(-0x1fc3); }, adjust);
        if (side == 1) rules::adjust_away(gap(), [&] { return flag_at(-0x1f8d); }, adjust);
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
