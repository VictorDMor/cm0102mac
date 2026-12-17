#pragma once
#include <cstdint>

namespace cm::aot::guest {
class Cpu;
}
namespace cm::aot::virtual_staff {
// The entire slot word reaches the two reservation calls. The match
// registration stores only its signed low half.
enum class Slot : std::uint32_t { automatic = 0xffffffff, shared = 0xfffffffe, spare = 0xfffffffd };
struct MatchSquads {
    std::uint32_t manager, fixture;
    void prepare(guest::Cpu&, Slot, std::uint32_t back, std::uint32_t retry = 0) const;
    void release(guest::Cpu&, std::uint32_t back) const;
};
} // namespace cm::aot::virtual_staff
