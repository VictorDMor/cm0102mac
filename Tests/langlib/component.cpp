#include "compat/langlib/substitute.hpp"
#include "support/return_comparison.hpp"

namespace cm::aot {
bool langlib_reference(State&, std::uint32_t, bool);
void langlib_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape langlib_shape(Word);
}
namespace cm::checks::language {
using namespace cm::checks::isolated;
using guest::Cpu;
Suite<langlib_reference> suite("LANGLIB.CPP");
constexpr Word pool = fixture, buffer = pool + 0x4000, source = buffer + 0x400;
constexpr Word prefix = source + 0x80, suffix = prefix + 0x80, table = suffix + 0x80;
constexpr Word empty = table + 0x100, dictionary = empty + 0x80, letters = dictionary + 0x100;

auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x6000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x1000, 0x1100);
    s->pc = entry;
    s->budget = 50000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x83410000 + i * 47);
    c.set({{1, stack}, {2, toc}, {3, source}, {4, prefix}, {5, suffix}, {6, 0}, {7, 0}});
    c.set_lr(return_sentinel);
    c.put32(toc-0x3e90, buffer);
    c.put32(toc-0x3e98, pool);
    c.put32(toc-0x3eb4, buffer);
    for (Word slot : {0x3ec0, 0x3ebc, 0x3eb8, 0x3e94, 0x3f7c, 0x3f80, 0x3f84}) c.put32(toc-slot, table);
    c.put32(toc-0x618c, letters);
    c.put32(toc-0x62bc, letters + 0x100);
    c.put32(source, 0x41626300);
    c.put8(prefix, 1);
    c.put8(suffix, 1);
    c.put32(table, empty);
    c.put8(letters+'A', 'a');
    c.put8(letters+0x100+'a', 'A');
    return s;
}

struct Model {
    Word match = 0, second = 0, search = 0, region = 0;
    bool split = false;
    int comparison = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        const Word from = c.r(4), to = c.r(3);
        switch (target) {
        case 0x107812f0:
            c.put32(c.sp()+20, c.r(2));
            return region;
        case 0x1077dc90:
            if (from == pool + 0x342) return to != empty;
            if (from >= stack - 0x1000 && from < stack) return comparison ? comparison > 0 : to != from;
            if (split && from == dictionary) return 0;
            return c.lr() == match || c.lr() == second ? 0 : 1;
        case 0x1077dbd0: {
            Word size = 0;
            while (c.u8(to+size)) ++size;
            return size;
        }
        case 0x1077dbf0:
            if (from == source) {
                for (Word i = 0;; ++i) {
                    c.put8(to+i, c.u8(from+i));
                    if (!c.u8(from+i)) break;
                }
            } else c.put32(to, (from & 0xffff) << 16);
            return to;
        case 0x1077dda0: return c.lr() == search ? to : 0;
        case 0x1077b720:
            c.put32(to, 0x41424344);
            c.put32(to+4, 0x45464700);
            return 7;
        default: return n + 0x30;
        }
    }
};

void records() {
    for (Word i = 0; i < 22; ++i) {
        auto s = input(0x10726c20);
        Cpu c(*s);
        c.put32(table + i * 4, i < 10 ? 0x10726c54 + 8 * i : 0x10726ca4);
        check_return(suite, *s, langlib::selectLanguage, Model{.region = i});
        s->pc = 0x10726be0;
        check_return(suite, *s, langlib::load, Model{});
        s->pc = 0x10738840;
        check_return(suite, *s, langlib::compareRecords, Model{.match = i ? 0u : 0x10738858u});
    }
    constexpr Rewrite functions[]{langlib::norwegian, langlib::swedish, langlib::german};
    for (Word i = 0; i < 3; ++i) {
        const Word pc = langlib::entries[4+i];
        for (Word code : {1, 2, 3, 4, 0, 255, 257}) {
            auto s = input(pc);
            Cpu c(*s);
            c.set(4, code);
            c.put32(table, source);
            c.put32(table + (i == 1 ? 12 : 16), empty);
            check_return(suite, *s, functions[i], Model{.match = pc + 0x40});
            check_return(suite, *s, functions[i], Model{});
        }
    }
}

