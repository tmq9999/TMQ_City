#pragma once
#include "Geometry.h"

namespace TMQ {
// The west-bank skyline is scenery for the river panorama, separate from
// the simulated lots. The caller supplies the terrain and foreground.
void AddSkylineBackdrop(Geometry& g);
}
