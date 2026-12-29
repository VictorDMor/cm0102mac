#pragma once
#include "file_path_adapter.hpp"
#include "isolated_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::checks::isolated {
using guest::Cpu;
// Use an in-memory archive at the platform boundary. No owned calls
// are intercepted. The two dispatchers must serialize the same bytes.
template<Word path>
struct ArchiveStream final : FilePathBoundaryObserver {
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) != "CarbonLib::FSMakeFSSpec") return false;
        Cpu c(s);
        c.set(3, 0);
        c.finish();
        return true;
    }
    std::vector<std::uint8_t> bytes;
    std::size_t offset = 0;
    bool opened = false;
    bool missing = false;
    static inline thread_local ArchiveStream* active;
    static bool handle(State& s) {
        auto& io = *active;
        Cpu c(s);
        switch (s.pc) {
        case 0x10746280: c.set(3, path); break;
        case 0x10739de0:
            require(!io.opened, "Already open");
            if (io.missing) {
                io.missing = false;
                c.set(3, 0);
                break;
            }
            io.opened = true;
            io.offset = 0;
            c.set(3, path);
            break;
        case 0x10775fe0:
        case 0x10776360: {
            require(io.opened && c.r(6) == path, "Archive handle");
            const auto count = c.r(4) * c.r(5);
            for (Word i = 0; i < count; ++i) {
                if (s.pc == 0x10775fe0) c.put8(c.r(3) + i, io.bytes.at(io.offset++));
                else io.bytes.push_back(c.u8(c.r(3) + i));
            }
            c.set(3, c.r(5));
            break;
        }
        case 0x107766f0:
            require(io.opened && c.r(3) == path, "Archive close");
            io.opened = false;
            c.set(3, 0);
            break;
        default: return false;
        }
        c.finish();
        return true;
    }
};

} // namespace cm::checks::isolated
