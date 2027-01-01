#pragma once
#include "year_award_adapter.hpp"
#include "award_base_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "award_shortlist_adapter.hpp"
#include "compat/runtime/archive_read_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::year_award {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;
using Port = SemanticDependencyDispatch;
using Call = compat::NativeCall;

struct Award {
    static constexpr Word shortlist = 0x24, head = 0x28, tail = 0x2c, shortlistBytes = 72;
};

// Each shortlist belongs to the award. The caller supplies its
// configuration even during restore, when only the contents are saved.
struct Lifetime : Call {
    using Call::Call;
    Cpu& c = cpu;

    template<Word Entry> void storage(Word back) {
        auto& s = c.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }

    template<unsigned Saved> void allocate(Word config, Word file, Word back) {
        c.set(3, Award::shortlistBytes);
        storage<0x10773520>(back);
        c.set(Saved, c.r(3));
        record(c.r(3));
        if (c.r(3)) {
            c.set({{4, config}, {5, file}});
            owned<try_modern_award_shortlist>(0x10437cc0, back + 20);
        }
    }

    Word receiver() const { return c.u32(c.sp() + 0x68); }
    void construct() {
        save<32>();
        for (unsigned i : {31, 30, 29, 28}) spill(i);
        c.set(28, c.r(10));
        push(0x50);
        const auto sp = c.sp();
        c.put32(sp + 0x68, c.r(3));
        c.set(30, c.u32(sp + 0x90));
        c.set(31, c.u32(sp + 0x88));
        c.set(29, c.u8(sp + 0x8f));
        c.set({{10, c.r(30)}, {0, c.u8(sp + 0x97)}});
        c.put32(sp + 0x38, c.r(0));
        c.set(3, receiver());
        owned<try_modern_award_base>(0x10435ba0, 0x1044cb14);

        c.set({{6, c.toc(-0x61a8)}, {5, 0}, {3, receiver()}, {4, Word(-1)}, {0, 1}});
        c.compare_logical(0, c.r(30), 0);
        c.put32(c.r(3), c.r(6));
        c.put32(receiver() + Award::shortlist, 0);
        c.put8(receiver() + 0x20, c.r(28));
        c.put8(receiver() + 0x21, c.r(29));
        c.put32(receiver() + Award::head, Word(-1));
        c.put32(receiver() + Award::tail, Word(-1));
        c.put8(receiver() + 4, 1);
        if (c.r(30)) {
            c.set({{3, receiver()}, {4, c.r(31)}, {5, c.r(30)}});
            owned<try_modern_year_award>(0x1044cc60, 0x1044cb74);
            c.set(0, Word(std::int8_t(c.r(3))));
            record(c.r(0));
            if (c.r(0)) return restore<28>(0x50, receiver());
        }
        // A failed read falls through to a fresh shortlist, without
        // resetting either history offset already read from the file.
        c.compare_logical(0, c.r(31), 0);
        if (c.r(31)) {
            allocate<28>(c.r(31), 0, 0x1044cb94);
            c.put32(receiver() + Award::shortlist, c.r(28));
        }
        restore<28>(0x50, receiver());
    }

    void destroy() {
        const auto object = c.r(3);
        save<32>();
        spill(31);
        c.set(31, c.r(4));
        spill(30);
        c.set(30, object);
        record(object);
        push(0x40);
        if (object) {
            c.set(0, c.toc(-0x61a8));
            c.put32(object, c.r(0));
            c.set(3, c.u32(object + Award::shortlist));
            c.compare_logical(0, c.r(3), 0);
            if (c.r(3)) {
                c.set(4, 1);
                owned<try_modern_award_shortlist>(0x10437e40, 0x1044cc1c);
            }
            c.set({{3, object}, {4, 0}});
            owned<try_modern_award_base>(0x10435c00, 0x1044cc28);
            const auto deletion = std::int16_t(c.r(31));
            c.set(0, Word(deletion));
            record(c.r(0));
            if (deletion > 0) {
                c.set(3, object);
                storage<0x107735a0>(0x1044cc38);
            }
        }
        restore<30>(0x40, object);
    }
};

inline void construct(State& s, Port* port) { Lifetime(s, 0x1044cad0, port).construct(); }
inline void destroy(State& s, Port* port) { Lifetime(s, 0x1044cbe0, port).destroy(); }

