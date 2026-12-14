#include "match_event_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "match_debugger_factory.hpp"
#include "semantic_io_checks.hpp"
#include "code_fragment_adapter.hpp"
#include "match_turbo.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "process_bridge.hpp"
#include "application_exit.hpp"
#include "guest_abi.hpp"
#include "guest_context_transfer.hpp"
#include <chrono>
#include <string_view>

namespace {
using namespace cm::semantic_io_checks;
namespace selection=cm::aot::match_event;
// MATCH_ENG owns the actor address and ball-cell side component roots.
using selection::first_owner;
constexpr unsigned end_owner = selection::entries.size();
constexpr unsigned owner_count = end_owner - first_owner;
static_assert(owner_count == 7);
enum class Path { direct, generated, cfm, original_bl };
constexpr std::array<std::uint32_t, end_owner> callsites{
    0x10201be8, 0x101ffbac, 0x1020135c, 0x10200b70, 0x1020128c, 0x101ffef0, 0x102002e4, 0x10201310, 0x10201cac
};
enum class Mode { modern, original, entry_original, profile };
struct Clock:CodeFragmentBoundaryObserver {
    std::uint64_t base=native_microseconds();unsigned count=0;
    struct Event {bool leave;std::string name;decltype(State::registers) registers;std::uint32_t pc;bool operator==(const Event&)const=default;};
    std::vector<Event> events;
    void enter(const State&,std::uint32_t,bool)override{}void leave(State&,std::uint32_t,bool)override{}
    void import_enter(const State& s,const char* name)override{events.push_back({false,name,s.registers,s.pc});}
    void import_leave(const State& s,const char* name)override{events.push_back({true,name,s.registers,s.pc});}
    bool import_fixture(State& s,const char* name)override {
        if(std::string_view(name)=="CarbonLib::WaitNextEvent" || std::string_view(name)=="CarbonLib::GetNextEvent")throw std::runtime_error("Selection awaits native event input");
        if(std::string_view(name)!="CarbonLib::Microseconds")return false;
        s.memory.write<8>(s.r<4>(12),base+1000000ULL*++count);s.pc=s.r<4>(4128);return true;
    }
};
struct Capture:MatchEventBoundaryObserver {
    std::array<std::unique_ptr<State>,selection::entries.size()> inputs;
    void enter(const State& s,std::uint32_t root,bool original)override {
        if(original)return;
        const auto entry=std::find(selection::entries.begin(),selection::entries.end(),root);
        if(entry==selection::entries.end()) {
            require(std::ranges::find(selection::commentary_entries,root)!=selection::commentary_entries.end(),
                    "Unknown target capture");
            return; // Commentary has its own route checks.
        }
        auto& input=inputs[unsigned(entry-selection::entries.begin())];
        if(input)return;
        input=clone(s);input->platform=s.platform;input->wr<4>(4128,return_sentinel);
    }
    void leave(State&,std::uint32_t,bool,MatchEventOutcome)override{}
};
std::array<unsigned, end_owner> confirmed{};
using Counts = std::array<unsigned, end_owner>;
std::array<Counts, end_owner> completed_children{};
Counts random_calls{};
struct Negative:MatchEventBoundaryObserver {
    unsigned corruptions = 0;
    unsigned index;
    bool negative = false;
    Counts returned{};
    explicit Negative(unsigned value):index(value){}
    void enter(const State&,std::uint32_t,bool)override{}
    void leave(State& s,std::uint32_t entry,bool original,MatchEventOutcome result)override{
        if(original||result!=MatchEventOutcome::returned)return;
        const auto found=std::find(selection::entries.begin(),selection::entries.end(),entry);
        if(found==selection::entries.end()){
            require(std::ranges::find(selection::commentary_entries,entry)!=selection::commentary_entries.end(),
                    "Unknown target outcome");
            return;
        }
        ++returned[unsigned(found-selection::entries.begin())];
        if(negative&&entry==selection::entries[index]){++corruptions;s.wr<4>(12,s.r<4>(12)^1);}
    }
};
struct OwnedBacking {
    std::filesystem::path directory;
    ~OwnedBacking(){std::error_code e;if(!std::filesystem::exists(directory,e)||e||std::filesystem::is_symlink(directory,e)||e)return;
        for(const auto& p:std::filesystem::recursive_directory_iterator(directory,e))if(e||p.is_symlink(e)||e)return;
        std::filesystem::remove_all(directory,e);}
};
unsigned cases=0,returns=0,budgets=0,negatives=0,faults=0;
std::string execute(State& s,Path path,unsigned index) {
    try {
        if(path==Path::direct)try_modern_match_event(s,selection::entries[index]);
        else if(path==Path::original_bl){s.pc=callsites.at(index);run_until(s,callsites.at(index)+4);}
        else {
            if(path==Path::cfm){s.memory.write<4>(fixture+0x400,selection::entries[index]);s.memory.write<4>(fixture+0x404,s.r<4>(8));s.wr<4>(48,fixture+0x400);s.pc=0x10781320;}
            run_until(s,return_sentinel);
        }
    }catch(const std::exception& error){return error.what();}
    return {};
}
void compare(const State& input,unsigned index,Path path,Mode mode,unsigned limit=50000000,bool negative=false,unsigned fault=0,unsigned corrupt_root=UINT32_MAX) {
    auto a=clone(input),b=clone(input);a->platform=b->platform=input.platform;
    for(auto* s:{a.get(),b.get()}){s->memory.map(fixture,0x2000);s->pc=selection::entries[index];s->wr<4>(4128,return_sentinel);s->budget=s->executed+limit;}
    if(fault)for(auto* s:{a.get(),b.get()}){
        if(index==3)s->memory.write<4>(s->r<4>(8)-0x7b84,0);else s->wr<4>(index==7?12:16,0);
    }
    match_event_diagnostics(*a).original=true;auto& d=match_event_diagnostics(*b);
    reset_rng_diagnostics(*b);
    if(mode==Mode::original)d.original=true;if(mode==Mode::entry_original)d.entry_original[index]=true;
    Negative mutation(corrupt_root==UINT32_MAX?index:corrupt_root);mutation.negative=negative;if(mode==Mode::modern)d.observer=&mutation;
    Clock old_clock,new_clock;new_clock.base=old_clock.base;a->code_fragment_observer=&old_clock;b->code_fragment_observer=&new_clock;
    Effects x,y;x.state=a.get();y.state=b.get();a->memory.date_observer=&x;b->memory.date_observer=&y;
    const auto expected=execute(*a,path,index),actual=execute(*b,path,index);
    a->memory.date_observer=b->memory.date_observer=nullptr;a->code_fragment_observer=b->code_fragment_observer=nullptr;d.observer=nullptr;
    const auto label="Production event entry="+hex_address(selection::entries[index])+" case="+std::to_string(cases)+" path="+std::to_string(unsigned(path))+" mode="+std::to_string(unsigned(mode));
    require(expected==actual,label+" original="+expected+" modern="+actual);
    require(fault?expected.starts_with("Unmapped data access at "):limit==50000000?expected.empty():expected=="Native instruction budget exhausted",label+" unexpected boundary="+expected);
    require(old_clock.count==new_clock.count && old_clock.events==new_clock.events,label+" host input/import ABI");
    if (negative) {
        require(mutation.corruptions > 0, label + " did not reach the selected result");
        bool rejected = false;
        try { Image(*a).compare(*b, label); }
        catch (const std::runtime_error& error) {
            if (corrupt_root == UINT32_MAX && !std::string_view(error.what()).contains("register byte=15 ")) throw;
            rejected = true;
        }
        require(rejected, label + " accepted the changed result");
        ++negatives;
    } else {
        Image(*a).compare(*b, label, fault);
        require(x.bytes == y.bytes, label + " ordered effects");
        if (mode == Mode::original || mode == Mode::profile || limit < 50000000)
            require(a->executed == b->executed, label + " generated accounting");
    }
    require(!d.original_body && !d.dispatch_escapes,label+" own-body scope residue/dispatch escape");
    if(mode==Mode::modern){require(d.calls[index]>=1 && !d.original_calls[index] && !d.profile_original_calls[index],label+" no dedicated modern call");
        require(d.returns[index]==(expected.empty()?d.calls[index]:0) && d.budget_stops[index]==unsigned(!fault&&!expected.empty()) && d.faults[index]==unsigned(bool(fault)),label+" productive outcome counts");}
    else {require(!d.calls[index] && !d.returns[index],label+" original control entered C++ root");require(mode==Mode::profile?d.profile_original_calls[index]>=1:d.original_calls[index]>=1,label+" selected original/profile not reached");}
    if(mode==Mode::modern&&expected.empty()&&!negative){
        ++confirmed[index];
        for(unsigned child=0;child<end_owner;++child)completed_children[index][child]+=mutation.returned[child]-(child==index?1u:0u);
        random_calls[index]+=b->rng_calls[0];
    }
    ++cases;returns+=expected.empty();budgets+=!fault&&!expected.empty();faults+=bool(fault);
}
void matrix(const State& input,unsigned index,bool profile) {
    for (auto path : {Path::direct, Path::generated, Path::cfm, Path::original_bl}) {
        if (profile) compare(input, index, path, Mode::profile);
        else for (auto mode : {Mode::modern, Mode::original, Mode::entry_original})
            compare(input, index, path, mode);
    }
    if (!profile) {
        compare(input, index, Path::generated, Mode::modern, 50000000, true);
        // Only generated bodies charge original instructions. Stop on
        // each of the first three instructions of the selected original.
        for (unsigned cut = 0; cut < 3; ++cut)
            compare(input, index, Path::generated, Mode::entry_original, cut);
    }
}
}
std::unique_ptr<State> prepare_input(const State& input,unsigned index,std::uint32_t queue,std::uint32_t match){
    auto s=clone(input);s->platform=input.platform;s->memory.map(fixture,0x2000);s->memory.copy_in(fixture+0x800,s->memory.copy_out(queue+0x30,20));s->memory.write<2>(fixture+0x800,0x1f40);
    s->wr<4>(12,queue);s->wr<4>(16,fixture+0x800);s->wr<4>(20,match);s->wr<4>(24,0);s->wr<4>(28,0);s->wr<4>(32,UINT32_MAX);s->wr<4>(36,UINT32_MAX);s->wr<4>(40,0);
    if(index==0||index==1){s->wr<4>(12,match);s->wr<4>(16,0);s->wr<4>(20,0);}
    if(index==2){s->wr<4>(20,s->memory.read<4>(match+0x30d8));s->wr<4>(24,s->memory.read<1>(match+1));}
    if(index==3)s->wr<4>(12,100000);
    if(index==5||index==6)s->wr<4>(20,queue+0x30);
    if(index==7)s->wr<4>(16,0x1f40);
    if(index==8)s->wr<4>(16,0x1f46);
    return s;
}
void prepare_pool(State& s,unsigned value,bool wrap){
    const auto toc=std::uint32_t(s.r<4>(8)),base=std::uint32_t(s.memory.read<4>(toc-0x7b8c));
    const auto end_ref=std::uint32_t(s.memory.read<4>(toc-0x7b88)),cursor_ref=std::uint32_t(s.memory.read<4>(toc-0x7b84)),salt_ref=std::uint32_t(s.memory.read<4>(toc-0x7b90));
    const auto last=std::uint32_t(s.memory.read<4>(end_ref));require(last>=base&&last-base<=0x20000,"Actual bounded random pool base="+hex_address(base)+" last="+hex_address(last));
    for(auto address=base;address<=last;address+=2)s.memory.write<2>(address,value);
    s.memory.write<4>(cursor_ref,wrap?last:base);s.memory.write<4>(salt_ref,0);
}
// Leave the child at the exact return boundary and interrupt its caller.
// Neither kind of nonlocal exit may run the pending emitter epilogue.
struct Interrupt : MatchEventBoundaryObserver {
    GuestDispatchScope& receiver;
    bool transfer;
    unsigned raised = 0, unwound = 0;
    explicit Interrupt(GuestDispatchScope& scope, bool redirect) : receiver(scope), transfer(redirect) {}
    void enter(const State&, std::uint32_t, bool) override {}
    void leave(State& s, std::uint32_t entry, bool, MatchEventOutcome outcome) override {
        if (entry == selection::entries[4] && outcome == MatchEventOutcome::returned) {
            ++raised;
            if (transfer) throw GuestContextTransfer{&s, &receiver};
            throw ApplicationExit{};
        }
        if (entry == selection::entries[7]) {
            require(outcome == (transfer ? MatchEventOutcome::context_transfer : MatchEventOutcome::terminated),
                    "Emitter reported an incorrect nonlocal exit");
            ++unwound;
        }
    }
};

