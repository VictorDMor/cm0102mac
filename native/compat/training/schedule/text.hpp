#pragma once
#include "record.hpp"
#include "engine/training/workload.hpp"
#include "localization_format_adapter.hpp"
#include "string_core_adapter.hpp"
#include <algorithm>

namespace cm::aot::training::schedule {
struct Label {
    Word phrase, back;
    void translate(Call& call, Word output, Word pool) const {
        call.cpu.set({{3, output}, {4, pool + phrase}, {5, pool + 0x2b}});
        call.owned<try_modern_localization_format>(0x10727890, back);
    }
};
inline constexpr std::array<Label, 9> names{{
    {0, 0x103d6388},
    {0x2c, 0x103d63a4},
    {0x5a, 0x103d63c0},
    {0x9f, 0x103d63dc},
    {0xc9, 0x103d63f8},
    {0xf4, 0x103d6414},
    {0x11c, 0x103d6430},
    {0x146, 0x103d644c},
    {0x16b, 0x103d6468},
}};
inline constexpr std::array<Label, rules::adjustment_count> areas{{
    {0x1dd, 0x103d68dc},
    {0x206, 0x103d68fc},
    {0x22f, 0x103d6918},
    {0x25a, 0x103d6934},
    {0x281, 0x103d6950},
}};
inline constexpr std::array<Label, rules::selectable_levels.size()> intensities{{
    {0x2b2, 0x103d6a6c},
    {0x2dd, 0x103d6a8c},
    {0x309, 0x103d6aa8},
    {0x336, 0x103d6ac4},
}};

inline void default_name(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d6350, services);
    auto& c = call.cpu;
    const Record plan{c.r(3)};
    call.save<32>();
    call.spill(31);
    c.set(31, plan.address);
    const auto pool = c.toc(literals);
    c.set(5, pool);
    call.push(0xb0);
    const auto buffer = c.sp() + 0x38;
    const auto raw = plan.preset(c);
    const auto type = std::int8_t(raw);
    c.set({{0, raw}, {3, Word(type)}});
    if (type != -1) c.set(0, Word(type));
    const auto index = Word(type + 1);
    const bool known = index < names.size();
    c.compare(0, type, known ? type : int(rules::Preset::custom));
    if (known) names[index].translate(call, buffer, pool);

    // Only type eight keeps its own name. Other unknown types skip the
    // translation and still consume the previous contents of the buffer.
    if (type != int(rules::Preset::custom)) {
        c.set(3, buffer);
        call.service<0x1077dbd0, try_modern_string_core, string_core_entries>(
            0x103d647c, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        const auto name = plan.address + Record::name;
        clear_bytes(call, name, 12, 0x103d648c);
        c.set({{3, name}, {4, buffer}, {5, 11}});
        call.service<0x1077dc10, try_modern_string_core, string_core_entries>(
            0x103d649c, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    call.restore<31>(0xb0, c.r(3));
}

template <bool Level> inline void describe(State& s, SemanticDependencyDispatch* services) {
    Call call(s, Level ? 0x103d69d0 : 0x103d6840, services);
    auto& c = call.cpu;
    const auto capacity = std::int32_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.compare(0, capacity, 20);
    c.set(31, c.toc(literals));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.spill(29);
    c.set(29, c.toc(slot::running));
    call.push(0xa0);

    const auto reject = [&](Alert site) {
        call.report(c.r(31), c.r(30), site, alert_text);
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(29), 0);
        call.restore<29>(0xa0, 0);
    };
    if (capacity < 20)
        return reject(Level ? Alert{0x26b, 0x68, 0x40, 0x103d6a14} : Alert{0x235, 0x68, 0x40, 0x103d6884});

    const auto value = std::int8_t(c.r(3));
    c.set(0, Word(value));
    call.record(Word(value));
    const Label* label = nullptr;
    if constexpr (Level) {
        const auto& choices = rules::selectable_levels;
        const auto found = std::ranges::find(choices, value);
        if (value) c.compare(0, value, found == choices.end() ? choices.back() : value);
        if (found != choices.end()) label = &intensities[found - choices.begin()];
    } else {
        const auto index = Word(value);
        if (value) c.compare(0, value, index < areas.size() ? value : int(areas.size() - 1));
        if (index < areas.size()) label = &areas[index];
    }
    if (!label) return reject(Level ? Alert{0x286, 0x48, 0x38, 0x103d6ae0} : Alert{0x255, 0x48, 0x38, 0x103d696c});
    label->translate(call, c.r(4), c.r(31));
    call.restore<29>(0xa0, 1);
}
} // namespace cm::aot::training::schedule
