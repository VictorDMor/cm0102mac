#pragma once
#include "calendar.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "croatia_super_cup.hpp"

namespace cm::aot::setup {
struct CompetitionList : Creation {
    using Creation::Creation;
    static constexpr unsigned definitionBytes = 0x6c;

    unsigned objectRegister(unsigned i) const {
        if (row == worldCup || row == southAmerica || row == brazil) return 25;
        if (row == oceania) return 26;
        if (row == spain && (i == 4 || i == 6)) return 26;
        if (row == england) return i < 3 ? 24 : 25;
        if (row == italy) return i < 3 || i == 4 || i == 5 ? 24 : 25;
        if (row == germany || row == portugal || row == sweden) return i ? 29 : 28;
        return 28;
    }
    unsigned destinationRegister(unsigned i) const {
        if (row == england && i >= 3) return 3;
        if (row == italy && (i == 3 || (i >= 6 && i < 10))) return 3;
        if ((row == germany || row == portugal) && i >= 1 && i <= 3) return 3;
        if (row == sweden && (i == 1 || i == 2)) return 3;
        if (row == spain && (i == 1 || i == 4 || i == 6)) return 3;
        if ((row == internationals && i >= 6) || (row == worldClubs && i >= 1)) return 3;
        if (i + 1 == dates.competitions) {
            if (row >= europe && row <= oceania) return 3;
            if (row == worldCup || row == argentina || row == australia || row == brazil || row == croatia ||
                row == denmark || row == finland || row == france || row == netherlands || row == japan ||
                row == norway || row == scotland || row == turkey || row == usa || row == wales)
                return 6;
        }
        return 4;
    }
    void construct(const Competition& spec, unsigned i) {
        const int key = nationalSecond && i == 1 ? croatia_second::national_division_slot : spec.id;
        const bool cached = key == specialSlot || key == secondSlot;
        const Word cell = cached ? (key == specialSlot ? special : second) : c.toc(key);
        Word yearArg = year, back = spec.allocated + 36;
        Word id, bank;
        if (row <= oceania && row != northAmerica) {
            const Word pointer = row == oceania ? c.toc(-0x7bbc) : definitions;
            if (cached || row == oceania) {
                id = c.u32(cell);
                yearArg = c.u16(currentYear);
                if (row == oceania) back += 8;
            } else {
                yearArg = keep(6, c.u16(currentYear));
                id = c.u32(cell);
                back += 4;
            }
            bank = c.u32(pointer);
        } else {
            if ((row == russia && i == 2) || (row == sweden && i == 3)) yearArg = currentYear;
            if (cached) {
                id = c.u32(cell);
                bank = c.u32(definitions);
                back -= 4;
            } else if (row == australia) {
                const Word pointer = keep(6, c.toc(-0x7bbc));
                id = c.u32(cell);
                bank = c.u32(pointer);
                back += 4;
            } else {
                bank = keep(6, c.u32(definitions));
                id = c.u32(cell);
            }
        }
        c.set({{4, Word(std::int16_t(yearArg))}, {5, bank + definitionBytes * id}});
        // The competition module owns its constructor and any nested calls.
        external(spec.constructor, back);
    }
    void append(unsigned i, Word slot) {
        auto& s = c.s;
        const auto& spec = binding.objects[i];
        c.set(3, spec.bytes);
        service<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            spec.allocated, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        const Word object = keep(objectRegister(i), c.r(3));
        record(object);
        if (object) construct(spec, i);
        const Word target = keep(destinationRegister(i), c.u32(list));
        // Some variants append cups after optional divisions using a
        // running slot. Keep that slot live at the next constructor call.
        if (row == england && i >= 3 && i < 9) keep(24, slot + 1);
        if (row == italy && (i == 3 || (i >= 6 && i < 10))) keep(24, slot + 1);
        if ((row == germany || row == portugal) && i >= 1 && i <= 3) keep(28, slot + 1);
        if (row == sweden && (i == 1 || i == 2)) keep(28, slot + 1);
        c.put32(target + slot * 4, object);
    }
    bool fullList() {
        const Word active = c.u32(count);
        c.compare(0, active, dates.extended);
        return active == dates.extended;
    }
    void populate() {
        Word slot = 0;
        const auto add = [&](unsigned i) { append(i, slot++); };
        const auto addRange = [&](unsigned first, unsigned end) {
            for (unsigned i = first; i < end; ++i)
                add(i);
        };
        switch (row) {
        case internationals:
            addRange(0, 7);
            if (optional())
                add(7);
            else
                c.put32(count, c.u32(count) - 1);
            break;
        case worldClubs:
            addRange(0, 2);
            if (optional()) add(2);
            break;
        case croatia:
            add(0);
            add(1);
            if (!nationalSecond) add(2);
            add(3);
            break;
        case england:
            addRange(0, 4);
            if (fullList()) add(4);
            addRange(5, 9);
            if (fullList()) add(9);
            break;
        case germany:
        case sweden:
        case portugal:
            addRange(0, 2);
            if (row == portugal ? expanded() : fullList()) add(2);
            addRange(3, dates.extended);
            break;
        case italy:
            addRange(0, 4);
            if (expanded()) addRange(4, 7);
            addRange(7, 11);
            break;
        case spain:
            addRange(0, 2);
            if (fullList())
                addRange(2, 5);
            else
                addRange(5, 7);
            break;
        default:
            addRange(0, dates.competitions);
        }
    }
    Word definition(Word cell) {
        const Word id = c.u32(cell);
        return keep(4, c.u32(definitions)) + id * definitionBytes;
    }
    void finalize() {
        const Word scratch = c.sp() + (row == brazil ? 64 : 56);
        c.set({{3, scratch},
               {4, dates.changeover.day},
               {5, Word(dates.changeover.month)},
               {6, nationalSecond ? 2000u : 2001u},
               {7, Word(-1)}});
        owned<try_modern_date>(0x107156f0, binding.dateCreated);
        const Word day = Word(c.i16(scratch));
        const bool fixed = row <= oceania || row == scotland;
        const Word reference = fixed ? (row == worldCup ? 1996 : 2001) : year;
        const Word mode = row == worldCup || row == internationals ? 2 : row == finland ? 0 : 1;
        if (fixed)
            c.set({{5, reference}, {4, mode}});
        else if (specialSlot || row == finland || row == poland || row == wales)
            c.set(4, day);
        else
            c.set({{5, day}, {4, mode}});
        c.put16(base + Calendar::changeover, day);
        c.put16(base + 0x1a, reference);
        c.put8(base + 0x1c, mode);
        if (specialSlot && !fixed)
            c.put32(base + 0x28, definition(special));
        else if (row != poland && row != wales)
            c.put32(base + 0x28, 0);
        if (row == ireland || row == northernIreland) c.put32(base + Calendar::primary, definition(second));
    }
    Word run(Word frame) {
        if (!begin(frame)) return 0;
        if (row <= oceania) {
            if (!internationalDates()) {
                c.put32(count, 0);
                c.put32(list, 0);
                finalize();
                return 1;
            }
        } else
            domesticDates();
        if (!allocateList()) return 0;
        populate();
        if (row == england && append_cm0001_conference_cup(c.s)) return 0;
        finalize();
        if (row == croatia) {
            c.set(3, 1);
            if (!croatia_super_cup::restore(c.s, base)) return 0;
        }
        return 1;
    }
};

template <Row R> void create(State& s, Port* port) {
    using enum Row;
    constexpr unsigned first = R == ireland || R == northernIreland || R == spain ? 23
                               : R == internationals || R == worldClubs || R == belgium || R == england ||
                                       R == france || R == italy || R == portugal || R == russia || R == sweden
                                   ? 24
                               : R == oceania || R == australia ? 26
                                                                : 25;
    constexpr Word frame = first == 23 || R == brazil ? 192 : 176;
    CompetitionList call(s, port, R);
    call.save<first>();
    call.finish<first>(frame, call.run(frame));
}
} // namespace cm::aot::setup
