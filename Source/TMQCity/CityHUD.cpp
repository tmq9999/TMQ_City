#include "CityHUD.h"
#include "CityIcons.h"
#include "ChronicleArt.h"
#include "MayorController.h"
#include "Geometry/Valley.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"

namespace
{
struct FCityText final : public FCanvasTextItem
{
    using FCanvasTextItem::FCanvasTextItem;
    using FCanvasTextItem::GetTextSize;
};
FLinearColor Ink(uint32 RGB,float Opacity=1.f)
{
    FLinearColor V=FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB),255));
    V.A=Opacity;return V;
}
const FLinearColor Navy=Ink(0x0f2233,.965f),Well=Ink(0x1e3649),Hover=Ink(0x31526a),Edge=Ink(0x3a5364);
const FLinearColor Gold=Ink(0xffcf76),Snow=Ink(0xf3f6f4),Mist=Ink(0xb1c6d3),Mint=Ink(0x69e2b1),Red=Ink(0xff967e);
const FLinearColor Active=Ink(0x2a5261),Dark=Ink(0x0b1b28);
FString N(int Value)
{
    FString S=FString::FromInt(FMath::Abs(Value));
    for(int32 I=S.Len()-3;I>0;I-=3)S.InsertAt(I,TEXT("."));
    return Value<0?FString(TEXT("-"))+S:S;
}
FString SignedN(int Value){return (Value>0?TEXT("+"):TEXT(""))+N(Value);}
FString T(const std::string& S){return AMayorController::TextOf(S);}
FString Ratio(int Value,int Total){return N(Value)+TEXT(" / ")+N(Total);}
FString GameDate(int Month){return FString::Printf(TEXT("Tháng %02d   /   %d"),Month%12+1,2026+Month/12);}
}

