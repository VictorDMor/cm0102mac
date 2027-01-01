#pragma once
#include "publication.hpp"
#include "compat/runtime/award_description.hpp"

namespace cm::aot::year_award {

// Names and affiliations come from the news item. The links are checked
// against the current database, which may have reassigned the staff IDs.
struct Description : compat::AwardDescription<27> {
    using AwardDescription::AwardDescription;
    Word season() const { return c.sp() + 0x58; }
    Word role() const { return c.sp() + 0x6c; }
    Word third() const { return c.sp() + 0x134; }
    Word second() const { return c.sp() + 0x1fc; }
    Word surname() const { return c.sp() + 0x2c4; }
    Word winner() const { return c.sp() + 0x38c; }
    Word key() const { return c.r(23); }
    Word team() const { return c.r(30); }
    Word variant() const { return c.r(19); }
    static Word signedByte(Word value) { return Word(std::int8_t(value)); }

    void prepare() {
        save<13>();
        const auto initial = c.toc(-0x49f0);
        c.set({{7, initial}, {20, item}, {31, object}, {15, result}, {4, initial - 4},
               {27, c.toc(-0x7bb8)}, {28, c.toc(-0x7be8)}, {29, c.toc(-0x49e8)}});
        save_link();
        c.set(0, 25);
        allocate_frame(0x4d0);
        c.put8(c.sp() + 0x4f7, detail);
        // The optional third name starts with a 200-byte default.
        // Read and write in pairs to preserve the guest's overlap order.
        c.set(5, third() - 4);
        c.s.wr<4>(guest::reg::ctr, 25);
        for (Word i = 0; i < 25; ++i) {
            c.set(3, c.u32(c.r(4) + 4));
            c.set(0, c.u32(c.r(4) + 8));
            c.set(4, c.r(4) + 8);
            c.put32(c.r(5) + 4, c.r(3));
            c.put32(c.r(5) + 8, c.r(0));
            c.set(5, c.r(5) + 8);
            c.s.wr<4>(guest::reg::ctr, 24 - i);
        }
    }

    void read() {
        const auto id = [&](unsigned reg, Word index, Word back) {
            c.set(0, field(index, back));
            c.set(reg, c.r(0));
        };
        const auto namePart = [&](Word at, Word index, Word back) {
            c.set(0, field(index, back));
            c.put32(c.sp() + at, c.r(0));
        };
        c.set(26, std::uint16_t(field(2, 0x1044d6f0)));
        id(25, 3, 0x1044d700);
        id(14, 4, 0x1044d714);
        id(24, 5, 0x1044d728);
        id(23, 6, 0x1044d73c);
        c.set(30, field(7, 0x1044d750));
        namePart(0x468, 8, 0x1044d760);
        namePart(0x460, 9, 0x1044d774);
        namePart(0x458, 10, 0x1044d788);
        id(22, 11, 0x1044d79c);
        c.put32(c.sp() + 0x46c, field(12, 0x1044d7b0));
        const auto type = field(13, 0x1044d7c0);
        c.set({{5, 0x420e9 - type}, {0, type != 0x420e9}, {17, type != 0x420e9}});
        namePart(0x464, 14, 0x1044d7e8);
        namePart(0x45c, 15, 0x1044d7fc);
        namePart(0x454, 16, 0x1044d810);
        id(21, 17, 0x1044d824);
        c.put32(c.sp() + 0x470, field(18, 0x1044d838));
        c.set(19, signedByte(field(19, 0x1044d848)));
        c.set(13, field(20, 0x1044d858));
        c.set(16, Word(std::int16_t(field(21, 0x1044d868))));
        c.set(20, field(22, 0x1044d878));
    }

    void name(Word at, Word id, Word mode, Word back) {
        c.set({{9, id}, {6, at}, {7, 200}, {8, mode}});
        owned<try_modern_database>(0x100cb590, back);
    }
    void winnerName(Word at, Word mode, Word back) {
        c.set({{3, c.r(25)}, {4, c.r(14)}, {5, c.r(24)}});
        name(at, key(), mode, back);
    }
    void runnerName(Word offset, Word id, Word at, Word back) {
        const auto base = c.sp() + offset;
        c.set({{3, c.u32(base)}, {4, c.u32(base - 8)}, {5, c.u32(base - 16)}});
        name(at, id, 1, back);
    }

    void labels() {
        c.compare(0, Int(c.r(13)), 0);
        if (!c.r(13) && !flag(c.r(17))) {
            c.set({{3, c.r(16)}, {4, role()}, {5, 200}, {6, 1}});
            owned<try_modern_database>(0x100d6300, 0x1044d8a0);
            c.set(18, c.r(3));
        }
        winnerName(winner(), 1, 0x1044d8c4);
        winnerName(surname(), 5, 0x1044d8e4);
        runnerName(0x468, c.r(22), second(), 0x1044d904);
        if (!flag(c.r(17))) {
            c.compare(0, Int(c.r(21)), -1);
            if (Int(c.r(21)) >= 0) runnerName(0x464, c.r(21), third(), 0x1044d934);
        }
    }

