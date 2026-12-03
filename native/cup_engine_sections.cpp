// The cup engine's cups with sections (Binding::sections, Rules::sections: ENG_AUTO_CUP.CPP, the Auto Windscreens Shield): the
// object and season roles where they differ from the other cups' (the stages array, the pool block, the order of the set-up steps),
// the pool and the sections, and the stage roles: advance_stage (+0x30, the league engine's shape: competition_engine::advance_stage),
// record_final_places (+0x38), club_event (+0x4c), describe_fixture (+0x50), rank_teams (+0x64) and result_points (+0x70).
#include "cup_engine_detail.hpp"

namespace cm::aot::cup_engine {
namespace {
namespace competition = comp::competition;
namespace cup {
inline constexpr std::uint32_t rounds = 0xa0, entrants = 0xa4, round_state = 0xa8, matches = 0xac, draw_state = 0xb0, byte_49 = 0x49,
                               byte_4a = 0x4a;
}
// An entrant row (eight bytes: the club, then its seed byte +4 and its state byte +5: 1 the winner).
inline constexpr std::uint32_t row_seed = 4, row_state = 5;
inline constexpr std::uint32_t club_division = 0x30, club_previous = 0x34, club_nation = 0x2c, club_place = 0x23c, nation_id_field = 0x68,
                               nation_flags = 0x120, record_nation = 8;
constexpr std::uint32_t sext16(std::uint32_t value) { return std::uint32_t(std::int32_t(std::int16_t(value))); }
constexpr std::uint32_t sext8(std::uint32_t value) { return std::uint32_t(std::int32_t(std::int8_t(value))); }

const Sections& sections_of(Cpu& c, const Profile& p, std::uint32_t object) { return *season_rules(c, p, object).sections; }
// The id of pyramid level `level` (1-based): the word its TOC cell points at.
std::uint32_t level_id(Cpu& c, const Profile& p, std::uint8_t level) { return c.u32(c.toc(p.binding.level_cells[level - 1u])); }

// The cup's own section: the pool's second half from the rows' fixed offset (`section` words in), seeds and states 0. The rows'
// allocation is the caller's.
void fill_section(Cpu& c, const Profile& p, std::uint32_t object, const Sections& rules) {
    const auto pool = p.binding.sections->pool;
    for (std::uint32_t n = 0; std::int16_t(n) < c.i16(object + competition::club_count); ++n) {
        const auto row = c.u32(object + cup::entrants) + n * entry_size;
        c.put32(row, c.u32(c.u32(object + pool) + (rules.section + n) * 4));
        c.put8(c.u32(object + cup::entrants) + n * entry_size + row_seed, 0);
        c.put8(c.u32(object + cup::entrants) + n * entry_size + row_state, 0);
    }
}
// A direct call of one of this module's routines: the original's `bl` (its return address in the link register) to the C++.
template <class Role_>
void linked(Cpu& c, const Calls& k, const Profile& p, Role_ role) {
    c.set_lr(k.at(p.binding.entry(role)));
}
// One of the cup's stages (CUP_STAGE 0x104bc3c0) of `clubs` clubs from `block`, with its calendar (vt +0x44 of `stage`) and the stack
// arguments (+0x38 type, +0x3c extra, +0x40 the calendar's code, +0x44 the region, the rest 0); null when its allocation fails. The
// schedule is returned in `schedule` for the caller to free.
std::uint32_t make_stage(Cpu& c, const Profile& p, const Calls& k, const StackFrame& frame, std::uint32_t object, std::uint32_t stage,
                         std::uint32_t clubs, std::uint32_t block, const Sections::StageArguments& arguments, std::uint32_t& schedule) {
    const auto count = frame.at(0x5a), code = frame.at(0x58);
    schedule = k.virtual_call(0x44, 0, {object, stage, count, code, 0});
    const auto created = k(callee::allocate_object, 0, {0xb4});
    if (created) {
        c.put32(frame.at(0x38), arguments.type);
        c.put32(frame.at(0x3c), arguments.extra);
        c.put32(frame.at(0x40), sext16(c.u16(code)));
        c.put32(frame.at(0x44), arguments.region < 0 ? c.u8(object + p.binding.sections->region) : std::uint32_t(arguments.region));
        for (const std::uint32_t at : {0x48u, 0x4cu, 0x50u, 0x54u}) c.put32(frame.at(at), 0);
        k(callee::stage_construct, 0,
          {created, object, clubs, block, sext16(c.u16(count)), c.u32(object + competition::record), schedule,
           sext16(c.u16(object + competition::year))});
    }
    return created;
}
// The stage objects 0..last (+0x30): each one's virtual destructor (vt +0x08, deleting).
void destroy_stages(Cpu& c, const Calls& k, std::uint32_t object) {
    for (std::int32_t n = 0; n <= c.i32(object + competition::last_stage); ++n)
        if (const auto stage = c.u32(c.u32(object + competition::stages) + std::uint32_t(n) * 4)) k.virtual_call(0x08, 0, {stage, 1});
}
}

std::uint32_t construct_sections(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t year, std::uint32_t record) {
    const auto caller = c.sp();
    const auto frame = role_frame(c, p, Role::construct);
    const Calls k{c, p, Role::construct};
    const auto& b = *p.binding.sections;
    c.put32(caller + 0x18, object);  // the original's parameter word
    k(callee::cup_construct, 0, {object});
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    c.put16(object + competition::year, year);
    c.put8(object + cup::round_state, 0);
    c.put8(object + competition::owner, 0xff);
    c.put32(object + competition::last_stage, 0xffffffffu);
    const auto& rules = season_rules(c, p, object);
    c.put32(object + competition::word_2c, std::uint32_t(rules.stages.size()));
    c.put32(object + competition::record, record);
    c.put8(object + competition::kind, 1);
    c.put32(object + competition::parent, 0xffffffffu);
    c.put32(object + competition::next, 0xffffffffu);
    c.put32(object + b.pool, 0);
    c.put8(object + cup::byte_4a, 9);
    if (rules.bench) c.put8(object + competition::bench, *rules.bench);
    if (rules.substitutes) c.put8(object + competition::substitutes, *rules.substitutes);
    for (unsigned n = 0; n < p.binding.start_registers.size(); ++n)
        if (p.binding.start_registers[n] != leave) c.set(5 + n, std::uint32_t(p.binding.start_registers[n]));
    if (k.virtual_call(0x20, 0, {object, 1}) != 0) return object;
    // The stages array, one word per stage.
    const auto stages = c.i32(object + competition::word_2c);
    c.put32(object + competition::stages, stages > 0 ? k(callee::allocate_block, 0, {std::uint32_t(stages) << 2}) : 0);
    const auto& sections = *rules.sections;
    c.put8(object + b.region, sections.region);
    c.put8(object + cup::draw_state, 0);
    linked(c, k, p, Role::select_pool);
    if (select_pool(c, p, object) == 0) {
        report(c, p, frame, Role::construct, 0);
        return object;
    }
    linked(c, k, p, Role::select_entrants);
    if (select_section(c, p, object) == 0) {  // the rows' failure (-1) is not one here
        report(c, p, frame, Role::construct, 1);
        return object;
    }
    if (k.virtual_call(0x94, 1, {object}) == 0) {
        report(c, p, frame, Role::construct, 2);
        return object;
    }
    // The statistics object: the allocation's address is stored even when the constructor is skipped.
    const auto stats = k(callee::allocate_object, 0, {statistics_size});
    if (stats) k(callee::stats_construct, 0, {stats, object});
    c.put32(object + competition::stats, stats);
    if (!c.u32(object + competition::stats)) {
        report(c, p, frame, Role::construct, 3);
        return object;
    }
    linked(c, k, p, Role::create_sections);
    create_sections(c, p, object);
    if (const auto pool = c.u32(object + b.pool)) {
        k(callee::free_block, 0, {pool});
        c.put32(object + b.pool, 0);
    }
    if (k.virtual_call(0x9c, 2, {object}) == 0) {
        report(c, p, frame, Role::construct, 4);
        return object;
    }
    k.virtual_call(0x64, 3, {object});
    return object;
}

std::uint32_t destroy_sections(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t deleting) {
    if (!object) return 0;
    const auto frame = role_frame(c, p, Role::destroy);
    const Calls k{c, p, Role::destroy};
    c.put32(object + competition::vtable, c.toc(p.binding.vtable_slot));
    if (const auto entrants = c.u32(object + cup::entrants)) k(callee::free_block, 0, {entrants});
    if (const auto rounds = c.u32(object + cup::rounds)) k(callee::free_block, 1, {rounds});
    if (c.u32(object + cup::matches)) {
        for (std::int32_t n = 0; n < c.i16(object + competition::rounds); ++n)
            if (const auto block = c.u32(c.u32(object + cup::matches) + std::uint32_t(n) * 4)) k(callee::free_block, 2, {block});
        k(callee::free_block, 3, {c.u32(object + cup::matches)});
    }
    destroy_stages(c, k, object);
    if (const auto stages = c.u32(object + competition::stages)) {
        k(callee::free_block, 4, {stages});
        c.put32(object + competition::stages, 0);
    }
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_destroy, 0, {stats, 1});
    if (const auto pool = c.u32(object + p.binding.sections->pool)) k(callee::free_block, 5, {pool});
    k(callee::cup_destroy, 0, {object, 0});
    if (std::int16_t(deleting) > 0) k(callee::free_object, 0, {object});
    return object;
}

