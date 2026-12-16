#include "training/positions.hpp"
#include "training/schedule_file.hpp"
#include "training/workload.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cm::engine::training;
namespace file = schedule_file;
void require(bool ok, const char* rule) {
    if (!ok) throw std::runtime_error(rule);
}

void presets() {
    static_assert(preset_levels[unsigned(Preset::fitness)] == Intensities{50, 10, 10, 10, 0});
    static_assert(preset_levels[unsigned(Preset::tactics)] == Intensities{10, 50, 10, 10, 0});
    static_assert(preset_levels[unsigned(Preset::shooting)] == Intensities{10, 10, 50, 10, 0});
    static_assert(preset_levels[unsigned(Preset::skill)] == Intensities{10, 10, 10, 50, 0});
    static_assert(preset_levels[unsigned(Preset::goalkeeping)] == Intensities{10, 10, 0, 10, 50});
    static_assert(preset_levels[unsigned(Preset::general)] == Intensities{25, 25, 25, 25, 0});
    static_assert(preset_levels[unsigned(Preset::recovery)] == Intensities{});
    static_assert(preset_levels[unsigned(Preset::blank)] == Intensities{});
    static_assert(selectable_levels == std::array<std::int8_t, 4>{0, 10, 25, 50});
    for (int n = -128; n < 128; ++n) {
        require(has_preset(Preset(n)) == (n >= 0 && n <= 7), "preset bounds");
        const auto action = n == -1 ? Membership::include : n == 0 ? Membership::check_injury : Membership::exclude;
        require(other_group(Preset(n)) == action, "unassigned player");
    }
    for (unsigned n = 0; n <= 65535; ++n) {
        require(positions.clear(n) == (n & 0xdf80) && sides.clear(n) == (n & 0xb57f), "position masks");
        const auto points = n > 32767 ? int(n) - 65536 : int(n);
        const auto capped = points > 100 ? 100 : points;
        Workload workload{0xfffffffeu};
        workload.include(n + 2);
        require(workload.total == n && workload.points() == points && workload.capped() == capped &&
                    workload.value() == std::int8_t(capped),
                "wrapped load");
    }
}

struct File {
    int fail_at, part = 0;
    std::string trace;
    bool open() {
        trace += 'o';
        return fail_at != -1;
    }
    bool transfer(file::Part p) {
        constexpr archive::Block expected[]{{108, 1}, {1, 5}, {1, 12}, {1, 1}, {2, 1}, {16, 1}};
        require(part < 6 && int(p.field) == part && p.block == expected[part], "schedule field shape");
        trace += char('0' + part);
        return part++ != fail_at;
    }
    bool check_signature() {
        trace += 's';
        return fail_at != -2;
    }
    bool check_version() {
        trace += 'v';
        return fail_at != -3;
    }
    void publish_header() { trace += 'p'; }
    void close() { trace += 'c'; }
    bool fail(file::Field field) {
        require(int(field) == fail_at, "wrong failure boundary");
        close();
        return false;
    }
    bool bad_signature() {
        close();
        return false;
    }
    bool bad_version() {
        close();
        return false;
    }
    void mark_saved() { trace += 'm'; }
};

template <bool Reading> void files() {
    for (int stop = -3; stop <= 6; ++stop) {
        File f{stop, 0, {}};
        const auto success = file::transfer<Reading>(f);
        const bool complete = stop == 6 || (!Reading && stop < -1);
        require(success == complete, "file outcome");
        std::string expected = "o";
        if (stop != -1) {
            expected += "0";
            if (stop != 0) {
                if (Reading) expected += stop == -2 ? "s" : stop == -3 ? "sv" : "svp";
                if (complete || stop > 0) expected += std::string("12345").substr(0, complete ? 5 : stop);
            }
            expected += complete ? "cm" : "c";
        }
        require(f.trace == expected, "file order");
    }
}
} // namespace

int main() {
    presets();
    files<true>();
    files<false>();
    std::cout << "Schedule presets, all signed loads and masks, file ordering and short transfers passed\n";
}
