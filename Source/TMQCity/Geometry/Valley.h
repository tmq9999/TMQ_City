#pragma once
#include "Geometry.h"
#include "../Model/CitySim.h"

namespace TMQ
{
inline constexpr int MapRadius = 23;
std::string Ground(int x, int z);
double RiverCenter(double y);
// Unit normal in the same metre coordinates as AddLandscape, with +Z up.
Vec RidgeNormal(double x,double y);
Vec ShoreNormal(double x,double y);
inline constexpr Color ShoreTag=0x80000000u, RiprapTag=0xc0000000u, QuayTag=0x90000000u;
std::vector<Building> InitialTown(bool frontier=false);
void AddLandscape(Geometry& g);
void AddTown(Geometry& g, const std::vector<Building>& buildings);
void AddWoods(Geometry& g, const std::vector<Building>& buildings);
// Inclusive tile bounds, clipped to the playable valley.
void AddWoodlot(Geometry& g,const std::vector<Building>& buildings,int minX,int minZ,int maxX,int maxZ);
void AddDistrict(Geometry& g,const std::vector<Building>& buildings,int minX,int minZ,int maxX,int maxZ);
}
