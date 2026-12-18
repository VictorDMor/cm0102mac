#pragma once
#include "call.hpp"

namespace cm::aot::linked_text {
namespace content {
// The running flag and error buffer here are the addresses from entry.
// The renderer, in contrast, reloads its globals between diagnostics.
struct Errors {
    Word flag, message, pool;
    template <unsigned First, Word Bytes> void reject(Call& call, compat::AlertSite site) const {
        compat::source_alert(call, pool, message, site, {0, 0xe, 0x1b});
        call.cpu.set({{0, 0}, {3, 0}});
        call.cpu.put8(flag, 0);
        call.finish<First>(Bytes, 0);
    }
};

inline bool allocate_text(Call& call, Document document, Word back) {
    auto& c = call.cpu;
    call.storage<0x107735f0>(back);
    c.put32(document.text(), c.r(3));
    c.set(3, c.u32(document.text()));
    return call.present(c.r(3));
}
} // namespace content

inline void assign(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::assign, services);
    auto& c = call.cpu;
    const Document document{c.r(3)};
    const Word value = c.r(4);
    call.save<27>();
    c.set(28, value);
    call.record(value);
    c.set(29, c.toc(slot::running));
    c.set(30, c.toc(slot::message));
    c.set(27, document.at);
    c.set(31, c.toc(slot::text));
    call.push(0xa0);
    const content::Errors errors{c.r(29), c.r(30), c.r(31)};
    if (!value) return errors.reject<27, 0xa0>(call, {139, 0x68, 0x40, 0x1074b870});

    c.set(3, c.u32(document.text()));
    if (call.present(c.r(3))) call.storage<0x10773610>(0x1074b8c0);
    c.set(3, value);
    call.string<0x1077dbd0>(0x1074b8c8);
    c.set(0, c.r(3) + 1);
    c.set(3, c.r(0));
    if (!content::allocate_text(call, document, 0x1074b8d4))
        return errors.reject<27, 0xa0>(call, {151, 0x48, 0x38, 0x1074b8fc});
    c.set(4, value);
    call.string<0x1077dbf0>(0x1074b944);
    call.finish<27>(0xa0, 1);
}

inline void append(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::append, services);
    auto& c = call.cpu;
    const Document document{c.r(3)};
    const Word suffix = c.r(4);
    call.save<25>();
    c.set(26, suffix);
    call.record(suffix);
    c.set(28, c.toc(slot::running));
    c.set(29, c.toc(slot::message));
    c.set(25, document.at);
    c.set(30, c.toc(slot::text));
    call.push(0xb0);
    const content::Errors errors{c.r(28), c.r(29), c.r(30)};
    if (!suffix) return errors.reject<25, 0xb0>(call, {177, 0x68, 0x40, 0x1074b9a0});

    const Word original = c.u32(document.text());
    c.set(27, original);
    if (!call.present(original)) {
        call.text(entry::assign, 0x1074ba9c);
        return call.finish<25>(0xb0, c.r(3));
    }
    // Keep the old string alive through formatting. A failed allocation
    // still publishes the null pointer and never frees the old string.
    c.set(3, suffix);
    call.string<0x1077dbd0>(0x1074b9f4);
    c.set({{31, c.r(3)}, {3, original}});
    call.string<0x1077dbd0>(0x1074ba00);
    c.set(0, c.r(3) + c.r(31) + 1);
    c.set(3, c.r(0));
    if (!content::allocate_text(call, document, 0x1074ba10))
        return errors.reject<25, 0xb0>(call, {192, 0x48, 0x38, 0x1074ba38});
    c.set({{5, original}, {6, suffix}, {4, errors.pool + 0x21}});
    call.format(0x1074ba88);
    c.set(3, original);
    call.storage<0x10773610>(0x1074ba90);
    call.finish<25>(0xb0, 1);
}

namespace content {
inline bool ensure_list(Call& call, Document document) {
    auto& c = call.cpu;
    c.set(0, c.u32(document.links()));
    if (call.present(c.r(0))) return true;
    c.set(3, record_list::List::bytes);
    call.storage<0x10773520>(0x1074bbb8);
    c.set(24, c.r(3));
    call.record(c.r(24));
    if (c.r(24)) call.lifetime(0x10738c00, 0x1074bbc4);
    c.put32(document.links(), c.r(24));
    c.set(0, c.u32(document.links()));
    return call.present(c.r(0));
}

inline bool matches(Call& call, Link row, Destination target) {
    auto& c = call.cpu;
    c.set(0, c.u32(row.kind()));
    c.compare(0, std::int32_t(c.r(0)), std::int32_t(target.kind));
    if (c.r(0) != target.kind) return false;
    c.set(0, c.u32(row.id()));
    c.compare_logical(0, c.r(0), target.id);
    return c.r(0) == target.id;
}
} // namespace content

inline void add_link(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::add_link, services);
    auto& c = call.cpu;
    const Document document{c.r(3)};
    const Word label = c.r(4);
    const Destination target{c.r(5), c.r(6)};
    call.save<24>();
    c.set(26, label);
    call.record(label);
    c.set(29, c.toc(slot::running));
    c.set(30, c.toc(slot::message));
    c.set(25, document.at);
    c.set(31, c.toc(slot::text));
    c.set({{27, target.kind}, {28, target.id}});
    call.push(0x1a0);
    const content::Errors errors{c.r(29), c.r(30), c.r(31)};
    if (!label) return errors.reject<24, 0x1a0>(call, {227, 0x90, 0x48, 0x1074baf8});
    c.set(3, label);
    call.string<0x1077dbd0>(0x1074bb40);
    c.set(0, c.r(3) + 1);
    c.compare_logical(0, c.r(0), rules::label_bytes);
    if (!rules::fits_label(c.r(3))) return errors.reject<24, 0x1a0>(call, {235, 0x70, 0x40, 0x1074bb64});
    if (!content::ensure_list(call, document))
        return errors.reject<24, 0x1a0>(call, {247, 0x50, 0x38, 0x1074bbec});

    // The first matching label settles the result. A different destination
    // is a conflict even when a later row would agree.
    c.set(3, c.u32(document.links()));
    call.rewind({c.r(3)});
    while (const Link row{call.next(document, 29, 0x1074bc80)}) {
        c.set({{3, row.at}, {4, label}});
        call.string<0x1077dc90>(0x1074bc48);
        c.compare(0, std::int32_t(c.r(3)), 0);
        if (!c.r(3)) return call.finish<24>(0x1a0, content::matches(call, row, target));
    }

    // RECORD_LIST copies all 208 bytes. Keep the original bytes after
    // the terminator, including whatever the preceding calls spilled.
    const Link row{c.sp() + 0xb0};
    c.set({{4, label}, {3, row.at}});
    call.string<0x1077dbf0>(0x1074bc94);
    c.put32(row.kind(), target.kind);
    c.set({{4, row.at}, {5, Link::bytes}});
    c.put32(row.id(), target.id);
    c.set(3, c.u32(document.links()));
    call.list(0x10738d10, 0x1074bcac);
    call.finish<24>(0x1a0, 1);
}
} // namespace cm::aot::linked_text
