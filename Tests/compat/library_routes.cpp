// Stop on the first instruction of a library body. Its selector and the
// original call's TOC, LR and PC are already observable, and no file or
// allocation service has run. The input lists the actual shipping calls.
#include "allocator_adapter.hpp"
#include "floating_input_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "guest_abi.hpp"
#include "owner_in_place.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"
#include <algorithm>
#include <iostream>
#include <set>
#include <span>

namespace {
using namespace cm::aot;
using Word = std::uint32_t;

struct Family {
    std::span<const Word> entries;
    bool& original;
    std::span<bool> selected;
    Word& resume;
    std::span<std::uint64_t> calls, originals;
};

enum class Path { direct, original, selected, resume, original_resume };

void check(State& s, Family family, Word entry, Word site, Path path) {
    const auto found = std::ranges::find(family.entries, entry);
    if (found == family.entries.end()) throw std::runtime_error("Unknown library entry");
    const auto slot = std::size_t(found - family.entries.begin());
    if (path == Path::selected && family.selected.empty()) return;
    const auto label = hex_address(site) + " to " + hex_address(entry) + " path " + std::to_string(int(path));
    family.original = path == Path::original || path == Path::original_resume;
    if (!family.selected.empty()) family.selected[slot] = path == Path::selected;
    const bool resume = path == Path::resume || path == Path::original_resume;
    family.resume = resume ? entry : 0;
    std::ranges::fill(family.calls, 0);
    std::ranges::fill(family.originals, 0);
    s.registers.fill(0x55);
    guest::Cpu c(s);
    c.set(1, 0x700fff00);
    c.set(2, 0x108bba90);
    c.set_lr(return_sentinel);
    s.pc = site ? site : entry;
    s.executed = 0;
    s.budget = site ? 1 : 0;
    if (!site && path != Path::direct) {
        const auto before = s.registers;
        if (run_owner_in_place(s, entry) || before != s.registers || s.pc != entry || s.executed ||
            family.resume != (resume ? entry : 0) || family.calls[slot] || family.originals[slot])
            throw std::runtime_error("In-place decline had side effects at " + label);
    }
    bool stopped = false;
    try {
        if (!site && path == Path::direct) run_owner_in_place(s, entry);
        else run_until(s, return_sentinel);
    } catch (const std::runtime_error& e) {
        if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
        stopped = true;
    }
    if (!stopped || s.pc != entry || family.resume || c.sp() != 0x700fff00 ||
        (site && (c.lr() != site + 4 || s.r<4>(guest::reg::r2_save) != 0x108bba90)))
        throw std::runtime_error("Wrong library entry boundary at " + label);
    for (std::size_t i = 0; i < family.entries.size(); ++i) {
        if (family.calls[i] != (i == slot && path == Path::direct) ||
            family.originals[i] != (i == slot && !resume && path != Path::direct))
            throw std::runtime_error("Wrong library selection count at " + label);
    }
    if (!family.selected.empty()) family.selected[slot] = false;
    family.original = false;
}
} // namespace

int main() try {
    State s;
    const std::pair<std::string_view, Family> families[] = {
        {"allocator", {allocator_entries, s.allocator_original, s.allocator_entry_original,
                       s.allocator_original_resume, s.allocator_calls, s.allocator_original_calls}},
        {"floating_input", {floating_input_entries, s.floating_input_original, {},
                            s.floating_input_original_resume, s.floating_input_calls, s.floating_input_original_calls}},
        {"formatted_output", {formatted_output_entries, s.formatted_output_original, s.formatted_output_entry_original,
                              s.formatted_output_original_resume, s.formatted_output_calls, s.formatted_output_original_calls}},
        {"stream_buffer", {stream_buffer_entries, s.stream_buffer_original, s.stream_buffer_entry_original,
                           s.stream_buffer_original_resume, s.stream_buffer_calls, s.stream_buffer_original_calls}},
        {"stream_io", {stream_io_entries, s.stream_io_original, s.stream_io_entry_original,
                       s.stream_io_original_resume, s.stream_io_calls, s.stream_io_original_calls}}
    };
    std::set<std::string_view> covered;
    std::string family;
    unsigned entries = 0, sites = 0;
    Word entry, site;
    while (std::cin >> family) {
        if (!(std::cin >> std::hex >> entry >> site)) throw std::runtime_error("Incomplete library route");
        const auto selected = std::ranges::find_if(families, [&](const auto& f) { return f.first == family; });
        if (selected == std::end(families)) throw std::runtime_error("Unexpected library family " + family);
        for (auto path : {Path::direct, Path::original, Path::selected, Path::resume, Path::original_resume})
            check(s, selected->second, entry, site, path);
        if (site) ++sites;
        else ++entries;
        covered.insert(selected->first);
    }
    if (!std::cin.eof() || !entries || !sites || covered.size() != std::size(families))
        throw std::runtime_error("Incomplete library routes");
    std::cout << "Library families=" << covered.size() << " entries=" << entries << " callers=" << sites << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
