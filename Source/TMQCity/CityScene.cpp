#include "CityScene.h"
#include "Geometry/Flotilla.h"
#include "Geometry/Architecture.h"
#include "Geometry/Landmarks.h"
#include "ProceduralMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
namespace
{
UMaterialInterface* CitySurface()
{
    if(UMaterialInterface* District=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_District.M_District")))return District;
    const TCHAR* Path=TEXT("/Game/City/M_Town.M_Town");
    if(UMaterialInterface* Existing=LoadObject<UMaterialInterface>(nullptr,Path))return Existing;
    UE_LOG(LogTemp,Error,TEXT("TMQ City: missing M_Town asset. See Tools/CreateMaterial.py."));
    return UMaterial::GetDefaultMaterial(MD_Surface);
}
FVector WorldPoint(TMQ::Vec V){return FVector(V.x*100.,V.y*100.,V.z*100.);}

// Smooth only contiguous gentle curves. Preserve doors, panel boundaries,
// forward-facing trim and other hard edges on small, moving subjects.
void ShapeSmallMesh(FProcMeshSection& Data)
{
    auto& Vertices=Data.ProcVertexBuffer;
    TMultiMap<FVector,int32> Corners;
    TArray<FVector> Original;
    Original.Reserve(Vertices.Num());
    for(int32 I=0;I<Vertices.Num();++I)
    {
        Corners.Add(Vertices[I].Position,I);
        Original.Add(Vertices[I].Normal);
    }
    for(int32 I=0;I<Vertices.Num();++I)
    {
        auto& V=Vertices[I];
        FVector Sum=FVector::ZeroVector;
        for(auto It=Corners.CreateConstKeyIterator(V.Position);It;++It)
        {
            const int32 Other=It.Value();
            if(Vertices[Other].Color==V.Color&&FVector::DotProduct(Original[I],Original[Other])>.62)
                Sum+=Original[Other];
        }
        V.Normal=Sum.GetSafeNormal();
        const FVector Tangent=V.Tangent.TangentX;
        V.Tangent.TangentX=(Tangent-V.Normal*FVector::DotProduct(Tangent,V.Normal)).GetSafeNormal();
    }
}
}

ACityScene::ACityScene()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("ValleyRoot"));
    // Wind follows real scene time, even with the city calendar paused.
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
}

UProceduralMeshComponent* ACityScene::NewMesh()
{
    auto* Mesh=NewObject<UProceduralMeshComponent>(this);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->RegisterComponent();
    Mesh->SetMaterial(0,Surface);
    return Mesh;
}

