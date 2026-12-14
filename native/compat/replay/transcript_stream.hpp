#pragma once
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>

namespace cm::aot::transcript {

// CMDAY001 and CMDAY002 both use the host's byte order. The event decoder
// owns the schema. This layer moves exactly the requested bytes in order.
inline constexpr unsigned chunk_limit = 1 << 20;

class Writer {
    gzFile file;

public:
    explicit Writer(const std::filesystem::path& path) {
        const int descriptor = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        file = descriptor < 0 ? nullptr : gzdopen(descriptor, "wb1");
        if (!file) {
            if (descriptor >= 0) ::close(descriptor);
            throw std::runtime_error("Cannot open private season transcript");
        }
    }
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;
    ~Writer() { if (file) gzclose(file); }

    void bytes(const void* data, std::size_t size) {
        auto* source = static_cast<const std::uint8_t*>(data);
        while (size) {
            const auto count = unsigned(std::min<std::size_t>(size, chunk_limit));
            if (gzwrite(file, source, count) != int(count))
                throw std::runtime_error("Cannot write private season transcript");
            source += count;
            size -= count;
        }
    }
    template<class T> void put(const T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        bytes(&value, sizeof(value));
    }
    void finish() {
        if (gzclose(std::exchange(file, nullptr)) != Z_OK)
            throw std::runtime_error("Cannot finalize private season transcript");
    }
};

class InputFile {
    std::filesystem::path path;
    int descriptor;

public:
    explicit InputFile(const std::filesystem::path& name) : path(name), descriptor(::open(name.c_str(), O_RDONLY)) {
        if (descriptor < 0) throw std::runtime_error("Cannot open private season transcript");
    }
    InputFile(const InputFile&) = delete;
    InputFile& operator=(const InputFile&) = delete;
    ~InputFile() { ::close(descriptor); }

    unsigned read(std::uint8_t* destination, unsigned size) {
        unsigned done = 0;
        while (done < size) {
            const auto n = ::read(descriptor, destination + done, size - done);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) throw std::runtime_error("Cannot read private season transcript");
            if (!n) break;
            done += unsigned(n);
        }
        return done;
    }

    // The parent waits for the comparison child. Both the decoded buffer
    // and zlib's input are copied by fork. Only the physical descriptor's
    // offset is shared, and must be detached before the child reads again.
    void detach_after_fork() {
        const auto offset = ::lseek(descriptor, 0, SEEK_CUR);
        const int own = ::open(path.c_str(), O_RDONLY);
        const bool ok = own >= 0 && offset >= 0 && ::lseek(own, offset, SEEK_SET) == offset &&
                        ::dup2(own, descriptor) >= 0;
        if (own >= 0) ::close(own);
        if (!ok) throw std::runtime_error("Cannot detach the private season transcript");
    }
};

class Reader {
public:
    explicit Reader(const std::filesystem::path& name) : input(name) {
        // Keep the transparent input accepted by gzread for uncompressed
        // fixtures. Otherwise the header belongs to the first gzip member.
        end = input.read(buffer.data(), 2);
        if (end != 2 || buffer[0] != 0x1f || buffer[1] != 0x8b) return;
        if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK)
            throw std::runtime_error("Cannot initialize private season decompression");
        std::copy_n(buffer.data(), end, compressed.data());
        stream.next_in = compressed.data();
        stream.avail_in = unsigned(end);
        end = 0;
    }
    ~Reader() { if (stream.state) inflateEnd(&stream); }

    void bytes(void* data, std::size_t size) {
        if (!size) return;
        if (size > remaining()) [[unlikely]] {
            read_across_blocks(static_cast<std::uint8_t*>(data), size);
            return;
        }
        std::memcpy(data, buffer.data() + cursor, size);
        cursor += size;
    }
    template<class T> T take() {
        static_assert(std::is_trivially_copyable_v<T>);
        T value;
        bytes(&value, sizeof(value));
        return value;
    }
    void skip(std::uint64_t size) {
        while (size > remaining()) {
            size -= remaining();
            if (!refill()) truncated();
        }
        cursor += std::size_t(size);
    }
    bool at_end() { return !remaining() && !refill(); }
    void require_eof() {
        if (!at_end()) throw std::runtime_error("Private season transcript has trailing data");
    }
    void detach_after_fork() { input.detach_after_fork(); }

private:
    InputFile input;
    z_stream stream{};
    bool member_ended = false;
    std::array<std::uint8_t, 65536> compressed;
    std::size_t cursor = 0, end = 0;
    std::array<std::uint8_t, 32768> buffer;

    std::size_t remaining() const { return end - cursor; }
    [[noreturn]] static void truncated() { throw std::runtime_error("Truncated private season transcript"); }

    // A physical EOF can coincide with a full output block and a missing
    // trailer. Only Z_STREAM_END certifies that member's CRC and length.
    unsigned read_up_to(std::uint8_t* data, unsigned count) {
        if (!stream.state) return input.read(data, count);
        stream.next_out = data;
        stream.avail_out = count;
        while (stream.avail_out) {
            if (!stream.avail_in) {
                stream.next_in = compressed.data();
                stream.avail_in = input.read(compressed.data(), compressed.size());
            }
            if (member_ended) {
                if (!stream.avail_in) break;
                if (inflateReset(&stream) != Z_OK) throw std::runtime_error("Cannot restart private season decompression");
                member_ended = false;
            }
            const auto result = inflate(&stream, Z_NO_FLUSH);
            if (result == Z_STREAM_END) member_ended = true;
            else if (result == Z_BUF_ERROR && !stream.avail_in) truncated();
            else if (result != Z_OK) throw std::runtime_error("Invalid private season transcript or checksum error");
        }
        return count - stream.avail_out;
    }
    bool refill() {
        cursor = end = 0;
        end = read_up_to(buffer.data(), buffer.size());
        return end != 0;
    }
    void read_across_blocks(std::uint8_t* destination, std::size_t size) {
        if (const auto count = remaining()) {
            std::memcpy(destination, buffer.data() + cursor, count);
            cursor = end;
            destination += count;
            size -= count;
        }
        // Large writes to guest memory bypass the scalar read buffer.
        while (size >= buffer.size()) {
            const auto count = unsigned(std::min<std::size_t>(size, chunk_limit));
            if (read_up_to(destination, count) != count) truncated();
            destination += count;
            size -= count;
        }
        if (!size) return;
        refill();
        if (size > end) truncated();
        std::memcpy(destination, buffer.data(), size);
        cursor = size;
    }
};
} // namespace cm::aot::transcript
