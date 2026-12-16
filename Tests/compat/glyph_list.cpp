// Compare guest memory without the dirty-page observer used by the larger
// font checker. A read trace selects the scalar path for a second control.
#include "compat/fonts/glyph_list.hpp"
#include "semantic_io_checks.hpp"
#include "support/font_settings.hpp"
#include <array>
#include <string>

namespace cm::aot { extern void (*native_drawing_boundary_probe)(State&, std::uint32_t); }
namespace {
using namespace cm::semantic_io_checks;
using namespace cm::aot::font_cpp;
using Word = std::uint32_t;
constexpr Word entry = 0x10750580, slot = fixture, font = fixture + 0x100;
constexpr Word cell = font + font_record::cache, list = fixture + 0x400, records = fixture + 0x1000;
constexpr Word style = 0x1234000a, size = 0x1234000c, key = 0xffea0c00;
constexpr Word record(Word i) { return records + i * glyph_cache::record_size; }
constexpr Word count = font_record::cache_limit;
unsigned compared = 0, faults = 0, controls = 0;
std::array<Word, 32> render{};

std::unique_ptr<State> initial(Word index) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x4000);
    s->memory.map(stack - 256, 512);
    s->memory.map(cm::semantic_io_checks::toc + font_cpp::toc::pool, 4);
    s->registers.fill(0x35);
    s->pc = entry;
    s->budget = 100000;
    guest::Cpu c(*s);
    c.set({{1, stack}, {2, cm::semantic_io_checks::toc}, {3, slot}, {4, style}, {5, size}, {6, 0xf0123400 | index}});
    c.set_lr(return_sentinel);
    c.put32(slot, font);
    c.put32(cell, list);
    c.put32(font + font_record::cache_count, count);
    for (Word i = 0; i < count; ++i) {
        c.put32(list + 4 * i, record(i));
        c.put32(record(i) + glyph_cache::flags, key | i);
    }
    return s;
}

struct Redirect final : MemoryObserver {
    State& s;
    unsigned hits = 0;
    explicit Redirect(State& state) : s(state) { restrict_write_notifications(list + 14, list + 15); }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word address, const std::uint8_t*, std::size_t n) override {
        require(address == list + 12 && n == 4, "Wrong width or order at the watched slot");
        ++hits;
        s.memory.write<4>(cell, list + 0x500);
    }
};

enum class Mode { regular, redirect, miss, fault };
std::string run(State& s, Mode mode, bool original, bool traced) {
    Memory::ExactBounds bounds(s.memory);
    Redirect observer(s);
    std::vector<std::pair<Word, unsigned>> reads;
    if (traced) s.memory.read_trace = &reads;
    if (mode == Mode::redirect) s.memory.observer = &observer;
    std::string result;
    try {
        if (original) font_cpp_run_original(s, entry);
        else font_cpp_run_rewrite(s, entry);
    } catch (const std::runtime_error& error) {
        result = error.what();
    }
    s.memory.observer = nullptr;
    s.memory.read_trace = nullptr;
    if (traced) require(!reads.empty(), "Scalar cache read control was inactive");
    if (mode == Mode::redirect) require(observer.hits == 1, "Missing write observer");
    return result;
}

// Compare the calling convention and every mapped byte against generated
// code. The scalar C++ control also compares scratch registers on faults.
void check(const State& seed, Mode mode = Mode::regular, bool corrupt = false) {
    auto reference = clone(seed), scalar = clone(seed), actual = clone(seed);
    const auto stop = run(*reference, mode, true, false);
    const auto expected = render;
    if (mode == Mode::fault) {
        require(stop.starts_with("Unmapped data access at "), "Missing reference fault: " + stop);
        ++faults;
    } else if (mode == Mode::miss) require(stop == "Reached glyph renderer", "Wrong miss: " + stop);
    else require(stop.empty() && reference->pc == return_sentinel, "Original failed: " + stop);
    require(run(*scalar, mode, false, true) == stop, "Scalar stop differs");
    require(render == expected, "Scalar renderer arguments");
    require(run(*actual, mode, false, false) == stop, "Cache stop differs");
    require(render == expected, "Cache renderer arguments");
    const Image image(*scalar);
    image.compare(*actual, "Cache");
    if (stop.empty()) {
        require(actual->pc == reference->pc, "Cache return");
        for (Word i = 1; i < 32; ++i)
            if (i != 11 && i != 12)
                require(actual->r<4>(4 * i) == reference->r<4>(4 * i), "Cache r" + std::to_string(i));
    }
    require(actual->memory.mapped_ranges() == reference->memory.mapped_ranges(), "Cache mappings");
    for (auto [at, n] : actual->memory.mapped_ranges())
        require(actual->memory.copy_out(at, n) == reference->memory.copy_out(at, n), "Cache memory " + hex_address(at));
    if (corrupt) {
        actual->memory.write<1>(list + 4, actual->memory.read<1>(list + 4) ^ 1);
        try { image.compare(*actual, "Altered"); }
        catch (const std::runtime_error& error) {
            require(error.what() == "Altered memory mismatch at " + hex_address(list + 4), "Wrong negative control");
            ++controls;
        }
    }
    ++compared;
}

