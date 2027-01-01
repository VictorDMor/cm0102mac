#include "press_news_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/press_news/denial.hpp"
#include "compat/press_news/denial_text.hpp"
#include "compat/press_news/unrest.hpp"
#include "compat/press_news/unrest_text.hpp"
#include "compat/press_news/training_report.hpp"
#include "compat/press_news/training_report_text.hpp"
#include "compat/press_news/scout.hpp"
#include "compat/press_news/fine.hpp"
#include "compat/press_news/praise.hpp"
#include "compat/press_news/complaint_text.hpp"
#include "compat/press_news/complaints.hpp"
#include "compat/press_news/league.hpp"
#include "compat/press_news/award.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_PRESS_NEWS_ENTRY(address, function) press_news::function,
#include "compat/press_news/entries.inc"
#undef CM_PRESS_NEWS_ENTRY
});
} // namespace
bool try_modern_press_news(State& s, std::uint32_t entry) {
    return compat::dispatch_family<press_news::entries, owners, press_news_diagnostics>(s, entry);
}
} // namespace cm::aot
