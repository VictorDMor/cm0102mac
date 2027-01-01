#include "compat/press_news/denial.hpp"
#include "compat/press_news/denial_text.hpp"
#include "compat/press_news/unrest.hpp"
#include "compat/press_news/unrest_text.hpp"
#include "compat/press_news/training_report.hpp"
#include "compat/press_news/training_report_text.hpp"
#include "compat/press_news/scout.hpp"
#include "compat/press_news/fine.hpp"
#include "compat/press_news/praise.hpp"
#include "compat/press_news/complaint_text.hpp"
#include "compat/press_news/complaints.hpp"
#include "compat/press_news/league.hpp"
#include "compat/press_news/award.hpp"
#include "support/isolated_coverage.hpp"
#include <algorithm>
#include <random>

namespace cm::aot {
bool press_news_reference(State&, std::uint32_t, bool);
void press_news_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape press_news_shape(Word);
}

namespace cm::checks::press {
using namespace cm::checks::isolated;
namespace owner = cm::aot::press_news;
using guest::Cpu;
Suite<press_news_reference> suite("Press news");
constexpr Word pool = fixture + 0x100, staff = fixture + 0x4000, clubs = fixture + 0x5000,
               prizes = fixture + 0x7000, person = staff + 112, manager = staff + 224, club = clubs + 584,
               profile = fixture + 0x7800, nation = fixture + 0x7900, stadium = fixture + 0x7c00,
               names = fixture + 0x8000, prize = prizes + 104, receiver = fixture + 0x9000,
               fields = fixture + 0x9100, document = fixture + 0x9200, linked = fixture + 0x9300,
               rendered = fixture + 0x9400, cells = fixture + 0xa000, missing = 0xf0000000;
std::mt19937 random(0x100e92d0);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x14000);
    s->memory.map(stack - 0x4000, 0x4100);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, person}, {4, club}, {5, prize}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x55fc, pool);
    c.put32(toc - 0x7bb8, fixture + 0x10000);
    c.put32(toc - 0x7bf0, cells);
    c.put32(toc - 0x7be0, cells + 4);
    c.put32(toc - 0x7be8, cells + 8);
    c.put32(toc - 0x753c, cells + 12);
    c.put32(cells, receiver);
    c.put32(cells + 4, staff);
    c.put32(cells + 8, clubs);
    c.put32(cells + 12, prizes);
    for (Word k = 1; k <= 8; ++k) {
        const auto p = staff + k * 112;
        c.put32(p, k);
        for (Word i = 0; i < 3; ++i) {
            auto label = names + 40 * (3 * k + i);
            c.put32(p + 40 + 4 * i, label);
            c.put32(label + 32, k * 100 + i);
        }
    }
    c.put32(person + 20, profile);
    c.put32(person + 12, nation);
    c.put32(person + 36, club);
    c.put32(club, 1);
    c.put32(club + 44, nation);
    c.put32(club + 60, stadium);
    c.put32(stadium + 16, nation);
    c.put32(club + 144, manager);
    c.put8(club + 578, -6);
    c.put8(club + 571, -7);
    c.put32(prize, 1);
    c.put8(prize + 100, -8);
    return s;
}
Change replace(Word when, Word at, Word value) {
    return [=](State& state, Effects& e, Word address, unsigned) {
        if (e.mutated || address != when) return;
        e.mutated = true;
        Cpu(state).put32(at, value);
    };
}
Word item(Word i) { return fields + 8 + 4 * i; }

