#include "news_screens_inline.hpp"
#include "aot_runtime.hpp"
#include <algorithm>
#include <array>
#include <vector>

namespace cm::aot::news_inline {
namespace {
// The dedicated screens' draw routines, and the actions of their own controls (found in each
// draw routine's button calls and the command that answers them; see the inventory).
// TRANSFER_SCREENS.CPP: the bid's proposal screen, its confirmation and rejection screens, the
// delay decision and the completion confirmation.
constexpr std::uint32_t proposal = 0x10417b60, offer_context = 0x1041eb10, bid_rejection = 0x1041f8f0,
                        delay_decision = 0x10421fb0, completion = 0x10423270;
// Manager, competition, contract and discipline screens.
constexpr std::uint32_t job_offer = 0x101c94e0, friendly_invitation = 0x10048e00, tournament_invitation = 0x10049550,
                        place_application = 0x10075410, fifth_round_entry = 0x104c65a0, squad_confirmation = 0x102bd920,
                        appeal = 0x106fcbb0, transfer_request = 0x10093bd0;
struct Entry {
    int type;
    Offer offer;
    std::array<Step, 2> accept, reject;
    unsigned accept_steps, reject_steps;
};
constexpr Offer accept_reject{true, 0, transfer_pool, accept_text, reject_text};
constexpr Offer yes_no{true, 0, manager_pool, yes_text, no_text};
constexpr Offer bid{true, negotiate_text, transfer_pool, accept_text, reject_text};
constexpr Step none{0, 0};
constexpr std::array entries{
    // 4000: Accept 29 then the confirmation's Yes 3; Reject 27 then the rejection screen's Reject 2
    // (with the reason the game has already selected). The item's own button becomes Negotiate.
    Entry{4000, bid, {Step{proposal, 29}, Step{offer_context, 3}}, {Step{proposal, 27}, Step{bid_rejection, 2}}, 2, 2},
    Entry{4011, accept_reject, {Step{delay_decision, 3}, none}, {Step{delay_decision, 2}, none}, 1, 1},
    Entry{4005, yes_no, {Step{completion, 3}, none}, {Step{completion, 1}, none}, 1, 1},
    Entry{6004, accept_reject, {Step{job_offer, 2}, none}, {Step{job_offer, 1}, none}, 1, 1},
    Entry{6, accept_reject, {Step{friendly_invitation, 3}, none}, {Step{friendly_invitation, 2}, none}, 1, 1},
    Entry{9, accept_reject, {Step{tournament_invitation, 3}, none}, {Step{tournament_invitation, 2}, none}, 1, 1},
    Entry{22, yes_no, {Step{place_application, 2}, none}, {Step{place_application, 1}, none}, 1, 1},
    // 40: the screen's Yes carries action 1 and its No action 2.
    Entry{40, yes_no, {Step{fifth_round_entry, 1}, none}, {Step{fifth_round_entry, 2}, none}, 1, 1},
    Entry{34, yes_no, {Step{squad_confirmation, 2}, none}, {Step{squad_confirmation, 1}, none}, 1, 1},
    Entry{2002, yes_no, {Step{appeal, 2}, none}, {Step{appeal, 1}, none}, 1, 1},
    Entry{2003, yes_no, {Step{appeal, 2}, none}, {Step{appeal, 1}, none}, 1, 1},
    Entry{3007, yes_no, {Step{transfer_request, 0x20}, none}, {Step{transfer_request, 0x21}, none}, 1, 1},
};
const Entry* find(int type) {
    for (const auto& entry : entries) if (entry.type == type) return &entry;
    return nullptr;
}
int forced = 0;
std::vector<Step> pending;
unsigned waited = 0;
bool opened = false;  // a screen other than the news screen has been seen since arming
}

Offer offered(int type) {
    const auto* entry = find(type);
    return entry ? entry->offer : Offer{};
}
std::span<const Step> plan(int type, Answer answer) {
    const auto* entry = find(type);
    if (!entry) return {};
    return answer == Answer::accept ? std::span<const Step>(entry->accept.data(), entry->accept_steps)
                                    : std::span<const Step>(entry->reject.data(), entry->reject_steps);
}
bool enabled(const aot::State& s) { return forced > 0 || (forced == 0 && s.platform != nullptr); }
void force(int mode) { forced = mode; }

void arm(std::span<const Step> steps) { pending.assign(steps.begin(), steps.end()); waited = 0; opened = false; }
void disarm() { pending.clear(); waited = 0; opened = false; }
bool armed() { return !pending.empty(); }

std::uint32_t call(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments) {
    unsigned n = 3;
    for (const auto value : arguments) c.set(n++, value);
    c.call(target, back);
    return c.r(3);
}

std::int32_t next_control(Cpu& c, std::uint32_t display, std::uint32_t builder) {
    if (pending.empty()) return -1;
    // The news screen again after the dedicated screen was seen: the answer is complete. Before
    // that the dedicated screen may only replace the history entry a loop iteration late, so the
    // news screen gets the same few iterations of grace as any other unexpected screen.
    if (builder == news_builder && opened) { disarm(); return -1; }
    if (builder != news_builder) opened = true;
    if (builder != pending.front().builder) {
        if (++waited > 3) disarm();
        return -1;
    }
    const unsigned count = std::min<unsigned>(1200, c.u16(display + 0x129da6));
    for (unsigned i = 0; i < count; ++i) {
        if (std::int16_t(c.u32(display + 0xba864 + i * 0x17c + 8)) != pending.front().action) continue;
        pending.erase(pending.begin());
        waited = 0;
        return std::int32_t(i);
    }
    // The screen offers no such control (a stale offer, another footer): leave it for the user.
    disarm();
    return -1;
}
}
