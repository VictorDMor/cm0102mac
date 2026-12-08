#include "national_teams_adapter.hpp"
#include "guest_abi.hpp"
#include "guest_saved_registers.hpp"
#include "fix_man.hpp"
#include "routine_check.hpp"

#include <array>
#include <cstdlib>

namespace cm::aot {
namespace {
using guest::Cpu;
bool declining = std::getenv("CM_NATIONAL_TEAMS_ORIGINAL") != nullptr;
constexpr auto selection_context_entry = 0x102ae9c0u;
constexpr auto selection_flag_entry = 0x102aea20u, clear_selection_flag_entry = 0x102aea50u;
constexpr auto selection_value_entry = 0x102af620u, selection_slot_entry = 0x102af650u;
constexpr auto selection_tier_entry = 0x102aea80u, selection_prefix_entry = 0x102aeb40u;
constexpr auto international_competition_entry = 0x102aed80u;
constexpr auto assigned_staff_entry = 0x102b7450u;
constexpr unsigned nation_record_size = 0x74, selection_slot_size = 0x14, staff_record_size = 0x6c;
constexpr unsigned nation_index_offset = 0x68, selection_slots_offset = 0x40;
constexpr unsigned selection_value_offset = 0xa, selection_flag_offset = 0xb;
constexpr int unassigned = -1;

void block(Cpu& c, std::uint32_t pc, unsigned count) {
    c.s.step(pc);
    c.s.charge(count - 1);
}

bool record_nonzero_byte(Cpu& c, std::uint32_t raw, unsigned output = 0) {
    const auto value = std::int8_t(raw);
    c.set(output, std::uint32_t(value));
    const auto high = c.cr(0) & 0xf0;
    c.compare(0, value, 0);
    c.set_cr(0, high | c.cr(0));
    return value != 0;
}

void selection_context(Cpu& c) {
    GuestNativeScope scope(c.s, selection_context_entry);
    block(c, selection_context_entry, 7);
    const auto caller = c.sp(), frame = caller - 0x40, mode = c.r(5);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set({{31, mode}, {3, c.r(4)}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.call(0x100ce250, 0x102ae9dc);

    block(c, 0x102ae9dc, 2);
    const bool national = record_nonzero_byte(c, c.r(3));
    bool alternate = true;
    if (!national) {
        block(c, 0x102ae9e4, 2);
        alternate = record_nonzero_byte(c, mode);
    }
    if (national || alternate) {
        block(c, 0x102ae9f4, 2);
        if (record_nonzero_byte(c, mode)) {
            block(c, 0x102ae9fc, 2);
            c.set(3, 1);
        } else {
            block(c, 0x102aea04, 1);
            c.set(3, 2);
        }
    } else {
        block(c, 0x102ae9ec, 2);
        c.set(3, 0);
    }

    block(c, 0x102aea08, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

// The nation pool unlocks the first tier at 100 (50 in alternate mode).
// The assessment bytes are signed, and each tier stops at the first score
// that decides it. The guest can observe the final comparison and load.
void selection_tier(Cpu& c) {
    block(c, selection_tier_entry, 2);
    const bool alternate = record_nonzero_byte(c, c.r(6));
    block(c, alternate ? 0x102aea9c : 0x102aea88, 3);
    const auto pool_size = c.i16(c.r(5));
    const auto minimum = alternate ? 50 : 100;
    c.set(0, std::uint32_t(pool_size));
    c.compare(0, pool_size, minimum);
    if (pool_size < minimum) {
        block(c, alternate ? 0x102aeaa8 : 0x102aea94, 2);
        c.set(3, 0);
        c.finish();
        return;
    }

    block(c, 0x102aeab0, 5);
    const auto assessment = c.u32(c.r(4) + 0x14);
    c.set(3, assessment);
    const auto first_score = c.i8(assessment + 0xf);
    c.set(0, std::uint32_t(first_score));
    c.compare(0, first_score, 15);
    if (first_score >= 15) {
        block(c, 0x102aeac4, 2);
        c.set(3, 0);
        c.finish();
        return;
    }
    constexpr std::array score_blocks{0x102aeaccu, 0x102aeadcu, 0x102aeaf4u, 0x102aeb04u, 0x102aeb14u};
    for (unsigned score = 0; score < score_blocks.size(); ++score) {
        block(c, score_blocks[score], 4);
        const auto value = c.i8(assessment + 0x10 + score);
        c.set(0, std::uint32_t(value));
        c.compare(0, value, 15);
        if (value >= 15) {
            const bool second_tier = score >= 2;
            block(c, second_tier ? 0x102aeb24 : 0x102aeaec, 2);
            c.set(3, second_tier ? 2 : 1);
            c.finish();
            return;
        }
    }
    block(c, 0x102aeb2c, 2);
    c.set(3, 3);
    c.finish();
}

std::uint32_t sum_selection_weight_batch(Cpu& c, std::uint32_t weights, std::uint32_t total,
                                         unsigned sum_reg, unsigned first_reg, unsigned second_reg) {
    // Each next load precedes the addition of the previous weight. Keep the
    // running sum and both loaded values observable if a read faults.
    auto previous = c.u8(weights);
    c.set(first_reg, previous);
    for (unsigned i = 1; i < 8; ++i) {
        const auto next = c.u8(weights + i * 4);
        c.set(i % 2 ? second_reg : first_reg, next);
        total += previous;
        c.set(sum_reg, total);
        previous = next;
    }
    total += previous;
    c.set(sum_reg, total);
    return total;
}

void selection_prefix(Cpu& c) {
    block(c, selection_prefix_entry, 7);
    const auto records = c.r(4), raw_count = c.r(6);
    const auto group = std::int8_t(c.r(5)), count = std::int8_t(raw_count);
    c.set(3, std::uint32_t(group));
    record_nonzero_byte(c, raw_count);
    const auto group_offset = std::uint32_t(group) * 0x18;
    c.set({{9, group_offset}, {11, 0}});
    const auto row = records + group_offset;
    c.set(3, row);
    auto total = c.u32(row + 8);
    c.set(3, total);
    if (count <= 0) {
        c.finish();
        return;
    }

    block(c, 0x102aeb5c, 4);
    constexpr unsigned batch_size = 8, stride = 4, first_weight = 0xf;
    c.set(5, raw_count - batch_size);
    c.compare(0, count, batch_size);
    const auto weights_to_sum = unsigned(count);
    unsigned used = 0;
    if (weights_to_sum > batch_size) {
        block(c, 0x102aeb6c, 3);
        const auto batch_limit = weights_to_sum - batch_size;
        c.set({{0, batch_limit}, {8, 0}});
        while (true) {
            block(c, 0x102aebcc, 3);
            c.set(5, used);
            c.compare(0, used, batch_limit);
            if (used >= batch_limit) break;
            block(c, 0x102aeb78, 21);
            const auto offset = used * stride;
            const auto weights = row + offset + first_weight;
            used += batch_size;
            c.set({{5, group_offset + offset}, {8, used * stride}, {10, weights}, {11, used}});
            total = sum_selection_weight_batch(c, weights, total, 3, 7, 5);
        }
    }
    block(c, 0x102aebd8, 4);
    c.set({{5, used}, {0, std::uint32_t(count)}, {6, used * stride}});
    while (true) {
        block(c, 0x102aec00, 3);
        c.set(5, used);
        c.compare(0, used, count);
        if (used >= weights_to_sum) break;
        block(c, 0x102aebe8, 6);
        const auto offset = group_offset + used * stride;
        c.set({{5, offset + first_weight}, {6, (used + 1) * stride}, {11, used + 1}});
        const auto weight = c.u8(records + offset + first_weight);
        total += weight;
        c.set({{5, weight}, {3, total}});
        ++used;
    }
    block(c, 0x102aec0c, 1);
    c.finish();
}

void international_competition(Cpu& c) {
    block(c, international_competition_entry, 2);
    const auto competition = c.r(4);
    c.compare_logical(0, competition, 0);
    if (competition) {
        constexpr std::array international_ids{-0x7bc0, -0x7a40, -0x6948, -0x694c, -0x6950,
                                                -0x693c, -0x6a3c, -0x6938, -0x6b00};
        block(c, 0x102aed88, 5);
        auto slot = c.toc(international_ids.front());
        c.set(3, slot);
        const auto id = c.u32(competition);
        c.set(4, id);
        for (unsigned i = 0; i < international_ids.size(); ++i) {
            if (i != 0) {
                block(c, 0x102aed9c + 16 * (i - 1), 4);
                slot = c.toc(international_ids[i]);
                c.set(3, slot);
            }
            const auto international_id = c.u32(slot);
            c.set(0, international_id);
            c.compare(0, id, international_id);
            if (id == international_id) {
                block(c, 0x102aee1c, 2);
                c.set(3, 1);
                c.finish();
                return;
            }
        }
    }
    block(c, 0x102aee24, 2);
    c.set(3, 0);
    c.finish();
}

enum class SelectionAccess { flag, clear_flag, value, address };

template<SelectionAccess Access>
void selection_slot(Cpu& c) {
    constexpr auto entry = Access == SelectionAccess::flag ? selection_flag_entry :
        Access == SelectionAccess::clear_flag ? clear_selection_flag_entry :
        Access == SelectionAccess::value ? selection_value_entry : selection_slot_entry;
    block(c, entry, Access == SelectionAccess::clear_flag ? 10 : 9);
    const auto nation = c.u32(c.r(4) + nation_index_offset);
    c.set(4, nation);
    const auto displacement = std::uint32_t(std::int8_t(c.r(5))) * selection_slot_size;
    c.set(0, displacement);
    const auto records = c.u32(c.r(3) + 4);
    c.set(5, records);
    const auto nation_offset = nation * nation_record_size;
    if constexpr (Access == SelectionAccess::address) {
        c.set(3, records + nation_offset + displacement + selection_slots_offset);
    } else {
        const auto slot = records + nation_offset + displacement;
        c.set(3, slot);
        if constexpr (Access == SelectionAccess::clear_flag) {
            c.set(6, 0);
            c.put8(slot + selection_slots_offset + selection_flag_offset, 0);
        } else {
            constexpr auto field = Access == SelectionAccess::flag ? selection_flag_offset : selection_value_offset;
            c.set(3, c.u8(slot + selection_slots_offset + field));
        }
    }
    c.finish();
}

void assigned_staff(Cpu& c) {
    block(c, assigned_staff_entry, 2);
    const auto nation = c.r(4);
    c.compare_logical(0, nation, 0);
    if (nation) {
        block(c, 0x102b7458, 7);
        const auto nation_id = c.u32(nation + nation_index_offset);
        c.set(0, nation_id);
        const auto records = c.u32(c.r(3) + 4);
        c.set(3, records);
        const auto nation_offset = nation_id * nation_record_size;
        c.set(0, nation_offset);
        c.set(3, records + nation_offset);
        const auto staff = c.u32(records + nation_offset + 4);
        c.set(0, staff);
        c.compare(0, std::int32_t(staff), unassigned);
        if (std::int32_t(staff) > unassigned) {
            block(c, 0x102b7474, 5);
            const auto slot = c.toc(-0x7bbc);
            c.set(3, slot);
            c.set(0, staff * staff_record_size);
            c.set(3, c.u32(slot) + c.r(0));
            c.finish();
            return;
        }
    }
    block(c, 0x102b7488, 2);
    c.set(3, 0);
    c.finish();
}
constexpr auto international_club_entry = 0x102b7c00u, duty_conflict_entry = 0x102b7c70u;
constexpr auto remove_selection_entry = 0x102b8180u, selected_for_nation_entry = 0x102aefb0u;
constexpr auto deduplicate_rosters_entry = 0x102ace30u, drop_roster_player_entry = 0x102b8d60u;
constexpr auto classify_club = 0x100c7d00u;
constexpr int first_all_star_id = -0x7208, second_all_star_id = -0x7204;
constexpr unsigned club_size = 0x248, club_roster = 0x98, club_roster_size = 50;
constexpr unsigned player_nation = 0xc, player_assessment = 0x14;
constexpr unsigned player_national_team = 0x20, player_duty_flags = 0x6a;
constexpr unsigned player_call_up_status = 0x60;

void international_club(Cpu& c) {
    GuestNativeScope scope(c.s, international_club_entry);
    block(c, international_club_entry, 7);
    const auto caller = c.sp(), club = c.r(4), frame = caller - 0x40;
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, club);
    c.put32(caller + 8, c.r(0));
    c.set(3, club);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.call(classify_club, 0x102b7c1c);
    block(c, 0x102b7c1c, 2);
    if (record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b7c24, 2);
        c.set(3, 1);
    } else {
        block(c, 0x102b7c2c, 5);
        c.set(3, c.toc(second_all_star_id));
        const auto id = c.u32(club);
        c.set(4, id);
        auto reserved_id = c.u32(c.r(3));
        c.set(0, reserved_id);
        c.compare(0, id, reserved_id);
        if (id != reserved_id) {
            block(c, 0x102b7c40, 4);
            c.set(3, c.toc(first_all_star_id));
            reserved_id = c.u32(c.r(3));
            c.set(0, reserved_id);
            c.compare(0, id, reserved_id);
        }
        const bool reserved = id == reserved_id;
        block(c, reserved ? 0x102b7c50 : 0x102b7c58, reserved ? 2 : 1);
        c.set(3, reserved);
    }
    block(c, 0x102b7c5c, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

// The tier query returns at most three, so these inlined prefix scans never
// reach the original's generic eight-weight batches. Keep the two scans'
// register effects and accounting at their original boundaries.
std::uint32_t selection_queue_start(Cpu& c, std::uint32_t nation, unsigned tier,
                                    std::uint32_t sum, bool second_pass) {
    const auto entry = second_pass ? 0x102b8340u : 0x102b8280u;
    const unsigned index_reg = second_pass ? 10 : 8;
    const unsigned tier_reg = second_pass ? 3 : 5;
    const unsigned sum_reg = second_pass ? 4 : 9;
    block(c, entry, 4);
    c.set({{6, 0}, {tier_reg, tier}, {7, 0}});
    for (unsigned i = 0; ; ++i) {
        block(c, entry + 0x24, 3);
        c.set(6, i);
        c.compare(0, i, tier);
        if (i == tier) return sum;
        block(c, entry + 0x10, 5);
        const auto weight_offset = 0xf + i * 4;
        c.set({{6, weight_offset}, {7, (i + 1) * 4}});
        const auto weight = c.u8(nation + weight_offset);
        c.set({{6, weight}, {index_reg, i + 1}});
        sum += weight;
        c.set(sum_reg, sum);
    }
}

void remove_from_selection_queue(Cpu& c, std::uint32_t manager, std::uint32_t player,
                                  std::uint32_t nation, std::uint32_t bucket, unsigned tier) {
    block(c, 0x102b81f8, 5);
    const auto base = c.u32(nation + 8);
    c.set(4, base);
    record_nonzero_byte(c, tier, 5);
    c.set({{8, 0}, {9, base}});
    auto offset = base;
    if (tier) {
        block(c, 0x102b820c, 3);
        c.compare(0, tier, 8);
        c.set(5, tier - 8);
        offset = selection_queue_start(c, nation, tier, base, false);
    }

    block(c, 0x102b82b0, 6);
    c.set(5, bucket);
    record_nonzero_byte(c, tier);
    const auto length = c.u8(bucket + 0xe);
    c.set({{0, length}, {10, 0}});
    const auto end = offset + length;
    c.set(0, end);
    auto start = base;
    if (tier) {
        block(c, 0x102b82c8, 4);
        c.set({{6, tier}, {7, tier - 8}});
        c.compare(0, tier, 8);
        start = selection_queue_start(c, nation, tier, base, true);
    }

    block(c, 0x102b8370, 6);
    auto remaining = end - start;
    c.set({{3, remaining}, {7, start}, {6, start * 4}});
    c.s.wr<4>(guest::reg::ctr, remaining);
    c.compare(0, start, end);
    if (std::int32_t(start) >= std::int32_t(end)) return;
    auto index = start;
    do {
        block(c, 0x102b8388, 4);
        auto table = c.u32(manager + 0xc);
        c.set(3, table);
        const auto candidate = c.u32(table + index * 4);
        c.set(3, candidate);
        c.compare_logical(0, candidate, player);
        if (candidate == player) {
            block(c, 0x102b8398, 10);
            c.set(4, c.u8(bucket + 0xe));
            c.set({{3, end * 4}, {0, index * 4}, {4, c.r(4) - 1}});
            c.put8(bucket + 0xe, c.r(4));
            table = c.u32(manager + 0xc);
            c.set({{4, table}, {3, table + end * 4}});
            const auto last_player = c.u32(table + (end - 1) * 4);
            c.set(3, last_player);
            c.put32(table + index * 4, last_player);
            return;
        }
        block(c, 0x102b83c0, 3);
        ++index;
        c.set({{6, index * 4}, {7, index}});
        c.s.wr<4>(guest::reg::ctr, --remaining);
    } while (remaining);
}

void unlink_national_roster(Cpu& c, std::uint32_t player) {
    block(c, 0x102b83cc, 3);
    const auto team = c.u32(player + player_national_team);
    c.set(5, team);
    c.compare_logical(0, team, 0);
    if (!team) return;

    block(c, 0x102b83d8, 3);
    c.set({{4, 0}, {3, 0}});
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102b8418, 3);
        c.set(0, slot);
        c.compare(0, slot, club_roster_size);
        if (slot == club_roster_size) break;
        block(c, 0x102b83e8, 4);
        const auto offset = slot * 4;
        c.set(0, club_roster + offset);
        const auto listed = c.u32(team + club_roster + offset);
        c.set(0, listed);
        c.compare_logical(0, listed, player);
        if (listed == player) {
            block(c, 0x102b83f8, 6);
            c.set({{4, 0}, {0, offset}, {3, team + offset}});
            c.put32(team + club_roster + offset, 0);
            break;
        }
        block(c, 0x102b8410, 2);
        c.set({{3, offset + 4}, {4, slot + 1}});
    }
    block(c, 0x102b8424, 5);
    const auto retained = c.u8(player + player_duty_flags) & 3u;
    c.set({{0, 0}, {3, retained}});
    c.put8(player + player_duty_flags, retained);
    c.put32(player + player_national_team, 0);
}

void call_national_owner(Cpu& c, std::uint32_t entry, std::uint32_t resume, void (*body)(Cpu&)) {
    if (declining || routine_checker || dispatch_probe) {
        c.call(entry, resume);
    } else {
        c.link(resume);
        body(c);
    }
}

void remove_selection(Cpu& c) {
    GuestNativeScope scope(c.s, remove_selection_entry);
    block(c, remove_selection_entry, 11);
    const auto caller = c.sp(), frame = caller - 0x50;
    const auto manager = c.r(3), player = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.put32(caller - 8, c.r(30));
    c.set(30, player);
    c.put32(caller - 12, c.r(29));
    c.set(29, manager);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    const auto nation = c.u32(player + player_nation);
    c.set(5, nation);
    c.compare_logical(0, nation, 0);
    if (nation) {
        block(c, 0x102b81ac, 3);
        const auto assessment = c.u32(player + player_assessment);
        c.set(0, assessment);
        c.compare_logical(0, assessment, 0);
        if (assessment) {
            block(c, 0x102b81bc, 7);
            const auto nation_index = c.u32(nation + nation_index_offset);
            c.set({{0, nation_index}, {6, 0}});
            const auto records = c.u32(manager + 4);
            c.set(5, records);
            const auto offset = nation_index * nation_record_size;
            const auto record = records + offset;
            c.set({{0, offset}, {31, record}, {5, record}});
            constexpr auto resume = 0x102b81d8;
            call_national_owner(c, selection_tier_entry, resume, selection_tier);

            block(c, resume, 8);
            const auto tier = unsigned(std::int8_t(c.r(3)));
            c.set(6, tier);
            const auto profile = c.u32(player + player_assessment);
            c.set(4, profile);
            const auto bucket = record + tier * 4;
            c.set({{0, tier * 4}, {5, bucket}});
            const auto player_score = c.i16(profile + 8);
            c.set(4, std::uint32_t(player_score));
            const auto threshold = c.i16(bucket + 0x10);
            c.set(5, std::uint32_t(threshold));
            c.compare(0, threshold, player_score);
            if (threshold < player_score) remove_from_selection_queue(c, manager, player, record, bucket, tier);
            unlink_national_roster(c, player);
        } else {
            block(c, 0x102b81b8, 1);
        }
    }

    block(c, 0x102b8438, 7);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.finish();
}

void selected_for_nation(Cpu& c) {
    GuestNativeScope scope(c.s, selected_for_nation_entry);
    block(c, selected_for_nation_entry, 8);
    const auto caller = c.sp(), frame = caller - 0x40;
    const auto player = c.r(4), nation = c.r(5), raw_mode = c.r(6);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, player);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto team = c.u32(player + player_national_team);
    c.set(0, team);
    c.compare_logical(0, team, 0);
    if (!team) {
        block(c, 0x102aefd0, 2);
        c.set(3, 0);
    } else {
        block(c, 0x102aefd8, 2);
        const auto mode = std::int8_t(raw_mode);
        if (record_nonzero_byte(c, raw_mode)) {
            block(c, 0x102af008, 3);
            c.compare(0, mode, 1);
            if (mode != 1) {
                block(c, 0x102af03c, 2);
                c.compare(0, mode, 2);
            }
        }
        constexpr std::array call_blocks{0x102aefe0u, 0x102af014u, 0x102af044u};
        bool selected = false;
        if (mode >= 0 && mode < int(call_blocks.size())) {
            const auto pc = call_blocks[mode];
            block(c, pc, 2);
            c.set(3, nation);
            c.call(mode == 2 ? 0x100c7860 : 0x100c76c0, pc + 8);
            block(c, pc + 8, 3);
            const auto current = c.u32(player + player_national_team);
            c.set(0, current);
            c.compare_logical(0, current, c.r(3));
            if (current == c.r(3)) {
                block(c, pc + 20, 3);
                selected = record_nonzero_byte(c, c.u8(player + player_duty_flags) & (mode == 1 ? 8 : 4));
            }
            if (selected) block(c, pc + 32, 2);
        }
        if (!selected) block(c, 0x102af06c, 1);
        c.set(3, selected);
    }

    block(c, 0x102af070, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

void deduplicate_roster(Cpu& c, std::uint32_t team) {
    const auto roster = team + club_roster;
    block(c, 0x102ace6c, 3);
    c.set({{7, roster}, {6, 0}});
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102acedc, 3);
        c.set(0, slot);
        c.compare(0, slot, club_roster_size);
        if (slot == club_roster_size) return;
        block(c, 0x102ace78, 3);
        const auto player = c.u32(roster + slot * 4);
        c.set(8, player);
        c.compare_logical(0, player, 0);
        if (player) {
            block(c, 0x102ace84, 3);
            c.set(4, slot);
            c.compare(0, slot, club_roster_size);
            block(c, 0x102ace90, 7);
            const auto first = slot + 1;
            c.set({{0, first}, {4, 0}, {5, first}, {9, roster + first * 4}});
            for (unsigned later = first; ; ++later) {
                block(c, 0x102acec8, 3);
                c.set(0, later);
                c.compare(0, later, club_roster_size);
                if (later == club_roster_size) break;
                block(c, 0x102aceb0, 3);
                const auto address = roster + later * 4;
                const auto candidate = c.u32(address);
                c.set(0, candidate);
                c.compare_logical(0, candidate, player);
                if (candidate == player) {
                    block(c, 0x102acebc, 1);
                    c.put32(address, 0);
                }
                block(c, 0x102acec0, 2);
                c.set({{5, later + 1}, {9, address + 4}});
            }
        }
        block(c, 0x102aced4, 2);
        c.set({{6, slot + 1}, {7, roster + (slot + 1) * 4}});
    }
}

void deduplicate_rosters(Cpu& c) {
    GuestNativeScope scope(c.s, deduplicate_rosters_entry);
    block(c, deduplicate_rosters_entry, 8);
    const auto caller = c.sp(), frame = caller - 0x40, nation = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, 0);
    c.put32(caller - 8, c.r(30));
    c.set(30, nation);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    for (unsigned team_kind = 0; ; ++team_kind) {
        block(c, 0x102aceec, 3);
        c.set(0, team_kind);
        c.compare(0, team_kind, 2);
        if (team_kind == 2) break;
        block(c, 0x102ace50, 2);
        const bool alternate = record_nonzero_byte(c, team_kind);
        const auto pc = alternate ? 0x102ace64u : 0x102ace58u;
        block(c, pc, 2);
        c.set(3, nation);
        c.call(alternate ? 0x100c7860 : 0x100c76c0, pc + 8);
        if (!alternate) block(c, 0x102ace60, 1);
        deduplicate_roster(c, c.r(3));
        block(c, 0x102acee8, 1);
        c.set(31, team_kind + 1);
    }

    block(c, 0x102acef8, 6);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.finish();
}

void drop_roster_player(Cpu& c) {
    GuestNativeScope scope(c.s, drop_roster_player_entry);
    block(c, drop_roster_player_entry, 10);
    const auto caller = c.sp(), frame = caller - 0x50;
    const auto nation = c.r(4), raw_mode = c.r(5), player = c.r(6);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    const auto tactics_slot = c.toc(-0x7a6c);
    c.set(31, tactics_slot);
    c.put32(caller - 8, c.r(30));
    c.put32(caller - 12, c.r(29));
    c.set(29, player);
    c.put32(caller + 8, c.r(0));
    const auto mode = std::int8_t(raw_mode);
    const bool nonzero = record_nonzero_byte(c, raw_mode);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    if (nonzero) {
        block(c, 0x102b8d88, 3);
        c.compare(0, mode, 1);
    }
    const bool alternate = mode != 0 && mode != 1;
    const auto lookup = alternate ? 0x102b8da4u : 0x102b8d94u;
    block(c, lookup, 2);
    c.set(3, nation);
    c.call(alternate ? 0x100c7860 : 0x100c76c0, lookup + 8);
    block(c, lookup + 8, alternate ? 1 : 2);
    const auto team = c.r(3);
    c.set(30, team);

    for (const unsigned managed : {1u, 0u}) {
        const auto pc = managed ? 0x102b8db0u : 0x102b8dc8u;
        block(c, pc, 6);
        c.set(3, c.u32(tactics_slot));
        c.set({{4, team}, {5, player}, {6, managed}, {7, 1}});
        c.call(0x103afb90, pc + 24);
    }

    block(c, 0x102b8de0, 3);
    c.set({{4, 0}, {3, 0}});
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102b8e38, 3);
        c.set(0, slot);
        c.compare(0, slot, club_roster_size);
        if (slot == club_roster_size) break;
        block(c, 0x102b8df0, 4);
        const auto offset = slot * 4;
        c.set(0, club_roster + offset);
        const auto listed = c.u32(team + club_roster + offset);
        c.set(0, listed);
        c.compare_logical(0, player, listed);
        if (player == listed) {
            block(c, 0x102b8e00, 11);
            c.set({{4, 0}, {0, offset}, {3, team + offset}});
            c.put32(team + club_roster + offset, 0);
            c.put32(player + player_national_team, 0);
            c.put8(player + player_call_up_status, 0);
            const auto flags = c.u8(player + player_duty_flags) & 3u;
            c.set(0, flags);
            c.put8(player + player_duty_flags, flags);
            break;
        }
        block(c, 0x102b8e30, 2);
        c.set({{3, offset + 4}, {4, slot + 1}});
    }

    block(c, 0x102b8e44, 7);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.finish();
}

constexpr auto club_roster_notice_entry = 0x102b1130u, national_roster_notice_entry = 0x102b1be0u;
constexpr auto replacement_notice_entry = 0x102b16d0u;
constexpr auto add_replacement_entry = 0x102b8c50u, replacement_objection_entry = 0x102b8e60u;
constexpr auto create_news = 0x102bdf90u, set_news_field = 0x102cb4b0u, publish_news = 0x102cc140u;

void roster_notice_header(Cpu& c, std::uint32_t news, std::uint32_t player,
                          std::uint32_t pc, unsigned category) {
    block(c, pc, 4);
    c.set({{3, news}, {4, category}, {5, 0}});
    c.call(create_news, pc + 16);
    block(c, pc + 16, 4);
    c.set(5, c.u32(player));
    c.set({{3, news}, {4, 0}});
    c.call(set_news_field, pc + 32);
    for (unsigned field = 1; field <= 3; ++field) {
        const auto field_pc = pc + 32 + (field - 1) * 20;
        block(c, field_pc, 5);
        const auto name = c.u32(player + 0x24 + field * 4);
        c.set({{5, name}, {3, news}, {4, field}});
        c.set(5, c.u32(name + 0x20));
        c.call(set_news_field, field_pc + 20);
    }
}

void set_roster_injury_field(Cpu& c, std::uint32_t news, std::uint32_t player,
                             std::uint32_t injuries, std::uint32_t pc) {
    block(c, pc, 3);
    c.set({{3, c.u32(injuries)}, {4, player}});
    c.call(0x1018c340, pc + 12);
    block(c, pc + 12, 2);
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3)) {
        block(c, pc + 68, 4);
        c.set({{3, news}, {4, 6}, {5, 0}});
        c.call(set_news_field, pc + 84);
        return;
    }

    block(c, pc + 20, 3);
    c.set({{3, c.u32(injuries)}, {4, player}});
    c.call(0x1018c340, pc + 32);
    block(c, pc + 32, 4);
    c.set(4, c.r(3));
    c.set(3, c.u32(injuries));
    c.set(4, c.u8(c.r(4)));
    c.call(0x1018c180, pc + 48);
    block(c, pc + 48, 4);
    c.set({{5, std::uint32_t(std::int8_t(c.r(3)))}, {3, news}, {4, 6}});
    c.call(set_news_field, pc + 64);
    block(c, pc + 64, 1);
}

struct ClubNotice {
    std::uint32_t player, nation, mode, scratch, clubs, news_system, contracts, injuries;
};

std::uint32_t contract_club(Cpu& c, const ClubNotice& n, std::uint32_t pc, unsigned output) {
    block(c, pc, 3);
    c.set({{3, c.u32(n.contracts)}, {4, n.player}});
    c.call(0x10082f20, pc + 12);
    block(c, pc + 12, 3);
    const auto contract = c.r(3);
    c.compare_logical(0, contract, 0);
    c.put32(n.scratch, contract);
    if (!contract) {
        block(c, pc + 44, 1);
        c.set(output, 0);
        return 0;
    }
    block(c, pc + 24, 5);
    const auto index = c.u32(contract + 4);
    c.set(0, index);
    const auto clubs = c.u32(n.clubs);
    c.set({{3, clubs}, {0, index * club_size}});
    const auto club = clubs + index * club_size;
    c.set(output, club);
    return club;
}

bool club_receives_notice(Cpu& c, const ClubNotice& n, std::uint32_t pc) {
    block(c, pc, 2);
    c.set(3, c.u32(n.news_system));
    c.call(0x102cdbf0, pc + 8);
    block(c, pc + 8, 2);
    return record_nonzero_byte(c, c.r(3));
}

bool wants_club_notice(Cpu& c, const ClubNotice& n, std::uint32_t pc) {
    const auto current = c.u32(n.player + 0x24);
    c.set(4, current);
    c.compare_logical(0, current, 0);
    if (current && club_receives_notice(c, n, pc)) return true;
    const auto contracted = contract_club(c, n, pc + 16, 0);
    block(c, pc + 64, 2);
    c.compare_logical(0, contracted, 0);
    if (!contracted) return false;
    contract_club(c, n, pc + 72, 4);
    const bool interested = club_receives_notice(c, n, pc + 120);
    if (!interested) block(c, pc + 136, 1);
    return interested;
}

void club_notice_team_fields(Cpu& c, const ClubNotice& n, std::uint32_t message, std::uint32_t pc) {
    block(c, pc, 2);
    const auto mode = std::int8_t(n.mode);
    if (record_nonzero_byte(c, n.mode)) {
        block(c, pc + 56, 3);
        c.compare(0, mode, 1);
    }
    const auto resolve = mode == 0 ? (pc + 8) : mode == 1 ? (pc + 68) : (pc + 116);
    block(c, resolve, 2);
    c.set(3, n.nation);
    c.call(mode == 0 || mode == 1 ? 0x100c76c0 : 0x100c7860, resolve + 8);
    block(c, resolve + 8, 5);
    const auto team = c.r(3);
    c.set({{4, team}, {3, message}});
    c.set(5, c.u32(team));
    c.set(4, 4);
    c.call(set_news_field, resolve + 28);
    block(c, resolve + 28, 4);
    c.set({{3, message}, {4, 5}, {5, mode == 1}});
    c.call(set_news_field, resolve + 44);
    if (mode == 0 || mode == 1) block(c, resolve + 44, 1);
}

void deliver_club_notice(Cpu& c, const ClubNotice& n, std::uint32_t message, std::uint32_t pc) {
    block(c, pc, 3);
    const auto current = c.u32(n.player + 0x24);
    c.set(5, current);
    c.compare_logical(0, current, 0);
    if (current) {
        block(c, pc + 12, 3);
        c.set({{3, c.u32(n.news_system)}, {4, message}});
        c.call(publish_news, pc + 24);
    }
    const auto contracted = contract_club(c, n, pc + 24, 3);
    block(c, pc + 72, 3);
    const auto current_after_send = c.u32(n.player + 0x24);
    c.set(0, current_after_send);
    c.compare_logical(0, contracted, current_after_send);
    if (contracted == current_after_send) return;
    contract_club(c, n, pc + 84, 5);
    block(c, pc + 132, 3);
    c.set({{3, c.u32(n.news_system)}, {4, message}});
    c.call(publish_news, pc + 144);
}

