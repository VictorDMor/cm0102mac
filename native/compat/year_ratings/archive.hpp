#pragma once
#include "history.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::year_ratings {
struct Archive : Call {
    using Call::Call;
    const Word stream = c.r(4);

    void begin(Word frame) {
        save<27>();
        c.set({{28, stream}, {27, history.base}, {29, c.toc(-0x7bac)}, {6, stream}});
        c.set({{30, c.toc(-0x7ba8)}, {3, history.base + 4}, {31, c.toc(-0x49c4)}, {4, 4}, {5, 1}});
        push(frame);
    }

    void failure(compat::AlertSite site, bool reading) {
        warn(site);
        c.set(0, 0);
        if (reading) c.set(3, 0);
        c.put8(c.r(29), 0);
    }

    bool count(bool writing) {
        owned<try_modern_zipdir>(writing ? 0x10747cc0 : 0x10747a80, writing ? 0x1044e4b8 : 0x1044e308);
        c.compare(0, Int(c.r(3)), 1);
        return c.r(3) == 1;
    }

    bool rows(bool writing) {
        c.set({{6, stream}, {4, History::stride}});
        owned<try_modern_zipdir>(writing ? 0x10747cc0 : 0x10747a80, writing ? 0x1044e530 : 0x1044e3fc);
        const auto requested = history.count();
        c.set(0, requested);
        c.compare(0, Int(requested), Int(c.r(3)));
        return requested == c.r(3);
    }

    void read() {
        begin(0xd0);
        if (!count(false)) {
            failure({96, 0x90, 0x48, 0x1044e328}, true);
        } else {
            const auto n = history.count();
            c.compare(0, Int(n), 0);
            if (n) {
                history.capacity(n);
                const auto capacity = history.capacity();
                c.set({{0, capacity}, {3, capacity * History::stride}});
                history.rows(heap<0x10775130>(0x1044e384));
                c.set(3, history.rows());
                c.compare_logical(0, c.r(3), 0);
                if (!c.r(3)) {
                    failure({108, 0x70, 0x40, 0x1044e3ac}, true);
                    return finish<27>(0xd0, 0);
                }
                c.set(5, history.count());
                if (!rows(false)) {
                    failure({115, 0x50, 0x38, 0x1044e420}, true);
                    return finish<27>(0xd0, 0);
                }
            }
            c.set(3, 1);
        }
        finish<27>(0xd0, c.r(3));
    }

    void write() {
        begin(0xa0);
        if (!count(true)) {
            failure({134, 0x68, 0x40, 0x1044e4d8}, false);
        } else {
            const auto n = history.count();
            c.set(5, n);
            c.compare(0, Int(n), 0);
            if (n) {
                c.set(3, history.rows());
                if (!rows(true)) failure({143, 0x48, 0x38, 0x1044e554}, false);
            }
        }
        // A successful save leaves the item count from the last transfer.
        finish<27>(0xa0, c.r(3));
    }
};

inline void load(State& s, Port* port) { Archive(s, 0x1044e2d0, port).read(); }
inline void save(State& s, Port* port) { Archive(s, 0x1044e480, port).write(); }
} // namespace cm::aot::year_ratings
