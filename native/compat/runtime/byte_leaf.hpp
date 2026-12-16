#pragma once
#include "aot_runtime.hpp"
#include "guest_context_transfer.hpp"
#include "guest_register_frame.hpp"
#include <initializer_list>
#include <optional>

namespace cm::aot {
extern void (*native_scope_probe)(State&, std::uint32_t);

namespace compat {
// Only for frameless, call-free leaves that access individual bytes.
// The native scope is visible to callbacks, including the hardware fault
// reporter. Keep it unless every access is known to stay local.
class [[nodiscard]] ByteLeafScope {
    using Bytes = std::initializer_list<std::uint32_t>;
    std::optional<GuestNativeScope> scope;

    static bool observed(const Memory& memory, Bytes reads, Bytes writes) {
        if (native_scope_probe || memory.date_observer || memory.read_trace) return true;
        if (memory.observer)
            for (auto at : writes)
                if (memory.observer->observes_write(at, 1)) return true;
        // Exact bounds throw directly and cannot call the hardware reporter.
        if (!memory.exact_bounds()) {
            for (auto at : reads)
                if (!GuestRegisterFrame::mapped_span(memory, at, 1)) return true;
            for (auto at : writes)
                if (!GuestRegisterFrame::mapped_span(memory, at, 1)) return true;
        }
        return false;
    }

public:
    ByteLeafScope(State& s, std::uint32_t entry, Bytes reads, Bytes writes) {
        if (observed(s.memory, reads, writes)) [[unlikely]]
            scope.emplace(s, entry);
    }
};
} // namespace compat
} // namespace cm::aot
