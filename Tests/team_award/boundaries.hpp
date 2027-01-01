void boundaries() {
    constexpr Word missing = 0xf0000000;
    const Reply service = [](State&, Word target, unsigned) -> Word {
        return target == 0x10747a80 || target == 0x10747cc0;
    };
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 15>{{
#define CM_TEAM_AWARD_ENTRY(address, function) {address, owner::function},
#include "compat/team_award/entries.inc"
#undef CM_TEAM_AWARD_ENTRY
    }}) {
        auto s = input(entry);
        Cpu c(*s);
        if (entry == 0x1044a730 || entry == 0x1044aa30 || entry == 0x1044b160 || entry == 0x1044b910) c.set(2, missing);
        else if (entry == 0x1044b0e0 || entry == 0x1044b3d0) c.set(4, missing);
        else c.set(3, missing);
        suite.compare(*s, fn, {.reply = service, .fault = true, .repeat_unobserved = true});
    }
    {
        auto s = create(stream);
        suite.compare(*s, owner::construct, {.reply = service, .change = replace(stack + 0x3c, stack + 0x3c, 0)});
        auto d = input(0x1044a6d0);
        suite.compare(*d, owner::destroy, {.reply = service, .change = replace(toc - 0x61b4, toc - 0x61b4, title)});
    }
    for (bool write : {false, true}) {
        auto s = input(write ? 0x1044aa30 : 0x1044a730);
        const Word at = toc - 0x49fc;
        suite.compare(*s, write ? owner::save : owner::load, {.reply = service, .change = replace(at, at, title)});
    }
    {
        auto s = Vote{.role = 1}.state();
        auto duplicated = suite.compare(*s, owner::nominate, {.reply = service, .change = replace(rows, rows, 1)});
        require(!Cpu(*duplicated).u8(award + 660), "Reread a newly occupied slot");
        auto bits = input(0x1044b0e0);
        Cpu(*bits).put16(stream, 2);
        suite.compare(*bits, owner::broaden, {.on_write = replace(stream, stream, 0x00200000)});
        auto clear = input(0x1044b160);
        suite.compare(*clear, owner::clear, {.change = replace(pool + 256, pool + 256, 0xc1200000)});
    }
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 2>{{
             {0x1044b220, owner::setPositions}, {0x1044bce0, owner::showFormation}}}) {
        auto s = input(entry);
        suite.compare(*s, fn, {.reply = service, .change = replace(award + 676, award + 676, 0x02000000)});
    }
    {
        auto s = input(0x1044b3d0);
        Cpu(*s).set({{5, stream + 8}, {6, stream + 16}});
        suite.compare(*s, owner::setDates, {.change = replace(stream + 2, stream + 8, 0x019007d0)});
        auto years = input(0x1044b420);
        suite.compare(*years, owner::setYears, {.reply = service, .change = replace(award + 40, award + 40, 0x03000000)});
    }
    {
        auto s = publication(0x1044b4b0);
        suite.compare(*s, owner::registerTeam, {.reply = registerService, .change = replace(rows, place(10), 1)});
        auto list = publication(0x1044b650);
        suite.compare(*list, owner::readHistory, {.reply = service, .change = replace(award + 664, award + 660, 0x0e000000)});
        auto sendClub = publication(0x1044b6f0);
        suite.compare(*sendClub, owner::publish, {.reply = send, .change = replace(rows + 16, place(1) + 16, 1)});
        auto description = story(1999, 2001, 3, 1);
        suite.compare(*description, owner::describe, {.reply = describe, .change = replace(news + 16, news + 24, 4)});
    }
}
