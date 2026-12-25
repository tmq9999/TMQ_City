#include "CitySim.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace TMQ
{
// Costs are paid once. Upkeep, production and demand are per level and per month.
const std::map<std::string, BuildingDef> BUILDINGS = {
    {"road",     {"Đường bộ",       100,  3, "Kết nối các công trình trong phạm vi hai ô."}},
    {"bridge",   {"Cầu đường bộ",   650,  9, "Bắc qua sông. Xây từng đoạn trên các ô mặt nước."}},
    {"house",    {"Khu dân cư",     800,  4, "Mỗi cấp cung cấp chỗ ở cho 50 người.", 0, 3, 4}},
    {"shop",     {"Khu thương mại", 1800, 13, "Tạo 28 việc làm và đáp ứng nhu cầu mua sắm.", 28, 5, 3}},
    {"factory",  {"Nhà máy",       3500, 36, "Tạo 105 việc làm và tăng thu thuế. Gây ô nhiễm.", 105, 15, 10}},
    {"farm",     {"Nông trại",     1200, 15, "Cung cấp thực phẩm cho 450 người và tạo 35 việc làm.", 35, 2, 8}},
    {"power",    {"Nhà máy điện",  5500, 200, "Cung cấp 360 đơn vị điện cho toàn đô thị.", 28, 0, 6}},
    {"water",    {"Trạm cấp nước", 3600, 160, "Cung cấp 360 đơn vị nước sạch cho toàn đô thị.", 18, 7, 0}},
    {"park",     {"Công viên",     1200, 30, "Tăng mức hài lòng và giảm tác động của ô nhiễm.", 5, 1, 3}},
    {"clinic",   {"Phòng khám",   3500, 100, "Chăm sóc sức khỏe cho 1.500 cư dân mỗi cấp.", 25, 6, 6}},
    {"school",   {"Trường học",    3000, 95, "Đáp ứng nhu cầu giáo dục của 1.500 cư dân mỗi cấp.", 22, 4, 5}},
    {"lab",      {"Viện nghiên cứu", 5500, 140, "Tạo 10 điểm nghiên cứu mỗi tháng khi đủ điện và nước.", 36, 10, 5}},
    {"barracks", {"Doanh trại",    4500, 95, "Huấn luyện các đơn vị bộ binh.", 32, 4, 5}},
    {"arsenal",  {"Xưởng quốc phòng", 8500, 190, "Sản xuất xe bọc thép và xe tăng.", 75, 18, 12}},
    {"airbase",  {"Căn cứ không quân", 12500, 245, "Triển khai UAV và tiêm kích.", 54, 20, 9}},
    {"hall",     {"Tòa thị chính", 6500, 100, "Trung tâm hành chính. Thành phố chỉ có một tòa thị chính.", 24, 5, 5}},
};

const std::map<std::string, UnitDef> UNITS = {
    {"infantry", {"Bộ binh",     1400, 55, 10, 0, "barracks"}},
    {"armor",    {"Xe bọc thép", 2900, 125, 24, 0, "arsenal"}},
    {"tank",     {"Xe tăng",     5700, 200, 45, 1, "arsenal"}},
    {"uav",      {"UAV",         3850, 145, 34, 1, "airbase"}},
    {"fighter",  {"Tiêm kích",   9400, 350, 85, 2, "airbase"}},
};

namespace
{
constexpr int MaxMoney = 1000000000;
constexpr int MaxTiles = 100000;
constexpr int MaxMonth = 1200000;
constexpr int MaxUnits = 10000;
constexpr int EventLimit = 40;
constexpr int IndependencePopulation = 1500;
constexpr int IndependenceStrength = 100;
constexpr int IndependenceHappiness = 60;
constexpr int PowerPerLevel = 360;
constexpr int WaterPerLevel = 360;
constexpr int FoodPerLevel = 450;
constexpr int ResidentsPerLevel = 50;

bool isRoad(const std::string& type)
{
    return type == "road" || type == "bridge";
}

bool boundedPosition(int x, int z)
{
    return x >= -1000000 && x <= 1000000 && z >= -1000000 && z <= 1000000;
}

int levelCost(const BuildingDef& def, int level)
{
    return (def.cost * (level == 1 ? 5 : 7) + 199) / 200 * 50;
}

double ratio(int available, int demand)
{
    return demand > 0 ? std::clamp(static_cast<double>(available) / demand, 0.0, 1.0) : 1.0;
}

int amount(const std::map<std::string, int>& values, const std::string& key)
{
    const auto found = values.find(key);
    return found == values.end() ? 0 : found->second;
}

std::string moneyRequired(int cost)
{
    return "Cần " + std::to_string(cost) + " trong ngân sách.";
}

std::string gameOver()
{
    return "Thị trấn đã phá sản. Hãy tải bản lưu hoặc bắt đầu lại.";
}
}

Simulation::Simulation(Terrain terrainFn) : terrain(std::move(terrainFn))
{
    for (const auto& kv : UNITS)
        army.emplace(kv.first, 0);
    regions = {
        {"dongkhe", "Đông Khê", 155, 1150, false, 0},
        {"lamson", "Cảng Lam Sơn", 290, 2250, false, 1},
        {"vanhai", "Cộng hòa Vân Hải", 520, 4100, false, 2}
    };
}

void Simulation::seed(const std::vector<Building>& layout)
{
    Simulation start(terrain);
    bool hasHall = false;
    for (auto b : layout)
    {
        if (start.buildings.size() >= MaxTiles || !boundedPosition(b.x, b.z)) continue;
        if (BUILDINGS.find(b.type) == BUILDINGS.end() || start.at(b.x, b.z)) continue;
        if (b.type == "hall" && hasHall) continue;
        if (b.type == "hall") hasHall = true;
        b.level = std::clamp(b.level, 1, isRoad(b.type) ? 1 : 3);
        start.occupied[{b.x, b.z}] = start.buildings.size();
        start.buildings.push_back(std::move(b));
    }
    start.population = start.stats().capacity * 85 / 100;
    start.report("Quốc Mẫu thu 18% tiền thuế mỗi tháng. Hãy xây dựng thị trấn và giành độc lập.");
    *this = std::move(start);
}

void Simulation::reindex()
{
    occupied.clear();
    for (std::size_t i = 0; i < buildings.size(); ++i)
        occupied[{buildings[i].x, buildings[i].z}] = i;
}

const Building* Simulation::at(int x, int z) const
{
    const auto found = occupied.find({x, z});
    return found == occupied.end() ? nullptr : &buildings[found->second];
}

int Simulation::count(const std::string& type) const
{
    return static_cast<int>(std::count_if(buildings.begin(), buildings.end(),
        [&type](const Building& b) { return b.type == type; }));
}

bool Simulation::hasRoad(int x, int z) const
{
    for (int dx = -2; dx <= 2; ++dx)
    {
        for (int dz = -2 + std::abs(dx); dz <= 2 - std::abs(dx); ++dz)
        {
            const auto* b = at(x + dx, z + dz);
            if (b && isRoad(b->type)) return true;
        }
    }
    return false;
}

namespace
{
int proceeds(const Region& region, bool peaceful, int policy, const Stats& s)
{
    const int base = peaceful ? region.tribute * 80 / 100 : region.tribute;
    if (policy == 1) return base * 85 / 100;
    if (policy == 2 && s.food >= s.foodDemand && s.supply >= 1.) return base * 112 / 100;
    return base;
}
}

int Simulation::regionYield(const Region& region, bool peaceful, const Stats& current) const
{
    return proceeds(region, peaceful, chronicle.choices[4], current);
}

Stats Simulation::stats() const
{
    Stats s;
    s.money = money;
    s.population = population;
    s.research = researchPoints;
    s.taxRate = tax;
    s.tributeRate = independent ? 0 : 18;
    s.rank = independent ? (status == "won" ? "Liên bang" :
        (population >= 2500 ? "Quốc gia" : "Thành bang")) :
        (population >= 2500 ? "Thành phố" : "Thị trấn");

    std::map<std::string, int> levels;
    int sites = 0;
    for (const auto& b : buildings)
    {
        const auto found = BUILDINGS.find(b.type);
        if (found == BUILDINGS.end()) continue;
        const auto& def = found->second;
        s.upkeep += def.upkeep * b.level;
        if (isRoad(b.type)) continue;
        ++sites;
        const bool served = hasRoad(b.x, b.z);
        if (served) ++s.nearRoad;
        s.jobs += def.jobs * b.level / (served ? 1 : 2);
        s.powerDemand += def.powerDemand * b.level;
        s.waterDemand += def.waterDemand * b.level;
        levels[b.type] += b.level;
    }
    const auto& vote = chronicle.choices;
    s.policyBalance = vote[0] == 1 ? -100 : vote[0] == 2 ? 260 : 0;
    s.policyHappiness = vote[0] == 1 ? 5 : vote[0] == 2 ? -2 : 0;
    if (vote[1] == 2)
    {
        s.jobs += 25 * levels["factory"];
        s.powerDemand += 6 * levels["factory"];
    }
    if (vote[2] == 1 && invasion)
    {
        s.homeGuard = 25;
        s.policyBalance -= 165;
    }
    s.capacity = levels["house"] * (ResidentsPerLevel + (vote[5] == 1 ? 10 : 0));
    s.power = levels["power"] * PowerPerLevel;
    s.water = levels["water"] * WaterPerLevel;
    s.food = levels["farm"] * FoodPerLevel;
    s.foodDemand = s.population;
    s.supply = std::min<double>(ratio(s.power, s.powerDemand), ratio(s.water, s.waterDemand));
    s.researchRate = static_cast<int>(std::floor(levels["lab"] * 10 * s.supply));

    if (vote[1] == 1 && levels["school"] > 0 && s.supply >= 1.)
    {
        s.researchRate += 6;
        s.policyHappiness += 2;
    }
    if (vote[5] == 1) s.policyBalance -= 400;
    if (vote[5] == 2 && s.supply >= 1.) s.policyBalance += 120 * std::min(12, levels["shop"]);
    for (const auto& r : regions)
    {
        if (!r.conquered) continue;
        if (vote[4] == 1) s.policyHappiness += 3;
        s.regionIncome += proceeds(r, r.allied, vote[4], s);
    }
    const int workforce = s.population * 55 / 100;
    s.workers = std::min<int>(workforce, s.jobs);
    s.unemployment = workforce == 0 ? 0 : (workforce - s.workers) * 100 / workforce;
    const double civic = 5 * ratio(levels["clinic"] * 1500, s.population)
                       + 5 * ratio(levels["school"] * 1500, s.population)
                       + 5 * ratio(levels["park"] * 1500, s.population)
                       + 4 * ratio(levels["shop"] * 200, s.population);
    const int pollution = std::clamp(2 * levels["factory"] + levels["arsenal"] - 2 * levels["park"], 0, 14);
    const double comfort = 70.0 + s.policyHappiness + civic - pollution - 2.1 * (tax - 10)
        - 32 * (1 - s.supply) - 10 * (1 - ratio(s.food, s.foodDemand))
        - 14 * (1 - ratio(s.nearRoad, sites)) - s.unemployment * 0.22 - (money < 0 ? 8 : 0);
    s.happiness = std::clamp(static_cast<int>(std::lround(comfort)), 0, 100);

    const double staffed = s.jobs > 0 ? ratio(s.workers, s.jobs) : 0.0;
    const double commerce = levels["shop"] * 92 + levels["factory"] * 190 + levels["farm"] * 95;
    const double base = (s.population * 1.6 + s.workers * 1.3 + commerce * staffed);
    s.taxRevenue = static_cast<int>(std::lround(base * tax / 10.0 * (0.35 + s.supply * 0.65)));
    s.tribute = static_cast<int>(static_cast<long long>(s.taxRevenue) * s.tributeRate / 100);
    int baseStrength = 0;
    for (const auto& kv : UNITS)
    {
        const int n = amount(army, kv.first);
        baseStrength += n * kv.second.power;
        s.armyUpkeep += n * kv.second.upkeep;
    }
    s.strength = baseStrength * (100 + tech * 15) / 100;
    if (vote[3] == 2) s.armyUpkeep = s.armyUpkeep * 85 / 100;
    s.income = s.taxRevenue + s.regionIncome + std::max(0, s.policyBalance);
    s.expenses = s.upkeep + s.armyUpkeep + s.tribute - std::min(0, s.policyBalance);
    s.balance = s.income - s.expenses;
    return s;
}

std::string Simulation::canBuild(const std::string& type, int x, int z) const
{
    if (status == "lost") return gameOver();
    const auto found = BUILDINGS.find(type);
    if (found == BUILDINGS.end()) return "Loại công trình không hợp lệ.";
    if (buildings.size() >= MaxTiles) return "Đã đạt giới hạn công trình.";
    if (!boundedPosition(x, z) || !terrain) return "Ngoài ranh giới xây dựng.";
    if (at(x, z)) return "Ô này đã có công trình.";
    const std::string tile = terrain(x, z);
    if (tile != "land" && tile != "water") return "Địa hình này không thể xây dựng.";
    if (type == "bridge" && tile != "water") return "Chỉ có thể xây cầu trên mặt nước.";
    if (type != "bridge" && tile == "water") return "Hãy chọn cầu để vượt qua sông.";
    if (type == "hall" && count(type)) return "Thị trấn đã có tòa thị chính.";
    if (!isRoad(type) && type != "hall" && !hasRoad(x, z)) return "Cần đường cách công trình tối đa 2 ô.";
    if (money < found->second.cost) return moneyRequired(found->second.cost);
    return {};
}

std::string Simulation::build(const std::string& type, int x, int z)
{
    const auto reason = canBuild(type, x, z);
    if (!reason.empty()) return reason;
    money -= BUILDINGS.find(type)->second.cost;
    occupied[{x, z}] = buildings.size();
    buildings.push_back({x, z, type, 1});
    return {};
}

int Simulation::refund(int x, int z) const
{
    const auto* b = at(x, z);
    if (!b || b->type == "hall") return 0;
    const auto& def = BUILDINGS.find(b->type)->second;
    int invested = def.cost;
    for (int i = 1; i < b->level; ++i) invested += levelCost(def, i);
    return invested * 2 / 5;
}

std::string Simulation::demolish(int x, int z)
{
    if (status == "lost") return gameOver();
    const auto* b = at(x, z);
    if (!b) return "Ô trống, không có công trình để tháo dỡ.";
    if (b->type == "hall") return "Không thể tháo dỡ tòa thị chính.";
    const bool wasHouse = b->type == "house";
    money = std::min<int>(MaxMoney, money + refund(x, z));
    const auto index = occupied.find({x, z})->second;
    buildings.erase(buildings.begin() + static_cast<std::ptrdiff_t>(index));
    reindex();
    if (wasHouse) population = std::min<int>(population, stats().capacity);
    return {};
}

int Simulation::upgradeCost(int x, int z) const
{
    const auto* b = at(x, z);
    if (!b || b->level >= 3 || isRoad(b->type)) return 0;
    return levelCost(BUILDINGS.find(b->type)->second, b->level);
}

std::string Simulation::canUpgrade(int x, int z) const
{
    if (status == "lost") return gameOver();
    const auto* b = at(x, z);
    if (!b) return "Hãy chọn một công trình.";
    if (isRoad(b->type)) return "Đường và cầu không có cấp nâng cấp.";
    if (b->level >= 3) return "Công trình đã đạt cấp tối đa.";
    const int cost = upgradeCost(x, z);
    return money < cost ? moneyRequired(cost) : std::string{};
}

std::string Simulation::upgrade(int x, int z)
{
    const auto reason = canUpgrade(x, z);
    if (!reason.empty()) return reason;
    money -= upgradeCost(x, z);
    ++buildings[occupied.find({x, z})->second].level;
    return {};
}

std::string Simulation::setTax(int value)
{
    if (status == "lost") return gameOver();
    if (value < 5 || value > 25) return "Thuế suất phải nằm trong khoảng 5–25%.";
    tax = value;
    return {};
}

int Simulation::researchCost() const
{
    return tech >= 3 ? 0 : 4500 + tech * 3500;
}

int Simulation::researchPointsCost() const
{
    return tech >= 3 ? 0 : 20 + tech * 20;
}

std::string Simulation::canResearch() const
{
    if (status == "lost") return gameOver();
    if (tech >= 3) return "Đã đạt công nghệ tối đa.";
    if (count("lab") == 0) return "Cần xây viện nghiên cứu.";
    if (researchPoints < researchPointsCost())
        return "Cần " + std::to_string(researchPointsCost()) + " điểm nghiên cứu.";
    if (money < researchCost()) return moneyRequired(researchCost());
    return {};
}

std::string Simulation::research()
{
    const auto reason = canResearch();
    if (!reason.empty()) return reason;
    researchPoints -= researchPointsCost();
    money -= researchCost();
    ++tech;
    const std::string reward = tech == 1 ? " Mở khóa xe tăng và UAV." :
        (tech == 2 ? " Mở khóa tiêm kích." : " Hoàn thành chương trình hiện đại hóa.");
    report("Công nghệ cấp " + std::to_string(tech) + " nâng sức mạnh cơ bản thêm "
        + std::to_string(tech * 15) + "%." + reward, "success");
    return {};
}

int Simulation::recruitCost(const std::string& id) const
{
    const auto def = UNITS.find(id);
    if (def == UNITS.end()) return 0;
    const bool contract = chronicle.choices[2] == 2 && (id == "armor" || id == "tank");
    return def->second.cost * (contract ? 85 : 100) / 100;
}

std::string Simulation::canRecruit(const std::string& id) const
{
    if (status == "lost") return gameOver();
    const auto found = UNITS.find(id);
    if (found == UNITS.end()) return "Đơn vị không hợp lệ.";
    const auto& def = found->second;
    if (!count(def.requiredBuilding))
        return "Cần xây công trình " + BUILDINGS.find(def.requiredBuilding)->second.name + ".";
    if (tech < def.tech) return "Cần công nghệ cấp " + std::to_string(def.tech) + ".";
    if (amount(army, id) >= MaxUnits) return "Đã đạt giới hạn đơn vị.";
    if (money < recruitCost(id)) return moneyRequired(recruitCost(id));
    return {};
}

std::string Simulation::recruit(const std::string& id)
{
    const auto reason = canRecruit(id);
    if (!reason.empty()) return reason;
    money -= recruitCost(id);
    ++army[id];
    return {};
}

std::string Simulation::canDeclareIndependence() const
{
    if (status == "lost") return gameOver();
    if (independent) return "Thị trấn đã tuyên bố độc lập.";
    const Stats s = stats();
    if (population < IndependencePopulation) return "Cần ít nhất 1.500 cư dân.";
    if (s.happiness < IndependenceHappiness) return "Cần mức hài lòng từ 60%.";
    if (s.strength < IndependenceStrength) return "Cần ít nhất 100 điểm sức mạnh.";
    return {};
}

std::string Simulation::declareIndependence()
{
    const auto reason = canDeclareIndependence();
    if (!reason.empty()) return reason;
    independent = true;
    invasion = Invasion{"Quốc Mẫu", 125, 4};
    report("Tuyên ngôn độc lập đã được công bố. Quân Quốc Mẫu sẽ tiến công sau 4 tháng với sức mạnh 125.", "warning");
    return {};
}

void Simulation::sufferLosses(int enemyStrength)
{
    // Lose roughly one fifth of the opposing force's strength, using whole units.
    int remaining = enemyStrength / 5;
    for (const auto* id : {"infantry", "armor", "uav", "tank", "fighter"})
    {
        if (remaining <= 0) break;
        const int power = UNITS.find(id)->second.power * (100 + 15 * tech) / 100;
        const int losses = std::min<int>(army[id], (remaining + power - 1) / power);
        army[id] -= losses;
        remaining -= losses * power;
    }
}

void Simulation::resolveInvasion()
{
    const auto defenders = stats();
    const int before = defenders.strength;
    const int enemy = invasion->strength;
    invasion.reset();
    const bool held = before + defenders.homeGuard >= enemy;
    sufferLosses(held ? enemy : before * 2);
    const std::string losses = " Tổn thất " + std::to_string(before - stats().strength) + " điểm sức mạnh.";
    if (held)
    {
        report("Đã đẩy lùi Quốc Mẫu. Nền độc lập được giữ vững." + losses, "success");
    }
    else
    {
        independent = false;
        report("Thất thủ. Quốc Mẫu tái lập mức cống nạp 18%. Hãy củng cố lực lượng và thử lại." + losses, "danger");
    }
}

std::string Simulation::canAttack(const std::string& id) const
{
    if (status == "lost") return gameOver();
    if (!independent) return "Cần giành độc lập trước khi mở chiến dịch.";
    if (invasion) return "Hãy bảo vệ thị trấn trước cuộc phản công của Quốc Mẫu.";
    const auto found = std::find_if(regions.begin(), regions.end(),
        [&id](const Region& r) { return r.id == id; });
    if (found == regions.end()) return "Không tìm thấy lãnh thổ.";
    if (found->conquered) return "Đã kiểm soát lãnh thổ này.";
    if (accord.regionId == id) return "Phải rút khỏi hiệp ước trước khi tiến công vùng này.";
    if (tech < found->tech) return "Cần công nghệ cấp " + std::to_string(found->tech) + ".";
    if (stats().strength < found->strength)
        return "Cần ít nhất " + std::to_string(found->strength) + " điểm sức mạnh.";
    return {};
}

std::string Simulation::attack(const std::string& id)
{
    const auto reason = canAttack(id);
    if (!reason.empty()) return reason;
    integrateRegion(id, false);
    return {};
}

void Simulation::integrateRegion(const std::string& id, bool peaceful)
{
    auto target = std::find_if(regions.begin(), regions.end(), [&id](const Region& r){return r.id==id;});
    if (target == regions.end() || target->conquered) return;
    const int before = stats().strength;
    if (!peaceful) sufferLosses(target->strength);
    target->conquered = true;
    target->allied = peaceful;
    const std::string note = peaceful ? target->name + " tự nguyện gia nhập liên bang." :
        "Đã kiểm soát " + target->name + ". Tổn thất " + std::to_string(before - stats().strength) + " quân lực.";
    report(note + " Thu thêm " + std::to_string(regionYield(*target, peaceful, stats())) + " mỗi tháng.", "success");
    if (std::all_of(regions.begin(), regions.end(), [](const Region& r) { return r.conquered; }))
    {
        status = "won";
        report("Ba vùng đã thống nhất. Mở Biên niên sử để hoàn thành hiến chương liên bang.", "success");
    }
}

void Simulation::report(const std::string& text, const std::string& type)
{
    events.insert(events.begin(), Event{month, text, type});
    if (events.size() > EventLimit) events.resize(EventLimit);
}

void Simulation::tick()
{
    if (status == "lost" || month >= MaxMonth) return;
    const Stats s = stats();
    ++month;
    money = std::clamp(money + s.balance, -MaxMoney, MaxMoney);
    researchPoints = std::min<int>(MaxMoney, researchPoints + s.researchRate);
    const int oldPopulation = population;
    if (s.happiness >= 45 && s.supply >= 0.50)
    {
        const double rate = (s.happiness - 40) / 100.0 * s.supply;
        const int arrivals = 1 + static_cast<int>((10 + s.capacity * 0.12) * rate);
        population = std::min<int>(s.capacity, population + arrivals);
    }
    else if (s.happiness < 40 || s.supply < 0.25)
    {
        population -= std::min<int>(population, 1 + population / 25);
    }
    if (oldPopulation < IndependencePopulation && population >= IndependencePopulation)
        report("Thị trấn đã có 1.500 dân. Hãy chuẩn bị lực lượng giành độc lập.", "success");
    if (oldPopulation < 2500 && population >= 2500)
        report("Dân số đạt 2.500 người. Đô thị đã bước sang giai đoạn phát triển mới.", "success");
    if (invasion)
    {
        if (--invasion->months == 0) resolveInvasion();
        else if (invasion->months == 3)
            report("Đài Vĩnh An phát đi bản tin độc lập đầu tiên. Bà Sáu dành chuyến phà cuối ngày để chở thuốc qua sông.");
        else if (invasion->months == 2)
            report("Đoàn thuyền Quốc Mẫu đã xuống cửa sông. Bình xin kiểm lại quân số tại bến trước khi nước lên.", "warning");
        else
        {
            const int shortfall = invasion->strength - s.strength - s.homeGuard;
            if (shortfall>0) report("Còn một tháng trước trận giữ bến. Thiếu " + std::to_string(shortfall)
                + " quân lực. Hãy tuyển thêm quân hoặc huy động tự vệ.", "danger");
            else report("Còn một tháng trước trận giữ bến. Đội hình đã đủ sức bảo vệ Vĩnh An.", "success");
        }
    }
    AdvanceTreaty(*this);
    if (money < 0 && status != "won")
    {
        ++debtMonths;
        if (debtMonths == 1 || debtMonths == 4)
            report("Ngân sách âm. Còn " + std::to_string(6 - debtMonths) + " tháng để tránh phá sản.", "warning");
        if (debtMonths >= 6)
        {
            status = "lost";
            report("Ngân sách âm 6 tháng liên tiếp. Chính quyền phải từ chức.", "danger");
        }
    }
    else
    {
        if (debtMonths > 0) report("Ngân sách đã thoát nợ.", "success");
        debtMonths = 0;
    }
}

Objective Simulation::objective() const
{
    const Stats s = stats();
    if (status == "lost") return {"Thị trấn phá sản", "Tải bản lưu hoặc bắt đầu một nhiệm kỳ mới.", 0, 1};
    if (status == "won") return {"Thống nhất toàn vùng", nextChapter()==ChapterCount ?
        "Tiếp tục xây dựng một liên bang phồn thịnh." : "Nhấn J để hoàn thành các quyết định và ký hiến chương.", 3, 3};
    if (invasion)
        return {"Giữ bến · " + std::to_string(invasion->months) + " tháng", "Quốc Mẫu tiến công sau " + std::to_string(invasion->months)
            + " tháng. Cần 125 điểm sức mạnh.", std::min<int>(s.strength + s.homeGuard, invasion->strength), invasion->strength};
    if (money < 0)
        return {"Cứu ngân sách", "Tăng thuế hoặc tháo dỡ công trình tốn kém để trả nợ.", 0, 1};
    if (!accord.regionId.empty())
    {
        const auto offer = DescribeTreaty(*this, accord.regionId);
        return {offer.title, offer.obstacle.empty() ? "Duy trì cam kết để hoàn thành hiệp ước." : offer.obstacle,
            accord.progress, offer.months};
    }
    if (s.capacity == 0) return {"Đón cư dân đầu tiên", "Xây khu dân cư cách đường tối đa hai ô.", 0, 1};
    if (s.power < s.powerDemand)
        return {"Bảo đảm nguồn điện", "Xây hoặc nâng cấp nhà máy điện.", s.power, s.powerDemand};
    if (s.water < s.waterDemand)
        return {"Cấp nước sạch", "Xây hoặc nâng cấp trạm cấp nước.", s.water, s.waterDemand};
    if (!independent)
    {
        if (s.happiness < IndependenceHappiness)
        {
            const std::string tip = s.unemployment > 20 ? "Mở cửa hàng, nhà máy hoặc nông trại để tạo việc làm." :
                (s.food < s.foodDemand ? "Mở rộng nông trại để cung cấp thực phẩm." :
                    "Giảm thuế, xây thêm công viên, phòng khám và trường học.");
            return {"Cải thiện đời sống", tip, s.happiness, IndependenceHappiness};
        }
        if (population < IndependencePopulation)
            return {"Đạt 1.500 cư dân", s.capacity < IndependencePopulation ?
                "Xây thêm hoặc nâng cấp khu dân cư." : "Duy trì đủ việc làm, điện và nước để thu hút người dân.",
                population, IndependencePopulation};
        if (s.strength < IndependenceStrength)
            return {"Chuẩn bị kháng chiến", count("barracks") == 0 ?
                "Xây doanh trại và huấn luyện bộ binh." : "Tuyển quân hoặc nghiên cứu công nghệ quốc phòng.",
                s.strength, IndependenceStrength};
        return {"Tuyên bố độc lập", "Quốc Mẫu sẽ phản công sau 4 tháng với sức mạnh 125.", 0, 1};
    }
    for (const auto& r : regions)
    {
        if (r.conquered) continue;
        const auto offer = DescribeTreaty(*this, r.id);
        if (offer.obstacle.empty() && s.strength < r.strength)
            return {"Mở đàm phán", "Có thể ký hiệp ước với " + r.name + " hoặc tiếp tục tăng quân lực.", 1, 1};
        if (tech < r.tech)
        {
            if (count("lab") == 0) return {"Phát triển công nghệ", "Xây viện nghiên cứu để mở thêm hiệp ước và nâng cấp quân đội.", 0, 1};
            return {"Nghiên cứu cấp " + std::to_string(tech + 1), "Đầu tư công nghệ để tiến vào " + r.name + ".",
                std::min<int>(researchPoints, researchPointsCost()), researchPointsCost()};
        }
        return {"Chiến dịch " + r.name, s.strength < r.strength ?
            "Xem điều kiện hiệp ước hoặc tăng quân lực để mở chiến dịch." : "Chọn tiến công hoặc đàm phán trong mục Độc lập & liên bang.",
            std::min<int>(s.strength, r.strength), r.strength};
    }
    return {"Xây dựng đất nước", "Phát triển kinh tế và chăm lo đời sống cư dân.", 1, 1};
}

std::string Simulation::save() const
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "TMQCITY 2\n" << month << ' ' << money << ' ' << population << ' ' << tax << ' '
        << tech << ' ' << researchPoints << ' ' << independent << ' ' << debtMonths << ' '
        << status << ' ' << (invasion ? invasion->months : 0) << '\n';
    for (const auto& kv : UNITS) out << kv.first << ' ' << amount(army, kv.first) << '\n';
    for (const auto& r : regions) out << r.id << ' ' << r.conquered << '\n';
    out << buildings.size() << '\n';
    for (const auto& b : buildings) out << b.x << ' ' << b.z << ' ' << b.type << ' ' << b.level << '\n';
    out << events.size() << '\n';
    for (const auto& e : events) out << e.month << ' ' << e.type << ' ' << std::quoted(e.text) << '\n';
    out << "CHRONICLE\n";
    for (int i=0; i<ChapterCount; ++i) out << chronicle.choices[i] << ' ' << chronicle.dates[i] << '\n';
    out << "ACCORD " << (accord.regionId.empty() ? "-" : accord.regionId) << ' ' << accord.progress << '\n';
    out << "ALLIES";
    for (const auto& r : regions) out << ' ' << r.allied;
    out << "\nEND\n";
    return out.str();
}

