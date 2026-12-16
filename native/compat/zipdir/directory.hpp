#pragma once
#include "call.hpp"

namespace cm::aot::zipdir {

struct DirectoryInput {
    Call& call;
    guest::Cpu& c;
    Word directory, stream;

    bool signature() {
        call.transfer<true>(0x10748ae4);
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
    bool version_is(Word version) const {
        c.set(0, c.u8(directory));
        c.compare_logical(0, c.r(0), version);
        return c.r(0) == version;
    }
    void set_version(Word version) {
        c.set({{0, version}, {31, 1}});
        c.put8(directory, version);
    }
    bool entries(Word count) {
        c.set(0, c.r(31));
        call.record(c.r(0));
        c.set({{3, directory + rules::signature_size}, {4, rules::entry_size}, {5, count}, {6, stream}});
        call.transfer<true>(0x10748b44);
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
};

inline void read_directory(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10748ab0, services);
    auto& c = call.cpu;
    DirectoryInput input{call, c, c.r(3), c.r(4)};
    c.set(0, c.lr());
    call.spill(31);
    c.set({{31, 0}, {5, 1}});
    call.spill(30);
    c.set({{30, input.stream}, {6, input.stream}, {4, rules::signature_size}});
    call.spill(29);
    c.set(29, input.directory);
    call.push(0x50);
    c.set(3, rules::read_directory(input));
    call.restore<29>(0x50);
}

inline void write_directory(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10748b80, services);
    auto& c = call.cpu;
    c.set({{0, c.lr()}, {7, rules::directory_size & 0xffff0000u}});
    call.save_link();
    c.set({{6, c.r(4)}, {5, 1}, {4, rules::directory_size}});
    call.allocate_frame(0x40);
    call.transfer<false>(0x10748ba0);
    call.restore<32>(0x40);
}
} // namespace cm::aot::zipdir