void ACityScene::Upload(UProceduralMeshComponent* Mesh,const TMQ::Geometry& Geo,bool bPedestrian,bool bVehicle,bool bMetro)
{
    if(Mesh->GetNumSections())Mesh->ClearAllMeshSections();
    if(Geo.faces.empty()&&Geo.sprigs.empty())return;
    // Using FProcMeshSection directly avoids duplicating the large landscape buffers.
    FProcMeshSection Sections[9];
    Sections[0].ProcVertexBuffer.Reserve(int32(Geo.faces.size()*3));
    Sections[0].ProcIndexBuffer.Reserve(int32(Geo.faces.size()*3));
    for(const TMQ::Face& Face : Geo.faces)
    {
        const bool StreetGeometry=!bPedestrian&&!bVehicle;
        const bool Road=StreetGeometry&&(Face.color&0xffffffu)==0x484e52u;
        const bool Stripe=StreetGeometry&&(Face.color==0xdedfd3||Face.color==0xd3c796||Face.color==0xbbc1b9)
            &&Face.a.z<.1&&Face.b.z<.1&&Face.c.z<.1;
        const bool Stone=StreetGeometry&&(Face.color&TMQ::RoadStoneTag)!=0;
        const uint32 SurfaceTag=Face.color&0xff000000u;
        const bool Signal=StreetGeometry&&(SurfaceTag==TMQ::SignalXTag||SurfaceTag==TMQ::SignalYTag);
        const int32 BankType=!StreetGeometry||Road||Stone?0:SurfaceTag==TMQ::ShoreTag?1:
            SurfaceTag==TMQ::RiprapTag?2:SurfaceTag==TMQ::QuayTag?3:SurfaceTag==0x40000000u?4:0;
        const bool CityLamp=bMetro&&(SurfaceTag==0x02000000u||SurfaceTag==0x03000000u);
        const int32 Slot=CityLamp?2:BankType&&BankMaterial?8:Signal&&SignalMaterial?7:StreetMaterial&&(Road||Stripe||Stone)?6:
            (Face.color&0x01000000u)?1:(Face.color&0x02000000u)?2:0;
        FProcMeshSection& Data=Sections[Slot];
        const FVector A=WorldPoint(Face.a),B=WorldPoint(Face.b),C=WorldPoint(Face.c);
        // Clock hands are a separate mesh, so lighting presets can also set the time.
        if(Face.color==0x394853&&!HallTop.IsNearlyZero()&&FMath::Abs(A.Z-HallTop.Z+624.)<56.&&
            FMath::Abs(A.X-HallTop.X)<121.&&FMath::Abs(A.Y-HallTop.Y)<121.)continue;
        const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        if(Normal.IsNearlyZero())continue;
        FProcMeshVertex V;
        V.Normal=Normal;
        V.Tangent=FProcMeshTangent((B-A).GetSafeNormal(),false);
        FColor Paint(uint8(Face.color>>16),uint8(Face.color>>8),uint8(Face.color),255);
        V.Color=FLinearColor::FromSRGBColor(Paint).ToFColor(false);
        const bool Turf=Normal.Z>.88 && Paint.G>Paint.R && Paint.G>Paint.B*1.21 &&
            ((A.Z<19.&&B.Z<19.&&C.Z<19.) || FVector::DistSquared(A,B)>200000.);
        const bool Window=FMath::Abs(Normal.Z)<.12&&Paint.B>Paint.R*1.19&&Paint.G>Paint.R*1.1&&Paint.B>81;
        const bool Ridge=(Face.color&0x04000000u)!=0;
        const bool Brick=!Stone&&(Face.color&0x10000000u)!=0;
        const bool Roof=(Face.color&0x20000000u)!=0;
        const bool Footway=Stone||(Normal.Z>.89&&A.Z>5.&&A.Z<18.&&Paint.R>125);
        const bool Plaster=!bVehicle&&FMath::Abs(Normal.Z)<.3&&Paint.R>113&&Paint.G>94&&Paint.B>73;
        const int32 Finish=Ridge?6:Roof?2:Brick?1:Stripe?5:Footway?4:Plaster?3:0;
        if((Finish>=1&&Finish<=5)||Road)
        {
            FVector Axis=(Roof||Plaster||Brick)&&FMath::Abs(Normal.X)>FMath::Abs(Normal.Y)?
                FVector::RightVector:FVector::ForwardVector;
            Axis=(Axis-Normal*FVector::DotProduct(Normal,Axis)).GetSafeNormal();
            if(!Axis.IsNearlyZero())
            {
                const bool Flip=Road||Footway||Stripe?false:Roof?(FMath::Abs(Normal.X)>FMath::Abs(Normal.Y)?Normal.X>0:Normal.Y<0):
                    FVector::CrossProduct(Normal,Axis).Z>0;
                V.Tangent=FProcMeshTangent(Axis,Flip);
            }
        }
        V.UV1=FVector2D(Road?1.:0.,Turf?1.:0.);
        if(StreetGeometry&&Slot==0)
        {
            const uint32 RGB=Face.color;
            if(RGB==0x1f2c31||RGB==0x2a3c42||RGB==0x3c4a4d||RGB==0x202d31||RGB==0x29393f||RGB==0x303f42)
            {
                // The two triangles of a pane have the same first vertex.
                const uint32 H=GetTypeHash(FIntVector(FMath::RoundToInt(A.X),FMath::RoundToInt(A.Y),FMath::RoundToInt(A.Z)));
                V.UV1=FVector2D(-1.,-.01-.99*(H%1009)/1008.);
            }
            else if(RGB==0xd6d5c9&&FMath::Abs(A.Z-285.5)<.01)
            {
                V.UV1=FVector2D(-2.,0.);
            }
            else if(RGB==0xe9eae6&&FMath::Abs(A.Z-HallTop.Z+624.)<.01&&FMath::Abs(Normal.Z)<.01)
                V.UV1=FVector2D(-3.,0.);
            else if(RGB==0xffedbf)
                V.UV1=FVector2D(-4.,0.);
            else if(RGB==0xeff5e9)
                V.UV1=FVector2D(-5.,0.);
        }
        V.UV2=FVector2D(Window?.16:bVehicle?.29:Road?.77:Turf?.94:Roof?.61:.72,Finish);
        if((Face.color==0x385e60||Face.color==0x416a69)&&Normal.Z>.89)
        {
            V.UV1=FVector2D::ZeroVector;
            V.UV2=FVector2D(.133,11.);
        }
        if(Slot==6)
        {
            // Keep the lane direction independent of the ten-metre lot grid.
            // An untagged centre blends the two traffic directions.
            const double Axis=(Face.color&TMQ::RoadAxisXTag)?1.:(Face.color&TMQ::RoadAxisYTag)?-1.:0.;
            const bool Kerb=Stone&&((Face.color&TMQ::RoadKerbTag)==TMQ::RoadKerbTag||FMath::Abs(Normal.Z)<.84);
            V.UV1=FVector2D(Axis,Stripe?1.:Kerb?2.:Stone?3.:0.);
            if(FMath::Abs(Normal.Z)>.84)
                V.Tangent=FProcMeshTangent((FVector::ForwardVector-Normal*Normal.X).GetSafeNormal(),false);
        }
        if(Slot==7)
        {
            const uint32 LensColor=Face.color&0xffffffu;
            V.UV1=FVector2D(SurfaceTag==TMQ::SignalXTag?1.:0.,LensColor==TMQ::SignalRed?0.:LensColor==TMQ::SignalAmber?1.:2.);
        }
        if(bVehicle)
        {
            const bool Screen=Face.color==0x253b49||Face.color==0x314e60||Face.color==0x3c5766||Face.color==0x486679||Face.color==0x2b404d;
            const bool Lamp=Face.color==0xfff4d9||Face.color==0xd42f29;
            const bool Chrome=Face.color==0xadb6b9||Face.color==0xb6bfc1||Face.color==0x77848a;
            const bool Tyre=Paint.R<50&&Paint.G<55&&Paint.B<61;
            V.UV2=FVector2D(Screen?.085:Chrome?.175:Tyre?.81:.235,Screen?7:Chrome?9:Lamp?10:Tyre?0:8);
        }
        const bool Leaves=Slot==0&&Paint.G>Paint.R*1.025&&Paint.G>Paint.B*1.24&&A.Z>30.&&B.Z>30.&&C.Z>30.;
        // Office fixtures and glass bays are part of the lot, so light
        // sequences remain aligned after rotating or rebuilding a tower.
        if(Slot==2)
        {
            const int32 Kind=Face.color==TMQ::TowerFin?1:Face.color==TMQ::TowerRim?2:
                Face.color==TMQ::TowerCrown?3:Face.color==TMQ::TowerCove?4:Face.color==TMQ::TowerBeacon?5:0;
            const int32 Channel=Face.color==TMQ::MediaRibbon?8:Face.color==TMQ::MediaFlag?9:
                Face.color==TMQ::MediaCrown?10:SurfaceTag==0x03000000u?7:6;
            V.UV1=FVector2D(CityLamp?Channel:Kind,0.);
        }
        const bool Curtain=Slot==1&&FMath::Max3(A.Z,B.Z,C.Z)-FMath::Min3(A.Z,B.Z,C.Z)>140.;
        const int32 Offset=Data.ProcVertexBuffer.Num();
        for(const FVector& P : {A,B,C})
        {
            V.Position=P;
            V.UV0=FVector2D(P.X*.001,P.Y*.001);
            if(Slot==0&&V.UV1.X==-1.)
            {
                // Both triangles start at the bottom corner and span the full
                // dimension on each axis, independently of which wall faces the road.
                V.UV0=FVector2D(FVector::DistSquared2D(P,A)>.001?1.:0.,P.Z>A.Z+.01?1.:0.);
            }
            if(Stone&&FMath::Abs(Normal.Z)<.84)
                V.UV0=FVector2D(FMath::Abs(Normal.X)>FMath::Abs(Normal.Y)?P.Y:P.X,-P.Z)*.001;
            // Project walls along their dominant axis so timber and brick
            // courses stay continuous over triangle seams and rotated lots.
            const bool Side=FMath::Abs(Normal.X)>FMath::Abs(Normal.Y);
            V.UV3=FVector2D(Side?P.Y:P.X,-P.Z)*.01;
            if(Footway)V.UV3=V.UV0*10.;
            if(Roof)V.UV3=FVector2D(Side?P.Y:P.X,Side?P.X*FMath::Sign(Normal.X):P.Y*FMath::Sign(Normal.Y))*.01;
            if(bPedestrian)
            {
                const double Sign=(Face.color&0x40000000u)?1.:(Face.color&0x80000000u)?-1.:0.;
                const bool Arm=FMath::Abs(P.Y)>8.7&&P.Z>31.;
                const double Weight=Arm?FMath::Clamp((70.-P.Z)/33.,0.,1.):FMath::Clamp((46.-P.Z)/42.,0.,1.);
                V.UV0=FVector2D(Sign*Weight*(Arm?.68:1.),Arm?0.:Sign*Weight*Weight);
            }
            if(Slot==2 && CityLamp)
            {
                V.UV3=FVector2D(P.X*.01,-P.Z*.01);
                const double H=FMath::Max3(A.Z,B.Z,C.Z)-FMath::Min3(A.Z,B.Z,C.Z);
                const bool Facade=H>22.&&H<213.&&FMath::Abs(Normal.Z)<.075;
                V.UV1.Y=Facade?1.:0.;
                V.UV2=FVector2D(FVector::DistSquared2D(P,A)>.001?1.:0.,P.Z>A.Z+.01?1.:0.);
            }
            if(Slot==1)
            {
                V.UV1=FVector2D(Normal.X,Normal.Y);
                // Integer part is a stable floor ID, the fractional part
                // retains the original slight blue coating variation.
                const double Floor=Curtain?1.+FMath::FloorToDouble(A.Z/177.):0.;
                const double Levels=Curtain&&Paint.B>=205&&Paint.B<=214?Paint.B-200:0.;
                V.UV2=FVector2D(P.Z*.01,32.*Levels+Floor+Paint.G/255.);
                V.UV3=FVector2D(FVector::DistSquared2D(P,A)>.001?1.:0.,P.Z>A.Z+.01?1.:0.);
            }
            if(Slot==8)
            {
                V.UV0=FVector2D(P.X,P.Y)*.01;
                V.UV1=FVector2D(BankType,P.Z*.01);
                if(BankType==1)
                {
                    const auto N=TMQ::ShoreNormal(P.X*.01,P.Y*.01);
                    V.Normal=FVector(N.x,N.y,N.z);
                }
                const bool Vertical=BankType!=1&&FMath::Abs(Normal.Z)<.69;
                V.UV3=Vertical?FVector2D(Side?P.Y:P.X,-P.Z)*.01:V.UV0;
                const FVector U=Vertical&&Side?FVector::RightVector:FVector::ForwardVector;
                const FVector T=(U-V.Normal*FVector::DotProduct(V.Normal,U)).GetSafeNormal();
                V.Tangent=FProcMeshTangent(T,Vertical?FVector::CrossProduct(V.Normal,T).Z>0.:V.Normal.Z<0.);
            }
            else if(Ridge)
            {
                const auto N=TMQ::RidgeNormal(P.X*.01,P.Y*.01);
                V.Normal=FVector(N.x,N.y,N.z);
                V.Tangent=FProcMeshTangent(FVector(1.,0.,-V.Normal.X/V.Normal.Z).GetSafeNormal(),false);
            }
            else if(Leaves)
            {
                V.Normal=(Normal+FVector(0,0,.57)).GetSafeNormal();
                V.Tangent=FProcMeshTangent(FVector::CrossProduct(V.Normal,FVector(0,.95,.32)).GetSafeNormal(),false);
            }
            Data.SectionLocalBox+=P;
            Data.ProcVertexBuffer.Add(V);
        }
        Data.ProcIndexBuffer.Add(Offset);
        Data.ProcIndexBuffer.Add(Offset+2);
        Data.ProcIndexBuffer.Add(Offset+1);
    }
    if(bVehicle||bPedestrian)ShapeSmallMesh(Sections[0]);
    Sections[3].ProcVertexBuffer.Reserve(int32(Geo.sprigs.size()*3));
    Sections[3].ProcIndexBuffer.Reserve(int32(Geo.sprigs.size()*4));
    for(const auto& Branch:Geo.sprigs)
    {
        const bool Pine=(Branch.tint&0x08000000u)!=0;
        const bool Distant=(Branch.tint&0x10000000u)!=0;
        FProcMeshSection& Foliage=Sections[Distant?5:Pine?4:3];
        const FVector Root=WorldPoint(Branch.root),Tip=WorldPoint(Branch.tip),W=WorldPoint(Branch.halfWidth);
        const int32 Start=Foliage.ProcVertexBuffer.Num();
        FProcMeshVertex V;
        V.Color=FLinearColor::FromSRGBColor(FColor(uint8(Branch.tint>>16),uint8(Branch.tint>>8),uint8(Branch.tint),255)).ToFColor(false);
        const FVector Tangent=W.GetSafeNormal();
        const FVector Up=(Tip-Root).GetSafeNormal()+FVector(0,0,.85);
        V.Normal=(Up-Tangent*FVector::DotProduct(Up,Tangent)).GetSafeNormal();
        V.Tangent=FProcMeshTangent(Tangent,false);
        const double Sway=FMath::Clamp((Tip-Root).Size()*.014,.15,1.24);
        const double Phase=Root.X*.0051+Root.Y*.0039+Root.Z*.0043;
        auto Vertex=[&](const FVector& Position,double U,double T,double Weight)
        {
            V.Position=Position;V.UV0=FVector2D(U,T);
            V.UV1=FVector2D(Weight,Phase);
            Foliage.SectionLocalBox+=Position;
            Foliage.ProcVertexBuffer.Add(V);
        };
        const double U0=Distant?0.:Pine?.031:.545,U1=Distant?1.:Pine?.221:.843;
        const double V0=Distant?0.:Pine?.033:.026,V1=Distant?1.:Pine?.310:.626;
        Vertex(Root-W,U0,V1,0.);Vertex(Root+W,U1,V1,0.);
        Vertex(Tip+W,U1,V0,Sway);Vertex(Tip-W,U0,V0,Sway);
        for(int32 I:{0,2,1,0,3,2})Foliage.ProcIndexBuffer.Add(Start+I);
    }
    for(int32 Slot=0;Slot<9;++Slot)
    {
        auto& Data=Sections[Slot];
        if(Data.ProcVertexBuffer.IsEmpty())continue;
        Data.bEnableCollision=false;
        if(Slot==1)Mesh->SetMaterial(Slot,OfficeGlass);
        if(Slot==2)Mesh->SetMaterial(Slot,OfficeLights);
        if(Slot==3)Mesh->SetMaterial(Slot,Canopy);
        if(Slot==4)Mesh->SetMaterial(Slot,Needles);
        if(Slot==5)Mesh->SetMaterial(Slot,Forest);
        if(Slot==6)Mesh->SetMaterial(Slot,StreetMaterial);
        if(Slot==7)Mesh->SetMaterial(Slot,SignalMaterial);
        if(Slot==8)Mesh->SetMaterial(Slot,BankMaterial);
        Mesh->SetProcMeshSection(Slot,Data);
    }
}

