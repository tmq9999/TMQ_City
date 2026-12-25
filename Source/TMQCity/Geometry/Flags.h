#pragma once

#include "Geometry.h"
#include <cstdint>
#include <vector>

namespace TMQ {
struct Building;

struct FlagSite {
    Vec hoist;                  // Fixed upper corner, in world metres.
    double width=0, phase=0;
};
struct FlagVertex {
    Vec position, normal, tangent;
    double u=0, v=0;            // (0,0) is top of hoist, (1,1) is lower fly.
    Color color=0;              // sRGB
};
struct FlagMesh {
    std::vector<FlagVertex> vertices;
    std::vector<std::uint32_t> indices;
};

std::vector<FlagSite> FlagSites(const std::vector<Building>& buildings);
// Reuse the mesh between frames. Index order and UVs do not change with time.
// Winding is CCW on the front. Render the fabric with a two-sided material.
void UpdateVietnamFlags(FlagMesh& mesh,const std::vector<FlagSite>& sites,double seconds);
void AddVietnamFlag(Geometry& g,const FlagSite& site,double seconds);
}
