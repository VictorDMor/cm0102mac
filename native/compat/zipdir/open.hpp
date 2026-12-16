#pragma once
#include "alerts.hpp"
#include "member.hpp"

namespace cm::aot::zipdir {

class MemberOpen {
    Call& call;
    guest::Cpu& c;
    const Word path, name;
    const std::uint8_t mode, kind, version;
    Word pool;
    Member file{};

    Word release(Word back) {
        c.set(3, file.base);
        call.storage<0x107735a0>(back);
        return 0;
    }

    Word reject(Word close_back) {
        c.set(3, c.u32(file.base));
        call.close(close_back);
        c.set({{0, 0}, {3, file.base}});
        c.put32(file.base, 0);
        return release(close_back + 0x10);
    }

    bool open_stream() {
        // Only mode 1 attempts to update or create a file. The later
        // selection treats every nonzero mode as a request to append.
        const bool update = mode == 1;
        c.set({{3, path}, {4, pool + (update ? 0x1eu : 0x26u)}});
        call.external(0x10739de0, update ? 0x10747698 : 0x1074770c);
        c.compare_logical(0, c.r(3), 0);
        c.put32(file.base, c.r(3));
        if (c.r(3)) {
            c.set(4, c.u32(file.base));
            c.set(3, file.base + Member::directory);
            call.archive(0x10748ab0, update ? 0x107476fc : 0x10747734);
            return true;
        }
        if (!update) return false;

        c.set({{3, path}, {4, pool + 0x22}});
        call.external(0x10739de0, 0x107476b0);
        c.put32(file.base, c.r(3));
        c.set(0, c.u32(file.base));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return false;
        c.put8(file.base + Member::format, version);
        c.set({{0, 0}, {3, file.base + Member::directory}});
        c.put8(file.base + Member::kind, kind);
        c.put32(file.base + Member::members, 0);
        c.set(4, c.u32(file.base));
        call.archive(0x10748b80, 0x107476ec);
        return true;
    }

    Word name_error() {
        c.set({{3, c.r(30)}, {5, name}, {4, pool + (mode ? 0x44u : 0x29u)}});
        format(call, mode ? 0x10747834 : 0x107477fc);
        return reject(mode ? 0x1074783c : 0x10747804);
    }

    void select(Word index) {
        c.set(0, index * rules::entry_size);
        c.put32(file.base + Member::index, index);
        c.set(5, 0);
        c.set(3, c.u32(file.base));
        c.set(4, file.base + index * rules::entry_size);
        c.set(4, c.u32(file.entry(index)));
        call.position<0x10777f10>(0x107477e8);
    }

    void append(Word index) {
        c.set({{0, index + 1}, {4, name}});
        c.put32(file.base + Member::members, index + 1);
        c.put32(file.base + Member::index, index);
        c.set(0, c.u32(file.base + Member::index));
        c.set(3, file.entry(c.r(0)) + Directory::name);
        call.string<0x1077dbf0>(0x107478a4);
        c.set(3, c.u32(file.base));
        c.set({{4, 0}, {5, 2}});
        call.position<0x10777f10>(0x107478b4);
        c.set(3, c.u32(file.base));
        call.position<0x10777cc0>(0x107478bc);
        // Save the stream offset and zero the size through separately
        // loaded indices. An observed offset write may change the index.
        const auto offset_slot = c.u32(file.base + Member::index);
        c.set({{4, 0}, {0, offset_slot * rules::entry_size}, {5, file.base + offset_slot * rules::entry_size}});
        c.put32(file.entry(offset_slot), c.r(3));
        const auto size_slot = c.u32(file.base + Member::index);
        c.set({{0, size_slot * rules::entry_size}, {3, file.base + size_slot * rules::entry_size}});
        c.put32(file.entry(size_slot) + Directory::length, 0);
    }

public:
    explicit MemberOpen(Call& call)
        : call(call), c(call.cpu), path(c.r(3)), name(c.r(4)), mode(c.r(5)), kind(c.r(6)), version(c.r(7)) {
        call.writer(0x107475b4);
        call.save<22>();
        c.set(30, c.toc(slot::file_error));
        c.set(23, c.r(6));
        c.set(25, c.toc(slot::messages));
        c.set(22, path);
        pool = c.toc(slot::strings);
        c.set({{31, pool}, {26, name}, {27, c.r(5)}, {24, c.r(7)}, {29, 0}});
        call.save_link();
        c.set(0, kind);
        c.compare_logical(0, kind, rules::invalid_kind);
        call.allocate_frame(0x90);
    }

    Word count(Word index) {
        c.set({{24, index}, {25, index * rules::entry_size}});
        c.set(0, c.u32(file.base + Member::members));
        c.compare(0, std::int32_t(index), std::int32_t(c.r(0)));
        return c.r(0);
    }
    bool same_name(Word index) {
        c.set({{3, file.entry(index) + Directory::name}, {4, name}});
        call.string<0x1077dc90>(0x10747788);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return !c.r(3);
    }

    Word run() {
        if (kind == rules::invalid_kind) return 0;
        c.set(3, Member::bytes);
        call.storage<0x10773520>(0x10747604);
        file.base = c.r(3);
        c.set(28, file.base);
        call.record(file.base);
        if (!file.base) return failed_allocation(call, pool, c.r(25), {0x52, 0x10747624}, 0);

        c.set({{3, file.base + 0xa0000}, {4, 0}});
        c.put32(file.base + Member::available, 0);
        c.set(0, mode);
        c.compare_logical(0, mode, 1);
        c.put32(file.base + Member::buffered, 0);
        c.put32(file.base + Member::cursor, 0);
        c.put8(file.base + Member::mode, mode);
        if (!open_stream()) return release(mode == 1 ? 0x107476c8 : 0x10747720);

        // Only the live version matters here. Neither a short header
        // transfer nor a kind mismatch alone rejects an existing file.
        if (!valid_format(c, file.base + Member::directory)) return reject(0x10747750);
        const auto match = rules::locate(*this);
        c.set({{29, match.found}, {3, 0}, {0, mode}});
        call.record(mode);
        c.put32(file.base + Member::count, 0);
        c.put32(file.base + Member::used, 0);
        c.set(0, match.found);
        call.record(match.found);
        if (!mode) {
            if (!match.found) return name_error();
            select(match.index);
        } else {
            if (match.found) return name_error();
            const auto n = c.u32(file.base + Member::members);
            c.set(3, n);
            c.compare(0, std::int32_t(n), rules::capacity - 1);
            if (!rules::can_append(n)) return reject(0x10747868);
            append(n);
        }
        c.set({{0, 0}, {3, file.base}});
        c.put32(file.base + Member::position, 0);
        return file.base;
    }
};

inline void open_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x107475b0, services);
    MemberOpen open(call);
    call.finish<22>(0x90, open.run());
}
} // namespace cm::aot::zipdir