void club_roster_notice(Cpu& c) {
    GuestNativeScope scope(c.s, club_roster_notice_entry);
    block(c, club_roster_notice_entry, 15);
    const auto caller = c.sp(), frame = caller - 0x140;
    const auto player = c.r(4), nation = c.r(5), mode = c.r(6);
    c.set(0, c.lr());
    guest::transfer_saved_registers<24>(c, caller);
    c.set(24, player);
    const auto scratch = c.toc(-0x7b78);
    c.set(27, scratch);
    const auto clubs = c.toc(-0x7be8);
    c.set({{28, clubs}, {25, nation}});
    const auto news_system = c.toc(-0x7bf0);
    c.set({{29, news_system}, {26, mode}});
    const auto contracts = c.toc(-0x7b7c);
    c.set(30, contracts);
    const auto injuries = c.toc(-0x7ba0);
    c.set(31, injuries);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const ClubNotice n{player, nation, mode, scratch, clubs, news_system, contracts, injuries};
    if (wants_club_notice(c, n, 0x102b116c)) {
        const auto message = frame + 0x38;
        roster_notice_header(c, message, player, 0x102b11f8, 0x20);
        club_notice_team_fields(c, n, message, 0x102b1254);
        set_roster_injury_field(c, message, player, injuries, 0x102b12f4);
        deliver_club_notice(c, n, message, 0x102b1348);
    }
    block(c, 0x102b13d8, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<24, true>(c, caller);
    c.finish();
}

void replacement_notice(Cpu& c) {
    GuestNativeScope scope(c.s, replacement_notice_entry);
    block(c, replacement_notice_entry, 14);
    const auto caller = c.sp(), frame = caller - 0x140;
    const auto player = c.r(4), nation = c.r(5), mode = c.r(6);
    c.set(0, c.lr());
    guest::transfer_saved_registers<25>(c, caller);
    c.set(25, player);
    const auto scratch = c.toc(-0x7b78);
    c.set(28, scratch);
    const auto clubs = c.toc(-0x7be8);
    c.set({{29, clubs}, {26, nation}});
    const auto news_system = c.toc(-0x7bf0);
    c.set({{30, news_system}, {27, mode}});
    const auto contracts = c.toc(-0x7b7c);
    c.set(31, contracts);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    const ClubNotice n{player, nation, mode, scratch, clubs, news_system, contracts, 0};
    if (wants_club_notice(c, n, 0x102b1708)) {
        const auto message = frame + 0x38;
        roster_notice_header(c, message, player, 0x102b1794, 0x21);
        club_notice_team_fields(c, n, message, 0x102b17f0);
        deliver_club_notice(c, n, message, 0x102b1890);
    }
    block(c, 0x102b1920, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<25, true>(c, caller);
    c.finish();
}

void add_replacement_to_roster(Cpu& c) {
    GuestNativeScope scope(c.s, add_replacement_entry);
    block(c, add_replacement_entry, 11);
    const auto caller = c.sp(), frame = caller - 0x50;
    const auto nation = c.r(4), raw_mode = c.r(5), player = c.r(6);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, player);
    c.put32(caller - 8, c.r(30));
    const auto today = c.toc(-0x7b80);
    c.set(30, today);
    c.put32(caller - 12, c.r(29));
    c.set(29, raw_mode);
    c.put32(caller + 8, c.r(0));
    const auto mode = std::int8_t(raw_mode);
    const bool non_primary = record_nonzero_byte(c, raw_mode);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    if (non_primary) {
        block(c, 0x102b8c7c, 3);
        c.compare(0, mode, 1);
    }
    const bool alternate = mode != 0 && mode != 1;
    const auto resolve = alternate ? 0x102b8c98u : 0x102b8c88u;
    block(c, resolve, 2);
    c.set(3, nation);
    c.call(alternate ? 0x100c7860 : 0x100c76c0, resolve + 8);
    block(c, resolve + 8, alternate ? 1 : 2);
    const auto team = c.r(3);
    c.set(6, team);

    block(c, 0x102b8ca4, 2);
    if (record_nonzero_byte(c, raw_mode)) {
        block(c, 0x102b8cac, 3);
        c.compare(0, mode, 2);
    }
    const auto duty_flag = mode == 0 || mode == 2 ? 4u : 8u;
    block(c, duty_flag == 4 ? 0x102b8cb8 : 0x102b8cc0, duty_flag == 4 ? 2 : 1);
    c.set(4, duty_flag);
    block(c, 0x102b8cc4, 3);
    c.set({{5, 0}, {3, 0}});
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102b8d2c, 3);
        c.set(0, slot);
        c.compare(0, slot, club_roster_size);
        if (slot == club_roster_size) break;
        block(c, 0x102b8cd0, 4);
        const auto offset = slot * 4;
        c.set(0, club_roster + offset);
        const auto occupant = c.u32(team + club_roster + offset);
        c.set(0, occupant);
        c.compare_logical(0, occupant, 0);
        if (!occupant) {
            block(c, 0x102b8ce0, 15);
            c.set({{0, 0xb}, {5, team + offset}, {3, player}});
            c.put32(team + club_roster + offset, player);
            c.put32(player + player_national_team, team);
            c.set(5, c.u16(today + 2));
            c.put16(player + 0x3e, c.r(5));
            c.set(5, std::uint32_t(c.i16(today)));
            c.put16(player + 0x3c, c.r(5));
            c.set(5, c.u8(today + 4));
            c.put8(player + 0x40, c.r(5));
            c.put8(player + player_call_up_status, 0xb);
            c.call(0x100ce200, 0x102b8d1c);
            block(c, 0x102b8d1c, 1);
            break;
        }
        block(c, 0x102b8d24, 2);
        c.set({{3, offset + 4}, {5, slot + 1}});
    }
    block(c, 0x102b8d38, 7);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.finish();
}

void replacement_objection(Cpu& c) {
    GuestNativeScope scope(c.s, replacement_objection_entry);
    block(c, replacement_objection_entry, 7);
    const auto caller = c.sp(), frame = caller - 0x40, player = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, player);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(3, c.u32(player + player_nation));
    c.call(0x100c76c0, 0x102b8e7c);
    block(c, 0x102b8e7c, 4);
    const auto team = c.r(3);
    c.set({{0, team}, {3, player}, {4, team}});
    c.call(0x100da050, 0x102b8e8c);
    block(c, 0x102b8e8c, 10);
    const bool objects = std::int8_t(c.r(3)) != 0;
    c.set({{0, objects}, {3, objects}});
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

bool managed_notice_team(Cpu& c, std::uint32_t pc) {
    block(c, pc, 5);
    c.set({{4, 0}, {5, 1}, {6, 0}, {7, 0}});
    c.call(0x1014c2e0, pc + 20);
    block(c, pc + 20, 2);
    return record_nonzero_byte(c, c.r(3));
}

