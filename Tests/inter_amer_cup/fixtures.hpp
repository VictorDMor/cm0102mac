#pragma once
#include "guest_abi.hpp"
#include <filesystem>
#include <vector>

namespace cm::aot::inter_amer_cup::checks {
using guest::Cpu;
using Row = std::vector<std::uint8_t>;
using Rows = std::vector<Row>;
inline constexpr std::uint32_t sentinel = 0xfffffff0;

std::unique_ptr<State> world(const char* snapshot, const char* game, const std::filesystem::path& root);
void call(Cpu&, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments);
void initialize_at(State&, std::uint32_t call_site);
void isolate_factory(Cpu&);
std::uint32_t cup_id(Cpu&);
std::uint32_t word(const Row&, unsigned offset, unsigned size);
Rows rows(Cpu&, std::uint32_t manager);
std::uint32_t new_manager(Cpu&, unsigned year, bool original_reader = false);
void historical_seasons(const char* snapshot, const char* game, const std::filesystem::path& root);
} // namespace cm::aot::inter_amer_cup::checks