void new_season_sections(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::new_season);
    const Calls k{c, p, Role::new_season};
    const auto& b = *p.binding.sections;
    c.put8(object + cup::byte_49, 0);
    std::size_t frees = 0;
    for (const auto field : {cup::entrants, cup::rounds, b.pool}) {
        if (const auto block = c.u32(object + field)) {
            k(callee::free_block, frees, {block});
            c.put32(object + field, 0);
        }
        ++frees;
    }
    if (c.u32(object + cup::matches)) {
        for (std::int32_t n = 0; n < c.i16(object + competition::rounds); ++n) {
            const auto slot = c.u32(object + cup::matches) + std::uint32_t(n) * 4;
            if (const auto block = c.u32(slot)) {
                k(callee::free_block, 3, {block});
                c.put32(c.u32(object + cup::matches) + std::uint32_t(n) * 4, 0);
            }
        }
        k(callee::free_block, 4, {c.u32(object + cup::matches)});
        c.put32(object + cup::matches, 0);
    }
    destroy_stages(c, k, object);
    c.put32(object + competition::last_stage, 0xffffffffu);
    if (const auto stats = c.u32(object + competition::stats)) k(callee::stats_reset, 0, {stats, 1});
    c.put16(object + competition::year, c.u16(object + competition::year) + 1);
    c.put8(object + cup::round_state, 0);
    linked(c, k, p, Role::select_pool);
    if (select_pool(c, p, object) == 0) return report(c, p, frame, Role::new_season, 0);
    c.put8(object + cup::draw_state, 0);
    // select_entrants inlined (its own report line, at this routine's site), then its result tested for a negative.
    const auto& sections = sections_of(c, p, object);
    c.put16(object + competition::club_count, sections.section);
    const auto rows = k(callee::allocate_block, 0, {sext16(c.u16(object + competition::club_count)) << 3});
    c.put32(object + cup::entrants, rows);
    if (!rows) {
        report(c, p, frame, Role::new_season, 1);
        return report(c, p, frame, Role::new_season, 2);
    }
    fill_section(c, p, object, sections);
    if (std::int32_t(k.virtual_call(0x94, 1, {object})) < 0) return report(c, p, frame, Role::new_season, 3);
    if (std::int32_t(k.virtual_call(0x9c, 2, {object})) < 0) return report(c, p, frame, Role::new_season, 4);
    linked(c, k, p, Role::create_sections);
    create_sections(c, p, object);
    if (const auto pool = c.u32(object + b.pool)) {
        k(callee::free_block, 5, {pool});
        c.put32(object + b.pool, 0);
    }
    k.virtual_call(0x64, 3, {object});
}

