#pragma once
#include "guest_abi.hpp"
#include "guest_context_transfer.hpp"
#include "menubar_adapter.hpp"
#include "season_reference.hpp"
#include <exception>
#include <ostream>
#include <stdexcept>

namespace cm::aot::replay {

// A quit can longjmp back to main_program. A recording can also end
// inside a command. Keep the raw counters intact and observe the cause
// independently on both dispatch paths, only for --route-counts menubar.
class MenuExit final : public compat::RoutineObserver {
    enum class Cause { none, quit, end, invalid };
    static constexpr std::uint32_t command = 0x102a54b0, resume = 0x1076f374;
    Cause cause = Cause::none;
    std::uint64_t calls = 0, ordinal = 0;
    std::uint32_t pc = 0, link = 0, stack = 0;

    void enter(const State&, std::uint32_t entry, bool) override {
        if (entry == command) ++calls;
    }
    void leave(State& s, std::uint32_t entry, bool, bool returned) override {
        if (returned) return;
        const auto reason = std::current_exception();
        if (!reason || !calls || entry != command || cause != Cause::none) {
            cause = Cause::invalid;
            return;
        }
        const guest::Cpu c(s);
        ordinal = calls;
        pc = s.pc;
        link = c.lr();
        stack = c.sp();
        cause = Cause::invalid;
        try {
            std::rethrow_exception(reason);
        } catch (const GuestContextTransfer& transfer) {
            // fatal_exit(0) resumes the original setjmp with r3 = 1.
            if (transfer.state == &s && transfer.destination && pc == resume && link == resume && c.r(3) == 1)
                cause = Cause::quit;
        } catch (const SeasonReplayComplete&) {
            cause = Cause::end;
        } catch (...) {
            // The dispatcher propagates the original exception.
        }
    }
public:
    void observe(State& s) {
        auto& d = menubar_diagnostics(s);
        if (d.observer) throw std::runtime_error("Conflicting menu route observers");
        d.observer = this;
    }
    void report(State& s, bool season, std::ostream& out) const {
        if (cause == Cause::none) return;
        const guest::Cpu c(s);
        if (cause == Cause::invalid || ordinal != calls || !pc || !link || !stack ||
            (cause == Cause::end && (!season || s.pc != pc || c.lr() != link || c.sp() != stack)))
            throw std::runtime_error("Unexpected menu exit");
        out << "route transfer: menubar " << hex_address(command) << " call=" << ordinal
            << " cause=" << (cause == Cause::quit ? "longjmp" : "end") << " pc=" << hex_address(pc)
            << " lr=" << hex_address(link) << " sp=" << hex_address(stack) << '\n';
    }
};
} // namespace cm::aot::replay
