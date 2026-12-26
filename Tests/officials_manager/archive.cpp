#include "fixture.hpp"
#include "compat/officials_manager/reader.hpp"
#include "compat/officials_manager/writer.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word version = fixture + 0x6c00, temp = version + 4, member = fixture + 0x6d00,
               payload = fixture + 0x7000, legacy_rows = fixture + 0x8000;
constexpr Word record_count = 3, group_count = 2;
constexpr Word header = 4, group_bytes = 260 * group_count;
constexpr Word bytes(Word size) { return 2 * header + record_count * size + group_bytes + record_count; }

struct Block {
    Word size, count, at;
};

constexpr auto blocks(Word width) {
    return std::array<Block, 5>{{{4, 1, count}, {width, record_count, width == 16 ? legacy_rows : records},
                                 {4, 1, nations}, {260, group_count, groups}, {1, record_count, duties}}};
}

auto initial(bool writing, int build = 254019, bool empty = false) {
    auto s = input(writing ? 0x102d11d0 : 0x102d0e60, object, archive);
    guest::Cpu c(*s);
    c.put32(toc - 0x7b74, version);
    c.put32(version, build);
    c.put32(count, empty ? 0 : record_count);
    c.put32(nations, group_count);
    c.put32(object + 4, 97); // the writer uses the global count
    const Word width = writing || build <= -254019 || build >= 254019 ? 20 : 16;
    for (Word i = 0; i < bytes(width); ++i) c.put8(payload + i, 31 + i * 73);
    c.put32(payload, empty ? 0 : record_count);
    c.put32(payload + 4 + width * record_count, group_count);
    for (Word i = 0; i < 3; ++i) c.put_f32(payload + 8 + i * width, 6.75f + float(i));
    for (Word i = 0; i < record_count * 20; ++i) c.put8(records + i, 0xcd);
    if (writing) {
        Word offset = 0;
        for (const auto block : blocks(width)) {
            const Word length = block.size * block.count;
            s->memory.copy_in(block.at, s->memory.copy_out(payload + offset, length));
            offset += length;
        }
        for (Word i = 0; i <= bytes(width); ++i) c.put8(payload + i, 0x9d);
    } else {
        c.put32(object, 0);
        c.put32(object + 8, 0);
        c.put32(object + 12, 0);
    }
    return s;
}

// The fixture acts as a byte stream. Counters and cursor live in
// each run's independent guest memory, including short transfers.
struct Stream {
    bool writing;
    Word width;
    int fail = -1; // 0 open, 1..5 transfer, 6 empty, 7 absent
    Word deny = 0; // allocation size

    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case open_member:
            require(c.r(3) == archive && c.r(4) == pool + 0x37 && c.r(5) == writing && c.r(6) == 22 && c.r(7) == 4,
                    "Archive member flags");
            return fail == 0 ? 0 : member;
        case absolute:
            require(c.r(3) == c.u32(version), "Save version");
            return std::int32_t(c.r(3)) < 0 ? 0u - c.r(3) : c.r(3);
        case allocation:
            if (c.r(3) == deny) return 0;
            if (c.r(3) == 16 * record_count) return legacy_rows;
            if (c.r(3) == 20 * record_count) return records;
            require(c.r(3) == group_bytes, "Group storage length");
            return groups;
        case dispose:
            require(c.r(3) == legacy_rows, "Unexpected deallocation");
            c.put32(temp, 1);
            return 0;
        case zeroed:
            require(c.r(3) == record_count && c.r(4) == 1, "Duties size");
            return deny == 1 ? 0 : duties;
        case fatal:
            require(!writing && c.r(3) == ~Word{} && !c.u8(running), "Exit after failed allocation");
            return 0;
        case close_member:
            require(c.r(3) == c.sp() + 0x38 && c.u32(c.r(3)) == member, "Member close");
            c.put32(c.r(3), 0);
            c.put32(member + 8, c.u32(member + 8) + 1);
            return 0;
        case read_member:
        case write_member: {
            const Word step = c.u32(member), offset = c.u32(member + 4);
            require(step < 5 && c.r(6) == member && (target == write_member) == writing, "Stream position");
            const auto block = blocks(width)[step];
            require(c.r(4) == block.size && c.r(5) == block.count, "Block shape");
            const Word items = fail == int(step + 1) || !c.r(3) ? block.count - 1 : block.count;
            const Word length = items * block.size;
            const Word a = writing ? c.r(3) : payload + offset;
            const Word b = writing ? payload + offset : c.r(3);
            if (b && length) s.memory.copy_in(b, s.memory.copy_out(a, length));
            c.put32(member, step + 1);
            c.put32(member + 4, offset + length);
            return items;
        }
        default: {
            if (!writing) return Alert{293, 0x4c, 0x44}(s, target, n);
            constexpr std::array<Alert, 8> errors{{
                {330, 0x13c, 0x6c}, {336, 0x11c, 0x64}, {348, 0xdc, 0x54}, {356, 0xbc, 0x4c},
                {364, 0x9c, 0x44}, {372, 0x7c, 0x3c}, {342, 0xfc, 0x5c}, {322, 0x15c, 0x74}}};
            require(fail >= 0 && fail < 8, "Unexpected save assertion");
            return errors[fail](s, target, n);
        }
        }
    }
};

