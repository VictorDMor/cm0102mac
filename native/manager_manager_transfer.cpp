// MANAGER_MANAGER.CPP transfer block (manager_manager_transfer.hpp): the club's answer to an approach and the
// news of a refusal. The people text (0x1019c590) is in manager_manager_transfer_text.cpp.
#include "manager_manager_transfer.hpp"
#include "manager_manager_transfer_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace transfer;

// ---- 0x101b24d0 ----
void post_refusal_news(Cpu& c, std::uint32_t person, std::uint32_t club, std::uint32_t amount) {
    guest::Frame frame(c, 0x101b24d0, 0x140, {.first_gpr = 27});
    const auto desk_cell = c.toc(cell::news_desk);
    if (!person || !club) return;
    const auto keep_all = [&] {
        guest::keep(c, {{27, c.toc(cell::today)}, {28, person}, {29, club}, {30, amount}, {31, desk_cell}});
    };
    keep_all();
    if (i8(out(c, 0x102cdbf0, 0x101b250c, {c.u32(desk_cell), club})) == 0) return;
    if (event_after_today(c)) return;
    const auto buffer = frame.at(0x40);
    start_message(c, buffer, 0x1778, 0x101b2584);
    set_field(c, buffer, 0, c.u32(person), 0x101b2594);
    set_field(c, buffer, 1, c.u32(c.u32(person + 0x28) + 0x20), 0x101b25a8);
    set_field(c, buffer, 2, c.u32(c.u32(person + 0x2c) + 0x20), 0x101b25bc);
    set_field(c, buffer, 3, c.u32(c.u32(person + 0x30) + 0x20), 0x101b25d0);
    set_field(c, buffer, 4, c.u32(club), 0x101b25e0);
    set_field(c, buffer, 5, std::uint32_t(std::int32_t(std::int16_t(amount))), 0x101b25f0);
    out(c, 0x102cc140, 0x101b2600, {c.u32(desk_cell), buffer, club});
}

// ---- 0x101a2480 ----
std::uint32_t approach_reply(Cpu& c, std::uint32_t object_argument, std::uint32_t person, std::uint32_t club) {
    guest::Frame frame(c, 0x101a2480, 0x70, {.first_gpr = 25});
    const auto object_cell = c.toc(cell::object), pool_at = c.toc(cell::pool);
    guest::keep(c, {{25, object_cell}, {26, object_argument}, {27, person}, {28, club}, {30, pool_at}});
    const auto object = c.u32(object_cell);
    const auto deal = out(c, 0x10082f90, 0x101a24ac, {object, person, club});
    const auto kind = std::int32_t(c.i8(deal + 0x38)) >> 2;
    guest::keep(c, {{31, deal}});
    if (kind == 1 || kind == 5) return 4;
    const auto limit = price_limit(c, pool_at, club);
    guest::keep(c, {{29, std::uint32_t(limit)}});
    const bool flag = i8(out(c, 0x1014c2e0, 0x101a2528, {club, 0, 1, 0, 0})) != 0;
    const auto price = std::int32_t(out(c, 0x10084be0, flag ? 0x101a254c : 0x101a256c,
                                        {c.u32(object_cell), person, club, 1, 0xffffffffu, flag ? 1u : 0u}));
    const auto level = [&](std::uint32_t back) { return std::int32_t(i8(out(c, 0x100c9070, back, {club, 0, 0}))); };
    const auto reply = [&](std::uint32_t amount, std::uint32_t back) {
        guest::enter(c, back, {object_argument, person, club, amount});
        post_refusal_news(c, person, club, amount);
    };
    const bool deal_open = std::int32_t(c.i8(deal + 0x44)) > 0;  // the byte at +0x44, positive
    // The owner's own list names the person, and the price is low: no reply.
    if (price < 2500000) {
        if (const auto owner = c.u32(club + club::owner); owner && c.u32(owner + 0x1c)) {
            if (const auto list = c.u32(owner + 0x18);
                list && (c.u32(list + 0x28) == person || c.u32(list + 0x2c) == person || c.u32(list + 0x30) == person))
                return 4;
        }
    }
    if (price > limit) {
        if (level(0x101a25e4) < 0xf) {
            if (deal_open) { reply(0x800, 0x101a2610); return 0x800; }
            reply(0x32, 0x101a262c);
            return 0x400;
        }
        if (deal_open) { reply(0x800, 0x101a2654); return 0x800; }
        reply(1, 0x101a2670);
        return 1;
    }
    if (deal_open) {
        if (level(0x101a2694) < 0xf) { reply(0x32, 0x101a26b4); return 0x800; }
        reply(1, 0x101a26d0);
        return 1;
    }
    if (const auto post = c.u32(person + 0x14); post) {
        // The person's post rating against the club's reputation scaled by the other constant.
        guest::Fpu fpu(c);
        const auto here = to_double(fpu, c, pool_at, c.i16(post + 8));
        auto scaled = to_double(fpu, c, pool_at, c.i16(club + club::reputation));
        scaled = fpu.fmul(c.f64(pool_at + pool::price_scale), scaled);
        if (here > scaled) {
            if (level(0x101a273c) < 0xf) { reply(0x32, 0x101a275c); return 1; }
            reply(2, 0x101a2778);
            return 2;
        }
    }
    if (level(0x101a2790) < 0xf) { reply(0x32, 0x101a27b0); return 2; }
    return 4;
}