void interrupted_emitter(const State& base, bool transfer) {
    std::unique_ptr<Image> expected;
    for (bool original : {true, false}) {
        auto input = clone(base);
        auto& s = *input;
        s.platform = base.platform;
        s.pc = selection::entries[7];
        s.wr<4>(4128, return_sentinel);
        s.budget = s.executed + 50000000;
        auto& d = match_event_diagnostics(s);
        d.original = original;
        {
            GuestDispatchScope receiver(s);
            Interrupt hook(receiver, transfer);
            d.observer = &hook;
            try {
                run_until(s, return_sentinel);
                throw std::runtime_error("Interrupted emitter returned");
            } catch (const GuestContextTransfer& exit) {
                require(transfer && receiver.resumes(exit), "Context transfer missed its receiver");
            } catch (const ApplicationExit&) {
                require(!transfer, "Unexpected application exit");
            }
            d.observer = nullptr;
            require(hook.raised == 1 && hook.unwound == 1 && s.dispatch_scope == &receiver &&
                    !s.native_scope && !d.original_body && !d.dispatch_escapes, "Incomplete event unwind");
        }
        require(!s.dispatch_scope && !d.returns[7] && !d.faults[7] &&
                d.transfers[7] == unsigned(!original && transfer) &&
                d.terminations[7] == unsigned(!original && !transfer), "Event exit accounting");
        if (original) expected = std::make_unique<Image>(s);
        else expected->compare(s, "Interrupted emitter");
    }
}

