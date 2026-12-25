#include "Operations.h"
#include "CitySim.h"

#include <algorithm>
#include <cstdint>

namespace TMQ
{
namespace
{
bool validGroups(const std::array<int, 3>& groups)
{
    for (int n : groups)
        if (n < 0 || n > 10) return false;
    return groups[0] + groups[1] + groups[2] == 10;
}

int units(const Simulation& sim, const char* id)
{
    const auto it = sim.army.find(id);
    return it == sim.army.end() ? 0 : std::clamp(it->second, 0, 4);
}
}

void Operation::shift(int from, int to)
{
    if (from < 0 || from >= 3 || to < 0 || to >= 3 || from == to) return;
    if (!validGroups(groups) || groups[from] == 0) return;
    --groups[from];
    ++groups[to];
}

std::array<int, 3> Operation::forces(const Simulation& sim) const
{
    if (!validGroups(groups)) return {};
    const std::array<int, 3> bonus = {
        2 * units(sim, "infantry"),
        std::min<int>(8, 2 * units(sim, "armor") + 3 * units(sim, "tank")),
        std::min<int>(8, 2 * units(sim, "uav") + 4 * units(sim, "fighter"))
    };
    const std::int64_t strength = sim.stats().strength;
    std::array<int, 3> result{};
    for (std::size_t i = 0; i < groups.size(); ++i)
        result[i] = static_cast<int>((strength * groups[i] * (100 + bonus[i]) + 500) / 1000);
    return result;
}

std::array<int, 3> Operation::threats(const Simulation& sim) const
{
    const auto it = std::find_if(sim.regions.begin(), sim.regions.end(),
        [this](const Region& region) { return region.id == regionId; });
    if (it == sim.regions.end()) return {};

    // Each garrison has a different stronghold. Even at the campaign's minimum
    // strength, splitting 5/5 between the two lighter fronts always works.
    std::array<int, 3> weights = {34, 33, 33};
    if (regionId == "dongkhe") weights = {53, 29, 18};
    else if (regionId == "lamson") weights = {35, 12, 53};
    else if (regionId == "vanhai") weights = {14, 51, 35};

    // Reconnaissance is a single advantage, regardless of the number of UAVs.
    const int total = (it->strength * (units(sim, "uav") ? 97 : 100) + 50) / 100;
    const int ridge = (total * weights[0] + 50) / 100;
    const int town = (total * weights[1] + 50) / 100;
    return {ridge, town, total - ridge - town};
}

int Operation::captured(const Simulation& sim) const
{
    const auto deployed = forces(sim);
    const auto defenders = threats(sim);
    int secured = 0;
    for (std::size_t i = 0; i < groups.size(); ++i)
        if (defenders[i] > 0 && deployed[i] >= defenders[i]) ++secured;
    return secured;
}

std::string Operation::launch(Simulation& sim) const
{
    const auto reason = sim.canAttack(regionId);
    if (!reason.empty()) return reason;
    if (!validGroups(groups)) return "Hãy phân bổ đủ 10 đội hình trên ba hướng.";
    if (captured(sim) < 2) return "Cần chiếm ít nhất 2 trong 3 mục tiêu. Hãy điều quân sang hướng yếu hơn.";
    return sim.attack(regionId);
}
}
