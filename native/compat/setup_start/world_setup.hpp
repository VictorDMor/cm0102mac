#pragma once
#include "quick_start.hpp"
#include "world_objects.hpp"
#include "allocator_adapter.hpp"

namespace cm::aot::setup_start {
// The new career and archive paths use different frames and progress
// sequences. They share these media, allocation and publication contracts.
struct WorldSetup : Configuration {
    using Configuration::Configuration;
    void interleaveName(Word a, Word b, Word name, unsigned left, unsigned right, unsigned out) {
        while (flag(c.u8(c.r(left)))) {
            const auto x = c.u8(c.r(left));
            keep(left, c.r(left) + 1);
            const auto y = c.u8(c.r(right));
            keep(right, c.r(right) + 1);
            c.put8(c.r(out), x);
            c.put8(c.r(out) + 1, y);
            keep(out, c.r(out) + 2);
        }
        const auto size = keep(7, c.u8(a));
        c.put8(name, size + c.u8(b));
    }
    bool mediaReady(Word name, Word resultBuffer, unsigned saved, Word back) {
        const auto result = invoke<0x1077fee0>(back, {0, 0, name, resultBuffer});
        c.set(2, c.u32(at(0x14)));
        record(Word(std::int16_t(result)));
        if (!std::int16_t(result)) keep(saved, 1);
        c.compare(0, c.r(saved), 0);
        return c.r(saved) != 0;
    }
    template <Word Entry> Word heap(Word back, Word arg) {
        auto& s = c.s;
        c.set(3, arg);
        service<Entry, try_modern_allocator, allocator_entries>(back, s.allocator_original, s.allocator_entry_original,
                                                                s.allocator_original_resume, s.allocator_observer);
        return c.r(3);
    }
    Word storage(Word bytes, Word back, unsigned saved) {
        auto& s = c.s;
        c.set(3, bytes);
        service<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        const auto block = keep(saved, c.r(3));
        record(block);
        return block;
    }
    void constructorArguments(objects::Input input, Word archive, Word capacity) {
        using objects::Input;
        switch (input) {
        case Input::none: break;
        case Input::archive: c.set(4, archive); break;
        case Input::capacity: c.set({{4, archive}, {5, capacity}}); break;
        case Input::year: c.set({{4, c.u16(c.toc(-0x7b80) + 2)}, {5, 0}, {6, 1}}); break;
        case Input::option: c.set(4, Word(std::int8_t(c.u8(c.toc(-0x7ab0))))); break;
        }
    }
    template<auto Owner>
    bool installObject(objects::Object<Owner> object, Word progressBack, unsigned saved, Word archive,
                       Word capacity = 10000) {
        const auto block = storage(object.bytes, progressBack + 8, saved);
        if (block) {
            constructorArguments(object.input, archive, capacity);
            if constexpr (Owner == nullptr) external(object.constructor, object.resume(progressBack));
            else owned<Owner>(object.constructor, object.resume(progressBack));
        }
        // Both paths check the media object again when publishing manager
        // knowledge. Preserve the store even when the check fails.
        const auto checked = object.checksMedia() ? c.u32(c.toc(-0x7b94)) : block;
        const auto where = load(3, object.slot);
        const bool ready = present(checked);
        c.put32(where, block);
        return ready;
    }
};
} // namespace cm::aot::setup_start
