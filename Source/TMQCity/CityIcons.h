#pragma once

#include "CoreMinimal.h"

class AHUD;

namespace TMQ
{
// Center and size use the same screen pixels as AHUD::DrawRect.
void DrawIcon(AHUD* Hud, const FString& Key, float CenterX, float CenterY, float Size);
}
