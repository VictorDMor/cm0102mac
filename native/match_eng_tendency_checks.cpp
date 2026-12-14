#include "match_eng_tendency_kernel.hpp"
#include "compat/match/tendencies.hpp"
#include "native_fp.hpp"
#include <algorithm>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
using namespace cm::aot;
struct Op { unsigned kind; double a,b,c; unsigned site; };
template<std::uint32_t Site, class Floating>
double fused(Floating& fp, double a, double c, double b) {
    if constexpr (std::is_same_v<Floating, native_fp::Arithmetic>) return fp.template multiply_add<Site>(a, c, b);
    else return match_eng::tendency_detail::multiply_add<Site>(fp, a, c, b);
}
template<class Floating>
constexpr std::array<double(*)(Floating&,double,double,double),11> fused_operations{
    fused<0x101df2dc>,
    fused<0x101df778>,
    fused<0x101df784>,
    fused<0x101df794>,
    fused<0x101dfca8>,
    fused<0x101dfcb0>,
    fused<0x101dfcc8>,
    fused<0x101e018c>,
    fused<0x101e01f8>,
    fused<0x101e0240>,
    fused<0x101e0288>
};
struct StateObserver final : MemoryObserver {
    State* state = nullptr;
    void mapped(std::uint32_t,std::uint64_t) override {}
    void written(std::uint32_t,const std::uint8_t*,std::size_t) override {
        if (state) guest::Cpu(*state).set_f(29, 789.);
    }
    void cleared(std::uint32_t,std::uint64_t) override {}
};
void observation_checks(State& state) {
    using namespace match_eng::tendency_detail;
    const auto require=[](bool ok) { if (!ok) throw std::runtime_error("tendency observer qualification"); };
    state.budget=UINT64_MAX;
    require(native_allowed(state));
    NativeDrawingObserver drawing;
    state.memory.observer=&drawing; require(native_allowed(state));
    StateObserver diagnostic;
    state.memory.observer=&diagnostic; require(!native_allowed(state));
    state.memory.observer=nullptr; state.memory.date_observer=&diagnostic; require(!native_allowed(state));
    state.memory.date_observer=nullptr;
    std::vector<std::pair<std::uint32_t,unsigned>> reads;
    state.memory.read_trace=&reads; require(!native_allowed(state));state.memory.read_trace=nullptr;
    state.budget=1; require(!native_allowed(state));state.budget=UINT64_MAX;
    dispatch_probe=+[](State&) {return false;};require(!native_allowed(state));dispatch_probe=nullptr;
    guest::Cpu c(state);
    ObservedKernel observed(c);
    observed.ratings.first=123.; require(c.f(29)==123.);
    c.set_f(29,456.); require(double(observed.ratings.first)==456.);
    require(!passive_season_replay_observer(&diagnostic));
    state.memory.map(0x50000000, 8);
    diagnostic.state=&state;state.memory.observer=&diagnostic;
    c.put32(0x50000000, 0);
    require(double(observed.ratings.first)==789.);
    state.memory.observer=nullptr;
}
void attribute_checks(State& state) {
    constexpr std::uint32_t field = 0x51000000, record = field + 0x100, partial = field + 0x200;
    auto& memory = state.memory;
    guest::Cpu c(state);
    memory.map(field, 4);
    memory.map(record + 0x1b, 0x44 - 0x1b + 1);
    memory.map(partial + 0x1b, 0x44 - 0x1b);
    c.put32(field, record);
    c.put8(record + 0x1b, 128);
    c.put8(record + 0x44, 127);
    c.put8(partial + 0x1b, 255);
    using Reads = std::vector<std::pair<std::uint32_t, unsigned>>;
    Reads reads;
    const auto check_edges = [](const auto& read) {
        if (read(0x1b) != -128 || read(0x44) != 127) throw std::runtime_error("Signed attribute limits");
    };
    tendency_data::with_attributes(c, field, record, check_edges);
    for (const auto offset : {0x1au, 0x45u}) {
        bool fault = false;
        try {
            tendency_data::with_attributes(c, field, record, [&](const auto& read) { (void)read(offset); });
        } catch (const std::runtime_error& error) {
            fault = error.what() == "Unmapped data access at " + hex_address(record + offset);
        }
        if (!fault) throw std::runtime_error("Attribute beyond borrowed range must use a checked load");
    }
    memory.read_trace = &reads;
    tendency_data::with_attributes(c, field, record, check_edges);
    memory.read_trace = nullptr;
    if (reads != Reads{{field, 4}, {record + 0x1b, 1}, {field, 4}, {record + 0x44, 1}})
        throw std::runtime_error("Attribute trace must reload the record pointer");
    // A shortened record can serve the first byte. Its unmapped end must
    // fault only when the actual calculation reaches that byte.
    c.put32(field, partial);
    bool first_read = false, fault = false;
    try {
        tendency_data::with_attributes(c, field, partial, [&](const auto& read) {
            first_read = read(0x1b) == -1;
            (void)read(0x44);
        });
    } catch (const std::runtime_error& error) {
        fault = error.what() == "Unmapped data access at " + hex_address(partial + 0x44);
    }
    if (!first_read || !fault) throw std::runtime_error("Partial attribute mapping");
}

