#pragma once
#include "call.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::training::detail {
template <Word Target> void storage(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<Target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
        back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original, s.cpp_object_storage_original_resume,
        s.cpp_object_storage_observer);
}
} // namespace cm::aot::training::detail
