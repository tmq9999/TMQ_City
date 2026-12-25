#include "../Source/TMQCity/Model/CitySim.h"
#include "../Source/TMQCity/Model/Chronicle.h"
#include "../Source/TMQCity/Model/Accords.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace TMQ;

void require(bool ok,const char* expression,int line) {
    if(ok) return;
    std::cerr<<"ChronicleTests.cpp:"<<line<<" failed: "<<expression<<'\n';
    std::exit(1);
}
#define CHECK_CITY(condition) require(static_cast<bool>(condition),#condition,__LINE__)

std::string land(int,int) { return "land"; }

// A working civic district with room for 2,400 residents. Each utility can
// be removed independently to exercise a chapter gate or a paused treaty.
Simulation town() {
    Simulation sim(land);
    std::vector<Building> blocks;
    for(int x=0;x<48;++x) {
        blocks.push_back({x,0,"road"});
        blocks.push_back({x,1,"house"});
    }
    const std::vector<Building> civic={
        {0,-1,"hall"},{1,-1,"power",3},{2,-1,"water",3},{3,-1,"barracks"},
        {4,-1,"lab",2},{5,-1,"clinic",2},{6,-1,"school",2},{7,-1,"park",3},
        {8,-1,"park",3},{9,-1,"arsenal"},{10,-1,"airbase"}
    };
    blocks.insert(blocks.end(),civic.begin(),civic.end());
    for(int x=11;x<17;++x) blocks.push_back({x,-1,"farm"});
    for(int x=17;x<29;++x) blocks.push_back({x,-1,"shop"});
    for(int x=29;x<35;++x) blocks.push_back({x,-1,"factory"});
    sim.seed(blocks);
    CHECK_CITY(sim.population>=2000 && sim.stats().happiness>=80 && sim.stats().supply==1.);
    return sim;
}

Simulation restored(const Simulation& original) {
    const auto text=original.save();
    CHECK_CITY(text.starts_with("TMQCITY 2\n"));
    Simulation copy(land);
    CHECK_CITY(copy.load(text) && copy.save()==text);
    return copy;
}

void locked(Simulation& sim,int chapter) {
    const auto before=sim.save();
    CHECK_CITY(!sim.chapterLock(chapter).empty());
    CHECK_CITY(!sim.decide(chapter,1).empty() && sim.save()==before);
    CHECK_CITY(!sim.decide(chapter,2).empty() && sim.save()==before);
}

void choose(Simulation& sim,int chapter,int option) {
    CHECK_CITY(sim.nextChapter()==chapter && sim.chapterLock(chapter).empty());
    const auto before=sim.save();
    for(int invalid:{-1,0,3}) CHECK_CITY(!sim.decide(chapter,invalid).empty() && sim.save()==before);
    const auto scene=ReadChapter(sim,chapter);
    CHECK_CITY(!scene.title.empty() && !scene.narrative.empty() && !scene.voice.empty());
    const auto& resolution=scene.options[option-1];
    CHECK_CITY(!resolution.title.empty() && !resolution.effect.empty() && !resolution.response.empty());
    if(resolution.cost>0) {
        auto shortfall=sim;
        shortfall.money=resolution.cost-1;
        const auto noFunds=shortfall.save();
        CHECK_CITY(!shortfall.decide(chapter,option).empty() && shortfall.save()==noFunds);
    }
    const int budget=sim.money;
    CHECK_CITY(sim.decide(chapter,option).empty() && sim.money==budget-resolution.cost);
    CHECK_CITY(sim.chronicle.choices[chapter]==option && sim.chronicle.dates[chapter]==sim.month);
    CHECK_CITY(sim.nextChapter()==chapter+1);
    locked(sim,chapter);
    sim=restored(sim);
}

void fresh(const Simulation& sim) {
    CHECK_CITY(sim.nextChapter()==0);
    for(int i=0;i<6;++i) CHECK_CITY(!sim.chronicle.choices[i] && sim.chronicle.dates[i]==-1);
    CHECK_CITY(sim.accord.regionId.empty() && sim.accord.progress==0);
}

