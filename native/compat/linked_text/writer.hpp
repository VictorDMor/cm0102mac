#pragma once
#include "layout.hpp"
#include "linked_text_adapter.hpp"
#include "compat/runtime/native_call.hpp"

namespace cm::aot::linked_text {
inline void invoke_member(compat::NativeCall& call, Word target, Word back) {
    const auto& d = linked_text_diagnostics(static_cast<const State&>(call.cpu.s));
    call.member<try_modern_linked_text>(target, back, d.resume == target, d.observer);
}

// Producers keep their own return sites and register saves. A producer
// with a scripted call port must also see the text and link operations.
class Writer {
    guest::Cpu& cpu;
    Document document;
    compat::NativeCall* frame;

    void invoke(Word target, Word back) const {
        if (!frame) return cpu.call_in_place(target, back);
        invoke_member(*frame, target, back);
    }

public:
    Writer(guest::Cpu& c, Document output) : cpu(c), document(output), frame(nullptr) {}
    Writer(compat::NativeCall& call, Document output) : cpu(call.cpu), document(output), frame(&call) {}

    void clear(Word back) const {
        cpu.set(3, document.at);
        invoke(entry::clear, back);
    }
    void assign(Word text, Word back) const {
        cpu.set({{3, document.at}, {4, text}});
        invoke(entry::assign, back);
    }
    void append(Word text, Word back) const {
        cpu.set({{3, document.at}, {4, text}});
        invoke(entry::append, back);
    }
    void link(Word label, Destination destination, Word back) const {
        cpu.set({{3, document.at}, {4, label}, {5, destination.kind}, {6, destination.id}});
        invoke(entry::add_link, back);
    }
};
} // namespace cm::aot::linked_text
