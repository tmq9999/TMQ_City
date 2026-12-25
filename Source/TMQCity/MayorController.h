#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Geometry/Valley.h"
#include "Model/Operations.h"
#include "MayorController.generated.h"

class ACityScene;
class ACameraActor;

UCLASS()
class TMQCITY_API AMayorController : public APlayerController
{
    GENERATED_BODY()
public:
    AMayorController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    void RunCommand(const FString& Action);
    void FocusTile(double X,double Y);
    TMQ::Simulation City{TMQ::Ground};
    TMQ::Stats Summary;
    TMQ::Objective Objective;
    TMQ::Operation Plan;
    int32 StoryIndex=0,JournalPage=0;
    FString Partner;
    bool bConfirmWithdrawal=false;
    bool IsBookOpen() const { return Panel==TEXT("story")||Panel==TEXT("journal"); }
    bool StoryReady=false;
    TMQ::Chapter Story;
    FString StoryGate,ChapterTitle;
    FString StoryForecast[2];
    // Refreshed on simulation changes, not every rendered frame.
    struct FRegionalView
    {
        TMQ::TreatyOffer Offer;
        int32 AllyRevenue=0,MilitaryRevenue=0;
        bool CanAttack=false;
    };
    std::map<std::string,FRegionalView> RegionalViews;
    FString Panel,Tool,Group,Notice,Hint;
    FIntPoint CursorTile,Selected;
    FVector2D Pointer=FVector2D::ZeroVector;
    FVector Focus=FVector(600.,400.,400.);
    double Heading=-126.8,Elevation=26.2,Distance=16400.,Elapsed=0,MessageTime=0;
    int32 Speed=1;
    bool bHoverTile=false,bValid=false,bWarning=false;
    bool bStreetView=false;
    // Opening an autosave holds the calendar without freezing street activity.
    bool bAwaitingResume=false,bStreetPaused=false;
    void Alert(const FString& Text,bool bError=false);
    static FString TextOf(const std::string& S){return FString(UTF8_TO_TCHAR(S.c_str()));}
private:
    UPROPERTY() TObjectPtr<ACityScene> Scene;
    UPROPERTY() TObjectPtr<ACameraActor> Lens;
    int32 LastSpeed=1;
    bool bOrbit=false,bPanning=false,bPainting=false,bMoved=false;
    FVector2D Origin=FVector2D::ZeroVector,Previous=FVector2D::ZeroVector;
    FIntPoint PreviousTile=FIntPoint(999,999);
    double DesiredDistance=16400.;
    double SmokeTime=-1.;
    int32 SmokeStep=0;
    int32 PendingShot=-1;
    bool bStreetReview=false,bFlagFilm=false,bStreetFilm=false;
#if !UE_BUILD_SHIPPING
    bool bDayFilm=false,bDayTest=false,bMetroFilm=false,bMetroTest=false;
    bool bLookReview=false,bHarbourReview=false,bTowerFilm=false,bBoatFilm=false;
    FString FilmDirectory;
    void AimAtBoat(double Time);
    double ReviewReadyAt=0.;
    int32 FilmSettle=0;
    void CaptureDayFrame();
    bool bReviewCampaign=false;
    void ReviewCampaign();
    bool bVerifyTraffic=false;
    void CheckTraffic(float DeltaSeconds);
    int32 TrafficStage=0,RestoredMonth=0;
    double TrafficSeconds=0.;
    TArray<FVector> PreviousCars;
#endif
    void InspectFlag();
    void InspectClock();
    int32 LightPreset=0;
    bool bQuayView=false;
    void SetQuayView(bool Visible);
    void ResetCamera();
    void InspectSkyline();
    int32 StreetAngle=0;
    void StreetCamera(int32 View);
    void Refresh();
    void OpenBook(int32 Index);
    void Cancel();
    void Place(FIntPoint Tile);
    void UpdateCamera(float DeltaSeconds);
    void UpdatePointer();
    void SaveCity(bool bAuto);
    void LoadCity(bool bAuto);
};

