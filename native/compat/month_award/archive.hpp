#pragma once
#include "calendar.hpp"
#include "compat/runtime/archive_read_alert.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::month_award {
// All twelve month slots are transferred, including inactive rows. The
// signed count follows the rows and does not determine the archive size.
struct Archive : Call {
    using Call::Call;
    Cpu& c = cpu;
    const Word object = c.r(3), stream = c.r(4);

    bool transfer(Word target, Word back, int count) {
        owned<try_modern_zipdir>(target, back);
        c.compare(0, Int(c.r(3)), count);
        return Int(c.r(3)) == count;
    }

    void read() {
        save<26>();
        c.set({{27, stream}, {26, object}});
        c.set({{28, c.toc(-0x79e0)}, {6, stream}, {29, c.toc(-0x79dc)}});
        c.set({{3, object + Award::first}, {30, c.toc(-0x7ba8)}, {4, Award::stride},
               {31, c.toc(-0x4a38)}, {5, Award::slots}});
        push(0xa0);
        if (!transfer(0x10747a80, 0x10442b1c, Award::slots)) {
            compat::archive_read_alert(*this, {110, 0x68, 0x40, 0x10442b3c}, {0x10, 0x22, 0x55, 0x65});
            return finish<26>(0xa0, 0);
        }
        c.set({{6, stream}, {3, object + Award::count}, {4, 1}, {5, 1}});
        if (!transfer(0x10747a80, 0x10442ba8, 1)) {
            compat::archive_read_alert(*this, {117, 0x48, 0x38, 0x10442bc8}, {0x10, 0x110, 0x55, 0x65});
            return finish<26>(0xa0, 0);
        }
        finish<26>(0xa0, 1);
    }

    void failed(compat::AlertSite site) {
        compat::source_alert(*this, c.r(31), c.r(30), site, {0, 0x148, 0x155});
        c.set(0, 0);
        c.put8(c.r(29), 0);
    }

    void write() {
        save<27>();
        c.set({{28, stream}, {27, object}});
        c.set({{29, c.toc(-0x7bac)}, {6, stream}});
        c.set({{30, c.toc(-0x7ba8)}, {3, object + Award::first}, {31, c.toc(-0x4a38)},
               {4, Award::stride}, {5, Award::slots}});
        push(0xa0);
        if (!transfer(0x10747cc0, 0x10442c78, Award::slots)) {
            failed({135, 0x68, 0x40, 0x10442c98});
        } else {
            c.set({{6, stream}, {3, object + Award::count}, {4, 1}, {5, 1}});
            if (!transfer(0x10747cc0, 0x10442ce8, 1)) failed({142, 0x48, 0x38, 0x10442d08});
        }
        finish<27>(0xa0, c.r(3));
    }
};

inline void load(State& s, Port* port) { Archive(s, 0x10442ae0, port).read(); }
inline void save(State& s, Port* port) { Archive(s, 0x10442c40, port).write(); }
} // namespace cm::aot::month_award
