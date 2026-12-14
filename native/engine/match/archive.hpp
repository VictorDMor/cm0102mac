#pragma once
#include <cstdint>
#include <initializer_list>

namespace cm::engine::match::archive {

enum class File { first, second };
enum class Mode { read, update, create };
constexpr std::uint32_t format = 1;
constexpr std::int32_t capacity = 2500;
constexpr unsigned packet_bytes = 20;

// Missing files have serial -1. Both serials and the number of matches
// are signed on disk. A tie replaces the first file.
template<class Files> constexpr File replacement(Files& files) {
    const auto first = files.serial(File::first);
    if (first == -1) return File::first;
    const auto second = files.serial(File::second);
    if (second == -1) return File::second;
    return first <= second ? File::first : File::second;
}

template<class Files> constexpr bool begin_append(Files& files) {
    for (const auto file : {File::first, File::second}) {
        if (!files.open(file, Mode::update)) continue;
        if (files.header(file) != format) {
            files.invalid(file);
            files.close_invalid(file);
            return false;
        }
        if (files.matches() < capacity) {
            files.selected();
            return true;
        }
        files.close(file);
    }
    if (!files.open(replacement(files), Mode::create)) {
        files.cannot_create();
        return false;
    }
    files.initialize();
    return true;
}

// Publish the match location before writing its packets. Even a failed
// write advances the match counter. A short nonzero write reports success.
template<class Files> constexpr bool append(Files& files) {
    if (!begin_append(files)) return false;
    files.publish_location();
    const bool written = files.write_packets() != 0;
    files.update_count(written);
    files.finish();
    return written;
}

// The reader checks the serial, not the match count. An invalid version
// takes the original early error return without closing the handle.
template<class Files> constexpr bool load(Files& files) {
    for (const auto file : {File::first, File::second}) {
        if (!files.open(file, Mode::read)) continue;
        if (files.header(file) != format) {
            files.invalid(file);
            return false;
        }
        if (!files.same_serial()) {
            files.close(file);
            continue;
        }
        const bool read = files.read_packets() != 0;
        files.restore_count(read);
        files.finish();
        return read;
    }
    return false;
}

} // namespace cm::engine::match::archive