void phrases() {
    auto s = input(0x10728ac0);
    Cpu c(*s);
    auto run = [&](Word lang, Model model = {}, Word code = 0, bool invert = false) {
        c.put8(toc-0x35ac, lang);
        c.set(6, invert ? code ^ 1 : code);
        c.set(7, code);
        try { check_return(suite, *s, langlib::substitute, model); }
        catch (const std::runtime_error& e) {
            throw std::runtime_error(std::string(e.what()) + " language " + std::to_string(lang)
                + " match " + hex_address(model.match) + " code " + std::to_string(code));
        }
    };
    for (Word lang = 0; lang <= 11; ++lang) run(lang);
    c.set(3, 0);
    run(0);
    c.set(3, source);
    constexpr Word languages[]{2, 2, 4, 4, 3, 3, 3, 9, 9, 5, 5, 5};
    for (unsigned group = 0; group < std::size(languages); ++group) {
        const Word lang = languages[group];
        for (const auto& row : langlib::forms[group]) {
            if (row.table) {
                c.put32(toc+row.table, dictionary);
                for (Word i = 0; i < row.count; ++i) c.put32(dictionary+i*4, row.choices[i].back-12);
            }
            for (Word code : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 100, 255}) {
                if (code >= 7 && code <= 9 && !row.table) continue;
                run(lang, {row.marker.back}, code);
            }
            run(lang, {row.marker.back}, 0x101, true);
            if (row.alias.back) run(lang, {row.alias.back}, 2);
        }
    }
    // Force each comparison independently, including duplicate keys, so
    // the service model can also check the normally shadowed call sites.
    auto markers = [&](Word lang, std::initializer_list<Word> sites) {
        for (Word site : sites) {
            c.put32(source, 0xff424300);
            run(lang, {site});
            c.put32(source, 0x41626300);
            run(lang, {site}, 1);
        }
    };
    markers(0, {0x10728b70});
    markers(10, {0x10728db4, 0x10728df0, 0x10728e90, 0x10728ed8, 0x10728f20, 0x10728f44,
                 0x10728f68, 0x10728f8c});
    markers(8, {0x107291e4, 0x10729220, 0x107292c0, 0x107292fc, 0x10729338, 0x107293c0,
                0x10729448, 0x10729490, 0x107294d8, 0x10729520, 0x10729544, 0x10729568, 0x1072958c});
    markers(6, {0x1072984c, 0x10729888, 0x10729928});
    markers(2, {0x10729b80, 0x10729bbc, 0x10729ebc, 0x10729f18, 0x10729f2c, 0x1072a6c4});
    markers(4, {0x1072b47c, 0x1072b4b8, 0x1072be78});
    markers(3, {0x1072ccac, 0x1072ccc0, 0x1072ccfc, 0x1072cd60, 0x1072cda8, 0x1072cdf0,
                0x1072ce38, 0x1072ce5c, 0x1072ce80});
    markers(9, {0x10733be0, 0x10733c1c, 0x1073449c});
    markers(5, {0x10734a08, 0x10734a44, 0x10734fa8});
    c.put32(source, 0x41424344);
    c.put32(source+4, 0x45464700);
    for (Word match : {0, 0x107295c0, 0x107295e0}) run(8, {0x1072958c, match});
    c.put32(source+4, 0);
    for (Word value : {0, 0x41627300, 0x41625300, 0x41624100, 0x41627a00}) {
        c.put32(source, value);
        for (Word back : {0x10728ba8, 0x10728bbc}) run(0, {back});
        for (Word back : {0x10728d08, 0x10728d1c}) run(7, {back});
        run(3, {0x1073027c}, 100);
    }
    c.put32(source, 0x41626300);
    for (Word code : {0, 1, 2, 3, 4, 5, 6, 255})
        for (Word back : {0x10729d58, 0x10729d6c, 0x10729e14}) run(2, {back}, code);
    for (Word back : {0x10729ed0, 0x10729ee4}) run(2, {0x10729ebc, 0, back});
    for (Word back : {0x10729f40, 0x10729f54, 0x10729f68, 0x10729f8c, 0x10729fb4, 0x10729fdc, 0x1072a004})
        run(2, {0x10729f18, 0, back});
    for (Word back : {0x10738778, 0x1073878c, 0x107387a4, 0x107387cc}) run(2, {.search = back});

    struct LetterCase { Word lang, match, slot, low, target; };
    constexpr LetterCase articles[]{
        {0, 0x10728c40, 0x3ec4, 'A', 0x10728c70}, {0, 0x10728c9c, 0x3ec8, 'A', 0x10728cd0},
        {2, 0x10729c20, 0x3ee4, 'a', 0x10729c50}, {2, 0x10729c7c, 0x3ee8, 'a', 0x10729cac},
        {2, 0x10729cd8, 0x3eec, 'a', 0x10729d2c}, {2, 0x1072a03c, 0x3ef0, 'A', 0x1072a0a0},
        {2, 0x1072a4f4, 0x3ef4, 'A', 0x1072a558}, {2, 0x1072a5d0, 0x3ef8, 'A', 0x1072a634}};
    for (auto row : articles) {
        c.put32(toc-row.slot, dictionary);
        for (Word ch : {row.low, 0xffu}) for (Word delta : {0, 16}) {
            c.put32(dictionary, row.target + delta);
            c.put8(source, ch);
            c.put8(letters+ch, ch);
            run(row.lang, {row.match});
        }
    }
    struct NordicCase { Word lang, lower, match, slot, target; };
    constexpr NordicCase cases[]{{10, 0x10728df0, 0x10728fb0, 0x3ecc, 0x10729104},
                                 {8, 0x10729220, 0x10729618, 0x3ed4, 0x1072976c},
                                 {6, 0x10729888, 0x1072994c, 0x3edc, 0x10729aa0}};
    for (auto row : cases) {
        for (Word i = 1; i <= 3; ++i) run(row.lang, {row.lower, row.lower + 20*i});
        c.put32(table, empty);
        c.put32(source, 0);
        run(row.lang, {row.match});
        c.put32(table, dictionary);
        c.put32(table+4, empty);
        for (Word size : {1, 3, 4}) {
            c.put32(dictionary, 0x41424344);
            c.put8(dictionary+size, 0);
            for (bool split : {false, true}) {
                if (split && size != 1) continue;
                c.put32(toc-row.slot-(split ? 0 : 4), letters);
                for (Word ch : {0x53, 0xff}) for (Word delta : {0, 24}) {
                    c.put32(source, 0x41424300);
                    c.put8(source+(split ? 1 : 2), ch);
                    c.put32(letters+(row.lang == 6 && !split ? 64 : 0), row.target+(split ? 0 : 0x94)+delta);
                    run(row.lang, {row.match+20, 0, 0, 0, split});
                }
            }
        }
        // A second nonempty row checks the early exit after a match.
        c.put32(table+4, dictionary);
        c.put32(dictionary, 0x41000000);
        c.put32(source, 0x41626300);
        c.put32(letters+64, row.target);
        for (int comparison : {-1, 1}) run(row.lang, {row.match, 0, 0, 0, true, comparison});
    }
    c.put8(source, 0xff);
    run(3, {0x1072de2c}, 4);
    run(9, {0x10733f24}, 101);
    run(5, {0x10734c28}, 101);
    c.put8(prefix, 0);
    c.put8(suffix, 0);
    for (Word lang : {2, 3, 4, 5, 9}) run(lang);
}

