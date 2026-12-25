#pragma once

#include <vector>

namespace TMQ
{
class Geometry;
struct Building;

struct WalkerPose
{
    double x = 0, y = 0, yaw = 0;
    int seed = 0;
};

class FootTraffic
{
public:
    void rebuild(const std::vector<Building>& buildings);
    void update(double dt);
    std::vector<WalkerPose> poses;

private:
    struct Walk
    {
        double x0, y0, x1, y1;
        double duration, pause, phase;
        int seed;
    };
    std::vector<Walk> routes;
    double clockSeconds = 0;
};

// Mesh origin is the pavement. Its local +X axis faces forward.
void AddWalker(Geometry& g, int seed);
}
