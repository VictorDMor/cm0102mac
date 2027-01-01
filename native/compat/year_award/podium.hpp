#pragma once
#include "archive.hpp"
#include "staff_records_adapter.hpp"
#include "award_base_adapter.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::year_award {
struct Medal {
    Word rank, personRegister, clubRegister, adjusted, recorded;
    Word offset() const { return 16 + (rank - 1) * 24; }
};
constexpr Medal gold{1, 24, 25, 0x1044d03c, 0x1044d05c}, silver{2, 25, 24, 0x1044d108, 0x1044d128},
                bronze{3, 31, 25, 0x1044d1d4, 0x1044d1f4};

struct Podium : Call {
    using Call::Call;
    Cpu& c = cpu;
    const Word object = c.r(3), result = c.r(4);

    // Second and third place receive 75% and 50% of each signed
    // adjustment, truncated toward zero. Keep the conversion slots,
    // intermediate doubles and exception order for both calls.
    void scaled(Word person, Word club, bool second) {
        const auto sp = c.sp();
        const Word first = sp + (second ? 0x50 : 0x38), next = sp + (second ? 0x40 : 0x48);
        const Word out = sp + (second ? 0x48 : 0x40), last = sp + (second ? 0x38 : 0x50);
        const Word home = Word(c.i16(object + 0x18)) ^ 0x80000000u;
        const Word world = Word(c.i16(object + 0x1a)) ^ 0x80000000u;
        c.set({{5, 0x43300000}, {3, person}, {4, home}});
        c.put32(first, c.r(5));
        c.set(0, world);
        c.set_f(2, c.f64(c.r(28) + 16));
        c.put32(first + 4, home);
        c.set(4, club);
        c.set_f(3, c.f64(c.r(28) + (second ? 0 : 8)));
        c.set_f(0, c.f64(first));
        c.put32(next + 4, world);
        guest::Fpu fp(c);
        c.set_f(1, fp.fsub(c.f(0), c.f(2)));
        c.set(7, c.u8(object + 0x1c));
        c.put32(next, c.r(5));
        c.set_f(0, c.f64(next));
        c.set_f(1, fp.fmul(c.f(3), c.f(1)));
        c.set_f(0, fp.fsub(c.f(0), c.f(2)));
        const auto value = fp.fctiwz(1, c.f(1));
        c.set_f(0, fp.fmul(c.f(3), c.f(0)));
        c.put64(out, value);
        const auto other = fp.fctiwz(0, c.f(0));
        c.set(5, c.u32(out + 4));
        c.put64(last, other);
        c.set(6, c.u32(last + 4));
    }

    void award(Medal place) {
        const auto row = result + place.offset();
        const auto key = c.u32(row);
        c.set(3, key);
        c.compare(0, Int(key), -1);
        if (Int(key) < 0) return;
        const auto team = c.u32(row + 8);
        c.set({{0, team}, {3, key * 112}});
        c.set(4, c.u32(c.r(31)));
        c.compare(0, Int(team), -1);
        const auto person = c.r(4) + c.r(3);
        c.set(place.personRegister, person);
        Word club = 0;
        if (Int(team) >= 0) {
            c.set(0, team * 584);
            c.set(3, c.u32(c.r(30)));
            club = c.r(3) + c.r(0);
        }
        c.set(place.clubRegister, club);
        c.compare_logical(0, person, 0);
        if (person) {
            if (place.rank == 1) {
                c.set({{5, Word(c.i16(object + 0x18))}, {3, person}, {6, Word(c.i16(object + 0x1a))},
                       {4, club}, {7, c.u8(object + 0x1c)}});
            } else scaled(person, club, place.rank == 2);
            owned<try_modern_award_base>(0x10435c50, place.adjusted);
        }
        c.set({{3, c.u32(c.r(29))}, {4, person}, {6, c.u32(object + 8)}, {5, club},
               {7, c.u16(result)}, {9, place.rank}, {8, c.u8(object + 0x20)}});
        owned<try_modern_staff_records>(0x10384950, place.recorded);
    }

    void run() {
        save<24>();
        c.set({{26, object}, {24, c.r(5)}});
        c.set({{7, c.toc(-0x7bb4)}, {27, result}, {28, c.toc(-0x49ec)}, {5, object + Award::head},
               {29, c.toc(-0x7b48)}, {6, object + Award::tail}, {30, c.toc(-0x7be8)}, {31, c.toc(-0x7be0)}});
        push(0x80);
        c.set(3, c.u32(c.r(7)));
        owned<try_modern_award_manager>(0x104370f0, 0x1044cfd0);
        c.set(0, Word(std::int8_t(c.r(24))));
        record(c.r(0));
        if (c.r(0)) {
            c.set({{3, object}, {4, result}});
            owned<try_modern_year_award>(0x1044d250, 0x1044cfe4);
        }
        award(gold);
        award(silver);
        award(bronze);
        finish<24>(0x80, c.r(3));
    }
};

inline void registerResults(State& s, Port* port) { Podium(s, 0x1044cf90, port).run(); }
} // namespace cm::aot::year_award
