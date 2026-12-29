#include "compat/file_llist/write.hpp"
#include "compat/file_llist/read.hpp"
#include "support/return_comparison.hpp"

namespace cm::aot {
bool file_llist_reference(State&, std::uint32_t, bool);
void file_llist_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape file_llist_shape(Word);
}
namespace cm::checks::history {
using namespace cm::checks::isolated;
using guest::Cpu;
namespace owner = cm::aot::file_llist;
Suite<file_llist_reference> suite("File history");
inline constexpr Word file = fixture, head = file + 8, tail = file + 12, list = fixture + 32;
inline constexpr Word path = fixture + 0x80, rows = fixture + 0x200, buffer = fixture + 0x600;
inline constexpr Word source = fixture + 0x1000, stream = fixture + 0x2000, width = 28;
inline constexpr Word none = owner::absent;

auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x4000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x400, 0x500);
    s->pc = entry;
    s->budget = 20000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x81234000 + i * 73);
    c.set({{1, stack}, {2, toc}, {3, file}, {4, head}, {5, tail}, {6, rows}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x3e2c, source);
    c.put32(toc - 0x7ba8, fixture + 0x2500);
    c.put32(toc - 0x7bac, fixture + 0x2600);
    c.put32(toc - 0x79e0, fixture + 0x2800);
    c.put32(toc - 0x79dc, fixture + 0x3000);
    c.put32(file, path);
    c.put32(file + 4, width);
    c.put32(head, 0);
    c.put32(tail, 64);
    return s;
}

void lifetime() {
    for (Word copy : {0u, path}) {
        auto s = input(0x10748bb0);
        Cpu(*s).set({{4, path + 24}, {5, width}});
        check_return(suite, *s, owner::construct, [=](State&, Word target, unsigned) {
            return target == 0x107395f0 ? copy : 0u;
        });
    }
    for (Word address : {file, 0u}) for (Word stored : {path, 0u}) {
        for (Word flags : {0u, 1u, 0x10000u, 0xffffu}) {
            auto s = input(0x10748c80);
            Cpu c(*s);
            c.set({{3, address}, {4, flags}});
            c.put32(file, stored);
            check_return(suite, *s, owner::destroy, [](State&, Word, unsigned) { return 0u; });
        }
    }
    for (Word offset : {0u, 16u, none}) {
        auto s = input(0x10749fc0);
        Cpu(*s).put32(tail, offset);
        check_return(suite, *s, owner::resetTail, {});
    }
}

// The controller, allocator and list services are isolated at call boundaries.
// Keep the file image and cursor inside compared memory, including short writes.
constexpr Word disk = fixture + 0x800, pos = stream + 4, end = stream + 8;
constexpr Word stride = width + 4;
void seed(Cpu& c, Word count, Word next) {
    c.put32(list + 4, count ? list + 0x100 : 0);
    c.put32(end, 5 * stride);
    for (Word i = 0; i < 5; ++i) {
        const auto node = list + 0x100 + i * 16;
        c.put32(node, rows + i * width);
        c.put32(node + 8, i + 1 < count ? node + 16 : 0);
        for (Word j = 0; j < width; ++j) {
            c.put8(rows + i * width + j, i * 79 + j);
            c.put8(disk + i * stride + j, 211 - i * 13 + j);
        }
        c.put32(disk + i * stride + width, i == 0 ? next : i == 1 ? 2 * stride : none);
    }
}

struct Model {
    Word fault;
    Word playbackList = 0;
    Word operator()(State& state, Word target, unsigned) const {
        Cpu c(state);
        const auto back = c.lr();
        const bool fail = back == fault;
        auto arg = [&](unsigned n) { return c.r(n); };
        switch (target) {
        case 0x10739de0:
            require(arg(3) == path, "Wrong history path");
            if (playbackList) c.set(22, playbackList);
            c.put32(pos, 0);
            return fail ? 0 : stream;
        case 0x107766f0:
        case 0x10777cc0:
            require(arg(3) == stream, "Expected live stream");
            return target == 0x10777cc0 ? c.u32(pos) : 0;
        case 0x10777f10: {
            require(arg(3) == stream && arg(5) <= 2, "History seek");
            if (fault == 0x1074a214 && back == 0x1074a234)
                require(arg(4) == stride, "Short link no longer uses the previous low half");
            if (fail) return none;
            const Word base = arg(5) == 2 ? c.u32(end) : arg(5) == 1 ? c.u32(pos) : 0;
            c.put32(pos, base + arg(4));
            return 0;
        }
        case 0x10775fe0:
        case 0x10776360: {
            const bool writing = target == 0x10776360;
            const Word at = c.u32(pos), bytes = fail ? arg(4) / 2 : arg(4);
            require(arg(6) == stream && arg(5) == 1 && (arg(4) == width || arg(4) == 4) &&
                    at < 0x400 && at + bytes <= 0x400, "Unexpected history transfer");
            for (Word i = 0; i < bytes; ++i) {
                if (writing) c.put8(disk + at + i, c.u8(arg(3) + i));
                else c.put8(arg(3) + i, c.u8(disk + at + i));
            }
            c.put32(pos, at + bytes);
            if (writing && c.u32(end) < at + bytes) c.put32(end, at + bytes);
            return fail ? 0 : 1;
        }
        case 0x10738e00: {
            require(arg(3) == list, "Wrong input list");
            const Word node = c.u32(list + 12);
            if (!node) return 0;
            c.put32(list + 12, c.u32(node + 8));
            return c.u32(node);
        }
        case 0x10738e60:
            require(arg(3) == list && arg(4) == rows, "Expected head removal");
            c.put32(list + 4, c.u32(c.u32(list + 4) + 8));
            return 1;
        case 0x107495b0:
            require(arg(3) == file && arg(4) == head && arg(5) == tail && arg(6) == list,
                    "Recursive write arguments");
            return 0;
        case 0x10775130: return fail ? 0 : buffer;
        case 0x10773520: return fail ? 0 : list;
        case 0x10738c00: return list;
        case 0x10738d10: {
            const Word output = playbackList ? playbackList : list;
            const auto n = c.u16(output);
            require(arg(3) == output && arg(4) == buffer && arg(5) == width && n < 5, "List append");
            for (Word i = 0; i < width; ++i) c.put8(rows + n * width + i, c.u8(buffer + i));
            c.put16(output, n + 1);
            return 1;
        }
        case 0x10738c20:
        case 0x10775170:
        case 0x10739890:
        case 0x10768810:
        case 0x1077b720:
        case 0x10727890:
        case 0x10769b60: return target;
        default: throw std::runtime_error("Unexpected history dependency " + hex_address(target));
        }
    }
};

