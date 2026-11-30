#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cm::aot {
struct State;
// What the God Mode club picker (Add team, Move to...) reads from the game's tables. Pure reads of guest memory:
// club records (stride 0x248; nation +0x2c, reputation +0x1ec, long name +0x1ee, short name +0x221), nation
// records (stride 0x128; continent +0x74, name +0xae) and continent records (name +0x10). The last two clubs of
// every nation are not clubs but national teams (the final 2 * nation-count records of the club table).
std::vector<std::uint32_t> picker_continents(const State&);                      // continent records, in nation order
std::vector<std::uint32_t> picker_nations(const State&, std::uint32_t continent);  // nations of a continent, in id order
// The clubs shown: of `nation` (a nation record, 0: none), or, when `query` is not empty, every club of every
// nation whose names contain the query (case and accents ignored). Club-table order, which is alphabetical.
std::vector<std::uint32_t> picker_clubs(const State&, std::uint32_t nation, std::string_view query);
bool picker_national_team(const State&, std::uint32_t club);
// The nations that own at least one club that is not a national team, sorted by address; one pass over the club table.
std::vector<std::uint32_t> picker_nations_with_clubs(const State&);
std::uint32_t picker_club_nation(const State&, std::uint32_t club);
std::int16_t picker_club_reputation(const State&, std::uint32_t club);
std::string picker_nation_name(const State&, std::uint32_t nation);
std::string picker_continent_name(const State&, std::uint32_t continent);
std::uint32_t picker_nation_continent(const State&, std::uint32_t nation);
// The names of a club as stored (long, short) and the comparison form used by the search.
std::string picker_fold(std::string_view);
// Rows per page and pages for a list.
unsigned picker_pages(unsigned count, unsigned rows);
}
