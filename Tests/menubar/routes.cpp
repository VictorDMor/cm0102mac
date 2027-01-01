#include "menubar_adapter.hpp"
#include "support/adapter_routes.hpp"
#include "compat/replay/checks/menu_exit.hpp"
#include <iostream>
#include <sstream>

namespace {
enum class Ending { quit, end, wrongEnd, noCapture, wrongTarget, wrongStack, wrongResult, noDestination, fault, resumed };
void checkExit(Ending ending) {
    using namespace cm::aot;
    replay::MenuExit trace;
    auto state = std::make_unique<State>();
    trace.observe(*state);
    auto& s = *state;
    guest::Cpu c(s);
    GuestDispatchScope receiver(s);
    constexpr std::uint32_t command = 0x102a54b0;
    auto* observer = menubar_diagnostics(s).observer;
    observer->enter(s, command, false);
    s.pc = 0x1076f374;
    c.set_lr(s.pc);
    c.set(1, ending == Ending::wrongStack ? 0 : 0x70010000);
    c.set(3, ending == Ending::wrongResult ? 2 : 1);
    if (ending == Ending::wrongTarget) s.pc += 4;
    try {
        if (ending == Ending::end || ending == Ending::wrongEnd || ending == Ending::noCapture)
            throw SeasonReplayComplete{};
        if (ending == Ending::fault) throw std::runtime_error("Simulated fault");
        throw GuestContextTransfer{&s, ending == Ending::noDestination ? nullptr : &receiver};
    } catch (...) {
        observer->leave(s, command, false, false);
    }
    if (ending == Ending::resumed) {
        observer->enter(s, command, false);
        observer->leave(s, command, false, true);
    }
    std::ostringstream out;
    bool rejected = false;
    if (ending == Ending::wrongEnd) s.pc += 4;
    try { trace.report(s, ending != Ending::noCapture, out); } catch (const std::runtime_error&) { rejected = true; }
    const bool valid = ending == Ending::quit || ending == Ending::end;
    cm::semantic_io_checks::require(valid ? !rejected && out.str().contains("call=1") : rejected && out.str().empty(),
                                    "Wrong menu exit classification");
}
} // namespace

int main(int argc, char** argv) try {
    using namespace cm::aot;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    for (auto ending : {Ending::quit, Ending::end, Ending::wrongEnd, Ending::noCapture,
                        Ending::wrongTarget, Ending::wrongStack, Ending::wrongResult,
                        Ending::noDestination, Ending::fault, Ending::resumed})
        checkExit(ending);
    const std::set<std::uint32_t> indirect{
        0x102aa490, 0x102aa850, 0x102aac10, 0x102aace0, 0x102aad10, 0x102aad50};
    cm::checks::routes::check_routes(
        menubar::entries, [](State& s) -> auto& { return menubar_diagnostics(s); },
        try_modern_menubar, 0x102aadb0, 0, 364, profile, indirect, cm::checks::routes::Probes::all);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
