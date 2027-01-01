#pragma once
#include "compat/runtime/native_call.hpp"
#include "menubar_adapter.hpp"
#include "assertion_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "award_screens_adapter.hpp"
#include "club_records_adapter.hpp"
#include "comp_adapter.hpp"
#include "comp_util_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"
#include "display_adapter.hpp"
#include "file_screens_adapter.hpp"
#include "fixture_filter_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "game_config_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "main_program_adapter.hpp"
#include "manager_manager_adapter.hpp"
#include "match_stats_adapter.hpp"
#include "news_adapter.hpp"
#include "news_screens_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "setup_start_adapter.hpp"
#include "shortlist_manager_adapter.hpp"
#include "string_core_adapter.hpp"
#include "tactics_adapter.hpp"
#include "time_runtime_adapter.hpp"
#include "transfer_screens_adapter.hpp"
#include "utils_adapter.hpp"
namespace cm::aot::menubar {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;

struct Menu : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;

    Word keep(unsigned number, Word value) {
        c.set(number, value);
        return value;
    }
    Word load(unsigned number, int slot) { return keep(number, c.toc(slot)); }
    bool present(Word pointer) {
        c.compare_logical(0, pointer, 0);
        return pointer != 0;
    }
    bool flag(Word value) {
        const Word result = keep(0, std::int8_t(value));
        record(result);
        return result != 0;
    }
    void result(Word value) {
        c.set(3, value);
        c.finish();
    }

