#include "platform.hpp"
#include "apple_events.hpp"
#include "dialog_resource.hpp"
#include "speech_bridge.hpp"
#include "aot_runtime.hpp"
#include "filesystem_bridge.hpp"
#include "debug_match_results.hpp"
#include <chrono>
#include "quick_save_transaction.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <unistd.h>
#include <sys/xattr.h>
#include <CoreServices/CoreServices.h>
#include <ctime>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

using namespace cm::aot;
namespace fs = std::filesystem;
namespace {
void require(bool result, const char* message) { if (!result) throw std::runtime_error(message); }
struct TempDirectory {
    fs::path path;
    TempDirectory() {
        auto pattern = (fs::temp_directory_path() / "cm-native-files-XXXXXX").string();
        if (!mkdtemp(pattern.data())) throw std::runtime_error("Cannot create filesystem test directory");
        path = pattern;
    }
    ~TempDirectory() { std::error_code error; fs::remove_all(path, error); }
};
void string(State& s, std::uint32_t at, const std::string& text) {
    s.memory.write<1>(at, text.size());
    s.memory.copy_in(at + 1, {text.begin(), text.end()});
}
std::string string(State& s, std::uint32_t at) {
    const auto bytes = s.memory.copy_out(at + 1, s.memory.read<1>(at));
    return {bytes.begin(), bytes.end()};
}
std::int32_t call(State& s, const char* name, std::initializer_list<std::uint32_t> args) {
    unsigned n = 3;
    for (auto arg : args) s.wr<4>((n++) * 4, arg);
    s.wr<4>(4128, return_sentinel);
    s.pc = 0x1234;
    require(s.platform->dispatch(s, name), "Filesystem API was not handled");
    require(s.pc == return_sentinel, "Filesystem API did not return to caller");
    return std::int32_t(s.r<4>(12));
}
}
int main() {
    try {
        for (std::uint64_t capacity : {UINT64_C(0), UINT64_C(4096), UINT64_C(256) << 20,
                                      UINT64_C(4) << 30, UINT64_C(460) << 30, UINT64_C(8) << 40}) {
            for (const auto available : {UINT64_C(0), UINT64_C(1), capacity / 4, capacity}) {
                const auto geometry = legacy_volume_geometry({capacity, available, available});
                const auto total = std::uint64_t(geometry.blocks) * geometry.block_size;
                const auto free = std::uint64_t(geometry.free_blocks) * geometry.block_size;
                require(total <= capacity && total <= UINT32_MAX && free <= available && free <= total,
                        "Classic volume geometry overflowed or overstated host space");
                if (available >= (UINT64_C(4) << 30))
                    require((std::uint32_t(geometry.free_blocks) * geometry.block_size >> 20) >= 4095,
                            "Original 32-bit free-space calculation falsely reported a full modern disk");
            }
        }
        TempDirectory temporary;
        auto game = temporary.path / "Game";
        auto user = temporary.path / "User";
        fs::create_directories(game / "Data");
        std::ofstream(game / "Data" / "players.dat", std::ios::binary) << "original-data";
        std::ofstream(game / "Data" / "Caf\xc3\xa9.dat", std::ios::binary) << "accented";
        fs::create_directory_symlink(game / "Data", game / "Linked Data");
        auto state = std::make_unique<State>();
        auto& s = *state;
        s.memory.map(0x70000000, 0x10000);
        s.platform = std::make_shared<NativePlatform>(game, user);
        constexpr std::uint32_t name = 0x70000000, spec = 0x70000200, pb = 0x70000400;
        {
            constexpr std::uint32_t managers = 0x10980000, path = 0x70008000, stack = 0x70002000;
            s.memory.map(managers, 0x2000);
            // Just enough of the world for the original's save conditions.
            constexpr std::uint32_t toc = 0x7000f000, world = 0x71000000, game_record = world + 0x8000,
                                    manager_base = world + 0x9000, saved_flag = world + 0xa000, dirty_flag = world + 0xa001,
                                    disk_flag = world + 0xa002, memory_flag = world + 0xa003, saved_date = world + 0xa010;
            s.memory.map(world, 0x10000);
            const auto previous_toc = s.r<4>(8);
            s.wr<4>(8, toc);
            s.memory.write<4>(toc - 0x7bb0, world);
            s.memory.write<4>(world + 4, game_record);
            s.memory.write<4>(game_record, 0x1000);
            s.memory.write<4>(toc - 0x7be4, manager_base);
            s.memory.write<4>(manager_base, 0x1010);
            s.memory.write<4>(toc - 0x5158, 0x109806f0);
            s.memory.write<1>(0x109806f0, 2);
            s.memory.write<4>(toc - 0x63c0, saved_flag);
            s.memory.write<4>(toc - 0x6434, dirty_flag);
            s.memory.write<4>(toc - 0x63c8, saved_date);
            s.memory.write<4>(toc - 0x63cc, disk_flag);
            s.memory.write<4>(toc - 0x63d0, memory_flag);
            // Two stable club identities are enough to exercise companion persistence
            // through the same host hooks as ordinary saves and transactional saves.
            constexpr auto club_table = world + 0xc000, club_count = world + 0xc004, clubs = world + 0xc100;
            s.memory.write<4>(toc - 0x7be8, club_table);
            s.memory.write<4>(club_table, clubs);
            s.memory.write<4>(toc - 0x7b50, club_count);
            s.memory.write<4>(club_count, 2);
            s.memory.write<4>(clubs, 0);
            s.memory.write<4>(clubs + 0x248, 1);
            for (const auto& [club, label] : {std::pair{clubs, std::string("Test Arsenal")},
                                            std::pair{clubs + 0x248, std::string("Test Reading")}}) {
                std::vector<std::uint8_t> bytes(label.begin(), label.end());
                bytes.push_back(0);
                s.memory.copy_in(club + 0x1ee, bytes);
            }
            const auto file_bytes = [](const fs::path& file) {
                std::ifstream input(file, std::ios::binary);
                require(bool(input), "Expected persistence fixture file is missing");
                return std::string(std::istreambuf_iterator<char>(input), {});
            };
            const auto companion_bytes = [&](std::string_view filename) {
                return file_bytes(user / (std::string(filename) + ".forced-results"));
            };
            const std::string first_rules = "CM_FORCED_CLUB_RESULTS 1\n1\n0 2 \"Test Arsenal\"\n";
            std::string second_rules = "CM_FORCED_CLUB_RESULTS 1\n1\n1 1 \"Test Reading\"\n";
            const auto has_rule = [&](std::uint32_t club, ForcedClubResult result) {
                const auto& choices = match_result_debugging(s);
                return choices.clubs.size() == 1 && choices.clubs.front().club == club &&
                    choices.clubs.front().result == result;
            };
            s.platform->quick_save_note_boundary(s);
            std::vector<std::string> alerts;
            s.platform->set_quick_save_alert_observer([&](const std::string& message) { alerts.push_back(message); });
            const auto staging_folders = [&] {
                std::size_t count = 0;
                for (const auto& entry : fs::directory_iterator(user))
                    count += entry.path().filename().string().starts_with(".cm-quicksave-");
                return count;
            };
            const auto put_path = [&](std::string_view value) {
                std::vector<std::uint8_t> bytes(value.begin(), value.end());
                bytes.push_back(0);
                s.memory.copy_in(path, bytes);
                s.wr<4>(12, path);
            };
            const auto prepare_staged_save = [&] {
                require(s.platform->quick_save_prepare_path(s), "Could not prepare quick-save staging");
                std::string guest;
                for (std::uint32_t i = 0; i < 256; ++i) {
                    const auto byte = s.memory.read<1>(stack + 0x133c + i);
                    if (!byte) break;
                    guest.push_back(char(byte));
                }
                constexpr std::string_view prefix = "CM User Data:";
                require(guest.starts_with(prefix), "Quick save must use the writable volume");
                auto relative = guest.substr(prefix.size());
                std::replace(relative.begin(), relative.end(), ':', '/');
                const auto staged = user / relative;
                require(staged.filename() == "save.sav", "Quick save must use a private staged file");
                std::ofstream(staged, std::ios::binary) << "staged career";
            };
            std::ofstream(user / "First.sav", std::ios::binary) << "first career";
            put_path("CM User Data:First.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(match_result_debugging(s).clubs.empty(), "A career without a companion inherited club rules");
            match_result_debugging(s).clubs = {{clubs, ForcedClubResult::loss}};
            constexpr std::uint32_t fixture = 0x70009000;
            s.memory.write<4>(0x109806f0 + 0xec, fixture);
            s.memory.write<4>(0x109806f0 + 0xf0, 0x5678);
            s.memory.write<4>(fixture + 0x58, 0x1234);
            s.memory.write<1>(fixture + 0x68, 1);
            require(!s.platform->quick_save_request(s), "A human-managed match must refuse quick save");
            s.memory.write<4>(fixture + 0x58, 0);
            require(s.platform->quick_save_request(s), "A human team's pre-match screen must allow quick save");
            s.memory.write<4>(fixture + 0x58, 0x1234);
            require(!s.platform->quick_save_pending(s), "A queued request must not cross into a human match");
            s.memory.write<4>(0x109806f0 + 0xf0, 0);
            require(!s.platform->quick_save_request(s), "A live watched match must refuse quick save like a managed one");
            s.memory.write<4>(fixture + 0x58, 0);
            require(s.platform->quick_save_request(s), "A fixture with no engine must allow quick save");
            require(s.platform->quick_save_pending(s), "A quick save must remain queued until the dispatcher consumes it");
            s.wr<4>(4, stack);
            prepare_staged_save();
            require(s.platform->quick_save_busy() && !s.platform->quick_save_available(),
                    "The writer must disable host commands while quick save is active");
            s.wr<4>(12, stack + 0x133c);
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(!s.platform->quick_save_busy(), "Quick-save completion must restore host commands");
            require(companion_bytes("First.sav") == first_rules,
                    "Successful quick save did not persist club rules beside its destination");
            require(file_bytes(user / "First.sav") == "staged career", "Club rules changed serialized career bytes");
            require(staging_folders() == 0, "A confirmed quick save left its staging folder behind");
            match_result_debugging(s).clubs = {{clubs + 0x248, ForcedClubResult::draw}};
            std::ofstream(user / "Second.sav", std::ios::binary) << "second career";
            put_path("CM User Data:Second.sav");
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            require(s.platform->quick_save_request(s) && !s.platform->quick_save_pending(s),
                    "A request during a save must wait until that save returns");
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(s.platform->quick_save_pending(s), "Queued save was lost after successful serialization");
            require(companion_bytes("Second.sav") == second_rules && companion_bytes("First.sav") == first_rules,
                    "Save As did not isolate the two careers' club rules");
            require(file_bytes(user / "Second.sav") == "second career", "Save As companion changed original career bytes");
            prepare_staged_save();
            s.wr<4>(12, stack + 0x133c);
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(file_bytes(user / "Second.sav") == "staged career" && staging_folders() == 0,
                    "A confirmed quick save kept the save it replaced");
            match_result_debugging(s).clubs = {{clubs, ForcedClubResult::win}};
            std::ofstream(user / "Failed.sav.forced-results", std::ios::binary) << "old companion";
            put_path("CM User Data:Failed.sav");
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, std::uint32_t(-1));
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1); // Original writer reports success even when final rename fails.
            s.platform->quick_save_write_end(s);
            require(companion_bytes("Failed.sav") == "old companion" && companion_bytes("Second.sav") == second_rules,
                    "Failed Save As rename changed a companion file");
            require(s.platform->quick_save_request(s), "Quick save unavailable after a failed rename");
            prepare_staged_save();
            require(s.platform->quick_save_busy(), "Quick save must stay available after a failed rename");
            s.wr<4>(12, stack + 0x133c);
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(staging_folders() == 0, "A quick save over an earlier quick save kept the save it replaced");
            second_rules = "CM_FORCED_CLUB_RESULTS 1\n1\n0 0 \"Test Arsenal\"\n";
            require(companion_bytes("Second.sav") == second_rules && companion_bytes("First.sav") == first_rules,
                    "Quick save after failed Save As used the wrong companion destination");
            match_result_debugging(s).clubs = {{clubs + 0x248, ForcedClubResult::loss}};
            s.memory.write<4>(0x109806f0 + 0xec, 0);

            // Every condition of the original's dispatcher holds a queued save back.
            require(s.platform->quick_save_request(s), "Quick save unavailable before the original's conditions");
            const auto holds_back = [&](auto&& hold, auto&& release, const char* message) {
                hold();
                s.platform->quick_save_note_boundary(s);
                require(!s.platform->quick_save_pending(s), message);
                release();
                s.platform->quick_save_note_boundary(s);
                require(s.platform->quick_save_pending(s), "A held quick save must stay queued");
            };
            holds_back([&] { s.memory.write<1>(toc - 0x356f, 1); }, [&] { s.memory.write<1>(toc - 0x356f, 0); },
                       "A save must wait for an open alert");
            holds_back([&] { s.memory.write<1>(world + 0x2c5f, 1); }, [&] { s.memory.write<1>(world + 0x2c5f, 0); },
                       "A save must wait for the handler flag");
            holds_back([&] { s.memory.write<2>(world, 3); }, [&] { s.memory.write<2>(world, 0); },
                       "A remote screen must not save");
            holds_back([&] { s.memory.write<1>(game_record + 0x6b, 5); }, [&] { s.memory.write<1>(game_record + 0x6b, 0); },
                       "The game state 0x103557e0 refuses must not save");
            holds_back([&] { s.memory.write<1>(0x109806f0, 1); }, [&] { s.memory.write<1>(0x109806f0, 2); },
                       "A manager record not in play must not save");
            holds_back([&] { s.memory.write<4>(manager_base, 0x2000); }, [&] { s.memory.write<4>(manager_base, 0x1010); },
                       "A game without a manager record must not save");
            holds_back([&] {
                s.memory.write<4>(world + 0x10, world + 0xb000);
                s.memory.write<4>(world + 0xb008, world + 0xb100);
                s.memory.write<4>(world + 0xb100, 0x1028dc80);
            }, [&] { s.memory.write<4>(world + 0x10, 0); }, "The live match view must not save");

            // Promotion fails after the writer told the game it was saved.
            prepare_staged_save();
            const auto folders_during_save = staging_folders();
            s.memory.write<1>(saved_flag, 0);
            s.memory.write<1>(dirty_flag, 1);
            s.memory.copy_in(saved_date, std::vector<std::uint8_t>{1, 2, 3, 4, 5});
            s.wr<4>(12, stack + 0x133c);
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.memory.write<1>(saved_flag, 1);
            s.memory.write<1>(dirty_flag, 0);
            s.memory.copy_in(saved_date, std::vector<std::uint8_t>{9, 9, 9, 9, 9});
            std::ofstream(user / "Second.sav", std::ios::binary | std::ios::app) << " changed";
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(s.r<4>(12) == 0, "A failed promotion must report failure");
            require(companion_bytes("Second.sav") == second_rules,
                    "Failed quick-save promotion overwrote prior club rules");
            require(s.memory.read<1>(saved_flag) == 0 && s.memory.read<1>(dirty_flag) == 1 &&
                    s.memory.copy_out(saved_date, 5) == std::vector<std::uint8_t>({1, 2, 3, 4, 5}),
                    "A failed promotion must leave the game marked as unsaved");
            require(staging_folders() == folders_during_save, "A failed promotion must keep the complete new save");
            require(!s.platform->quick_save_busy() && s.platform->quick_save_available(), "A failed save must allow another");

            // A failed rename: the writer still marks the game saved and returns 1.
            require(s.platform->quick_save_request(s), "Quick save unavailable after a failed promotion");
            prepare_staged_save();
            const auto folders_before_rename = staging_folders();
            s.memory.write<1>(saved_flag, 0);
            s.memory.write<1>(dirty_flag, 1);
            s.wr<4>(12, stack + 0x133c);
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, std::uint32_t(-1));
            s.platform->quick_save_write_renamed(s);
            s.memory.write<1>(saved_flag, 1);
            s.memory.write<1>(dirty_flag, 0);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(s.r<4>(12) == 0 && s.memory.read<1>(saved_flag) == 0 && s.memory.read<1>(dirty_flag) == 1,
                    "A failed rename must leave the game marked as unsaved");
            require(staging_folders() + 1 == folders_before_rename, "Useless output must not stay behind");
            require(companion_bytes("Second.sav") == second_rules,
                    "Failed staged rename overwrote prior club rules");

            // What will not pass by itself is refused now, not left queued.
            s.memory.write<1>(0x109806f0, 1);
            s.platform->quick_save_note_boundary(s);
            require(!s.platform->quick_save_request(s), "A manager record not in play must refuse the request");
            s.memory.write<1>(0x109806f0, 2);
            s.platform->quick_save_note_boundary(s);

            // A save that cannot start tells the player, and writes nothing.
            fs::create_directory(user / "Sub");
            std::ofstream(user / "Sub" / "Third.sav", std::ios::binary) << "third career";
            put_path("CM User Data:Sub:Third.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(match_result_debugging(s).clubs.empty(), "Loading a companion-free career retained another career's rules");
            require(s.platform->quick_save_request(s), "Quick save unavailable after a load from a folder");
            fs::remove_all(user / "Sub");
            alerts.clear();
            require(!s.platform->quick_save_prepare_path(s) && alerts.size() == 1, "A save that cannot start must alert");

            // A failed load may have replaced the world.
            put_path("CM User Data:First.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(s.platform->quick_save_available(), "A load must enable quick save");
            require(has_rule(clubs, ForcedClubResult::loss), "Successful career load did not restore that career's rules");
            put_path("CM User Data:Missing.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_load_end(s);
            require(!s.platform->quick_save_available(), "A failed load must disable quick save");
            require(match_result_debugging(s).clubs.empty(), "Failed career load retained stale club rules");
            put_path("CM User Data:First.sav");
            s.wr<4>(16, 0x16);
            s.platform->quick_save_write_begin(s);
            s.wr<1>(2304, 4);
            s.platform->quick_save_write_mode(s);
            s.wr<4>(12, 0);
            s.platform->quick_save_write_renamed(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_write_end(s);
            require(s.platform->quick_save_available(), "An ordinary save must enable quick save again");
            require(companion_bytes("First.sav") == "CM_FORCED_CLUB_RESULTS 1\n0\n",
                    "Saving an empty list left previously persisted club rules active");
            put_path("CM User Data:First.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(match_result_debugging(s).clubs.empty(), "Removed rules returned after reloading the career");
            require(file_bytes(user / "First.sav") == "staged career", "Companion updates modified original career bytes");

            put_path("CM User Data:Second.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(has_rule(clubs, ForcedClubResult::win), "Save As companion did not load its independent rule");
            // A partially valid companion is rejected as a whole without failing
            // the successful original career load or retaining the prior world.
            std::ofstream(user / "Malformed.sav", std::ios::binary) << "malformed companion career";
            std::ofstream(user / "Malformed.sav.forced-results", std::ios::binary)
                << "CM_FORCED_CLUB_RESULTS 1\n2\n0 0 \"Test Arsenal\"\n1 1";
            put_path("CM User Data:Malformed.sav");
            s.platform->quick_save_load_begin(s);
            s.wr<4>(12, 1);
            s.platform->quick_save_load_end(s);
            require(match_result_debugging(s).clubs.empty() && s.r<4>(12) == 1 && s.platform->quick_save_available(),
                    "Malformed companion partially restored rules or invalidated the original career load");
            require(file_bytes(user / "Malformed.sav") == "malformed companion career",
                    "Rejected companion modified original career bytes");

            // Leftovers: only what this code could have made, keeping the newest save.
            const auto left = user / "left";
            const auto staging = [&](char fill, std::initializer_list<const char*> files, int age_hours) {
                const auto folder = left / (".cm-quicksave-" + std::string(32, fill));
                fs::create_directories(folder);
                fs::permissions(folder, fs::perms::owner_all);
                for (const auto* file : files) {
                    std::ofstream(folder / file, std::ios::binary) << "x";
                    fs::last_write_time(folder / file, fs::file_time_type::clock::now() - std::chrono::hours(age_hours));
                }
                return folder;
            };
            const auto oldest = staging('a', {"save.sav"}, 30), newest = staging('b', {"save.sav"}, 2),
                       partial = staging('c', {"temp_save_file.sav"}, 1), foreign = staging('d', {"save.sav", "notes.txt"}, 40);
            const auto empty = staging('e', {}, 0);
            const auto recovery = staging('f', {"save.sav", "keep-for-recovery"}, 50);
            const auto other = left / ".cm-quicksave-short";
            fs::create_directories(other);
            std::ofstream(other / "save.sav") << "x";
            require(remove_stale_quick_save_staging(left) == 3, "Stale staging folders were not removed");
            require(!fs::exists(oldest) && !fs::exists(partial) && !fs::exists(empty), "A stale staging folder remained");
            require(fs::exists(newest / "save.sav"), "The newest recovery copy must be kept");
            require(fs::exists(foreign / "notes.txt") && fs::exists(other / "save.sav"), "Unknown folders must be left alone");
            require(fs::exists(recovery / "save.sav"), "A folder marked for recovery must be left alone");
            // After a confirmed quick save nothing older is worth keeping,
            // except the folder a career was loaded from.
            const auto loaded = staging('a', {"save.sav"}, 30);
            require(remove_stale_quick_save_staging(left, false, loaded) == 1 && !fs::exists(newest),
                    "A confirmed quick save must supersede the kept leftover");
            require(fs::exists(loaded / "save.sav") && fs::exists(recovery / "save.sav") && fs::exists(foreign / "notes.txt"),
                    "The full sweep removed an excepted, marked or unknown folder");
            require(remove_stale_quick_save_staging(left, true, loaded) == 0 && fs::exists(loaded / "save.sav"),
                    "The excepted folder must survive every sweep");
            fs::remove_all(left);

            // The save a promotion replaced goes only while the promoted file
            // is still the one promoted.
            const auto vault = user / "vault";
            fs::create_directories(vault);
            const auto promote_over = [&](const char* name) {
                std::ofstream(vault / name, std::ios::binary) << "old career";
                auto made = QuickSaveTransaction::create(vault / name, vault);
                require(made.has_value(), "Could not create a quick-save transaction");
                std::ofstream((*made)->staged_path(), std::ios::binary) << "new career";
                const auto result = (*made)->promote();
                require(result.state == QuickSavePromotionState::promoted && file_bytes(vault / name) == "new career" &&
                        file_bytes(result.previous_save) == "old career", "Promotion did not exchange the two saves");
                return std::move(*made);
            };
            auto clean = promote_over("Clean.sav");
            const auto clean_folder = clean->staging_directory();
            require(clean->discard_previous_save().has_value() && clean->remove_empty_staging_directory().has_value() &&
                    !fs::exists(clean_folder) && file_bytes(vault / "Clean.sav") == "new career",
                    "A confirmed promotion did not release the save it replaced");
            auto changed = promote_over("Changed.sav");
            std::ofstream(vault / "Changed.sav", std::ios::binary | std::ios::app) << ", then another writer";
            require(!changed->discard_previous_save().has_value() && !changed->remove_empty_staging_directory().has_value() &&
                    file_bytes(changed->staging_directory() / "save.sav") == "old career",
                    "The replaced save was dropped although the promoted file had changed");
            changed.reset();
            fs::remove_all(vault);
            s.platform->set_quick_save_alert_observer({});
            s.wr<4>(8, previous_toc);
        }
        const std::vector<std::uint8_t> alphabet{'a', 'z', 0x8e, 0x9f, 0xa7, 0xde, 0xdf, 0}; // e acute, u umlaut, sharp-s, fi/fl.
        s.memory.write<4>(name, 0xa5a5a5a5); s.memory.write<4>(name + 12, 0xa5a5a5a5);
        s.memory.copy_in(name + 4, alphabet);
        call(s, "CarbonLib::UppercaseText", {name + 4, std::uint32_t(alphabet.size()), 0});
        require(s.memory.copy_out(name + 4, 8) == std::vector<std::uint8_t>({'A', 'Z', 0x83, 0x86, 0xa7, 0xde, 0xdf, 0}) &&
                s.memory.read<4>(name) == 0xa5a5a5a5 && s.memory.read<4>(name + 12) == 0xa5a5a5a5,
                "Native UppercaseText changed the original byte span or MacRoman accented mapping");
        s.memory.copy_in(name + 4, {'a', 'z'});
        call(s, "CarbonLib::UppercaseText", {name + 4, 1, std::uint32_t(-1)});
        require(s.memory.read<2>(name + 4) == 0x417a, "System-script uppercase length and -1 script ABI");
        // EqualString: same length, then character by character, case and
        // diacritics ignored unless asked (MAIN.CPP matches "cfg"/"rgn"/"sav").
        const auto equal = [&](const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b, bool exact_case, bool exact_marks) {
            s.memory.write<1>(name, a.size()); s.memory.copy_in(name + 1, a);
            s.memory.write<1>(name + 0x100, b.size()); s.memory.copy_in(name + 0x101, b);
            return call(s, "CarbonLib::EqualString", {name, name + 0x100, exact_case, exact_marks});
        };
        require(equal({'s', 'a', 'v'}, {'S', 'A', 'V'}, false, false) == 1 && equal({'s', 'a', 'v'}, {'S', 'A', 'V'}, true, false) == 0 &&
                equal({'c', 'f', 'g'}, {'c', 'f', 'g'}, true, true) == 1 && equal({'c', 'f'}, {'c', 'f', 'g'}, false, false) == 0 &&
                equal({'c', 'a', 'f', 0x8e}, {'C', 'A', 'F', 'E'}, false, false) == 1 &&
                equal({'c', 'a', 'f', 0x8e}, {'c', 'a', 'f', 'e'}, false, true) == 0 &&
                equal({'r', 'g', 'n'}, {'s', 'a', 'v'}, false, false) == 0,
                "EqualString's length, case or diacritic rules");
        // An open-documents event as the original walks it: the direct
        // object as a list, its count, each item coerced to an FSSpec.
        {
            NativeAppleEvents events;
            std::vector<std::vector<std::uint8_t>> specs(2, std::vector<std::uint8_t>(70));
            for (unsigned n = 0; n < 70; ++n) { specs[0][n] = std::uint8_t(n); specs[1][n] = std::uint8_t(0xff - n); }
            NativeAEDescriptor event, list, item, spec;
            require(!events.documents_event(0x6f646f63u, specs, event) && event.type == 0x61657674u &&
                    events.event_id(event) == 0x6f646f63u, "Open-documents event creation");
            NativeAEDescriptor print, printed;
            require(!events.documents_event(0x70646f63u, specs, print) && events.event_id(print) == 0x70646f63u &&
                    !events.parameter(print, 0x2d2d2d2du, 0x6c697374u, printed) && !events.dispose(printed) &&
                    !events.dispose(print) && events.event_id(print) == 0, "Print-documents event and its list");
            require(!events.parameter(event, 0x2d2d2d2du, 0x6c697374u, list) && list.type == 0x6c697374u, "Open-documents direct object list");
            std::int32_t items = 0;
            std::uint32_t keyword = 0;
            std::vector<std::uint8_t> bytes;
            require(!events.count(list, items) && items == 2, "Open-documents item count");
            require(!events.nth(list, 2, 0x2a2a2a2au, keyword, item) && item.type == 0x66737320u &&
                    !events.coerce(item, 0x66737320u, spec) && !events.data(spec, 0x46, bytes) && bytes == specs[1],
                    "Open-documents item is the FSSpec put in, unchanged");
            require(events.nth(list, 3, 0x2a2a2a2au, keyword, item) != 0 && events.count({0x6c697374u, 1}, items) != 0,
                    "Open-documents list bounds and unknown descriptors");
            for (const auto descriptor : {spec, list, event}) require(!events.dispose(descriptor), "Descriptor disposal");
        }
        // Speech: off unless CM_AOT_SPEECH asks for it; "silent" speaks at
        // volume 0 with the Speech Manager's channel and busy semantics.
        {
            unsetenv("CM_AOT_SPEECH");
            NativeSpeech off;
            std::uint32_t token = 0;
            require(!off.available() && off.new_channel(token) != 0, "Speech is off by default");
            setenv("CM_AOT_SPEECH", "silent", 1);
            NativeSpeech silent;
            unsetenv("CM_AOT_SPEECH");
            require(silent.available() && !silent.new_channel(token) && token, "A silent speech channel");
            require(!silent.speak(token, "Speech check.") && silent.speak(token + 1, "x") != 0, "Speaking, and an unknown channel");
            require(silent.busy() >= 0 && !silent.dispose(token) && silent.dispose(token) != 0, "Busy count and disposal");
        }
        // DLOG and DITL as the original's Preferences dialog stores them.
        {
            const std::vector<std::uint8_t> dlog{0, 40, 0, 40, 0, 140, 1, 44, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 128, 5, 'P', 'r', 'e', 'f', 's'};
            const auto dialog = parse_dialog(dlog);
            require(dialog.bounds == LegacyRect{40, 40, 140, 300} && dialog.items == 128 && dialog.title == "Prefs", "DLOG layout");
            const std::vector<std::uint8_t> ditl{0, 1,
                0, 0, 0, 0, 0, 70, 0, 200, 0, 90, 1, 4, 4, 2, 'O', 'K',
                0, 0, 0, 0, 0, 10, 0, 10, 0, 26, 0, 120, 136, 3, 'S', 'o', 'u'};  // the last pad byte left out
            const auto items = parse_dialog_items(ditl);
            require(items.size() == 2 && items[0].kind() == DialogItem::button && items[0].enabled() && items[0].text == "OK" &&
                    items[0].bounds == LegacyRect{70, 200, 90, 260} && items[1].kind() == DialogItem::static_text &&
                    !items[1].enabled() && items[1].text == "Sou", "DITL layout, disabled items and odd lengths");
            bool truncated = false;
            try { parse_dialog_items(std::vector<std::uint8_t>{0, 0, 0, 0}); } catch (const std::runtime_error&) { truncated = true; }
            require(truncated, "A truncated DITL is refused");
        }
        // Compare the translated clock ABI against independent POSIX local time
        // and the host's real legacy APIs. Guard bytes catch native-width writes.
        const auto before = std::time(nullptr);
        call(s, "CarbonLib::GetDateTime", {name + 4});
        const auto after = std::time(nullptr);
        std::tm local_before{}, local_after{};
        require(localtime_r(&before, &local_before) && localtime_r(&after, &local_after), "Native local time query");
        const auto date = s.memory.read<4>(name + 4);
        const auto first = std::uint32_t(before + local_before.tm_gmtoff + 2082844800LL);
        const auto last = std::uint32_t(after + local_after.tm_gmtoff + 2082844800LL);
        require(std::uint32_t(date - first) <= std::uint32_t(last - first), "GetDateTime epoch, local time zone, or 32-bit encoding");
        const auto tick_before = ::TickCount();
        const auto tick = std::uint32_t(call(s, "CarbonLib::TickCount", {}));
        const auto tick_after = ::TickCount();
        require(std::uint32_t(tick - tick_before) <= std::uint32_t(tick_after - tick_before), "TickCount does not share the native system tick epoch");
        s.memory.copy_in(name, std::vector<std::uint8_t>(16, 0xa5));
        UnsignedWide micros_before{}, micros_after{};
        ::Microseconds(&micros_before);
        call(s, "CarbonLib::Microseconds", {name + 4});
        ::Microseconds(&micros_after);
        const auto micros = s.memory.read<8>(name + 4);
        require(micros >= ((std::uint64_t(micros_before.hi) << 32) | micros_before.lo) &&
                micros <= ((std::uint64_t(micros_after.hi) << 32) | micros_after.lo) &&
                s.memory.read<4>(name) == 0xa5a5a5a5 && s.memory.read<4>(name + 12) == 0xa5a5a5a5,
                "Microseconds changed the native timer epoch, PowerPC hi/lo order, or output boundary");
        s.memory.copy_in(name, std::vector<std::uint8_t>(20, 0xa5));
        MachineLocation location{};
        ::ReadLocation(&location);
        call(s, "CarbonLib::ReadLocation", {name + 4});
        require(s.memory.read<4>(name + 4) == std::uint32_t(location.latitude) &&
                s.memory.read<4>(name + 8) == std::uint32_t(location.longitude) &&
                s.memory.read<4>(name + 12) == std::uint32_t(location.u.gmtDelta) &&
                s.memory.read<4>(name) == 0xa5a5a5a5 && s.memory.read<4>(name + 16) == 0xa5a5a5a5,
                "ReadLocation changed the native GMT/DST value or the original 12-byte record boundary");
        call(s, "CarbonLib::SetRect", {name, std::uint32_t(-2), 3, 1, 5});
        require(std::uint32_t(call(s, "CarbonLib::PinRect", {name, 0x00050001})) == 0x00050001 &&
                std::uint32_t(call(s, "CarbonLib::PinRect", {name, 0x00060002})) == 0x00040000 &&
                std::uint32_t(call(s, "CarbonLib::PinRect", {name, 0xfffffffd})) == 0x0003fffe,
                "PinRect lost signed coordinates or the original right/bottom equality quirk");
        require(call(s, "CarbonLib::NewGWorld", {pb, 16, name, 0, 0, 0}) == 0, "Native RGB555 offscreen allocation");
        const auto world = std::uint32_t(s.memory.read<4>(pb));
        const auto bitmap = std::uint32_t(call(s, "CarbonLib::GetPortPixMap", {world}));
        const auto descriptor = std::uint32_t(s.memory.read<4>(bitmap));
        require(s.memory.copy_out(descriptor + 6, 8) == s.memory.copy_out(name, 8) &&
                s.memory.read<2>(descriptor + 4) == 0x8008 && s.memory.read<2>(descriptor + 32) == 16 &&
                s.memory.read<2>(descriptor + 36) == 5, "Original nonzero-origin RGB555 PixMap layout and padded row stride");
        require(call(s, "CarbonLib::LockPixels", {bitmap}) == 1, "Native offscreen pixels could not be locked");
        const auto pixels = std::uint32_t(call(s, "CarbonLib::GetPixBaseAddr", {bitmap}));
        require(s.memory.copy_out(pixels, 16) == std::vector<std::uint8_t>(16), "Offscreen pixels exposed stale allocation data");
        s.memory.write<2>(pixels, 0x7c00); s.memory.write<2>(pixels + 8, 0x03e0);
        require(s.memory.copy_out(pixels, 2) == std::vector<std::uint8_t>({0x7c, 0}) &&
                std::uint32_t(call(s, "CarbonLib::GetPixBaseAddr", {bitmap})) == pixels,
                "Original direct RGB555 pixel writes or locked address were not preserved");
        require(call(s, "CarbonLib::NewGWorld", {pb + 8, 32, name, 0, 0, 0}) == 0, "Native ARGB copy destination");
        const auto destination_world = std::uint32_t(s.memory.read<4>(pb + 8));
        const auto destination_map = std::uint32_t(call(s, "CarbonLib::GetPortPixMap", {destination_world}));
        const auto destination_record = std::uint32_t(s.memory.read<4>(destination_map));
        const auto destination_pixels = std::uint32_t(s.memory.read<4>(destination_record));
        call(s, "CarbonLib::CopyBits", {descriptor, destination_record, name, name, 0, 0});
        require(s.memory.read<4>(destination_pixels) == 0xff0000 &&
                s.memory.read<4>(destination_pixels + 12) == 0x00ff00,
                "RGB555 red and green rows were not converted to big-endian ARGB");
        s.memory.write<4>(destination_pixels + 4, 0x00ff00);
        s.memory.write<4>(destination_pixels + 8, 0x0000ff);
        call(s, "CarbonLib::SetRect", {name + 16, std::uint32_t(-2), 3, 0, 4});
        call(s, "CarbonLib::SetRect", {name + 24, std::uint32_t(-1), 3, 1, 4});
        call(s, "CarbonLib::CopyBits", {destination_record, destination_record, name + 16, name + 24, 0, 0});
        require(s.memory.read<4>(destination_pixels) == 0xff0000 &&
                s.memory.read<4>(destination_pixels + 4) == 0xff0000 && s.memory.read<4>(destination_pixels + 8) == 0x00ff00,
                "Overlapping CopyBits read pixels already overwritten by the same copy");
        call(s, "CarbonLib::DisposeGWorld", {destination_world});
        call(s, "CarbonLib::SetPort", {world}); call(s, "CarbonLib::GetPort", {pb});
        require(s.memory.read<4>(pb) == world, "Offscreen current-port selection");
        s.memory.write<2>(pixels + 6, 0x1234);
        call(s, "CarbonLib::ForeColor", {30}); call(s, "CarbonLib::PaintRect", {name});
        require(s.memory.read<2>(pixels) == 0x7fff && s.memory.read<2>(pixels + 4) == 0x7fff &&
                s.memory.read<2>(pixels + 6) == 0x1234, "RGB555 rectangle fill changed row padding or used the wrong white value");
        call(s, "CarbonLib::DisposeGWorld", {world});
        require(!s.allocated.contains(pixels), "Disposed GWorld retained its pixel allocation");
        call(s, "CarbonLib::GetPort", {pb});
        require(s.memory.read<4>(pb) == 0, "Disposed GWorld remained selected");
        s.memory.copy_in(name, {9, 8, 7, 6, 5});
        require(call(s, "CarbonLib::PtrToHand", {name, pb, 5}) == 0, "Original relocatable handle copy");
        const auto handle = std::uint32_t(s.memory.read<4>(pb));
        const auto payload = std::uint32_t(s.memory.read<4>(handle));
        s.memory.write<1>(name, 0);
        require(s.memory.copy_out(payload, 5) == std::vector<std::uint8_t>({9, 8, 7, 6, 5}), "Handle aliased source memory");
        require(call(s, "CarbonLib::GetHandleSize", {handle}) == 5, "Logical handle size");
        s.memory.copy_in(name, {1, 2, 3});
        require(call(s, "CarbonLib::Munger", {handle, 0, 0, 0, name, 3}) >= 0, "Native prefix insertion");
        require(s.memory.copy_out(payload, 8) == std::vector<std::uint8_t>({1, 2, 3, 9, 8, 7, 6, 5}),
                "Munger did not preserve the original payload suffix");
        require(call(s, "CarbonLib::GetHandleSize", {handle}) == 8, "Munger logical-size update");
        call(s, "CarbonLib::HLock", {handle});
        require(s.memory.read<4>(handle) == payload, "Lock changed payload address");
        call(s, "CarbonLib::DisposeHandle", {handle});
        require(call(s, "CarbonLib::GetHandleSize", {handle}) == 0 && s.memory_error == -109,
                "Released handle remained live");
        s.memory.copy_in(name, {4, 5, 6});
        require(call(s, "CarbonLib::PtrToHand", {name, pb, 3}) == 0, "Handle resize fixture");
        const auto grow = std::uint32_t(s.memory.read<4>(pb));
        const std::vector<std::uint8_t> larger(40, 0x5a);
        s.memory.copy_in(name, larger);
        require(call(s, "CarbonLib::Munger", {grow, 0, 0, 3, name, 40}) >= 0, "Native handle growth");
        require(call(s, "CarbonLib::GetHandleSize", {grow}) == 40, "Grown handle size");
        require(s.memory.copy_out(s.memory.read<4>(grow), 40) == larger, "Master pointer did not follow relocated data");
        call(s, "CarbonLib::DisposeHandle", {grow});
        string(s, name, "data");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "Case-insensitive Data lookup");
        require(s.memory.read<2>(spec) == 0xffff && s.memory.read<4>(spec + 2) == 2,
                "Original 70-byte FSSpec fields");
        require(string(s, spec + 6) == "Data", "Actual native filename was not preserved");
        require(call(s, "CarbonLib::ResolveAliasFile", {spec, 1, name + 300, name + 301}) == 0,
                "Ordinary data directory resolution");
        require(s.memory.read<1>(name + 300) == 1 && s.memory.read<1>(name + 301) == 0,
                "Folder/alias flags");
        s.memory.clear(pb, 108);
        s.memory.write<4>(pb + 18, name);
        s.memory.write<4>(pb + 48, 2);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0, "Real directory catalog lookup");
        require(s.memory.read<1>(pb + 30) == 0x10 && s.memory.read<2>(pb + 52) == 2,
                "Directory attributes and real entry count");
        const auto data_id = std::uint32_t(s.memory.read<4>(pb + 48));
        string(s, name, "PLAYERS.DAT");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, data_id, name, spec}) == 0,
                "Lookup using assigned legacy directory ID");
        s.memory.clear(pb, 108);
        s.memory.write<4>(pb + 18, spec + 6);
        s.memory.write<2>(pb + 22, 0xffff);
        s.memory.write<4>(pb + 48, data_id);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0, "Real file catalog lookup");
        require(s.memory.read<4>(pb + 54) == 13 && s.memory.read<2>(pb + 16) == 0,
                "Original file length/ioResult fields");
        string(s, name, std::string("Caf") + char(0x8e) + ".dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, data_id, name, spec}) == 0,
                "MacRoman accented filename lookup");
        string(s, name, "missing.sav");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xfffffffe, 3, name, spec}) == -43,
                "Missing final file must return fnfErr");
        require(string(s, spec + 6) == "missing.sav" && s.memory.read<2>(spec) == 0xfffe,
                "Missing-file FSSpec must remain usable for later creation");
        string(s, name, "::outside");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 2, name, spec}) == -120,
                "Classic parent traversal escaped configured file roots");
        string(s, name, "Linked Data");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "Link FSSpec creation");
        require(string(s, spec + 6) == "Linked Data", "FSSpec resolved alias prematurely");
        require(call(s, "CarbonLib::ResolveAliasFile", {spec, 1, name + 300, name + 301}) == 0,
                "Native symbolic link resolution");
        require(s.memory.read<1>(name + 301) == 1 && string(s, spec + 6) == "Data", "Resolved alias metadata");
        s.memory.clear(pb, 122);
        s.memory.write<4>(pb + 18, name);
        require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0, "Native game volume query");
        require(s.memory.read<2>(pb + 22) == 0xffff && string(s, name) == "CM 01-02", "Volume identity");
        require(s.memory.read<4>(pb + 48) > 0 && s.memory.read<4>(pb + 82) == 2, "Volume allocation/file counts");
        auto volume_counts = [&] {
            s.memory.clear(pb, 122);
            s.memory.write<2>(pb + 22, 0xffff);
            require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0, "Refresh volume counts");
            return std::pair{s.memory.read<4>(pb + 82), s.memory.read<4>(pb + 86)};
        };
        const auto initial_counts = volume_counts();
        const auto previous_time = fs::last_write_time(game / "Data");
        std::ofstream(game / "Data" / "external.dat") << "external";
        // Restoring mtime must not conceal a directory mutation: ctime also
        // participates in validation, and nested directories are checked.
        fs::last_write_time(game / "Data", previous_time);
        require(volume_counts().first == initial_counts.first + 1, "Cached volume hid a nested external addition");
        fs::rename(game / "Data" / "external.dat", game / "Data" / "renamed.dat");
        string(s, name, "CM 01-02:Data:renamed.dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "Cached names hid an external rename");
        fs::remove(game / "Data" / "renamed.dat");
        fs::create_directory(game / "Data" / "renamed.dat");
        auto changed_counts = volume_counts();
        require(changed_counts.first == initial_counts.first && changed_counts.second == initial_counts.second + 1,
                "Cached volume retained a replaced entry's file type");
        fs::remove(game / "Data" / "renamed.dat");
        // A directory gone after getting its ID (quick save's staging) must not
        // stop other directories from getting theirs.
        for (const std::string folder : {"gone", "later"}) {
            fs::create_directory(game / "Data" / folder);
            std::ofstream(game / "Data" / folder / "x.dat") << "x";
            string(s, name, "CM 01-02:Data:" + folder + ":x.dat");
            require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "A removed directory broke later lookups");
            fs::remove_all(game / "Data" / folder);
        }
        // Symlink targets can change without touching the link's directory.
        const auto target = user / "target";
        std::ofstream(target) << "target";
        fs::create_symlink(target, game / "changing-link");
        require(volume_counts().first == initial_counts.first + 1, "Symlink file count changed");
        fs::remove(target);
        fs::create_directory(target);
        changed_counts = volume_counts();
        require(changed_counts.first == initial_counts.first && changed_counts.second == initial_counts.second + 1,
                "Cached volume hid a symlink target type change");
        fs::remove(target);
        require(volume_counts() == initial_counts, "Dangling symlink changed volume counts");
        fs::remove(game / "changing-link");
        require(volume_counts() == initial_counts, "Cached volume hid external removal");
        s.memory.write<4>(pb + 18, name);
        string(s, name, "CM 01-02:Data:players.dat");
        s.memory.write<2>(pb + 22, 0);
        s.memory.write<2>(pb + 28, 0xffff);
        require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 22) == 0xffff,
                "Volume lookup from an absolute Classic file path");
        for (const auto& relative : {"CM3 Config", ":Data:players.dat", ""}) {
            string(s, name, relative);
            s.memory.write<2>(pb + 22, 0);
            require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 22) == 0xffff,
                    "Relative volume lookup did not use the current volume");
            string(s, name, relative);
            s.memory.write<2>(pb + 22, 0xfffe);
            require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 22) == 0xfffe,
                    "Relative volume lookup ignored an explicit volume reference");
        }
        string(s, name, "Missing Volume:Data");
        require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == -35,
                "Unknown absolute volume was accepted as a relative path");
        s.memory.write<2>(pb + 28, 2);
        require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 22) == 0xfffe,
                "Writable volume enumeration");
        s.memory.write<2>(pb + 28, 3);
        require(call(s, "CarbonLib::PBHGetVInfoSync", {pb}) == -35 && s.memory.read<2>(pb + 16) == std::uint16_t(-35),
                "Volume enumeration did not terminate with nsvErr");
        require(call(s, "CarbonLib::FindFolder", {0xffff8000, 0x70726566, 1, pb, pb + 4}) == 0,
                "Native preferences directory lookup");
        require(s.memory.read<2>(pb) == 0xfffe && fs::is_directory(user / "Preferences"),
                "Preferences were not created on the private writable volume");
        string(s, name, "CM Preferences");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xfffffffe, std::uint32_t(s.memory.read<4>(pb + 4)), name, spec}) == -43,
                "Preference file creation specification");
        require(!fs::exists(game / "Preferences"), "Preferences modified the original media");
        s.memory.clear(pb, 64);
        s.memory.write<4>(pb + 32, name);
        s.memory.write<4>(pb + 36, 20);
        s.memory.write<1>(name + 20, 0xa5);
        require(call(s, "CarbonLib::PBHGetVolParmsSync", {pb}) == 0, "Native volume parameter query");
        require(s.memory.read<4>(pb + 40) == 20 && s.memory.read<2>(name) == 2,
                "32-bit volume parameter size/version");
        require(s.memory.read<4>(name + 6) == 0 && s.memory.read<1>(name + 20) == 0xa5,
                "Host pointer or excess bytes escaped into the volume parameter buffer");
        s.memory.write<4>(pb + 36, 3);
        s.memory.write<1>(name + 3, 0x5a);
        require(call(s, "CarbonLib::PBHGetVolParmsSync", {pb}) == 0 && s.memory.read<4>(pb + 40) == 3 &&
                s.memory.read<1>(name + 3) == 0x5a, "Partial volume parameter buffer overrun");
        string(s, name, "CM 01-02:Data:players.dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "Read fixture specification");
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0, "Native data fork open");
        const auto file_ref = std::uint32_t(s.memory.read<2>(pb));
        require(call(s, "CarbonLib::GetEOF", {file_ref, pb + 4}) == 0 && s.memory.read<4>(pb + 4) == 13,
                "Native data fork size");
        s.memory.write<4>(pb + 4, 20);
        s.memory.clear(name, 32);
        s.memory.write<1>(name + 13, 0xa5);
        require(call(s, "CarbonLib::FSRead", {file_ref, pb + 4, name}) == -39 && s.memory.read<4>(pb + 4) == 13,
                "Partial read must preserve actual byte count and report eofErr");
        const auto read_bytes = s.memory.copy_out(name, 13);
        require(std::string(read_bytes.begin(), read_bytes.end()) == "original-data" && s.memory.read<1>(name + 13) == 0xa5,
                "Native read altered bytes or wrote beyond EOF");
        require(call(s, "CarbonLib::SetFPos", {file_ref, 1, 9}) == 0, "Native absolute seek");
        s.memory.write<4>(pb + 4, 4);
        require(call(s, "CarbonLib::FSRead", {file_ref, pb + 4, name}) == 0, "Read after seek");
        const auto suffix = s.memory.copy_out(name, 4);
        require(std::string(suffix.begin(), suffix.end()) == "data", "Native file mark was not preserved");
        s.memory.write<4>(pb + 4, 0);
        require(call(s, "CarbonLib::FSRead", {file_ref, pb + 4, name}) == 0 && s.memory.read<4>(pb + 4) == 0,
                "Zero-length read at EOF");
        s.memory.clear(pb, 64);
        s.memory.write<2>(pb + 24, file_ref);
        require(call(s, "CarbonLib::PBGetEOFSync", {pb}) == 0 && s.memory.read<4>(pb + 28) == 13,
                "Parameter-block EOF layout");
        s.memory.write<4>(pb + 32, name);
        s.memory.write<4>(pb + 36, 8);
        s.memory.write<2>(pb + 44, 1);
        s.memory.write<4>(pb + 46, 0);
        require(call(s, "CarbonLib::PBReadSync", {pb}) == 0 && s.memory.read<4>(pb + 40) == 8 &&
                s.memory.read<4>(pb + 46) == 8 && s.memory.read<2>(pb + 16) == 0,
                "Parameter-block read count, mark, and result");
        s.memory.write<2>(pb + 44, 3);
        s.memory.write<4>(pb + 46, 1);
        require(call(s, "CarbonLib::PBSetFPosSync", {pb}) == 0 && s.memory.read<4>(pb + 46) == 9,
                "Seek relative to the current native file mark");
        require(call(s, "CarbonLib::PBCloseSync", {pb}) == 0, "Native parameter-block close");
        require(call(s, "CarbonLib::FSClose", {file_ref}) == -51, "Closed file reference remained usable");
        const std::vector<std::uint8_t> large(1024 * 1024 + 19, 0xc5);
        {
            std::ofstream large_file(game / "large.dat", std::ios::binary);
            large_file.write(reinterpret_cast<const char*>(large.data()), large.size());
        }
        string(s, name, "large.dat");
        s.memory.clear(pb, 64);
        s.memory.write<4>(pb + 18, name);
        s.memory.write<1>(pb + 27, 1);
        s.memory.write<4>(pb + 48, 2);
        require(call(s, "CarbonLib::PBHOpenDFSync", {pb}) == 0, "Native hierarchical data fork open");
        const auto destination = allocate(s, large.size() + 1, true);
        s.memory.write<4>(pb + 32, destination);
        s.memory.write<4>(pb + 36, large.size() + 1);
        s.memory.write<2>(pb + 44, 0);
        require(call(s, "CarbonLib::PBReadSync", {pb}) == -39 && s.memory.read<4>(pb + 40) == large.size() &&
                s.memory.copy_out(destination, large.size()) == large,
                "Read across native chunk boundary lost data or EOF count");
        call(s, "CarbonLib::PBCloseSync", {pb});
        string(s, name, "games");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == -43,
                "New logical game directory specification");
        const auto original_spec = s.memory.copy_out(spec, 70);
        require(call(s, "CarbonLib::FSpDirCreate", {spec, 0xfffffffe, pb}) == 0,
                "Native private backing directory creation");
        const auto games_id = std::uint32_t(s.memory.read<4>(pb));
        require(fs::is_directory(user / "Files" / "games") && !fs::exists(game / "games"),
                "Game directory creation wrote to original media");
        require(s.memory.copy_out(spec, 70) == original_spec, "FSpDirCreate changed its const input specification");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == 0 &&
                s.memory.read<2>(spec) == 0xffff && s.memory.read<4>(spec + 2) == 2,
                "Private backing changed the original volume/parent identity");
        require(call(s, "CarbonLib::FSpDirCreate", {spec, 0xfffffffe, pb}) == -48,
                "Existing directory creation must report dupFNErr");
        string(s, name, "season");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, games_id, name, spec}) == -43,
                "Directory ID returned by FSpDirCreate is unusable with the original volume");
        require(call(s, "CarbonLib::FSpDirCreate", {spec, 0xfffffffe, pb}) == 0 &&
                fs::is_directory(user / "Files" / "games" / "season"), "Nested logical game directory creation");
        string(s, name, "CM 01-02:games:season");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0,
                "Absolute Classic path did not resolve the private backing directory");
        string(s, name, "::Data:players.dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, games_id, name, spec}) == 0,
                "Traversal from private game directory could not reach original data");
        s.memory.clear(pb, 108);
        s.memory.write<2>(pb + 22, 0xffff);
        s.memory.write<2>(pb + 28, 0xffff);
        s.memory.write<4>(pb + 48, games_id);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0 && s.memory.read<4>(pb + 100) == 2 &&
                s.memory.read<2>(pb + 52) == 1, "Private directory catalog parent and child count");
        // A folder name beyond an FSSpec's 63 bytes is refused when asked by
        // directory ID, the way the game's full-path builder asks: its buffer
        // is the 64 bytes of a spec name on the stack.
        const std::string accented = [] { std::string text; for (int i = 0; i < 40; ++i) text += "\xc3\xa9"; return text; }();  // 40 e acute: 80 bytes of UTF-8, 40 of MacRoman
        for (const auto length : {63u, 64u, 200u, 40u}) {
            const bool roman = length == 40;
            const std::string folder = roman ? accented : std::string(length, 'n');
            const std::string guest = roman ? std::string(40, char(0x8e)) : folder;
            fs::create_directories(user / "Files" / "games" / folder);
            string(s, name + 300, guest);
            s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name + 300);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<4>(pb + 48, games_id);
            require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0, "Long folder lookup by name");
            const auto folder_id = std::uint32_t(s.memory.read<4>(pb + 48));
            const std::vector<std::uint8_t> guard(260, 0xa5);
            s.memory.copy_in(name, guard);
            s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<2>(pb + 28, 0xffff);
            s.memory.write<4>(pb + 48, folder_id);
            const auto asked = s.memory.copy_out(pb, 108);
            const auto result = call(s, "CarbonLib::PBGetCatInfoSync", {pb});
            if (length <= 63)
                require(result == 0 && string(s, name) == guest && s.memory.read<1>(name + 64) == 0xa5,
                        "A folder name that fits a spec was not returned whole");
            else {
                auto answered = s.memory.copy_out(pb, 108);
                answered[16] = asked[16]; answered[17] = asked[17];  // ioResult
                require(result == -37 && s.memory.copy_out(name, 260) == guard && answered == asked,
                        "A folder name beyond a spec's 63 bytes was written into the caller's buffer or block");
            }
            fs::remove(user / "Files" / "games" / folder);
        }
        // A listing leaves out what the original's 256-byte path buffers
        // cannot hold: "CM 01-02:games" and four folders of 60 leave room for
        // a name of 5 bytes ("CM 01-02:games" is 14, each folder 61, 258 with
        // "/a.sav" would be 264).
        {
            auto deep = user / "Files" / "games";
            for (const char letter : {'p', 'q', 'r', 's'}) deep /= std::string(letter == 's' ? 54 : 60, letter);
            fs::create_directories(deep);
            std::ofstream(deep / "abcd.sav") << "x";        // 14 + 3*61 + 55 + 9 = 261
            std::ofstream(deep / "a") << "x";               // 14 + 3*61 + 55 + 2 = 254
            auto id = games_id;
            for (const char letter : {'p', 'q', 'r', 's'}) {
                string(s, name + 300, std::string(letter == 's' ? 54 : 60, letter));
                s.memory.clear(pb, 108);
                s.memory.write<4>(pb + 18, name + 300);
                s.memory.write<2>(pb + 22, 0xffff);
                s.memory.write<4>(pb + 48, id);
                require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0, "Nested folder lookup");
                id = std::uint32_t(s.memory.read<4>(pb + 48));
            }
            std::vector<std::string> listed;
            for (unsigned index = 1; index <= 4; ++index) {
                s.memory.clear(pb, 108);
                s.memory.write<4>(pb + 18, name);
                s.memory.write<2>(pb + 22, 0xffff);
                s.memory.write<2>(pb + 28, index);
                s.memory.write<4>(pb + 48, id);
                if (call(s, "CarbonLib::PBGetCatInfoSync", {pb}) != 0) break;
                listed.push_back(string(s, name));
            }
            require(listed == std::vector<std::string>{"a"}, "A listing offered a path longer than the original's buffers");
            fs::remove_all(user / "Files" / "games" / std::string(60, 'p'));
        }
        bool enumerated_games = false;
        for (unsigned index = 1; index <= 8; ++index) {
            s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<2>(pb + 28, index);
            s.memory.write<4>(pb + 48, 2);
            const auto result = call(s, "CarbonLib::PBGetCatInfoSync", {pb});
            if (result == -43) break;
            require(result == 0, "Merged game-directory enumeration failed");
            if (string(s, name) == "games") {
                enumerated_games = true;
                require(s.memory.read<4>(pb + 48) == games_id, "Enumerated directory ID changed");
            }
        }
        require(enumerated_games, "Private game directory is missing from the original root enumeration");
        string(s, name, "CM3 Hall Of Fame");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == -43, "New private data-file specification");
        require(call(s, "CarbonLib::FSpCreate", {spec, 0x3f3f3f3f, 0x46616d65, 0xffffffff}) == 0,
                "Native data-file creation");
        const auto saved = user / "Files" / "CM3 Hall Of Fame";
        require(fs::is_regular_file(saved) && !fs::exists(game / "CM3 Hall Of Fame"), "Data-file creation changed original media");
        std::array<std::uint8_t, 32> finder{};
        require(getxattr(saved.c_str(), "com.apple.FinderInfo", finder.data(), finder.size(), 0, 0) == 32 &&
                std::string(finder.begin(), finder.begin() + 8) == "Fame????", "Native created-file Finder metadata byte order");
        require(call(s, "CarbonLib::FSpCreate", {spec, 0, 0, 0xffffffff}) == -48, "Data-file creation overwrote an existing file");
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 3, pb}) == 0, "Native read/write data-fork open");
        const auto write_ref = std::uint32_t(s.memory.read<2>(pb));
        std::vector<std::uint8_t> write_payload(large.size());
        for (std::size_t i = 0; i < write_payload.size(); ++i) write_payload[i] = (i * 17) ^ (i >> 10);
        s.memory.copy_in(destination, write_payload);
        s.memory.clear(pb, 64); s.memory.write<2>(pb + 24, write_ref);
        s.memory.write<4>(pb + 32, destination); s.memory.write<4>(pb + 36, write_payload.size());
        require(call(s, "CarbonLib::PBWriteSync", {pb}) == 0 && s.memory.read<4>(pb + 40) == write_payload.size() &&
                s.memory.read<4>(pb + 46) == write_payload.size() && s.memory.read<2>(pb + 16) == 0,
                "Chunked data write lost count, mark, or original ioResult fields");
        require(call(s, "CarbonLib::FSClose", {write_ref}) == 0, "Native written data-file close");
        {
            std::ifstream stored(saved, std::ios::binary);
            const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(stored)), {});
            require(bytes == write_payload, "Native bytes on disk differ across the write chunk boundary");
        }
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 3, pb}) == 0, "Written file reopen through its original specification");
        const auto resized_ref = std::uint32_t(s.memory.read<2>(pb));
        s.memory.clear(pb, 64); s.memory.write<2>(pb + 24, resized_ref); s.memory.write<4>(pb + 28, 27);
        require(call(s, "CarbonLib::PBSetEOFSync", {pb}) == 0 && fs::file_size(saved) == 27,
                "Native data-file truncation and original parameter-block layout");
        s.memory.write<2>(pb + 44, 2); s.memory.write<4>(pb + 46, 5);
        require(call(s, "CarbonLib::PBSetFPosSync", {pb}) == -39 && s.memory.read<4>(pb + 46) == 27,
                "Classic EOF seek must report eofErr and the clamped file mark");
        require(call(s, "CarbonLib::SetEOF", {resized_ref, 32}) == 0 &&
                call(s, "CarbonLib::SetFPos", {resized_ref, 2, 0}) == 0, "Native EOF extension and seek to the new end");
        s.memory.copy_in(name, {9, 8, 7}); s.memory.write<4>(pb, 3);
        require(call(s, "CarbonLib::FSWrite", {resized_ref, pb, name}) == 0 && s.memory.read<4>(pb) == 3,
                "Native write after an EOF-relative seek");
        call(s, "CarbonLib::FSClose", {resized_ref});
        {
            std::ifstream stored(saved, std::ios::binary);
            const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(stored)), {});
            std::vector<std::uint8_t> expected(write_payload.begin(), write_payload.begin() + 27);
            expected.resize(32); expected.insert(expected.end(), {9, 8, 7});
            require(bytes == expected, "Native EOF extension failed to preserve data or zero the gap");
        }
        string(s, name, "CM 01-02:Data:players.dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0, "Original copy-on-write specification");
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0, "Original read-only data-fork open");
        const auto read_only_ref = std::uint32_t(s.memory.read<2>(pb));
        s.memory.write<4>(pb, 1);
        require(call(s, "CarbonLib::FSWrite", {read_only_ref, pb, name}) != 0 && s.memory.read<4>(pb) == 0,
                "Read-only native handle accepted a write");
        call(s, "CarbonLib::FSClose", {read_only_ref});
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 3, pb}) == 0, "Private copy-on-write open");
        const auto copied_ref = std::uint32_t(s.memory.read<2>(pb));
        s.memory.copy_in(name, {'L', 'O', 'C', 'A', 'L'}); s.memory.write<4>(pb, 5);
        require(call(s, "CarbonLib::FSWrite", {copied_ref, pb, name}) == 0, "Private copy-on-write update");
        call(s, "CarbonLib::FSClose", {copied_ref});
        {
            std::ifstream source(game / "Data" / "players.dat"), copied(user / "Files" / "Data" / "players.dat");
            const std::string source_bytes((std::istreambuf_iterator<char>(source)), {});
            const std::string copied_bytes((std::istreambuf_iterator<char>(copied)), {});
            require(source_bytes == "original-data" && copied_bytes == "LOCALnal-data", "Copy-on-write altered original bytes or lost the untouched suffix");
        }
        require(call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0, "Reopen did not resolve the private overlay");
        const auto overlay_ref = std::uint32_t(s.memory.read<2>(pb));
        s.memory.write<4>(pb, 5);
        require(call(s, "CarbonLib::FSRead", {overlay_ref, pb, name}) == 0 &&
                s.memory.copy_out(name, 5) == std::vector<std::uint8_t>({'L', 'O', 'C', 'A', 'L'}),
                "Original filename lookup ignored updated private file contents");
        call(s, "CarbonLib::FSClose", {overlay_ref});
        auto delete_named = [&](const std::string& filename) {
            string(s, name, filename);
            s.memory.clear(pb, 64);
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<4>(pb + 48, 2);
            s.memory.write<4>(pb + 52, 0xa5a5a5a5);
            const auto result = call(s, "CarbonLib::PBHDeleteSync", {pb});
            require(s.memory.read<2>(pb + 16) == std::uint16_t(result) &&
                    s.memory.read<4>(pb + 52) == 0xa5a5a5a5,
                    "Delete did not preserve the original parameter block and 16-bit result");
            return result;
        };
        const auto deleted = user / "Files" / "games" / "delete.dat";
        std::ofstream(deleted) << "private-data";
        const std::string resource_bytes = "private-resource";
        require(setxattr(deleted.c_str(), "com.apple.ResourceFork", resource_bytes.data(), resource_bytes.size(), 0, 0) == 0,
                "Delete resource-fork fixture");
        string(s, name, "CM 01-02:games:delete.dat");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0 &&
                call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0, "Open deletion fixture");
        const auto delete_ref = std::uint32_t(s.memory.read<2>(pb));
        require(delete_named("CM 01-02:games:DELETE.DAT") == -47 && fs::is_regular_file(deleted),
                "Deletion of an open file did not return fBsyErr");
        call(s, "CarbonLib::FSClose", {delete_ref});
        require(delete_named("CM 01-02:games:DELETE.DAT") == 0 && !fs::exists(deleted) &&
                !fs::exists(deleted / "..namedfork/rsrc"), "Private deletion retained a data or resource fork");
        require(delete_named("CM 01-02:games:delete.dat") == -43, "Missing deletion did not return fnfErr");
        require(delete_named("CM 01-02:games") == -47 && fs::is_regular_file(saved),
                "Nonempty directory deletion removed private saves");
        fs::create_directory(user / "Files" / "empty");
        require(delete_named("CM 01-02:empty") == 0 && !fs::exists(user / "Files" / "empty"),
                "Empty private directory deletion");
        require(delete_named("CM 01-02:") == -47 && fs::is_directory(game), "Volume root deletion was accepted");
        for (const auto& protected_name : {"CM 01-02:Data:players.dat", "CM 01-02:Data:Caf\x8e.dat"}) {
            bool stopped = false;
            try { delete_named(protected_name); } catch (const std::runtime_error&) { stopped = true; }
            require(stopped, "Original/overridden media deletion did not stop before mutation");
        }
        require(fs::is_regular_file(game / "Data" / "players.dat") &&
                fs::is_regular_file(user / "Files" / "Data" / "players.dat"),
                "Unsupported deletion modified original media or revealed an old version");
        fs::create_directory(game / "Merged");
        fs::create_directory(user / "Files" / "Merged");
        std::ofstream(game / "Merged" / "Caf\xc3\xa9.dat") << "old";
        std::ofstream(game / "Merged" / "zeta.dat") << "last";
        std::ofstream(game / "Merged" / "alpha.dat") << "first";
        // CoreServices creates decomposed names. They must override an NFC
        // original with the same case-insensitive canonical spelling.
        std::ofstream(user / "Files" / "Merged" / "CAFE\xcc\x81.DAT") << "private replacement";
        std::ofstream(user / "Files" / "Merged" / "beta.dat") << "second";
        string(s, name, "Merged");
        s.memory.clear(pb, 108);
        s.memory.write<4>(pb + 18, name);
        s.memory.write<2>(pb + 22, 0xffff);
        s.memory.write<4>(pb + 48, 2);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 52) == 4,
                "Case/accent overlay produced a duplicate directory entry");
        const auto merged_id = std::uint32_t(s.memory.read<4>(pb + 48));
        const std::array<std::string, 4> expected_names{"CAF\x83.DAT", "alpha.dat", "beta.dat", "zeta.dat"};
        for (unsigned index = 1; index <= expected_names.size() + 1; ++index) {
            s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<2>(pb + 28, index);
            s.memory.write<4>(pb + 48, merged_id);
            const auto result = call(s, "CarbonLib::PBGetCatInfoSync", {pb});
            if (index > expected_names.size()) require(result == -43, "Merged enumeration contains extra entries");
            else {
                require(result == 0 && string(s, name) == expected_names[index - 1],
                        "Merged enumeration changed filename spelling or byte order");
                if (index == 1) require(s.memory.read<4>(pb + 54) == 19,
                                        "Case/accent overlay did not select the private file");
            }
        }
        std::ofstream(user / "Files" / "Merged" / "late.dat") << "new";
        s.memory.clear(pb, 108);
        s.memory.write<2>(pb + 22, 0xffff);
        s.memory.write<2>(pb + 28, 0xffff);
        s.memory.write<4>(pb + 48, merged_id);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0 && s.memory.read<2>(pb + 52) == 5,
                "Directory listing hid an external file added after the previous query");
        require(fs::file_size(game / "Merged" / "Caf\xc3\xa9.dat") == 3,
                "Merged listing modified the original file");
        // Reproduce the live save failure: the game's MacRoman leaf name is
        // composed, while FSCreateFileUnicode persists its decomposed form.
        const std::string cup_name = "Copa Am\xe9rica_407.tmp";
        string(s, name, cup_name);
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == -43,
                "New accented temporary file unexpectedly exists");
        require(call(s, "CarbonLib::FSpCreate", {spec, 0, 0, 0xffffffff}) == 0,
                "Native accented temporary-file creation");
        require(fs::is_regular_file(user / "Files" / "Copa AmE\xcc\x80rica_407.tmp"),
                "Accented temporary file was not created in private backing");
        string(s, name, cup_name);
        s.memory.clear(pb, 108);
        s.memory.write<4>(pb + 18, name);
        require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0 && s.memory.read<4>(pb + 54) == 0,
                "A just-created decomposed temporary file is invisible to its MacRoman catalog lookup");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == 0 &&
                call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0,
                "Cannot reopen a decomposed filename through its original MacRoman name");
        require(call(s, "CarbonLib::FSClose", {std::uint32_t(s.memory.read<2>(pb))}) == 0,
                "Cannot close the accented temporary file");
        string(s, name, "Copa AmErica_407.tmp");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0xffffffff, 2, name, spec}) == -43,
                "Canonical comparison erased a meaningful accent");
        auto rename_named = [&](const std::string& old_name, const std::string& new_name) {
            string(s, name, old_name); string(s, name + 300, new_name);
            s.memory.copy_in(pb, std::vector<std::uint8_t>(64, 0xa5));
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<4>(pb + 28, name + 300);
            s.memory.write<4>(pb + 48, 2);
            const auto before = s.memory.copy_out(pb, 64);
            const auto result = call(s, "CarbonLib::PBHRenameSync", {pb});
            auto expected = before;
            write_be<2>(expected.data() + 16, std::uint16_t(result));
            require(s.memory.copy_out(pb, 64) == expected, "Rename changed input fields or missed ioResult");
            return result;
        };
        auto catalog_id = [&](const std::string& filename) {
            string(s, name, filename); s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name);
            require(call(s, "CarbonLib::PBGetCatInfoSync", {pb}) == 0, "Rename fixture catalog lookup");
            return s.memory.read<4>(pb + 48);
        };
        const auto old_save = user / "Files" / "games" / "rename-temp.sav";
        const auto new_save = user / "Files" / "games" / "Renamed.sav";
        std::ofstream(old_save) << "serialized-save";
        require(setxattr(old_save.c_str(), "com.apple.ResourceFork", resource_bytes.data(), resource_bytes.size(), 0, 0) == 0 &&
                setxattr(old_save.c_str(), "com.apple.FinderInfo", finder.data(), finder.size(), 0, 0) == 0,
                "Rename fork/metadata fixture");
        const auto old_id = catalog_id("CM 01-02:games:rename-temp.sav");
        string(s, name, "CM 01-02:games:rename-temp.sav");
        require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0 &&
                call(s, "CarbonLib::FSpOpenDF", {spec, 1, pb}) == 0, "Open rename fixture");
        const auto renamed_ref = std::uint32_t(s.memory.read<2>(pb));
        require(rename_named("CM 01-02:games:rename-temp.sav", "Renamed.sav") == 0 &&
                !fs::exists(old_save) && fs::file_size(new_save) == 15, "Private save rename failed");
        require(catalog_id("CM 01-02:games:Renamed.sav") == old_id, "Rename changed the existing file ID");
        s.memory.write<4>(pb, 15);
        require(call(s, "CarbonLib::FSRead", {renamed_ref, pb, name}) == 0 &&
                s.memory.copy_out(name, 15) == std::vector<std::uint8_t>({'s','e','r','i','a','l','i','z','e','d','-','s','a','v','e'}),
                "Rename invalidated an open data fork");
        call(s, "CarbonLib::FSClose", {renamed_ref});
        std::array<std::uint8_t, 32> renamed_finder{};
        require(getxattr(new_save.c_str(), "com.apple.FinderInfo", renamed_finder.data(), renamed_finder.size(), 0, 0) == 32 &&
                renamed_finder == finder, "Rename changed Finder metadata");
        std::ifstream renamed_resource(new_save / "..namedfork/rsrc", std::ios::binary);
        require(std::string(std::istreambuf_iterator<char>(renamed_resource), {}) == resource_bytes,
                "Rename changed the resource fork");
        std::ofstream(user / "Files" / "games" / "occupied.sav") << "keep";
        require(rename_named("CM 01-02:games:Renamed.sav", "occupied.sav") == -48 &&
                fs::file_size(new_save) == 15 && fs::file_size(user / "Files" / "games" / "occupied.sav") == 4,
                "Rename overwrote an existing destination");
        require(rename_named("CM 01-02:games:missing.sav", "new.sav") == -43 &&
                rename_named("CM 01-02:games:Renamed.sav", ":outside") == -37,
                "Rename accepted a missing source or directory-changing name");
        const auto season_id = catalog_id("CM 01-02:games:season");
        std::ofstream(user / "Files" / "games" / "season" / "child.sav") << "child";
        const auto child_id = catalog_id("CM 01-02:games:season:child.sav");
        require(rename_named("CM 01-02:games:season", "season-new") == 0 &&
                catalog_id("CM 01-02:games:season-new") == season_id &&
                catalog_id("CM 01-02:games:season-new:child.sav") == child_id,
                "Directory rename changed existing directory or descendant IDs");
        // directory_id remembers its answers: a deleted directory made again is a new directory.
        fs::create_directory(user / "Files" / "games" / "remade");
        const auto remade_id = catalog_id("CM 01-02:games:remade");
        require(catalog_id("CM 01-02:games:remade") == remade_id, "Directory ID changed between lookups");
        require(delete_named("CM 01-02:games:remade") == 0 && !fs::exists(user / "Files" / "games" / "remade"),
                "Empty directory deletion");
        fs::create_directory(user / "Files" / "games" / "remade");
        require(catalog_id("CM 01-02:games:remade") != remade_id, "A directory made again kept the deleted one's ID");
        const auto moved_id = catalog_id("CM 01-02:games:remade");
        require(rename_named("CM 01-02:games:remade", "remade-moved") == 0 &&
                catalog_id("CM 01-02:games:remade-moved") == moved_id, "Directory rename changed its ID");
        fs::create_directory(user / "Files" / "games" / "remade");
        require(catalog_id("CM 01-02:games:remade") != moved_id, "A directory made under a renamed one's name took its ID");
        // macOS stores a Mac '/' as ':' on disk, as Carbon did.
        require(rename_named("CM 01-02:games:Renamed.sav", "Cruzeiro 01/02.sav") == 0 &&
                fs::file_size(user / "Files" / "games" / "Cruzeiro 01:02.sav") == 15 &&
                catalog_id("CM 01-02:games:Cruzeiro 01/02.sav") == old_id,
                "A Mac name containing '/' did not round-trip through its host ':' form");
        require(rename_named("CM 01-02:games:Cruzeiro 01/02.sav", "a:b.sav") == -37,
                "Rename accepted ':' inside a Mac name");
        {
            // The career writer (0x1034ba30, mode 0x16) deletes the old save and
            // renames its temporary file over the name, ignoring the rename's
            // result. The delete must wait for the rename, which replaces the
            // old save or leaves it alone, and a failed replace must report a
            // failed save with the save markers as they were.
            const auto games = user / "Files" / "games";
            const auto career = games / "Career.sav", temporary_save = games / "Career.tmp";
            const auto bytes_of = [](const fs::path& file) {
                std::ifstream input(file, std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(input), {});
            };
            constexpr std::uint32_t toc = 0x7000f000, markers = 0x7100a000, guest_path = 0x70009000;
            const auto previous_toc = s.r<4>(8);
            s.wr<4>(8, toc);
            s.memory.write<4>(toc - 0x63c0, markers);         // saved
            s.memory.write<4>(toc - 0x6434, markers + 1);     // changed since
            s.memory.write<4>(toc - 0x63c8, markers + 0x10);  // date of the save
            const std::vector<std::uint8_t> before{0, 1, 1, 2, 3, 4, 5}, written{1, 0, 9, 9, 9, 9, 9};
            const auto set_markers = [&](const std::vector<std::uint8_t>& value) {
                s.memory.write<1>(markers, value[0]);
                s.memory.write<1>(markers + 1, value[1]);
                s.memory.copy_in(markers + 0x10, {value.begin() + 2, value.end()});
            };
            const auto read_markers = [&] {
                std::vector<std::uint8_t> value{std::uint8_t(s.memory.read<1>(markers)), std::uint8_t(s.memory.read<1>(markers + 1))};
                const auto date = s.memory.copy_out(markers + 0x10, 5);
                value.insert(value.end(), date.begin(), date.end());
                return value;
            };
            const std::string path_text = "CM 01-02:games:Career.sav";
            std::vector<std::uint8_t> path_bytes(path_text.begin(), path_text.end());
            path_bytes.push_back(0);
            s.memory.copy_in(guest_path, path_bytes);
            const auto begin_save = [&](const std::string& old_bytes, const std::string& new_bytes) {
                std::ofstream(career, std::ios::binary) << old_bytes;
                std::ofstream(temporary_save, std::ios::binary) << new_bytes;
                set_markers(before);
                s.wr<4>(12, guest_path);
                s.wr<4>(16, 0x16);
                require(s.platform->quick_save_write_begin(s), "Career writer refused to start");
                s.wr<1>(2304, 4);  // cr0 not equal: the writer renames
                s.platform->quick_save_write_mode(s);
            };
            const auto end_save = [&](std::int32_t rename_result) {
                s.wr<4>(12, std::uint32_t(rename_result));
                s.platform->quick_save_write_renamed(s);
                set_markers(written);  // 0x1034de50..0x1034de88, before the epilogue
                s.wr<4>(12, 1);
                s.platform->quick_save_write_end(s);
                return std::int8_t(s.r<4>(12));
            };

            // Parameter-block path.
            begin_save("old career", "new career");
            require(delete_named("CM 01-02:games:Career.sav") == 0 && bytes_of(career) == "old career",
                    "The career writer's delete removed the old save before its replacement existed");
            require(rename_named("CM 01-02:games:Career.tmp", "Career.sav") == 0 && bytes_of(career) == "new career" &&
                    !fs::exists(temporary_save), "The career writer's rename did not replace the old save");
            require(end_save(0) == 1 && read_markers() == written, "A replaced career save was not reported as saved");

            // A replace that fails keeps the old save and reports the failure.
            // A read-only folder refuses it (not for root, which skips this).
            if (::geteuid() != 0) {
                begin_save("kept career", "unplaced career");
                require(delete_named("CM 01-02:games:Career.sav") == 0, "Held-back delete reported an error");
                struct Writable {
                    fs::path folder;
                    ~Writable() { std::error_code e; fs::permissions(folder, fs::perms::owner_all, fs::perm_options::replace, e); }
                } restore{games};
                fs::permissions(games, fs::perms::owner_read | fs::perms::owner_exec, fs::perm_options::replace);
                const auto refused = rename_named("CM 01-02:games:Career.tmp", "Career.sav");
                fs::permissions(games, fs::perms::owner_all, fs::perm_options::replace);
                require(refused == -54 && bytes_of(career) == "kept career" && bytes_of(temporary_save) == "unplaced career",
                        "A failed replace lost the old career save");
                require(end_save(refused) == 0 && read_markers() == before,
                        "A failed replace was reported as saved or left the save markers changed");
            }

            // FSRef path, the one the game takes (Gestalt 'fs  ' answers 0x1302).
            constexpr std::uint32_t old_ref = 0x7000a000, new_ref = 0x7000a100, units = 0x7000a200;
            const auto make_ref = [&](const std::string& mac_path, std::uint32_t ref) {
                string(s, name, mac_path);
                require(call(s, "CarbonLib::FSMakeFSSpec", {0, 0, name, spec}) == 0 &&
                        call(s, "CarbonLib::FSpMakeFSRef", {spec, ref}) == 0, "FSRef fixture");
            };
            begin_save("old career", "newer career");
            make_ref("CM 01-02:games:Career.sav", old_ref);
            make_ref("CM 01-02:games:Career.tmp", new_ref);
            require(call(s, "CarbonLib::FSDeleteObject", {old_ref}) == 0 && bytes_of(career) == "old career",
                    "The career writer's FSRef delete removed the old save before its replacement existed");
            const std::u16string leaf = u"Career.sav";
            for (std::size_t i = 0; i < leaf.size(); ++i) s.memory.write<2>(units + 2 * std::uint32_t(i), leaf[i]);
            require(call(s, "CarbonLib::FSRenameUnicode", {new_ref, std::uint32_t(leaf.size()), units, 0, 0}) == 0 &&
                    bytes_of(career) == "newer career" && !fs::exists(temporary_save),
                    "The career writer's FSRef rename did not replace the old save");
            require(end_save(0) == 1, "A replaced career save (FSRef) was not reported as saved");

            // Only the save itself is held back: another file goes at once, and
            // the save's own delete is still held after it.
            const auto other = games / "Other.tmp";
            begin_save("old career", "cased career");
            std::ofstream(other, std::ios::binary) << "other";
            require(delete_named("CM 01-02:games:Other.tmp") == 0 && !fs::exists(other),
                    "A delete of another file during the career writer was held back");
            fs::rename(career, games / "CAREER.SAV");
            // Both kinds of volume end with one file under the asked-for name.
            require(delete_named("CM 01-02:games:Career.sav") == 0 && bytes_of(games / "CAREER.SAV") == "old career",
                    "The save's delete was not held back after another file's delete");
            // The new file takes the name the game asked for, as delete-then-rename would.
            require(rename_named("CM 01-02:games:Career.tmp", "Career.sav") == 0 && end_save(0) == 1,
                    "Replacing a save whose name differs in case failed");
            std::vector<std::string> names;
            for (const auto& entry : fs::directory_iterator(games))
                if (entry.path().extension() == ".sav" || entry.path().extension() == ".SAV")
                    names.push_back(entry.path().filename().string());
            require(std::ranges::count(names, std::string("Career.sav")) == 1 &&
                    std::ranges::count(names, std::string("CAREER.SAV")) == 0 && bytes_of(career) == "cased career",
                    "The replaced save did not take the name the game asked for");

            // Outside the writer, a delete deletes at once.
            require(delete_named("CM 01-02:games:Career.sav") == 0 && !fs::exists(career),
                    "A delete outside the career writer was held back");
            s.wr<4>(8, previous_toc);
        }
        // The game ends a directory scan at its first error. A name MacRoman
        // cannot hold ("Wisła", sorted first) must not hide the saves after it.
        const auto listing = user / "Files" / "games" / "listing";
        fs::create_directory(listing);
        std::ofstream(listing / "Wis\xc5\x82\x61.sav") << "b";
        std::ofstream(listing / "a.sav") << "a";
        std::ofstream(listing / "z:z.sav") << "c";
        const auto listing_id = catalog_id("CM 01-02:games:listing");
        require(s.memory.read<2>(pb + 52) == 2, "Directory count includes a name the listing cannot return");
        std::vector<std::string> listed;
        for (unsigned index = 1; index <= 4; ++index) {
            s.memory.clear(pb, 108);
            s.memory.write<4>(pb + 18, name);
            s.memory.write<2>(pb + 22, 0xffff);
            s.memory.write<2>(pb + 28, index);
            s.memory.write<4>(pb + 48, listing_id);
            const auto result = call(s, "CarbonLib::PBGetCatInfoSync", {pb});
            if (result) { require(result == -43, "Directory scan ended with an error other than fnfErr"); break; }
            listed.push_back(string(s, name));
        }
        require(listed == std::vector<std::string>{"a.sav", "z/z.sav"},
                "A name MacRoman cannot hold hid or misnamed the entries after it");
        bool protected_rename = false;
        try { rename_named("CM 01-02:Data:players.dat", "moved.dat"); }
        catch (const std::runtime_error&) { protected_rename = true; }
        require(protected_rename && fs::exists(game / "Data" / "players.dat") &&
                fs::exists(user / "Files" / "Data" / "players.dat"), "Rename changed original or overlaid media");
        bool rejected = false;
        try { NativePlatform invalid(game, game / "Unwanted"); }
        catch (const std::runtime_error&) { rejected = true; }
        require(rejected && !fs::exists(game / "Unwanted"), "Invalid configuration modified game data");
        std::cout << "Native filesystem checks passed against actual files and directories\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
