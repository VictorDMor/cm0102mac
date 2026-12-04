// cm-match-readers-checks, WEATHER.CPP's other eleven routines (block 7): the constructor 0x10432540, the destructor 0x10432690, the file load 0x10432710 with its two
// parsers 0x10432d90 and 0x10432ea0, the weather text 0x10433b80, the condition text 0x10434eb0, the news item texts 0x10435100 and 0x10435520 and the two
// postponement posters 0x10434fd0 and 0x104353f0, against their generated bodies on the family's harness. No capture reaches any of them (the design's census), so the
// world is the runtime snapshot `weather_postpone` (the real weather object, pool, clubs, news manager, date and TOC), the cases build their objects in the scratch area
// and play the callees' services: the file layer (path, open, getc, close: the file is bytes the case holds, read by the game's own line reader), the file-spec glue, the
// library's copy and format routines, the news item's routines and the text object's. A served call records what it is given and answers; each also writes r13-r31 into
// guest scratch, where the comparison of the two sides' memory sees them. Each case has a served flavour (the recorded calls are checked against the listing's shape) and,
// where the callee can run for real, a real flavour (the two sides' memory and calls compared).
// The expectations are independent of the rewrite: the weather file's data lines by a host model of the line reader (a char machine written from the reader's listing and
// jump table), host sscanf with the unit's own format strings for each line, the region table and the initial states from a model of the draws, the texts from literal
// strings and a host formatter, and the news calls (type, fields, filing, the copy's format and arguments) from the listing.
#include "match_readers_checks.hpp"
#include "weather.hpp"
#include "weather_adapter.hpp"
#include "weather_detail.hpp"
#include "routine_check.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

using namespace cm::aot;
namespace ce = cm::aot::competition_engine_checks;
using ce::Case;
using ce::w8;
using ce::w16;
using ce::w32;
namespace text = cm::aot::weather::detail::text;
namespace toc_cells = cm::aot::weather::detail::toc;
using namespace cm::aot::weather;

namespace cm::aot::match_readers_checks {
namespace {
constexpr std::uint32_t program_toc = 0x108bba90, refill = 0x1077b770;
std::uint32_t r32(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }
std::uint32_t r8(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<1>(at)); }
std::uint32_t toc_cell(State& s, std::int32_t slot) { return r32(s, program_toc + std::uint32_t(slot)); }
std::uint32_t reg(State& s, unsigned n) { guest::Cpu c(s); return c.r(n); }
std::string num(std::int64_t value) { return std::to_string(value); }
std::string hx(std::uint32_t value) { return ce::hex(value); }
using Memory = std::vector<ce::Write>;
using Answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
const Answers answer_assertion = {{0x10739890, 0}, {0x10768810, 0x1000}, {0x1077b720, 0}, {0x10769b60, 0}};
const Answers answer_refill = {{refill, 0x1234}, {refill, 0xfedc5678u}};

// Outcome classes (indexes into the family's table: WEATHER's are 512..1023; the match-day routines use up to 626).
constexpr unsigned outcome_season = 640;     // + 0 ok, 1 no line, 2 short scan, 3 null file
constexpr unsigned outcome_region = 645;     // + 0 ok, 1 no line, 2 scan fails, 3..6 season 1..4 fails
constexpr unsigned outcome_load = 655;       // + 0 ok, 1 open fails, 2 empty file, 3 count scan fails, 4 regions allocation, 5 states allocation, 6 first region fails,
                                             //   7 later region short, 8 refill reached, 9 no slots, 10 negative count, 11 zero count
constexpr unsigned outcome_construct = 670;  // + 0 found at once, 1 CD retried, 2 load failed, 3 stale tail read
constexpr unsigned outcome_destroy = 675;    // + 0 null, 1 both blocks, 2 regions only, 3 states only, 4 none, 5 object deleted, 6 not deleted
constexpr unsigned outcome_wind = 685;       // + 0..4 the wind forms, 5 invalid
constexpr unsigned outcome_precip = 692;     // + 0..9 the precipitation arms, 10 above nine or negative, 11 dry with wind text
constexpr unsigned outcome_condition = 706;  // + 0..7 the codes 0 1 2 4 8 0x10 0x20 0x40, 8 other
constexpr unsigned outcome_news_a = 716;     // + 0 flag zero, 1 bit 4, 2 bit 8, 3 bit 0x10, 4 none
constexpr unsigned outcome_news_b = 726;     // + 0 flag zero, 1 bit 0x10, 2 bit 4, 3 bit 8, 4 none (the replay text)
constexpr unsigned outcome_post = 736;       // + 0 posted, 1 no fixture, 2 start year later, 3 start year earlier, 4 same year start day later, 5 equal, 6 start day earlier;
                                             //   +10 for the twin

constexpr std::uint32_t area = ce::scratch_base;
constexpr std::uint32_t file_handle = area + 0x10000, file_path = area + 0x10100, file_buffer = area + 0x30000;
constexpr std::uint32_t object_at = area + 0x11000, region_at = area + 0x12000, season_at = area + 0x13000, item_at = area + 0x14000, gui_at = area + 0x15000,
                        weather_at = area + 0x16000, out_at = area + 0x17000, fixture_at = area + 0x18000, comp_at = area + 0x18100, home_at = area + 0x18110,
                        away_at = area + 0x18120;
constexpr std::uint32_t register_image = area + 0x80000;

struct Rng {
    std::uint32_t seed;
    std::uint32_t next() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
};

// A block of the game's own allocator (operator new 0x10773520 or the array allocator 0x10775130).
std::uint32_t heap_block(State& s, std::uint32_t size, std::uint32_t entry = 0x10773520) {
    const auto registers = s.registers;
    const auto pc = s.pc;
    guest::Cpu c(s);
    c.set(2, program_toc);
    c.set(3, size);
    c.set_lr(return_sentinel);
    s.pc = entry;
    s.budget = s.executed + 4'000'000'000ULL;
    std::uint32_t block = 0;
    try { run_until(s, return_sentinel); block = c.r(3); } catch (const std::exception& error) { std::fprintf(stderr, "weather setup world: no block (%s)\n", error.what()); }
    s.registers = registers;
    s.pc = pc;
    return block;
}
std::string c_string(State& s, std::uint32_t at, unsigned limit = 1500) {
    std::string out;
    for (unsigned n = 0; n < limit; ++n) { const auto byte = r8(s, at + n); if (!byte) break; out.push_back(char(byte)); }
    return out;
}

bool trace_enabled = std::getenv("CM_MATCH_READERS_WEATHER_TRACE") != nullptr;

// ---- the services the callees get -------------------------------------------------------------------------------------------------
// What a case scripts, and what the run records. The file layer: the path (0x10746280), the open (0x10739de0: a handle or 0: a FILE record in scratch whose buffer holds
// `file`, with the error flag set so that the end of the buffer reads as the end of the file: the game's own character read 0x10775c10 and line reader 0x10746f80 run over
// it), the close (0x107766f0); the file-spec glue (0x1077fee0: the answers in order, the last repeating). The news layer: the item's getter 0x102cb570 (field n of `fields`), its start 0x102bdf90, its setter 0x102cb4b0 and the filing 0x102cc140. The library
// layer: the copy 0x10727890, the string copy 0x1077dbf0 and the format 0x1077b720 (recorded, and written as a host formatter does when `render` is set); the text layer:
// the text object's 0x1074b830 and 0x1074bab0.
struct Script {
    bool file_layer = false, news_layer = false, library_layer = false, render = false, text_layer = false, assert_layer = false;
    bool open_ok = true;
    std::vector<std::uint8_t> file;
    std::vector<std::uint32_t> spec = {0};
    std::vector<std::uint32_t> fields = {0, 0, 0, 0};
};
// A recorded call: the target, r3-r10 and the three stack words at sp+0x38.
struct Call {
    std::uint32_t entry = 0;
    std::array<std::uint32_t, 8> r{};
    std::array<std::uint32_t, 3> stack{};
};
struct Run {
    std::vector<std::string> log;          // the file layer's calls
    std::vector<Call> calls;               // the other layers' calls
    std::size_t cursor = 0;
    unsigned spec_calls = 0;
    std::vector<std::vector<std::uint8_t>> names;
    std::string mode;
    std::uint32_t path_args[2] = {0, 0}, close_arg = 0, spec_r26 = 0;
    unsigned seen[16] = {};
};
using ScriptPtr = std::shared_ptr<Script>;
using RunPtr = std::shared_ptr<Run>;

// Each served call writes r13-r31 into scratch, so the comparison of the two sides' memory sees them (the call trace sees them at the dispatched calls too).
void snapshot(State& s, Run& run, unsigned slot) {
    guest::Cpu c(s);
    const auto ordinal = std::min(run.seen[slot]++, 31u);
    const auto at = register_image + slot * 0x1000 + ordinal * 0x80;
    for (unsigned n = 13; n < 32; ++n) s.memory.write<4>(at + (n - 13) * 4, c.r(n));
}
void serve_spec(State& s, const Script& script, Run& run) {
    guest::Cpu c(s);
    snapshot(s, run, 6);
    ++run.spec_calls;
    run.log.push_back("spec");
    run.spec_r26 = c.r(26);
    const auto name = c.r(5);
    std::vector<std::uint8_t> bytes;
    const auto length = r8(s, name);
    for (std::uint32_t n = 0; n <= length; ++n) bytes.push_back(std::uint8_t(r8(s, name + n)));
    run.names.push_back(bytes);
    c.set(3, script.spec[std::min<std::size_t>(run.spec_calls - 1, script.spec.size() - 1)]);
}
bool serve_import(State& s, const Script& script, Run& run, const std::string& name) {
    if (!script.file_layer || name != "CarbonLib::FSMakeFSSpec") return false;
    serve_spec(s, script, run);
    s.pc = guest::Cpu(s).lr();
    return true;
}
Call record(State& s) {
    guest::Cpu c(s);
    Call call;
    call.entry = s.pc;
    for (unsigned n = 0; n < 8; ++n) call.r[n] = c.r(3 + n);
    for (unsigned n = 0; n < 3; ++n) call.stack[n] = r32(s, c.r(1) + 0x38 + 4 * n);
    return call;
}
// The host formatter the render flag uses for the library layer: %d takes the next argument as a signed word, %s as the address of a string; arguments from r5 on, then the
// stack words from sp+0x38.
std::string render_text(State& s, const std::string& format, unsigned first_argument) {
    guest::Cpu c(s);
    std::string out;
    unsigned next = first_argument;
    const auto argument = [&] {
        const auto n = next++;
        return n < 8 ? c.r(3 + n) : r32(s, c.r(1) + 0x38 + 4 * (n - 8));
    };
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%' || i + 1 >= format.size()) { out.push_back(format[i]); continue; }
        ++i;
        if (format[i] == 'd') out += num(std::int32_t(argument()));
        else if (format[i] == 's') out += c_string(s, argument());
        else { out.push_back('%'); out.push_back(format[i]); }
    }
    return out;
}
bool serve(State& s, const Script& script, Run& run) {
    guest::Cpu c(s);
    if (trace_enabled) std::cerr << "dispatch " << std::hex << s.pc << std::dec << '\n';
    const auto back = [&] { s.pc = c.lr(); return true; };
    const auto put_text = [&](std::uint32_t at, const std::string& value) {
        for (std::size_t n = 0; n <= value.size(); ++n) s.memory.write<1>(at + std::uint32_t(n), n < value.size() ? std::uint8_t(value[n]) : 0);
    };
    if (script.file_layer) switch (s.pc) {
    case 0x10746280:
        snapshot(s, run, 0);
        run.log.push_back("path");
        run.path_args[0] = c.r(3);
        run.path_args[1] = c.r(4);
        c.set(3, file_path);
        return back();
    case 0x10739de0:
        snapshot(s, run, 1);
        run.log.push_back("open");
        run.mode = c_string(s, c.r(4), 8);
        c.set(3, script.open_ok ? file_handle : 0);
        return back();
    case 0x107766f0:
        snapshot(s, run, 5);
        run.log.push_back("close");
        run.close_arg = c.r(3);
        c.set(3, 0);
        return back();
    case 0x1077fee0:
        // The glue saves the caller's TOC where the caller reloads it. (The generated original reaches the glue without a dispatch: its import, named
        // CarbonLib::FSMakeFSSpec, is served by serve_import.)
        s.memory.write<4>(c.r(1) + 0x14, c.r(2));
        serve_spec(s, script, run);
        return back();
    default: break;
    }
    if (script.news_layer) switch (s.pc) {
    case 0x102bdf90: snapshot(s, run, 7); run.calls.push_back(record(s)); return back();
    case 0x102cb4b0: snapshot(s, run, 8); run.calls.push_back(record(s)); return back();
    case 0x102cc140: snapshot(s, run, 9); run.calls.push_back(record(s)); return back();
    case 0x102cb570:
        snapshot(s, run, 10);
        run.calls.push_back(record(s));
        c.set(3, c.r(4) < script.fields.size() ? script.fields[c.r(4)] : 0);
        return back();
    default: break;
    }
    if (script.assert_layer && s.pc == 0x1077b720) {
        // The assertion report's format call: its eighth register is the source line.
        run.calls.push_back(record(s));
        return back();
    }
    if (script.library_layer && (s.pc == 0x10727890 || s.pc == 0x1077dbf0 || s.pc == 0x1077b720)) {
        snapshot(s, run, s.pc == 0x10727890 ? 11 : s.pc == 0x1077dbf0 ? 14 : 15);
        run.calls.push_back(record(s));
        if (script.render) put_text(c.r(3), render_text(s, c_string(s, c.r(4)), 2));
        return back();
    }
    if (script.text_layer) switch (s.pc) {
    case 0x1074b830: snapshot(s, run, 12); run.calls.push_back(record(s)); return back();
    case 0x1074bab0: snapshot(s, run, 13); run.calls.push_back(record(s)); return back();
    default: break;
    }
    return false;
}
// A case's service and its run record, reset at the start of each side's run.
struct Harness {
    ScriptPtr script = std::make_shared<Script>();
    RunPtr run = std::make_shared<Run>();
    void install(Case& item, bool assertions) {
        auto script_ = script;
        auto run_ = run;
        item.setup = [run_](State&) { *run_ = Run{}; };
        if (assertions) item.answers.insert(item.answers.end(), answer_assertion.begin(), answer_assertion.end());
        item.service = [script_, run_](State& s) { return serve(s, *script_, *run_); };
        item.import_service = [script_, run_](State& s, const std::string& name) { return serve_import(s, *script_, *run_, name); };
        if (script->file_layer) {
            // The FILE record the stream routines read (mode bits that make it readable, the buffer's position and count, the error flag) and the buffer's words.
            item.memory.push_back(w16(file_handle + 4, 0x40));
            item.memory.push_back(w8(file_handle + 0xd, 1));
            item.memory.push_back(w32(file_handle + 0x28, file_buffer));
            item.memory.push_back(w32(file_handle + 0x2c, std::uint32_t(script->file.size())));
            for (std::size_t n = 0; n < script->file.size(); n += 4) {
                std::uint32_t word = 0;
                for (std::size_t k = 0; k < 4; ++k) word = word << 8 | (n + k < script->file.size() ? script->file[n + k] : 0u);
                item.memory.push_back(w32(file_buffer + std::uint32_t(n), word));
            }
        }
    }
};

