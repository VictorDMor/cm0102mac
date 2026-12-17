#include "utility_object.hpp"
#include "compat/record_list/lifetime.hpp"
#include "compat/record_list/empty.hpp"
#include "compat/utility_object/buffer.hpp"
#include "compat/utility_object/descriptor.hpp"
#include <algorithm>

namespace cm::aot::utility_object {
unsigned entry_index(std::uint32_t entry) {
    const auto found = std::find(entries.begin(), entries.end(), entry);
    if (found == entries.end()) throw std::runtime_error("Unknown utility-object entry");
    return unsigned(found - entries.begin());
}

void invoke(State& state, unsigned index, DependencyDispatch* dependencies) {
    if (index >= entries.size()) throw std::runtime_error("Unknown utility-object index");
    if (index == 2 && record_list::try_initialize(state)) return;
    if (index == 3 && record_list::try_discard_empty(state)) return;
    Lifetime call(state, entries[index], dependencies);
    switch (index) {
    case 0:
        return record_list::construct_node(call);
    case 1:
        return record_list::destroy_node(call);
    case 2:
        return record_list::construct_list(call);
    case 3:
        return record_list::destroy_list(call);
    case 4:
        return record_list::clear_list(call);
    case 5:
        return construct_buffer(call);
    case 6:
        return destroy_buffer(call);
    case 7:
        return construct_descriptor(call);
    case 8:
        return destroy_descriptor(call);
    case 9:
        return reset_descriptor(call);
    case 10:
        return clear_descriptor(call);
    }
}
} // namespace cm::aot::utility_object