void ACityScene::Initialize(const TMQ::Simulation& City,bool bFilm)
{
    bDayFilm=bFilm;
    auto* Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_EveningDistrict.M_EveningDistrict"));
    GroundMaterial=UMaterialInstanceDynamic::Create(Finish?Finish:CitySurface(),this);
    Surface=GroundMaterial;
    GroundMaterial->SetScalarParameterValue(TEXT("RainFilm"),.92f);
    if(auto* Paving=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_StreetSurface.M_StreetSurface")))
    {
        StreetMaterial=UMaterialInstanceDynamic::Create(Paving,this);
        StreetMaterial->SetScalarParameterValue(TEXT("RainFilm"),bWetRoads?1.f:0.f);
    }
    Flags=NewMesh();
    if(auto* Lenses=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_Signals.M_Signals")))
        SignalMaterial=UMaterialInstanceDynamic::Create(Lenses,this);
    auto Instance=[this](const TCHAR* Path) -> UMaterialInstanceDynamic*
    {
        auto* Material=LoadObject<UMaterialInterface>(nullptr,Path);
        return Material?UMaterialInstanceDynamic::Create(Material,this):nullptr;
    };
    FlagCloth=Instance(TEXT("/Game/City/M_FlagCloth.M_FlagCloth"));
    if(FlagCloth)Flags->SetMaterial(0,FlagCloth);
    BankMaterial=Instance(TEXT("/Game/City/M_Riparian.M_Riparian"));
    if(BankMaterial)BankMaterial->SetScalarParameterValue(TEXT("RainFilm"),bWetRoads?.92f:0.f);
    FilmOffice=Instance(TEXT("/Game/City/M_EveningOfficeLights.M_EveningOfficeLights"));
    OfficeLights=FilmOffice;
    Canopy=Instance(TEXT("/Game/City/M_Canopy.M_Canopy"));
    Needles=Instance(TEXT("/Game/City/M_Needles.M_Needles"));
    Clothing=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_Walkers.M_Walkers"));
    Forest=Instance(TEXT("/Game/City/M_Forest.M_Forest"));
    Coachwork=Instance(TEXT("/Game/City/M_EveningCoachwork.M_EveningCoachwork"));
    if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/City/M_OfficeGlass.M_OfficeGlass")))
    {
        Reflection=NewObject<UTextureRenderTargetCube>(this);
        Reflection->bHDR=true;
        Reflection->bForceLinearGamma=true;
        Reflection->InitAutoFormat(bDayFilm?384:768);
        Reflection->UpdateResourceImmediate(true);
        OfficeGlass=UMaterialInstanceDynamic::Create(Base,this);
        OfficeGlass->SetTextureParameterValue(TEXT("TownReflection"),Reflection);
        if(Coachwork)Coachwork->SetTextureParameterValue(TEXT("TownReflection"),Reflection);
        ReflectionProbe=NewObject<USceneCaptureComponentCube>(this);
        ReflectionProbe->TextureTarget=Reflection;
        ReflectionProbe->bCaptureEveryFrame=false;
        ReflectionProbe->bCaptureOnMovement=false;
        ReflectionProbe->CaptureSource=ESceneCaptureSource::SCS_SceneColorHDR;
        ReflectionProbe->ShowFlags.SetTranslucency(false);
        ReflectionProbe->SetWorldLocation(FVector(0,-1000,1150));
        ReflectionProbe->RegisterComponent();
    }
    auto* Sun=NewObject<UDirectionalLightComponent>(this);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-30.,-41.,0.));
    Sun->SetIntensity(6.25f);
    Sun->SetLightColor(FLinearColor(1.f,.886f,.741f));
    Sun->SetAtmosphereSunLight(true);
    Sun->SetDynamicShadowDistanceMovableLight(32300.f);
    Sun->SetDynamicShadowCascades(4);
    Sun->SetCascadeDistributionExponent(1.78f);
    Sun->SetShadowBias(.22f);
    Sun->SetShadowSlopeBias(.35f);
    Sun->SetLightSourceAngle(.82f);
    Sun->ContactShadowLengthInWS=true;
    Sun->ContactShadowLength=13.f;
    Sun->ContactShadowCastingIntensity=.68f;
    Sun->RegisterComponent();
    auto* Atmosphere=NewObject<USkyAtmosphereComponent>(this);
    Atmosphere->RegisterComponent();
    FilmClouds=Instance(TEXT("/Game/City/M_DaySky.M_DaySky"));
    if(FilmClouds)
    {
        // Directions are evaluated per pixel, so a distant cube is sufficient
        // for the continuous HDR dome, even when the player moves around.
        auto* Vault=NewMesh();
        Vault->SetCastShadow(false);
        Vault->SetMaterial(0,FilmClouds);
        TMQ::Geometry Dome;
        Dome.box({0,0,0},{7900.,7900.,7900.},0xffffff);
        Upload(Vault,Dome);
    }
    auto* Sky=NewObject<USkyLightComponent>(this);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetIntensity(.96f);
    Sky->SetRealTimeCapture(true);
    Sky->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
    Fog->SetFogDensity(.021f);
    Fog->SetFogHeightFalloff(.13f);
    Fog->SetStartDistance(6400.f);
    Fog->SetFogInscatteringColor(FLinearColor(.54f,.68f,.81f));
    Fog->RegisterComponent();
    {
        TMQ::Geometry Land,Water;
        TMQ::AddLandscape(Land);
        std::erase_if(Land.faces,[&](const TMQ::Face& F)
        {
            if(F.a.z==-1.16&&F.b.z==-1.16&&F.c.z==-1.16){Water.faces.push_back(F);return true;}
            return false;
        });
        Upload(NewMesh(),Land);
        auto* Sheet=NewMesh();
        Sheet->SetCastShadow(false);
        RiverMaterial=Instance(TEXT("/Game/City/M_River.M_River"));
        if(RiverMaterial)Sheet->SetMaterial(0,RiverMaterial);
        Upload(Sheet,Water);
    }
    for(int32 I=0;I<5;++I)
    {
        TMQ::Geometry Hull;
        TMQ::AddRiverBoat(Hull,I);
        Boats.Add(NewMesh());
        if(ReflectionProbe)ReflectionProbe->HideComponent(Boats.Last());
        if(Coachwork)Boats.Last()->SetMaterial(0,Coachwork);
        Upload(Boats.Last(),Hull,false,true);
    }
    FilmSun=Sun;FilmSky=Sky;FilmFog=Fog;
    ClockHands=NewMesh();
    Rebuild(City);
}

