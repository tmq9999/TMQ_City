#include "CityScene.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

bool ACityScene::ClockView(FVector& Eye, FRotator& Rotation) const
{
    if(HallTop.IsNearlyZero())return false;
    const FRotator Facing=HallFront.Rotation();
    Eye=HallTop+Facing.RotateVector(FVector(1254.,-2606.,0.));
    Eye.Z=95.;
    Rotation=FRotator(7.67+FMath::RadiansToDegrees(FMath::Atan((HallTop.Z-1288.)/2890.)),106.34+Facing.Yaw,0.);
    return true;
}

void ACityScene::ClearStreetLights()
{
    for(auto& Light:FilmSpots)if(IsValid(Light))Light->DestroyComponent();
    FilmSpots.Reset();
    FilmCandela.Reset();
    FacadeSpill.Reset();
    bLightsReady=false;
}

void ACityScene::UpdateFacadeSpill()
{
    // Match the chromatic sweep on the glazing at street level. Real light
    // reaches the benches, trees and passing vehicles under each canopy.
    for(const auto& Entry:FacadeSpill)
    {
        const double A=2.*UE_DOUBLE_PI*(WindTime/12.+Entry.Value);
        const float Violet=FMath::SmoothStep(-.43f,.84f,float(FMath::Sin(A)));
        const float Gold=FMath::SmoothStep(.35f,.95f,float(FMath::Cos(A+.56)));
        const auto Cool=FMath::Lerp(FLinearColor(.12f,.48f,1.f),FLinearColor(.84f,.14f,1.f),Violet);
        FilmSpots[Entry.Key]->SetLightColor(FMath::Lerp(Cool,FLinearColor(1.f,.51f,.19f),Gold));
    }
}