void writes(bool many, Word first, Word last, Word next, std::initializer_list<Word> failures, Word count = 3) {
    for (Word fail : failures) {
        auto s = input(many ? 0x107495b0 : 0x10748ce0);
        Cpu c(*s);
        c.set(6, many ? list : rows);
        c.put32(head, first);
        c.put32(tail, last);
        seed(c, count, next);
        unsigned injected = 0, closes = 0;
        check_return(suite, *s, many ? owner::writeList : owner::writeOne,
                     [&](State& state, Word target, unsigned n) {
            injected += Cpu(state).lr() == fail;
            closes += target == 0x107766f0;
            return Model{fail}(state, target, n);
        });
        if (fail) require(injected == 2, "Unreached failure at " + hex_address(fail));
        if (fail == 0x10749150 || fail == 0x10749ab8)
            require(!closes, "Unexpected close after a failed tail seek");
    }
}

void transfers() {
    writes(false, none, none, none, {0, 0x10748d34, 0x10748dd8, 0x10748e70});
    writes(false, 0, none, none, {0, 0x10748f18, 0x10748f98, 0x10749028});
    writes(false, 0, 0, none, {0, 0x107490d0, 0x10749150, 0x107491e8, 0x107493d4, 0x10749464, 0x1074950c});
    writes(false, 0, 0, stride, {0, 0x1074927c, 0x1074930c});
    writes(false, none, 0, stride, {0});
    writes(true, none, none, none, {0}, 0);
    writes(true, none, none, none, {0, 0x10749624, 0x107496e4, 0x1074979c});
    writes(true, 0, none, none, {0, 0x1074984c, 0x107498cc, 0x10749964});
    writes(true, 0, 0, none, {0, 0x10749a2c, 0x10749ab8, 0x10749b50, 0x10749dd0, 0x10749e64, 0x10749f0c});
    writes(true, 0, 0, stride, {0, 0x10749be8, 0x10749c7c, 0x10749d1c});
    writes(true, none, 0, stride, {0});
    for (Word last : {none, 0u, stride, 2 * stride, 4 * stride}) {
        for (Word fail : {0u, 0x1074a014u, 0x1074a0acu, 0x1074a158u, 0x1074a248u}) {
            if (fail && last != 2 * stride) continue;
            auto s = input(0x10749fd0);
            Cpu c(*s);
            c.set({{4, 0}, {5, last}});
            seed(c, 0, stride);
            check_return(suite, *s, owner::readList, Model{fail});
        }
    }
    // The third read in multi-week restores r22 while opening the file.
    // Both the append and the returned pointer must use that destination.
    {
        auto s = input(0x10749fd0);
        Cpu c(*s);
        c.set({{4, 0}, {5, 0}});
        seed(c, 0, none);
        check_return(suite, *s, owner::readList, Model{0, list + 32});
    }
    // Only two bytes of the link to record 64 arrive. The remaining
    // half of the old stack word points at a different valid record.
    {
        auto s = input(0x10749fd0);
        Cpu c(*s);
        c.set({{4, 0}, {5, stride}});
        seed(c, 0, 2 * stride);
        c.put32(stack - 0x110 + 0x38, stride);
        unsigned secondSeeks = 0;
        check_return(suite, *s, owner::readList, [&](State& state, Word target, unsigned n) {
            secondSeeks += Cpu(state).lr() == 0x1074a234;
            return Model{0x1074a214}(state, target, n);
        });
        require(secondSeeks == 2, "Both readers must follow the partial link");
    }
    // A failed list allocation skips construction. A missing file then
    // releases the null list without attempting an invalid append.
    auto s = input(0x10749fd0);
    Cpu(*s).set({{4, 0}, {5, stride}});
    check_return(suite, *s, owner::readList, [](State& state, Word target, unsigned n) {
        return Model{target == 0x10773520 ? 0x1074a094u : 0x1074a0acu}(state, target, n);
    });
}

// Between the initial checks and this repeat load neither offset changes.
// A missing tail already selected creation or reuse of the first slot.
bool canTake(Word pc) { return pc != 0x107490c0 && pc != 0x10749a1c; }
void run() {
    lifetime();
    transfers();
    unsigned returned = 0;
    for (auto entry : owner::entries) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned && stats.result_control && (stats.call_control || file_llist_shape(entry).calls.empty()),
                "Incomplete controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << "\n";
        returned += stats.returned;
    }
    std::cout << returned << " completed cases\n";
    check_coverage("File history", suite.totals, file_llist_shape, reachable, canTake);
}
}
int main() try {
    cm::checks::history::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
