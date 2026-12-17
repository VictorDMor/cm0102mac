#include "fixture.hpp"
#include "compat/ruling_body/query.hpp"
#include "support/consumer_routes.hpp"
namespace cm::checks::rulebooks {
namespace {
using routes::Invocation;
void check_consumer(const Invocation& site, bool profile) {
    unsigned preparations = 0;
    routes::check_consumer<owner::Index>(
        site, profile, input, [](State& s) -> auto& { return ruling_body_diagnostics(s); },
        [&](guest::Cpu& c) {
            const rulebook::Body body{book};
            const auto prepare = [&] {
                require(c.r(3) == book && c.r(4) == 7, "Premature caller preparation");
                ++preparations;
            };
            switch (site.entry) {
            case 0x105bc2b0:
                body.find(c, {7}, site.back == 0x100e8934 ? rulebook::Lookup::create : rulebook::Lookup::existing,
                          site.back, prepare);
                break;
            case 0x105bc4f0:
                body.assign(c, {7}, 0x12340001, site.back);
                break;
            case 0x105bc5c0:
                body.clear(c, {7}, site.back, prepare);
                break;
            case 0x105bd4f0:
                body.remove_reports(c, {7}, site.back);
                break;
            case 0x105bc600:
                body.suspended(c, {person}, site.back == 0x100e79b0, 0x10001, club, site.back);
                break;
            case 0x105bcef0:
                body.warning(c, {7}, club, site.back);
                break;
            case 0x105bca10:
                body.describe(c, {person}, pending, 100, site.back);
                break;
            case 0x105bbee0:
                body.process(c,
                             {club, table, site.back != 0x100e701c, site.back != 0x100e6fb4, site.back == 0x100e6f1c},
                             site.back);
                break;
            default:
                throw std::logic_error("Unknown rulebook consumer");
            }
        });
    require(preparations == (site.entry == 0x105bc2b0 || site.entry == 0x105bc5c0 ? 4u : 0u), "Caller preparation");
}
} // namespace
void verify(bool profile) {
    for (const Invocation& site :
         {Invocation{0x105bc2b0, 0x100dfb98, {book, 7, 0}}, Invocation{0x105bc2b0, 0x100e8934, {book, 7, 1}},
          Invocation{0x105bc4f0, 0x100dff74, {book, 7, 0x12340001}}, Invocation{0x105bc5c0, 0x100e0104, {book, 7}},
          Invocation{0x105bd4f0, 0x100e0478, {book, 7}},
          Invocation{0x105bc600, 0x100e79b0, {book, person, 1, 0x10001, club}},
          Invocation{0x105bc600, 0x100e79f8, {book, person, 0, 0x10001, club}},
          Invocation{0x105bcef0, 0x100e7b24, {book, 7, 0, 0, club}},
          Invocation{0x105bca10, 0x100e7bb0, {book, person, pending, 100}},
          Invocation{0x105bbee0, 0x100e6f1c, {book, club, table, 1, 1, 1}},
          Invocation{0x105bbee0, 0x100e701c, {book, club, table, 0, 1, 0}},
          Invocation{0x105bbee0, 0x100e6fb4, {book, club, table, 1, 0, 0}}})
        check_consumer(site, profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return ruling_body_diagnostics(s); }, try_modern_ruling_body,
        0x105bd570, 5, 140, profile,
        {0x105b3360, 0x105b3370, 0x105b3380, 0x105bbb10, 0x105bbd40, 0x105bc2a0, 0x105bcee0, 0x105bcf80},
        routes::Probes::all, {0x105b3380, 0x105bc2a0});
}
} // namespace cm::checks::rulebooks
int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::rulebooks::verify(profile);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
