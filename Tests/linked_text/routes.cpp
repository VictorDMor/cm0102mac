#include "fixture.hpp"
#include "compat/linked_text/writer.hpp"
#include "support/consumer_routes.hpp"

namespace cm::checks::linked_text {
void verify(bool profile) {
    const auto diagnostics = [](State& s) -> auto& { return linked_text_diagnostics(s); };
    const auto check = [&](routes::Invocation site, auto invoke) {
        routes::check_consumer<owner::Index>(
            site, profile, [](Word pc) { return input(pc); }, diagnostics,
            [&](guest::Cpu& c) { invoke(c, site.back); });
    };
    check({0x1074c570, 0x10016570, {object}},
          [](guest::Cpu& c, Word back) { owner::Writer(c, {object}).clear(back); });
    check({0x1074b830, 0x1001657c, {object, label}},
          [](guest::Cpu& c, Word back) { owner::Writer(c, {object}).assign(label, back); });
    check({0x1074bab0, 0x100166d4, {object, label, 2005, source}},
          [](guest::Cpu& c, Word back) { owner::Writer(c, {object}).link(label, {2005, source}, back); });
    check({0x1074b960, 0x104ae7a4, {object, label}}, [](guest::Cpu& c, Word back) {
        compat::NativeCall call(c.s, 0x104ae6f0, nullptr);
        owner::Writer(call, {object}).append(label, back);
    });
    check({0x1074bab0, 0x104ae784, {object, label, 2005, source}}, [](guest::Cpu& c, Word back) {
        compat::NativeCall call(c.s, 0x104ae6f0, nullptr);
        owner::Writer(call, {object}).link(label, {2005, source}, back);
    });
    routes::check_routes(owner::entries, diagnostics, try_modern_linked_text, 0x1074c5d0, 4, 2875, profile, {},
                         routes::Probes::all);
}
} // namespace cm::checks::linked_text
int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::linked_text::verify(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
