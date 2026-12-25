#include "MayorController.h"
#include "CityScene.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
// Play the opening and the first negotiation through the game commands. This
// process starts from the stock map, never reads a save and cannot save a city.
void AMayorController::ReviewCampaign()
{
    if(FScreenshotRequest::IsScreenshotRequested()||SmokeTime<3.5)return;
    constexpr int32 Shots=21;
    if(SmokeStep>=Shots)
    {
        UE_LOG(LogTemp,Display,TEXT("TMQ campaign review complete: %d images."),SmokeStep);
        FPlatformMisc::RequestExit(false);return;
    }
    if(PendingShot!=SmokeStep)
    {
        bool Ok=true;
        if(SmokeStep==0){Cancel();Refresh();Ok=City.nextChapter()==0;}
        if(SmokeStep==1){RunCommand(TEXT("book"));Ok=IsBookOpen()&&StoryGate.IsEmpty();}
        if(SmokeStep==2){RunCommand(TEXT("vote/1"));Ok=City.nextChapter()==1&&Summary.policyBalance==-100;}
        if(SmokeStep==3){RunCommand(TEXT("page/1"));Ok=StoryGate.IsEmpty();}
        if(SmokeStep==4){RunCommand(TEXT("vote/1"));RunCommand(TEXT("page/2"));Ok=!StoryGate.IsEmpty();}
        if(SmokeStep==5)
        {
            RunCommand(TEXT("panel/campaign"));
            RunCommand(TEXT("tool/barracks"));Place({-7,5});Cancel();
            for(int I=0;I<10;++I)RunCommand(TEXT("unit/infantry"));
            for(int I=0;I<4;++I)City.tick();
            Refresh();
            RunCommand(TEXT("independent"));
            Ok=City.invasion.has_value()&&IsBookOpen()&&StoryIndex==2;
        }
        if(SmokeStep==6)
        {
            RunCommand(TEXT("vote/1"));RunCommand(TEXT("panel/campaign"));
            Ok=Summary.strength+Summary.homeGuard==125;
        }
        if(SmokeStep==7)
        {
            for(int I=0;I<4;++I)City.tick();
            Refresh();RunCommand(TEXT("book"));Ok=City.independent&&!City.invasion&&StoryIndex==3;
        }
        if(SmokeStep==8)
        {
            RunCommand(TEXT("vote/1"));RunCommand(TEXT("panel/campaign"));RunCommand(TEXT("treaty/dongkhe"));
            Ok=Panel==TEXT("treaty")&&TMQ::DescribeTreaty(City,"dongkhe").obstacle.empty();
        }
        if(SmokeStep==9)
        {
            RunCommand(TEXT("sign"));City.tick();Refresh();
            Ok=City.accord.regionId=="dongkhe"&&City.accord.progress==1;
        }
        if(SmokeStep==10)
        {
            City.tick();City.tick();Refresh();RunCommand(TEXT("book"));
            Ok=City.regions[0].allied&&StoryIndex==4&&StoryGate.IsEmpty();
        }
        if(SmokeStep==11)
        {
            RunCommand(TEXT("vote/1"));RunCommand(TEXT("journal/0"));Ok=Panel==TEXT("journal");
        }
        if(SmokeStep==12){RunCommand(TEXT("panel/budget"));Ok=Summary.regionIncome==782;}
        if(SmokeStep==13){RunCommand(TEXT("panel/campaign"));Ok=City.nextChapter()==5&&City.money>=0;}
        if(SmokeStep==14)
        {
            // Grow the existing western district with upgrades paid at the same
            // prices as a player. No population, technology or funds overrides.
            for(const auto& B:City.buildings)
            {
                if(B.type=="water"||B.type=="power"||
                   (B.type=="house"&&B.level<3&&City.stats().capacity<2100)||
                   (B.type=="factory"&&City.stats().jobs<1000)||
                   (B.type=="farm"&&City.stats().food<2400))
                    Ok=City.upgrade(B.x,B.z).empty()&&Ok;
            }
            Ok=City.build("lab",-1,6).empty()&&Ok;
            Ok=City.upgrade(-1,6).empty()&&Ok;
            Scene->Rebuild(City);Refresh();
            RunCommand(TEXT("research"));
            RunCommand(TEXT("treaty/lamson"));RunCommand(TEXT("sign"));
            City.tick();
            for(int I=0;I<3;++I)RunCommand(TEXT("tax+"));
            City.tick();Refresh();
            Ok=Ok&&City.tech==1&&City.accord.progress==1&&!TMQ::DescribeTreaty(City,"lamson").obstacle.empty();
        }
        if(SmokeStep==15)
        {
            for(int I=0;I<3;++I)RunCommand(TEXT("tax-"));
            for(int I=0;I<3;++I)City.tick();
            Refresh();RunCommand(TEXT("research"));
            RunCommand(TEXT("treaty/vanhai"));RunCommand(TEXT("sign"));
            Ok=City.regions[1].allied&&City.accord.regionId=="vanhai";
        }
        if(SmokeStep==16)
        {
            for(int I=0;I<3;++I)City.tick();
            Refresh();RunCommand(TEXT("withdraw"));
            Ok=City.accord.progress==3&&bConfirmWithdrawal;
        }
        if(SmokeStep==17)
        {
            RunCommand(TEXT("retain"));
            for(int I=0;I<3;++I)City.tick();
            Refresh();RunCommand(TEXT("book"));
            Ok=City.status=="won"&&StoryIndex==5&&StoryGate.IsEmpty();
        }
        if(SmokeStep==18)
        {
            RunCommand(TEXT("vote/1"));
            Ok=City.nextChapter()==6&&Summary.capacity>2100;
        }
        if(SmokeStep==19){RunCommand(TEXT("panel/campaign"));Ok=City.status=="won";}
        if(SmokeStep==20)
        {
            RunCommand(TEXT("journal/0"));
            const std::string Snapshot=City.save();
            TMQ::Simulation Copy(TMQ::Ground);
            Ok=Copy.load(Snapshot)&&Copy.save()==Snapshot;
        }
        if(!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("Campaign review failed at scene %d, month %d, %s"),SmokeStep,City.month,*Notice);
            FPlatformMisc::RequestExitWithStatus(false,1);return;
        }
        MessageTime=0.;
        PendingShot=SmokeStep;ReviewReadyAt=SmokeTime+.36;
        return;
    }
    if(SmokeTime<ReviewReadyAt)return;
    const FString Name=FString::Printf(TEXT("Campaign%02d.png"),SmokeStep++);
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ScreenShotDir(),TEXT("CampaignReview"),Name),false,false);
}
#endif

