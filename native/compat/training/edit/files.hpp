#pragma once
#include "record.hpp"
#include "human_manager_adapter.hpp"

namespace cm::aot::training::edit {
using policy::FileAction;

template <FileAction Action> struct SessionFile {
    static constexpr bool loading = Action == FileAction::load;
    Call& call;
    Session draft;
    Word path;

    bool transfer() const {
        auto& c = call.cpu;
        const auto choice = draft.selection(c);
        c.set({{0, Word(choice)}, {3, draft.plan(choice).address}});
        call.schedule(loading ? 0x103d64b0 : 0x103d66a0, loading ? 0x103cfd84 : 0x103cfe10);
        const auto result = std::int8_t(c.r(3));
        c.set(0, Word(result));
        call.record(Word(result));
        return result != 0;
    }
    void mark_selection_changed() const {
        auto& c = call.cpu;
        // A load can change the selected byte. The human manager cell
        // is resolved before publishing the flags, its value only after.
        const auto choice = draft.selection(c);
        c.set({{0, std::uint8_t(choice)}, {8, 1}});
        c.set(3, c.toc(human_cell));
        c.set({{4, path}, {0, Word(choice)}, {5, 0}, {7, draft.address + Word(choice)}, {6, 3}});
        c.put8(c.r(7) + Session::changed, 1);
        c.put8(draft.address + Session::unsaved, 1);
    }
    void remember_file() const {
        auto& c = call.cpu;
        if constexpr (!loading) {
            c.set(3, c.toc(human_cell));
            c.set({{4, path}, {5, 0}, {6, 3}});
        }
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_human_manager>(0x101476e0, loading ? 0x103cfdc4 : 0x103cfe38);
    }
};

template <FileAction Action> void file(State& s, SemanticDependencyDispatch* services) {
    constexpr bool loading = Action == FileAction::load;
    Call call(s, loading ? 0x103cfd50 : 0x103cfde0, services);
    auto& c = call.cpu;
    SessionFile<Action> operation{call, Session{c.r(3)}, c.r(4)};
    call.save<32>();
    call.spill(31);
    if constexpr (!loading) c.set(5, operation.draft.address);
    c.set(31, operation.path);
    if constexpr (loading) {
        call.spill(30);
        c.set(30, operation.draft.address);
    }
    call.push(0x40);
    const bool ok = policy::transfer<Action>(operation);
    call.restore<loading ? 30 : 31>(0x40, ok);
}
} // namespace cm::aot::training::edit
