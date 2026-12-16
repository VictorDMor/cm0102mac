#pragma once
#include "alerts.hpp"
#include "member.hpp"

namespace cm::aot::zipdir {

// The three metadata queries share the same directory allocation, file
// access and validation. Each site retains its own saved registers and
// continuation addresses. Only the kind query normally uses 20 on error.
struct Query {
    Word allocated_at, line;
    unsigned table_register, stream_register;
    Word allocation_failure, other_failure;
};
inline constexpr Query kind_query{0x10748204, 0x250, 29, 30, rules::invalid_kind, rules::invalid_kind};
inline constexpr Query names_query{0x1074832c, 0x282, 27, 28, rules::invalid_kind, 0};
inline constexpr Query size_query{0x10748840, 0x351, 28, 29, 0, 0};

struct Catalog {
    Call& call;
    guest::Cpu& c;
    Word path;
    Directory table{};
    Word failure = 0;

    void release(Word back) {
        c.set(3, table.base);
        call.storage<0x107735a0>(back);
    }

    bool load(Query query) {
        const auto site = query.allocated_at;
        const auto pool = c.r(31);
        call.storage<0x10773520>(site);
        table.base = c.r(3);
        c.set(query.table_register, table.base);
        call.record(table.base);
        if (!table.base) {
            failure = failed_allocation(call, pool, c.r(30), {query.line, site + 0x20}, query.allocation_failure);
            return false;
        }
        c.set({{3, path}, {4, pool + 0x26}});
        call.external(0x10739de0, site + 0x70);
        const auto stream = c.r(3);
        c.set(query.stream_register, stream);
        call.record(stream);
        failure = query.other_failure;
        if (!stream) {
            release(site + 0x80);
            return false;
        }
        c.set({{3, table.base}, {4, stream}});
        call.archive(0x10748ab0, site + 0x94);
        c.set(3, stream);
        call.close(site + 0x9c);
        if (valid_format(c, table.base)) return true;
        release(site + 0xb8);
        return false;
    }

    Word kind() {
        if (!load(kind_query)) return failure;
        c.set(30, c.u8(table.base + Directory::kind));
        release(0x107482d0);
        return c.r(30);
    }

    Word names(Word destination) {
        if (!load(names_query)) return failure;
        c.set({{30, 0}, {28, 0}, {29, 0}});
        // Copy all 1000 names, using the reserved marker in every unused
        // slot. Read the count again after each copy, including padding.
        for (Word i = 0; i < rules::capacity; ++i) {
            const auto n = c.u32(table.base + Directory::members);
            c.set(0, n);
            c.compare(0, std::int32_t(i), std::int32_t(n));
            const bool present = std::int32_t(i) < std::int32_t(n);
            const auto from = present ? table.entry(i) + Directory::name : c.r(31) + 0x64;
            c.set({{3, destination + i * rules::name_size}, {4, from}});
            call.string<0x1077dbf0>(present ? 0x10748418 : 0x10748428);
            c.set({{28, i + 1}, {29, (i + 1) * rules::name_size}, {30, (i + 1) * rules::entry_size}});
            c.compare(0, std::int32_t(i + 1), rules::capacity);
        }
        release(0x10748444);
        return 1;
    }

    Word total(Word pattern) {
        if (!load(size_query)) return failure;
        for (Word i = 0;; ++i) {
            c.set({{29, i}, {30, i * rules::entry_size}});
            c.set(0, c.u32(table.base + Directory::members));
            c.compare(0, std::int32_t(i), std::int32_t(c.r(0)));
            if (std::int32_t(i) >= std::int32_t(c.r(0))) break;
            const auto slot = table.entry(i);
            c.set({{31, table.base + i * rules::entry_size}, {3, pattern}, {4, slot + Directory::name}});
            call.archive(0x10748960, 0x1074891c);
            c.set(0, Word(std::int8_t(c.r(3))));
            call.record(c.r(0));
            if (!c.r(0)) continue;
            c.set(0, c.u32(slot + Directory::length));
            c.set(27, c.r(27) + c.r(0));
        }
        release(0x10748948);
        return c.r(27);
    }
};

inline void archive_kind(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x107481d0, services);
    auto& c = call.cpu;
    c.set(0, c.lr());
    call.spill(31);
    c.set(4, 0x40000);
    c.set(31, c.toc(slot::strings));
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.spill(29);
    call.spill(28);
    c.set({{28, c.r(3)}, {3, rules::directory_size}});
    call.push(0x70);
    c.set(3, Catalog{call, c, c.r(28)}.kind());
    call.restore<28>(0x70);
}

template <bool Listing> inline void query_catalog(State& s, SemanticDependencyDispatch* services) {
    Call call(s, Listing ? 0x10748300 : 0x10748810, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set(30, c.toc(slot::messages));
    const auto path = c.r(3);
    c.set({{5, 0x40000}, {Listing ? 28u : 29u, path}});
    c.set(31, c.toc(slot::strings));
    c.set({{26, c.r(4)}, {3, rules::directory_size}});
    if constexpr (!Listing) c.set(27, 0);
    call.push(0x80);
    Catalog catalog{call, c, path};
    const auto result = Listing ? catalog.names(c.r(26)) : catalog.total(c.r(26));
    call.finish<26>(0x80, result);
}

inline void list_names(State& s, SemanticDependencyDispatch* services) {
    query_catalog<true>(s, services);
}
inline void total_size(State& s, SemanticDependencyDispatch* services) {
    query_catalog<false>(s, services);
}

} // namespace cm::aot::zipdir
