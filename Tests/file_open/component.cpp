#include "compat/file_open/open.hpp"
#include "support/return_comparison.hpp"
#include <random>

namespace cm::aot {
bool file_open_reference(State&, std::uint32_t, bool);
void file_open_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape file_open_shape(Word);
}

namespace cm::checks::files {
using namespace cm::checks::isolated;
using guest::Cpu;
Suite<file_open_reference> suite("File open");
constexpr Word path = fixture + 16, mode = fixture + 0x200, output = fixture + 0x300;
constexpr Word settings = fixture + 0x500;

auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x600);
    s->memory.map(toc - 0x6000, 0x1000);
    s->memory.map(stack - 0x200, 0x300);
    s->pc = entry;
    s->budget = 20000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x82413000 + i * 53);
    c.set({{1, stack}, {2, toc}, {3, path}, {4, mode}});
    c.put32(toc - 0x5bbc, settings);
    c.put32(settings + 20, 0x61707031);
    c.set_lr(return_sentinel);
    return s;
}

void strings() {
    std::mt19937 random(0x74c5d0);
    // The conversion keeps copying after byte 255. Only the length wraps.
    for (Word size : {0, 1, 2, 27, 63, 127, 128, 254, 255, 256, 257}) {
        for (Word destination : {output, path - 1, path - 3}) {
            auto s = input(0x1074c5d0);
            Cpu c(*s);
            c.set({{3, destination}, {4, path}});
            c.set_cr(0, 0xa4);
            s->wr<1>(guest::reg::xer_so, size & 1);
            for (Word i = 0; i < size; ++i) c.put8(path + i, random() % 255 + 1);
            c.put8(path + size, 0);
            if (destination == output) c.put8(destination + size + 1, 0x5a);
            check_return(suite, *s, file_open::toPascal, {});
        }
    }
}

struct Scenario {
    std::string_view name, flags;
    int lookup = 0, create = 0;
    Word handle = 0x12340000;
};

void open_files() {
    const Scenario cases[]{
        {"read.dat", "rb"}, {"update.sav", "r+", 0, 0, 0}, {"a", "w", -43}, {"abc", "a+"},
        {".txt", "wb", -43}, {"team.out", "ab", -43, -48}, {"ABCD", "w+", -43},
        {"Mixed.TXT", "a", -43, -1, 0}, {"valid.sav", "wb", 0}, {"locked.dat", "wb", -54, 0, 0},
        {"match.out", "w", 0x1ffd5}, {"readme.txt", "a+", -43, -54, 0}, {"", "wb", -37, 0, 0}
    };
    for (const auto& test : cases) {
        auto s = input(0x10739de0);
        Cpu c(*s);
        const auto put = [&](Word at, std::string_view value) {
            for (char ch : value) c.put8(at++, ch);
            c.put8(at, 0);
        };
        put(path, test.name);
        put(mode, test.flags);
        check_return(suite, *s, file_open::open, [&](State& state, Word target, unsigned) -> Word {
            Cpu r(state);
            switch (target) {
            case 0x1077dd10: {
                require(r.r(3) == mode, "Expected mode search");
                const auto i = test.flags.find(char(r.r(4)));
                return i == std::string_view::npos ? 0 : mode + Word(i);
            }
            case 0x1077dbd0:
                require(r.r(3) == path, "Expected filename length");
                return Word(test.name.size());
            case 0x1074c5d0: {
                require(r.r(4) == path, "Expected filename conversion");
                r.put8(r.r(3), Word(test.name.size()));
                for (Word i = 0; i < test.name.size(); ++i) r.put8(r.r(3) + 1 + i, r.u8(path + i));
                return r.r(3);
            }
            case 0x1077fee0:
            case 0x10780570:
                require(r.r(2) == toc, "TOC not restored");
                r.put32(r.sp() + 0x14, toc);
                r.set(2, 0x789);
                if (target == 0x10780570) return test.create;
                r.put32(r.r(6), 812);
                return test.lookup;
            case 0x107768f0:
                require(r.r(2) == toc && r.r(3) == path && r.r(4) == mode, "Controller inputs");
                return test.handle;
            default: throw std::runtime_error("Unexpected dependency " + hex_address(target));
            }
        });
    }
}

void run() {
    strings();
    open_files();
    unsigned returned = 0;
    for (auto entry : file_open::entries) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned && stats.result_control && (stats.call_control || file_open_shape(entry).calls.empty()),
                "Incomplete controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << "\n";
        returned += stats.returned;
    }
    std::cout << returned << " completed cases\n";
    check_coverage("File open", suite.totals, file_open_shape);
}
}
int main() try {
    cm::checks::files::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
