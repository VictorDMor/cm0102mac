#pragma once
#include "compat/runtime/pool_call.hpp"
#include "player_search_adapter.hpp"
#include "allocator_adapter.hpp"
#include "assertion_adapter.hpp"
#include "comp_adapter.hpp"
#include "comp_util_adapter.hpp"
#include "compiler_arithmetic_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"
#include "file_open_adapter.hpp"
#include "finance_adapter.hpp"
#include "fix_man_adapter.hpp"
#include "fog_of_war_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "injury_unit_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "main_program_adapter.hpp"
#include "match_man_adapter.hpp"
#include "match_stats_adapter.hpp"
#include "media_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "news_adapter.hpp"
#include "player_regen_adapter.hpp"
#include "player_stats_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "record_list_adapter.hpp"
#include "record_utils_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "shortlist_manager_adapter.hpp"
#include "stdlib_core_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"
#include "string_core_adapter.hpp"
#include "tactics_adapter.hpp"
#include "transfer_manager_adapter.hpp"
#include "utility_object_adapter.hpp"
#include "utils_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::player_search {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;

struct Search : compat::PoolCall {
    using PoolCall::PoolCall;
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
    void count(Word n) { c.s.wr<4>(guest::reg::ctr, n); }

    // The call boundary is observable by the original selectors, traces
    // and interrupted callers. Callees may also change the active record.
    template<Word target> Word invoke(Word back, std::initializer_list<Word> args = {}) {
        unsigned reg = 3;
        for (Word arg : args) c.set(reg++, arg);
        auto& s = c.s;
        if constexpr (Index::find(target) != Index::missing)
            owned<try_modern_player_search>(target, back);
        else if constexpr (target == 0x10775130 || target == 0x10775170 || target == 0x107751b0)
            service<target, try_modern_allocator, allocator_entries>(
                back, s.allocator_original, s.allocator_entry_original,
                s.allocator_original_resume, s.allocator_observer);
        else if constexpr (target == 0x10739890)
            owned<try_modern_assertion>(target, back);
        else if constexpr (target == 0x10450ee0)
            owned<try_modern_comp>(target, back);
        else if constexpr (target == 0x10462b80 || target == 0x104769d0 || target == 0x10476ec0)
            owned<try_modern_comp_util>(target, back);
        else if constexpr (target == 0x10773c80)
            service<target, try_modern_compiler_arithmetic, compiler_arithmetic_entries>(
                back, s.compiler_arithmetic_original, s.compiler_arithmetic_entry_original,
                s.compiler_arithmetic_original_resume, s.compiler_arithmetic_observer);
        else if constexpr (target == 0x10082f20 || target == 0x10085860 || target == 0x10089a40)
            owned<try_modern_contract_manager>(target, back);
        else if constexpr (target == 0x10773520 || target == 0x107735a0)
            service<target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        else if constexpr (target == 0x100c7d00 || target == 0x100c9070 || target == 0x100cab10 ||
                           target == 0x100caeb0 || target == 0x100cb590 || target == 0x100cbde0 ||
                           target == 0x100cdef0 || target == 0x100ce320 || target == 0x100d06f0 ||
                           target == 0x100d12d0 || target == 0x100d2a80 || target == 0x100d2f50 ||
                           target == 0x100d3150 || target == 0x100d3230 || target == 0x100d6300 ||
                           target == 0x100d6af0 || target == 0x100d71a0 || target == 0x100dca00 ||
                           target == 0x100dcc30 || target == 0x100dcd90 || target == 0x100dcfc0 ||
                           target == 0x100dd100 || target == 0x100dd200 || target == 0x100dd380 ||
                           target == 0x100dd500 || target == 0x100dd680 || target == 0x100dd7f0 ||
                           target == 0x100dd9b0 || target == 0x100ddb70)
            owned<try_modern_database>(target, back);
        else if constexpr (target == 0x107156b0 || target == 0x107156f0 || target == 0x10715880 ||
                           target == 0x10717890 || target == 0x10717a10 || target == 0x10717b20 || target == 0x10718130)
            owned<try_modern_date>(target, back);
        else if constexpr (target == 0x10739de0)
            owned<try_modern_file_open>(target, back);
        else if constexpr (target == 0x100f55b0 || target == 0x100f5770 || target == 0x10103510)
            owned<try_modern_finance>(target, back);
        else if constexpr (target == 0x1048ad10 || target == 0x1048b180)
            owned<try_modern_fix_man>(target, back);
        else if constexpr (target == 0x106fdb00 || target == 0x106fec70)
            owned<try_modern_fog_of_war>(target, back);
        else if constexpr (target == 0x1077b720)
            service<target, try_modern_formatted_output, formatted_output_entries>(
                back, s.formatted_output_original, s.formatted_output_entry_original,
                s.formatted_output_original_resume, s.formatted_output_observer);
        else if constexpr (target == 0x10768810 || target == 0x10769b60)
            owned<try_modern_graph_carbon>(target, back);
        else if constexpr (target == 0x10148eb0 || target == 0x1014c2e0)
            owned<try_modern_human_manager>(target, back);
        else if constexpr (target == 0x10187680)
            owned<try_modern_injury_unit>(target, back);
        else if constexpr (target == 0x1074b830 || target == 0x1074b960 || target == 0x1074bab0 || target == 0x1074c570)
            owned<try_modern_linked_text>(target, back);
        else if constexpr (target == 0x10727890)
            owned<try_modern_localization_format>(target, back);
        else if constexpr (target == 0x10727880)
            owned<try_modern_localization_lookup>(target, back);
        else if constexpr (target == 0x1076f7d0)
            owned<try_modern_main_program>(target, back);
        else if constexpr (target == 0x10211e70)
            owned<try_modern_match_man>(target, back);
        else if constexpr (target == 0x1029eb20)
            owned<try_modern_match_stats>(target, back);
        else if constexpr (target == 0x10698bb0)
            owned<try_modern_media>(target, back);
        else if constexpr (target == 0x10778300)
            service<target, try_modern_memory_primitives, memory_primitives_entries>(
                back, s.memory_primitives_original, s.memory_primitives_entry_original,
                s.memory_primitives_original_resume, s.memory_primitives_observer);
        else if constexpr (target == 0x102bdf90 || target == 0x102cb4b0 || target == 0x102cb570 || target == 0x102cbc10)
            owned<try_modern_news>(target, back);
        else if constexpr (target == 0x102de3c0)
            owned<try_modern_player_regen>(target, back);
        else if constexpr (target == 0x10303090 || target == 0x10303560)
            owned<try_modern_player_stats>(target, back);
        else if constexpr (target == 0x10768300)
            owned<try_modern_qsort4x>(target, back);
        else if constexpr (target == 0x10738d10 || target == 0x10738e00 || target == 0x10738e60)
            owned<try_modern_record_list>(target, back);
        else if constexpr (target == 0x1030d4a0 || target == 0x1030d6e0 || target == 0x1030dcd0 ||
                           target == 0x1030dee0 || target == 0x1030e110 || target == 0x1030e2a0)
            owned<try_modern_record_utils>(target, back);
        else if constexpr (target == 0x1077b770)
            service<target, try_modern_rng_core, rng_core_entries>(
                back, s.rng_original, s.rng_entry_original,
                s.rng_original_resume, s.rng_observer);
        else if constexpr (target == 0x10369080 || target == 0x1036fbf0)
            owned<try_modern_shortlist_manager>(target, back);
        else if constexpr (target == 0x10775540 || target == 0x10775550 || target == 0x10775600)
            service<target, try_modern_stdlib_core, stdlib_core_entries>(
                back, s.stdlib_core_original, s.stdlib_core_entry_original,
                s.stdlib_core_original_body, s.stdlib_core_observer);
        else if constexpr (target == 0x107766f0)
            service<target, try_modern_stream_buffer, stream_buffer_entries>(
                back, s.stream_buffer_original, s.stream_buffer_entry_original,
                s.stream_buffer_original_resume, s.stream_buffer_observer);
        else if constexpr (target == 0x10775fe0 || target == 0x10776360)
            service<target, try_modern_stream_io, stream_io_entries>(
                back, s.stream_io_original, s.stream_io_entry_original,
                s.stream_io_original_resume, s.stream_io_observer);
        else if constexpr (target == 0x1077dbd0 || target == 0x1077dbf0 || target == 0x1077dc90)
            service<target, try_modern_string_core, string_core_entries>(
                back, s.string_original, s.string_entry_original,
                s.string_original_resume, s.string_observer);
        else if constexpr (target == 0x10117490)
            owned<try_modern_tactics>(target, back);
        else if constexpr (target == 0x103ecef0 || target == 0x103ed520 || target == 0x103f43b0)
            owned<try_modern_transfer_manager>(target, back);
        else if constexpr (target == 0x10738c00 || target == 0x10738c20 || target == 0x10738ca0)
            owned<try_modern_utility_object>(target, back);
        else if constexpr (target == 0x107464d0 || target == 0x107465a0)
            owned<try_modern_utils>(target, back);
        else if constexpr (target == 0x10747a80 || target == 0x10747cc0)
            owned<try_modern_zipdir>(target, back);
        else {
            static_assert(target == 0x10060c00 || target == 0x10167590 || target == 0x10168a00 || target ==
                          0x102aee30 || target == 0x1030f150 || target == 0x1030f2a0 || target == 0x10310f70 ||
                          target == 0x10311a10 || target == 0x10311f30 || target == 0x10312340 || target ==
                          0x103124d0 || target == 0x103172f0 || target == 0x103189c0 || target == 0x10318be0 ||
                          target == 0x10318eb0 || target == 0x10334270 || target == 0x10700840 || target ==
                          0x1077fc28);
            external(target, back);
        }
        return c.r(3);
    }
};
} // namespace cm::aot::player_search
