#include "MayorController.h"
#include "CityScene.h"
#include "CityHUD.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "InputCoreTypes.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr double MonthSeconds=18.;
FString SavePath(bool bAuto)
{
    return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SaveGames"),bAuto?TEXT("Auto.tmq"):TEXT("VinhAn.tmq"));
}
std::string Std(const FString& S){return std::string(TCHAR_TO_UTF8(*S));}
}

AMayorController::AMayorController() : City(TMQ::Ground)
{
    bAutoManageActiveCameraTarget=false;
    bShowMouseCursor=true;
    DefaultMouseCursor=EMouseCursor::Default;
}
void AMayorController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    FInputModeGameAndUI Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    SetInputMode(Mode);
    City.seed(TMQ::InitialTown());
    Refresh();
    Lens=GetWorld()->SpawnActor<ACameraActor>();
    auto* Camera=Lens->GetCameraComponent();
    Camera->SetFieldOfView(62.f);
    Camera->bConstrainAspectRatio=false;
    Camera->PostProcessSettings.bOverride_VignetteIntensity=true;
    Camera->PostProcessSettings.VignetteIntensity=.235f;
    Camera->PostProcessSettings.bOverride_AutoExposureBias=true;
    Camera->PostProcessSettings.AutoExposureBias=0.f;
    Camera->PostProcessSettings.bOverride_BloomIntensity=true;
    Camera->PostProcessSettings.BloomIntensity=.34f;
    Camera->PostProcessSettings.bOverride_AmbientOcclusionIntensity=true;
    Camera->PostProcessSettings.AmbientOcclusionIntensity=1.17f;
    Camera->PostProcessSettings.bOverride_AmbientOcclusionRadius=true;
    Camera->PostProcessSettings.AmbientOcclusionRadius=49.f;
    Camera->PostProcessSettings.bOverride_AmbientOcclusionQuality=true;
    Camera->PostProcessSettings.AmbientOcclusionQuality=85.f;
    Camera->PostProcessSettings.bOverride_ColorSaturation=true;
    Camera->PostProcessSettings.ColorSaturation=FVector4(1.,1.,1.,.969);
    Camera->PostProcessSettings.bOverride_ColorGamma=true;
    Camera->PostProcessSettings.ColorGamma=FVector4(1.,1.,1.,1.035);
    Camera->PostProcessSettings.bOverride_ScreenSpaceReflectionQuality=true;
    Camera->PostProcessSettings.ScreenSpaceReflectionQuality=86.f;
    Camera->PostProcessSettings.bOverride_ScreenSpaceReflectionMaxRoughness=true;
    Camera->PostProcessSettings.ScreenSpaceReflectionMaxRoughness=.55f;
    ResetCamera();
    SetViewTarget(Lens);
    Scene=GetWorld()->SpawnActor<ACityScene>();
#if !UE_BUILD_SHIPPING
    bDayTest=FParse::Param(FCommandLine::Get(),TEXT("TMQDayTest"));
    bMetroTest=FParse::Param(FCommandLine::Get(),TEXT("TMQMetroTest"));
    bMetroFilm=bMetroTest||FParse::Param(FCommandLine::Get(),TEXT("TMQMetroFilm"));
    bTowerFilm=bMetroFilm||FParse::Param(FCommandLine::Get(),TEXT("TMQTowerFilm"));
    bBoatFilm=!bTowerFilm&&FParse::Param(FCommandLine::Get(),TEXT("TMQBoatFilm"));
    bDayTest=bDayTest&&!bTowerFilm&&!bBoatFilm;
    bDayFilm=bDayTest||bTowerFilm||bBoatFilm||FParse::Param(FCommandLine::Get(),TEXT("TMQDayFilm"));
    if(bDayFilm)
    {
        // Lock the shot to the original town plan, independent of later saves.
        Scene->Initialize(City,true);
        SmokeTime=0.;Speed=0;bStreetView=true;bShowMouseCursor=false;
        Scene->SetActorTickEnabled(false);
        if(bMetroFilm)SetQuayView(true);
        else if(bTowerFilm)InspectSkyline();
        else if(bBoatFilm)
        {
            for(int32 Step=0;Step<197;++Step)Scene->Animate(.1);
            AimAtBoat(0.);
        }
        else InspectClock();
        Camera->PostProcessSettings.BloomIntensity=bMetroFilm?1.17f:bTowerFilm?.38f:.44f;
        Camera->PostProcessSettings.VignetteIntensity=.235f;
        Camera->PostProcessSettings.ColorSaturation=FVector4(1.,1.,1.,.98);
        FilmDirectory=FPaths::Combine(FPaths::ScreenShotDir(),bMetroTest?TEXT("MetroTest"):bMetroFilm?TEXT("MetroFilm"):
            bBoatFilm?TEXT("BoatFilm"):bTowerFilm?TEXT("TowerFilm"):
            bDayTest?TEXT("DayTest"):TEXT("DayFilm"));
        IFileManager::Get().MakeDirectory(*FilmDirectory,true);
        // A raw frame avoids synchronously compressing hundreds of full HD PNGs.
        // Only this isolated movie process owns the viewport capture delegate.
        if(!bDayTest&&!bMetroTest)
            UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this,[this](int32 W,int32 H,const TArray<FColor>& Pixels)
            {
                const FString Name=FString::Printf(TEXT("VinhAn%04d.bmp"),PendingShot);
                const FString File=FPaths::Combine(FilmDirectory,Name);
                if(!FFileHelper::CreateBitmap(*File,W,H,Pixels.GetData()))
                {
                    UE_LOG(LogTemp,Error,TEXT("Could not write film frame %s"),*File);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                }
            });
        Scene->SetDayFrame(bTowerFilm?.951f:bBoatFilm?.63f:0.f,0);
        return;
    }
