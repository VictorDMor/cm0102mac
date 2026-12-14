// Exercise the transport independently of the game's state and import decoder.
#include "compat/replay/transcript_stream.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>
#include <sys/wait.h>

namespace {
using cm::aot::transcript::Reader;
using cm::aot::transcript::Writer;
using Path = std::filesystem::path;
using Bytes = std::vector<std::uint8_t>;

void require(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}
template<class Operation> void rejects(Operation op, std::string_view reason) {
    try { op(); }
    catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).contains(reason)) return;
        throw;
    }
    throw std::runtime_error("Missing transcript failure: " + std::string(reason));
}

struct Directory {
    Path root;
    Directory() {
        auto name = (std::filesystem::temp_directory_path() / "cm-transcript-XXXXXX").string();
        require(mkdtemp(name.data()), "Cannot create temporary directory");
        root = name;
    }
    ~Directory() { std::error_code ec; std::filesystem::remove_all(root, ec); }
};

Bytes data(std::size_t size) {
    Bytes result(size);
    std::uint32_t seed = 0x12aff783;
    for (auto& byte : result) {
        seed = 1664525 * seed + 1013904223;
        byte = std::uint8_t(seed >> 24);
    }
    return result;
}
void encode(const Path& name, const Bytes& bytes) {
    Writer output(name);
    output.bytes(bytes.data(), bytes.size());
    output.finish();
}
template<class T> void scalar(Reader& input, const Bytes& bytes, std::size_t offset) {
    T expected;
    std::memcpy(&expected, bytes.data() + offset, sizeof(expected));
    require(input.take<T>() == expected, "Wrong scalar across a block boundary");
}
void boundaries(const Path& name, const Bytes& bytes) {
    Reader in(name);
    require(!in.at_end() && !in.at_end(), "Peek consumed input");
    in.bytes(nullptr, 0);
    in.skip(0);
    scalar<std::uint8_t>(in, bytes, 0);
    std::size_t past = 1;
    for (const auto split : {8192u, 16384u, 32768u, 65536u, 131072u}) {
        in.skip(split - 1 - past);
        scalar<std::uint16_t>(in, bytes, split - 1);
        scalar<std::uint32_t>(in, bytes, split + 1);
        scalar<std::uint64_t>(in, bytes, split + 5);
        past = split + 13;
    }
    Bytes rest(bytes.size() - past);
    in.bytes(rest.data(), rest.size());
    require(std::equal(rest.begin(), rest.end(), bytes.begin() + past), "Large direct read lost bytes");
    require(in.at_end() && in.at_end(), "Missing EOF");
    in.require_eof();
    rejects([&] { in.take<std::uint8_t>(); }, "Truncated");
}

void finish_and_skip(const Path& name, const Bytes& bytes) {
    Reader input(name);
    input.skip(bytes.size() - 1);
    rejects([&] { input.require_eof(); }, "trailing data");
    scalar<std::uint8_t>(input, bytes, bytes.size() - 1);
    input.require_eof();
    Reader short_input(name);
    rejects([&] { short_input.skip(bytes.size() + 1); }, "Truncated");
    Reader short_payload(name);
    Bytes too_many(bytes.size() + 32768);
    rejects([&] { short_payload.bytes(too_many.data(), too_many.size()); }, "Truncated");
}

void fork_read(const Path& name, const Bytes& bytes) {
    Reader in(name);
    scalar<std::uint32_t>(in, bytes, 0);
    const auto rest = [&] {
        scalar<std::uint64_t>(in, bytes, 4);
        in.skip(bytes.size() - 20);
        scalar<std::uint64_t>(in, bytes, bytes.size() - 8);
        in.require_eof();
    };
    const auto child = ::fork();
    require(child >= 0, "Cannot start transcript child");
    if (child == 0) {
        try { in.detach_after_fork(); rest(); }
        catch (...) { _exit(1); }
        _exit(0);
    }
    int status = 0;
    require(::waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0,
            "Detached transcript child lost its position");
    rest();
}

void integrity(const Path& name) {
    encode(name, {});
    Reader(name).require_eof();
    const auto run = [&] {
        Reader input(name);
        require(input.take<std::uint64_t>() == 0xdeadc0deu, "Wrong payload before gzip trailer");
        input.require_eof();
    };
    {
        Writer output(name);
        output.put(std::uint64_t{0xdeadc0de});
        output.finish();
    }
    run();
    const auto full = std::filesystem::file_size(name);
    for (unsigned i = 1; i <= 8; ++i) {
        std::filesystem::resize_file(name, full - i);
        rejects(run, "Truncated");
    }
    for (const auto count : {32767u, 32768u, 32769u, 65536u}) {
        encode(name, data(count));
        Reader clean(name);
        clean.skip(count);
        clean.require_eof();
        std::fstream stream(name, std::ios::in | std::ios::out | std::ios::binary);
        stream.seekg(-8, std::ios::end);
        const int crc = stream.get();
        stream.seekp(-8, std::ios::end);
        stream.put(char(crc ^ 1));
        stream.close();
        require(crc != EOF && stream.good(), "Could not corrupt the checksum");
        rejects([&] { Reader corrupt(name); corrupt.skip(count); corrupt.require_eof(); }, "checksum");

        // In particular a full last block can satisfy the payload read
        // before the missing trailer is discovered at end of stream.
        Bytes payload(count);
        encode(name, data(count));
        std::filesystem::resize_file(name, std::filesystem::file_size(name) - 1);
        rejects([&] {
            Reader incomplete(name);
            incomplete.bytes(payload.data(), count);
            incomplete.require_eof();
        }, "Truncated");
    }
}

void members(const Path& name, const Path& second) {
    encode(name, {1});
    encode(second, {2, 3});
    std::ofstream(name, std::ios::binary | std::ios::app) << std::ifstream(second, std::ios::binary).rdbuf();
    Reader input(name);
    require(input.take<std::uint8_t>() == 1, "Missing first gzip member");
    rejects([&] { input.require_eof(); }, "trailing data");
    require(input.take<std::uint8_t>() == 2 && input.take<std::uint8_t>() == 3, "Missing second gzip member");
    input.require_eof();

    std::filesystem::resize_file(name, std::filesystem::file_size(name) - 1);
    rejects([&] { Reader incomplete(name); incomplete.skip(3); incomplete.require_eof(); }, "Truncated");
    encode(name, data(32768));
    std::ofstream(name, std::ios::binary | std::ios::app) << "not another member";
    rejects([&] { Reader invalid(name); invalid.skip(32768); invalid.require_eof(); }, "Invalid");
}

void plain_input(const Path& name) {
    for (const std::string_view payload : {"", "C", "CM", "CMDAY001", "CMDAY002"}) {
        std::ofstream(name, std::ios::binary) << payload;
        Reader input(name);
        for (char byte : payload) require(input.take<char>() == byte, "Changed uncompressed header");
        input.require_eof();
    }
}
}

int main() {
    try {
        Directory dir;
        const auto name = dir.root / "test.gz";
        rejects([&] { Reader missing(name); }, "Cannot open");
        const auto bytes = data(2 * 1024 * 1024 + 39);
        encode(name, bytes);
        boundaries(name, bytes);
        finish_and_skip(name, bytes);
        fork_read(name, bytes);
        members(name, dir.root / "other.gz");
        plain_input(name);
        integrity(name);
        std::cout << "Transcript scalars, bulk reads, forks, skips, members, truncation and checksum controls passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
