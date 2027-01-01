#pragma once
#include <functional>
#include "audio_bridge.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "presentation.hpp"

namespace cm::aot {
struct State;
class DatabaseSeasons;
class CareerRules;
namespace holiday_digest { class Store; }
// Isolated worlds return empty input polls. Independent debugger worlds also
// keep their QuickDraw windows offscreen so they can coexist during a reset.
enum class EventMode { interactive, isolated, offscreen };
class NativePlatform {
public:
    NativePlatform(std::filesystem::path game_directory, std::filesystem::path writable_directory, AudioMode audio = AudioMode::device);
    NativePlatform(std::filesystem::path game_directory, std::filesystem::path writable_directory, AudioMode audio, EventMode events);
    ~NativePlatform();
    NativePlatform(const NativePlatform&) = delete;
    NativePlatform& operator=(const NativePlatform&) = delete;
    bool dispatch(State& state, std::string_view import);
    const std::filesystem::path& game_directory() const;
    const std::filesystem::path& writable_directory() const;
    DatabaseSeasons& database_seasons();
    // The running career's own rules (the save member native_rules.tmp).
    CareerRules& career_rules();
    holiday_digest::Store& holiday_digests();
    void notify_holiday_return();
    // A short-lived message (about 1.5 s) beside the squad's God Mode button; `text` is in the game's single-byte
    // encoding. Nothing outside an interactive session.
    void show_squad_message(std::string_view text);
    // The guest's resolved temporary folder, where the original save code
    // collects and restores `*.tmp` members.
    void note_temporary_directory(std::string guest_directory);
    void inspect_database_season_names();
    // True between the saved-career loader's entry and its single exit.
    bool career_loading() const;
    bool has_career_member(std::string_view name) const;
    // Read-only access to the live staff history, including events since the last save.
    std::optional<std::filesystem::path> staff_history_file() const;
    // A career has been started or loaded in this session (a New Game that
    // was abandoned on its setup screens counts until the next one).
    bool career_present() const;
    // The Game Settings choice for the career in memory.
    void edit_career_historical_rules(bool on);
    // The custom database (competition_overrides.hpp) every new career starts
    // with, from here on; none clears the choice. Call it on the game worker
    // (the thread running the guest), between guest calls, like every other
    // member. It reads and checks the file now and changes no career: the
    // entries are copied into a new career's rules at the New Game entry
    // (career_load_reset, 0x10345bb0, where the world is about to be built,
    // after the setup screens indexed the database), if the database the
    // setup indexed is a recognised release whose edition is the file's base
    // and the member stays within its limit (else a log line and the career
    // starts without them). So a change during a New Game's setup screens is
    // the one that new career uses; a change after that entry affects only
    // later New Games. A loaded career uses only what its save carries.
    // Returns "" or why the file was not taken (then none is chosen).
    // When the platform starts, CM_CUSTOM_DATABASE=<path> chooses one, else the competition editor's last choice
    // (competition_editor_screen.hpp), which calls this for its later choices, on the game worker.
    std::string select_custom_database(const std::optional<std::filesystem::path>& file);
    // The apply points offer a competition about to be set up without entries (competition_defaults.hpp). Recorded
    // only for a career started in this session on a recognised release, with no `set` rule and no test preset.
    void record_competition_defaults(const State&, std::uint32_t object, bool league, std::int32_t id, std::int32_t stage);
    // Where those records are: one file per edition.
    std::filesystem::path competition_defaults_directory() const;
    // The chosen custom database's name, if one is chosen.
    std::optional<std::string> custom_database_name() const;
    // The loader is about to replace the tables of the running world.
    void career_database_replaced();
    // The loader's second pass extracted the save's `*.tmp` members into the
    // temporary folder (0x10346ee4, result in r3).
    void career_members_extracted(State&);
    void career_load_reset();
    std::vector<std::filesystem::path> save_window_images(const std::filesystem::path& directory) const;
    std::vector<float> render_audio_offline(std::uint32_t frames);
    void observe_drawing(State&, std::uint32_t pc);
    GuiCanvas gui_canvas_size() const;
    // The host file a guest path (MacRoman, "Volume:folder:name") names, for read-only host inspection; nothing when it names none.
    std::optional<std::filesystem::path> guest_file_path(std::string_view macroman_path) const;
    // A host file name (UTF-8) as the game names it (MacRoman, ':' for '/'); none when it has no MacRoman form.
    std::optional<std::string> guest_name(std::string_view host_name) const;
    // Consumed by the local screen manager, never by an AppKit callback.
    bool request_adaptive_screen(std::uint32_t builder);
    void apply_adaptive_screen(State&, std::uint32_t display);
    bool resize_gui_canvas(State&, GuiCanvas);
    void quick_save_load_begin(State&);
    void quick_save_load_end(State&);
    // The career's save: the original path bytes of its last successful load or save (interactive sessions; empty
    // before either). The Save browser proposes its name.
    std::optional<std::string> career_save_path() const;
    // The new-world setup (0x10343630, after the new-game screens): the new career has no save yet, so neither quick
    // save nor the Save browser's proposed name points at the previous career's file.
    void career_started();
    bool quick_save_write_begin(State&);
    void quick_save_write_mode(State&);
    void quick_save_write_renamed(State&);
    void quick_save_write_end(State&);
    bool quick_save_busy() const;
    bool quick_save_available() const;
    bool quick_save_request(State&);
    void quick_save_note_boundary(const State&);
    bool quick_save_pending(State&);
    bool quick_save_prepare_path(State&);
    bool quick_save_call_dispatcher_writer(State&);
    // The caller owns a writable 256-byte guest buffer until the writer ends.
    bool quick_save_prepare_path_at(State&, std::uint32_t buffer, bool quiet_progress = false);
    bool quick_save_quiet_progress() const;
    void quick_save_at_screen_boundary(State&);
    // Receives the messages quick save would otherwise show in an alert.
    void set_quick_save_alert_observer(std::function<void(const std::string&)>);
private:
    void quick_save_abandon() noexcept;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
