#include "match_pl_player_response.hpp"

namespace cm::aot::match_pl {
using namespace guest;

namespace {
constexpr std::uint32_t integer_bias = 0x43300000;
constexpr std::uint32_t biased(std::int32_t value) { return std::uint32_t(value) ^ 0x80000000; }
constexpr double integer(std::uint32_t low) { return std::bit_cast<double>(UINT64_C(0x4330000000000000) | low); }
}

// The 63 attribute scores at player+0x11e, rescaled by the penalty through the original's jump table. Each case
// leaves r4-r7 as the original does: the last ones reach the attribute refresh and a caller reads them.
void PlayerResponse::normalize_attributes() {
    auto& left = left_;
    const auto publish = [&](unsigned slot, std::uint32_t cell, double value) {
        c.put16(cell + 0x11e, converted(slot, value));
    };
    // (penalty * factor + base) and the score, both staged; score - bias, scaled and added to the first.
    const auto penalized = [&]<std::uint32_t Site>(std::uint32_t cell, unsigned factor, unsigned base, unsigned scale) {
        const auto weighted = std::uint32_t(std::int32_t(penalty()) * std::int32_t(factor)) + base;
        c.put32(at(0x38), integer_bias);
        const auto score = biased(c.i16(cell + 0x11e));
        c.put32(at(0x3c), score);
        const auto bias = d(0x80);
        c.put32(at(0x44), biased(std::int32_t(weighted)));
        const auto bias_2 = d(0x80);
        const auto value = fp.fsub(integer(score), bias);
        c.put32(at(0x40), integer_bias);
        const auto k = d(scale);
        const auto base_value = fp.fsub(integer(biased(std::int32_t(weighted))), bias_2);
        publish(0x48, cell, fp.multiply_add<Site>(k, value, base_value));
        left[4] = cell; left[5] = integer_bias; left[6] = biased(std::int32_t(weighted)); left[7] = score;
    };
    const auto double_weight = [&]<std::uint32_t First, std::uint32_t Second>(std::uint32_t cell, unsigned scale) {
        const auto weighted = biased(penalty());
        c.put32(at(0x44), weighted);
        const auto score = biased(c.i16(cell + 0x11e));
        c.put32(at(0x40), integer_bias);
        const auto bias = d(0x80);
        c.put32(at(0x3c), score);
        const auto value = fp.fsub(integer(weighted), bias);
        const auto k = d(0xc0);
        c.put32(at(0x38), integer_bias);
        const auto offset = d(0xb0), bias_2 = d(0x80);
        const auto first = fp.multiply_add<First>(k, value, offset);
        const auto k_2 = d(scale);
        const auto score_value = fp.fsub(integer(score), bias_2);
        publish(0x48, cell, fp.multiply_add<Second>(k_2, score_value, first));
        left[4] = cell; left[5] = integer_bias; left[6] = score;
    };

    // The loop starts at index zero, as the original (whose index the composites leave at 0 in r3). The signed loop condition
    // stays apart from the table's unsigned bound, so the doubling arm past entry 62 is unreachable from here.
    for (std::int16_t index = 0; index < 63; ++index) {
        const auto cell = actor.address + std::uint32_t(std::int32_t(index)) * 2;
        if (std::uint32_t(std::int32_t(index)) > 62) {
            const auto score = std::int32_t(c.i16(cell + 0x11e));
            c.put16(cell + 0x11e, std::uint32_t(score) * 2);
            left[4] = cell; left[5] = std::uint32_t(score);
            continue;
        }
        const auto table = c.toc(-0x51f0);
        const auto target = c.u32(table + unsigned(index) * 4);
        left[4] = target;
        switch (target) {
        case 0x1022dfa8: penalized.template operator()<0x1022e00c>(cell, 5, 225, 0x28); break;
        case 0x1022e024: penalized.template operator()<0x1022e088>(cell, 7, 210, 0x268); break;
        case 0x1022e120: penalized.template operator()<0x1022e184>(cell, 10, 250, 0xc0); break;
        case 0x1022e19c: double_weight.template operator()<0x1022e1f8, 0x1022e204>(cell, 0x278); break;
        case 0x1022e21c: double_weight.template operator()<0x1022e278, 0x1022e284>(cell, 0x1f8); break;
        case 0x1022e0a0: {
            const auto weighted = biased(std::int32_t(penalty()) * 3);
            c.put32(at(0x40), integer_bias);
            const auto score = biased(c.i16(cell + 0x11e));
            c.put32(at(0x44), weighted);
            const auto bias = d(0x80);
            c.put32(at(0x3c), score);
            const auto value = fp.fsubs(integer(weighted), bias);
            const auto k = s(0x88);
            c.put32(at(0x38), integer_bias);
            const auto bias_2 = d(0x80);
            const auto first = fp.multiply_add<0x1022e0fc>(k, floor_31, value);
            const auto k_2 = d(0x270);
            const auto score_value = fp.fsub(integer(score), bias_2);
            publish(0x48, cell, fp.multiply_add<0x1022e108>(k_2, score_value, first));
            left[4] = cell; left[5] = integer_bias; left[6] = score;
            break;
        }
        case 0x1022e29c:
        case 0x1022e2f4: {
            c.put32(at(0x38), integer_bias);
            const auto score = std::int32_t(c.i16(cell + 0x11e));
            c.put32(at(0x3c), biased(score));
            double value;
            if (target == 0x1022e29c) {
                const auto bias = d(0x80), k = d(0x280), offset = d(0xd8);
                value = fp.multiply_add<0x1022e2dc>(k, fp.fsub(integer(biased(score)), bias), offset);
            } else {
                const auto bias = d(0x80), k = d(0x108);
                value = fp.fmul(k, fp.fsub(integer(biased(score)), bias));
            }
            publish(0x40, cell, value);
            left[4] = cell; left[5] = std::uint32_t(score);
            break;
        }
        default:
            throw std::logic_error("MATCH_PL response normalization table target");
        }
    }
    for (unsigned n = 4; n <= 10; ++n) c.set(n, left[n]);
    enter(c, 0x1022e384, {actor.address});
    refresh_attributes(c, actor.address);
}
}
