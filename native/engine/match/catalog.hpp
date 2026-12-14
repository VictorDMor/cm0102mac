#pragma once

#include "emission.hpp"

namespace cm::engine::match::commentary {

constexpr int catalog_size = events::past_last_code - events::first_code;
enum class LineText { playback, history };

// A default row borrows its lines from a shared table. A private row owns
// its table even when the signed variant count is zero or negative. A free
// can change the next pointer and the count, so neither may be cached.
template<class Catalog> constexpr void clear_catalog(Catalog& catalog) {
    for (int row = 0; row < catalog_size; ++row) {
        if (catalog.owns_lines(row)) {
            for (int variant = 0; variant < catalog.count(variant); ++variant) {
                catalog.release(variant, LineText::playback);
                catalog.release(variant, LineText::history);
            }
            catalog.release_table();
        }
    }
    catalog.reset();
}
} // namespace cm::engine::match::commentary
