#include "training/edit_session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cm::engine::training;
void require(bool ok, const char* rule) {
    if (!ok) throw std::runtime_error(rule);
}

struct Draft {
    std::string trace;
    unsigned row = 0;
    void load_players() { trace += 'P'; }
    void load_plan(unsigned i) { trace += char('a' + i); }
    void load_coaches() { trace += 'C'; }
    void reset_selection() { trace += 'R'; }

    void save_plan(unsigned i) { trace += char('0' + i); }
    unsigned player(unsigned i) {
        require(i == row++, "skipped or reordered row");
        return i == 0 || i == 23 || i == 49 ? 50 - i : 0;
    }
    void assign(unsigned i, unsigned player) {
        require(i + 1 == row && player == 50 - i && player, "stale player");
        trace += std::to_string(player) + '/';
    }
    void save_coaches() { trace += 'S'; }
};

void editing() {
    static_assert(edit::constructed_slots == 11);
    Draft draft;
    edit::open(draft);
    require(draft.trace == "PabcdefghijCR", "opening a draft");
    edit::apply(draft);
    require(draft.trace == "PabcdefghijCR012345678950/27/1/S" && draft.row == 50, "applying a clean draft");
}

struct Rows {
    std::array<unsigned, places> players{};
    std::array<std::uint8_t, places> groups{};
    unsigned read = 0, writes = 0;
    unsigned player(unsigned i) {
        ++read;
        return players.at(i);
    }
    void assign(unsigned i, std::uint8_t group) {
        ++writes;
        groups.at(i) = group;
    }
};
void changes() {
    for (unsigned i = 0; i < 50; ++i) {
        Rows rows;
        rows.players[i] = rows.players.back() = 71;
        require(edit::reassign(rows, 71u, 255) && rows.groups[i] == 255 && rows.read == i + 1 && rows.writes == 1,
                "first matching place");
        rows.read = 0;
        require(!edit::reassign(rows, 18u, 3) && rows.read == 50 && rows.writes == 1, "absent player");
        require(edit::reassign(rows, 0u, 0x80) && rows.groups[i == 0] == 0x80 && rows.writes == 2, "empty place");
    }
}

struct File {
    bool success;
    std::string trace;
    bool transfer() {
        trace += 'T';
        return success;
    }
    void mark_selection_changed() { trace += 'D'; }
    bool remember_file() {
        trace += 'R';
        return false;
    }
};
void files() {
    using enum edit::FileAction;
    for (bool success : {false, true}) {
        File input{success, {}}, output{success, {}};
        require(edit::transfer<load>(input) == success && input.trace == (success ? "TDR" : "T"), "load history");
        require(edit::transfer<save>(output) == success && output.trace == (success ? "TR" : "T"), "save history");
    }
}
} // namespace

int main() try {
    editing();
    changes();
    files();
    std::cout << "Training draft, assignment and file rules passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
