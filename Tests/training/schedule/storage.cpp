#include "stream.hpp"
#include "compat/training/schedule/probe.hpp"

namespace cm::checks::schedule {
namespace {
namespace owner = cm::aot::training::schedule;
namespace io = stream;

// The oracle compares traces and all bytes. Independently reconstruct
// the expected file order and visible prefix for every truncation.
void prefix(const State& in, const State& out, bool loading, Word limit) {
    auto row = in.memory.copy_out(plan, 152);
    auto disk = in.memory.copy_out(io::bytes, io::size);
    for (Word i = 0; i < limit; ++i) {
        const Word offset = i < 108 ? 40 + i : 4 + i - 108;
        if (loading) {
            if (limit >= 108) row[offset] = disk[i];
        } else
            disk[i] = row[offset];
    }
    const bool complete = limit == 144;
    if (complete) {
        row[45] = 0x77;
        row[46] = 0;
        row[148] = row[149] = 1;
    }
    require(out.r<4>(12) == complete && out.r<4>(8) == toc && out.memory.read<1>(io::closes) == 1 &&
                out.memory.read<4>(io::position) == limit && row == out.memory.copy_out(plan, row.size()) &&
                disk == out.memory.copy_out(io::bytes, disk.size()),
            "file prefix " + std::to_string(limit));
}

void files(bool loading) {
    const auto entry = loading ? read_file : write_file;
    const auto run = loading ? owner::transfer<true> : owner::transfer<false>;
    auto state = io::record(entry);
    guest::Cpu c(*state);
    for (Word n = 0; n <= io::size; ++n) {
        const auto out =
            suite.compare(*state, run, {.reply = io::Device{n}, .mutation = true, .repeat_unobserved = n == io::size});
        prefix(*state, *out, loading, n);
    }
    for (Word cursor : {0, 108, 113, 125, 126, 128}) {
        const auto out = suite.compare(*state, run, {.reply = io::Device{.extra_at = cursor}, .mutation = true});
        require(out->r<4>(12) == 0 && out->memory.read<1>(io::closes) && !out->memory.read<1>(plan + 148),
                "oversized item count");
    }
    const io::Device change{.change_on_open = true};
    suite.compare(*state, run, {.reply = change, .mutation = true});
    interrupt_calls(*state, run, change, loading ? 10 : 9);
    for (Word n : {0, 108, 113, 125, 126, 128}) {
        suite.compare(*state, run, {.reply = io::Device{n}, .stop_on = io::close});
    }
    if (loading) {
        for (auto offset : {0, 1, 2, 3, 4}) {
            const auto value = c.u8(io::bytes + offset);
            c.put8(io::bytes + offset, value ^ 0x80);
            const auto out = suite.compare(*state, run, {.reply = io::Device{}, .mutation = true});
            require(!out->r<4>(12) && out->memory.read<1>(io::closes) &&
                        state->memory.copy_out(plan, 152) == out->memory.copy_out(plan, 152),
                    "unvalidated header");
            suite.compare(*state, run, {.reply = io::Device{}, .stop_on = io::close});
            c.put8(io::bytes + offset, value);
        }
    } else {
        c.put32(plan + 40, 0);
        c.put8(plan + 44, 0xff);
        auto out = suite.compare(*state, run, {.reply = io::Device{}, .mutation = true});
        prefix(*state, *out, false, 144);
    }
    auto refused = suite.compare(*state, run, {.reply = io::Device{.refuse = true}});
    require(!refused->r<4>(12) && !refused->memory.read<1>(io::closes), "closing failed open");
    c.set(4, 0);
    suite.compare(*state, run);
    c.set(4, path);
    c.set(2, end + 0x4c6c);
    suite.compare(*state, run, {.fault = true});
    c.set(2, toc);
    c.set(3, end - 0x28);
    suite.compare(*state, run, {.reply = io::Device{.change_on_open = true}, .fault = true});
    if (loading)
        suite.report(entry, 124, {io::open, io::read, io::close, io::move, split});
    else
        suite.report(entry, 104, {io::open, io::write, io::close, split});
}
void header() {
    constexpr auto run = owner::probe;
    auto state = io::record(probe);
    guest::Cpu c(*state);
    for (Word n = 0; n <= io::header; ++n) {
        const auto out = suite.compare(*state, run, {.reply = io::Device{n}, .mutation = true});
        auto expected = state->memory.copy_out(io::bytes, n);
        expected.resize(108, 0);
        require(out->r<4>(12) == (n == 108) && out->memory.read<1>(io::closes) &&
                    out->memory.copy_out(buffer, 108) == expected && out->memory.read<1>(buffer + 108) == 0xaf,
                "header-only short read");
    }
    interrupt_calls(*state, run, io::Device{}, 4);
    suite.compare(*state, run, {.reply = io::Device{1}, .stop_on = io::close});
    for (Word version = 0; version <= 255; ++version) {
        c.put8(io::bytes + 4, version);
        auto out = suite.compare(*state, run, {.reply = io::Device{}, .mutation = true});
        require(out->r<4>(12) == (version == 1), "probe version byte");
    }
    c.put8(io::bytes + 4, 1);
    const auto changed = suite.compare(*state, run, {.reply = io::Device{.corrupt_on_close = true}, .mutation = true});
    require(!changed->r<4>(12), "probe must validate after close");
    c.put8(io::bytes, 1);
    suite.compare(*state, run, {.reply = io::Device{}, .mutation = true});
    suite.compare(*state, run, {.reply = io::Device{.refuse = true}});
    c.set(3, 0);
    auto out = suite.compare(*state, run, {.reply = io::Device{}});
    require(out->memory.read<1>(running) && !out->memory.read<1>(running + 1) && out->memory.read<4>(messages) == 0x2b7,
            "late stop address");
    interrupt_calls(*state, run, io::Device{}, 5);
    c.set(4, end - 55);
    suite.compare(*state, run, {.reply = io::Device{}, .fault = true});
    suite.report(probe, 79, {io::open, io::read, io::close, clear, split, source, format, alert});
}
void callback() {
    auto s = input(filter);
    for (Word value : {0u, 1u, 2u, 0x100u, 0xffffff80u, 0xffffffffu}) {
        auto result =
            suite.compare(*s, owner::filter,
                          {.reply =
                               [value](State& state, Word target, unsigned) {
                                   guest::Cpu c(state);
                                   require(target == probe && c.r(4) == stack - 0xb0 + 0x38, "filter probe frame");
                                   c.put32(c.r(4), 0x200cb);
                                   return value;
                               },
                           .mutation = true});
        require(result->r<4>(12) == ((value & 255) ? 1 : 2), "filter outcome");
    }
    suite.compare(*s, owner::filter, {.stop_at = 1});
    guest::Cpu(*s).set(1, fixture);
    suite.compare(*s, owner::filter, {.fault = true});
    suite.report(filter, 16, {probe});
}
} // namespace

void check_storage() {
    files(true);
    files(false);
    callback();
    header();
}
} // namespace cm::checks::schedule