    // The call boundary is observable by the original selectors, traces
    // and interrupted callers. Callees may also change the active record.
    template<Word target> Word invoke(Word back, std::initializer_list<Word> args = {}) {
        unsigned reg = 3;
        for (Word arg : args) c.set(reg++, arg);
        auto& s = c.s;
        if constexpr (Index::find(target) != Index::missing)
            owned<try_modern_menubar>(target, back);
        else if constexpr (target == 0x10739890)
            owned<try_modern_assertion>(target, back);
        else if constexpr (target == 0x104371d0)
            owned<try_modern_award_manager>(target, back);
        else if constexpr (target == 0x10000070)
            owned<try_modern_award_screens>(target, back);
        else if constexpr (target == 0x1001d410)
            owned<try_modern_club_records>(target, back);
        else if constexpr (target == 0x10450b60)
            owned<try_modern_comp>(target, back);
        else if constexpr (target == 0x104648c0)
            owned<try_modern_comp_util>(target, back);
        else if constexpr (target == 0x10773420 || target == 0x107735a0 || target == 0x10773610)
            service<target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        else if constexpr (target == 0x100c7860 || target == 0x100c7a50 || target == 0x100c7d00 || target ==
                           0x100caeb0 || target == 0x100ce250 || target == 0x100ce320 || target == 0x100d0940 ||
                           target == 0x100d12d0)
            owned<try_modern_database>(target, back);
        else if constexpr (target == 0x10716130 || target == 0x10718130)
            owned<try_modern_date>(target, back);
        else if constexpr (target == 0x10719740 || target == 0x107198c0)
            owned<try_modern_display>(target, back);
        else if constexpr (target == 0x100edf20 || target == 0x100f05a0)
            owned<try_modern_file_screens>(target, back);
        else if constexpr (target == 0x104abf40)
            owned<try_modern_fixture_filter>(target, back);
        else if constexpr (target == 0x1077b720)
            service<target, try_modern_formatted_output, formatted_output_entries>(
                back, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
        else if constexpr (target == 0x1013f680 || target == 0x1013feb0)
            owned<try_modern_game_config>(target, back);
        else if constexpr (target == 0x10768810 || target == 0x10769b60)
            owned<try_modern_graph_carbon>(target, back);
        else if constexpr (target == 0x1074b0a0)
            owned<try_modern_gui_utils>(target, back);
        else if constexpr (target == 0x10147e70 || target == 0x10147fd0 || target == 0x101481d0 || target ==
                           0x10148340 || target == 0x101484b0 || target == 0x10148660 || target == 0x10148bf0 ||
                           target == 0x10148d50 || target == 0x101494b0 || target == 0x10149790 || target ==
                           0x10149df0 || target == 0x1014a1a0)
            owned<try_modern_human_manager>(target, back);
        else if constexpr (target == 0x10192250 || target == 0x101922e0 || target == 0x10192f30 || target ==
                           0x101932f0 || target == 0x101933f0 || target == 0x10193420 || target == 0x101934f0)
            owned<try_modern_key_nation>(target, back);
        else if constexpr (target == 0x10727890)
            owned<try_modern_localization_format>(target, back);
        else if constexpr (target == 0x1076f7d0 || target == 0x1076f880)
            owned<try_modern_main_program>(target, back);
        else if constexpr (target == 0x101aa650)
            owned<try_modern_manager_manager>(target, back);
        else if constexpr (target == 0x1029f600)
            owned<try_modern_match_stats>(target, back);
        else if constexpr (target == 0x102cd440 || target == 0x102cd8b0)
            owned<try_modern_news>(target, back);
        else if constexpr (target == 0x102ce710 || target == 0x102d02b0)
            owned<try_modern_news_screens>(target, back);
        else if constexpr (target == 0x10768300)
            owned<try_modern_qsort4x>(target, back);
        else if constexpr (target == 0x1073e4b0 || target == 0x1073e9b0 || target == 0x1073ea20 || target ==
                           0x1073eb00 || target == 0x1073ec00 || target == 0x1073ecd0 || target == 0x1073ef70 ||
                           target == 0x1073f1e0 || target == 0x1073f860 || target == 0x1073fc20 || target ==
                           0x1073fd00 || target == 0x1073fd60 || target == 0x1073fdf0 || target == 0x1073fe80 ||
                           target == 0x10740070 || target == 0x107401e0 || target == 0x10740620 || target ==
                           0x10740e10 || target == 0x10741450 || target == 0x10741a80 || target == 0x10741da0 ||
                           target == 0x10742100 || target == 0x10742ec0 || target == 0x107435c0 || target ==
                           0x10743eb0 || target == 0x10744020 || target == 0x10744250 || target == 0x107442f0 ||
                           target == 0x10744390 || target == 0x107444e0 || target == 0x107445a0)
            owned<try_modern_screen_manager>(target, back);
        else if constexpr (target == 0x10335330 || target == 0x10338a90 || target == 0x10339920 || target ==
                           0x1033fc60 || target == 0x10340d40 || target == 0x103410b0 || target == 0x1034ba30 ||
                           target == 0x103554f0 || target == 0x103556e0 || target == 0x103557e0 || target ==
                           0x10355cf0 || target == 0x10355d30)
            owned<try_modern_setup_start>(target, back);
        else if constexpr (target == 0x1036ec30)
            owned<try_modern_shortlist_manager>(target, back);
        else if constexpr (target == 0x1077dbd0 || target == 0x1077dbf0 || target == 0x1077dc90)
            service<target, try_modern_string_core, string_core_entries>(
                back, s.string_original, s.string_entry_original,
                s.string_original_resume, s.string_observer);
        else if constexpr (target == 0x103af9d0 || target == 0x103afff0)
            owned<try_modern_tactics>(target, back);
        else if constexpr (target == 0x1077f900)
            owned<try_modern_time_runtime>(target, back);
        else if constexpr (target == 0x10426970)
            owned<try_modern_transfer_screens>(target, back);
        else if constexpr (target == 0x10746280 || target == 0x10746340 || target == 0x107465f0 || target ==
                           0x10746a30 || target == 0x10746e80)
            owned<try_modern_utils>(target, back);
        else {
            static_assert(target == 0x1001dae0 || target == 0x1003b3a0 || target == 0x10048330 || target ==
                          0x100648e0 || target == 0x10074550 || target == 0x10074d00 || target == 0x10103600 ||
                          target == 0x10106530 || target == 0x101451d0 || target == 0x10167f80 || target ==
                          0x101c42f0 || target == 0x101c7370 || target == 0x101c8ed0 || target == 0x101c9880 ||
                          target == 0x101c9e70 || target == 0x1028eca0 || target == 0x1028f070 || target ==
                          0x1029a680 || target == 0x103101b0 || target == 0x1031ad90 || target == 0x10389660 ||
                          target == 0x10389bf0 || target == 0x103acc10 || target == 0x1048fa30 || target ==
                          0x105e9a40 || target == 0x1062c300 || target == 0x10712d00 || target == 0x10739b40 ||
                          target == 0x1073afc0 || target == 0x1073b0b0);
            external(target, back);
        }
        return c.r(3);
    }
};
} // namespace cm::aot::menubar
