#pragma once
#include "match_debugger_session.hpp"

namespace cm::aot::match_debugger {
class MatchEventsCapture final : public MemoryObserver {
    State& state_;
    std::uint32_t match_;
    bool injected_;
    MemoryObserver* previous_;
    std::function<void(MatchEvent)> event_;
    std::uint32_t word(std::uint32_t address) const {
        const auto bytes = state_.memory.copy_out(address, 4); return std::uint32_t(read_be<4>(bytes.data()));
    }
public:
    MatchEventsCapture(State& state, std::uint32_t match, bool injected, std::function<void(MatchEvent)> event)
        : state_(state), match_(match), injected_(injected), previous_(state.memory.date_observer), event_(std::move(event)) {
        state_.memory.date_observer = this;
    }
    ~MatchEventsCapture() { state_.memory.date_observer = previous_; }
    void mapped(std::uint32_t address, std::uint64_t size) override { if (previous_) previous_->mapped(address, size); }
    void cleared(std::uint32_t address, std::uint64_t size) override { if (previous_) previous_->cleared(address, size); }
    void read(std::uint32_t address, const std::uint8_t* bytes, unsigned size) override { if (previous_) previous_->read(address, bytes, size); }
    void written(std::uint32_t address, const std::uint8_t* bytes, std::size_t size) override {
        if (previous_) previous_->written(address, bytes, size);
        // Original commentary commits its twenty-byte ring record here, after
        // writing the event code, both player/side pairs and context pointer.
        // Observe the committed event; attempted/rejected commentary is absent.
        if (state_.pc != 0x10201704 || size != 1 || state_.r<4>(120) != match_) return;
        MatchEvent value;
        value.code = int(signed_value<2>(state_.r<4>(96))) - 8000;
        if (value.code < 0 || value.code > 676) throw std::runtime_error("Original commentary committed an unknown event");
        value.actor = int(signed_value<1>(state_.r<4>(100))); value.team = int(signed_value<1>(state_.r<4>(104)));
        value.other_actor = int(signed_value<1>(state_.r<4>(108))); value.other_team = int(signed_value<1>(state_.r<4>(112)));
        const auto staff_id = [&](int team, int actor) {
            if (team < 0 || team > 1 || actor < 0 || actor >= 20) return std::uint32_t(0);
            const auto staff = word(match_ + 0x311c + (unsigned(team) * 20 + unsigned(actor)) * 0x1c4 + 0x6c);
            return staff ? word(staff) : 0;
        };
        value.staff_id = staff_id(value.team, value.actor); value.other_staff_id = staff_id(value.other_team, value.other_actor);
        const auto time = state_.memory.copy_out(match_ + 0x7948, 2);
        Inspection clock; clock.elapsed_engine_units = std::int16_t(signed_value<2>(read_be<2>(time.data())));
        value.seconds = clock_seconds(clock); value.injected = injected_;
        event_(value);
    }
};
} // namespace cm::aot::match_debugger