std::uint32_t select_section(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::select_entrants);
    const Calls k{c, p, Role::select_entrants};
    const auto& sections = sections_of(c, p, object);
    c.put16(object + competition::club_count, sections.section);
    const auto rows = k(callee::allocate_block, 0, {sext16(c.u16(object + competition::club_count)) << 3});
    c.put32(object + cup::entrants, rows);
    if (!rows) {
        report(c, p, frame, Role::select_entrants, 0);
        return 0xffffffffu;
    }
    fill_section(c, p, object, sections);
    return 1;
}

std::uint32_t select_pool(Cpu& c, const Profile& p, std::uint32_t object) {
    // The came-down club the later steps leave out: the caller's r22 until one is found (the original's register).
    std::uint32_t came_down = c.r(22);
    const auto caller = c.sp();
    // The original's saved registers r17-r31 (its `stmw`) above the drawn list, which it reads past its end when fewer clubs were
    // listed than it takes.
    for (unsigned n = 17; n < 32; ++n) c.put32(caller - 0x3c + (n - 17) * 4, c.r(n));
    const auto frame = role_frame(c, p, Role::select_pool);
    const Calls k{c, p, Role::select_pool};
    const auto& b = *p.binding.sections;
    const auto& rules = sections_of(c, p, object);
    const auto half_order = c.toc(b.half_order);
    const auto size = [&] { return c.i32(object + b.pool_size); };
    const auto clubs_cell = c.toc(toc::clubs), count_cell = c.toc(toc::club_count);
    c.put32(object + b.pool_size, rules.pool);
    c.put32(object + b.pool, k(callee::allocate_block, 0, {c.u32(object + b.pool_size) << 2}));
    if (!c.u32(object + b.pool)) {
        report(c, p, frame, Role::select_pool, 0);
        return 0;
    }
    std::int32_t taken = 0;
    const auto take = [&](std::uint32_t club) {
        c.put32(c.u32(object + b.pool) + std::uint32_t(taken) * 4, club);
        ++taken;
    };
    // Every club of the two levels, in database order.
    {
        auto club = c.u32(clubs_cell);
        for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < c.i32(count_cell); ++n, club += club_size) {
            if (const auto division = c.u32(club + club_division)) {
                const auto id = c.u32(division);
                if (id == level_id(c, p, rules.levels[0]) || id == level_id(c, p, rules.levels[1])) take(club);
            }
            if (taken == size()) break;
        }
    }
    // The first club of the lower level that came down from the upper one.
    {
        auto club = c.u32(clubs_cell);
        const auto to = level_id(c, p, rules.came_down_to), from = level_id(c, p, rules.came_down_from);
        const auto count = c.i32(count_cell);
        for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < count; ++n, club += club_size) {
            const auto division = c.u32(club + club_division);
            if (division) {
                const auto previous = c.u32(club + club_previous);
                if (previous && c.u32(division) == to && c.u32(previous) == from) {
                    came_down = club;
                    take(club);
                    break;
                }
            }
            if (taken == size()) break;
        }
    }
    const auto nation = c.u32(c.u32(object + competition::record) + record_nation);
    if (c.u8(nation + nation_flags) & rules.ranked_flag) {
        // The lower level's clubs that stayed there, by their place: the first place and above, then each place after it.
        for (std::uint32_t place = std::uint32_t(std::int32_t(rules.first_place)); taken < size(); ++place) {
            auto club = c.u32(clubs_cell);
            for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < c.i32(count_cell) && taken < size(); ++n, club += club_size) {
                const auto previous = c.u32(club + club_previous);
                if (!previous || c.u32(previous) != level_id(c, p, rules.came_down_to)) continue;
                const auto to = level_id(c, p, rules.came_down_to);
                const auto division = c.u32(club + club_division);
                if (!division || c.u32(division) != to) continue;
                const auto wanted = std::int32_t(std::int8_t(place));
                const auto at = std::int32_t(c.i8(club + club_place));
                const bool placed = wanted == rules.first_place ? at <= wanted : at == wanted;
                if (placed && club != 0 && club != came_down) take(club);
            }
        }
    } else {
        // Drawn from up to `drawn_pool` clubs: the lower level's (the came-down club excepted), then the nation's clubs in no level
        // `outside_level` before the reserved ones (the level's clubs listed again: the original's), in the frame where it keeps them.
        const auto list = frame.at(b.list);
        const auto clubs = c.u32(clubs_cell);
        const auto to = level_id(c, p, rules.came_down_to);
        const auto count = c.u32(count_cell);
        std::uint32_t listed = 0;
        const auto add = [&](std::uint32_t club) {
            c.put32(list + std::uint32_t(std::int32_t(std::int8_t(listed))) * 4, club);
            ++listed;
            return std::int8_t(listed) == std::int8_t(rules.drawn_pool);
        };
        auto club = clubs;
        for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < std::int32_t(count); ++n, club += club_size) {
            const auto division = c.u32(club + club_division);
            if (division && c.u32(division) == to && came_down != club && add(club)) break;
        }
        if (std::int32_t(std::int8_t(listed)) < size() - taken) {
            const auto bound = count - (c.u32(c.toc(b.reserved_cell)) << 1);
            club = clubs;
            for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < std::int32_t(bound); ++n, club += club_size) {
                const auto its = c.u32(club + club_nation);
                if (!its || c.u32(its + nation_id_field) != c.u32(c.toc(toc::nation_id))) continue;
                const auto division = c.u32(club + club_division);
                if (division && c.u32(division) == level_id(c, p, rules.outside_level)) continue;
                if (add(club)) break;
            }
        }
        k(callee::pick_clubs, 0, {list, sext8(listed), sext16(std::uint32_t(size() - taken))});
        for (auto from = list; taken < size(); from += 4) take(c.u32(from));
    }
    if (taken != size()) return 0;
    k(callee::sort, 0, {c.u32(object + b.pool), std::uint32_t(size()), 4, c.toc(b.pool_order)});
    k(callee::sort, 1, {c.u32(object + b.pool), std::uint32_t(size() / 2), 4, half_order});
    k(callee::sort, 2, {c.u32(object + b.pool) + std::uint32_t(size() / 2) * 4, std::uint32_t(size() / 2), 4, half_order});
    return 1;
}

