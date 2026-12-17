#pragma once
#include "lifetime.hpp"
#include "assertion_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "main_program_adapter.hpp"

namespace cm::aot::utility_object {
struct Buffer {
    Word address;
    Word data() const { return address; }
    Word length() const { return address + 4; }
    Word capacity() const { return address + 8; }
};

// The Carbon hook reports filtered entries even when it declines.
// Only its page can try this once for every selection and probe.
inline void dialog_service(Lifetime& call, Word target) {
    call.invoke<try_modern_graph_carbon>(target, false);
}

// Split the source name into the two frame buffers and format the
// allocation error. If the dialog returns, clear the running byte first.
inline void allocation_error(Lifetime& call) {
    auto& c = call.cpu;
    call.tick().set(3, c.r(31) + 0x28);
    call.tick().set(6, c.sp() + 64);
    call.tick().set(7, c.sp() + 56);
    call.tick().set(4, 0);
    call.tick().set(5, 0);
    call.invoke<try_modern_assertion>(0x10739890);
    dialog_service(call, 0x10768810);

    call.tick().set(5, c.r(3));
    call.tick().set(3, c.r(30));
    call.tick().set(4, c.r(31) + 0x34);
    call.tick().set(6, c.sp() + 64);
    call.tick().set(7, c.sp() + 56);
    call.tick().set(8, 0x232);
    auto& s = call.tick().s;
    call.library<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
        0x1073ae90, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
        s.formatted_output_observer);
    call.tick().set(4, c.r(30));
    call.tick().set(3, c.r(31) + 0x41);
    call.tick().set(5, 0);
    dialog_service(call, 0x10769b60);

    call.tick().set(4, c.toc(-0x7bac));
    call.tick().set(0, 0);
    call.tick().set(3, UINT32_MAX);
    call.tick().put8(c.r(4), c.r(0));
    call.invoke<try_modern_main_program>(0x1076f7d0);
}

inline void construct_buffer(Lifetime& call) {
    auto& c = call.cpu;
    call.begin();
    call.preserve(31);
    call.tick().set(31, c.toc(-0x3e6c));
    call.preserve(30);
    call.tick().set(30, c.toc(-0x7ba8));
    call.preserve(29);
    call.tick().set(29, c.r(3));
    call.publish_link();
    call.tick().set(0, 0);
    call.frame(112);
    call.tick().put32(Buffer{c.r(3)}.length(), c.r(0));
    call.tick().put32(Buffer{c.r(3)}.capacity(), c.r(4));
    call.tick().set(3, c.r(4));
    call.storage<0x107735f0>();
    call.tick().put32(Buffer{c.r(29)}.data(), c.r(3));
    call.tick().set(0, c.u32(Buffer{c.r(29)}.data()));
    call.tick().compare_logical(0, c.r(0), 0);
    call.tick();
    if (!c.r(0)) allocation_error(call);
    call.return_object<29>(0x1073aeb4, 112);
}

inline void destroy_buffer(Lifetime& call) {
    auto& c = call.cpu;
    if (call.enter_destructor()) {
        call.tick().set(3, c.u32(Buffer{c.r(30)}.data()));
        call.tick().compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            call.tick();
            call.storage<0x10773610>();
        } else {
            call.branch(0x1073af10);
        }
        call.tick().set(3, 0);
        call.test_deletion(31);
        call.tick().put32(Buffer{c.r(30)}.data(), c.r(3));
        call.delete_if_positive(30);
    }
    call.return_object<30>(0x1073af28, 64);
}
} // namespace cm::aot::utility_object
