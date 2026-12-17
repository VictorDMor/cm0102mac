#pragma once
#include "dates.hpp"
#include "date_adapter.hpp"
#include "record_utils_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "engine/ruling_body/description.hpp"

namespace cm::aot::ruling_body {
namespace text {
using rules::Description;
struct Output {
    Call& call;
    guest::Cpu& c;
    Book book;
    Word destination, pool;
    Word local(Word offset) const { return c.sp() + offset; }
    Word name() const { return local(0x17c); }
    Word reason() const { return local(0xa4); }
    Word start() const { return local(0xe4); }
    void phrase(Word offset, Word back, bool third = true) const {
        c.set({{3, destination}, {4, pool + offset}, {5, 100}, {6, 100}});
        if (third) c.set(7, 100);
        call.owned<try_modern_localization_format>(0x10727890, back);
    }
    void title(Word address, Word back) const {
        c.set({{3, book.address}, {4, address}});
        c.set(12, c.u32(book.address));
        c.set({{5, 100}, {6, 4}});
        c.set(12, c.u32(c.r(12) + 0x18));
        call.method(back);
    }
    bool warning(Booking row, Word league) const {
        c.set({{3, book.address}, {4, row.address}});
        c.set(12, c.u32(book.address));
        c.set({{7, league}, {5, local(0x41)}, {6, local(0x40)}});
        c.set(12, c.u32(c.r(12) + 0x1c));
        call.method(0x105bce10);
        if (!call.byte(c.r(3))) return false;
        title(local(0x118), 0x105bce38);
        c.set(0, c.u8(local(0x41)));
        const auto remaining = std::int8_t(c.r(0));
        c.set(9, Word(remaining));
        c.compare(0, remaining, -1);
        if (remaining <= -1) {
            c.set(9, Word(c.i8(local(0x40))));
            c.set(8, local(0x118));
            phrase(0x38b, 0x105bceb4);
        } else if (call.equal(remaining, 1)) {
            c.set(7, local(0x118));
            phrase(0x2ec, 0x105bce6c, false);
        } else {
            c.set(8, local(0x118));
            phrase(0x331, 0x105bce8c);
        }
        return true;
    }
    bool responsible(Ban ban) const {
        c.set(5, 0);
        for (Word i = 0;; ++i) {
            c.set(0, i);
            c.compare(0, i, 4);
            if (i == 4) return true;
            c.set({{3, i}, {0, i + 12}});
            c.set(4, c.u8(ban.address + c.r(0)));
            const rules::Issuer issuer{std::int8_t(c.r(4))};
            c.set(3, Word(issuer.index));
            if (!call.equal(issuer.index, -1)) {
                const auto body = c.i8(book.index());
                c.set(0, Word(body));
                c.compare(0, issuer.index, body);
                if (issuer.other(body)) return false;
            }
            // The second comparison samples the current book again.
            const auto body = c.i8(book.index());
            c.set({{3, Word(issuer.index)}, {0, Word(body)}});
            if (call.equal(issuer.index, body)) return true;
            c.set(5, i + 1);
        }
    }
    void describe_origin(Ban ban) const {
        c.set(0, (c.u8(ban.flags()) >> 6) & 1);
        call.record(c.r(0));
        if (c.r(0) && !call.byte(c.u8(book.index()))) {
            c.set({{3, name()}, {4, pool + 0x23}});
            call.owned<try_modern_localization_format>(0x10727890, 0x105bcb98);
        } else
            title(name(), 0x105bcbb8);
        c.set(3, c.u32(c.r(30)));
        c.set({{4, ban.address}, {5, reason()}, {6, 30}});
        call.discipline(0x100e7780, 0x105bcbd0);
    }
    bool pending(Ban ban) const {
        c.set(3, c.u32(c.r(29)));
        c.set(0, c.u32(c.r(29) + 4));
        c.put32(local(0x44), c.r(3));
        const auto year = c.u16(ban.year());
        c.set(3, year);
        const auto now = c.u16(local(0x46));
        c.set(4, now);
        c.put32(local(0x48), c.r(0));
        return pending_date(call, {local(0x44), now}, {ban.start(), year});
    }
    void describe_days(Ban ban, bool future) const {
        const Word interval = local(future ? 0x54 : 0x4c), duration = local(future ? 0x84 : 0x64);
        c.set(5, c.u32(ban.start()));
        c.set(4, c.r(29));
        c.set(6, c.u32(ban.start() + 4));
        c.set(3, interval);
        call.owned<try_modern_date>(0x10717dd0, future ? 0x105bcccc : 0x105bcd9c);
        const auto years = c.u16(interval + 2);
        c.set({{0, years}, {4, duration}});
        const auto day = c.i16(interval);
        c.set({{7, Word(day)}, {5, 30}, {3, years * 365u}});
        const auto days = c.i16(ban.days());
        const auto text = Description::days(days, day, years);
        c.set({{0, Word(days)}, {6, 0}, {3, Word(text.remaining)}});
        call.external(record_utils::entry::duration_text, future ? 0x105bccf4 : 0x105bcdc4);
        if (future) {
            c.set({{0, reason()}, {3, destination}});
            c.put32(local(0x38), reason());
        }
        c.set({{8, duration}, {9, name()}, {10, future ? start() : reason()}});
        if (future)
            phrase(0x135, 0x105bcd20);
        else
            phrase(0x281, 0x105bcde8);
    }
    void describe_duration(Ban ban, bool future) const {
        if (future) {
            c.set({{3, ban.start()}, {4, start()}, {5, 50}, {6, 255}});
            call.owned<try_modern_date>(0x10715e00, 0x105bcc40);
        }
        c.set(4, c.u8(ban.matches()));
        const auto matches = std::int8_t(c.r(4));
        call.byte(c.r(4));
        if (matches <= 0) return describe_days(ban, future);
        const auto served = c.i8(ban.served());
        const auto text = Description::games(matches, served);
        c.set({{0, Word(matches)}, {3, Word(served)}, {future ? 8u : 7u, Word(text.remaining)}});
        c.compare(0, text.remaining, 1);
        if (future) {
            if (text.kind == Description::Kind::one_match) {
                c.set({{8, name()}, {9, start()}, {10, reason()}});
                phrase(0x2a, 0x105bcc88);
            } else {
                c.set({{0, reason()}, {3, destination}});
                c.put32(local(0x38), reason());
                c.set({{9, name()}, {10, start()}});
                phrase(0xa6, 0x105bccb4);
            }
        } else if (text.kind == Description::Kind::one_match) {
            c.set({{7, name()}, {8, reason()}});
            phrase(0x1c8, 0x105bcd64, false);
        } else {
            c.set({{8, name()}, {9, reason()}});
            phrase(0x21b, 0x105bcd84, false);
        }
    }

