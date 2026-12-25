#include "CityGameMode.h"
#include "MayorController.h"
#include "CityHUD.h"

ACityGameMode::ACityGameMode()
{
    DefaultPawnClass=nullptr;
    PlayerControllerClass=AMayorController::StaticClass();
    HUDClass=ACityHUD::StaticClass();
}
