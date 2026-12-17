#pragma once
#include "compat/runtime/native_call.hpp"

namespace cm::aot::news {
// The caller orders the cursor change and the field access. Keep the
// NEWS entry per word so its validation, stack and observers stay live.
class PayloadWord {
    static constexpr std::uint32_t writer = 0x102cb4b0, reader = 0x102cb570;
    static bool enter(State&, std::uint32_t);

public:
    static void write(compat::NativeCall& call, std::uint32_t back) { call.owned<enter>(writer, back); }
    static void read(compat::NativeCall& call, std::uint32_t back) { call.owned<enter>(reader, back); }
};
} // namespace cm::aot::news