void ACityScene::CaptureNeighbourhood()
{
    // Translucency and vehicles are excluded to avoid reading the probe back into itself.
    if(ReflectionProbe)ReflectionProbe->CaptureSceneDeferred();
}

bool ACityScene::ToggleWetRoads()
{
    bWetRoads=!bWetRoads;
    if(BankMaterial)BankMaterial->SetScalarParameterValue(TEXT("RainFilm"),bWetRoads?.92f:0.f);
    GroundMaterial->SetScalarParameterValue(TEXT("RainFilm"),bWetRoads?.92f:0.f);
    if(StreetMaterial)StreetMaterial->SetScalarParameterValue(TEXT("RainFilm"),bWetRoads?1.f:0.f);
    GetWorldTimerManager().SetTimer(ReflectionTimer,this,&ACityScene::CaptureNeighbourhood,.3f,false);
    return bWetRoads;
}

void ACityScene::Rebuild(const TMQ::Simulation& City,FIntPoint Changed)
{
    constexpr int32 Chunk=8;
    const bool Full=Changed.X>TMQ::MapRadius;
    ClearStreetLights();
    RetailLights.Reset();
    for(const auto& B:City.buildings)
    {
        if(B.type!="shop")continue;
        FVector Facing(0.,-1.,0.);
        for(const auto& D:{FIntPoint(0,1),FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,-1)})
        {
            const auto* Neighbour=City.at(B.x+D.X,B.z+D.Y);
            if(Neighbour&&(Neighbour->type=="road"||Neighbour->type=="bridge"))
            {
                Facing=FVector(D.X,D.Y,0.);break;
            }
        }
        const FVector Centre(B.x*1000.,B.z*1000.,0.);
        const FVector Side(-Facing.Y,Facing.X,0.);
        if(B.level==1)
        {
            for(double Offset:{-160.,160.})
            {
                const FVector Bay=Centre+Side*Offset;
                RetailLights.Emplace(Bay+Facing*218.+FVector(0,0,146),Bay+Facing*305.+FVector(0,0,14));
                RetailLights.Emplace(Bay+Facing*104.+FVector(0,0,169),Bay+Facing*86.+FVector(0,0,30));
            }
        }
        else
        {
            RetailLights.Emplace(Centre+Facing*253.+FVector(0,0,183),Centre+Facing*281.+FVector(0,0,20));
            // Light the entrance apron and trees where the curtain wall meets the plaza.
            for(double Sign:{-1.,1.})
            {
                const FVector Soffit=Centre+Side*Sign*231.+Facing*220.+FVector(0,0,290.);
                RetailLights.Emplace(Soffit,Soffit+Facing*103.-FVector(0,0,263.));
            }
            // A staggered pattern leaves entire glass floors unoccupied.
            const int32 Floors=B.level==3?10:5;
            for(int32 K=0;K<Floors;++K)
            {
                if(K>0&&(K+B.x+B.z+64)%3==0)continue;
                const double Top=K==0?237.:234.+K*(B.level==3?179.5:172.);
                const FVector Bay=Centre+Side*((K%2?1.:-1.)*108.)+Facing*(K==0?73.:42.);
                RetailLights.Emplace(Bay+FVector(0,0,Top),Bay+FVector(0,0,Top-149.));
            }
        }
    }
    FlagAnchors=TMQ::FlagSites(City.buildings);
    HallTop=FVector::ZeroVector;
    for(const auto& Site:FlagAnchors)
    {
        const auto* Lot=City.at(FMath::RoundToInt(Site.hoist.x*.1),FMath::RoundToInt(Site.hoist.y*.1));
        if(Lot&&Lot->type=="hall")
        {
            HallTop=WorldPoint(Site.hoist);
            HallFront=(FVector(Lot->x*1000.,Lot->z*1000.,HallTop.Z)-HallTop).GetSafeNormal();
            break;
        }
    }
    for(int X=-24;X<24;X+=Chunk)for(int Y=-24;Y<24;Y+=Chunk)
    {
        // Adjacent roads can change orientation, and a river span may cross a boundary.
        const int32 DX=FMath::Max(0,FMath::Max(X-Changed.X,Changed.X-X-Chunk+1));
        const int32 DY=FMath::Max(0,FMath::Max(Y-Changed.Y,Changed.Y-Y-Chunk+1));
        const bool LongSpan=(DX==0||DY==0)&&TMQ::Ground(Changed.X,Changed.Y)=="water";
        // A through approach checks the exits of the next road, two lots away.
        if(!Full && !LongSpan && (DX>2 || DY>2))continue;
        const FIntPoint Key(X,Y);
        TMQ::Geometry Block;
        TMQ::AddDistrict(Block,City.buildings,X,Y,X+Chunk-1,Y+Chunk-1);
        auto& Lamps=DistrictLamps.FindOrAdd(Key);
        Lamps.Reset();
        for(int32 I=X;I<X+Chunk;++I)for(int32 J=Y;J<Y+Chunk;++J)Picking.Remove(FIntPoint(I,J));
        // Keep only above-ground architecture for optical picking. Terrain, woods
        // and moving cars should never swallow a click intended for an address.
        for(const auto& Face:Block.faces)
        {
            if(Face.color==0xd6d5c9&&FMath::Abs(Face.a.z-2.855)<.001)
                Lamps.AddUnique(WorldPoint(Face.a));
            if(Face.a.z<.18&&Face.b.z<.18&&Face.c.z<.18)continue;
            const FIntPoint Lot(FMath::RoundToInt((Face.a.x+Face.b.x+Face.c.x)/30.),
                                FMath::RoundToInt((Face.a.y+Face.b.y+Face.c.y)/30.));
            const auto* B=City.at(Lot.X,Lot.Y);
            if(!B||B->type=="road"||B->type=="bridge")continue;
            auto& Info=Picking.FindOrAdd(Lot);
            for(const auto& Point : {Face.a,Face.b,Face.c})
            {
                const FVector V=WorldPoint(Point);
                Info.Bounds+=V;
                Info.Vertices.Add(FVector3f(V));
            }
        }
        TMQ::AddWoodlot(Block,City.buildings,X,Y,X+Chunk-1,Y+Chunk-1);
        if(Block.faces.empty()&&!Districts.Contains(Key))continue;
        if(!Districts.Contains(Key))Districts.Add(Key,NewMesh());
        Upload(Districts[Key],Block);
    }
    SetWindTime(WindTime);
    River.rebuild(City.buildings);
    Traffic.rebuild(City.buildings);
    const int32 Count=int32(Traffic.poses.size());
    while(Cars.Num()>Count)
    {
        for(int32 K=0;K<2;++K)
        {
            if(ReflectionProbe)ReflectionProbe->HiddenComponents.Remove(Axles.Last().Get());
            Axles.Last()->DestroyComponent();
            Axles.Pop();
        }
        WheelRadians.Pop();
        if(ReflectionProbe)ReflectionProbe->HiddenComponents.Remove(Cars.Last().Get());
        Cars.Last()->DestroyComponent();Cars.Pop();
    }
    for(int32 I=Cars.Num();I<Count;++I)
    {
        Cars.Add(NewMesh());
        if(ReflectionProbe)ReflectionProbe->HideComponent(Cars[I]);
        Cars[I]->SetMaterial(0,Coachwork);
        TMQ::Geometry Car;
        TMQ::VehicleWheels Wheels;
        TMQ::AddVehicle(Car,Traffic.poses[I].seed,&Wheels);
        Upload(Cars[I],Car,false,true);
        WheelRadians.Add(0.);
        for(double End:{-1.,1.})
        {
            auto* Axle=NewMesh();
            Axle->AttachToComponent(Cars[I],FAttachmentTransformRules::KeepRelativeTransform);
            Axle->SetRelativeLocation(FVector(End*100.*Wheels.offset,0.,100.*Wheels.radius));
            Axle->SetMaterial(0,Coachwork);
            if(ReflectionProbe)ReflectionProbe->HideComponent(Axle);
            Upload(Axle,Wheels.axle,false,true);
            Axles.Add(Axle);
        }
    }
    Sidewalks.rebuild(City.buildings);
    const int32 OnFoot=int32(Sidewalks.poses.size());
    while(Walkers.Num()>OnFoot){Walkers.Last()->DestroyComponent();Walkers.Pop();WalkerSeeds.Pop();Strides.Pop();}
    for(int32 I=0;I<OnFoot;++I)
    {
        if(I==Walkers.Num())
        {
            Walkers.Add(NewMesh());WalkerSeeds.Add(-1);Strides.Add(0.);
            Walkers[I]->SetMaterial(0,Clothing);
            Walkers[I]->SetBoundsScale(1.55f);
        }
        const int32 Seed=Sidewalks.poses[I].seed;
        if(WalkerSeeds[I]==Seed)continue;
        WalkerSeeds[I]=Seed;
        Strides[I]=(Seed%628)*.01;
        TMQ::Geometry Person;
        TMQ::AddWalker(Person,Seed);
        Upload(Walkers[I],Person,true);
    }
    Animate(0.);
    SetDayFrame(CurrentPhase,0);
    // The camera changes the reflected ray per pixel. Only rebuild the six
    // environment faces after a burst of construction or initial light warmup.
    GetWorldTimerManager().SetTimer(ReflectionTimer,this,&ACityScene::CaptureNeighbourhood,Full?2.0f:.7f,false);
}