#endif
    Scene->Initialize(City);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TMQSmoke"))) {SmokeTime=0.;Speed=0;}
    bStreetReview=FParse::Param(FCommandLine::Get(),TEXT("TMQStreetReview"));
    bHarbourReview=FParse::Param(FCommandLine::Get(),TEXT("TMQHarbourReview"));
    bLookReview=FParse::Param(FCommandLine::Get(),TEXT("TMQLookReview"));
    bFlagFilm=FParse::Param(FCommandLine::Get(),TEXT("TMQFlagFilm"));
    bStreetFilm=FParse::Param(FCommandLine::Get(),TEXT("TMQStreetFilm"));
    bReviewCampaign=FParse::Param(FCommandLine::Get(),TEXT("TMQCampaignReview"));
    if(bReviewCampaign)
    {
        Speed=0;SmokeTime=0.;bShowMouseCursor=false;
        IFileManager::Get().MakeDirectory(*FPaths::Combine(FPaths::ScreenShotDir(),TEXT("CampaignReview")),true);
    }
    if(bHarbourReview)
    {
        Speed=0;SmokeTime=0.;bShowMouseCursor=false;
        Scene->SetActorTickEnabled(false);
        IFileManager::Get().MakeDirectory(*FPaths::Combine(FPaths::ScreenShotDir(),TEXT("HarbourReview")),true);
        InspectSkyline();
    }
    if(bStreetReview||bFlagFilm||bStreetFilm||bLookReview)
    {
        SmokeTime=0.;Speed=0;
        Scene->SetActorTickEnabled(false);
        IFileManager::Get().MakeDirectory(*FPaths::Combine(FPaths::ScreenShotDir(),bLookReview?TEXT("LookReview"):TEXT("StreetReview")),true);
        if(bFlagFilm)InspectFlag();else StreetCamera(bStreetFilm?1:0);
        if(bStreetFilm)
        {
            Scene->Animate(1.);
            Scene->Animate(1.);
            Scene->Animate(1.);
        }
    }
#endif
    if(SmokeTime<0. && IFileManager::Get().FileExists(*SavePath(true)))
    {
        LoadCity(true);
        if(bWarning){Speed=0;Panel=TEXT("menu");}
        else
        {
            bAwaitingResume=true;
            Alert(TEXT("Đã khôi phục thành phố. Xe đang chạy. Nhấn phím cách để tiếp tục lịch."));
        }
    }
#if !UE_BUILD_SHIPPING
    bVerifyTraffic=FParse::Param(FCommandLine::Get(),TEXT("TMQTrafficCheck"));
    if(bVerifyTraffic)
    {
        RestoredMonth=City.month;
        Scene->ReadCarLocations(PreviousCars);
    }
#endif
    UE_LOG(LogTemp,Display,TEXT("TMQ City ready: %d residents, %d occupied tiles."),City.population,int32(City.buildings.size()));
}
void AMayorController::SetQuayView(bool Visible)
{
    if(Visible==bQuayView)return;
    bQuayView=Visible;
    auto* Camera=Lens->GetCameraComponent();
    Camera->SetFieldOfView(Visible?84.f:62.f);
    Camera->PostProcessSettings.BloomIntensity=Visible?1.17f:.34f;
    bShowMouseCursor=!Visible;
    Cancel();
    if(Visible)
    {
        bStreetView=true;bHoverTile=false;
        Lens->SetActorLocationAndRotation(ACityScene::MetropolisOrigin()+FVector(6400.,0.,655.),FRotator(4.9,180.,0.));
        Scene->SetLightPreset(3);
        Scene->SetMetropolis(true);
    }
    else
    {
        Scene->SetMetropolis(false);
        Scene->SetLightPreset(LightPreset);
        ResetCamera();
    }
}

