#pragma once

#include "aot_runtime.hpp"
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

namespace cm::aot::transcript {

// PBReadForkSync passes a pointer in r3. Matching that pointer does not
// establish where the bridge would write the data. Check each recorded
// transfer before committing it to the guest, even on a relaxed replay.
// See dispatch_fork_io, read_guest_fork and complete_fork_io.
class ForkRead {
    enum class Phase { completion, payload, count, result };
    Phase phase = Phase::completion;
    std::uint32_t block, buffer, requested, delivered = 0;

    void payload(std::uint32_t address, std::size_t size) {
        const auto next = std::uint64_t(buffer) + delivered;
        if (next != address)
            throw std::runtime_error("First divergence: PBReadForkSync destination " +
                                     hex_address(address) + " recorded, live buffer " + hex_address(buffer) +
                                     " at offset " + std::to_string(delivered));
        if (size > requested - delivered)
            throw std::runtime_error("First divergence: PBReadForkSync extent exceeds live request of " +
                                     std::to_string(requested) + " bytes");
        delivered += std::uint32_t(size);
    }

public:
    explicit ForkRead(const State& s) : block(s.r<4>(12)) {
        const Memory::ExactBounds checked(s.memory);
        buffer = s.memory.read<4>(block + 32);
        requested = s.memory.read<4>(block + 36);
        if (std::uint64_t(buffer) + requested > (UINT64_C(1) << 32))
            throw std::runtime_error("First divergence: PBReadForkSync extent crosses the guest address boundary");
    }

    void write(std::uint32_t address, std::span<const std::uint8_t> bytes) {
        if (phase == Phase::completion) {
            if (address != block + 12 || bytes.size() != 4 || read_be<4>(bytes.data()) != 0)
                throw std::runtime_error("First divergence: PBReadForkSync completion field");
            phase = Phase::payload;
            return;
        }
        if (phase == Phase::result)
            throw std::runtime_error("Unexpected PBReadForkSync write after result");
        if (phase == Phase::count) {
            if (address == block + 16 && bytes.size() == 2) {
                phase = Phase::result;
                return;
            }
            // A four-byte payload can itself alias the actual-count word.
            // Only a following ioResult makes that word the final count.
            payload(block + 40, 4);
            phase = Phase::payload;
        }
        if (address == block + 40 && bytes.size() == 4) {
            if (read_be<4>(bytes.data()) == delivered) {
                phase = Phase::count;
                return;
            }
            if (std::uint64_t(buffer) + delivered != address)
                throw std::runtime_error("First divergence: PBReadForkSync actual count");
        }
        payload(address, bytes.size());
    }
    void finish() const {
        if (phase != Phase::result)
            throw std::runtime_error("Incomplete PBReadForkSync count or result");
    }
};
} // namespace cm::aot::transcript
