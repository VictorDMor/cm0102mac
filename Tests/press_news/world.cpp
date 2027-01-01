#include "compat/linked_text/layout.hpp"
#include "match_replay.hpp"
#include "press_news_adapter.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::press {
using namespace cm::checks::isolated;
using World = DeterministicWorld<press_news::entries, press_news_diagnostics, RandomDraws::compare>;
using Link = std::pair<Word, Word>;
constexpr Word docs = world_scratch;
enum class Variant { normal, absent, foreign, worldwide, low, high, concern };

struct Week {
    Word player, club, colleague, coach, manager, other, inbox, item, award;

    static Week prepare(State& s, bool league) {
        map_world_scratch(s, docs, 0x1000);
        guest::Cpu c(s);
        c.set(2, toc);
        const auto staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
        const auto player = staff + (league ? 2 : 0) * 112, club = c.u32(player + 36);
        const auto colleague = staff + (league ? 4039 : 706) * 112;
        const auto coach = league ? c.u32(club + 148) : staff + 112;
        const auto manager = staff + (count - 1) * 112, ui = c.toc(-0x7bb0);
        require(club && c.u32(player + 20) && c.u32(colleague + 20) && c.u32(colleague + 36) == club &&
                    coach && c.u32(coach + 28), "Captured teammates and a staff member with a non-player record");
        require(c.u32(ui + 4) == manager && c.u8(manager + 0x6b) == 1, "Captured manager");
        // Activate the human manager on this copy, keeping his inbox.
        c.put16(ui + 0x2c58, 0);
        c.put32(manager + 36, club);
        c.put32(club + 144, manager);
        const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
        const auto item = c.u32(queue) + 0xe4 * c.u32(inbox + 4);
        const auto other = c.u32(c.toc(-0x7be8)) + (league ? 550 : 335) * 584;
        const auto award = c.u32(c.toc(-0x753c)) + c.u32(c.toc(-0x6bcc)) * 104;
        require(c.u32(award) == c.u32(c.toc(-0x6bcc)), "Actual competition award");
        return {player, club, colleague, coach, manager, other, inbox, item, award};
    }

    void scout(guest::Cpu& c, Variant variant) const {
        const auto squads = c.u32(c.u32(c.toc(-0x7a6c)) + 0x5c4);
        auto lineup = [&](Word team) { return squads + c.u32(team) * 148 + 4; };
        auto listed = [&](Word team) {
            for (Word i = 0; i < 20; ++i)
                if (c.u32(lineup(team) + i * 4) == c.u32(player)) return true;
            return false;
        };
        require(listed(club) && !listed(other), "Player in the watched team's selection");
        // Only the last slot of the interested team changes between clones.
        if (variant != Variant::absent) c.put32(lineup(other) + 19 * 4, c.u32(player));
    }

    void denial(guest::Cpu& c, Variant variant) const {
        c.put16(c.u32(player + 20) + 12, variant == Variant::worldwide ? 8001 : 8000);
        if (variant == Variant::normal) return;
        const auto foreign = c.u32(c.toc(-0x7be8)) + 798 * 584;
        c.put32(manager + 36, foreign);
        c.put32(foreign + 144, manager);
        c.put32(club + 144, 0);
    }

    std::vector<Link> links(Word code, bool full, Variant variant) const {
        const Link who{2010, player}, teammate{2010, colleague}, reporter{2010, coach}, subject{2007, player};
        const Link team{2005, club}, opponent{2005, other};
        switch (code) {
        case 4033: return {};
        case 4030: return {subject, subject, team};
        case 3018: return {who, teammate};
        case 6028:
            if (full) return {team, team};
            return {team};
        case 4034:
            if (full) return {subject, team};
            return {subject};
        case 5005:
            if (full) return {who, reporter};
            return {variant == Variant::concern ? who : reporter};
        }
        if (full) {
            switch (code) {
            case 4029: return {subject, opponent};
            case 3015: return {who, teammate};
            case 3041: return {who, team, team, opponent};
            case 3042: return {who, team, team};
            case 3043: return {who, team};
            }
        }
        return {who};
    }