void national_roster_notice(Cpu& c) {
    GuestNativeScope scope(c.s, national_roster_notice_entry);
    block(c, national_roster_notice_entry, 12);
    const auto caller = c.sp(), frame = caller - 0x150, news = frame + 0x38;
    const auto player = c.r(4), nation = c.r(5), raw_mode = c.r(6), reason = c.r(7);
    c.set(0, c.lr());
    guest::transfer_saved_registers<23>(c, caller);
    c.set(30, raw_mode);
    const auto news_system = c.toc(-0x7bf0);
    c.set(31, news_system);
    const auto injuries = c.toc(-0x7ba0);
    c.set({{28, injuries}, {23, player}, {29, nation}, {24, reason}});
    c.put32(caller + 8, c.r(0));
    const auto mode = std::int8_t(raw_mode);
    const bool nonzero = record_nonzero_byte(c, raw_mode);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    if (nonzero) {
        block(c, 0x102b1c28, 3);
        c.compare(0, mode, 1);
    }
    const bool alternate = mode != 0 && mode != 1;
    const auto resolve = mode == 0 ? 0x102b1c10u : mode == 1 ? 0x102b1c34u : 0x102b1c4cu;
    block(c, resolve, 2);
    c.set(3, nation);
    c.call(alternate ? 0x100c7860 : 0x100c76c0, resolve + 8);
    block(c, resolve + 8, alternate ? 3 : 4);
    const auto team = c.r(3);
    const unsigned squad_mask = mode == 1 ? 8 : 4;
    c.set({{26, mode == 1}, {27, team}, {25, squad_mask}});
    roster_notice_header(c, news, player, 0x102b1c60, 0x22);
    block(c, 0x102b1cbc, 4);
    c.set(5, c.u32(team));
    c.set({{3, news}, {4, 4}});
    c.call(set_news_field, 0x102b1ccc);
    block(c, 0x102b1ccc, 4);
    c.set({{3, news}, {5, mode == 1}, {4, 5}});
    c.call(set_news_field, 0x102b1cdc);
    set_roster_injury_field(c, news, player, injuries, 0x102b1cdc);

    block(c, 0x102b1d30, 4);
    c.set({{3, news}, {4, 7}, {5, 0}});
    c.call(set_news_field, 0x102b1d40);
    block(c, 0x102b1d40, 4);
    c.set({{3, team}, {4, squad_mask}, {5, 0}});
    c.call(0x100c9070, 0x102b1d50);
    const auto squad_count = std::uint32_t(std::int8_t(c.r(3)));
    const std::array fields{squad_count, std::uint32_t(std::int8_t(reason)), std::uint32_t(mode)};
    for (unsigned field = 0; field < fields.size(); ++field) {
        const auto pc = 0x102b1d50 + field * 16;
        block(c, pc, 4);
        c.set({{5, fields[field]}, {3, news}, {4, 8 + field}});
        c.call(set_news_field, pc + 16);
    }
    block(c, 0x102b1d80, 4);
    c.set(5, c.u32(nation + nation_index_offset));
    c.set({{3, news}, {4, 11}});
    c.call(set_news_field, 0x102b1d90);
    block(c, 0x102b1d90, 6);
    c.set({{3, team}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
    c.call(0x1014c2e0, 0x102b1da8);
    block(c, 0x102b1da8, 2);
    if (record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b1db0, 4);
        c.set({{3, c.u32(news_system)}, {5, team}, {4, news}});
        c.call(publish_news, 0x102b1dc0);
        block(c, 0x102b1dc0, 1);
    } else {
        block(c, 0x102b1dc4, 2);
        c.set(3, nation);
        c.call(0x100c76c0, 0x102b1dcc);
        if (managed_notice_team(c, 0x102b1dcc)) {
            block(c, 0x102b1de8, 2);
            c.set(3, nation);
            c.call(0x100c76c0, 0x102b1df0);
            block(c, 0x102b1df0, 4);
            c.set(5, c.r(3));
            c.set({{3, c.u32(news_system)}, {4, news}});
            c.call(publish_news, 0x102b1e00);
        }
    }
    block(c, 0x102b1e00, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<23, true>(c, caller);
    c.finish();
}

struct DutyQuery {
    Cpu& c;
    std::uint32_t frame, manager, player, date, requested_club, label, competition;
    std::uint32_t first_star, second_star, shared_label, clubs, source;
    std::uint32_t list() const { return frame + 0x80; }
};

enum class DutyLabel : unsigned { fixture = 0x7c62, roster = 0x7c8d, all_star = 0x7cb7 };

void label_duty(const DutyQuery& q, std::uint32_t pc, DutyLabel label) {
    auto& c = q.c;
    block(c, pc, 4);
    const auto output = label == DutyLabel::all_star ? q.shared_label : q.label;
    c.set({{3, output}, {4, q.source + unsigned(label)}, {5, q.source + 0x7c8c}});
    c.call(0x10727890, pc + 16);
}

std::uint32_t end_duty(const DutyQuery& q, std::uint32_t pc, bool team) {
    auto& c = q.c;
    block(c, pc, team ? 4 : 3);
    if (team) c.set(21, c.u32(q.player + player_national_team));
    c.set({{3, q.list()}, {4, UINT32_MAX}});
    const auto resume = pc + (team ? 16 : 12);
    c.call(0x10738c20, resume);
    block(c, resume, resume == 0x102b8160 ? 1 : 2);
    return team ? c.r(21) : 0;
}

enum class RequestDisposition { eligible, national, all_star };

RequestDisposition ignored_request(const DutyQuery& q) {
    auto& c = q.c;
    block(c, 0x102b7cb4, 2);
    c.compare_logical(0, q.requested_club, 0);
    if (q.requested_club) {
        block(c, 0x102b7cbc, 2);
        c.set(3, q.requested_club);
        c.call(classify_club, 0x102b7cc4);
        block(c, 0x102b7cc4, 2);
        if (record_nonzero_byte(c, c.r(3))) return RequestDisposition::national;
    }
    block(c, 0x102b7ce0, 2);
    c.compare_logical(0, q.requested_club, 0);
    if (!q.requested_club) return RequestDisposition::eligible;
    block(c, 0x102b7ce8, 4);
    const auto id = c.u32(q.requested_club);
    c.set(3, id);
    auto reserved = c.u32(q.second_star);
    c.set(0, reserved);
    c.compare(0, id, reserved);
    if (id != reserved) {
        block(c, 0x102b7cf8, 3);
        reserved = c.u32(q.first_star);
        c.set(0, reserved);
        c.compare(0, id, reserved);
    }
    return id == reserved ? RequestDisposition::all_star : RequestDisposition::eligible;
}

std::uint32_t build_duty_window(const DutyQuery& q) {
    auto& c = q.c;
    const auto frame = q.frame;
    block(c, 0x102b7d18, 4);
    c.set({{4, q.date}, {3, frame + 0x60}, {5, 1}});
    c.call(0x10717b20, 0x102b7d28);
    block(c, 0x102b7d28, 10);
    c.set(5, std::uint32_t(c.i16(frame + 0x60)));
    c.set(4, q.date);
    c.set(6, c.u16(frame + 0x62));
    c.set(3, frame + 0x58);
    c.set(0, c.u8(frame + 0x64));
    c.put16(frame + 0x78, c.r(5));
    c.set(5, 1);
    c.put16(frame + 0x7a, c.r(6));
    c.put8(frame + 0x7c, c.r(0));
    c.call(0x10717890, 0x102b7d50);

    block(c, 0x102b7d50, 9);
    const auto national_team = c.u32(q.player + player_national_team);
    c.set(8, national_team);
    c.set(4, std::uint32_t(c.i16(frame + 0x58)));
    c.set(3, c.u16(frame + 0x5a));
    c.compare_logical(0, national_team, 0);
    c.set(0, c.u8(frame + 0x5c));
    c.put16(frame + 0x70, c.r(4));
    c.put16(frame + 0x72, c.r(3));
    c.put8(frame + 0x74, c.r(0));
    return national_team;
}

bool list_next(const DutyQuery& q, std::uint32_t pc, std::uint32_t list) {
    auto& c = q.c;
    block(c, pc, 2);
    c.set(3, list);
    c.call(0x10738e00, pc + 8);
    block(c, pc + 8, 2);
    c.compare_logical(0, c.r(3), 0);
    return c.r(3) != 0;
}

bool fixture_conflict(const DutyQuery& q, std::uint32_t national_team) {
    auto& c = q.c;
    const auto frame = q.frame;
    block(c, 0x102b7d74, 23);
    const auto flags = c.u8(q.player + 0x6a);
    c.set({{0, flags}, {4, std::uint32_t(-2)}});
    const auto lower_day = std::uint32_t(c.i16(frame + 0x78));
    c.set({{3, lower_day}, {9, q.list()}, {5, std::uint32_t(std::int8_t(flags))}});
    c.put32(frame + 0x38, c.r(4));
    const bool reserve_team = (flags & 4) != 0;
    c.set(5, reserve_team);
    const auto fixture_slot = c.toc(-0x7a60);
    const unsigned check_roster = !reserve_team;
    c.set({{11, fixture_slot}, {26, check_roster}});
    const auto upper_day = std::uint32_t(c.i16(frame + 0x70));
    c.set({{0, upper_day}, {4, check_roster}});
    c.set(5, c.u16(frame + 0x7a));
    c.set(4, check_roster ? 31 : 32);
    c.set(7, c.u16(frame + 0x72));
    c.set({{4, reserve_team}, {10, UINT32_MAX}, {6, reserve_team}});
    c.put32(frame + 0x3c, c.r(6));
    c.set({{4, std::uint16_t(lower_day)}, {6, std::uint16_t(upper_day)}});
    c.set(3, c.u32(fixture_slot));
    c.set(8, c.u32(national_team));
    fix_man::call_copy_range_fixtures(c, 0x102b7dd0);

    block(c, 0x102b7dd0, 2);
    const auto count = std::uint16_t(c.r(3));
    c.set(0, count);
    const auto high = c.cr(0) & 0xf0;
    c.compare(0, count, 0);
    c.set_cr(0, high | c.cr(0));
    if (!count) return false;
    block(c, 0x102b7dd8, 2);
    c.compare_logical(0, q.competition, 0);
    if (!q.competition) {
        block(c, 0x102b7e40, 2);
        c.compare_logical(0, q.label, 0);
        if (q.label) label_duty(q, 0x102b7e48, DutyLabel::fixture);
        c.set(3, end_duty(q, 0x102b7e58, true));
        return true;
    }
    block(c, 0x102b7de0, 3);
    c.set(0, c.u32(q.list() + 4));
    c.put32(q.list() + 12, c.r(0));
    block(c, 0x102b7e28, 1);
    while (list_next(q, 0x102b7e2c, q.list())) {
        block(c, 0x102b7dec, 3);
        const auto competition = c.u32(c.r(3) + 0x14);
        c.set(0, competition);
        c.compare_logical(0, competition, q.competition);
        if (competition != q.competition) continue;
        block(c, 0x102b7df8, 2);
        c.compare_logical(0, q.label, 0);
        if (q.label) label_duty(q, 0x102b7e00, DutyLabel::fixture);
        c.set(3, end_duty(q, 0x102b7e10, true));
        return true;
    }
    block(c, 0x102b7e3c, 1);
    return false;
}

template<unsigned Scratch = 3, unsigned Result = 0>
void publish_day_order(Cpu& c, std::int16_t earlier, std::int16_t later) {
    // The original's signed-day comparison leaves the xor half and carry
    // live, even though the actual decision is an ordinary signed comparison.
    const auto bits = std::int32_t(earlier) ^ std::int32_t(later);
    c.set(Scratch, std::uint32_t(bits >> 1));
    c.s.wr<1>(guest::reg::xer_ca, bits < 0 && (bits & 1));
    c.set(Result, earlier < later);
}

bool roster_date_precedes_query(const DutyQuery& q, std::uint32_t roster) {
    auto& c = q.c;
    const auto frame = q.frame;
    block(c, 0x102b7ebc, 8);
    c.set(4, c.u32(roster + 8));
    c.set(0, c.u32(roster + 12));
    c.put32(frame + 0x50, c.r(4));
    const auto date_year = c.u16(q.date + 2);
    c.set(3, date_year);
    const auto roster_year = c.u16(frame + 0x52);
    c.set(4, roster_year);
    c.put32(frame + 0x54, c.r(0));
    c.compare_logical(0, roster_year, date_year);
    if (roster_year < date_year) {
        block(c, 0x102b7edc, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102b7ee4, 1);
        if (roster_year > date_year) {
            block(c, 0x102b7ee8, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102b7ef0, 8);
            const auto roster_day = c.i16(frame + 0x50);
            c.set(0, std::uint32_t(roster_day));
            const auto date_day = c.i16(q.date);
            c.set(4, std::uint32_t(date_day));
            publish_day_order(c, roster_day, date_day);
        }
    }
    block(c, 0x102b7f10, 2);
    return record_nonzero_byte(c, c.r(0));
}

bool roster_conflict(const DutyQuery& q) {
    auto& c = q.c;
    block(c, 0x102b7e70, 3);
    const auto roster_list = c.u32(q.manager);
    c.set(3, roster_list);
    c.compare_logical(0, roster_list, 0);
    if (!roster_list) return false;
    block(c, 0x102b7e7c, 2);
    if (record_nonzero_byte(c, c.r(26))) return false;
    block(c, 0x102b7e84, 3);
    c.set(0, c.u32(roster_list + 4));
    c.put32(roster_list + 12, c.r(0));
    while (true) {
        block(c, 0x102b7f48, 2);
        c.set(3, c.u32(q.manager));
        c.call(0x10738e00, 0x102b7f50);
        block(c, 0x102b7f50, 2);
        const auto roster = c.r(3);
        c.compare_logical(0, roster, 0);
        if (!roster) return false;

        block(c, 0x102b7e90, 5);
        const auto team = c.u32(q.player + player_national_team);
        c.set(4, team);
        const auto roster_id = c.u32(roster);
        c.set(5, roster_id);
        const auto team_id = c.u32(team);
        c.set(0, team_id);
        c.compare(0, roster_id, team_id);
        if (roster_id != team_id) continue;
        block(c, 0x102b7ea4, 2);
        c.compare_logical(0, q.competition, 0);
        if (q.competition) {
            block(c, 0x102b7eac, 4);
            const auto roster_competition = c.u32(roster + 4);
            c.set(4, roster_competition);
            const auto requested = c.u32(q.competition);
            c.set(0, requested);
            c.compare(0, roster_competition, requested);
            if (roster_competition != requested) continue;
        }
        if (!roster_date_precedes_query(q, roster)) continue;
        block(c, 0x102b7f18, 2);
        c.compare_logical(0, q.label, 0);
        if (q.label) label_duty(q, 0x102b7f20, DutyLabel::roster);
        c.set(3, end_duty(q, 0x102b7f30, true));
        return true;
    }
}

bool all_star_window(const DutyQuery& q) {
    auto& c = q.c;
    const auto frame = q.frame;
    block(c, 0x102b7f58, 8);
    const auto calendar_index = c.toc(-0x6868);
    c.set(3, calendar_index);
    const auto calendars = c.toc(-0x7b5c);
    c.set(4, calendars);
    c.set(0, c.u32(calendar_index));
    c.set(3, c.u32(calendars));
    c.set(0, c.r(0) * 4);
    const auto calendar = c.u32(c.r(3) + c.r(0));
    c.set(4, calendar);
    c.compare_logical(0, calendar, 0);
    if (!calendar) return false;
    block(c, 0x102b7f78, 9);
    const auto calendar_date = c.u32(calendar + 0xa0);
    c.set({{6, calendar_date}, {3, frame + 0x68}});
    const auto year = c.i16(calendar + 0x40);
    c.set(0, std::uint32_t(year));
    const auto year_delta = c.i8(calendar_date + 6);
    c.set(5, std::uint8_t(year_delta));
    c.set(4, std::uint32_t(c.i16(calendar_date + 4)));
    c.set({{5, std::uint32_t(year_delta)}, {0, std::uint32_t(year + year_delta)}, {5, std::uint16_t(year + year_delta)}});
    c.call(0x107156b0, 0x102b7f9c);

    block(c, 0x102b7f9c, 3);
    const auto club = c.u32(q.player + 0x24);
    c.set(3, club);
    c.compare_logical(0, club, 0);
    if (!club) return false;
    block(c, 0x102b7fa8, 3);
    const auto nation = c.u32(club + 0x30);
    c.set(4, nation);
    c.compare_logical(0, nation, 0);
    if (!nation) return false;
    block(c, 0x102b7fb4, 5);
    c.set(3, c.toc(-0x7b70));
    const auto id = c.u32(nation);
    c.set(4, id);
    const auto selected_nation = c.u32(c.r(3));
    c.set(0, selected_nation);
    c.compare(0, id, selected_nation);
    if (id != selected_nation) return false;

    block(c, 0x102b7fc8, 8);
    c.set(3, c.u32(frame + 0x78));
    c.set(0, c.u32(frame + 0x7c));
    c.put32(frame + 0x48, c.r(3));
    const auto deadline_year = c.u16(frame + 0x6a);
    c.set(5, deadline_year);
    const auto lower_year = c.u16(frame + 0x4a);
    c.set(3, lower_year);
    c.put32(frame + 0x4c, c.r(0));
    c.compare_logical(0, lower_year, deadline_year);
    if (lower_year > deadline_year) {
        block(c, 0x102b7fe8, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102b7ff0, 1);
        if (lower_year < deadline_year) {
            block(c, 0x102b7ff4, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102b7ffc, 1);
            const auto lower_day = c.i16(frame + 0x48);
            c.set(4, std::uint32_t(lower_day));
            block(c, 0x102b8000, 9);
            const auto deadline_day = c.i16(frame + 0x68);
            c.set(0, std::uint32_t(deadline_day));
            publish_day_order(c, deadline_day, lower_day);
        }
    }
    if (lower_year != deadline_year) block(c, 0x102b801c, 2);
    if (record_nonzero_byte(c, c.r(0))) return false;

    block(c, 0x102b8024, 7);
    c.set(3, c.u32(frame + 0x70));
    c.set(0, c.u32(frame + 0x74));
    c.put32(frame + 0x40, c.r(3));
    const auto upper_year = c.u16(frame + 0x42);
    c.set(3, upper_year);
    c.put32(frame + 0x44, c.r(0));
    c.compare_logical(0, upper_year, deadline_year);
    if (upper_year < deadline_year) {
        block(c, 0x102b8040, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102b8048, 1);
        if (upper_year > deadline_year) {
            block(c, 0x102b804c, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102b8054, 8);
            const auto upper_day = c.i16(frame + 0x40);
            c.set(0, std::uint32_t(upper_day));
            const auto deadline_day = c.i16(frame + 0x68);
            c.set(4, std::uint32_t(deadline_day));
            publish_day_order(c, upper_day, deadline_day);
        }
    }
    block(c, 0x102b8074, 2);
    return !record_nonzero_byte(c, c.r(0));
}

std::uint32_t all_star_club(const DutyQuery& q) {
    auto& c = q.c;
    block(c, 0x102b807c, 10);
    const auto first = c.u32(q.first_star);
    c.set({{3, first}, {7, 0}});
    const auto second = c.u32(q.second_star);
    c.set({{0, second}, {4, 0}, {3, first * club_size}});
    const auto clubs = c.u32(q.clubs);
    c.set({{5, clubs}, {0, second * club_size}, {6, clubs + first * club_size}, {5, clubs + second * club_size}});
    for (unsigned row = 0; ; ++row) {
        block(c, 0x102b8148, 3);
        c.set(0, row);
        c.compare(0, row, 50);
        if (row == 50) return end_duty(q, 0x102b8154, false);
        block(c, 0x102b80a8, 4);
        const auto offset = club_roster + row * 4;
        c.set(3, offset);
        const auto first_player = c.u32(clubs + first * club_size + offset);
        c.set(0, first_player);
        c.compare_logical(0, first_player, q.player);
        const bool first_match = first_player == q.player;
        bool match = first_match;
        if (!match) {
            block(c, 0x102b80f8, 3);
            const auto second_player = c.u32(clubs + second * club_size + offset);
            c.set(0, second_player);
            c.compare_logical(0, second_player, q.player);
            match = second_player == q.player;
        }
        if (match) {
            const auto branch = first_match ? 0x102b80b8u : 0x102b8104u;
            block(c, branch, 2);
            c.compare_logical(0, q.label, 0);
            if (q.label) label_duty(q, branch + 8, DutyLabel::all_star);
            const auto dispose = branch + 24;
            block(c, dispose, 7);
            c.set(0, c.u32(first_match ? q.first_star : q.second_star));
            c.set(3, q.list());
            c.set(5, c.u32(q.clubs));
            c.set({{4, UINT32_MAX}, {0, c.r(0) * club_size}});
            c.set(21, c.r(5) + c.r(0));
            c.call(0x10738c20, dispose + 28);
            block(c, dispose + 28, 2);
            return c.r(21);
        }
        block(c, 0x102b8140, 2);
        c.set({{4, (row + 1) * 4}, {7, row + 1}});
    }
}

std::uint32_t resolve_duty(const DutyQuery& q) {
    auto& c = q.c;
    switch (ignored_request(q)) {
    case RequestDisposition::national: return end_duty(q, 0x102b7ccc, false);
    case RequestDisposition::all_star: return end_duty(q, 0x102b7d04, false);
    case RequestDisposition::eligible: break;
    }
    if (const auto national_team = build_duty_window(q)) {
        if (fixture_conflict(q, national_team) || roster_conflict(q)) return c.r(3);
    }
    if (all_star_window(q)) return all_star_club(q);
    return end_duty(q, 0x102b8154, false);
}

void duty_conflict(Cpu& c) {
    GuestNativeScope scope(c.s, duty_conflict_entry);
    block(c, duty_conflict_entry, 17);
    const auto caller = c.sp(), frame = caller - 0xc0;
    const auto manager = c.r(3), player = c.r(4), date = c.r(5), club = c.r(6), label = c.r(7), competition = c.r(8);
    c.set(0, c.lr());
    guest::transfer_saved_registers<21>(c, caller);
    const auto first_star = c.toc(first_all_star_id);
    c.set({{27, first_star}, {21, manager}});
    const auto second_star = c.toc(second_all_star_id);
    c.set({{28, second_star}, {22, player}});
    const auto shared_label = c.toc(-0x7bb8);
    c.set({{29, shared_label}, {23, date}});
    const auto clubs = c.toc(-0x7be8);
    c.set({{30, clubs}, {26, club}});
    const auto source = c.toc(-0x513c);
    c.set({{31, source}, {24, label}, {25, competition}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const DutyQuery query{c, frame, manager, player, date, club, label, competition,
                         first_star, second_star, shared_label, clubs, source};
    c.set(3, query.list());
    c.link(0x102b7cb4);
    c.set(0, 0);
    for (unsigned offset : {4u, 8u, 12u}) c.put32(query.list() + offset, 0);
    c.put16(query.list(), 0);
    c.s.charge(6); // The original inlines its temporary list constructor.

    c.set(3, resolve_duty(query));
    block(c, 0x102b8164, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<21, true>(c, caller);
    c.finish();
}

constexpr auto injured_selection_entry = 0x102b8460u, automatic_replacement_entry = 0x102b8850u;
void automatic_replacement(Cpu& c);

struct InjuredSelection {
    std::uint32_t frame, manager, player, team, nation, record, today, tactics;
    unsigned mode;
};

void report_missing_injury_team(Cpu& c, std::uint32_t frame, std::uint32_t source, std::uint32_t buffer) {
    block(c, 0x102b84a0, 6);
    c.set({{3, source + 0x37}, {6, frame + 0x50}, {7, frame + 0x48}, {4, 0}, {5, 0}});
    c.call(0x10739890, 0x102b84b8);
    block(c, 0x102b84b8, 1);
    c.call(0x10768810, 0x102b84bc);
    block(c, 0x102b84bc, 7);
    c.set({{5, c.r(3)}, {3, buffer}, {4, source + 0x4a}, {6, frame + 0x50}, {7, frame + 0x48}, {8, 0x1df8}});
    c.call(0x1077b720, 0x102b84d8);
    block(c, 0x102b84d8, 4);
    c.set({{4, buffer}, {3, source + 0x57}, {5, 0}});
    c.call(0x10769b60, 0x102b84e8);
    block(c, 0x102b84e8, 4);
    c.set(3, c.toc(-0x7bac));
    c.set(0, 0);
    c.put8(c.r(3), 0);
}

unsigned injured_team_mode(Cpu& c, std::uint32_t player, std::uint32_t team) {
    block(c, 0x102b8520, 2);
    c.set(3, team);
    c.call(0x100ce250, 0x102b8528);
    block(c, 0x102b8528, 2);
    if (record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b8530, 2);
        c.set(29, 2);
        return 2;
    }
    block(c, 0x102b8538, 3);
    const bool reserve = record_nonzero_byte(c, c.u8(player + player_duty_flags) & 8u);
    block(c, reserve ? 0x102b8544 : 0x102b854c, 2);
    c.set(29, reserve);
    return reserve;
}

bool injury_date_before(Cpu& c, std::uint32_t pc, std::uint16_t left_year, std::uint16_t right_year,
                        std::uint32_t left_date, std::uint32_t right_date) {
    if (left_year < right_year) {
        block(c, pc, 2);
        c.set(0, 1);
    } else {
        block(c, pc + 8, 1);
        if (left_year > right_year) {
            block(c, pc + 12, 2);
            c.set(0, 0);
        } else {
            block(c, pc + 20, 8);
            const auto left_day = c.i16(left_date);
            c.set(0, std::uint32_t(left_day));
            const auto right_day = c.i16(right_date);
            c.set(4, std::uint32_t(right_day));
            publish_day_order(c, left_day, right_day);
        }
    }
    block(c, pc + 52, 2);
    return record_nonzero_byte(c, c.r(0));
}

bool injured_selection_in_window(Cpu& c, const InjuredSelection& n, std::uint32_t slot) {
    block(c, 0x102b85c4, 11);
    c.set(0, n.mode);
    c.set(3, c.u32(n.today));
    c.set(26, n.mode * selection_slot_size);
    c.set(0, c.u32(n.today + 4));
    c.put32(n.frame + 0x40, c.r(3));
    c.set(3, slot);
    const auto today_year = c.u16(n.frame + 0x42);
    c.set(5, today_year);
    const auto deadline_year = c.u16(slot + 0x42);
    c.set(4, deadline_year);
    c.put32(n.frame + 0x44, c.r(0));
    c.compare_logical(0, today_year, deadline_year);
    return injury_date_before(c, 0x102b85f0, today_year, deadline_year, n.frame + 0x40, slot + 0x40);
}

bool retained_in_injury_list(Cpu& c, const InjuredSelection& n) {
    block(c, 0x102b862c, 4);
    const auto list = c.u32(n.manager);
    c.set(3, list);
    const auto team = c.u32(n.player + player_national_team);
    c.set(28, team);
    c.compare_logical(0, list, 0);
    bool retained = false;
    if (list) {
        block(c, 0x102b863c, 3);
        c.set(0, c.u32(list + 4));
        c.put32(list + 12, c.r(0));
        block(c, 0x102b86c0, 1);
        for (;;) {
            block(c, 0x102b86c4, 2);
            c.set(3, c.u32(n.manager));
            c.call(0x10738e00, 0x102b86cc);
            block(c, 0x102b86cc, 2);
            const auto item = c.r(3);
            c.compare_logical(0, item, 0);
            if (!item) break;

            block(c, 0x102b864c, 4);
            const auto listed = c.u32(item);
            c.set(4, listed);
            const auto team_id = c.u32(team);
            c.set(0, team_id);
            c.compare(0, listed, team_id);
            if (listed != team_id) continue;

            block(c, 0x102b865c, 8);
            c.set(4, c.u32(item + 8));
            c.set(0, c.u32(item + 12));
            c.put32(n.frame + 0x38, c.r(4));
            const auto today_year = c.u16(n.today + 2);
            c.set(3, today_year);
            const auto item_year = c.u16(n.frame + 0x3a);
            c.set(4, item_year);
            c.put32(n.frame + 0x3c, c.r(0));
            c.compare_logical(0, item_year, today_year);
            if (injury_date_before(c, 0x102b867c, item_year, today_year, n.frame + 0x38, n.today)) {
                block(c, 0x102b86b8, 2);
                retained = true;
                break;
            }
        }
    }
    if (!retained) block(c, 0x102b86d4, 1);
    c.set(0, retained);
    block(c, 0x102b86d8, 2);
    return record_nonzero_byte(c, c.r(0));
}

void remove_injured_player(Cpu& c, const InjuredSelection& n, std::uint32_t pc) {
    for (const unsigned managed : {1u, 0u}) {
        block(c, pc, 6);
        c.set({{3, c.u32(n.tactics)}, {4, n.team}, {5, n.player}, {6, managed}, {7, 1}});
        c.call(0x103afb90, pc + 24);
        pc += 24;
    }
    block(c, pc, 5);
    c.set({{3, n.manager}, {4, n.nation}, {5, n.mode}, {6, n.player}});
    call_national_owner(c, drop_roster_player_entry, pc + 20, drop_roster_player);
}

bool offer_managed_replacement(Cpu& c, const InjuredSelection& n, unsigned tier) {
    block(c, 0x102b876c, 8);
    c.set({{0, tier}, {3, n.team}, {25, tier}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
    c.call(0x1014c2e0, 0x102b878c);
    block(c, 0x102b878c, 2);
    if (!record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b8794, 3);
        const auto manager = c.u32(n.team + 0x90);
        c.set(0, manager);
        c.compare_logical(0, manager, 0);
        if (manager) return false;

        block(c, 0x102b87a0, 2);
        c.set(3, n.nation);
        c.call(0x100c76c0, 0x102b87a8);
        if (!managed_notice_team(c, 0x102b87a8)) return false;
    }
    block(c, 0x102b87c4, 2);
    c.set(3, n.nation);
    c.call(0x100c76c0, 0x102b87cc);
    block(c, 0x102b87cc, 3);
    const bool non_primary = record_nonzero_byte(c, n.mode);
    c.set(4, c.u32(c.r(3) + 0x90));
    if (!non_primary) return true;

    block(c, 0x102b87d8, 4);
    c.set(3, c.toc(-0x7a54));
    c.set(5, 0);
    c.set(3, c.u32(c.r(3)));
    c.call(0x101484b0, 0x102b87e8);
    block(c, 0x102b87e8, 2);
    return record_nonzero_byte(c, c.r(3));
}

void replace_injured_selection(Cpu& c, const InjuredSelection& n, std::uint32_t slot) {
    block(c, 0x102b86e0, 5);
    c.set({{3, n.manager}, {4, n.player}, {5, n.nation}, {6, n.mode}});
    call_national_owner(c, club_roster_notice_entry, 0x102b86f4, club_roster_notice);
    remove_injured_player(c, n, 0x102b86f4);

    block(c, 0x102b8738, 13);
    c.set({{6, slot}, {0, n.mode}});
    const auto count = c.u8(slot + 0x4b);
    c.set(4, count);
    const bool alternate = n.mode == 2;
    c.s.wr<1>(guest::reg::xer_ca, 1); // subfic from 2, with mode constrained to 0–2.
    c.set({{3, n.manager}, {5, count + 1u}, {4, n.player}, {0, alternate}});
    c.put8(slot + 0x4b, c.r(5));
    c.set({{5, n.record}, {6, alternate}});
    call_national_owner(c, selection_tier_entry, 0x102b876c, selection_tier);
    const auto tier = c.r(3);
    if (offer_managed_replacement(c, n, tier)) {
        block(c, 0x102b87f0, 6);
        c.set({{3, n.manager}, {4, n.player}, {5, n.nation}, {6, n.mode}, {7, tier}});
        call_national_owner(c, national_roster_notice_entry, 0x102b8808, national_roster_notice);
        block(c, 0x102b8808, 1);
    } else {
        block(c, 0x102b880c, 6);
        c.set({{3, n.manager}, {4, n.nation}, {5, n.mode}, {6, tier}, {7, n.player}});
        call_national_owner(c, automatic_replacement_entry, 0x102b8824, automatic_replacement);
        block(c, 0x102b8824, 3);
        c.set({{3, n.manager}, {4, n.nation}});
        call_national_owner(c, deduplicate_rosters_entry, 0x102b8830, deduplicate_rosters);
    }
}

void process_injured_selection(Cpu& c, std::uint32_t frame, std::uint32_t manager, std::uint32_t player,
                               std::uint32_t today, std::uint32_t tactics, std::uint32_t source, std::uint32_t buffer) {
    block(c, 0x102b8494, 3);
    const auto team = c.u32(player + player_national_team);
    c.set(27, team);
    c.compare_logical(0, team, 0);
    if (!team) return report_missing_injury_team(c, frame, source, buffer);
    block(c, 0x102b84f8, 3);
    const auto status = c.u8(player + player_call_up_status);
    c.set(0, status);
    c.compare(0, status, 0xb);
    if (status != 0xb) return;

    block(c, 0x102b8504, 7);
    const auto nation = c.u32(team + 0x2c);
    c.set(24, nation);
    c.compare_logical(0, team, 0);
    const auto records = c.u32(manager + 4);
    c.set(3, records);
    const auto nation_index = c.u32(nation + nation_index_offset);
    c.set(0, nation_index * nation_record_size);
    const auto record = records + nation_index * nation_record_size;
    c.set(25, record);
    const auto mode = injured_team_mode(c, player, team);
    const InjuredSelection n{frame, manager, player, team, nation, record, today, tactics, mode};

    block(c, 0x102b8558, 4);
    c.set(3, c.toc(-0x7ba0));
    c.set(4, player);
    c.set(3, c.u32(c.r(3)));
    c.call(0x1018c340, 0x102b8568);
    block(c, 0x102b8568, 2);
    const auto injury = c.r(3);
    c.compare_logical(0, injury, 0);
    if (injury) {
        block(c, 0x102b8570, 3);
        const auto type = c.u8(injury);
        c.set(0, type);
        c.compare(0, type, 0x51);
        if (type == 0x51) {
            remove_injured_player(c, n, 0x102b857c);
            block(c, 0x102b85c0, 1);
            return;
        }
    }
    const auto slot = record + mode * selection_slot_size;
    if (injured_selection_in_window(c, n, slot) && !retained_in_injury_list(c, n)) {
        replace_injured_selection(c, n, slot);
    }
}

void injured_selection(Cpu& c) {
    GuestNativeScope scope(c.s, injured_selection_entry);
    block(c, injured_selection_entry, 13);
    const auto caller = c.sp(), frame = caller - 0xa0;
    const auto manager = c.r(3), player = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<22>(c, caller);
    const auto tactics = c.toc(-0x7a6c);
    c.set({{30, tactics}, {22, manager}});
    const auto today = c.toc(-0x7b80);
    c.set({{31, today}, {23, player}});
    const auto buffer = c.toc(-0x7ba8);
    c.set(25, buffer);
    const auto source = c.toc(-0x513c);
    c.set(24, source);
    c.put32(caller + 8, c.r(0));
    const auto duration = std::int16_t(c.r(5));
    c.set(0, std::uint32_t(duration));
    c.compare(0, duration, 14);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    if (duration >= 14) process_injured_selection(c, frame, manager, player, today, tactics, source, buffer);

    block(c, 0x102b8830, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<22, true>(c, caller);
    c.finish();
}

struct ReplacementSearch {
    std::uint32_t frame, manager, nation, injured, raw_tier;
    std::uint32_t people, eligibility, availability, injuries, reference_person, nation_flags, today;
    std::int8_t mode;
    std::uint32_t record = 0, injured_positions = 0;
};

std::uint32_t replacement_queue_start(Cpu& c, const ReplacementSearch& q, unsigned group,
                                     std::uint32_t total, int tier) {
    if (tier <= 0) return total;
    block(c, 0x102b88d8, 4);
    c.set({{5, std::uint32_t(tier)}, {7, q.raw_tier - 8}});
    c.compare(0, tier, 8);
    unsigned used = 0;
    const auto count = unsigned(tier);
    if (count > 8) {
        block(c, 0x102b88e8, 3);
        const auto limit = count - 8;
        c.set({{5, 0}, {7, limit}});
        for (;;) {
            block(c, 0x102b8948, 3);
            c.set(8, used);
            c.compare(0, used, limit);
            if (used >= limit) break;
            block(c, 0x102b88f4, 21);
            const auto offset = group + used * 4;
            const auto weights = q.record + offset + 0xf;
            used += 8;
            c.set({{8, offset}, {5, used * 4}, {10, weights}, {3, used}});
            total = sum_selection_weight_batch(c, weights, total, 4, 9, 8);
        }
    }
    block(c, 0x102b8954, 4);
    c.set({{7, used}, {5, count}, {8, used * 4}});
    for (;;) {
        block(c, 0x102b897c, 3);
        c.set(7, used);
        c.compare(0, used, count);
        if (used >= count) return total;
        block(c, 0x102b8964, 6);
        const auto offset = group + used * 4 + 0xf;
        ++used;
        c.set({{7, offset}, {8, used * 4}, {3, used}});
        const auto weight = c.u8(q.record + offset);
        c.set(7, weight);
        total += weight;
        c.set(4, total);
    }
}

bool eligible_replacement_nation(Cpu& c, const ReplacementSearch& q, std::uint32_t player) {
    block(c, 0x102b8a20, 3);
    const auto current = c.u32(player + player_national_team);
    c.set(3, current);
    c.compare_logical(0, current, 0);
    if (current) {
        block(c, 0x102b8a2c, 3);
        const auto nation = c.u32(current + 0x2c);
        c.set(0, nation);
        c.compare_logical(0, nation, q.nation);
        if (nation != q.nation) return false;
    }
    block(c, 0x102b8a38, 3);
    const auto nation = c.u32(player + player_nation);
    c.set(0, nation);
    c.compare_logical(0, nation, q.nation);
    if (nation == q.nation) return true;
    block(c, 0x102b8a44, 2);
    c.compare_logical(0, current, 0);
    if (current) return false;
    block(c, 0x102b8a4c, 3);
    const auto restricted = c.u8(player + 0x5e);
    c.set(0, restricted);
    c.compare_logical(0, restricted, 0);
    if (restricted) return false;
    block(c, 0x102b8a58, 7);
    const auto id = c.u32(player);
    c.set(0, id);
    const auto table = c.u32(q.nation_flags);
    c.set({{4, table}, {3, id * 0x64}, {0, id * 0x64 + 0xd}});
    if (record_nonzero_byte(c, (c.u8(table + c.r(0)) >> 6) & 1u)) return false;
    block(c, 0x102b8a74, 3);
    const auto second_nation = c.u32(player + 0x10);
    c.set(0, second_nation);
    c.compare_logical(0, second_nation, q.nation);
    return second_nation == q.nation;
}

bool eligible_replacement(Cpu& c, const ReplacementSearch& q, std::uint32_t player) {
    block(c, 0x102b89c8, 3);
    const auto profile = c.u32(player + player_assessment);
    c.set(0, profile);
    c.compare_logical(0, profile, 0);
    if (!profile) return false;
    block(c, 0x102b89d4, 3);
    c.set({{3, q.manager}, {4, player}});
    call_national_owner(c, replacement_objection_entry, 0x102b89e0, replacement_objection);
    block(c, 0x102b89e0, 2);
    if (record_nonzero_byte(c, c.r(3))) return false;
    block(c, 0x102b89e8, 3);
    c.set({{3, c.u32(q.injuries)}, {4, player}});
    c.call(0x10187680, 0x102b89f4);
    block(c, 0x102b89f4, 2);
    if (record_nonzero_byte(c, c.r(3))) return false;
    block(c, 0x102b89fc, 3);
    const auto availability = c.u32(q.availability);
    c.set(3, availability);
    c.compare_logical(0, availability, 0);
    if (availability) {
        block(c, 0x102b8a08, 2);
        c.set(4, player);
        c.call(0x102de3c0, 0x102b8a10);
        block(c, 0x102b8a10, 2);
        if (record_nonzero_byte(c, c.r(3))) {
            block(c, 0x102b8a18, 2);
            if (record_nonzero_byte(c, q.mode)) return false;
        }
    }
    if (!eligible_replacement_nation(c, q, player)) return false;

    block(c, 0x102b8a80, 9);
    const auto reference = c.u32(q.reference_person);
    c.set({{0, reference}, {4, player}});
    const auto people = c.u32(q.people);
    c.set({{5, people}, {6, 1}, {0, reference * staff_record_size}});
    c.set(3, c.u32(q.eligibility));
    c.set({{7, 0}, {5, people + reference * staff_record_size}});
    c.call(0x100e7920, 0x102b8aa4);
    block(c, 0x102b8aa4, 2);
    if (record_nonzero_byte(c, c.r(3))) return false;
    block(c, 0x102b8aac, 2);
    c.set(3, c.u32(player + player_assessment));
    c.call(0x10117490, 0x102b8ab4);
    block(c, 0x102b8ab4, 5);
    const auto positions = std::int16_t(c.r(3));
    c.set(3, std::uint32_t(positions));
    return record_nonzero_byte(c, (std::uint32_t(positions) & q.injured_positions) & 0x7fu);
}

unsigned candidate_team_mode(Cpu& c, std::uint32_t player, std::uint32_t team) {
    block(c, 0x102b8ae0, 2);
    c.compare_logical(0, team, 0);
    block(c, 0x102b8ae8, 1);
    c.call(0x100ce250, 0x102b8aec);
    block(c, 0x102b8aec, 2);
    if (record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b8af4, 2);
        c.set(14, 2);
        return 2;
    }
    block(c, 0x102b8afc, 3);
    const bool reserve = record_nonzero_byte(c, c.u8(player + player_duty_flags) & 8u);
    block(c, reserve ? 0x102b8b08 : 0x102b8b10, 2);
    c.set(14, reserve);
    return reserve;
}

bool former_selection_expired(Cpu& c, const ReplacementSearch& q, std::uint32_t slot) {
    block(c, 0x102b8b2c, 10);
    c.set(0, slot - q.record);
    c.set(4, c.u32(q.today));
    c.set(3, c.u32(q.today + 4));
    c.put32(q.frame + 0x38, c.r(4));
    c.set(5, slot);
    const auto today_year = c.u16(q.frame + 0x3a);
    c.set(4, today_year);
    const auto deadline_year = c.u16(slot + 0x42);
    c.set(0, deadline_year);
    c.put32(q.frame + 0x3c, c.r(3));
    c.compare_logical(0, today_year, deadline_year);
    if (today_year > deadline_year) {
        block(c, 0x102b8b54, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102b8b5c, 1);
        if (today_year < deadline_year) {
            block(c, 0x102b8b60, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102b8b68, 8);
            const auto today = c.i16(q.frame + 0x38);
            c.set(4, std::uint32_t(today));
            const auto deadline = c.i16(slot + 0x40);
            c.set(0, std::uint32_t(deadline));
            publish_day_order(c, deadline, today);
        }
    }
    block(c, 0x102b8b88, 2);
    return record_nonzero_byte(c, c.r(0));
}

bool release_replacement(Cpu& c, const ReplacementSearch& q, std::uint32_t player) {
    block(c, 0x102b8ac8, 3);
    const auto team = c.u32(player + player_national_team);
    c.set(3, team);
    c.compare_logical(0, team, 0);
    if (!team) return true;
    block(c, 0x102b8ad4, 3);
    const auto status = c.u8(player + player_call_up_status);
    c.set(0, status);
    c.compare(0, status, 0xb);
    if (status != 0xb) return false;

    const auto old_mode = candidate_team_mode(c, player, team);
    block(c, 0x102b8b1c, 4);
    c.set({{3, std::uint32_t(q.mode)}, {0, old_mode}});
    c.compare(0, q.mode, old_mode);
    if (q.mode == int(old_mode) || !former_selection_expired(c, q, q.record + old_mode * selection_slot_size))
        return false;

    block(c, 0x102b8b90, 2);
    if (!record_nonzero_byte(c, old_mode)) {
        block(c, 0x102b8b98, 6);
        c.set({{3, c.u32(player + player_national_team)}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
        c.call(0x1014c2e0, 0x102b8bb0);
        block(c, 0x102b8bb0, 2);
        if (record_nonzero_byte(c, c.r(3))) return false;
    }
    block(c, 0x102b8bb8, 5);
    c.set({{3, q.manager}, {4, q.nation}, {5, old_mode}, {6, player}});
    call_national_owner(c, drop_roster_player_entry, 0x102b8bcc, drop_roster_player);
    return true;
}

void accept_replacement(Cpu& c, const ReplacementSearch& q, std::uint32_t player) {
    block(c, 0x102b8bcc, 5);
    c.set({{3, q.manager}, {4, q.nation}, {5, c.r(30)}, {6, player}});
    call_national_owner(c, add_replacement_entry, 0x102b8be0, add_replacement_to_roster);
    block(c, 0x102b8be0, 11);
    const auto offset = std::uint32_t(q.mode) * selection_slot_size;
    const auto bucket = q.record + offset;
    c.set({{0, offset}, {3, q.manager}, {4, player}, {5, q.nation}, {6, c.r(30)}, {8, bucket}});
    const auto count = c.u8(bucket + 0x4b);
    c.set({{7, count}, {0, count - 1u}});
    c.put8(bucket + 0x4b, c.r(0));
    call_national_owner(c, replacement_notice_entry, 0x102b8c0c, replacement_notice);
    block(c, 0x102b8c0c, 1);
}

void search_replacement_queue(Cpu& c, const ReplacementSearch& q, unsigned alternate, int tier, std::uint32_t first) {
    block(c, 0x102b8988, 13);
    c.set({{5, std::uint32_t(tier)}, {6, q.record + alternate * 0x18}, {0, first * 4}});
    const auto group = q.manager + alternate * 4;
    const auto bucket = q.record + alternate * 0x18 + std::uint32_t(tier) * 4;
    c.set({{3, group}, {5, bucket}});
    const auto queue = c.u32(group + 0xc);
    c.set(3, queue);
    const auto count = c.u8(bucket + 0xe);
    c.set(5, count);
    const auto end = first + count;
    auto index = first, next = queue + first * 4;
    c.set({{19, index}, {18, next}, {20, end}});
    for (;;) {
        block(c, 0x102b8c18, 2);
        c.compare(0, index, end);
        if (std::int32_t(index) >= std::int32_t(end)) break;
        block(c, 0x102b89bc, 3);
        const auto player = c.u32(next);
        c.set(17, player);
        c.compare_logical(0, q.injured, player);
        if (player != q.injured && eligible_replacement(c, q, player) && release_replacement(c, q, player)) {
            accept_replacement(c, q, player);
            return;
        }
        block(c, 0x102b8c10, 2);
        c.set({{19, ++index}, {18, next += 4}});
    }
    block(c, 0x102b8c20, 5);
    const auto offset = std::uint32_t(q.mode) * selection_slot_size;
    c.set({{0, offset}, {4, 0}, {3, q.record + offset}});
    c.put8(q.record + offset + 0x4b, 0);
}

void automatic_replacement(Cpu& c) {
    GuestNativeScope scope(c.s, automatic_replacement_entry);
    block(c, automatic_replacement_entry, 18);
    const auto caller = c.sp(), frame = caller - 0x90;
    const auto manager = c.r(3), nation = c.r(4), raw_mode = c.r(5), raw_tier = c.r(6), injured = c.r(7);
    c.set(0, c.lr());
    guest::transfer_saved_registers<14>(c, caller);
    c.set(28, manager);
    const auto people = c.toc(-0x7bbc);
    c.set(21, people);
    const auto eligibility = c.toc(-0x7aa4);
    c.set({{22, eligibility}, {31, injured}});
    const auto availability = c.toc(-0x7b28);
    c.set({{23, availability}, {29, nation}});
    const auto injuries = c.toc(-0x7ba0);
    c.set({{24, injuries}, {30, raw_mode}});
    const auto reference = c.toc(-0x7bc0);
    c.set({{25, reference}, {17, raw_tier}});
    const auto flags = c.toc(-0x7b9c);
    c.set(15, flags);
    const auto today = c.toc(-0x7b80);
    c.set(26, today);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    c.set(3, c.u32(injured + player_assessment));
    c.call(0x10117490, 0x102b8898);
    block(c, 0x102b8898, 16);
    const auto mode = std::int8_t(raw_mode), tier = std::int8_t(raw_tier);
    const auto positions = c.r(3);
    c.set(0, std::uint32_t(mode));
    const auto nation_index = c.u32(nation + nation_index_offset);
    c.set(4, nation_index);
    const auto delta = 2u - std::uint32_t(mode);
    c.set(0, delta);
    c.s.wr<1>(guest::reg::xer_ca, std::uint32_t(mode) <= 2);
    const auto records = c.u32(manager + 4);
    c.set(5, records);
    record_nonzero_byte(c, raw_tier);
    const unsigned alternate = mode == 2;
    const auto group = alternate * 0x18;
    const auto record = records + nation_index * nation_record_size;
    c.set({{0, alternate}, {27, positions}, {3, 0}, {6, group}, {16, record}, {4, record + group}});
    const auto base = c.u32(record + group + 8);
    c.set(4, base);
    const ReplacementSearch q{frame, manager, nation, injured, raw_tier, people, eligibility, availability,
                              injuries, reference, flags, today, mode, record, positions};
    const auto first = replacement_queue_start(c, q, group, base, tier);
    search_replacement_queue(c, q, alternate, tier, first);

    block(c, 0x102b8c34, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<14, true>(c, caller);
    c.finish();
}

constexpr auto calendar_availability_entry = 0x102b9e50u;

void calendar_window(Cpu& c, std::uint32_t frame, std::uint32_t fixture) {
    const auto day = c.u16(fixture + 0x2a);
    c.set({{0, day}, {3, frame + 0x68}});
    c.set(5, c.u16(fixture + 0x28));
    c.set(4, std::uint32_t(std::int16_t(day)));
    c.call(0x107156b0, 0x102b9e90);
    for (unsigned edge = 0; edge < 2; ++edge) {
        const auto pc = edge ? 0x102b9eb8u : 0x102b9e90u;
        const auto source = frame + (edge ? 0x60 : 0x68);
        const auto copy = frame + (edge ? 0x78 : 0x80);
        block(c, pc, 10);
        c.set({{5, std::uint32_t(c.i16(source))}, {3, frame + (edge ? 0x58 : 0x60)}});
        c.set({{6, c.u16(source + 2)}, {4, frame + 0x80}});
        c.set(0, c.u8(source + 4));
        c.put16(copy, c.r(5));
        c.set(5, 1);
        c.put16(copy + 2, c.r(6));
        c.put8(copy + 4, c.r(0));
        c.call(edge ? 0x10717890 : 0x10717b20, pc + 40);
    }
}

template<bool Away>
bool calendar_outside_edge(Cpu& c, bool upper, std::uint16_t bound_year, std::uint16_t event_year,
                           std::uint32_t bound_date, std::uint32_t event) {
    constexpr unsigned result = Away ? 6 : 8, other = Away ? 8 : 10, half = Away ? 7 : 9;
    const auto outside = [upper](auto bound, auto value) {
        return upper ? bound < value : bound > value;
    };
    const auto pc = Away ? (upper ? 0x102ba120u : 0x102ba0c4u) : (upper ? 0x102b9fe0u : 0x102b9f84u);
    if (outside(bound_year, event_year)) {
        block(c, pc, 2);
        c.set(result, 1);
    } else {
        block(c, pc + 8, 1);
        if (bound_year != event_year) {
            block(c, pc + 12, 2);
            c.set(result, 0);
        } else {
            const bool crosses_page = !Away && upper;
            block(c, pc + 20, crosses_page ? 3 : 8);
            const auto bound_day = c.i16(bound_date);
            c.set(upper ? result : other, std::uint32_t(bound_day));
            const auto event_day = c.i16(event);
            c.set(upper ? other : result, std::uint32_t(event_day));
            const auto bits = std::int32_t(bound_day) ^ std::int32_t(event_day);
            c.set(result, std::uint32_t(bits));
            if (crosses_page) block(c, 0x102ba000, 7);
            c.set(half, std::uint32_t(bits >> 1));
            c.s.wr<1>(guest::reg::xer_ca, bits < 0 && (bits & 1));
            c.set(result, outside(bound_day, event_day));
            if (crosses_page) return record_nonzero_byte(c, c.r(result), result);
        }
    }
    block(c, pc + 52, 2);
    return record_nonzero_byte(c, c.r(result), result);
}

template<bool Away>
bool calendar_has_event(Cpu& c, std::uint32_t header, unsigned index) {
    constexpr unsigned count_reg = Away ? 6 : 4, index_reg = Away ? 7 : 8;
    const auto count = c.i8(header + 5);
    c.set({{count_reg, std::uint32_t(count)}, {index_reg, index}});
    c.compare(0, index, count);
    return int(index) < count;
}

template<bool Away>
bool calendar_team_over_limit(Cpu& c, std::uint32_t frame, std::uint32_t calendar,
                              std::uint32_t fixture, std::uint32_t clubs, std::uint32_t nations) {
    constexpr auto pc = Away ? 0x102ba054u : 0x102b9f18u;
    block(c, pc, 3);
    const auto club = c.u32(fixture + (Away ? 0x20 : 0x1c));
    c.set(4, club);
    c.compare_logical(0, club, 0);
    if (!club) return false;
    block(c, pc + 12, 7);
    const auto national_count = c.u32(nations);
    c.set(3, national_count);
    const auto club_count = c.u32(clubs);
    c.set({{0, club_count}, {3, national_count * 2}});
    const auto id = c.u32(club);
    const auto first_national = club_count - national_count * 2;
    c.set({{4, id}, {0, first_national}});
    c.compare(0, id, first_national);
    if (std::int32_t(id) >= std::int32_t(first_national)) return false;

    constexpr unsigned total_reg = Away ? 0 : 6, row_reg = Away ? 10 : 4, weight_reg = Away ? 6 : 4;
    constexpr auto lower = Away ? 0x40u : 0x50u, upper = Away ? 0x38u : 0x48u;
    constexpr auto scan = Away ? 0x102ba0a8u : 0x102b9f68u;
    constexpr auto check = Away ? 0x102ba16cu : 0x102ba02cu;
    block(c, pc + 40, 10);
    const auto packed = c.u32(frame + 0x7c);
    std::uint32_t header;
    if constexpr (Away) {
        c.set({{3, packed}, {0, 0}});
        const auto table = c.u32(calendar + 0x20);
        c.set({{6, table}, {4, id * 8}});
        c.put32(frame + lower + 4, packed);
        c.set(5, 0);
        c.set(9, c.u32(frame + 0x78));
        header = table + id * 8;
        c.set({{3, 0}, {4, header}});
    } else {
        c.set({{0, packed}, {3, id * 8}});
        const auto table = c.u32(calendar + 0x20);
        c.set({{4, table}, {6, 0}});
        c.put32(frame + lower + 4, packed);
        c.set(5, 0);
        c.set(0, c.u32(frame + 0x78));
        header = table + id * 8;
        c.set({{7, header}, {3, 0}});
    }
    const auto lower_word = c.r(Away ? 9 : 0);
    unsigned total = 0, index = 0;
    block(c, check, 5);
    while (calendar_has_event<Away>(c, header, index)) {
        block(c, scan, 7);
        const auto rows = c.u32(header);
        c.set(weight_reg, rows);
        c.put32(frame + lower, lower_word);
        const auto event = rows + index * 12;
        c.set(row_reg, event);
        const auto from_year = c.u16(frame + lower + 2);
        c.set(Away ? 7 : 9, from_year);
        const auto event_year = c.u16(event + 2);
        c.set(Away ? 6 : 8, event_year);
        c.compare_logical(0, from_year, event_year);
        const bool before = calendar_outside_edge<Away>(c, false, from_year, event_year, frame + lower, event);
        if (!before) {
            block(c, Away ? 0x102ba100 : 0x102b9fc0, 8);
            c.set(Away ? 7 : 9, c.u32(frame + 0x70));
            c.set(Away ? 6 : 8, c.u32(frame + 0x74));
            c.put32(frame + upper, c.r(Away ? 7 : 9));
            const auto current_year = c.u16(event + 2);
            c.set(Away ? 7 : 9, current_year);
            const auto until_year = c.u16(frame + upper + 2);
            c.set(Away ? 8 : 10, until_year);
            c.put32(frame + upper + 4, c.r(Away ? 6 : 8));
            c.compare_logical(0, until_year, current_year);
            if (calendar_outside_edge<Away>(c, true, until_year, current_year, frame + upper, event)) break;
        }

        if constexpr (Away) {
            if (!before) block(c, 0x102ba15c, 2);
        } else {
            block(c, before ? 0x102ba024 : 0x102ba01c, before ? 7 : 9);
        }
        if (!before) {
            const auto weight = c.u8(event + 8);
            c.set(weight_reg, weight);
            total += weight;
            c.set(total_reg, total);
        }
        if constexpr (Away) block(c, 0x102ba164, 2);
        ++index;
        c.set({{3, index * 12}, {5, index}});
        if constexpr (Away) block(c, check, 5);
    }
    block(c, Away ? 0x102ba180 : 0x102ba040, 3);
    const auto total_byte = std::int8_t(total);
    c.set(0, std::uint32_t(total_byte));
    c.compare(0, total_byte, 2);
    return total_byte > 2;
}

void calendar_availability(Cpu& c) {
    GuestNativeScope scope(c.s, calendar_availability_entry);
    block(c, calendar_availability_entry, 16);
    const auto caller = c.sp(), frame = caller - 0xa0;
    const auto calendar = c.r(3), fixture = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    const auto clubs = c.toc(-0x7b50);
    c.set(31, clubs);
    c.put32(caller - 8, c.r(30));
    const auto nations = c.toc(-0x7b04);
    c.set(30, nations);
    c.put32(caller - 12, c.r(29));
    c.set(29, fixture);
    c.put32(caller - 16, c.r(28));
    c.set(28, calendar);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);

    calendar_window(c, frame, fixture);
    block(c, 0x102b9ee0, 10);
    c.set(5, std::uint32_t(c.i16(frame + 0x58)));
    c.set(4, c.u16(frame + 0x5a));
    c.set(0, c.u8(frame + 0x5c));
    c.set(3, c.toc(-0x7b54));
    c.put16(frame + 0x70, c.r(5));
    c.set(3, c.u32(c.r(3)));
    c.put16(frame + 0x72, c.r(4));
    c.set(4, c.u32(fixture + 0x14));
    c.put8(frame + 0x74, c.r(0));
    c.call(0x10494d20, 0x102b9f08);
    block(c, 0x102b9f08, 2);
    if (record_nonzero_byte(c, c.r(3))) {
        block(c, 0x102b9f10, 2);
        c.set(3, 1);
    } else if (calendar_team_over_limit<false>(c, frame, calendar, fixture, clubs, nations)) {
        block(c, 0x102ba04c, 2);
        c.set(3, 0);
    } else if (calendar_team_over_limit<true>(c, frame, calendar, fixture, clubs, nations)) {
        block(c, 0x102ba18c, 2);
        c.set(3, 0);
    } else {
        block(c, 0x102ba194, 1);
        c.set(3, 1);
    }
    block(c, 0x102ba198, 8);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.set(28, c.u32(caller - 16));
    c.finish();
}

constexpr auto calendar_save_entry = 0x102b96e0u;
constexpr auto archive_write = 0x10747cc0u;

struct CalendarArchive {
    std::uint32_t frame, calendar, path, nations, staff, success, buffer, source;
};

void report_calendar_error(Cpu& c, std::uint32_t pc, std::uint32_t source, std::uint32_t buffer,
                           std::uint32_t name, std::uint32_t extension, unsigned line) {
    block(c, pc, 6);
    c.set({{3, source + 0x37}, {6, name}, {7, extension}, {4, 0}, {5, 0}});
    c.call(0x10739890, pc + 24);
    block(c, pc + 24, 1);
    c.call(0x10768810, pc + 28);
    block(c, pc + 28, 7);
    c.set({{5, c.r(3)}, {3, buffer}, {4, source + 0x4a}, {6, name}, {7, extension}, {8, line}});
    c.call(0x1077b720, pc + 56);
    block(c, pc + 56, 4);
    c.set({{4, buffer}, {3, source + 0x57}, {5, 0}});
    c.call(0x10769b60, pc + 72);
}

template<bool Loading = false>
void calendar_archive_error(Cpu& c, const CalendarArchive& a, std::uint32_t pc,
                            unsigned name, unsigned extension, unsigned line) {
    report_calendar_error(c, pc, a.source, a.buffer, a.frame + name, a.frame + extension, line);
    block(c, pc + 72, Loading ? 4 : 3);
    c.set(0, 0);
    if constexpr (Loading) c.set(3, 0);
    c.put8(a.success, 0);
}

bool calendar_archive_count(Cpu& c, const CalendarArchive& a, std::uint32_t pc,
                            unsigned offset, unsigned name, unsigned extension, unsigned line) {
    block(c, pc, 5);
    c.set(6, c.u32(a.frame + 0x3c));
    c.set({{3, a.calendar + offset}, {4, 4}, {5, 1}});
    c.call(archive_write, pc + 20);
    block(c, pc + 20, 2);
    c.compare(0, c.r(3), 1);
    if (c.r(3) == 1) return true;
    calendar_archive_error(c, a, pc + 28, name, extension, line);
    return false;
}

void calendar_pack_queue(Cpu& c, std::uint32_t calendar, unsigned offset, std::uint32_t pc) {
    block(c, pc, 4);
    const auto queue = c.u32(calendar + offset);
    c.set({{6, queue}, {4, 0}, {0, UINT32_MAX}});
    for (unsigned i = 0; ; ++i) {
        block(c, pc + 56, 3);
        const auto count = c.u32(calendar + offset + 8);
        c.set(5, count);
        c.compare(0, i, count);
        if (std::int32_t(i) >= std::int32_t(count)) return;
        block(c, pc + 20, 3);
        const auto slot = queue + 4 * i;
        const auto person = c.u32(slot);
        c.set(3, person);
        c.compare_logical(0, person, 0);
        if (person) {
            block(c, pc + 32, 3);
            c.set(3, c.u32(person));
            c.put32(slot, c.r(3));
        } else {
            block(c, pc + 44, 1);
            c.put32(slot, UINT32_MAX);
        }
        block(c, pc + 48, 2);
        c.set({{4, i + 1}, {6, slot + 4}});
    }
}

template<bool Loading = false>
void calendar_unpack_queue(Cpu& c, const CalendarArchive& a, unsigned offset, std::uint32_t pc) {
    block(c, pc, 4);
    if constexpr (!Loading) c.set(5, 0);
    const auto queue = c.u32(a.calendar + offset);
    c.set(6, queue);
    if constexpr (Loading) c.set(5, 0);
    c.set(3, 0);
    if constexpr (Loading) pc -= 4;
    for (unsigned i = 0; ; ++i) {
        block(c, pc + 64, 3);
        const auto count = c.u32(a.calendar + offset + 8);
        c.set(0, count);
        c.compare(0, i, count);
        if (std::int32_t(i) >= std::int32_t(count)) return;
        block(c, pc + 20, 3);
        const auto slot = queue + 4 * i;
        const auto id = c.u32(slot);
        c.set(0, id);
        c.compare(0, id, -1);
        if (id != UINT32_MAX) {
            block(c, pc + 32, 5);
            c.set(0, id * 0x70);
            const auto table = c.u32(a.staff);
            c.set({{4, table}, {0, table + id * 0x70}});
            c.put32(slot, c.r(0));
        } else {
            block(c, pc + 52, 1);
            c.put32(slot, 0);
        }
        block(c, pc + 56, 2);
        c.set({{5, i + 1}, {6, slot + 4}});
    }
}

bool calendar_write_queue(Cpu& c, const CalendarArchive& a, bool secondary) {
    const auto shift = secondary ? 0x170u : 0u;
    const unsigned offset = secondary ? 0x10 : 0xc;
    if (!calendar_archive_count(c, a, 0x102b9810 + shift, offset + 8,
                               secondary ? 0x180 : 0x1c0, secondary ? 0x78 : 0x88,
                               secondary ? 0x2079 : 0x2048)) return false;
    calendar_pack_queue(c, a.calendar, offset, 0x102b9880 + shift);
    block(c, 0x102b98c4 + shift, 4);
    c.set({{3, c.u32(a.calendar + offset)}, {4, 4}});
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_write, 0x102b98d4 + shift);
    block(c, 0x102b98d4 + shift, 3);
    const auto count = c.u32(a.calendar + offset + 8);
    c.set(0, count);
    c.compare(0, count, c.r(3));
    if (count != c.r(3)) {
        // The original returns with IDs still in this queue on a short write.
        calendar_archive_error(c, a, 0x102b98e0 + shift, secondary ? 0x160 : 0x1a0,
                            secondary ? 0x70 : 0x80, secondary ? 0x2092 : 0x2061);
        return false;
    }
    calendar_unpack_queue(c, a, offset, 0x102b9934 + shift);
    return true;
}

bool calendar_write_list(Cpu& c, const CalendarArchive& a) {
    block(c, 0x102b9af0, 3);
    const auto list = c.u32(a.calendar);
    c.set(3, list);
    c.compare_logical(0, list, 0);
    if (list) {
        block(c, 0x102b9afc, 5);
        c.set(0, std::uint32_t(c.i16(list)));
        c.put16(a.frame + 0x38, c.r(0));
        c.set(3, c.u32(a.calendar));
        c.set(0, c.u32(c.r(3) + 4));
        c.put32(c.r(3) + 12, c.r(0));
    }
    block(c, 0x102b9b10, 5);
    c.set(6, c.u32(a.frame + 0x3c));
    c.set({{3, a.frame + 0x38}, {4, 2}, {5, 1}});
    c.call(archive_write, 0x102b9b24);
    block(c, 0x102b9b24, 2);
    c.compare(0, c.r(3), 1);
    if (c.r(3) != 1) {
        calendar_archive_error(c, a, 0x102b9b2c, 0x140, 0x68, 0x20b2);
        return false;
    }
    block(c, 0x102b9b80, 3);
    const auto current = c.u32(a.calendar);
    c.set(3, current);
    c.compare_logical(0, current, 0);
    if (!current) return true;
    block(c, 0x102b9b8c, 3);
    c.set(0, c.u32(current + 4));
    c.put32(current + 12, c.r(0));
    for (;;) {
        block(c, 0x102b9c08, 2);
        c.set(3, c.u32(a.calendar));
        c.call(0x10738e00, 0x102b9c10);
        block(c, 0x102b9c10, 2);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return true;
        block(c, 0x102b9b9c, 4);
        c.set(6, c.u32(a.frame + 0x3c));
        c.set({{4, 0x14}, {5, 1}});
        c.call(archive_write, 0x102b9bac);
        block(c, 0x102b9bac, 2);
        c.compare(0, c.r(3), 1);
        if (c.r(3) != 1) {
            calendar_archive_error(c, a, 0x102b9bb4, 0x120, 0x60, 0x20c0);
            return false;
        }
    }
}

bool calendar_write_club_schedule(Cpu& c, const CalendarArchive& a, std::uint32_t clubs) {
    block(c, 0x102b9c18, 5);
    c.set({{3, c.u32(a.calendar + 0x20)}, {5, clubs}});
    c.set({{6, c.u32(a.frame + 0x3c)}, {4, 8}});
    c.call(archive_write, 0x102b9c2c);
    block(c, 0x102b9c2c, 2);
    c.compare(0, clubs, c.r(3));
    if (clubs != c.r(3)) {
        calendar_archive_error(c, a, 0x102b9c34, 0x100, 0x58, 0x20c9);
        return false;
    }
    block(c, 0x102b9c88, 3);
    c.set({{23, 0}, {27, 0}});
    for (unsigned club = 0; ; ++club) {
        block(c, 0x102b9d34, 2);
        c.compare(0, club, clubs);
        if (std::int32_t(club) >= std::int32_t(clubs)) return true;
        block(c, 0x102b9c98, 5);
        const auto table = c.u32(a.calendar + 0x20);
        c.set(0, table);
        const auto header = table + club * 8;
        c.set(3, header);
        const auto count = c.u8(header + 5);
        c.set(4, count);
        if (record_nonzero_byte(c, count)) {
            block(c, 0x102b9cac, 5);
            c.set(3, c.u32(header));
            c.set(5, std::uint32_t(std::int8_t(count)));
            c.set({{6, c.u32(a.frame + 0x3c)}, {4, 12}});
            c.call(archive_write, 0x102b9cc0);
            block(c, 0x102b9cc0, 6);
            c.set({{4, c.u32(a.calendar + 0x20)}, {0, club * 8 + 5}});
            const auto written = std::uint32_t(c.i8(c.r(4) + c.r(0)));
            c.set(0, written);
            c.compare(0, written, c.r(3));
            if (written != c.r(3)) {
                calendar_archive_error(c, a, 0x102b9cd8, 0xe0, 0x50, 0x20d6);
                return false;
            }
        }
        block(c, 0x102b9d2c, 2);
        c.set({{27, (club + 1) * 8}, {23, club + 1}});
    }
}

void calendar_write_trailer(Cpu& c, const CalendarArchive& a) {
    block(c, 0x102b9d3c, 5);
    c.set({{3, c.u32(a.calendar + 8)}, {4, 4}});
    c.set(5, c.u32(a.nations));
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_write, 0x102b9d50);
    block(c, 0x102b9d50, 3);
    const auto count = c.u32(a.nations);
    c.set(5, count);
    c.compare(0, count, c.r(3));
    if (count != c.r(3)) return calendar_archive_error(c, a, 0x102b9d5c, 0xc0, 0x48, 0x20df);
    block(c, 0x102b9db0, 4);
    c.set({{3, c.u32(a.calendar + 0x38)}, {4, 1}});
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_write, 0x102b9dc0);
    block(c, 0x102b9dc0, 3);
    const auto flags = c.u32(a.nations);
    c.set(0, flags);
    c.compare(0, flags, c.r(3));
    if (flags != c.r(3)) return calendar_archive_error(c, a, 0x102b9dcc, 0xa0, 0x40, 0x20e6);
    block(c, 0x102b9e20, 2);
    c.set(3, a.frame + 0x3c);
    c.call(0x10747900, 0x102b9e28);
    block(c, 0x102b9e28, 3);
    c.set({{3, c.u32(a.calendar + 0x1c)}, {4, a.path}});
    c.call(0x10487640, 0x102b9e34);
}

void calendar_write_archive(Cpu& c, const CalendarArchive& a, std::uint32_t clubs) {
    block(c, 0x102b9740, 3);
    const auto stream = c.r(3);
    c.set(6, stream);
    const auto preserved = c.cr(0) & 0xf0;
    c.compare(0, stream, 0);
    c.set_cr(0, preserved | c.cr(0));
    c.put32(a.frame + 0x3c, stream);
    if (!stream) return calendar_archive_error(c, a, 0x102b974c, 0x200, 0x98, 0x2039);

    block(c, 0x102b97a0, 4);
    c.set({{3, c.u32(a.calendar + 4)}, {4, nation_record_size}});
    c.set(5, c.u32(a.nations));
    c.call(archive_write, 0x102b97b0);
    block(c, 0x102b97b0, 3);
    const auto count = c.u32(a.nations);
    c.set(0, count);
    c.compare(0, count, c.r(3));
    if (count != c.r(3)) return calendar_archive_error(c, a, 0x102b97bc, 0x1e0, 0x90, 0x2041);

    if (calendar_write_queue(c, a, false) && calendar_write_queue(c, a, true) &&
        calendar_write_list(c, a) && calendar_write_club_schedule(c, a, clubs)) {
        calendar_write_trailer(c, a);
    }
}

void calendar_save(Cpu& c) {
    GuestNativeScope scope(c.s, calendar_save_entry);
    block(c, calendar_save_entry, 24);
    const auto caller = c.sp(), frame = caller - 0x250;
    const auto calendar = c.r(3), path = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<23>(c, caller);
    const auto nations = c.toc(-0x7b04);
    c.set({{28, nations}, {25, path}, {24, calendar}});
    const auto clubs = c.toc(-0x7b50);
    c.set({{5, clubs}, {6, 0}});
    const auto source = c.toc(-0x513c);
    c.set(31, source);
    const auto staff = c.toc(-0x7be0);
    c.set({{27, staff}, {3, path}});
    const auto success = c.toc(-0x7bac);
    c.set({{29, success}, {7, 4}});
    const auto buffer = c.toc(-0x7ba8);
    c.set(30, buffer);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto national_count = c.u32(nations);
    c.set(4, national_count);
    const auto total = c.u32(clubs);
    c.set({{0, total}, {5, national_count * 2}});
    c.put16(frame + 0x38, 0);
    const auto domestic = total - national_count * 2;
    c.set({{26, domestic}, {4, source + 0x7cda}, {5, 1}, {6, 0x16}});
    c.call(0x107475b0, 0x102b9740);
    calendar_write_archive(c, {frame, calendar, path, nations, staff, success, buffer, source}, domestic);
    block(c, 0x102b9e34, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<23, true>(c, caller);
    c.finish();
}

constexpr auto calendar_load_entry = 0x102b8ec0u, archive_read = 0x10747a80u;

bool calendar_load_error(Cpu& c, const CalendarArchive& a, std::uint32_t pc,
                         unsigned name, unsigned extension, unsigned line) {
    calendar_archive_error<true>(c, a, pc, name, extension, line);
    return false;
}

bool calendar_read_queue(Cpu& c, const CalendarArchive& a, bool secondary) {
    const auto pc = secondary ? 0x102b9238u : 0x102b9094u;
    const unsigned offset = secondary ? 0x10 : 0xc;
    block(c, pc, 5);
    c.set(6, c.u32(a.frame + 0x3c));
    c.set({{3, a.calendar + offset + 8}, {4, 4}, {5, 1}});
    c.call(archive_read, pc + 20);
    block(c, pc + 20, 2);
    c.compare(0, c.r(3), 1);
    if (c.r(3) != 1)
        return calendar_load_error(c, a, pc + 28, secondary ? 0x17c : 0x1dc,
                                   secondary ? 0x70 : 0x88, secondary ? 0x1fb3 : 0x1f8b);

    block(c, pc + 116, 3);
    const auto count = c.u32(a.calendar + offset + 8);
    c.set({{0, count}, {3, count * 4}});
    c.call(0x10775130, pc + 128);
    block(c, pc + 128, 4);
    c.put32(a.calendar + offset, c.r(3));
    c.set(3, c.u32(a.calendar + offset));
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3))
        return calendar_load_error(c, a, pc + 144, secondary ? 0x15c : 0x1bc,
                                   secondary ? 0x68 : 0x80, secondary ? 0x1fbb : 0x1f93);

    block(c, pc + 232, 4);
    c.set({{5, c.u32(a.calendar + offset + 8)}, {4, 4}});
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_read, pc + 248);
    block(c, pc + 248, 3);
    c.set(0, c.u32(a.calendar + offset + 8));
    c.compare(0, c.r(0), c.r(3));
    if (c.r(0) != c.r(3))
        return calendar_load_error(c, a, pc + 260, secondary ? 0x13c : 0x19c,
                                   secondary ? 0x60 : 0x78, secondary ? 0x1fc3 : 0x1f9b);
    calendar_unpack_queue<true>(c, a, offset, pc + 348);
    return true;
}

void initialize_calendar_list(Cpu& c, std::uint32_t list, std::uint32_t call_site) {
    block(c, call_site, 1);
    c.link(call_site + 4);
    c.set(0, 0);
    for (const unsigned offset : {4u, 8u, 12u}) c.put32(list + offset, 0);
    c.put16(list, 0);
    c.s.charge(6);
}

bool calendar_read_list(Cpu& c, const CalendarArchive& a) {
    block(c, 0x102b93dc, 5);
    c.set(6, c.u32(a.frame + 0x3c));
    c.set({{3, a.frame + 0x38}, {4, 2}, {5, 1}});
    c.call(archive_read, 0x102b93f0);
    block(c, 0x102b93f0, 2);
    c.compare(0, c.r(3), 1);
    if (c.r(3) != 1) return calendar_load_error(c, a, 0x102b93f8, 0x11c, 0x58, 0x1fdb);

    block(c, 0x102b9450, 3);
    const auto initial_count = c.i16(a.frame + 0x38);
    c.set(0, std::uint32_t(initial_count));
    c.compare(0, initial_count, 0);
    if (!initial_count) return true;
    block(c, 0x102b945c, 2);
    c.set(3, a.frame + 0x110);
    c.call(0x10715880, 0x102b9464);
    block(c, 0x102b9464, 2);
    c.set(3, 0x10);
    c.call(0x10773520, 0x102b946c);
    block(c, 0x102b946c, 2);
    const auto list = c.r(3);
    c.set(26, list);
    const auto high = c.cr(0) & 0xf0;
    c.compare(0, list, 0);
    c.set_cr(0, high | c.cr(0));
    if (list) initialize_calendar_list(c, list, 0x102b9474);
    block(c, 0x102b9478, 3);
    c.put32(a.calendar, list);
    c.set(26, 0);
    for (unsigned i = 0; ; ++i) {
        block(c, 0x102b950c, 3);
        const auto count = c.i16(a.frame + 0x38);
        c.set(0, std::uint32_t(count));
        c.compare(0, i, count);
        if (int(i) >= count) return true;
        block(c, 0x102b9484, 5);
        c.set(6, c.u32(a.frame + 0x3c));
        c.set({{3, a.frame + 0x108}, {4, 0x14}, {5, 1}});
        c.call(archive_read, 0x102b9498);
        block(c, 0x102b9498, 2);
        c.compare(0, c.r(3), 1);
        if (c.r(3) != 1) return calendar_load_error(c, a, 0x102b94a0, 0xe8, 0x50, 0x1fed);
        block(c, 0x102b94f8, 4);
        c.set({{3, c.u32(a.calendar)}, {4, a.frame + 0x108}, {5, 0x14}});
        c.call(0x10738d10, 0x102b9508);
        block(c, 0x102b9508, 1);
        c.set(26, i + 1);
    }
}

bool calendar_read_schedule(Cpu& c, const CalendarArchive& a, std::uint32_t clubs) {
    block(c, 0x102b9518, 5);
    c.set({{3, c.u32(a.calendar + 0x20)}, {5, clubs}});
    c.set({{6, c.u32(a.frame + 0x3c)}, {4, 8}});
    c.call(archive_read, 0x102b952c);
    block(c, 0x102b952c, 2);
    c.compare(0, clubs, c.r(3));
    if (clubs != c.r(3)) return true; // Skip per-club rows after a short header read.
    block(c, 0x102b9534, 3);
    c.set({{26, 0}, {27, 0}});
    for (unsigned club = 0; ; ++club) {
        block(c, 0x102b9670, 2);
        c.compare(0, club, clubs);
        if (std::int32_t(club) >= std::int32_t(clubs)) return true;
        block(c, 0x102b9540, 5);
        const auto table = c.u32(a.calendar + 0x20);
        c.set(0, table);
        const auto offset = club * 8, header = table + offset;
        c.set(4, header);
        const auto rows = c.u8(header + 5);
        c.set(3, rows);
        if (record_nonzero_byte(c, rows)) {
            block(c, 0x102b9554, 7);
            c.put8(header + 4, rows);
            c.set(0, offset + 4);
            c.set(3, c.u32(a.calendar + 0x20));
            const auto count = c.i8(c.r(3) + c.r(0));
            c.set({{0, std::uint32_t(count)}, {3, std::uint32_t(count) * 12}});
            c.call(0x10775130, 0x102b9570);
            block(c, 0x102b9570, 7);
            c.set(4, c.u32(a.calendar + 0x20));
            c.put32(c.r(4) + offset, c.r(3));
            c.set(0, c.u32(a.calendar + 0x20));
            c.set(4, c.r(0) + offset);
            c.set(3, c.u32(c.r(4)));
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) return calendar_load_error(c, a, 0x102b958c, 0xc8, 0x48, 0x2006);
            block(c, 0x102b95e4, 5);
            c.set({{5, c.u8(c.r(4) + 5)}, {4, 12}});
            c.set(6, c.u32(a.frame + 0x3c));
            c.set(5, std::uint32_t(std::int8_t(c.r(5))));
            c.call(archive_read, 0x102b95f8);
            block(c, 0x102b95f8, 6);
            c.set({{4, c.u32(a.calendar + 0x20)}, {0, offset + 5}});
            c.set(0, std::uint32_t(c.i8(c.r(4) + c.r(0))));
            c.compare(0, c.r(0), c.r(3));
            if (c.r(0) != c.r(3)) return calendar_load_error(c, a, 0x102b9610, 0xa8, 0x40, 0x200d);
        }
        block(c, 0x102b9668, 2);
        c.set({{27, (club + 1) * 8}, {26, club + 1}});
    }
}

void calendar_read_trailer(Cpu& c, const CalendarArchive& a) {
    block(c, 0x102b9678, 5);
    c.set({{3, c.u32(a.calendar + 8)}, {4, 4}});
    c.set(5, c.u32(a.nations));
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_read, 0x102b968c);
    block(c, 0x102b968c, 3);
    const auto count = c.u32(a.nations);
    c.set(0, count);
    c.compare(0, count, c.r(3));
    if (count != c.r(3)) {
        block(c, 0x102b9698, 4);
        c.set({{3, c.u32(a.calendar + 8)}, {5, count * 4}, {4, UINT32_MAX}});
        c.call(0x10778300, 0x102b96a8);
    }
    block(c, 0x102b96a8, 5);
    c.set({{3, c.u32(a.calendar + 0x38)}, {4, 1}});
    c.set(5, c.u32(a.nations));
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_read, 0x102b96bc);
    block(c, 0x102b96bc, 2);
    c.set(3, a.frame + 0x3c);
    c.call(0x10747900, 0x102b96c4);
    block(c, 0x102b96c4, 1);
    c.set(3, 1);
}

