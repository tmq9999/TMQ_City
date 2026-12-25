#include "Accords.h"
#include "CitySim.h"

#include <algorithm>

namespace TMQ
{
namespace accord_detail
{
struct Proposal
{
    const char* id;
    const char* title;
    const char* story;
    const char* requirements;
    const char* milestone;
    int fee, months;
};

constexpr Proposal Offers[] = {
    {"dongkhe", "Kho thóc chung",
     "Trưởng thôn Lành gửi nắm thóc lép. Bà xin mở kho chung để Đông Khê qua mùa giáp hạt.",
     "Dư ít nhất 150 thực phẩm · Hài lòng ≥70%",
     "Đông Khê đã mở kho. Bà Lành dành riêng một gian giữ thóc giống cho vụ tới.",
     7500, 3},
    {"lamson", "Bến cảng tự do",
     "Bác Tín treo đèn ở bến cũ. Bác sẽ gọi đoàn tàu về nếu thợ có việc và thuế vừa sức.",
     "CN 1 · 1.000+ việc làm · Đủ điện, nước · Thuế ≤12%",
     "Tàu đầu tiên về bến Lam Sơn. Bác Tín gửi danh sách thợ cảng muốn cùng góp vốn.",
     15000, 4},
    {"vanhai", "Học viện liên bang",
     "Viện trưởng An mang bản vẽ trường y. Bà muốn đào tạo lứa bác sĩ đầu tiên của liên bang.",
     "CN 2 · 2.000+ dân · Hài lòng ≥80% · Nghiên cứu ≥20/tháng",
     "Vân Hải gửi giáo trình. Viện trưởng An đề nghị mở lớp đầu tiên cho sinh viên cả hai bên.",
     30000, 6}
};

const Proposal* findProposal(const std::string& id)
{
    for (const auto& proposal : Offers)
        if (id == proposal.id) return &proposal;
    return nullptr;
}

std::string obstacle(const Simulation& city, const Region& region, int fee)
{
    if (city.status == "lost") return "Thị trấn đã phá sản.";
    if (region.conquered) return "Vùng này đã gia nhập liên bang.";
    if (!city.independent) return "Cần giành độc lập trước khi đàm phán.";
    if (city.invasion) return "Hãy đẩy lùi quân Quốc Mẫu trước.";
    const bool active = city.accord.regionId == region.id;
    if (!active && !city.accord.regionId.empty()) return "Đang đàm phán với vùng khác.";
    if (city.tech < region.tech) return "Cần công nghệ cấp " + std::to_string(region.tech) + ".";
    if (!active && city.money < fee)
        return "Còn thiếu " + std::to_string(fee - city.money) + " tiền ký kết.";

    const Stats s = city.stats();
    if (region.id == "dongkhe")
    {
        const int surplus = s.food - s.foodDemand;
        if (surplus < 150) return "Cần thêm " + std::to_string(150 - surplus) + " thực phẩm.";
        if (s.happiness < 70) return "Cần mức hài lòng từ 70%.";
    }
    else if (region.id == "lamson")
    {
        if (s.jobs < 1000) return "Cần thêm " + std::to_string(1000 - s.jobs) + " việc làm.";
        if (s.power < s.powerDemand) return "Cần cấp đủ điện cho thành phố.";
        if (s.water < s.waterDemand) return "Cần cấp đủ nước cho thành phố.";
        if (s.taxRate > 12) return "Hãy hạ thuế xuống 12% hoặc thấp hơn.";
    }
    else if (region.id == "vanhai")
    {
        if (s.population < 2000) return "Cần thêm " + std::to_string(2000 - s.population) + " cư dân.";
        if (s.happiness < 80) return "Cần mức hài lòng từ 80%.";
        if (s.researchRate < 20) return "Cần đạt 20 điểm nghiên cứu mỗi tháng.";
    }
    return {};
}
}

TreatyOffer DescribeTreaty(const Simulation& city, const std::string& id)
{
    const auto* proposal = accord_detail::findProposal(id);
    const auto region = std::find_if(city.regions.begin(), city.regions.end(),
        [&id](const Region& r) { return r.id == id; });
    if (!proposal || region == city.regions.end())
        return {"", "", "", "Không tìm thấy đối tác.", 0, 0};
    const int fee = city.chronicle.choices[3] == 1 ? proposal->fee * 3 / 4 : proposal->fee;
    return {proposal->title, proposal->story, proposal->requirements,
            accord_detail::obstacle(city, *region, fee), fee, proposal->months};
}

std::string BeginTreaty(Simulation& city, const std::string& id)
{
    if (!id.empty() && city.accord.regionId == id) return "Đang đàm phán với vùng này.";
    const auto offer = DescribeTreaty(city, id);
    if (!offer.obstacle.empty()) return offer.obstacle;
    city.money -= offer.fee;
    city.accord = {id, 0};
    city.report("Đã chi " + std::to_string(offer.fee) + " cho “" + offer.title
        + "”. Cần giữ cam kết trong " + std::to_string(offer.months) + " tháng.");
    return {};
}

std::string WithdrawTreaty(Simulation& city)
{
    if (city.status == "lost") return "Thị trấn đã phá sản.";
    if (city.accord.regionId.empty()) return "Chưa có đàm phán để rút.";
    const auto* proposal = accord_detail::findProposal(city.accord.regionId);
    if (!proposal) return "Không tìm thấy đối tác.";
    city.accord = {};
    city.report(std::string("Đã rút khỏi “") + proposal->title
        + "”. Tiến độ bị hủy, phí ký kết không được hoàn lại.", "warning");
    return {};
}

void AdvanceTreaty(Simulation& city)
{
    if (city.accord.regionId.empty()) return;
    const auto* proposal = accord_detail::findProposal(city.accord.regionId);
    if (!proposal || !DescribeTreaty(city, city.accord.regionId).obstacle.empty()) return;

    // Count qualifying months only. The midpoint story is emitted once even
    // if the economy stalls for several months immediately after the event.
    ++city.accord.progress;
    if (city.accord.progress == (proposal->months + 1) / 2)
        city.report(proposal->milestone);
    if (city.accord.progress < proposal->months) return;
    const std::string id = city.accord.regionId;
    city.accord = {};
    city.integrateRegion(id, true);
}
}
