#pragma once
#include "transfer.hpp"
#include "compat/record_list/layout.hpp"

namespace cm::aot::file_llist {
struct Writer : Transfer {
    Word head, tail, payload;
    Writer(State& s, SemanticDependencyDispatch* port, Word entry)
        : Transfer(s, port, entry), head(cpu.r(4)), tail(cpu.r(5)), payload(cpu.r(6)) {}

    Word link() const { return cpu.sp() + 0x3c; }
    Word offset() const { return cpu.sp() + 0x38; }
    void fail(Failure error, Word closeBack = 0) {
        report(error);
        if (closeBack) close(closeBack);
    }
    // Reuse the successor at the old tail, or append a new record and
    // patch the previous link. Single writes keep a reused successor's
    // link intact. Batch writes explicitly terminate it.
    template<bool batch> bool extend(Word row) {
        if (!position(cpu.u32(tail), batch ? 0x10749ab8 : 0x10749150)) {
            // This particular error path leaves the stream open.
            fail(batch ? Failure{0x10749ac0, 0x198, 0x78, 0x323, 0x1a3}
                       : Failure{0x10749158, 0x170, 0x70, 0x323, 0xa8});
            return false;
        }
        seek(file.width(cpu), 1, batch ? 0x10749b3c : 0x107491d4);
        if (!read(link(), 4, batch ? 0x10749b50 : 0x107491e8)) {
            fail(batch ? Failure{0x10749b58, 0x178, 0x70, 0x357, 0x1ac, Notice::read}
                       : Failure{0x107491f0, 0x150, 0x68, 0x357, 0xb1, Notice::read},
                 batch ? 0x10749bc8 : 0x10749260);
            return false;
        }
        const Word next = cpu.u32(link());
        cpu.set(4, next);
        cpu.compare(0, std::int32_t(next), -1);
        if (next != absent) {
            if (!position(next, batch ? 0x10749be8 : 0x1074927c)) {
                fail(batch ? Failure{0x10749bf0, 0x158, 0x68, 0x38b, 0x1b7}
                           : Failure{0x10749284, 0x130, 0x60, 0x38b, 0xbc},
                     batch ? 0x10749c60 : 0x107492f4);
                return false;
            }
            if (!write(row, file.width(cpu), batch ? 0x10749c7c : 0x1074930c)) {
                fail(batch ? Failure{0x10749c84, 0x138, 0x60, 0x3c2, 0x1bf}
                           : Failure{0x10749314, 0x110, 0x58, 0x3c2, 0xc4},
                     batch ? 0x10749cf4 : 0x10749384);
                return false;
            }
            const auto used = cpu.u32(link());
            if constexpr (!batch) cpu.set(3, used);
            cpu.put32(tail, used);
            cpu.put32(link(), absent);
            if constexpr (batch) {
                if (!write(link(), 4, 0x10749d1c)) {
                    fail({0x10749d24, 0x118, 0x58, 0x3f0, 0x1cb}, 0x10749d94);
                    return false;
                }
            }
            return true;
        }
        seek(0, 2, batch ? 0x10749da8 : 0x107493ac);
        cpu.put32(offset(), tell(batch ? 0x10749db0 : 0x107493b4));
        cpu.put32(link(), absent);
        if (!write(row, file.width(cpu), batch ? 0x10749dd0 : 0x107493d4)) {
            fail(batch ? Failure{0x10749dd8, 0xf8, 0x50, 0x3c2, 0x1dc}
                       : Failure{0x107493dc, 0xf0, 0x50, 0x3c2, 0xdb},
                 batch ? 0x10749e48 : 0x1074944c);
            return false;
        }
        if (!write(link(), 4, batch ? 0x10749e64 : 0x10749464)) {
            fail(batch ? Failure{0x10749e6c, 0xd8, 0x48, 0x3f0, 0x1e3}
                       : Failure{0x1074946c, 0xd0, 0x48, 0x3f0, 0xe2},
                 batch ? 0x10749edc : 0x107494dc);
            return false;
        }
        const Word oldTail = cpu.u32(tail);
        seek(oldTail + file.width(cpu), 0, batch ? 0x10749ef8 : 0x107494f8);
        if (!write(offset(), 4, batch ? 0x10749f0c : 0x1074950c)) {
            fail(batch ? Failure{0x10749f14, 0xb8, 0x40, 0x425, 0x1ed}
                       : Failure{0x10749514, 0xb0, 0x40, 0x425, 0xec},
                 batch ? 0x10749f84 : 0x10749584);
            return false;
        }
        cpu.put32(tail, cpu.u32(offset()));
        return true;
    }