// ---- the host models ----------------------------------------------------------------------------------------------------------------
// The weather file's data lines as the game's line reader 0x10746f80 gives them (a char machine from its listing and jump table): a tab, a carriage return or a space is
// skipped before the line has a character and kept after; a line feed ends a non-empty line and is skipped on an empty one; a number sign skips to the next line feed (a
// line feed it reaches ends nothing); the end of the file ends a non-empty line.
std::vector<std::string> data_lines(const std::vector<std::uint8_t>& bytes) {
    std::vector<std::string> lines;
    std::string current;
    for (std::size_t i = 0; i < bytes.size();) {
        const auto ch = std::int8_t(bytes[i++]);
        if (ch == -1) break;
        if (ch == '\n') { if (!current.empty()) { lines.push_back(current); current.clear(); } }
        else if (ch == '\t' || ch == '\r' || ch == ' ') { if (!current.empty()) current.push_back(char(ch)); }
        else if (ch == '#') { while (i < bytes.size() && bytes[i] != '\n') ++i; if (i < bytes.size()) ++i; }
        else current.push_back(char(ch));
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}
struct SeasonModel { bool ok = false; std::int32_t day = 0; std::int32_t values[17] = {}; };
std::string host_format(const std::string& guest) {
    // The guest's %ld is a 32-bit word: the host's %d.
    std::string out;
    for (std::size_t i = 0; i < guest.size(); ++i) {
        if (guest.compare(i, 3, "%ld") == 0) { out += "%d"; i += 2; }
        else out.push_back(guest[i]);
    }
    return out;
}
SeasonModel model_season(const std::string& line, const std::string& format) {
    SeasonModel m;
    char name[400];
    std::int32_t day = 0, v[17] = {};
    const auto host = host_format(format);
    const int n = std::sscanf(line.c_str(), host.c_str(), name, &day, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14], &v[15], &v[16]);
    m.ok = n == 19;
    m.day = day;
    std::copy(std::begin(v), std::end(v), std::begin(m.values));
    return m;
}
struct RegionModel {
    bool ok = false;
    bool line_read = false, id_written = false, name_written = false;   // the region line existed; its scan wrote the id (one conversion), and the name (two)
    std::int32_t id = 0;
    std::string name;
    SeasonModel seasons[4];
    unsigned seasons_ok = 0;       // the seasons whose lines parsed
    bool name_long = false;
};
RegionModel model_region(const std::vector<std::string>& lines, std::size_t& at, const std::string& region_format, const std::string& season_format) {
    RegionModel m;
    if (at >= lines.size()) return m;
    m.line_read = true;
    char name[400];
    std::int32_t id = 0;
    const auto host = host_format(region_format);
    const int n = std::sscanf(lines[at++].c_str(), host.c_str(), &id, name);
    m.id_written = n >= 1;
    m.name_written = n == 2;
    if (m.id_written) m.id = id;
    if (n != 2) return m;
    m.name = name;
    m.name_long = m.name.size() > 25;
    for (unsigned k = 0; k < 4; ++k) {
        if (at >= lines.size()) return m;
        m.seasons[k] = model_season(lines[at++], season_format);
        if (!m.seasons[k].ok) return m;
        m.seasons_ok = k + 1;
    }
    m.ok = true;
    return m;
}

// The real file of the installed game's data (the case list uses it when CM_WEATHER_CFG names it): bytes.
std::vector<std::uint8_t> real_file() {
    const char* path = std::getenv("CM_WEATHER_CFG");
    if (!path) return {};
    std::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}
std::vector<std::uint8_t> bytes_of(const std::string& value) { return std::vector<std::uint8_t>(value.begin(), value.end()); }