void create_sections(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::create_sections);
    const Calls k{c, p, Role::create_sections};
    const auto block = k(callee::allocate_block, 0, {sext16(c.u16(object + competition::club_count)) << 2});
    if (!block) return report(c, p, frame, Role::create_sections, 0);
    // The pool's first half: the other section.
    for (std::int32_t n = 0; n < c.i16(object + competition::club_count); ++n)
        c.put32(block + std::uint32_t(n) * 4, c.u32(c.u32(object + p.binding.sections->pool) + std::uint32_t(n) * 4));
    std::uint32_t schedule = 0;
    const auto created = make_stage(c, p, k, frame, object, 0, sext16(c.u16(object + competition::club_count)), block,
                                    sections_of(c, p, object).section_stage, schedule);
    c.put32(c.u32(object + competition::stages), created);
    k(callee::free_block, 0, {block});
    k(callee::free_block, 1, {schedule});
    if (!c.u32(c.u32(object + competition::stages))) return report(c, p, frame, Role::create_sections, 1);
    c.put32(object + competition::last_stage, 0);
}

void create_final(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::create_final);
    const Calls k{c, p, Role::create_final};
    const auto block = k(callee::allocate_block, 0, {8});
    if (!block) return report(c, p, frame, Role::create_final, 0);
    // The winner of each section: the cup's own rows, then the first stage's (as many rows as the cup's).
    for (std::int32_t n = 0; n < c.i16(object + competition::club_count); ++n) {
        const auto rows = c.u32(object + cup::entrants);
        if (c.i8(rows + std::uint32_t(n) * entry_size + row_state) == 1) {
            c.put32(block, c.u32(rows + std::uint32_t(n) * entry_size));
            break;
        }
    }
    for (std::int32_t n = 0; n < c.i16(object + competition::club_count); ++n) {
        const auto rows = c.u32(c.u32(c.u32(object + competition::stages)) + cup::entrants);
        if (c.u8(rows + std::uint32_t(n) * entry_size + row_state) == 1) {
            c.put32(block + 4, c.u32(rows + std::uint32_t(n) * entry_size));
            break;
        }
    }
    std::uint32_t schedule = 0;
    const auto created = make_stage(c, p, k, frame, object, 1, 2, block, sections_of(c, p, object).final_stage, schedule);
    c.put32(c.u32(object + competition::stages) + 4, created);
    k(callee::free_block, 0, {schedule});
    const auto final_stage = c.u32(c.u32(object + competition::stages) + 4);
    if (!final_stage) return report(c, p, frame, Role::create_final, 1);
    k(callee::first_round, 0, {final_stage, 0});
    k(callee::free_block, 1, {block});
}

