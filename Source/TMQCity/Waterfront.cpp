#include "CityScene.h"
#include "Geometry/Landmarks.h"
#include "Geometry/Skyline.h"
#include "Geometry/Promenade.h"
#include "Geometry/DinnerCruise.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"

// A riverside visualisation on a second stage inside the sky dome. No new
// lots enter the player's grid and the campaign never advances on this stage.
void ACityScene::SetMetropolis(bool Visible)
{
    if(Visible==bMetropolis)return;
    bMetropolis=Visible;
    FilmClouds->SetScalarParameterValue(TEXT("HarbourGlow"),Visible?1.f:0.f);
    GroundMaterial->SetScalarParameterValue(TEXT("QuayFill"),Visible?1.f:0.f);
    if(!Visible)
    {
        if(MirrorCamera)MirrorCamera->DestroyComponent();
        MirrorCamera=nullptr;
        for(auto& Flood:QuayLights)Flood->DestroyComponent();
        QuayLights.Reset();
        for(auto& Part:Waterfront)Part->DestroyComponent();
        QuayCars.Reset();
        Waterfront.Reset();
        DinnerShip=nullptr;HarbourSurface=nullptr;MirrorTexture=nullptr;
        return;
    }
    const FVector Origin=MetropolisOrigin();
    const auto Stage=[&](const TMQ::Geometry& Shape,bool Vessel=false){
        auto* Part=NewMesh();
        Part->SetWorldLocation(Origin);
        if(Vessel)Part->SetMaterial(0,Coachwork);
        Part->SetCastShadow(false);
        Upload(Part,Shape,false,Vessel,true);
        Waterfront.Add(Part);
        UE_LOG(LogTemp,Display,TEXT("TMQ waterfront: %d triangles"),int32(Shape.faces.size()));
        return Part;
    };
    {TMQ::Geometry G;TMQ::AddSkylineBackdrop(G);Stage(G);}
    {TMQ::Geometry G;TMQ::AddLandmarks(G);Stage(G);}
    {TMQ::Geometry G;TMQ::AddPromenade(G,false);Stage(G);}
    for(int32 Index=0;Index<25;++Index)
    {
        TMQ::Geometry Car;
        TMQ::AddQuayCar(Car,Index);
        QuayCars.Add(Stage(Car,true));
    }
    {TMQ::Geometry G;TMQ::AddDinnerCruise(G);DinnerShip=Stage(G,true);}
    TMQ::Geometry Terrain;
    Terrain.box({-58.,0.,-.827},{144.,216.,1.65},0x3e4241);
    auto* Floor=Stage(Terrain);
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_HarbourSurface.M_HarbourSurface"));
    HarbourSurface=UMaterialInstanceDynamic::Create(Base,this);
    TMQ::Geometry Plane;
    Plane.quad({14.,-122.,-1.16},{83.,-122.,-1.16},{83.,122.,-1.16},{14.,122.,-1.16},0x345461);
    auto* Sheet=Stage(Plane);
    Sheet->SetMaterial(0,HarbourSurface);
    MirrorTexture=NewObject<UTextureRenderTarget2D>(this);
    MirrorTexture->RenderTargetFormat=RTF_RGBA16f;
    MirrorTexture->ClearColor=FLinearColor(.007f,.012f,.023f,1.f);
    MirrorTexture->InitAutoFormat(1152,648);
    MirrorTexture->UpdateResourceImmediate(true);
    HarbourSurface->SetTextureParameterValue(TEXT("RiverMirror"),MirrorTexture);
    MirrorCamera=NewObject<USceneCaptureComponent2D>(this);
    MirrorCamera->TextureTarget=MirrorTexture;
    MirrorCamera->FOVAngle=84.f;
    MirrorCamera->bCaptureEveryFrame=false;
    MirrorCamera->bCaptureOnMovement=false;
    MirrorCamera->CaptureSource=ESceneCaptureSource::SCS_SceneColorHDR;
    MirrorCamera->ShowFlags.SetMotionBlur(false);
    MirrorCamera->ShowFlags.SetScreenSpaceReflections(false);
    MirrorCamera->ShowFlags.SetDynamicShadows(false);
    MirrorCamera->SetWorldLocationAndRotation(Origin+FVector(6400.,0.,-887.),FRotator(-4.9,180.,0.));
    MirrorCamera->HideComponent(Sheet);
    MirrorCamera->HideComponent(Floor);
    MirrorCamera->RegisterComponent();
    const auto Spot=[&](FVector P,FVector Direction,FLinearColor Tint,float Power,float Radius,USceneComponent* Parent=nullptr){
        auto* Light=NewObject<USpotLightComponent>(this);
        Light->SetupAttachment(Parent?Parent:RootComponent.Get());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocationAndRotation(Parent?P:Origin+P,Direction.Rotation());
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetLightColor(Tint);
        Light->SetInnerConeAngle(31.f);
        Light->SetOuterConeAngle(64.f);
        Light->SetIntensity(Power);
        Light->SetAttenuationRadius(Radius);
        Light->SetCastShadows(false);
        Light->SetSourceRadius(12.f);
        Light->RegisterComponent();
        QuayLights.Add(Light);
    };
    for(int32 I=0;I<15;++I)
    {
        const double Y=-5500.+750.*I;
        Spot(FVector(1114.,Y,350.),FVector(-.26,0.,-1.),FLinearColor(1.f,.56f,.218f),179.f,1200.f);
        Spot(FVector(1449.,Y,73.),FVector(-.60,0.,.18),I%3==0?FLinearColor(.249f,.54f,1.f):FLinearColor(1.f,.59f,.227f),28.f,550.f);
        Spot(FVector(704.,Y,96.),FVector(-.87,0.,1.),I%4==0?FLinearColor(.25f,.62f,1.f):FLinearColor(1.f,.68f,.319f),102.f,1088.f);
    }
    for(int32 I=0;I<QuayCars.Num();++I)
    {
        const double Lane=I<13?-1.:1.;
        Spot(FVector(0.,Lane*207.,54.),FVector(0.,Lane,-.26),FLinearColor(.71f,.85f,1.f),47.f,562.f,QuayCars[I]);
    }
    // Roof and facade grazing lights lend depth to the setbacks and the quay.
    for(double Y:{-4570.,-3100.,-1690.,-440.,1310.,2710.,4330.})
        Spot(FVector(36.,Y,663.),FVector(-.82,0.,1.),Y<-2000.?FLinearColor(.329f,.597f,1.f):FLinearColor(1.f,.726f,.42f),528.f,2790.f);
    for(double S:{-1.,1.})for(double X:{-351.,-44.,296.})
        Spot(FVector(X,S*148.,275.),FVector(0.,S*.35,-1.),FLinearColor(1.f,.59f,.201f),61.f,526.f,DinnerShip);
    for(double X:{-354.,-92.,192.,413.})
    {
        Spot(FVector(X,216.,392.),FVector(0.,-.61,-1.),FLinearColor(1.f,.735f,.395f),49.f,552.f,DinnerShip);
        Spot(FVector(X,176.,66.),FVector(0.,.36,-1.),FLinearColor(1.f,.526f,.113f),11.f,267.f,DinnerShip);
    }
    QuayStart=WindTime;LastMirrorTime=-9.;
    UpdateMetropolis(WindTime);
}

