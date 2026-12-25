#pragma once

#include "Geometry.h"
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace TMQ
{
struct Building;

// Coordinates are in model metres, with +Z up. Vehicle tires touch local Z=0.
inline constexpr double RoadHeight = 0.075;
// Geometry::Face RGB remains usable without a renderer. High bits on the
// asphalt encode the lane direction, while junction centres use no axis.
inline constexpr unsigned RoadAxisXTag = 0x40000000u;
inline constexpr unsigned RoadAxisYTag = 0x80000000u;
inline constexpr unsigned RoadStoneTag = 0x08000000u;
inline constexpr unsigned RoadKerbTag = 0x18000000u;
// Tagged emissive lenses share an axis and a clock with the motion model.
inline constexpr unsigned SignalXTag = 0x42000000u;
inline constexpr unsigned SignalYTag = 0x82000000u;
inline constexpr unsigned SignalRed = 0xed5036u;
inline constexpr unsigned SignalAmber = 0xf2ac35u;
inline constexpr unsigned SignalGreen = 0x38d88bu;
// "river" denotes a vacant water tile. "water" is the water treatment plant.
void AddRoad(Geometry& g, int x, int z, const std::function<std::string(int,int)>& lookup);

// Both wheels share a Y-axis pivot at local X=Z=0. Place this mesh twice
// at { -offset, 0, radius } and { offset, 0, radius } in the body frame.
struct VehicleWheels
{
    Geometry axle;
    double offset = 0., radius = 0.;
};
// Supply wheels to get a fixed body and a reusable rolling axle separately.
void AddVehicle(Geometry& g, int seed, VehicleWheels* wheels = nullptr);

struct VehiclePose
{
    double x = 0, y = 0, yaw = 0;
    int seed = 0;
};

class Traffic
{
public:
    void rebuild(const std::vector<Building>& buildings);
    void update(double dt);
    double signalTime() const {return clockSeconds;}
    // 0 = red, 1 = amber, 2 = green. Both directions of an axis share a phase.
    int signal(bool alongX) const;
    std::vector<VehiclePose> poses;

private:
    struct Node
    {
        int x = 0, y = 0;
        std::array<int, 4> edges = {-1, -1, -1, -1};
        int degree = 0;
        bool bridge = false;
    };
    struct Car
    {
        int node = 0, heading = 0, exit = 0, seed = 0;
        unsigned turns = 0;
        double t = 0, speed = 0, cruise = 0;
        double dx = 0, dy = 0, tangentLength = 1;
    };
    std::vector<Node> nodes;
    std::vector<Car> cars;
    double clockSeconds = 0;
    void chooseExit(Car& car) const;
    void sample(Car& car, VehiclePose& pose) const;
};
}