void calendar_read_archive(Cpu& c, const CalendarArchive& a, std::uint32_t clubs) {
    block(c, 0x102b8f0c, 6);
    c.set({{3, a.path}, {4, a.source + 0x7cda}, {5, 0}, {6, 0x16}, {7, 4}});
    c.call(0x107475b0, 0x102b8f24);
    block(c, 0x102b8f24, 3);
    c.compare_logical(0, c.r(3), 0);
    c.put32(a.frame + 0x3c, c.r(3));
    if (!c.r(3)) {
        calendar_load_error(c, a, 0x102b8f30, 0x23c, 0xa0, 0x1f6d);
        return;
    }

    block(c, 0x102b8f88, 3);
    c.set(0, c.u32(a.nations));
    c.set(3, c.r(0) * nation_record_size);
    c.call(0x10775130, 0x102b8f94);
    block(c, 0x102b8f94, 4);
    c.put32(a.calendar + 4, c.r(3));
    c.set(0, c.u32(a.calendar + 4));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) {
        calendar_load_error(c, a, 0x102b8fa4, 0x21c, 0x98, 0x1f76);
        return;
    }

    block(c, 0x102b8ffc, 1);
    c.set(0, c.u32(a.nations));
    block(c, 0x102b9000, 2);
    c.set(3, c.r(0) * 4);
    c.call(0x10775130, 0x102b9008);
    block(c, 0x102b9008, 4);
    c.put32(a.calendar + 8, c.r(3));
    c.set(3, 1);
    c.set(4, c.u32(a.nations));
    c.call(0x10775200, 0x102b9018);
    block(c, 0x102b9018, 6);
    c.put32(a.calendar + 0x38, c.r(3));
    c.set(4, nation_record_size);
    c.set(3, c.u32(a.calendar + 4));
    c.set(5, c.u32(a.nations));
    c.set(6, c.u32(a.frame + 0x3c));
    c.call(archive_read, 0x102b9030);
    block(c, 0x102b9030, 3);
    c.set(0, c.u32(a.nations));
    c.compare(0, c.r(0), c.r(3));
    if (c.r(0) != c.r(3)) {
        calendar_load_error(c, a, 0x102b903c, 0x1fc, 0x90, 0x1f84);
        return;
    }

    if (calendar_read_queue(c, a, false) && calendar_read_queue(c, a, true) &&
        calendar_read_list(c, a) && calendar_read_schedule(c, a, clubs))
        calendar_read_trailer(c, a);
}

void calendar_load(Cpu& c) {
    GuestNativeScope scope(c.s, calendar_load_entry);
    block(c, calendar_load_entry, 17);
    const auto caller = c.sp(), frame = caller - 0x280, calendar = c.r(3), path = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<24>(c, caller);
    const auto nations = c.toc(-0x7b04);
    c.set(28, nations);
    c.compare_logical(0, path, 0);
    const auto clubs = c.toc(-0x7b50);
    c.set({{5, clubs}, {24, calendar}});
    const auto staff = c.toc(-0x7be0);
    c.set(27, staff);
    const auto success = c.toc(-0x7bac);
    c.set(29, success);
    const auto buffer = c.toc(-0x7ba8);
    c.set(30, buffer);
    const auto source = c.toc(-0x513c);
    c.set(31, source);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(6, c.u32(nations));
    c.set(0, c.u32(clubs));
    c.set(3, c.r(6) * 2);
    const auto domestic = c.r(0) - c.r(3);
    c.set(25, domestic);
    if (path) calendar_read_archive(c, {frame, calendar, path, nations, staff, success, buffer, source}, domestic);
    else {
        block(c, 0x102b8f04, 2);
        c.set(3, 0);
    }
    block(c, 0x102b96c8, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<24, true>(c, caller);
    c.finish();
}

constexpr auto create_schedule_entry = 0x102ba1c0u, register_fixture_entry = 0x102ba290u;
constexpr auto sort_schedule_rows = 0x10768300u;
constexpr unsigned schedule_headers_offset = 0x20, schedule_header_size = 8, schedule_row_size = 12;
constexpr unsigned schedule_capacity_offset = 4, schedule_size_offset = 5, schedule_release_offset = 8;

void create_domestic_schedule(Cpu& c) {
    GuestNativeScope scope(c.s, create_schedule_entry);
    block(c, create_schedule_entry, 17);
    const auto caller = c.sp(), frame = caller - 0x70, calendar = c.r(3);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set({{5, c.toc(-0x7b04)}, {4, schedule_header_size}});
    c.put32(caller - 8, c.r(30));
    const auto buffer = c.toc(-0x7ba8);
    c.set(30, buffer);
    c.put32(caller - 12, c.r(29));
    c.set(29, calendar);
    c.set(3, c.toc(-0x7b50));
    c.put32(caller + 8, c.r(0));
    const auto source = c.toc(-0x513c);
    c.set(31, source);
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto nations = c.u32(c.r(5));
    c.set(5, nations);
    const auto clubs = c.u32(c.r(3));
    c.set({{0, clubs}, {3, clubs - 2 * nations}});
    c.call(0x10775200, 0x102ba204);

    block(c, 0x102ba204, 4);
    c.put32(calendar + schedule_headers_offset, c.r(3));
    const auto headers = c.u32(calendar + schedule_headers_offset);
    c.set(0, headers);
    c.compare_logical(0, headers, 0);
    if (!headers) {
        report_calendar_error(c, 0x102ba214, source, buffer, frame + 0x40, frame + 0x38, 0x2156);
        block(c, 0x102ba25c, 3);
        c.set({{3, c.toc(-0x7bac)}, {0, 0}});
        c.put8(c.r(3), 0);
    }
    block(c, 0x102ba268, 7);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.finish();
}

void set_schedule_date(Cpu& c, std::uint32_t at, bool shifted) {
    c.set(0, c.u8(at + 4));
    if (shifted) {
        c.set(4, c.u16(at + 2));
        c.set(3, std::uint32_t(c.i16(at)));
        c.put16(c.sp() + 0x5a, c.r(4));
        c.put16(c.sp() + 0x58, c.r(3));
    } else {
        c.set(3, c.r(29));
        c.set(5, c.u16(at + 2));
        c.set(4, std::uint32_t(c.i16(at)));
        c.put16(c.sp() + 0x5a, c.r(5));
        c.put16(c.sp() + 0x58, c.r(4));
    }
    c.put8(c.sp() + 0x5c, c.r(0));
}

void choose_schedule_date(Cpu& c, std::uint32_t fixture_date, std::uint32_t mode) {
    const auto frame = c.sp();
    block(c, 0x102ba308, 5);
    c.set(0, c.u16(fixture_date + 0x2a));
    c.set(3, frame + 0x48);
    c.set(5, c.u16(fixture_date + 0x28));
    c.set(4, std::uint32_t(std::int16_t(c.r(0))));
    c.call(0x107156b0, 0x102ba31c);
    block(c, 0x102ba31c, 8);
    set_schedule_date(c, frame + 0x48, false);
    c.call(0x100ce250, 0x102ba33c);
    block(c, 0x102ba33c, 2);
    const bool national = record_nonzero_byte(c, c.r(3));
    if (!national) {
        block(c, 0x102ba344, 2);
        if (!record_nonzero_byte(c, mode)) return;
    }
    block(c, 0x102ba34c, 4);
    c.set({{3, frame + 0x40}, {4, frame + 0x58}, {5, 1}});
    c.call(0x10717b20, 0x102ba35c);
    block(c, 0x102ba35c, 6);
    set_schedule_date(c, frame + 0x40, true);
}

bool add_to_existing_schedule_date(Cpu& c, std::uint32_t header, unsigned releases) {
    const auto frame = c.sp();
    block(c, 0x102ba434, 7);
    const auto date = c.u32(frame + 0x58);
    c.set({{10, date}, {0, 0}});
    const auto date_tail = c.u32(frame + 0x5c);
    c.set({{9, date_tail}, {21, header}, {5, 0}, {3, 0}});
    for (unsigned index = 0; ; ++index) {
        block(c, 0x102ba4bc, 5);
        const auto count = c.u8(header + schedule_size_offset);
        c.set({{6, std::uint32_t(std::int8_t(index))}, {4, std::uint32_t(std::int8_t(count))}});
        c.compare(0, c.r(6), c.r(4));
        if (std::int8_t(index) >= std::int8_t(count)) {
            block(c, 0x102ba4d0, 2);
            return record_nonzero_byte(c, 0);
        }

        block(c, 0x102ba450, 9);
        const auto rows = c.u32(header);
        c.set({{4, rows}, {8, 0}});
        c.put32(frame + 0x38, date);
        const auto row = rows + index * schedule_row_size;
        c.set(11, row);
        c.set(7, c.u16(frame + 0x3a));
        c.set(6, c.u16(row + 2));
        c.put32(frame + 0x3c, date_tail);
        c.compare_logical(0, c.r(7), c.r(6));
        bool same = false;
        if (c.r(7) == c.r(6)) {
            block(c, 0x102ba474, 4);
            c.set(7, std::uint32_t(c.i16(frame + 0x38)));
            c.set(6, std::uint32_t(c.i16(row)));
            c.compare(0, c.r(7), c.r(6));
            same = c.r(7) == c.r(6);
            if (same) {
                block(c, 0x102ba484, 1);
                c.set(8, 1);
            }
        }
        block(c, 0x102ba488, 2);
        c.compare(0, same, 0);
        if (same) {
            block(c, 0x102ba490, 9);
            const auto offset = index * schedule_row_size + schedule_release_offset;
            c.set({{0, 1}, {6, offset}});
            const auto previous = c.u8(rows + offset);
            c.set({{5, previous}, {3, std::uint32_t(previous + std::int8_t(releases))}});
            c.put8(rows + offset, c.r(3));
            block(c, 0x102ba4d0, 2);
            return record_nonzero_byte(c, 1);
        }
        block(c, 0x102ba4b4, 2);
        c.set({{3, (index + 1) * schedule_row_size}, {5, index + 1}});
    }
}

bool append_schedule_date(Cpu& c, std::uint32_t header, unsigned releases, std::uint32_t comparator,
                          std::uint32_t source, std::uint32_t buffer) {
    block(c, 0x102ba4d8, 6);
    const auto count = c.u8(header + schedule_size_offset);
    c.set(0, count);
    const auto capacity = c.u8(header + schedule_capacity_offset);
    c.set({{3, capacity}, {4, std::uint32_t(std::int8_t(count))}, {0, std::uint32_t(std::int8_t(capacity))}});
    c.compare(0, c.r(4), c.r(0));
    const auto frame = c.sp();
    if (count == capacity) {
        block(c, 0x102ba4f0, 7);
        c.set(0, capacity + 3);
        c.put8(header + schedule_capacity_offset, c.r(0));
        c.set(0, c.u8(header + schedule_capacity_offset));
        c.set(3, c.u32(header));
        c.set({{0, std::uint32_t(std::int8_t(c.r(0)))}, {4, c.r(0) * schedule_row_size}});
        c.call(0x107751b0, 0x102ba50c);
        block(c, 0x102ba50c, 4);
        c.put32(header, c.r(3));
        c.set(0, c.u32(header));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) {
            report_calendar_error(c, 0x102ba51c, source, buffer, frame + 0x60, frame + 0x50, 0x21bb);
            block(c, 0x102ba564, 4);
            c.set({{3, c.toc(-0x7bac)}, {0, 0}});
            c.put8(c.r(3), 0);
            return false;
        }
    }

    block(c, 0x102ba574, 26);
    c.set(0, c.u8(header + schedule_size_offset));
    c.set(6, comparator);
    c.set({{4, c.u32(header)}, {5, schedule_row_size}});
    c.set(3, std::uint32_t(std::int8_t(c.r(0))));
    c.set(0, c.u16(frame + 0x5a));
    const auto row = c.r(4) + c.r(3) * schedule_row_size;
    c.set(3, row);
    c.put16(row + 2, c.r(0));
    c.set(0, std::uint32_t(c.i16(frame + 0x58)));
    c.put16(row, c.r(0));
    c.set(0, c.u8(frame + 0x5c));
    c.put8(row + 4, c.r(0));
    c.set(0, c.u8(header + schedule_size_offset));
    c.set(4, c.u32(header));
    c.set({{0, std::uint32_t(std::int8_t(c.r(0)))}, {3, std::uint32_t(std::int8_t(c.r(0))) * schedule_row_size}});
    c.set(0, c.r(3) + schedule_release_offset);
    c.put8(c.r(4) + c.r(0), releases);
    c.set(3, c.u8(header + schedule_size_offset));
    c.set(0, c.r(3) + 1);
    c.put8(header + schedule_size_offset, c.r(0));
    c.set(4, c.u8(header + schedule_size_offset));
    c.set(3, c.u32(header));
    c.set(4, std::uint32_t(std::int8_t(c.r(4))));
    c.call(sort_schedule_rows, 0x102ba5dc);
    return true;
}