void ACityScene::UpdateMetropolis(double Seconds)
{
    if(!DinnerShip||!HarbourSurface)return;
    const double T=Seconds-QuayStart;
    for(int32 I=0;I<QuayCars.Num();++I)
    {
        const TMQ::Vec P=TMQ::QuayCarPosition(I,T);
        QuayCars[I]->SetWorldLocation(MetropolisOrigin()+FVector(P.x*100.,P.y*100.,0.));
    }
    // A long loop carries the vessel past the camera, with the wrap well
    // outside the field of view. The lighting programme loops every 12s.
    const double Y=79.-FMath::Fmod(67.+T*1.85,158.);
    const double X=33.6-3.8*FMath::Sin(Y*.076);
    const FVector Bow=FVector(.2888*FMath::Cos(Y*.076),-1.,0.).GetSafeNormal();
    FRotator Heading=Bow.Rotation();
    Heading.Roll=.48*FMath::Sin(T*1.51);
    Heading.Pitch=.29*FMath::Sin(T*1.73);
    DinnerShip->SetWorldLocationAndRotation(MetropolisOrigin()+FVector(100.*X,100.*Y,-116.+1.61*FMath::Sin(T*2.12)),Heading);
    HarbourSurface->SetScalarParameterValue(TEXT("FlowSeconds"),float(T));
    HarbourSurface->SetVectorParameterValue(TEXT("Boat0"),FLinearColor(X,Y,0.,0.));
    HarbourSurface->SetVectorParameterValue(TEXT("BoatDir0"),FLinearColor(Bow.X,Bow.Y,0.,0.));
    if(T-LastMirrorTime>=.047 || T<LastMirrorTime || bDayFilm)
    {
        LastMirrorTime=T;
        MirrorCamera->CaptureSceneDeferred();
    }
}
