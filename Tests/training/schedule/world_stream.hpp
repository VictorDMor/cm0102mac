#pragma once
#include "world.hpp"
#include "code_fragment_adapter.hpp"
#include "routine_check.hpp"

namespace cm::checks::schedule::world {
// Keep file bytes private to this check. The production binary stream,
// its refill/flush code, descriptor calls, copy and path parser still run.
constexpr Word descriptor = space + 0x1000, storage = descriptor + 0x100, vector = descriptor + 0x200;
constexpr Word callback = 0x102065e0, open_file = 0x107768f0;
enum class Stream { callbacks, buffered, original };
struct File final : CodeFragmentBoundaryObserver {
    struct Event {
        Word target;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> events;
    Bytes bytes;
    Word cursor = 0, opens = 0, closes = 0, lookups = 0;
    bool writing = false;
    Stream mode = Stream::callbacks;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) != "CarbonLib::FSMakeFSSpec") return false;
        guest::Cpu c(s);
        require(writing && !c.r(3) && !c.r(4) && c.lr() == 0x10739e9c, "schedule file lookup");
        ++lookups;
        events.push_back({s.pc, s.registers});
        c.set(3, 0);
        c.finish();
        return true;
    }
    Word open(guest::Cpu& c) {
        const auto flags = c.r(4);
        require(c.r(3) == pathname && c.u8(flags) == (writing ? 'w' : 'r') && c.u8(flags + 1) == 'b' &&
                    c.lr() == 0x10739ed0 && !opens,
                "schedule binary mode");
        ++opens;
        c.s.memory.clear(descriptor, 84);
        c.put32(descriptor, descriptor + 84);
        c.put16(descriptor + 4, 0x1c48);
        c.put8(descriptor + 8, writing ? 0x20 : 0x40);
        c.put32(descriptor + 32, storage);
        const Word capacity = mode == Stream::callbacks ? 16 : 256;
        c.put32(descriptor + 36, capacity);
        c.put32(descriptor + 40, storage);
        const Word available = mode == Stream::callbacks ? 0 : Word(bytes.size());
        c.put32(descriptor + 44, writing ? capacity : available);
        c.put32(vector, mode == Stream::callbacks ? callback : 0x10775fd0);
        c.put32(vector + 4, toc);
        for (auto offset : {60, 64, 68, 72}) c.put32(descriptor + offset, vector);
        if (mode != Stream::callbacks) {
            // A complete file fits the guest buffer. The flush and close
            // vectors return success in guest code. Disable the open hook
            // before the first item call so production service routing runs.
            require(writing || bytes.size() == 144, "incomplete buffered schedule");
            if (!writing) c.s.memory.copy_in(storage, bytes);
            dispatch_probe = nullptr;
        }
        return descriptor;
    }

    Word service(guest::Cpu& c) {
        events.push_back({c.s.pc, c.s.registers});
        if (c.s.pc == open_file) return open(c);
        require(c.r(3) == descriptor + 84 && opens == 1 && !closes, "schedule stream context");
        if (c.lr() == 0x10776740) {
            ++closes;
            return 0;
        }
        require(c.lr() == (writing ? 0x10775900 : 0x10775820), "unexpected stream callback " + hex_address(c.lr()));
        const Word requested = c.u32(c.r(5));
        require(requested > 0 && requested <= 144, "schedule transfer size");
        if (writing) {
            const auto block = c.s.memory.copy_out(c.r(4), requested);
            bytes.insert(bytes.end(), block.begin(), block.end());
            cursor += requested;
            return 0;
        }
        const auto n = std::min(Word(bytes.size()) - cursor, requested);
        c.put32(c.r(5), n);
        if (!n) return 2;
        c.s.memory.copy_in(c.r(4), Bytes(bytes.begin() + cursor, bytes.begin() + cursor + n));
        cursor += n;
        return 0;
    }
};
inline File* active = nullptr;
inline bool route(State& s) {
    if (s.pc != open_file && s.pc != callback) return false;
    guest::Cpu c(s);
    c.set(3, active->service(c));
    c.finish();
    return true;
}
} // namespace cm::checks::schedule::world