void advance_stage(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::advance_stage);
    const Calls k{c, p, Role::advance_stage};
    competition_engine::advance_stage(
        c, object, sections_of(c, p, object).final_at, [&] { report(c, p, frame, Role::advance_stage, 0); },
        [&] {
            linked(c, k, p, Role::create_final);
            create_final(c, p, object);
        });
}

void record_final_places(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::record_final_places);
    const Calls k{c, p, Role::record_final_places};
    // The final stage's places (its vt +0x38); r4-r10 are the caller's.
    k.virtual_call(0x38, 0, {c.u32(c.u32(object + competition::stages) + 4)});
}

std::uint32_t club_event(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::int8_t event, std::int8_t stage,
                         std::uint32_t fixture, std::uint32_t r9) {
    const auto frame = role_frame(c, p, Role::club_event);
    const Calls k{c, p, Role::club_event};
    const auto history = c.toc(toc::history);
    const auto record = [&] { return c.u32(object + competition::record); };
    const auto& rules = sections_of(c, p, object);
    const auto share = [&](std::size_t nth) {
        return k(callee::share, nth, {rules.share[0], rules.share[1], sext16(c.u16(fixture + 0x34)), rules.share[2]});
    };
    if (stage < 1) {
        // A section's rounds: a club out (its staff's defeat with the round's share), through (the next round's label and the share),
        // or the section's winner.
        if (event == -1 || event == 2) {
            const auto part = share(0);
            k(callee::staff_final_defeat, 0,
              {c.u32(history), club, record(), sext16(c.u16(fixture + 0x32)), sext16(c.u16(fixture + 0x30)), part});
        } else if (event == 0) {
            const auto part = share(1);
            const auto round = std::uint32_t(std::int32_t(c.i16(fixture + 0x34)) * std::int32_t(round_size));
            k(callee::staff_honour, 0,
              {c.u32(history), club, record(), sext16(c.u16(fixture + 0x32)), sext16(c.u16(c.u32(object + cup::rounds) + round + 0x80)),
               part});
        } else if (event == 1) {
            const auto& h = rules.winner_honour;
            k(callee::staff_honour, 1, {c.u32(history), club, record(), h[0], h[1], h[2]});
        }
    } else if (stage == 1) {
        // The final: won or lost (r7 and r8 the caller's).
        if (event == 1) k(callee::staff_final_won, 0, {c.u32(history), club, fixture, r9});
        else if (event == 2) k(callee::staff_final_lost, 0, {c.u32(history), club, fixture, r9});
    }
    return 0;
}

