#pragma once
#include "engine/officials_manager/rules.hpp"
#include "officials_manager_adapter.hpp"

namespace cm::aot::officials_manager {
namespace rules = cm::engine::officials_manager;
using Word = std::uint32_t;
using Signed = std::int32_t;

namespace slot {
constexpr int constants = -0x50e0, defaults = -0x50d0, source = -0x50cc;
constexpr int nation_base = -0x7b98;
constexpr int competitions = -0x7bbc, running = -0x7bac, message = -0x7ba8, today = -0x7b80,
              last_competition = -0x7b64, leagues = -0x7b5c, nations = -0x7b04,
              officials = -0x7ab4, count = -0x7528;
}

struct Manager {
    Word at;
    Word grades() const { return at; }
    Word count() const { return at + 4; }
    Word duties() const { return at + 8; }
    Word groups() const { return at + 12; }
};

struct Nation {
    Word at;
    static constexpr Word bytes = 296;
    Word id() const { return at + 104; }
    Word continent() const { return at + 116; }
    Word rating() const { return at + 172; }
};

struct Official {
    Word at;
    static constexpr Word bytes = 44;
    Word id() const { return at; }
    Word first_name() const { return at + 4; }
    Word last_name() const { return at + 8; }
    Word home_rating() const { return at + 22; }
    Word away_rating() const { return at + 24; }
    Word trait(Word i) const { return at + 36 + i; }
    Word nation() const { return at + 12; }
    Word ability() const { return at + 26; }
    Word birth() const { return at + 28; }
    Word category() const { return at + 40; }
};

struct Group {
    Word at;
    static constexpr Word bytes = 260, stride = 16;
    Word size() const { return at + 4; }
    Word first() const { return at + 8; }
    Word length() const { return at + 16; }
    Word rows() const { return at + 20; }
};

struct Fixture {
    Word at;
    Word id() const { return at; }
    Word competition() const { return at + 20; }
    Word home() const { return at + 28; }
    Word away() const { return at + 32; }
};
struct Club {
    Word at;
    Word nation() const { return at + 44; }
};

struct MatchGrade {
    Word at;
    Word id() const { return at; }
    Word flags() const { return at + 4; }
    Word points() const { return at + 5; }
    Word grade() const { return at + 6; }
};

struct Record {
    Word at;
    static constexpr Word bytes = 20;
    Word average() const { return at + 4; }
    Word points() const { return at + 8; }
    Word total() const { return at + 10; }
    Word matches() const { return at + 12; }
    Word flags() const { return at + 15; }
    Word last() const { return at + 16; }
};
} // namespace cm::aot::officials_manager
