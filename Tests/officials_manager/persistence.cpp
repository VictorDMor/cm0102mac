#include "fixture.hpp"
#include "zipdir/file_fixture.hpp"
#include "support/family_trace.hpp"

// Exercise real ZIPDIR encoding, lookup, extraction and close on a
// synthetic byte stream. The only external effects are file services,
// controlled storage and the initial name lookup.
namespace cm::checks::officials_manager {
namespace {
namespace files = cm::checks::zip::file_fixture;
constexpr Word total = 9, countries = 2, grade_bytes = total * 20, by_country = countries * 260;
constexpr Word build = fixture + 0x6000, saved = build + 0x100, saved_groups = build + 0x200;
constexpr Word saved_duties = build + 0x500, restored = build + 0x600;
constexpr Word source_name = build + 0x700, descriptor = source_name + 0x40, lookup = descriptor + 8;
bool deny_grades;

bool archive_service(State& state) {
    guest::Cpu c(state);
    switch (state.pc) {
    case lookup:
        require(c.r(5) == c.sp() + 0xa4 && !c.u8(c.r(5)), "Name lookup");
        require(c.u32(c.sp() + 0x14) == toc, "Caller TOC");
        c.set(3, 0);
        break;
    case allocation:
        require(c.r(3) == grade_bytes || c.r(3) == by_country, "Unexpected record allocation");
        c.set(3, c.r(3) == by_country ? saved_groups : deny_grades ? 0 : saved);
        break;
    case zeroed:
        require(c.r(3) == total && c.r(4) == 1, "Duty allocation");
        c.set(3, saved_duties);
        break;
    case dispose:
        require(c.r(3) == saved || c.r(3) == saved_duties || c.r(3) == saved_groups, "Unexpected record release");
        c.set(3, 0);
        break;
    default:
        return files::route(state);
    }
    c.finish();
    return true;
}

struct Archive {
    std::unique_ptr<State> state = input(0x102d11d0);
    files::File file;

    explicit Archive(bool original) {
        auto& s = *state;
        s.memory.map(zip::handle, 0xa21f0);
        guest::Cpu c(s);
        c.put32(toc - 0x3e30, zip::strings);
        c.put32(toc - 0x7bb8, zip::errors);
        c.put32(toc - 0x7b74, build);
        c.put32(toc - 0x50c4, source_name);
        c.put32(toc - 0x50c8, source_name);
        c.put32(toc - 0x7de0, descriptor);
        c.put32(descriptor, lookup);
        c.put32(descriptor + 4, toc);
        s.memory.copy_in(pool + 0x37, files::member_name);
        c.put32(build, 254019);
        c.put32(count, total);
        c.put32(nations, countries);
        for (Word i = 0; i < grade_bytes; ++i) c.put8(records + i, i < 128 ? 0xab : 19 * i);
        for (Word i = 0; i < by_country; ++i) c.put8(groups + i, 0x80 | (i / 3));
        for (Word i = 0; i < total; ++i) c.put8(duties + i, i);
        s.import_descriptor_original = original;
        s.stream_io_original = s.allocator_original = true;
        officials_manager_diagnostics(s).original = zipdir_diagnostics(s).original = original;
    }
    Word run(Word entry, Word arg, Word path) {
        auto& s = *state;
        Scope<files::File> file_scope(files::current, &file);
        Scope<bool(State&)> intercept(dispatch_probe, archive_service);
        s.pc = entry;
        s.budget = s.executed + 30000000;
        guest::Cpu c(s);
        c.set({{3, arg}, {4, path}});
        c.set_lr(return_sentinel);
        run_owner_until(s, return_sentinel);
        require(!file.allocated && !file.opened && c.sp() == stack && c.r(2) == toc &&
                !s.native_scope && !s.dispatch_scope, "Unclosed archive or unbalanced caller");
        return c.r(3);
    }
};
} // namespace

void check_persistence() {
    Archive reference(true), modern(false);
    auto invoke = [&](Word entry, Word arg, Word path) {
        const Word expected = reference.run(entry, arg, path);
        require(modern.run(entry, arg, path) == expected, "Archive result");
        Image(*reference.state).compare(*modern.state, "Archive " + hex_address(entry));
        require(reference.file.bytes == modern.file.bytes && reference.file.log == modern.file.log &&
                reference.file.offset == modern.file.offset, "Archive stream effects");
        compare_family(officials_manager_diagnostics(*reference.state), officials_manager_diagnostics(*modern.state),
                       "Archive routes");
        compare_family(zipdir_diagnostics(*reference.state), zipdir_diagnostics(*modern.state), "ZIPDIR routes");
        return expected;
    };
    require(invoke(0x102d11d0, object, zip::path) == 1, "Export record set");
    const auto& bytes = modern.file.bytes;
    require(bytes.size() > files::header && bytes[0] == 4 && bytes[1] == 22, "Archive version or kind");
    require(invoke(0x102d0a50, restored, zip::path) == restored, "Restore through constructor");
    const auto& memory = modern.state->memory;
    guest::Cpu c(*modern.state);
    require(c.u32(restored) == saved && c.u32(restored + 4) == total && c.u32(restored + 8) == saved_duties &&
            c.u32(restored + 12) == saved_groups, "Restored manager");
    for (const auto [src, dst, size] : {std::array{records, saved, grade_bytes},
                                       std::array{groups, saved_groups, by_country},
                                       std::array{duties, saved_duties, total}})
        require(memory.copy_out(src, size) == memory.copy_out(dst, size), "Archive round trip");
    require(invoke(0x102d0dc0, restored, 0) == restored && !c.u32(restored) && !c.u32(restored + 8) &&
            !c.u32(restored + 12), "Released records");
    // In the current layout a denied grade allocation is passed on
    // to ZIPDIR. The decoder faults when it writes the first byte.
    deny_grades = true;
    for (Archive* archive : {&reference, &modern}) {
        try {
            archive->run(0x102d0e60, restored, zip::path);
            throw std::logic_error("Missing null grade write");
        } catch (const std::runtime_error& e) {
            require(std::string_view(e.what()) == "Unmapped data access at 0x00000000", e.what());
        }
    }
    deny_grades = false;
    Image(*reference.state).compare(*modern.state, "Null ZIPDIR destination", true);
    require(reference.file.log == modern.file.log && reference.file.offset == modern.file.offset &&
                !c.u32(restored) && c.u32(restored + 4) == total, "Failed extraction prefix");
    std::cout << "Round trip through ZIPDIR " << bytes.size() << " bytes\n";
}
} // namespace cm::checks::officials_manager