bool Simulation::load(const std::string& data)
{
    if (data.empty() || data.size() > 8 * 1024 * 1024 || data.find('\0') != std::string::npos) return false;
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    std::string token;
    int version = 0, months = 0;
    if (!(in >> token >> version) || token != "TMQCITY" || (version != 1 && version != 2)) return false;
    Simulation next(terrain);
    if (!(in >> next.month >> next.money >> next.population >> next.tax >> next.tech
          >> next.researchPoints >> next.independent >> next.debtMonths >> next.status >> months)) return false;
    if (next.month < 0 || next.month > MaxMonth || next.money < -MaxMoney || next.money > MaxMoney
        || next.population < 0 || next.population > MaxTiles * 3 * (ResidentsPerLevel + 10) || next.tax < 5 || next.tax > 25 || next.tech < 0 || next.tech > 3
        || next.researchPoints < 0 || next.researchPoints > MaxMoney || next.debtMonths < 0
        || next.debtMonths > 6 || months < 0 || months > 4 || (months && !next.independent)) return false;
    if (next.status != "playing" && next.status != "won" && next.status != "lost") return false;
    if ((next.debtMonths == 6) != (next.status == "lost")) return false;
    if (months) next.invasion = Invasion{"Quốc Mẫu", 125, months};
    for (auto& kv : next.army)
    {
        if (!(in >> token >> kv.second) || token != kv.first || kv.second < 0 || kv.second > MaxUnits)
            return false;
    }
    bool allControlled = true;
    for (auto& r : next.regions)
    {
        if (!(in >> token >> r.conquered) || token != r.id) return false;
        if (r.conquered && (!next.independent || months || next.tech < r.tech)) return false;
        if (!r.conquered) allControlled = false;
    }
    if ((next.status == "won") != allControlled) return false;
    int total = 0;
    if (!(in >> total) || total < 0 || total > MaxTiles) return false;
    bool hasHall = false;
    for (int i = 0; i < total; ++i)
    {
        Building b;
        if (!(in >> b.x >> b.z >> b.type >> b.level)) return false;
        if (!boundedPosition(b.x, b.z) || next.at(b.x, b.z) || BUILDINGS.find(b.type) == BUILDINGS.end()
            || b.level < 1 || b.level > (isRoad(b.type) ? 1 : 3)) return false;
        if (b.type == "hall" && hasHall) return false;
        if (b.type == "hall") hasHall = true;
        next.occupied[{b.x, b.z}] = next.buildings.size();
        next.buildings.push_back(std::move(b));
    }
    if (!(in >> total) || total < 0 || total > EventLimit) return false;
    for (int i = 0; i < total; ++i)
    {
        Event e;
        if (!(in >> e.month >> e.type >> std::quoted(e.text)) || e.month < 0 || e.month > next.month
            || e.text.empty() || e.text.size() > 2048) return false;
        if (e.type != "info" && e.type != "success" && e.type != "danger" && e.type != "warning") return false;
        next.events.push_back(std::move(e));
    }
    if (version == 2)
    {
        if (!(in >> token) || token != "CHRONICLE") return false;
        int lastDate = -1;
        bool gap = false;
        for (int i=0; i<ChapterCount; ++i)
        {
            auto& decision = next.chronicle.choices[i];
            auto& date = next.chronicle.dates[i];
            if (!(in >> decision >> date) || decision < 0 || decision > 2) return false;
            if (decision==0)
            {
                if (date!=-1) return false;
                gap = true;
            }
            else
            {
                if (gap || date<0 || date<lastDate || date>next.month) return false;
                lastDate = date;
            }
        }
        const auto& votes = next.chronicle.choices;
        // A failed resistance can leave the third vote in a tributary town.
        if (votes[3] && (!next.independent || next.invasion)) return false;
        if (votes[4] && std::none_of(next.regions.begin(),next.regions.end(),[](const Region& r){return r.conquered;})) return false;
        if (votes[5] && next.status!="won") return false;
        if (next.population > next.stats().capacity) return false;
        if (!(in >> token >> next.accord.regionId >> next.accord.progress) || token!="ACCORD") return false;
        if (next.accord.regionId=="-")
        {
            if (next.accord.progress!=0) return false;
            next.accord.regionId.clear();
        }
        else
        {
            const auto it = std::find_if(next.regions.begin(),next.regions.end(),
                [&next](const Region& r){return r.id==next.accord.regionId;});
            if (it==next.regions.end() || it->conquered || !next.independent || next.invasion || next.tech<it->tech) return false;
            const int duration = DescribeTreaty(next,it->id).months;
            if (next.accord.progress<0 || next.accord.progress>=duration || next.accord.progress>next.month) return false;
        }
        if (!(in >> token) || token!="ALLIES") return false;
        for (auto& r : next.regions) if (!(in >> r.allied) || (r.allied && !r.conquered)) return false;
    }
    else if (next.population > next.stats().capacity) return false;
    if (!(in >> token) || token != "END") return false;
    in >> std::ws;
    if (!in.eof()) return false;
    *this = std::move(next);
    return true;
}
}
