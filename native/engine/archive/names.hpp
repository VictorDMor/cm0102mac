#pragma once
#include <cstdint>

namespace cm::engine::archive {

// These masks are prefix tests. A single trailing star accepts the rest
// of the name. A star followed by a dot skips to the final dot. A star
// followed by anything else fails unless the strings were already equal.
// Consult the two text sources again after comparisons that can change them.
template <class Names> bool matches(Names& text) {
    if (text.reserved()) return false;
    if (text.equal()) return true;

    std::uint32_t pattern = 0, name = 0;
    text.advance(pattern, name);
    while (const auto token = text.token(pattern)) {
        if (token == '*') {
            if (!text.followed_by_dot(pattern)) return text.trailing(pattern);
            while (!text.dot(name) || text.another_dot(name)) {
                if (!text.present(name)) return false;
                text.advance(pattern, ++name);
            }
            ++pattern;
        } else if (!text.same_letter(pattern, name)) {
            return false;
        }
        text.advance(++pattern, ++name);
    }
    return true;
}

} // namespace cm::engine::archive