bool domestic_release_header(Cpu& c, std::uint32_t calendar, std::uint32_t club, std::uint32_t domestic,
                             std::uint32_t excluded_nation, std::uint32_t& header) {
    block(c, 0x102ba3e8, 2);
    c.compare_logical(0, club, 0);
    if (!club) return false;
    block(c, 0x102ba3f0, 3);
    const auto id = c.i32(club);
    c.set(5, std::uint32_t(id));
    c.compare(0, id, domestic);
    if (id >= std::int32_t(domestic)) return false;
    block(c, 0x102ba3fc, 2);
    c.compare(0, id, 0);
    if (id < 0) return false;
    block(c, 0x102ba404, 3);
    const auto nation = c.u32(club + 0x2c);
    c.set(3, nation);
    c.compare_logical(0, nation, 0);
    if (!nation) return false;
    block(c, 0x102ba410, 3);
    if (!record_nonzero_byte(c, c.u8(nation + 0x120))) return false;
    block(c, 0x102ba41c, 4);
    c.set(3, c.u32(nation + nation_index_offset));
    c.set(0, c.u32(excluded_nation));
    c.compare(0, c.r(3), c.r(0));
    if (c.r(3) == c.r(0)) return false;
    block(c, 0x102ba42c, 2);
    c.set({{4, c.u32(calendar + schedule_headers_offset)}, {3, std::uint32_t(id) * schedule_header_size}});
    header = c.r(4) + c.r(3);
    return true;
}

bool eligible_release_player(Cpu& c, std::uint32_t player, std::uint32_t limit, std::uint32_t mode) {
    block(c, 0x102ba388, 2);
    c.compare_logical(0, player, 0);
    if (!player) return false;
    block(c, 0x102ba390, 5);
    c.set(3, c.u32(player));
    c.set(0, c.u32(limit));
    c.compare(0, c.r(3), c.r(0));
    if (std::int32_t(c.r(3)) >= std::int32_t(c.r(0))) return false;
    block(c, 0x102ba3a4, 2);
    if (!record_nonzero_byte(c, mode)) {
        block(c, 0x102ba3ac, 3);
        if (record_nonzero_byte(c, c.u8(player + 0x6a) & 8)) return false;
    }
    block(c, 0x102ba3b8, 2);
    if (record_nonzero_byte(c, mode)) {
        block(c, 0x102ba3c0, 3);
        if (record_nonzero_byte(c, c.u8(player + 0x6a) & 4)) return false;
    }
    return true;
}

void register_domestic_releases(Cpu& c, std::uint32_t calendar, std::uint32_t team, std::uint32_t mode,
                                std::uint32_t domestic, std::uint32_t excluded_nation, std::uint32_t limit,
                                std::uint32_t comparator, std::uint32_t source, std::uint32_t buffer) {
    block(c, 0x102ba374, 3);
    c.set({{19, 0}, {22, 0}});
    // A later eligible player with a different club flushes the pending group.
    std::uint32_t current_club = 0;
    unsigned releases = 0;
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102ba5ec, 3);
        c.set(0, slot);
        c.compare(0, slot, 50);
        if (slot == 50) return;
        block(c, 0x102ba380, 2);
        const auto offset = 0x98 + slot * 4;
        c.set(0, offset);
        const auto player = c.u32(team + offset);
        c.set(20, player);
        if (eligible_release_player(c, player, limit, mode)) {
            block(c, 0x102ba3cc, 3);
            const auto club = c.u32(player + 0x24);
            c.set(0, club);
            c.compare_logical(0, club, current_club);
            if (club == current_club) {
                block(c, 0x102ba3d8, 2);
                c.compare_logical(0, current_club, 0);
            }
            if (club == current_club && current_club) {
                block(c, 0x102ba3e0, 2);
                c.set(18, ++releases);
            } else {
                std::uint32_t header;
                if (domestic_release_header(c, calendar, current_club, domestic, excluded_nation, header) &&
                    !add_to_existing_schedule_date(c, header, releases) &&
                    !append_schedule_date(c, header, releases, comparator, source, buffer)) return;
                block(c, 0x102ba5dc, 2);
                current_club = c.u32(player + 0x24);
                releases = 1;
                c.set({{21, current_club}, {18, releases}});
            }
        }
        block(c, 0x102ba5e4, 2);
        c.set({{22, (slot + 1) * 4}, {19, slot + 1}});
    }
}