void AMayorController::ResetCamera()
{
    bStreetView=false;bStreetPaused=false;StreetAngle=0;
    Focus=FVector(-550.,200.,414.);
    Heading=-122.8;Elevation=25.5;Distance=DesiredDistance=12600.;
    const FRotator Rotation(-Elevation,Heading,0);
    Lens->SetActorLocationAndRotation(Focus-Rotation.Vector()*Distance,Rotation);
}
void AMayorController::StreetCamera(int32 View)
{
    // Street photographs use the same orbit rig as the management camera.
    Cancel();bStreetView=true;bHoverTile=false;
    const bool Frontier=City.at(-1,0)==nullptr||City.at(-1,0)->type!="hall";
    const FVector Viewpoint=Frontier?FVector(443.,-154.,148.):
        View==0?FVector(-566.,1820.,111.):View==1?FVector(-2740.,3390.,185.):
        View==2?FVector(3020.,1190.,1930.):View==3?FVector(7630.,5250.,1390.):FVector(-1125.,-976.,204.);
    const FRotator R=Frontier?FRotator(2.,-169.,0.):
        View==0?FRotator(1.1,-175.,0.):View==1?FRotator(-1.,-104.,0.):
        View==2?FRotator(-10.,-154.,0.):View==3?FRotator(-9.,-139.,0.):FRotator(-3.1,-1.,0.);
    Heading=R.Yaw;Elevation=-R.Pitch;
    Distance=DesiredDistance=View<2||View==4||Frontier?1300.:3950.;
    Focus=Viewpoint+R.Vector()*Distance;
    Lens->SetActorLocationAndRotation(Viewpoint,R);
}
void AMayorController::InspectClock()
{
    FVector Eye;
    FRotator R;
    if(!Scene->ClockView(Eye,R))return;
    Cancel();bStreetView=true;bHoverTile=false;
    Heading=R.Yaw;Elevation=-R.Pitch;
    Distance=DesiredDistance=2200.;
    Focus=Eye+R.Vector()*Distance;
    Lens->SetActorLocationAndRotation(Eye,R);
}
void AMayorController::InspectFlag()
{
    FVector Eye;
    if(!Scene->HallView(Eye,Focus))return;
    Cancel();bStreetView=true;bHoverTile=false;
    const FRotator R=(Focus-Eye).Rotation();
    Heading=R.Yaw;Elevation=-R.Pitch;
    Distance=DesiredDistance=FVector::Distance(Focus,Eye);
    Lens->SetActorLocationAndRotation(Eye,R);
}
void AMayorController::InspectSkyline()
{
    // Prefer a selected address. With no selection, frame the tallest office.
    const auto* Target=Panel==TEXT("lot")?City.at(Selected.X,Selected.Y):nullptr;
    if(!Target)
    {
        for(const auto& B:City.buildings)
            if(B.type=="shop"&&(!Target||B.level>Target->level))Target=&B;
    }
    const int32 Tier=Target&&Target->type=="shop"?Target->level:1;
    Cancel();bStreetView=true;bHoverTile=false;
    if(Target)FocusTile(Target->x,Target->z);
    Focus.Z=Tier==3?1090.:Tier==2?630.:275.;
    Heading=-116.;Elevation=6.;
    Distance=DesiredDistance=Tier==3?3950.:1950.;
    const FRotator Rotation(-Elevation,Heading,0.);
    Lens->SetActorLocationAndRotation(Focus-Rotation.Vector()*Distance,Rotation);
}
void AMayorController::FocusTile(double X,double Y)
{
    Focus.X=FMath::Clamp(X*1000.,-23000.,23000.);
    Focus.Y=FMath::Clamp(Y*1000.,-23000.,23000.);
}
void AMayorController::UpdateCamera(float DeltaSeconds)
{
    FVector2D Delta=Pointer-Previous;
    const bool Right=IsInputKeyDown(EKeys::RightMouseButton);
    const bool Middle=IsInputKeyDown(EKeys::MiddleMouseButton);
    if(WasInputKeyJustPressed(EKeys::RightMouseButton)||WasInputKeyJustPressed(EKeys::MiddleMouseButton))
    {
        bOrbit=Right;bPanning=Middle;
        bMoved=false;Origin=Pointer;Delta=FVector2D::ZeroVector;
    }
    if((Right||Middle)&&(Pointer-Origin).SizeSquared()>16.)bMoved=true;
    if(bMoved && bOrbit && Right)
    {
        Heading+=Delta.X*.32;
        Elevation=FMath::Clamp(Elevation-Delta.Y*.22,bStreetView?-28.:12.,78.);
    }
    if(WasInputKeyJustReleased(EKeys::RightMouseButton))
    {
        if(!bMoved)Cancel();
        bOrbit=false;
    }
    if(!Middle)bPanning=false;
    auto Down=[this](FKey Key){return IsInputKeyDown(Key)?1.:0.;};
    if(bStreetView)Focus.Z=FMath::Clamp(Focus.Z+(Down(EKeys::PageUp)-Down(EKeys::PageDown))*DeltaSeconds*670.,80.,5200.);
    Heading+=(Down(EKeys::E)-Down(EKeys::Q))*DeltaSeconds*65.;
    const FVector Forward=FRotator(0,Heading,0).Vector(),Side(-Forward.Y,Forward.X,0.);
    Focus+=(Forward*(Down(EKeys::W)-Down(EKeys::S))+Side*(Down(EKeys::D)-Down(EKeys::A)))*
        Distance*DeltaSeconds*(Down(EKeys::LeftShift)?.98:.48);
    if(bPanning&&bMoved)
    {
        int32 PixelWidth=0,PixelHeight=0;GetViewportSize(PixelWidth,PixelHeight);
        Focus+=(Forward*Delta.Y/FMath::Max(.19,FMath::Sin(FMath::DegreesToRadians(Elevation)))-Side*Delta.X)*
            (Distance*1.2/FMath::Max(PixelWidth,1));
    }
    FocusTile(Focus.X/1000.,Focus.Y/1000.);
    if(WasInputKeyJustPressed(EKeys::MouseScrollUp))DesiredDistance*=.84;
    if(WasInputKeyJustPressed(EKeys::MouseScrollDown))DesiredDistance/=.84;
    DesiredDistance=FMath::Clamp(DesiredDistance,bStreetView?235.:1900.,46500.);
    Distance=FMath::FInterpTo(Distance,DesiredDistance,DeltaSeconds,11.);
    const FRotator Rotation(-Elevation,Heading,0);
    FVector Location=Focus-Rotation.Vector()*Distance;
    if(bStreetView)Location.Z=FMath::Max(Location.Z,95.);
    Lens->SetActorLocationAndRotation(Location,Rotation);
    Previous=Pointer;
}
void AMayorController::Refresh()
{
    Summary=City.stats();
    Objective=City.objective();
    for(const auto& Region:City.regions)
    {
        auto& View=RegionalViews[Region.id];
        View.Offer=TMQ::DescribeTreaty(City,Region.id);
        View.AllyRevenue=City.regionYield(Region,true,Summary);
        View.MilitaryRevenue=City.regionYield(Region,false,Summary);
        View.CanAttack=City.canAttack(Region.id).empty();
    }
    const int32 Pending=City.nextChapter();
    StoryReady=Pending<TMQ::ChapterCount && City.chapterLock(Pending).empty();
    ChapterTitle=TextOf(Pending==TMQ::ChapterCount?TMQ::EndingTitle(City):TMQ::ReadChapter(City,Pending).title);
    StoryIndex=FMath::Clamp(StoryIndex,0,TMQ::ChapterCount-1);
    Story=TMQ::ReadChapter(City,StoryIndex);
    StoryGate=TextOf(City.chapterLock(StoryIndex));
}
void AMayorController::OpenBook(int32 Index)
{
    Cancel();
    Panel=TEXT("story");
    StoryIndex=FMath::Clamp(Index,0,TMQ::ChapterCount-1);
    bOrbit=bPanning=false;
    MessageTime=0.;
    Refresh();
    if(StoryGate.IsEmpty())for(int32 I=0;I<2;++I)
    {
        // Compute once, off the live state. The preview uses the same rules as a vote.
        auto Trial=City;
        const auto Error=Trial.decide(StoryIndex,I+1);
        if(Error.empty())
        {
            const auto After=Trial.stats();
            StoryForecast[I]=FString::Printf(TEXT("Sau quyết định    %d%% hài lòng     %+d / tháng     %d chỗ ở"),
                After.happiness,After.balance,After.capacity);
        }
        else StoryForecast[I]=TextOf(Error);
    }
}
void AMayorController::Alert(const FString& Text,bool bError)
{
    MessageTime=4.5;Notice=Text;bWarning=bError;
}
void AMayorController::Cancel()
{
    Panel.Empty();Group.Empty();Tool.Empty();Hint.Empty();bPainting=false;
    bConfirmWithdrawal=false;
}
void AMayorController::SaveCity(bool bAuto)
{
#if !UE_BUILD_SHIPPING
    if(bVerifyTraffic||bDayFilm||bReviewCampaign)return;
#endif
    const FString File=SavePath(bAuto),Temp=File+TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    const FString Data=TextOf(City.save());
    if(FFileHelper::SaveStringToFile(Data,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        && IFileManager::Get().Move(*File,*Temp,true,true))
    {
        if(!bAuto)Alert(TEXT("Đã lưu Vĩnh An."));
    }else Alert(TEXT("Không thể ghi bản lưu. Kiểm tra thư mục Saved/SaveGames."),true);
}
void AMayorController::LoadCity(bool bAuto)
{
    FString Data;
    if(!FFileHelper::LoadFileToString(Data,*SavePath(bAuto)) || !City.load(Std(Data)))
    {
        Alert(TEXT("Chưa có bản lưu hợp lệ ở ô này."),true);return;
    }
    Cancel();Refresh();ResetCamera();Scene->Rebuild(City);
    Elapsed=0;Speed=LastSpeed=1;bAwaitingResume=false;Alert(TEXT("Đã khôi phục thành phố."));
}
void AMayorController::RunCommand(const FString& Action)
{
    if(Action.IsEmpty()||Action==TEXT("block"))return;
    if(Action==TEXT("close")){Cancel();return;}
    if(Action==TEXT("book")){OpenBook(City.nextChapter());return;}
    if(Action.StartsWith(TEXT("page/")) && IsBookOpen())
    {
        const int32 Index=FCString::Atoi(*Action.Mid(5));
        if(Index>=0&&Index<TMQ::ChapterCount&&Index<=City.nextChapter())OpenBook(Index);
        return;
    }
    if(Action.StartsWith(TEXT("journal/")))
    {
        Cancel();Panel=TEXT("journal");MessageTime=0.;bOrbit=bPanning=false;
        JournalPage=FMath::Clamp(FCString::Atoi(*Action.Mid(8)),0,FMath::Max(0,(int32(City.events.size())-1)/5));
        return;
    }
    if(Action.StartsWith(TEXT("vote/")) && Panel==TEXT("story"))
    {
        const int32 Option=FCString::Atoi(*Action.Mid(5));
        const auto Error=City.decide(StoryIndex,Option);
        if(!Error.empty())Alert(TextOf(Error),true);
        else {MessageTime=0.;Refresh();}
        return;
    }
    if(Action.StartsWith(TEXT("treaty/")))
    {
        Cancel();Partner=Action.Mid(7);Panel=TEXT("treaty");MessageTime=0.;return;
    }
    if(Action==TEXT("inspect")){InspectSkyline();return;}
    if(Action==TEXT("home")){ResetCamera();return;}
    if(Action==TEXT("in")){DesiredDistance*=.8;return;}
    if(Action==TEXT("out")){DesiredDistance/=.8;return;}
    if(Action==TEXT("pause"))
    {
        if(bStreetView){bStreetPaused=!bStreetPaused;return;}
        if(bAwaitingResume){bAwaitingResume=false;MessageTime=0.;return;}
        if(Speed){LastSpeed=Speed;Speed=0;}else Speed=LastSpeed;
        return;
    }
    if(Action.StartsWith(TEXT("speed/")))
    {
        if(bAwaitingResume)MessageTime=0.;
        bAwaitingResume=false;
        Speed=FCString::Atoi(*Action.Mid(6));return;
    }
    if(Action.StartsWith(TEXT("panel/")))
    {
        const FString Next=Action.Mid(6);
        const bool bRepeat=Panel==Next;
        Cancel();if(!bRepeat)Panel=Next;
        return;
    }
    if(Action.StartsWith(TEXT("group/")))
    {
        const FString Next=Action.Mid(6);
        const bool bRepeat=Group==Next;
        Cancel();if(!bRepeat)Group=Next;
        return;
    }
    if(Action.StartsWith(TEXT("tool/")))
    {
        FString Next=Action.Mid(5);
        if(Next==Tool)Next.Empty();
        Panel.Empty();Group.Empty();Tool=Next;bPainting=false;
        return;
    }
    if(Action==TEXT("save")){SaveCity(false);return;}
    if(Action==TEXT("load")||Action==TEXT("auto")){LoadCity(Action==TEXT("auto"));return;}
    if(Action==TEXT("start")||Action==TEXT("frontier"))
    {
        const bool Frontier=Action==TEXT("frontier");
        City.seed(TMQ::InitialTown(Frontier));Cancel();Refresh();ResetCamera();
        if(Frontier){FocusTile(-1,0);DesiredDistance=8500.;}
        Scene->Rebuild(City);Elapsed=0;Speed=LastSpeed=1;bAwaitingResume=false;
        OpenBook(0);
        return;
    }
    std::string Result;
    bool bMapChange=false;
    if(Action==TEXT("tax+")||Action==TEXT("tax-"))Result=City.setTax(City.tax+(Action==TEXT("tax+")?1:-1));
    else if(Action==TEXT("upgrade")){Result=City.upgrade(Selected.X,Selected.Y);bMapChange=true;}
    else if(Action==TEXT("clear")){Result=City.demolish(Selected.X,Selected.Y);bMapChange=true;}
    else if(Action==TEXT("research"))Result=City.research();
    else if(Action==TEXT("independent"))Result=City.declareIndependence();
    else if(Action==TEXT("sign")&&Panel==TEXT("treaty"))
    {
        Result=TMQ::BeginTreaty(City,Std(Partner));
        bConfirmWithdrawal=false;
    }
    else if(Action==TEXT("withdraw")&&Panel==TEXT("treaty")&&City.accord.regionId==Std(Partner))
    {
        if(!bConfirmWithdrawal){bConfirmWithdrawal=true;return;}
        Result=TMQ::WithdrawTreaty(City);bConfirmWithdrawal=false;
    }
    else if(Action==TEXT("retain")){bConfirmWithdrawal=false;return;}
    else if(Action.StartsWith(TEXT("unit/")))Result=City.recruit(Std(Action.Mid(5)));
    else if(Action.StartsWith(TEXT("attack/")))
    {
        const auto Id=Std(Action.Mid(7));
        Result=City.canAttack(Id);
        if(Result.empty()){Plan=TMQ::Operation{Id};Panel=TEXT("orders");return;}
    }
    else if(Action.StartsWith(TEXT("move/"))&&Panel==TEXT("orders")&&Action.Len()==7)
    {
        Plan.shift(Action[5]-TEXT('0'),Action[6]-TEXT('0'));return;
    }
    else if(Action==TEXT("launch")&&Panel==TEXT("orders"))
    {
        Result=Plan.launch(City);
        if(Result.empty())Panel=TEXT("campaign");
    }
    else return;
    if(!Result.empty()){Alert(TextOf(Result),true);return;}
    Refresh();
    if(Action==TEXT("independent") && City.nextChapter()==2){OpenBook(2);return;}
    if(bMapChange)
    {
        Scene->Rebuild(City,Selected);
        if(Action==TEXT("clear"))Cancel();
        Alert(Action==TEXT("clear")?TEXT("Đã tháo dỡ công trình."):TEXT("Đã hoàn tất nâng cấp."));
    }
    else if(Action.StartsWith(TEXT("unit/")))Alert(TEXT("Đã bổ sung lực lượng."));
    else if(!Action.StartsWith(TEXT("tax"))&&!City.events.empty())Alert(TextOf(City.events.front().text));
}
void AMayorController::Place(FIntPoint Tile)
{
    if(Tool.IsEmpty())
    {
        if(!Group.IsEmpty()){Group.Empty();return;}
        if(City.at(Tile.X,Tile.Y)){Selected=Tile;Panel=TEXT("lot");}
        else Panel.Empty();
        return;
    }
    const std::string Reason=Tool==TEXT("remove")?City.demolish(Tile.X,Tile.Y):City.build(Std(Tool),Tile.X,Tile.Y);
    if(!Reason.empty()){Alert(TextOf(Reason),true);return;}
    Refresh();Scene->Rebuild(City,Tile);
    MessageTime=0;
}
void AMayorController::UpdatePointer()
{
    auto* Hud=Cast<ACityHUD>(GetHUD());
    FString Action=Hud?Hud->HitAt(Pointer):FString();
    const bool Click=WasInputKeyJustPressed(EKeys::LeftMouseButton);
    if(!IsInputKeyDown(EKeys::LeftMouseButton))bPainting=false;
    Hint.Empty();bHoverTile=false;
    if(!Action.IsEmpty())
    {
        if(Click)
        {
            if(Action==TEXT("map"))Hud->MapClick(Pointer);
            else RunCommand(Action);
        }
        return;
    }
    if(bOrbit||bPanning)return;
    FVector Start,Direction;
    if(!DeprojectScreenPositionToWorld(Pointer.X,Pointer.Y,Start,Direction)||Direction.Z>-.001)return;
    FVector Point=Start-Direction*(Start.Z/Direction.Z);
    CursorTile=FIntPoint(FMath::RoundToInt(Point.X/1000.),FMath::RoundToInt(Point.Y/1000.));
    if((Tool.IsEmpty()&&Click)||Tool==TEXT("remove"))CursorTile=Scene->PickLot(Start,Point,CursorTile);
    const auto X=CursorTile.X,Y=CursorTile.Y;
    if(TMQ::Ground(X,Y)=="blocked")return;
    const auto* Lot=City.at(X,Y);
    bHoverTile=true;bValid=true;
    if(!Tool.IsEmpty())
    {
        std::string Error=Tool==TEXT("remove")?(Lot&&Lot->type!="hall"?"":"Chọn một công trình có thể tháo dỡ."):City.canBuild(Std(Tool),X,Y);
        bValid=Error.empty();
        if(!bValid)Hint=TextOf(Error);
        else if(Tool==TEXT("remove"))Hint=FString::Printf(TEXT("Tháo dỡ   +%d"),City.refund(X,Y));
        else Hint=TextOf(TMQ::BUILDINGS.at(Std(Tool)).name);
    }
    if(Click)
    {
        bPainting=(Tool==TEXT("road")||Tool==TEXT("bridge"))&&bValid;
        Place(CursorTile);PreviousTile=CursorTile;
    }
    else if(bPainting&&PreviousTile!=CursorTile)
    {
        // Fill holes between mouse samples. Rebuild once, even across a fast stroke.
        const FIntPoint First=PreviousTile;
        int32 CX=PreviousTile.X,CY=PreviousTile.Y;
        bool bChanged=false;
        for(int Step=0;Step<96 && (CX!=X||CY!=Y);++Step)
        {
            if(FMath::Abs(X-CX)>=FMath::Abs(Y-CY))CX+=X>CX?1:-1;else CY+=Y>CY?1:-1;
            if(City.build(Std(Tool),CX,CY).empty())bChanged=true;
        }
        if(bChanged)
        {
            Refresh();
            if(FMath::Abs(First.X-X)+FMath::Abs(First.Y-Y)<=1)Scene->Rebuild(City,CursorTile);
            else Scene->Rebuild(City);
        }
        PreviousTile=CursorTile;
    }
}
#if !UE_BUILD_SHIPPING
// Observe the same controller and component transforms as an interactive game.
// This check never advances traffic itself and never writes a save.
void AMayorController::CheckTraffic(float DeltaSeconds)
{
    TrafficSeconds+=FMath::Min(DeltaSeconds,.1f);
    if(TrafficSeconds<(TrafficStage==2?2.5:1.5))return;
    TrafficSeconds=0.;
    TArray<FVector> Current;
    Scene->ReadCarLocations(Current);
    int32 Moved=0;
    for(int32 I=0;I<FMath::Min(Current.Num(),PreviousCars.Num());++I)
        if(FVector::DistSquared2D(Current[I],PreviousCars[I])>1.)++Moved;
    const bool ShouldMove=TrafficStage!=3&&TrafficStage!=5;
    const bool Passed=Current.Num()>0&&Current.Num()==PreviousCars.Num()&&
        ((Moved>0)==ShouldMove)&&City.month==RestoredMonth&&Elapsed==0.&&
        (TrafficStage>=5||bAwaitingResume);
    UE_LOG(LogTemp,Display,TEXT("TMQ traffic stage %d: %d/%d cars moved, street=%d, month=%d, elapsed=%.3f, %s"),
        TrafficStage,Moved,Current.Num(),int32(bStreetView),City.month,Elapsed,Passed?TEXT("PASS"):TEXT("FAIL"));
    if(!Passed)
    {
        UE_LOG(LogTemp,Error,TEXT("Traffic check needs a playable autosave with connected roads."));
        bVerifyTraffic=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    PreviousCars=MoveTemp(Current);
    switch(TrafficStage++)
    {
    case 0: StreetCamera(1);break;
    case 1: ConsoleCommand(TEXT("Shot"));break;
    case 2: ConsoleCommand(TEXT("Shot"));RunCommand(TEXT("pause"));break;
    case 3: RunCommand(TEXT("pause"));break;
    case 4:
        ResetCamera();
        RunCommand(TEXT("pause")); // release the calendar hold
        RunCommand(TEXT("pause")); // manually pause on the map
        break;
    case 5: StreetCamera(0);break;
    default:
        ResetCamera();
        if(Speed!=0||bAwaitingResume||bStreetPaused)
        {
            UE_LOG(LogTemp,Error,TEXT("Leaving street view changed the map pause state."));
            FPlatformMisc::RequestExitWithStatus(false,1);
        }
        else
        {
            UE_LOG(LogTemp,Display,TEXT("TMQ traffic check complete."));
            FPlatformMisc::RequestExit(false);
        }
        break;
    }
}
#endif

#if !UE_BUILD_SHIPPING
void AMayorController::AimAtBoat(double Time)
{
    const FVector Boat=Scene->ReviewBoat();
    const double Angle=.611-.062*Time;
    const double Range=2190.-27.*Time;
    const FVector From=Boat+FVector(Range*FMath::Cos(Angle),Range*FMath::Sin(Angle),599.-10.*Time);
    Lens->SetActorLocationAndRotation(From,(Boat+FVector(0,0,218)-From).Rotation());
}

void AMayorController::CaptureDayFrame()
{
    if(FScreenshotRequest::IsScreenshotRequested()||SmokeTime<4.)return;
    const int32 Count=bBoatFilm?240:bTowerFilm?360:540;
    constexpr int32 Samples[]={0,42,76,105,175,255,344,389,418,435,453,476,502,539};
    constexpr int32 MetroSamples[]={0,70,171,242,319};
    if(SmokeStep>=(bMetroTest?int32(UE_ARRAY_COUNT(MetroSamples)):bDayTest?int32(UE_ARRAY_COUNT(Samples)):Count))
    {
        if(bMetroTest)SetQuayView(false);
        UE_LOG(LogTemp,Display,TEXT("TMQ day film complete: %d images."),SmokeStep);
        FPlatformMisc::RequestExit(false);
        return;
    }
    const int32 Frame=bMetroTest?MetroSamples[SmokeStep]:bDayTest?Samples[SmokeStep]:SmokeStep;
    if(PendingShot!=Frame)
    {
        // Traffic and wind remain legible while the sun travels across the sky.
        const bool RealTime=bTowerFilm||bBoatFilm;
        for(int32 I=FMath::Max(0,PendingShot);I<Frame;++I)Scene->Animate((RealTime?1.:2.35)/30.);
        Scene->SetWindTime(Frame*(RealTime?1.:1.16)/30.);
        if(bBoatFilm)AimAtBoat(Frame/30.);
        if(!RealTime)Scene->SetDayFrame(float(Frame)/(Count-1),bDayTest?0:Frame);
        PendingShot=Frame;
        FilmSettle=bDayTest||bMetroTest?15:1;
    }
    if(FilmSettle-- > 0)return;
    const FString Name=FString::Printf(TEXT("VinhAn%04d.png"),Frame);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FilmDirectory,Name),false,false);
    ++SmokeStep;
}
#endif

