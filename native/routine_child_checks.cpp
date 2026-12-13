// Exercise real fork/pipe/wait outcomes without a game snapshot.
#include "routine_check.hpp"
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
