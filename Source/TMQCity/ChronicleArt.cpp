#include "ChronicleArt.h"
#include "Engine/Canvas.h"
#include <initializer_list>

namespace TMQ
{
namespace chronicle
{
using Tint=uint32;
constexpr Tint Deep=0x102537, Pine=0x143847, Wood=0x21505a, Tile=0x984335;
constexpr Tint Coral=0xe6714c, Ochre=0xe7a754, Cream=0xffefc1, Gold=0xffce75;
constexpr Tint Blue=0x386773, Mint=0x79af9f, Foam=0xc2d2ab;

struct Palette
{
    Tint zenith,sky,horizon,cloud,distant,middle,water,lit;
    float sunX,sunY;
};

// The geographic landmarks stay put while the weather, silhouettes and
// river traffic progress from a tributary port to the federal capital.
constexpr Palette Colors[]={
    {0x416779,0xe59772,0xffcd82,0xffd49e,0x998078,0x596b74,0x457a7b,0xe1a464,423,61},
    {0x428592,0x9fb7a2,0xffd399,0xffebc0,0x8b9d8e,0x587e80,0x4e908f,0xe4be78,410,48},
    {0x594f67,0xe17c61,0xffbf66,0xffcf88,0xa26b63,0x5d6070,0x456a77,0xde8854,414,55},
    {0x1e435f,0x7e8295,0xf39a6d,0xe9b18b,0x755e6b,0x405c6b,0x31566e,0xdc8560,439,63},
    {0x387882,0x87b8aa,0xffd596,0xffe5ae,0x92a18c,0x608883,0x488c8b,0xdec281,431,45},
    {0x1d4761,0xc67e72,0xfabb78,0xffd69d,0x8d7175,0x526877,0x3d747b,0xf1a55c,427,52}
};

struct Point { float x,y; };

struct Print
{
    float left,top,sx,sy;
    int chapter;
    const Palette& p;
    TArray<FCanvasUVTri> tris;