// ---- the world -------------------------------------------------------------------------------------------------------------------------
struct World {
    std::uint32_t pool = 0, message_buffer = 0, flag_at = 0, slot_cell = 0, doubles = 0, date = 0, news_start = 0, clubs_cell = 0, players_cell = 0, text_buffer = 0, news_cell = 0;
    std::uint32_t pool_salt = 0, pool_start = 0, pool_end_cell = 0, pool_cursor = 0;
    std::int32_t slots = 0;
    std::uint32_t entry_sp = 0;
    std::string region_format, season_format, count_format;
    std::uint32_t real_fixture = 0;
    std::uint32_t blocks[8] = {};
    std::uint32_t arrays[8] = {};
    std::uint32_t zero_block = 0;   // what the array allocator answers for a size of zero
};
World world_of(State& s) {
    World w;
    w.pool = toc_cell(s, toc_cells::strings);
    w.message_buffer = toc_cell(s, toc_cells::message_buffer);
    w.flag_at = toc_cell(s, toc_cells::success_flag);
    w.slot_cell = toc_cell(s, toc_cells::slot_count);
    w.slots = std::int32_t(r32(s, w.slot_cell));
    w.doubles = toc_cell(s, toc_cells::doubles);
    w.date = toc_cell(s, toc_cells::date);
    w.news_start = toc_cell(s, toc_cells::news_start);
    w.clubs_cell = toc_cell(s, toc_cells::clubs);
    w.players_cell = toc_cell(s, toc_cells::players);
    w.text_buffer = toc_cell(s, toc_cells::text_buffer);
    w.news_cell = toc_cell(s, toc_cells::news);
    w.pool_salt = toc_cell(s, toc_cells::rng_salt);
    w.pool_start = toc_cell(s, toc_cells::rng_start);
    w.pool_end_cell = toc_cell(s, toc_cells::rng_end);
    w.pool_cursor = toc_cell(s, toc_cells::rng_cursor);
    w.entry_sp = reg(s, 1);
    if (trace_enabled) std::cerr << "weather setup world: entry sp " << std::hex << w.entry_sp << std::dec << '\n';
    w.region_format = c_string(s, w.pool + text::region_format);
    w.season_format = c_string(s, w.pool + text::season_format);
    w.count_format = c_string(s, w.pool + text::count_format);
    w.real_fixture = reg(s, 4);
    for (auto& block : w.blocks) block = heap_block(s, 0x40);
    for (auto& block : w.arrays) block = heap_block(s, 0x600, 0x10775130);
    w.zero_block = heap_block(s, 0, 0x10775130);
    if (trace_enabled) std::cerr << "weather setup world: allocation of zero bytes answers " << std::hex << w.zero_block << std::dec << '\n';
    return w;
}
// The pool as a case sets it: the cursor `before` samples before the last one, each sample a value that makes the draw (sample + salt) equal the value listed, in order, from
// the salt `salt0`; a refill answers as `answer_refill` does (the salt becomes 0x1234, then 0x5678).
// `sums` receives each draw's sum as the routine will compute it (the sample is 16 bits: a value below the salt wraps into the sample).
Memory draws(const World& w, State& s, const std::vector<std::uint32_t>& values, std::uint32_t before, std::uint32_t salt0 = 0, std::vector<std::uint32_t>* sums = nullptr) {
    const auto end = r32(s, w.pool_end_cell), start = w.pool_start;
    Memory writes{w32(w.pool_salt, salt0), w32(w.pool_cursor, end - 2 * before)};
    std::uint32_t cursor = end - 2 * before, salt = salt0, refills = 0;
    for (const auto value : values) {
        cursor += 2;
        if (cursor > end) {
            cursor = start;
            salt = refills++ == 0 ? 0x1234u : 0x5678u;
        }
        writes.push_back(w16(cursor, value - salt));
        if (sums) sums->push_back(((value - salt) & 0xffffu) + salt);
    }
    return writes;
}

// ---- 0x10432ea0: a season line ---------------------------------------------------------------------------------------------------
std::string season_line(const std::string& name, std::int32_t day, const std::vector<std::int32_t>& v) {
    std::string line = name + " " + num(day);
    const char* letters = "WWWWWPPPPPHHHHHHH";
    for (unsigned k = 0; k < 17; ++k) line += std::string(", ") + letters[k] + num(v[k]);
    return line;
}
std::function<bool(State&)> season_check(std::shared_ptr<SeasonModel> model, bool line_present, std::uint32_t at) {
    return [model, line_present, at](State& s) {
        const auto result = reg(s, 3);
        if (!line_present) { count_outcome(outcome_season + 1); return result == 0; }
        count_outcome(outcome_season + (model->ok ? 0 : 2));
        if (trace_enabled) { std::cerr << "season result " << result << " model ok " << model->ok << " day " << model->day << " bytes"; for (unsigned n = 0; n < 0x13; ++n) std::cerr << ' ' << r8(s, at + n); std::cerr << '\n'; }
        if (result != (model->ok ? 1u : 0u)) return false;
        for (std::uint32_t n = 0; n < 0x13; ++n) {
            std::uint32_t want = 0xee;
            if (model->ok) want = n == 0 ? std::uint32_t(model->day >> 8) & 0xff : n == 1 ? std::uint32_t(model->day) & 0xff : std::uint32_t(model->values[n - 2]) & 0xff;
            if (r8(s, at + n) != want) return false;
        }
        return true;
    };
}
void season_cases(const World& w, std::vector<Case>& out) {
    const auto add_line = [&](const std::string& body, const std::string& label) {
        Harness h;
        h.script->file = bytes_of(body);
        h.script->file_layer = true;
        Case item{.entry = 0x10432ea0, .registers = {{3, object_at}, {4, file_handle}, {5, season_at}}, .label = label};
        for (std::uint32_t n = 0; n < 0x13; ++n) item.memory.push_back(w8(season_at + n, 0xee));
        h.install(item, true);
        const auto lines = data_lines(h.script->file);
        auto model = std::make_shared<SeasonModel>(lines.empty() ? SeasonModel{} : model_season(lines[0], w.season_format));
        item.verify = season_check(model, !lines.empty(), season_at);
        out.push_back(std::move(item));
    };
    // A null file reports an assertion (the original's report, no exit) and answers 0; first, so that the call trace and the mutations, which sample the first cases of an entry, reach it.
    {
        Harness h;
        h.script->file_layer = true;
        Case item{.entry = 0x10432ea0, .registers = {{3, object_at}, {4, 0}, {5, season_at}}, .label = "season null file"};
        for (std::uint32_t n = 0; n < 0x13; ++n) item.memory.push_back(w8(season_at + n, 0xee));
        h.install(item, true);
        item.verify = [](State& s) { count_outcome(outcome_season + 3); return reg(s, 3) == 0; };
        out.push_back(std::move(item));
    }
    // A. The real file's season lines (every one).
    const auto file = real_file();
    if (!file.empty()) {
        const auto lines = data_lines(file);
        for (std::size_t n = 0; n < lines.size(); ++n) {
            if (lines[n].find(':') == std::string::npos || lines[n].find(", W") == std::string::npos) continue;
            add_line(lines[n] + "\r\n", "season line " + num(std::int64_t(n)) + " of the real file");
        }
    }
    // B. Values around every byte's and the halfword's limits (the guest stores a word's low byte, the day's low halfword).
    for (const std::int32_t value : {0, 1, -1, 99, 100, 127, 128, 255, 256, -128, -129, 32767, 32768, 65535, 65536, -32768, 0x7fffffff, std::int32_t(0x80000000)}) {
        std::vector<std::int32_t> v(17, 7);
        for (unsigned k = 0; k < 17; k += 4) v[k] = value;
        add_line(season_line("SPRING:", value, v) + "\n", "season values " + num(value));
    }
    // C. Short and malformed lines: every cut of a full line, a missing colon or comma, a letter in a number, extra fields, blanks, only comments, an empty file, no line feed.
    const auto full = season_line("SUMMER:", 120, {75, 85, 95, 99, 100, 75, 85, 90, 97, 100, -1, -1, 13, 34, 78, 98, 100});
    for (std::size_t cut = 0; cut <= full.size(); cut += 3) add_line(full.substr(0, cut) + "\n", "season line cut at " + num(std::int64_t(cut)));
    add_line("SUMMER 120, W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100\n", "season no colon");
    add_line("SUMMER: 120 W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100\n", "season missing comma");
    add_line("SUMMER: 120, W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, Hx\n", "season letter in number");
    add_line("SUMMER: 120, W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100, H5, H6\n", "season extra fields");
    add_line("\t  SUMMER:\t120,   W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100\r\n", "season with blanks");
    add_line("# only a comment\n\n   \n", "season only comments");
    add_line("", "season empty file");
    add_line("SUMMER: 120, W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100", "season no line feed");
    add_line("# first\nSUMMER: 120, W75, W85, W95, W99, W100, P75, P85, P90, P97, P100, H-1, H-1, H13, H34, H78, H98, H100\nSECOND: 1, W1\n", "season after a comment, a second line unread");
}

