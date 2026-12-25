// Standalone C++20 test. Link with Model/{Operations,CitySim,Chronicle,Accords}.cpp.
#include "../Source/TMQCity/Model/Operations.h"
#include "../Source/TMQCity/Model/CitySim.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <numeric>

namespace
{
void require(bool condition, const char* reason)
{
    if (condition) return;
    std::cerr << "Operations: " << reason << '\n';
    std::exit(1);
}

int total(const std::array<int, 3>& values)
{
    return std::accumulate(values.begin(), values.end(), 0);
}

TMQ::Simulation city()
{
    return TMQ::Simulation([](int, int) { return "land"; });
}

void transfersAndGates()
{
    auto sim = city();
    TMQ::Operation op{"dongkhe"};
    require(op.groups == std::array<int, 3>{3, 4, 3}, "Incorrect initial deployment");
    op.shift(-1, 0);
    op.shift(0, 3);
    op.shift(1, 1);
    for (int i = 0; i < 12; ++i) op.shift(0, 2);
    require(op.groups == std::array<int, 3>{0, 4, 6}, "Invalid transfer changed group count");

    sim.army["infantry"] = 20;
    require(op.captured(sim) == 2 && op.forces(sim)[0] == 0, "Empty lane gained strength");
    require(!op.launch(sim).empty(), "Dependent settlement launched a campaign");
    sim.independent = true;
    sim.invasion = TMQ::Invasion{"Quốc Mẫu", 125, 2};
    require(!op.launch(sim).empty(), "Invasion did not block deployment");
    sim.invasion.reset();
    sim.army["infantry"] = 14;
    require(op.captured(sim) == 2 && !op.launch(sim).empty(), "Lane win bypassed global strength");
    sim.army["infantry"] = 100;
    op.regionId = "vanhai";
    require(!op.launch(sim).empty(), "Missing technology did not block campaign");
    op.regionId = "unknown";
    require(op.captured(sim) == 0 && !op.launch(sim).empty(), "Unknown territory was capturable");
    op.regionId = "dongkhe";
    const auto snapshot = sim.save();
    for (const auto& bad : {std::array<int, 3>{-1, 6, 5}, {11, 0, 0}, {2, 2, 3}, {4, 4, 4}})
    {
        op.groups = bad;
        require(op.captured(sim) == 0 && !op.launch(sim).empty(), "Malformed distribution accepted");
    }
    require(snapshot == sim.save(), "Failed operation mutated the city");
}

void unitBonuses()
{
    auto sim = city();
    TMQ::Operation op{"vanhai"};
    const auto baseline = op.threats(sim);
    require(total(baseline) == 520, "Regional power not conserved");
    sim.army["uav"] = 1;
    const auto scouted = op.threats(sim);
    require(total(scouted) == 504, "First UAV did not grant 3 percent reconnaissance");
    sim.army["uav"] = 20;
    require(op.threats(sim) == scouted, "Reconnaissance stacked without bound");
    for (auto& kv : sim.army) kv.second = 100;
    for (std::size_t lane = 0; lane < 3; ++lane)
    {
        op.groups = {0, 0, 0};
        op.groups[lane] = 10;
        require(op.forces(sim)[lane] == (sim.stats().strength * 108 + 50) / 100,
            "Lane bonus did not cap at 8 percent");
    }
}

void deploymentSearch()
{
    int plans = 0;
    const auto regions = city().regions;
    for (const auto& target : regions)
    {
        for (const auto& unit : TMQ::UNITS)
        {
            auto sim = city();
            sim.tech = std::max<int>(target.tech, unit.second.tech);
            sim.independent = true;
            while (sim.stats().strength < target.strength) ++sim.army[unit.first];
            require(sim.canAttack(target.id).empty(), "Fixture is not campaign-ready");
            const auto before = sim.save();
            TMQ::Operation op{target.id};
            auto successful = op;
            int victories = 0;
            for (int ridge = 0; ridge <= 10; ++ridge)
            {
                for (int town = 0; town <= 10 - ridge; ++town)
                {
                    op.groups = {ridge, town, 10 - ridge - town};
                    ++plans;
                    const auto defenders = op.threats(sim);
                    const auto deployed = op.forces(sim);
                    int held = 0;
                    for (std::size_t i = 0; i < 3; ++i)
                        if (deployed[i] >= defenders[i]) ++held;
                    require(op.captured(sim) == held, "Preview disagrees with lane comparison");
                    if (held >= 2)
                    {
                        successful = op;
                        ++victories;
                    }
                    else
                    {
                        require(!op.launch(sim).empty() && before == sim.save(),
                            "Unsuccessful operation consumed troops or advanced the campaign");
                    }
                }
            }
            require(victories > 0 && victories < 66, "Deployment cannot affect the outcome");
            auto direct = sim;
            require(direct.attack(target.id).empty(), "Reference attack failed");
            require(successful.launch(sim).empty() && sim.save() == direct.save(),
                "Tactical victory changed normal campaign casualties or rewards");
            require(!successful.launch(sim).empty() && sim.save() == direct.save(),
                "Duplicate attack awarded the same region twice");
        }
    }
    std::cout << "Operations: " << plans << " plans tested across 3 regions and 5 unit types.\n";
}
}

int main()
{
    transfersAndGates();
    unitBonuses();
    deploymentSearch();
    return 0;
}
