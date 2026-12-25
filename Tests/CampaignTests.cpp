// Link Model/{CitySim,Chronicle,Accords}.cpp and Geometry/{Geometry,Architecture,Transport,Valley}.cpp.
// Each campaign uses the actual valley layout. No treasury or army overrides.
#include "../Source/TMQCity/Geometry/Valley.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const std::string& message)
{
    if (condition) return;
    std::cerr << "Campaign test failed: " << message << '\n';
    std::exit(1);
}

void action(const std::string& reason, const std::string& step)
{
    require(reason.empty(), step + " - " + reason);
}

void roundTrip(TMQ::Simulation& sim)
{
    const auto save = sim.save();
    TMQ::Simulation copy(TMQ::Ground);
    require(copy.load(save) && copy.save() == save, "Restored campaign differs from original");
    sim = std::move(copy);
}

void waitMonth(TMQ::Simulation& sim)
{
    sim.tick();
    require(sim.status != "lost" && sim.money >= 0 && sim.month <= 240,
        "Campaign hit bankruptcy or exceeded twenty years");
}

void saveUp(TMQ::Simulation& sim, int cost)
{
    while (sim.money < cost + 1000) waitMonth(sim);
}

void place(TMQ::Simulation& sim, const std::string& id)
{
    saveUp(sim, TMQ::BUILDINGS.find(id)->second.cost);
    // Search outward from the administrative district for a legal lot.
    for (int r = 0; r <= TMQ::MapRadius; ++r)
    {
        for (int z = -r; z <= r; ++z)
        {
            for (int x = -r; x <= r; ++x)
            {
                if (std::abs(x) != r && std::abs(z) != r) continue;
                if (!sim.canBuild(id, x, z).empty()) continue;
                action(sim.build(id, x, z), "Place " + id);
                return;
            }
        }
    }
    require(false, "No road-accessible lot for " + id);
}

void train(TMQ::Simulation& sim, const std::string& id)
{
    saveUp(sim, TMQ::UNITS.find(id)->second.cost);
    action(sim.recruit(id), "Train " + id);
}

void research(TMQ::Simulation& sim)
{
    while (sim.researchPoints < sim.researchPointsCost()) waitMonth(sim);
    saveUp(sim, sim.researchCost());
    action(sim.research(), "Research");
}

void crossing(TMQ::Simulation& sim, bool frontier)
{
    // Extend an existing road, reach the river upstream and cross to the far bank.
    const int fromZ = frontier ? 0 : 2;
    const int fromX = frontier ? -4 : -9;
    constexpr int targetZ = -12;
    require(sim.at(fromX, fromZ) && sim.at(fromX, fromZ)->type == "road", "No road to extend");
    const int originalBridges = sim.count("bridge");
    for (int x = fromX - 1; x >= -10; --x) action(sim.build("road", x, fromZ), "Westward extension");
    for (int z = fromZ - 1; z >= targetZ; --z) action(sim.build("road", -10, z), "Northward extension");
    int segments = 0;
    for (int x = -9; x <= TMQ::MapRadius; ++x)
    {
        const bool overRiver = TMQ::Ground(x, targetZ) == "water";
        const std::string id = overRiver ? "bridge" : "road";
        action(sim.build(id, x, targetZ), "River crossing");
        if (overRiver) ++segments;
        else if (segments)
        {
            action(sim.build("house", x + 1, targetZ), "Far-bank neighborhood");
            break;
        }
    }
    require(segments >= 2 && sim.count("bridge") == originalBridges + segments, "Incomplete custom bridge");
    std::cout << "  Upstream crossing: " << segments << " bridge tiles, ";
    roundTrip(sim);
}

void play(bool frontier)
{
    TMQ::Simulation sim(TMQ::Ground);
    const auto town = TMQ::InitialTown(frontier);
    sim.seed(town);
    require(sim.buildings.size() == town.size() && sim.count("hall") == 1, "Missing initial buildings");
    for (const auto& b : town)
    {
        const std::string expected = b.type == "bridge" ? "water" : "land";
        require(TMQ::Ground(b.x, b.z) == expected, "Invalid starting tile for " + b.type
            + " at " + std::to_string(b.x) + "," + std::to_string(b.z));
    }
    roundTrip(sim);
    const TMQ::Stats initial = sim.stats();
    std::cout << (frontier ? "Frontier" : "Established") << ": " << sim.buildings.size()
              << " tiles, residents " << initial.population << '/' << initial.capacity
              << ", satisfaction " << initial.happiness << "%, employment " << initial.workers << '/'
              << initial.jobs << ", power " << initial.powerDemand << '/' << initial.power
              << ", water " << initial.waterDemand << '/' << initial.water << ", tax "
              << initial.taxRevenue << ", tribute " << initial.tribute << ", balance " << initial.balance << '\n';
    require(initial.rank == "Thị trấn" && initial.population > 0 && !sim.independent, "Initial rank or population");
    if (frontier)
    {
        require(initial.capacity <= 250 && initial.supply == 0, "Expected a frontier settlement");
        place(sim, "power");
        place(sim, "water");
        require(sim.stats().supply == 1.0, "Frontier utility build-out failed");
    }
    else
    {
        require(initial.balance > 0 && initial.supply == 1.0 && initial.happiness >= 60, "Unhealthy starting town");
    }
    crossing(sim, frontier);
    while (sim.stats().capacity < 1750) place(sim, "house");
    while (sim.stats().food < 1750) place(sim, "farm");
    while (sim.count("shop") < 7) place(sim, "shop");
    while (sim.count("factory") < 3) place(sim, "factory");
    for (const auto* id : {"park", "school", "clinic", "barracks"})
        if (!sim.count(id)) place(sim, id);
    require(sim.stats().supply == 1.0, "Insufficient city utilities");
    while (sim.population < 1500) waitMonth(sim);
    require(sim.stats().balance > 0 && sim.stats().happiness >= 60, "Independent town needs a sustainable economy");
    for (int i = 0; i < 10; ++i) train(sim, "infantry");
    saveUp(sim, 3 * TMQ::UNITS.find("infantry")->second.cost);
    action(sim.declareIndependence(), "Declare independence");
    std::cout << "declared independence in month " << sim.month;
    for (int i = 0; i < 3; ++i) train(sim, "infantry");
    roundTrip(sim);
    while (sim.invasion) waitMonth(sim);
    require(sim.independent && sim.stats().tribute == 0, "Failed to defend independence");

    place(sim, "arsenal");
    for (int i = 0; i < 3; ++i) train(sim, "armor");
    action(sim.attack("dongkhe"), "Campaign 1");
    place(sim, "lab");
    research(sim);
    for (int i = 0; i < 3; ++i) train(sim, "tank");
    action(sim.attack("lamson"), "Campaign 2");
    place(sim, "airbase");
    train(sim, "uav");
    research(sim);
    while (sim.stats().strength < 520) train(sim, "fighter");
    action(sim.attack("vanhai"), "Campaign 3");
    roundTrip(sim);
    const auto finalStats = sim.stats();
    require(sim.status == "won" && finalStats.regionIncome == 7500 && finalStats.balance > 0,
        "Full campaign must finish with a stable economy");
    require(finalStats.supply == 1.0 && finalStats.happiness >= 60, "Victory must remain livable");
    std::cout << ", victory in month " << sim.month << ", treasury " << sim.money
              << ", final monthly balance " << finalStats.balance << '\n';
}
}

int main()
{
    play(false);
    play(true);
    std::cout << "Both Valley campaigns passed.\n";
    return 0;
}