void register_domestic_fixture(Cpu& c) {
    GuestNativeScope scope(c.s, register_fixture_entry);
    block(c, register_fixture_entry, 17);
    const auto caller = c.sp(), frame = caller - 0xc0;
    const auto calendar = c.r(3), team = c.r(4), mode = c.r(5), fixture_date = c.r(6);
    c.set(0, c.lr());
    guest::transfer_saved_registers<18>(c, caller);
    const auto comparator = c.toc(-0x514c);
    c.set({{23, comparator}, {28, calendar}});
    const auto excluded_nation = c.toc(-0x7b68);
    c.set({{24, excluded_nation}, {29, team}});
    const auto limit = c.toc(-0x7be4);
    c.set({{25, limit}, {30, mode}});
    const auto buffer = c.toc(-0x7ba8);
    c.set({{26, buffer}, {19, fixture_date}});
    const auto source = c.toc(-0x513c);
    c.set({{27, source}, {21, 0}, {18, 0}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(3, frame + 0x58);
    c.call(0x10715880, 0x102ba2d4);

    block(c, 0x102ba2d4, 11);
    c.set({{5, c.toc(-0x7b04)}, {3, team + 0x98}});
    c.set({{6, c.toc(-0x7b50)}, {4, 50}});
    c.set(7, c.u32(c.r(5)));
    c.set(5, 4);
    c.set(0, c.u32(c.r(6)));
    c.set(7, c.r(7) * 2);
    c.set(6, c.toc(-0x5148));
    const auto domestic = c.r(0) - c.r(7);
    c.set(31, domestic);
    c.call(sort_schedule_rows, 0x102ba300);
    block(c, 0x102ba300, 2);
    c.compare_logical(0, fixture_date, 0);
    if (fixture_date) {
        choose_schedule_date(c, fixture_date, mode);
        register_domestic_releases(c, calendar, team, mode, domestic, excluded_nation, limit, comparator, source, buffer);
    }

    block(c, 0x102ba5f8, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<18, true>(c, caller);
    c.finish();
}


constexpr auto expire_schedule_entry = 0x102ba610u;

bool schedule_row_has_expired(Cpu& c, std::uint32_t header, std::uint32_t today, unsigned offset) {
    block(c, 0x102ba664, 10);
    const auto frame = c.sp();
    c.set(4, c.u32(today));
    const auto rows = c.u32(header);
    c.set(0, rows);
    c.put32(frame + 0x38, c.r(4));
    const auto row = rows + offset;
    c.set(4, row);
    const auto today_tail = c.u32(today + 4);
    c.set(0, today_tail);
    const auto today_year = c.u16(frame + 0x3a);
    c.set(7, today_year);
    const auto row_year = c.u16(row + 2);
    c.set(5, row_year);
    c.put32(frame + 0x3c, today_tail);
    c.compare_logical(0, today_year, row_year);

    if (row_year < today_year) {
        block(c, 0x102ba68c, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102ba694, 1);
        if (row_year != today_year) {
            block(c, 0x102ba698, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102ba6a0, 8);
            const auto today_day = c.i16(frame + 0x38);
            c.set(5, std::uint32_t(today_day));
            const auto row_day = c.i16(row);
            publish_day_order<4>(c, row_day, today_day);
        }
    }
    block(c, 0x102ba6c0, 2);
    return record_nonzero_byte(c, c.r(0));
}

unsigned count_expired_schedule_rows(Cpu& c, std::uint32_t header, std::uint32_t today) {
    block(c, 0x102ba654, 4);
    c.set({{3, 0}, {8, 0}, {6, 0}});
    unsigned expired = 0;
    for (unsigned index = 0; ; ++index) {
        block(c, 0x102ba6d8, 5);
        const auto count = c.i8(header + schedule_size_offset);
        c.set({{4, index}, {0, std::uint32_t(count)}});
        c.compare(0, index, count);
        if (int(index) >= count) return expired;
        if (schedule_row_has_expired(c, header, today, index * schedule_row_size)) {
            block(c, 0x102ba6c8, 2);
            ++expired;
            c.set({{0, expired}, {3, expired}});
        }
        block(c, 0x102ba6d0, 2);
        c.set({{6, (index + 1) * schedule_row_size}, {8, index + 1}});
    }
}

void retain_schedule_rows(Cpu& c, std::uint32_t header, unsigned expired) {
    // The rows are sorted on insertion. Drop the expired prefix, copying
    // only the live fields and preserving padding at each destination slot.
    block(c, 0x102ba6ec, 4);
    c.set({{6, expired}, {9, expired}, {7, expired * schedule_row_size}});
    unsigned count;
    for (unsigned index = expired; ; ++index) {
        block(c, 0x102ba73c, 5);
        count = c.u8(header + schedule_size_offset);
        c.set({{4, count}, {5, index}, {0, std::uint32_t(std::int8_t(count))}});
        c.compare(0, index, std::int8_t(count));
        if (int(index) >= std::int8_t(count)) break;

        block(c, 0x102ba6fc, 16);
        c.set(0, index);
        const auto rows = c.u32(header);
        c.set({{8, rows}, {0, index - expired}, {9, index + 1}});
        const auto offset = (index - expired) * schedule_row_size;
        c.set(4, offset);
        const auto source = rows + index * schedule_row_size;
        c.set(5, source);
        c.set(0, c.u16(source + 2));
        c.set(7, (index + 1) * schedule_row_size);
        const auto target = rows + offset;
        c.set(4, target);
        c.put16(target + 2, c.r(0));
        c.set(0, std::uint32_t(c.i16(source)));
        c.put16(target, c.r(0));
        c.set(0, c.u8(source + 4));
        c.put8(target + 4, c.r(0));
        c.set(0, c.u8(source + schedule_release_offset));
        c.put8(target + schedule_release_offset, c.r(0));
    }

    block(c, 0x102ba750, 5);
    c.set(0, count - expired);
    c.put8(header + schedule_size_offset, c.r(0));
    if (record_nonzero_byte(c, c.u8(header + schedule_size_offset))) return;

    block(c, 0x102ba764, 3);
    const auto rows = c.u32(header);
    c.set(3, rows);
    c.compare_logical(0, rows, 0);
    if (!rows) return;
    block(c, 0x102ba770, 1);
    c.call(0x10775170, 0x102ba774);
    block(c, 0x102ba774, 3);
    c.set(0, 0);
    c.put8(header + schedule_capacity_offset, 0);
    c.put32(header, 0);
}

void expire_domestic_schedule(Cpu& c) {
    GuestNativeScope scope(c.s, expire_schedule_entry);
    block(c, expire_schedule_entry, 17);
    const auto caller = c.sp(), frame = caller - 0x50, calendar = c.r(3);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(5, c.toc(-0x7b04));
    c.put32(caller - 8, c.r(30));
    c.set(30, 0);
    c.set(4, c.toc(-0x7b50));
    c.put32(caller - 12, c.r(29));
    const auto today = c.toc(-0x7b80);
    c.set(31, today);
    c.put32(caller - 16, c.r(28));
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto nations = c.u32(c.r(5));
    c.set(5, nations);
    const auto clubs = c.u32(c.r(4));
    c.set({{0, clubs}, {4, nations * 2}});
    const auto headers = c.u32(calendar + schedule_headers_offset);
    const auto domestic = std::int32_t(clubs - nations * 2);
    c.set({{28, headers}, {29, std::uint32_t(domestic)}});

    for (int club = 0; ; ++club) {
        block(c, 0x102ba788, 2);
        c.compare(0, club, domestic);
        if (club >= domestic) break;
        const auto header = headers + unsigned(club) * schedule_header_size;
        const auto expired = count_expired_schedule_rows(c, header, today);
        retain_schedule_rows(c, header, expired);
        block(c, 0x102ba780, 2);
        c.set({{30, std::uint32_t(club + 1)}, {28, header + schedule_header_size}});
    }

    block(c, 0x102ba790, 8);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.set(28, c.u32(caller - 16));
    c.finish();
}

constexpr auto mark_fixtures_entry = 0x102ba7b0u;
constexpr unsigned fixture_marks_offset = 0x24, fixture_groups_offset = 0x98, fixture_group_size = 0x4c;

bool record_nonzero_pointer(Cpu& c, unsigned reg) {
    const auto pointer = c.r(3);
    c.set(reg, pointer);
    const auto high = c.cr(0) & 0xf0;
    c.compare(0, std::int32_t(pointer), 0);
    c.set_cr(0, high | c.cr(0));
    return pointer != 0;
}

void mark_fixture_side_by_nation(Cpu& c, std::uint32_t calendar, std::uint32_t match,
                                 std::int32_t domestic, bool away) {
    const auto pc = away ? 0x102ba92cu : 0x102ba8f0u;
    block(c, pc, 3);
    const auto club = c.u32(match + (away ? 0x20 : 0x1c));
    c.set(3, club);
    c.compare_logical(0, club, 0);
    if (!club) return;
    block(c, pc + 12, 3);
    const auto nation = c.u32(club + 0x2c);
    c.set(4, nation);
    c.compare_logical(0, nation, 0);
    if (!nation) return;
    block(c, pc + 24, 3);
    if (!record_nonzero_byte(c, c.u8(nation + 0x120))) return;
    block(c, pc + 36, 3);
    const auto club_id = c.i32(club);
    c.set(4, std::uint32_t(club_id));
    c.compare(0, club_id, domestic);
    if (club_id >= domestic) return;
    block(c, pc + 48, away ? 4 : 3);
    const auto marks = c.u32(calendar + fixture_marks_offset);
    c.set({{3, marks}, {0, 3}});
    c.put8(marks + std::uint32_t(club_id), 3);
}

unsigned domestic_fixture_mark(Cpu& c, std::uint32_t match, std::uint32_t home) {
    if (home) {
        block(c, 0x102ba98c, 4);
        const auto home_competition = c.u32(home + 0x30);
        c.set(0, home_competition);
        const auto competition = c.u32(match + 0x14);
        c.set(5, competition);
        c.compare_logical(0, home_competition, competition);
        if (home_competition == competition) {
            block(c, 0x102ba9ac, 2);
            c.set(5, 1);
            return 1;
        }
        block(c, 0x102ba99c, 4);
        const auto away = c.u32(match + 0x20);
        c.set(3, away);
        const auto away_competition = c.u32(away + 0x38);
        c.set(0, away_competition);
        c.compare_logical(0, away_competition, competition);
        if (away_competition == competition) {
            block(c, 0x102ba9ac, 2);
            c.set(5, 1);
            return 1;
        }
    }
    block(c, 0x102ba9b4, 1);
    c.set(5, 2);
    return 2;
}

void mark_domestic_fixture_side(Cpu& c, std::uint32_t calendar, std::uint32_t club,
                                std::int32_t domestic, unsigned mark, std::uint32_t pc) {
    c.compare_logical(0, club, 0);
    if (!club) return;
    block(c, pc + 8, 3);
    const auto club_id = c.i32(club);
    c.set(0, std::uint32_t(club_id));
    c.compare(0, club_id, domestic);
    if (club_id >= domestic) return;
    block(c, pc + 20, 2);
    const auto marks = c.u32(calendar + fixture_marks_offset);
    c.set(3, marks);
    c.put8(marks + std::uint32_t(club_id), mark);
}

void mark_calendar_match(Cpu& c, std::uint32_t calendar, std::uint32_t group, std::uint32_t match,
                          std::uint32_t competitions, std::int32_t domestic) {
    block(c, 0x102ba8d0, 3);
    const auto group_nation = c.u32(group);
    c.set(0, group_nation);
    c.compare_logical(0, group_nation, 0);
    const auto gate = group_nation ? 0x102ba96cu : 0x102ba8dcu;
    block(c, gate, 3);
    c.set(3, c.u32(competitions));
    c.set(4, c.u32(match + 0x14));
    c.call(0x10494d20, gate + 12);
    block(c, gate + 12, 2);
    if (record_nonzero_byte(c, c.r(3))) return;

    if (!group_nation) {
        mark_fixture_side_by_nation(c, calendar, match, domestic, false);
        mark_fixture_side_by_nation(c, calendar, match, domestic, true);
        return;
    }
    block(c, 0x102ba980, 3);
    const auto home = c.u32(match + 0x1c);
    c.set(4, home);
    c.compare_logical(0, home, 0);
    const auto mark = domestic_fixture_mark(c, match, home);
    block(c, 0x102ba9b8, 2);
    mark_domestic_fixture_side(c, calendar, home, domestic, mark, 0x102ba9b8);
    block(c, 0x102ba9d4, 3);
    const auto away = c.u32(match + 0x20);
    c.set(3, away);
    mark_domestic_fixture_side(c, calendar, away, domestic, mark, 0x102ba9d8);
}

void mark_fixture_group(Cpu& c, std::uint32_t calendar, std::uint32_t group, std::uint32_t date,
                         std::uint32_t fixtures, std::uint32_t competitions, std::int32_t domestic) {
    block(c, 0x102ba89c, 2);
    c.set(25, 0);
    for (unsigned slot = 0; ; ++slot) {
        block(c, 0x102baa08, 3);
        c.set(0, slot);
        c.compare(0, slot, 2);
        if (slot > 2) return;
        block(c, 0x102ba8a4, 5);
        c.set(3, c.u32(fixtures));
        c.set(4, date);
        const std::uint32_t kind = c.u8(group + 0x14);
        c.set(6, kind);
        c.set(5, slot);
        fix_man::call(c, 0x1048d420, 0x102ba8b8, [&] { return fix_man::list_at_date(c, date, slot, kind); });
        block(c, 0x102ba8b8, 2);
        if (record_nonzero_pointer(c, 23)) {
            const auto list = c.r(23);
            block(c, 0x102ba8c0, 3);
            c.set(0, c.u32(list + 4));
            c.put32(list + 12, c.r(0));
            for (;;) {
                block(c, 0x102ba9f4, 2);
                c.set(3, list);
                c.call(0x10738e00, 0x102ba9fc);
                block(c, 0x102ba9fc, 2);
                if (!record_nonzero_pointer(c, 20)) break;
                mark_calendar_match(c, calendar, group, c.r(20), competitions, domestic);
            }
        }
        block(c, 0x102baa04, 1);
        c.set(25, slot + 1);
    }
}

void mark_domestic_fixtures(Cpu& c) {
    GuestNativeScope scope(c.s, mark_fixtures_entry);
    block(c, mark_fixtures_entry, 20);
    const auto caller = c.sp(), frame = caller - 0x90, calendar = c.r(3), date = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<20>(c, caller);
    c.set(21, calendar);
    c.set(5, c.toc(-0x7b04));
    c.set(3, c.toc(-0x7b50));
    c.set(22, date);
    const auto groups = c.toc(-0x7b44);
    c.set(29, groups);
    const auto competitions = c.toc(-0x7b54);
    c.set(30, competitions);
    const auto fixtures = c.toc(-0x7a60);
    c.set(31, fixtures);
    const auto buffer = c.toc(-0x7ba8);
    c.set(23, buffer);
    const auto source = c.toc(-0x513c);
    c.set(20, source);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto existing = c.u32(calendar + fixture_marks_offset);
    c.set(0, existing);
    const auto nations = c.u32(c.r(5));
    c.set(4, nations);
    c.compare_logical(0, existing, 0);
    const auto clubs = c.u32(c.r(3));
    c.set({{0, clubs}, {3, nations * 2}});
    const auto domestic = std::int32_t(clubs - nations * 2);
    c.set(24, std::uint32_t(domestic));

    bool ready = existing != 0;
    if (!ready) {
        block(c, 0x102ba800, 3);
        c.set({{3, std::uint32_t(domestic)}, {4, 1}});
        c.call(0x10775200, 0x102ba80c);
        block(c, 0x102ba80c, 4);
        c.put32(calendar + fixture_marks_offset, c.r(3));
        const auto marks = c.u32(calendar + fixture_marks_offset);
        c.set(0, marks);
        c.compare_logical(0, marks, 0);
        ready = marks != 0;
        if (!ready) {
            report_calendar_error(c, 0x102ba81c, source, buffer, frame + 0x40, frame + 0x38, 0x221c);
            block(c, 0x102ba864, 4);
            c.set({{3, c.toc(-0x7bac)}, {0, 0}});
            c.put8(c.r(3), 0);
        }
    }

    if (ready) {
        block(c, 0x102ba874, 3);
        c.set({{26, 2}, {28, fixture_groups_offset}});
        for (unsigned index = 2; ; ++index) {
            block(c, 0x102baa1c, 3);
            c.set(0, index);
            c.compare(0, index, 34);
            if (index == 34) break;
            block(c, 0x102ba880, 4);
            const auto offset = index * fixture_group_size, group = groups + offset;
            c.set(27, group);
            const auto nation = c.u32(group);
            c.set(3, nation);
            c.compare_logical(0, nation, 0);
            bool eligible = true;
            if (nation) {
                block(c, 0x102ba890, 3);
                eligible = record_nonzero_byte(c, c.u8(nation + 0x120));
            }
            if (eligible) mark_fixture_group(c, calendar, group, date, fixtures, competitions, domestic);
            block(c, 0x102baa14, 2);
            c.set({{28, offset + fixture_group_size}, {26, index + 1}});
        }
    }

    block(c, 0x102baa28, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<20, true>(c, caller);
    c.finish();
}

constexpr auto apply_fixture_marks_entry = 0x102baa40u;

void mark_fixture_window(Cpu& c, std::uint32_t calendar, std::uint32_t date) {
    const auto frame = c.sp();
    block(c, 0x102baad0, 3);
    c.set({{3, calendar}, {4, date}});
    call_national_owner(c, mark_fixtures_entry, 0x102baadc, mark_domestic_fixtures);
    block(c, 0x102baadc, 4);
    c.set({{4, date}, {3, frame + 0x50}, {5, 1}});
    c.call(0x10717b20, 0x102baaec);
    block(c, 0x102baaec, 9);
    const auto temporary = frame + 0x68;
    c.set(6, std::uint32_t(c.i16(frame + 0x50)));
    c.set(3, calendar);
    c.set(5, c.u16(frame + 0x52));
    c.set(4, temporary);
    c.set(0, c.u8(frame + 0x54));
    c.put16(temporary, c.r(6));
    c.put16(temporary + 2, c.r(5));
    c.put8(temporary + 4, c.r(0));
    call_national_owner(c, mark_fixtures_entry, 0x102bab10, mark_domestic_fixtures);
    block(c, 0x102bab10, 4);
    c.set({{3, frame + 0x48}, {4, temporary}, {5, 2}});
    c.call(0x10717890, 0x102bab20);
    block(c, 0x102bab20, 9);
    c.set(0, c.u8(frame + 0x4c));
    c.set(3, calendar);
    c.set(6, c.u16(frame + 0x4a));
    c.set(4, temporary);
    c.set(5, std::uint32_t(c.i16(frame + 0x48)));
    c.put16(temporary + 2, c.r(6));
    c.put16(temporary, c.r(5));
    c.put8(temporary + 4, c.r(0));
    call_national_owner(c, mark_fixtures_entry, 0x102bab44, mark_domestic_fixtures);
}

bool release_is_before_window(Cpu& c, std::uint32_t row, std::uint32_t tail) {
    const auto frame = c.sp();
    c.set(5, row);
    const auto lower_year = c.u16(frame + 0x42);
    c.set(9, lower_year);
    const auto year = c.u16(row + 2);
    c.set(8, year);
    c.put32(frame + 0x44, tail);
    c.compare_logical(0, lower_year, year);
    if (year < lower_year) {
        block(c, 0x102baba8, 2);
        c.set(8, 1);
    } else {
        block(c, 0x102babb0, 1);
        if (year != lower_year) {
            block(c, 0x102babb4, 2);
            c.set(8, 0);
        } else {
            block(c, 0x102babbc, 8);
            const auto lower_day = c.i16(frame + 0x40);
            c.set(10, std::uint32_t(lower_day));
            const auto day = c.i16(row);
            publish_day_order<9, 8>(c, day, lower_day);
        }
    }
    block(c, 0x102babdc, 2);
    return record_nonzero_byte(c, c.r(8), 8);
}

bool release_is_after_window(Cpu& c, std::uint32_t row) {
    const auto frame = c.sp();
    block(c, 0x102babe4, 8);
    c.set(9, c.u32(frame + 0x70));
    const auto tail = c.u32(frame + 0x74);
    c.set(8, tail);
    c.put32(frame + 0x38, c.r(9));
    const auto year = c.u16(row + 2);
    c.set(9, year);
    const auto upper_year = c.u16(frame + 0x3a);
    c.set(10, upper_year);
    c.put32(frame + 0x3c, tail);
    c.compare_logical(0, upper_year, year);
    if (year > upper_year) {
        block(c, 0x102bac04, 2);
        c.set(8, 1);
    } else {
        block(c, 0x102bac0c, 1);
        if (year != upper_year) {
            block(c, 0x102bac10, 2);
            c.set(8, 0);
        } else {
            block(c, 0x102bac18, 8);
            const auto upper_day = c.i16(frame + 0x38);
            c.set(8, std::uint32_t(upper_day));
            const auto day = c.i16(row);
            c.set(10, std::uint32_t(day));
            publish_day_order<9, 8>(c, upper_day, day);
        }
    }
    block(c, 0x102bac38, 2);
    return record_nonzero_byte(c, c.r(8), 8);
}

unsigned count_window_releases(Cpu& c, std::uint32_t calendar, unsigned club) {
    const auto frame = c.sp();
    block(c, 0x102bab70, 6);
    const auto lower = c.u32(frame + 0x78);
    c.set({{3, lower}, {6, 0}});
    const auto tail = c.u32(frame + 0x7c);
    c.set({{0, tail}, {7, 0}, {4, 0}});
    unsigned releases = 0;
    for (unsigned index = 0; ; ++index) {
        block(c, 0x102bac50, 7);
        const auto headers = c.u32(calendar + schedule_headers_offset);
        c.set({{5, headers}, {8, index}});
        const auto header = headers + club * schedule_header_size;
        c.set(9, header);
        const auto count = c.i8(header + schedule_size_offset);
        c.set(5, std::uint32_t(count));
        c.compare(0, index, count);
        if (int(index) >= count) return releases;
        block(c, 0x102bab88, 8);
        const auto rows = c.u32(header);
        c.set(5, rows);
        c.put32(frame + 0x40, lower);
        const auto row = rows + index * schedule_row_size;
        if (!release_is_before_window(c, row, tail)) {
            if (release_is_after_window(c, row)) return releases;
            block(c, 0x102bac40, 2);
            const auto weight = c.u8(row + schedule_release_offset);
            releases += weight;
            c.set({{5, weight}, {6, releases}});
        }
        block(c, 0x102bac48, 2);
        c.set({{4, (index + 1) * schedule_row_size}, {7, index + 1}});
    }
}

void apply_fixture_marks(Cpu& c) {
    GuestNativeScope scope(c.s, apply_fixture_marks_entry);
    block(c, apply_fixture_marks_entry, 17);
    const auto caller = c.sp(), frame = caller - 0xa0, calendar = c.r(3), date = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<24>(c, caller);
    c.set(24, calendar);
    c.set(5, c.toc(-0x7b04));
    c.set({{3, c.toc(-0x7b50)}, {25, date}});
    const auto clubs = c.toc(-0x7be8);
    c.set(30, clubs);
    const auto fixtures = c.toc(-0x7a60);
    c.set(31, fixtures);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(5, c.u32(c.r(5)));
    const auto total = c.u32(c.r(3));
    c.set({{0, total}, {3, frame + 0x60}});
    const auto national = c.r(5) * 2;
    const auto domestic = std::int32_t(total - national);
    c.set({{5, national}, {26, std::uint32_t(domestic)}, {5, 1}});
    c.call(0x10717b20, 0x102baa84);

    block(c, 0x102baa84, 10);
    c.set(5, std::uint32_t(c.i16(frame + 0x60)));
    c.set(4, date);
    c.set(6, c.u16(frame + 0x62));
    c.set(3, frame + 0x58);
    c.set(0, c.u8(frame + 0x64));
    c.put16(frame + 0x78, c.r(5));
    c.set(5, 1);
    c.put16(frame + 0x7a, c.r(6));
    c.put8(frame + 0x7c, c.r(0));
    c.call(0x10717890, 0x102baaac);
    block(c, 0x102baaac, 9);
    const auto marks = c.u32(calendar + fixture_marks_offset);
    c.set(0, marks);
    c.set(4, std::uint32_t(c.i16(frame + 0x58)));
    c.set(3, c.u16(frame + 0x5a));
    c.compare_logical(0, marks, 0);
    c.set(0, c.u8(frame + 0x5c));
    c.put16(frame + 0x70, c.r(4));
    c.put16(frame + 0x72, c.r(3));
    c.put8(frame + 0x74, c.r(0));
    if (!marks) mark_fixture_window(c, calendar, date);

    block(c, 0x102bab44, 4);
    c.set({{29, 0}, {27, 0}, {28, 0}});
    for (int club = 0; ; ++club) {
        block(c, 0x102bac98, 2);
        c.compare(0, club, domestic);
        if (club >= domestic) break;
        block(c, 0x102bab54, 5);
        const auto current_marks = c.u32(calendar + fixture_marks_offset);
        c.set(3, current_marks);
        const auto mark = c.i8(current_marks + unsigned(club));
        c.set(0, std::uint32_t(mark));
        c.compare(0, mark, 1);
        if (mark != 1) {
            block(c, 0x102bab68, 2);
            c.compare(0, mark, 2);
        }
        if (mark == 1 || mark == 2) {
            const auto releases = std::int8_t(count_window_releases(c, calendar, unsigned(club)));
            block(c, 0x102bac6c, 3);
            c.set(0, std::uint32_t(releases));
            c.compare(0, releases, 2);
            if (releases > 2) {
                block(c, 0x102bac78, 5);
                c.set(0, c.u32(clubs));
                c.set(5, date);
                const auto manager = c.u32(fixtures), record = c.r(0) + unsigned(club) * 0x248;
                c.set(3, manager);
                c.set(4, record);
                fix_man::call(c, 0x1048a020, 0x102bac8c, [&] { fix_man::readd_club_fixtures(c, manager, record, date); });
            }
        }
        block(c, 0x102bac8c, 3);
        const auto next = std::uint32_t(club + 1);
        c.set({{29, next * schedule_header_size}, {28, next * 0x248}, {27, next}});
    }

    block(c, 0x102baca0, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<24, true>(c, caller);
    c.finish();
}

constexpr auto queue_calendar_notice_entry = 0x102bacc0u, publish_calendar_notices_entry = 0x102bad10u;
constexpr unsigned calendar_notice_list_offset = 0x28, calendar_notice_message_offset = 0x40;
constexpr unsigned calendar_notice_clubs_offset = 0x124;

void queue_calendar_notice(Cpu& c) {
    GuestNativeScope scope(c.s, queue_calendar_notice_entry);
    block(c, queue_calendar_notice_entry, 5);
    const auto caller = c.sp(), frame = caller - 0x40, calendar = c.r(3), club = c.r(4), nation = c.r(5);
    c.set(0, c.lr());
    c.compare_logical(0, club, 0);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    if (club) {
        block(c, 0x102bacd4, 2);
        c.compare_logical(0, nation, 0);
        if (nation) {
            block(c, 0x102bace0, 6);
            c.put32(frame + 0x38, club);
            c.set({{3, calendar + calendar_notice_list_offset}, {4, frame + 0x38}});
            c.put32(frame + 0x3c, nation);
            c.set(5, 8);
            c.call(0x10738d10, 0x102bacf8);
        } else block(c, 0x102bacdc, 1);
    }
    block(c, 0x102bacf8, 4);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.finish();
}

struct CalendarNoticeQueue {
    std::uint32_t list, message, clubs, region_codes, nations, manager;
    std::uint32_t variant_seed, variant_start, variant_end, variant_cursor;
    std::uint32_t log, local_nation, local_manager, managers;
};

struct CalendarNoticeGroup {
    std::uint32_t nation = 0;
    unsigned count = 0;
};

CalendarNoticeGroup collect_calendar_notice_group(Cpu& c, const CalendarNoticeQueue& q) {
    block(c, 0x102bad70, 4);
    c.set(0, c.u32(q.list + 4));
    c.set(15, 0);
    c.put32(q.list + 12, c.r(0));
    CalendarNoticeGroup group;
    for (;;) {
        block(c, 0x102bade4, 2);
        c.set(3, q.list);
        c.call(0x10738e00, 0x102badec);
        block(c, 0x102badec, 2);
        if (!record_nonzero_pointer(c, 16)) break;
        const auto pair = c.r(16);
        block(c, 0x102bad84, 3);
        const auto club = c.u32(pair);
        c.set(0, club);
        c.compare_logical(0, club, 0);
        if (!club) continue;
        block(c, 0x102bad90, 2);
        c.compare_logical(0, group.nation, 0);
        if (!group.nation) {
            block(c, 0x102bad98, 5);
            group.nation = c.u32(pair + 4);
            c.set({{15, group.nation}, {3, q.message}, {4, 0}});
            c.set(5, c.u32(group.nation));
            c.call(set_news_field, 0x102badac);
            block(c, 0x102badac, 2);
            group.count = 0;
            c.set(14, 0);
        } else {
            block(c, 0x102badb4, 3);
            const auto nation = c.u32(pair + 4);
            c.set(0, nation);
            c.compare_logical(0, nation, group.nation);
            if (nation != group.nation) continue;
        }

        block(c, 0x102badc0, 9);
        const auto entry = c.u32(pair);
        c.set(5, entry);
        const auto index = std::uint32_t(std::int8_t(group.count));
        c.set({{0, index}, {4, index * 4}, {3, q.clubs}});
        const auto club_id = c.u32(entry);
        c.set({{5, club_id}, {0, 0}, {14, ++group.count}});
        c.put32(q.clubs + index * 4, club_id);
        c.put32(pair, 0);
    }
    return group;
}

template<unsigned Variants>
void choose_calendar_notice_variant(Cpu& c, const CalendarNoticeQueue& q, std::uint32_t pc,
                                    unsigned field) {
    block(c, pc, 6);
    const auto cursor = c.u32(q.variant_cursor);
    c.set(3, cursor);
    const auto last = c.u32(q.variant_end);
    c.set(0, last);
    const auto next = cursor + 2;
    c.set(3, next);
    c.compare_logical(0, next, last);
    c.put32(q.variant_cursor, next);
    if (next > last) {
        block(c, pc + 24, 2);
        c.put32(q.variant_cursor, q.variant_start);
        c.call(0x1077b770, pc + 32);
        block(c, pc + 32, 2);
        c.set(0, std::uint16_t(c.r(3)));
        c.put32(q.variant_seed, c.r(0));
    }
    block(c, pc + 40, Variants == 4 ? 12 : 11);
    const auto selected = c.u32(q.variant_cursor);
    c.set({{5, selected}, {3, q.message}});
    const auto seed = c.u32(q.variant_seed);
    c.set({{0, seed}, {4, field}});
    const auto sum = seed + c.u16(selected);
    const auto remainder = std::int32_t(sum) % std::int32_t(Variants);
    // The two original divisions publish different volatile r0 residues.
    const auto sign = sum >> 31;
    const auto residue = Variants == 4 ? std::uint32_t(remainder) - sign : (sum & 1) ^ sign;
    c.set({{0, residue}, {5, std::uint32_t(remainder)}});
    c.call(set_news_field, pc + (Variants == 4 ? 88 : 84));
}

void calendar_notice_metadata(Cpu& c, const CalendarNoticeQueue& q, std::uint32_t nation) {
    const auto frame = c.sp();
    block(c, 0x102baeb8, 9);
    c.set({{3, 0}, {0, UINT32_MAX}});
    c.put32(frame + 0x3c, 0);
    c.set(5, frame + 0x3c);
    c.set(3, c.u32(q.manager));
    c.set(6, frame + 0x38);
    c.put32(frame + 0x38, UINT32_MAX);
    c.set(4, c.u32(nation));
    c.call(0x1049d330, 0x102baedc);
    for (unsigned field = 4; field <= 5; ++field) {
        const auto pc = field == 4 ? 0x102baedcu : 0x102baedcu + 16;
        block(c, pc, 4);
        c.set(5, c.u32(frame + (field == 4 ? 0x3c : 0x38)));
        c.set({{3, q.message}, {4, field}});
        c.call(set_news_field, pc + 16);
    }
    block(c, 0x102baefc, 8);
    const auto id = c.u32(nation);
    c.set({{0, id}, {3, q.message}});
    const auto nations = c.u32(q.nations);
    c.set({{5, nations}, {4, 6}, {0, id * 4}});
    const auto record = c.u32(nations + id * 4);
    c.set(5, record);
    c.set(5, std::uint32_t(c.i16(record + 0x40)));
    c.call(set_news_field, 0x102baf1c);
}

void order_calendar_notice_clubs(Cpu& c, const CalendarNoticeQueue& q, int count) {
    block(c, 0x102baf1c, 8);
    c.set(3, std::uint32_t(count));
    const auto records = c.u32(q.region_codes);
    c.set({{5, records}, {12, std::uint32_t(count - 2)}, {10, q.clubs},
           {16, std::uint32_t(count - 1)}, {8, 0}, {4, 0}});
    // The last queued club stays in its slot. The original descending
    // exchange sort only visits the preceding clubs.
    for (int outer = 0; ; ++outer) {
        block(c, 0x102bafa4, 3);
        c.set(3, outer);
        c.compare(0, outer, count - 2);
        if (outer >= count - 2) return;
        block(c, 0x102baf3c, 5);
        const auto current = q.clubs + unsigned(outer) * 4;
        c.set({{0, unsigned(outer + 1)}, {9, unsigned(outer + 1)}, {3, unsigned(outer + 1) * 4},
               {11, current + 4}});
        for (int inner = outer + 1; ; ++inner) {
            block(c, 0x102baf8c, 3);
            c.set(0, inner);
            c.compare(0, inner, count - 1);
            if (inner >= count - 1) break;
            block(c, 0x102baf50, 10);
            const auto other = q.clubs + unsigned(inner) * 4;
            const auto a = c.u32(current);
            c.set(6, a);
            const auto b = c.u32(other);
            c.set({{7, b}, {29, a * 0x248}, {18, b * 0x248}, {0, a * 0x248 + 0x1ec}});
            const auto left = c.i16(records + c.r(0));
            c.set({{0, std::uint32_t(left)}, {18, b * 0x248 + 0x1ec}});
            const auto right = c.i16(records + c.r(18));
            c.set(18, std::uint32_t(right));
            c.compare(0, left, right);
            if (left < right) {
                block(c, 0x102baf78, 2);
                c.put32(current, b);
                c.put32(other, a);
            }
            block(c, 0x102baf80, 3);
            c.set({{3, unsigned(inner + 1) * 4}, {11, other + 4}, {9, unsigned(inner + 1)}});
        }
        block(c, 0x102baf98, 3);
        c.set({{4, unsigned(outer + 1) * 4}, {10, current + 4}, {8, unsigned(outer + 1)}});
    }
}

void publish_calendar_notice_group(Cpu& c, const CalendarNoticeQueue& q, CalendarNoticeGroup group) {
    const auto count = std::int8_t(group.count);
    block(c, 0x102badfc, 4);
    c.set({{3, q.message}, {5, std::uint32_t(count)}, {4, 1}});
    c.call(set_news_field, 0x102bae0c);
    choose_calendar_notice_variant<4>(c, q, 0x102bae0c, 2);
    choose_calendar_notice_variant<2>(c, q, 0x102bae64, 3);
    calendar_notice_metadata(c, q, group.nation);
    order_calendar_notice_clubs(c, q, count);

    block(c, 0x102bafb0, 5);
    c.set({{16, 0}, {29, std::uint32_t(count)}, {18, 0}, {30, q.clubs}});
    for (int index = 0; ; ++index) {
        block(c, 0x102bafe8, 3);
        c.set(0, index);
        c.compare(0, index, count);
        if (index >= count) break;
        block(c, 0x102bafc8, 5);
        c.set(0, index + 7);
        c.set(5, c.u32(q.clubs + unsigned(index) * 4));
        c.set({{3, q.message}, {4, std::uint32_t(std::int8_t(index + 7))}});
        c.call(set_news_field, 0x102bafdc);
        block(c, 0x102bafdc, 3);
        c.set({{18, unsigned(index + 1) * 4}, {30, q.clubs + unsigned(index + 1) * 4}, {16, unsigned(index + 1)}});
    }
    block(c, 0x102baff4, 4);
    const auto id = c.u32(group.nation);
    c.set(3, id);
    const auto local = c.u32(q.local_nation);
    c.set(0, local);
    c.compare(0, id, local);
    if (id == local) {
        block(c, 0x102bb004, 7);
        c.set(0, c.u32(q.local_manager));
        c.set(4, q.message);
        c.set(5, c.u32(q.managers));
        c.set(0, c.r(0) * 0xc8);
        c.set(3, c.u32(q.log));
        c.set(5, c.r(5) + c.r(0));
        c.call(0x102cc730, 0x102bb020);
        block(c, 0x102bb020, 1);
    } else {
        block(c, 0x102bb024, 3);
        c.set({{3, c.u32(q.log)}, {4, q.message}});
        c.call(0x102cc8e0, 0x102bb030);
        block(c, 0x102bb030, 1);
    }
}

void publish_calendar_notices(Cpu& c) {
    GuestNativeScope scope(c.s, publish_calendar_notices_entry);
    block(c, publish_calendar_notices_entry, 19);
    const auto caller = c.sp(), frame = caller - 0x310, calendar = c.r(3);
    c.set(0, c.lr());
    guest::transfer_saved_registers<13>(c, caller);
    c.set({{19, c.toc(-0x7424)}, {31, calendar}});
    c.set(20, c.toc(-0x7b5c));
    c.set(21, c.toc(-0x7a70));
    c.set(22, c.toc(-0x7520));
    c.set(23, c.toc(-0x7b90));
    c.set(24, c.toc(-0x7b8c));
    c.set(25, c.toc(-0x7b88));
    c.set(26, c.toc(-0x7b84));
    c.set(13, c.toc(-0x7be8));
    c.set(27, c.toc(-0x7bf0));
    c.set(28, c.toc(-0x6948));
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto list = calendar + calendar_notice_list_offset;
    const auto queued = c.i16(list);
    c.set(0, std::uint32_t(queued));
    c.compare(0, queued, 0);
    if (queued) {
        const CalendarNoticeQueue q{list, frame + calendar_notice_message_offset,
            frame + calendar_notice_clubs_offset, c.r(13), c.r(20), c.r(19),
            c.r(23), c.r(24), c.r(25), c.r(26), c.r(27), c.r(28), c.r(21), c.r(22)};
        block(c, 0x102bad5c, 4);
        c.set({{3, q.message}, {4, 0x2c}, {5, 0}});
        c.call(create_news, 0x102bad6c);
        block(c, 0x102bad6c, 1);
        c.set(17, q.clubs);
        for (;;) {
            const auto group = collect_calendar_notice_group(c, q);
            block(c, 0x102badf4, 2);
            c.compare_logical(0, group.nation, 0);
            if (!group.nation) break;
            publish_calendar_notice_group(c, q, group);
        }
        block(c, 0x102bb034, 2);
        c.set(3, list);
        c.call(0x10738ca0, 0x102bb03c);
    }
    block(c, 0x102bb03c, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<13, true>(c, caller);
    c.finish();
}

constexpr auto render_calendar_notice_entry = 0x102bb050u;
constexpr auto read_news_word = 0x102cb570u;
constexpr auto format_calendar_phrase = 0x10727890u;

struct CalendarNoticeRender {
    std::uint32_t frame, label, clubs, nations, competitions, output, pool;
    std::uint32_t nation, year;
    std::int32_t count, variant, detail, primary, secondary;
};

CalendarNoticeRender read_calendar_notice(Cpu& c, GuestNativeScope& scope) {
    block(c, render_calendar_notice_entry, 15);
    const auto caller = c.sp(), frame = caller - 0x6b0;
    const auto item = c.r(4), mode = c.r(5), output = c.r(6);
    c.set(0, c.lr());
    guest::transfer_saved_registers<13>(c, caller);
    c.set(18, item);
    const auto label = c.toc(-0x7bb8);
    c.set(23, label);
    const auto clubs = c.toc(-0x7be8);
    c.set({{25, clubs}, {13, mode}});
    const auto nations = c.toc(-0x7bbc);
    c.set({{21, nations}, {28, output}});
    const auto competitions = c.toc(-0x7b98);
    c.set({{22, competitions}, {3, item}});
    const auto pool = c.toc(-0x513c);
    c.set({{30, pool}, {4, 0}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.call(read_news_word, 0x102bb08c);
    block(c, 0x102bb08c, 4);
    const auto nation = c.r(3);
    c.set({{24, nation}, {3, item}, {4, 1}});
    c.call(read_news_word, 0x102bb09c);
    block(c, 0x102bb09c, 5);
    const auto count = c.r(3);
    c.set({{0, count}, {3, item}, {29, count}, {4, 2}});
    c.call(read_news_word, 0x102bb0b0);

    // Each following field has the same call shape, apart from the final
    // setup of the club list index.
    constexpr std::array result_register{15u, 20u, 27u, 26u};
    constexpr std::array continuation{0x102bb0b0u, 0x102bb0c0u, 0x102bb0d0u, 0x102bb0e0u};
    std::array<std::uint32_t, 4> words{};
    for (unsigned index = 0; index < words.size(); ++index) {
        const auto pc = continuation[index];
        const bool last = index == words.size() - 1;
        block(c, pc, last ? 5 : 4);
        words[index] = c.r(3);
        c.set({{result_register[index], words[index]}, {3, item}, {4, index + 3}});
        if (last) c.set(19, 7);
        c.call(read_news_word, pc + (last ? 20 : 16));
    }

    block(c, 0x102bb0f4, 6);
    const auto year = c.r(3), club_words = frame + 0xe0, end = count + 7;
    c.set({{0, 7}, {31, year}, {16, club_words}, {17, end}, {14, 28}});
    for (unsigned field = 7; ; ++field) {
        block(c, 0x102bb128, 3);
        const auto index = std::int8_t(field);
        c.set(0, std::uint32_t(index));
        c.compare(0, index, end);
        if (index >= std::int32_t(end)) break;
        block(c, 0x102bb10c, 3);
        c.set({{3, item}, {4, field}});
        c.call(read_news_word, 0x102bb118);
        block(c, 0x102bb118, 4);
        const auto offset = (field - 7) * 4;
        c.set({{0, offset}, {19, field + 1}});
        c.put32(club_words + offset, c.r(3));
        c.set(14, (field + 1) * 4);
    }
    block(c, 0x102bb134, 5);
    c.set({{3, count}, {4, frame + 0x68}, {5, 0x78}, {6, 0}});
    c.call(0x10746a70, 0x102bb148);
    return {frame, label, clubs, nations, competitions, output, pool, nation, year,
        std::int32_t(count), std::int32_t(words[0]), std::int32_t(words[1]),
        std::int32_t(words[2]), std::int32_t(words[3])};
}

void format_calendar_single_club(Cpu& c, const CalendarNoticeRender& notice,
                                  std::uint32_t pc, unsigned key) {
    block(c, pc, 13);
    const auto id = c.u32(notice.frame + 0xe0);
    c.set({{0, id}, {3, notice.label}});
    const auto clubs = c.u32(notice.clubs);
    c.set({{9, clubs}, {8, notice.year}, {6, id * 0x248}, {4, notice.pool + key}});
    const auto club = clubs + id * 0x248;
    c.set(5, club);
    const auto grammar = c.u8(club + 0x23b);
    c.set({{5, grammar}, {7, club + 0x221}});
    const auto signed_grammar = std::uint32_t(std::int8_t(grammar));
    c.set({{5, signed_grammar}, {6, signed_grammar}});
    c.call(format_calendar_phrase, pc + 52);
    block(c, pc + 52, 1);
}

void format_calendar_club_pair(Cpu& c, const CalendarNoticeRender& notice, std::uint32_t pc,
                                std::uint32_t destination, unsigned key) {
    block(c, pc, 19);
    const auto right = c.u32(notice.frame + 0xe4);
    c.set({{5, right}, {3, destination}});
    const auto left = c.u32(notice.frame + 0xe0);
    c.set({{0, left}, {4, notice.pool + key}, {5, right * 0x248}});
    const auto clubs = c.u32(notice.clubs);
    c.set({{6, clubs}, {9, clubs + 0x23b}});
    const auto right_grammar = c.u8(clubs + right * 0x248 + 0x23b);
    c.set({{7, std::uint32_t(std::int8_t(right_grammar))}, {10, clubs + right * 0x248 + 0x221},
           {8, left * 0x248}});
    const auto left_grammar = std::uint32_t(c.i8(clubs + left * 0x248 + 0x23b));
    c.set({{5, left_grammar}, {9, clubs + left * 0x248 + 0x221}, {8, c.r(7)}, {6, left_grammar}});
    c.call(format_calendar_phrase, pc + 76);
    block(c, pc + 76, 1);
}

void format_calendar_nation_headline(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb224, 12);
    const auto offset = notice.nation * 0x6c;
    c.set(6, offset);
    const auto nations = c.u32(notice.nations);
    c.set({{0, nations}, {3, notice.label}, {8, notice.year}, {5, nations + offset},
           {4, notice.pool + 0x7dc3}});
    const auto grammar = std::uint32_t(c.i8(nations + offset + 0x67));
    c.set({{5, grammar}, {7, nations + offset + 0x4d}, {6, grammar}});
    c.call(format_calendar_phrase, 0x102bb254);
    block(c, 0x102bb254, 1);
}

void format_calendar_competition_headline(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb258, 2);
    c.compare(0, notice.secondary, -1);
    if (notice.secondary >= 0) {
        format_calendar_single_club(c, notice, 0x102bb260, 0x7e0b);
        return;
    }
    block(c, 0x102bb298, 21);
    const auto id = c.u32(notice.frame + 0xe0);
    const auto cup_offset = std::uint32_t(notice.primary) * 0x128;
    c.set({{0, id}, {6, cup_offset}});
    const auto competitions = c.u32(notice.competitions);
    c.set({{8, competitions}, {3, notice.label}});
    const auto clubs = c.u32(notice.clubs);
    const auto club_offset = id * 0x248;
    c.set({{11, clubs}, {4, notice.pool + 0x7e46}, {9, club_offset}, {5, competitions + cup_offset}});
    const auto cup_grammar = c.u8(competitions + cup_offset + 0x116);
    c.set({{7, cup_grammar}, {10, cup_offset + 0xe1}, {5, clubs + club_offset}});
    const auto club_grammar = std::uint32_t(c.i8(clubs + club_offset + 0x23b));
    c.set({{5, club_grammar}, {9, club_offset + 0x221}, {7, std::uint32_t(std::int8_t(cup_grammar))},
           {10, competitions + cup_offset + 0xe1}});
    c.put32(notice.frame + 0x38, notice.year);
    c.set({{6, club_grammar}, {8, c.r(7)}, {9, clubs + club_offset + 0x221}});
    c.call(format_calendar_phrase, 0x102bb2ec);
    block(c, 0x102bb2ec, 1);
}

void format_calendar_notice_headline(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb150, 2);
    c.compare(0, notice.variant, 1);
    if (notice.variant == 1) {
        format_calendar_nation_headline(c, notice);
        return;
    }
    block(c, 0x102bb158, 1);
    if (notice.variant < 1) {
        block(c, 0x102bb15c, 2);
        c.compare(0, notice.variant, 0);
        if (notice.variant == 0) {
            block(c, 0x102bb174, 2);
            c.compare(0, notice.count, 1);
            if (notice.count == 1) {
                format_calendar_single_club(c, notice, 0x102bb17c, 0x7ced);
                return;
            }
            block(c, 0x102bb1b4, 2);
            c.compare(0, notice.count, 2);
            if (notice.count == 2) {
                format_calendar_club_pair(c, notice, 0x102bb1bc, notice.label, 0x7d31);
                return;
            }
            block(c, 0x102bb20c, 5);
            c.set({{3, notice.label}, {6, notice.year}, {4, notice.pool + 0x7d83}, {5, notice.frame + 0x68}});
            c.call(format_calendar_phrase, 0x102bb220);
            block(c, 0x102bb220, 1);
            return;
        }
        block(c, 0x102bb164, 1);
    } else {
        block(c, 0x102bb168, 2);
        c.compare(0, notice.variant, 3);
        if (notice.variant == 2) {
            block(c, 0x102bb170, 1);
            format_calendar_competition_headline(c, notice);
            return;
        }
    }
    format_calendar_single_club(c, notice, 0x102bb2f0, 0x7ea5);
}

constexpr unsigned calendar_club_list_offset = 0x270;

void format_calendar_first_club(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb330, 12);
    const auto id = c.u32(notice.frame + 0xe0);
    c.set({{0, id}, {3, notice.frame + calendar_club_list_offset}});
    const auto clubs = c.u32(notice.clubs);
    const auto offset = id * 0x248;
    c.set({{8, clubs}, {4, notice.pool + 0x7eea}, {6, offset}, {5, clubs + offset}});
    const auto grammar = c.u8(clubs + offset + 0x23b);
    c.set({{5, grammar}, {7, clubs + offset + 0x221}});
    const auto signed_grammar = std::uint32_t(std::int8_t(grammar));
    c.set({{5, signed_grammar}, {6, signed_grammar}});
    c.call(format_calendar_phrase, 0x102bb360);
    block(c, 0x102bb360, 1);
}

void format_calendar_three_clubs(Cpu& c, const CalendarNoticeRender& notice, bool skip_first) {
    const auto pc = skip_first ? 0x102bb444u : 0x102bb3c4u;
    block(c, pc, 29);
    const auto rows = notice.frame + 0xe0 + unsigned(skip_first) * 4;
    const auto last = c.u32(rows + 8);
    c.set({{6, last}, {3, notice.frame + calendar_club_list_offset}});
    const auto middle = c.u32(rows + 4);
    c.set({{0, middle}, {4, notice.pool + 0x7f4b}});
    const auto first = c.u32(rows);
    const auto last_offset = last * 0x248, middle_offset = middle * 0x248, first_offset = first * 0x248;
    c.set({{5, first}, {6, last_offset}});
    const auto clubs = c.u32(notice.clubs);
    c.set({{10, clubs}, {8, middle_offset}, {11, clubs + 0x23b}});
    const auto last_grammar = c.u8(clubs + last_offset + 0x23b);
    c.set({{9, last_grammar}, {0, last_offset + 0x221}});
    const auto middle_grammar = c.u8(clubs + middle_offset + 0x23b);
    c.set({{7, middle_grammar}, {6, clubs + middle_offset + 0x221}, {5, first_offset},
           {0, clubs + last_offset + 0x221}, {9, std::uint32_t(std::int8_t(last_grammar))},
           {8, first_offset + 0x221}});
    const auto first_grammar = c.u8(clubs + first_offset + 0x23b);
    c.set({{5, first_grammar}, {8, clubs + first_offset + 0x221}, {7, std::uint32_t(std::int8_t(middle_grammar))}});
    c.put32(notice.frame + 0x38, c.r(8));
    c.set({{5, std::uint32_t(std::int8_t(first_grammar))}, {8, c.r(7)}, {10, c.r(9)}});
    c.put32(notice.frame + 0x3c, c.r(6));
    c.set(6, c.r(5));
    c.put32(notice.frame + 0x40, c.r(0));
    c.call(format_calendar_phrase, pc + 116);
    block(c, pc + 116, 1);
}

void format_calendar_four_clubs(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb4c4, 38);
    const auto frame = notice.frame;
    const auto fourth_id = c.u32(frame + 0xf0);
    const auto fourth = fourth_id * 0x248;
    c.set({{5, fourth_id}, {3, frame + calendar_club_list_offset}});
    const auto third_id = c.u32(frame + 0xec);
    c.set({{0, third_id}, {4, notice.pool + 0x7fac}, {9, fourth}});
    const auto second_id = c.u32(frame + 0xe8);
    c.set(7, second_id);
    const auto first_id = c.u32(frame + 0xe4);
    c.set(5, first_id);
    const auto clubs = c.u32(notice.clubs);
    const auto first = first_id * 0x248, second = second_id * 0x248, third = third_id * 0x248;
    c.set({{6, clubs}, {8, third}, {12, clubs + 0x23b}});
    const auto fourth_grammar = c.u8(clubs + fourth + 0x23b);
    c.set({{0, fourth_grammar}, {10, fourth + 0x221}});
    const auto third_grammar = c.u8(clubs + third + 0x23b);
    c.set({{9, third_grammar}, {11, second}, {0, std::uint32_t(std::int8_t(fourth_grammar))},
           {8, third + 0x221}});
    const auto second_grammar = c.u8(clubs + second + 0x23b);
    c.set({{7, second_grammar}, {13, first}, {11, second + 0x221}, {9, std::uint32_t(std::int8_t(third_grammar))}});
    const auto first_grammar = c.u8(clubs + first + 0x23b);
    c.set({{5, first_grammar}, {12, first + 0x221}, {14, clubs + first + 0x221}, {13, clubs + second + 0x221}});
    c.put32(frame + 0x38, c.r(0));
    c.set({{12, clubs + third + 0x221}, {11, clubs + fourth + 0x221},
           {7, std::uint32_t(std::int8_t(second_grammar))}});
    c.put32(frame + 0x3c, c.r(0));
    c.set({{5, std::uint32_t(std::int8_t(first_grammar))}, {6, std::uint32_t(std::int8_t(first_grammar))}, {8, c.r(7)}});
    c.put32(frame + 0x40, c.r(14));
    c.set(10, c.r(9));
    c.put32(frame + 0x44, c.r(13));
    c.put32(frame + 0x48, c.r(12));
    c.put32(frame + 0x4c, c.r(11));
    c.call(format_calendar_phrase, 0x102bb55c);
    block(c, 0x102bb55c, 1);
}

void format_calendar_five_clubs(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bb568, 48);
    const auto frame = notice.frame;
    const auto fourth_id = c.u32(frame + 0xf0);
    c.set({{5, fourth_id}, {4, notice.pool + 0x10000}});
    const auto fifth_id = c.u32(frame + 0xf4);
    c.set({{9, fifth_id}, {3, frame + calendar_club_list_offset}});
    const auto third_id = c.u32(frame + 0xec);
    const auto fourth = fourth_id * 0x248, fifth = fifth_id * 0x248, third = third_id * 0x248;
    c.set({{0, third_id}, {10, fourth}});
    const auto second_id = c.u32(frame + 0xe8);
    c.set({{8, second_id}, {4, notice.pool + 0x802d}});
    const auto clubs = c.u32(notice.clubs);
    c.set({{6, clubs}, {9, fifth}});
    const auto first_id = c.u32(frame + 0xe4);
    const auto first = first_id * 0x248, second = second_id * 0x248;
    c.set({{7, first_id}, {5, clubs + 0x23b}, {15, fourth + 0x221}, {11, third}});
    const auto fourth_grammar = c.u8(clubs + fourth + 0x23b);
    c.set(0, fourth_grammar);
    const auto fifth_grammar = c.u8(clubs + fifth + 0x23b);
    c.set({{10, fifth_grammar}, {14, fifth + 0x221}, {0, std::uint32_t(std::int8_t(fourth_grammar))}});
    const auto third_grammar = c.u8(clubs + third + 0x23b);
    c.set({{9, third_grammar}, {12, second}, {10, std::uint32_t(std::int8_t(fifth_grammar))},
           {11, third + 0x221}, {14, clubs + fifth + 0x221}, {8, first}});
    const auto second_grammar = c.u8(clubs + second + 0x23b);
    c.set({{7, second_grammar}, {12, second + 0x221}, {11, clubs + third + 0x221}});
    const auto first_grammar = c.u8(clubs + first + 0x23b);
    c.set({{5, first_grammar}, {8, first + 0x221}, {13, clubs + first + 0x221}, {12, clubs + second + 0x221}});
    c.put32(frame + 0x38, c.r(0));
    c.set({{7, std::uint32_t(std::int8_t(second_grammar))}, {9, std::uint32_t(std::int8_t(third_grammar))},
           {5, std::uint32_t(std::int8_t(first_grammar))}});
    c.put32(frame + 0x3c, c.r(0));
    c.set({{0, clubs + fourth + 0x221}, {6, c.r(5)}, {8, c.r(7)}});
    c.put32(frame + 0x40, c.r(10));
    c.put32(frame + 0x44, c.r(10));
    c.set(10, c.r(9));
    c.put32(frame + 0x48, c.r(13));
    c.put32(frame + 0x4c, c.r(12));
    c.put32(frame + 0x50, c.r(11));
    c.put32(frame + 0x54, c.r(0));
    c.put32(frame + 0x58, c.r(14));
    c.call(format_calendar_phrase, 0x102bb628);
}

void format_calendar_club_list(Cpu& c, const CalendarNoticeRender& notice) {
    constexpr std::array choices{0x102bb328u, 0x102bb364u, 0x102bb3bcu, 0x102bb43cu, 0x102bb4bcu, 0x102bb560u};
    const auto count = notice.count;
    const auto limit = count <= 0 || count >= 6 ? 6u : unsigned(count);
    for (unsigned length = 1; length <= limit; ++length) {
        block(c, choices[length - 1], 2);
        c.compare(0, count, length);
    }
    switch (count) {
    case 1: format_calendar_first_club(c, notice); break;
    case 2: format_calendar_club_pair(c, notice, 0x102bb36c, notice.frame + calendar_club_list_offset, 0x7f09); break;
    case 3: case 4: format_calendar_three_clubs(c, notice, count == 4); break;
    case 5: format_calendar_four_clubs(c, notice); break;
    default:
        if (count >= 6) format_calendar_five_clubs(c, notice);
        break;
    }
}

struct CalendarArticlePhrase {
    std::uint32_t pc;
    unsigned key;
};

void finish_calendar_article_phrase(Cpu& c, CalendarArticlePhrase phrase, unsigned instructions) {
    const auto resume = phrase.pc + instructions * 4;
    c.call(format_calendar_phrase, resume);
    if (resume != 0x102bc05c) block(c, resume, 1);
}

void format_calendar_article_single_with_secondary(Cpu& c, const CalendarNoticeRender& n,
                                                   CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 41);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto secondary_offset = std::uint32_t(n.secondary) * 0x128;
    c.set({{5, club_id}, {7, secondary_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set({{6, competitions}, {4, n.pool + 0x10000}});
    const auto nations = c.u32(n.nations);
    const auto nation_offset = n.nation * 0x6c;
    c.set({{10, nations}, {3, n.label}, {13, nation_offset}, {9, competitions + 0x116}});
    const auto clubs = c.u32(n.clubs);
    c.set(11, clubs);
    const auto secondary_grammar = c.u8(competitions + secondary_offset + 0x116);
    const auto club = clubs + club_id * 0x248;
    const auto nation = nations + nation_offset;
    c.set({{0, secondary_grammar}, {12, secondary_offset + 0xe1}, {14, club_id * 0x248}, {5, nation}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    const auto primary_offset = std::uint32_t(n.primary) * 0x128;
    c.set({{7, nation_grammar}, {0, std::uint32_t(std::int8_t(secondary_grammar))}, {5, club},
           {13, nation_offset + 0x1a}, {8, primary_offset}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{5, club_grammar}, {14, club_id * 0x248 + 0x221}, {13, nation + 0x1a}});
    const auto primary_grammar = c.u8(competitions + primary_offset + 0x116);
    c.set({{9, primary_grammar}, {14, club + 0x221}, {7, std::uint32_t(std::int8_t(nation_grammar))},
           {5, std::uint32_t(std::int8_t(club_grammar))}});
    c.put32(n.frame + 0x38, c.r(0));
    const auto primary = std::uint32_t(std::int8_t(primary_grammar));
    c.set({{9, primary}, {10, primary}, {4, n.pool + phrase.key}});
    c.put32(n.frame + 0x3c, c.r(0));
    c.set({{0, primary_offset + 0xe1}, {11, competitions + primary_offset + 0xe1}, {8, c.r(7)}});
    c.put32(n.frame + 0x40, c.r(14));
    c.set({{0, competitions + secondary_offset + 0xe1}, {6, c.r(5)}});
    c.put32(n.frame + 0x44, n.year);
    c.put32(n.frame + 0x48, c.r(13));
    c.put32(n.frame + 0x4c, c.r(11));
    c.put32(n.frame + 0x50, c.r(0));
    finish_calendar_article_phrase(c, phrase, 41);
}

void format_calendar_article_single_primary(Cpu& c, const CalendarNoticeRender& n,
                                             CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 33);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto competition_offset = std::uint32_t(n.primary) * 0x128;
    c.set({{5, club_id}, {4, n.pool + 0x10000}, {10, competition_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set(0, competitions);
    const auto nations = c.u32(n.nations);
    c.set({{6, nations}, {3, n.label}});
    const auto clubs = c.u32(n.clubs);
    const auto competition = competitions + competition_offset;
    c.set({{8, clubs}, {4, n.pool + phrase.key}, {7, competition}, {10, competition_offset + 0xe1}});
    const auto competition_grammar = c.u8(competition + 0x116);
    const auto nation_offset = n.nation * 0x6c, club_offset = club_id * 0x248;
    const auto nation = nations + nation_offset, club = clubs + club_offset;
    c.set({{9, competition_grammar}, {11, nation_offset}, {0, competition + 0xe1},
           {9, std::uint32_t(std::int8_t(competition_grammar))}, {12, club_offset}, {5, nation}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    c.set({{7, nation_grammar}, {11, nation_offset + 0x1a}, {5, club}, {10, c.r(9)},
           {12, club_offset + 0x221}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{5, club_grammar}, {12, club + 0x221}, {8, nation + 0x1a}});
    c.put32(n.frame + 0x38, c.r(12));
    c.set({{5, std::uint32_t(std::int8_t(club_grammar))}, {7, std::uint32_t(std::int8_t(nation_grammar))}});
    c.put32(n.frame + 0x3c, n.year);
    c.set(6, c.r(5));
    c.put32(n.frame + 0x40, c.r(8));
    c.set(8, c.r(7));
    c.put32(n.frame + 0x44, c.r(0));
    finish_calendar_article_phrase(c, phrase, 33);
}

void format_calendar_article_list_with_secondary(Cpu& c, const CalendarNoticeRender& n,
                                                 CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 33);
    const auto secondary_offset = std::uint32_t(n.secondary) * 0x128;
    c.set(3, secondary_offset);
    const auto competitions = c.u32(n.competitions);
    c.set(9, competitions);
    const auto nations = c.u32(n.nations);
    c.set({{12, nations}, {4, n.pool + 0x10000}, {8, competitions + 0x116}});
    const auto secondary_grammar = c.u8(competitions + secondary_offset + 0x116);
    const auto primary_offset = std::uint32_t(n.primary) * 0x128;
    const auto nation_offset = n.nation * 0x6c;
    const auto list = n.frame + calendar_club_list_offset;
    c.set({{10, secondary_grammar}, {11, primary_offset}, {0, secondary_offset + 0xe1},
           {10, std::uint32_t(std::int8_t(secondary_grammar))}, {7, list}, {5, nation_offset}});
    const auto primary_grammar = c.u8(competitions + primary_offset + 0x116);
    const auto nation = nations + nation_offset;
    c.set({{8, primary_grammar}, {0, competitions + secondary_offset + 0xe1},
           {8, std::uint32_t(std::int8_t(primary_grammar))}, {3, nation}, {4, n.pool + phrase.key}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    c.set({{6, nation_grammar}, {5, nation_offset + 0x1a}, {3, primary_offset + 0xe1},
           {11, competitions + primary_offset + 0xe1}});
    c.put32(n.frame + 0x38, c.r(10));
    c.set({{5, nation + 0x1a}, {6, std::uint32_t(std::int8_t(nation_grammar))}});
    c.put32(n.frame + 0x3c, list);
    c.set({{3, n.label}, {7, c.r(6)}, {9, c.r(8)}});
    c.put32(n.frame + 0x40, n.year);
    c.put32(n.frame + 0x44, c.r(5));
    c.set(5, 100);
    c.put32(n.frame + 0x48, c.r(11));
    c.put32(n.frame + 0x4c, c.r(0));
    finish_calendar_article_phrase(c, phrase, 33);
}

void format_calendar_article_list_primary(Cpu& c, const CalendarNoticeRender& n,
                                           CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 25);
    const auto competition_offset = std::uint32_t(n.primary) * 0x128;
    c.set(6, competition_offset);
    const auto competitions = c.u32(n.competitions);
    c.set({{7, competitions}, {4, n.pool + 0x10000}});
    const auto nations = c.u32(n.nations);
    const auto competition = competitions + competition_offset;
    c.set({{11, nations}, {3, n.label}, {5, competition}});
    const auto competition_grammar = c.u8(competition + 0x116);
    const auto nation_offset = n.nation * 0x6c, nation = nations + nation_offset;
    c.set({{8, competition_grammar}, {9, nation_offset}, {0, competition_offset + 0xe1},
           {8, std::uint32_t(std::int8_t(competition_grammar))}, {5, nation}, {0, competition + 0xe1}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    c.set({{6, nation_grammar}, {5, nation + 0x1a}, {10, n.frame + calendar_club_list_offset}});
    c.put32(n.frame + 0x38, n.year);
    c.set({{6, std::uint32_t(std::int8_t(nation_grammar))}, {7, std::uint32_t(std::int8_t(nation_grammar))},
           {9, c.r(8)}});
    c.put32(n.frame + 0x3c, c.r(5));
    c.set({{5, 100}, {4, n.pool + phrase.key}});
    c.put32(n.frame + 0x40, c.r(0));
    finish_calendar_article_phrase(c, phrase, 25);
}

void format_calendar_article_count_with_secondary(Cpu& c, const CalendarNoticeRender& n,
                                                  CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 48);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto primary_offset = std::uint32_t(n.primary) * 0x128;
    c.set({{3, club_id}, {5, primary_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set({{12, competitions}, {4, n.pool + 0x10000}});
    const auto nations = c.u32(n.nations);
    const auto club_offset = club_id * 0x248;
    c.set({{11, nations}, {7, 100}, {9, competitions + 0x116}, {14, club_offset}});
    const auto primary_grammar = c.u8(competitions + primary_offset + 0x116);
    c.set({{10, primary_grammar}, {0, primary_offset + 0xe1}});
    const auto clubs = c.u32(n.clubs);
    const auto nation_offset = n.nation * 0x6c, nation = nations + nation_offset;
    const auto secondary_offset = std::uint32_t(n.secondary) * 0x128;
    c.set({{15, clubs}, {10, std::uint32_t(std::int8_t(primary_grammar))}, {6, nation_offset},
           {16, club_offset + 0x221}, {0, competitions + primary_offset + 0xe1}, {5, secondary_offset},
           {4, n.pool + phrase.key}, {3, nation}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    const auto club = clubs + club_offset;
    c.set({{8, nation_grammar}, {3, nation_offset + 0x1a}, {6, club}});
    const auto secondary_grammar = c.u8(competitions + secondary_offset + 0x116);
    c.set({{13, secondary_grammar}, {14, secondary_offset + 0xe1}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{6, club_grammar}, {9, n.frame + 0x68}, {13, std::uint32_t(std::int8_t(secondary_grammar))},
           {11, nation + 0x1a}});
    c.put32(n.frame + 0x38, c.r(10));
    c.set({{5, club + 0x221}, {8, std::uint32_t(std::int8_t(nation_grammar))},
           {6, std::uint32_t(std::int8_t(club_grammar))}});
    c.put32(n.frame + 0x3c, c.r(13));
    c.set(3, n.label);
    c.put32(n.frame + 0x40, c.r(13));
    c.set({{13, competitions + secondary_offset + 0xe1}, {12, n.frame + calendar_club_list_offset}});
    c.put32(n.frame + 0x44, 100);
    c.set(7, c.r(6));
    c.put32(n.frame + 0x48, c.r(9));
    c.set(9, c.r(8));
    c.put32(n.frame + 0x4c, c.r(5));
    c.set(5, 100);
    c.put32(n.frame + 0x50, n.year);
    c.put32(n.frame + 0x54, c.r(11));
    c.put32(n.frame + 0x58, c.r(0));
    c.put32(n.frame + 0x5c, c.r(13));
    c.put32(n.frame + 0x60, c.r(12));
    finish_calendar_article_phrase(c, phrase, 48);
}

void format_calendar_article_count_primary(Cpu& c, const CalendarNoticeRender& n,
                                            CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 40);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto competition_offset = std::uint32_t(n.primary) * 0x128;
    c.set({{6, club_id}, {4, n.pool + 0x10000}, {8, competition_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set(0, competitions);
    const auto nations = c.u32(n.nations);
    c.set({{3, nations}, {14, 100}});
    const auto clubs = c.u32(n.clubs);
    const auto competition = competitions + competition_offset;
    c.set({{5, clubs}, {13, n.frame + 0x68}, {7, competition}, {4, n.pool + phrase.key}});
    const auto competition_grammar = c.u8(competition + 0x116);
    const auto nation_offset = n.nation * 0x6c, nation = nations + nation_offset;
    const auto club_offset = club_id * 0x248, club = clubs + club_offset;
    c.set({{10, competition_grammar}, {9, nation_offset}, {7, competition_offset + 0xe1},
           {10, std::uint32_t(std::int8_t(competition_grammar))}, {11, club_offset}, {6, nation}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    c.set({{8, nation_grammar}, {9, nation_offset + 0x1a}, {6, club}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{6, club_grammar}, {11, club_offset + 0x221}, {5, club + 0x221}, {12, nation + 0x1a}});
    c.put32(n.frame + 0x38, c.r(10));
    c.set({{11, competition + 0xe1}, {8, std::uint32_t(std::int8_t(nation_grammar))},
           {6, std::uint32_t(std::int8_t(club_grammar))}});
    c.put32(n.frame + 0x3c, 100);
    c.set({{0, n.frame + calendar_club_list_offset}, {3, n.label}, {7, c.r(6)}});
    c.put32(n.frame + 0x40, c.r(13));
    c.set(9, c.r(8));
    c.put32(n.frame + 0x44, c.r(5));
    c.set(5, 100);
    c.put32(n.frame + 0x48, n.year);
    c.put32(n.frame + 0x4c, c.r(12));
    c.put32(n.frame + 0x50, c.r(11));
    c.put32(n.frame + 0x54, c.r(0));
    finish_calendar_article_phrase(c, phrase, 40);
}

void format_calendar_article_many_with_secondary(Cpu& c, const CalendarNoticeRender& n,
                                                 CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 45);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto nation_offset = n.nation * 0x6c;
    c.set({{5, club_id}, {9, nation_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set({{8, competitions}, {4, n.pool + 0x10000}});
    const auto nations = c.u32(n.nations);
    const auto secondary_offset = std::uint32_t(n.secondary) * 0x128;
    c.set({{11, nations}, {3, 100}, {7, secondary_offset}, {6, competitions + 0x116}});
    const auto clubs = c.u32(n.clubs);
    const auto club_offset = club_id * 0x248;
    c.set({{13, clubs}, {15, nation_offset + 0x1a}, {12, club_offset}});
    const auto secondary_grammar = c.u8(competitions + secondary_offset + 0x116);
    const auto nation = nations + nation_offset;
    c.set({{0, secondary_grammar}, {5, nation}, {14, secondary_offset + 0xe1}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    const auto primary_offset = std::uint32_t(n.primary) * 0x128;
    const auto club = clubs + club_offset;
    c.set({{7, nation_grammar}, {10, primary_offset}, {5, club}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{5, club_grammar}, {0, std::uint32_t(std::int8_t(secondary_grammar))}});
    const auto primary_grammar = c.u8(competitions + primary_offset + 0x116);
    c.set({{9, primary_grammar}, {6, club + 0x221}, {10, primary_offset + 0xe1}});
    c.put32(n.frame + 0x38, c.r(0));
    c.set({{13, competitions + primary_offset + 0xe1}, {9, std::uint32_t(std::int8_t(primary_grammar))},
           {12, competitions + secondary_offset + 0xe1}});
    c.put32(n.frame + 0x3c, c.r(0));
    c.set({{0, nation + 0x1a}, {7, std::uint32_t(std::int8_t(nation_grammar))},
           {11, n.frame + calendar_club_list_offset}});
    c.put32(n.frame + 0x40, 100);
    c.set({{5, std::uint32_t(std::int8_t(club_grammar))}, {3, n.label}, {8, c.r(7)}});
    c.put32(n.frame + 0x44, c.r(6));
    c.set({{6, c.r(5)}, {10, c.r(9)}, {4, n.pool + phrase.key}});
    c.put32(n.frame + 0x48, n.year);
    c.put32(n.frame + 0x4c, c.r(0));
    c.put32(n.frame + 0x50, c.r(13));
    c.put32(n.frame + 0x54, c.r(12));
    c.put32(n.frame + 0x58, c.r(11));
    finish_calendar_article_phrase(c, phrase, 45);
}

void format_calendar_article_many_primary(Cpu& c, const CalendarNoticeRender& n,
                                           CalendarArticlePhrase phrase) {
    block(c, phrase.pc, 37);
    const auto club_id = c.u32(n.frame + 0xe0);
    const auto competition_offset = std::uint32_t(n.primary) * 0x128;
    c.set({{5, club_id}, {4, n.pool + 0x10000}, {8, competition_offset}});
    const auto competitions = c.u32(n.competitions);
    c.set(0, competitions);
    const auto nations = c.u32(n.nations);
    c.set({{3, nations}, {12, 100}});
    const auto clubs = c.u32(n.clubs);
    const auto competition = competitions + competition_offset;
    c.set({{6, clubs}, {4, n.pool + phrase.key}, {7, competition}, {8, competition_offset + 0xe1}});
    const auto competition_grammar = c.u8(competition + 0x116);
    const auto nation_offset = n.nation * 0x6c, nation = nations + nation_offset;
    const auto club_offset = club_id * 0x248, club = clubs + club_offset;
    c.set({{9, competition_grammar}, {10, nation_offset}, {9, std::uint32_t(std::int8_t(competition_grammar))},
           {11, club_offset}, {5, nation}});
    const auto nation_grammar = c.u8(nation + 0x6a);
    c.set({{7, nation_grammar}, {10, nation_offset + 0x1a}, {5, club}});
    const auto club_grammar = c.u8(club + 0x23b);
    c.set({{5, club_grammar}, {11, club_offset + 0x221}, {6, club + 0x221}, {10, nation + 0x1a}});
    c.put32(n.frame + 0x38, 100);
    c.set({{11, competition + 0xe1}, {7, std::uint32_t(std::int8_t(nation_grammar))},
           {0, n.frame + calendar_club_list_offset}});
    c.put32(n.frame + 0x3c, c.r(6));
    c.set({{5, std::uint32_t(std::int8_t(club_grammar))}, {3, n.label}, {8, c.r(7)}});
    c.put32(n.frame + 0x40, n.year);
    c.set(6, c.r(5));
    c.put32(n.frame + 0x44, c.r(10));
    c.set(10, c.r(9));
    c.put32(n.frame + 0x48, c.r(11));
    c.put32(n.frame + 0x4c, c.r(0));
    finish_calendar_article_phrase(c, phrase, 37);
}

void format_calendar_article(Cpu& c, const CalendarNoticeRender& n) {
    block(c, 0x102bb628, 2);
    c.compare(0, n.detail, 1);
    if (n.detail != 1) {
        block(c, 0x102bb630, 1);
        if (n.detail < 1) {
            block(c, 0x102bb634, 2);
            c.compare(0, n.detail, 0);
            if (n.detail < 0) block(c, 0x102bb63c, 1);
        }
    }

    const bool detailed = n.detail != 0;
    block(c, detailed ? 0x102bbb68 : 0x102bb640, 2);
    c.compare(0, n.count, 6);
    if (n.count > 6) {
        block(c, detailed ? 0x102bbb70 : 0x102bb648, 2);
        c.compare(0, n.secondary, -1);
        if (detailed) {
            if (n.secondary >= 0) format_calendar_article_many_with_secondary(c, n, {0x102bbb78, 0x885e});
            else format_calendar_article_many_primary(c, n, {0x102bbc30, 0x899e});
        } else {
            if (n.secondary >= 0) format_calendar_article_count_with_secondary(c, n, {0x102bb650, 0x80cc});
            else format_calendar_article_count_primary(c, n, {0x102bb714, 0x820b});
        }
        return;
    }
    block(c, detailed ? 0x102bbcc8 : 0x102bb7b8, 2);
    c.compare(0, n.count, 3);
    if (n.count > 3) {
        block(c, detailed ? 0x102bbcd0 : 0x102bb7c0, 2);
        c.compare(0, n.secondary, -1);
        if (detailed) {
            if (n.secondary >= 0) format_calendar_article_many_with_secondary(c, n, {0x102bbcd8, 0x8ab0});
            else format_calendar_article_many_primary(c, n, {0x102bbd90, 0x8be8});
        } else {
            if (n.secondary >= 0) format_calendar_article_count_with_secondary(c, n, {0x102bb7c8, 0x8320});
            else format_calendar_article_count_primary(c, n, {0x102bb88c, 0x845b});
        }
        return;
    }
    block(c, detailed ? 0x102bbe28 : 0x102bb930, 2);
    c.compare(0, n.count, 1);
    if (n.count == 1) {
        block(c, detailed ? 0x102bbe30 : 0x102bb938, 2);
        c.compare(0, n.secondary, -1);
        if (n.secondary >= 0)
            format_calendar_article_single_with_secondary(c, n, detailed ? CalendarArticlePhrase{0x102bbe38, 0x8cf6}
                                                                         : CalendarArticlePhrase{0x102bb940, 0x856c});
        else
            format_calendar_article_single_primary(c, n, detailed ? CalendarArticlePhrase{0x102bbee0, 0x8dd6}
                                                                  : CalendarArticlePhrase{0x102bb9e8, 0x862f});
        return;
    }
    block(c, detailed ? 0x102bbf68 : 0x102bba70, 2);
    c.compare(0, n.secondary, -1);
    if (n.secondary >= 0)
        format_calendar_article_list_with_secondary(c, n, detailed ? CalendarArticlePhrase{0x102bbf70, 0x8e8c}
                                                                   : CalendarArticlePhrase{0x102bba78, 0x86c8});
    else
        format_calendar_article_list_primary(c, n, detailed ? CalendarArticlePhrase{0x102bbff8, 0x8f89}
                                                           : CalendarArticlePhrase{0x102bbb00, 0x87a8});
}

void link_calendar_notice_competition(Cpu& c, const CalendarNoticeRender& notice,
                                      int id, std::uint32_t pc) {
    block(c, pc, 2);
    c.compare(0, id, -1);
    if (id < 0) return;
    block(c, pc + 8, 4);
    const auto offset = std::uint32_t(id) * 0x128;
    c.set(13, offset);
    const auto competitions = c.u32(notice.competitions);
    c.set({{0, competitions}, {3, competitions + offset}});
    c.call(0x100c76c0, pc + 24);
    block(c, pc + 24, 7);
    const auto name_base = c.u32(notice.competitions);
    c.set({{0, name_base}, {4, offset + 0xe1}, {6, c.r(3)}, {3, notice.output},
           {5, 0x7d5}, {4, name_base + offset + 0xe1}});
    c.call(0x1074bab0, pc + 52);
}

void write_calendar_notice_output(Cpu& c, const CalendarNoticeRender& notice) {
    block(c, 0x102bc05c, 3);
    c.set({{3, notice.output}, {4, notice.label}});
    c.call(0x1074b830, 0x102bc068);
    block(c, 0x102bc068, 3);
    const auto club_words = notice.frame + 0xe0;
    c.set({{13, club_words}, {14, 0}});
    for (unsigned index = 0; ; ++index) {
        block(c, 0x102bc0bc, 3);
        const auto i = std::int8_t(index);
        c.set(0, std::uint32_t(i));
        c.compare(0, i, notice.count);
        if (i >= notice.count) break;
        for (unsigned name = 0; name < 2; ++name) {
            const auto pc = 0x102bc074u + name * 32;
            block(c, pc, 8);
            const auto id = c.u32(club_words + index * 4);
            c.set({{0, id}, {3, notice.output}});
            const auto clubs = c.u32(notice.clubs);
            const auto club = clubs + id * 0x248;
            c.set({{4, clubs}, {5, 0x7d5}, {0, id * 0x248}, {6, club},
                   {4, club + (name ? 0x221 : 0x1ee)}});
            c.call(0x1074bab0, pc + 32);
        }
        block(c, 0x102bc0b4, 2);
        c.set({{13, club_words + (index + 1) * 4}, {14, index + 1}});
    }
    link_calendar_notice_competition(c, notice, notice.primary, 0x102bc0c8);
    link_calendar_notice_competition(c, notice, notice.secondary, 0x102bc0fc);
    const auto offset = notice.nation * 0x6c;
    block(c, 0x102bc130, 1);
    c.set(13, offset);
    for (unsigned name = 0; name < 2; ++name) {
        const auto pc = 0x102bc134u + name * 24;
        block(c, pc, 6);
        const auto nations = c.u32(notice.nations);
        const auto nation = nations + offset;
        c.set({{0, nations}, {3, notice.output}, {5, 0x7d0}, {6, nation},
               {4, nation + (name ? 0x4d : 0x1a)}});
        c.call(0x1074bab0, pc + 24);
    }
}

void render_calendar_notice(Cpu& c) {
    GuestNativeScope scope(c.s, render_calendar_notice_entry);
    const auto caller = c.sp();
    const auto notice = read_calendar_notice(c, scope);
    block(c, 0x102bb148, 2);
    if (record_nonzero_byte(c, c.r(13))) {
        format_calendar_club_list(c, notice);
        format_calendar_article(c, notice);
    } else format_calendar_notice_headline(c, notice);
    write_calendar_notice_output(c, notice);
    block(c, 0x102bc164, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<13, true>(c, caller);
    c.finish();
}

constexpr auto append_appointment_entry = 0x102b7000u, expire_nation_appointments_entry = 0x102b70a0u;
constexpr auto expire_pair_appointments_entry = 0x102b7140u, replace_staff_assignment_entry = 0x102b71e0u;
constexpr auto reconcile_staff_assignments_entry = 0x102b7280u;
constexpr auto assign_staff_entry = 0x102b7490u, release_staff_assignments_entry = 0x102b7750u;

void append_calendar_appointment(Cpu& c) {
    GuestNativeScope scope(c.s, append_appointment_entry);
    block(c, append_appointment_entry, 11);
    const auto caller = c.sp(), frame = caller - 0x70;
    const auto calendar = c.r(3), first = c.r(4), second = c.r(5), date = c.r(6);
    c.set(0, c.lr());
    guest::transfer_saved_registers<27>(c, caller);
    c.set({{28, calendar}, {29, first}, {30, second}, {31, date}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto current_list = c.u32(calendar);
    c.set(0, current_list);
    c.compare_logical(0, current_list, 0);
    if (!current_list) {
        block(c, 0x102b702c, 2);
        c.set(3, 0x10);
        c.call(0x10773520, 0x102b7034);
        block(c, 0x102b7034, 2);
        const auto list = c.r(3);
        if (record_nonzero_pointer(c, 27)) initialize_calendar_list(c, list, 0x102b703c);
        block(c, 0x102b7040, 1);
        c.put32(calendar, list);
    }

    block(c, 0x102b7044, 2);
    c.set(3, frame + 0x40);
    c.call(0x10715880, 0x102b704c);
    block(c, 0x102b704c, 16);
    const auto first_id = c.u32(first);
    c.set({{3, first_id}, {0, 1000}, {4, frame + 0x38}, {5, 0x14}});
    c.put32(frame + 0x38, first_id);
    c.set(3, c.u32(second));
    c.put32(frame + 0x3c, c.r(3));
    c.set(3, c.u16(date + 2));
    c.put16(frame + 0x42, c.r(3));
    c.set(3, std::uint32_t(c.i16(date)));
    c.put16(frame + 0x40, c.r(3));
    c.set(3, c.u8(date + 4));
    c.put8(frame + 0x44, c.r(3));
    c.put16(frame + 0x48, c.r(0));
    c.set(3, c.u32(calendar));
    c.call(0x10738d10, 0x102b708c);
    block(c, 0x102b708c, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<27, true>(c, caller);
    c.finish();
}

template<bool ExactPair>
void expire_calendar_appointment_list(Cpu& c, std::uint32_t calendar, std::uint32_t first,
                                      std::uint32_t second, std::uint32_t today) {
    constexpr auto reset = ExactPair ? 0x102b716cu : 0x102b70d4u;
    constexpr auto next = ExactPair ? 0x102b71b0u : 0x102b7108u;
    constexpr auto check = ExactPair ? 0x102b7178u : 0x102b70e0u;
    constexpr auto shift = ExactPair ? 0x102b7198u : 0x102b70f0u;
    block(c, reset, 3);
    c.set(0, c.u32(c.r(3) + 4));
    c.put32(c.r(3) + 12, c.r(0));
    for (;;) {
        block(c, next, 2);
        c.set(3, c.u32(calendar));
        c.call(0x10738e00, next + 8);
        block(c, next + 8, 2);
        const auto row = c.r(3);
        if (!record_nonzero_pointer(c, 31)) return;
        block(c, check, 4);
        c.set(3, c.u32(row + 4));
        c.set(0, c.u32(second));
        c.compare(0, c.r(3), c.r(0));
        if (c.r(3) != c.r(0)) continue;
        if constexpr (ExactPair) {
            block(c, check + 16, 4);
            c.set(3, c.u32(row));
            c.set(0, c.u32(first));
            c.compare(0, c.r(3), c.r(0));
            if (c.r(3) != c.r(0)) continue;
        }
        block(c, shift, 4);
        c.set({{4, today}, {3, c.sp() + 0x38}, {5, 1}});
        c.call(0x10717890, shift + 16);
        block(c, shift + 16, 2);
        c.set(0, std::uint32_t(c.i16(c.sp() + 0x38)));
        c.put16(row + 0x10, c.r(0));
    }
}

template<bool ExactPair>
void expire_calendar_appointments(Cpu& c) {
    constexpr auto entry = ExactPair ? expire_pair_appointments_entry : expire_nation_appointments_entry;
    GuestNativeScope scope(c.s, entry);
    block(c, entry, ExactPair ? 11 : 13);
    const auto caller = c.sp(), frame = caller - (ExactPair ? 0x60 : 0x50);
    const auto calendar = c.r(3), first = c.r(4), second = ExactPair ? c.r(5) : first;
    c.set(0, c.lr());
    if constexpr (ExactPair) {
        guest::transfer_saved_registers<27>(c, caller);
        c.set(27, calendar);
    } else {
        c.put32(caller - 4, c.r(31));
        c.put32(caller - 8, c.r(30));
    }
    const auto today = c.toc(-0x7b80);
    c.set(30, today);
    if constexpr (ExactPair) {
        c.set({{28, first}, {29, second}});
    } else {
        c.put32(caller - 12, c.r(29));
        c.set(29, second);
        c.put32(caller - 16, c.r(28));
        c.set(28, calendar);
    }
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto list = c.u32(calendar);
    c.set(3, list);
    c.compare_logical(0, list, 0);
    if (list) expire_calendar_appointment_list<ExactPair>(c, calendar, first, second, today);

    block(c, ExactPair ? 0x102b71c0 : 0x102b7118, ExactPair ? 5 : 8);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    if constexpr (ExactPair) guest::transfer_saved_registers<27, true>(c, caller);
    else {
        c.set(31, c.u32(caller - 4));
        c.set(30, c.u32(caller - 8));
        c.set(29, c.u32(caller - 12));
        c.set(28, c.u32(caller - 16));
    }
    c.finish();
}

void notify_staff_assignment(Cpu& c, std::uint32_t notifications, std::uint32_t pc) {
    c.call(0x100c76c0, pc);
    block(c, pc, 4);
    c.set(4, c.r(3));
    c.set({{3, c.u32(notifications)}, {5, 1}});
    c.call(0x101b5b20, pc + 16);
}

void replace_staff_assignment(Cpu& c) {
    GuestNativeScope scope(c.s, replace_staff_assignment_entry);
    block(c, replace_staff_assignment_entry, 17);
    const auto caller = c.sp(), frame = caller - 0x40, calendar = c.r(3), nation = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(7, UINT32_MAX);
    const auto notifications = c.toc(-0x79f0);
    c.set(31, notifications);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto initial_index = c.u32(nation + nation_index_offset);
    c.set(0, initial_index);
    const auto records = c.u32(calendar + 4);
    const auto record = records + initial_index * nation_record_size;
    c.set({{5, records}, {0, initial_index * nation_record_size}, {5, record}});
    c.put32(record + 4, UINT32_MAX);

    const auto index = c.u32(nation + nation_index_offset);
    c.set(8, index);
    const auto pending = c.u32(calendar + 8);
    c.set({{5, pending}, {0, index * 4}});
    const auto staff = c.u32(pending + index * 4);
    c.set(6, staff);
    c.compare(0, staff, -1);
    if (staff != UINT32_MAX) {
        block(c, 0x102b7224, 11);
        c.set(0, index * nation_record_size);
        const auto current_records = c.u32(calendar + 4);
        c.set({{5, current_records}, {5, current_records + index * nation_record_size}});
        c.put32(c.r(5) + 4, staff);
        const auto current_index = c.u32(nation + nation_index_offset);
        c.set(0, current_index);
        const auto current_pending = c.u32(calendar + 8);
        c.set({{3, current_pending}, {0, current_index * 4}});
        c.put32(current_pending + current_index * 4, UINT32_MAX);
        const auto listener = c.u32(notifications);
        c.set(0, listener);
        c.compare_logical(0, listener, 0);
        if (listener) {
            block(c, 0x102b7250, 2);
            c.set(3, nation);
            notify_staff_assignment(c, notifications, 0x102b7258);
        }
    }
    block(c, 0x102b7268, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

struct StaffAssignmentContext {
    std::uint32_t calendar, filter, mode, notifications, manager_index, managers, staff, nations, count;
};

template<bool Pending>
void remove_invalid_assignment(Cpu& c, const StaffAssignmentContext& a, unsigned index) {
    constexpr auto entry = Pending ? 0x102b734cu : 0x102b72dcu;
    constexpr auto mode = Pending ? 0x102b735cu : 0x102b72f0u;
    constexpr auto employed = Pending ? 0x102b7364u : 0x102b72f8u;
    constexpr auto local = Pending ? 0x102b7388u : 0x102b731cu;
    block(c, entry, Pending ? 4 : 5);
    const auto rows = c.u32(a.calendar + (Pending ? 8 : 4));
    const auto offset = Pending ? index * 4 : index * nation_record_size + 4;
    c.set(3, rows);
    if constexpr (!Pending) c.set(0, offset);
    const auto staff_id = c.u32(rows + offset);
    c.set(Pending ? 4 : 5, staff_id);
    c.compare(0, staff_id, -1);
    if (staff_id == UINT32_MAX) return;
    block(c, mode, 2);
    const auto staff_offset = staff_id * staff_record_size;
    if (!record_nonzero_byte(c, a.mode, Pending ? 0 : 4)) {
        block(c, employed, 6);
        c.set(4, staff_offset);
        const auto table = c.u32(a.staff);
        c.set({{5, table}, {Pending ? 0u : 4u, staff_offset + 4}});
        const auto employer = c.u32(table + staff_offset + 4);
        c.set(Pending ? 0 : 4, employer);
        c.compare_logical(0, employer, 0);
        if (employer) return;
        block(c, employed + 24, 3);
    } else {
        block(c, local, 10);
        c.set(Pending ? 5 : 6, staff_offset);
        const auto manager = c.u32(a.manager_index);
        c.set(Pending ? 0 : 4, manager);
        const auto table = c.u32(a.staff);
        c.set(Pending ? 6 : 7, table);
        const auto managers = c.u32(a.managers);
        c.set(Pending ? 4 : 5, managers);
        c.set({{Pending ? 0u : 4u, manager * 0xc8}, {Pending ? 5u : 6u, staff_offset + 4}});
        const auto employer = c.u32(table + staff_offset + 4);
        const auto local_manager = managers + manager * 0xc8;
        c.set({{Pending ? 5u : 6u, employer}, {Pending ? 0u : 4u, local_manager}});
        c.compare_logical(0, employer, local_manager);
        if (employer != local_manager) return;
        block(c, local + 40, 2);
    }
    c.set(Pending ? 0 : 4, UINT32_MAX);
    c.put32(rows + offset, UINT32_MAX);
}

void reconcile_staff_assignment(Cpu& c, const StaffAssignmentContext& a, unsigned index) {
    block(c, 0x102b72c8, 5);
    const auto nations = c.u32(a.nations);
    const auto nation_offset = index * 0x128;
    c.set({{3, nations}, {0, nation_offset + 0x74}});
    const auto competition = c.u32(nations + nation_offset + 0x74);
    c.set(0, competition);
    c.compare_logical(0, competition, a.filter);
    if (competition != a.filter) return;
    remove_invalid_assignment<false>(c, a, index);
    remove_invalid_assignment<true>(c, a, index);

    block(c, 0x102b73b8, 4);
    const auto pending = c.u32(a.calendar + 8);
    c.set(3, pending);
    const auto staff_id = c.u32(pending + index * 4);
    c.set(4, staff_id);
    c.compare(0, staff_id, -1);
    if (staff_id == UINT32_MAX) return;
    block(c, 0x102b73c8, 5);
    const auto rows = c.u32(a.calendar + 4);
    const auto offset = index * nation_record_size + 4;
    c.set({{3, rows}, {5, offset}});
    const auto assigned = c.u32(rows + offset);
    c.set(0, assigned);
    c.compare(0, assigned, -1);
    if (assigned != UINT32_MAX) return;
    block(c, 0x102b73dc, 7);
    c.put32(rows + offset, staff_id);
    c.set(0, UINT32_MAX);
    const auto current_pending = c.u32(a.calendar + 8);
    c.set(3, current_pending);
    c.put32(current_pending + index * 4, UINT32_MAX);
    const auto listener = c.u32(a.notifications);
    c.set(0, listener);
    c.compare_logical(0, listener, 0);
    if (!listener) return;
    block(c, 0x102b73f8, 3);
    const auto base = c.u32(a.nations);
    c.set({{0, base}, {3, base + nation_offset}});
    notify_staff_assignment(c, a.notifications, 0x102b7404);
}

void reconcile_staff_assignments(Cpu& c) {
    GuestNativeScope scope(c.s, reconcile_staff_assignments_entry);
    block(c, reconcile_staff_assignments_entry, 18);
    const auto caller = c.sp(), frame = caller - 0x70;
    const auto calendar = c.r(3), filter = c.r(4), mode = c.r(5);
    c.set(0, c.lr());
    guest::transfer_saved_registers<19>(c, caller);
    c.set(25, 0);
    const auto notifications = c.toc(-0x79f0);
    c.set(26, notifications);
    const auto manager_index = c.toc(-0x7a70);
    c.set({{27, manager_index}, {19, calendar}});
    const auto managers = c.toc(-0x7520);
    c.set({{28, managers}, {20, filter}});
    const auto staff = c.toc(-0x7bbc);
    c.set({{29, staff}, {21, mode}});
    const auto nations = c.toc(-0x7b98);
    c.set({{30, nations}, {24, 0}});
    const auto count = c.toc(-0x7b04);
    c.set({{31, count}, {23, 0}, {22, 0}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const StaffAssignmentContext context{calendar, filter, mode, notifications, manager_index, managers, staff, nations, count};
    for (unsigned index = 0; ; ++index) {
        block(c, 0x102b7424, 3);
        const auto length = c.i32(context.count);
        c.set(0, std::uint32_t(length));
        c.compare(0, index, length);
        if (std::int32_t(index) >= length) break;
        reconcile_staff_assignment(c, context, index);
        block(c, 0x102b7414, 4);
        const auto next = index + 1;
        c.set({{25, next * 0x128}, {24, next * nation_record_size}, {23, next * 4}, {22, next}});
    }
    block(c, 0x102b7430, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<19, true>(c, caller);
    c.finish();
}

template<bool Incoming>
bool is_protected_assignment(Cpu& c, const std::array<std::uint32_t, 9>& slots, std::uint32_t id) {
    constexpr auto first = Incoming ? 0x102b763cu : 0x102b759cu;
    // Read slots in priority order. The first match avoids reading later slots.
    for (unsigned i = 0; i < slots.size(); ++i) {
        block(c, first + 12 * i, 3);
        const auto reserved = c.u32(slots[i]);
        c.set(Incoming ? (i == 0 ? 9 : 6) : 26, reserved);
        c.compare(0, id, reserved);
        if (id == reserved) return true;
    }
    return false;
}

bool protect_current_assignment(Cpu& c, const std::array<std::uint32_t, 9>& slots, std::uint32_t current) {
    block(c, 0x102b7584, 5);
    c.set(25, c.toc(-0x7bbc));
    c.set(26, current * staff_record_size);
    const auto staff = c.u32(c.r(25)) + c.r(26);
    c.set(25, staff);
    const auto flags = c.cr(0) & 0xf0;
    c.compare(0, staff, 0);
    c.set_cr(0, flags | c.cr(0));
    bool protect = false;
    if (staff) {
        block(c, 0x102b7598, 1);
        c.set(25, c.u32(staff));
        protect = is_protected_assignment<false>(c, slots, c.r(25));
    }
    block(c, protect ? 0x102b7608 : 0x102b7610, protect ? 2 : 1);
    c.set(25, protect);
    block(c, 0x102b7614, 2);
    return record_nonzero_byte(c, protect, 26);
}

void update_staff_assignment(Cpu& c, const std::array<std::uint32_t, 9>& slots, std::uint32_t notifications) {
    const auto calendar = c.r(3), nation = c.r(4), incoming = c.r(5);
    block(c, 0x102b7538, 7);
    const auto index = c.u32(nation + nation_index_offset);
    c.set(27, index);
    const auto records = c.u32(calendar + 4);
    const auto record = records + index * nation_record_size;
    c.set({{25, records}, {0, index * nation_record_size}, {28, record}});
    const auto current = c.u32(record + 4);
    c.set(0, current);
    c.compare(0, current, -1);
    bool protect_incoming = false;
    if (current != UINT32_MAX) {
        if (protect_current_assignment(c, slots, current)) {
            block(c, 0x102b761c, 5);
            c.set(4, c.u32(incoming));
            c.set(0, index * 4);
            c.set(3, c.u32(calendar + 8));
            c.put32(c.r(3) + c.r(0), c.r(4));
            return;
        }
        // The incoming pointer has already been checked, but this compare
        // still supplies the original flags before the first slot read.
        block(c, 0x102b7630, 2);
        c.compare_logical(0, incoming, 0);
        block(c, 0x102b7638, 1);
        c.set(25, c.u32(incoming));
        protect_incoming = is_protected_assignment<true>(c, slots, c.r(25));
        block(c, protect_incoming ? 0x102b76a8 : 0x102b76b0, protect_incoming ? 2 : 1);
        c.set(6, protect_incoming);
        block(c, 0x102b76b4, 2);
        record_nonzero_byte(c, protect_incoming, 6);
    }

    std::uint32_t notify_pc;
    if (protect_incoming) {
        block(c, 0x102b76bc, 12);
        c.set(7, c.u32(calendar + 8));
        c.set(6, index * 4);
        c.put32(c.r(7) + c.r(6), current);
        // The pending write can alias either source, so reload them in order.
        c.set(0, c.u32(nation + nation_index_offset));
        c.set(3, c.u32(calendar + 4));
        c.set(0, c.r(0) * nation_record_size);
        c.set(5, c.u32(incoming));
        c.set(3, c.r(3) + c.r(0));
        c.put32(c.r(3) + 4, c.r(5));
        notify_pc = 0x102b76ec;
    } else {
        const auto store = current == UINT32_MAX ? 0x102b7554u : 0x102b7708u;
        block(c, store, 5);
        c.set(0, c.u32(incoming));
        c.put32(record + 4, c.r(0));
        notify_pc = store + 20;
    }
    const auto listener = c.u32(notifications);
    c.set(0, listener);
    c.compare_logical(0, listener, 0);
    if (!listener) return;
    block(c, notify_pc, 2);
    c.set(3, nation);
    notify_staff_assignment(c, notifications, notify_pc + 8);
    if (notify_pc != 0x102b771c) block(c, notify_pc + 24, 1);
}

void assign_staff(Cpu& c) {
    GuestNativeScope scope(c.s, assign_staff_entry);
    block(c, assign_staff_entry, 18);
    const auto caller = c.sp(), frame = caller - 0x80, nation = c.r(4), incoming = c.r(5);
    c.set(0, c.lr());
    guest::transfer_saved_registers<25>(c, caller);
    c.compare_logical(0, nation, 0);
    const auto notifications = c.toc(-0x79f0);
    c.set(29, notifications);
    c.set(30, c.toc(-0x6938));
    c.set(31, c.toc(-0x693c));
    c.set(12, c.toc(-0x6950));
    c.set(11, c.toc(-0x694c));
    c.set(10, c.toc(-0x6948));
    c.set(9, c.toc(-0x7bc0));
    c.set(8, c.toc(-0x6b00));
    c.put32(caller + 8, c.r(0));
    c.set(7, c.toc(-0x6a3c));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(6, c.toc(-0x7a40));
    c.set(26, c.toc(-0x7ba8));
    c.set(25, c.toc(-0x513c));
    if (nation) {
        block(c, 0x102b74d8, 2);
        c.compare_logical(0, incoming, 0);
    }
    if (nation && incoming) {
        const std::array slots{c.r(9), c.r(6), c.r(10), c.r(11), c.r(12), c.r(31), c.r(7), c.r(30), c.r(8)};
        update_staff_assignment(c, slots, notifications);
    } else {
        report_calendar_error(c, 0x102b74e0, c.r(25), c.r(26), frame + 0x40, frame + 0x38, 0x1ba5);
        block(c, 0x102b7528, 4);
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
    }
    block(c, 0x102b7734, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<25, true>(c, caller);
    c.finish();
}

void release_staff_assignments(Cpu& c) {
    GuestNativeScope scope(c.s, release_staff_assignments_entry);
    block(c, release_staff_assignments_entry, 17);
    const auto caller = c.sp(), frame = caller - 0x60, calendar = c.r(3), manager = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<24>(c, caller);
    c.set(31, manager);
    const auto managers = c.toc(-0x7b5c);
    c.set({{4, managers}, {30, calendar}});
    const auto notifications = c.toc(-0x79f0);
    c.set({{28, notifications}, {5, 0}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.set(0, c.u32(manager));
    c.set(3, c.u32(managers));
    c.set({{4, frame + 0x38}, {0, c.r(0) * 4}});
    c.set(3, c.u32(c.r(3) + c.r(0)));
    c.set(12, c.u32(c.r(3)));
    c.set(12, c.u32(c.r(12) + 0x60));
    c.call(0x10781320, 0x102b7794);

    block(c, 0x102b7794, 5);
    c.set(2, c.u32(frame + 0x14));
    const auto count = std::int16_t(c.r(3));
    c.set({{29, std::uint32_t(count)}, {26, 0}, {27, 0}});
    for (int index = 0; ; ++index) {
        block(c, 0x102b77fc, 2);
        c.compare(0, index, count);
        if (index >= count) break;
        block(c, 0x102b77a8, 5);
        c.set(3, c.u32(frame + 0x38));
        const auto club = c.u32(c.r(3) + std::uint32_t(index) * 4);
        c.set(25, club);
        const auto nation = c.u32(club + 0x2c);
        c.set({{24, nation}, {3, club}});
        c.call(0x100c7d00, 0x102b77bc);
        block(c, 0x102b77bc, 2);
        if (record_nonzero_byte(c, c.r(3))) {
            block(c, 0x102b77c4, 9);
            c.set(0, c.u32(nation + nation_index_offset));
            c.set(5, UINT32_MAX);
            c.set(4, c.u32(calendar + 4));
            c.set(3, c.r(0) * nation_record_size);
            c.set(0, c.r(3) + 4);
            c.put32(c.r(4) + c.r(0), UINT32_MAX);
            const auto listener = c.u32(notifications);
            c.set(3, listener);
            c.compare_logical(0, listener, 0);
            if (listener) {
                block(c, 0x102b77e8, 3);
                c.set({{4, manager}, {5, club}});
                c.call(0x101b83f0, 0x102b77f4);
            }
        }
        block(c, 0x102b77f4, 2);
        c.set({{27, std::uint32_t(index + 1) * 4}, {26, std::uint32_t(index + 1)}});
    }

    block(c, 0x102b7804, 3);
    const auto released = c.u32(frame + 0x38);
    c.set(3, released);
    c.compare_logical(0, released, 0);
    if (released) {
        block(c, 0x102b7810, 1);
        c.call(0x10775170, 0x102b7814);
    }
    block(c, 0x102b7814, 7);
    c.set(0, 0);
    c.put32(frame + 0x38, 0);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<24, true>(c, caller);
    c.finish();
}

constexpr auto first_club_fixture_flag_entry = 0x102b7830u, second_club_fixture_flag_entry = 0x102b7900u;
constexpr auto collect_calendar_ids_entry = 0x102b79d0u;

template<bool Second>
void read_club_fixture_flag(Cpu& c) {
    constexpr auto entry = Second ? second_club_fixture_flag_entry : first_club_fixture_flag_entry;
    GuestNativeScope scope(c.s, entry);
    block(c, entry, 11);
    const auto caller = c.sp(), frame = caller - 0x50, calendar = c.r(3), club = c.r(4);
    const auto alternate = c.r(5);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, alternate);
    c.put32(caller - 8, c.r(30));
    c.set(30, club);
    c.put32(caller - 12, c.r(29));
    c.set({{29, calendar}, {3, club}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    c.call(0x100ce250, entry + 0x2c);
    block(c, entry + 0x2c, 2);
    const bool first_national = record_nonzero_byte(c, c.r(3));
    if (!first_national) {
        block(c, entry + 0x34, 2);
        record_nonzero_byte(c, alternate);
    }
    unsigned group = 0;
    if (first_national || std::int8_t(alternate)) {
        block(c, entry + 0x44, 2);
        const bool requested_alternate = record_nonzero_byte(c, alternate);
        block(c, entry + (requested_alternate ? 0x4cu : 0x54u), requested_alternate ? 2 : 1);
        group = requested_alternate ? 1 : 2;
    } else {
        block(c, entry + 0x3c, 2);
    }
    c.set(31, group);

    // Both outcomes read the same field. Retain the second classifier call
    // and its branch accounting, including its stack and register effects.
    block(c, entry + 0x58, 2);
    c.set(3, club);
    c.call(0x100ce250, entry + 0x60);
    block(c, entry + 0x60, 2);
    const bool second_national = record_nonzero_byte(c, c.r(3));
    block(c, entry + (second_national ? 0x68u : 0x90u), second_national ? 10 : 9);
    c.set(3, c.u32(club + 0x2c));
    const auto slot = group * selection_slot_size;
    c.set(0, slot);
    c.set(4, c.u32(calendar + 4));
    c.set(3, c.u32(c.r(3) + nation_index_offset));
    c.set(3, c.r(3) * nation_record_size + c.r(4) + slot);
    c.set(3, c.u8(c.r(3) + (Second ? 0x49 : 0x48)));

    block(c, entry + 0xb4, 7);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.set(29, c.u32(caller - 12));
    c.finish();
}

bool calendar_id_already_present(Cpu& c, std::uint32_t list, std::uint32_t row) {
    block(c, 0x102b7a1c, 4);
    c.set(0, c.u32(list + 4));
    c.set(30, 0);
    c.put32(list + 12, c.r(0));
    bool found = false;
    for (;;) {
        block(c, 0x102b7a48, 2);
        c.set(3, list);
        c.call(0x10738e00, 0x102b7a50);
        block(c, 0x102b7a50, 2);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) break;
        block(c, 0x102b7a30, 4);
        c.set(3, c.u32(c.r(3)));
        c.set(0, c.u32(row + 4));
        c.compare(0, c.r(3), c.r(0));
        if (c.r(3) == c.r(0)) {
            block(c, 0x102b7a40, 2);
            c.set(30, 1);
            found = true;
            break;
        }
    }
    block(c, 0x102b7a58, 2);
    return record_nonzero_byte(c, found);
}

void collect_calendar_ids(Cpu& c) {
    GuestNativeScope scope(c.s, collect_calendar_ids_entry);
    block(c, collect_calendar_ids_entry, 10);
    const auto caller = c.sp(), frame = caller - 0x50, calendar = c.r(3), list = c.r(4);
    c.set(0, c.lr());
    guest::transfer_saved_registers<27>(c, caller);
    c.set({{27, calendar}, {28, list}, {29, 0}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto source = c.u32(calendar);
    c.set(3, source);
    c.compare_logical(0, source, 0);
    if (source) {
        block(c, 0x102b7a00, 2);
        c.compare_logical(0, list, 0);
    }
    if (source && list) {
        block(c, 0x102b7a10, 3);
        c.set(0, c.u32(source + 4));
        c.put32(source + 12, c.r(0));
        unsigned appended = 0;
        for (;;) {
            block(c, 0x102b7a74, 2);
            c.set(3, c.u32(calendar));
            c.call(0x10738e00, 0x102b7a7c);
            block(c, 0x102b7a7c, 2);
            if (!record_nonzero_pointer(c, 31)) break;
            const auto row = c.r(3);
            if (!calendar_id_already_present(c, list, row)) {
                block(c, 0x102b7a60, 4);
                c.set({{3, list}, {4, row + 4}, {5, 4}});
                c.call(0x10738d10, 0x102b7a70);
                block(c, 0x102b7a70, 1);
                c.set(29, ++appended);
            }
        }
        block(c, 0x102b7a84, 1);
        c.set(3, appended);
    } else {
        block(c, source ? 0x102b7a08 : 0x102b79f8, 2);
        c.set(3, 0);
    }
    block(c, 0x102b7a88, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<27, true>(c, caller);
    c.finish();
}

constexpr auto calendar_status_text_entry = 0x102b7aa0u;
constexpr auto selection_status_codes_entry = 0x102ae6c0u, player_team_status_entry = 0x102af680u;

void format_calendar_status(Cpu& c) {
    GuestNativeScope scope(c.s, calendar_status_text_entry);
    block(c, calendar_status_text_entry, 9);
    const auto caller = c.sp(), frame = caller - 0x70;
    const auto length = std::int32_t(c.r(7));
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.compare(0, length, 20);
    const auto source = c.toc(-0x513c);
    c.set(31, source);
    c.put32(caller - 8, c.r(30));
    const auto buffer = c.toc(-0x7ba8);
    c.set(30, buffer);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    if (length < 20) {
        report_calendar_error(c, 0x102b7ac4, source, buffer, frame + 0x40, frame + 0x38, 0x1c8b);
        block(c, 0x102b7b0c, 4);
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
    } else {
        block(c, 0x102b7b1c, 3);
        const auto variant = std::int8_t(c.r(8));
        c.set(0, std::uint32_t(variant));
        c.compare(0, variant, 1);
        const bool alternate = variant == 1;
        const auto classify = alternate ? 0x102b7b28u : 0x102b7b84u;
        block(c, classify, 2);
        unsigned phrase;
        std::uint32_t publish;
        if (!record_nonzero_byte(c, c.r(4))) {
            phrase = alternate ? 0x7c30 : 0x7c4b;
            publish = classify + 8;
        } else {
            block(c, classify + 24, 3);
            const auto status = std::int8_t(c.r(4));
            c.set(0, std::uint32_t(status));
            c.compare(0, status, 1);
            if (status == 1) {
                phrase = 0x7c35;
                publish = classify + 36;
            } else {
                block(c, classify + 52, 2);
                const bool eligible = record_nonzero_byte(c, c.r(5));
                phrase = alternate ? (eligible ? 0x7c39 : 0x7c42) : (eligible ? 0x7c50 : 0x7c59);
                publish = classify + (eligible ? 60 : 76);
            }
        }
        block(c, publish, 3);
        c.set({{3, c.r(6)}, {4, source + phrase}});
        c.call(format_calendar_phrase, publish + 12);
        if (publish + 12 != 0x102b7bdc) block(c, publish + 12, 1);
    }
    block(c, 0x102b7bdc, 6);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.set(30, c.u32(caller - 8));
    c.finish();
}

void selection_status_codes(Cpu& c) {
    GuestNativeScope scope(c.s, selection_status_codes_entry);
    block(c, selection_status_codes_entry, 10);
    const auto caller = c.sp(), frame = caller - 0x80;
    const auto mode = c.r(5), first = c.r(6), second = c.r(7);
    c.set(0, c.lr());
    guest::transfer_saved_registers<27>(c, caller);
    c.set(28, first);
    const auto flags = c.cr(0) & 0xf0;
    c.compare(0, first, 0);
    c.set_cr(0, flags | c.cr(0));
    const auto buffer = c.toc(-0x7ba8);
    c.set(30, buffer);
    const auto source = c.toc(-0x513c);
    c.set({{31, source}, {27, mode}, {29, second}});
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    if (first) {
        block(c, 0x102ae6e8, 2);
        c.compare_logical(0, second, 0);
    }
    if (!first || !second) {
        report_calendar_error(c, 0x102ae6f0, source, buffer, frame + 0x40, frame + 0x38, 0x7da);
        block(c, 0x102ae738, 4);
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
    } else {
        block(c, 0x102ae748, 2);
        const auto club = c.r(4);
        c.compare_logical(0, club, 0);
        bool international = false;
        if (club) {
            block(c, 0x102ae750, 2);
            c.set(4, c.u32(club + 0x14));
            c.call(international_competition_entry, 0x102ae758);
            block(c, 0x102ae758, 2);
            international = record_nonzero_byte(c, c.r(3));
        }
        if (international) {
            block(c, 0x102ae760, 4);
            c.set(0, 0x17);
            c.put8(first, c.r(0));
            c.put8(second, c.r(0));
        } else {
            block(c, 0x102ae770, 2);
            bool standard = !record_nonzero_byte(c, mode);
            if (!standard) {
                block(c, 0x102ae778, 3);
                c.compare(0, std::int8_t(mode), 2);
                standard = std::int8_t(mode) == 2;
            }
            block(c, standard ? 0x102ae784u : 0x102ae798u, standard ? 5 : 4);
            c.set({{3, standard ? 0x1au : 0x18u}, {0, 0x16}});
            c.put8(first, c.r(3));
            c.put8(second, c.r(0));
        }
    }
    block(c, 0x102ae7a8, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    guest::transfer_saved_registers<27, true>(c, caller);
    c.finish();
}

void player_team_status(Cpu& c) {
    GuestNativeScope scope(c.s, player_team_status_entry);
    block(c, player_team_status_entry, 8);
    const auto caller = c.sp(), frame = caller - 0x40, player = c.r(4);
    c.set(0, c.lr());
    c.put32(caller - 4, c.r(31));
    c.set(31, player);
    c.put32(caller + 8, c.r(0));
    c.put32(frame, caller);
    c.set(1, frame);
    scope.frame(frame);
    const auto club = c.u32(player + 0x20);
    c.set(3, club);
    c.compare_logical(0, club, 0);
    if (!club) {
        block(c, 0x102af6c4, 1);
        c.set(3, UINT32_MAX);
    } else {
        block(c, 0x102af6a0, 1);
        c.call(0x100ce250, 0x102af6a4);
        block(c, 0x102af6a4, 2);
        if (record_nonzero_byte(c, c.r(3))) {
            block(c, 0x102af6ac, 2);
            c.set(3, 2);
        } else {
            block(c, 0x102af6b4, 4);
            const auto selected = (c.u8(player + 0x6a) >> 3) & 1;
            c.set({{0, std::uint32_t(selected)}, {3, std::uint32_t(selected)}});
        }
    }
    block(c, 0x102af6c8, 5);
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    c.set(31, c.u32(caller - 4));
    c.finish();
}

constexpr auto schedule_date_order_entry = 0x102bc180u, roster_score_order_entry = 0x102bc250u;
constexpr auto roster_club_order_entry = 0x102bc270u;

void compare_schedule_dates(Cpu& c) {
    block(c, schedule_date_order_entry, 10);
    const auto left = c.r(3), right = c.r(4), sp = c.sp();
    const auto right_date = c.u32(right);
    c.set(5, right_date);
    const auto right_tail = c.u32(right + 4);
    c.set(0, right_tail);
    c.put32(sp - 8, right_date);
    const auto left_year = c.u16(left + 2);
    c.set(6, left_year);
    const auto right_year = c.u16(sp - 6);
    c.set(4, right_year);
    c.put32(sp - 24, right_date);
    c.compare_logical(0, right_year, left_year);
    c.put32(sp - 20, right_tail);
    c.put32(sp - 4, right_tail);

    if (left_year < right_year) {
        block(c, 0x102bc1a8, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102bc1b0, 1);
        if (left_year != right_year) {
            block(c, 0x102bc1b4, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102bc1bc, 8);
            const auto right_day = c.i16(sp - 8);
            c.set(5, std::uint32_t(right_day));
            const auto left_day = c.i16(left);
            publish_day_order<4>(c, left_day, right_day);
        }
    }
    block(c, 0x102bc1dc, 2);
    if (record_nonzero_byte(c, c.r(0))) {
        block(c, 0x102bc1e4, 2);
        c.set(3, UINT32_MAX);
        c.finish();
        return;
    }

    // The second direction compares a fresh copy of the right operand.
    // Keep the original copy and reload order for inputs that alias scratch.
    block(c, 0x102bc1ec, 7);
    c.set(4, c.u32(sp - 24));
    c.set(0, c.u32(sp - 20));
    c.put32(sp - 16, c.r(4));
    const auto repeated_year = c.u16(sp - 14);
    c.set(4, repeated_year);
    c.put32(sp - 12, c.r(0));
    c.compare_logical(0, repeated_year, left_year);
    if (repeated_year < left_year) {
        block(c, 0x102bc208, 2);
        c.set(0, 1);
    } else {
        block(c, 0x102bc210, 1);
        if (repeated_year != left_year) {
            block(c, 0x102bc214, 2);
            c.set(0, 0);
        } else {
            block(c, 0x102bc21c, 8);
            const auto right_day = c.i16(sp - 16);
            c.set(0, std::uint32_t(right_day));
            const auto left_day = c.i16(left);
            c.set(4, std::uint32_t(left_day));
            publish_day_order(c, right_day, left_day);
        }
    }
    block(c, 0x102bc23c, 5);
    const auto after = c.r(0);
    c.set({{0, 0u - after}, {3, after}});
    c.finish();
}

void compare_roster_scores(Cpu& c) {
    block(c, roster_score_order_entry, 8);
    const auto left = c.u32(c.r(3));
    c.set(5, left);
    const auto right = c.u32(c.r(4));
    c.set(3, right);
    const auto left_assessment = c.u32(left + 0x14);
    c.set(4, left_assessment);
    const auto right_assessment = c.u32(right + 0x14);
    c.set(3, right_assessment);
    const auto left_score = c.i16(left_assessment + 8);
    c.set(4, std::uint32_t(left_score));
    const auto right_score = c.i16(right_assessment + 8);
    c.set({{0, std::uint32_t(right_score)}, {3, std::uint32_t(right_score - left_score)}});
    c.finish();
}

void compare_roster_clubs(Cpu& c) {
    block(c, roster_club_order_entry, 6);
    const auto left = c.u32(c.r(3));
    c.set({{3, left}, {5, 0}});
    const auto right = c.u32(c.r(4));
    c.set({{4, right}, {6, 0}});
    c.compare_logical(0, left, 0);
    std::uint32_t left_club = 0, right_club = 0;
    if (left) {
        block(c, 0x102bc288, 1);
        left_club = c.u32(left + 0x24);
        c.set(5, left_club);
    }
    block(c, 0x102bc28c, 2);
    c.compare_logical(0, right, 0);
    if (right) {
        block(c, 0x102bc294, 1);
        right_club = c.u32(right + 0x24);
        c.set(6, right_club);
    }

    block(c, 0x102bc298, 2);
    c.compare_logical(0, left_club, 0);
    if (!left_club) {
        block(c, 0x102bc2a0, 2);
        c.compare_logical(0, right_club, 0);
        if (!right_club) {
            block(c, 0x102bc2a8, 2);
            c.set(3, 0);
            c.finish();
            return;
        }
    }
    block(c, 0x102bc2b0, 2);
    c.compare_logical(0, left_club, 0);
    if (left_club) {
        block(c, 0x102bc2b8, 2);
        c.compare_logical(0, right_club, 0);
        if (!right_club) {
            block(c, 0x102bc2c0, 2);
            c.set(3, UINT32_MAX);
            c.finish();
            return;
        }
    }
    block(c, 0x102bc2c8, 2);
    c.compare_logical(0, left_club, 0);
    if (!left_club) {
        block(c, 0x102bc2d0, 2);
        c.compare_logical(0, right_club, 0);
        block(c, 0x102bc2d8, 2);
        c.set(3, 1);
        c.finish();
        return;
    }

    block(c, 0x102bc2e0, 2);
    c.compare_logical(0, left_club, right_club);
    if (left_club != right_club) {
        block(c, 0x102bc2e8, 4);
        const auto right_id = c.u32(right_club);
        c.set(3, right_id);
        const auto left_id = c.u32(left_club);
        c.set({{0, left_id}, {3, left_id - right_id}});
        c.finish();
        return;
    }
    block(c, 0x102bc2f8, 4);
    const auto left_flags = c.i8(left + 0x6a);
    c.set(3, std::uint32_t(left_flags));
    if (record_nonzero_byte(c, left_flags & 4)) {
        block(c, 0x102bc308, 3);
        if (record_nonzero_byte(c, c.u8(right + 0x6a) & 8)) {
            block(c, 0x102bc314, 2);
            c.set(3, UINT32_MAX);
            c.finish();
            return;
        }
    }
    block(c, 0x102bc31c, 2);
    if (record_nonzero_byte(c, left_flags & 8)) {
        block(c, 0x102bc324, 3);
        if (record_nonzero_byte(c, c.u8(right + 0x6a) & 4)) {
            block(c, 0x102bc330, 2);
            c.set(3, 1);
            c.finish();
            return;
        }
    }
    block(c, 0x102bc338, 2);
    c.set(3, 0);
    c.finish();
}

}

void national_teams_run_original(State& state, std::uint32_t entry) {
    run_original_body(state, entry, declining);
}

void national_teams_run_rewrite(State& state, std::uint32_t entry) {
    Cpu c(state);
    switch (entry) {
    case selection_context_entry: selection_context(c); break;
    case selection_flag_entry: selection_slot<SelectionAccess::flag>(c); break;
    case clear_selection_flag_entry: selection_slot<SelectionAccess::clear_flag>(c); break;
    case selection_value_entry: selection_slot<SelectionAccess::value>(c); break;
    case selection_slot_entry: selection_slot<SelectionAccess::address>(c); break;
    case international_club_entry: international_club(c); break;
    case duty_conflict_entry: duty_conflict(c); break;
    case selection_tier_entry: selection_tier(c); break;
    case selection_prefix_entry: selection_prefix(c); break;
    case international_competition_entry: international_competition(c); break;
    case remove_selection_entry: remove_selection(c); break;
    case selected_for_nation_entry: selected_for_nation(c); break;
    case deduplicate_rosters_entry: deduplicate_rosters(c); break;
    case drop_roster_player_entry: drop_roster_player(c); break;
    case club_roster_notice_entry: club_roster_notice(c); break;
    case national_roster_notice_entry: national_roster_notice(c); break;
    case injured_selection_entry: injured_selection(c); break;
    case replacement_notice_entry: replacement_notice(c); break;
    case add_replacement_entry: add_replacement_to_roster(c); break;
    case replacement_objection_entry: replacement_objection(c); break;
    case automatic_replacement_entry: automatic_replacement(c); break;
    case calendar_availability_entry: calendar_availability(c); break;
    case calendar_save_entry: calendar_save(c); break;
    case calendar_load_entry: calendar_load(c); break;
    case create_schedule_entry: create_domestic_schedule(c); break;
    case register_fixture_entry: register_domestic_fixture(c); break;
    case expire_schedule_entry: expire_domestic_schedule(c); break;
    case mark_fixtures_entry: mark_domestic_fixtures(c); break;
    case apply_fixture_marks_entry: apply_fixture_marks(c); break;
    case queue_calendar_notice_entry: queue_calendar_notice(c); break;
    case publish_calendar_notices_entry: publish_calendar_notices(c); break;
    case render_calendar_notice_entry: render_calendar_notice(c); break;
    case append_appointment_entry: append_calendar_appointment(c); break;
    case expire_nation_appointments_entry: expire_calendar_appointments<false>(c); break;
    case expire_pair_appointments_entry: expire_calendar_appointments<true>(c); break;
    case replace_staff_assignment_entry: replace_staff_assignment(c); break;
    case reconcile_staff_assignments_entry: reconcile_staff_assignments(c); break;
    case assign_staff_entry: assign_staff(c); break;
    case release_staff_assignments_entry: release_staff_assignments(c); break;
    case first_club_fixture_flag_entry: read_club_fixture_flag<false>(c); break;
    case second_club_fixture_flag_entry: read_club_fixture_flag<true>(c); break;
    case collect_calendar_ids_entry: collect_calendar_ids(c); break;
    case calendar_status_text_entry: format_calendar_status(c); break;
    case selection_status_codes_entry: selection_status_codes(c); break;
    case player_team_status_entry: player_team_status(c); break;
    case schedule_date_order_entry: compare_schedule_dates(c); break;
    case roster_score_order_entry: compare_roster_scores(c); break;
    case roster_club_order_entry: compare_roster_clubs(c); break;
    case assigned_staff_entry: assigned_staff(c); break;
    default: throw std::logic_error("Unknown NATIONAL_TEAMS entry " + hex_address(entry));
    }
}

bool try_modern_national_teams(State& state, std::uint32_t entry) {
    if (declining || (routine_checker && !routine_checker->wants(entry))) return false;
    if (routine_checker)
        routine_checker->check(state, entry, national_teams_run_original, national_teams_run_rewrite,
                               RoutineChecker::result_r3);
    national_teams_run_rewrite(state, entry);
    return true;
}
}