    enum class Start { fresh, reuseHead, followTail };
    Start start(unsigned firstReg) {
        const Word first = cpu.u32(head);
        cpu.set(firstReg, first);
        cpu.compare(0, std::int32_t(first), -1);
        const Word last = cpu.u32(tail);
        cpu.compare(0, std::int32_t(last), -1);
        if (last != absent) return Start::followTail;
        return first == absent ? Start::fresh : Start::reuseHead;
    }
    void single() {
        switch (start(4)) {
        case Start::fresh:
            if (!open(0x22, 0x10748d34, 27)) return fail({0x10748d3c, 0x250, 0xa8, 0x37, 0x58, Notice::read});
            seek(0, 2, 0x10748db4);
            cpu.put32(tail, tell(0x10748dbc));
            cpu.put32(head, cpu.r(3));
            if (!write(payload, file.width(cpu), 0x10748dd8))
                return fail({0x10748de0, 0x230, 0xa0, 0x133, 0x65}, 0x10748e50);
            cpu.put32(link(), absent);
            if (!write(link(), 4, 0x10748e70))
                return fail({0x10748e78, 0x210, 0x98, 0x265, 0x6e}, 0x10748ee8);
            return close(0x10748ef4);
        case Start::reuseHead:
            if (!open(0x297, 0x10748f18, 27)) return fail({0x10748f20, 0x1f0, 0x90, 0x29b, 0x7f});
            if (!position(cpu.u32(head), 0x10748f98))
                return fail({0x10748fa0, 0x1d0, 0x88, 0x2c5, 0x86}, 0x10749010);
            if (!write(payload, file.width(cpu), 0x10749028))
                return fail({0x10749030, 0x1b0, 0x80, 0x2f8, 0x8e}, 0x107490a0);
            cpu.put32(tail, cpu.u32(head));
            return close(0x107490b4);
        case Start::followTail:
            if (!open(0x297, 0x107490d0, 27)) return fail({0x107490d8, 0x190, 0x78, 0x29b, 0xa1});
            if (extend<false>(payload)) close(0x10749598);
            return;
        }
    }

    Word take(Word back) {
        cpu.set(3, payload);
        external(0x10738e00, back);
        cpu.set(23, cpu.r(3));
        return cpu.r(3);
    }
    void batch() {
        const record_list::List list{payload};
        cpu.put32(list.current(), cpu.u32(list.first()));
        cpu.set(3, payload);
        external(0x10738e00, 0x107495f0);
        cpu.compare_logical(0, cpu.r(3), 0);
        if (!cpu.r(3)) return;
        cpu.put32(list.current(), cpu.u32(list.first()));
        switch (start(3)) {
        case Start::fresh: {
            if (!open(0x22, 0x10749624, 22)) return fail({0x1074962c, 0x278, 0xb0, 0x37, 0x132});
            seek(0, 2, 0x107496a4);
            cpu.put32(head, tell(0x107496ac));
            auto row = take(0x107496b8);
            for (;;) {
                cpu.compare_logical(0, row, 0);
                if (!row) break;
                cpu.put32(tail, tell(0x107496cc));
                if (!write(row, file.width(cpu), 0x107496e4))
                    return fail({0x107496ec, 0x258, 0xa8, 0x133, 0x146}, 0x1074975c);
                row = take(0x10749768);
                record(row);
                cpu.put32(link(), row ? tell(0x10749778) + 4 : absent);
                if (!write(link(), 4, 0x1074979c))
                    return fail({0x107497a4, 0x238, 0xa0, 0x265, 0x15d}, 0x10749814);
            }
            return close(0x10749828);
        }
        case Start::reuseHead: {
            if (!open(0x297, 0x1074984c, 22)) return fail({0x10749854, 0x218, 0x98, 0x29b, 0x16f});
            if (!position(cpu.u32(head), 0x107498cc))
                return fail({0x107498d4, 0x1f8, 0x90, 0x2c5, 0x176}, 0x10749944);
            const auto row = take(0x10749950);
            if (!write(row, file.width(cpu), 0x10749964))
                return fail({0x1074996c, 0x1d8, 0x88, 0x2f8, 0x181}, 0x107499dc);
            cpu.put32(tail, cpu.u32(head));
            close(0x107499f0);
            // The first row is removed from the caller's list. Recursion
            // starts a new traversal using the newly published tail.
            cpu.set({{3, payload}, {4, row}});
            external(0x10738e60, 0x107499fc);
            cpu.set({{3, file.address}, {4, head}, {5, tail}, {6, payload}});
            return owned<try_modern_file_llist>(0x107495b0, 0x10749a10);
        }
        case Start::followTail:
            if (!open(0x297, 0x10749a2c, 27)) return fail({0x10749a34, 0x1b8, 0x80, 0x29b, 0x199});
            for (;;) {
                const auto row = take(0x10749f9c);
                record(row);
                if (!row) break;
                if (!extend<true>(row)) return;
            }
            return close(0x10749fac);
        }
    }

    template<bool multiple> void run() {
        constexpr unsigned first = multiple ? 22 : 23;
        constexpr Word bytes = multiple ? 0x2c0 : 0x2a0;
        save<first>();
        diagnostics(false);
        cpu.set({{multiple ? 27u : 23u, head}, {24, file.address}, {25, tail}, {26, payload}});
        push(bytes);
        if constexpr (multiple) batch();
        else single();
        finish<first>(bytes, cpu.r(3));
    }
};

inline void writeOne(State& s, SemanticDependencyDispatch* port) {
    Writer(s, port, 0x10748ce0).run<false>();
}
inline void writeList(State& s, SemanticDependencyDispatch* port) {
    Writer(s, port, 0x107495b0).run<true>();
}
} // namespace cm::aot::file_llist
