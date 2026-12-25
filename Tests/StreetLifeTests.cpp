#include "../Source/TMQCity/Geometry/FootTraffic.h"
#include "../Source/TMQCity/Geometry/Transport.h"
#include "../Source/TMQCity/Geometry/Valley.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <utility>

namespace
{
using namespace TMQ;

void require(bool condition, const char* message)
{
    if (condition) return;
    std::cerr << "Street life: " << message << '\n';
    std::exit(1);
}

Vec difference(Vec a, Vec b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
double dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

double inspectMesh(const Geometry& mesh, bool pedestrian)
{
    double minHeight = 10, maxHeight = 0;
    unsigned groups = 0;
    for (const auto& face : mesh.faces)
    {
        const auto u = difference(face.b,face.a), v = difference(face.c,face.a);
        const Vec normal{u.y*v.z-u.z*v.y, u.z*v.x-u.x*v.z, u.x*v.y-u.y*v.x};
        require(dot(normal,normal) > 1.e-15, "Degenerate triangle");
        for (const Vec p : {face.a,face.b,face.c})
        {
            require(std::isfinite(p.x+p.y+p.z), "Nonfinite mesh vertex");
            require(std::abs(p.x) < (pedestrian?.16:1.87) && std::abs(p.y) < (pedestrian?.18:.66),
                "Model extends beyond its sidewalk or lane");
            minHeight = std::min(minHeight,p.z);
            maxHeight = std::max(maxHeight,p.z);
        }
        const unsigned tag = face.color >> 24;
        if (!pedestrian)
        {
            require(tag == 0, "Unexpected special material on vehicle");
            continue;
        }
        require(tag == 0 || tag == 0x40 || tag == 0x80, "Invalid gait tag");
        if (!tag) { groups |= 1; continue; }
        const double z = (face.a.z+face.b.z+face.c.z)/3;
        if (z >= .32 && z <= .51) continue; // Arms and thighs overlap at the hips.
        const bool leg = z < .32;
        const bool positiveSide = face.a.y+face.b.y+face.c.y > 0;
        require((tag == 0x40) == (positiveSide == leg), "Opposite arms and legs must swing together");
        groups |= leg ? (positiveSide ? 2 : 4) : (positiveSide ? 8 : 16);
    }
    require(std::abs(minHeight) < .00001, "Model is floating or below street level");
    if (pedestrian) require(groups == 31, "Missing torso or animated limb");
    return maxHeight;
}

void checkAxle(int seed,const Geometry& complete,VehicleWheels& wheels)
{
    Geometry body;
    AddVehicle(body,seed,&wheels);
    require(wheels.offset>wheels.radius && wheels.radius>0, "Invalid axle placement");
    require(body.faces.size()+2*wheels.axle.faces.size()==complete.faces.size(),
        "Split vehicle lost or duplicated geometry");
    for(const auto& face : body.faces)
        for(Vec p : {face.a,face.b,face.c})
            require(p.z>.01, "Tyre left attached to stationary car");
    unsigned sides=0;
    for(const auto& face : wheels.axle.faces)
        for(Vec p : {face.a,face.b,face.c})
        {
            require(std::hypot(p.x,p.z)<=wheels.radius+1.e-9, "Body panel or arch rotates with wheel");
            if(std::abs(p.z+wheels.radius)<1.e-9)sides|=p.y>0?1:2;
        }
    require(sides==3, "Both wheels must touch the road");
    for(double x : {-wheels.offset,wheels.offset})body.append(wheels.axle,{x,0,wheels.radius});
    inspectMesh(body,false);
}

void streetMeshes()
{
    std::array<bool,5> silhouettes{};
    VehicleWheels wheels;
    std::size_t peakWalker = 0, peakVehicle = 0;
    for (int seed=0;seed<1000;++seed)
    {
        Geometry person, car;
        AddWalker(person,seed);
        AddVehicle(car,seed);
        const double height = inspectMesh(person,true);
        require(height > .86 && height < 1.01, "Pedestrian out of scale");
        const double roof = inspectMesh(car,false);
        require(roof > .7 && roof < 1.4, "Vehicle out of scale");
        // Sedan, hatchback, SUV, panel van and city bus have distinct roof lines.
        const int model=roof>1.1?4:roof>.96?3:roof>.84?2:roof>.8?1:0;
        if(!silhouettes[model])checkAxle(seed,car,wheels);
        silhouettes[model] = true;
        peakWalker = std::max(peakWalker,person.faces.size());
        peakVehicle = std::max(peakVehicle,car.faces.size());
    }
    require(std::all_of(silhouettes.begin(),silhouettes.end(),[](bool seen){ return seen; }),
        "Missing a vehicle silhouette");
    std::cout << "Street meshes: 1,000 walkers and 1,000 vehicles. Peak triangles "
              << peakWalker << " and " << peakVehicle << ".\n";
}

void sidewalks(bool frontier)
{
    auto town = InitialTown(frontier);
    std::map<std::pair<int,int>,std::string> tiles;
    for (const auto& b : town) tiles[{b.x,b.z}] = b.type;
    FootTraffic original, reordered;
    original.rebuild(town);
    std::reverse(town.begin(),town.end());
    reordered.rebuild(town);
    const auto count = original.poses.size();
    require(frontier ? count>0 && count<24 : count>=24 && count<=40, "Unexpected initial foot traffic");
    double distance = 0;
    for (int tick=0;tick<1250;++tick)
    {
        const auto old = original.poses;
        original.update(.1);
        reordered.update(.1);
        if (tick%87 == 17) reordered.rebuild(town);
        require(original.poses.size()==count && reordered.poses.size()==count, "Changing route count");
        for (std::size_t i=0;i<count;++i)
        {
            const auto& p = original.poses[i];
            const auto& q = reordered.poses[i];
            require(p.seed==q.seed && p.x==q.x && p.y==q.y && p.yaw==q.yaw, "Unstable route after rebuild");
            require(std::isfinite(p.x+p.y+p.yaw) && std::abs(p.yaw)<=180, "Invalid walker pose");
            const double step = std::hypot(p.x-old[i].x,p.y-old[i].y);
            require(step < .095, "Pedestrian teleported");
            distance += step;
            const int x = int(std::round(p.x/10)), z = int(std::round(p.y/10));
            require(tiles[{x,z}] == "road", "Pedestrian walking off-road or on a bridge");
            const double dx = p.x-10*x, dz = p.y-10*z;
            const auto clearSide = [&](double lateral, int sx, int sz) {
                if (std::abs(lateral)<2.8 || std::abs(lateral)>3.1) return false;
                const auto it = tiles.find({x+sx,z+sz});
                return it==tiles.end() || (it->second!="road" && it->second!="bridge");
            };
            require(clearSide(dx,dx>0?1:-1,0) || clearSide(dz,0,dz>0?1:-1),
                "Walker left the pavement or crossed a side street");
            for (std::size_t j=0;j<i;++j)
            {
                const auto& other = original.poses[j];
                require(std::hypot(other.x-p.x,other.y-p.y)>.31, "Overlapping pedestrians");
            }
        }
    }
    require(distance>count*35., "Pedestrians stopped moving");
    std::cout << (frontier?"Frontier":"Established") << ": " << count << " walkers over 125 seconds.\n";
    original.rebuild({});
    original.update(1000.);
    require(original.poses.empty(), "Removed roads left ghost pedestrians");
}

void denseTown()
{
    std::vector<Building> grid;
    for (int z=-20;z<20;++z) for (int x=-20;x<20;++x)
        grid.push_back({x,z,z%2==0?"road":"shop"});
    FootTraffic traffic;
    traffic.rebuild(grid);
    traffic.update(100000.);
    require(traffic.poses.size()==80, "Dense town should reach the 80-walker cap");
    for (const auto& p : traffic.poses)
        require(std::isfinite(p.x+p.y+p.yaw), "Invalid pose after long time step");
}

void landscapeTags()
{
    Geometry hills;
    AddLandscape(hills);
    int ridges = 0,shore=0,stones=0;
    for (const auto& face : hills.faces)
    {
        if ((face.color & 0xff000000u)==ShoreTag) {
            ++shore;
            const Vec sn=ShoreNormal(face.a.x,face.a.y);
            require(sn.z>0. && std::abs(dot(sn,sn)-1.)<1.e-8,"Bank normal is not unit length");
            for(Vec p:{face.a,face.b,face.c})
                require(p.z>=-1.16001&&p.z<.00001,"Shore extends above land or below water");
        }
        if((face.color & 0xff000000u)==RiprapTag)++stones;
        if (!(face.color & 0x04000000u)) continue;
        ++ridges;
        const Vec n = RidgeNormal(face.a.x,face.a.y);
        require(n.z>0 && std::abs(dot(n,n)-1.)<1.e-8, "Invalid smooth terrain normal");
        require((face.color & 0xfb000000u)==0, "Terrain material flag collision");
    }
    require(ridges>0, "No geometry uses ridge normals");
    require(shore>0 && stones>0,"Missing riverbank or rock material");
    Geometry woods;
    AddWoodlot(woods,InitialTown(),-12,-10,1,10);
    std::size_t conifers = 0;
    for (const auto& sprig : woods.sprigs)
    {
        const Vec axis = difference(sprig.tip,sprig.root);
        const unsigned tag = sprig.tint >> 24;
        require(tag==0 || tag==8, "Unexpected foliage material tag");
        if (tag==8) ++conifers;
        require(dot(axis,axis)>1.e-8 && dot(sprig.halfWidth,sprig.halfWidth)>1.e-8 &&
            std::abs(dot(axis,sprig.halfWidth))<1.e-8, "Invalid leaf card orientation");
    }
    require(conifers>0 && conifers<woods.sprigs.size(), "Missing broadleaf or conifer vegetation");
    std::cout << "Landscape: " << ridges << " ridge triangles and " << woods.sprigs.size()
              << " nearby leaf cards.\n";
}
}

int main()
{
    streetMeshes();
    sidewalks(false);
    sidewalks(true);
    denseTown();
    landscapeTags();
    return 0;
}