void opening() {
    auto sim=town();
    fresh(sim);
    locked(sim,-1);
    locked(sim,6);
    for(int chapter=1;chapter<6;++chapter) locked(sim,chapter);
    CHECK_CITY(!BeginTreaty(sim,"dongkhe").empty());
    choose(sim,0,1);
    sim.population=999;
    locked(sim,1);
    sim.population=1000;
    CHECK_CITY(sim.chapterLock(1).empty());
    for(int utility:{1,2}) {
        auto shortage=sim;
        CHECK_CITY(shortage.demolish(utility,-1).empty());
        CHECK_CITY(shortage.stats().supply<1.);
        locked(shortage,1);
    }
    choose(sim,1,2);
    locked(sim,2);
    sim.seed({});
    fresh(sim);
    sim.seed({{0,0,"hall"},{0,1,"road"}});
    sim.money=0;
    for(int i=0;i<6;++i) sim.tick();
    CHECK_CITY(sim.status=="lost");
    locked(sim,0);
    CHECK_CITY(!BeginTreaty(sim,"dongkhe").empty());
}

Simulation defend(int option) {
    auto sim=town();
    choose(sim,0,option);
    CHECK_CITY(sim.stats().policyHappiness==(option==1?5:-2));
    CHECK_CITY(sim.stats().policyBalance==(option==1?-100:260));
    const auto budget=sim.stats();
    sim.tick();
    CHECK_CITY(sim.money==budget.money+budget.balance && budget.balance==budget.income-budget.expenses);
    const auto civic=sim.stats();
    choose(sim,1,option);
    if(option==1) {
        CHECK_CITY(sim.stats().researchRate==civic.researchRate+6);
        auto noSchool=sim;
        CHECK_CITY(noSchool.demolish(6,-1).empty() && noSchool.stats().researchRate==civic.researchRate);
    } else {
        CHECK_CITY(sim.stats().jobs==civic.jobs+6*25 && sim.stats().powerDemand==civic.powerDemand+6*6);
    }
    locked(sim,2);
    for(int i=0;i<18;++i) CHECK_CITY(sim.recruit("infantry").empty());
    CHECK_CITY(sim.declareIndependence().empty() && sim.invasion);
    CHECK_CITY(!BeginTreaty(sim,"dongkhe").empty());
    choose(sim,2,option);
    CHECK_CITY(sim.stats().homeGuard==(option==1?25:0));
    if(option==2) {
        auto procurement=sim;
        const int price=procurement.recruitCost("armor"),funds=procurement.money;
        CHECK_CITY(price==UNITS.at("armor").cost*85/100);
        CHECK_CITY(procurement.recruitCost("tank")==UNITS.at("tank").cost*85/100);
        CHECK_CITY(procurement.recruitCost("infantry")==UNITS.at("infantry").cost);
        CHECK_CITY(procurement.recruit("armor").empty() && procurement.money==funds-price);
    } else {
        CHECK_CITY(sim.stats().policyBalance==budget.policyBalance-165);
    }
    // A regular force of 100 can only hold against 125 with the home guard.
    auto borderline=sim;
    borderline.army.at("infantry")=10;
    CHECK_CITY(borderline.stats().strength==100);
    for(int i=0;i<4;++i) borderline.tick();
    CHECK_CITY(borderline.independent==(option==1) && !borderline.invasion);
    locked(sim,3);
    auto defeat=sim;
    for(auto& unit:defeat.army) unit.second=0;
    for(int i=0;i<4;++i) defeat.tick();
    CHECK_CITY(!defeat.independent && !defeat.invasion);
    CHECK_CITY(defeat.nextChapter()==3);
    locked(defeat,3);
    defeat=restored(defeat);
    for(int i=0;i<4;++i) {
        locked(sim,3);
        sim.tick();
    }
    CHECK_CITY(sim.independent && !sim.invasion && sim.stats().homeGuard==0);
    CHECK_CITY(sim.stats().policyBalance==budget.policyBalance);
    const int upkeep=sim.stats().armyUpkeep;
    choose(sim,3,option);
    CHECK_CITY(sim.stats().armyUpkeep==(option==2?upkeep*85/100:upkeep));
    locked(sim,4);
    CHECK_CITY(sim.research().empty());
    CHECK_CITY(sim.research().empty());
    return sim;
}

