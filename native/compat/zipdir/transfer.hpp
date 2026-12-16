#pragma once
#include "member.hpp"
#include "alerts.hpp"
#include "allocator_adapter.hpp"
#include "engine/archive/transfer.hpp"

namespace cm::aot::zipdir {

class Extraction {
    Call& call;
    guest::Cpu& c;
    const Word file, folder, pattern;
    const Word cell, destination;
    Word pool, names = 0, selected_name = 0;

    template <Word Entry> void array(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }

public:
    explicit Extraction(Call& call)
        : call(call), c(call.cpu), file(c.r(3)), folder(c.r(4)), pattern(c.r(5)), cell(c.sp() - 0x170 + 0x38),
          destination(cell + 4) {
        call.save<22>();
        pool = c.toc(slot::strings);
        c.set({{27, pool},
               {6, 0x40000},
               {29, file},
               {30, folder},
               {31, pattern},
               {3, rules::capacity * rules::name_size},
               {24, 0},
               {23, 0}});
        call.save_link();
        c.set(0, 0);
        call.allocate_frame(0x170);
        c.put32(cell, 0);
    }

    bool list() {
        array<0x10775130>(0x1074849c);
        names = c.r(3);
        c.set(22, names);
        call.record(names);
        if (!names) return false;
        c.set({{3, file}, {4, names}});
        call.archive(0x10748300, 0x107484b0);
        c.set(0, Word(std::int8_t(c.r(3))));
        call.record(c.r(0));
        if (!c.r(0)) return false;
        c.set({{25, 0}, {26, 0}});
        return true;
    }
    bool selected(Word index) {
        selected_name = names + index * rules::name_size;
        c.set({{28, selected_name}, {3, pattern}, {4, selected_name}});
        call.archive(0x10748960, 0x107484d0);
        c.set(0, Word(std::int8_t(c.r(3))));
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    bool open_member() {
        c.set({{3, file}, {4, selected_name}, {5, 0}, {6, 0x15}, {7, rules::compressed}});
        call.archive(0x107475b0, 0x107484f0);
        c.compare_logical(0, c.r(3), 0);
        c.put32(cell, c.r(3));
        return c.r(3) != 0;
    }
    bool open_destination() {
        c.set({{5, folder}, {6, selected_name}, {3, destination}, {23, 1}, {4, 0}, {7, 0}});
        call.external(0x10739b40, 0x10748518);
        c.set({{3, destination}, {4, pool + 0x6e}});
        call.external(0x10739de0, 0x10748524);
        c.set(24, c.r(3));
        call.record(c.r(24));
        if (!c.r(24)) return false;
        c.set(28, 0x30000);
        return true;
    }
    Word read() {
        const auto handle = c.u32(cell);
        c.set({{6, handle}, {5, rules::buffer_size}, {4, 1}, {3, handle + Member::out}});
        call.archive(0x10747a80, 0x10748564);
        c.set(5, c.r(3));
        call.record(c.r(5));
        return c.r(5);
    }
    void write(Word count) {
        const auto handle = c.u32(cell);
        c.set({{3, handle + Member::out}, {6, c.r(24)}, {4, 1}, {5, count}});
        call.transfer<false>(0x1074854c);
    }
    void close() {
        c.set(3, c.r(24));
        call.close(0x10748574);
        c.set(3, cell);
        call.archive(0x10747900, 0x1074857c);
    }
    void advance(Word index) {
        c.set({{25, index}, {26, index * rules::name_size}});
        c.compare(0, std::int32_t(index), rules::capacity);
    }
    void release_names() {
        c.set(3, names);
        array<0x10775170>(0x10748594);
    }
    bool failed() {
        c.compare_logical(0, names, 0);
        if (names) {
            c.set(3, names);
            array<0x10775170>(0x107485ac);
        }
        // In an ABI-preserving call the stream is zero on each error
        // path. The original checks it again after freeing the names.
        c.compare_logical(0, c.r(24), 0);
        if (c.r(24)) {
            c.set(3, c.r(24));
            call.close(0x107485bc);
        }
        c.set(0, c.u32(cell));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) {
            c.set(3, cell);
            call.archive(0x10747900, 0x107485d0);
        }
        return false;
    }
};

inline void unpack(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10748460, services);
    Extraction files(call);
    call.finish<22>(0x170, rules::unpack(files));
}

