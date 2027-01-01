#include "compat/domestic_awards/catalogue.hpp"
#include "domestic_awards_adapter.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include "support/award_history.hpp"
#include "compat/zipdir/member.hpp"
#include "compat/linked_text/layout.hpp"
#include "month_award_adapter.hpp"
#include "month_ratings_adapter.hpp"

namespace cm::checks::domestic_world {
using namespace cm::checks::isolated;
namespace owner = cm::aot::domestic_awards;
using World = DeterministicWorld<owner::entries, domestic_awards_diagnostics, RandomDraws::compare>;
using guest::Cpu;
constexpr Word address(Word id) { return world_scratch + 32 * id; }

struct CountryBook {
    const owner::Country& nation;
    std::span<const owner::AwardSpec> list;
};
constexpr CountryBook books[] = {
    {owner::argentina, owner::argentinaAwards}, {owner::belgium, owner::belgiumAwards},
    {owner::brazil, owner::brazilAwards}, {owner::denmark, owner::denmarkAwards},
    {owner::england, owner::englandAwards}, {owner::france, owner::franceAwards},
    {owner::germany, owner::germanyAwards}, {owner::holland, owner::hollandAwards},
    {owner::italy, owner::italyAwards}, {owner::japan, owner::japanAwards},
    {owner::norway, owner::norwayAwards}, {owner::portugal, owner::portugalAwards},
    {owner::scotland, owner::scotlandAwards}, {owner::spain, owner::spainAwards},
    {owner::sweden, owner::swedenAwards}, {owner::usa, owner::usaAwards},
    {owner::poland, owner::polandAwards}, {owner::greece, owner::greeceAwards},
    {owner::croatia, owner::croatiaAwards}, {owner::australia, owner::australiaAwards},
    {owner::northernIreland, owner::northernIrelandAwards}, {owner::turkey, owner::turkeyAwards},
    {owner::russia, owner::russiaAwards}, {owner::wales, owner::walesAwards},
    {owner::finland, owner::finlandAwards}, {owner::ireland, owner::irelandAwards},
};
constexpr CountryBook legacyBooks[] = {
    {owner::oldFinland, owner::oldFinlandAwards}, {owner::oldFrance, owner::oldFranceAwards},
    {owner::oldIreland, owner::oldIrelandAwards},
};

void setup(State& s) {
    map_world_scratch(s, world_scratch, 0x10000);
    Cpu(s).set(2, toc);
}

Word build(World& world, CountryBook book) {
    auto& country = book.nation;
    const Word group = address(country.id);
    const auto name = hex_address(country.entry);
    require(world.invoke(country.entry, {group, 0}) == group, name + " constructor");
    Cpu c(world.state());
    const auto nation = c.u32(c.toc(-0x7b98)) + c.u32(c.toc(country.nation)) * 296;
    require(c.u32(group) == c.toc(country.vtable) && c.u32(group + 16) == nation && c.u8(group + 20) == 1
            && c.u32(group + 24) == country.id, name + " identity");
    const bool restored = rule_fixes_enabled() && (country.id == owner::poland.id || country.id == owner::russia.id);
    require(bool(c.u32(group + 12)) == (restored || country.monthlyError), name + " monthly ratings");
    const bool norway = country.id == owner::norway.id;
    const bool national = country.id == owner::croatia.id && owner::nationalCroatianSecond(c);
    Word size = national ? 6 : norway ? 11 : Word(book.list.size());
    if (country.id == owner::england.id && !(c.u8(nation + 0x120) & 4)) size = 26;
    if (country.id == owner::italy.id && !(c.u8(nation + 0x120) & 4)) size = 25;
    const auto awards = c.u32(group + 4);
    require(awards && c.u16(group + 8) == size, name + " array");
    for (Word i = 0; i < size; ++i) {
        const auto& spec = book.list[i + (norway ? (i >= 9 ? 8 : i >= 6 ? 4 : 0) : 0)];
        const auto award = c.u32(awards + i * 4);
        const auto title = c.u32(c.toc(-0x753c)) + c.u32(c.toc(spec.title)) * 104;
        const int cell = national && spec.competition == -0x6a44
                             ? croatia_second::national_division_slot : spec.competition;
        const auto league = cell ? c.u32(c.toc(cell)) : Word(-1);
        const auto comp = league == Word(-1) ? 0 : c.u32(c.toc(-0x7bbc)) + league * 108;
        require(award && c.u32(award + 8) == title && c.u32(award + 12) == comp &&
                c.u32(award + 16) == country.id && c.u32(award + 20) == i &&
                c.u16(award + 24) == spec.localWeight && c.u16(award + 26) == spec.worldWeight &&
                c.u8(award + 28) == spec.flag, name + " award " + std::to_string(i));
    }
    return size;
}

#include "limits.hpp"
#include "dates.hpp"
#include "norway.hpp"
#include "archive.hpp"
#include "callbacks.hpp"
#include "turnover.hpp"
#include "ireland.hpp"
#include "croatia.hpp"
#include "month_archive.hpp"
#include "play.hpp"

void allGroups(const State& initial, bool league) {
    World w(initial);
    Word total = 0;
    for (const auto& book : books) total += build(w, book);
    w.compare("Domestic awards");
    require(total == 362, "Default award count");
    if (league) {
        russianTurnover(w.state());
        polishTurnover(w.state());
        irishManagers(w.state(), false);
        irishManagers(w.state(), true);
        norwegianNews(w.state(), false);
        germanDivisions(w.state(), false);
        germanDivisions(w.state(), true);
    } else {
        brazilianCalendar(w.state(), 2000, 1);
        brazilianCalendar(w.state(), 2001, 0);
        ages(w.state());
    }
    w.check_corruption(address(owner::brazil.id) + 9);
    std::cout << "Domestic groups " << std::size(books) << ", awards " << total << '\n';
}

void lowerDivisions(const State& initial) {
    auto s = clone(initial);
    Cpu c(*s);
    for (auto country : {owner::england, owner::italy}) {
        const auto flag = c.u32(c.toc(-0x7b98)) + c.u32(c.toc(country.nation)) * 296 + 0x120;
        c.put8(flag, c.u8(flag) | 4);
    }
    World w(*s);
    Word total = 0;
    for (const auto& book : books) total += build(w, book);
    w.compare("Additional English and Italian divisions");
    require(total == 383, "Six additional English prizes and fifteen Italian");
    std::cout << "Expanded groups " << std::size(books) << ", awards " << total << '\n';
}
} // namespace cm::checks::domestic_world

int main(int argc, char** argv) try {
    using namespace cm::checks::domestic_world;
    const bool league = argc == 3 && std::string_view(argv[2]) == "--league";
    const bool national = argc == 3 && std::string_view(argv[2]) == "--croatia";
    const bool play = argc == 3 && std::string_view(argv[2]) == "--play";
    require(argc == (league || national || play ? 3 : 2), "Expected a captured week");
    require(play == rule_fixes_enabled(), "Unexpected national award rules");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    setup(*initial);
    if (play) {
        playChecks(*initial);
        return 0;
    }
    if (!league) croatianSeason(*initial, national);
    if (national) return 0;
    for (int version : {0x3e006, 0x3e007, -0x3e008, 0x3e009, -0x3e046}) norwegianArchive(*initial, version, league);
    lowerDivisions(*initial);
    callbacks(*initial);
    variants(*initial);
    allGroups(*initial, league);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