void begin(Simulation& sim,const std::string& id) {
    const auto offer=DescribeTreaty(sim,id);
    CHECK_CITY(offer.obstacle.empty() && offer.months>1 && offer.fee>0);
    const int funds=sim.money;
    CHECK_CITY(BeginTreaty(sim,id).empty());
    CHECK_CITY(sim.accord.regionId==id && sim.accord.progress==0 && sim.money==funds-offer.fee);
    CHECK_CITY(sim.objective().current==0 && sim.objective().target==offer.months);
    const auto active=sim.save();
    CHECK_CITY(!BeginTreaty(sim,id).empty() && sim.save()==active);
}

void finish(Simulation& sim,int index) {
    const auto id=sim.regions[index].id;
    const int duration=DescribeTreaty(sim,id).months;
    const auto army=sim.army;
    CHECK_CITY(sim.accord.regionId==id && sim.accord.progress<duration);
    for(int step=sim.accord.progress;step<duration;++step) {
        CHECK_CITY(!sim.regions[index].conquered && !sim.regions[index].allied);
        CHECK_CITY(DescribeTreaty(sim,id).obstacle.empty());
        const int month=sim.month;
        sim.tick();
        CHECK_CITY(sim.month==month+1);
        if(step+1<duration) CHECK_CITY(sim.accord.regionId==id && sim.accord.progress==step+1);
    }
    CHECK_CITY(sim.regions[index].allied && sim.regions[index].conquered);
    CHECK_CITY(sim.accord.regionId.empty() && sim.accord.progress==0 && sim.army==army);
    const auto completed=sim.save();
    CHECK_CITY(!BeginTreaty(sim,id).empty() && !sim.attack(id).empty() && sim.save()==completed);
    sim=restored(sim);
}

void stalled(Simulation& sim) {
    const auto id=sim.accord.regionId;
    const int progress=sim.accord.progress;
    CHECK_CITY(!id.empty() && !DescribeTreaty(sim,id).obstacle.empty());
    sim.tick();
    CHECK_CITY(sim.accord.regionId==id && sim.accord.progress==progress);
    sim=restored(sim);
}

