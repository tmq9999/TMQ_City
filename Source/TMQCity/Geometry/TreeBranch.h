#pragma once

#include "Geometry.h"
#include <algorithm>
#include <cmath>

namespace TMQ::tree_detail
{
// End rings sit inside the next woody segment or a leaf cluster. An open
// tapered tube needs no caps, and a shared middle ring keeps elbows seamless.
inline void Branch(Geometry& g,Vec root,Vec bend,Vec tip,double base,double end,
                   Color bark,int sides=5)
{
    const double dx=tip.x-root.x,dy=tip.y-root.y,dz=tip.z-root.z;
    const double len=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(len<.0001)return;
    sides=std::clamp(sides,3,8);
    const double xy=std::hypot(dx,dy);
    const Vec u=xy>.00001?Vec{-dy/xy,dx/xy,0.}:Vec{1,0,0};
    const Vec v={-dz*u.y/len,dz*u.x/len,(dx*u.y-dy*u.x)/len};
    const double middle=base*.53+end*.47;
    Vec previous[3]{};
    for(int i=0;i<=sides;++i)
    {
        const double theta=6.283185307179586*(i%sides)/sides;
        const double c=std::cos(theta),s=std::sin(theta);
        const Vec radial{u.x*c+v.x*s,u.y*c+v.y*s,v.z*s};
        const auto at=[&](Vec center,double radius) {
            return Vec{center.x+radial.x*radius,center.y+radial.y*radius,center.z+radial.z*radius};
        };
        const Vec row[]={at(root,base),at(bend,middle),at(tip,end)};
        if(i)for(int j=0;j<2;++j)
            g.quad(previous[j],row[j],row[j+1],previous[j+1],0x40000000u|bark);
        for(int j=0;j<3;++j)previous[j]=row[j];
    }
}

inline Vec Along(Vec a,Vec b,double t)
{
    return {a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)};
}
}
