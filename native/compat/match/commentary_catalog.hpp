#pragma once
#include "allocator_adapter.hpp"
#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/catalog.hpp"

namespace cm::aot::match_event::native {
namespace detail {
class CatalogRelease : private EventLayout {
    EventCall& call;
    guest::Cpu& c;

    void dispose(std::uint32_t back) {
        constexpr std::uint32_t entry = 0x10775170;
        constexpr auto index = std::find(allocator_entries.begin(), allocator_entries.end(), entry)
                               - allocator_entries.begin();
        static_assert(index < allocator_entries.size());
        if (c.s.allocator_original || c.s.allocator_entry_original[index] || c.s.allocator_original_resume == entry ||
            c.s.allocator_observer) [[unlikely]]
            return call.external(entry, back);
        call.owned<try_modern_allocator>(entry, back);
    }

public:
    explicit CatalogRelease(EventCall& call) : call(call), c(call.cpu) {}

    bool owns_lines(int row) {
        c.set(25, row);
        c.set(28, offset(row));
        if (row) c.compare(0, row, engine::match::commentary::catalog_size);
        c.set(26, c.r(31) + c.r(28));
        c.set(27, c.r(26) + 8);
        const auto table = c.u32(c.r(27));
        c.set(0, table);
        c.compare_logical(0, table, c.r(30));
        if (table == c.r(30)) return false;
        c.compare_logical(0, table, 0);
        return table != 0;
    }
    int count(int variant) {
        c.set(24, variant);
        c.set(29, line(variant));
        const auto n = c.i16(c.r(26) + 12);
        c.set(0, std::uint32_t(n));
        c.compare(0, variant, n);
        return n;
    }
    void release(int variant, engine::match::commentary::LineText field) {
        const bool playback = field == engine::match::commentary::LineText::playback;
        c.set(3, c.u32(c.r(27)));
        c.set(0, line(variant) + (playback ? 0x104 : 0x108));
        c.set(3, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) dispose(playback ? 0x101feef0 : 0x101fef08);
    }
    void release_table() {
        c.set(3, c.u32(c.r(27)));
        dispose(0x101fef24);
        c.set(0, 0);
        c.put32(c.r(27), 0);
    }
    void reset() {
        constexpr int size = engine::match::commentary::catalog_size;
        c.set(25, size);
        c.set(28, offset(size));
        c.compare(0, size, size);
        c.set(3, 0);
        c.set(0, UINT32_MAX);
        c.put8(c.r(2) - 0x3903, 0);
        c.put8(c.r(2) - 0x390c, 0xff);
    }
};
} // namespace detail

// 0x101fee90 retains its MATCH_ENG hook. The loader and cleanup share
// ownership of the two catalog cells and the loaded language flags.
inline void release_catalog(State& state, SemanticDependencyDispatch* dependencies = nullptr) {
    detail::EventCall call(state, 0x101fee90, dependencies);
    auto& c = call.cpu;
    call.save<24>();
    c.set(30, c.toc(-0x529c));
    c.set(25, 0);
    c.set(31, c.toc(-0x5298));
    c.set(28, 0);
    call.push(0x60);
    detail::CatalogRelease release(call);
    engine::match::commentary::clear_catalog(release);
    call.finish<24>(0x60, 0);
}
} // namespace cm::aot::match_event::native
