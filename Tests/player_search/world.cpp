#include "compat/linked_text/layout.hpp"
#include "player_search_adapter.hpp"
#include "match_replay.hpp"
#include "routine_check.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include <iostream>

namespace cm::checks::search {
using namespace cm::checks::isolated;
namespace owner = cm::aot::player_search;
using World = DeterministicWorld<owner::entries, player_search_diagnostics, RandomDraws::compare>;
using guest::Cpu;

constexpr Word assignment = world_scratch, duplicate = assignment + 0x300, items = assignment + 0x1000;
constexpr Word selected = items + 256, masks = items + 512, fixture = items + 1024, stats = items + 2048;
constexpr Word none = Word(-1);

struct People {
    Word player, teammate, manager, coach, club, opponent;
    People(Cpu& c, bool league) {
        const auto staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
        player = staff + (league ? 2 : 0) * 112;
        teammate = staff + (league ? 4039 : 706) * 112;
        manager = staff + (count - 1) * 112;
        club = c.u32(player + 36);
        require(club && c.u32(teammate + 36) == club && c.u32(player + 20) && c.u32(teammate + 20),
                "Two captured teammates");
        coach = league ? c.u32(club + 148) : staff + 112;
        opponent = c.u32(c.toc(-0x7be8)) + (league ? 550 : 335) * 584;
        require(coach && c.u32(coach + 28) && c.u32(c.toc(-0x7bb0) + 4) == manager && opponent != club,
                "Coach, manager and opposing club");
    }
    void prepare(Cpu& c) const {
        c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
        const auto humans = c.u32(c.toc(-0x7a54));
        const auto index = c.u32(manager) - c.u32(c.toc(-0x7be4)) + 16;
        require(index < c.u32(humans + 4), "Manager record");
        // Use a synthetic key for the protected search header.
        c.put32(c.u32(humans) + index * 0xa65c + 0x9a01, 0x434d0000);
        c.put32(manager + 36, club);
        c.put32(club + 144, manager);

        // Two selected rows and one excluded entry. Score keys sit in
        // separate 48-byte rows beyond the packed candidate records.
        for (Word i = 0; i < 3; ++i) {
            c.put32(items + 28 * i + 4, c.u32(i ? teammate : player));
            c.put32(items + 28 * i + 20, 0x700 | (i == 1 ? 0x40000 : 0));
        }
        for (Word i : {0, 4, 12, 36, 40}) {
            c.put32(items + 96 + i, 13);
            c.put32(items + 144 + i, 8);
        }

        // Feed a starter and a substitute into the real history manager.
        c.put32(fixture + 12, c.u32(club));
        c.put32(fixture + 16, c.u32(opponent));
        c.put32(fixture + 28, club);
        c.put32(fixture + 32, opponent);
        c.put32(fixture + 40, c.u32(c.toc(-0x7b80)));
        c.put8(fixture + 67, 2);
        c.put8(fixture + 68, 1);
        c.put16(stats + 78, 90);
        for (Word i = 0; i < 20; ++i) {
            const Word row = stats + 404 + i * 76;
            c.put32(row, none);
            if (i != 0 && i != 11) continue;
            c.put32(row, c.u32(i ? teammate : player));
            c.put32(row + 4, i + 1);
            c.put8(row + 33, 2);
            c.put8(row + 34, 1);
            c.put8(row + 39, 3);
            c.put8(row + 48, none);
            c.put8(row + 50, i ? 70 : none);
            c.put8(row + 52, i ? none : 70);
            c.put8(row + 53, 8);
        }
    }
};

void ordering(World& w) {
    Cpu c(w.state());
    for (Word address : {0x103012d0, 0x103013a0, 0x10301470}) {
        require(w.invoke(address, {3, items, 1, selected}) == 2, "Filtered two candidates");
        require(c.u32(selected + 4) == c.u32(items + 4) && c.u32(selected + 32) == c.u32(items + 60),
                "Stable order");
    }
    for (Word address : {0x102fdc90, 0x102fdcc0, 0x102fdcf0, 0x102ffcb0}) {
        require(w.invoke(address, {items + 96, items + 144}) == (address == 0x102fdc90 ? 5 : Word(-5)),
                "Comparison direction");
        require(w.invoke(address, {0, 0}) == 1, "Null pair");
    }
    for (Word address : {0x102eb8b0, 0x102eb8f0})
        require(w.invoke(address, {items, none}) == items, "Non-deleting callback");
}

void start(World& w, const People& p) {
    Cpu c(w.state());
    require(w.invoke(0x102eb700, {assignment}) == assignment && c.u32(assignment) == none, "Fresh assignment");
    require(w.invoke(0x102eb9b0, {assignment, p.manager}) == 1 && c.u32(assignment) == c.u32(p.manager), "Scout ID");
    require(w.invoke(0x102ebad0, {assignment, 3}) && w.invoke(0x102ebb80, {assignment, 1}), "Options");
    require(w.invoke(0x102ebc40, {assignment, 0}) && c.u8(assignment + 0x73), "Scout name");
    require(w.invoke(0x102ebcb0, {assignment, 0}) && c.u16(assignment + 0x13c) == 0x434d, "Search key");
    require(w.invoke(0x102ebd80, {assignment, p.player}) && w.invoke(0x102ebe00, {assignment}) == p.player,
            "Subject identity");
    require(w.invoke(0x102f2d80, {c.u32(c.toc(-0x7b98)) + 225}) == 0, "First nation code");
    w.invoke(0x102fede0, {p.player, p.coach, masks, masks + 2});
    w.invoke(0x102ff390, {p.coach, p.player, 17});
}

void history(World& w, const People& p) {
    Cpu c(w.state());
    w.invoke(0x102f2e00, {assignment, c.u32(p.club)});
    const auto book = c.u32(assignment + 0x174);
    require(book && c.u32(book) == c.u32(p.club), "Owned history");
    for (unsigned i = 0; i < 11; ++i) w.invoke(0x102fe530, {book, fixture, stats});
    const auto first = w.invoke(0x102fe9b0, {book, p.player, 0});
    const auto second = w.invoke(0x102fe9b0, {book, p.teammate, 0});
    require(first && second && c.u16(first + 4) == 11 && c.u8(first + 448) == 1 && c.u8(first + 449) == 10,
            "Circular history");
    require(c.u8(first + 25) == 70 && c.u8(second + 25) == 20, "Minutes split");
    require(w.invoke(0x102febc0, {first, 9}) == first + 8 && !w.invoke(0x102febc0, {first, 10}), "Last slot");
    require(w.invoke(0x102fec10, {first}) == 20 && w.invoke(0x102fec70, {first}) == 30 &&
                w.invoke(0x102fecd0, {first}) == 10, "History totals");
    w.invoke(0x102fed30, {first});
    require(c.f(1) == 8, "Mean rating");
}

void results(World& w, const People& p) {
    Cpu c(w.state());
    for (Word person : {p.teammate, p.player, p.teammate})
        require(w.invoke(0x102ed300, {assignment, person}), "Add or update result");
    const auto list = c.u32(assignment + 0x1f4);
    require(list && c.u32(assignment + 0x1fc) == 2 && c.u32(list + 12) == c.u32(p.player), "Sorted unique IDs");
    require(w.invoke(0x102ed1f0, {assignment, p.player}), "Stored player");
    w.invoke(0x102f7550, {duplicate, assignment});
    const auto copy = c.u32(duplicate + 0x174);
    require(copy && copy != c.u32(assignment + 0x174) && c.u16(copy + 8) == 11 &&
                c.u32(duplicate + 0x1f4) != list, "Independent history and results");
    require(w.invoke(0x102ef990, {duplicate, p.player}), "Removed one player");
    w.invoke_with(0x102ef850, {duplicate}, {}, [](State& s, auto call) {
        Cpu cpu(s);
        cpu.put8(cpu.u32(duplicate + 0x1f4) + 32, 2);
        return call();
    });
    require(!c.u32(duplicate + 0x1fc) && !c.u32(duplicate + 0x1f4), "Removed last marked player");
    w.invoke(0x102efc10, {duplicate, 1});
    require(!c.u32(duplicate + 0x174) && c.u32(assignment + 0x1fc) == 2, "Independent release");
}

// Intercept only external file services. Preserve the ordering, exact
// element counts and data of every read and write on each dispatch path.
struct Stream {
    static constexpr Word path = world_scratch + 0x3800, handle = path + 128;
    struct Record {
        Word size, count;
        std::vector<std::uint8_t> data;
        bool operator==(const Record&) const = default;
    };
    using Blocks = std::vector<Record>;
    Blocks blocks;
    std::size_t cursor = 0;
    bool opened = false;
    bool marker = false;
    static inline thread_local Stream* active = nullptr;

