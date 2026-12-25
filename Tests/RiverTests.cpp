#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/TMQCity/Geometry/Flotilla.h"
#include "../Source/TMQCity/Geometry/Valley.h"
#include <cassert>
#include <cmath>
#include <iostream>

namespace {
void checkReach(TMQ::RiverTraffic& river, const std::vector<TMQ::Building>& layout) {
    river.rebuild(layout);
    assert(river.poses.size() == 5);
    for (int tick=0; tick<3600; ++tick) {
        const auto before = river.poses;
        river.update(.1);
        if (tick%100 == 0) river.rebuild(layout);
        for (std::size_t i=0; i<river.poses.size(); ++i) {
            const auto& p = river.poses[i];
            assert(p.seed==int(i) && std::isfinite(p.yaw));
            assert(std::abs(p.x-TMQ::RiverCenter(p.y)) <= 7.801);
            const double moved = std::hypot(p.x-before[i].x,p.y-before[i].y);
            assert(moved>.11 && moved<.38);
            for (const auto& b : layout)
                if (b.type=="bridge") assert(std::abs(p.y-b.z*10.) >= 13.999);
            for (std::size_t k=0; k<i; ++k)
                assert(std::hypot(p.x-river.poses[k].x,p.y-river.poses[k].y) > 9.);
        }
    }
}
}

int main() {
    TMQ::RiverTraffic river;
    auto layout = TMQ::InitialTown();
    checkReach(river,layout);
    checkReach(river,{});
    for (int y=-TMQ::MapRadius; y<=TMQ::MapRadius; y+=6) layout.push_back({5,y,"bridge",1});
    checkReach(river,layout);
    for (int y=-TMQ::MapRadius; y<=TMQ::MapRadius; ++y) layout.push_back({5,y,"bridge",1});
    checkReach(river,layout);
    for (int i=0; i<2; ++i) {
        TMQ::Geometry hull;
        TMQ::AddRiverBoat(hull,i);
        assert(hull.faces.size() > 100);
        for (const auto& f : hull.faces) for (auto p : {f.a,f.b,f.c})
            assert(std::hypot(p.x,p.y) < 8.);
    }
    std::cout << "River traffic tests passed.\n";
}
