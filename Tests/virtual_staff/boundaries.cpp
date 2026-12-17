#include "fixture.hpp"
#include "compat/virtual_staff/lifetime.hpp"
#include "guest_context_transfer.hpp"

namespace cm::checks::virtuals {
namespace {
constexpr Word controller = fixture + 0x1200, construction = 0x1042fe10, destruction = 0x10430030;
constexpr Word begin_list = 0x10738c00, end_list = 0x10738c20;
struct ListWatch final : UtilityObjectBoundaryObserver {
    unsigned entered = 0, returned = 0;
    void enter(const State&, Word entry, bool) override {
        require((entry == begin_list || entry == end_list) && !entered++, "Duplicate list entry");
    }
    void leave(State& s, Word entry, bool, UtilityObjectOutcome outcome) override {
        const Word back = entry == begin_list ? 0x1042fe3c : 0x1043005c;
        require(s.pc == back && s.dispatch_scope && s.dispatch_scope->return_pc() == back, "Missing list continuation");
        require(outcome == UtilityObjectOutcome::returned && !returned++, "Duplicate list return");
        throw GuestContextTransfer{&s, s.dispatch_scope};
    }
};

void list_continuations(bool nested_probe) {
    for (bool construct : {true, false})
        for (bool original : {false, true}) {
            auto state = input(construct ? construction : destruction);
            auto& s = *state;
            guest::Cpu c(s);
            c.set({{3, controller}, {4, 0}});
            c.put32(toc - 0x4aa8, invalid);
            static unsigned probes;
            probes = 0;
            auto inspect = +[](State& state) {
                if (state.pc == begin_list || state.pc == end_list) ++probes;
                return false;
            };
            Scope<bool(State&)> probe(dispatch_probe, nested_probe ? inspect : nullptr);
            ListWatch watch;
            auto& d = utility_object_diagnostics(s);
            d.original = original;
            Scope<UtilityObjectBoundaryObserver> installed(d.observer, &watch);
            GuestDispatchScope parent(s, return_sentinel);
            if (construct) {
                // The very next operation reads the first filename strand.
                // An unmapped sentinel proves that execution reached it.
                bool reached = false;
                try {
                    owner::construct(s, nullptr);
                } catch (const std::runtime_error& e) {
                    if (!std::string_view(e.what()).starts_with("Unmapped data access at " + hex_address(invalid)))
                        throw;
                    reached = true;
                }
                require(reached && c.sp() == stack - 0x350, "Constructor never continued");
            } else {
                owner::destroy(s, nullptr);
                require(s.pc == return_sentinel && c.sp() == stack && c.r(3) == controller,
                        "Destructor did not return");
            }
            require(probes == unsigned(nested_probe), "Missing list probe");
            require(s.dispatch_scope == &parent && watch.entered == 1 && watch.returned == 1, "Did not resume once");
        }
}
} // namespace
void check_boundaries() {
    list_continuations(false);
    list_continuations(true);
}
} // namespace cm::checks::virtuals
