#pragma once

#include <array>
#include <string>

namespace TMQ
{
class Simulation;

struct Operation
{
    // Lane indices: 0 wooded ridge, 1 town, 2 river port.
    std::string regionId;
    std::array<int, 3> groups = {3, 4, 3};
    void shift(int from, int to);
    std::array<int, 3> forces(const Simulation& sim) const;
    std::array<int, 3> threats(const Simulation& sim) const;
    int captured(const Simulation& sim) const;
    std::string launch(Simulation& sim) const;
};
}