void settings() {
    auto s = initial(0);
    guest::Cpu c(*s);
    c.put16(font + font_record::style, 0xabcd);
    c.put8(font + font_record::size, 9);
    c.put8(font + font_record::size + 1, 0x77);
    using cm::checks::fonts::Settings;
    require(cm::checks::fonts::settings(s->memory, font) == Settings{{0xabcd, 9}, {0xffea, 12}},
            "Active and cached font settings");
    c.put32(font + font_record::cache_count, 0);
    require(cm::checks::fonts::settings(s->memory, font) == Settings{{0xabcd, 9}}, "Uncached font settings");
}

void positions() {
    auto seed = initial(0);
    guest::Cpu c(*seed);
    GlyphList cache(seed->memory, font);
    for (Word i = 0; i < count; ++i) {
        c.set(6, 0xf0123400 | i);
        require(cache.first_candidate(style, size, c.r(6)) == i, "Wrong key or scan stopped early");
        check(*seed, Mode::regular, i == 255);
    }
    // Character matches, size differs. Then only the low five style bits differ.
    c.set(6, 3);
    c.put32(record(0) + glyph_cache::flags, (key ^ 0x100) | 3);
    c.put32(record(1) + glyph_cache::flags, (key ^ 0x10000) | 3);
    check(*seed, Mode::redirect);
    c.put32(record(3) + glyph_cache::flags, 0);
    check(*seed, Mode::miss);
    require(cache.shift_right(255) == list && c.u32(list + 4) == record(0), "Missing bulk shift");
    require(!cache.shift_right(0) && !cache.shift_right(count), "Unbounded shift");
    Effects trace;
    seed->memory.date_observer = &trace;
    require(!cache.first_candidate(style, size, 17) && !cache.shift_right(17), "Observed shortcuts");
    seed->memory.date_observer = nullptr;
    for (Word n : {0u, 1u, count + 1, 0xffffffffu}) {
        c.put32(font + font_record::cache_count, n);
        require(cache.first_candidate(style, size, 17) == 0, "Unexpected prefix for short or corrupt count");
    }
}

void boundaries() {
    // Pointer and key loads permit unaligned data.
    auto unaligned = initial(3);
    guest::Cpu u(*unaligned);
    u.put32(cell, list + 1);
    u.put32(font + font_record::cache_count, 4);
    for (unsigned i = 0; i < 4; ++i) {
        u.put32(list + 1 + i * 4, record(i) + 1);
        u.put32(record(i) + 1 + glyph_cache::flags, key | i);
    }
    check(*unaligned);

    // The first backwards store overwrites the pointer read by the next.
    auto alias = initial(2);
    guest::Cpu c(*alias);
    c.put32(cell, cell - 8);
    c.put32(cell - 8, record(0));
    c.put32(cell - 4, record(1));
    c.put32(cell - 8 + glyph_cache::flags, key | 2);
    require(!GlyphList(alias->memory, font).shift_right(2), "Overlapping pointer cell borrowed");
    check(*alias);
    c.put32(cell, cell - 11);
    require(!GlyphList(alias->memory, font).shift_right(2), "Partial pointer overlap");
    c.put32(cell, cell - 12);
    require(GlyphList(alias->memory, font).shift_right(2) == cell - 12 && c.u32(cell) == cell - 12,
            "Adjacent pointer cell blocked or altered");

    // Each pointer is valid on its own, but the array wraps through zero.
    auto wrap = initial(2);
    wrap->memory.map(0xfffffff8u, 8);
    guest::Cpu w(*wrap);
    w.put32(cell, 0xfffffff8u);
    w.put32(0xfffffff8u, record(0));
    w.put32(0xfffffffcu, record(1));
    check(*wrap, Mode::fault);
    wrap->memory.map(0, 4);
    w.put32(0, record(2));
    check(*wrap);

    // A mismatched character or size never needs to read the flags.
    auto partial = initial(4);
    guest::Cpu p(*partial);
    constexpr Word last = 0x50000000;
    partial->memory.map(last, 2);
    p.put32(list + 8, last - glyph_cache::size);
    p.put16(last, 0x0c03);
    check(*partial);
    p.put16(last, 0x0b04);
    check(*partial);
    p.put16(last, 0x0c04);
    check(*partial, Mode::fault);
}
} // namespace

int main() try {
    native_drawing_boundary_probe = [](State& s, Word pc) {
        if (pc != 0x10750740) return;
        for (unsigned i = 1; i < 32; ++i)
            if (i != 11 && i != 12) render[i] = guest::Cpu(s).r(i);
        throw std::runtime_error("Reached glyph renderer");
    };
    settings();
    positions();
    boundaries();
    require(controls == 1 && faults == 2, "Missing cache controls");
    std::cout << "Glyph cache checks=" << compared << " matching faults=" << faults << " controls=" << controls << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
