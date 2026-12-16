// A byte-addressed synthetic file shared by successive archive operations.
// Intercept only allocation and the underlying file services. Directory,
// name handling, stream coding and member lifetime run through production.
#include "fixture.hpp"
#include "routine_check.hpp"

namespace cm::checks::zip {
namespace {
using Bytes = std::vector<std::uint8_t>;
constexpr Word cell = fixture + 0x1270, payload = fixture + 0x200000;
constexpr Word header = 264008, first = 199999, length = first + 131;
constexpr std::uint8_t fill = 0x8d;
const Bytes member_name{'R', 'o', 'w', 's', 0};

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
File* current;
bool route(State& s) {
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

Bytes sample() {
    // The first marker ends the 200000-byte output buffer. Its value
    // starts the next one. Split the run at 127 and close with another.
    Bytes rows;
    for (Word i = 0; i < first; ++i) rows.push_back(i % 2 ? 0x27 : 0x80);
    rows.insert(rows.end(), 128, 0xa7);
    rows.insert(rows.end(), {'C', 0x93, 0x93});
    return rows;
}

Bytes serialized(const Bytes& rows, Word version, bool shorten) {
    // Build the expected file independently of the codec, including the
    // untouched directory padding and the logical (decoded) member size.
    Bytes bytes(header, fill);
    bytes[0] = version;
    bytes[1] = 22;
    auto word = [&](Word at, Word value) {
        for (unsigned i = 0; i < 4; ++i) bytes[at + i] = std::uint8_t(value >> (24 - 8 * i));
    };
    word(4, 1);
    word(8, header);
    word(12, length);
    std::copy(member_name.begin(), member_name.end(), bytes.begin() + 16);
    if (version == 3) {
        bytes.insert(bytes.end(), rows.begin(), rows.end());
    } else {
        bytes.insert(bytes.end(), rows.begin(), rows.begin() + first);
        // There is no retry when the first transfer omits the marker.
        if (!shorten) bytes.push_back(0xff);
        bytes.insert(bytes.end(), {0xa7, 0x81, 0xa7, 'C', 0x82, 0x93});
    }
    return bytes;
}

void round_trip(Word version, bool shorten, bool truncate) {
    auto rows = sample();
    Session reference(rows, true, shorten), native(rows, false, shorten);
    auto call = [&](Word entry, std::initializer_list<std::pair<unsigned, Word>> args) {
        reference.run(entry, args);
        native.run(entry, args);
        const auto label = hex_address(entry);
        Image(*reference.state).compare(*native.state, label);
        const auto& a = reference.file;
        const auto& b = native.file;
        require(a.log == b.log && a.bytes == b.bytes && a.offset == b.offset, "File effects at " + label);
        const auto& prior = zipdir_diagnostics(*reference.state);
        const auto& now = zipdir_diagnostics(*native.state);
        require(now.calls.at(owner::Index::find(entry)) && prior.original_calls == now.calls &&
                    now.calls == now.returns,
                "Member route counts at " + label);
        return guest::Cpu(*native.state).r(3);
    };

    call(open_member, {{3, path}, {4, name}, {5, 1}, {6, 22}, {7, version}});
    Word position = 0;
    for (Word n : {first, 127u, 1u, 3u}) {
        require(call(write_member, {{3, payload + position}, {4, 1}, {5, n}, {6, handle}}) == n, "Write member bytes");
        position += n;
    }
    call(close_member, {{3, cell}});
    require(native.file.bytes == serialized(rows, version, shorten), "Serialized archive differs from expected bytes");
    if (shorten) return;

    for (Session* session : {&reference, &native}) {
        session->state->memory.copy_in(payload, Bytes(length, 0));
        if (truncate) session->file.bytes.pop_back();
    }
    call(open_member, {{3, path}, {4, name}, {5, 0}, {6, 22}, {7, version}});
    position = 0;
    for (Word n : {first + 1, 126u, 4u}) {
        const bool short_plain = version == 3 && truncate && position + n == length;
        require(call(read_member, {{3, payload + position}, {4, 1}, {5, n}, {6, handle}}) == n - Word(short_plain),
                "Read member bytes");
        position += n;
    }
    require(!call(read_member, {{3, payload}, {4, 1}, {5, 1}, {6, handle}}), "Logical EOF");
    call(close_member, {{3, cell}});
    if (truncate) {
        // Plain reads leave the missing byte untouched. Compressed reads
        // reuse the first byte of the last input window on an empty refill.
        if (version == 3)
            rows.back() = 0;
        else
            rows[length - 2] = rows[length - 1] = 0xa7;
    }
    require(native.state->memory.copy_out(payload, length) == rows, "Decoded member bytes");
}
} // namespace
} // namespace cm::checks::zip

int main() try {
    for (auto version : {3u, 4u})
        for (bool truncate : {false, true}) cm::checks::zip::round_trip(version, false, truncate);
    cm::checks::zip::round_trip(4, true, false);
    std::cout << "Five archive flows matched the generated reference and expected file bytes\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