std::string peaceful() {
    auto sim=defend(1);
    CHECK_CITY(DescribeTreaty(sim,"dongkhe").fee==5625 && DescribeTreaty(sim,"dongkhe").months==3);
    CHECK_CITY(DescribeTreaty(sim,"lamson").fee==11250 && DescribeTreaty(sim,"lamson").months==4);
    CHECK_CITY(DescribeTreaty(sim,"vanhai").fee==22500 && DescribeTreaty(sim,"vanhai").months==6);
    const auto before=sim.save();
    CHECK_CITY(!BeginTreaty(sim,"unknown").empty() && !WithdrawTreaty(sim).empty() && sim.save()==before);
    auto tight=sim;
    for(auto& unit:tight.army) unit.second=0;
    tight.money=DescribeTreaty(tight,"dongkhe").fee-1;
    CHECK_CITY(!BeginTreaty(tight,"dongkhe").empty());
    ++tight.money;
    begin(tight,"dongkhe");
    CHECK_CITY(tight.money==0 && DescribeTreaty(tight,"dongkhe").obstacle.empty());
    tight.tick();
    CHECK_CITY(tight.accord.progress==1);
    finish(tight,0);

    begin(sim,"dongkhe");
    const auto signing=sim.save();
    CHECK_CITY(!BeginTreaty(sim,"lamson").empty() && !sim.attack("dongkhe").empty() && sim.save()==signing);
    sim.tick();
    CHECK_CITY(sim.accord.progress==1);
    CHECK_CITY(sim.demolish(11,-1).empty() && sim.stats().food-sim.population<150);
    stalled(sim);
    CHECK_CITY(sim.build("farm",11,-1).empty());
    finish(sim,0);
    CHECK_CITY(sim.stats().regionIncome==sim.regions[0].tribute*80/100);
    const int originalIncome=sim.stats().regionIncome;
    const int localBenefit=sim.stats().policyHappiness;
    choose(sim,4,1);
    CHECK_CITY(sim.stats().regionIncome==originalIncome*85/100);
    CHECK_CITY(sim.stats().policyHappiness==localBenefit+3);
    locked(sim,5);

    begin(sim,"lamson");
    sim.tick();
    CHECK_CITY(sim.accord.progress==1);
    CHECK_CITY(sim.setTax(13).empty());
    stalled(sim);
    CHECK_CITY(sim.setTax(12).empty());
    CHECK_CITY(sim.demolish(1,-1).empty());
    stalled(sim);
    CHECK_CITY(sim.build("power",1,-1).empty() && sim.upgrade(1,-1).empty());
    CHECK_CITY(sim.stats().supply==1.);
    finish(sim,1);
    CHECK_CITY(sim.status=="playing");
    locked(sim,5);

    CHECK_CITY(sim.setTax(9).empty());
    begin(sim,"vanhai");
    sim.tick();
    CHECK_CITY(sim.demolish(4,-1).empty());
    stalled(sim);
    CHECK_CITY(sim.build("lab",4,-1).empty() && sim.stats().researchRate<20);
    stalled(sim);
    CHECK_CITY(sim.upgrade(4,-1).empty());
    finish(sim,2);
    CHECK_CITY(sim.status=="won");
    const int capacity=sim.stats().capacity;
    const int monthly=sim.stats().policyBalance;
    choose(sim,5,1);
    CHECK_CITY(sim.nextChapter()==6 && sim.stats().capacity==capacity+48*10 && sim.stats().policyBalance==monthly-400);
    const auto ending=EndingTitle(sim);
    CHECK_CITY(!ending.empty() && !EndingText(sim).empty());
    const int last=sim.month;
    sim.tick();
    CHECK_CITY(sim.month==last+1 && sim.nextChapter()==6);
    CHECK_CITY(sim.population>capacity);
    sim=restored(sim);
    for(int i=0;i<6;++i) locked(sim,i);
    sim.seed({});
    fresh(sim);
    for(const auto& region:sim.regions) CHECK_CITY(!region.conquered && !region.allied);
    return ending;
}

std::string mixedCampaign() {
    auto sim=defend(2);
    CHECK_CITY(DescribeTreaty(sim,"dongkhe").fee==7500);
    CHECK_CITY(sim.canAttack("dongkhe").empty());
    begin(sim,"dongkhe");
    sim.tick();
    CHECK_CITY(sim.accord.progress==1 && !sim.canAttack("dongkhe").empty());
    const int funds=sim.money;
    CHECK_CITY(WithdrawTreaty(sim).empty() && sim.money==funds);
    CHECK_CITY(sim.accord.regionId.empty() && sim.accord.progress==0);
    CHECK_CITY(sim.canAttack("dongkhe").empty());
    begin(sim,"lamson");
    finish(sim,1);
    CHECK_CITY(!sim.regions[0].conquered && sim.stats().regionIncome==sim.regions[1].tribute*80/100);
    const int income=sim.stats().regionIncome;
    const int strength=sim.stats().strength;
    CHECK_CITY(sim.attack("dongkhe").empty() && sim.stats().strength<strength);
    CHECK_CITY(sim.regions[0].conquered && !sim.regions[0].allied);
    CHECK_CITY(sim.stats().regionIncome==income+sim.regions[0].tribute);
    const int ordinary=sim.stats().regionIncome;
    choose(sim,4,2);
    CHECK_CITY(sim.stats().regionIncome>ordinary);
    auto blackout=sim;
    CHECK_CITY(blackout.demolish(2,-1).empty() && blackout.stats().regionIncome==ordinary);
    locked(sim,5);
    CHECK_CITY(sim.setTax(8).empty());
    begin(sim,"vanhai");
    finish(sim,2);
    CHECK_CITY(sim.status=="won" && !sim.regions[0].allied && sim.regions[1].allied && sim.regions[2].allied);
    const int policy=sim.stats().policyBalance;
    choose(sim,5,2);
    CHECK_CITY(sim.nextChapter()==6 && sim.stats().policyBalance==policy+12*120);
    CHECK_CITY(sim.build("shop",35,-1).empty() && sim.stats().policyBalance==policy+12*120);
    CHECK_CITY(sim.demolish(1,-1).empty() && sim.stats().policyBalance==policy);
    sim=restored(sim);
    CHECK_CITY(!EndingTitle(sim).empty() && !EndingText(sim).empty());
    return EndingTitle(sim);
}