void AMayorController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if(!Scene||!Lens)return;
#if !UE_BUILD_SHIPPING
    if(bVerifyTraffic)CheckTraffic(DeltaSeconds);
    // Automated viewport checks run in an isolated -game process. No writes to player saves.
    if(SmokeTime>=0.)
    {
        SmokeTime+=FMath::Min(.1f,DeltaSeconds);
        if(bDayFilm){CaptureDayFrame();return;}
        if(bReviewCampaign){ReviewCampaign();return;}
        if(bHarbourReview)
        {
            if(FScreenshotRequest::IsScreenshotRequested()||SmokeTime<3.)return;
            constexpr int32 Light[]={3,3,3,3,2,0,0,0,0,1,3,3};
            constexpr double Times[]={0.,3.,6.,9.,10.,11.,23.6,25.2,26.2,27.,29.,30.};
            if(SmokeStep>=int32(UE_ARRAY_COUNT(Light)))
            {
                UE_LOG(LogTemp,Display,TEXT("TMQ harbour review complete: %d images."),SmokeStep);
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(PendingShot!=SmokeStep)
            {
                const double Time=Times[SmokeStep];
                double Remaining=Time-(SmokeStep?Times[SmokeStep-1]:0.);
                while(Remaining>.0001){const double Step=FMath::Min(Remaining,.1);Scene->Animate(Step);Remaining-=Step;}
                auto Aim=[&](const FVector& From,const FVector& To)
                {
                    Lens->SetActorLocationAndRotation(From,(To-From).Rotation());
                };
                if(SmokeStep<=5)InspectSkyline();
                if(SmokeStep==6||SmokeStep==7)
                {
                    const FVector Boat=Scene->ReviewBoat();
                    const FVector Offset=SmokeStep==6?FVector(1810,1110,596):FVector(1220,860,474);
                    Aim(Boat+Offset,Boat+FVector(0.,0.,242.));
                }
                if(SmokeStep==8)Aim(FVector(2770,681,528),FVector(1130,-197,159));
                if(SmokeStep==9)Aim(FVector(2170,508,411),FVector(1040,-42,81));
                if(SmokeStep==10)StreetCamera(1);
                if(SmokeStep==11)StreetCamera(2);
                Scene->SetWindTime(Time);
                Scene->SetLightPreset(Light[SmokeStep]);
                PendingShot=SmokeStep;ReviewReadyAt=SmokeTime+((SmokeStep==0||SmokeStep==5||SmokeStep==10)?1.68:.72);
                return;
            }
            if(SmokeTime<ReviewReadyAt)return;
            const FString Name=FString::Printf(TEXT("Harbour%02d.png"),SmokeStep++);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(),TEXT("HarbourReview"),Name),false,false);
            return;
        }
        if(bLookReview)
        {
            if(FScreenshotRequest::IsScreenshotRequested()||SmokeTime<4.)return;
            constexpr int32 Presets[]={0,1,2,3,4,0,0,0,0,3,3,0,0,0};
            if(SmokeStep>=int32(UE_ARRAY_COUNT(Presets)))
            {
                UE_LOG(LogTemp,Display,TEXT("TMQ look review complete: %d images."),SmokeStep);
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(PendingShot!=SmokeStep)
            {
                if(SmokeStep==0)InspectClock();
                if(SmokeStep==5||SmokeStep==10)StreetCamera(0);
                if(SmokeStep==6||SmokeStep==9)StreetCamera(1);
                if(SmokeStep==7)InspectSkyline();
                if(SmokeStep==8)StreetCamera(2);
                if(SmokeStep==11)StreetCamera(3);
                if(SmokeStep==12){Scene->ToggleWetRoads();StreetCamera(0);}
                if(SmokeStep==13)ResetCamera();
                Scene->SetLightPreset(Presets[SmokeStep]);
                Scene->Animate(.85);
                Scene->SetWindTime(.69*SmokeStep);
                PendingShot=SmokeStep;
                ReviewReadyAt=SmokeTime+.67;
                return;
            }
            if(SmokeTime<ReviewReadyAt)return;
            const FString Name=FString::Printf(TEXT("Look%02d.png"),SmokeStep++);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(),TEXT("LookReview"),Name),false,false);
            return;
        }
        if(bStreetReview||bFlagFilm||bStreetFilm)
        {
            // Fixed capture times make the wind clip independent of disk speed.
            if(FScreenshotRequest::IsScreenshotRequested())return;
            if(SmokeTime<5.)return;
            if(bStreetReview&&SmokeTime<5.+SmokeStep*.93)return;
            const int32 End=bFlagFilm?120:bStreetFilm?300:12;
            if(SmokeStep==End)
            {
                UE_LOG(LogTemp,Display,TEXT("TMQ street review complete: %d images."),SmokeStep);
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(bStreetReview&&PendingShot!=SmokeStep)
            {
                if(SmokeStep==1)StreetCamera(1);
                if(SmokeStep==2)
                {
                    Lens->SetActorLocationAndRotation(FVector(-3240.,3065.,113.),FRotator(-3.,-80.,0.));
                }
                if(SmokeStep==3)
                {
                    Lens->SetActorLocationAndRotation(FVector(-1400.,2190.,106.),FRotator(-1.5,-8.,0.));
                }
                if(SmokeStep==4){Scene->ToggleWetRoads();StreetCamera(0);}
                if(SmokeStep==5)StreetCamera(1);
                if(SmokeStep==6)StreetCamera(2);
                if(SmokeStep==7)InspectFlag();
                if(SmokeStep==9)StreetCamera(4);
                if(SmokeStep==10)
                {
                    Lens->SetActorLocationAndRotation(FVector(270.,-854.,146.),FRotator(-2.,-8.,0.));
                }
                if(SmokeStep==11)ResetCamera();
                Scene->Animate(.48);
                Scene->SetWindTime(SmokeStep*.39);
                PendingShot=SmokeStep;
                return;
            }
            if(bStreetReview&&SmokeTime<5.7+SmokeStep*.93)return;
            if(bFlagFilm||bStreetFilm)Scene->SetWindTime(SmokeStep/30.);
            if(bStreetFilm)Scene->Animate(1./30.);
            const TCHAR* Prefix=bFlagFilm?TEXT("Wind"):bStreetFilm?TEXT("Traffic"):TEXT("Street");
            const FString Name=FString::Printf(TEXT("%s%03d.png"),Prefix,SmokeStep++);
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(),TEXT("StreetReview"),Name),false,false);
            return;
        }
        if(SmokeStep>=5&&SmokeStep<=16)Scene->Animate(FMath::Min(.1f,DeltaSeconds));
        if(SmokeTime>6.+SmokeStep*1.5)
        {
            if(SmokeStep==0)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==1){RunCommand(TEXT("panel/budget"));ConsoleCommand(TEXT("Shot"));}
            if(SmokeStep==2)
            {
                RunCommand(TEXT("tax+"));RunCommand(TEXT("tool/barracks"));Place({-7,5});
                RunCommand(TEXT("unit/infantry"));RunCommand(TEXT("panel/defense"));
                UE_LOG(LogTemp,Display,TEXT("TMQ smoke: tax=%d strength=%d barracks=%d"),City.tax,Summary.strength,City.count("barracks"));
                ConsoleCommand(TEXT("Shot"));
            }
            if(SmokeStep==3){RunCommand(TEXT("panel/campaign"));ConsoleCommand(TEXT("Shot"));}
            if(SmokeStep==4)
            {
                Cancel();MessageTime=0;Focus=FVector(-1470.,125.,360.);
                const FRotator Rotation(-23.,-117.,0.);
                Lens->SetActorLocationAndRotation(Focus-Rotation.Vector()*8700.,Rotation);
            }
            if(SmokeStep==5)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==6)InspectSkyline();
            if(SmokeStep==7)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==8)
            {
                const FRotator Rotation(-5.,-155.,0.);
                Lens->SetActorLocationAndRotation(Focus-Rotation.Vector()*1550.,Rotation);
            }
            if(SmokeStep==9)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==10)StreetCamera(0);
            if(SmokeStep==11)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==12)StreetCamera(1);
            if(SmokeStep==13)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==14)StreetCamera(2);
            if(SmokeStep==15)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==16)
            {
                RunCommand(TEXT("frontier"));Speed=0;RunCommand(TEXT("group/power"));
                Lens->SetActorLocation(Focus-Lens->GetActorForwardVector()*8500.);
            }
            if(SmokeStep==17)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==18){RunCommand(TEXT("start"));Speed=0;StreetCamera(3);}
            if(SmokeStep==19)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==20){StreetCamera(0);Scene->ToggleWetRoads();}
            if(SmokeStep==21)ConsoleCommand(TEXT("Shot"));
            // Leave the calendar paused and wind on the normal actor tick.
            if(SmokeStep==22)InspectFlag();
            if(SmokeStep==23||SmokeStep==24)ConsoleCommand(TEXT("Shot"));
            if(SmokeStep==25){UE_LOG(LogTemp,Display,TEXT("TMQ smoke complete."));FPlatformMisc::RequestExit(false);}
            ++SmokeStep;
        }
        return;
    }
