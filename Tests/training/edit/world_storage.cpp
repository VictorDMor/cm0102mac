#include "world.hpp"
#include "training/schedule/world_stream.hpp"

namespace cm::checks::edit::world {
namespace {
namespace stream = cm::checks::schedule::world;
using stream::Bytes;
using stream::Stream;
constexpr Word choice = 3, plan = session + 0x190 + choice * 152;
const Bytes basename{'D', 'r', 'a', 'f', 't', 0};

Word history(guest::Cpu& c, const World& game) {
    const auto humans = c.u32(c.toc(-0x7a54));
    const auto id = c.u32(game.head) - c.u32(c.toc(-0x7be4)) + 16;
    require(id < c.u32(humans + 4), "missing human manager");
    const auto record = c.toc(-0x7bb0);
    c.put16(record + 0x2c58, 0);
    c.put32(record + 4, game.head);
    return c.u32(humans) + id * 0xa65c + 0xa140;
}

struct Transfer {
    WorldRun run;
    stream::File file;
    Transfer(const State& initial, const World& game, bool original, Word entry, const Bytes& data, bool success,
             Stream mode)
        : run(initial, original) {
        auto& s = *run.state;
        guest::Cpu c(s);
        invoke(run, create, game.employer);
        invoke(run, select_plan, choice);
        const auto recent = history(c, game);
        const Bytes prior{'O', 'l', 'd', 0};
        s.memory.copy_in(recent, prior);
        s.memory.copy_in(stream::pathname, {'T', 'm', 'p', ':', 'D', 'r', 'a', 'f', 't', '.', 't', 'c', 't', 0});
        file.writing = entry == save;
        file.mode = mode;
        file.bytes = data;
        for (Word i = 4; i < 152; ++i) c.put8(plan + i, file.writing ? 19 * i + 13 : 0xdb);
        if (file.writing) {
            c.put32(plan + 40, 0x200cb);
            c.put8(plan + 44, 1);
        }
        const auto before = s.memory.copy_out(plan, 152);
        const auto names = s.memory.copy_out(recent, 1024);
        Scope<stream::File> fixture(stream::active, &file);
        Scope<bool(State&)> intercepted(dispatch_probe, stream::route);
        Scope<CodeFragmentBoundaryObserver> imports(s.code_fragment_observer, &file);
        require(invoke(run, entry, stream::pathname) == success &&
                    run.count(file.writing ? 0x103d66a0 : 0x103d64b0) == 1,
                "edit file result");
        require(file.opens == 1 && file.lookups == file.writing && !c.u32(stream::descriptor) &&
                    (mode == Stream::callbacks ? file.closes == 1 : !dispatch_probe),
                "edit file lifetime");
        if (file.writing) {
            if (mode != Stream::callbacks) file.bytes = s.memory.copy_out(stream::storage, 144);
            Bytes expected(before.begin() + 40, before.begin() + 148);
            expected.insert(expected.end(), before.begin() + 4, before.begin() + 40);
            require(file.bytes == expected, "saved draft bytes");
        }
        const auto dirty = success && !file.writing;
        require(c.u8(session + 0x861 + choice) == dirty && c.u8(session + 0x86b) == dirty,
                "draft flags after file operation");
        if (success)
            require(s.memory.copy_out(recent, basename.size()) == basename &&
                        s.memory.copy_out(recent + 0x100, prior.size()) == prior &&
                        s.memory.copy_out(plan + 45, basename.size()) == basename,
                    "training file history");
        else
            require(s.memory.copy_out(recent, 1024) == names, "failed transfer changed file history");
    }
};

Bytes check(const State& initial, const World& game, Word entry, const Bytes& data, bool success,
            Stream mode = Stream::callbacks) {
    Transfer original(initial, game, true, entry, data, success, mode);
    Transfer active(initial, game, false, entry, data, success, mode);
    const auto label = "Edit file " + hex_address(entry) + "/" + std::to_string(data.size());
    original.run.compare(active.run, label);
    require(original.file.events == active.file.events && original.file.bytes == active.file.bytes &&
                original.file.cursor == active.file.cursor,
            label + " stream trace");
    std::cout << label << " callbacks=" << active.file.events.size() << " success=" << success << std::endl;
    return active.file.bytes;
}
} // namespace

void check_files(const State& initial, const World& game) {
    const auto disk = check(initial, game, save, {}, true);
    require(check(initial, game, save, {}, true, Stream::buffered) == disk, "buffered edit save");
    check(initial, game, load, disk, true);
    check(initial, game, load, disk, true, Stream::buffered);
    for (Word n : {0, 107, 108, 111, 124, 125, 127, 143})
        check(initial, game, load, Bytes(disk.begin(), disk.begin() + n), false);
    auto invalid = disk;
    invalid[4] = 0xff;
    check(initial, game, load, invalid, false);
    invalid[4] = 1;
    invalid[0] = 7;
    check(initial, game, load, invalid, false);
}
} // namespace cm::checks::edit::world