    void read(World& w, Word code, Word handler, Variant variant) const {
        guest::Cpu c(w.state());
        const auto cursor = c.u32(c.toc(-0x7b84));
        const auto draws = w.state().rng_calls;
        for (Word detail : {0, 1}) {
            const auto doc = docs + detail * 8;
            const auto ok = w.invoke_with(0x102be040, {item, manager, doc, detail, 1}, {},
                                          [](State&, auto call) { return call(); }, {handler, 1});
            const auto text = c.u32(doc);
            require(ok == 1 && text && c.u8(text), "Empty news item");
            const record_list::List list{c.u32(doc + 4)};
            Word node = list.address ? c.u32(list.first()) : 0;
            for (auto [kind, target] : links(code, detail != 0, variant)) {
                require(node, "Missing linked text");
                const linked_text::Link link{c.u32(node)};
                require(c.u32(link.kind()) == kind && c.u32(link.id()) == target, "Wrong news link");
                node = c.u32(record_list::Node{node}.successor());
            }
            require(!node, "Unexpected news link");
        }
        require(cursor == c.u32(c.toc(-0x7b84)) && draws == w.state().rng_calls, "Draw during rendering");
        w.compare("Headline and article through NEWS");
    }

    void exercise(const State& initial, Word code, Variant variant = Variant::normal) const {
        auto copy = clone(initial);
        guest::Cpu c(*copy);
        const auto unread = c.u32(inbox + 8), cursor = c.u32(c.toc(-0x7b84));
        const auto profile = c.u32(player + 20);
        if (code == 4029) scout(c, variant);
        if (code == 4030) denial(c, variant);
        if (code == 3038) {
            c.put16(profile + 10, variant == Variant::high ? 7251 : 7250);
            c.put16(profile + 12, variant == Variant::high ? 500 : 9600);
        }
        if (code == 3042) c.put16(club + 492, variant == Variant::high ? 6251 : 6250);
        World w(*copy);
        Word handler;
        switch (code) {
        case 4029: w.invoke(0x100e92d0, {player, other}); handler = 0x100e9a20; break;
        case 4030: w.invoke(0x100e9d10, {player, club, 0, other}); handler = 0x100ea160; break;
        case 3015: w.invoke(0x100ea600, {player, colleague, 1}); handler = 0x100eaa90; break;
        case 3016: w.invoke(0x100eaf30, {player, club}); handler = 0x100eb060; break;
        case 3021: w.invoke(0x100eb270, {player}); handler = 0x100eb3d0; break;
        case 3018: w.invoke(0x100eb5e0, {player, colleague}); handler = 0x100eb720; break;
        case 5005:
            w.invoke(0x100eba60, {player, coach, club, variant != Variant::concern});
            handler = 0x100ebed0;
            break;
        case 3038: w.invoke(0x100ec300, {player, club}); handler = 0x100ec4b0; break;
        case 3041: w.invoke(0x100ec760, {player, club, other, 2}); handler = 0x100ec950; break;
        case 3042: w.invoke(0x100eccb0, {player, club}); handler = 0x100ecee0; break;
        case 3043: w.invoke(0x100ed220, {player, club, award}); handler = 0x100ed3f0; break;
        case 6028: w.invoke(0x100ed700, {club, 0, 29641}); handler = 0x100ed880; break;
        case 4033: w.invoke(0x100edaf0, {1}); handler = 0x100edb50; break;
        case 4034: w.invoke(0x100edc10, {club, player, 2500}); handler = 0x100edce0; break;
        default: throw std::logic_error("Unexpected story");
        }
        w.compare("Delivery");
        guest::Cpu out(w.state());
        const bool sent = variant != Variant::absent && variant != Variant::foreign;
        require(out.u32(inbox + 8) == unread + sent, "Recipient selection");
        if (code == 4029 || code == 3042)
            require(out.u32(c.toc(-0x7b84)) == cursor + (variant == Variant::low ? 0 : 2), "Wording draw");
        if (sent) {
            require(out.u32(item) == code, "News type");
            if (code == 3038) require(out.u32(item + 28) == (variant == Variant::high ? 2u : 1u),
                                      "Current reputation determines newspaper");
            read(w, code, handler, variant);
        }
        if (code == 4029 || code == 4033) w.check_corruption(inbox + 11);
        std::cout << code << " delivered " << sent << '\n';
    }
};
} // namespace cm::checks::press

int main(int argc, char** argv) try {
    using namespace cm::checks::press;
    const bool league = argc == 3 && std::string_view(argv[2]) == "--league";
    require(argc == (league ? 3 : 2), "Expected a captured week");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    const auto week = Week::prepare(*initial, league);
    if (!league) {
        week.exercise(*initial, 4029, Variant::absent);
        week.exercise(*initial, 4029);
        week.exercise(*initial, 4030, Variant::foreign);
        week.exercise(*initial, 4030, Variant::worldwide);
        week.exercise(*initial, 4030);
    }
    for (Word code : {3015, 3016, 3021, 3018, 5005, 3041, 3043, 6028, 4033, 4034}) week.exercise(*initial, code);
    week.exercise(*initial, 5005, Variant::concern);
    for (auto reputation : {Variant::low, Variant::high})
        for (Word code : {3038, 3042}) week.exercise(*initial, code, reputation);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
