#pragma once
#include "history.hpp"
#include "localization_format_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::month_ratings {
struct Archive : Call {
    using Call::Call;
    const Word stream = c.r(4);

    static constexpr Word readMember = 0x10747a80, writeMember = 0x10747cc0;
    bool transfer(Word target, Word back, bool block = false) {
        owned<try_modern_zipdir>(target, back);
        if (!block) {
            c.compare(0, Int(c.r(3)), 1);
            return c.r(3) == 1;
        }
        const auto n = history.count();
        c.set(0, n);
        c.compare(0, Int(n), Int(c.r(3)));
        return n == c.r(3);
    }

    // Read errors use localized file or allocation diagnostics. They leave
    // the running flag alone, even after a partially populated history.
    void readError(compat::AlertSite site, Word detail, bool allocation = false) {
        const Word source = c.r(31), back = site.split_return;
        c.set({{3, source}, {4, 0}, {5, 0}, {6, c.sp() + site.name}, {7, c.sp() + site.extension}});
        owned<try_modern_assertion>(0x10739890, back);
        external(0x10768810, back + 4);
        c.set({{5, c.r(3)}, {3, c.r(30)}, {4, source + 0x12}, {6, c.sp() + site.name},
               {7, c.sp() + site.extension}, {9, source + detail}, {8, site.line}});
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back + 0x24, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        c.set({{3, c.r(29)}, {4, source + (allocation ? 0x15d : 0x64)}});
        owned<try_modern_localization_format>(0x10727890, back + 0x30);
        c.set({{3, c.r(28)}, {5, c.r(30)}, {4, source + (allocation ? 0x175 : 0x74)}});
        owned<try_modern_localization_format>(0x10727890, back + 0x40);
        c.set({{3, c.r(29)}, {4, c.r(28)}, {5, 0}});
        external(0x10769b60, back + 0x50);
        finish<26>(0x120, 0);
    }

    void read() {
        save<26>();
        c.set({{27, stream}, {26, history.base}, {28, c.toc(-0x79e0)}, {6, stream}, {29, c.toc(-0x79dc)}});
        c.set({{3, history.base + 4}, {30, c.toc(-0x7ba8)}, {4, 4}, {31, c.toc(-0x4a30)}, {5, 1}});
        push(0x120);
        if (!transfer(readMember, 0x1044394c)) return readError({86, 0xe0, 0x58, 0x1044396c}, 0x24);
        const auto n = history.count();
        c.set(0, n);
        c.compare(0, Int(n), 0);
        if (n) {
            history.capacity(n);
            const auto capacity = history.capacity();
            c.set({{0, capacity}, {3, capacity * History::stride}});
            history.rows(heap<0x10775130>(0x104439e0));
            c.set(3, history.rows());
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) return readError({98, 0xc0, 0x50, 0x10443a08}, 0x11f, true);
            c.set({{5, history.count()}, {6, stream}, {4, History::stride}});
            if (!transfer(readMember, 0x10443a70, true)) return readError({105, 0xa0, 0x48, 0x10443a94}, 0x285);
        }
        c.set({{6, stream}, {3, history.base + 12}, {4, 1}, {5, 1}});
        if (!transfer(readMember, 0x10443b00)) return readError({113, 0x80, 0x40, 0x10443b20}, 0x2bb);
        c.set({{6, stream}, {3, history.base + 14}, {4, 2}, {5, 1}});
        if (!transfer(readMember, 0x10443b8c)) return readError({120, 0x60, 0x38, 0x10443bac}, 0x2f7);
        finish<26>(0x120, 1);
    }

    void writeError(compat::AlertSite site) {
        compat::source_alert(*this, c.r(31), c.r(30), site, {0, 0x332, 0x33f});
        c.set(0, 0);
        c.put8(c.r(29), 0);
        finish<27>(0xf0, c.r(3));
    }

    void write() {
        save<27>();
        c.set({{28, stream}, {27, history.base}, {29, c.toc(-0x7bac)}, {6, stream}});
        c.set({{30, c.toc(-0x7ba8)}, {3, history.base + 4}, {31, c.toc(-0x4a30)}, {4, 4}, {5, 1}});
        push(0xf0);
        if (!transfer(writeMember, 0x10443c58)) return writeError({138, 0xb8, 0x50, 0x10443c78});
        const auto n = history.count();
        c.set(5, n);
        c.compare(0, Int(n), 0);
        if (n) {
            c.set({{3, history.rows()}, {6, stream}, {4, History::stride}});
            if (!transfer(writeMember, 0x10443cd0, true)) return writeError({147, 0x98, 0x48, 0x10443cf4});
        }
        c.set({{6, stream}, {3, history.base + 12}, {4, 1}, {5, 1}});
        if (!transfer(writeMember, 0x10443d44)) return writeError({155, 0x78, 0x40, 0x10443d64});
        c.set({{6, stream}, {3, history.base + 14}, {4, 2}, {5, 1}});
        if (!transfer(writeMember, 0x10443db4)) return writeError({162, 0x58, 0x38, 0x10443dd4});
        finish<27>(0xf0, c.r(3));
    }
};

inline void load(State& s, Port* port) { Archive(s, 0x10443910, port).read(); }
inline void save(State& s, Port* port) { Archive(s, 0x10443c20, port).write(); }
} // namespace cm::aot::month_ratings
