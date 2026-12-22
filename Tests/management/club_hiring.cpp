// Club vacancies, with the original code left available as a separate control.
#include "calendar.hpp"
#include "manager_manager_assessment.hpp"
#include "manager_manager_club_jobs.hpp"
#include "manager_manager_rematch_detail.hpp"
#include "match_replay.hpp"
#include "news_detail.hpp"
#include "platform.hpp"
#include "rule_fixes.hpp"
#include "routine_check.hpp"
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unistd.h>

namespace {
using namespace cm::aot;
using namespace cm::aot::manager_manager;
using namespace cm::aot::manager_manager::rematch;
using U = std::uint32_t;
namespace fs = std::filesystem;

void require(bool result, const char* message) {
    if (!result) throw std::runtime_error(message);
}

struct Files {
    fs::path root;
    Files() {
        auto name = (fs::temp_directory_path() / "cm-club-job-XXXXXX").string();
        require(mkdtemp(name.data()) != nullptr, "Could not create scratch directory");
        root = name;
        fs::create_directories(root / "Game");
        fs::create_directories(root / "User");
    }
    ~Files() { std::error_code error; fs::remove_all(root, error); }
};

void history_checks() {
    Files files;
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.platform = std::make_shared<NativePlatform>(files.root / "Game", files.root / "User", AudioMode::offline, EventMode::isolated);
    s.platform->note_temporary_directory("CM User Data:");
    const auto path = files.root / "User/staff history.tmp";
    guest::Cpu c(s);
    constexpr U base = 0x60000000, toc = base + 0x8000, table = base + 0x10000;
    constexpr U country = base + 0x20000, abroad = country + 0x128, coach = base + 0x21000;
    constexpr U records = base + 0x22000, file = records + 32, index = records + 64, cups = base + 0x23000;
    constexpr U employer = table + club::size, target = employer + club::size;
    s.memory.map(base, 0x30000);
    c.set(2, toc);
    unsigned slot = 0;
    const auto global = [&](int position, U word) {
        const auto address = base + 4 * slot++;
        c.put32(toc + position, address);
        c.put32(address, word);
    };
    global(cell::people_count, 20);
    global(cell::clubs, table);
    global(cell::club_count, 8);
    global(-0x7b04, 2);
    global(cell::deals, records);
    global(-0x7bbc, cups);
    global(-0x7b60, 3);
    c.put32(toc + cell::today, base + 0x4000);
    c.put16(c.toc(cell::today) + 2, 2003);
    c.put32(records, file);
    c.put32(records + 12, index);
    c.put32(file + 4, 56);
    for (U i = 0; i < 8; ++i) {
        c.put32(table + club::size * i, i);
        c.put32(table + club::size * i + club::region, i == 3 ? abroad : country);
    }
    c.put32(cups + 0x6c, 1);
    c.put16(cups + 0x6c + 0x18, 8);
    c.put32(cups + 0xd8, 2);
    c.put16(cups + 0xd8 + 0x18, 18);
    c.put32(coach + person::home, abroad);
    c.put32(coach + person::job_club, employer);
    c.put32(employer + club::manager, coach);
    c.put16(coach + person::since_a + 2, 2002);
    require(corrected_club_job(c, target) && !corrected_club_job(c, table + 4 * club::size), "National teams must be excluded");

    // Equal tiers in parallel groups and moves to other countries.
    const auto home_league = cups + 0x6c, away_league = cups + 0xd8;
    c.put32(employer + club::league, home_league);
    c.put32(target + club::league, away_league);
    ClubHiring hiring(c, target);
    require(hiring.can_invite(coach), "Higher division");
    c.put16(away_league + 0x18, 8);
    require(hiring.can_invite(coach), "Other group of the same level");
    c.put16(away_league + 0x18, 7);
    require(!hiring.can_invite(coach), "Lower division");
    c.put16(away_league + 0x18, 18);
    c.put32(employer + club::region, abroad);
    c.put16(employer + club::reputation, 5000);
    c.put16(target + club::reputation, 4999);
    require(!hiring.can_invite(coach), "Smaller international move");
    c.put16(target + club::reputation, 5000);
    require(hiring.can_invite(coach), "Equal international move");
    c.put32(coach + person::job_club, 0);
    require(hiring.can_invite(coach), "Unemployed manager");
    c.put32(coach + person::job_club, employer);
    c.put32(employer + club::region, country);

    // A linked list with another person's record between its first two events.
    std::array<std::array<std::uint8_t, 60>, 11> data{};
    const auto event = [&](int i, int year, int day, int team, int kind, int value, int next) {
        auto* row = data[i].data();
        write_be<2>(row, day);
        write_be<2>(row + 2, year);
        write_be<4>(row + 8, team);
        row[12] = std::uint8_t(kind);
        write_be<4>(row + 16, value);
        write_be<4>(row + 56, next < 0 ? -1 : next * 60);
    };
    const auto write = [&] {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        require(bool(out.write(reinterpret_cast<const char*>(data.data()), sizeof(data))), "Writing history fixture");
    };
    const auto grade = [&] { return ClubHiring(c, target).adjust(coach, 36000); };
    c.put32(index, 0);
    c.put32(index + 4, 600);
    require(grade() == 33600, "Missing file should retain the live year");
    c.put16(coach + person::since_a + 2, 0);
    require(grade() == 32400, "Unset start date should not count as a long tenure");
    c.put16(coach + person::since_a + 2, 2002);
    event(0, 2001, 0, 0, 150, 1, 2);
    event(1, 2001, 1, 0, 0, 2, -1);  // belongs to another person
    event(2, 2001, 5, 0, 5, 1, 3);  // league winner
    event(3, 2001, 6, 0, 150, 0, 4);
    event(4, 2001, 7, 0, 0, 2, 5);  // won after departure
    event(5, 2001, 8, 3, 150, 1, 6);
    event(6, 2001, 10, 3, 0, 2, 7);  // foreign spell
    event(7, 2002, 0, 1, 150, 1, 8);
    event(8, 2002, 20, 1, 1, 2, 9);  // runner-up
    event(9, 2002, 60, 1, 8, 2, 10);  // promotion
    event(10, 2002, 100, 1, 0, 1, -1);  // cup winner
    write();
    const auto full_year = cm::engine::management::LocalExperience{371, 12}.adjust(36000);
    require(grade() == full_year, "Wrong club, date, promotion, title or chain offset");
    c.put32(coach, 19);
    c.put32(index + 19 * 8 + 4, 600);
    require(grade() == full_year, "Different rule for a human manager");
    event(10, 2002, 100, 1, 0, 0, -1);
    write();
    require(grade() == cm::engine::management::LocalExperience{371, 9}.adjust(36000),
            "A winner at a valid zero-rated cup must get the minimum credit");
    event(10, 2002, 100, 1, 0, 3, -1);
    write();
    require(grade() == cm::engine::management::LocalExperience{371, 6}.adjust(36000),
            "Invalid competition ID counted as a cup");
    event(10, 2002, 100, 1, 0, 2, -1);
    write();
    require(grade() == 36000, "International trophy did not count for the club's country");
    event(10, 2002, 100, 1, 0, 2, 2);
    write();
    require(grade() == 33600, "Broken chain retained partial credits");
    fs::resize_file(path, 61);
    require(grade() == 33600, "Short history was treated as valid");
    c.put32(coach + 0x10, country);
    require(grade() == 36000, "Second nationality missing");
}

// The multi-week starting snapshot supplies the production dispatcher and
// a real news queue. A fresh world per call keeps every test independent.
void vacancy(const char* path, bool corrected, int days, bool apply, bool compete) {
    constexpr U stack = 0x71010000;
    auto state = std::make_unique<State>();
    auto& s = *state;
    load_match_snapshot(s, path);
    s.memory.map(stack - 0x10000, 0x20000);
    guest::Cpu c(s);
    c.set(2, 0x108bba90);
    const auto saved = s.registers;
    const auto global = [&](int slot) { return c.u32(c.toc(slot)); };
    const auto people = global(cell::people), count = global(cell::people_count);
    const auto clubs = global(cell::clubs), object = global(-0x79f0);
    require(count > 16 && club_count(c) > 5630, "Unexpected world fixture");
    const auto human = people + (count - 1) * person::size;
    const auto staff = c.u32(human + person::staff), old = c.u32(human + person::job_club);
    require(staff && old && c.u8(human + person::flag), "No active manager");
    const auto owner = clubs + 4352 * club::size;
    const auto club = clubs + (compete ? 3550 : 5630) * club::size;
    const auto manager = c.u32(owner + club::manager);
    require(manager && c.u32(manager + person::job_club) == owner, "Unexpected original manager");
    c.put32(old + club::manager, manager);
    c.put32(manager + person::job_club, old);
    c.put32(human + person::job_club, owner);
    c.put32(owner + club::manager, human);
    c.put32(club + club::manager, 0);
    const auto today = c.toc(cell::today);
    c.put32(human + person::since_a, c.u32(today));
    c.put32(human + person::since_b, c.u32(today + 4));
    require(c.i16(today) >= days, "Date outside fixture year");
    c.put16(human + person::since_a, c.i16(today) - days);
    c.put16(staff + staff::a, 4000);
    c.put16(staff + staff::b, 6900);
    c.put16(staff + staff::c, 4700);
    if (!compete) {
        const auto rows = global(cell::rows);
        for (U i = 0; i + 1 < count; ++i) c.put8(rows + i * 100 + 12, 4);
    }
    const auto prepare = [&](U pc, std::initializer_list<U> args) {
        s.registers = saved;
        c.set(1, stack);
        c.set_lr(return_sentinel);
        s.pc = pc;
        s.budget = s.executed + 3000000000ull;
        unsigned reg = 3;
        for (const auto arg : args) c.set(reg++, arg);
    };
    const auto invoke = [&](U pc, std::initializer_list<U> args) {
        prepare(pc, args);
        run_until(s, return_sentinel);
        require(c.sp() == stack && c.r(2) == 0x108bba90, "Guest ABI after job call");
    };
    const auto pending = [&]() -> U {
        const auto jobs = c.u32(object + 8);
        auto node = c.u32(jobs + list::head);
        for (int i = 0; node && i < c.i16(jobs + list::count); ++i, node = c.u32(node + list_node::next)) {
            const auto job = c.u32(node + list_node::data);
            if (c.u32(job + offer::club) == c.u32(club)) return job;
        }
        throw std::runtime_error("Missing job");
    };
    const auto offers = [&]() {
        namespace nd = cm::aot::news::detail;
        nd::Queue q{c, global(cell::news_desk)};
        nd::Inbox inbox{c, q.managers().get() + nd::manager_index(c, human) * nd::Inbox::size};
        int result = 0;
        if (inbox.first().get() >= 0) {
            for (unsigned i = 0; i < nd::Inbox::capacity; ++i) {
                nd::Item item{c, q.item(inbox.first().get() + i)};
                if (item.id().get() && item.type().get() == 6004 && c.u32(item.payload()) == c.u32(club)) ++result;
            }
        }
        return result;
    };
    const auto rate = [&](U candidate) {
        prepare(0x101ad080, {object, candidate, club, 0, 5});
        ClubHiring hiring(c, club);
        return assess(c, candidate, club, 0, 5, corrected ? &hiring : nullptr);
    };
    if (corrected && compete) {
        const auto human_score = rate(human);
        const auto nationality = c.u32(human + person::home);
        c.put32(human + person::home, c.u32(club + club::region));
        const auto local_score = rate(human);
        c.put32(human + person::home, nationality);
        require(int(human_score) == cm::engine::management::LocalExperience{}.adjust(int(local_score)),
                "Unexpected country weighting on day one");
        c.put16(human + person::since_a + 2, c.u16(today + 2) - 3);
        require(rate(human) == local_score, "Three local years should cancel the whole discount");
        c.put16(human + person::since_a + 2, c.u16(today + 2));
        // Same job, reputation, abilities and relationships, outside the
        // sixteen human ID slots. Neither candidate should get a special rate.
        const auto id = c.u32(human);
        const auto active = c.u8(human + person::flag);
        c.put32(human, c.u32(manager));
        c.put8(human + person::flag, 0);
        require(rate(human) == human_score && int(human_score) > 0, "Human and AI assessment differ");
        c.put32(human, id);
        c.put8(human + person::flag, active);
    }
    invoke(0x101aaa90, {object, club, 0});
    const auto first = pending();
    if (compete) {
        const auto leader = c.u32(first + offer::chosen);
        require(leader < count && leader != c.u32(human), "Missing rival");
        const auto score = rate(people + leader * person::size);
        require((score == c.u32(first + offer::score)) == corrected, "Wrong leader threshold");
        if (!corrected) return;
        const auto applicant = rate(human);
        const auto apply_against = [&](U threshold) {
            // Fix just the board-reaction draw so trust and loyalty do
            // not change the application score between the two trials.
            const auto rng = draw_table::cells(c);
            c.put32(rng.base_cell, 0);
            c.put32(rng.cursor_cell, rng.first);
            c.put16(rng.first + 2, 0);
            c.put32(pending() + offer::score, threshold);
            invoke(0x101ac280, {object, club, human});
            return c.u32(pending() + offer::chosen);
        };
        require(apply_against(applicant) == leader, "A tie displaced the current leader");
        require(apply_against(applicant - 1) == c.u32(human) && c.u32(pending() + offer::score) == applicant,
                "A better application must replace both the manager and score");
        return;
    }
    const bool invited = corrected && days >= 60;
    require((c.u32(first + offer::chosen) == c.u32(human)) == invited, "Automatic invitation eligibility");
    if (apply) {
        const auto screen = c.toc(-0x7bb0);
        c.put16(screen + 0x2c58, 0);
        c.put32(screen + 0x10, stack + 0x6000);
        c.put32(screen + 4, human);
        c.put16(screen + 0x260000 - 0x7e62, 2);
        c.put32(stack + 0x6014, club);
        invoke(0x101c8940, {0xffffffff});
        require(c.u32(pending() + offer::chosen) == c.u32(human), "Application should win the isolated vacancy");
    }
    const auto job = pending();
    if (c.u32(job + offer::chosen) != c.u32(human)) return;
    const auto before = offers();
    c.put16(job + offer::date_a, c.i16(today) - 1);
    c.put16(job + offer::date_a + 2, c.u16(today + 2));
    invoke(0x10196390, {object});
    require(offers() - before == int(corrected || days >= 90), "Actual news item at the offer deadline");
}
}  // namespace

int main(int argc, char** argv) try {
    if (argc == 1) {
        require(rule_fixes_enabled(), "History must run with the play rules");
        history_checks();
    } else {
        require(argc == 3, "Expected a snapshot and mode");
        const bool corrected = std::string_view(argv[2]) == "corrected";
        require(rule_fixes_enabled() == corrected, "Unexpected rule mode");
        vacancy(argv[1], corrected, 59, false, false);
        vacancy(argv[1], corrected, 60, false, false);
        vacancy(argv[1], corrected, 0, true, false);
        vacancy(argv[1], corrected, 89, true, false);
        vacancy(argv[1], corrected, 90, true, false);
        vacancy(argv[1], corrected, 0, false, true);
    }
    std::cout << "Club hiring checks passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