struct Archive : Lifetime {
    using Lifetime::Lifetime;
    const Word object = c.r(3);

    bool transfer(Word target, Word back) {
        owned<try_modern_zipdir>(target, back);
        c.compare(0, Int(c.r(3)), 1);
        return c.r(3) == 1;
    }
    void failed(compat::AlertSite site, compat::ReadAlertText text) {
        compat::archive_read_alert(*this, site, text);
        finish<24>(0xd0, 0);
    }
    void read() {
        save<24>();
        c.set({{27, c.r(5)}, {25, object}, {26, c.r(4)}});
        c.set({{28, c.toc(-0x79e0)}, {29, c.toc(-0x79dc)}, {6, c.r(27)}, {30, c.toc(-0x7ba8)},
               {3, object + Award::head}, {31, c.toc(-0x49e8)}, {4, 4}, {5, 1}});
        push(0xd0);
        if (!transfer(0x10747a80, 0x1044cca0))
            return failed({112, 0x90, 0x48, 0x1044ccc0}, {15, 0x21, 0x59, 0x69});
        c.set({{6, c.r(27)}, {3, object + Award::tail}, {4, 4}, {5, 1}});
        if (!transfer(0x10747a80, 0x1044cd2c))
            return failed({119, 0x70, 0x40, 0x1044cd4c}, {15, 0x114, 0x59, 0x69});
        c.compare_logical(0, c.r(26), 0);
        if (c.r(26)) {
            allocate<24>(c.r(26), c.r(27), 0x1044cdb4);
            c.put32(object + Award::shortlist, c.r(24));
            c.set(0, c.u32(object + Award::shortlist));
            c.compare_logical(0, c.r(0), 0);
            if (!c.r(0)) return failed({129, 0x50, 0x38, 0x1044cdf0}, {15, 0x14b, 0x188, 0x1a0});
        }
        finish<24>(0xd0, 1);
    }

    void writeError(compat::AlertSite site) {
        compat::source_alert(*this, c.r(31), c.r(30), site, {0, 0x2b0, 0x2bd});
        c.set(0, 0);
        c.put8(c.r(29), 0);
    }
    void write() {
        save<27>();
        c.set({{28, c.r(4)}, {27, object}});
        c.set({{29, c.toc(-0x7bac)}, {6, c.r(28)}, {30, c.toc(-0x7ba8)}, {3, object + Award::head},
               {31, c.toc(-0x49e8)}, {4, 4}, {5, 1}});
        push(0xa0);
        if (!transfer(0x10747cc0, 0x1044ce98)) {
            writeError({148, 0x68, 0x40, 0x1044ceb8});
        } else {
            c.set({{6, c.r(28)}, {3, object + Award::tail}, {4, 4}, {5, 1}});
            if (!transfer(0x10747cc0, 0x1044cf08)) {
                writeError({155, 0x48, 0x38, 0x1044cf28});
            } else {
                c.set(3, c.u32(object + Award::shortlist));
                c.compare_logical(0, c.r(3), 0);
                if (c.r(3)) {
                    c.set(4, c.r(28));
                    owned<try_modern_award_shortlist>(0x104380c0, 0x1044cf78);
                }
            }
        }
        finish<27>(0xa0, c.r(3));
    }
};

inline void load(State& s, Port* port) { Archive(s, 0x1044cc60, port).read(); }
inline void save(State& s, Port* port) { Archive(s, 0x1044ce60, port).write(); }

inline void readHistory(State& s, Port* port) {
    Call f(s, 0x1044d210, port);
    auto& c = f.cpu;
    f.save<32>();
    c.set(5, c.toc(-0x7bb4));
    f.save_link();
    c.set(6, c.r(3));
    f.allocate_frame(0x40);
    c.set(4, c.u32(c.r(6) + Award::head));
    c.set(3, c.u32(c.r(5)));
    c.set(5, c.u32(c.r(6) + Award::tail));
    f.owned<try_modern_award_manager>(0x10437130, 0x1044d234);
    f.restore<32>(0x40);
}

// The virtual method at offset 0x10 is a bare return, preserving all arguments.
inline void emptyMethod(State& s, Port* port) {
    Call f(s, 0x1044e210, port);
    f.cpu.finish();
}
} // namespace cm::aot::year_award
