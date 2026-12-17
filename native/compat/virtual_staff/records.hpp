#pragma once
#include "selection.hpp"
#include "database_detail.hpp"
#include "play_stretch.hpp"
#include "guest_register_frame.hpp"
#include <cstring>

namespace cm::aot::virtual_staff {
struct Person {
    Word address;
    static constexpr Word bytes = person_size, player = database::person::player, dates = 0x34, tail = 0x5c;
    Word attributes(guest::Cpu c) const { return c.u32(address + player); }
};
struct Attributes {
    Word address;
    static constexpr Word bytes = generated_squads::attributes_size;
    static constexpr Word payload = bytes - 2;

    // Both uses publish exactly the first 70 bytes. Copying forward
    // can feed a store to a later load when the destination is higher.
    // Observers and incomplete mappings require the original field order.
    const std::uint8_t* copy_from(guest::Cpu& c, Attributes source) const {
        if (address > source.address && address - source.address < payload) return nullptr;
        auto& mem = c.s.memory;
        const auto* from = GuestRegisterFrame::readable_span(mem, source.address, payload);
        auto* to = GuestRegisterFrame::writable_span(mem, address, payload);
        if (!from || !to) return nullptr;
        std::memmove(to, from, payload);
        return to;
    }
};
} // namespace cm::aot::virtual_staff