    bool write(Word person, Word capacity) const {
        c.set(4, c.u32(person + Person::club));
        if (call.present(c.r(4))) c.set(25, c.u32(c.r(4) + 0x30));
        c.compare(0, std::int32_t(capacity), 100);
        if (std::int32_t(capacity) < 100) {
            call.alert(pool, c.r(28), {0x3c7, 0xc4, 0x5c, 0x105bca70});
            c.set(4, c.toc(slot::running));
            c.set({{0, 0}, {3, 0}});
            c.put8(c.r(4), 0);
            return false;
        }
        c.set(3, c.u32(c.r(30)));
        c.set(4, c.u32(person));
        c.set(5, c.u8(book.type()));
        c.set(6, c.u8(book.index()));
        call.discipline(0x100e7040, 0x105bcac8);
        if (call.equal(c.r(3), -1)) return false;
        // This path retains the row address across the service call.
        c.set(5, c.u32(book.rows()));
        c.set(0, c.r(3) * Booking::bytes);
        c.set(3, c.u32(c.r(30)));
        c.set(6, 0);
        c.set(4, c.u32(person));
        const Booking row{c.r(5) + c.r(0)};
        c.set(28, row.address);
        c.set(5, c.u8(book.index()));
        call.discipline(0x100e0250, 0x105bcaf8);
        c.set(0, Word(c.i16(row.ban())));
        if (call.equal(c.r(0), -1)) return warning(row, c.r(25));
        c.set(3, c.u32(c.r(30)));
        c.set({{0, c.r(0) * Ban::bytes}, {5, 0}});
        c.set(3, c.u32(c.r(3) + Discipline::bans));
        const Ban ban{c.r(3) + c.r(0)};
        c.set(28, ban.address);
        if (!responsible(ban)) return false;
        describe_origin(ban);
        describe_duration(ban, pending(ban));
        return true;
    }
};
} // namespace text

inline void describe_ban(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x105bca10, services);
    auto& c = call.cpu;
    const Book book{c.r(3)};
    const Word person = c.r(4), destination = c.r(5), capacity = c.r(6);
    call.save<24>();
    c.set(24, person);
    c.set(29, c.toc(slot::today));
    c.set(30, c.toc(slot::manager));
    c.set(26, book.address);
    c.set(28, c.toc(slot::message));
    c.set(27, destination);
    c.set(31, c.toc(slot::text));
    c.set(25, 0);
    call.push(0x200);
    const text::Output output{call, c, book, destination, c.r(31)};
    const bool written = output.write(person, capacity);
    call.finish<24>(0x200, written);
}
} // namespace cm::aot::ruling_body