#endif
    MessageTime-=DeltaSeconds;
    float X=0,Y=0;
    bool bMouse=GetMousePosition(X,Y);
    if(bMouse)Pointer=FVector2D(X,Y);
    // Reading a chapter holds the calendar and restores the previous speed on close.
    // Commands are restricted to the modal. A click cannot also reach the map.
    if(IsBookOpen())
    {
        if(WasInputKeyJustPressed(EKeys::Escape)||WasInputKeyJustPressed(EKeys::J))Cancel();
        else if(WasInputKeyJustPressed(EKeys::F5))SaveCity(false);
        else if(bMouse&&WasInputKeyJustPressed(EKeys::LeftMouseButton))
        {
            if(auto* Hud=Cast<ACityHUD>(GetHUD()))
            {
                const auto Cmd=Hud->HitAt(Pointer);
                if(Cmd==TEXT("close")||Cmd==TEXT("book")||Cmd==TEXT("panel/campaign")||
                   Cmd.StartsWith(TEXT("page/"))||Cmd.StartsWith(TEXT("vote/"))||Cmd.StartsWith(TEXT("journal/")))
                    RunCommand(Cmd);
            }
        }
        if(Speed>0)Scene->Animate(FMath::Min(.1f,DeltaSeconds));
        return;
    }
    if(!bStreetView&&WasInputKeyJustPressed(EKeys::J)){OpenBook(City.nextChapter());return;}
    if(WasInputKeyJustPressed(EKeys::K)){SetQuayView(!bQuayView);return;}
    if(bQuayView)
    {
        if(WasInputKeyJustPressed(EKeys::Home)||WasInputKeyJustPressed(EKeys::Escape))SetQuayView(false);
        else if(WasInputKeyJustPressed(EKeys::N))
        {
            SetQuayView(false);InspectSkyline();LightPreset=3;Scene->SetLightPreset(3);
        }
        return;
    }
    if(WasInputKeyJustPressed(EKeys::N))
    {
        // One key returns to the tallest surviving office, even if another
        // building was selected. This shortcut never changes the calendar.
        Cancel();
        InspectSkyline();
        LightPreset=3;
        Scene->SetLightPreset(LightPreset);
        return;
    }
    if(WasInputKeyJustPressed(EKeys::L))
    {
        LightPreset=(LightPreset+1)%5;
        Scene->SetLightPreset(LightPreset);
        const TCHAR* TimeNames[]={TEXT("Ban ngày"),TEXT("Nắng chiều"),TEXT("Chạng vạng"),TEXT("Ban đêm"),TEXT("Bình minh")};
        if(!bStreetView)Alert(TimeNames[LightPreset]);
    }
    if(WasInputKeyJustPressed(EKeys::T))
    {
        InspectClock();return;
    }
    if(WasInputKeyJustPressed(EKeys::P))
    {
        const bool Wet=Scene->ToggleWetRoads();
        if(!bStreetView)Alert(Wet?TEXT("Mặt đường sau mưa"):TEXT("Mặt đường khô"));
    }
    if(WasInputKeyJustPressed(EKeys::F))
    {
        InspectFlag();return;
    }
    if(WasInputKeyJustPressed(EKeys::V))
    {
        StreetCamera(StreetAngle);
        StreetAngle=(StreetAngle+1)%5;
        return;
    }
    if(WasInputKeyJustPressed(EKeys::G))
    {
        if(bStreetView)ResetCamera();else InspectSkyline();
        return;
    }
    if(bStreetView&&(WasInputKeyJustPressed(EKeys::Escape)||WasInputKeyJustPressed(EKeys::Home)))
    {
        ResetCamera();return;
    }
    UpdateCamera(DeltaSeconds);
    if(bMouse&&!bStreetView)UpdatePointer();else {bHoverTile=false;bPainting=false;Hint.Empty();}
    if(bStreetView)
    {
        // The calendar pauses while the player composes a view. Let street
        // activity continue without risking an unseen budget or military event.
        if(WasInputKeyJustPressed(EKeys::SpaceBar))RunCommand(TEXT("pause"));
        if(!bStreetPaused)Scene->Animate(FMath::Min(.1f,DeltaSeconds));
        return;
    }
    if(WasInputKeyJustPressed(EKeys::Escape)) {if(Tool.IsEmpty()&&Panel.IsEmpty()&&Group.IsEmpty())Panel=TEXT("menu");else Cancel();}
    if(WasInputKeyJustPressed(EKeys::SpaceBar))RunCommand(TEXT("pause"));
    if(WasInputKeyJustPressed(EKeys::Home))ResetCamera();
    if(WasInputKeyJustPressed(EKeys::F5))SaveCity(false);
    if(WasInputKeyJustPressed(EKeys::F9))LoadCity(false);
    if(WasInputKeyJustPressed(EKeys::B))RunCommand(TEXT("panel/budget"));
    if(WasInputKeyJustPressed(EKeys::M))RunCommand(TEXT("panel/defense"));
    if(WasInputKeyJustPressed(EKeys::R))RunCommand(TEXT("tool/road"));
    if(WasInputKeyJustPressed(EKeys::H))RunCommand(TEXT("tool/house"));
    if(WasInputKeyJustPressed(EKeys::F1))RunCommand(TEXT("panel/help"));
    const bool Stopped=Panel==TEXT("menu")||Panel==TEXT("help")||Panel==TEXT("new")||City.status=="lost";
    if(Stopped||IsBookOpen()||Speed==0)return;
    const double Step=FMath::Min(.25f,DeltaSeconds)*Speed;
    Scene->Animate(Step);
    if(bAwaitingResume)return;
    Elapsed+=Step;
    if(Elapsed>=MonthSeconds)
    {
        Elapsed-=MonthSeconds;
        City.tick();Refresh();
        if(!City.events.empty()&&City.events.front().month==City.month)
        {
            const auto& Evt=City.events.front();
            Alert(TextOf(Evt.text),Evt.type=="danger"||Evt.type=="warning");
        }
        if(City.month%3==0 && City.status!="lost")SaveCity(true);
        if(City.status=="lost"){Cancel();Panel=TEXT("menu");}
    }
}