void composition(const State& base, std::uint32_t queue, std::uint32_t match) {
    // Use a real match and queue, three finite weights and no rendering.
    auto event = prepare_input(base, 7, queue, match);
    auto& memory = event->memory;
    memory.write<1>(match + 0x7929, 0);
    memory.write<4>(match + 0x3118, fixture + 0x1800);
    memory.write<4>(fixture + 0x1818, 0);
    memory.write<1>(queue, 0);
    memory.write<1>(queue + 1, 1);
    memory.write<1>(queue + 3, 0);
    memory.write<1>(queue + 4, 0);
    memory.write<2>(queue + 6, 0);
    memory.write<2>(queue + 8, 0);
    const auto catalog = std::uint32_t(memory.read<4>(event->r<4>(8) - 0x5298));
    memory.write<1>(catalog, 0);
    memory.write<1>(catalog + 2, 0);
    memory.write<1>(catalog + 4, 1);
    memory.write<1>(catalog + 7, 0);
    memory.write<4>(catalog + 8, fixture + 0x1000);
    memory.write<2>(catalog + 12, 3);
    memory.write<4>(catalog + 16, 90000);
    for (unsigned n = 0; n < 3; ++n) memory.write<2>(fixture + 0x1000 + n * 0x10c, 30000);
    prepare_pool(*event, 1, true);
    compare(*event, 7, Path::generated, Mode::modern);
    for (unsigned child : {2u, 3u, 4u, 8u})
        require(completed_children[7][child] > 0, "Missing emitter child " + hex_address(selection::entries[child]));
    require(random_calls[7] > 0, "Missing RNG reseed during emission");
    for (unsigned child : {4u, 2u}) compare(*event, 7, Path::generated, Mode::modern, 50000000, true, 0, child);
    for (bool transfer : {false, true}) interrupted_emitter(*event, transfer);

    // Swap the participants or supply a wildcard second participant.
    for (unsigned comparison : {5u, 6u}) {
        auto input = prepare_input(base, 4, queue, match);
        auto& m = input->memory;
        m.write<2>(queue + 6, 0);
        m.write<2>(queue + 8, 1);
        m.write<2>(fixture + 0x800, comparison == 5 ? 0x1f46 : 0x1f4a);
        m.write<2>(queue + 0x30, comparison == 5 ? 0x213e : 0x1f4d);
        m.write<1>(fixture + 0x805, 0);
        m.write<1>(fixture + 0x806, 0);
        m.write<1>(fixture + 0x807, 1);
        m.write<1>(fixture + 0x808, 0);
        m.write<1>(queue + 0x35, comparison == 5 ? 1 : 0);
        m.write<1>(queue + 0x36, 0);
        m.write<1>(queue + 0x37, 255);
        m.write<1>(queue + 0x38, 0);
        prepare_pool(*input, 1, false);
        compare(*input, 4, Path::generated, Mode::modern);
        require(completed_children[4][comparison] > 0, "Missing transition child " + hex_address(selection::entries[comparison]));
    }
}

