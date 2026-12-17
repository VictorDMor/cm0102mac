#pragma once
#include "club_squad_guest.hpp"
#include <vector>

namespace cm::aot::ui::squad {
struct Command {
    std::uint32_t action{}, value{};
    std::string label;
    bool active{};
};

// Each row of the old table is two records in display order. Some have
// no status control. Only the actual profile link starts a player's data.
struct Player {
    Address staff{};
    std::array<unsigned, 4> original{};
};
struct Binding {
    Spec spec{};
    Address title{}, lineup{}, header{}, tab{};
    std::array<Address, max_menus> menus{};
    std::array<Command, max_filters> filters{};
    std::array<Command, max_fields> headers{};
    std::vector<Player> players;
    Command shortcut;
    std::string title_text, short_title;
    unsigned criterion = 3;
    bool numbers = false;
    std::string side;
    const char* empty{};
    bool portuguese{};
};

// Only read the builder's controls here. Even a late decline must leave
// the original recipe a completely intact table.
Decline bind(const Page&, Binding&);
std::string cell_text(const guest::Cpu&, Address, unsigned limit = 255);
std::string menu_caption(const Page&, const Binding&, Address, unsigned group);
} // namespace cm::aot::ui::squad