void describe_fixture(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::uint32_t kind, std::uint32_t stage,
                      std::uint32_t mode, std::uint32_t pass, std::uint8_t stack_byte, std::uint8_t form, std::uint32_t output) {
    // The original's frame (0x60) and its r27-r31 at its calls: 0x1074bab0 copies its own stack's row into the text object, the
    // earlier callees' saved registers among it (as league_engine::describe_fixture).
    const auto frame = role_frame(c, p, Role::describe_fixture);
    const competition_engine::KeptRegisters kept(c, 27);
    const Calls k{c, p, Role::describe_fixture};
    const auto buffer = c.toc(toc::text), clubs_cell = c.toc(toc::clubs);
    c.set(28, buffer);
    c.set(29, clubs_cell);
    c.set(30, object);
    c.set(31, output);
    c.set(10, form);
    c.set(11, stack_byte);
    c.set(12, kind);
    if (std::int8_t(form) != 0) {
        // A stage's text (COMP_UTIL 0x10464d00).
        k(callee::stage_fate_text, 0, {club, mode, stack_byte, kind, pass, output});
        return;
    }
    if ((std::int8_t(stage) == -1 || std::int8_t(stage) == 0) && std::int8_t(kind) == 1) {
        // "<club> win the <cup>'s section": the club's link, then the cup's.
        const auto row = club * club_size;
        c.set(27, row);
        const auto record = c.u32(object + competition::record);
        const auto cup_gender = sext8(c.u8(record + 0x67));
        const auto clubs = c.u32(clubs_cell);
        const auto gender = sext8(c.u8(clubs + row + 0x23b));
        const auto pool = c.toc(p.binding.pool_slot);
        k(callee::format, 0,
          {buffer, pool + p.binding.sections->winner_text, gender, gender, cup_gender, cup_gender, clubs + row + 0x221, record + 0x4d});
        k(callee::set_text, 0, {output, buffer});
        const auto linked_clubs = c.u32(clubs_cell);
        k(callee::append_link, 0, {output, linked_clubs + row + 0x221, 0x7d5, linked_clubs + row});
        const auto linked_record = c.u32(object + competition::record);
        k(callee::append_link, 1, {output, linked_record + 0x4d, 0x7d0, linked_record});
        return;
    }
    // COMP.CPP's fate text: r4 and r6-r9 the caller's, the last three arguments on the stack.
    c.put32(frame.at(0x38), stack_byte);
    c.put32(frame.at(0x3c), form);
    c.put32(frame.at(0x40), output);
    c.set(10, 0);
    k(callee::fate_text, 0, {object, club, kind});
}

