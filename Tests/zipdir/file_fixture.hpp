#pragma once
// A byte-addressed synthetic file shared by successive archive operations.
// Intercept only allocation and the underlying file services. Directory,
// name handling, stream coding and member lifetime run through production.
#include "fixture.hpp"
#include "routine_check.hpp"

namespace cm::checks::zip::file_fixture {
using Bytes = std::vector<std::uint8_t>;
constexpr Word cell = fixture + 0x1270, payload = fixture + 0x200000;
constexpr Word header = 264008;
constexpr std::uint8_t fill = 0x8d;
inline const Bytes member_name{'R', 'o', 'w', 's', 0};

struct File {
    struct Event {
        Word target, offset;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> log;
    Bytes bytes;
    Word offset = 0;
    bool allocated = false, opened = false, shorten_flush = false;

    Word transfer(State& s, guest::Cpu& c) {
        const auto width = c.r(4), count = c.r(5);
        require(opened && c.r(6) == stream && width && std::uint64_t(width) * count <= header, "File transfer");
        Word done = count;
        if (s.pc == file_write) {
            if (shorten_flush && width == 1 && count == 200000) --done;
            const auto data = s.memory.copy_out(c.r(3), width * done);
            if (offset + data.size() > bytes.size()) bytes.resize(offset + data.size());
            std::copy(data.begin(), data.end(), bytes.begin() + offset);
        } else {
            done = std::min<Word>(count, (bytes.size() - offset) / width);
            if (done) s.memory.copy_in(c.r(3), Bytes(bytes.begin() + offset, bytes.begin() + offset + width * done));
        }
        offset += width * done;
        return done;
    }
    Word service(State& s) {
        guest::Cpu c(s);
        log.push_back({s.pc, offset, s.registers});
        switch (s.pc) {
        case allocate:
            require(!allocated && c.r(3) == 0xa21f0, "Allocate the member");
            allocated = true;
            s.memory.copy_in(handle, Bytes(0xa21f0, fill));
            return handle;
        case release:
            require(allocated && !opened && c.r(3) == handle && !c.u32(handle), "Release after file close");
            allocated = false;
            return 0;
        case file_open:
            require(allocated && !opened && c.r(3) == path, "Open archive path");
            if (bytes.empty() && c.r(4) == strings + 0x1e) return 0;
            require(c.r(4) == strings + (bytes.empty() ? 0x22 : 0x26), "Create or reopen archive");
            opened = true;
            offset = 0;
            return stream;
        case file_read:
        case file_write:
            return transfer(s, c);
        case file_tell:
            require(opened && c.r(3) == stream, "Tell");
            return offset;
        case file_seek:
            require(opened && c.r(3) == stream && ((!c.r(5) && c.r(4) <= bytes.size()) || (c.r(5) == 2 && !c.r(4))),
                    "Seek");
            offset = c.r(5) ? Word(bytes.size()) : c.r(4);
            return 0;
        case file_close:
            require(opened && c.r(3) == stream, "Close once");
            opened = false;
            return 0;
        default:
            throw std::logic_error("Unexpected file service");
        }
    }
};
inline File* current;
inline bool route(State& s) {
    switch (s.pc) {
    case allocate:
    case release:
    case file_open:
    case file_close:
    case file_seek:
    case file_tell:
    case file_read:
    case file_write:
        break;
    default:
        return false;
    }
    const auto value = current->service(s);
    guest::Cpu c(s);
    c.set(3, value);
    c.finish();
    return true;
}

struct Session {
    std::unique_ptr<State> state = input(open_member);
    File file;
    Session(const Bytes& rows, bool original, bool shorten) {
        auto& m = state->memory;
        m.map(handle, 0xa21f0);
        m.map(payload, rows.size());
        m.copy_in(payload, rows);
        m.copy_in(name, member_name);
        zipdir_diagnostics(*state).original = original;
        // Decline the generated in-place stream owner to reach the same
        // controlled transfer boundary in both directions.
        state->stream_io_original = true;
        file.shorten_flush = shorten;
    }
    void run(Word entry, std::initializer_list<std::pair<unsigned, Word>> args) {
        Scope<File> fixture(current, &file);
        Scope<bool(State&)> intercept(dispatch_probe, route);
        auto& s = *state;
        s.pc = entry;
        s.budget = s.executed + 30000000;
        guest::Cpu c(s);
        c.set(args);
        c.set_lr(return_sentinel);
        file.log.clear();
        run_owner_until(s, return_sentinel);
        require(c.sp() == stack && c.r(2) == toc && !s.native_scope && !s.native_calls, "Balanced archive call");
        if (entry == open_member) {
            require(c.r(3) == handle, "Open a member");
            c.put32(cell, c.r(3));
        } else if (entry == close_member) {
            require(!c.u32(cell) && !file.opened && !file.allocated, "Clear the member cell");
        }
    }
};
} // namespace cm::checks::zip::file_fixture