    Word transfer(State& s, bool read) {
        Cpu c(s);
        require(c.r(6) == handle, "Search file handle");
        const Word size = c.r(4), count = c.r(5);
        if (read) {
            const auto& item = marker ? blocks.back() : blocks.at(cursor++);
            require(item.size == size && item.count == count, "Search stream order");
            s.memory.copy_in(c.r(3), item.data);
        } else {
            blocks.push_back({size, count, s.memory.copy_out(c.r(3), size * count)});
        }
        return count;
    }

    static bool route(State& s) {
        Cpu c(s);
        Stream& io = *active;
        switch (s.pc) {
        case 0x10739de0:
            require(!io.opened && c.r(3) == path, "Open search file");
            io.opened = true;
            c.set(3, handle);
            break;
        case 0x10777cc0:
            require(io.opened && c.r(3) == handle && io.cursor == 0, "Initial search position");
            c.set(3, 0);
            break;
        case 0x10777f10:
            require(io.opened && c.r(3) == handle, "Seek in search file");
            // The marker is the final four bytes. The reader then
            // seeks back to the original position before the header.
            if (c.r(5) == 2) {
                require(c.r(4) == 0 || c.r(4) == Word(-4), "Seek to footer");
                io.marker = true;
            } else {
                require(!c.r(4) && !c.r(5) && io.marker, "Restore file position");
                io.marker = false;
            }
            c.set(3, 0);
            break;
        case 0x107766f0:
            require(io.opened && c.r(3) == handle, "Close search file");
            io.opened = false;
            c.set(3, 0);
            break;
        case 0x10775fe0: case 0x10776360:
            require(io.opened, "Search file closed");
            c.set(3, io.transfer(s, s.pc == 0x10775fe0));
            break;
        case 0x10747a80: case 0x10747cc0:
            c.set(3, io.transfer(s, s.pc == 0x10747a80));
            break;
        default: return false;
        }
        c.finish();
        return true;
    }

