#pragma once
#include "compat/runtime/source_alert.hpp"
#include "award_screens_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "award_shortlist_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "news_adapter.hpp"
#include "record_list_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "string_core_adapter.hpp"
#include "tactics_adapter.hpp"
#include "team_award_adapter.hpp"
#include "utility_object_adapter.hpp"
#include "utils_adapter.hpp"
#include "year_award_adapter.hpp"

namespace cm::aot::award_screens {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;

// Controls live in the display of the current manager. A key command
// uses the manager's pending action instead of a control index.
struct Manager {
    Word base;
    Word active() const { return base + 0x2c58; }
    Word slot(Word index) const { return base + index * 0x2c0; }
    Word command() const { return base + 0x25819e; }
};
struct Control {
    Word display;
    Word command(Word index) const { return display + 0xba86c + index * 0x17c; }
    Word item(Word index) const { return command(index) + 0x40; }
};
struct Award {
    Word base;
    Word kind() const { return base + 4; }
    Word subject() const { return base + 8; }
    Word competition() const { return base + 12; }
    Word category() const { return base + 16; }
    Word number() const { return base + 20; }
    Word shortlist() const { return base + 36; }
};

struct AwardGroup {
    Word base;
    Word prizes() const { return base + 4; }
    Word count() const { return base + 8; }
    Word nation() const { return base + 16; }
    Word scope() const { return base + 20; }
};

struct Screen : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Word keep(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    Word load(unsigned reg, int offset) { return keep(reg, c.toc(offset)); }
    Word lines(Word available, Word height, Word site) {
        if (!height) [[unlikely]] c.s.pc = site;
        return divide_signed<4>(available, height);
    }
    bool flag(Word result) {
        const Word value = keep(0, std::int8_t(result));
        record(value);
        return value != 0;
    }
    bool present(Word pointer) {
        c.compare_logical(0, pointer, 0);
        return pointer != 0;
    }

    template<Word target> Word invoke(Word back, std::initializer_list<Word> args = {}) {
        unsigned reg = 3;
        for (Word value : args) c.set(reg++, value);
        auto& s = c.s;
        if constexpr (Index::find(target) != Index::missing)
            owned<try_modern_award_screens>(target, back);
        else if constexpr (target == 0x1077dbf0)
            service<target, try_modern_string_core, string_core_entries>(
                back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        else if constexpr (target == 0x1077b720)
            service<target, try_modern_formatted_output, formatted_output_entries>(
                back, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
        else if constexpr (target == 0x100c76c0 || target == 0x100c7a50 || target == 0x100c7bc0 ||
                           target == 0x100caeb0 || target == 0x100cb590 || target == 0x100cbde0)
            owned<try_modern_database>(target, back);
        else if constexpr (target == 0x10110c80 || target == 0x10111240 || target == 0x10111630 ||
                           target == 0x103cbb30 || target == 0x103ce330)
            owned<try_modern_tactics>(target, back);
        else if constexpr (target == 0x1014c2e0)
            owned<try_modern_human_manager>(target, back);
        else if constexpr (target == 0x102bdf90 || target == 0x102cb570 || target == 0x102ccdd0)
            owned<try_modern_news>(target, back);
        else if constexpr (target == 0x10437850 || target == 0x10437a00)
            owned<try_modern_award_manager>(target, back);
        else if constexpr (target == 0x10439c10)
            owned<try_modern_award_shortlist>(target, back);
        else if constexpr (target == 0x1044b650 || target == 0x1044bce0)
            owned<try_modern_team_award>(target, back);
        else if constexpr (target == 0x1044d210)
            owned<try_modern_year_award>(target, back);
        else if constexpr (target == 0x10715e00 || target == 0x10716eb0 || target == 0x107189d0)
            owned<try_modern_date>(target, back);
        else if constexpr (target == 0x10719740 || target == 0x107198c0)
            owned<try_modern_display>(target, back);
        else if constexpr (target == 0x10727890)
            owned<try_modern_localization_format>(target, back);
        else if constexpr (target == 0x10738c20)
            owned<try_modern_utility_object>(target, back);
        else if constexpr (target == 0x10738e30 || target == 0x10738ff0)
            owned<try_modern_record_list>(target, back);
        else if constexpr (target == 0x1073e4b0 || target == 0x1073ea20 || target == 0x1073eb00 ||
                           target == 0x1073ef70 || target == 0x1073f1e0 || target == 0x10744250 ||
                           target == 0x107442f0 || target == 0x10744390 || target == 0x10744430 ||
                           target == 0x107444e0 || target == 0x107445a0)
            owned<try_modern_screen_manager>(target, back);
        else if constexpr (target == 0x107467a0)
            owned<try_modern_utils>(target, back);
        else if constexpr (target == 0x1074a350 || target == 0x1074b0a0)
            owned<try_modern_gui_utils>(target, back);
        else if constexpr (target == 0x1076bb20 || target == 0x1076d470)
            owned<try_modern_graph_carbon>(target, back);
        else if constexpr (target == 0x107735a0)
            service<target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        else {
            static_assert(target == 0x10168a00 || target == 0x102a1070 || target == 0x102a54b0 ||
                          target == 0x102a83a0 || target == 0x10389660 || target == 0x10713260 ||
                          target == 0x10713400 || target == 0x10781320);
            external(target, back);
        }
        return c.r(3);
    }
};
} // namespace cm::aot::award_screens
