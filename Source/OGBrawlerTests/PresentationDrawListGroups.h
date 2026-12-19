#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace presentationDrawListGroups
{

struct GroupPin
{
    const char* name;
    std::size_t calls;
    std::uint64_t hash;
};

struct GroupHash
{
    std::size_t calls = 0u;
    std::uint64_t hash = 0u;
};

struct ScenarioGroups
{
    std::string name;
    std::size_t calls = 0u;
    GroupHash radial;
    GroupHash projectile;
    GroupHash core;
    std::uint64_t multiset = 0u;
    bool concatenationHolds = false;
};

std::vector<ScenarioGroups> groupsOfEveryScenario();

template <std::size_t N>
const GroupPin* pinOf(const GroupPin (&pins)[N], const std::string& name)
{
    for (const GroupPin& pin : pins)
    {
        if (name == pin.name)
            return &pin;
    }
    return nullptr;
}

} // namespace presentationDrawListGroups
