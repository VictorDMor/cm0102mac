#pragma once
#include "compat/runtime/native_call.hpp"
#include "utility_object_adapter.hpp"
#include "guest_frame_observation.hpp"

namespace cm::aot {

namespace utility_object {
// A list or utility method consumes the live guest frame left by each
// child. A handler can relocate that frame during the child's last load.
// In particular a resumed destructor still has a head link to publish.
class ObjectCall : public compat::NativeCall {
public:
    using NativeCall::NativeCall;

    template <auto Owner> void member(std::uint32_t target, std::uint32_t back, bool selected = true) {
        auto& s = cpu.s;
        const auto& memory = s.memory;
        const bool direct = selected && !needs_dispatch() && !native_scope_probe && !memory.observer &&
                            !memory.date_observer && !memory.read_trace &&
                            !utility_object_diagnostics(static_cast<const State&>(s)).observer;
        linked<Owner>(target, back, direct);
    }

    template <std::uint32_t Entry, auto Owner, const auto& Entries>
    void library(std::uint32_t back, bool original, const auto& overrides, std::uint32_t resume, const auto* observer) {
        member<Owner>(Entry, back, !observer && library_selected<Entry, Entries>(original, resume, overrides));
    }
};
} // namespace utility_object
} // namespace cm::aot
