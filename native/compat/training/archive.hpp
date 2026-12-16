#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "zipdir_adapter.hpp"
#include "engine/training/archive.hpp"

namespace cm::aot::training::detail {
namespace archive = rules::archive;

static_assert(archive::schedules.bytes() == Manager::assignments);
static_assert(archive::coaches.bytes() == Manager::week - Manager::records);
static_assert(archive::rows(1).stride == Manager::assignment_size);

template <bool Loading> class TrainingFile {
    Call& call;
    guest::Cpu& c;
    Manager manager;
    Word stream, handle;
    static constexpr unsigned running = Loading ? 29 : 31, messages = Loading ? 30 : 29, pool = Loading ? 31 : 30;
    static constexpr Word service = Loading ? 0x10747a80 : 0x10747cc0;

    bool allocate(Word count, Word field, Word back) {
        auto& s = c.s;
        c.set(3, archive::rows(count).bytes());
        call.service<0x10775130, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
        const auto cell = manager.address + field;
        c.put32(cell, c.r(3));
        c.set(3, c.u32(cell));
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }

    // Count cells may be rewritten by the transfer. Compare against
    // the post-call value, not a snapshot from the allocation.
    bool variable(Word count_cell, Word back, bool first_write = false) {
        c.set(5, c.u32(count_cell));
        c.set(4, archive::rows(c.r(5)).stride);
        if (!first_write) c.set(6, c.u32(handle));
        call.owned<try_modern_zipdir>(service, back);
        c.set(0, c.u32(count_cell));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(3)));
        return c.r(0) == c.r(3);
    }

public:
    static constexpr Word frame = Loading ? 0x1f0 : 0x1a0;
    explicit TrainingFile(Call& call)
        : call(call), c(call.cpu), manager{c.r(3)}, stream(c.r(4)), handle(c.sp() - frame + 0x38) {
        call.save<27>();
        c.compare_logical(0, stream, 0);
        c.set(28, c.toc(slot::player_count));
        c.set(running, c.toc(slot::running));
        c.set(27, manager.address);
        c.set(messages, c.toc(slot::messages));
        c.set(pool, c.toc(slot::literals));
        call.push(frame);
    }

    bool present() const { return stream != 0; }
    bool open() {
        c.set({{3, stream}, {4, c.r(pool) + 0x5f}, {5, !Loading}, {6, 0x16}, {7, 4}});
        call.owned<try_modern_zipdir>(0x107475b0, Loading ? 0x103d012c : 0x103d05fc);
        if constexpr (Loading)
            c.compare_logical(0, c.r(3), 0);
        else {
            c.set(6, c.r(3));
            call.record(c.r(6));
        }
        c.put32(handle, c.r(3));
        return c.r(3) != 0;
    }
    bool allocate_players() {
        c.set(0, c.u32(c.r(28)));
        return allocate(c.r(0), Manager::assignments, 0x103d019c);
    }
    bool assignments() {
        if constexpr (!Loading) {
            c.set(3, manager.assignment_table(c));
            c.set(4, Manager::assignment_size);
        }
        return variable(c.r(28), Loading ? 0x103d0214 : 0x103d0670, !Loading);
    }
    bool fixed(archive::Section section, archive::Block block) {
        using enum archive::Section;
        Word offset, back;
        switch (section) {
        case week:
            offset = Manager::week;
            back = Loading ? 0x103d028c : 0x103d06e8;
            break;
        case schedules:
            offset = 0;
            back = Loading ? 0x103d0300 : 0x103d075c;
            break;
        case capacity:
            offset = Manager::capacity;
            back = Loading ? 0x103d0374 : 0x103d07d0;
            break;
        case coaches:
            offset = Manager::records;
            back = Loading ? 0x103d04e0 : 0x103d08c4;
            break;
        default:
            throw std::logic_error("Variable training block in fixed transfer");
        }
        c.set(6, c.u32(handle));
        c.set({{3, manager.address + offset}, {4, block.stride}, {5, block.count}});
        call.owned<try_modern_zipdir>(service, back);
        c.compare(0, std::int32_t(c.r(3)), block.count);
        return c.r(3) == block.count;
    }
    void restore_usage() {
        c.set(0, c.u32(manager.address + Manager::capacity));
        c.put32(manager.address + Manager::used, c.r(0));
    }
    Word capacity() {
        c.set(0, c.u32(manager.address + Manager::capacity));
        c.compare(0, std::int32_t(c.r(0)), 0);
        return c.r(0);
    }
    bool allocate_positions() { return allocate(c.r(0), Manager::positions, 0x103d03f0); }
    bool has_table() {
        c.set(3, c.u32(manager.address + Manager::positions));
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
    bool positions() { return variable(manager.address + Manager::capacity, Loading ? 0x103d0468 : 0x103d084c); }
    void close() {
        c.set(3, handle);
        call.owned<try_modern_zipdir>(0x10747900, Loading ? 0x103d0548 : 0x103d092c);
    }
    bool fail(archive::Error error) {
        constexpr Word lines[]{0x7f, 0x87, 0x8f, 0x96, 0x9d, 0xa4, 0xab, 0xb9, 0xc0, 0xc8};
        constexpr Word read_sites[]{0xd4, 0x150, 0x1c4, 0x238, 0x2ac, 0x320, 0x394, 0x418, 0x48c, 0x500};
        constexpr Word write_lines[]{0xe2, 0xea, 0, 0xf1, 0xf8, 0xff, 0x106, 0, 0x110, 0x118};
        constexpr Word write_sites[]{0x5a4, 0x620, 0, 0x694, 0x708, 0x77c, 0x7f0, 0, 0x870, 0x8e4};
        const Word index = Word(error);
        const auto position = Loading ? index : index - (index > 2) - (index > 7);
        call.report(c.r(pool), c.r(messages),
                    {Loading ? lines[index] : write_lines[index], (Loading ? 0x1ac : 0x15c) - 0x20 * position,
                     (Loading ? 0x84 : 0x74) - 8 * position,
                     0x103d0000u + (Loading ? read_sites[index] : write_sites[index])});
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(running), 0);
        return false;
    }
};
} // namespace cm::aot::training::detail

namespace cm::aot::training {
template <bool Loading> void transfer(State& s, SemanticDependencyDispatch* services) {
    Call call(s, Loading ? 0x103d0090 : 0x103d0560, services);
    detail::TrainingFile<Loading> file(call);
    call.finish<27>(file.frame, rules::archive::transfer<Loading>(file));
}
} // namespace cm::aot::training
