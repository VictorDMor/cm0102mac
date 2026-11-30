#pragma once
#include "guest_abi.hpp"
#include <cstdint>
#include <initializer_list>
#include <span>

// Answers given on the news screen itself. The two answer buttons are not a second
// implementation of anything: they open the item's dedicated screen through its own callback,
// exactly as the item's action button does, and the screen manager then presses the dedicated
// screens' own Accept/Reject controls (found by their action numbers) in the original order.
namespace cm::aot::news_inline {
using guest::Cpu;
inline constexpr int accept_action = 30511, reject_action = 30512;
enum class Answer { accept, reject };

// One press: the dedicated screen's draw routine, and the action number of the control to press.
struct Step { std::uint32_t builder; int action; };

// What the news screen offers for an item type: the captions come from a text pool of the game
// (Accept/Reject from the transfer screens', Yes/No from the manager screens'), and `negotiate` is
// the transfer pool's text for the item's own action button ("Negotiate") when it replaces "Respond".
struct Offer {
    bool answers = false;
    std::uint32_t negotiate = 0;
    int pool_slot = 0;
    std::uint32_t accept_text = 0, reject_text = 0;
};
Offer offered(int type);
std::span<const Step> plan(int type, Answer);

// The answers exist only in the application (a platform is attached); checks that compare the
// news screen with the original never see them unless a test turns them on.
bool enabled(const aot::State&);
void force(int mode);  // -1 off, 0 by platform, 1 on

// The transfer pool texts (the dedicated screens' own captions).
inline constexpr int transfer_pool = -0x4ad0, manager_pool = -0x5310;
inline constexpr std::uint32_t reject_text = 0x608, negotiate_text = 0x60f, accept_text = 0x619, no_text = 0x508, yes_text = 0x50b;

void arm(std::span<const Step>);
void disarm();
bool armed();
// Called by the screen manager's loop when no control was hit: the control to press on the
// current screen (built by `builder`), or -1. Disarms when the plan cannot go on.
std::int32_t next_control(Cpu&, std::uint32_t display, std::uint32_t builder);
inline constexpr std::uint32_t news_builder = 0x102cea30;

// A call the original never made (the answers' captions and boxes): arguments from r3, the
// return address given, the result in r3. Kept apart from the listed call sites of the module.
std::uint32_t call(Cpu&, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments);
}
