#pragma once
#include "bindings.hpp"
#include "index.hpp"
#include "date_adapter.hpp"
#include "croatia_second_rules.hpp"
#include "inter_amer_cup_retirement.hpp"
#include "key_nation_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "setup_adapter.hpp"

namespace cm::aot::setup {
struct Creation : Call {
    using enum Row;
    const Row row;
    const Binding& binding;
    const engine::setup::Season& dates;
    const Word base;
    const Word count, list;
    Word text{}, message{}, title{}, detail{}, definitions{}, year{}, currentYear{};
    Word special{}, second{};
    int specialSlot{}, secondSlot{};
    bool nationalSecond{};

    Creation(State& s, Port* port, Row which)
        : Call(s, entries[unsigned(which)], port), row(which), binding(bindings[unsigned(row)]),
          dates(season(row)), base(c.r(3)), count(base + Calendar::competitions), list(base + Calendar::list) {}

    // These are addresses of live ID cells, not cached competition indices.
    void captureKeys() {
        switch (row) {
        case internationals:
            specialSlot = -0x6b00;
            break;
        case worldClubs:
            specialSlot = -0x6af8;
            break;
        case belgium:
            specialSlot = -0x68c8;
            break;
        case england:
            specialSlot = -0x6920;
            break;
        case france:
            specialSlot = -0x6880;
            break;
        case ireland:
            specialSlot = -0x69e8;
            secondSlot = -0x69e4;
            break;
        case italy:
            specialSlot = -0x68f0;
            break;
        case northernIreland:
            specialSlot = -0x6a58;
            secondSlot = -0x6a5c;
            break;
        case portugal:
            specialSlot = -0x688c;
            break;
        case spain:
            specialSlot = -0x6910;
            secondSlot = -0x690c;
            break;
        default:
            break;
        }
        if (specialSlot)
            special = keep(secondSlot ? 25 : (row == england || row == italy ? 30 : 26), c.toc(specialSlot));
        if (secondSlot) second = keep(26, c.toc(secondSlot));
    }

    bool begin(Word frame) {
        unsigned owner = 25;
        if (row == worldCup || row == southAmerica)
            owner = 29;
        else if (row == brazil)
            owner = 31;
        else if (row == england || row == italy)
            owner = 28;
        else if (row == oceania)
            owner = 30;
        else if (row == australia)
            owner = 26;
        else if (row == ireland || row == northernIreland || row == spain)
            owner = 23;
        else if (row == internationals || row == worldClubs || row == belgium || row == france ||
                 row == portugal || row == russia || row == sweden)
            owner = 24;
        keep(owner, base);
        record(base);
        captureKeys();
        const bool indirect = row == oceania || row == australia;
        if (!indirect)
            definitions = keep(owner == 28 || owner == 29 ? 31 : row == brazil ? 29 : 27, c.toc(-0x7bbc));
        const unsigned buffers = owner == 28 ? 24 : owner == 29 || owner == 31 ? 25 : row == oceania ? 26 : 28;
        detail = keep(buffers, c.toc(-0x79e0));
        title = keep(buffers + 1, c.toc(-0x79dc));
        message = keep(buffers + 2, c.toc(-0x7ba8));
        text = keep(buffers + 3, c.toc(-0x4e18));
        push(frame);
        if (base) return true;
        const Word shift = row == brazil ? 8 : 0;
        const Word split =
            entries[unsigned(row)] + (indirect ? 0x40 : 0x44) + (specialSlot ? 4 : 0) + (secondSlot ? 4 : 0);
        compat::source_alert(*this, text, message, {binding.nullLine, 0x70 + shift, 0x48 + shift, split},
                             {13, 23, 36});
        stop();
        return false;
    }
    void allocationAlert() {
        auto& s = c.s;
        const Word back = binding.listAllocated;
        const Word path = c.sp() + (row == brazil ? 0x58 : 0x50), ext = path - 16;
        c.set({{3, text + 13}, {4, 0}, {5, 0}, {6, path}, {7, ext}});
        owned<try_modern_assertion>(0x10739890, back + 0x28);
        external(0x10768810, back + 0x2c);
        c.set({{5, c.r(3)},
               {3, message},
               {4, text + 0x125e},
               {6, path},
               {7, ext},
               {9, text + binding.allocationText},
               {8, binding.allocationLine}});
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back + 0x4c, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        c.set({{3, title}, {4, text + 0x1e51}});
        owned<try_modern_localization_format>(0x10727890, back + 0x58);
        c.set({{3, detail}, {5, message}, {4, text + 0x1e69}});
        owned<try_modern_localization_format>(0x10727890, back + 0x68);
        c.set({{3, title}, {4, detail}, {5, 0}});
        external(0x10769b60, back + 0x78);
    }

    // The original writes weekday first for domestic dates. The region
    // constructors instead write the day, year, month and weekday in order.
    void window(Word at, const engine::key_nation::Boundary& spec, Word source, bool domestic) {
        if (domestic) c.put16(at + 6, spec.weekday);
        c.put16(at, spec.day);
        if (domestic) c.put8(at + 2, Word(spec.month));
        c.put16(at + 4, spec.year(c.u16(source)));
        if (!domestic) {
            c.put8(at + 2, Word(spec.month));
            c.put16(at + 6, spec.weekday);
        }
    }
    static constexpr Word opening = Calendar::first + 8, closing = Calendar::last + 8;
    bool internationalDates() {
        const Word source = c.toc(key_nation::slot::date) + 2;
        const unsigned reg = row == worldCup || row == southAmerica       ? 30
                             : row == oceania                             ? 31
                             : row == internationals || row == worldClubs ? 25
                                                                          : 26;
        if (row != northAmerica) keep(reg, source);
        window(base + opening, dates.opening, source, false);
        window(base + closing, dates.closing, source, false);
        if (row <= internationals) c.set({{5, 5}, {6, 6}, {7, 1}});
        if (row == worldClubs) c.set(5, 1);
        if (row == northAmerica)
            year = keep(reg, c.u16(c.toc(-0x7a9c) + 2));
        else
            currentYear = source;
        if (row < europe) return true;
        if (row == northAmerica)
            c.set({{4, 5}, {5, 6}, {6, 1}, {7, source}});
        else if (row == europe)
            c.set({{4, Word(-1)}, {5, 5}, {6, c.u16(base + opening + 4)}});
        else
            c.set({{4, 6}, {5, 1}});
        c.set(3, c.u32(base + Calendar::region));
        owned<try_modern_key_nation>(0x101926b0, binding.listAllocated - (row == southAmerica ? 28 : 32));
        const auto active = std::int8_t(c.r(3));
        record(Word(active));
        return active != 0;
    }

