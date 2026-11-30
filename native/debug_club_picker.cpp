#include "debug_club_picker.hpp"
#include "aot_runtime.hpp"
#include <algorithm>
#include <cctype>

namespace cm::aot {
namespace {
constexpr std::uint32_t club_size = 0x248, nation_size = 0x128;
std::uint32_t word(const State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t slot_value(const State& s, unsigned offset) {
    const auto toc = std::uint32_t(s.r<4>(8));
    const auto cell = word(s, toc - offset);
    return cell ? word(s, cell) : 0;
}
struct Tables { std::uint32_t clubs, club_count, nations, nation_count; };
Tables tables(const State& s) {
    return {slot_value(s, 0x7be8), slot_value(s, 0x7b50), slot_value(s, 0x7b98), slot_value(s, 0x7b04)};
}
std::string text(const State& s, std::uint32_t at, unsigned limit) {
    std::string out;
    for (unsigned i = 0; i < limit; ++i) {
        const auto byte = std::uint8_t(s.memory.read<1>(at + i));
        if (!byte) break;
        out += char(byte);
    }
    return out;
}
bool club_valid(const Tables& t, std::uint32_t club) {
    return t.clubs && club >= t.clubs && (club - t.clubs) % club_size == 0 && (club - t.clubs) / club_size < t.club_count;
}
}

std::string picker_fold(std::string_view in) {
    // The game's single-byte text is Latin-1: fold the accented letters to their base letter, lower-case the rest.
    const auto base = [](unsigned char ch) -> char {
        if (ch >= 0xc0 && ch <= 0xc5) return 'a';
        if (ch >= 0xe0 && ch <= 0xe5) return 'a';
        if (ch == 0xc7 || ch == 0xe7) return 'c';
        if ((ch >= 0xc8 && ch <= 0xcb) || (ch >= 0xe8 && ch <= 0xeb)) return 'e';
        if ((ch >= 0xcc && ch <= 0xcf) || (ch >= 0xec && ch <= 0xef)) return 'i';
        if (ch == 0xd1 || ch == 0xf1) return 'n';
        if ((ch >= 0xd2 && ch <= 0xd6) || ch == 0xd8 || (ch >= 0xf2 && ch <= 0xf6) || ch == 0xf8) return 'o';
        if ((ch >= 0xd9 && ch <= 0xdc) || (ch >= 0xf9 && ch <= 0xfc)) return 'u';
        if (ch == 0xdd || ch == 0xfd || ch == 0xff) return 'y';
        return char(std::tolower(ch));
    };
    std::string out;
    out.reserve(in.size());
    for (const char ch : in) out += base(static_cast<unsigned char>(ch));
    return out;
}

std::uint32_t picker_nation_continent(const State& s, std::uint32_t nation) { return nation ? word(s, nation + 0x74) : 0; }

std::vector<std::uint32_t> picker_continents(const State& s) {
    const auto t = tables(s);
    std::vector<std::uint32_t> out;
    if (!t.nations) return out;
    for (std::uint32_t i = 0; i < t.nation_count; ++i) {
        const auto continent = picker_nation_continent(s, t.nations + i * nation_size);
        if (continent && std::ranges::find(out, continent) == out.end()) out.push_back(continent);
    }
    return out;
}

std::vector<std::uint32_t> picker_nations(const State& s, std::uint32_t continent) {
    const auto t = tables(s);
    std::vector<std::uint32_t> out;
    if (!t.nations) return out;
    for (std::uint32_t i = 0; i < t.nation_count; ++i) {
        const auto nation = t.nations + i * nation_size;
        if (picker_nation_continent(s, nation) == continent) out.push_back(nation);
    }
    return out;
}

bool picker_national_team(const State& s, std::uint32_t club) {
    const auto t = tables(s);
    return club_valid(t, club) && (club - t.clubs) / club_size + 2 * std::uint64_t(t.nation_count) >= t.club_count;
}

std::vector<std::uint32_t> picker_nations_with_clubs(const State& s) {
    const auto t = tables(s);
    std::vector<std::uint32_t> out;
    if (!t.clubs) return out;
    const auto playing = std::uint64_t(t.club_count) > 2 * std::uint64_t(t.nation_count) ? t.club_count - 2 * t.nation_count : 0;
    for (std::uint32_t i = 0; i < playing; ++i) {
        const auto nation = word(s, t.clubs + i * club_size + 0x2c);
        if (nation) out.push_back(nation);
    }
    std::ranges::sort(out);
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::uint32_t picker_club_nation(const State& s, std::uint32_t club) { return club ? word(s, club + 0x2c) : 0; }
std::int16_t picker_club_reputation(const State& s, std::uint32_t club) { return std::int16_t(s.memory.read<2>(club + 0x1ec)); }
std::string picker_nation_name(const State& s, std::uint32_t nation) { return nation ? text(s, nation + 0xae, 51) : std::string{}; }
std::string picker_continent_name(const State& s, std::uint32_t continent) { return continent ? text(s, continent + 0x10, 26) : std::string{}; }

std::vector<std::uint32_t> picker_clubs(const State& s, std::uint32_t nation, std::string_view query) {
    const auto t = tables(s);
    std::vector<std::uint32_t> out;
    if (!t.clubs) return out;
    const auto needle = picker_fold(query);
    for (std::uint32_t i = 0; i < t.club_count; ++i) {
        const auto club = t.clubs + i * club_size;
        const auto owner = picker_club_nation(s, club);
        if (!owner) continue;  // placeholder records without a nation
        if (needle.empty()) {
            if (owner != nation) continue;
        } else if (picker_fold(text(s, club + 0x1ee, 51)).find(needle) == std::string::npos &&
                   picker_fold(text(s, club + 0x221, 26)).find(needle) == std::string::npos) continue;
        out.push_back(club);
    }
    return out;
}

unsigned picker_pages(unsigned count, unsigned rows) { return rows ? std::max(1u, (count + rows - 1) / rows) : 1u; }
}
