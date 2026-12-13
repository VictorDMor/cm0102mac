// Exercise real fork/pipe/wait outcomes without a game snapshot.
#include "routine_check.hpp"
#include "../Tests/support/production_routes.hpp"
#include "match_eng_checks.hpp"
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <unistd.h>

namespace {
using namespace cm::aot;
void finish(State&, std::uint32_t) {}
void early_exit(State&, std::uint32_t) { _exit(0); }
void writer_failure(State&, std::uint32_t) { _exit(4); }
void terminate(State&, std::uint32_t) { std::raise(SIGKILL); }
void timeout(State&, std::uint32_t) { std::raise(SIGALRM); }
void late_failure(State&, std::uint32_t) { routine_child_exit = [] { _exit(7); }; }

void reject_stream(auto run, std::string_view expected) {
    try { run(); }
    catch (const std::runtime_error& e) {
        if (std::string_view(e.what()).find(expected) != std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Accepted incomplete observations");
}

void observation_streams() {
    using namespace cm::checks;
    const auto collect = [](auto observe) { return collect_observations<unsigned>("probe", observe); };
    if (!collect([](auto) {}).empty()) throw std::runtime_error("Expected empty observations");
    if (collect([](auto send) { send(27); send(31); }) != std::vector<unsigned>{27, 31})
        throw std::runtime_error("Lost observation or order");
    reject_stream([&] { collect([](auto) { _exit(0); }); }, "premature child exit 0");
    reject_stream([&] { collect([](auto send) { send(3); _exit(7); }); }, "premature child exit 7");
    reject_stream([&] { collect([](auto send) { send(4); std::raise(SIGKILL); }); }, "child signal");
    reject_stream([&] { collect([](auto) { std::raise(SIGALRM); }); }, "child signal");
    reject_stream([&] { collect([](auto) { throw std::runtime_error("writer"); }); }, "premature child exit 3");
    reject_stream([] {
        int fds[2];
        if (::pipe(fds)) throw std::runtime_error("pipe failed");
        const auto pid = ::fork();
        if (pid < 0) {
            ::close(fds[0]);
            ::close(fds[1]);
            throw std::runtime_error("fork failed");
        }
        if (pid == 0) {
            ::close(fds[0]);
            if (::write(fds[1], "x", 1) != 1) _exit(2);
            _exit(observations_complete);
        }
        ::close(fds[1]);
        receive_observations<unsigned>(fds[0], pid, "partial");
    }, "partial child record");
}

void route_faults() {
    using namespace cm::checks;
    const auto select = [](std::string_view text) {
        std::set<std::uint32_t> chosen;
        select_entries(chosen, text, "test", [](std::uint32_t entry) { return entry == 1 || entry == 0xab; });
        return chosen;
    };
    if (select("0x1,AB,0Xab") != std::set<std::uint32_t>{1, 0xab}) throw std::runtime_error("Bad entry selection");
    for (const auto text : {"", "1,", "1,,ab", "0x"}) reject_stream([&] { select(text); }, "Empty --only");
    for (const auto text : {"1,2", "1x", "-1", "100000001"}) reject_stream([&] { select(text); }, "Unknown test entry");

    State state;
    bool declining = false;
    // No mapped stack. An unmapped LR save must fail before a route can
    // be credited, even when testing the original with no budget.
    match_eng_checks::Case item{};
    item.entry = 0x101e4130;
    item.label = "unmapped caller frame";
    for (const auto original : {false, true})
        reject_stream([&] { probe_route(state, declining, original, item); }, "premature child exit 3");
    const std::uint32_t entries[] = {item.entry};
    const std::vector<match_eng_checks::Case> empty;
    reject_stream([&] { check_routes(state, declining, entries, {}, empty); }, "Missing route fixture");
    reject_stream([&] { check_routes(state, declining, entries, {0x1234}, empty); }, "Incomplete production route selection");
}

void expect_failure(State& state, RoutineRunner original, RoutineRunner rewrite, std::string_view expected) {
    try {
        compare_routine_call(state, 0x1234, original, rewrite, 0);
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).find(expected) != std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Accepted an incomplete comparison");
}
}

int main() {
    try {
        observation_streams();
        route_faults();
        State state;
        for (bool custom : {false, true}) {
            routine_check_record_ended = custom;
            expect_failure(state, finish, early_exit, "rewrite: Routine check failed");
            expect_failure(state, writer_failure, finish, "original: Routine check failed");
            expect_failure(state, finish, terminate, "rewrite: Routine check failed");
            expect_failure(state, terminate, terminate, "original: Routine check failed");
            expect_failure(state, finish, late_failure, "exit 7");
            expect_failure(state, timeout, terminate, "rewrite: Routine check failed");
            expect_failure(state, finish, timeout, custom ? "Routine check child ended" : "Only the rewrite timed out");
            if (routine_check_ended_sides != 2) throw std::runtime_error("Lost rewrite alarm");
            expect_failure(state, timeout, finish, custom ? "Routine check child ended" : "Only the original timed out");
            if (routine_check_ended_sides != 1) throw std::runtime_error("Lost original alarm");
            expect_failure(state, timeout, timeout, "Routine check child ended");
            if (routine_check_ended_sides != 3) throw std::runtime_error("Lost paired alarms");
            if (!compare_routine_call(state, 0x1234, finish, finish, 0).empty() || routine_check_ended_sides)
                throw std::runtime_error("Clean comparison failed after alarm");
            if (compare_routine_call(state, 0x1234, finish, finish, 0, true).empty())
                throw std::runtime_error("Missed corrupted result");
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
