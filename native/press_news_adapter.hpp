#pragma once
#include "compat/runtime/routine_family.hpp"

namespace cm::aot {
namespace press_news {
inline constexpr auto entries = std::to_array<std::uint32_t>({
#define CM_PRESS_NEWS_ENTRY(address, function) address,
#include "compat/press_news/entries.inc"
#undef CM_PRESS_NEWS_ENTRY
});
using Index = compat::EntryIndex<entries>;
static_assert(entries.size() == 29);
} // namespace press_news

using PressNewsDiagnostics = compat::FamilyDiagnostics<press_news::entries.size()>;
PressNewsDiagnostics& press_news_diagnostics(State&);
const PressNewsDiagnostics& press_news_diagnostics(const State&);
bool try_modern_press_news(State&, std::uint32_t entry);
} // namespace cm::aot
