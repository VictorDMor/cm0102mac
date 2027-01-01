#include "menubar_adapter.hpp"
#include "code_fragment_adapter.hpp"
#include "match_replay.hpp"
#include "compat/replay/session_ui.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include <algorithm>
#include <iostream>

namespace cm::checks::menu_world {
using namespace isolated;
namespace owner = cm::aot::menubar;
using World = DeterministicWorld<owner::entries, menubar_diagnostics, RandomDraws::compare>;
using guest::Cpu;

// Build controls on the recorded canvas. Freeze the two time sources on
// all three runs. No events from the user's current desktop are needed.
struct Clock final : CodeFragmentBoundaryObserver {
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        const std::string_view method(name);
        if (method == "CarbonLib::GetDateTime") s.memory.write<4>(s.r<4>(12), 3'000'000'000u);
        else if (method == "CarbonLib::Microseconds") s.memory.write<8>(s.r<4>(12), 1'000'000'000u);
        else return false;
        s.pc = s.r<4>(4128);
        return true;
    }
};
struct Screen {
    Cpu c;
    const Word directory = c.toc(-0x7bb0), person = c.u32(directory + 4), page = c.u32(directory + 36);
    explicit Screen(State& s) : c(s) {}
    Word control(Word id) const { return page + 0xba864 + id * 380; }
    Word find(Word command) const {
        for (Word i = 0; i < c.u16(page + 0x129da6); ++i)
            if (c.u32(control(i) + 8) == command && !(c.u32(control(i) + 60) & 32)) return i;
        return ~0u;
    }
    void clear() {
        c.set({{3, page}, {4, 1}, {5, 0}});
        c.call(0x10719560, return_sentinel);
    }
};

void transcript(World& w, const Screen& scene, Word index) {
    auto& c = scene.c;
    const Word send = scene.find(1);
    require(send != ~0u, "Chat editor");
    for (Word n = 1; n <= 20; ++n) {
        const std::string text = "menu-" + std::to_string(100 + n);
        const Word sent = w.invoke_with(0x102aa850, {send}, {}, [&](State& s, auto call) {
            Clock clock;
            Scope<CodeFragmentBoundaryObserver> observe(s.code_fragment_observer, &clock);
            s.memory.copy_in(scene.control(send) + 120, {text.c_str(), text.c_str() + text.size() + 1});
            return call();
        });
        require(sent == Word(-11), "Send to the active group");
        for (Word i = 0; i < 16; ++i) {
            const Word count = c.u16(c.toc(-0x63e4) + 2 * i);
            const Word base = c.toc(-0x63e0) + i * 1976;
            require(count == std::min(n + 1, 19u) && c.u8(c.toc(-0x63b8) + i), "Chat size and alert");
            // The first row starts out as a system message. Once that
            // scrolls off, every slot must contain a visible user message.
            for (Word age = 0; age < std::min(n, count); ++age) {
                const Word row = base + (count - age - 1) * 104;
                const auto bytes = c.s.memory.copy_out(row, 102);
                const auto end = std::find(bytes.begin(), bytes.end(), 0);
                require(end != bytes.end() && c.u16(row + 102) == index, "Chat terminator and author");
                const std::string_view visible(reinterpret_cast<const char*>(bytes.data()), end - bytes.begin());
                require(visible.contains("menu-" + std::to_string(100 + n - age)), "Chat order");
            }
        }
    }
}
void menus(State& initial) {
    Screen start(initial);
    const Word index = start.c.u32(start.person) - start.c.u32(start.c.toc(-0x7be4)) + 16;
    require(index < 16 && start.page, "Expected a human manager and a screen");
    const Word session = start.c.toc(-0x5158) + index * 252;
    start.c.put16(start.directory + 0x25819e, 0);
    start.c.put8(start.c.toc(-0x63dc), 0);
    start.c.put8(world_scratch + 512, 0);
    start.c.put8(world_scratch + 513, 1);
    World w(initial);
    Screen scene(w.state());
    auto& c = scene.c;
    const auto run = [&](Word entry, std::initializer_list<Word> args, bool clear = false) {
        return w.invoke_with(entry, args, {}, [&](State& s, auto call) {
            Clock clock;
            Scope<CodeFragmentBoundaryObserver> observe(s.code_fragment_observer, &clock);
            if (clear) Screen(s).clear();
            return call();
        });
    };
    require(w.invoke(0x102aa3d0, {0}) == session && w.invoke(0x102aa3d0, {scene.person}) == session, "Active session");
    require(w.invoke(0x102aad50, {world_scratch}) == world_scratch && c.i16(world_scratch + 218) == -1,
            "New session");
    w.invoke(0x102aad10, {world_scratch, 0});
    w.invoke(0x102aac10, {world_scratch + 512, world_scratch + 513});
    run(0x102a1070, {1, 0}, true);
    require(c.u8(session) == 1 && scene.find(-2) != ~0u && scene.find(-3) != ~0u, "History arrows");
    // The league recording starts between screens. Use the actual
    // history owner to install the two chat callbacks before querying it.
    run(0x102aa430, {});
    const Word history = c.u32(scene.directory + 16);
    require(history && c.u32(c.u32(history)) == 0x102aa490 && c.u32(c.u32(history + 8)) == 0x102aa850,
            "Chat callback descriptors");
    run(0x102a1070, {2, 0}, true);
    require(c.u8(session) == 2 && scene.find(0x3fc) != ~0u, "Career options");
    require(scene.find(30020) == ~0u && scene.find(30026) == ~0u, "Unexpected host controls");
    w.invoke_with(0x102a1070, {2, 0}, {}, [&](State& s, auto call) {
        Clock clock;
        Scope<CodeFragmentBoundaryObserver> observe(s.code_fragment_observer, &clock);
        replay_session_ui(s).legacy = true;
        Screen(s).clear();
        const auto result = call();
        replay_session_ui(s).legacy = false;
        return result;
    });
    require(scene.find(30020) != ~0u && scene.find(30026) != ~0u, "Missing debugging options");
    w.compare("Career sidebar");
    run(0x102a54b0, {-1u});
    run(0x102a83a0, {-1u});
    run(0x102aa490, {}, true);
    transcript(w, scene, index);
    w.invoke(0x102aace0, {});
    w.compare("Menu bar");
    std::cout << w.checked_calls() << " calls through all menu entries\n";
    w.check_corruption(c.toc(-0x63e0) + 104);
}
} // namespace cm::checks::menu_world

int main(int argc, char** argv) try {
    using namespace cm::checks;
    using namespace cm::checks::menu_world;
    require(argc == 2, "Expected a recorded week");
    auto s = std::make_unique<State>();
    load_match_snapshot(*s, argv[1]);
    map_world_scratch(*s, world_scratch, 0x1000);
    Cpu c(*s);
    c.set(2, toc);
    c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
    menus(*s);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
