#pragma once
#include "constructor.hpp"
#include "allocator_adapter.hpp"
#include "month_award_adapter.hpp"
#include "team_award_adapter.hpp"
#include "year_award_adapter.hpp"
#include <span>

namespace cm::aot::domestic_awards {
enum class Prize : Word { team = 0x2a8, annual = 0x30, monthly = 0xb4 };
enum class Archive { normal, versioned, fresh };

// One row per award in its country's registration order. The two
// return addresses distinguish an allocation from a constructor call.
// The competition and title cells hold database indices, including zero.
struct AwardSpec {
    Word allocation, construction;
    Prize type;
    Int title, competition;
    Word localWeight, worldWeight, mode;
    Word option; // team shape, annual subtype or last calendar month
    Word flag;
    Archive archive = Archive::normal;
};

struct SavedCell {
    unsigned reg;
    Int slot;
};

// The compiler keeps selected table addresses live for a whole group.
// Only those addresses are retained. The IDs themselves can change
// between consecutive awards, including between two in the same league.
struct RegistrationFrame {
    Word entry, bytes;
    unsigned receiver, file, groupId, ordinal, year, message, source;
    Word arrayReturn, errorLine, format, path;
    std::array<SavedCell, 17> cells;
    unsigned nextYear = 0; // zero when both ends of a season use the same year
};

struct Registration : Call {
    const RegistrationFrame& abi;
    guest::Cpu& c = cpu;
    Registration(State& s, const RegistrationFrame& frame, Port* port) : Call(s, frame.entry, port), abi(frame) {}
    Group group() const { return {c.r(abi.receiver)}; }

    // Save the incoming owner and stream at their positions among the
    // TOC loads. These also define what remains visible on a bad cell.
    void load(unsigned index) {
        const auto [reg, slot] = abi.cells[index];
        if (reg) c.set(reg, c.toc(slot));
    }

    enum class Layout { regular, english, italian, norwegian };
    template<unsigned First, Layout layout = Layout::regular> void begin(Word count = 0) {
        save<First>();
        if constexpr (layout == Layout::italian || layout == Layout::norwegian) c.set(abi.file, c.r(4));
        if constexpr (layout == Layout::english || layout == Layout::italian) c.set(abi.receiver, c.r(3));
        load(0);
        if constexpr (layout == Layout::regular) c.set(abi.receiver, c.r(3));
        if constexpr (layout == Layout::italian) c.set(27, c.r(abi.file));
        load(1);
        if constexpr (layout == Layout::regular || layout == Layout::english) c.set(abi.file, c.r(4));
        if constexpr (layout == Layout::italian) c.set(abi.ordinal, 0);
        if constexpr (layout == Layout::norwegian) c.set(abi.receiver, c.r(3));
        load(2);
        if constexpr (layout == Layout::norwegian) {
            c.set(27, c.r(abi.file));
            load(3);
        }
        if constexpr (layout != Layout::italian) c.set(abi.ordinal, 0);
        for (unsigned i = layout == Layout::norwegian ? 4 : 3; i < abi.cells.size() && abi.cells[i].reg; ++i)
            load(i);
        save_link();
        if (count) c.set(0, count);
        allocate_frame(abi.bytes);
    }
    template<unsigned First> void end() { finish<First>(abi.bytes, c.r(3)); }

    bool expanded() {
        c.set(3, c.u32(group().nation()));
        c.set(0, c.u8(c.r(3) + 0x120) & 4);
        record(c.r(0));
        return c.r(0);
    }

    bool allocate(Word count) {
        c.set(0, count);
        c.set(abi.groupId, c.u32(group().id()));
        if (abi.year) c.set(abi.year, c.u16(c.r(5) + 2));
        c.put16(group().count(), count);
        if (abi.nextYear) c.set(abi.nextYear, (c.r(abi.year) + 1) & 0xffff);
        return allocateArray();
    }

    bool allocateArray() {
        c.set(0, Word(c.i16(group().count())));
        c.set(3, c.r(0) * 4);
        service<0x10775130, try_modern_allocator, allocator_entries>(
            abi.arrayReturn, c.s.allocator_original, c.s.allocator_entry_original,
            c.s.allocator_original_resume, c.s.allocator_observer);
        c.put32(group().awards(), c.r(3));
        c.set(0, c.u32(group().awards()));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return true;
        compat::source_alert(*this, c.r(abi.source), c.r(abi.message),
                             {abi.errorLine, abi.path, abi.path - 8, abi.arrayReturn + 0x28},
                             {0, abi.format, abi.format + 13});
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
        return false;
    }

