// Run the complete civilian route on the two actual valley maps. All money,
// residents, forces and research come from player actions and monthly ticks.
#include "../Source/TMQCity/Geometry/Valley.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {
using namespace TMQ;

struct Campaign {
    Simulation city{Ground};
    const char* name;
    int paid=0,negotiating=0;

    explicit Campaign(bool frontier):name(frontier?"Frontier":"Established") {
        city.seed(InitialTown(frontier));
        check(city.nextChapter()==0 && !city.independent && city.count("hall")==1,"initial district");
        check(city.stats().supply==(frontier?0.:1.),"starting utilities");
    }
    void check(bool ok,const std::string& what) const {
        if(ok) return;
        const auto s=city.stats();
        std::cerr<<name<<" month "<<city.month<<": "<<what<<", funds "<<s.money
                 <<", balance "<<s.balance<<", population "<<s.population<<'/'<<s.capacity
                 <<", satisfaction "<<s.happiness<<", supply "<<s.supply<<'\n';
        std::exit(1);
    }
    void act(const std::string& result,const std::string& step) const {
        check(result.empty(),step+" - "+result);
    }
    void resume() {
        const auto saved=city.save();
        check(city.load(saved) && city.save()==saved,"save and resume diverged");
    }
    void month() {
        const auto s=city.stats();
        const int start=city.month;
        check(start<180 && s.money>=0 && s.supply==1. && s.food>=s.population,"unsustainable month");
        city.tick();
        check(city.month==start+1 && city.status!="lost","simulation stalled");
        check(city.money==s.money+s.income-s.expenses && city.money>=0,"unbalanced monthly accounts");
    }
    void saveFor(int cost) {
        while(city.money<cost+1200) {
            check(city.stats().balance>0,"no revenue to finance construction");
            month();
        }
    }
    void council(int chapter) {
        check(city.nextChapter()==chapter,"chapter sequence");
        const auto page=ReadChapter(city,chapter);
        const int cost=page.options[0].cost;
        saveFor(cost);
        const int start=city.money;
        act(city.decide(chapter,1),page.title);
        check(city.chronicle.dates[chapter]==city.month && city.money==start-cost,"council record or cost");
    }
    void place(const std::string& type) {
        saveFor(BUILDINGS.at(type).cost);
        for(int r=0;r<=MapRadius;++r) for(int z=-r;z<=r;++z) for(int x=-r;x<=r;++x) {
            if((std::abs(x)!=r && std::abs(z)!=r) || !city.canBuild(type,x,z).empty()) continue;
            act(city.build(type,x,z),"Build "+type);
            return;
        }
        check(false,"no accessible lot for "+type);
    }
    void expand(const std::string& type) {
        for(const auto& lot:city.buildings) {
            if(lot.type!=type || lot.level>=3) continue;
            const int x=lot.x,z=lot.z;
            saveFor(city.upgradeCost(x,z));
            act(city.upgrade(x,z),"Upgrade "+type);
            return;
        }
        place(type);
    }
    void develop(bool frontier) {
        council(0);
        // Extend the existing western road into the valley and lay out two
        // new streets before the first wave of residential construction.
        const int z=frontier?0:2;
        for(int x=frontier?-5:-10;x>=-12;--x) act(city.build("road",x,z),"West road");
        for(int k=z-1;k>=-11;--k) act(city.build("road",-12,k),"North road");
        for(int x=-11;x<=0;++x) act(city.build("road",x,-11),"Upland road");
        for(const auto* type:{"power","water"}) if(!city.count(type)) place(type);
        while(city.stats().food<2700) place("farm");
        while(city.stats().capacity<2100) place("house");
        while(city.count("shop")<7) place("shop");
        while(city.count("factory")<4) place("factory");
        while(city.count("park")<3) place("park");
        for(const auto* type:{"clinic","school","barracks"}) if(!city.count(type)) place(type);
        check(city.stats().supply==1.,"new neighbourhood lacks utilities");
        while(city.population<1000) month();
        council(1);
        while(city.population<1500) month();
        check(city.stats().balance>0 && city.stats().tribute>0 && city.stats().happiness>=70,"pre-independence economy");
    }
    void defend() {
        for(int k=0;k<10;++k) {
            saveFor(city.recruitCost("infantry"));
            act(city.recruit("infantry"),"Recruit infantry");
        }
        check(city.stats().strength==100 && city.tech==0,"unexpected starting army");
        act(city.declareIndependence(),"Declare independence");
        council(2);
        const int start=city.month;
        check(city.invasion && city.invasion->strength==125 && city.stats().homeGuard==25,"militia unavailable");
        check(city.stats().policyBalance==-265 && city.stats().tribute==0,"wartime upkeep or tribute");
        for(int k=0;k<4;++k) {
            check(city.invasion.has_value() && !city.chapterLock(3).empty(),"early end of resistance");
            month();
            if(k==1) resume();
        }
        check(city.independent && !city.invasion && city.stats().homeGuard==0,"failed militia defence");
        check(city.stats().policyBalance==-100 && city.stats().balance>0,"wartime spending did not end");
        council(3);
        std::cout<<name<<" - declared month "<<start<<", defended month "<<city.month;
    }
    void research() {
        while(city.researchPoints<city.researchPointsCost()) month();
        saveFor(city.researchCost());
        act(city.research(),"Research");
    }
    void treaty(int region,int duration,int fee) {
        const std::string id=city.regions.at(region).id;
        saveFor(fee);
        const auto offer=DescribeTreaty(city,id);
        check(offer.months==duration && offer.fee==fee,"wrong treaty duration or negotiated fee");
        check(offer.obstacle.empty(),id+" - "+offer.obstacle);
        const int start=city.month,funds=city.money;
        const auto forces=city.army;
        act(BeginTreaty(city,id),"Open "+id);
        check(city.money==funds-fee,"signing fee");
        for(int k=0;k<duration;++k) {
            check(city.accord.regionId==id && city.accord.progress==k,"negotiation stalled or ended early");
            check(!city.regions.at(region).conquered && DescribeTreaty(city,id).obstacle.empty(),"partner not eligible");
            month();
            if(k==0) resume();
        }
        const auto& partner=city.regions.at(region);
        check(partner.allied && partner.conquered && city.accord.regionId.empty(),"failed to admit "+id);
        check(city.army==forces && city.month==start+duration,"unplanned use of force or extra treaty month");
        paid+=fee;
        negotiating+=duration;
        std::cout<<", "<<id<<" month "<<city.month;
    }
    void play(bool frontier) {
        develop(frontier);
        defend();
        treaty(0,3,5625);
        check(city.stats().regionIncome==920,"first peaceful transfer");
        council(4);
        check(city.stats().regionIncome==782,"local reinvestment fund");
        place("lab");
        expand("lab");
        check(city.stats().researchRate>=20,"research district disconnected");
        while(city.stats().jobs<1000) place("shop");
        research();
        treaty(1,4,11250);
        research();
        while(city.population<2000) month();
        check(city.status=="playing" && city.stats().happiness>=80,"conditions for final partner");
        treaty(2,6,22500);
        check(city.status=="won" && paid==39375 && negotiating==13,"diplomatic campaign totals");
        check(city.stats().regionIncome==5100 && city.stats().balance>0,"federal revenue");
        for(const auto& r:city.regions) check(r.allied,"non-peaceful accession");
        const int victory=city.month,oldCapacity=city.stats().capacity;
        council(5);
        check(city.nextChapter()==ChapterCount && EndingTitle(city)=="Liên bang những lời hứa","peaceful conclusion");
        check(city.stats().capacity>oldCapacity && city.stats().policyBalance==-500,"housing charter");
        const auto won=city.stats();
        resume();
        // The simulation must remain playable after the epilogue. Invest in
        // public services, then house people beyond the original town limit.
        expand("power");
        expand("water");
        expand("clinic");
        expand("school");
        place("farm");
        place("house");
        for(int k=0;k<12;++k) month();
        resume();
        const auto grown=city.stats();
        check(city.status=="won" && city.month>=victory+12 && city.nextChapter()==ChapterCount,"postwar continuity");
        check(grown.population>oldCapacity && grown.population>won.population,"no post-victory growth");
        check(grown.supply==1. && grown.food>=grown.population && grown.happiness>=80 &&
              grown.tribute==0 && grown.balance>0 && grown.money>won.money,"unsustainable federation");
        std::cout<<", victory month "<<victory<<", treaty fees "<<paid<<", regional revenue "<<won.regionIncome
                 <<"/month, net "<<won.balance<<"/month; month "<<city.month<<" population "
                 <<won.population<<" -> "<<grown.population<<", net "<<grown.balance<<"/month, treasury "<<grown.money<<'\n';
    }
};
}

int main() {
    for(bool frontier:{false,true}) Campaign(frontier).play(frontier);
    return 0;
}