    Word run(World& w, Word root, std::initializer_list<Word> args, std::size_t reads = 0) {
        const bool writing = !reads;
        bool first = true;
        return w.invoke_with(root, args, {}, [&](State& s, auto call) {
            Stream routeFile;
            if (!writing) routeFile.blocks = blocks;
            Cpu c(s);
            c.put32(path, 0x434d0000);
            const Word version = c.toc(-0x7b74), prior = c.u32(version);
            c.put32(version, 0x3e03a);
            Scope<Stream> memory(active, &routeFile);
            Scope<bool(State&)> intercept(dispatch_probe, route);
            const bool previous = s.stream_io_original;
            s.stream_io_original = true;
            const auto result = call();
            s.stream_io_original = previous;
            c.put32(version, prior);
            require(!routeFile.opened && routeFile.cursor == reads, "Complete search transfers");
            if (writing && first) {
                blocks = routeFile.blocks;
                first = false;
            }
            require(routeFile.blocks.size() == blocks.size(), "Search file block count");
            for (std::size_t i = 0; i < blocks.size(); ++i)
                require(routeFile.blocks[i] == blocks[i], "Bytes of search block " + std::to_string(i));
            return result;
        });
    }
};

void persistence(World& w) {
    Cpu c(w.state());
    const auto checkCopy = [&] {
        const auto copy = c.u32(duplicate + 0x174);
        require(copy && c.u16(copy + 8) == 11 && c.u32(duplicate + 0x1fc) == 2 &&
                    c.u16(duplicate + 316) == 0x434d, "Stored observations, results and protection");
        w.invoke(0x102eb930, {duplicate, 0});
    };
    Stream standalone, career;
    require(standalone.run(w, 0x102f2530, {assignment, Stream::path, 1}) == 1, "Export");
    const auto fields = standalone.blocks.size() - 1;
    require(standalone.blocks.back().data == std::vector<std::uint8_t>{0xf1, 0xff, 0xff, 0xf1} &&
                standalone.blocks.front().data.size() == 364 && standalone.blocks.at(fields - 1).data.size() == 22604,
            "Search header, club book and marker");
    auto& header = standalone.blocks.front().data;
    require(header[308] == 'C' && header[309] == 'M' && !header[310], "Unchanged synthetic password bytes");
    for (Word i = 0; i < 4; ++i)
        require(standalone.run(w, 0x102fde60 + 144 * i, {Stream::path}, 1) == (i ? 2u : 9u), "Search category");
    header[309] = 'X';
    require(standalone.run(w, 0x102fde60, {Stream::path}, 1) == 5, "Different password");
    header[309] = 'M';
    w.invoke(0x102eb700, {duplicate});
    w.invoke(0x102ebb80, {duplicate, 1});
    require(standalone.run(w, 0x102f1aa0, {duplicate, Stream::path, 1}, fields), "Import");
    checkCopy();
    require(career.run(w, 0x102f0e80, {assignment, Stream::handle}), "Write career search");
    require(career.blocks.back() == standalone.blocks.at(fields - 1), "Shared history format");
    w.invoke(0x102eb700, {duplicate});
    require(career.run(w, 0x102effc0, {duplicate, Stream::handle}, career.blocks.size()), "Read career search");
    checkCopy();
    w.compare("Standalone and career searches");
}

void reports(World& w, const People& p) {
    Cpu c(w.state());
    constexpr Word text = world_scratch + 0x9000, data = text + 0x3000, links = data + 128, count = data + 160;
    constexpr Word docs = data + 192;
    const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
    const auto story = [&](Word kind, Word formatter, auto send) {
        const auto item = c.u32(queue) + 0xe4 * c.u32(inbox + 4), unread = c.u32(inbox + 8);
        send();
        require(c.u32(inbox + 8) == unread + 1 && c.u32(item) == kind, "Inbox type " + std::to_string(kind));
        const Word formats = kind == 5003 ? 2 : 4;
        for (Word pass = 0; pass < formats; ++pass) {
            const bool assigned = pass < 2;
            const Word detail = pass & 1;
            const auto doc = docs + 32 * (kind - 5001) + 8 * pass;
            const auto ok = w.invoke_with(0x102be040, {item, p.manager, doc, detail, 1}, {},
                [&](State& s, auto call) {
                    if (kind == 5003) return call();
                    // Keep the author's identity in the article. Change
                    // only the occupant of the selected assignment.
                    Cpu cpu(s);
                    const Word directory = cpu.u32(cpu.toc(-0x7b1c));
                    const Word slot = 15 * 10 + cpu.u8(assignment + 4);
                    require(slot < cpu.u32(directory + 8), "Search slot");
                    const Word identity = cpu.u32(directory) + slot * 688 + 376;
                    const auto prior = s.memory.copy_out(identity, 24);
                    s.memory.copy_in(identity, s.memory.copy_out(assignment + 376, 24));
                    if (!assigned) cpu.put32(identity + 12, none);
                    const auto result = call();
                    s.memory.copy_in(identity, prior);
                    return result;
                }, {formatter});
            require(ok && c.u32(doc) && c.u8(c.u32(doc)), "Headline or article " + std::to_string(kind));
            if (kind == 5003) continue;
            const record_list::List list{c.u32(doc + 4)};
            auto node = list.address ? c.u32(list.first()) : 0;
            const auto expect = [&](Word type, Word id) {
                require(node, "Missing scouting link");
                const linked_text::Link link{c.u32(node)};
                require(c.u32(link.kind()) == type && c.u32(link.id()) == id, "Scouting link destination");
                node = c.u32(record_list::Node{node}.successor());
            };
            if (detail) expect(0x7d7, p.coach);
            if (assigned) expect(0x7e4, c.u8(assignment + 4));
            require(!node, "Unexpected scouting link");
        }
    };
    const auto visit = [&](Word stage) {
        w.invoke_with(0x102f2ea0, {assignment}, {}, [&](State& s, auto call) {
            Cpu cpu(s);
            cpu.put32(assignment + 432, cpu.u32(cpu.toc(-0x7b80)));
            cpu.put8(assignment + 440, stage);
            return call();
        });
        require(c.u8(assignment + 440) == stage + 1, "Visit advanced");
    };
    story(5001, 0x102f76b0, [&] { visit(0); });
    story(5002, 0x102f80f0, [&] { visit(4); });
    story(5003, 0x102f9580, [&] {
        // Announcements require a new five-star rating. Start with no
        // previous rating and supply an explicit high assessment bonus.
        w.invoke(0x102efc10, {assignment, 0});
        w.invoke(0x102f5890, {assignment, p.teammate, 0, 100000, 1, 0, 0, 0});
    });
    w.invoke(0x102ff590, {1, 2, 6250, 24, text, assignment + 0x73, assignment + 0x73});
    require(c.u8(text), "Trait description");
    for (Word level = 0; level < 7; ++level) {
        w.invoke(0x102ffd00, {text, p.club, p.opponent, level, data, 0, items, links}, {count});
        require(c.u8(text) && !c.u8(count), "Opponent report without player links");
    }
    w.compare("Delivery and report text");
}

void scouting(World& w, const People& p) {
    constexpr Word list = world_scratch + 0x4000, flag = list + 24, target = list + 32, report = list + 64;
    Cpu c(w.state());
    const auto nation = c.u32(p.club + 44);
    require(nation && w.invoke(0x102fd640, {p.club, target, 0}) >= 500, "Club valuation");
    require(w.invoke(0x102ec510, {47}) < 47, "Bounded search draw");
    w.invoke(0x102ecd70, {assignment, list, flag, c.toc(-0x5080)});
    require(c.u16(list) >= 2, "Result list includes watched players");
    require(w.invoke(0x102ebb80, {assignment, 4}) && w.invoke(0x102ebd80, {assignment, p.coach}), "Assign a coach");
    require(w.invoke(0x102ecbe0, {assignment, target, target + 4, target + 8, target + 12, target + 16, target + 17})
                && c.u32(target) == c.u32(p.club), "Read club destination");
    w.invoke(0x102f5080, {assignment, fixture, stats, 0});
    require(w.invoke(0x102eca90, {assignment}) && !c.u32(assignment + 0x174), "Clear destination and release book");
    w.invoke(0x102f5890, {assignment, p.teammate, report, 0, 1, 0, 0, 0});
    require(c.u8(report + 102) == 1 && c.u32(report + 48) == c.u32(p.teammate), "Requested player report");

    require(w.invoke(0x102ebe80, {assignment, c.u32(nation + 104), none, none, 0, 0}), "Schedule national search");
    require(w.invoke(0x102f7330, {assignment, nation}), "Destination includes nation");
    w.invoke(0x102f2ea0, {assignment});
    reports(w, p);
    // The screen selects slot one, its combined search. The captured
    // manager has no open search window. Supply that window on the
    // copies and exercise the real caller and manager lookup together.
    constexpr Word window = world_scratch + 0x5000, combined = window + 4 + 688;
    w.invoke(0x102eb700, {combined});
    w.invoke(0x102eb9b0, {combined, p.manager});
    w.invoke(0x102ebad0, {combined, 1});
    require(w.invoke(0x102ebb80, {combined, 2}), "Combined results");
    w.invoke_with(0x10315930, {window, target, flag, c.toc(-0x5080)}, {}, [&](State& s, auto call) {
        Cpu cpu(s);
        const auto owner = cpu.u32(p.manager) - cpu.u32(cpu.toc(-0x7be4)) + 16;
        const auto field = cpu.u32(cpu.toc(-0x7b1c)) + 12 + owner * 4;
        const auto prior = cpu.u32(field);
        // Keep the register trace bounded. The search walks every
        // record and compares many pairs during sorting. Preserve
        // the sixteen manager slots after the first 128 staff.
        constexpr Word subset = world_scratch + 0x20000, n = 128;
        const Word count = cpu.toc(-0x7be4), table = cpu.toc(-0x7be0);
        const Word total = cpu.u32(count), base = cpu.u32(table);
        require(total >= n + 16, "Staff sample");
        s.memory.copy_in(subset, s.memory.copy_out(base, n * 112));
        s.memory.copy_in(subset + n * 112, s.memory.copy_out(base + (total - 16) * 112, 16 * 112));
        for (Word i = n; i < n + 16; ++i) cpu.put32(subset + i * 112, i);
        cpu.put32(table, subset);
        cpu.put32(count, n + 16);
        cpu.put32(combined, n + owner);
        cpu.put8(window, 1);
        cpu.put32(field, window);
        const auto result = call();
        cpu.put32(field, prior);
        cpu.put32(table, base);
        cpu.put32(count, total);
        cpu.put32(combined, cpu.u32(p.manager));
        return result;
    }, {0x102ed730});
    require(c.u32(target) == window + 0x35e4 && c.u8(window + 0x35f9), "Published manager list");
    w.invoke(0x102eb930, {combined, 0});
    w.compare("Scout assignments");
}

void exercise(State& s, bool league) {
    Cpu c(s);
    c.set(2, toc);
    const People people(c, league);
    people.prepare(c);
    World w(s, 250'000'000);
    ordering(w);
    start(w, people);
    history(w, people);
    results(w, people);
    w.compare("Player histories and results");
    persistence(w);
    scouting(w, people);
    w.invoke(0x102eb930, {assignment, 0});
    w.compare("Player search");
    std::cout << w.checked_calls() << " calls through all player search routines\n";
    w.check_corruption(world_scratch);
}
} // namespace cm::checks::search

int main(int argc, char** argv) try {
    using namespace cm::checks;
    using namespace cm::checks::search;
    const bool league = argc == 3 && std::string_view(argv[2]) == "--league";
    require(argc == (league ? 3 : 2), "Expected a recorded week");
    auto s = std::make_unique<State>();
    load_match_snapshot(*s, argv[1]);
    map_world_scratch(*s, world_scratch, 0x40000);
    exercise(*s, league);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
