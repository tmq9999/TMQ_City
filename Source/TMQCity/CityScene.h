#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Geometry/Transport.h"
#include "Geometry/Flotilla.h"
#include "Geometry/FootTraffic.h"
#include "Geometry/Flags.h"
#include "Geometry/Valley.h"
#include "ProceduralMeshComponent.h"
#include "CityScene.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USceneCaptureComponentCube;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UTextureRenderTargetCube;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class USpotLightComponent;

UCLASS()
class TMQCITY_API ACityScene : public AActor
{
    GENERATED_BODY()
public:
    ACityScene();
    void Initialize(const TMQ::Simulation& City,bool bFilm=false);
    void Rebuild(const TMQ::Simulation& City, FIntPoint Changed = FIntPoint(1000,1000));
    void Animate(double Seconds);
#if !UE_BUILD_SHIPPING
    void ReadCarLocations(TArray<FVector>& Out) const;
    FVector ReviewBoat() const { return Boats.IsEmpty()?FVector::ZeroVector:Boats[0]->GetComponentLocation(); }
#endif
    void SetDayFrame(float Phase,int32 Frame);
    void SetLightPreset(int32 Index);
    void SetMetropolis(bool Visible);
    static FVector MetropolisOrigin(){return FVector(0.,340000.,0.);}
    bool ClockView(FVector& Eye, FRotator& Rotation) const;
    virtual void Tick(float DeltaSeconds) override;
    void SetWindTime(double Seconds);
    bool HallView(FVector& Eye, FVector& Target) const;
    bool ToggleWetRoads();
    FIntPoint PickLot(FVector Start,FVector End,FIntPoint Fallback) const;
private:
    bool bDayFilm=false;
    bool bMetropolis=false;
    double QuayStart=0.,LastMirrorTime=-9.;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Waterfront;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> QuayCars;
    UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> QuayLights;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> DinnerShip;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HarbourSurface;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> MirrorCamera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> MirrorTexture;
    void UpdateMetropolis(double Seconds);
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> FilmSun;
    UPROPERTY() TObjectPtr<USkyLightComponent> FilmSky;
    UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> FilmFog;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FilmClouds;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FilmOffice;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> ClockHands;
    UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> FilmSpots;
    TArray<float> FilmCandela;
    TArray<TPair<int32,double>> FacadeSpill;
    void UpdateFacadeSpill();
    TMap<FIntPoint,TArray<FVector>> DistrictLamps;
    TArray<TPair<FVector,FVector>> RetailLights;
    FVector HallFront=FVector::ForwardVector;
    float CurrentPhase=.63f;
    bool bLightsReady=false;
    void ClearStreetLights();
    void SetupFilmLights();
    struct FPickMesh
    {
        FBox Bounds{ForceInit};
        TArray<FVector3f> Vertices;
    };
    TMap<FIntPoint,FPickMesh> Picking;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GroundMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StreetMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SignalMaterial;
    int32 PhaseX=-1,PhaseY=-1;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flags;
    std::vector<TMQ::FlagSite> FlagAnchors;
    TMQ::FlagMesh Fabric;
    double WindTime=0.;
    TArray<FVector> FlagPositions,FlagNormals;
    TArray<FProcMeshTangent> FlagTangents;
    FVector HallTop=FVector::ZeroVector;
    bool bWetRoads=true;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> OfficeGlass;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RiverMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BankMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> OfficeLights;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Canopy;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Needles;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlagCloth;
    UPROPERTY() TObjectPtr<UMaterialInterface> Clothing;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Forest;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Coachwork;
    UPROPERTY() TObjectPtr<UTextureRenderTargetCube> Reflection;
    UPROPERTY() TObjectPtr<USceneCaptureComponentCube> ReflectionProbe;
    FTimerHandle ReflectionTimer;
    void CaptureNeighbourhood();
    UPROPERTY() TMap<FIntPoint,TObjectPtr<UProceduralMeshComponent>> Districts;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Cars;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Axles;
    TArray<double> WheelRadians;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Boats;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Walkers;
    TArray<int32> WalkerSeeds;
    TArray<double> Strides;
    TMQ::FootTraffic Sidewalks;
    TMQ::Traffic Traffic;
    TMQ::RiverTraffic River;
    UProceduralMeshComponent* NewMesh();
    void Upload(UProceduralMeshComponent* Mesh,const TMQ::Geometry& Geo,bool bPedestrian=false,bool bVehicle=false,bool bMetro=false);
};

