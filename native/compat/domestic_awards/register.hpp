#pragma once
#include "catalogue.hpp"

namespace cm::aot::domestic_awards {
template<unsigned First, const RegistrationFrame& frame, const auto& awards>
inline void standard(State& s, Port* port) {
    Registration book(s, frame, port);
    book.begin<First>(std::size(awards));
    if (book.allocate(std::size(awards))) book.append(awards, 0);
    book.end<First>();
}

inline void registerArgentina(State& s, Port* port) { standard<26, argentinaFrame, argentinaAwards>(s, port); }
inline void registerBelgium(State& s, Port* port) { standard<23, belgiumFrame, belgiumAwards>(s, port); }
inline void registerBrazil(State& s, Port* port) { standard<13, brazilFrame, brazilAwards>(s, port); }
inline void registerDenmark(State& s, Port* port) { standard<23, denmarkFrame, denmarkAwards>(s, port); }
inline void registerFrance(State& s, Port* port) { standard<23, franceFrame, franceAwards>(s, port); }
inline void registerGermany(State& s, Port* port) { standard<22, germanyFrame, germanyAwards>(s, port); }
inline void registerHolland(State& s, Port* port) { standard<24, hollandFrame, hollandAwards>(s, port); }
inline void registerJapan(State& s, Port* port) { standard<24, japanFrame, japanAwards>(s, port); }
inline void registerPortugal(State& s, Port* port) { standard<24, portugalFrame, portugalAwards>(s, port); }
inline void registerScotland(State& s, Port* port) { standard<20, scotlandFrame, scotlandAwards>(s, port); }
inline void registerSpain(State& s, Port* port) { standard<24, spainFrame, spainAwards>(s, port); }
inline void registerSweden(State& s, Port* port) { standard<25, swedenFrame, swedenAwards>(s, port); }
inline void registerUsa(State& s, Port* port) { standard<24, usaFrame, usaAwards>(s, port); }
inline void registerAustralia(State& s, Port* port) { standard<23, australiaFrame, australiaAwards>(s, port); }
inline void registerFinland(State& s, Port* port) { standard<23, finlandFrame, finlandAwards>(s, port); }
inline void registerGreece(State& s, Port* port) { standard<24, greeceFrame, greeceAwards>(s, port); }
inline void registerIreland(State& s, Port* port) { standard<22, irelandFrame, irelandAwards>(s, port); }
inline void registerNorthernIreland(State& s, Port* port) { standard<22, northernIrelandFrame, northernIrelandAwards>(s, port); }
inline void registerOldFinland(State& s, Port* port) { standard<23, oldFinlandFrame, oldFinlandAwards>(s, port); }
inline void registerOldFrance(State& s, Port* port) { standard<24, oldFranceFrame, oldFranceAwards>(s, port); }
inline void registerOldIreland(State& s, Port* port) { standard<22, oldIrelandFrame, oldIrelandAwards>(s, port); }
inline void registerPoland(State& s, Port* port) { standard<22, polandFrame, polandAwards>(s, port); }
inline void registerRussia(State& s, Port* port) { standard<23, russiaFrame, russiaAwards>(s, port); }
inline void registerTurkey(State& s, Port* port) { standard<24, turkeyFrame, turkeyAwards>(s, port); }
inline void registerWales(State& s, Port* port) { standard<23, walesFrame, walesAwards>(s, port); }


// Recheck the lower-division selection after constructing the regular
// awards. The nation and the bit can both change in nested calls.
// Under the single-table rules the A prizes use the national league.
// The regional B allocation is suppressed only after storing prize six.
inline void registerCroatia(State& s, Port* port) {
    Registration book(s, croatiaFrame, port);
    auto& c = book.c;
    book.save<23>();
    book.load(0);
    c.set(25, c.r(3));
    if (nationalCroatianSecond(c)) c.set(30, c.toc(croatia_second::national_division_slot));
    else book.load(1);
    c.set(26, c.r(4));
    book.load(2);
    c.set(27, 0);
    book.load(3);
    book.load(4);
    book.save_link();
    const Word count = nationalCroatianSecond(c) ? 6 : 9;
    c.set(0, count);
    book.allocate_frame(croatiaFrame.bytes);
    if (book.allocate(count)) {
        for (unsigned i = 0; i < std::size(croatiaAwards); ++i) {
            if (i == 6 && nationalCroatianSecond(c)) break;
            book.appendOne(croatiaAwards, i, 0, true);
        }
    }
    book.end<23>();
}

inline void registerEngland(State& s, Port* port) {
    Registration book(s, englandFrame, port);
    book.begin<19, Registration::Layout::english>();
    auto& c = book.cpu;
    c.set(3, c.u32(book.group().nation()));
    c.set(27, c.u16(c.r(5) + 2));
    c.set(0, c.u8(c.r(3) + 0x120));
    c.set(3, c.r(27) + 1);
    c.set(28, c.u32(book.group().id()));
    c.set(0, c.r(0) & 4);
    book.record(c.r(0));
    c.set(26, c.r(3) & 0xffff);
    c.set(0, c.r(0) ? 32 : 26);
    c.put16(book.group().count(), c.r(0));
    if (book.allocateArray()) {
        const std::span list{englandAwards};
        book.append(list.first(26), 0, false);
        if (book.expanded()) book.append(list.subspan(26), 26);
    }
    book.end<19>();
}

inline bool older(Registration& book, Word versionCell, Word threshold, Word back) {
    auto& c = book.cpu;
    c.set(3, c.u32(versionCell));
    book.owned<try_modern_stdlib_core>(0x10775550, back);
    c.set({{4, 0x40000}, {0, threshold}});
    c.compare(0, Int(c.r(3)), Int(threshold));
    return Int(c.r(3)) < Int(threshold);
}

inline void registerItaly(State& s, Port* port) {
    Registration book(s, italyFrame, port);
    book.begin<18, Registration::Layout::italian>();
    auto& c = book.cpu;
    c.set(3, c.u32(book.group().nation()));
    c.set(29, c.u32(book.group().id()));
    c.set(0, c.u8(c.r(3) + 0x120) & 4);
    book.record(c.r(0));
    c.set(0, c.r(0) ? 40 : 25);
    c.put16(book.group().count(), c.r(0));
    if (book.allocateArray()) {
        c.set(3, c.toc(-0x7b74));
        if (older(book, c.r(3), 0x3e007, 0x10440e1c)) c.set(27, 0);
        const std::span list{italyAwards};
        book.append(list.first(25), 0, false);
        if (book.expanded()) book.append(list.subspan(25), 25);
    }
    book.end<18>();
}

// Norway reads and destroys the two old annual records for each
// division before installing a fresh pair of monthly awards. The
// temporary objects still advance the internal award number.
inline void norwegianDivision(Registration& book, unsigned start, std::span<const AwardSpec> list, Word back,
                              Word firstDelete, Word secondDelete, bool last) {
    auto& c = book.cpu;
    bool convert = older(book, c.r(23), 0x3e009, back);
    if (convert) {
        c.compare_logical(0, c.r(27), 0);
        convert = c.r(27);
    }
    if (convert) {
        for (unsigned i = 0; i < 2; ++i) {
            book.create(list[i], 17, false, false);
            c.compare_logical(0, c.r(17), 0);
            if (c.r(17)) {
                c.set({{3, c.r(17)}, {4, 1}});
                c.set(12, c.u32(c.r(17)));
                c.set(12, c.u32(c.r(12) + 8));
                book.external(0x10781320, i ? secondDelete : firstDelete);
                c.set(2, c.u32(c.sp() + 20));
            }
        }
    }
    book.append(list.subspan(convert ? 2 : 4, 2), start, last);
}
inline void registerNorway(State& s, Port* port) {
    Registration book(s, norwayFrame, port);
    book.begin<17, Registration::Layout::norwegian>(11);
    auto& c = book.cpu;
    if (book.allocate(11)) {
        if (older(book, c.r(23), 0x3e007, 0x10446fc4)) c.set(27, 0);
        const std::span list{norwayAwards};
        book.append(list.first(6), 0, false);
        norwegianDivision(book, 6, list.subspan(6), 0x104471e8, 0x10447268, 0x104472d4, false);
        book.append(list.subspan(12, 1), 8, false);
        norwegianDivision(book, 9, list.subspan(13), 0x10447498, 0x10447518, 0x10447584, true);
    }
    book.end<17>();
}
} // namespace cm::aot::domestic_awards
