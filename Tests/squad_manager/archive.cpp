#include "zipdir/file_fixture.hpp"
#include "compat/squad_manager/call.hpp"
#include "support/family_trace.hpp"

namespace cm::checks::squads {
namespace {
using namespace cm::checks::isolated;
namespace files = cm::checks::zip::file_fixture;
namespace zip = cm::checks::zip;
constexpr Word read_year = 0x104acba0, write_year = 0x104accf0, season = fixture + 0x1800;

// Read a preloaded member without the synthetic file's dispatch probe.
// This is the direct child edge taken by the controller in production.
void buffered_year() {
    constexpr Word back = 0x104acc5c;
    enum class Watch { none, scope, writes, reads, all };
    for (auto mode : {Watch::none, Watch::scope, Watch::writes, Watch::reads, Watch::all}) {
        auto original = zip::member(zip::read_member);
        guest::Cpu c(*original);
        c.set({{3, stack + 0x38}, {4, 4}, {5, 1}});
        original->memory.copy_in(zip::window, {0x82, 0, 7, 0x81, 0xd1});
        c.put32(zip::available, 5);
        auto current = clone(*original);
        auto run = [&](State& s, bool generated) {
            zipdir_diagnostics(s).original = generated;
            Effects effects;
            effects.state = &s;
            std::vector<std::pair<Word, unsigned>> trace;
            {
                Scope<MemoryObserver> writes(s.memory.observer, mode == Watch::writes ? &effects : nullptr);
                Scope<MemoryObserver> observed(s.memory.date_observer, mode == Watch::all ? &effects : nullptr);
                Scope<decltype(trace)> reads(s.memory.read_trace, mode == Watch::reads ? &trace : nullptr);
                Scope<void(State&, Word)> scope(native_scope_probe,
                                                mode == Watch::scope ? +[](State&, Word) {} : nullptr);
                GuestDispatchScope parent(s, return_sentinel);
                squad_manager::Call call(s, read_year, nullptr);
                call.archive(zip::read_member, back);
                require(s.pc == back && call.cpu.lr() == back && call.cpu.sp() == stack && s.dispatch_scope == &parent,
                        "Lost archive continuation");
            }
            require(!s.native_scope && !s.dispatch_scope && s.r<4>(12) == 1 && s.memory.read<4>(stack + 0x38) == 2001,
                    "Buffered year transfer");
            require(trace.empty() == (mode != Watch::reads) &&
                        effects.bytes.empty() == (mode != Watch::writes && mode != Watch::all),
                    "Inactive memory trace");
            return std::pair(std::move(trace), std::move(effects.bytes));
        };
        const auto expected = run(*original, true);
        require(expected == run(*current, false), "Buffered year access order");
        Image(*original).compare(*current, "Buffered year");
        compare_family(zipdir_diagnostics(*original), zipdir_diagnostics(*current), "Buffered archive owners");
        require(zipdir_diagnostics(*current).returns[zipdir::Index::find(zip::read_member)] == 1,
                "Missing archive return");
    }
}
void round_trip(bool mixed, Word year, const files::Bytes& encoded, bool old_high_bits = false) {
    // The archive is real guest code with an in-memory file. Both sides
    // have their own directory, allocation history, file position and data.
    files::Session original({0}, !mixed, false), current({0}, mixed, false);
    squad_manager_diagnostics(*original.state).original = true;
    for (auto session : {&original, &current}) {
        guest::Cpu c(*session->state);
        c.put32(toc - 0x46fc, zip::name - 0x37);
        c.put32(season, (year << 16) | 0xdcec);
    }
    auto operate = [&](Word root) {
        for (auto session : {&original, &current}) {
            session->run(root, {{3, season}, {4, zip::path}});
            require(guest::Cpu(*session->state).r(3) == 1 && !session->file.allocated && !session->file.opened,
                    "Complete year transfer");
        }
        auto label = "Squad archive " + hex_address(root);
        Image(*original.state).compare(*current.state, label);
        const auto& a = original.file;
        const auto& b = current.file;
        require(a.log == b.log && a.offset == b.offset && a.bytes == b.bytes && !a.log.empty(),
                label + " file effects");
        compare_family(squad_manager_diagnostics(*original.state), squad_manager_diagnostics(*current.state),
                       label + " controller");
        const auto& generated = zipdir_diagnostics(*(mixed ? current : original).state);
        const auto& modern = zipdir_diagnostics(*(mixed ? original : current).state);
        compare_family(generated, modern, label + " member");
        const auto& writes = generated.original_calls;
        const auto member = root == read_year ? zip::read_member : zip::write_member;
        require(writes.at(zipdir::Index::find(member)) == 1 &&
                    writes.at(zipdir::Index::find(zip::close_member)) == (root == read_year ? 2u : 1u),
                "Missing archive calls");
    };
    operate(write_year);
    auto bytes = files::Bytes(files::header, files::fill);
    bytes[0] = 4;
    bytes[1] = 22;
    for (Word i = 0; i < 4; ++i) {
        bytes[4 + i] = i == 3;
        bytes[8 + i] = std::uint8_t(files::header >> (24 - 8 * i));
        bytes[12 + i] = i == 3 ? 4 : 0;
    }
    std::copy(files::member_name.begin(), files::member_name.end(), bytes.begin() + 16);
    bytes.insert(bytes.end(), encoded.begin(), encoded.end());
    require(current.file.bytes == bytes, "Directory entry, decoded width or packed year differs");
    for (auto session : {&original, &current}) {
        guest::Cpu(*session->state).put16(season, 0x8812);
        // A legacy member may carry unrelated high bits. Four literals
        // below 0x80 encode that word without a run marker.
        if (old_high_bits) {
            session->file.bytes.resize(files::header);
            session->file.bytes.insert(session->file.bytes.end(), {1, 2, 3, 4});
        }
    }
    operate(read_year);
    require(guest::Cpu(*current.state).u32(season) == (((old_high_bits ? 0x304 : year) << 16) | 0xdcec),
            "Restore exactly the season halfword");
}
} // namespace
void check_archive() {
    buffered_year();
    for (bool mixed : {false, true}) {
        round_trip(mixed, 0, {0x84, 0});
        round_trip(mixed, 2001, {0x82, 0, 7, 0x81, 0xd1});
        round_trip(mixed, 0xffff, {0x82, 0, 0x82, 0xff});
        round_trip(mixed, 0x1234, {0x82, 0, 0x12, 0x34}, true);
    }
    std::cout << "Four years matched across all squad and archive owner combinations, including legacy high bits\n";
}
} // namespace cm::checks::squads
