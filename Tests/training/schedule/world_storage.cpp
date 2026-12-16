#include "world.hpp"
#include "code_fragment_adapter.hpp"
#include "routine_check.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"

namespace cm::checks::schedule::world {
namespace {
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
File* active = nullptr;
bool route(State& s) {
    if (s.pc != open_file && s.pc != callback) return false;
    guest::Cpu c(s);
    c.set(3, active->service(c));
    c.finish();
    return true;
}

struct Transfer {
    Session session;
    File file;
    Transfer(const State& initial, bool original, Word entry, const Bytes& input, Stream mode)
        : session(initial, original) {
        auto& s = *session.state;
        guest::Cpu c(s);
        file.writing = entry == write_file;
        file.bytes = input;
        file.mode = mode;
        constexpr auto close = 11;
        const auto items = file.writing ? 6 : 4;
        require(stream_buffer_entries[close] == 0x107766f0 &&
                    stream_io_entries[items] == (file.writing ? 0x10776360 : 0x10775fe0),
                "stream selector index");
        reset_stream_io_diagnostics(s);
        reset_stream_buffer_diagnostics(s);
        const bool forced = mode == Stream::original;
        s.stream_io_entry_original[items] = forced;
        s.stream_buffer_entry_original[close] = forced;
        if (entry == filter || entry == probe) {
            c.set({{3, pathname}, {4, output}});
            if (entry == filter) {
                const auto descriptor = c.toc(-0x6218);
                entry = c.u32(descriptor);
                c.set(2, c.u32(descriptor + 4));
            }
        } else
            c.set({{3, record}, {4, pathname}});
        Scope<File> fixture(active, &file);
        Scope<bool(State&)> intercepted(dispatch_probe, route);
        Scope<CodeFragmentBoundaryObserver> imports(s.code_fragment_observer, &file);
        session.run(entry);
        require(session.count(entry) == 1 && file.opens == 1 && file.lookups == file.writing && !c.u32(descriptor) &&
                    !(c.u16(descriptor + 4) & 0x1c0),
                "stream lifetime " + hex_address(entry));
        if (mode == Stream::callbacks) {
            require(file.closes == 1, "schedule callback close");
        } else {
            const unsigned parts = entry == filter || entry == probe ? 1 : 6;
            require(!dispatch_probe && s.stream_io_calls[items] == (forced ? 0 : parts) &&
                        s.stream_io_original_calls[items] == (forced ? parts : 0) &&
                        s.stream_buffer_calls[close] == !forced && s.stream_buffer_original_calls[close] == forced &&
                        !s.stream_io_original_resume && !s.stream_buffer_original_resume,
                    "schedule stream entry selectors");
            if (file.writing) file.bytes = s.memory.copy_out(storage, 144);
        }
        if (entry == filter) require(session.count(probe) == 1, "filter did not call probe");
    }
};

Bytes check(const State& initial, Word entry, const Bytes& bytes, Word expected, Stream mode = Stream::callbacks) {
    const auto label = "schedule stream " + hex_address(entry) + "/" + std::to_string(bytes.size());
    Transfer reference(initial, true, entry, bytes, mode);
    Transfer active(initial, false, entry, bytes, mode);
    reference.session.compare(active.session, label);
    require(reference.file.events == active.file.events && reference.file.bytes == active.file.bytes &&
                reference.file.cursor == active.file.cursor,
            label + " stream trace");
    const auto& s = *active.session.state;
    require(s.r<4>(12) == expected, label + " result " + std::to_string(s.r<4>(12)));
    if (entry == read_file) {
        const auto count = bytes.size();
        constexpr std::array<std::uint8_t, 5> valid{0, 2, 0, 0xcb, 1};
        const auto limit = count >= 108 && std::equal(valid.begin(), valid.end(), bytes.begin()) ? count : 0;
        auto row = initial.memory.copy_out(record, 152);
        for (unsigned i = 0; i < limit; ++i) row[i < 108 ? i + 40 : i - 104] = bytes[i];
        if (expected) {
            // The filename is published only after close.
            const auto basename = s.memory.copy_out(record + 45, 5);
            require(basename == Bytes{'P', 'l', 'a', 'n', 0}, "schedule filename");
            std::ranges::copy(basename, row.begin() + 45);
            row[148] = row[149] = 1;
        }
        require(row == s.memory.copy_out(record, 152), label + " visible bytes");
    }
    std::cout << label << " callbacks=" << active.file.events.size() << " bytes=" << active.file.cursor << std::endl;
    return active.file.bytes;
}
} // namespace

void check_files(const State& initial) {
    auto state = clone(initial);
    guest::Cpu c(*state);
    state->memory.copy_in(pathname, {'T', 'm', 'p', ':', 'P', 'l', 'a', 'n', '.', 't', 'c', 't', 0});
    for (Word i = 0; i < 152; ++i) c.put8(record + i, 19 * i + 13);
    c.put32(record + 40, 0x200cb);
    c.put8(record + 44, 1);
    const auto disk = check(*state, write_file, {}, 1);
    auto expected = state->memory.copy_out(record + 40, 108);
    const auto rest = state->memory.copy_out(record + 4, 36);
    expected.insert(expected.end(), rest.begin(), rest.end());
    require(disk == expected, "schedule serialized bytes and order");
    for (auto mode : {Stream::buffered, Stream::original})
        require(check(*state, write_file, {}, 1, mode) == disk, "buffered schedule bytes");
    for (Word i = 0; i < 152; ++i) c.put8(record + i, 0xdb);
    check(*state, read_file, disk, 1);
    for (auto mode : {Stream::buffered, Stream::original}) {
        check(*state, read_file, disk, 1, mode);
        check(*state, filter, disk, 1, mode);
    }
    for (auto n : {0, 107, 108, 111, 124, 125, 127, 143})
        check(*state, read_file, Bytes(disk.begin(), disk.begin() + n), 0);
    check(*state, probe, disk, 1);
    check(*state, filter, disk, 1);
    auto invalid = disk;
    invalid[4] = 0xff;
    check(*state, filter, invalid, 2);
    check(*state, read_file, invalid, 0);
    invalid[4] = 1;
    invalid[0] = 1;
    check(*state, read_file, invalid, 0);
}
} // namespace cm::checks::schedule::world