// ---- 0x101a27d0 ----
void apply_reply(Cpu& c, std::uint32_t table, std::uint32_t person, std::uint32_t club) {
    guest::Frame frame(c, 0x101a27d0, 0xd0, {.first_gpr = 25});
    const auto pool_str = c.toc(slots::pool);
    guest::keep(c, {{25, c.toc(-0x7bac)}, {26, c.toc(-0x7ba8)}, {27, pool_str}, {28, table}, {29, person}, {30, club}});
    const auto deal = out(c, 0x10082f90, 0x101a2804, {c.u32(c.toc(cell::object)), person, club});
    guest::keep(c, {{31, deal}});
    const auto assertion = [&](std::uint32_t at, std::uint32_t name, std::uint32_t extension, std::uint32_t line) {
        guest::report_assertion(c, {.at = at, .file = pool_str + 0x37, .format = pool_str + 0x4b, .title = pool_str + 0x58,
                                    .name = frame.at(name), .extension = frame.at(extension), .line = line});
    };
    if (!deal) return assertion(0x101a2820, 0x90, 0x48, 0x20c5);
    if (!club) return assertion(0x101a287c, 0x70, 0x40, 0x20cc);
    if (!person) return assertion(0x101a28d8, 0x50, 0x38, 0x20d1);
    guest::enter(c, 0x101a2928, {table, person, club});
    const auto reply = approach_reply(c, table, person, club);
    const auto outlook = std::int32_t(i8(c.u16(person + 0x5c)));
    guest::keep(c, {{27, reply}, {25, std::uint32_t(outlook)}});
    const auto record = out(c, 0x1018c340, 0x101a2944, {c.u32(c.toc(cell::rivals)), person, c.toc(cell::rivals)});
    const auto row_at = [&] { return c.u32(table) + c.u32(club + club::id) * row::size; };
    // Each cut re-reads the row, as the original does.
    const auto cut_row = [&](std::uint32_t offset, std::uint32_t amount) { cut(c, row_at() + offset, amount); };
    const auto level = std::int32_t(c.i8(deal + 0x44));
    const bool prominent = outlook > 0x1f && record != 0 && c.i16(record + 0x30) > 0x5a;
    if (reply == 0x400) {
        if (prominent) { cut_row(row::rating, 0x7d); cut_row(row::second, 0xfa); cut_row(row::third, 0xc8); }
        if (level > 0x32) { cut_row(row::rating, 0x1f4); cut_row(row::second, 0x3e8); cut_row(row::third, 0x3e8); }
        else if (level > 0) { cut_row(row::rating, 0xfa); cut_row(row::second, 0x1f4); cut_row(row::third, 0x1f4); }
        else { cut_row(row::rating, 0x7d); cut_row(row::second, 0xfa); }
    } else if (reply == 1) {
        if (prominent) { cut_row(row::rating, 0x19); cut_row(row::second, 0x19); cut_row(row::third, 0x96); }
        if (level > 0x32) { cut_row(row::rating, 0xfa); cut_row(row::second, 0x1f4); cut_row(row::third, 0x1f4); }
        else if (level > 0) { cut_row(row::rating, 0x7d); cut_row(row::second, 0xfa); cut_row(row::third, 0xfa); }
        else { cut_row(row::rating, 0x32); cut_row(row::second, 0x64); }
    } else if (reply == 2) {
        if (prominent) { cut_row(row::rating, 0x19); cut_row(row::second, 0x32); cut_row(row::third, 0x32); }
        else if (level > 0x32) { cut_row(row::rating, 0x7d); cut_row(row::second, 0xfa); cut_row(row::third, 0xfa); }
        else if (level > 0) { cut_row(row::rating, 0x19); cut_row(row::second, 0x32); cut_row(row::third, 0x32); }
        else { cut_row(row::rating, 0xa); cut_row(row::second, 0xa); }
    }
    if (i8(out(c, 0x100d9480, 0x101a2ddc, {person, club})) != 0) cut_row(row::third, 0x1f4);
    if (i8(out(c, 0x100d9520, 0x101a2e0c, {person, c.u32(club + club::owner)})) != 0) cut_row(row::third, 0x1f4);
    if (c.i16(row_at() + row::rating) < 1) c.put16(row_at() + row::rating, 1);
    if (c.i16(row_at() + row::second) <= -0x2710) c.put16(row_at() + row::second, 0xd8f0);
    if (c.i16(row_at() + row::third) <= -0x2710) c.put16(row_at() + row::third, 0xd8f0);
}

