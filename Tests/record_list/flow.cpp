#include "session.hpp"

namespace cm::checks::lists {
namespace {
bool lookup(Session& session, Word id) {
    auto& s = *session.state;
    auto& c = session.cpu;
    constexpr Word container = fixture + 0x10, key = fixture + 0x510;
    c.put32(container + 8, list);
    c.put32(key, id);
    c.set({{3, container}, {4, key}});
    c.set_lr(return_sentinel);
    s.pc = 0x101b1620;
    s.budget = s.executed + 1000;
    const auto answers = native_list_search_index_answers();
    const auto saved = c.u32(list + 12);
    require(try_native_list_search(s) && native_list_search_index_answers() == answers + 1 &&
                c.u32(list + 12) == saved && s.pc == return_sentinel,
            "Expected indexed lookup with preserved cursor");
    return c.r(3) != 0;
}

void replacement(Session& session) {
    auto& c = session.cpu;
    auto& index = list_search_index(*session.state);
    session.run(empty);
    for (Word id : {13, 21, 34}) require(session.insert(list, id), "Seed record");
    const auto head = c.u32(list + 4);
    c.put32(list + 12, head);
    require(lookup(session, 21) && !lookup(session, 55), "Warm index");
    const auto before = index.built_at;
    const auto data = session.run(forward);
    require(c.u32(data + 8) == 13 && session.run(peek) == c.u32(c.u32(head + 8)) && before == index.mutations,
            "Read invalidated index");
    c.put32(value + 8, 21);
    require(session.run(remove_value, list, value) && session.insert(list, 55), "Change membership");
    require(c.u16(list) == 3 && c.u32(list + 4) == head && index.built_at == before && index.mutations != before,
            "Stale index still valid");
    // A header-only cache would still return the old key.
    require(index.first.contains(21) && !index.first.contains(55), "Missing stale-key negative control");
    require(!lookup(session, 21) && lookup(session, 55) && index.built_at == index.mutations, "Rebuilt index");
    const auto tail = c.u32(list + 8);
    c.put32(list + 12, tail);
    require(c.u32(session.run(backward) + 8) == 55 && c.u32(session.run(peek) + 8) == 34, "Reverse traversal");
    require(session.run(remove_node, list, c.u32(list + 12)) && c.u32(list + 12) == tail, "Unlink at cursor");
    session.run(clear);
    require(!lookup(session, 55) && session.heap.live.empty(), "Cleared index or owned objects");
}

void assignment(Session& session, bool fail, bool self) {
    auto& c = session.cpu;
    session.run(empty);
    session.run(empty, source);
    require(session.insert(list, 2), "Old destination");
    for (Word id : {3, 5, 8}) require(session.insert(source, id), "Copy input");
    if (fail) session.heap.fail_at = session.heap.nodes + 2;
    c.put32(source + 12, c.u32(source + 8));
    session.run(assign, list, self ? list : source);
    if (self) {
        require(!c.u16(list) && !c.u32(list + 4) && !c.u32(list + 12), "Self-assignment");
    } else {
        require(!c.u32(source + 12) && c.u16(list) == (fail ? 2 : 3), "Copy extent");
        const auto first = c.u32(list + 4);
        const auto data = c.u32(first);
        require(first != c.u32(source + 4) && data != c.u32(c.u32(source + 4)), "Shallow copy");
        c.put32(c.u32(c.u32(source + 4)) + 8, 35);
        c.put32(list + 12, first);
        for (Word id : {3, 5, 8})
            if (!(fail && id == 5)) require(c.u32(session.run(forward) + 8) == id, "Copy order or ownership");
        require(!session.run(forward), "Extra copied item");
    }
    session.run(teardown, source, 0);
    session.run(teardown, list, 0);
    require(session.heap.live.empty(), "Leaked node or payload");
}

void failed_buffer(bool mapped) {
    Session original(true, true), current(false);
    auto exercise = [mapped](Session& session) {
        auto& c = session.cpu;
        if (mapped) session.state->memory.map(0, 40);
        session.run(empty);
        c.put32(value, 0x10203040);
        session.heap.fail_payload = true;
        std::string fault;
        Word result = UINT32_MAX;
        try {
            result = session.run(append, list, value);
        } catch (const std::runtime_error& e) {
            fault = e.what();
        }
        require(session.heap.events.size() == 2 && session.heap.live.size() == 1, "Missing failed payload allocation");
        if (mapped) {
            require(fault.empty() && result == 0 && c.u32(0) == 0x10203040 && c.u16(list) == 1 &&
                        c.u32(list + 4) == Storage::start,
                    "Failed payload with mapped zero");
        } else {
            require(!fault.empty() && !c.u16(list) && !c.u32(list + 4), "Publication after failed payload copy");
        }
        return fault;
    };
    require(exercise(original) == exercise(current), "Null payload copy outcome");
    original.same(current, "Null payload with real constructor");
}

template <class Exercise> void paired(const char* name, Exercise exercise) {
    Session original(true, true), current(false);
    exercise(original);
    exercise(current);
    original.same(current, name);
    const auto& d = record_list_diagnostics(*current.state);
    require(d.returns == d.calls && d.calls == record_list_diagnostics(*original.state).original_calls,
            "Original or production call tree");
}
} // namespace
void check_limits();
void check_empty();
void check_fixture_copy();

void flows() {
    set_native_list_search_index(true);
    paired("Replacement", replacement);
    set_native_list_search_index(false);
    paired("Copy", [](Session& s) { assignment(s, false, false); });
    paired("Partial copy", [](Session& s) { assignment(s, true, false); });
    paired("Self-assignment", [](Session& s) { assignment(s, false, true); });
    std::cout << "Four paired list lifecycles with real node, copy, comparison and search owners\n";
    failed_buffer(false);
    failed_buffer(true);
    check_fixture_copy();
    check_empty();
    check_limits();
}
} // namespace cm::checks::lists

int main() try { cm::checks::lists::flows(); } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
