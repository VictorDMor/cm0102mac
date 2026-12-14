// Enter the shipping pages through real call sites and a CFM vector.
// Script only services outside the routine being compared.
#include "support/commentary_input.hpp"
#include "support/commentary_files.hpp"
#include "support/commentary_queue.hpp"
#include "support/commentary_source.hpp"
#include "support/commentary_expansion.hpp"
#include "match_event_adapter.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"
#include "string_core_adapter.hpp"
#include <string_view>

namespace {
using namespace cm::checks::commentary;
using namespace cm::checks::event_fixture;
using namespace cm::semantic_io_checks;
namespace event = cm::aot::match_event;

constexpr Word vector_call = 0x10781320;
constexpr Names names{199, 3};
const loading::Source source_file{.data = "=1,1,0,0,0,3,0,0,0\n>10,700,\nG <P>\nR <D>\n",
                                  .first_language = 6, .language = 6, .previous = 6};
Word subject = 0;
Services* active = nullptr;
unsigned paths = 0, callers = 0, interruptions = 0, controls = 0, redirects = 0, bounds = 0;
std::set<Word> roots;

bool expanding() { return subject == expansion::live_entry || subject == expansion::report_entry; }

bool service(State& s) {
    switch (s.pc) {
    case 0x10206210: case 0x10206470: case 0x102064e0:
    case 0x100c7a50: case 0x104769d0: case 0x10476ec0: case 0x10728ac0:
    case 0x10740620: case 0x10740e10: case 0x10741130: case 0x10741770: case 0x10741a80:
    case 0x10741da0: case 0x10746760: case 0x107467a0: case 0x10746e80: case 0x10770d20: case 0x1077dc60:
        if (!expanding()) return false;
        active->call(s, s.pc, s.r<4>(4128));
        return true;
    case loading::entry:
        if (subject != construction::entry) return false;
        [[fallthrough]];
    case 0x10742740: case 0x1077f6a0: case 0x1077f670: case 0x10775c10:
    case 0x107751b0: case 0x10775130: case 0x1077dda0: case 0x1077dbf0: case 0x10739890:
    case 0x10768810: case 0x10769b60: case 0x1077b720:
    case 0x10746280: case 0x10739de0: case 0x10777f10: case 0x10775fe0: case 0x10776360:
    case 0x107766f0: case 0x10777cc0:
    case 0x107735a0: case 0x1077dbd0: case 0x10746a30: case 0x10742b00: case 0x10742b80:
    case 0x100d06f0: case 0x100cb590: case 0x107465f0: case 0x1077b770:
    case 0x1076d1e0: case 0x100cbf60: case 0x10727890:
        active->call(s, s.pc, s.r<4>(4128));
        return true;
    default: return false;
    }
}

Word answer(State& s, Word target, unsigned number) {
    if (expanding()) return expansion::ReplyText{}(s, target, number);
    if (subject == construction::entry) return construction::reply(s, target, number);
    if (subject == loading::entry) return source_file(s, target, number);
    switch (target) {
    case 0x10746280: case 0x10739de0: case 0x10777f10: case 0x10775fe0: case 0x10776360:
    case 0x107766f0: case 0x10777cc0:
        return history::Files{}(s, target, number);
    case 0x107735a0: return 0;
    case 0x1077dbd0: return text_length(s, target, number);
    case 0x10746a30: return 500;
    case 0x10742b00: case 0x10742b80: return 1;
    case 0x1076d1e0: return 0x12348002;
    case 0x100cbf60: s.memory.write<4>(s.r<4>(16), s.r<4>(24)); return 1;
    case 0x10727890: s.memory.write<4>(s.r<4>(12), s.r<4>(16)); return 17;
    default: return names(s, target, number);
    }
}

std::unique_ptr<State> prepare(Word entry) {
    auto s = input(entry);
    switch (entry) {
    case expansion::live_entry: case expansion::report_entry: {
        auto text = expansion::prepare(entry == expansion::live_entry, "<P1> <P2c> <T> <D> <N> <Rf>");
        text->memory.write<1>(weights + 4, 's');
        return text;
    }
    case construction::entry: return construction::initial(1, 3);
    case loading::entry:
        // The generated page inlines the language getter. Let both routes
        // read its actual byte and compare those reads in the effects log.
        s = source_file.prepare();
        s->memory.write<1>(toc - 0x35ac, source_file.language);
        return s;
    case history::writer: case history::reader: return history::Files{}.prepare(entry);
    case 0x101ff140: s->wr<4>(16, 1); break;
    case 0x101ff180:
        s->wr<4>(16, 0x9f40);
        s->memory.write<1>(catalog, 0x80);
        break;
    case 0x10201ef0: return playback("one|two|three");
    case 0x102036f0:
        s->wr<4>(16, packet);
        s->memory.write<1>(queue + 0x10, 5);
        s->memory.write<4>(toc - 0x7bb0, other);
        break;
    case 0x10206210: return names.prepare(1, 1);
    case 0x10206470:
        s->wr<4>(16, packet);
        s->memory.write<4>(packet, 0x617c6200);
        break;
    case 0x102064e0:
        s->wr<4>(16, 0);
        s->memory.write<1>(toc - 0x35ac, 4);
        s->memory.write<4>(toc - 0x52c0, other);
        s->memory.write<4>(toc - 0x7ab4, fixture + 0x100);
        s->memory.write<4>(fixture + 0x100, weights);
        s->memory.write<4>(queue + 0x40, 5);
        break;
    default: throw std::logic_error("Missing commentary input");
    }
    return s;
}

struct Session {
    State& state;
    // Direct calls from generated pages can reach an owner before the
    // dispatcher. Select only these roots, leaving the other modules at
    // their call boundaries for the deterministic service probe.
    RoutineChecker select{[](Word entry) { return entry == subject; }, 0, 0};
    Session(State& s, Services& services, Effects& effects) : state(s) {
        require(!dispatch_probe && !active && !routine_checker, "Unexpected nested commentary probe");
        active = &services;
        // The generated archive reader calls fread in place. Ask that
        // owner to decline so the service probe sees the dependency.
        s.stream_io_original = true;
        if (expanding()) s.string_original = s.formatted_output_original = true;
        if (subject == loading::entry) {
            s.allocator_original = s.stream_buffer_original = s.string_original = true;
            s.formatted_output_original = s.integer_parsing_original = true;
        }
        routine_checker = &select;
        dispatch_probe = service;
        effects.state = &s;
        s.memory.date_observer = &effects;
    }
    ~Session() {
        state.memory.date_observer = nullptr;
        routine_checker = nullptr;
        dispatch_probe = nullptr;
        active = nullptr;
    }
};

void execute(State& s, Word back, Services& services, Effects& effects, const std::string& label) {
    Session observe(s, services, effects);
    try { run_until(s, back); }
    catch (const std::runtime_error& error) {
        if (!services.plan.stop_at || std::string_view(error.what()) != "Interrupted commentary service")
            throw std::runtime_error(label + " at " + hex_address(s.pc) + " " + error.what());
        require(services.calls.size() == services.plan.stop_at, "Unexpected interrupted dependency");
        return;
    }
    require(!services.plan.stop_at && s.pc == back && s.r<4>(4) == stack, "Bad commentary return");
}

void check(Word entry, Word from, bool interrupt = false, Word redirect = 0) {
    subject = entry;
    const auto index = std::find(event::routes.begin(), event::routes.end(), entry) - event::routes.begin();
    const auto label = hex_address(entry) + " from " + hex_address(from);
    const auto back = from && from != vector_call ? from + 4 : return_sentinel;
    auto source = prepare(entry);
    if (redirect) source->memory.write<4>(expansion::table + ('D' - 'C') * 4, redirect);
    source->pc = from ? from : entry;
    if (from == vector_call) {
        source->memory.write<4>(fixture + 0x400, entry);
        source->memory.write<4>(fixture + 0x404, toc);
        source->wr<4>(48, fixture + 0x400);
    }
    auto original = clone(*source);
    auto& reference = match_event_diagnostics(*original);
    reference.original = true;
    const Plan plan{.reply = answer, .stop_at = unsigned(interrupt)};
    Services expected(plan);
    Effects reads;
    execute(*original, back, expected, reads, label + " original");
    require(reference.original_calls.at(index) == 1 && !reference.calls[index] &&
            reference.original_body == 0 && !reference.dispatch_escapes, label + " original");
    require((entry == 0x101ff180) == expected.calls.empty(), label + " missing service");
    const Image image(*original);
    const bool profile = match_pc_profile_enabled();
    for (bool per_entry : {false, true}) {
        auto state = clone(*source);
        auto& d = match_event_diagnostics(*state);
        d.entry_original[index] = per_entry;
        Services actual(plan);
        Effects accesses;
        execute(*state, back, actual, accesses, label + (per_entry ? " selected" : " default"));
        const auto difference = compare_trace(expected.calls, actual.calls);
        require(difference.empty(), label + " " + difference);
        require(reads.bytes == accesses.bytes && reads.callbacks == accesses.callbacks, label + " I/O order");
        image.compare(*state, label);
        const bool rewritten = !per_entry && !profile;
        require(d.calls[index] == rewritten && d.original_calls[index] == per_entry &&
                d.profile_original_calls[index] == (!per_entry && profile) &&
                d.returns[index] == (rewritten && !interrupt) && d.faults[index] == (rewritten && interrupt) &&
                !d.budget_stops[index] && !d.transfers[index] && !d.terminations[index] &&
                !d.original_body && !d.dispatch_escapes && d.entry_original[index] == per_entry,
                label + " wrong route or outcome");
        require(rewritten ? state->executed < original->executed : state->executed == original->executed,
                label + " original accounting");
    }
    if (redirect) { ++redirects; return; }
    if (interrupt) { ++interruptions; return; }
    ++paths;
    if (from == vector_call) return;
    callers += bool(from);

    // No probe. An original root must stop before its first instruction,
    // even when the page can invoke its owner directly at the call site.
    source->budget = unsigned(bool(from));
    auto& forced = match_event_diagnostics(*source);
    forced.entry_original[index] = true;
    try { run_until(*source, back); }
    catch (const std::runtime_error& error) {
        require(std::string_view(error.what()) == "Native instruction budget exhausted" &&
                source->pc == entry && source->r<4>(4128) == back && source->executed == source->budget + 1 &&
                forced.original_calls[index] == 1 && !forced.calls[index] && !forced.original_body,
                label + " missed original stop");
        ++controls;
        return;
    }
    throw std::runtime_error(label + " ignored original selection");
}

void exercise(Word entry, std::initializer_list<Word> sites) {
    require(roots.insert(entry).second, "Duplicate entry");
    check(entry, 0);
    check(entry, vector_call);
    if (entry != 0x101ff180) check(entry, 0, true);
    for (auto pc : sites) check(entry, pc);
}

void unterminated_qualifier(bool live) {
    subject = live ? expansion::live_entry : expansion::report_entry;
    const auto index = std::ranges::find(event::routes, subject) - event::routes.begin();
    for (bool original : {true, false}) {
        auto s = prepare(subject);
        // All 65,536 possible offsets map to the same non-terminating byte.
        constexpr Word source = fixture + 0x70000;
        s->memory.copy_in(source - 0x8000, std::vector<std::uint8_t>(0x10000, '{'));
        s->memory.write<4>(weights + (live ? 0x104 : 0x108), source);
        s->budget = 70000;
        auto& d = match_event_diagnostics(*s);
        d.original = original;
        const Plan plan{.reply = answer};
        Services services(plan);
        Effects effects;
        Session observe(*s, services, effects);
        try { run_until(*s, return_sentinel); }
        catch (const std::runtime_error& error) {
            const auto loop = live ? 0x10203344u : 0x10204688u;
            const auto native = !original && !match_pc_profile_enabled();
            require(std::string_view(error.what()) == "Native instruction budget exhausted" &&
                    s->pc >= loop && s->pc < loop + 0x2c && d.calls.at(index) == native &&
                    d.budget_stops[index] == native && !d.faults[index] && !d.returns[index] &&
                    !d.original_body && !d.dispatch_escapes, "Unexpected qualifier stop");
            ++bounds;
            continue;
        }
        throw std::runtime_error("Unterminated qualifier returned");
    }
}

struct TextChange final : StringBoundaryObserver {
    unsigned calls = 0, returns = 0;
    bool change = false;
    void enter(const State&, Word entry, bool) override {
        require(entry == 0x1077dbd0, "Unexpected text service");
        ++calls;
    }
    void leave(State& s, Word, bool) override {
        if (++returns == 1 && change) s.memory.write<2>(queue + 0x32, 1);
    }
};

// Run the actual string owner and its generated counterpart. In particular
// a declining string owner must not count a call twice, and a changed line
// must become visible before the next byte of commentary is consumed.
void measure_lines() {
    enum class Path { normal, all_original, single_original, resume, observe, change };
    constexpr unsigned length = 5;
    static_assert(string_core_entries[length] == 0x1077dbd0);
    for (auto path : {Path::normal, Path::all_original, Path::single_original, Path::resume, Path::observe, Path::change}) {
        auto a = playback("one|two|three"), b = clone(*a);
        match_event_diagnostics(*a).original = true;
        TextChange expected, actual;
        expected.change = actual.change = path == Path::change;
        for (auto* s : {a.get(), b.get()}) {
            if (path == Path::all_original) s->string_original = true;
            if (path == Path::single_original) s->string_entry_original[length] = true;
            if (path == Path::resume) s->string_original_resume = string_core_entries[length];
            if (path == Path::observe || path == Path::change)
                s->string_observer = s == a.get() ? &expected : &actual;
            run_until(*s, return_sentinel);
            s->string_observer = nullptr;
        }
        Image(*a).compare(*b, "Commentary string selection");
        require(a->string_calls == b->string_calls && a->string_original_calls == b->string_original_calls &&
                !b->string_original_resume && expected.calls == actual.calls && actual.calls == actual.returns,
                "Incorrect length dispatch or callback count");
        const auto generated = path == Path::all_original || path == Path::single_original;
        require(generated ? b->string_original_calls[length] && !b->string_calls[length]
                          : b->string_calls[length] && !b->string_original_calls[length],
                "Incorrect string selection");
        if (path == Path::observe || path == Path::change)
            require(actual.calls > 1 && actual.calls == b->string_calls[length], "Missing text callbacks");
        if (path == Path::change)
            require(b->memory.read<2>(queue + 0x32) == 1, "Text callback did not change the variant");
    }
}
} // namespace

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile mode");
    measure_lines();
    exercise(construction::entry, {0x101d2c8c, 0x10294be4});
    exercise(loading::entry, {0x101feff0});
    exercise(0x101ff140, {0x101d3e94, 0x10294d24, 0x10295338});
    exercise(0x101ff180, {0x101cce9c, 0x101ccf6c});
    exercise(0x10201ef0, {0x101cce88, 0x101ccf58});
    exercise(expansion::live_entry, {0x1028dbe4, 0x1028e02c, 0x1028e068, 0x102902b8});
    exercise(expansion::report_entry, {0x1029507c});
    check(expansion::live_entry, 0, false, 0x10203678);
    check(expansion::report_entry, 0, false, 0x10203fa0);
    unterminated_qualifier(true);
    unterminated_qualifier(false);
    exercise(0x102036f0, {0x101cce38});
    exercise(history::writer, {0x1029f06c});
    exercise(history::reader, {0x10294cac});
    exercise(0x10206210, {0x102024d0, 0x1020267c, 0x10203994, 0x10203b04, 0x10290814, 0x1029087c,
                          0x102908e8, 0x10290964, 0x102909d0, 0x10291034, 0x10291098, 0x10299430,
                          0x10299530, 0x10299608, 0x102996ac, 0x10299744, 0x1030ba70, 0x1030bd6c});
    exercise(0x10206470, {0x10202490, 0x1020263c});
    exercise(0x102064e0, {0x10202c64, 0x10202d28, 0x10204020, 0x102040ac});
    require(roots == std::set<Word>(event::commentary_entries.begin(), event::commentary_entries.end()),
            "Missing commentary entry");
    std::cout << "Commentary routes profile=" << profile << " entries=" << roots.size()
              << " callers=" << callers << " returned=" << paths << " interrupted=" << interruptions
              << " controls=" << controls << " redirected=" << redirects << " bounded=" << bounds << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