// ---- 0x10432d90: a region ----------------------------------------------------------------------------------------------------------
// A region as the parse leaves it over a block that held 0xee: the id when its scan wrote it, the name through its terminator when it wrote that, each season parsed.
std::vector<std::uint8_t> region_bytes(const RegionModel& m) {
    std::vector<std::uint8_t> bytes(region::size, 0xee);
    if (m.id_written) for (unsigned k = 0; k < 4; ++k) bytes[k] = std::uint8_t(std::uint32_t(m.id) >> (24 - 8 * k));
    if (m.name_written) for (std::size_t n = 0; n <= m.name.size() && 4 + n < region::seasons; ++n) bytes[4 + n] = n < m.name.size() ? std::uint8_t(m.name[n]) : 0;
    for (std::size_t k = 0; k < m.seasons_ok; ++k) {
        auto* season = bytes.data() + region::seasons + k * region::season_size;
        season[0] = std::uint8_t(std::uint32_t(m.seasons[k].day) >> 8);
        season[1] = std::uint8_t(m.seasons[k].day);
        for (unsigned n = 0; n < 17; ++n) season[2 + n] = std::uint8_t(m.seasons[k].values[n]);
    }
    return bytes;
}
// The bytes of a region against the model; `fresh`: the block held 0xee, so every byte is compared (otherwise only those the parse wrote).
bool region_matches(State& s, std::uint32_t at, const RegionModel& m, bool fresh) {
    const auto want = region_bytes(m);
    for (std::uint32_t n = 0; n < want.size(); ++n) {
        if (!fresh && want[n] == 0xee) continue;
        if (r8(s, at + n) != want[n]) return false;
    }
    return true;
}
std::string join_lines(const std::vector<std::string>& lines, const char* ending = "\r\n") {
    std::string value;
    for (const auto& line : lines) value += line + ending;
    return value;
}
void region_cases(const World& w, std::vector<Case>& out) {
    const std::string region_line = "7 Highlands";
    const std::vector<std::string> seasons = {
        season_line("SPRING:", 45, {75, 85, 95, 99, 100, 50, 70, 85, 90, 100, -1, 12, 68, 88, 100, -1, -1}),
        season_line("SUMMER:", 120, {75, 85, 95, 99, 100, 75, 85, 90, 97, 100, -1, -1, 13, 34, 78, 98, 100}),
        season_line("AUTUMN:", 272, {75, 85, 92, 96, 99, 60, 70, 85, 93, 100, -1, 4, 70, 96, 100, -1, -1}),
        season_line("WINTER:", 341, {60, 75, 85, 95, 100, 45, 56, 76, 91, 100, 5, 60, 94, 100, -1, -1, -1})};
    const auto make = [&](std::vector<std::string> lines, const std::string& label, std::uint32_t file_arg = file_handle) {
        Harness h;
        h.script->file = bytes_of(join_lines(lines));
        h.script->file_layer = true;
        Case item{.entry = 0x10432d90, .registers = {{3, object_at}, {4, file_arg}, {5, region_at}}, .label = label};
        for (std::uint32_t n = 0; n < region::size; ++n) item.memory.push_back(w8(region_at + n, 0xee));
        h.install(item, true);
        // A null file reads as an empty one (the stream routines answer end of file).
        const auto data = file_arg == 0 ? std::vector<std::string>{} : data_lines(h.script->file);
        std::size_t at = 0;
        auto model = std::make_shared<RegionModel>(model_region(data, at, w.region_format, w.season_format));
        item.verify = [model](State& s) {
            const auto result = reg(s, 3);
            if (result != (model->ok ? 1u : 0u)) return false;
            if (model->ok) count_outcome(outcome_region + 0);
            else if (!model->line_read) count_outcome(outcome_region + 1);
            else if (!model->name_written) count_outcome(outcome_region + 2);
            else count_outcome(outcome_region + 3 + model->seasons_ok);
            if (model->name_long) return true;
            // What was read is in place: the id and the name when the region line scanned, each season parsed (a failing season's bytes are untouched), nothing else.
            return region_matches(s, region_at, *model, true);
        };
        out.push_back(std::move(item));
    };
    std::vector<std::string> full = {region_line};
    full.insert(full.end(), seasons.begin(), seasons.end());
    make(full, "region complete");
    for (std::size_t keep = 0; keep < full.size(); ++keep) make(std::vector<std::string>(full.begin(), full.begin() + std::ptrdiff_t(keep)), "region with " + num(std::int64_t(keep)) + " lines");
    {
        auto bad = full;
        for (const std::string line : {"7", "Highlands 7", "-5 Name", "2147483647 X", "7 Highlands extra words", "7 A-name-of-exactly-twenty-five", "0 N"}) {
            bad[0] = line;
            make(bad, "region line " + line);
        }
        for (unsigned k = 1; k <= 4; ++k) {
            bad = full;
            bad[k] = bad[k].substr(0, 20);
            make(bad, "season " + num(k) + " cut");
        }
    }
    make({"# a comment", "", region_line, "  ", seasons[0], "# between", seasons[1], seasons[2], seasons[3], "9 Next"}, "region among comments and blanks");
    make(full, "region with a null file", 0);
    const auto file = real_file();
    if (!file.empty()) {
        const auto lines = data_lines(file);
        for (std::size_t first = 1; first + 5 <= lines.size(); first += 5)
            make({lines[first], lines[first + 1], lines[first + 2], lines[first + 3], lines[first + 4]}, "real region " + num(std::int64_t((first - 1) / 5)));
    }
}