void rank_teams(Cpu& c, const Profile& p, std::uint32_t object) {
    const auto frame = role_frame(c, p, Role::rank_teams);
    const Calls k{c, p, Role::rank_teams};
    const auto& b = *p.binding.sections;
    const auto order = c.toc(b.rank_order);
    if (!c.u32(object + competition::stats)) return report(c, p, frame, Role::rank_teams, 0);
    const auto clubs = [&] { return c.i16(object + competition::club_count); };
    const auto list = k(callee::allocate_block, 0, {sext16(c.u16(object + competition::club_count)) << 3});
    if (!list) return report(c, p, frame, Role::rank_teams, 1);
    // The cup's own section, then the first stage's.
    for (std::uint32_t n = 0; std::int16_t(n) < clubs(); ++n) {
        c.put32(list + n * 4, c.u32(c.u32(object + cup::entrants) + n * entry_size));
        const auto rows = c.u32(c.u32(c.u32(object + competition::stages)) + cup::entrants);
        c.put32(list + std::uint32_t(std::int32_t(std::int16_t(n)) + clubs()) * 4, c.u32(rows + n * entry_size));
    }
    k(callee::sort, 0, {list, sext16(std::uint32_t(clubs())), 4, order});
    k(callee::sort, 1, {list + std::uint32_t(clubs()) * 4, sext16(std::uint32_t(clubs())), 4, order});
    // The two winners: the better rated first, the other second.
    const auto stats = [&] { return c.u32(object + competition::stats); };
    const auto first = c.u32(list);
    const auto other = c.u32(list + std::uint32_t(clubs()) * 4);
    if (c.i16(first + b.rating) > c.i16(other + b.rating)) {
        k(callee::stats_place, 0, {stats(), first, 1});
        k(callee::stats_place, 1, {stats(), c.u32(list + std::uint32_t(clubs()) * 4), 2});
    } else {
        k(callee::stats_place, 2, {stats(), first, 2});
        k(callee::stats_place, 3, {stats(), c.u32(list + std::uint32_t(clubs()) * 4), 1});
    }
    // Then each section's others from the last round back: a round's clubs share a place, the next round's `place_step` per club on.
    const auto& rules = sections_of(c, p, object);
    for (int section = 0; section < 2; ++section) {
        std::uint32_t index = section == 0 ? 1 : sext16(std::uint32_t(clubs() + 1));
        std::uint32_t place = rules.first_place_after;
        for (std::uint32_t round = sext16(std::uint32_t(c.i16(object + competition::rounds) - 1)); std::int16_t(round) >= 0; --round) {
            const auto shared = place;
            const auto at = std::uint32_t(std::int32_t(std::int16_t(round)) * std::int32_t(round_size));
            for (std::uint32_t n = 0; std::int32_t(std::int16_t(n)) < c.i16(c.u32(object + cup::rounds) + 0x1c + at); ++n) {
                const auto club = c.u32(list + std::uint32_t(std::int32_t(std::int16_t(index))) * 4);
                ++index;
                k(callee::stats_place, 4, {stats(), club, shared});
                place += rules.place_step;
            }
        }
    }
    k(callee::free_block, 0, {list});
}

void result_points(Cpu& c, const Profile& p, std::uint32_t object, std::uint32_t club, std::int8_t kind, std::uint32_t first,
                   std::uint32_t second, std::uint32_t third) {
    const auto frame = role_frame(c, p, Role::result_points);
    const auto row = Calls{c, p, Role::result_points}(callee::stats_row, 0, {c.u32(object + competition::stats), club});
    if (kind < 1) {
        // A section's places: the two sections' interleave (place n of a section is 2n - 1). The original's r4-r6 at return.
        const auto doubled = [](std::uint32_t value) { return (value << 1) & 0x1fe; };
        const auto a = doubled(first), b = doubled(second), d = doubled(third);
        first = a - 1;
        second = b - 1;
        third = d - 1;
        c.set(4, a);
        c.set(5, d - 1);
        c.set(6, b - 1);
    }
    c.put8(row + 0x76, first);
    c.put8(row + 0x77, second);
    c.put8(row + 0x78, third);
}
}