    // Keep unused argument registers live. Several of the allocation and
    // diagnostic services preserve them in their own frames.
    void allocationArguments(Word y, Word source) {
        switch (row) {
        case argentina:
            c.set({{5, 6}, {6, y}, {7, source}});
            break;
        case australia:
        case belgium:
        case japan:
        case poland:
            c.set({{5, y}, {6, 5}, {7, source}});
            break;
        case brazil:
            c.set({{5, 14}, {6, 0}, {7, 6}});
            break;
        case croatia:
        case greece:
        case turkey:
        case wales:
            c.set({{5, Word(dates.closing.month)},
                   {6, Word(dates.opening.month)},
                   {7, Word(dates.opening.weekday)},
                   {8, source}});
            break;
        case denmark:
        case france:
        case ireland:
            c.set({{5, dates.closing.day}, {6, y}, {7, Word(dates.opening.weekday)}, {8, source}});
            break;
        case england:
            c.set({{5, 10}, {6, 5}, {7, source}});
            break;
        case finland:
            c.set({{5, 12}, {6, 6}, {7, y}, {8, 3}, {9, source}});
            break;
        case germany:
        case italy:
        case spain:
            c.set({{5, row == spain ? 8u : Word(dates.opening.weekday)}, {6, source}});
            break;
        case netherlands:
        case northernIreland:
        case portugal:
            c.set({{5, 7}, {6, Word(dates.opening.weekday)}, {7, source}});
            break;
        case norway:
            c.set({{5, 31}, {6, y}, {7, 3}, {8, 6}, {9, source}});
            break;
        case russia:
            c.set({{5, y}, {6, 12}, {7, 6}, {8, y}, {9, source}});
            break;
        case scotland:
            c.set({{5, y}, {6, 7}, {7, 5}, {8, source}});
            break;
        case sweden:
            c.set({{5, y}, {6, 3}, {7, 6}, {8, source}});
            break;
        case usa:
            c.set({{5, 6}, {6, y}, {7, 2}, {8, source}});
            break;
        default:
            break;
        }
    }
    void domesticDates() {
        Word source;
        if (row == brazil) {
            c.set({{4, c.toc(-0x7a9c)}, {3, c.sp() + 56}, {5, 4}});
            owned<try_modern_date>(0x10717a10, 0x10350718);
            source = c.sp() + 58;
        } else {
            const bool alternate =
                row == finland || row == norway || row == japan || row == usa || row == russia || row == sweden;
            source = c.toc(alternate ? -0x7a9c : key_nation::slot::date) + 2;
        }
        window(base + opening, dates.opening, source, true);
        const Word endSource = row == finland || row == norway ? c.toc(key_nation::slot::date) + 2 : source;
        window(base + closing, dates.closing, endSource, true);
        const unsigned reg = row == ireland || row == northernIreland || row == spain ? 24
                             : row == belgium || row == france || row == portugal     ? 25
                             : row == australia                                       ? 27
                             : row == england || row == italy                         ? 29
                             : row == brazil                                          ? 30
                                                                                      : 26;
        year = keep(reg, c.u16(source));
        if (row == russia || row == sweden) currentYear = keep(25, c.u16(c.toc(key_nation::slot::date) + 2));
        allocationArguments(c.u16(base + opening + 4), source);
    }
    bool expanded() {
        const auto nation = keep(3, c.u32(base));
        const Word flag = c.u8(nation + 0x120) & 4;
        record(flag);
        return flag != 0;
    }
    bool optional() {
        const auto configured = c.u32(special);
        // Both the count and the publication test use the same creation
        // policy. Loading an existing career keeps the archived cup.
        const auto id = std::int32_t(row == worldClubs ? inter_amer_cup_creation_id(c.s, configured) : configured);
        c.compare(0, id, -1);
        return id != -1;
    }
    bool allocateList() {
        Word size = dates.competitions;
        if (row == worldClubs && !optional()) --size;
        if (dates.extended && expanded()) size = dates.extended;
        nationalSecond = row == croatia && croatia_second::uses_single_table(c.s, std::int16_t(year));
        c.put32(count, nationalSecond ? 3 : size);
        Word n = c.u32(count);
        if (row == england) {
            // The published count stays at ten until the additional cup
            // actually exists. Only the allocation gets the extra slot.
            c.set(0, n);
            reserve_cm0001_conference_cup_slot(c.s);
            n = c.r(0);
        }
        if (row == southAmerica)
            c.set({{3, 4}, {4, n}});
        else
            c.set({{3, 4 * n}, {4, 1}});
        heap<0x10775200>(binding.listAllocated);
        c.put32(list, c.r(3));
        const Word table = c.u32(list);
        c.compare_logical(0, table, 0);
        if (!table) allocationAlert();
        return table != 0;
    }
};
} // namespace cm::aot::setup
