namespace host {
using namespace actions;
namespace fs = std::filesystem;
struct Exit {};
struct Interrupted {};
struct Probe {
    bool restart, interrupt = false;
    const fs::path* destination = nullptr;
    Word exit = 0, writes = 0;
    bool call(State& s) {
        if (s.pc >= 0x102a54b0 && s.pc < 0x102a8398) return false;
        Cpu c(s);
        if (s.pc == 0x1076f7d0) {
            require(restart && !c.r(3), "Expected a clean restart");
            exit = c.lr();
            throw Exit{};
        }
        require(s.pc != 0x1076f880, "Reached the empty restart routine");
        if (s.pc == 0x1034ba30) {
            ++writes;
            if (!restart) {
                require(s.platform->quick_save_busy() && c.lr() == 0x102a5694 &&
                        c.r(3) == c.sp() + 0x133c && c.r(4) == 22, "Quick save writer boundary");
                std::string path;
                for (Word i = 0; i < 256 && c.u8(c.r(3) + i); ++i) path += char(c.u8(c.r(3) + i));
                require(path.starts_with("CM User Data:.cm-quicksave-") && path.ends_with(":save.sav"),
                        "Expected a temporary destination");
                if (interrupt) throw Interrupted{};
                if (destination) {
                    constexpr std::string_view prefix = "CM User Data:";
                    auto relative = path.substr(prefix.size());
                    std::replace(relative.begin(), relative.end(), ':', '/');
                    const auto staged = *destination / relative;
                    require(staged.parent_path().parent_path() == *destination && staged.filename() == "save.sav",
                            "Writer outside the test directory");
                    std::ofstream(staged, std::ios::binary) << "committed";
                    s.platform->quick_save_write_begin(s);
                    s.wr<1>(2304, 4);
                    s.platform->quick_save_write_mode(s);
                    c.set(3, 0);
                    s.platform->quick_save_write_renamed(s);
                    c.set(3, 1);
                    s.platform->quick_save_write_end(s);
                }
            }
        }
        const ReplySet values{.response = 0, .modal = Word(!restart), .written = 1};
        c.set(3, values(s, s.pc, 1));
        c.finish();
        return true;
    }
};
Probe* current;
bool probe(State& s) { return current->call(s); }
void execute(State& s, bool original) {
    Scope<bool(State&)> inspect(dispatch_probe, probe);
    if (original) {
        // Decline direct C++ callees in the generated pages, so the same
        // dispatcher probe sees both sets of dependencies.
        RoutineChecker decline([](Word) { return false; }, 0, 1);
        Scope<RoutineChecker> only(routine_checker, &decline);
        run_until(s, return_sentinel);
    } else action(s, nullptr);
}
void restart(bool original, bool save) {
    auto state = answers::question(save ? 62 : 61, save ? object : 2);
    Probe watch{true};
    Scope<Probe> active(current, &watch);
    try {
        execute(*state, original);
        require(false, "Missed restart");
    } catch (const Exit&) {
        require(watch.exit == (save ? 0x102a67b4 : 0x102a6a78) && watch.writes == Word(save),
                "Wrong restart path");
    }
}
struct Folder {
    fs::path path;
    Folder() {
        auto pattern = (fs::temp_directory_path() / "cm-menu-XXXXXX").string();
        require(mkdtemp(pattern.data()), "Create isolated quick save root");
        path = pattern;
    }
    Folder(const Folder&) = delete;
    ~Folder() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};
enum class Writer { interrupted, uncommitted, unavailable, idle, commit };
void quick(bool original, Writer outcome) {
    const bool interrupt = outcome == Writer::interrupted;
    const bool moved = outcome == Writer::unavailable;
    Folder root;
    const auto gameFolder = root.path / "Game", user = root.path / "User";
    const auto folder = moved ? user / "Sub" : user;
    const auto saved = folder / "Previous.sav";
    fs::create_directories(gameFolder / "Data");
    fs::create_directories(folder);
    std::ofstream(saved) << "untouched";
    auto s = setup();
    Cpu c(*s);
    s->memory.map(0x10980000, 0x2000);
    s->platform = std::make_shared<NativePlatform>(gameFolder, user);
    s->platform->note_temporary_directory("CM User Data:Temp:");
    unsigned alerts = 0;
    s->platform->set_quick_save_alert_observer([&](const auto&) { ++alerts; });
    c.put32(toc - 0x6434, flags + 7);
    c.put8(session, 2);
    c.put8(flags + 2, 1);
    c.put16(game + 10, 7);
    s->platform->quick_save_note_boundary(*s);
    const std::string path = moved ? "CM User Data:Sub:Previous.sav" : "CM User Data:Previous.sav";
    s->memory.copy_in(object, {path.c_str(), path.c_str() + path.size() + 1});
    c.set(3, object);
    s->platform->quick_save_load_begin(*s);
    c.set(3, 1);
    s->platform->quick_save_load_end(*s);
    if (outcome != Writer::idle)
        require(s->platform->quick_save_request(*s) && s->platform->quick_save_pending(*s), "Queue quick save");
    if (moved) fs::rename(folder, user / "Moved");
    c.set(3, 0);
    const bool commit = outcome == Writer::commit;
    Probe watch{false, interrupt, commit ? &folder : nullptr};
    Scope<Probe> active(current, &watch);
    // Compare the menu when no request is queued, when a save folder
    // moves before dispatch and when a writer finishes or aborts.
    try {
        execute(*s, original);
        require(!interrupt, "Writer escaped without an interruption");
        if (outcome == Writer::uncommitted) require(c.r(3) == Word(-4), "Unreported save must fail");
    } catch (const Interrupted&) {
        require(interrupt, "Unexpected quick save interruption");
    }
    if (moved) fs::rename(user / "Moved", folder);
    require(watch.writes == unsigned(commit || interrupt || outcome == Writer::uncommitted) &&
            alerts == unsigned(interrupt || moved) && !s->platform->quick_save_busy() &&
            s->platform->quick_save_available(), "Stale quick save");
    if (commit) require(s->platform->has_career_member(CareerRules::member_name), "Career rules member");
    std::string after;
    std::ifstream(saved) >> after;
    require(after == (commit ? "committed" : "untouched"), "Wrong quick save destination contents");
    for (const auto& file : fs::directory_iterator(folder))
        require(!file.path().filename().string().starts_with(".cm-quicksave-"), "Left a staging directory");
}
void debugging(bool original) {
    auto s = setup(0, 30020);
    Cpu c(*s);
    s->memory.map(screen + 0x129000, 0x1000);
    c.put16(screen + 0x129da6, 1);
    Probe watch{false};
    Scope<Probe> active(current, &watch);
    // A non-activating debug control is consumed before the menu frame.
    execute(*s, original);
    require(c.r(3) == Word(-11) && s->pc == return_sentinel && c.sp() == stack && !watch.writes,
            "Debugging control leaked into career commands");
}
void check() {
    for (bool original : {true, false}) {
        restart(original, false);
        restart(original, true);
        for (auto outcome : {Writer::idle, Writer::unavailable, Writer::interrupted, Writer::uncommitted, Writer::commit})
            quick(original, outcome);
    }
    initialize_native_debugging();
    debugging(true);
    debugging(false);
    bool seen = false;
    runCase(*sidebar::menu(1), buildSidebar, [&](State& s, Word target, unsigned index) {
        if (Cpu(s).lr() == 0x102a126c) {
            require(target == 0x107198c0 && Cpu(s).r(10) == 14, "Missing row for Mac debug commands");
            seen = true;
        }
        return sidebar::Responses{}(s, target, index);
    });
    require(seen, "Missed sidebar dimension call");
}
} // namespace host
