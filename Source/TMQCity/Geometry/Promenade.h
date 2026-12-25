#pragma once
#include "Geometry.h"

namespace TMQ
{
// Preview waterfront only. The quay runs along X=14 and the river is at Z=-1.16 m.
void AddPromenade(Geometry& g);
void AddPromenade(Geometry& g,bool includeCars);

// Indices 0..24. Meshes are lane-oriented at the origin, with the pavement
// height baked in. Translate by the returned position in metres, without yaw.
void AddQuayCar(Geometry& g,int index);
Vec QuayCarPosition(int index,double seconds);
}
