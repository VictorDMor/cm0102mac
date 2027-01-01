#pragma once
#include "assignment.hpp"

namespace cm::aot::player_search {
struct Phrases : Setup {
    using Setup::Setup;
    Word at(Word offset) const { return c.sp() + offset; }
    void phrase(Word back, std::initializer_list<Word> args) {
        invoke<0x10727890>(back, args);
    }
    bool bit(Word value, Word mask) {
        const Word result = keep(0, value & mask);
        record(result);
        return result != 0;
    }
    bool half(Word value) {
        const Word result = keep(0, std::int16_t(value));
        record(result);
        return result != 0;
    }
    bool below(Int value, Int limit) {
        c.compare(0, value, limit);
        return value < limit;
    }
};
} // namespace cm::aot::player_search