void check_payload(const State& expected, State& actual, bool writing, Word width) {
    guest::Cpu c(actual);
    require(c.r(3) == 1 && c.u32(member) == 5 && c.u32(member + 4) == bytes(width) && c.u32(member + 8) == 1,
            "Incorrect serialized byte count or close");
    Word pos = payload;
    for (const auto block : blocks(width)) {
        const Word length = block.size * block.count;
        if (writing) {
            require(expected.memory.copy_out(block.at, length) == actual.memory.copy_out(pos, length), "Write bytes");
        } else if (block.at == legacy_rows) {
            for (Word i = 0; i < record_count; ++i) {
                const Word at = records + i * 20;
                require(expected.memory.copy_out(pos + 16 * i, 16) == actual.memory.copy_out(at, 16), "Old grade");
                require(c.u32(at + 16) == 0xffcdcdcd, "Legacy sentinel or padding");
            }
        } else {
            const auto at = block.at == count ? object + 4 : block.at;
            require(expected.memory.copy_out(pos, length) == actual.memory.copy_out(at, length), "Read bytes");
        }
        pos += length;
    }
    if (writing) require(c.u8(pos) == 0x9d, "Wrote past end of stream");
    require(c.u32(temp) == (width == 16), "Scratch release");
}

void cases(bool writing, int build, Word width) {
    const auto run = writing ? owner::write_records : owner::read_records;
    for (int fail = -1; fail < 8; ++fail) {
        auto s = initial(writing, build, fail == 6);
        if (fail == 7) guest::Cpu(*s).set(4, 0);
        const auto result = check_variants(*s, run, Stream{writing, width, fail});
        if (fail == -1) check_payload(*s, *result, writing, width);
        else {
            guest::Cpu c(*result);
            require(!c.r(3) && c.u32(member + 8) == Word(fail >= 1 && fail <= 6), "Failure close");
            require(c.u8(running) == !writing, "Failure running flag");
            if (width == 16 && fail == 2) require(c.u32(temp) == 0, "Released scratch on short legacy read");
        }
    }
    auto s = initial(writing, build);
    if (writing) {
        suite.compare(*s, run, {.reply = Stream{true, width}, .on_write = replace(member, object, output)});
        guest::Cpu(*s).put32(object, invalid);
        suite.compare(*s, run, {.reply = Stream{true, width}, .fault = true});
    } else {
        suite.compare(*s, run, {.reply = Stream{false, width}, .change = replace(toc - 0x7ba8, toc - 0x7bac, running + 1)});
        for (Word size : {16 * record_count, 20 * record_count, group_bytes, 1u}) {
            if (width == 20 && size == 16 * record_count) continue;
            const auto result = check_variants(*s, run, Stream{false, width, -1, size});
            guest::Cpu c(*result);
            require(!c.r(3) && c.u32(member + 8) == 1, "Allocation failure close");
        }
        if (width == 16)
            suite.compare(*s, run, {.reply = Stream{false, width}, .on_write = replace(records + 4, object, output)});
        guest::Cpu(*s).put32(toc - 0x7b74, invalid);
        suite.compare(*s, run, {.reply = Stream{false, width}, .fault = true});
    }
}

