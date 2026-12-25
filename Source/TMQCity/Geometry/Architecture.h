#pragma once

#include "Geometry.h"
#include <string>

namespace TMQ {
// Mast dimensions shared by the static architecture and moving cloth.
struct FlagMast {
    Vec base;
    double height, width;
};
inline constexpr FlagMast HallMast(int level) {
    return {{0.,-.52,level>=3?12.62:10.71},2.25,2.16};
}
inline constexpr FlagMast ArsenalMast{{3.45,2.04,3.41},2.32,1.35};
inline constexpr FlagMast SchoolMast{{-1.94,1.04,.11},3.72,1.59};
inline constexpr FlagMast BarracksMast{{3.19,1.95,.11},4.87,1.65};
inline constexpr double MastTopClearance=.08;

// RGB identities in the emissive mesh. The material uses separate programs
// for the mullions, terraces, louvres, internal wall washers and mast tip.
inline constexpr Color TowerFin=0x02648899, TowerRim=0x0286969e, TowerCrown=0x028499ae;
inline constexpr Color TowerCove=0x02d4c3a2, TowerBeacon=0x02c44139;

// Generate a single 10 m lot in local coordinates. The street is on +Y.
void AddBuilding(Geometry& geometry, const std::string& type, int level, int seed);
}