    void dateLabel() {
        const auto year = c.r(26);
        const auto span = c.u8(object + 0x20);
        c.set(4, span);
        const bool range = flag(span);
        if (range) {
            // The shifted product for the unsigned 16-bit year never
            // contributes a carry to the division by 100.
            c.s.wr<1>(guest::reg::xer_ca, 0);
            c.set({{0, year - year % 100}, {5, year - signedByte(span)}, {6, year % 100}});
        } else c.set(5, year);
        c.set({{3, season()}, {4, pattern(range ? 0x2c3 : 0x2cb)}});
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            range ? 0x1044d974 : 0x1044d988, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }

    bool featured() {
        c.set(3, c.toc(-0x6c68));
        c.set(6, award());
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.u32(c.r(6)));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        return c.r(3) == c.r(0);
    }

    // A first-name index divisible by ten selects the short version,
    // as do the special story type, the staff flag and one featured award.
    bool brief() {
        if (flag(c.r(17))) return true;
        const Int first = Int(c.r(25));
        const auto high = Int((std::int64_t(first) * 0x66666667) >> 32);
        c.s.wr<1>(guest::reg::xer_ca, high < 0 && (high & 3));
        c.set(0, Word(first % 10));
        record(c.r(0));
        if (!c.r(0)) return true;
        c.compare(0, Int(c.r(13)), 0);
        if (c.r(13)) return true;
        return featured();
    }

    Word roleLabel(Word back) {
        c.set({{3, key()}, {4, c.r(16)}, {5, c.r(20)}, {8, c.r(18)}, {6, role()}, {7, 200}, {9, 1}});
        owned<try_modern_database>(0x100d6af0, back);
        return signedByte(c.r(3));
    }

    // The zero variant names the team or, for an unattached winner,
    // describes the player's role in its place.
    void bySeason(bool three, bool attached) {
        Word label, gender, subject, prize;
        if (attached) {
            const auto club = c.u32(c.r(28)) + team() * 584;
            prize = c.r(6);
            gender = Word(c.i8(prize + 0x64));
            label = Word(c.i8(club + 0x23b));
            subject = club + 0x221;
        } else {
            label = roleLabel(three ? 0x1044dab8 : 0x1044dd2c);
            prize = award();
            gender = Word(c.i8(prize + 0x64));
            subject = role();
        }
        c.set({{5, label}, {6, label}, {7, gender}, {8, gender}, {9, subject}, {10, winner()}});
        if (three) {
            c.set(0, third());
            arguments({prize + 0x30, season(), second(), third()});
            format(attached ? 0x3af : 0x4ed, attached ? 0x1044da94 : 0x1044db04);
        } else {
            c.set(0, second());
            arguments({prize + 0x30, season(), second()});
            format(attached ? 0xb60 : 0xc63, attached ? 0x1044dd08 : 0x1044dd70);
        }
    }

    void freeAgent(bool three, bool named) {
        if (named) {
            const auto label = roleLabel(three ? 0x1044dba8 : 0x1044de0c);
            const auto prize = award();
            const Word gender = Word(c.i8(prize + 0x64));
            c.set({{0, three ? third() : second()}, {5, gender}, {6, gender}, {7, label}, {8, label},
                   {9, winner()}, {10, prize + 0x30}});
            if (three) arguments({role(), second(), third()});
            else arguments({role(), second()});
            format(three ? 0x7b8 : 0xeac, three ? 0x1044dbec : 0x1044de48);
        } else {
            const auto prize = c.r(6);
            const Word gender = Word(c.i8(prize + 0x64));
            c.set({{5, gender}, {6, gender}, {7, winner()}, {8, prize + 0x30}, {9, second()}});
            if (three) c.set(10, third());
            format(three ? 0xa54 : 0x10c1, three ? 0x1044dc90 : 0x1044df04);
        }
    }

    void byClub(bool three, bool named) {
        // Only the two-person default form refines the role and
        // reloads the prize pointer after doing so.
        const bool refine = !three && !named;
        const auto label = refine ? roleLabel(0x1044de74) : signedByte(c.r(18));
        const auto club = c.u32(c.r(28)) + team() * 584;
        const auto prize = refine ? award() : c.r(6);
        const Word gender = Word(c.i8(prize + 0x64)), teamGender = Word(c.i8(club + 0x23b));
        c.set({{0, three ? third() : second()}, {5, teamGender}, {6, teamGender}, {7, label},
               {8, label}, {9, gender}, {10, gender}});
        arguments({club + 0x221, role(), winner(), prize + 0x30});
        Word at = c.sp() + 0x48;
        if (named) {
            c.set(three ? 12 : 11, surname());
            c.put32(at, surname());
            at += 4;
        }
        c.set(11, three ? second() : named ? surname() : prize + 0x30);
        c.put32(at, second());
        if (three) c.put32(at + 4, third());
        if (three) format(named ? 0x637 : 0x906, named ? 0x1044db84 : 0x1044dc64);
        else format(named ? 0xd72 : 0xfb6, named ? 0x1044dde8 : 0x1044dedc);
    }