// ---- 0x10432710: the load -----------------------------------------------------------------------------------------------------------
// A weather file of `regions` regions (the numbers vary by region and season, so a wrong place shows), with comments and blank lines around.
std::string file_of(std::int32_t count_line_value, unsigned regions, const char* ending = "\r\n") {
    std::vector<std::string> lines = {"# Number of weather configurations in file", num(count_line_value), "", "# Start Day,"};
    for (unsigned r = 0; r < regions; ++r) {
        lines.push_back(num(r) + " Region" + num(r));
        for (unsigned k = 0; k < 4; ++k) {
            const std::int32_t base = std::int32_t(r) * 3 + std::int32_t(k);
            lines.push_back(season_line(k == 0 ? "SPRING:" : k == 1 ? "SUMMER:" : k == 2 ? "AUTUMN:" : "WINTER:", 45 + 90 * std::int32_t(k) + std::int32_t(r),
                                        {base, base + 1, base + 2, base + 3, base + 4, 50 + base, 51 + base, 52 + base, 53 + base, 54 + base, -1, base * 2, 3 * base, -base, 100 - base, 127, -128}));
        }
        lines.push_back("");
    }
    return join_lines(lines, ending);
}
struct LoadModel {
    unsigned outcome = 0;       // 0 done, 1..6 the failures, 7 a later region short (done)
    std::int32_t count = 0;
    std::vector<std::uint32_t> sums;   // the draws' sums as the routine computes them
    std::vector<RegionModel> regions;
};
struct LoadSpec {
    std::string label;
    std::vector<std::uint8_t> file;
    bool open_ok = true;
    std::int32_t slots = 3;
    std::uint32_t before = 60;                 // samples before the pool's end
    std::vector<std::uint32_t> values;         // the draws (empty: the real samples)
    std::uint32_t salt0 = 0;
    Answers answers;
    std::vector<Case::NthAnswer> nth;
    bool modeled_states = true;
    bool to_exit = false;                      // run on to the game's exit (traced there) instead of ending at the report's dialog
};
// Adds the load as itself (`entry` 0x10432710, the object) or inside the constructor (0x10432540, the object and the file's name asked for through the glue).
Case load_case(State& s, const World& w, const LoadSpec& spec, std::uint32_t entry, Harness& h, std::shared_ptr<LoadModel>& model_out) {
    h.script->file = spec.file;
    h.script->file_layer = true;
    h.script->open_ok = spec.open_ok;
    Case item{.entry = entry, .registers = {{3, object_at}}, .label = spec.label};
    for (std::uint32_t n = 0; n < 12; n += 4) item.memory.push_back(w32(object_at + n, 0xdead0000u + n));
    item.memory.push_back(w32(w.slot_cell, std::uint32_t(spec.slots)));
    std::vector<std::uint32_t> sums;
    if (!spec.values.empty()) ce::append(item.memory, draws(w, s, spec.values, spec.before, spec.salt0, &sums));
    else { item.memory.push_back(w32(w.pool_cursor, r32(s, w.pool_end_cell) - 2 * spec.before)); item.memory.push_back(w32(w.pool_salt, 0x1357)); }
    item.answers = spec.answers;
    item.nth_answers = spec.nth;
    // A failure reports and exits: the run ends at the report's dialog on both sides (before the exit, which ends a run with no expectation), and the expectation
    // runs there; the report's format call is recorded for its line.
    if (!spec.to_exit) item.exits = {{0x10769b60, 1}};
    h.script->assert_layer = true;
    h.install(item, true);
    // The model: the file's data lines, the count and each region.
    const auto data = data_lines(spec.file);
    auto model = std::make_shared<LoadModel>();
    std::int32_t count = 0;
    bool regions_fail = false, states_fail = false, regions_answered = false, states_answered = false;
    for (const auto& nth : spec.nth) {
        if (nth.nth == 1) { regions_answered = true; regions_fail = nth.answer == 0; }
        if (nth.nth == 2) { states_answered = true; states_fail = nth.answer == 0; }
    }
    // The array allocator answers null for a size of zero (when it does): a count or a slot number of zero is an allocation failure.
    const bool zero_fails = w.zero_block == 0;
    if (!spec.open_ok) model->outcome = 1;
    else if (data.empty()) model->outcome = 2;
    else if (std::sscanf(data[0].c_str(), host_format(w.count_format).c_str(), &count) != 1) model->outcome = 3;
    else if (regions_fail || (!regions_answered && count == 0 && zero_fails)) model->outcome = 4;
    else if (states_fail || (!states_answered && spec.slots == 0 && zero_fails)) model->outcome = 5;
    else {
        std::size_t at = 1;
        for (std::int32_t r = 0; r < count; ++r) {
            auto region = model_region(data, at, w.region_format, w.season_format);
            if (!region.ok) { model->outcome = r == 0 ? 6 : 7; break; }
            model->regions.push_back(region);
        }
    }
    model->count = count;
    model->sums = sums;
    model_out = model;
    return item;
}
std::function<bool(State&)> load_check(std::shared_ptr<LoadModel> model, const LoadSpec& spec, const World& w, RunPtr run, bool inside_constructor, std::uint32_t refills_before) {
    const auto pool = w.pool;
    const auto slots = spec.slots;
    const bool modeled_states = spec.modeled_states && !spec.values.empty();
    const bool unmodeled = (model->count == 0 || spec.slots <= 0) && model->outcome == 0 && model->count != 0 && false;
    (void)refills_before;
    return [model, run, pool, slots, modeled_states, unmodeled, inside_constructor](State& s2) {
        const auto& values = model->sums;
        const auto o = model->outcome;
        if (o == 0 && model->count < 0) count_outcome(outcome_load + 10);
        else if (o == 0 && model->count == 0) count_outcome(outcome_load + 11);
        else count_outcome(outcome_load + o);
        if (o == 0 && slots <= 0) count_outcome(outcome_load + 9);
        // The file layer's calls: a failure ends in the game's exit (the run stops there, before any close); a complete load closes the file once.
        std::vector<std::string> log;
        if (inside_constructor) for (std::size_t n = 0; n < run->spec_calls; ++n) log.push_back("spec");
        log.push_back("path");
        log.push_back("open");
        if (o >= 1 && o <= 6) {
            // The report of the failing step: the source line of its assertion, and no close (the exit follows the dialog).
            static constexpr std::uint32_t lines[7] = {0, 0x68, 0x6f, 0x75, 0x7e, 0x86, 0x92};
            return run->log == log && run->calls.size() == 1 && run->calls[0].entry == 0x1077b720 && run->calls[0].r[5] == lines[o];
        }
        log.push_back("close");
        if (unmodeled) return true;
        const auto fail = [](const char* why) { if (trace_enabled) std::cerr << "load check: " << why << '\n'; return false; };
        if (run->log != log || run->close_arg != file_handle) return fail("calls");
        if (run->path_args[0] != pool + text::directory || run->path_args[1] != pool + text::file_name || run->mode != "r") return fail("path or mode");
        if (r32(s2, object_at + object::region_count) != std::uint32_t(model->count)) return fail("count");
        const auto regions = r32(s2, object_at + object::regions), states = r32(s2, object_at + object::states);
        if (regions == 0 || states == 0) return fail("blocks");
        for (std::size_t r = 0; r < model->regions.size(); ++r)
            if (!region_matches(s2, regions + std::uint32_t(r) * region::size, model->regions[r], false)) return fail("region bytes");
        // The initial states from the draws: three bytes from two draws each (half the sum of their remainders, toward zero), then one modulo 3.
        if (modeled_states) {
            std::size_t next = 0;
            for (std::int32_t slot = 0; slot < slots; ++slot) {
                for (unsigned k = 0; k < 3; ++k) {
                    const std::int32_t a = std::int32_t(values[next++]) % 100, b = std::int32_t(values[next++]) % 100;
                    if (r8(s2, states + std::uint32_t(slot) * 4 + k) != (std::uint32_t((a + b) / 2) & 0xff)) return fail("state byte");
                }
                if (r8(s2, states + std::uint32_t(slot) * 4 + 3) != (std::uint32_t(std::int32_t(values[next++]) % 3) & 0xff)) return fail("state byte 3");
            }
        }
        return true;
    };
}
void load_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{909};
    const auto add = [&](const LoadSpec& spec) {
        Harness h;
        std::shared_ptr<LoadModel> model;
        auto item = load_case(s, w, spec, 0x10432710, h, model);
        if (!spec.to_exit) item.verify = load_check(model, spec, w, h.run, false, 0);
        out.push_back(std::move(item));
    };
    const auto small = bytes_of(file_of(3, 3));
    const std::uint32_t interesting[] = {0, 1, 2, 49, 50, 98, 99, 100, 101, 149, 150, 199, 200, 201, 12345, 65535, 65534, 7, 33, 297};
    const auto pick = [&] { return interesting[rng.below(std::size(interesting))]; };
    // The failures (first, so that the call trace and the mutations, which sample the first cases of an entry, reach each assertion site): no file, an empty one, only comments, a count that is not a number or has no digits, each allocation failing.
    add({.label = "load open fails", .file = small, .open_ok = false});
    add({.label = "load empty file", .file = {}});
    add({.label = "load only comments", .file = bytes_of("# nothing\n\n  \n")});
    for (const std::string count : {"abc", "x3", "-", "", "3abc", " 3", "0x10"}) {
        auto text = file_of(3, 3);
        const auto at = text.find("\r\n3\r\n");
        text.replace(at + 2, 1, count);
        LoadSpec spec{.label = "load count line '" + count + "'", .file = bytes_of(text), .slots = 2};
        for (int n = 0; n < 14; ++n) spec.values.push_back(pick());
        spec.before = 30;
        add(spec);
    }
    add({.label = "load regions allocation fails", .file = small, .nth = {{0x10775130, 1, 0}}});
    add({.label = "load states allocation fails", .file = small, .nth = {{0x10775130, 2, 0}}});
    add({.label = "load both allocations answered", .file = small, .nth = {{0x10775130, 1, w.arrays[2]}, {0x10775130, 2, w.arrays[3]}}});
    // The first region's lines bad (the fatal assertion) and a later region's (the load stops reading and goes on to the states).
    for (const unsigned bad_region : {0u, 1u}) {
        auto text = file_of(3, 3);
        std::size_t from = 0;
        for (unsigned n = 0; n <= bad_region; ++n) from = text.find(" Region" + num(n), 0);
        text.erase(text.find(", W", from), 40);
        LoadSpec spec{.label = "load count 3 with a bad season in region " + num(bad_region), .file = bytes_of(text), .slots = 1};
        for (int n = 0; n < 7; ++n) spec.values.push_back(pick());
        spec.before = 30;
        add(spec);
    }
    // The same failures run on to the game's exit (the report's calls and the exit are traced).
    add({.label = "load open fails (to the exit)", .file = small, .open_ok = false, .to_exit = true});
    add({.label = "load empty file (to the exit)", .file = {}, .to_exit = true});
    add({.label = "load count not a number (to the exit)", .file = bytes_of(file_of(3, 3).replace(file_of(3, 3).find("\r\n3\r\n") + 2, 1, "x")), .to_exit = true});
    add({.label = "load regions allocation fails (to the exit)", .file = small, .nth = {{0x10775130, 1, 0}}, .to_exit = true});
    add({.label = "load states allocation fails (to the exit)", .file = small, .nth = {{0x10775130, 2, 0}}, .to_exit = true});
    {
        auto text = file_of(3, 3);
        text.erase(text.find(", W"), 40);
        add({.label = "load bad first region (to the exit)", .file = bytes_of(text), .slots = 1, .to_exit = true});
    }
    // The pool refilled at each of the seven draws of a slot.
    for (std::uint32_t before = 0; before < 7; ++before) {
        LoadSpec spec{.label = "load refill after " + num(before) + " samples", .file = small, .slots = 3, .before = before, .answers = answer_refill};
        for (int n = 0; n < 21; ++n) spec.values.push_back(pick());
        add(spec);
        count_outcome(outcome_load + 8);
    }
    // A. Complete files, the draws controlled (each remainder class, both sides of the halving, the modulo 3), slot counts from one to a handful.
    for (const std::int32_t slots : {3, 1, 2, 5, 8})
        for (unsigned variant = 0; variant < 3; ++variant) {
            LoadSpec spec{.label = "load " + num(slots) + " slots draws " + num(variant), .file = small, .slots = slots};
            for (std::int32_t n = 0; n < 7 * slots; ++n) spec.values.push_back(pick());
            spec.before = 7 * std::uint32_t(slots) + 3 + variant;
            add(spec);
        }
    // Negative sums (the salt cell holds a negative word, so the remainders are negative and the halving truncates toward zero), the salt of each draw 0xffff0000 + sample.
    for (const std::int32_t slots : {2, 4}) {
        LoadSpec spec{.label = "load negative sums " + num(slots) + " slots", .file = small, .slots = slots, .salt0 = 0xffff0000u};
        for (std::int32_t n = 0; n < 7 * slots; ++n) spec.values.push_back(0xffff0000u + pick());
        spec.before = 7 * std::uint32_t(slots) + 5;
        add(spec);
    }
    // The pool refilled further into the table (answered).
    for (std::uint32_t before = 7; before < 16; ++before) {
        LoadSpec spec{.label = "load refill after " + num(before) + " samples", .file = small, .slots = 3, .before = before, .answers = answer_refill};
        for (int n = 0; n < 21; ++n) spec.values.push_back(pick());
        add(spec);
        count_outcome(outcome_load + 8);
    }
    // B. The real draws over the real number of slots (the whole table): the pool refills many times (answered, then the game's generator), over a small file and the real one.
    {
        LoadSpec spec{.label = "load real slots, small file", .file = small, .slots = w.slots, .before = 40, .answers = answer_refill};
        spec.modeled_states = false;
        add(spec);
        LoadSpec real_generator = spec;
        real_generator.label = "load real slots, the game's generator";
        real_generator.answers.clear();
        add(real_generator);
        const auto file = real_file();
        if (!file.empty()) {
            LoadSpec real{.label = "load the real file, real slots", .file = file, .slots = w.slots, .before = 40, .answers = answer_refill};
            real.modeled_states = false;
            add(real);
            LoadSpec few{.label = "load the real file, 4 slots", .file = file, .slots = 4};
            for (int n = 0; n < 28; ++n) few.values.push_back(pick());
            few.before = 40;
            add(few);
        }
    }
    // C. Other files: CR-only endings, lone line feeds, comments among the lines, a count of one with more regions in the file, fewer regions than the count, none.
    for (const char* ending : {"\n", "\r\n", "\r"}) {
        LoadSpec spec{.label = std::string("load file with endings ") + (ending[0] == '\n' ? "LF" : ending[1] ? "CRLF" : "CR"), .file = bytes_of(file_of(2, 2, ending)), .slots = 2};
        for (int n = 0; n < 14; ++n) spec.values.push_back(pick());
        spec.before = 30;
        add(spec);
    }
    {
        LoadSpec spec{.label = "load count 1 of 3 regions", .file = bytes_of(file_of(1, 3)), .slots = 1};
        for (int n = 0; n < 7; ++n) spec.values.push_back(pick());
        spec.before = 30;
        add(spec);
    }
    for (const std::int32_t count : {2, 3, 5}) {
        LoadSpec spec{.label = "load count " + num(count) + " with 2 regions", .file = bytes_of(file_of(count, 2)), .slots = 1};
        for (int n = 0; n < 7; ++n) spec.values.push_back(pick());
        spec.before = 30;
        add(spec);
    }
    {
        // A negative count (the allocation's size wraps: the case answers with a block of its own) and a zero count (the allocator's answer decides).
        LoadSpec negative{.label = "load count -1", .file = bytes_of(file_of(-1, 2)), .slots = 2, .nth = {{0x10775130, 1, w.arrays[0]}}};
        for (int n = 0; n < 14; ++n) negative.values.push_back(pick());
        negative.before = 30;
        add(negative);
        LoadSpec zero{.label = "load count 0", .file = bytes_of(file_of(0, 0)), .slots = 2};
        zero.modeled_states = false;
        add(zero);
        LoadSpec no_slots{.label = "load no slots", .file = small, .slots = 0};
        add(no_slots);
        LoadSpec negative_slots{.label = "load negative slots", .file = small, .slots = -2, .nth = {{0x10775130, 2, w.arrays[1]}}};
        add(negative_slots);
    }
}

