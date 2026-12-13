#include "compat/replay/import_registers.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace cm::aot::transcript;

void require(bool ok, const char* label, std::size_t offset) {
    if (ok) return;
    std::fprintf(stderr, "%s at %zu\n", label, offset);
    std::exit(1);
}

// The original scalar loop. In particular the per-call hash always starts
// fresh, the cumulative one continues from the caller, and PC comes first.
template<std::size_t N>
void compare(const std::array<std::uint8_t, N>& image, bool masked, ImportContract contract, std::size_t index) {
    const std::uint64_t previous = 0x98c5ab078e5b37d2ull + index;
    const std::uint32_t pc = 0x10be7c80 + std::uint32_t(index);
    auto total = previous;
    std::uint64_t own = 0xcbf29ce484222325;
    const auto mix = [&](std::uint8_t byte) {
        total = (total ^ byte) * 0x100000001b3;
        own = (own ^ byte) * 0x100000001b3;
    };
    for (unsigned shift = 0; shift < 32; shift += 8) mix(std::uint8_t(pc >> shift));
    for (std::size_t i = 0; i < N; ++i)
        if (!masked || observed_by_import(i, contract)) mix(image[i]);

    const auto actual = digest_input(previous, pc, image, masked, contract);
    require(actual.current == own, "Single import digest differs", index);
    require(actual.cumulative == total, "Cumulative digest differs", index);
}

void contracts() {
    constexpr ImportContract args{2, 1, false};
    for (unsigned r = 0; r < 32; ++r) {
        const bool integer = (r >= 1 && r <= 4) || r >= 13;
        const bool floating = r == 1 || r >= 14;
        for (unsigned i = 0; i < 4; ++i)
            require(observed_by_import(r * 4 + i, args) == integer, "Wrong integer mask", r);
        for (unsigned i = 0; i < 16; ++i)
            require(observed_by_import(16384 + r * 16 + i, args) == (floating && i < 8), "Wrong float mask", r);
    }
    for (auto i : {1024, 1029, 1280, 1303, 2304, 2309, 2432, 2443, 4100, 4135})
        require(!observed_by_import(i, args), "Volatile byte observed", i);
    for (auto i : {1030, 1304, 2306, 2308, 2444, 4104, 4128, 4131, 4136})
        require(observed_by_import(i, args), "Preserved byte skipped", i);
}
}

int main() {
    contracts();
    std::array<std::uint8_t, 0x4410> image{};
    compare(image, false, {}, 0);
    for (unsigned integers = 0; integers <= 8; ++integers)
        for (unsigned floating = 0; floating <= 13; ++floating) {
            const ImportContract args{integers, floating, false};
            const auto index = integers * 14 + floating;
            image.fill(0);
            compare(image, true, args, index);
            for (std::size_t i = 0; i < image.size(); ++i) image[i] = std::uint8_t(i * 37 + 1);
            compare(image, true, args, index);
            compare(image, false, args, index);
        }

    // Vary the position within each otherwise zero block and exercise the
    // last partial block. A zero-only shortcut must still read every byte.
    image.fill(0);
    for (std::size_t i = 0; i < image.size(); i += 63) {
        image[i] = 0xff;
        compare(image, false, {}, i);
        compare(image, true, {8, 13, false}, i);
        image[i] = 0;
    }
    image.back() = 1;
    compare(image, true, {}, image.size() - 1);
    compare(std::array<std::uint8_t, 63>{}, false, {}, 63);
    compare(std::array<std::uint8_t, 64>{}, true, {}, 64);
    compare(std::array<std::uint8_t, 65>{}, false, {}, 65);
}