    void article() {
        if (brief()) {
            const auto prize = award();
            const Word gender = Word(c.i8(prize + 0x64));
            c.set({{5, gender}, {6, gender}, {7, winner()}, {8, prize + 0x30}, {9, season()}, {10, second()}});
            return format(0x2ce, 0x1044da0c);
        }
        const bool three = Int(c.r(21)) >= 0, attached = Int(team()) >= 0;
        c.compare(0, Int(team()), -1);
        if (!variant()) return bySeason(three, attached);
        if (!attached) return freeAgent(three, variant() == 1);
        byClub(three, variant() == 1);
    }

    void prizeHeadline(Word back) {
        const auto prize = c.r(6);
        const Word gender = Word(c.i8(prize + 0x63));
        c.set({{5, gender}, {6, gender}, {7, prize + 0x16}});
        format(0x1189, back);
    }

    void headline() {
        if (featured()) return prizeHeadline(0x1044df48);
        const Int divisor = std::max(Int(variant()), 1);
        const Int kind = Int(key() + Word(Int(c.r(22)) / divisor)) % 6;
        c.set(0, Word(kind));
        c.compare(0, kind, 2);
        if (kind < 2) c.compare(0, kind, 0);
        if (kind > 2) c.compare(0, kind, 4);
        if (kind == 1) {
            const auto prize = c.r(6);
            const Word gender = Word(c.i8(prize + 0x63));
            c.set({{5, gender}, {6, gender}, {7, surname()}, {8, prize + 0x16}});
            return format(0x11f9, 0x1044dfe0);
        }
        if (kind < 0 || kind == 5) return prizeHeadline(0x1044e040);
        c.set(5, surname());
        if (kind == 0) return format(0x11ca, 0x1044dfbc);
        if (kind == 2) return format(0x1254, 0x1044dff4);
        if (kind == 3) return format(0x1283, 0x1044e008);
        c.set(6, season());
        format(0x12b3, 0x1044e020);
    }

    void clubLink(Word id, Word back) {
        c.compare(0, Int(id), -1);
        if (Int(id) < 0) return;
        c.set(0, id * 584);
        const Word club = c.u32(c.r(28)) + c.r(0);
        link(club + 0x221, 2005, club, back);
    }

    bool matches(Word id, Word offset, Word back) {
        const Word staff = c.toc(-0x7be0);
        c.set(13, id * 112);
        c.set(4, offset ? c.u32(c.sp() + offset) : c.r(25));
        c.set(0, c.u32(staff));
        c.set({{5, offset ? c.u32(c.sp() + offset - 8) : c.r(14)},
               {6, offset ? c.u32(c.sp() + offset - 16) : c.r(24)}, {7, 0}, {3, c.r(0) + c.r(13)}});
        owned<try_modern_database>(0x100cbde0, back);
        return flag(c.r(3));
    }

    void links() {
        clubLink(team(), 0x1044e070);
        c.set(0, c.u32(c.sp() + 0x46c));
        clubLink(c.r(0), 0x1044e098);
        if (!flag(c.r(17))) {
            c.set(0, c.u32(c.sp() + 0x470));
            clubLink(c.r(0), 0x1044e0c8);
        }
        if (matches(key(), 0, 0x1044e0ec)) {
            link(winner(), 2007, person(), 0x1044e110);
            link(surname(), 2007, person(), 0x1044e12c);
        }
        if (matches(c.r(22), 0x468, 0x1044e150)) link(second(), 2007, person(), 0x1044e174);
        if (!flag(c.r(17))) {
            c.compare(0, Int(c.r(21)), -1);
            if (Int(c.r(21)) >= 0 && matches(c.r(21), 0x464, 0x1044e1a8))
                link(third(), 2007, person(), 0x1044e1cc);
        }
        Word prize = award();
        link(prize + 0x30, 2004, prize, 0x1044e1e0);
        prize = award();
        link(prize + 0x16, 2004, prize, 0x1044e1f4);
    }

    void run() {
        prepare();
        read();
        labels();
        dateLabel();
        const bool full = flag(c.u8(c.sp() + 0x4f7));
        if (full) article();
        else headline();
        c.set({{3, result}, {4, text()}});
        owned<try_modern_linked_text>(0x1074b830, full ? 0x1044df10 : 0x1044e04c);
        links();
        finish<13>(0x4d0, c.r(3));
    }
};
inline void describe(State& s, Port* port) { Description(s, 0x1044d690, port).run(); }
} // namespace cm::aot::year_award
