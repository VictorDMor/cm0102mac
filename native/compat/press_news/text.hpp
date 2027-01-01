#pragma once
#include "message.hpp"

namespace cm::aot::press_news {
struct Text : Message {
    using Message::Message;
    struct Person {
        unsigned key, given, surname, common;
    };
    void field(Word item, Word index, Word back) {
        c.set({{3, item}, {4, index}});
        get(back);
    }
    void readName(Word item, Person p, Word index, Word back) {
        for (auto reg : {p.key, p.given, p.surname, p.common}) {
            field(item, index++, back);
            c.set(0, c.r(3));
            c.set(reg, c.r(0));
            back += 20;
        }
    }
    void name(Person p, Word buffer, Word style, Word back, Word capacity = 400) {
        c.set({{3, c.r(p.given)}, {4, c.r(p.surname)}, {5, c.r(p.common)}, {9, c.r(p.key)},
               {6, local(buffer)}, {7, capacity}, {8, style}});
        owned<try_modern_database>(0x100cb590, back);
    }
    void show(unsigned document, Word buffer, Word back) {
        c.set({{3, c.r(document)}, {4, local(buffer)}});
        publish(back);
    }
    // The name is historical. Only make it clickable if the present
    // occupant of that staff slot still matches the stored name keys.
    bool profileLink(Person p, unsigned index, unsigned staff, unsigned document, Word buffer, Word back, Word kind = 2010) {
        c.set(index, c.r(p.key) * 112);
        c.set(0, c.u32(c.r(staff)));
        c.set({{4, c.r(p.given)}, {5, c.r(p.surname)}, {6, c.r(p.common)}, {7, 0}, {3, c.r(0) + c.r(index)}});
        owned<try_modern_database>(0x100cbde0, back);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (!c.r(0)) return false;
        c.set(0, c.u32(c.r(staff)));
        c.set({{3, c.r(document)}, {4, local(buffer)}, {5, kind}, {6, c.r(0) + c.r(index)}});
        link(back + 0x20);
        return true;
    }
    void clubLink(unsigned document, unsigned club, Word offset, Word back) {
        c.set({{3, c.r(document)}, {4, c.r(club) + offset}, {5, 2005}, {6, c.r(club)}});
        link(back);
    }
    void headline(Person p, unsigned index, unsigned staff, unsigned document,
                  Word pattern, Word buffer, Word first) {
        readName(c.r(3), p, 0, first);
        name(p, buffer, 5, first + 0x64);
        c.set({{3, local(buffer + 400)}, {4, pattern}, {5, local(buffer)}});
        format(first + 0x74);
        show(document, buffer + 400, first + 0x80);
        profileLink(p, index, staff, document, buffer, first + 0xa0);
    }
};
} // namespace cm::aot::press_news