class Packing {
    Call& call;
    guest::Cpu& c;
    const Word file, folder, mask, kind, version;
    const Word cell, path, search;
    Word running, message, pool, stream = 0;

    bool found() {
        const Word success = std::uint8_t(c.r(3)) == 0;
        c.set(0, success);
        call.record(success);
        return success;
    }

public:
    explicit Packing(Call& call)
        : call(call), c(call.cpu), file(c.r(3)), folder(c.r(4)), mask(c.r(5)), kind(c.r(6)), version(c.r(7)),
          cell(c.sp() - 0x4d0 + 0x38), path(c.sp() - 0x4d0 + 0x8c), search(path + 0x100) {
        call.writer(0x107485f4);
        call.save<23>();
        c.set({{26, folder}, {28, version}});
        running = c.toc(slot::running);
        c.set({{29, running}, {25, file}});
        message = c.toc(slot::messages);
        c.set({{30, message}, {27, kind}});
        pool = c.toc(slot::strings);
        c.set({{31, pool}, {4, 0}, {7, 0}});
        call.save_link();
        c.set({{0, mask}, {5, folder}});
        call.allocate_frame(0x4d0);
    }

    bool first() {
        c.set({{6, mask}, {3, path}});
        call.external(0x10739b40, 0x10748638);
        c.set({{3, path}, {4, search}, {5, 0}});
        call.external(0x10739690, 0x10748648);
        if (!found()) return false;
        c.set(24, 0x30000);
        return true;
    }
    bool open_source() {
        c.set({{5, folder}, {3, path}, {6, search}, {4, 0}, {7, 0}});
        call.external(0x10739b40, 0x10748684);
        c.set({{3, path}, {4, pool + 0x26}});
        call.external(0x10739de0, 0x10748690);
        stream = c.r(3);
        c.set(23, stream);
        call.record(stream);
        return stream != 0;
    }
    bool source_failed() {
        alert(call, pool, message, {0x31d, 0x107486b0, 0x6c, 0x44});
        c.set({{0, 0}, {3, 0}});
        c.put8(running, 0);
        return false;
    }
    bool add_member() {
        c.set({{3, file}, {6, kind}, {7, version}, {4, search}, {5, 1}});
        call.archive(0x107475b0, 0x10748708);
        c.compare_logical(0, c.r(3), 0);
        c.put32(cell, c.r(3));
        return c.r(3) != 0;
    }
    bool member_failed() {
        alert(call, pool, message, {0x325, 0x1074872c, 0x4c, 0x3c});
        c.set({{0, 0}, {3, stream}});
        c.put8(running, 0);
        call.close(0x1074876c);
        return false;
    }
    Word read() {
        const auto handle = c.u32(cell);
        c.set({{3, handle + Member::in}, {6, stream}, {5, rules::buffer_size}, {4, 1}});
        call.transfer<true>(0x107487ac);
        c.set(5, c.r(3));
        call.record(c.r(5));
        return c.r(5);
    }
    void write(Word count) {
        const auto handle = c.u32(cell);
        c.set({{6, handle}, {4, 1}, {3, handle + Member::in}, {5, count}});
        call.archive(0x10747cc0, 0x10748790);
    }
    void close() {
        c.set(3, stream);
        call.close(0x107487bc);
        c.set(3, cell);
        call.archive(0x10747900, 0x107487c4);
    }
    bool next() {
        c.set(3, search);
        call.external(0x107397d0, 0x107487cc);
        return found();
    }
    void finish_search() {
        c.set(3, search);
        call.external(0x107156a0, 0x107487ec);
    }
};

inline void pack(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x107485f0, services);
    Packing files(call);
    call.finish<23>(0x4d0, rules::pack(files));
}
} // namespace cm::aot::zipdir
