#pragma once

class UCanvas;

namespace TMQ
{
// Position and bounds are absolute HUD pixels. Chapters run from 0 to 5.
void DrawChronicleArt(UCanvas* canvas,float x,float y,float width,float height,int chapter);
}
