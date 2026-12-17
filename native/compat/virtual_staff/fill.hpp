#pragma once
#include "targets.hpp"

namespace cm::aot::virtual_staff {
struct Fill : SquadFrame {
    void begin() {
        c.set(3, team());
        call.owned<try_modern_database>(0x100d12d0, 0x10430f0c);
        c.set({{0, Word(std::int8_t(c.r(24)))}, {21, Word(std::int8_t(c.r(25)))}, {24, c.r(3)}});
        c.set(25, c.r(0) * 8);
    }
    bool can_add() {
        c.s.step(0x10431218);
        compare_byte(0, c.u8(members()), std::int32_t(c.r(21)));
        if (std::int32_t(c.r(0)) >= std::int32_t(c.r(21))) return false;
        compare_byte(0, c.r(29), rules::side_size);
        return std::int32_t(c.r(0)) < rules::side_size;
    }
    void begin_pass() { c.set({{0, 0}, {14, 0}}); }
    bool can_visit() {
        c.s.step(0x104311e8);
        compare_byte(3, c.r(14), rules::position_count);
        if (c.r(3) >= rules::position_count) return false;
        compare_byte(3, c.u8(members()), rules::squad_places);
        if (std::int32_t(c.r(3)) >= int(rules::squad_places)) return false;
        compare_byte(3, c.r(29), rules::side_size);
        return c.r(3) < rules::side_size;
    }
    bool shortage() {
        c.set(16, Word(std::int8_t(c.r(14))));
        c.set(4, c.u32(counts()));
        c.set(3, c.r(25) + c.r(16));
        c.set(4, c.u8(c.r(4) + c.r(16)));
        c.set(3, c.u8(manager() + c.r(3)));
        c.set(4, Word(std::int8_t(c.r(4))));
        c.set(3, Word(std::int8_t(c.r(3))));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(3)));
        return std::int32_t(c.r(4)) < std::int32_t(c.r(3));
    }
    void seed_position() {
        if (flag(14)) {
            compare_byte(0, c.u8(available()), rules::preferred_squad);
            if (std::int32_t(c.r(0)) > rules::preferred_squad && !flag(24)) c.set(24, 1);
        }
        c.set(4, c.u32(team()));
        c.set(3, Word(std::int8_t(c.r(14))));
        c.set(15, added());
        const auto id = c.r(4), role = c.r(3);
        c.set(4, id + 1);
        c.set(0, c.r(4) * (role + 1000));
        const auto order = Word(c.i8(c.r(15) + c.r(16)));
        c.set(3, rules::player_seed(id, role, order));
        random<0x1077b790>(0x10430fa0);
    }
    bool is_nation() { return database(0x100c7d00, 0x10430fa8); }
    bool primary_shortage() {
        c.set(0, c.u8(selected()));
        c.set(3, Word(std::int8_t(c.r(27))));
        c.set(0, Word(std::int8_t(c.r(0))));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) > std::int32_t(c.r(0));
    }
    void difference(bool quota) {
        c.set(3, c.u8(selected()));
        if (quota) c.set(4, Word(std::int8_t(c.r(26))));
        c.set(0, c.u8(available()));
        c.set(3, Word(std::int8_t(c.r(3))));
        c.set(0, Word(std::int8_t(c.r(0))) - c.r(3));
    }
    bool shares_selection() { return database(0x100ce250, 0x10431004); }
    bool secondary_enabled() { return flag(26); }
    bool below_secondary_quota() {
        difference(true);
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(4)) > std::int32_t(c.r(0));
    }
    bool secondary_limit() {
        difference(false);
        c.compare(0, std::int32_t(c.r(0)), rules::preferred_squad);
        if (std::int32_t(c.r(0)) <= rules::preferred_squad) return false;
        c.set(0, 0);
        call.record(0);
        return true;
    }

    bool under_twenty() {
        compare_byte(0, c.u8(selected()), rules::preferred_squad);
        return std::int32_t(c.r(0)) < rules::preferred_squad;
    }
    bool short_of_regulars() {
        c.set(3, c.u32(counts()));
        c.set(0, c.r(16) + 16);
        c.set(0, c.u8(manager() + c.r(0)));
        c.set(3, c.u8(c.r(3) + c.r(16)));
        c.set(0, Word(std::int8_t(c.r(0))));
        c.set(3, Word(std::int8_t(c.r(3))));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) < std::int32_t(c.r(0));
    }
    bool below_limit() {
        compare_byte(3, c.r(23), -1);
        if (c.r(3) == UINT32_MAX) return false;
        compare_byte(0, c.u8(available()), std::int32_t(c.r(3)));
        return std::int32_t(c.r(0)) < std::int32_t(c.r(3));
    }
    bool special() { return flag(24); }
    bool can_use_fallback() { return !flag(24) && under_twenty(); }

    void create(Word secondary, Word back) {
        c.set({{10, c.r(28)},
               {3, manager()},
               {4, team()},
               {5, c.r(14)},
               {6, c.r(19)},
               {7, c.r(20)},
               {8, c.r(30)},
               {9, secondary},
               {28, c.r(28) + 1}});
        call.staff(0x10431370, back);
    }
    void select() {
        c.set(3, c.u8(selected()));
        c.set(0, c.r(3) + 1);
        c.put8(selected(), c.r(0));
    }
    void create_primary() {
        create(0, 0x10430fec);
        select();
    }
    void create_secondary() { create(1, 0x1043105c); }
    void create_regular() {
        create(0, 0x1043111c);
        select();
    }
    void create_special() { create(c.r(24), 0x1043115c); }
    void create_fallback() {
        create(c.r(24), 0x104311a0);
        select();
    }
    void advance() {
        c.set(4, c.u32(counts()));
        c.set({{0, 1}, {19, c.r(19) + 1}, {20, c.r(20) + 1}});
        const auto at = c.r(4) + c.r(16);
        c.set(3, c.u8(at));
        c.set({{29, c.r(29) + 1}, {3, c.r(3) + 1}});
        c.put8(at, c.r(3));
        c.set(4, c.u8(available()));
        c.set(3, c.u8(c.r(15) + c.r(16)));
        c.set({{4, c.r(4) + 1}, {3, c.r(3) + 1}});
        c.put8(available(), c.r(4));
        c.put8(c.r(15) + c.r(16), c.r(3));
    }
    void next_position() { c.set(14, c.r(14) + 1); }
    bool made_progress() { return flag(0); }
    void finish() {
        c.set(3, c.u32(counts()));
        release(0x1043123c);
        c.set(3, c.r(22));
        random<0x1077b790>(0x10431244);
    }
};

inline void fill(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10430bc0, services);
    auto& c = call.cpu;
    call.save<14>();
    c.set(22, c.toc(-0x7b84));
    c.set(17, c.r(3));
    c.set(9, c.toc(-0x7b88));
    c.set(10, 0);
    c.set(31, c.toc(-0x7b5c));
    c.set(18, c.r(4));
    c.set(25, c.toc(-0x7b90));
    c.set(19, c.r(5));
    c.set(16, c.toc(slot::national));
    c.set({{20, c.r(6)},
           {14, c.r(7)},
           {21, c.r(8)},
           {29, 0},
           {28, 51},
           {27, UINT32_MAX},
           {26, UINT32_MAX},
           {24, 0},
           {23, UINT32_MAX}});
    call.push(0x90);
    Fill squad{{call, c}};
    rules::fill_squad(squad);
    call.finish<14>(0x90, c.r(3));
}
} // namespace cm::aot::virtual_staff