void ACityScene::SetupFilmLights()
{
    auto AddSpot=[this](FVector Origin,FVector Target,FLinearColor Tint,float Power,float Inner,float Outer,float Radius,
                        USceneComponent* Parent=nullptr)
    {
        auto* Light=NewObject<USpotLightComponent>(this);
        Light->SetupAttachment(Parent?Parent:RootComponent.Get());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocationAndRotation(Origin,(Target-Origin).Rotation());
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(0.f);
        Light->SetLightColor(Tint);
        Light->SetInnerConeAngle(Inner);
        Light->SetOuterConeAngle(Outer);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(6.f);
        Light->SetSoftSourceRadius(12.f);
        Light->SetCastShadows(false);
        Light->SetMaxDrawDistance(Parent?8500.f:17400.f);
        Light->SetMaxDistanceFadeRange(2300.f);
        Light->RegisterComponent();
        FilmSpots.Add(Light);
        FilmCandela.Add(Power);
    };
    const FLinearColor Amber(1.f,.604f,.293f);
    for(const auto& Block:DistrictLamps)for(const FVector& P:Block.Value)
    {
        const double DX=P.X-1000.*FMath::RoundToDouble(P.X/1000.);
        const double DY=P.Y-1000.*FMath::RoundToDouble(P.Y/1000.);
        const bool AcrossX=FMath::Abs(FMath::Abs(DX)-260.2)<1.;
        AddSpot(P-FVector(0,0,5),P-FVector(AcrossX?DX*.46:0.,AcrossX?0.:DY*.46,285.),
                FLinearColor(1.f,.707f,.443f),30.f,31.f,65.f,760.f);
    }
    const FVector Dial=HallTop-FVector(0.,0.,624.);
    if(!HallTop.IsNearlyZero())
    {
        const FVector Side(-HallFront.Y,HallFront.X,0.);
        for(const FVector& Axis:{HallFront,-HallFront,Side,-Side})
            AddSpot(Dial+Axis*269.-FVector(0,0,143),Dial+Axis*111.,Amber,15.f,18.f,48.f,454.f);
        AddSpot(HallTop+FVector(120.,-170.,-209.),HallTop+FVector(89.,-15.,-76.),
                FLinearColor(1.f,.844f,.684f),17.f,21.f,46.f,400.f);
        const FVector Base(HallTop.X,HallTop.Y,0.);
        auto Local=[&](double X,double Y,double Z){return Base+HallFront*X+Side*Y+FVector(0,0,Z);};
        AddSpot(Local(466.,-82.,319.),Local(195.,0.,215.),Amber,24.f,23.f,52.f,565.f);
        for(double Sign:{-1.,1.})for(double X:{111.,-230.})
            AddSpot(Local(X,533.*Sign,33.),Local(X,426.*Sign,242.),Amber,9.4f,18.f,41.f,504.f);
    }
    for(const auto& Fixture:RetailLights)
    {
        const bool Plaza=Fixture.Key.Z==290.&&Fixture.Value.Z<30.;
        const bool Interior=Fixture.Key.Z>155.;
        if(Plaza)
        {
            const double X=FMath::RoundToDouble(Fixture.Key.X*.001);
            const double Y=FMath::RoundToDouble(Fixture.Key.Y*.001);
            const double Phase=-.64*(X*.118-Y*.079)-.041+.31*((Fixture.Key.X-X*1000.)*.00023+(Fixture.Key.Y-Y*1000.)*.00019);
            FacadeSpill.Emplace(FilmSpots.Num(),Phase);
            AddSpot(Fixture.Key,Fixture.Value,FLinearColor(.52f,.74f,1.f),46.f,26.f,64.f,675.f);
            continue;
        }
        AddSpot(Fixture.Key,Fixture.Value,Interior?FLinearColor(1.f,.745f,.489f):Amber,
                Interior?13.8f:12.5f,26.f,Interior?70.f:53.f,Interior?309.f:355.f);
    }
    for(auto& Car:Cars)
    {
        const FBox Bounds=Car->CalcBounds(FTransform::Identity).GetBox();
        const double Nose=Bounds.Max.X+3.;
        AddSpot(FVector(Nose,0.,38.),FVector(Nose+339.,0.,4.),FLinearColor(1.f,.928f,.773f),
                21.f,13.f,32.f,688.f,Car);
    }
    UpdateFacadeSpill();
    bLightsReady=true;
    UE_LOG(LogTemp,Display,TEXT("TMQ film lighting: %d spotlights, %d cars, clock at %s"),
           FilmSpots.Num(),Cars.Num(),*Dial.ToString());
}

void ACityScene::SetLightPreset(int32 Index)
{
    // These are purely visual settings. No calendar, tax or traffic time advances.
    constexpr float Phases[]={.63f,.748f,.821f,.951f,.126f};
    SetDayFrame(Phases[FMath::Clamp(Index,0,4)],0);
    CaptureNeighbourhood();
    GetWorldTimerManager().SetTimer(ReflectionTimer,this,&ACityScene::CaptureNeighbourhood,.38f,false);
}

