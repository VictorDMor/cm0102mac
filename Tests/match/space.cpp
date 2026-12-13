#include "space.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
using namespace cm::engine::match;

void require(bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
}

struct Player {
    std::int8_t slot = -1;
    std::int16_t flags = 0;
    bool limited = false;
    double away = 0;
    std::string* log = nullptr;

    void note(char event) const { if (log) *log += event; }
    std::int8_t position() const { note('p'); return slot; }
    std::int16_t role() const { note('r'); return flags; }
    bool restricted() const { note('x'); return limited; }
    double distance() const { note('d'); return away; }
};

struct Side {
    std::array<Player, squad_size> players{};
    std::string* log = nullptr;
    Player player(unsigned n) const { return players.at(n); }
    double initial_distance() const { return 100; }
    double occupied_distance() const { return -3; }
    double same_cell() const { if (log) *log += '='; return 0; }
    double range() const { if (log) *log += '<'; return 2; }
};

void signed_fields() {
    Side side;
    for (int slot = -128; slot <= 127; ++slot) {
        const auto value = std::int8_t(slot);
        require(on_pitch(value) == (slot >= 0), "on-pitch position");
        require(has_role_slot(value) == (unsigned(slot) < 11), "role slot range");
        side.players[0] = {value, 0, false, 1};
        require(nearest_distance(side, false) == (slot < 0 ? 100 : 1), "signed position for distance");
        require(nearby_player_count(side, false) == unsigned(slot >= 0), "signed position for count");
    }
    for (int role = -32768; role <= 32767; ++role) {
        side.players[0] = {3, std::int16_t(role), false, 1};
        require(nearest_distance(side, false) == (role % 2 == 0 ? 1 : 100), "odd distance role");
        require(nearby_player_count(side, false) == unsigned(role != 1), "exact count role");
    }
}

void distances() {
    Side side;
    require(nearest_distance(side, true) == 100 && nearby_player_count(side, true) == 0, "empty side");
    side.players[19] = {0, 2, true, 1};
    require(nearest_distance(side, false) == 100 && nearby_player_count(side, false) == 0, "restriction");
    require(nearest_distance(side, true) == 1 && nearby_player_count(side, true) == 1, "last player");
    side.players[0] = {0, 2, false, std::nextafter(2., 3.)};
    side.players[1] = {1, 4, false, 2};
    side.players[2] = {2, 0, false, std::numeric_limits<double>::quiet_NaN()};
    side.players[3] = {3, 2, false, std::nextafter(2., 1.)};
    require(nearby_player_count(side, false) == 2, "inclusive threshold or NaN");
    require(nearest_distance(side, false) == side.players[3].away, "nearest of several players");
    side.players.fill({0, 0, false, -0.0});
    require(nearest_distance(side, false) == -3 && nearby_player_count(side, false) == 60, "occupied cells");
}

void access_order() {
    Side side;
    std::string log;
    side.log = &log;
    side.players[0] = {-1, 0, false, 0, &log};
    side.players[1] = {1, 1, false, 0, &log};
    side.players[2] = {2, 2, true, 1, &log};
    side.players[3] = {3, 4, false, 0, &log};
    side.players[4] = {4, 3, false, 3, &log};
    require(nearest_distance(side, false) == -3 && log == "p" "pr" "prx" "prxd=", "read past occupied cell");
    log.clear();
    require(nearby_player_count(side, false) == 3 && log == "p" "pr" "prx" "prxd=" "prxd=<", "eager range read");
    log.clear();
    require(nearby_player_count(side, true) == 4 && log == "p" "pr" "prd=<" "prd=" "prd=<", "eager restriction read");
}

void line_limits() {
    require(high_end.centre == 6 && low_end.centre == 5, "wrong starting columns");
    for (int edge = -128; edge <= 127; ++edge) {
        const auto value = std::uint8_t(edge);
        require(std::int8_t(high_end.beyond(value)) == (edge == 127 ? -128 : edge + 1), "high end wrap");
        require(std::int8_t(low_end.beyond(value)) == (edge == -128 ? 127 : edge - 1), "low end wrap");
        for (int column = -128; column <= 127; ++column) {
            const int order = (column > edge) - (column < edge);
            require(high_end.further_back(order) == (edge < column), "high end comparison");
            require(low_end.further_back(order) == (edge > column), "low end comparison");
        }
    }
}
} // namespace

int main() try {
    signed_fields();
    distances();
    access_order();
    line_limits();
    std::cout << "Match spatial decisions, signed roles, lazy reads and both defensive ends passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