// A mutable table may legally transfer past the ordinary cases. Follow
// that continuation on the original frame and verify the return as well.
void redirected() {
    auto compare = [&](Word root, Rewrite body, Word slot, Word target, Word lang, Model model) {
        auto initial = input(root);
        Cpu c(*initial);
        c.put8(toc-0x35ac, lang);
        c.put32(toc-slot, table);
        c.put32(table, target);
        auto reference = clone(*initial), actual = clone(*initial);
        unsigned resumed = 0;
        Plan plan{.reply = model, .on_resume = [&](State& state, SemanticDependencyDispatch& port,
                                                 Word pc, Word stop) {
            require(pc == target && state.pc == target && stop == return_sentinel, "Language continuation");
            ++resumed;
            while (state.pc != stop) {
                if (!langlib_reference(state, root, false)) port.call(state, state.pc, Cpu(state).lr());
            }
        }};
        Services old(plan), modern(plan);
        Effects a, b;
        require(suite.run(*reference, old, a, nullptr).empty(), "Reference jump");
        require(suite.run(*actual, modern, b, body).empty() && resumed == 1, "C++ jump");
        require(writes(a) == writes(b) && old.calls.size() == modern.calls.size(), "Redirected effects");
        for (unsigned i = 0; i < old.calls.size(); ++i) {
            const auto& x = old.calls[i];
            const auto& y = modern.calls[i];
            require(x.target == y.target && x.back == y.back, "Redirected service order");
            abi(x.inputs, y.inputs, x.target, true, "Redirected arguments");
        }
        abi(reference->registers, actual->registers, root, false, "Redirected ABI");
        memory(*reference, *actual, "Redirected memory");
    };
    compare(0x10726c20, langlib::selectLanguage, 0x3e94, 0x10726ca8, 0, {});
    compare(0x10728ac0, langlib::substitute, 0x3ec4, 0x10738710, 0, {0x10728c40});
    compare(0x10728ac0, langlib::substitute, 0x3efc, 0x10738710, 4, {0x1072b51c});
}

void run() {
    redirected();
    records();
    phrases();
    for (const auto& [pc, stats] : suite.totals) {
        require(stats.result_control && stats.call_control, "Missing controls");
        std::cout << hex_address(pc) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << '\n';
    }
    require(check_coverage("LANGLIB", suite.totals, langlib_shape) ==
            CoverageTotals{7, 16456, 16456, 2586, 5172, 2636}, "Language coverage changed");
}
} // namespace cm::checks::language
int main() try {
    cm::checks::language::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