void ACityScene::SetDayFrame(float Phase,int32 Frame)
{
    if(!FilmClouds||!FilmOffice||!Coachwork||!ClockHands)
    {
        UE_LOG(LogTemp,Error,TEXT("Missing city materials. Run Tools/RefreshCityArt.py."));
        if(bDayFilm)FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    CurrentPhase=Phase;
    // Spend more screen time at both ends of the solar arc. The clock hands,
    // cast shadows, sky disk and dusk lighting use this same accelerated hour.
    const double Hour=5.39+14.26*Phase-FMath::Sin(2.*UE_DOUBLE_PI*Phase)+.38*FMath::Sin(UE_DOUBLE_PI*Phase);
    const double Angle=(Hour-6.)*UE_DOUBLE_PI/12.;
    const FVector East=FRotator(0.,101.5,0.).Vector();
    const FVector Noon=FRotator(62.,11.5,0.).Vector();
    const FVector SunDir=East*FMath::Cos(Angle)+Noon*FMath::Sin(Angle);
    const float Alt=float(SunDir.Z);
    const float Night=1.f-FMath::SmoothStep(-.122f,.126f,Alt);
    const float Day=FMath::SmoothStep(-.045f,.30f,Alt);
    const float Twilight=FMath::SmoothStep(-.145f,.005f,Alt)*(1.f-FMath::SmoothStep(.02f,.31f,Alt));
    const FLinearColor Solar(SunDir.X,SunDir.Y,SunDir.Z,1.f);
    FilmClouds->SetVectorParameterValue(TEXT("SunVector"),Solar);
    if(OfficeGlass)OfficeGlass->SetVectorParameterValue(TEXT("SunVector"),Solar);
    if(FlagCloth)FlagCloth->SetVectorParameterValue(TEXT("SunVector"),Solar);
    FilmClouds->SetScalarParameterValue(TEXT("DayPhase"),Phase);
    FilmSun->SetWorldRotation((-SunDir).Rotation());
    FilmSun->SetIntensity(6.05f*FMath::SmoothStep(-.012f,.215f,Alt));
    FilmSun->SetLightColor(FMath::Lerp(FLinearColor(1.f,.31f,.092f),FLinearColor(1.f,.899f,.786f),Day));
    FilmSky->SetIntensity(1.10f-.06f*Day+.31f*Twilight+.91f*Night);
    FilmFog->SetFogDensity(.021f+.008f*Twilight);
    FilmFog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.027f,.044f,.102f),FLinearColor(.54f,.68f,.81f),Day)
                                    +FLinearColor(.57f,.227f,.082f)*Twilight);
    GroundMaterial->SetScalarParameterValue(TEXT("NightGlow"),Night);
    Coachwork->SetScalarParameterValue(TEXT("NightGlow"),Night);
    FilmOffice->SetScalarParameterValue(TEXT("NightGlow"),Night);
    if(OfficeGlass)OfficeGlass->SetScalarParameterValue(TEXT("NightGlow"),Night);
    if(Canopy)Canopy->SetScalarParameterValue(TEXT("NightGlow"),Night);
    if(Needles)Needles->SetScalarParameterValue(TEXT("NightGlow"),Night);
    if(Forest)Forest->SetScalarParameterValue(TEXT("NightGlow"),Night);
    const float Power=FMath::SmoothStep(.27f,.48f,Night);
    if(Power>0.f&&!bLightsReady)SetupFilmLights();
    if(Power<=0.f&&bLightsReady&&!bDayFilm)ClearStreetLights();
    for(int32 I=0;I<FilmSpots.Num();++I)FilmSpots[I]->SetIntensity(FilmCandela[I]*Power);
    TMQ::Geometry Hands;
    const FVector Side(-HallFront.Y,HallFront.X,0.);
    if(!HallTop.IsNearlyZero())for(const FVector& Axis:{HallFront,-HallFront,Side,-Side})
    {
        const bool Front=FMath::Abs(FVector::DotProduct(Axis,HallFront))>.5;
        const FVector Centre=HallTop-FVector(0,0,624.)+Axis*(Front?113.4:117.4);
        auto Hand=[&](double Turn,double Length,double Width,double Lift)
        {
            const FVector Base=Centre+Axis*Lift;
            const FVector Tip=Base+Length*(FVector(Axis.Y,-Axis.X,0)*FMath::Sin(Turn)+FVector::UpVector*FMath::Cos(Turn));
            Hands.beam({Base.X*.01,Base.Y*.01,Base.Z*.01},{Tip.X*.01,Tip.Y*.01,Tip.Z*.01},Width,0x19232a);
        };
        Hand(Hour*UE_DOUBLE_PI/6.,37.,.061,2.);
        Hand(Hour*UE_DOUBLE_PI*2.,47.,.044,6.);
    }
    Upload(ClockHands,Hands);
    if(bDayFilm&&Frame%4==0)CaptureNeighbourhood();
}