void conversion_checks(guest::Cpu& original, guest::Cpu& native) {
    // XE is a control bit. A valid but inexact conversion must trap when
    // it is enabled, even under the native-first status-bit contract.
    for (const bool enabled : {false, true}) for (const auto value : {-1.75, -0.0, 0.5, 42.0, 2147483647.5}) {
        original.s.registers.fill(0);
        original.s.wr<1>(1308, enabled);
        native.s.registers = original.s.registers;
        const auto convert = [value](auto arithmetic) {
            std::pair<std::uint64_t, std::string> outcome{};
            try { outcome.first = arithmetic.fctiwz(1, value); }
            catch (const std::runtime_error& error) { outcome.second = error.what(); }
            return outcome;
        };
        const auto expected = convert(guest::Fpu(original));
        const auto actual = convert(native_fp::Arithmetic(native));
        // These are integer spill bits. A sign-extended negative integer
        // is a NaN if the two registers are compared as doubles.
        const auto destination = guest::reg::fpr(1);
        if (expected != actual || (!expected.second.empty() && original.s.r<8>(destination) != native.s.r<8>(destination)))
            throw std::runtime_error("Inexact conversion with XE=" + std::to_string(enabled) +
                                     " value=" + std::to_string(value) + " expected: " + expected.second +
                                     " actual: " + actual.second);
    }
}

int main() {
    auto left=std::make_unique<State>(),right=std::make_unique<State>();
    observation_checks(*left);
    attribute_checks(*left);
    auto production = std::make_unique<State>();
    guest::Cpu cpu(*production);
    guest::Cpu a(*left),b(*right);
    conversion_checks(a, cpu);
    std::uint64_t rng=0xf5417e6ab;
    auto next=[&]() {rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng;};
    const double edges[]={0.,-0.,1.,-1.,0.5,-0.5,2147483647.,2147483648.,-2147483648.,-2147483649.,
        std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),
        std::bit_cast<double>(0x7ff8000000000001ULL),std::bit_cast<double>(0x7ff0000000000001ULL),1e-300,1e300};
    unsigned operations=0,exceptions=0;
    std::array<unsigned,fused_operations<guest::Fpu>.size()> fused_executions{};
    for(unsigned test=0;test<10000;++test) {
        left->registers.fill(0);
        for(unsigned i=1280;i<1312;++i)left->registers[i]=next()&1;
        right->registers=left->registers;
        production->registers=left->registers;
        std::vector<Op> ops;
        auto number=[&] {return (next()%3) ? double(std::int32_t(next()))/128 : edges[next()%std::size(edges)];};
        for(unsigned i=0,n=1+next()%32;i<n;++i)
            ops.push_back({unsigned(next()%12),number(),number(),number(),unsigned(next()%fused_executions.size())});
        guest::Fpu old(a); match_eng::tendency_detail::Arithmetic candidate(b);
        auto run=[&](auto& fp) {
            std::vector<std::uint64_t> results;
            std::string error;
            for(const auto& op:ops)try {
                double value=0;
                switch(op.kind) {
                    case 0:value=fp.fadd(op.a,op.b);break;
                    case 1:value=fp.fsub(op.a,op.b);break;
                    case 2:value=fp.fmul(op.a,op.b);break;
                    case 3:value=fp.fdiv(op.a,op.b);break;
                    case 4:value=fp.fadds(op.a,op.b);break;
                    case 5:value=fp.fsubs(op.a,op.b);break;
                    case 6:value=fp.fmuls(op.a,op.b);break;
                    case 7:value=fp.frsp(op.a);break;
                    case 8:results.push_back(fp.fctiwz(1,op.a));continue;
                    case 10:value=fp.fdivs(op.a,op.b);break;
                    case 11:fp.fcmp(0,op.a,op.b);value=0;break;
                    case 9:
                        if constexpr(std::is_same_v<std::remove_reference_t<decltype(fp)>,match_eng::tendency_detail::Arithmetic>)
                            ++fused_executions[op.site];
                        value=fused_operations<std::remove_reference_t<decltype(fp)>>[op.site](fp,op.a,op.b,op.c);
                        break;
                }
                results.push_back(std::bit_cast<std::uint64_t>(value));
            } catch(const std::exception& e) {error=e.what();break;}
            return std::pair{results,error};
        };
        auto expected=run(old),actual=run(candidate);
        candidate.publish();
        native_fp::Arithmetic native(cpu);
        const auto values = run(native);
        if (values != expected ||
            !std::equal(left->registers.begin() + 1304, left->registers.begin() + 1312, production->registers.begin() + 1304)) {
            std::cerr << "Native value or FPSCR control mismatch at sequence " << test
                      << " expected " << expected.first.size() << " results (" << expected.second
                      << "), actual " << values.first.size() << " (" << values.second << ")\n";
            return 1;
        }
        if(expected!=actual || left->registers!=right->registers) {
            std::cerr<<"Mismatch sequence "<<test<<" result "<<(expected!=actual)<<'\n';
            for(unsigned i=0;i<left->registers.size();++i)if(left->registers[i]!=right->registers[i])
                std::cerr<<i<<" expected="<<unsigned(left->registers[i])<<" got="<<unsigned(right->registers[i])<<'\n';
            return 1;
        }
        operations+=unsigned(expected.first.size());exceptions+=!expected.second.empty();
    }
    for(const auto count:fused_executions)if(!count) {
        std::cerr<<"A fixed multiply-add site was not exercised\n";return 1;
    }
    std::cout<<"10000 native arithmetic sequences match, "<<operations<<" completed operations, "<<exceptions
             <<" matched exceptions, "<<fused_executions.size()<<" fixed multiply-add sites\n";
}
