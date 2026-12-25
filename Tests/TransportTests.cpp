#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/TMQCity/Geometry/Transport.h"
#include "../Source/TMQCity/Geometry/Geometry.h"
#include "../Source/TMQCity/Model/CitySim.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>

using namespace TMQ;

static double highest(const Geometry& geometry)
{
    assert(!geometry.faces.empty());
    double h = 0;
    for (const auto& face : geometry.faces)
    {
        for (Vec p : {face.a,face.b,face.c})
        {
            assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
            h = std::max(h,p.z);
        }
    }
    return h;
}

static void roadFinishes()
{
    for(bool alongX:{false,true})
    {
        const auto line=[&](int x,int y)->std::string{
            return (alongX?y:x)==0?"road":"";
        };
        Geometry street;
        AddRoad(street,0,0,line);
        bool kerb=false,walk=false,road=false;
        for(const auto& f:street.faces)
        {
            if((f.color&0xffffffu)==0x484e52u)
            {
                assert((f.color&0xc0000000u)==(alongX?RoadAxisXTag:RoadAxisYTag));
                road=true;
            }
            kerb|=(f.color&0xff000000u)==RoadKerbTag;
            walk|=(f.color&0xff000000u)==RoadStoneTag;
        }
        assert(road&&kerb&&walk);
    }
    for(bool river:{false,true})
    {
        Geometry terminal;
        AddRoad(terminal,0,0,[&](int x,int y)->std::string{
            if(y!=0)return "";
            if(x<=0)return "road";
            return river?"river":"water";
        });
        const auto rail=[](const Face& f){return f.color==0x566867&&f.a.x>4.;};
        assert(std::any_of(terminal.faces.begin(),terminal.faces.end(),rail)==river);
        for(const auto& f:terminal.faces)
        {
            if((f.color&0xffffffu)==0x484e52u)
                assert(std::max({f.a.x,f.b.x,f.c.x})<2.53);
            assert(f.color!=0xdedfd3||f.a.z>.10);
        }
    }
}

static void signals()
{
    Traffic lights;
    assert(lights.signal(true)==2 && lights.signal(false)==0);
    lights.update(7.);
    assert(lights.signal(true)==1 && lights.signal(false)==0);
    lights.update(1.5);
    assert(lights.signal(true)==0 && lights.signal(false)==0);
    lights.update(1.5);
    assert(lights.signal(true)==0 && lights.signal(false)==2);
    lights.update(7.);
    assert(lights.signal(true)==0 && lights.signal(false)==1);
    lights.update(1.5);
    assert(lights.signal(true)==0 && lights.signal(false)==0);
    lights.update(1.5);
    assert(lights.signalTime()==0.);

    std::vector<Building> cross;
    for(int n=-5;n<=5;++n)
    {
        cross.push_back({n,0,"road",1});
        if(n)cross.push_back({0,n,"road",1});
    }
    const auto lookup=[&](int x,int y)->std::string{
        for(const auto& b:cross)if(b.x==x&&b.z==y)return b.type;
        return "";
    };
    Geometry center,branch;
    AddRoad(center,0,0,lookup);
    const auto tagged=[](const Face& f){
        const auto tag=f.color&0xff000000u;
        return tag==SignalXTag||tag==SignalYTag;
    };
    for(const auto tag:{SignalXTag,SignalYTag})
        for(const auto tint:{SignalRed,SignalAmber,SignalGreen})
            assert(std::count_if(center.faces.begin(),center.faces.end(),[&](const Face& f){
                return f.color==(tag|tint);})>=2);
    lights.rebuild(cross);
    std::vector<double> travel(lights.poses.size(),0.);
    bool stoppedX=false,stoppedY=false;
    for(int t=0;t<4000;++t)
    {
        const auto previous=lights.poses;
        const double clock=lights.signalTime();
        if(t%200==0)lights.rebuild(cross);
        assert(lights.signalTime()==clock);
        lights.update(.05);
        for(std::size_t i=0;i<previous.size();++i)
        {
            const auto& p=lights.poses[i];
            const double step=std::hypot(p.x-previous[i].x,p.y-previous[i].y);
            travel[i]+=step;
            if(step<1.e-8 && std::abs(std::abs(p.x)-6.12)<.01 && lights.signal(true)==0)stoppedX=true;
            if(step<1.e-8 && std::abs(std::abs(p.y)-6.12)<.01 && lights.signal(false)==0)stoppedY=true;
        }
    }
    assert(stoppedX && stoppedY);
    for(double distance:travel)assert(distance>100.);
    cross.erase(std::remove_if(cross.begin(),cross.end(),[](const auto& b){return b.x>0;}),cross.end());
    AddRoad(branch,0,0,lookup);
    assert(std::none_of(branch.faces.begin(),branch.faces.end(),tagged));
}

int main()
{
    roadFinishes();
    signals();
    Geometry road, bridge;
    std::vector<Building> grid;
    for (int x=-6; x<=6; ++x) grid.push_back({x,0,std::abs(x)<=2 ? "bridge" : "road",1});
    for (int y=-4; y<=4; ++y) if (y) grid.push_back({4,y,"road",1});
    auto lookup = [&](int x, int y) -> std::string {
        for (const auto& b : grid) if (b.x==x && b.z==y) return b.type;
        return "";
    };
    for (const auto& b : grid) AddRoad(b.type=="bridge" ? bridge : road,b.x,b.z,lookup);
    assert(highest(road) < 3.1);
    assert(highest(bridge) > 7.5);
    Traffic first, second;
    first.rebuild(grid);
    std::reverse(grid.begin(),grid.end());
    second.rebuild(grid);
    assert(!first.poses.empty() && first.poses.size() == second.poses.size());
    for (auto pose : first.poses)
    {
        Geometry car;
        AddVehicle(car,pose.seed);
        assert(highest(car) > .7 && highest(car) < 1.4);
    }
    double distance = 0;
    for (int t=0; t<2400; ++t)
    {
        const auto before = first.poses;
        first.update(.05);
        second.update(.05);
        if (t % 100 == 0) first.rebuild(grid);
        for (std::size_t i=0; i<first.poses.size(); ++i)
        {
            const auto& p = first.poses[i];
            assert(p.x == second.poses[i].x && p.y == second.poses[i].y);
            assert(std::isfinite(p.yaw) && std::abs(p.yaw) <= 180.);
            assert(std::abs(p.y) < 2.55 || std::abs(p.x-40) < 2.55);
            const double step = std::hypot(p.x-before[i].x,p.y-before[i].y);
            assert(step < .24);
            distance += step;
        }
    }
    assert(distance > first.poses.size()*120.);
    grid.clear();
    grid.push_back({0,0,"road",1});
    first.rebuild(grid);
    assert(first.poses.empty());
    grid.push_back({0,1,"road",1});
    first.rebuild(grid);
    assert(first.poses.size() == 1);
    for (int i=0; i<300; ++i)
    {
        first.update(.2);
        assert(std::abs(first.poses.front().x) < 1.23);
        assert(first.poses.front().y > -.3 && first.poses.front().y < 10.3);
    }
    first.rebuild({});
    first.update(1000);
    assert(first.poses.empty());
    std::cout << "Transport tests passed. " << road.faces.size()+bridge.faces.size() << " road triangles.\n";
}