void ACityHUD::Box(float X,float Y,float SX,float SY,FLinearColor Color)
{
    if(SX>0 && SY>0)DrawRect(Color,X*K,Y*K,SX*K,SY*K);
}
void ACityHUD::Card(float X,float Y,float SX,float SY)
{
    Box(X+1,Y+4,SX,SY,Ink(0x020a12,.24f));
    Box(X,Y,SX,SY,Navy);
    Box(X,Y,SX,1,Ink(0xa7bcca,.49f));
    Zone(X,Y,SX,SY,TEXT("block"));
}
void ACityHUD::Label(const FString& S,float X,float Y,float Height,FLinearColor Color,float Limit,int Align)
{
    if(S.IsEmpty())return;
    // Rasterize at the viewport's native pixel size instead of enlarging a 12 pt atlas.
    const float Pixels=FMath::Max(7.f,FMath::RoundToFloat(Height*K*.635f));
    const FSlateFontInfo FontInfo(Face.Get(),Pixels,Height>=21?FName(TEXT("Bold")):FName(TEXT("Regular")));
    FCityText Item(FVector2D::ZeroVector,FText::FromString(S),FontInfo,Color);
    const FVector2D Size=Item.GetTextSize(1.f);
    const double Scale=Limit>0&&Size.X>0?FMath::Min(1.,Limit*K/Size.X):1.;
    Item.Scale=FVector2D(Scale,Scale);
    Item.Position=FVector2D(FMath::RoundToDouble(X*K-Align*Size.X*.5*Scale),FMath::RoundToDouble(Y*K-Size.Y*.5*Scale));
    Canvas->DrawItem(Item);
}
void ACityHUD::Paragraph(const FString& Text,float X,float Y,float Width,float Height,FLinearColor Color,int32 MaxLines)
{
    const float Pixels=FMath::Max(7.f,FMath::RoundToFloat(Height*K*.635f));
    const FSlateFontInfo FontInfo(Face.Get(),Pixels,Height>=21?FName(TEXT("Bold")):FName(TEXT("Regular")));
    TArray<FString> Words;Text.ParseIntoArrayWS(Words);
    FString Line;
    int32 Row=0;
    for(const auto& Word:Words)
    {
        const FString Next=Line.IsEmpty()?Word:Line+TEXT(" ")+Word;
        FCityText Item(FVector2D::ZeroVector,FText::FromString(Next),FontInfo,Color);
        if(!Line.IsEmpty()&&Row+1<MaxLines&&Item.GetTextSize(1.f).X>Width*K)
        {
            Label(Line,X,Y+(Height+6)*Row,Height,Color,Width);
            ++Row;Line=Word;
        }
        else Line=Next;
    }
    Label(Line,X,Y+(Height+6)*Row,Height,Color,Width);
}
void ACityHUD::Icon(const FString& Name,float X,float Y,float Size)
{
    TMQ::DrawIcon(this,Name,K*X,K*Y,K*Size);
}
void ACityHUD::Zone(float X,float Y,float SX,float SY,const FString& Id)
{
    Areas.Add(FCityArea{FVector2D(X,Y),FVector2D(SX,SY),Id});
}
bool ACityHUD::Over(float X,float Y,float SX,float SY) const
{
    return Mouse.X>=X&&Mouse.Y>=Y&&Mouse.X<X+SX&&Mouse.Y<Y+SY;
}
FString ACityHUD::HitAt(FVector2D Pixels) const
{
    for(int32 I=Areas.Num()-1;I>=0;--I)
    {
        const auto& A=Areas[I];
        FVector2D D=Pixels/K-A.Position;
        if(D.X>=0&&D.Y>=0&&D.X<A.Size.X&&D.Y<A.Size.Y)return A.Command;
    }
    return FString();
}
void ACityHUD::Button(float X,float Y,float SX,float SY,const FString& S,const FString& Id,bool bChosen,bool bDim)
{
    Box(X,Y,SX,SY,Over(X,Y,SX,SY)?Hover:bChosen?Active:Well);
    if(bChosen)Box(X,Y+SY-3,SX,3,Gold);
    Label(S,X+SX*.5f,Y+SY*.5f,18,bDim?Mist:bChosen?Gold:Snow,SX-12,1);
    Zone(X,Y,SX,SY,Id);
}
void ACityHUD::DrawHUD()
{
    Super::DrawHUD();
    Mayor=Cast<AMayorController>(GetOwningPlayerController());
    if(!Mayor||!Canvas||Canvas->SizeX<=0||Canvas->SizeY<=0)return;
    if(!Face)Face=LoadObject<UFont>(nullptr,TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    if(!Face)Face=GEngine->GetMediumFont();
    K=FMath::Min(Canvas->SizeX/1560.f,Canvas->SizeY/860.f);
    W=Canvas->SizeX/K;H=Canvas->SizeY/K;
    Mouse=Mayor->Pointer/K;
    Areas.Reset();
    if(Mayor->bStreetView)
    {
        if(Mayor->bStreetPaused)
        {
            const float Mid=W*.5f;
            Box(Mid-201,H-69,402,43,Navy);
            Box(Mid-201,H-69,4,43,Gold);
            Label(TEXT("Đã dừng xe và người đi bộ  ·  Phím cách để tiếp tục"),Mid,H-48,17,Snow,380,1);
        }
        return;
    }
    if(Mayor->IsBookOpen())Book();
    else {WorldCursor();Header();Side();Map();Toolbar();Overlay();}
    if(Mayor->MessageTime>0)
    {
        const float Width=FMath::Min(762.f,Mayor->Notice.Len()*10.f+74.f);
        const float Left=(W-Width)*.5f;
        const float Top=Mayor->IsBookOpen()?H*.5f-410.f:98.f;
        Card(Left,Top,Width,50);
        Box(Left,Top,4,50,Mayor->bWarning?Red:Mint);
        Label(Mayor->Notice,W*.5f,Top+25,19,Snow,Width-30,1);
    }
}
void ACityHUD::Header()
{
    const auto& S=Mayor->Summary;
    Card(18,16,W-36,70);
    Box(18,16,4,70,Gold);
    Icon(TEXT("town"),58,51,48);
    Label(TEXT("Vĩnh An"),94,40,29,Snow,152);
    Label(T(S.rank)+TEXT("  /  TMQ CITY"),95,66,15,Gold,145);
    Zone(18,16,226,70,TEXT("panel/menu"));
    const float Step=(W-552.f)/6.f;
    auto Stat=[&](int Index,const TCHAR* Key,const TCHAR* Caption,const FString& Value,FLinearColor Tint,const TCHAR* Action)
    {
        float X=242+Step*Index;
        if(Over(X,17,Step,68))Box(X,17,Step,68,Well);
        Box(X,30,1,42,Edge);
        Icon(Key,X+30,50,32);
        Label(Caption,X+55,36,16,Mist,Step-62);
        Label(Value,X+55,61,22,Tint,Step-62);
        Zone(X,16,Step,70,Action);
    };
    Stat(0,TEXT("cash"),TEXT("Ngân khố"),N(S.money),S.money<0?Red:Gold,TEXT("panel/budget"));
    Stat(1,TEXT("people"),TEXT("Dân số"),N(S.population),Snow,TEXT("panel/budget"));
    Stat(2,TEXT("happy"),TEXT("Hài lòng"),N(S.happiness)+TEXT("%"),S.happiness>=60?Mint:Red,TEXT("panel/budget"));
    Stat(3,TEXT("power"),TEXT("Điện"),Ratio(S.powerDemand,S.power),S.powerDemand>S.power?Red:Snow,TEXT("group/power"));
    Stat(4,TEXT("water"),TEXT("Nước sạch"),Ratio(S.waterDemand,S.water),S.waterDemand>S.water?Red:Snow,TEXT("group/power"));
    Stat(5,TEXT("defense"),TEXT("Quân lực"),N(S.strength),Snow,TEXT("panel/defense"));
    const float End=W-310;
    Box(End,30,1,42,Edge);
    Label(GameDate(Mayor->City.month),End+20,36,19,Snow,191);
    Label(SignedN(S.balance)+TEXT(" / tháng"),End+20,62,17,S.balance>=0?Mint:Red,180);
    Zone(End,16,210,70,TEXT("panel/budget"));
    Button(W-88,28,51,46,TEXT(""),TEXT("panel/menu"),Mayor->Panel==TEXT("menu"));
    Icon(TEXT("menu"),W-62.5f,51,28);
}
void ACityHUD::Side()
{
    const auto& Goal=Mayor->Objective;
    Card(18,103,343,112);
    Icon(TEXT("flag"),49,134,34);
    Label(Mayor->City.independent?TEXT("LIÊN MINH VĨNH AN"):TEXT("CON ĐƯỜNG ĐỘC LẬP"),76,132,15,Gold,235);
    Label(TEXT("›"),335,131,29,Mist,18,1);
    Label(T(Goal.title),36,164,21,Snow,196);
    Label(Ratio(Goal.current,Goal.target),343,164,17,Mist,106,2);
    Box(36,189,307,6,Edge);
    Box(36,189,307*FMath::Clamp(float(Goal.current)/FMath::Max(1,Goal.target),0.f,1.f),6,Gold);
    Zone(18,103,343,112,TEXT("panel/campaign"));
    const int32 Chapter=Mayor->City.nextChapter();
    const bool Ready=Mayor->StoryReady;
    const bool Ended=Chapter>=TMQ::ChapterCount;
    const auto Accent=Ready?Gold:Ended?Mint:Mist;
    Card(18,224,343,79);
    if(Over(18,224,343,79))Box(18,224,343,79,Hover);
    Box(18,224,4,79,Accent);
    const FString Tag=Ended?TEXT("BIÊN NIÊN SỬ  /  ĐÃ KHÉP LẠI"):
        FString::Printf(TEXT("CHƯƠNG %02d   /   %s"),Chapter+1,Ready?TEXT("CHỜ QUYẾT ĐỊNH"):TEXT("ĐIỀU KIỆN MỞ"));
    Label(Tag,36,245,15,Accent,257);
    Label(Mayor->ChapterTitle,36,276,22,Snow,260);
    Box(310,247,32,32,Well);Label(TEXT("J"),326,263,19,Accent,24,1);
    Zone(18,224,343,79,TEXT("book"));
    const float Right=W-78;
    if(Mayor->Panel.IsEmpty())
    {
        Card(Right,103,60,210);
        const TCHAR* Names[]={TEXT("cash"),TEXT("defense"),TEXT("flag"),TEXT("")};
        const TCHAR* Actions[]={TEXT("panel/budget"),TEXT("panel/defense"),TEXT("panel/campaign"),TEXT("panel/help")};
        const TCHAR* Captions[]={TEXT("Ngân sách   B"),TEXT("Quốc phòng   M"),TEXT("Chiến dịch"),TEXT("Trợ giúp   F1")};
        for(int I=0;I<4;++I)
        {
            float Y=108+50*I;
            if(Over(Right,Y,60,50))
            {
                Box(Right+4,Y,52,50,Hover);
                Card(Right-165,Y+5,154,40);Label(Captions[I],Right-88,Y+25,17,Snow,136,1);
            }
            if(I<3)Icon(Names[I],Right+30,Y+25,32);
            else Label(TEXT("?"),Right+30,Y+25,28,Snow,30,1);
            Zone(Right,Y,60,50,Actions[I]);
        }
    }
    const float X=W-253,Y=H-103;
    Card(X,Y,235,85);
    const int Speed=Mayor->Speed;
    const bool Blocked=Mayor->Panel==TEXT("menu")||Mayor->Panel==TEXT("help")||Mayor->Panel==TEXT("new")||Mayor->City.status=="lost";
    const bool Paused=Speed==0||Mayor->bAwaitingResume||Blocked;
    const TCHAR* Status=Mayor->bAwaitingResume&&!Blocked?TEXT("Lịch đang dừng · Xe vẫn chạy"):
        Paused?TEXT("Tạm dừng"):TEXT("Tốc độ thời gian");
    Label(Status,X+15,Y+19,16,Paused?Gold:Mist,208);
    Button(X+12,Y+36,45,36,Speed==0||Mayor->bAwaitingResume?TEXT(">"):TEXT("II"),TEXT("pause"),Paused);
    for(int I=0;I<3;++I)
    {
        const int V=1<<I;
        Button(X+62+I*55,Y+36,50,36,N(V)+TEXT("x"),TEXT("speed/")+N(V),!Paused&&Speed==V);
    }
    Box(X,Y+82,235*float(Mayor->Elapsed/18.),3,Mint);
}
void ACityHUD::Map()
{
    MapTop=H-192;
    Card(18,MapTop,220,174);
    const float Left=27,Top=MapTop+9;
    const float Scale=156.f/47;
    Box(Left,Top,156,156,Ink(0x54744c));
    for(int Y=-23;Y<=23;++Y)
    {
        const float RiverX=Left+78+float(TMQ::RiverCenter(Y*10)/10)*Scale;
        Box(RiverX-8.5f,Top+(Y+23)*Scale,17.f,Scale+.8f,Ink(0x4898ad));
    }
    for(const auto& B:Mayor->City.buildings)
    {
        uint32 C=(B.type=="road"||B.type=="bridge")?0xd2cdb9:B.type=="shop"?0x6fcdde:
            B.type=="house"?0xffe2aa:B.type=="farm"?0xdeaf62:B.type=="factory"?0xe9926c:0xf9f7e8;
        Box(Left+(B.x+23)*Scale,Top+(B.z+23)*Scale,Scale,Scale,Ink(C));
    }
    const float X=Left+78+float(Mayor->Focus.X/1000.)*Scale,Y=Top+78+float(Mayor->Focus.Y/1000.)*Scale;
    const float D=FMath::Clamp(float(Mayor->Distance)*.00135f,7.f,50.f);
    const double A=FMath::DegreesToRadians(Mayor->Heading);
    auto Mark=[&](double U,double V)
    {
        return FVector2D(X+D*(U*FMath::Cos(A)-V*FMath::Sin(A)),Y+D*(U*FMath::Sin(A)+V*FMath::Cos(A)));
    };
    FVector2D Q[]={Mark(-.45,-.65),Mark(.62,-.83),Mark(.62,.83),Mark(-.45,.65)};
    for(int I=0;I<4;++I)DrawLine(Q[I].X*K,Q[I].Y*K,Q[(I+1)%4].X*K,Q[(I+1)%4].Y*K,Snow,1.35f*K);
    Zone(Left,Top,156,156,TEXT("map"));
    Label(TEXT("B"),210,Top+12,17,Gold,35,1);
    Button(191,Top+28,39,38,TEXT("+"),TEXT("in"));
    Button(191,Top+72,39,38,TEXT("−"),TEXT("out"));
    Button(191,Top+116,39,38,TEXT(""),TEXT("home"));
    Icon(TEXT("town"),210.5f,Top+135,24);
}
void ACityHUD::MapClick(FVector2D Pixels)
{
    Mayor->FocusTile((Pixels.X/K-105)*47/156,(Pixels.Y/K-MapTop-87)*47/156);
}
void ACityHUD::Toolbar()
{
    struct Slot{const TCHAR* Key;const TCHAR* Caption;const TCHAR* Action;};
    const Slot Slots[]={
        {TEXT("road"),TEXT("Đường & cầu"),TEXT("group/road")},
        {TEXT("house"),TEXT("Dân cư"),TEXT("tool/house")},
        {TEXT("shop"),TEXT("Thương mại"),TEXT("tool/shop")},
        {TEXT("factory"),TEXT("Sản xuất"),TEXT("group/factory")},
        {TEXT("power"),TEXT("Điện nước"),TEXT("group/power")},
        {TEXT("civic"),TEXT("Dân sinh"),TEXT("group/civic")},
        {TEXT("military"),TEXT("Quốc phòng"),TEXT("group/military")},
        {TEXT("remove"),TEXT("Tháo dỡ"),TEXT("tool/remove")}};
    const float Left=W*.5f-484,Top=H-120;
    Card(Left,Top,968,102);
    FString Tip;
    for(int I=0;I<8;++I)
    {
        const float X=Left+8+119*I;
        const Slot& S=Slots[I];
        bool Chosen=Mayor->Group==S.Key || Mayor->Tool==S.Key;
        bool Hot=Over(X,Top+6,117,91);
        if(Chosen||Hot)Box(X,Top+5,117,91,Chosen?Active:Hover);
        if(Chosen)Box(X,Top,117,3,Gold);
        if(I>0)Box(X-1,Top+21,1,60,Edge);
        Icon(S.Key,X+58,Top+37,50);
        Label(S.Caption,X+58,Top+78,17,Chosen?Gold:Snow,110,1);
        Zone(X,Top+4,117,95,S.Action);
        if(Hot && (I==1||I==2))
        {
            const auto& Def=TMQ::BUILDINGS.at(I==1?"house":"shop");
            const bool Expanded=I==1&&Mayor->City.chronicle.choices[5]==1;
            Tip=T(Def.name)+TEXT("   /   ")+N(Def.cost)+TEXT("    •    ")+(Expanded?TEXT("Mỗi cấp cung cấp chỗ ở cho 60 người."):T(Def.description));
        }
    }
    if(!Mayor->Group.IsEmpty())
    {
        TArray<FString> Ids;
        if(Mayor->Group==TEXT("road"))Ids={TEXT("road"),TEXT("bridge")};
        if(Mayor->Group==TEXT("factory"))Ids={TEXT("farm"),TEXT("factory")};
        if(Mayor->Group==TEXT("power"))Ids={TEXT("power"),TEXT("water")};
        if(Mayor->Group==TEXT("civic"))Ids={TEXT("park"),TEXT("clinic"),TEXT("school"),TEXT("lab")};
        if(Mayor->Group==TEXT("military"))Ids={TEXT("barracks"),TEXT("arsenal"),TEXT("airbase"),TEXT("army")};
        const float Pos=W*.5f-Ids.Num()*106.f;
        Card(Pos-6,Top-92,212.f*Ids.Num()+12,82);
        for(int I=0;I<Ids.Num();++I)
        {
            const float X=Pos+I*212;
            if(Ids[I]==TEXT("army"))
            {
                Button(X,Top-85,208,68,TEXT("Quản lý quân đội"),TEXT("panel/defense"),true);continue;
            }
            const auto& Def=TMQ::BUILDINGS.at(TCHAR_TO_UTF8(*Ids[I]));
            const bool Hovered=Over(X,Top-85,208,68);
            Box(X,Top-85,208,68,Hovered?Hover:Well);
            Label(T(Def.name),X+104,Top-64,19,Snow,195,1);
            Label(N(Def.cost)+TEXT("   /   -")+N(Def.upkeep)+TEXT(" mỗi tháng"),X+104,Top-39,16,Gold,193,1);
            Zone(X,Top-85,208,68,TEXT("tool/")+Ids[I]);
            if(Hovered)Tip=Ids[I]==TEXT("factory")&&Mayor->City.chronicle.choices[1]==2?
                TEXT("Tăng ca tạo 130 việc làm mỗi cấp, dùng thêm 6 điện."):T(Def.description);
        }
    }
    if(!Mayor->Tool.IsEmpty())
    {
        const bool Remove=Mayor->Tool==TEXT("remove");
        FString Title=TEXT("Tháo dỡ   /   Hoàn lại 40%");
        if(!Remove)
        {
            const auto& Def=TMQ::BUILDINGS.at(TCHAR_TO_UTF8(*Mayor->Tool));
            Title=T(Def.name)+TEXT("   •   ")+N(Def.cost);
        }
        Card(W*.5f-340,Top-67,680,54);
        Label(Title,W*.5f-320,Top-40,19,Remove?Red:Gold,260);
        const bool Drag=Mayor->Tool==TEXT("road")||Mayor->Tool==TEXT("bridge");
        Label(Drag?TEXT("Kéo chuột trái để nối đường"):TEXT("Bấm chuột trái để thực hiện"),W*.5f-37,Top-40,16,Mist,250);
        Button(W*.5f+232,Top-58,98,36,TEXT("Hủy"),TEXT("close"));
    }
    if(!Tip.IsEmpty())
    {
        const float Y=Top-(Mayor->Group.IsEmpty()?62:146);
        Card(W*.5f-325,Y,650,43);Label(Tip,W*.5f,Y+22,17,Snow,620,1);
    }
}
void ACityHUD::WorldCursor()
{
    const bool Inspect=Mayor->Panel==TEXT("lot");
    if(!Inspect && (Mayor->Tool.IsEmpty()||!Mayor->bHoverTile))return;
    FIntPoint Tile=Inspect?Mayor->Selected:Mayor->CursorTile;
    auto ProjectTo=[&](double X,double Y,FVector2D& P){
        return Mayor->ProjectWorldLocationToScreen(FVector(X*1000.,Y*1000.,24.),P);
    };
    if(!Inspect)
    {
        for(int J=-4;J<=5;++J)for(int I=-4;I<=4;++I)
        {
            auto Grid=[&](double A,double B,double C,double D)
            {
                FVector2D P,Q;
                if(ProjectTo(A,B,P)&&ProjectTo(C,D,Q))DrawLine(P.X,P.Y,Q.X,Q.Y,Ink(0xe3ffd5,.32f),1.f);
            };
            Grid(Tile.X+I-.5,Tile.Y+J-.5,Tile.X+I+.5,Tile.Y+J-.5);
            Grid(Tile.X+J-.5,Tile.Y+I-.5,Tile.X+J-.5,Tile.Y+I+.5);
        }
    }
    FVector2D P[4];
    for(int I=0;I<4;++I)if(!ProjectTo(Tile.X+((I==1||I==2)?.49:-.49),Tile.Y+(I>=2?.49:-.49),P[I]))return;
    FLinearColor C=Inspect?Gold:Mayor->bValid&&Mayor->Tool!=TEXT("remove")?Mint:Red;
    for(int I=0;I<4;++I)
    {
        auto A=P[I],B=P[(I+1)%4];
        DrawLine(A.X,A.Y,B.X,B.Y,Dark,5*K);
        DrawLine(A.X,A.Y,B.X,B.Y,C,3*K);
    }
    if(!Inspect&& !Mayor->Hint.IsEmpty())
    {
        const float Width=FMath::Clamp(23.f+Mayor->Hint.Len()*9.5f,106.f,410.f);
        const float X=FMath::Min(W-Width-6,float(Mouse.X+19)),Y=FMath::Max(4.f,float(Mouse.Y-45));
        Box(X,Y,Width,35,Navy);Label(Mayor->Hint,X+Width*.5f,Y+17,17,C,Width-15,1);
    }
}
void ACityHUD::Overlay()
{
    const FString& Panel=Mayor->Panel;
    if(Panel.IsEmpty())return;
    const auto& City=Mayor->City;
    const auto& S=Mayor->Summary;
    if(Panel==TEXT("treaty")){Diplomacy();return;}
    const float X=W-446,Y=103,L=X+23,R=X+405,A=382;
    float Height=Panel==TEXT("lot")?383:Panel==TEXT("new")?340:Panel==TEXT("menu")?446:610;
    Card(X,Y,428,Height);
    FString Title=TEXT("Vĩnh An");
    if(Panel==TEXT("budget"))Title=TEXT("Ngân sách & dân sinh");
    if(Panel==TEXT("defense"))Title=TEXT("Bộ Quốc phòng");
    if(Panel==TEXT("campaign"))Title=TEXT("Độc lập & liên bang");
    if(Panel==TEXT("orders"))
        for(const auto& Area:City.regions)
            if(Area.id==Mayor->Plan.regionId)Title=TEXT("Mặt trận ")+T(Area.name);
    if(Panel==TEXT("menu"))Title=City.status=="lost"?TEXT("Thị trấn phá sản"):TEXT("Quản lý nhiệm kỳ");
    if(Panel==TEXT("new"))Title=TEXT("Khởi đầu mới");
    if(Panel==TEXT("help"))Title=TEXT("Sổ tay thị trưởng");
    auto* Lot=City.at(Mayor->Selected.X,Mayor->Selected.Y);
    if(Panel==TEXT("lot")&&Lot)Title=T(TMQ::BUILDINGS.at(Lot->type).name);
    Label(Title,L,Y+34,25,Snow,325);
    Button(R-35,Y+16,35,35,TEXT("×"),TEXT("close"));
    Box(L,Y+65,A,1,Edge);
    auto Row=[&](float V,const FString& Key,const FString& Value,FLinearColor Tint)
    {
        Label(Key,L,Y+V,18,Mist,228);Label(Value,R,Y+V,19,Tint,151,2);
    };
    auto Sub=[&](float V,const FString& Text){Label(Text,L,Y+V,16,Gold,A);};
    auto Note=[&](float V,const FString& Text){Label(Text,L,Y+V,17,Mist,A);};
    auto Wide=[&](float V,const FString& Text,const FString& Command,bool Highlight=false,bool Dim=false)
    {Button(L,Y+V,A,42,Text,Command,Highlight,Dim);};
    if(Panel==TEXT("budget"))
    {
        Sub(90,TEXT("DÒNG TIỀN MỖI THÁNG"));
        Row(124,TEXT("Thuế thu được"),SignedN(S.taxRevenue),Mint);
        Row(154,TEXT("Thu từ các lãnh thổ"),SignedN(S.regionIncome),Mint);
        Row(184,TEXT("Vận hành công trình"),SignedN(-S.upkeep),Red);
        Row(214,TEXT("Duy trì quân đội"),SignedN(-S.armyUpkeep),Red);
        Row(244,TEXT("Cống nạp Quốc Mẫu  ")+N(S.tributeRate)+TEXT("%"),SignedN(-S.tribute),Red);
        Row(273,TEXT("Dòng tiền chính sách"),SignedN(S.policyBalance),S.policyBalance<0?Red:Mint);
        Box(L,Y+289,A,1,Edge);
        Row(305,TEXT("Chênh lệch thu chi"),SignedN(S.balance),S.balance<0?Red:Mint);
        Sub(335,TEXT("THUẾ SUẤT"));
        Button(R-166,Y+313,42,40,TEXT("−"),TEXT("tax-"));
        Label(N(City.tax)+TEXT("%"),R-84,Y+334,22,Snow,76,1);
        Button(R-42,Y+313,42,40,TEXT("+"),TEXT("tax+"));
        Note(376,TEXT("Thuế cao làm giảm sự hài lòng của cư dân."));
        Box(L,Y+402,A,1,Edge);
        Sub(428,TEXT("ĐỜI SỐNG CƯ DÂN"));
        Row(461,TEXT("Cư dân / sức chứa"),Ratio(S.population,S.capacity),Snow);
        Row(493,TEXT("Đã tuyển / việc làm"),Ratio(S.workers,S.jobs),Snow);
        Row(525,TEXT("Thất nghiệp"),N(S.unemployment)+TEXT("%"),S.unemployment>20?Red:Mint);
        Row(557,TEXT("Nhu cầu / thực phẩm"),Ratio(S.foodDemand,S.food),S.foodDemand>S.food?Red:Snow);
        Row(588,TEXT("Hài lòng từ chính sách"),SignedN(S.policyHappiness)+TEXT(" điểm"),S.policyHappiness<0?Red:Mint);
    }
    else if(Panel==TEXT("defense"))
    {
        Row(91,TEXT("Quân lực hiện tại"),N(S.strength),Gold);
        Row(122,TEXT("Điểm nghiên cứu"),N(S.research)+TEXT("  (+")+N(S.researchRate)+TEXT(" / tháng)"),Mint);
        Sub(162,TEXT("CÔNG NGHỆ CẤP ")+N(City.tech)+TEXT(" / 3"));
        Wide(182,City.tech>=3?TEXT("Đã nghiên cứu tối đa"):TEXT("Nghiên cứu  •  ")+N(City.researchPointsCost())+TEXT(" điểm  /  ")+N(City.researchCost()),TEXT("research"),false,!City.canResearch().empty());
        int I=0,BaseStrength=0,BaseCost=0;
        for(const auto& Pair:TMQ::UNITS)
        {
            BaseStrength+=City.army.at(Pair.first)*Pair.second.power;
            BaseCost+=City.army.at(Pair.first)*Pair.second.upkeep;
        }
        for(const auto* Id:{"infantry","armor","tank","uav","fighter"})
        {
            const auto& Def=TMQ::UNITS.at(Id);
            const float V=Y+246+56*I++;
            Label(T(Def.name)+TEXT("  × ")+N(City.army.at(Id)),L,V+7,19,Snow,216);
            const int32 Gain=(BaseStrength+Def.power)*(100+City.tech*15)/100-S.strength;
            const int32 Upkeep=City.chronicle.choices[3]==2?(BaseCost+Def.upkeep)*85/100-S.armyUpkeep:Def.upkeep;
            Label(TEXT("+")+N(Gain)+TEXT(" lực    /    -")+N(Upkeep)+TEXT(" mỗi tháng"),L,V+31,15,Mist,222);
            Button(R-142,V-4,142,44,TEXT("+   ")+N(City.recruitCost(Id)),TEXT("unit/")+T(Id),false,!City.canRecruit(Id).empty());
        }
        Note(531,TEXT("Chọn một đơn vị để xem yêu cầu hoặc tuyển quân."));
        Wide(550,TEXT("Xem chiến dịch"),TEXT("panel/campaign"),true);
    }
    else if(Panel==TEXT("campaign"))
    {
        Sub(91,City.invasion?TEXT("KHÁNG CHIẾN GIỮ BẾN"):City.independent?TEXT("LIÊN MINH VĨNH AN"):TEXT("LÃNH THỔ TRỰC THUỘC QUỐC MẪU"));
        Note(120,T(Mayor->Objective.description));
        if(City.independent&&!City.invasion)
        {
            int32 Joined=0,Allies=0;
            for(const auto& Area:City.regions){Joined+=int32(Area.conquered);Allies+=int32(Area.allied);}
            Row(155,TEXT("Vùng đã gia nhập"),Ratio(Joined,int32(City.regions.size())),Gold);
            Row(184,TEXT("Hiệp ước / Tiếp quản"),Ratio(Allies,Joined-Allies),Snow);
            Row(213,TEXT("Thu từ các vùng"),SignedN(S.regionIncome)+TEXT(" / tháng"),Mint);
        }
        else
        {
            Row(155,TEXT("Dân số"),Ratio(S.population,1500),S.population>=1500?Mint:Gold);
            Row(184,TEXT("Mức hài lòng"),N(S.happiness)+TEXT("% / 60%"),S.happiness>=60?Mint:Gold);
            const int Target=City.invasion?City.invasion->strength:100;
            Row(213,S.homeGuard?TEXT("Quân lực + 25 tự vệ"):TEXT("Quân lực"),Ratio(S.strength+S.homeGuard,Target),S.strength+S.homeGuard>=Target?Mint:Gold);
        }
        if(!City.independent)Wide(237,TEXT("Tuyên bố độc lập"),TEXT("independent"),true,!City.canDeclareIndependence().empty());
        else Wide(237,City.invasion?TEXT("Củng cố phòng thủ"):TEXT("Quản lý quân đội"),TEXT("panel/defense"),true);
        Note(302,City.status=="won"?TEXT("Đã hợp nhất ba vùng. Có thể tiếp tục phát triển đô thị."):City.independent?(City.invasion?TEXT("Cần giữ bến tới khi đẩy lùi cuộc phản công."):TEXT("Mỗi vùng có thể gia nhập qua hiệp ước hoặc chiến dịch.")):TEXT("Quốc Mẫu phản công sau 4 tháng với 125 quân lực."));
        Sub(342,City.status=="won"?TEXT("ĐÃ THỐNG NHẤT TOÀN VÙNG"):TEXT("LÃNH THỔ LÂN CẬN"));
        int I=0;
        for(const auto& Region:City.regions)
        {
            float V=Y+371+64*I++;
            const auto& View=Mayor->RegionalViews.at(Region.id);
            const bool ActivePartner=City.accord.regionId==Region.id;
            Label(T(Region.name),L,V,19,Region.conquered?Mint:Snow,184);
            if(Region.conquered)
            {
                Label(TEXT("+")+N(Region.allied?View.AllyRevenue:View.MilitaryRevenue)+TEXT(" mỗi tháng"),L,V+24,16,Mist,200);
                Label(Region.allied?TEXT("Đồng minh"):TEXT("Đã tiếp quản"),R,V+13,19,Mint,157,2);
                continue;
            }
            const auto& Offer=View.Offer;
            const FString Info=ActivePartner?Ratio(City.accord.progress,Offer.months)+TEXT(" tháng  ·  ")+
                (Offer.obstacle.empty()?TEXT("Đúng hẹn"):TEXT("Tạm dừng")):
                N(Region.strength)+TEXT(" lực   /   CN ")+N(Region.tech);
            Label(Info,L,V+24,15,ActivePartner?Gold:Mist,181);
            Button(R-195,V-8,98,43,ActivePartner?TEXT("Tiến độ"):TEXT("Hiệp ước"),TEXT("treaty/")+T(Region.id),ActivePartner||Offer.obstacle.empty());
            Button(R-91,V-8,91,43,TEXT("Tiến công"),TEXT("attack/")+T(Region.id),false,!View.CanAttack);
        }
        Wide(549,TEXT("Biên niên sử    J"),TEXT("book"));
    }
    else if(Panel==TEXT("orders"))
    {
        const auto& Plan=Mayor->Plan;
        const auto Friends=Plan.forces(City),Opponents=Plan.threats(City);
        const int Held=Plan.captured(City);
        const TCHAR* Sites[]={TEXT("Đồi phía bắc"),TEXT("Trung tâm"),TEXT("Bến cảng")};
        const TCHAR* Insignia[]={TEXT("civic"),TEXT("town"),TEXT("water")};
        Sub(93,TEXT("PHÂN BỔ 10 CỤM QUÂN"));
        Note(121,TEXT("Cần chiếm ít nhất hai vị trí để kiểm soát vùng."));
        Note(146,TEXT("Bấm mũi tên để chuyển một cụm lên hoặc xuống."));
        for(int I=0;I<3;++I)
        {
            const float Top=Y+171+I*95;
            const bool HeldHere=Friends[I]>=Opponents[I];
            Box(L,Top,A,85,Well);Box(L,Top,4,85,HeldHere?Mint:Red);
            Icon(Insignia[I],L+32,Top+33,34);
            Label(Sites[I],L+61,Top+21,18,Snow,150);
            Label(TEXT("Ta ")+N(Friends[I])+TEXT("   /   Địch ")+N(Opponents[I]),L+61,Top+46,16,HeldHere?Mint:Red,172);
            for(int J=0;J<10;++J)Box(L+61+J*15,Top+64,12,5,J<Plan.groups[I]?Gold:Edge);
            Label(N(Plan.groups[I]),R-76,Top+42,26,Gold,53,1);
            if(I>0)Button(R-46,Top+5,38,35,TEXT("↑"),TEXT("move/")+N(I)+N(I-1));
            if(I<2)Button(R-46,Top+45,38,35,TEXT("↓"),TEXT("move/")+N(I)+N(I+1));
        }
        Row(476,TEXT("Dự kiến kiểm soát"),Ratio(Held,3),Held>=2?Mint:Red);
        const auto& View=Mayor->RegionalViews.at(Plan.regionId);
        Note(508,TEXT("Thu mỗi tháng nếu thắng  +")+N(View.MilitaryRevenue)+TEXT("    /    Ký hiệp ước  +")+N(View.AllyRevenue));
        Button(L,Y+546,130,46,TEXT("Quay lại"),TEXT("panel/campaign"));
        Button(L+142,Y+546,A-142,46,TEXT("Phát lệnh tiến công"),TEXT("launch"),Held>=2,Held<2);
    }
    else if(Panel==TEXT("lot")&&Lot)
    {
        const auto& Def=TMQ::BUILDINGS.at(Lot->type);
        Row(94,TEXT("Cấp công trình"),N(Lot->level),Gold);
        const bool Overtime=Lot->type=="factory"&&City.chronicle.choices[1]==2;
        Note(127,Overtime?TEXT("Tăng ca tạo 130 việc làm mỗi cấp, thêm 6 điện."):
            Lot->type=="house"&&City.chronicle.choices[5]==1?TEXT("Mỗi cấp cung cấp chỗ ở cho 60 người."):T(Def.description));
        Row(161,TEXT("Chi phí mỗi tháng"),SignedN(-Def.upkeep*Lot->level),Red);
        Row(191,TEXT("Điện / nước tiêu thụ"),Ratio((Def.powerDemand+(Overtime?6:0))*Lot->level,Def.waterDemand*Lot->level),Snow);
        const auto Cost=City.upgradeCost(Lot->x,Lot->z);
        Wide(219,Cost?TEXT("Nâng cấp   •   ")+N(Cost):TEXT("Không còn cấp nâng cấp"),TEXT("upgrade"),Cost>0,Cost==0);
        Wide(270,Lot->type=="hall"?TEXT("Công trình được bảo vệ"):TEXT("Tháo dỡ   •   +")+N(City.refund(Lot->x,Lot->z)),TEXT("clear"),false,Lot->type=="hall");
        Wide(321,TEXT("Xem cận cảnh    G"),TEXT("inspect"));
    }
    else if(Panel==TEXT("menu"))
    {
        Sub(95,TEXT("TMQ CITY    /    ")+GameDate(City.month));
        Wide(119,TEXT("Tiếp tục"),TEXT("close"),true);
        Wide(171,TEXT("Lưu thành phố    F5"),TEXT("save"));
        Wide(223,TEXT("Tải bản lưu    F9"),TEXT("load"));
        Wide(275,TEXT("Tải bản lưu tự động"),TEXT("auto"));
        Wide(327,TEXT("Nhiệm kỳ mới"),TEXT("panel/new"));
        Wide(379,TEXT("Sổ tay thị trưởng    F1"),TEXT("panel/help"));
    }
    else if(Panel==TEXT("new"))
    {
        Note(91,TEXT("Tiến trình chưa lưu sẽ mất khi chọn kịch bản."));
        Wide(118,TEXT("Vĩnh An  /  1.360 dân"),TEXT("start"),true);
        Note(183,TEXT("Thị trấn đang nộp 18% tiền thuế cho Quốc Mẫu."));
        Wide(210,TEXT("Khai hoang  /  85 dân"),TEXT("frontier"));
        Note(274,TEXT("Bắt đầu từ vài mái nhà. Cần cấp điện và nước."));
        Note(303,TEXT("Bản lưu thủ công vẫn được giữ nguyên."));
    }
    else if(Panel==TEXT("help"))
    {
        Sub(94,TEXT("TỪ THỊ TRẤN ĐẾN QUỐC GIA"));
        Note(126,TEXT("Xây nhà trong phạm vi hai ô tính từ đường."));
        Note(156,TEXT("Chọn công trình để nâng cấp hoặc tháo dỡ."));
        Note(186,TEXT("Viện nghiên cứu mở công nghệ quốc phòng."));
        Note(216,TEXT("Cần 125 lực giữ bến, có thể dùng 25 tự vệ."));
        Sub(259,TEXT("ĐIỀU KHIỂN"));
        Row(293,TEXT("Di chuyển"),TEXT("W A S D"),Snow);
        Row(324,TEXT("Xoay và nghiêng"),TEXT("Kéo chuột phải"),Snow);
        Row(355,TEXT("Thu phóng / góc phố"),TEXT("Con lăn / V"),Snow);
        Row(386,TEXT("Cận cảnh / về trung tâm"),TEXT("G / Home"),Snow);
        Row(417,TEXT("Hủy công cụ"),TEXT("Chuột phải"),Snow);
        Row(448,TEXT("Tạm dừng / tiếp tục"),TEXT("Phím cách"),Snow);
        Row(479,TEXT("Đường / nhà"),TEXT("R / H"),Snow);
        Row(510,TEXT("Ngân sách / quân đội"),TEXT("B / M"),Snow);
        Note(548,TEXT("J  Biên niên sử và nhật ký   ·   Tự lưu mỗi 3 tháng"));
        Note(579,TEXT("N cao ốc · K bến đêm · L ánh sáng · T tháp · F cờ"));
    }
}

// Wide fixed-layout reading view. All hit boxes use HUD units, including on
// ultrawide screens. The city is left in place behind a translucent scrim.
void ACityHUD::Book()
{
    const auto& City=Mayor->City;
    const bool Journal=Mayor->Panel==TEXT("journal");
    const int32 Index=Mayor->StoryIndex;
    const auto& Page=Mayor->Story;
    const int32 Vote=City.chronicle.choices[Index];
    const bool End=Index==TMQ::ChapterCount-1&&Vote;
    const float X=(W-946)*.5f,Y=(H-692)*.5f,L=X+28,R=L+890;
    const auto Paper=Ink(0x102638),Blue=Ink(0x19384b),Subtle=Ink(0x8baebf);
    Box(0,0,W,H,Ink(0x031321,.64f));
    Zone(0,0,W,H,TEXT("block"));
    Box(X+6,Y+9,946,692,Ink(0x02080d,.38f));
    Box(X,Y,946,692,Paper);
    Box(X,Y,946,3,Gold);
    Icon(TEXT("town"),L+20,Y+40,40);
    Label(TEXT("Lời thề bên sông"),L+54,Y+38,27,Snow,316);
    Label(TEXT("VĨNH AN"),L+330,Y+39,15,Gold,113);
    Button(R-337,Y+19,139,40,TEXT("Cốt truyện"),TEXT("page/")+N(Index),!Journal);
    Button(R-190,Y+19,132,40,TEXT("Nhật ký"),TEXT("journal/0"),Journal);
    Button(R-40,Y+19,40,40,TEXT("×"),TEXT("close"));
    if(Journal)
    {
        const int P=Mayor->JournalPage;
        const int Count=int(City.events.size());
        const int Pages=FMath::Max(1,(Count+4)/5);
        Box(L,Y+78,890,1,Edge);
        Label(TEXT("Sổ nghị sự"),L,Y+111,26,Snow,420);
        Label(GameDate(City.month),R,Y+111,17,Gold,230,2);
        for(int I=0;I<5;++I)
        {
            const int Entry=P*5+I;
            if(Entry>=Count)break;
            const auto& Event=City.events[Entry];
            const float Y0=Y+143+I*94;
            const auto Mark=Event.type=="success"?Mint:Event.type=="info"?Subtle:Event.type=="warning"?Gold:Red;
            Box(L,Y0,890,1,Edge);Box(L,Y0+18,4,48,Mark);
            Label(FString::Printf(TEXT("%02d / %d"),Event.month%12+1,2026+Event.month/12),L+17,Y0+26,18,Mark,119);
            Paragraph(T(Event.text),L+144,Y0+24,738,18,Snow,3);
        }
        if(!Count)Label(TEXT("Chưa có sự kiện nào."),L,Y+178,19,Mist,800);
        if(P>0)Button(L,Y+621,156,44,TEXT("‹  Mới hơn"),TEXT("journal/")+N(P-1));
        if(P+1<Pages)Button(R-156,Y+621,156,44,TEXT("Cũ hơn  ›"),TEXT("journal/")+N(P+1));
        Label(TEXT("Trang  ")+Ratio(P+1,Pages),W*.5f,Y+643,17,Mist,310,1);
        return;
    }
    TMQ::DrawChronicleArt(Canvas.Get(),L*K,(Y+76)*K,890*K,166*K,Index);
    const int Pending=City.nextChapter();
    for(int I=0;I<TMQ::ChapterCount;++I)
    {
        const float Step=890.f/TMQ::ChapterCount;
        const float Left=L+Step*I;
        const bool Current=I==Index,Chosen=I<Pending,Future=I>Pending;
        if(Current||(!Future&&Over(Left,Y+246,Step,39)))Box(Left,Y+245,Step-1,39,Blue);
        const FString Name=FString::Printf(TEXT("Chương %02d"),I+1);
        Label(Name,Left+Step*.5f,Y+264,17,Current?Gold:Chosen?Mint:Future?Ink(0x7290a2):Snow,Step-26,1);
        Box(Left,Y+283,Step-3,Current?3:1,Current?Gold:Chosen?Mint:Edge);
        if(!Future)Zone(Left,Y+245,Step-1,41,TEXT("page/")+N(I));
    }
    const bool Locked=!Vote&&!Mayor->StoryGate.IsEmpty();
    int32 HoverChoice=-1;
    const FString Title=End?T(TMQ::EndingTitle(City)):T(Page.title);
    Label(Title,L,Y+322,32,Snow,542);
    Label(Vote?GameDate(City.chronicle.dates[Index]):GameDate(City.month),R,Y+321,18,Mist,283,2);
    Label(End?TEXT("HỒI KẾT    /    LIÊN BANG VĨNH AN"):T(Page.voice),L,Y+358,18,Gold,800);
    if(Vote)
    {
        const auto& Selected=Page.options[Vote-1];
        Paragraph(T(End?TMQ::EndingText(City):Selected.response),L,Y+397,880,20,Snow,3);
        Box(L,Y+477,890,112,Blue);Box(L,Y+477,4,112,Mint);
        Label(TEXT("ĐÃ THÔNG QUA"),L+22,Y+501,15,Mint,240);
        Label(T(Selected.title),L+22,Y+533,23,Snow,600);
        Label(T(Selected.effect),L+22,Y+565,18,Mist,840);
        Label(Selected.cost?TEXT("Đã chi  ")+N(Selected.cost):TEXT("Không tốn phí ban đầu"),R-22,Y+531,17,Gold,255,2);
    }
    else if(Locked)
    {
        Paragraph(Mayor->StoryGate,L,Y+402,880,20,Snow,2);
        Box(L,Y+467,890,122,Blue);Box(L,Y+467,4,122,Gold);
        Label(TEXT("MỤC TIÊU HIỆN TẠI"),L+22,Y+492,15,Gold,343);
        Label(T(Mayor->Objective.title),L+22,Y+524,23,Snow,560);
        Label(Ratio(Mayor->Objective.current,Mayor->Objective.target),R-22,Y+524,20,Gold,231,2);
        Label(T(Mayor->Objective.description),L+22,Y+562,18,Mist,834);
    }
    else
    {
        Paragraph(T(Page.narrative),L,Y+393,886,20,Snow,3);
        for(int I=0;I<2;++I)
        {
            const auto& Choice=Page.options[I];
            const bool Poor=Choice.cost>0&&Choice.cost>City.money;
            const float Left=L+I*453,Top=Y+478;
            const bool Hot=Over(Left,Top,437,119);
            if(Hot)HoverChoice=I;
            const auto Accent=Poor?Red:(I?Mint:Gold);
            Box(Left,Top,437,119,Hot?Hover:Blue);
            Box(Left,Top,437,3,Accent);
            Label(T(Choice.title),Left+18,Top+30,22,Hot?Accent:Snow,399);
            Paragraph(T(Choice.effect),Left+18,Top+59,397,16,Mist,2);
            const FString Cost=Choice.cost?(Poor?TEXT("Thiếu  ")+N(Choice.cost-City.money):TEXT("Chi  ")+N(Choice.cost)):TEXT("Không tốn phí ban đầu");
            Label(Cost,Left+18,Top+100,16,Accent,240);
            Label(Poor?TEXT("Chưa đủ tiền"):TEXT("Chọn   ›"),Left+417,Top+100,17,Accent,126,2);
            Zone(Left,Top,437,119,TEXT("vote/")+N(I+1));
        }
    }
    Box(L,Y+615,890,1,Edge);
    Icon(TEXT("cash"),L+14,Y+651,26);
    Label(N(City.money),L+38,Y+650,20,Gold,138);
    if(Vote&&Index+1<TMQ::ChapterCount)
    {
        Label(TEXT("Quyết định đã có hiệu lực."),L+185,Y+650,17,Mint,364);
        Button(R-211,Y+628,211,44,TEXT("Chương kế tiếp   ›"),TEXT("page/")+N(Index+1),true);
    }
    else if(Locked&&Index>=2)
    {
        Label(TEXT("Lịch tạm dừng trong lúc đọc."),L+185,Y+650,17,Subtle,368);
        Button(R-211,Y+628,211,44,TEXT("Mở chiến dịch   ›"),TEXT("panel/campaign"),true);
    }
    else
    {
        const FString Hint=HoverChoice>=0?Mayor->StoryForecast[HoverChoice]:
            End?TEXT("Bạn có thể tiếp tục xây dựng liên bang."):Locked?TEXT("Lịch tạm dừng trong lúc đọc."):
            TEXT("Chọn một lần cho cả nhiệm kỳ. Rê chuột để xem dự báo.");
        Label(Hint,L+170,Y+650,16,HoverChoice>=0?Snow:Subtle,510);
        Button(R-182,Y+628,182,44,Locked||End?TEXT("Về thành phố"):TEXT("Quyết định sau"),TEXT("close"));
    }
}

void ACityHUD::Diplomacy()
{
    const auto& City=Mayor->City;
    const std::string Id=TCHAR_TO_UTF8(*Mayor->Partner);
    const auto It=std::find_if(City.regions.begin(),City.regions.end(),[&Id](const TMQ::Region& Rg){return Rg.id==Id;});
    if(It==City.regions.end())return;
    const auto& Region=*It;
    const auto& View=Mayor->RegionalViews.at(Id);
    const auto& Offer=View.Offer;
    const float X=W-446,Y=103,L=X+23,R=X+405,A=382;
    const bool ActiveDeal=City.accord.regionId==Id;
    const bool Done=Region.conquered;
    const bool Ready=Offer.obstacle.empty();
    Card(X,Y,428,610);
    Label(T(Region.name),L,Y+34,25,Snow,327);
    Button(R-35,Y+16,35,35,TEXT("×"),TEXT("close"));
    Box(L,Y+65,A,1,Edge);
    Label(TEXT("NGOẠI GIAO    /    ")+T(Offer.title).ToUpper(),L,Y+91,16,Gold,A);
    Paragraph(T(Offer.story),L,Y+124,A,18,Snow,4);
    Box(L,Y+212,A,114,Well);
    Label(TEXT("CAM KẾT TRONG ")+N(Offer.months)+TEXT(" THÁNG"),L+15,Y+234,15,Mist,A-30);
    Paragraph(T(Offer.requirements),L+15,Y+265,A-30,17,Snow,3);
    const auto Row=[&](float V,const FString& Key,const FString& Value,FLinearColor Tint)
    {
        Label(Key,L,Y+V,17,Mist,211);Label(Value,R,Y+V,18,Tint,163,2);
    };
    if(ActiveDeal||Done)
    {
        Row(351,TEXT("Số tháng đạt cam kết"),Ratio(Done?Offer.months:City.accord.progress,Offer.months),Mint);
        Box(L,Y+370,A,5,Well);Box(L,Y+370,A*(Done?1.f:float(City.accord.progress)/FMath::Max(1,Offer.months)),5,Mint);
    }
    else Row(351,City.chronicle.choices[3]==1?TEXT("Phí ký kết  (−25%)"):TEXT("Phí ký kết một lần"),N(Offer.fee),Gold);
    Row(397,TEXT("Thu khi kết minh"),TEXT("+")+N(View.AllyRevenue)+TEXT(" / tháng"),Mint);
    if(ActiveDeal&&Mayor->bConfirmWithdrawal)
    {
        Paragraph(TEXT("Rút khỏi đàm phán sẽ mất toàn bộ tiến độ và phí đã nộp."),L,Y+433,A,17,Red,2);
        Button(L,Y+485,170,43,TEXT("Giữ cam kết"),TEXT("retain"),true);
        Button(L+181,Y+485,A-181,43,TEXT("Xác nhận rút"),TEXT("withdraw"));
    }
    else
    {
        const FString State=Done?TEXT("Đã gia nhập liên bang."):Ready?(ActiveDeal?TEXT("Đang thực hiện. Nếu thiếu điều kiện, tiến độ sẽ được giữ lại."):
            TEXT("Đủ điều kiện. Rút khỏi đàm phán sẽ mất phí và tiến độ.")):
            (ActiveDeal?TEXT("Tạm dừng. "):TEXT(""))+T(Offer.obstacle);
        Paragraph(State,L,Y+433,A,17,Ready||Done?Mint:Gold,2);
        if(!Done)Button(L,Y+485,A,43,ActiveDeal?TEXT("Rút khỏi đàm phán"):TEXT("Ký cam kết   •   ")+N(Offer.fee),
            ActiveDeal?TEXT("withdraw"):TEXT("sign"),!ActiveDeal&&Ready,!ActiveDeal&&!Ready);
    }
    Button(L,Y+547,A,43,TEXT("‹   Độc lập & liên bang"),TEXT("panel/campaign"));
}
