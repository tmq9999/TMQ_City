#pragma once
#include <vector>
#include <cstdint>

namespace TMQ
{
struct Vec { double x=0, y=0, z=0; };
using Color = unsigned int; // 0xRRGGBB, sRGB
struct Face { Vec a,b,c; Color color; };
// The root and tip are the midpoints of the bottom and top of a leaf card.
struct Sprig { Vec root, tip, halfWidth; Color tint; };

// Coordinates in metres. Local models use +Y as the front and +Z as up.
// Triangles are CCW looking at the visible side, converted to UE winding at upload.
class Geometry
{
public:
    std::vector<Face> faces;
    std::vector<Sprig> sprigs;
    void triangle(Vec a, Vec b, Vec c, Color color);
    void quad(Vec a, Vec b, Vec c, Vec d, Color color);
    void box(Vec center, Vec size, Color color, double yawDegrees=0);
    void cylinder(Vec center, double radius, double height, Color color, int sides=12, double topRadius=-1);
    void sphere(Vec center, Vec radii, Color color, int segments=8);
    void beam(Vec a, Vec b, double width, Color color);
    void append(const Geometry& source, Vec offset, double yawDegrees=0);
};
}
