#pragma once
#include "routine_check.hpp"

#ifdef CM_INSTRUCTION_FAULT_REFERENCE
namespace cm::aot {
bool instruction_fault_reference(State&);
}
#endif

namespace cm::checks {
// A production page charges a straight-line block together. For example,
// a fault in its second load leaves the PC at the first instruction.
// Use the instruction-stepped original only for fault comparisons. Every
// external dependency still enters through its ordinary production page.
class FaultReference {
    decltype(aot::dispatch_probe) previous = aot::dispatch_probe;
public:
    explicit FaultReference(bool fault) {
#ifdef CM_INSTRUCTION_FAULT_REFERENCE
        if (fault) {
            if (previous) throw std::logic_error("Nested instruction fault probe");
            aot::dispatch_probe = aot::instruction_fault_reference;
        }
#else
        (void)fault;
#endif
    }
    ~FaultReference() { aot::dispatch_probe = previous; }
};
} // namespace cm::checks
