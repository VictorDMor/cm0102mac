#pragma once
#include "launch.hpp"
#include "contract_screens_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
struct NationSelection : Launch {
    using Launch::Launch;
    static constexpr Word stride = 0x128, selection = 0x120;
    // England, France, Germany, Italy, Spain, Denmark, the Netherlands,
    // Norway, Portugal and Sweden. Each slot points to a database ID.
    static constexpr std::array nationSlots{-0x7a10, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                                            -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
    Word nations{}, count{}, selected{}, total{}, active{}, running{};
    std::array<Word, nationSlots.size()> ids{};
    void begin() {
        save<15>();
        nations = load(28, -0x7b98);
        for (unsigned i = nationSlots.size(); i-- > 0;)
            ids[i] = load(24 - i, nationSlots[i]);
        count = load(5, -0x7b04);
        selected = load(25, -0x64c4);
        total = load(26, -0x62b8);
        active = load(27, -0x62b4);
        running = load(29, -0x7bac);
        message = load(30, -0x7ba8);
        pool = load(31, -0x4e18);
        push(0xd0);
    }
    void clear() {
        Word offset = 0, index = 0;
        const auto more = [&] {
            const auto limit = c.i32(count);
            c.compare(0, std::int32_t(index), limit);
            return std::int32_t(index) < limit;
        };
        while (more()) {
            const auto base = c.u32(nations);
            c.set(3, base);
            c.put8(base + offset + selection, 0);
            offset += stride;
            ++index;
        }
        c.set({{4, 0}, {6, offset}, {7, index}});
        c.put32(total, 0);
        c.put32(active, 0);
        c.put32(selected, 0);
    }
    void choose(Word id) {
        const auto index = c.u32(id);
        c.set({{4, 1}, {5, 2}});
        c.put8(c.u32(nations) + index * stride + selection, 2);
        // Both the ID and the base are read again after the flag write.
        const auto offset = c.u32(id) * stride;
        const auto base = c.u32(nations);
        c.put32(total, 1);
        c.put32(active, 1);
        c.put32(selected, base + offset);
    }
    void run() {
        const auto caller = c.lr();
        begin();
        if (!present(c.u32(nations))) {
            alert({0x18e4, 0x68, 0x40, 0x1034327c}, running);
            return finish<15>(0xd0, 0);
        }
        clear();
        owned<try_modern_localization_lookup>(0x10727880, 0x10343304);
        const auto language = Word(std::int8_t(c.r(3)));
        c.compare_logical(0, language, 10);
        if (language > 10) {
            alert({0x1955, 0x48, 0x38, 0x103435d0}, running);
            return finish<15>(0xd0, 0);
        }
        // The table is writable. Follow the selected arm, including
        // redirected entries. The first two arms both select England.
        const auto table = keep(3, c.toc(-0x4ee8));
        const auto target = keep(3, c.u32(table + keep(0, language * 4)));
        c.s.wr<4>(guest::reg::ctr, target);
        constexpr Word armBytes = 60;
        const auto delta = target - 0x10343324;
        if (delta > nationSlots.size() * armBytes || delta % armBytes) return resume(target, caller);
        const auto arm = delta / armBytes;
        choose(ids[arm ? arm - 1 : 0]);
        finish<15>(0xd0, 1);
    }
};
inline void selectDefaultNation(State& s, Port* port) {
    NationSelection(s, 0x10343200, port).run();
}

struct NewGame : Launch {
    using Launch::Launch;
    Word running{};
    void begin() {
        save<32>();
        spill(31);
        load(3, -0x7b98);
        spill(30);
        message = load(30, -0x7ba8);
        spill(29);
        running = load(29, -0x7bac);
        spill(28);
        manager.base = load(28, -0x7bb0);
        save_link();
        pool = load(31, -0x4e18);
        allocate_frame(0x1a0);
    }
    void fatal(compat::AlertSite site, Word back) {
        alert(site, running);
        invoke<0x1076f7d0>(back, {Word(-1)});
    }
    void loadDatabase() {
        const Word path = c.sp() + 0x88;
        c.set({{3, pool + 0x1aa}, {4, pool + 0x130}});
        owned<try_modern_utils>(0x10746280, 0x1033539c);
        invoke<0x1077dbf0>(0x103353a8, {path, c.r(3)});
        c.set({{3, path}, {4, 1}});
        owned<try_modern_contract_screens>(0x1009ef90, 0x103353b4);
        if (!flag(c.r(3))) fatal({0x40d, 0x68, 0x40, 0x103353d4}, 0x10335414);
        invoke<0x1013feb0>(0x10335420, {c.u32(c.toc(-0x7ac8))});
        owned<try_modern_setup_start>(0x10343200, 0x10335424);
        // The opener tests league initialization, not the selection result.
        owned<try_modern_key_nation>(0x10190180, 0x10335428);
        if (!flag(c.r(3))) fatal({0x417, 0x48, 0x38, 0x10335448}, 0x10335488);
    }
    void run() {
        begin();
        if (!present(c.u32(c.r(3)))) {
            const auto megabytes = std::int32_t(invoke<0x1073b0b0>(0x10335370));
            c.compare(0, megabytes, 4);
            if (megabytes < 4) {
                const auto low = c.toc(-0x63d0);
                c.put8(low, 1);
                invoke<0x103410b0>(0x1033538c, {0, low});
                return;
            }
            loadDatabase();
        }
        if (flag(invoke<0x1073e4b0>(0x103354a4, {manager.base, c.toc(-0x4e3c), c.toc(-0x4e40), 0, 0, 0}))) {
            history(0, 0, 0x103354c0);
            history(1, 0, 0x103354d4);
            const auto ready = keep(3, c.toc(-0x6438));
            c.put8(ready, 1);
        }
    }
};
inline void openNewGame(State& s, Port* port) {
    NewGame call(s, 0x10335330, port);
    call.run();
    call.restore<28>(0x1a0);
}
} // namespace cm::aot::setup_start