void require_matrix(bool profile, unsigned prepared) {
    if (profile) {
        require(cases == owner_count * 4 && returns == cases && !budgets && !negatives && !faults,
                "Incomplete profile route matrix");
        return;
    }
    // Four paths times three modes, a corrupted result and three budget
    // controls per owner. Six readers also fault. Five composition checks.
    require(cases == owner_count * 16 + 6 + 5 + prepared && negatives == owner_count + 2 &&
            budgets == owner_count * 3 && faults == 6 && returns + budgets + faults == cases,
            "Incomplete event route matrix");
    for (unsigned index = first_owner; index < end_owner; ++index) {
        require(confirmed[index] >= 4, "Missing productive event path");
        std::cout << "Root " << hex_address(selection::entries[index])
                  << " verified_returns=" << confirmed[index] << " rng_calls=" << random_calls[index] << " children=";
        for (auto count : completed_children[index]) std::cout << count << ",";
        std::cout << '\n';
    }
}

// A controlled entry point for the existing match in play. This mode uses
// no platform, game creation, input capture or on-disk state changes.
void existing_match(const std::filesystem::path& path, bool profile) {
    State base;
    load_match_snapshot(base, path);
    guest::Cpu c(base);
    const auto match = c.u32(c.r(3));
    require(base.pc == 0x1021b860 && c.r(3) == match + 0xe030 && c.u32(c.r(4) + 0x1a4) == match,
            "Expected a live match input");
    const auto queue = c.u32(match + 0x79f4);
    require(queue, "Match has no commentary queue");
    if (!profile) composition(base, queue, match);
    for (unsigned index = first_owner; index < end_owner; ++index) {
        const auto input = prepare_input(base, index, queue, match);
        matrix(*input, index, profile);
        if (!profile && index != 8) compare(*input, index, Path::generated, Mode::modern, 50000000, false, 1);
    }
    require_matrix(profile, 0);
}