// A dependency may resume on a copy of this frame. Keep the new
// count intact and poison the old one to catch stale cell addresses.
void resumed_read(Word width, Word step, bool after_allocation) {
    const auto s = initial(false, width == 16 ? 254018 : 254019);
    const Reply reply = [=](State& state, Word target, unsigned n) {
        guest::Cpu c(state);
        const Word block = c.u32(member);
        const Word result = Stream{false, width}(state, target, n);
        if (block == step && target == (after_allocation ? allocation : read_member)) {
            const Word old = c.sp(), next = old - 0x200;
            const Word cell = step == 3 ? 0x3c : 0x40;
            state.memory.copy_in(next, state.memory.copy_out(old, 0x90));
            c.set(1, next);
            if (after_allocation) {
                state.memory.copy_in(output, state.memory.copy_out(object, 16));
                c.set(28, output);
                c.put32(old + cell, 0);
            } else c.put32(next + cell, 0);
        }
        if (target == close_member) c.set(1, stack - 0x90);
        return result;
    };
    const auto out = check_variants(*s, owner::read_records, reply);
    guest::Cpu c(*out);
    require(c.r(3) == after_allocation && c.u32(member + 8) == 1, "Read on a relocated frame");
    if (after_allocation) {
        const Word field = step == 3 ? 12 : 0;
        require(!c.u32(object + field) && c.u32(output + field) == (step == 3 ? groups : records),
                "Wrote a stale manager after allocation");
    } else require(c.u32(member) == step + 1, "Continued after changed element count");
}

void resumed_write() {
    auto s = initial(true);
    for (Word step : {1u, 3u, 4u}) {
        const Reply reply = [=](State& state, Word target, unsigned n) {
            guest::Cpu c(state);
            const auto result = Stream{true, 20}(state, target, n);
            if (target == write_member && c.u32(member) == step + 1) c.set(step == 3 ? 27 : 28, 0);
            return result;
        };
        suite.compare(*s, owner::write_records, {.reply = reply, .fault = true});
    }
    // Localization and formatting return to the same assertion, but the
    // caller's source and output registers may now point to new buffers.
    const Reply relocalized = [](State& state, Word target, unsigned n) {
        guest::Cpu c(state);
        if (target == language) {
            c.set(29, pool + 0x100);
            c.set(31, message + 0x100);
        }
        if (target == format) {
            require(c.r(3) == message + 0x100 && c.r(4) == pool + 0x155, "Stale format arguments");
            c.set(29, pool + 0x200);
            c.set(31, message + 0x200);
            return 1u;
        }
        if (target == dialog) {
            require(c.r(3) == pool + 0x262 && c.r(4) == message + 0x200, "Stale assertion buffers");
            return 0u;
        }
        return Stream{true, 20, 1}(state, target, n);
    };
    check_variants(*s, owner::write_records, relocalized);
    // The close argument has already been formed when the running
    // flag is cleared. A stack change at this write cannot retarget it.
    const auto move_stack = [](State& state, Effects& effects, Word at, unsigned) {
        if (at != running) return;
        effects.mutated = true;
        guest::Cpu(state).set(1, stack - 0x500);
    };
    const Reply close = [](State& state, Word target, unsigned n) {
        if (target == close_member) guest::Cpu(state).set(1, stack - 0x1a0);
        return Stream{true, 20, 1}(state, target, n);
    };
    suite.compare(*s, owner::write_records, {.reply = close, .on_write = move_stack});
}
} // namespace

void check_archive() {
    resumed_read(20, 1, true);
    resumed_read(20, 3, true);
    for (Word step : {1u, 3u, 4u}) resumed_read(20, step, false);
    resumed_read(16, 1, false);
    resumed_write();
    cases(true, 254019, 20);
    cases(false, 254019, 20);
    cases(false, -254018, 16);
    for (int version_number : {-254019, 254018, 300000, 0}) {
        auto s = initial(false, version_number);
        const Word width = version_number == 0 || version_number == 254018 ? 16 : 20;
        const auto out = check_variants(*s, owner::read_records, Stream{false, width});
        check_payload(*s, *out, false, width);
    }
}
} // namespace cm::checks::officials_manager