// ---- 0x101a0c20 ----
std::uint32_t refusal_code(Cpu& c, std::uint32_t table, std::uint32_t person, std::uint32_t club) {
    guest::Frame frame(c, 0x101a0c20, 0x60, {.first_gpr = 26});
    const auto object_cell = c.toc(cell::object), pool_at = c.toc(cell::pool);
    guest::keep(c, {{27, object_cell}, {28, table}, {29, person}, {30, club}});
    const auto deal = out(c, 0x10082f90, 0x101a0c48, {c.u32(object_cell), person, club});
    guest::keep(c, {{31, deal}});
    if (!deal) return 0;
    const auto kind = std::int32_t(c.i8(deal + 0x38)) >> 2;
    if (kind == 1 || kind == 3) return 0;
    if (const auto held = c.u32(c.toc(cell::holds)); held) {
        if (i8(out(c, 0x1070c3f0, 0x101a0c94, {held, person, 0})) != 0) return 0;
    }
    const auto limit = price_limit(c, pool_at, club);
    guest::keep(c, {{26, std::uint32_t(limit)}});
    const bool flag = i8(out(c, 0x1014c2e0, 0x101a0cf8, {club, 0, 1, 0, 0})) != 0;
    const auto price = std::int32_t(out(c, 0x10084be0, flag ? 0x101a0d1c : 0x101a0d3c,
                                        {c.u32(object_cell), person, club, 1, 0xffffffffu, flag ? 1u : 0u}));
    const auto row_at = [&] { return c.u32(table) + c.u32(club + club::id) * row::size; };
    const auto cut_row = [&](std::uint32_t offset, std::uint32_t amount) { cut(c, row_at() + offset, amount); };
    // The heavy cut of a refusal: the three ratings, the first kept at 1 or more.
    const auto refuse = [&] {
        cut_row(row::rating, 0x4e2);
        cut_row(row::second, 0x4e2);
        cut_row(row::third, 0x2ee);
        if (c.i16(row_at() + row::rating) < 1) c.put16(row_at() + row::rating, 1);
    };
    const bool deal_open = std::int32_t(c.i8(deal + 0x44)) > 0;
    const auto level = [&](std::uint32_t back) { return std::int32_t(i8(out(c, 0x100c9070, back, {club, 0, 0}))); };
    if (price > limit) {
        if (level(0x101a0d54) < 0xf) {
            if (!deal_open) return 0;
            refuse();
            return 0x200;
        }
        if (!deal_open) return 0;
        refuse();
        return 0x800;
    }
    if (!deal_open) return 0;
    if (level(0x101a0ea4) < 0xf) {
        refuse();
        return 0x200;
    }
    return 0;
}
}
