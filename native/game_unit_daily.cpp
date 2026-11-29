// GAME.CPP block `daily`: the driver of 0x1011c330's draft (game_unit_daily.hpp). The sections it runs as C++ are those
// CM_GAME_UNIT_DAILY_SECTIONS names: unset or "all" every written one, "none" none (the loop alone), or a comma-separated list
// ("s2,s5"; naming an unwritten section is an error). Every other section runs as the generated body up to the next splice point.
#include "game_unit_daily.hpp"
#include "game_unit_adapter.hpp"
#include <array>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>

namespace cm::aot {
// Plain globals, set only by the draft's driver inside a checker, which runs the routine on one thread: the app never sets the flag, and
// no check of this draft runs with a worker pool (Parallel Matches workers run generated code but never see the flag true).
bool game_unit_splicing = false;
namespace {
// Where the driver's stretch of generated code stops: the splice hook sets s.pc to this address (never code) so run_until returns.
constexpr std::uint32_t splice_return = 0xffffffe0;
std::uint32_t splice_sp = 0, splice_start = 0, splice_reached = 0;
}
bool game_unit_splice(State& s, std::uint32_t pc) {
    // Only the driver's own activation (its frame) stops, and not at the point its stretch starts from.
    if (std::uint32_t(s.r<4>(guest::reg::gpr(1))) != splice_sp) return false;
    if (pc == splice_start) { splice_start = 0; return false; }
    splice_reached = pc;
    s.pc = splice_return;
    return true;
}
}

namespace cm::aot::game_unit::daily {
namespace {
using Section = unsigned;
enum : Section { loop, s2, s3, s4, s5, s6, s7, section_count };
constexpr std::array<std::string_view, section_count> names{"loop", "s2", "s3", "s4", "s5", "s6", "s7"};
struct Entry { std::uint32_t pc; Section section; };
#define GAME_UNIT_DAILY_SECTION(...)
#define GAME_UNIT_DAILY_ENTRY(pc, name) Entry{pc, name},
constexpr Entry entries[] = {
#include "game_unit_daily_sections.inc"
};
#undef GAME_UNIT_DAILY_ENTRY
#undef GAME_UNIT_DAILY_SECTION
struct Range { std::uint32_t first, end, first2, end2; };
#define GAME_UNIT_DAILY_SECTION(name, first, end, first2, end2) Range{first, end, first2, end2},
#define GAME_UNIT_DAILY_ENTRY(...)
constexpr Range ranges[] = {
#include "game_unit_daily_sections.inc"
};
#undef GAME_UNIT_DAILY_ENTRY
#undef GAME_UNIT_DAILY_SECTION
static_assert(std::size(ranges) == section_count, "one range line per section, in the enum's order");

const SectionRun runs[section_count] = {nullptr, run_s2, run_s3, run_s4, run_s5, run_s6, run_s7};
const bool* const written[section_count] = {nullptr, &written_s2, &written_s3, &written_s4, &written_s5, &written_s6, &written_s7};

Section section_of(std::uint32_t pc) {
    for (const auto& entry : entries) if (entry.pc == pc) return entry.section;
    throw std::logic_error("0x1011c330's draft reached " + hex_address(pc) + ", which is no section entry");
}
unsigned parse_selection() {
    const char* text = std::getenv("CM_GAME_UNIT_DAILY_SECTIONS");
    unsigned mask = 0;
    if (!text || std::string_view(text) == "all") {
        for (Section n = s2; n < section_count; ++n) if (*written[n]) mask |= 1u << n;
        return mask;
    }
    std::string_view rest(text);
    while (!rest.empty()) {
        const auto comma = rest.find(',');
        const auto name = rest.substr(0, comma);
        rest = comma == std::string_view::npos ? std::string_view() : rest.substr(comma + 1);
        if (name == "none" || name.empty()) continue;
        Section n = s2;
        while (n < section_count && names[n] != name) ++n;
        if (n == section_count) throw std::runtime_error("CM_GAME_UNIT_DAILY_SECTIONS: no section " + std::string(name));
        if (!*written[n]) throw std::runtime_error("CM_GAME_UNIT_DAILY_SECTIONS: section " + std::string(name) + " is not written yet");
        mask |= 1u << n;
    }
    return mask;
}
unsigned selection() {
    static const unsigned mask = parse_selection();
    return mask;
}

}

std::uint32_t resume_generated(Daily& d, std::uint32_t pc) {
    d.sync();
    auto& s = d.c.s;
    // The link register is dead inside the body (the epilogue reloads it from the frame). 0 keeps the check's call trace from
    // pairing the dispatch of `pc` with the last callee's `bl` (the trace records dispatches whose link register lies in the unit).
    d.c.set_lr(0);
    struct Splicing {
        bool flag = game_unit_splicing;
        std::uint32_t sp = splice_sp, start = splice_start, reached = splice_reached;
        ~Splicing() { game_unit_splicing = flag; splice_sp = sp; splice_start = start; splice_reached = reached; }
    } restore;
    game_unit_splicing = true;
    splice_sp = d.c.sp();
    splice_start = pc;
    splice_reached = 0;
    s.pc = pc;
    run_until(s, splice_return);
    const auto reached = splice_reached;
    if (!reached) throw std::logic_error("0x1011c330's generated stretch from " + hex_address(pc) + " ended without a splice point");
    d.reload();
    return reached;
}

}

namespace cm::aot::game_unit {
using namespace daily;
void daily_pass(Cpu& c) {
    Daily d(c);
    guest::Frame frame(c, 0x1011c330, frame_size, frame_saves);
    const auto chosen = selection();
    // Invariant at every step: k holds what the registers hold (each step ends synced).
    auto pc = open(d);
    d.sync();
    while (pc != finished) {
        const auto section = section_of(pc);
        if (section == loop) {
            pc = next(d);
            d.sync();
        } else if (chosen >> section & 1) {
            d.reload();
            pc = runs[section](d, pc);
            d.sync();
        } else {
            pc = resume_generated(d, pc);
        }
    }
    close(d);
}
}
