#pragma once
#include "record.hpp"
#include "compat/runtime/byte_leaf.hpp"
#include "engine/training/positions.hpp"
#include "engine/training/workload.hpp"
#include <algorithm>

namespace cm::aot::training::schedule {

inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5f10, services);
    auto& c = call.cpu;
    const Record plan{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set(31, plan.address);
    call.save_link();
    c.set(3, plan.address + Record::detail);
    call.allocate_frame(0x40);
    call.external(0x103df0a0, 0x103d5f2c);
    c.set({{3, file::signature}, {4, file::version}, {0, 0}});
    c.put32(plan.address + Record::header, file::signature);
    c.set(3, plan.address);
    c.put8(plan.address + Record::version, file::version);
    c.put8(plan.address + Record::filename, 0);
    c.put16(plan.address + Record::positions, 0);
    c.put8(plan.address + Record::saved, 1);
    c.put8(plan.address + Record::named, 0);
    call.restore<31>(0x40, plan.address);
}

// The jump table is writable. The byte stored as the preset and the
// actual column values can therefore refer to different presets.
inline constexpr std::array<Word, rules::preset_levels.size()> targets{0x103d5f9c, 0x103d5fb8, 0x103d5fd8, 0x103d6020,
                                                                       0x103d6044, 0x103d5ffc, 0x103d6068, 0x103d608c};

inline void set_preset(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d5f70, services);
    auto& c = call.cpu;
    const Record plan{c.r(3)};
    const auto slot = std::int8_t(c.r(4));
    const auto type = std::int8_t(c.r(5));
    c.set({{4, Word(slot)}, {0, Word(type)}});
    c.put32(plan.address, Word(slot));
    c.compare_logical(0, Word(type), targets.size() - 1);
    c.put8(plan.address + Record::type, type);
    if (!rules::has_preset(rules::Preset(type))) return c.finish();
    c.set(4, c.toc(cases));
    c.set(0, Word(type) * 4);
    const auto destination = c.u32(c.r(4) + c.r(0));
    c.set(4, destination);
    s.wr<4>(guest::reg::ctr, destination);
    unsigned row = unsigned(type);
    if (targets[row] != destination) [[unlikely]] {
        const auto found = std::ranges::find(targets, destination);
        if (found == targets.end()) return call.resume(destination, c.lr());
        row = unsigned(found - targets.begin());
    }

    const auto& levels = rules::preset_levels[row];
    // The first store precedes the final area load in the specialised
    // presets. Keep that boundary visible even on a partial write.
    switch (rules::Preset(row)) {
    case rules::Preset::recovery:
    case rules::Preset::blank:
        c.set(0, 0);
        break;
    case rules::Preset::general:
        c.set({{4, Word(levels[0])}, {0, 0}});
        break;
    case rules::Preset::fitness:
        c.set({{0, Word(levels[0])}, {4, Word(levels[1])}});
        break;
    case rules::Preset::goalkeeping:
        c.set({{5, Word(levels[0])}, {4, Word(levels[2])}});
        break;
    default:
        c.set({{5, Word(levels[0])}, {4, 50}});
        break;
    }
    c.put8(plan.address + Record::levels, levels.front());
    c.set(0, Word(levels.back()));
    for (unsigned i = 1; i != levels.size(); ++i) c.put8(plan.address + Record::levels + i, levels[i]);
    c.finish();
}

// The signed offset is unchecked, including offsets that point outside
// the five named areas. Reading returns the raw byte to the caller.
inline void set_level(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d60b0, services);
    auto& c = call.cpu;
    const Record plan{c.r(3)};
    c.set({{4, plan.address + Word(std::int8_t(c.r(4)))}, {0, 0}});
    c.put8(c.r(4) + Record::levels, c.r(5));
    plan.edited(c);
    c.finish();
}

inline void get_level(State& s, SemanticDependencyDispatch*) {
    guest::Cpu c(s);
    compat::ByteLeafScope scope(s, 0x103d60d0, {Record{c.r(3)}.intensity_address(Word(std::int8_t(c.r(4))))}, {});
    const Record plan{c.r(3)};
    c.set(0, Word(std::int8_t(c.r(4))));
    c.set(3, plan.address + c.r(0));
    c.set(3, plan.intensity(c, c.r(0)));
    c.finish();
}

template <bool Side> inline void set_position(State& s, SemanticDependencyDispatch* services) {
    Call call(s, Side ? 0x103d6320 : 0x103d62f0, services);
    auto& c = call.cpu;
    const Record plan{c.r(3)};
    constexpr auto group = Side ? rules::sides : rules::positions;
    const auto old = plan.request(c);
    const auto requested = std::int16_t(c.r(4));
    const auto cleared = group.clear(old);
    c.set({{6, Word(old)}, {5, Word(std::int16_t(cleared))}, {4, Word(requested)}, {0, 0}});
    c.put16(plan.address + Record::positions, cleared);
    // The second store merges the entire request into the reloaded
    // value, including bits belonging to the other group.
    c.set(5, Word(plan.request(c)));
    c.set(4, c.r(5) | Word(requested));
    c.put16(plan.address + Record::positions, c.r(4));
    plan.edited(c);
    c.set(3, 1);
    c.finish();
}
} // namespace cm::aot::training::schedule
