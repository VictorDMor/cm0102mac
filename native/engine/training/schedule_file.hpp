#pragma once
#include "archive.hpp"
#include <array>

namespace cm::engine::training::schedule_file {
inline constexpr std::uint32_t signature = 0x200cb;
inline constexpr std::uint8_t version = 1;
enum class Field { header, intensities, name, preset, positions, detail };
struct Part {
    Field field;
    archive::Block block;
};

// A schedule file starts with the header near the end of an in-memory
// schedule. It excludes the assignment index and both status flags.
inline constexpr Part header{Field::header, {108, 1}};
inline constexpr std::array<Part, 5> body{{
    {Field::intensities, {1, adjustment_count}},
    {Field::name, {1, 12}},
    {Field::preset, {1, 1}},
    {Field::positions, {2, 1}},
    {Field::detail, {16, 1}},
}};

// A newly read header must pass both checks before any bytes reach
// the record. A later short read leaves the prefix already transferred.
// Closing is attempted exactly once on every path after a successful open.
template <bool Loading, class File> constexpr bool transfer(File& file) {
    if (!file.open()) return false;
    if (!file.transfer(header)) return file.fail(header.field);
    if constexpr (Loading) {
        if (!file.check_signature()) return file.bad_signature();
        if (!file.check_version()) return file.bad_version();
        file.publish_header();
    }
    for (auto part : body) {
        if (!file.transfer(part)) return file.fail(part.field);
    }
    file.close();
    file.mark_saved();
    return true;
}
} // namespace cm::engine::training::schedule_file
