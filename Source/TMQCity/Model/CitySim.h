#pragma once

#include "Accords.h"
#include "Chronicle.h"
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace TMQ
{
struct Building
{
    int x = 0, z = 0;
    std::string type;
    int level = 1;
};

struct BuildingDef
{
    std::string name;
    int cost = 0, upkeep = 0;
    std::string description;
    int jobs = 0, powerDemand = 0, waterDemand = 0;
};

struct UnitDef
{
    std::string name;
    int cost = 0, upkeep = 0, power = 0, tech = 0;
    std::string requiredBuilding;
};

extern const std::map<std::string, BuildingDef> BUILDINGS;
extern const std::map<std::string, UnitDef> UNITS;

struct Stats
{
    int population = 0, capacity = 0, money = 0, income = 0, expenses = 0, balance = 0;
    int happiness = 0, power = 0, powerDemand = 0, water = 0, waterDemand = 0;
    int jobs = 0, workers = 0, unemployment = 0, tribute = 0, strength = 0;
    int research = 0, researchRate = 0, taxRevenue = 0, upkeep = 0, armyUpkeep = 0;
    int regionIncome = 0, taxRate = 0, tributeRate = 0, food = 0, foodDemand = 0;
    int nearRoad = 0;
    int policyBalance = 0, policyHappiness = 0, homeGuard = 0;
    double supply = 1.0;
    std::string rank;
};

struct Region
{
    std::string id, name;
    int strength = 0, tribute = 0;
    bool conquered = false;
    int tech = 0;
    bool allied = false;
};

struct Invasion
{
    std::string name;
    int strength = 0, months = 0;
};

struct Objective
{
    std::string title, description;
    int current = 0, target = 1;
};

struct Event
{
    int month = 0;
    std::string text, type;
};

class Simulation
{
public:
    using Terrain = std::function<std::string(int, int)>;
    explicit Simulation(Terrain terrainFn);
    void seed(const std::vector<Building>& layout);
    const Building* at(int x, int z) const;
    int count(const std::string& type) const;
    Stats stats() const;
    Objective objective() const;
    void tick();

    // Every action returns an empty string on success, otherwise a Vietnamese explanation.
    std::string canBuild(const std::string& type, int x, int z) const;
    std::string build(const std::string& type, int x, int z);
    std::string demolish(int x, int z);
    int refund(int x, int z) const;
    int upgradeCost(int x, int z) const;
    std::string canUpgrade(int x, int z) const;
    std::string upgrade(int x, int z);
    std::string setTax(int value);
    int researchCost() const;
    int researchPointsCost() const;
    std::string canResearch() const;
    std::string research();
    std::string canRecruit(const std::string& id) const;
    std::string recruit(const std::string& id);
    std::string canDeclareIndependence() const;
    std::string declareIndependence();
    std::string canAttack(const std::string& id) const;
    std::string attack(const std::string& id);
    int recruitCost(const std::string& id) const;
    int nextChapter() const;
    std::string chapterLock(int chapter) const;
    std::string decide(int chapter, int option);
    int regionYield(const Region& region, bool peaceful, const Stats& current) const;
    Chronicle chronicle;
    Accord accord;

    std::string save() const;
    // Decodes into a temporary city. A bad save leaves the current city untouched.
    bool load(const std::string& data);

    std::vector<Building> buildings;
    std::vector<Event> events;
    std::vector<Region> regions;
    int month = 0, tax = 10, tech = 0, money = 125000, population = 0, researchPoints = 0;
    std::map<std::string, int> army;
    bool independent = false;
    std::optional<Invasion> invasion;
    std::string status = "playing";

private:
    Terrain terrain;
    std::map<std::pair<int, int>, std::size_t> occupied;
    int debtMonths = 0;
    void reindex();
    bool hasRoad(int x, int z) const;
    void report(const std::string& text, const std::string& type = "info");
    friend void AdvanceTreaty(Simulation&);
    friend std::string BeginTreaty(Simulation&, const std::string&);
    friend std::string WithdrawTreaty(Simulation&);
    void integrateRegion(const std::string& id, bool peaceful);
    void resolveInvasion();
    void sufferLosses(int enemyStrength);
};
}
