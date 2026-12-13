#pragma once

#include <cerrno>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <type_traits>
#include <unistd.h>
#include <vector>

namespace cm::checks {

inline int child_exit(pid_t pid, const std::string& context) {
    int status = 0;
    while (::waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) throw std::runtime_error(context + ": cannot wait for child");
    if (WIFSIGNALED(status))
        throw std::runtime_error(context + ": child signal " + std::to_string(WTERMSIG(status)));
    if (!WIFEXITED(status)) throw std::runtime_error(context + ": abnormal child termination");
    return WEXITSTATUS(status);
}

// The child must finish the callback, even for an empty stream. In particular
// _exit(0) inside a guest runner cannot certify a prefix of the observations.
inline constexpr int observations_complete = 73;

template<class T>
std::vector<T> receive_observations(int fd, pid_t pid, const std::string& context) {
    static_assert(std::is_trivially_copyable_v<T>);
    std::vector<T> records;
    T record{};
    std::size_t done = 0;
    try {
        for (;;) {
            const auto n = ::read(fd, reinterpret_cast<char*>(&record) + done, sizeof record - done);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) throw std::runtime_error(context + ": cannot read child output");
            if (n == 0) break;
            done += std::size_t(n);
            if (done == sizeof record) {
                records.push_back(record);
                done = 0;
            }
        }
    } catch (...) {
        ::close(fd);
        child_exit(pid, context);
        throw;
    }
    ::close(fd);
    const auto status = child_exit(pid, context);
    if (status != observations_complete)
        throw std::runtime_error(context + ": premature child exit " + std::to_string(status));
    if (done) throw std::runtime_error(context + ": partial child record");
    return records;
}

template<class T, class Observe>
std::vector<T> collect_observations(const std::string& context, Observe observe) {
    int fds[2];
    if (::pipe(fds) != 0) throw std::runtime_error(context + ": pipe failed");
    std::cout.flush();
    std::cerr.flush();
    const auto pid = ::fork();
    if (pid < 0) {
        ::close(fds[0]);
        ::close(fds[1]);
        throw std::runtime_error(context + ": fork failed");
    }
    if (pid == 0) {
        ::close(fds[0]);
        try {
            observe([&](const T& record) {
                std::size_t done = 0;
                while (done < sizeof record) {
                    const auto n = ::write(fds[1], reinterpret_cast<const char*>(&record) + done, sizeof record - done);
                    if (n < 0 && errno == EINTR) continue;
                    if (n <= 0) _exit(2);
                    done += std::size_t(n);
                }
            });
        } catch (...) { _exit(3); }
        ::close(fds[1]);
        _exit(observations_complete);
    }
    ::close(fds[1]);
    return receive_observations<T>(fds[0], pid, context);
}

} // namespace cm::checks
