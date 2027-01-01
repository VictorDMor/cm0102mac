#pragma once
#include "guest_abi.hpp"
#include "semantic_io_checks.hpp"

namespace cm::aot::transfer_manager::checks {
// Transfer reads and writes record the target and link at the start of
// each trace row. The version getter now runs without a guest instruction
// charge. Check the real call pair and leave its budget exhausted.
inline constexpr unsigned archive_trace_stride = 112;
inline void check_archive_version(guest::Cpu& c, std::uint32_t trace) {
    using cm::semantic_io_checks::require;
    const auto count = c.u32(trace);
    require(count != 0, "Missing transfer diagnostic source split");
    const auto previous = trace + 4 + (count - 1) * archive_trace_stride;
    require(c.u32(previous) == 0x10739890 && c.lr() == c.u32(previous + 4) + 4,
            "Version must follow the source split");
}
} // namespace cm::aot::transfer_manager::checks
