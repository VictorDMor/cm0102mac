#pragma once
#include <cstdint>
#include <span>

namespace cm::checks::isolated {
using Word = std::uint32_t;

struct Branch {
    Word site, taken, next;
};
struct CallSite {
    Word site, target, back;
};
struct Shape {
    std::span<const Word> sites;
    std::span<const Branch> branches;
    std::span<const CallSite> calls;
};
} // namespace cm::checks::isolated
