#include "compat/match/event_owners.hpp"
#include "support/match_event_input.hpp"
#include <fstream>
#include <set>
namespace cm::aot {bool match_event_reference(State&);}
namespace {
using namespace cm::semantic_io_checks;
using namespace cm::checks::event_fixture;
constexpr std::array<std::uint32_t,9> ends{0x101e31a0,0x101fea8c,0x101ff5ec,0x101ffb68,0x10201078,0x102010c0,0x10201180,0x10201e30,0x10201ee4};
using Function=void(*)(State&,SemanticDependencyDispatch*,SemanticGuestObserver*);
constexpr Function methods[]{selection::actor_address,selection::ball_cell_side,selection::qualify_event,selection::sample_event_jitter,selection::select_transition,selection::same_actor_pair,selection::compatible_actor_context,selection::emit_event,selection::classify_event};
struct Trace:SemanticGuestObserver{std::vector<std::uint32_t> order;std::vector<std::pair<std::uint32_t,std::uint8_t>> forced;std::vector<std::array<std::uint32_t,3>> registers;void before_step(State& s,std::uint32_t pc)override{if(s.executed<s.budget){for(auto [site,cr]:forced)if(site==pc)s.wr<1>(2304,cr);for(auto m:registers)if(m[0]==pc)s.wr<4>(m[1]*4,m[2]);order.push_back(pc);}}};
thread_local Trace* original_trace=nullptr;
struct Event{std::uint32_t target,continuation;decltype(State::registers) before,after;bool operator==(const Event&)const=default;};
struct LiveRead {
    std::uint32_t at;
    unsigned occurrence;
    std::uint32_t value;