    FVector2D pixel(Point v) const
    {
        return {left+sx*FMath::Clamp(v.x,0.f,890.f),top+sy*FMath::Clamp(v.y,0.f,166.f)};
    }
    static FLinearColor ink(Tint c)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(c>>16),uint8(c>>8),uint8(c),255));
    }
    void vertexColors(Point a,Point b,Point c,FLinearColor ca,FLinearColor cb,FLinearColor cc)
    {
        FCanvasUVTri& t=tris.AddDefaulted_GetRef();
        t.V0_Pos=pixel(a);t.V1_Pos=pixel(b);t.V2_Pos=pixel(c);
        t.V0_UV=t.V1_UV=t.V2_UV=FVector2D::ZeroVector;
        t.V0_Color=ca;t.V1_Color=cb;t.V2_Color=cc;
    }
    void tri(Point a,Point b,Point c,Tint color)
    {
        const auto v=ink(color);
        vertexColors(a,b,c,v,v,v);
    }
    void quad(Point a,Point b,Point c,Point d,Tint color)
    {
        const auto v=ink(color);
        vertexColors(a,b,c,v,v,v);vertexColors(a,c,d,v,v,v);
    }
    void rect(float x,float y,float w,float h,Tint c)
    {
        quad({x,y},{x+w,y},{x+w,y+h},{x,y+h},c);
    }
    void gradient(float y,float h,Tint ca,Tint cb)
    {
        const auto a=ink(ca),b=ink(cb);
        vertexColors({0,y},{890,y},{890,y+h},a,a,b);
        vertexColors({0,y},{890,y+h},{0,y+h},a,b,b);
    }
    void stroke(Point a,Point b,float w,Tint color)
    {
        const float x=b.x-a.x,y=b.y-a.y;
        const float k=.5f*w*FMath::InvSqrt(FMath::Max(.001f,x*x+y*y));
        const float u=y*k,v=-x*k;
        quad({a.x+u,a.y+v},{b.x+u,b.y+v},{b.x-u,b.y-v},{a.x-u,a.y-v},color);
    }
    void disc(float x,float y,float r,Tint color,int n=12)
    {
        const auto at=[&](int i){
            const float a=2.f*PI*float(i%n)/n;
            return Point{x+r*FMath::Cos(a),y+r*FMath::Sin(a)};
        };
        for(int i=0;i<n;++i)tri({x,y},at(i),at(i+1),color);
    }
    void streak(float x,float y,float w,float h,Tint color)
    {
        quad({x,y},{x+.28f*w,y-h*.49f},{x+w,y-.2f*h},{x+.65f*w,y+h*.51f},color);
    }
    void ridge(std::initializer_list<Point> path,float bottom,Tint color)
    {
        Point a=*path.begin();
        for(auto it=path.begin()+1;it!=path.end();++it)
        {
            const Point b=*it;
            quad(a,b,{b.x,bottom},{a.x,bottom},color);
            a=b;
        }
    }
    void bird(float x,float y,float s)
    {
        tri({x-6*s,y-2*s},{x-1.8f*s,y-1.6f*s},{x,y+1.6f*s},Deep);
        tri({x-.5f*s,y+1.5f*s},{x+2.9f*s,y-2.3f*s},{x+6*s,y-3*s},Deep);
    }
    void evening()
    {
        gradient(0,58,p.zenith,p.sky);
        gradient(58,49,p.sky,p.horizon);
        // The thin, offset cloud cuts are flat screens over a graduated sky.
        streak(0,22,129,3,p.cloud);streak(42,17,43,1.1f,p.cloud);
        streak(194,39,107,3,p.cloud);streak(224,42,119,1.6f,p.cloud);
        streak(495,25,128,2,p.cloud);streak(528,21,51,2.4f,p.cloud);
        streak(705,44,180,3,p.cloud);streak(775,40,66,1.3f,p.cloud);
        disc(p.sunX,p.sunY,29,0xffda89,44);
        disc(p.sunX,p.sunY,26.7f,0xffefbb,44);
        streak(p.sunX-67,p.sunY+8,58,2.6f,p.cloud);
        streak(p.sunX+11,p.sunY+14,97,2.1f,p.cloud);
        streak(p.sunX+28,p.sunY+10,44,1.5f,p.cloud);
        ridge({{0,54},{37,35},{71,48},{91,44},{112,40},{152,55},{193,63},{240,51},
               {257,54},{311,41},{344,56},{363,59},{397,79},{428,82},{461,75},{492,59},
               {503,61},{555,42},{579,51},{609,47},{656,59},{694,45},{729,57},{788,32},
               {804,33},{861,52},{890,41}},107,p.distant);
        tri({257,54},{311,41},{284,53},p.cloud);
        tri({555,42},{579,51},{562,49},p.cloud);
        tri({788,32},{767,47},{738,54},p.sky);
        ridge({{0,46},{29,57},{53,53},{82,63},{119,61},{157,74},{197,71},{229,64},
               {251,69},{278,65},{312,76},{344,73},{363,80},{404,91},{476,85},{503,76},
               {530,71},{549,68},{586,70},{623,56},{658,68},{701,66},{748,75},{783,66},
               {812,52},{841,57},{871,44},{890,47}},108,p.middle);
        streak(261,77,90,2,p.distant);streak(449,87,86,1.7f,p.distant);
        ridge({{0,61},{44,71},{81,69},{123,81},{172,72},{201,85},{229,83},{277,88},
               {289,85},{312,91},{337,95},{372,96},{407,100},{462,101},{509,96},{528,91},
               {557,87},{584,88},{629,83},{657,87},{687,79},{733,87},{763,78},{794,67},
               {824,74},{860,61},{890,59}},108,0x315866);
        bird(328,30,1.14f);bird(346,37,.75f);bird(356,25,.89f);bird(489,39,.78f);
        if(chapter>=4){bird(504,33,1.11f);bird(516,39,.65f);}
    }
    void water()
    {
        gradient(105,61,p.water,0x173948);
        rect(0,105,890,1.3f,Foam);
        for(int i=0;i<42;++i)
        {
            const float x=float((37+i*193)%873),y=109+float((i*29)%56);
            streak(x,y,11+float(i*31%62),i%4==0?1.7f:1.f,i%5==0?Mint:i%3?Blue:Wood);
        }
        // Discontinuous flecks leave room for cool current between the
        // narrow streaks of hot ivory in the sun's reflection.
        for(int i=0;i<24;++i)
        {
            const float k=i/24.f,y=107+i*2.33f;
            const float dx=float(i*19%31-15)*(1.f+1.7f*k);
            const float w=14+float(i*37%46)*(1.f-.39f*k);
            streak(p.sunX+dx-w*.5f,y,w,1.3f+float(i%3)*.59f,i%4==1?Cream:i%3?Gold:p.lit);
            if(i%2==0)streak(p.sunX-dx+23,y+.97f,9+i%13,1.28f,p.lit);
        }
        for(int i=0;i<12;++i)
        {
            const float x=109+float((i*67)%148),y=127+float((i*17)%32);
            streak(x,y,6+float(i*7%21),1.4f,i%3?0xb98353:Gold);
        }
    }
    void town()
    {
        const int count=chapter==0?0:chapter==1?5:chapter==2?7:chapter==3?9:chapter==4?11:14;
        for(int i=0;i<count;++i)
        {
            const float x=i%2?56.f+i*16.4f:835.f-i*17.3f;
            const float h=12+float(i*13%21)+chapter*(i%3==2?7.f:3.5f);
            const float w=11+float(i*7%12);
            const float y=105-h;
            const Tint shade=i%2?0x2c5661:0x244a5c;
            rect(x,y,w,h,shade);rect(x+w*.73f,y,.27f*w,h,0x416574);
            rect(x+2,y-3,w*.63f,3,shade);
            if(i%3==2)rect(x+w*.5f,y-10,1,9,shade);
            for(int j=1;j<=4;++j)
            {
                const float v=y+j*5;
                if(v<100)rect(x+2,v,(i+j)%3?.47f*w:.27f*w,1.6f,(i+j)%3?Mint:Gold);
            }
        }
    }
    void bridge()
    {
        const float start=538,end=802,span=end-start;
        const auto arch=[&](float t,float dx,float dy){
            return Point{start+dx+span*t,96.f+dy-4.f*(chapter>=4?51.f:45.f)*t*(1.f-t)};
        };
        for(int i=0;i<22;++i)
        {
            const float t=i/22.f,u=(i+1)/22.f;
            const auto a=arch(t,0,0),b=arch(u,0,0);
            if(i>0&&i%2==0)stroke(a,{a.x,96},1.2f,0xba6851);
            quad(arch(t,6,3),arch(u,6,3),arch(u,6,6),arch(t,6,6),Tile);
            quad(a,b,arch(u,0,4.8f),arch(t,0,4.8f),0xb94c37);
            quad(arch(t,0,-1.3f),arch(u,0,-1.3f),arch(u,0,.7f),arch(t,0,.7f),0xff9860);
            if(i%2==1)stroke(b,arch(u,6,3),1.1f,Ochre);
        }
        for(float x : {510.f,538.f,802.f,846.f})
        {
            quad({x-6,99},{x+6,99},{x+3,115},{x-3,115},Pine);
            rect(x-9,113,18,3.1f,Deep);
            streak(x-16,117,35,2,Wood);streak(x-7,121,26,1.6f,Mint);
        }
        rect(493,94,397,6,Deep);
        rect(493,94,397,1.7f,Coral);rect(493,99,397,1.5f,0x934834);
        for(int i=0;i<12;++i)
        {
            const float x=504+i*33.f;
            rect(x,88,1.35f,6,Deep);rect(x-1,87,3.5f,2,Gold);
            if(i%3==0)streak(x-11,110,24,1.6f,Ochre);
        }
        for(int i=0;i<9;++i)
        {
            const float x=570+float(i*53%183);
            streak(x,115+float(i*7%25),10+float(i%4)*5,1.7f,i%3==1?0xc87352:0x925853);
        }
    }
    void flag(float x,float y,float scale,Tint color)
    {
        const auto v=[&](float a,float b){return Point{x+a*scale,y+b*scale};};
        quad(v(0,0),v(13,-1),v(12,10),v(0,11),color);
        quad(v(13,-1),v(21,2),v(20,12),v(12,10),color==Coral?Tile:Wood);
        quad(v(21,2),v(32,0),v(29,10),v(20,12),color);
        quad(v(4,5),v(7,2),v(10,5),v(7,8),Cream);
        tri(v(8,5),v(12,4),v(10,6),Cream);
    }
    void roof(float x,float y,float w,float h)
    {
        // Raised corners and a gilded ridge are shared by the village
        // pavilion and the belfry that remains visible in every chapter.
        const auto v=[&](float a,float b){return Point{x+a*w,y+b*h};};
        for(float s : {-1.f,1.f})
        {
            quad(v(0,-1),v(.26f*s,-.41f),v(.76f*s,-.08f),v(0,0),s<0?Tile:Coral);
            tri(v(.76f*s,-.08f),v(s,-.31f),v(.85f*s,.12f),Tile);
            quad(v(0,-.09f),v(.76f*s,-.08f),v(.85f*s,.12f),v(0,.16f),Deep);
            stroke(v(0,-1),v(.34f*s,-.35f),1.22f,Gold);
            stroke(v(.34f*s,-.35f),v(.78f*s,-.09f),1.22f,Ochre);
        }
    }
    void pavilion(float x,float y,float w,float h)
    {
        rect(x-w*.73f,y,w*1.46f,h,Deep);
        rect(x-w*.647f,y+3,w*1.30f,h*.58f,0xb66039);
        for(int i=-2;i<=2;++i)
            rect(x+i*w*.244f-w*.085f,y+3,w*.17f,h*.54f,i%2?Gold:0xffe3a1);
        rect(x-w*.78f,y+h*.67f,w*1.56f,1.45f,Ochre);
        roof(x,y,w,h*.64f);
    }
    void pine(float x,float y,float size,Tint c)
    {
        rect(x-size*.029f,y-.57f*size,.058f*size,.57f*size,c);
        for(int i=0;i<3;++i)
        {
            const float k=size*(.14f+i*.048f);
            tri({x,y-size*(1.f-.20f*i)},{x-k,y-size*(.61f-.22f*i)},{x+k,y-size*(.63f-.21f*i)},c);
        }
    }
    void port()
    {
        ridge({{0,83},{32,88},{73,101},{111,99},{146,106},{207,98},{244,106},{268,105},
               {298,111},{317,110},{346,119}},119,Pine);
        // An irregular quay edge and timber piles break up its reflection.
        quad({0,114},{301,114},{268,124},{0,130},Deep);
        quad({0,124},{284,122},{243,131},{0,149},Deep);
        streak(0,139,209,4,Wood);
        for(int i=0;i<7;++i)
        {
            const float x=250+i*12.f;
            rect(x,114,3,13-i%3,Deep);
        }
        rect(245,113,84,3,Deep);rect(245,112,84,1.3f,Ochre);
        for(int i=0;i<6;++i)pine(19+i*14.f,113,43+float(i*13%23),Pine);
        pavilion(87,92,36,23);pavilion(246,94,32,19);
        pavilion(284,102,19,12);
        const float x=166;
        rect(x-20,69,40,46,Deep);
        rect(x-13,70,26,37,Wood);
        rect(x-15,62,30,26,Deep);rect(x-13,64,26,21,Wood);
        rect(x-11,66,22,19,Deep);
        disc(x,75,8.4f,Ochre,20);disc(x,75,6.9f,Cream,20);
        stroke({x,70},{x,75},1.42f,Deep);stroke({x,75},{x+4,77},1.55f,Deep);
        roof(x,62,26,13);
        rect(x-6,44,12,10,Deep);rect(x-3,46,6,6,Gold);roof(x,45,14,8);
        const float y=chapter==2?6.f:chapter>=3?9.f:16.f;
        rect(x-1,y,1.9f,39-y,Deep);disc(x,y,1.82f,Gold,8);
        flag(x+1,y+2,chapter==2?1.64f:chapter>=3?1.32f:.92f,chapter<2?Wood:Coral);
        pavilion(x,93,55,24);
        rect(x-9,98,18,18,Deep);
        rect(x-5,100,10,16,Tile);rect(x-.86f,100,1.72f,16,Deep);
        for(float px : {114.f,218.f})
        {
            rect(px,86,1.5f,29,Deep);rect(px-2.5f,88,6.5f,7,Coral);
            rect(px-.7f,88,2.8f,7,Gold);
        }
        for(int i=0;i<5;++i)pine(4+i*12.f,134,float(83-i*9+(i%2)*20),Deep);
        pine(75,124,29,Deep);pine(231,117,25,Deep);
    }
    void sampan(float x,float y,float k,bool ferry)
    {
        const auto v=[&](float a,float b){return Point{x+a*k,y+b*k};};
        streak(x-63*k,y+4*k,107*k,3*k,Deep);
        streak(x-83*k,y+7*k,49*k,1.8f*k,Mint);
        streak(x-21*k,y+9*k,44*k,1.5f*k,Ochre);
        tri(v(-46,-11),v(-24,-7),v(-29,1),Deep);
        quad(v(-39,-8),v(38,-9),v(33,1),v(-29,1),Deep);
        tri(v(49,-12),v(33,1),v(31,-8),Deep);
        stroke(v(-35,-6),v(36,-7),1.6f*k,Coral);
        stroke(v(36,-7),v(50,-13),1.6f*k,Ochre);
        if(ferry)
        {
            quad(v(-28,-9),v(-26,-21),v(26,-21),v(33,-9),Pine);
            for(int i=0;i<6;++i)
                rect(x+(-23+8*i)*k,y-18*k,6*k,6*k,i%3?Gold:Cream);
            stroke(v(-32,-22),v(30,-22),2.9f*k,Deep);
            stroke(v(-6,-22),v(-6,-35),1.45f*k,Deep);
            flag(x-6*k,y-35*k,.43f*k,Coral);
        }
        else
        {
            quad(v(-21,-9),v(-15,-19),v(10,-19),v(17,-9),Tile);
            quad(v(-21,-12),v(-13,-21),v(10,-21),v(17,-12),0xc68045);
            tri(v(3,-11),v(10,-21),v(17,-10),Deep);
            stroke(v(-12,-20),v(-16,-9),1.35f*k,Deep);
            rect(x-5*k,y-17*k,5*k,7*k,Gold);
            tri(v(21,-9),v(24,-21),v(31,-9),Deep);
            disc(x+24*k,y-22*k,2.7f*k,Deep,8);
            tri(v(17,-23),v(24,-28),v(31,-23),Ochre);
            stroke(v(24,-17),v(35,-14),1.7f*k,Deep);
            stroke(v(16,-27),v(54,4),1.32f*k,Deep);
        }
    }
    void nearBank()
    {
        quad({890,92},{890,166},{721,166},{817,130},Pine);
        quad({890,106},{890,166},{650,166},{802,145},Deep);
        for(int i=0;i<7;++i)pine(902-15.f*i,149-i*1.4f,78-i*7.f+float(i*17%21),i%3?Deep:Pine);
        for(int s : {-1,1})for(int j=0;j<11;++j)
        {
            const float x=s<0?float(j*9):890.f-j*11.f;
            const float y=166-float(8+j*23%17);
            tri({x-4,166},{x+s*(5+j%11),y},{x+2,166},j%3==1?Wood:Deep);
        }
        if(chapter>=3)
        {
            const int n=chapter==5?3:1;
            for(int i=0;i<n;++i)
            {
                const float x=780+i*24.f,y=56-6.f*(i%2);
                rect(x-1,y,1.8f,37,Deep);flag(x,y,.69f,i==1?Wood:Coral);
            }
        }
    }
    void paint()
    {
        tris.Reserve(1650);
        evening();
        town();
        water();
        bridge();
        port();
        if(chapter>=4)sampan(601,119,.49f,true);
        sampan(362+8.f*chapter,144,1.05f,chapter==1||chapter>=4);
        nearBank();
    }
};
} // namespace chronicle

void DrawChronicleArt(UCanvas* canvas,float x,float y,float width,float height,int chapter)
{
    if(!canvas||width<=0.f||height<=0.f)return;
    const int index=FMath::Clamp(chapter,0,5);
    chronicle::Print strip{x,y,width/890.f,height/166.f,index,chronicle::Colors[index],{}};
    strip.paint();
    // K2_DrawTriangle accepts the list by value and uses the built-in white
    // texture when passed nullptr. All layers submit as one triangle batch.
    canvas->K2_DrawTriangle(nullptr,MoveTemp(strip.tris));
}
} // namespace TMQ
