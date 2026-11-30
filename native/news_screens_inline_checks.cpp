// The news screen's inline answers: which items offer them, the dedicated screens' controls each answer
// presses (and in which order), and what the screen manager's hook does when a screen is not the expected
// one. --corrupt is the negative control: the check must then fail.
#include "news_screens_inline.hpp"
#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include <cstring>
#include <iostream>

using namespace cm::aot;
using namespace cm::aot::news_inline;
namespace {
constexpr std::uint32_t data = 0x64000000, display = data + 0x1000, other_builder = 0x10400000;
unsigned failures = 0;
bool corrupt = false;
void expect(bool ok, const char* what) {
    if (corrupt && std::strcmp(what, "the corrupt control") == 0) ok = !ok;
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}
// A dedicated screen's display table with controls carrying the given actions.
void build(guest::Cpu& c, std::initializer_list<int> actions) {
    unsigned n = 0;
    for (const auto action : actions) c.put32(display + 0xba864 + n++ * 0x17c + 8, std::uint32_t(action));
    c.put16(display + 0x129da6, std::uint16_t(n));
}
}

int main(int argc, char** argv) {
    corrupt = argc > 1 && std::strcmp(argv[1], "--corrupt") == 0;
    auto state = std::make_unique<State>();
    guest::Cpu c(*state);
    state->memory.map(data, 0x200000);
    state->memory.copy_in(data, std::vector<std::uint8_t>(0x200000, 0));

    // Which items offer answers, and what they press.
    expect(offered(4000).answers && offered(4000).negotiate == negotiate_text, "a bid for a player offers answers and Negotiate");
    expect(offered(4011).answers && offered(4011).negotiate == 0, "a delay request offers answers");
    for (const int type : {6022, 3000, 3009, 3010, 3024, 3033, 3039, 4002, 4004, 4012, 4020, 4021, 4028, 4032, 4033, 24, 25, 28, 30, 39, 5000, 0})
        expect(!offered(type).answers && plan(type, Answer::accept).empty() && plan(type, Answer::reject).empty(), "other items offer nothing");
    const auto accept = plan(4000, Answer::accept), reject = plan(4000, Answer::reject);
    expect(accept.size() == 2 && accept[0].builder == 0x10417b60 && accept[0].action == 29 && accept[1].builder == 0x1041eb10 && accept[1].action == 3,
           "accepting a bid: the proposal's Accept, then the confirmation's Yes");
    expect(reject.size() == 2 && reject[0].action == 27 && reject[1].builder == 0x1041f8f0 && reject[1].action == 2,
           "rejecting a bid: the proposal's Reject, then the rejection screen's Reject");
    // One press each: type, draw routine, Accept/Yes action, Reject/No action, caption pool.
    struct One { int type; std::uint32_t builder; int accept, reject; int pool; };
    for (const auto& one : {One{4011, 0x10421fb0, 3, 2, transfer_pool}, One{4005, 0x10423270, 3, 1, manager_pool},
                            One{6004, 0x101c94e0, 2, 1, transfer_pool}, One{6, 0x10048e00, 3, 2, transfer_pool},
                            One{9, 0x10049550, 3, 2, transfer_pool}, One{22, 0x10075410, 2, 1, manager_pool},
                            One{40, 0x104c65a0, 1, 2, manager_pool}, One{34, 0x102bd920, 2, 1, manager_pool},
                            One{2002, 0x106fcbb0, 2, 1, manager_pool}, One{2003, 0x106fcbb0, 2, 1, manager_pool},
                            One{3007, 0x10093bd0, 0x20, 0x21, manager_pool}}) {
        const auto yes = plan(one.type, Answer::accept), no = plan(one.type, Answer::reject);
        const auto offer = offered(one.type);
        expect(offer.answers && offer.negotiate == 0 && offer.pool_slot == one.pool, "one-press types offer answers from the right pool");
        expect(offer.accept_text == (one.pool == transfer_pool ? accept_text : yes_text) &&
               offer.reject_text == (one.pool == transfer_pool ? reject_text : no_text), "captions match the pool");
        expect(yes.size() == 1 && yes[0].builder == one.builder && yes[0].action == one.accept, "one-press accept");
        expect(no.size() == 1 && no[0].builder == one.builder && no[0].action == one.reject, "one-press reject");
    }
    expect(accept_action != reject_action && accept_action != 30510 && reject_action != 30510, "answer actions differ from Read All");

    // Switching on: only the application (a platform) or a test.
    force(0);
    expect(!enabled(*state), "no answers without a platform");
    force(1); expect(enabled(*state), "answers when forced on");
    force(-1); expect(!enabled(*state), "answers when forced off");
    force(1);

    // The hook: nothing armed does nothing.
    expect(!armed() && next_control(c, display, plan(4000, Answer::accept)[0].builder) == -1, "nothing armed, nothing pressed");

    // Accepting: the proposal's control, then the confirmation's.
    arm(accept);
    build(c, {33, 27, 35, 28, 29, 5});
    expect(next_control(c, display, 0x10417b60) == 4, "the proposal's Accept is control 4");
    expect(armed(), "one step remains");
    build(c, {2, 3});
    expect(next_control(c, display, 0x1041eb10) == 1, "the confirmation's Yes is control 1");
    expect(!armed(), "the answer is complete");

    // Rejecting picks the other controls.
    arm(reject);
    build(c, {33, 27, 35, 28, 29});
    expect(next_control(c, display, 0x10417b60) == 1, "the proposal's Reject is control 1");
    build(c, {1, 1, 2});
    expect(next_control(c, display, 0x1041f8f0) == 2, "the rejection screen's Reject is the control with action 2");

    // A screen that lacks the control (the offer is no longer open): leave it to the user.
    arm(accept);
    build(c, {33, 27, 35, 28});
    expect(next_control(c, display, 0x10417b60) == -1 && !armed(), "no Accept offered: the plan is dropped");

    // Another screen first (a restriction message): wait a little, then drop the plan.
    arm(accept);
    build(c, {29});
    int pressed = 0;
    for (unsigned i = 0; i < 6; ++i) pressed += next_control(c, display, other_builder) >= 0;
    expect(pressed == 0 && !armed(), "an unexpected screen is never pressed, and the plan is dropped");

    // The dedicated screen replaces the history entry a few iterations late: the news screen on top
    // meanwhile does not drop the plan, and the control is pressed once the screen is there.
    arm(accept);
    build(c, {33, 27, 35, 28, 29});
    expect(next_control(c, display, news_builder) == -1 && armed(), "the news screen on top just after arming keeps the plan");
    expect(next_control(c, display, news_builder) == -1 && armed(), "and again one iteration later");
    expect(next_control(c, display, 0x10417b60) == 4 && armed(), "a late dedicated screen is pressed");
    // Back on the news screen once the dedicated screen was seen: the answer is complete or abandoned.
    expect(next_control(c, display, news_builder) == -1 && !armed(), "back on the news screen the plan is dropped");
    // The dedicated screen never comes: dropped after the grace.
    arm(accept);
    for (unsigned i = 0; i < 6; ++i) next_control(c, display, news_builder);
    expect(!armed(), "a screen that never opens drops the plan");

    // A one-press answer on the game's Yes/No layout (Back 1, No 2, Yes 3), as the invitations draw it.
    arm(plan(6, Answer::accept));
    build(c, {1, 2, 3});
    expect(next_control(c, display, 0x10048e00) == 2 && !armed(), "the invitation's Yes is control 2 and ends the answer");
    arm(plan(6, Answer::reject));
    build(c, {1, 2, 3});
    expect(next_control(c, display, 0x10048e00) == 1, "the invitation's No is control 1");
    // An invalid squad shows only Ok: nothing to press for Yes, the plan is dropped.
    arm(plan(34, Answer::accept));
    build(c, {1});
    expect(next_control(c, display, 0x102bd920) == -1 && !armed(), "no Yes on the invalid-squad screen");

    // The negative control: a plan pressing the wrong control must be caught by the check above.
    arm(accept);
    build(c, {33, 27, 35, 28, 29});
    expect(next_control(c, display, 0x10417b60) != 1, "the corrupt control");
    disarm();

    std::cout << (failures ? "FAILED " : "all checks passed, ") << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
