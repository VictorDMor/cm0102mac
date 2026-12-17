#include "file_fixture.hpp"

namespace cm::checks::zip {
namespace {
using namespace file_fixture;
constexpr Word first = 199999, length = first + 131;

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