FIntPoint ACityScene::PickLot(FVector Start,FVector End,FIntPoint Fallback) const
{
    for(const auto& Pair:Picking)
    {
        const FPickMesh& Data=Pair.Value;
        if(!FMath::LineBoxIntersection(Data.Bounds,Start,End,End-Start))continue;
        for(int32 I=0;I<Data.Vertices.Num();I+=3)
        {
            FVector Point,Normal;
            if(FMath::SegmentTriangleIntersection(Start,End,FVector(Data.Vertices[I]),FVector(Data.Vertices[I+1]),
                FVector(Data.Vertices[I+2]),Point,Normal))
            {
                Fallback=Pair.Key;End=Point;
            }
        }
    }
    return Fallback;
}

bool ACityScene::HallView(FVector& Eye,FVector& Target) const
{
    if(HallTop.IsNearlyZero())return false;
    Target=HallTop+FVector(88.,-23.,-97.);
    Eye=Target+FVector(-82.,392.,-146.);
    return true;
}

void ACityScene::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SetWindTime(WindTime+FMath::Min(DeltaSeconds,.1f));
}

void ACityScene::SetWindTime(double Seconds)
{
    WindTime=Seconds;
    if(!FacadeSpill.IsEmpty())UpdateFacadeSpill();
    // Clocked independently of taxes and traffic. Film export supplies an
    // explicit sample time so the architectural choreography is repeatable.
    if(FilmOffice)FilmOffice->SetScalarParameterValue(TEXT("ShowSeconds"),float(Seconds));
    if(OfficeGlass)OfficeGlass->SetScalarParameterValue(TEXT("ShowSeconds"),float(Seconds));
    if(RiverMaterial)RiverMaterial->SetScalarParameterValue(TEXT("FlowSeconds"),float(Seconds));
    if(Canopy)Canopy->SetScalarParameterValue(TEXT("WindSeconds"),float(Seconds));
    if(Needles)Needles->SetScalarParameterValue(TEXT("WindSeconds"),float(Seconds));
    if(bMetropolis)UpdateMetropolis(Seconds);
    if(!Flags)return;
    TMQ::UpdateVietnamFlags(Fabric,FlagAnchors,WindTime);
    const int32 Count=int32(Fabric.vertices.size());
    if(!Count)
    {
        if(Flags->GetNumSections())Flags->ClearAllMeshSections();
        FlagPositions.Reset();
        return;
    }
    const bool NewTopology=Count!=FlagPositions.Num();
    FlagPositions.SetNumUninitialized(Count);
    FlagNormals.SetNumUninitialized(Count);
    FlagTangents.SetNumUninitialized(Count);
    for(int32 I=0;I<Count;++I)
    {
        const auto& V=Fabric.vertices[I];
        FlagPositions[I]=WorldPoint(V.position);
        FlagNormals[I]=FVector(V.normal.x,V.normal.y,V.normal.z);
        FlagTangents[I]=FProcMeshTangent(FVector(V.tangent.x,V.tangent.y,V.tangent.z),false);
    }
    if(!NewTopology)
    {
        Flags->UpdateMeshSection(0,FlagPositions,FlagNormals,{},{},FlagTangents);
        return;
    }
    TArray<int32> Order;
    TArray<FColor> Dyes;
    TArray<FVector2D> UV;
    Order.Reserve(int32(Fabric.indices.size()));
    for(size_t I=0;I<Fabric.indices.size();I+=3)
    {
        Order.Add(Fabric.indices[I]);Order.Add(Fabric.indices[I+2]);Order.Add(Fabric.indices[I+1]);
    }
    for(const auto& V:Fabric.vertices)
    {
        UV.Emplace(V.u,V.v);
        const FColor Dye(uint8(V.color>>16),uint8(V.color>>8),uint8(V.color),255);
        Dyes.Add(FLinearColor::FromSRGBColor(Dye).ToFColor(false));
    }
    Flags->CreateMeshSection(0,FlagPositions,Order,FlagNormals,UV,Dyes,FlagTangents,false);
}