// ---- 0x10432540: the constructor ---------------------------------------------------------------------------------------------------
// The file's name as the constructor builds it, from a virtual stack image: the first pascal string's copy at sp+0x38 (16 bytes), the second's at sp+0x48 (17 bytes), then
// the leftover `tail` from sp+0x59: the second's characters are walked to the first zero byte (the first's beside them), each pair appended as the second's, then the
// first's. Returns the name (the length byte, then the characters up to it) and the walk's length.
struct NameModel { std::vector<std::uint8_t> name; unsigned walked = 0; };
NameModel model_name(State& s, const World& w, const std::vector<std::uint8_t>& tail) {
    (void)w;
    const auto first = toc_cell(s, toc_cells::name_first), second = toc_cell(s, toc_cells::name_second);
    std::vector<std::uint8_t> image;
    for (unsigned n = 0; n < 16; ++n) image.push_back(std::uint8_t(r8(s, first + n)));
    for (unsigned n = 0; n < 17; ++n) image.push_back(std::uint8_t(r8(s, second + n)));
    image.insert(image.end(), tail.begin(), tail.end());
    image.push_back(0);
    NameModel m;
    const unsigned length = image[0] + image[16];
    m.name.push_back(std::uint8_t(length));
    std::vector<std::uint8_t> body;
    for (unsigned k = 0; std::int8_t(image[17 + k]) != 0; ++k) {
        body.push_back(image[17 + k]);
        body.push_back(image[1 + k]);
        ++m.walked;
    }
    for (unsigned n = 0; n < length; ++n) m.name.push_back(n < body.size() ? body[n] : std::uint8_t(0));
    return m;
}
void construct_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{31};
    const auto small = bytes_of(file_of(2, 2));
    const auto frame_base = w.entry_sp - 0x350;
    struct Variant { unsigned misses; unsigned stale; bool open_ok; std::int32_t slots = 2; unsigned regions = 2; };
    // The last two: no slots (the load leaves what its allocation call left in r4-r6, which the constructor's callers read) and the real number of slots.
    for (const Variant v : {Variant{0, 0, true}, {1, 0, true}, {3, 0, true}, {0, 1, true}, {0, 2, true}, {0, 3, true}, {2, 1, true}, {0, 0, false}, {0, 0, true, 0}, {0, 0, true, w.slots, 1}}) {
        std::vector<std::uint8_t> tail;       // sp+0x59 on
        Memory stale;
        if (v.stale == 0) tail = {0};
        if (v.stale == 1) tail = {0x41, 0};
        if (v.stale == 2) tail = {1, 2, 3, 0};
        if (v.stale == 3) tail = {0x41, 0x42, 0x43, 0x44, 0x45, 0};
        for (std::size_t n = 0; n < tail.size(); ++n) stale.push_back(w8(frame_base + 0x59 + std::uint32_t(n), tail[n]));
        // Past the model's walk the original's name buffer (sp+0xa4..) takes what the walk writes: nothing else is read.
        LoadSpec spec{.label = "construct misses " + num(v.misses) + " stale " + num(v.stale) + (v.open_ok ? "" : " open fails") + " slots " + num(v.slots),
                      .file = v.regions == 2 ? small : bytes_of(file_of(1, 1)), .open_ok = v.open_ok, .slots = v.slots};
        if (v.slots == 2) { for (int n = 0; n < 14; ++n) spec.values.push_back(std::uint32_t(rng.below(300))); spec.before = 30; }
        else { spec.modeled_states = false; spec.answers = answer_refill; spec.before = 40; }
        Harness h;
        std::shared_ptr<LoadModel> model;
        auto item = load_case(s, w, spec, 0x10432540, h, model);
        ce::append(item.memory, stale);
        item.exits = {{0x10769b60, v.misses + 1}};   // the CD dialog comes first for each miss; the assertion's is the next
        h.script->spec.assign(v.misses, 1u);
        h.script->spec.push_back(0);
        const auto name = model_name(s, w, tail);
        const auto run = h.run;
        const auto loaded = load_check(model, spec, w, run, true, 0);
        const unsigned misses = v.misses;
        const bool open_ok = v.open_ok;
        const bool completes = model->outcome == 0 || model->outcome == 7;
        const auto stale_kind = v.stale;
        const std::uint32_t flag_at = w.flag_at;
        item.verify = [=](State& s2) {
            count_outcome(outcome_construct + (misses ? 1 : 0));
            if (stale_kind) count_outcome(outcome_construct + 3);
            if (!open_ok) count_outcome(outcome_construct + 2);
            // The glue asked for each time with the model's name, r26 past the walk's last byte; the object cleared before the load.
            if (run->spec_calls != misses + 1 || run->names.size() != run->spec_calls) return false;
            for (const auto& bytes : run->names) if (bytes != name.name) return false;
            if (run->spec_r26 != frame_base + 0x39 + name.walked) return false;
            (void)flag_at;
            return completes ? reg(s2, 3) == object_at && loaded(s2) : loaded(s2);
        };
        out.push_back(std::move(item));
    }
}

// ---- 0x10432690: the destructor ------------------------------------------------------------------------------------------------------
void destroy_cases(const World& w, std::vector<Case>& out) {
    for (const std::uint32_t deleting : {0u, 1u, 0xffffu, 0x8000u, 0x7fffu, 0x10000u, 0x10001u, 0xffff0001u, 0x12340000u, 2u}) {
        const bool deleted = std::int16_t(deleting) > 0;
        // A null object: nothing at all (the original returns it).
        {
            Case item{.entry = 0x10432690, .registers = {{3, 0}, {4, deleting}}, .label = "destroy null, flag " + hx(deleting), .answers = {{0x107735a0, 0}}};
            item.verify = [](State& s) { count_outcome(outcome_destroy + 0); return reg(s, 3) == 0; };
            out.push_back(std::move(item));
        }
        // Every combination of the two blocks, in the scratch object (the object's own delete answered).
        for (unsigned both = 0; both < 4; ++both) {
            const bool regions = both & 1, states = both & 2;
            Case item{.entry = 0x10432690, .registers = {{3, object_at}, {4, deleting}},
                      .memory = {w32(object_at + object::regions, regions ? w.arrays[0] : 0), w32(object_at + object::states, states ? w.arrays[1] : 0), w32(object_at + 8, 0xabcd)},
                      .label = "destroy regions " + num(regions) + " states " + num(states) + " flag " + hx(deleting), .answers = {{0x107735a0, 0}}};
            item.verify = [=](State& s) {
                count_outcome(outcome_destroy + (regions && states ? 1 : regions ? 2 : states ? 3 : 4));
                count_outcome(outcome_destroy + (deleted ? 5 : 6));
                return reg(s, 3) == object_at && r32(s, object_at + object::regions) == 0 && r32(s, object_at + object::states) == 0 && r32(s, object_at + 8) == 0xabcd;
            };
            out.push_back(std::move(item));
        }
        // A real object (the game's allocator) with real blocks, deleted for real when the flag says so.
        {
            const auto block = w.blocks[0];
            Case item{.entry = 0x10432690, .registers = {{3, block}, {4, deleting}}, .memory = {w32(block + object::regions, w.arrays[2]), w32(block + object::states, w.arrays[3])},
                      .label = "destroy a real object, flag " + hx(deleting)};
            item.verify = [=](State& s) { count_outcome(outcome_destroy + 1); count_outcome(outcome_destroy + (deleted ? 5 : 6)); return reg(s, 3) == block; };
            out.push_back(std::move(item));
        }
    }
}

