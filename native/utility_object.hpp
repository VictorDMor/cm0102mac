#pragma once
#include "aot_runtime.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::utility_object {
inline constexpr std::array<std::uint32_t, 11> entries{
    0x10738b20, 0x10738ba0, 0x10738c00, 0x10738c20, 0x10738ca0,
    0x1073ae10, 0x1073aee0, 0x1074dec0, 0x1074dee0, 0x1074dfc0, 0x1074e000};
using DependencyDispatch = SemanticDependencyDispatch;
unsigned entry_index(std::uint32_t);
void invoke(State&, unsigned, DependencyDispatch* = nullptr);
}