#if !UE_BUILD_SHIPPING
void ACityScene::ReadCarLocations(TArray<FVector>& Out) const
{
    Out.Reset(Cars.Num());
    for(const auto& Car:Cars)Out.Add(Car->GetComponentLocation());
}
#endif

void ACityScene::Animate(double Seconds)
{
    Sidewalks.update(Seconds);
    for(int32 I=0;I<Walkers.Num();++I)
    {
        const auto& Pose=Sidewalks.poses[I];
        const FRotator Facing(0,Pose.yaw,0);
        const FVector Origin(Pose.x*100.,Pose.y*100.,14.7);
        const double Moved=Seconds>0.?FVector::Dist2D(Origin,Walkers[I]->GetComponentLocation()):0.;
        Strides[I]=FMath::Fmod(Strides[I]+Moved*(2.*UE_DOUBLE_PI/71.),2.*UE_DOUBLE_PI);
        const double Activity=Seconds>0.?FMath::Clamp(Moved/(Seconds*57.),0.,1.):0.;
        const FVector Swing=Facing.Vector()*(FMath::Sin(Strides[I])*Activity*14.8);
        Walkers[I]->SetCustomPrimitiveDataVector3(0,FVector(Swing.X,Swing.Y,FMath::Cos(Strides[I])*Activity*4.5));
        Walkers[I]->SetWorldLocationAndRotation(Origin+FVector(0,0,FMath::Abs(FMath::Sin(Strides[I]))*Activity*.93),Facing);
    }
    Traffic.update(Seconds);
    if(SignalMaterial&&(PhaseX!=Traffic.signal(true)||PhaseY!=Traffic.signal(false)))
    {
        PhaseX=Traffic.signal(true);PhaseY=Traffic.signal(false);
        SignalMaterial->SetScalarParameterValue(TEXT("SignalX"),float(PhaseX));
        SignalMaterial->SetScalarParameterValue(TEXT("SignalY"),float(PhaseY));
    }
    for(int32 I=0;I<Cars.Num();++I)
    {
        const auto& Pose=Traffic.poses[I];
        const FVector Position(Pose.x*100.,Pose.y*100.,(TMQ::RoadHeight+.002)*100.);
        const double Travel=Seconds>0.?FVector::Dist2D(Position,Cars[I]->GetComponentLocation()):0.;
        if(Travel>.0001)
        {
            const double Radius=Axles[2*I]->GetRelativeLocation().Z;
            WheelRadians[I]=FMath::Fmod(WheelRadians[I]-Travel/Radius,2.*UE_DOUBLE_PI);
            const FRotator Spin(FMath::RadiansToDegrees(WheelRadians[I]),0.,0.);
            Axles[2*I]->SetRelativeRotation(Spin);
            Axles[2*I+1]->SetRelativeRotation(Spin);
        }
        Cars[I]->SetWorldLocationAndRotation(Position,FRotator(0,Pose.yaw,0));
    }
    River.update(Seconds);
    for(int32 I=0;I<Boats.Num();++I)
    {
        static const FName Centers[]={TEXT("Boat0"),TEXT("Boat1"),TEXT("Boat2"),TEXT("Boat3"),TEXT("Boat4")};
        static const FName Headings[]={TEXT("BoatDir0"),TEXT("BoatDir1"),TEXT("BoatDir2"),TEXT("BoatDir3"),TEXT("BoatDir4")};
        if(I>=int32(River.poses.size()))
        {
            Boats[I]->SetVisibility(false);
            if(RiverMaterial)RiverMaterial->SetVectorParameterValue(Centers[I],FLinearColor(9900,9900,0,0));
            continue;
        }
        const auto& Pose=River.poses[I];
        Boats[I]->SetVisibility(true);
        const FRotator Heading(0,Pose.yaw,0);
        Boats[I]->SetWorldLocationAndRotation(FVector(Pose.x*100.,Pose.y*100.,-116.),Heading);
        if(RiverMaterial)
        {
            const FVector Dir=Heading.Vector();
            RiverMaterial->SetVectorParameterValue(Centers[I],FLinearColor(Pose.x,Pose.y,0.,0.));
            RiverMaterial->SetVectorParameterValue(Headings[I],FLinearColor(Dir.X,Dir.Y,0.,0.));
        }
    }
}