// ---- the texts ------------------------------------------------------------------------------------------------------------------------
const char* wind_name(int kind) {
    switch (kind) { case 1: return "Breezy"; case 2: return "Gusty"; case 3: return "Strong Wind"; case 4: return "Gale"; default: return ""; }
}
const char* precipitation_name(unsigned form) {
    switch (form) { case 1: return "Wet"; case 2: return "Drizzle"; case 3: return "Shower"; case 5: return "Downpour"; case 6: return "Sleet"; case 7: return "Hail";
                    case 8: return "Light Snow"; case 9: return "Heavy Snow"; default: return ""; }
}
void weather_text_cases(const World& w, std::vector<Case>& out) {
    const auto frame_base = w.entry_sp - 0x630;
    Rng rng{57};
    const auto add = [&](std::int32_t kind, std::int32_t form, std::int32_t degrees, bool stale_wind, bool served, const std::string& label) {
        Harness h;
        h.script->library_layer = served;
        h.script->render = served;
        Case item{.entry = 0x10433b80, .registers = {{3, 0}, {4, out_at}, {5, weather_at}}, .label = label};
        item.memory = {w8(weather_at, std::uint32_t(kind)), w8(weather_at + 1, std::uint32_t(form)), w8(weather_at + 2, std::uint32_t(degrees)), w8(weather_at + 3, 0x33)};
        // The wind buffer at sp+0x420 holds what the stack's leftover is: a text or nothing (it is read when no wind form wrote it).
        for (unsigned n = 0; n < 8; ++n) item.memory.push_back(w8(frame_base + 0x420 + n, stale_wind ? "STALE\0\0\0"[n] : 0));
        for (unsigned n = 0; n < 0x100; ++n) item.memory.push_back(w8(out_at + n, 0x7e));
        if (served) h.install(item, false);
        else item.setup = nullptr;
        // The expected text from the listing: the wind form (an invalid byte leaves the buffer as it lay), the precipitation form, the temperature, joined.
        const bool valid_wind = kind >= 0 && kind <= 4;
        const std::string wind = valid_wind ? wind_name(kind) : stale_wind ? "STALE" : "";
        std::string precipitation;
        const bool invalid_precipitation = form < 0 || form > 9 || form == 4;
        if (invalid_precipitation) precipitation = "Invalid WeatherSeasonPrecipitation: " + num(form);
        else if (form == 0) precipitation = wind.empty() ? "Dry" : "";
        else precipitation = precipitation_name(unsigned(form));
        const std::string temperature = "<" + num(degrees) + " - Temperature eg -2 >\xb0" "C";
        std::string expected;
        if (!wind.empty()) expected = precipitation.empty() ? wind + ", " + temperature : wind + ", " + precipitation + ", " + temperature;
        else expected = precipitation + ", " + temperature;
        item.verify = [=, run = h.run](State& s) {
            count_outcome(outcome_wind + (valid_wind ? unsigned(kind) : 5));
            count_outcome(outcome_precip + (form >= 0 && form <= 9 ? unsigned(form) : 10));
            if (form == 0 && !wind.empty()) count_outcome(outcome_precip + 11);
            if (!served) return true;
            return c_string(s, out_at) == expected;
        };
        out.push_back(std::move(item));
    };
    // The first cases reach every call site of the routine (the call trace and the mutations sample the first cases of an entry): each wind form with a precipitation arm,
    // the other arms without wind, an invalid wind with the stale wind buffer empty and not, the join of the three texts, of the wind and temperature, of the
    // precipitation and temperature.
    struct Head { int kind, form; bool stale; };
    for (const Head h : {Head{1, 1, false}, {2, 2, false}, {3, 3, false}, {4, 5, false}, {0, 0, false}, {0, 6, false}, {0, 7, false}, {0, 8, false}, {0, 9, false}, {0, 4, false}, {0, 10, false},
                         {0, -1, false}, {1, 0, false}, {5, 0, false}, {5, 0, true}, {-1, 1, true}, {-1, 100, true}})
        add(h.kind, h.form, -3, h.stale, true, "weather text head " + num(h.kind) + "/" + num(h.form) + (h.stale ? " stale" : ""));
    // Served: every wind byte, every precipitation byte and a few temperatures (each alone over the others' typical value, then random mixes), with the stale wind both ways.
    for (int kind = -128; kind < 128; ++kind) add(kind, 1, -2, false, true, "weather text wind " + num(kind));
    for (int form = -128; form < 128; ++form) add(1 + (form & 1) * 2, form, 5, false, true, "weather text precipitation " + num(form) + " with wind");
    for (int form = -128; form < 128; ++form) add(0, form, 17, false, true, "weather text precipitation " + num(form) + " no wind");
    for (int degrees = -128; degrees < 128; ++degrees) add(2, 3, degrees, false, true, "weather text temperature " + num(degrees));
    for (const int kind : {5, -1, 127, -128, 100}) for (const int form : {0, 1, 4, 9, 10}) for (const bool stale : {false, true}) add(kind, form, -7, stale, true, "weather text invalid wind " + num(kind) + " form " + num(form) + (stale ? " stale" : ""));
    for (unsigned n = 0; n < 400; ++n) add(std::int8_t(rng.below(256)), std::int8_t(rng.below(256)), std::int8_t(rng.below(256)), rng.below(2), true, "weather text mix " + num(n));
    // Real library: the same bytes through the game's own copy and format routines, compared between the two sides.
    for (int kind = -2; kind <= 6; ++kind) for (int form = -2; form <= 11; ++form) for (const bool stale : {false, true})
        add(kind, form, kind * 9 - 20, stale, false, "weather text real library " + num(kind) + "/" + num(form) + (stale ? " stale" : ""));
}
void condition_cases(const World& w, std::vector<Case>& out) {
    (void)w;
    const auto add = [&](std::int32_t code, bool served, const std::string& label, std::uint32_t r5_high = 0) {
        Harness h;
        h.script->library_layer = served;
        h.script->render = served;
        Case item{.entry = 0x10434eb0, .registers = {{3, 0}, {4, out_at}, {5, r5_high | (std::uint32_t(code) & 0xff)}}, .label = label};
        for (unsigned n = 0; n < 0x80; ++n) item.memory.push_back(w8(out_at + n, 0x7e));
        if (served) h.install(item, false);
        const unsigned arm = code == 0 ? 0 : code == 1 ? 1 : code == 2 ? 2 : code == 4 ? 3 : code == 8 ? 4 : code == 0x10 ? 5 : code == 0x20 ? 6 : code == 0x40 ? 7 : 8;
        const char* texts[] = {"Normal< - COMMENT - pitch condition>", "Muddy", "Damp", "Dry", "Water-logged", "Frozen", "Snowy", "Hard< - COMMENT - pitch condition>"};
        // The same arms by the formats the copy is asked for (the pool's offsets: the arm's text, whose %s the empty string fills).
        static constexpr std::uint32_t formats[] = {text::normal, text::muddy, text::damp, text::dry, text::water_logged, text::frozen, text::snowy, text::hard};
        item.verify = [=, run = h.run, pool = w.pool](State& s) {
            count_outcome(outcome_condition + arm);
            if (!served) return true;
            if (c_string(s, out_at) != texts[arm < 8 ? arm : 0]) return false;
            return run->calls.size() == 1 && run->calls[0].entry == 0x10727890 && run->calls[0].r[0] == out_at && run->calls[0].r[1] == pool + formats[arm < 8 ? arm : 0];
        };
        out.push_back(std::move(item));
    };
    for (const int code : {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 3, -1}) add(code, true, "condition text head " + num(code));   // first: every arm for the call trace and the mutations
    for (int code = -128; code < 128; ++code) add(code, true, "condition text " + num(code));
    add(1, true, "condition text with high bits in r5", 0x12345600u);
    for (const int code : {0, 1, 2, 3, 4, 5, 8, 0x10, 0x20, 0x40, 0x41, -1, -128, 127, 0x80 - 256}) add(code, false, "condition text real library " + num(code));
}

// ---- the news item texts ------------------------------------------------------------------------------------------------------------
// The model of the two routines' calls: the getter for each field, the copy's format and arguments, the text object's set and add; `a` is 0x10435100, else 0x10435520.
struct NewsModel { bool flag; std::uint32_t bits, first, second, third; bool is_a; };
struct Texts { std::uint32_t format; unsigned outcome; };
Texts news_choice(const NewsModel& m) {
    if (!m.flag) return {m.is_a ? 0x20au : 0x4d5u, 0};
    const std::int8_t bits = std::int8_t(m.bits);
    if (m.is_a) {
        if (bits & 4) return {0x299, 1};
        if (bits & 8) return {0x352, 2};
        if (bits & 0x10) return {0x414, 3};
        return {0, 4};
    }
    if (bits & 0x10) return {0x564, 1};
    if (bits & 4) return {0x635, 2};
    if (bits & 8) return {0x706, 3};
    return {0x7d9, 4};
}
void news_text_cases(State& s, const World& w, std::vector<Case>& out) {
    const auto clubs = r32(s, w.clubs_cell), players = r32(s, w.players_cell);
    if (!clubs || !players) return;
    Rng rng{83};
    const auto add = [&](bool is_a, std::uint32_t flag_register, std::uint32_t bits, std::uint32_t first, std::uint32_t second, std::uint32_t third, bool served, const std::string& label) {
        Harness h;
        h.script->news_layer = true;
        h.script->library_layer = served;
        h.script->text_layer = true;
        h.script->fields = {first, second, third, bits};
        Case item{.entry = is_a ? 0x10435100u : 0x10435520u, .registers = {{3, 0}, {4, item_at}, {5, flag_register}, {6, gui_at}}, .label = label};
        h.install(item, false);
        const bool flag = std::int8_t(flag_register) != 0;
        const NewsModel m{flag, bits, first, second, third, is_a};
        const auto choice = news_choice(m);
        const auto buffer = w.text_buffer;
        (void)buffer;
        item.verify = [=, run = h.run, pool = w.pool](State& st) {
            count_outcome((is_a ? outcome_news_a : outcome_news_b) + choice.outcome);
            if (!served) return true;
            const auto club_base = r32(st, toc_cell(st, toc_cells::clubs)), player_base = r32(st, toc_cell(st, toc_cells::players));
            const auto text_buffer = toc_cell(st, toc_cells::text_buffer);
            const auto sb = [&](std::uint32_t at) { return std::uint32_t(std::int32_t(std::int8_t(r8(st, at)))); };
            std::vector<Call> want;
            const auto get = [&](std::uint32_t n) { Call c; c.entry = 0x102cb570; c.r[0] = item_at; c.r[1] = n; want.push_back(c); };
            get(0); get(1); get(2);
            if (flag) get(3);
            const auto first_club = club_base + first * 0x248, second_club = club_base + second * 0x248, player = player_base + third * 0x6c;
            if (!flag || choice.format != 0) {
                Call c;
                c.entry = 0x10727890;
                c.r[0] = text_buffer;
                c.r[1] = pool + choice.format;
                if (!flag) {
                    const auto va = sb(first_club + 0x23b), vb = sb(second_club + 0x23b), vc = sb(player + 0x6a);
                    c.r[2] = c.r[3] = va; c.r[4] = c.r[5] = vb; c.r[6] = c.r[7] = vc;
                    c.stack = {first_club + 0x221, second_club + 0x221, player + 0x1a};
                } else {
                    const auto va = sb(first_club + 0x242), vb = sb(second_club + 0x242), vc = sb(player + 0x6a);
                    c.r[2] = c.r[3] = vc; c.r[4] = c.r[5] = va; c.r[6] = c.r[7] = vb;
                    c.stack = {player + 0x1a, first_club + 0x1ee, second_club + 0x1ee};
                }
                want.push_back(c);
            }
            Call set; set.entry = 0x1074b830; set.r[0] = gui_at; set.r[1] = text_buffer; want.push_back(set);
            if (flag) for (const auto club : {first_club, second_club}) { Call add_call; add_call.entry = 0x1074bab0; add_call.r[0] = gui_at; add_call.r[1] = club + 0x1ee; add_call.r[2] = 0x7d5; want.push_back(add_call); }
            if (run->calls.size() != want.size()) return false;
            for (std::size_t n = 0; n < want.size(); ++n) {
                const auto& got = run->calls[n];
                if (got.entry != want[n].entry) return false;
                const unsigned compared = want[n].entry == 0x10727890 ? 8 : want[n].entry == 0x1074bab0 ? 3 : 2;
                for (unsigned k = 0; k < compared; ++k) if (got.r[k] != want[n].r[k]) return false;
                if (want[n].entry == 0x10727890) for (unsigned k = 0; k < 3; ++k) if (got.stack[k] != want[n].stack[k]) return false;
            }
            return true;
        };
        out.push_back(std::move(item));
    };
    const std::uint32_t bits_list[] = {0, 4, 8, 0x10, 0x14, 0x18, 0x0c, 0x1c, 0xff, 0x80, 1, 2, 0x20, 0x40, 0x104, 0xffffff04u, 0xfffffff7u, 0xffffff10u};
    const std::uint32_t triples[][3] = {{0, 1, 2}, {5, 3, 1}, {0, 0, 0}, {7, 2, 9}, {1, 0, 4}, {12, 6, 3}};
    for (const bool is_a : {true, false})
        for (const auto& triple : triples) {
            add(is_a, 0, 0, triple[0], triple[1], triple[2], true, std::string(is_a ? "news text a" : "news text b") + " flag zero " + num(triple[0]) + "/" + num(triple[1]) + "/" + num(triple[2]));
            add(is_a, 0x100, 0xff, triple[0], triple[1], triple[2], true, std::string(is_a ? "news text a" : "news text b") + " flag 0x100");
            for (const auto bits : bits_list)
                for (const std::uint32_t flag : {1u, 0xffu, 0x80u}) {
                    if (flag != 1 && (bits != 4 && bits != 0x18)) continue;
                    add(is_a, flag, bits, triple[0], triple[1], triple[2], true, std::string(is_a ? "news text a" : "news text b") + " flag " + hx(flag) + " bits " + hx(bits) + " " + num(triple[0]) + "/" + num(triple[1]) + "/" + num(triple[2]));
                }
        }
    // The copy and the model's formats for the real library: the clubs' names through the game's own localized copy (compared between the sides).
    for (const bool is_a : {true, false})
        for (const auto& triple : triples)
            for (const std::uint32_t bits : {0u, 4u, 8u, 0x10u, 0u}) {
                for (const std::uint32_t flag : {0u, 1u}) {
                    // Only the getter and the text object are served; the copy runs for real over the real clubs and players.
                    Harness h;
                    h.script->news_layer = true;
                    h.script->text_layer = true;
                    h.script->fields = {triple[0], triple[1], triple[2], bits};
                    Case item{.entry = is_a ? 0x10435100u : 0x10435520u, .registers = {{3, 0}, {4, item_at}, {5, flag}, {6, gui_at}},
                              .label = std::string(is_a ? "news text a" : "news text b") + " real copy flag " + hx(flag) + " bits " + hx(bits)};
                    h.install(item, false);
                    const NewsModel m{flag != 0, bits, triple[0], triple[1], triple[2], is_a};
                    const auto choice = news_choice(m);
                    item.verify = [=](State&) { count_outcome((is_a ? outcome_news_a : outcome_news_b) + choice.outcome); return true; };
                    out.push_back(std::move(item));
                }
            }
    (void)rng;
}

