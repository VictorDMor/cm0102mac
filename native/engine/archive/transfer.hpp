#pragma once
#include "directory.hpp"

namespace cm::engine::archive {

// Both directions drain the source until its first non-positive reply.
// Neither direction retries or aborts after a short destination write.
template <class Channel> void transfer(Channel& channel) {
    while (true) {
        const auto count = channel.read();
        if (std::int32_t(count) <= 0) return;
        channel.write(count);
    }
}

template <class Files> bool unpack(Files& files) {
    if (!files.list()) return files.failed();
    bool extracted = false;
    for (std::uint32_t i = 0; i < capacity; ++i) {
        if (files.selected(i) && files.open_member()) {
            if (!files.open_destination()) return files.failed();
            transfer(files);
            files.close();
            extracted = true;
        }
        files.advance(i + 1);
    }
    files.release_names();
    return extracted;
}

template <class Files> bool pack(Files& files) {
    if (!files.first()) return false;
    do {
        if (!files.open_source()) return files.source_failed();
        if (!files.add_member()) return files.member_failed();
        transfer(files);
        files.close();
    } while (files.next());
    files.finish_search();
    return true;
}

} // namespace cm::engine::archive
