#pragma once
#include "support/isolated_oracle.hpp"
#include "routine_check.hpp"

namespace cm::checks::isolated {
// Follow a writable branch through the shipping pages. Each call outside
// the current body must visit the same port as the isolated reference.
template <Word First, Word End> class RedirectProbe {
    inline static thread_local SemanticDependencyDispatch* port = nullptr;
    RoutineChecker select{[](Word) { return false; }, 0, 0};

public:
    explicit RedirectProbe(SemanticDependencyDispatch& services) {
        require(!dispatch_probe && !port && !routine_checker, "Nested continuation probe");
        port = &services;
        routine_checker = &select;
        dispatch_probe = [](State& s) {
            if (s.pc >= First && s.pc < End) return false;
            port->call(s, s.pc, s.r<4>(4128));
            return true;
        };
    }
    RedirectProbe(const RedirectProbe&) = delete;
    RedirectProbe& operator=(const RedirectProbe&) = delete;
    ~RedirectProbe() {
        dispatch_probe = nullptr;
        routine_checker = nullptr;
        port = nullptr;
    }
};
} // namespace cm::checks::isolated