std::string militaryCampaign() {
    auto sim=defend(2);
    // This third route exercises the ending with no allied territories.
    for(int i=0;i<9;++i) CHECK_CITY(sim.recruit("tank").empty());
    CHECK_CITY(sim.attack("dongkhe").empty());
    choose(sim,4,1);
    CHECK_CITY(sim.attack("lamson").empty() && sim.attack("vanhai").empty());
    for(const auto& r:sim.regions) CHECK_CITY(r.conquered && !r.allied);
    CHECK_CITY(sim.status=="won");
    choose(sim,5,2);
    CHECK_CITY(!EndingTitle(sim).empty() && !EndingText(sim).empty());
    return EndingTitle(sim);
}

void saves() {
    // An independent v1 campaign has no chronicle, allies or active mission.
    // This literal fixture stays independent of future changes to save().
    const std::string v1=
        "TMQCITY 1\n11 38411 42 10 1 19 1 0 playing 0\n"
        "armor 2\nfighter 0\ninfantry 8\ntank 0\nuav 1\n"
        "dongkhe 1\nlamson 0\nvanhai 0\n"
        "3\n0 0 road 1\n0 1 house 1\n0 -1 hall 1\n"
        "1\n10 success \"Đông Khê\"\nEND\n";
    auto legacy=town();
    CHECK_CITY(legacy.load(v1));
    fresh(legacy);
    CHECK_CITY(legacy.month==11 && legacy.money==38411 && legacy.population==42 && legacy.independent);
    CHECK_CITY(legacy.regions[0].conquered && !legacy.regions[0].allied && legacy.stats().regionIncome==1150);
    CHECK_CITY(legacy.army.at("armor")==2 && legacy.at(0,1) && !legacy.events.empty());
    CHECK_CITY(legacy.events.front().text=="Đông Khê");
    legacy=restored(legacy);

    auto sim=defend(2);
    begin(sim,"dongkhe");
    sim.tick();
    sim=restored(sim);
    const auto before=sim.save();
    const auto reject=[&](const std::string& bad) {
        CHECK_CITY(!sim.load(bad));
        CHECK_CITY(sim.save()==before);
    };
    reject(before.substr(0,before.size()/2));
    reject(before+"junk");
    // Every case differs by one contract violation. The serializer is used
    // to avoid coupling these tests to the physical order of v2 records.
    const auto corrupt=[&](auto mutate) {
        auto altered=sim;
        mutate(altered);
        reject(altered.save());
    };
    corrupt([](Simulation& s){s.chronicle.choices[0]=3;});
    corrupt([](Simulation& s){s.chronicle.dates[0]=-1;});
    corrupt([](Simulation& s){s.chronicle.dates[3]=s.month+1;});
    corrupt([](Simulation& s){s.chronicle.dates[0]=s.chronicle.dates[1]+1;});
    corrupt([](Simulation& s){s.chronicle.dates[5]=0;});
    corrupt([](Simulation& s){s.chronicle.choices[1]=0;s.chronicle.dates[1]=-1;});
    corrupt([](Simulation& s){s.accord.regionId="unknown";});
    corrupt([](Simulation& s){s.accord.regionId.clear();});
    corrupt([](Simulation& s){s.accord.progress=-1;});
    corrupt([](Simulation& s){s.accord.progress=DescribeTreaty(s,"dongkhe").months;});
    corrupt([](Simulation& s){s.regions[0].conquered=true;});
    corrupt([](Simulation& s){s.regions[1].allied=true;});
    finish(sim,0);
}
} // namespace

int main() {
    opening();
    const auto treaties=peaceful(),mixed=mixedCampaign(),campaigns=militaryCampaign();
    CHECK_CITY(treaties!=mixed && mixed!=campaigns && campaigns!=treaties);
    saves();
    std::cout<<"Chronicle: six chapters, three endings, treaty interruptions and v1/v2 persistence passed.\n";
    return 0;
}
