#pragma once

namespace TMQ
{
class Geometry;

// Local metres. The bow is at +6 X, the transom at -6 X, and the
// waterline at Z=0. The beam is 3.10 m. Lighting tags are in the high byte.
void AddDinnerCruise(Geometry& geometry);
}