    void install(Effects& effects) const {
        effects.on_read = [change = *this](State& s, Effects& log, std::uint32_t address, unsigned size) mutable {
            if (address != change.at || log.mutated || --change.occurrence) return;
            log.mutated = true;
            if (size == 1) s.memory.write<1>(address, change.value);
            else if (size == 2) s.memory.write<2>(address, change.value);
            else if (size == 4) s.memory.write<4>(address, change.value);
            else throw std::runtime_error("Unsupported live event field");
        };
    }
};
struct Options{std::optional<LiveRead> change;std::vector<std::uint32_t> draws{0};std::array<std::uint32_t,2> sides{1,0};bool own_negative=false,child_negative=false;unsigned interrupt=0,child_entry=5;std::uint32_t reaction=0;std::vector<unsigned> reactions;std::vector<std::array<std::uint32_t,3>> registers;std::vector<std::pair<std::uint32_t,std::uint8_t>> forced;};
constexpr unsigned first_event_root = selection::first_owner;
struct Model:SemanticDependencyDispatch{
    bool native = false;
    bool original;Options options;Trace* trace;std::vector<Event> calls;unsigned draws=0,reactions=0,child_mutations=0;
    Model(bool old,const Options& o,Trace* t):original(old),options(o),trace(t){}
    void reference(State& s,std::uint32_t until){
        auto it=std::find(selection::entries.begin(),selection::entries.end(),s.pc);require(it!=selection::entries.end(),"Independent event starts at complete root");
        auto index=unsigned(it-selection::entries.begin());auto caller_stack=std::uint32_t(s.r<4>(4));bool first_call=true;
        while(s.pc!=until){if((!first_call&&std::find(selection::entries.begin(),selection::entries.end(),s.pc)!=selection::entries.end())||!match_event_reference(s))call(s,s.pc,s.r<4>(4128));
            if(!trace->order.empty()&&trace->order.back()==ends[index]-4&&s.r<4>(4)==caller_stack)return;first_call=false;}
    }
    void call(State& s,std::uint32_t entry,std::uint32_t continuation)override{
        const auto n=calls.size();calls.push_back({entry,continuation,s.registers,{}});const auto own=std::find(selection::entries.begin(),selection::entries.end(),entry);
        if(own!=selection::entries.end()){
            const auto index = unsigned(own-selection::entries.begin());
            if (original) reference(s,continuation);
            else if (native && index >= first_event_root) selection::native::run(s, entry, this);
            else methods[index](s, this, trace);
            if(options.child_negative&&!original&&entry==selection::entries[options.child_entry]){s.wr<4>(12,s.r<4>(12)^1);++child_mutations;}
        }else{
            std::uint32_t value=0;
            if(entry==0x1077b770)value=options.draws[draws++%options.draws.size()];
            else if(entry==0x101eea30)value=options.sides[s.r<4>(16)&1];
            else if(entry==0x10739890){s.memory.write<4>(s.r<4>(24),0x12345678);s.memory.write<4>(s.r<4>(28),0x87654321);}
            else if(entry==0x10768810)value=logging+0x100;
            else if(entry==0x1077b720){s.memory.write<1>(s.r<4>(12),42);value=1;}
            else if(entry==0x10769b60){s.memory.write<1>(fixture+0x80,1);}
            else if(entry==0x101f7c10){s.memory.write<1>(s.r<4>(16),7);}
            else if(entry==0x10289d50){s.memory.write<1>(s.r<4>(12)+0x120,4);value=options.reactions.empty()?options.reaction:options.reactions[reactions++%options.reactions.size()];}
            else throw std::runtime_error("Unknown event dependency "+hex_address(entry));
            for(unsigned reg=0;reg<=12;++reg)if(reg!=1&&reg!=2)s.wr<4>(reg*4,0xac000000+reg*71);
            for(unsigned reg=0;reg<=13;++reg)s.wr<8>(0x4000+reg*16,float_bits<8>(-17.0-reg));
            s.wr<1>(2304,5);s.wr<4>(12,value);s.pc=continuation;
        }calls[n].after=s.registers;
        if(options.interrupt&&calls.size()>=options.interrupt)throw std::runtime_error("Fixture event dependency interrupted");
    }
};
unsigned cases=0,returns=0,interruptions=0,negatives=0;std::array<unsigned,9> root_returns{};std::array<std::set<std::uint32_t>,9> complete_sites,ordinary_sites,checkpoint_sites;unsigned checkpoint_returns=0;
struct Observations {
    unsigned returned = 0, interrupted = 0, negatives = 0, changed_reads = 0, varied = 0;
    std::size_t calls = 0, accesses = 0;
    bool checked_trace = false;
};
std::array<Observations, 9> observed;

void compare_calls(const std::vector<Event>& reference, const std::vector<Event>& actual, const std::string& label) {
    require(reference.size() == actual.size(), label + " dependency count");
    for (std::size_t i = 0; i < reference.size(); ++i) {
        const auto& expected = reference[i];
        const auto& call = actual[i];
        if (expected == call) continue;
        const auto where = label + " dependency " + std::to_string(i) + " at " + hex_address(expected.continuation);
        require(call.target == expected.target, where + " target");
        require(call.continuation == expected.continuation, where + " continuation");
        if (expected.before != call.before) {
            const auto diff = std::mismatch(expected.before.begin(), expected.before.end(), call.before.begin());
            throw std::runtime_error(where + " input register byte=" + std::to_string(diff.first - expected.before.begin()));
        }
        throw std::runtime_error(where + " output registers");
    }
}

void check_trace_controls(const std::vector<Event>& reference, std::vector<Event> calls, const std::string& label) {
    const auto rejects = [&](const std::string& reason) {
        try { compare_calls(reference, calls, label); }
        catch (const std::runtime_error& error) {
            if (std::string_view(error.what()).ends_with(reason)) return;
            throw;
        }
        throw std::runtime_error(label + " missed deliberate " + reason);
    };
    // The rand leaf has no register arguments. Alter a saved register
    // there and the low byte of the first argument at other sites.
    const unsigned offset = calls.front().target == 0x1077b770 ? 28 * 4 + 3 : 15;
    calls.front().before[offset] ^= 1;
    rejects("input register byte=" + std::to_string(offset));
    calls.front().before[offset] ^= 1;
    calls.front().continuation ^= 4;
    rejects("continuation");
    calls.front().continuation ^= 4;
    calls.front().target ^= 4;
    rejects("target");
    calls.pop_back();
    rejects("dependency count");
}

void compare_native(const State& input, unsigned index, const Options& options,
                    const State& original, const Effects& effects, const Model& model,
                    const std::string& expected, std::string label) {
    // Instruction checkpoints and instruction-count controls are meaningful
    // only for the generated reference and the instruction-level comparison.
    if (index < first_event_root || !options.forced.empty() || !options.registers.empty() ||
        expected == "Native instruction budget exhausted") return;
    auto state = clone(input);
    Effects actual;
    actual.state = state.get();
    if (options.change) options.change->install(actual);
    state->memory.date_observer = &actual;
    Trace trace;
    Model candidate(false, options, &trace);
    candidate.native = true;
    candidate.options.child_negative = false;
    std::string outcome;
    try { selection::native::run(*state, selection::entries[index], &candidate); }
    catch (const std::exception& error) { outcome = error.what(); }
    state->memory.date_observer = nullptr;
    label += " native";
    require(expected == outcome, label + " original=" + expected + " native=" + outcome);
    if (options.change) require(actual.mutated && effects.mutated, label + " missing live change");
    require(effects.bytes == actual.bytes, label + " ordered reads and writes");
    compare_calls(model.calls, candidate.calls, label);
    const Image image(original);
    image.compare(*state, label, !expected.empty());

    auto& counts = observed[index];
    if (options.own_negative) {
        state->wr<4>(12, state->r<4>(12) ^ 1);
        bool rejected = false;
        try { image.compare(*state, label); }
        catch (const std::runtime_error& error) {
            rejected = std::string_view(error.what()).contains("register byte=15 ");
        }
        require(rejected, label + " negative r3 control");
        ++counts.negatives;
    } else if (!expected.empty()) {
        ++counts.interrupted;
    } else {
        ++counts.returned;
        counts.calls += model.calls.size();
        counts.accesses += effects.log.size();
        if (options.change) ++counts.changed_reads;
        if (!model.calls.empty() && !counts.checked_trace) {
            check_trace_controls(model.calls, candidate.calls, label);
            counts.checked_trace = true;
        }
    }
}

void report_native() {
    for (unsigned index = first_event_root; index < observed.size(); ++index) {
        const auto& count = observed[index];
        const bool caller = index == 2 || index == 3 || index == 4 || index == 7;
        std::cout << "Native root=" << hex_address(selection::entries[index])
                  << " returns=" << count.returned << " interrupted=" << count.interrupted
                  << " negatives=" << count.negatives << " changing_reads=" << count.changed_reads
                  << " varied=" << count.varied << " accesses=" << count.accesses << " calls=" << count.calls
                  << " trace_control=" << count.checked_trace << '\n';
        require(count.returned && count.negatives == 1, "Missing native comparisons or negative");
        require(count.checked_trace == caller, "Missing or unexpected dependency comparison");
        if (index != 8) require(count.accesses, "Missing event memory accesses");
    }
}

struct Result{std::unique_ptr<State> state;std::vector<Effects::Access> accesses;unsigned calls;};
Result compare(const State& input,unsigned index,const Options& options={}){
    auto a=clone(input),b=clone(input);Effects x,y;x.state=a.get();y.state=b.get();a->memory.date_observer=&x;b->memory.date_observer=&y;
    if (options.change) { options.change->install(x); options.change->install(y); }
    Trace before,after;before.forced=after.forced=options.forced;before.registers=after.registers=options.registers;Model old(true,options,&before),modern(false,options,&after);
    const auto run=[&](State& s,Model& m){try{if(m.original){original_trace=m.trace;m.reference(s,return_sentinel);}else methods[index](s,&m,m.trace);}
        catch(const std::exception& e){original_trace=nullptr;return std::string(e.what());}original_trace=nullptr;return std::string{};};
    auto expected=run(*a,old),actual=run(*b,modern);a->memory.date_observer=b->memory.date_observer=nullptr;
    auto label="Event root="+hex_address(input.pc)+" case="+std::to_string(cases);
    require(expected==actual,label+" original="+expected+" modern="+actual);require(expected.empty()||expected=="Native instruction budget exhausted"||expected=="Fixture event dependency interrupted"||expected=="Signed division by zero in translated code"||expected.starts_with("Unmapped data access at "),label+" unexpected boundary="+expected);
    compare_native(input, index, options, *a, x, old, expected, label);
    if (options.change) require(x.mutated && y.mutated, label + " missing live change");
    if(options.own_negative)b->wr<4>(12,b->r<4>(12)^1);
    if(options.child_negative)require(modern.child_mutations>0,label+" RNG child negative not exercised");
    bool rejected=false;try{Image(*a).compare(*b,label);}catch(const std::runtime_error&){if(!options.own_negative&&!options.child_negative)throw;rejected=true;}
    require(rejected==(options.own_negative||options.child_negative),label+" negative must discriminate");
    if(!rejected){require(x.bytes==y.bytes,label+" ordered memory effects");require(a->executed==b->executed,label+" instruction count");require(old.calls==modern.calls,label+" dependency ABI");if(before.order!=after.order){auto d=std::mismatch(before.order.begin(),before.order.end(),after.order.begin(),after.order.end());auto n=d.first-before.order.begin();throw std::runtime_error(label+" source order offset="+std::to_string(n)+" old="+(d.first==before.order.end()?"end":hex_address(*d.first))+" new="+(d.second==after.order.end()?"end":hex_address(*d.second)));}}
    ++cases;interruptions+=!expected.empty();negatives+=rejected;
    if(expected.empty()&&!rejected){++returns;++root_returns[index];for(auto pc:before.order)if(selection::entries[index]<=pc&&pc<ends[index]){complete_sites[index].insert(pc);((options.forced.empty()&&options.registers.empty())?ordinary_sites:checkpoint_sites)[index].insert(pc);}checkpoint_returns+=!options.forced.empty()||!options.registers.empty();}
    return{std::move(a),x.log,unsigned(old.calls.size())};
}
// Vary correlated fields together without advancing the guest RNG. Each
// case starts from a fresh fixture, so the root and trial identify it.
void varied_inputs() {
    constexpr std::array interesting{0x1f40u, 0x1f41u, 0x1f44u, 0x1f46u, 0x1f47u, 0x1f49u, 0x1f4au, 0x1f4bu,
                                     0x1f4du, 0x1f53u, 0x1f75u, 0x1f86u, 0x1f9du, 0x2021u, 0x20d0u, 0x2112u,
                                     0x213eu, 0x2147u, 0x2153u, 0x216fu, 0x21bfu, 0x21e4u};
    constexpr unsigned trials = 128;
    for (unsigned index = first_event_root; index < observed.size(); ++index) {
        std::uint32_t value = selection::entries[index];
        const auto word = [&] {
            value ^= value << 13;
            value ^= value >> 17;
            value ^= value << 5;
            return value;
        };
        const auto before = observed[index].returned;
        for (unsigned trial = 0; trial < trials; ++trial) {
            auto input = seed(index);
            auto& s = *input;
            auto& mem = s.memory;
            const auto code = interesting[word() % interesting.size()];
            Options options;
            options.draws = {word(), word(), word()};
            mem.write<4>(salt, word());
            mem.write<4>(pool_end, pool + 2 * (trial % 3));
            for (unsigned n = 0; n < 3; ++n) mem.write<2>(pool + n * 2, word());
            switch (index) {
            case 2: {
                constexpr std::array modes{0u, 1u, 2u, 3u, 8u, 16u, 32u, 255u};
                mem.write<2>(packet, code);
                s.wr<4>(20, word() & 0x0707ffff);
                s.wr<4>(24, (word() & 0xffffff00) | modes[trial % modes.size()]);
                break;
            }
            case 3:
                s.wr<4>(12, trial % 2 ? word() : std::uint32_t(std::int16_t(word())));
                break;
            case 4: {
                const auto previous = interesting[word() % interesting.size()];
                const auto slot = word() % 12;
                const auto last = queue + 0x30 + slot * 20;
                mem.write<2>(queue + 8, (slot + 1) % 12);
                mem.write<2>(queue + 6, word() % 700);
                mem.write<2>(last, previous);
                mem.write<2>(packet, code);
                mem.write<4>(last + 12, word() % 23);
                mem.write<4>(packet + 12, word());
                mem.write<1>(last + 5, word() % 2);
                mem.write<1>(packet + 6, word() % 2);
                if (trial % 2) s.wr<4>(20, 0);
                break;
            }
            case 5: case 6:
                for (unsigned field = 5; field <= 8; ++field) {
                    const auto byte = word();
                    mem.write<1>(packet + field, byte);
                    mem.write<1>(other + field, field == trial % 6 + 5 ? byte ^ 0x80 : byte);
                }
                if (trial % 7 == 0) mem.write<1>(packet + 7, 255);
                break;
            case 7: {
                const auto row = catalog + (code - 0x1f40) * 20;
                s.wr<4>(16, (word() & 0xffff0000) | code);
                s.wr<4>(24, word() % 20);
                s.wr<4>(28, word() % 2);
                s.wr<4>(40, word());
                mem.write<1>(match + 0x7929, 2);
                mem.write<2>(match + 0x7948, word());
                mem.write<2>(match + 0x794c, word());
                mem.write<2>(queue + 6, word() % 701);
                mem.write<2>(queue + 8, word() % 12);
                mem.write<2>(queue + 14, word() % 12);
                mem.write<1>(row + 4, word() % 14);
                mem.write<4>(row + 16, word());
                mem.write<2>(weights, word());
                mem.write<2>(weights + 0x10c, word());
                break;
            }
            case 8:
                s.wr<4>(16, trial % 2 ? word() : (word() & 0xffff0000) | code);
                break;
            }
            try { compare(s, index, options); }
            catch (const std::exception& error) {
                throw std::runtime_error("Event trial " + std::to_string(trial) + " " + error.what());
            }
        }
        observed[index].varied = observed[index].returned - before;
        require(observed[index].varied == trials, "A varied event input did not return");
    }
}

void live_events() {
    // 0x101ff1d0. The mode reads the original code. The stage sees a
    // different code on its second read of the packet and substitutes it.
    {
        auto input = seed(2);
        input->wr<4>(20, 2u << 24);
        input->wr<4>(24, 1);
        Options o;
        o.change = LiveRead{packet, 2, 0x2112};
        const auto result = compare(*input, 2, o);
        require(result.state->r<4>(12) == 0x2196, "Live stage substitution");
    }
    // The wildcard cannot rescue a new player id. Only the saved sides
    // can be reused when the partner comparison fails.
    {
        auto input = seed(6);
        input->memory.write<1>(other + 7, 0);
        Options o;
        o.change = LiveRead{packet + 6, 2, 1};
        const auto result = compare(*input, 6, o);
        require(result.state->r<4>(12) == 0, "Live player changed before wildcard");
    }
    {
        auto input = seed(5);
        Options o;
        o.change = LiveRead{other + 6, 1, 127};
        const auto result = compare(*input, 5, o);
        require(result.state->r<4>(12) == 0, "Live actor changed in comparison");
    }
    // Both ends of each signed-byte decision, including modes with high
    // register bits set. The stage or phase byte is packed big-endian.
    for (unsigned value = 0; value < 256; ++value) {
        auto input = seed(2);
        input->wr<4>(20, value << 24);
        input->memory.write<2>(packet, 0x2112);
        compare(*input, 2);
        input->wr<4>(20, value << 16);
        input->memory.write<2>(packet, 0x1f4b);
        compare(*input, 2);
        input->wr<4>(24, 0xabcde000 | value);
        input->memory.write<2>(packet, 0x1f48);
        compare(*input, 2);
    }
}

void jitter_boundaries() {
    // The optional correction sometimes wraps to zero. Force the first,
    // second, both or neither draw to refill the pool.
    for (auto limit : {0u, 1u, 65535u, 65536u, 0xffff0000u, 0xffff0001u, 0xffffffffu,
                       0x80000000u, 0x7fffffffu, 0x1999999au, 0x33333333u, 0x0ccccccdu, 0xf3333333u}) {
        for (auto offset : {0u, 1u, 0x10000u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
            for (unsigned pattern = 0; pattern < 4; ++pattern) {
                auto input = seed(3);
                input->wr<4>(12, limit);
                input->memory.write<4>(salt, offset);
                if (pattern & 1) input->memory.write<4>(cursor, pool + 0x100);
                if (pattern & 2) input->memory.write<4>(pool_end, pool + (pattern == 2 ? 2 : 0));
                fill_pool(*input, offset == 0x80000000 ? 0 : 0xfff9);
                Options o;
                o.draws = {0x87654321, 0x1234ffff};
                compare(*input, 3, o);
            }
        }
    }
    for (auto divisor : {0.0, -0.0, 1.0, -1.0, 65535.0, std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
        auto input = seed(3);
        input->wr<4>(12, 0x7fffffffu);
        input->memory.write<8>(doubles, float_bits<8>(divisor));
        fill_pool(*input, 43);
        compare(*input, 3);
    }
    auto input = seed(3);
    input->wr<4>(12, 65536);
    fill_pool(*input, 4);
    Options o;
    o.change = LiveRead{salt, 2, 1};
    const auto result = compare(*input, 3, o);
    require(result.state->r<4>(12) == 5, "Live salt on jitter correction");
}

void transition_boundaries() {
    constexpr auto last = queue + 0x30;
    for (auto previous : {0x1f6fu, 0x2021u}) {
        for (unsigned side = 0; side < 3; ++side) {
            for (auto player : {0u, 1u, 2u, 255u}) {
                auto input = seed(4);
                input->memory.write<2>(last, previous);
                input->memory.write<1>(last + 6, player);
                input->memory.write<2>(packet, 0x1f46);
                input->memory.write<1>(packet + 6, 3);
                Options options;
                options.sides = {side == 0, side == 1};
                compare(*input, 4, options);
            }
        }
    }
    for (auto current : {0x1f62u, 0x1f63u, 0x2150u}) {
        auto input = seed(4);
        input->memory.write<2>(last, 0x2021);
        input->memory.write<2>(packet, current);
        compare(*input, 4);
    }
    // Separate the two participant tests. A mismatch on the first side
    // suppresses the second read even when both detail fields are valid.
    for (auto [previous, current] : std::array<std::pair<unsigned, unsigned>, 8>{{
             {0x2021, 0x20d0}, {0x2021, 0x1f46}, {0x20d0, 0x1f47}, {0x1f62, 0x1f46},
             {0x1f63, 0x1f46}, {0x2150, 0x1f46}, {0x2113, 0x2150}, {0x2113, 0x1f62}}}) {
        for (unsigned mask = 0; mask < 16; ++mask) {
            auto input = seed(4);
            auto& m = input->memory;
            m.write<2>(last, previous);
            m.write<2>(packet, current);
            m.write<4>(last + 12, mask & 8 ? 0 : 1);
            m.write<4>(packet + 12, 20);
            m.write<1>(last + 7, mask & 1);
            m.write<1>(last + 8, (mask >> 1) & 1);
            m.write<1>(packet + 7, (mask >> 2) & 1);
            m.write<1>(packet + 5, mask & 2 ? 1 : 0);
            m.write<4>(salt, 1);
            compare(*input, 4);
        }
    }
    for (auto [previous,current] : std::array<std::pair<unsigned,unsigned>, 14>{{
             {0x1f7e,0x1f87}, {0x1f69,0x1f9d}, {0x2113,0x1f86}, {0x2113,0x1fbe},
             {0x1f4d,0x1f4a}, {0x1f43,0x1f9d}, {0x1f84,0x1f75}, {0x1f85,0x1f75},
             {0x1f80,0x1f46}, {0x213e,0x1f46}, {0x1f5e,0x1f46}, {0x2021,0x1f47},
             {0x20d0,0x1f47}, {0x1f53,0x1f4e}}}) {
        for (auto value : {0u,1u,2u,3u,4u,0x7fffffffu,0x80000000u,0xffffffffu}) {
            for (auto refill : {false,true}) {
                for (auto interrupted : {false,true}) {
                    auto input = seed(4);
                    input->wr<4>(20, 0);
                    input->memory.write<2>(last, previous);
                    input->memory.write<2>(packet, current);
                    input->memory.write<4>(last + 12, 1 + (value % 20));
                    if (previous == 0x1f80) input->memory.write<1>(packet + 6, 1);
                    if (previous == 0x213e || previous == 0x1f5e) input->memory.write<1>(packet + 5, 1);
                    Options o;
                    if (refill) {
                        input->memory.write<4>(pool_end, pool);
                        o.draws = {value};
                    } else input->memory.write<4>(salt, value);
                    o.interrupt = interrupted ? 1 : 0;
                    auto result = compare(*input, 4, o);
                    if (refill) require(result.calls > 0, "Missing transition refill");
                }
            }
        }
    }
    for (auto next : {0u,1u,11u,12u,0x7fu,0x80u,0x81u,0xffu,0x101u,0xffffu}) {
        auto input = seed(4);
        input->wr<4>(20, 0);
        input->memory.write<2>(queue + 6, 5);
        input->memory.write<2>(queue + 8, next);
        compare(*input, 4);
    }
    for (auto detail : {0u,1u,2u,19u,20u,21u,22u,0x80000000u,0xffffffffu}) {
        auto input = seed(4);
        input->memory.write<2>(last, 0x2021);
        input->memory.write<2>(packet, 0x20d0);
        input->memory.write<4>(last + 12, detail);
        input->memory.write<4>(packet + 12, detail);
        input->memory.write<1>(packet + 7, 0);
        input->memory.write<1>(last + 7, 0);
        compare(*input, 4);
        input->memory.write<2>(packet, 0x1f47);
        compare(*input, 4);
    }
    // The matching actor gate and the copy have separate player reads.
    auto input = seed(4);
    input->memory.write<2>(last, 0x2111);
    input->memory.write<2>(packet, 0x1f46);
    Options o;
    o.change = LiveRead{last + 6, 2, 13};
    auto result = compare(*input, 4, o);
    require(result.state->memory.read<1>(packet + 6) == 13, "Transition inherited a stale player");
}
void emission_boundaries() {
    const auto prepare = [] {
        auto input = seed(7);
        input->memory.write<1>(match + 0x7929, 2);
        return input;
    };
    // A history-independent announcement can still have a live row flag.
    // Changing the saved cursor while it is read cancels the follow-up.
    for (auto flag : {0u, 1u}) {
        auto input = prepare();
        input->memory.write<1>(catalog + 4, 0);
        input->memory.write<1>(catalog + 2, flag);
        input->memory.write<1>(queue + 1, 0xff);
        compare(*input, 7);
    }
    {
        auto input = prepare();
        input->memory.write<1>(queue + 1, 1);
        Options modified;
        modified.change = LiveRead{queue + 10, 1, 11};
        compare(*input, 7, modified);
    }
    for (auto value : {0u,1u,127u,128u,255u,0x100u,0x7fffu,0x8000u,0xffffu}) {
        for (auto stamp : {0u,1u,2u,494u,495u,990u,1155u,1320u,0xffffu}) {
            for (auto cap : {0u,0x7fu,0x80u,0xffu}) {
                auto input = prepare();
                input->wr<4>(19 * 4, 0x12345600 | cap);
                input->memory.write<2>(match + 0x794c, stamp);
                input->memory.write<2>(match + 0x7948, value);
                compare(*input, 7);
                input->memory.write<1>(match, 1);
                compare(*input, 7);
            }
        }
    }
    for (auto side : {0u,1u,2u,0xffu,0x100u,0xffffff80u}) {
        for (auto partner : {0u,1u,2u,0xffu,0xfffffffeu}) {
            auto input = prepare();
            input->wr<4>(28, side);
            input->wr<4>(36, partner);
            compare(*input, 7);
        }
    }
    for (auto code : {0u,0x1f3fu,0x1f40u,0x21e4u,0x21e5u,0xffffu,0xdead1f40u}) {
        auto input = prepare();
        input->wr<4>(16, code);
        compare(*input, 7);
    }
    for (auto count : {0u, 1u, 2u, 0xffffu}) {
        for (auto limit : {0u,1u,50u,100u,65535u,65536u,0x7fffffffu,0x80000000u,0xffff0000u,0xffff0001u,0xffffffffu}) {
            for (auto total : {0u,1u,49u,50u,99u,100u,0x7fffffffu,0x80000000u,0xffffffffu}) {
                auto input = prepare();
                input->memory.write<2>(catalog + 12, count);
                input->memory.write<4>(catalog + 16, limit);
                input->memory.write<4>(salt, total);
                compare(*input, 7);
                input->memory.write<4>(pool_end, pool);
                Options o;
                o.draws = {total, 0xa55affffu};
                compare(*input, 7, o);
            }
        }
    }
    for (auto depth : {0u,1u,2u,3u,12u,13u,127u,128u,255u}) {
        for (auto size : {0u,1u,698u,699u,700u,701u}) {
            for (auto slot : {0u,1u,10u,11u}) {
                auto input = prepare();
                input->memory.write<1>(catalog + 4, depth);
                input->memory.write<1>(catalog + 7, 1);
                input->memory.write<1>(queue + 3, 1);
                input->memory.write<1>(queue + 2, 1);
                input->memory.write<2>(queue + 6, size);
                input->memory.write<2>(queue + 8, slot);
                input->memory.write<2>(queue + 12, slot);
                input->memory.write<2>(queue + 14, 11);
                compare(*input, 7);
            }
        }
    }
    for (auto slot : {0u,1u,11u}) {
        for (auto kind : {0u,1u,2u,255u}) {
            for (auto flag : {0u,1u,2u,3u,255u}) {
                auto input = prepare();
                input->memory.write<1>(catalog + 7, 1);
                input->memory.write<1>(catalog, kind);
                input->memory.write<1>(queue, flag);
                input->memory.write<1>(queue + 1, 0xff);
                input->memory.write<1>(queue + 2, 1);
                input->memory.write<2>(queue + 8, slot);
                input->memory.write<2>(queue + 12, 10);
                compare(*input, 7);
            }
        }
    }
    {
        auto input = prepare();
        input->memory.write<2>(catalog + 12, 2);
        input->memory.write<4>(catalog + 16, 100);
        input->memory.write<4>(salt, 50);
        Options o;
        o.change = LiveRead{catalog + 12, 3, 1};
        auto result = compare(*input, 7, o);
        require(!result.state->memory.read<2>(queue + 0x32), "Description walk ignored shortened table");
        result = compare(*input, 7);
        require(result.state->memory.read<2>(queue + 0x32) == 1, "Weight equality did not reach next variant");
    }
    {
        auto input = prepare();
        input->memory.write<2>(catalog + 12, 2);
        input->memory.write<4>(catalog + 16, 0);
        input->memory.write<2>(weights, 0xffff);
        const auto result = compare(*input, 7);
        require(result.state->memory.read<2>(queue + 0x32) == 1 &&
                result.state->memory.read<4>(cursor) == pool, "Signed weights with no draw");
    }
    // Every destination field uses the live cursor, including the two
    // consecutive fields published before choosing the description.
    {
        auto input = prepare();
        Options o;
        o.change = LiveRead{queue + 8, 2, 1};
        const auto result = compare(*input, 7, o);
        require(result.state->memory.read<2>(queue + 8) == 2, "Changed event slot");
    }
    for (unsigned k = 1; k <= 4; ++k) {
        auto input = prepare();
        input->wr<4>(28, 0xff);
        Options o;
        o.interrupt = k;
        const auto result = compare(*input, 7, o);
        require(result.calls == k, "Interrupted invalid side");
    }
}
}
namespace cm::aot{void match_event_step_seen(State& s,std::uint32_t pc){if(original_trace)original_trace->before_step(s,pc);}}
int main(int argc,char** argv){try{
    require(argc==2,"Expected event coverage output");
    varied_inputs();
    emission_boundaries(); live_events(); jitter_boundaries(); transition_boundaries();
    for(unsigned index=0;index<9;++index){auto input=seed(index);compare(*input,index);Options o;o.own_negative=true;compare(*input,index,o);}
    for(auto side:{0u,1u,127u,128u,255u,0x100u,0xabcdef01u})for(auto slot:{0u,1u,19u,127u,128u,255u}){auto input=seed(0);input->wr<4>(16,side);input->wr<4>(20,slot);auto result=compare(*input,0);auto expected=match+0x311c+std::uint32_t(std::int8_t(side))*0x2350+std::uint32_t(std::int8_t(slot))*0x1c4;require(result.state->r<4>(12)==expected,"Independent actor address formula");}
    for(auto left:{0u,1u})for(auto right:{0u,1u}){Options o;o.sides={left,right};compare(*seed(1),1,o);}
    for(unsigned index=5;index<=6;++index)for(unsigned byte=5;byte<=8;++byte)for(auto value:{0u,1u,127u,128u,255u}){auto input=seed(index);input->memory.write<1>(other+byte,value);compare(*input,index);}
    for(unsigned code=0x1f30;code<=0x21f0;++code){auto input=seed(8);input->wr<4>(16,code);auto result=compare(*input,8);int expected=0;
        if((0x2021<code&&code<0x20d0)||code==0x1f46||code==0x1f47)expected=1;
        if(code==0x1f75||code==0x1f79||code==0x2130||code==0x2131)expected=-1;
        if(code==0x213e||code==0x2147)expected=-2;
        require(std::int32_t(result.state->r<4>(12))==expected,"Independent event classification");}
    for(auto count:{0u,1u,2u,10u,65535u,65536u,1000000u,0x7fffffffu,0x80000000u,0xffffffffu})for(auto draw:{0u,1u,65535u}){auto input=seed(3);input->wr<4>(12,count);fill_pool(*input,draw);compare(*input,3);}
    for(auto code:std::vector<unsigned>{0x1f41,0x1f42,0x1f44,0x1f48,0x1f49,0x1f4a,0x1f4b,0x1f86,0x1f8b,0x1fa2,0x1fa6,0x1fbf,0x1fe6,0x1fee,0x205a,0x205b,0x2079,0x2112,0x211f,0x2150,0x216f})for(auto mode:{0u,1u,2u,8u,64u})for(auto stage:{0u,2u,3u,5u,255u})for(auto phase:{0u,3u,5u})for(auto draw:{0u,1u}){
        auto input=seed(2);input->memory.write<2>(packet,code);input->wr<4>(20,(stage<<24)|(phase<<16));input->wr<4>(24,mode);fill_pool(*input,draw);compare(*input,2);
    }
    const std::vector<unsigned> codes{0x1f40,0x1f41,0x1f43,0x1f44,0x1f45,0x1f46,0x1f47,0x1f4a,0x1f4d,0x1f53,0x1f55,0x1f5d,0x1f5e,0x1f5f,0x1f60,0x1f62,0x1f69,0x1f6c,0x1f6e,0x1f6f,0x1f70,0x1f71,0x1f72,0x1f73,0x1f75,0x1f76,0x1f7d,0x1f7e,0x1f80,0x1f84,0x1f85,0x1f86,0x1f92,0x1f9d,0x1fbe,0x1fe6,0x1fe7,0x2021,0x2076,0x20b9,0x20c4,0x20c5,0x20d0,0x20de,0x210f,0x2111,0x2113,0x2130,0x2131,0x213e,0x2148,0x214a,0x214c,0x214f,0x2150,0x215d,0x216e};
    for(auto current:codes)for(auto previous:codes)for(unsigned pattern=0;pattern<3;++pattern){
        auto input=seed(4);input->memory.write<2>(packet,current);input->memory.write<2>(queue+0x30,previous);
        for(unsigned byte=5;byte<=8;++byte){input->memory.write<1>(packet+byte,pattern==2?255:0);input->memory.write<1>(queue+0x30+byte,pattern==1?1:0);}
        fill_pool(*input,pattern==2?65535:pattern);compare(*input,4);
    }
    auto wildcard=seed(6);wildcard->memory.write<1>(other+8,1);compare(*wildcard,6);
    for(unsigned index=0;index<9;++index)for(auto cut:{0u,1u,2u,3u,7u,15u,31u,63u,127u,255u}){auto input=seed(index);input->budget=cut;compare(*input,index);}
    for(auto code:std::vector<unsigned>{0x1f40,0x216f,0x1fee,0x1f42,0x1f4b,0x1f48})for(auto mode:{16u,32u})for(auto draw:{0u,1u})for(auto rollover:{0u,1u}){auto input=seed(2);input->memory.write<2>(packet,code);input->wr<4>(24,mode);fill_pool(*input,draw);if(rollover)input->memory.write<4>(pool_end,pool);compare(*input,2);}
    for(auto current:codes)for(auto previous:codes){auto input=seed(4);input->memory.write<2>(packet,current);input->memory.write<2>(queue+0x30,previous);input->memory.write<1>(packet+5,0);input->memory.write<1>(packet+6,0);input->memory.write<1>(packet+7,1);input->memory.write<1>(packet+8,0);input->memory.write<1>(queue+0x35,1);input->memory.write<1>(queue+0x36,0);input->memory.write<1>(queue+0x37,0);input->memory.write<1>(queue+0x38,0);input->memory.write<4>(queue+0x3c,(current+previous)%2?1:20);input->memory.write<4>(pool_end,pool);compare(*input,4);}
    auto absent=seed(4);absent->wr<4>(20,0);compare(*absent,4);auto empty=seed(4);empty->memory.write<2>(queue+8,0);compare(*empty,4);
    Options reverse;reverse.sides={0,1};for(auto current:codes){auto input=seed(4);input->memory.write<2>(packet,current);input->memory.write<2>(queue+0x30,0x2021);compare(*input,4,reverse);}
    for(auto right:{0u,1u,255u}){auto input=seed(6);input->memory.write<1>(packet+7,1);input->memory.write<1>(other+7,right);compare(*input,6);}
    for(auto code:std::vector<unsigned>{0x1f40,0x1f47,0x1f75,0x213e,0x2147,0x2153,0x21bf,0x21c0,0x21e4,0x21e5})for(auto type:{0u,1u,2u,3u})for(auto history:{0u,1u,3u})for(auto slot:{0u,11u}){
        auto input=seed(7);input->wr<4>(16,code);input->memory.write<1>(match+0x7929,2);input->memory.write<2>(queue+8,slot);input->memory.write<2>(queue+0xc,slot);input->memory.write<2>(queue+0xe,slot==0?10:9);input->memory.write<1>(queue+2,1);input->memory.write<1>(queue+3,1);
        if(code<=0x21e4){auto record=catalog+(code-0x1f40)*20;input->memory.write<1>(record,type);input->memory.write<1>(record+4,history);input->memory.write<1>(record+7,1);input->memory.write<4>(record+16,100000);}
        fill_pool(*input,99);Options o;o.reaction=type%2;compare(*input,7,o);
    }
    for(auto stamp:{0u,1u,0x1efu,0x3deu,0x483u,0x528u,0xffffu}){auto input=seed(7);input->memory.write<2>(match+0x794c,stamp);compare(*input,7);input->memory.write<1>(match,1);compare(*input,7);}
    for(auto side:{2u,128u,255u}){auto input=seed(7);input->wr<4>(28,side);compare(*input,7);}
    for(auto value:{0u,1u}){auto input=seed(7);auto club=fixture+0x82000;input->memory.write<4>(match+0x3118,club);input->memory.write<4>(club+0x18,club+0x100);input->memory.write<1>(club+0x14c,value);compare(*input,7);}
    for(auto side:{0u,1u})for(auto code:{0x1f46u,0x1f75u,0x213eu,0x2147u,0x2153u}){auto input=seed(7);input->wr<4>(16,code);input->wr<4>(28,side);input->memory.write<1>(match+0x7929,2);input->memory.write<1>(queue+1,!side);input->memory.write<1>(queue+4,0);Options o;o.reaction=1;compare(*input,7,o);}
    auto mapped_null=seed(7);mapped_null->memory.map(0,0x10000);mapped_null->memory.copy_in(0,mapped_null->memory.copy_out(match,0x10000));mapped_null->wr<4>(20,0);compare(*mapped_null,7);
    Options child;child.child_negative=true;child.child_entry=4;compare(*seed(7),7,child);
    for(auto current:codes)for(auto previous:codes){auto input=seed(4);input->memory.write<2>(packet,current);input->memory.write<2>(queue+0x30,previous);input->memory.write<4>(packet+0xc,10);input->memory.write<4>(queue+0x3c,10);input->memory.write<1>(packet+5,0);input->memory.write<1>(packet+6,0);input->memory.write<1>(packet+7,1);input->memory.write<1>(packet+8,0);input->memory.write<1>(queue+0x35,1);input->memory.write<1>(queue+0x36,0);input->memory.write<1>(queue+0x37,0);input->memory.write<1>(queue+0x38,0);fill_pool(*input,1);compare(*input,4);}
    for(auto pair:std::vector<std::pair<unsigned,unsigned>>{{0x1f4a,0x1f4d},{0x1f75,0x213e},{0x1f75,0x1f71},{0x1f75,0x1f72}}){auto input=seed(4);input->memory.write<2>(packet,pair.first);input->memory.write<2>(queue+0x30,pair.second);input->memory.write<1>(packet+7,1);input->memory.write<1>(queue+0x37,255);fill_pool(*input,1);compare(*input,4);}
    auto direction=seed(4);direction->memory.write<2>(packet,0x1f46);direction->memory.write<2>(queue+0x30,0x2021);direction->memory.write<1>(queue+0x36,1);Options sides;sides.sides={0,1};compare(*direction,4,sides);
    for(auto count:{0u,1u,11u}){auto input=seed(7);input->wr<4>(16,0x1f6f);input->memory.write<2>(queue+8,count==0?1:0);input->memory.write<2>(queue+6,count);input->memory.write<2>(queue+0x978,0x1f40);compare(*input,7);}
    auto remap=seed(7);remap->wr<4>(16,0x1f62);remap->memory.write<2>(queue+8,1);remap->memory.write<2>(queue+0x30,0x2113);compare(*remap,7);
    for(auto flag:{1u,3u})for(auto type:{0u,1u,2u})for(auto follow:{0u,1u}){auto input=seed(7);input->memory.write<1>(match+0x7929,2);input->memory.write<1>(queue,flag);input->memory.write<1>(queue+2,follow);input->memory.write<2>(queue+8,1);input->memory.write<2>(queue+0xc,10);input->memory.write<2>(queue+0xe,11);input->memory.write<1>(catalog,type);input->memory.write<1>(catalog+7,1);input->memory.write<1>(catalog+2,follow);compare(*input,7);}
    for(auto old_code:{0u,1u,0xffffu}){auto input=seed(7);input->memory.write<1>(match+0x7929,2);input->memory.write<1>(queue,1);input->memory.write<1>(queue+2,1);input->memory.write<2>(queue+8,1);input->memory.write<2>(queue+0xc,10);input->memory.write<1>(catalog+7,1);input->memory.write<2>(queue+0x30,old_code);compare(*input,7);}
    for(auto old_code:{0u,1u}){auto input=seed(7);input->memory.write<1>(match+0x7929,2);input->memory.write<2>(queue+0xe,10);input->memory.write<1>(catalog+4,3);input->memory.write<2>(queue+0x30+11*20,old_code);compare(*input,7);}
    auto history_wrap=seed(7);history_wrap->memory.write<2>(queue+0xe,11);history_wrap->memory.write<1>(catalog+4,2);compare(*history_wrap,7);
    auto cursor_wrap=seed(7);cursor_wrap->memory.write<2>(queue+8,10);cursor_wrap->memory.write<2>(queue+0xe,11);cursor_wrap->memory.write<1>(catalog+4,0);compare(*cursor_wrap,7);
    auto stamp=seed(7);stamp->memory.write<2>(match+0x794c,1000);compare(*stamp,7);
    auto zero_weight=seed(7);zero_weight->memory.write<4>(catalog+16,0);compare(*zero_weight,7);
    auto cap=seed(7);cap->memory.write<4>(catalog+16,100000);cap->memory.write<8>(doubles,float_bits<8>(1));cap->memory.write<4>(pool_end,pool);fill_pool(*cap,1);compare(*cap,7);
    auto second_reaction=seed(7);second_reaction->wr<4>(16,0x2153);second_reaction->memory.write<1>(match+0x7929,2);Options reaction;reaction.reactions={0,1};compare(*second_reaction,7,reaction);
    for(auto code:{0x1f46u,0x213eu}){auto input=seed(7);input->wr<4>(16,code);input->memory.write<1>(queue+1,1);input->memory.write<2>(match+0x77c2,9);input->memory.write<1>(match+0x77c4,1);compare(*input,7);}
    auto null_follow=seed(7);null_follow->memory.map(0,0x10000);null_follow->memory.copy_in(0,null_follow->memory.copy_out(match,0x10000));null_follow->wr<4>(20,0);null_follow->wr<4>(16,0x213e);null_follow->memory.write<1>(queue+1,1);compare(*null_follow,7);
    for(auto draw:{0u,1u,65534u}){auto input=seed(3);input->wr<4>(12,65536);fill_pool(*input,draw);input->memory.write<4>(pool_end,pool);input->memory.write<8>(doubles,float_bits<8>(1));compare(*input,3);}
    // Explicit register checkpoints exercise compiler-expanded RNG arms whose
    // nested derived bounds cannot naturally exceed the original thresholds.
    for(auto draw:{0u,1u,65534u}){auto input=seed(3);input->wr<4>(12,65536);fill_pool(*input,draw);input->memory.write<4>(pool_end,pool);Options o;o.registers={{0x101ff738,22,65536},{0x101ff824,21,65536},{0x101ff910,20,65536}};compare(*input,3,o);input->memory.write<8>(doubles,float_bits<8>(1));compare(*input,3,o);}
    for(auto condition:{2u,4u}){auto input=seed(4);input->memory.write<2>(packet,0x1f47);input->memory.write<2>(queue+0x30,0x2021);input->memory.write<4>(queue+0x3c,10);fill_pool(*input,1);Options o;o.forced={{condition==2?0x10200a7cu:0x10200abcu,std::uint8_t(condition)}};compare(*input,4,o);}
    auto classifier_guard=seed(7);classifier_guard->wr<4>(16,0x1f75);classifier_guard->memory.write<1>(queue+1,1);Options guard;guard.forced={{0x10201cc4,8}};compare(*classifier_guard,7,guard);
    auto catalog_guard=seed(7);Options catalog_case;catalog_case.registers={{0x10201364,24,0x1f3f}};compare(*catalog_guard,7,catalog_case);
    for(unsigned variant=0;variant<4;++variant)for(auto denominator:{1.0,65535.0}){auto input=seed(3);input->wr<4>(12,65536);fill_pool(*input,1);input->memory.write<4>(pool_end,pool);input->memory.write<8>(doubles,float_bits<8>(denominator));Options o;
        if(variant==0)o.forced={{0x101ff744,4}};
        if(variant==1){o.registers={{0x101ff738,22,65536}};o.forced={{0x101ff830,4}};}
        if(variant==2)o.registers={{0x101ff738,22,65536},{0x101ff824,21,65536}};
        if(variant==3)o.registers={{0x101ff738,22,65536},{0x101ff824,21,65536},{0x101ff910,20,65536}};
        compare(*input,3,o);
    }
    auto long_cap=seed(4);long_cap->memory.write<2>(packet,0x1f47);long_cap->memory.write<2>(queue+0x30,0x2021);long_cap->memory.write<4>(queue+0x3c,10);long_cap->memory.write<8>(doubles,float_bits<8>(1));fill_pool(*long_cap,1);Options long_arm;long_arm.forced={{0x10200abc,4}};compare(*long_cap,4,long_arm);
    // This older rule is shadowed by the earlier 1f86..1fbe rule for the
    // same previous event. Bypass only that earlier condition on both sides.
    auto shadowed=seed(4);shadowed->memory.write<2>(packet,0x1f9d);shadowed->memory.write<2>(queue+0x30,0x1f40);Options shadow;shadow.forced={{0x101ffd28,4}};compare(*shadowed,4,shadow);
    auto skip_scan=seed(7);skip_scan->memory.write<1>(queue,1);skip_scan->memory.write<1>(catalog+7,1);compare(*skip_scan,7);
    for(auto slot:{0u,10u}){auto input=seed(7);input->memory.write<1>(queue+1,255);input->memory.write<2>(queue+8,slot);input->memory.write<2>(queue+0xe,slot+1);input->memory.write<1>(catalog+4,0);compare(*input,7);}
    for(unsigned index=0;index<9;++index){auto input=seed(index);input->memory.map(fixture+0x99000,0x9000);input->memory.copy_in(fixture+0x99000,input->memory.copy_out(toc-0x8000,0x9000));input->wr<4>(8,fixture+0xa1000);compare(*input,index);}
    auto alias=seed(2);alias->memory.copy_in(stack+0x20,alias->memory.copy_out(packet,20));alias->wr<4>(16,stack+0x20);compare(*alias,2);
    for(unsigned index=1;index<=7;++index){auto input=seed(index);if(index==3)input->memory.write<4>(toc-0x7b84,0);else input->wr<4>((index==1||index==7)?12:16,0);auto before=interruptions;compare(*input,index);require(interruptions==before+1,"Required event pointer must fault");}
    for(auto draw:{0u,1u}){auto input=seed(3);input->wr<4>(12,65536);fill_pool(*input,draw);input->memory.write<4>(pool_end,pool);Options o;o.registers={{0x101ff738,22,65536}};compare(*input,3,o);}
    report_native();
    std::ofstream coverage(argv[1]);unsigned total=0;constexpr std::array<unsigned,9> expected{8,31,263,350,1346,16,48,810,45};
    for(unsigned index=0;index<9;++index){for(auto pc:complete_sites[index])coverage<<index<<" "<<hex_address(pc)<<'\n';require(root_returns[index]>0&&complete_sites[index].size()==expected[index],"Complete event source sites root="+hex_address(selection::entries[index])+" sites="+std::to_string(complete_sites[index].size()));total+=complete_sites[index].size();std::cout<<"Root "<<hex_address(selection::entries[index])<<" complete_sites="<<complete_sites[index].size()<<"/"<<expected[index]<<" ordinary_sites="<<ordinary_sites[index].size()<<" checkpoint_sites="<<checkpoint_sites[index].size()<<" returns="<<root_returns[index]<<'\n';}
    std::cout<<"Match event comparisons="<<cases<<" returns="<<returns<<" interruptions="<<interruptions<<" negatives="<<negatives<<" checkpoint_returns="<<checkpoint_returns<<" completed_sites="<<total<<"/2917\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
