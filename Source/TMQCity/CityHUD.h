#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CityHUD.generated.h"

class AMayorController;
class UFont;

struct FCityArea
{
    FVector2D Position;
    FVector2D Size;
    FString Command;
};

UCLASS()
class TMQCITY_API ACityHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    FString HitAt(FVector2D Pixels) const;
    void MapClick(FVector2D Pixels);
private:
    UPROPERTY() TObjectPtr<UFont> Face;
    UPROPERTY() TObjectPtr<AMayorController> Mayor;
    TArray<FCityArea> Areas;
    FVector2D Mouse=FVector2D::ZeroVector;
    float K=1,W=1600,H=900,MapTop=0;
    float PageX=0,PageY=0;
    void Box(float X,float Y,float SX,float SY,FLinearColor Color);
    void Card(float X,float Y,float SX,float SY);
    void Label(const FString& S,float X,float Y,float Height,FLinearColor Color,float Limit=0,int Align=0);
    void Icon(const FString& Name,float X,float Y,float Size);
    void Zone(float X,float Y,float SX,float SY,const FString& Id);
    bool Over(float X,float Y,float SX,float SY) const;
    void Button(float X,float Y,float SX,float SY,const FString& S,const FString& Id,bool bChosen=false,bool bDim=false);
    void Header();
    void Side();
    void Toolbar();
    void Map();
    void Overlay();
    void Book();
    void Diplomacy();
    void Paragraph(const FString& Text,float X,float Y,float Width,float Height,FLinearColor Color,int32 MaxLines);
    void WorldCursor();
};
