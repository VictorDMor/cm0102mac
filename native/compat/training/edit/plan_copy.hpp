#pragma once
#include "record.hpp"
#include "forward_copy_adapter.hpp"

namespace cm::aot::training::edit {

// During construction the saved session pointer is live, including between
// adjacent field writes. The other two copies have a fixed destination.
struct DraftCell {
    guest::Cpu& c;
    Word location() const { return c.sp() + 0x68; }
    Word reload(unsigned reg) const {
        const auto value = c.u32(location());
        c.set(reg, value);
        return value;
    }
};

struct PlanCopy {
    using Record = ScheduleRecord;
    static constexpr Word levels_size = Record::name - Record::levels;
    static constexpr Word name_size = Record::type - Record::name;
    static constexpr Word filename_size = 101;
    Call& call;
    Record source;

    void arguments(Word base, Word field, Word length) const {
        call.cpu.set({{3, base + field}, {4, source.address + field}, {5, length}});
    }
    void copy_bytes(Word back) const { call.owned<try_modern_forward_copy>(0x10771110, back); }

    // A schedule assignment has three byte ranges separated by scalar
    // fields. It skips the padding inside the detail record, the two
    // bytes after the filename and the final two bytes of the schedule.
    template <bool Opening> void metadata(Word base, Word back) const {
        auto& c = call.cpu;
        const DraftCell cell{c};
        const auto type = source.preset(c);
        if constexpr (Opening) {
            c.set({{4, type}, {0, base + Record::type}});
            const auto dest = cell.reload(3) + base;
            c.set({{5, base + Record::positions}, {11, base + Record::detail}, {10, base + Record::detail + 4}});
            c.put8(dest + Record::type, type);
            c.set({{9, base + Record::detail + 5}, {8, base + Record::detail + 8}, {7, base + Record::detail + 12}});
        } else {
            c.set(0, type);
            arguments(base, Record::filename, filename_size);
            c.put8(base + Record::type, type);
        }

        const auto request = source.request(c);
        if constexpr (Opening) {
            c.set({{27, Word(request)}, {6, base + Record::header}});
            const auto dest = cell.reload(12) + base;
            c.set({{0, base + Record::version}, {3, base + Record::filename}, {4, source.address + Record::filename}});
            c.put16(dest + Record::positions, request);
            c.set(5, filename_size);
        } else {
            c.set(0, Word(request));
            c.put16(base + Record::positions, request);
        }

        // The constructor pipelines each value and its reloaded base in
        // adjacent registers. Keep the partial state at a failed load/store.
        const auto target = [&](Word offset, Word value, unsigned reg, unsigned ptr) {
            c.set(Opening ? reg : 0, value);
            if constexpr (Opening) return cell.reload(ptr) + base + offset;
            return base + offset;
        };
        const auto word = [&](Word offset, unsigned reg, unsigned ptr) {
            const auto value = c.u32(source.address + offset);
            c.put32(target(offset, value, reg, ptr), value);
        };
        const auto byte = [&](Word offset, unsigned reg, unsigned ptr) {
            const auto value = c.u8(source.address + offset);
            c.put8(target(offset, value, reg, ptr), value);
        };
        word(Record::detail, 27, 12);
        byte(Record::detail + 4, 12, 11);
        byte(Record::detail + 5, 11, 10);
        word(Record::detail + 8, 10, 9);
        word(Record::detail + 12, 9, 8);
        word(Record::header, 8, 7);
        byte(Record::version, 7, 6);
        if constexpr (Opening) {
            const auto dest = cell.reload(0);
            c.set(3, dest + base + Record::filename);
        }
        copy_bytes(back);
    }

    void load(unsigned i) const {
        auto& c = call.cpu;
        const DraftCell cell{c};
        const auto base = Session::plans + Record::size * i;
        const auto dest = cell.reload(5);
        const auto index = source.index(c);
        c.set({{6, index}, {0, base}, {3, base + Record::levels}, {4, source.address + Record::levels}});
        c.put32(dest + base, index);
        c.set(5, levels_size);
        c.set(3, cell.reload(0) + base + Record::levels);
        copy_bytes(0x103cf6a0);
        arguments(cell.reload(0) + base, Record::name, name_size);
        copy_bytes(0x103cf6b8);
        metadata<true>(base, 0x103cf760);

        c.set(7, c.u8(source.address + Record::saved));
        c.set(3, i);
        const auto current = cell.reload(6);
        c.set({{4, base + Record::saved}, {5, base + Record::named}, {0, Session::changed + i}});
        c.put8(current + base + Record::saved, c.r(7));
        c.set({{4, 0}, {29, Record::size * (i + 1)}, {28, i + 1}});
        c.set(6, c.u8(source.address + Record::named));
        c.put8(cell.reload(3) + base + Record::named, c.r(6));
        c.put8(cell.reload(3) + Session::changed + i, 0);
    }

    template <bool Applying> void store(Record dest, unsigned i = 0) const {
        auto& c = call.cpu;
        const auto index = source.index(c);
        c.set(0, index);
        if constexpr (Applying) {
            arguments(dest.address, Record::levels, levels_size);
            c.put32(dest.address, index);
        } else {
            c.set({{3, Word(std::int8_t(c.r(3))) * Record::size}, {30, dest.address}});
            c.put32(dest.address, index);
            c.set(3, dest.address + Record::levels);
        }
        copy_bytes(Applying ? 0x103cf8ec : 0x103cfaec);
        arguments(dest.address, Record::name, name_size);
        copy_bytes(Applying ? 0x103cf8fc : 0x103cfafc);
        metadata<false>(dest.address, Applying ? 0x103cf954 : 0x103cfb54);
        c.set(0, c.u8(source.address + Record::saved));
        if constexpr (Applying)
            c.set({{27, Record::size * (i + 1)}, {30, i + 1}});
        else
            c.set(4, 1);
        c.put8(dest.address + Record::saved, c.r(0));
        c.set(0, c.u8(source.address + Record::named));
        c.put8(dest.address + Record::named, c.r(0));
    }
};
static_assert(ScheduleRecord::filename + PlanCopy::filename_size + 2 == ScheduleRecord::saved);

inline void replace(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103cfaa0, services);
    auto& c = call.cpu;
    const Session draft{c.r(3)};
    const PlanCopy copy{call, ScheduleRecord{c.r(4)}};
    call.save<32>();
    call.spill(31);
    c.set({{31, draft.address}, {5, PlanCopy::levels_size}});
    call.spill(30);
    call.spill(29);
    c.set({{29, copy.source.address}, {4, copy.source.address + ScheduleRecord::levels}});
    call.push(0x50);

    const auto choice = draft.selection(c);
    c.set(3, std::uint8_t(choice));
    copy.store<false>(draft.plan(choice));
    const auto changed = Word(draft.selection(c));
    c.set({{0, changed}, {3, draft.address + changed}});
    c.put8(draft.address + changed + Session::changed, 1);
    c.put8(draft.address + Session::unsaved, 1);
    call.restore<29>(0x50, draft.address + changed);
}
} // namespace cm::aot::training::edit