struct News {
    Word valid = 1;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x102bdf90:
            require(!c.r(5), "Construct notice");
            c.put32(fields, c.r(4));
            c.put32(fields + 4, c.r(3));
            return c.r(3);
        case 0x102cb4b0:
            require(c.r(3) == c.u32(fields + 4) && c.r(4) < 40, "Notice word");
            c.put32(item(c.r(4)), c.r(5));
            return c.r(3);
        case 0x102cb570:
            require(c.r(3) == fields && c.r(4) < 40, "Read notice");
            return c.u32(item(c.r(4)));
        case 0x102cc140:
        case 0x102cc400:
        case 0x102cc8e0:
            require(c.r(3) == receiver && c.r(4) == c.u32(fields + 4), "Distribute notice");
            c.put32(fields + 188, target);
            c.put32(fields + 192, c.r(5));
            return i;
        case 0x10168a00:
            require(c.r(3) == nation && c.r(5) == 120 && c.r(6) == 9, "Football association");
            c.put32(c.r(4), c.r(3));
            return c.r(4);
        case 0x10009f20:
            require(c.r(4) == 6, "Cash input");
            return c.u32(c.r(3));
        case 0x1000b410:
            require((c.r(4) == 100 || c.r(4) == 500) && c.r(7) == 6, "Cash output");
            c.put32(c.r(3), c.r(5));
            return c.r(3);
        case 0x100cb590:
            c.put32(c.r(6), c.r(9));
            return c.r(6);
        case 0x100cbde0: return valid;
        case 0x1077b720:
            require(c.r(4) == pool + 0x1b67, "Number of games");
            c.put32(c.r(3), c.r(5));
            return 2;
        case 0x10727890: {
            const auto id = c.r(4) - pool;
            require(id < 0x3000, "News template");
            c.put32(c.r(3), id);
            c.put32(rendered + 4 * i, id);
            return c.r(3);
        }
        case 0x1074b830:
            require(c.r(3) == document, "Set text");
            c.put32(document, c.u32(c.r(4)));
            return document;
        case 0x1074bab0: {
            const auto count = c.u32(linked);
            require(c.r(3) == document && count < 8, "News link");
            c.put32(linked + 12 * count + 4, c.r(4));
            c.put32(linked + 12 * count + 8, c.r(5));
            c.put32(linked + 12 * count + 12, c.r(6));
            c.put32(linked, count + 1);
            return document;
        }
        default: throw std::runtime_error("Unexpected news service " + hex_address(target));
        }
    }
};

void interrupted(State& s, Rewrite fn, unsigned count, Reply service = News{}) {
    for (unsigned i = 1; i <= count; ++i) suite.compare(s, fn, {.reply = service, .stop_at = i});
}

#include "draw.hpp"
#include "scout.hpp"
#include "complaints.hpp"
#include "denial.hpp"
#include "unrest.hpp"
#include "training_report.hpp"
#include "praise.hpp"
#include "award.hpp"
#include "league.hpp"
#include "fine.hpp"

void report() {
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.faults && stats.changed && stats.result_control &&
                stats.interrupted && stats.call_control, "Boundaries " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    check_coverage("Press news", suite.totals, press_news_shape, [](Word pc) {
        // The wrapped tenfold product divided by 65535 is bounded by
        // 32768, which excludes a second scaled correction.
        if (pc >= 0x100e9608 && pc < 0x100e9974) return false;
        // The chairman attribute is a signed byte. Its draw can
        // never need the large-bound floating point correction.
        if (pc >= 0x100e9f24 && pc < 0x100e9ffc) return false;
        // The club was already required and remains in a saved register.
        for (Word first : {0x100e9e30, 0x100ec3e8, 0x100ec860, 0x100ecda8, 0x100ed318})
            if (pc >= first && pc < first + 16) return false;
        return true;
    }, [](Word pc) {
        return pc != 0x100e9e18 &&
               pc != 0x100ec3d0 && pc != 0x100ec848 && pc != 0x100ecd90 && pc != 0x100ed300;
    });
}
} // namespace cm::checks::press

int main() try {
    using namespace cm::checks::press;
    drawChecks();
    scoutChecks();
    scoutTextChecks();
    trainingReportChecks();
    trainingReportTextChecks();
    unrestChecks();
    unrestTextChecks();
    denialChecks();
    denialTextChecks();
    complaintChecks();
    complaintTextChecks();
    fineChecks();
    rulesChecks();
    insuranceChecks();
    praiseChecks();
    praiseTextChecks();
    awardChecks();
    awardTextChecks();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