    // The stack holds different trailing parameters for each constructor.
    // Resolve the title and competition in the same order as those stores.
    unsigned savedRegister(Int slot) const {
        for (auto cell : abi.cells) {
            if (!cell.reg) break;
            if (cell.slot == slot) return cell.reg;
        }
        return 0;
    }
    Word stream(Archive mode) const {
        if (mode == Archive::fresh) return 0;
        return c.r(mode == Archive::versioned ? 27 : abi.file);
    }
    void initialize(const AwardSpec& award, bool first, bool last) {
        const auto file = stream(award.archive);
        const auto sp = c.sp();
        const auto annual = award.type == Prize::annual;
        const auto early = annual && !award.flag && (first || last);
        const unsigned title = savedRegister(award.title);
        const unsigned competition = savedRegister(award.competition);
        if (early) c.set(6, c.toc(award.title));
        if (award.type == Prize::monthly) {
            c.put32(sp + 0x38, c.r(abi.year));
            // The second monthly constructor in a converted pair
            // passes its null stream via r6 before reading the title.
            if (award.archive == Archive::fresh && award.flag) c.set(6, 0);
            if (!title && (first || last)) c.set(6, c.toc(award.title));
            c.put32(sp + 0x3c, award.option);
            if (!title && !first && !last) c.set(6, c.toc(award.title));
            c.put32(sp + 0x40, c.r(abi.nextYear ? abi.nextYear : abi.year));
            c.put32(sp + 0x44, file);
            c.put32(sp + 0x48, award.flag);
        } else {
            c.put32(sp + 0x38, annual ? 0 : award.option);
            if (award.title && !early) c.set(6, c.toc(award.title));
            c.put32(sp + 0x3c, annual ? award.option : file);
            if (award.competition && !competition) c.set(9, c.toc(award.competition));
            c.put32(sp + 0x40, annual ? file : award.flag);
            if (annual) c.put32(sp + 0x44, award.flag);
        }
        const auto ordinal = first ? 0 : c.r(abi.ordinal);
        c.set({{0, award.flag}, {4, c.r(abi.groupId)}, {5, ordinal}, {7, award.localWeight}, {8, award.worldWeight},
               {10, award.mode}});
        if (!last) c.set(abi.ordinal, ordinal + 1);
        if (!award.competition) c.set(9, Word(-1));
        c.set(6, award.title ? c.u32(c.r(title ? title : 6)) : 0);
        if (award.competition) c.set(9, c.u32(c.r(competition ? competition : 9)));
        switch (award.type) {
        case Prize::annual: owned<try_modern_year_award>(0x1044cad0, award.construction); break;
        case Prize::team: owned<try_modern_team_award>(0x1044a5d0, award.construction); break;
        case Prize::monthly: owned<try_modern_month_award>(0x10442920, award.construction); break;
        }
    }

    void create(const AwardSpec& award, unsigned kept, bool first, bool last) {
        c.set(3, Word(award.type));
        owned<try_modern_cpp_object_storage>(0x10773520, award.allocation);
        c.set(kept, c.r(3));
        record(c.r(kept));
        if (c.r(kept)) initialize(award, first, last);
    }

    // A failed allocation still consumes its array position. Only a
    // successful construction advances the award's internal ordinal.
    void appendOne(std::span<const AwardSpec> specs, unsigned i, unsigned start, bool final) {
        const auto position = start + i;
        const bool tail = i + 1 == specs.size();
        const unsigned kept = holdingRegister(position);
        create(specs[i], kept, !position, final && tail);
        const auto array = c.u32(group().awards());
        if (tail) c.set(3, array);
        else c.set({{4, array}, {3, Word(specs[i + 1].type)}});
        c.put32(Group::slot(array, position), c.r(kept));
    }

    void append(std::span<const AwardSpec> specs, unsigned start, bool final = true) {
        for (unsigned i = 0; i < specs.size(); ++i) appendOne(specs, i, start, final);
    }

    unsigned holdingRegister(unsigned position) const {
        if (abi.entry == 0x1043a900 && position < 5) return 15;
        if (abi.entry == 0x10446ef0 && position < 5) return 18;
        if (abi.entry == 0x1044c210 && position) return 24;
        return abi.message;
    }
};
} // namespace cm::aot::domestic_awards