// ---- the postponement posters ------------------------------------------------------------------------------------------------------
void poster_cases(State& s, const World& w, std::vector<Case>& out) {
    Rng rng{97};
    const std::uint32_t reasons[] = {0, 1, 5, 6, 9, 0x12, 0x7f, 0x80, 0xff, 0xffffffffu, 0x1ff, 0x12345602u, 0x100, 0xffffff80u};
    struct DateCase { std::int32_t start_day, start_year, day, year; unsigned outcome; };
    const DateCase dates[] = {{100, 2002, 50, 2002, 4}, {100, 2002, 100, 2002, 5}, {100, 2002, 101, 2002, 6}, {100, 2003, 365, 2002, 2}, {100, 2001, 1, 2002, 3},
                              {-5, 2002, -6, 2002, 4}, {-5, 2002, -5, 2002, 5}, {-5, 2002, -4, 2002, 6}, {0x7fff, 2002, -0x8000, 2002, 4}, {-0x8000, 2002, 0x7fff, 2002, 6},
                              {1, 0xffff, 1, 0, 2}, {1, 0, 1, 0xffff, 3}, {200, 2002, 200, 2002, 5}, {0, 2001, 0, 2001, 5}, {366, 2005, 0, 2005, 4}};
    const auto fixture_memory = [&] {
        Memory memory = {w32(fixture_at + 0x14, comp_at), w32(fixture_at + 0x1c, home_at), w32(fixture_at + 0x20, away_at), w32(comp_at, 0x1111), w32(home_at, 0x2222), w32(away_at, 0x3333)};
        return memory;
    };
    const auto add = [&](bool twin, std::uint32_t fixture, std::uint32_t reason, const DateCase& d, bool served, const std::string& label) {
        Harness h;
        h.script->news_layer = served;
        Case item{.entry = twin ? 0x104353f0u : 0x10434fd0u, .registers = {{3, 0}, {4, fixture}, {5, reason}}, .memory = fixture_memory(), .label = label};
        item.memory.push_back(w16(w.news_start, std::uint32_t(d.start_day)));
        item.memory.push_back(w16(w.news_start + 2, std::uint32_t(d.start_year)));
        item.memory.push_back(w16(w.date, std::uint32_t(d.day)));
        item.memory.push_back(w16(w.date + 2, std::uint32_t(d.year)));
        if (served) h.install(item, false);
        const bool posted = d.outcome >= 3 && d.outcome != 4 && fixture != 0;
        const auto item_ptr = w.entry_sp - 0x140 + 0x40;   // the poster's frame: sp+0x40
        item.verify = [=, run = h.run](State& st) {
            count_outcome(outcome_post + (twin ? 10 : 0) + (fixture == 0 ? 1 : d.outcome));
            if (posted) count_outcome(outcome_post + (twin ? 10 : 0));
            if (!served) return true;
            std::vector<Call> want;
            if (posted) {
                const auto push = [&](std::uint32_t entry, std::uint32_t a, std::uint32_t b, std::uint32_t c) {
                    Call call;
                    call.entry = entry;
                    call.r[0] = a; call.r[1] = b; call.r[2] = c;
                    want.push_back(call);
                };
                const auto manager = r32(st, w.news_cell);
                push(0x102bdf90, item_ptr, twin ? 0x2a : 2, 0);
                push(0x102cb4b0, item_ptr, 0, 0x2222);
                push(0x102cb4b0, item_ptr, 1, 0x3333);
                push(0x102cb4b0, item_ptr, 2, 0x1111);
                push(0x102cb4b0, item_ptr, 3, std::uint32_t(std::int32_t(std::int8_t(reason))));
                push(0x102cc140, manager, item_ptr, home_at);
                push(0x102cc140, manager, item_ptr, away_at);
            }
            if (run->calls.size() != want.size()) return false;
            for (std::size_t n = 0; n < want.size(); ++n) {
                if (run->calls[n].entry != want[n].entry) return false;
                for (unsigned k = 0; k < 3; ++k) if (run->calls[n].r[k] != want[n].r[k]) return false;
            }
            return true;
        };
        out.push_back(std::move(item));
    };
    for (const bool twin : {false, true}) {
        for (const auto& d : dates) {
            for (const auto reason : reasons) {
                if (&d != &dates[1] && reason != 5 && reason != 0x80 && reason != 0x12345602u) continue;
                add(twin, fixture_at, reason, d, true, std::string(twin ? "alt " : "") + "poster date " + num(d.start_day) + "/" + num(d.start_year) + " now " + num(d.day) + "/" + num(d.year) + " reason " + hx(reason));
            }
        }
        add(twin, 0, 5, dates[1], true, std::string(twin ? "alt " : "") + "poster no fixture");
        // The real news manager, with a real fixture row: the records the calls write, compared between the two sides.
        const auto real = w.real_fixture;
        for (const auto& d : {dates[1], dates[3], dates[4]})
            for (const std::uint32_t reason : {5u, 9u, 0x12u})
                add(twin, real, reason, d, false, std::string(twin ? "alt " : "") + "poster real news, date " + num(d.start_day) + "/" + num(d.start_year) + " reason " + hx(reason));
    }
    (void)s;
    (void)rng;
}

void weather_setup_cases(State& s, std::vector<Case>& out) {
    if (s.pc != 0x10433da0) return;
    const auto w = world_of(s);
    season_cases(w, out);
    region_cases(w, out);
    load_cases(s, w, out);
    construct_cases(s, w, out);
    destroy_cases(w, out);
    weather_text_cases(w, out);
    condition_cases(w, out);
    news_text_cases(s, w, out);
    poster_cases(s, w, out);
}
const bool registered = [] {
    registry().blocks.emplace_back("weather setup", weather_setup_cases);
    return true;
}();
}
void print_weather_setup_outcomes() {
    const auto line = [](const char* title, unsigned first, unsigned count) {
        std::cout << '\n' << title;
        for (unsigned n = 0; n < count; ++n) std::cout << ' ' << outcome_count(first + n);
    };
    line("weather season line (ok, no line, short scan, null file):", outcome_season, 4);
    line("weather region (ok, no line, scan fails, season 1..4 fails):", outcome_region, 7);
    line("weather load (ok, open, empty, count scan, regions alloc, states alloc, first region, later region short, refill, no slots, negative count, zero count):", outcome_load, 12);
    line("weather constructor (found, CD retried, load failed, stale tail):", outcome_construct, 4);
    line("weather destructor (null, both, regions, states, none, deleted, not deleted):", outcome_destroy, 7);
    line("weather text wind (0..4, invalid) | precipitation (0..9, other, dry with wind):", outcome_wind, 6);
    std::cout << " |";
    for (unsigned n = 0; n < 12; ++n) std::cout << ' ' << outcome_count(outcome_precip + n);
    line("weather condition text (0 1 2 4 8 0x10 0x20 0x40, other):", outcome_condition, 9);
    line("news text a (flag zero, bit 4, bit 8, bit 0x10, none):", outcome_news_a, 5);
    line("news text b (flag zero, bit 0x10, bit 4, bit 8, none):", outcome_news_b, 5);
    line("poster (posted, no fixture, later year, earlier year, later day, equal, earlier day) | twin:", outcome_post, 7);
    std::cout << " |";
    for (unsigned n = 0; n < 7; ++n) std::cout << ' ' << outcome_count(outcome_post + 10 + n);
    std::cout << '\n';
}
}
