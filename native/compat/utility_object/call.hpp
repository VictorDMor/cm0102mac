#pragma once
#include "compat/runtime/native_call.hpp"
#include "compat/runtime/scoped_owner.hpp"
#include "utility_object_adapter.hpp"
#include "guest_frame_observation.hpp"

namespace cm::aot {

namespace utility_object {
// A list or utility method consumes the live guest frame left by each
// child. A handler can relocate that frame during the child's last load.
// In particular a resumed destructor still has a head link to publish.
class ObjectCall : public compat::NativeCall {
    bool observed() const {
        const State& s = cpu.s;
        return native_scope_probe || s.memory.observer || s.memory.date_observer || s.memory.read_trace ||
               utility_object_diagnostics(s).observer;
    }

public:
    using NativeCall::NativeCall;

    template <auto Owner> void member(std::uint32_t target, std::uint32_t back, bool selected = true) {
        auto& s = cpu.s;
        const bool direct = selected && !needs_dispatch();
        // Even a passive display observer needs the original transfer
        // destination if an allocation or a store reaches its surface.
        if (direct && observed()) {
            cpu.link(back);
            s.pc = target;
            return compat::run_scoped_owner(s, back, Owner);
        }
        linked<Owner>(target, back, direct);
    }

    template <std::uint32_t Entry, auto Owner, const auto& Entries>
    void library(std::uint32_t back, bool original, const auto& overrides, std::uint32_t resume, const auto* observer) {
        member<Owner>(Entry, back, !observer && library_selected<Entry, Entries>(original, resume, overrides));
    }
};
} // namespace utility_object
} // namespace cm::aot