static void fresh_checks(int argc, char** argv) {
    require(argc==4||argc==5,"Expected original program, game, fresh backing and optional profile directory");
    const bool profile=argc==5;require(profile==match_pc_profile_enabled(),"Profile request/flag mismatch");set_match_turbo_enabled(false);
    const auto root=std::filesystem::path(argv[3])/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());OwnedBacking cleanup{root};
    if(profile){
        for(unsigned index=first_owner;index<end_owner;++index){State input;load_program(input,argv[1]);input.platform=std::make_shared<NativePlatform>(argv[2],root,AudioMode::offline);load_match_snapshot(input,std::filesystem::path(argv[4])/(hex_address(selection::entries[index])+".snapshot"));require(input.pc==selection::entries[index],"Captured real-caller event entry");matrix(input,index,true);}
    }else{
        auto game=cm::aot::match_debugger::create_match({argv[1],argv[2],root},{677,5677,12345,2001,194});auto& world=*game.state;
        match_event_diagnostics(world)={};Capture capture;match_event_diagnostics(world).observer=&capture;
        for(unsigned step=0;step<600;++step){world.wr<4>(12,game.match);world.wr<4>(16,1);world.wr<4>(4128,return_sentinel);world.pc=0x101d3f60;world.budget=world.executed+cm::aot::match_debugger::fresh_match_step_limit;run_until(world,return_sentinel);}
        match_event_diagnostics(world).observer=nullptr;const auto natural=match_event_diagnostics(world).calls;const auto& nd=match_event_diagnostics(world);
        for(unsigned n=first_owner;n<end_owner;++n)require(natural[n]==nd.returns[n]&&!nd.original_calls[n]&&!nd.faults[n]&&!nd.budget_stops[n]&&!nd.dispatch_escapes,"Natural productive event outcomes");
        for(unsigned n:{2u,4u,7u})require(bool(capture.inputs[n])&&natural[n]>0,"Measured natural event/transition/qualifier capture");
        const auto& base=*capture.inputs[7];const auto queue=std::uint32_t(base.r<4>(12));require(base.r<4>(20)==game.match&&queue,"Actual event queue and match context");
        std::array<std::uint64_t, end_owner> prepared{};unsigned prepared_comparisons=0;
        for(unsigned index=first_owner;index<end_owner;++index)if(!capture.inputs[index]){
            auto input=prepare_input(base,index,queue,game.match);auto& d=match_event_diagnostics(*input);d={};d.observer=&capture;input->pc=callsites[index];input->budget=input->executed+50000000;run_until(*input,callsites[index]+4);d.observer=nullptr;
            require(d.calls[index]>=1&&d.calls[index]==d.returns[index]&&!d.original_calls[index]&&!d.faults[index]&&!d.budget_stops[index]&&!d.dispatch_escapes,"Prepared complete indexed original BL event root");
            prepared[index]=d.calls[index];require(bool(capture.inputs[index]),"Prepared original BL capture");compare(*capture.inputs[index],index,Path::original_bl,Mode::modern);++prepared_comparisons;
        }
        composition(base, queue, game.match);
        const auto snapshots=std::filesystem::path(argv[3]).parent_path()/"match-event-live-profile";std::filesystem::create_directories(snapshots);
        for(unsigned index=first_owner;index<end_owner;++index){
            require(bool(capture.inputs[index])&&natural[index]+prepared[index]>0,"Dedicated event caller coverage");save_runtime_snapshot(*capture.inputs[index],snapshots/(hex_address(selection::entries[index])+".snapshot"));matrix(*capture.inputs[index],index,false);
            // Classification reads only its signed argument.
            if(index!=8)compare(*capture.inputs[index],index,Path::generated,Mode::modern,50000000,false,1);
            std::cout<<"Integrated event entry="<<hex_address(selection::entries[index])<<" natural_calls="<<natural[index]<<" prepared_bl_calls="<<prepared[index]<<std::endl;
        }
        require_matrix(false, prepared_comparisons);
    }
    if (profile) require_matrix(true, 0);
}

int main(int argc,char** argv){try {
    if (argc >= 2 && std::string_view(argv[1]) == "--play") {
        const bool profile = argc == 4 && std::string_view(argv[3]) == "--profile";
        require(argc == (profile ? 4 : 3) && profile == match_pc_profile_enabled(), "Expected --play SNAPSHOT [--profile]");
        set_match_turbo_enabled(false);
        existing_match(argv[2], profile);
    } else {
        fresh_checks(argc, argv);
    }
    std::cout<<"PASS: production match event cases="<<cases<<" returns="<<returns<<" budgets="<<budgets<<" negatives="<<negatives<<" faults="<<faults<<"; actual-context direct/generated/CFM, original/profile controls, complete state, effects and import boundaries\n";
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
