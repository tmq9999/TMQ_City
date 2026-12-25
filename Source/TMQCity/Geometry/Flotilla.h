#pragma once

#include <vector>

namespace TMQ {
class Geometry;
struct Building;

// Local metres, Z=0 at the waterline. The bow points along +X and the
// renderer starts the wake at the transom, X = -halfLength.
struct RiverBoatSize {
    double halfLength, halfWidth, deck;
};
inline constexpr RiverBoatSize RiverBoatDimensions(int seed) {
    return (seed&1)==0 ? RiverBoatSize{4.32,1.37,.72} : RiverBoatSize{3.16,1.07,.49};
}
// Even seeds are cargo launches, odd seeds are sightseeing boats.
void AddRiverBoat(Geometry& geometry, int seed);

struct BoatPose {
    double x = 0, y = 0, yaw = 0;
    int seed = 0;
};

class RiverTraffic {
public:
    void rebuild(const std::vector<Building>& buildings);
    void update(double dt);
    std::vector<BoatPose> poses;

private:
    struct Route {
        double lo, hi, position;
    };
    std::vector<Route> routes;
    std::vector<int> crossings;
};
}
