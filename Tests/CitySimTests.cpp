// Standalone C++20 test runner. Link the CitySim, Chronicle and Accords modules.
#include "../Source/TMQCity/Model/CitySim.h"
#include <iostream>

namespace
{
int failures = 0;

void expect(bool passed, const char* expression, int line)
{
    if (passed) return;
    std::cerr << "CitySimTests.cpp:" << line << " failed: " << expression << '\n';
    ++failures;
}

#define REQUIRE_TMQ(condition) expect(static_cast<bool>(condition), #condition, __LINE__)

std::string terrain(int x, int z)
{
    if (x > 120 || x < -120 || z > 120 || z < -120) return "blocked";
    return x == 75 ? "water" : "land";
}

TMQ::Simulation starter()
{
    TMQ::Simulation sim(terrain);
    std::vector<TMQ::Building> layout;
    for (int x = 0; x < 55; ++x) layout.push_back({x, 0, "road"});
    for (int x = 0; x < 24; ++x) layout.push_back({x, 1, "house", x < 6 ? 2 : 1});
    for (int x = 0; x < 7; ++x) layout.push_back({x, -1, "shop", x < 2 ? 2 : 1});
    for (int x = 7; x < 10; ++x) layout.push_back({x, -1, "factory"});
    for (int x = 10; x < 14; ++x) layout.push_back({x, -1, "farm"});
    int x = 14;
    for (const auto* id : {"hall", "power", "water", "clinic", "school", "park"})
        layout.push_back({x++, -1, id});
    sim.seed(layout);
    return sim;
}

void runMonths(TMQ::Simulation& sim, int months)
{
    for (int i = 0; i < months; ++i) sim.tick();
}

void buildAndFinance()
{
    auto sim = starter();
    const auto s = sim.stats();
    REQUIRE_TMQ(s.population == 1275 && s.capacity == 1500);
    REQUIRE_TMQ(s.power >= s.powerDemand && s.water >= s.waterDemand);
    REQUIRE_TMQ(s.supply == 1 && s.happiness >= 75 && s.unemployment < 10);
    REQUIRE_TMQ(s.balance > 0 && s.tribute == s.taxRevenue * 18 / 100);
    REQUIRE_TMQ(s.balance == s.income - s.expenses);
    REQUIRE_TMQ(s.rank == "Thị trấn");
    REQUIRE_TMQ(sim.objective().target == 1500);
    sim.tick();
    REQUIRE_TMQ(sim.month == 1 && sim.money == s.money + s.balance && sim.population > s.population);
    REQUIRE_TMQ(sim.setTax(25).empty());
    REQUIRE_TMQ(sim.stats().taxRevenue > s.taxRevenue && sim.stats().happiness < s.happiness);
    REQUIRE_TMQ(!sim.setTax(26).empty() && !sim.setTax(4).empty() && sim.tax == 25);
    REQUIRE_TMQ(sim.setTax(10).empty());
    const auto snapshot = sim.save();
    REQUIRE_TMQ(!sim.build("house", 0, 0).empty());
    REQUIRE_TMQ(!sim.build("house", 0, 4).empty());
    REQUIRE_TMQ(!sim.build("house", 75, 0).empty());
    REQUIRE_TMQ(!sim.build("road", 75, 0).empty());
    REQUIRE_TMQ(!sim.build("bridge", 74, 0).empty());
    REQUIRE_TMQ(!sim.build("road", 121, 0).empty());
    REQUIRE_TMQ(!sim.build("hall", 25, 1).empty());
    REQUIRE_TMQ(!sim.build("fake", 25, 1).empty());
    REQUIRE_TMQ(!sim.upgrade(0, 0).empty() && !sim.demolish(14, -1).empty());
    REQUIRE_TMQ(sim.save() == snapshot);
    REQUIRE_TMQ(sim.build("bridge", 75, 0).empty());
    REQUIRE_TMQ(sim.build("farm", 74, 1).empty());
    REQUIRE_TMQ(sim.build("house", 24, 2).empty());
    const int initial = sim.money;
    const int cost = sim.upgradeCost(24, 2);
    REQUIRE_TMQ(sim.upgrade(24, 2).empty() && sim.money == initial - cost);
    REQUIRE_TMQ(sim.upgrade(24, 2).empty() && sim.at(24, 2)->level == 3);
    REQUIRE_TMQ(!sim.upgrade(24, 2).empty() && sim.upgradeCost(24, 2) == 0);
    const int afterRefund = sim.money + sim.refund(24, 2);
    REQUIRE_TMQ(sim.demolish(24, 2).empty() && !sim.at(24, 2) && sim.money == afterRefund);
    REQUIRE_TMQ(sim.demolish(15, -1).empty() && sim.stats().supply == 0.0);
    const int oldPop = sim.population;
    sim.tick();
    REQUIRE_TMQ(sim.population < oldPop && sim.stats().happiness < s.happiness);
    REQUIRE_TMQ(sim.build("power", 15, -1).empty() && sim.stats().supply == 1.0);
    REQUIRE_TMQ(sim.at(19, -1) && sim.at(19, -1)->type == "park");
}

void selfGovernmentAndWar()
{
    auto sim = starter();
    REQUIRE_TMQ(!sim.declareIndependence().empty() && !sim.attack("dongkhe").empty());
    REQUIRE_TMQ(!sim.recruit("infantry").empty() && !sim.research().empty());
    REQUIRE_TMQ(sim.build("barracks", 20, -1).empty());
    REQUIRE_TMQ(sim.build("arsenal", 21, -1).empty());
    REQUIRE_TMQ(sim.build("airbase", 22, -1).empty());
    REQUIRE_TMQ(sim.build("lab", 23, -1).empty());
    REQUIRE_TMQ(!sim.recruit("tank").empty() && !sim.recruit("uav").empty());
    REQUIRE_TMQ(!sim.recruit("fighter").empty() && !sim.research().empty());
    runMonths(sim, 4);
    REQUIRE_TMQ(sim.stats().research == 40 && sim.stats().population == 1500);
    for (int i = 0; i < 10; ++i) REQUIRE_TMQ(sim.recruit("infantry").empty());
    REQUIRE_TMQ(sim.stats().strength == 100);
    REQUIRE_TMQ(sim.declareIndependence().empty());
    REQUIRE_TMQ(sim.independent && sim.invasion && sim.invasion->months == 4 && sim.stats().tribute == 0);
    REQUIRE_TMQ(!sim.canAttack("dongkhe").empty());
    runMonths(sim, 2);
    const auto fork = sim.save();
    runMonths(sim, 2);
    REQUIRE_TMQ(!sim.independent && !sim.invasion && sim.stats().tribute > 0 && sim.stats().strength < 100);
    REQUIRE_TMQ(sim.load(fork) && sim.save() == fork && sim.invasion && sim.invasion->months == 2);
    for (int i = 0; i < 3; ++i) REQUIRE_TMQ(sim.recruit("infantry").empty());
    runMonths(sim, 2);
    REQUIRE_TMQ(sim.independent && !sim.invasion && sim.stats().tribute == 0);
    REQUIRE_TMQ(!sim.attack("dongkhe").empty());
    for (int i = 0; i < 3; ++i) REQUIRE_TMQ(sim.recruit("armor").empty());
    REQUIRE_TMQ(sim.attack("dongkhe").empty() && !sim.attack("dongkhe").empty());
    REQUIRE_TMQ(sim.stats().regionIncome == 1150 && sim.regions.front().conquered);
    REQUIRE_TMQ(sim.research().empty() && sim.tech == 1);
    REQUIRE_TMQ(sim.recruit("uav").empty() && !sim.recruit("fighter").empty());
    for (int i = 0; i < 5; ++i) REQUIRE_TMQ(sim.recruit("tank").empty());
    REQUIRE_TMQ(sim.attack("lamson").empty() && !sim.attack("vanhai").empty());
    REQUIRE_TMQ(sim.research().empty() && sim.tech == 2);
    runMonths(sim, 6);
    for (int i = 0; i < 3; ++i) REQUIRE_TMQ(sim.recruit("fighter").empty());
    REQUIRE_TMQ(sim.research().empty() && sim.tech == 3 && !sim.research().empty());
    REQUIRE_TMQ(sim.attack("vanhai").empty() && sim.status == "won");
    REQUIRE_TMQ(sim.stats().regionIncome == 7500);
    const int winMonth = sim.month;
    sim.tick();
    REQUIRE_TMQ(sim.month == winMonth + 1);
    const auto victory = sim.save();
    auto restored = starter();
    REQUIRE_TMQ(restored.load(victory) && restored.save() == victory);
}

void validSavesAndFailures()
{
    auto sim = starter();
    const auto original = sim.save();
    REQUIRE_TMQ(!sim.load("") && !sim.load("TMQCITY 2") && !sim.load(original + "garbage"));
    REQUIRE_TMQ(!sim.load(original.substr(0, original.size() / 2)) && sim.save() == original);
    auto duplicate = original;
    const auto pos = duplicate.find("1 0 road 1\n");
    REQUIRE_TMQ(pos != std::string::npos);
    if (pos != std::string::npos) duplicate[pos] = '0';
    REQUIRE_TMQ(!sim.load(duplicate) && sim.save() == original);
    auto invalid = original;
    const auto badTile = invalid.find("0 1 house 2");
    REQUIRE_TMQ(badTile != std::string::npos);
    if (badTile != std::string::npos) invalid[badTile + 10] = '7';
    REQUIRE_TMQ(!sim.load(invalid) && sim.save() == original);

    sim.seed({{0, 0, "hall"}, {0, 1, "road"}});
    sim.money = 0;
    REQUIRE_TMQ(!sim.build("house", 1, 1).empty());
    runMonths(sim, 5);
    REQUIRE_TMQ(sim.status == "playing" && sim.money < 0);
    const auto inDebt = sim.save();
    REQUIRE_TMQ(sim.load(inDebt) && sim.save() == inDebt);
    sim.tick();
    REQUIRE_TMQ(sim.status == "lost" && sim.month == 6);
    sim.tick();
    REQUIRE_TMQ(sim.month == 6 && !sim.demolish(0, 1).empty());
    REQUIRE_TMQ(sim.load(original) && sim.save() == original && sim.status == "playing");
    sim.seed({});
    REQUIRE_TMQ(sim.population == 0 && sim.month == 0 && sim.money == 125000);
    REQUIRE_TMQ(sim.build("hall", 0, 0).empty() && sim.build("road", 0, 1).empty());
    REQUIRE_TMQ(sim.build("power", 1, 1).empty() && sim.build("water", 0, 2).empty());
    REQUIRE_TMQ(sim.build("house", -1, 1).empty() && sim.build("farm", -1, 2).empty());
    runMonths(sim, 3);
    REQUIRE_TMQ(sim.population > 0 && sim.population <= sim.stats().capacity);
}
}

int main()
{
    buildAndFinance();
    selfGovernmentAndWar();
    validSavesAndFailures();
    if (failures != 0)
    {
        std::cerr << failures << " simulation assertions failed\n";
        return 1;
    }
    std::cout << "CitySim tests passed: construction, fiscal policy, utilities, migration, campaign, saves, debt.\n";
    return 0;
}
