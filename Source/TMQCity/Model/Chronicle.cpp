#include "Chronicle.h"
#include "CitySim.h"

#include <algorithm>

namespace TMQ
{
namespace
{
int members(const Simulation& city, bool alliesOnly)
{
    int n = 0;
    for (const auto& region : city.regions)
        if (region.conquered && (!alliesOnly || region.allied)) ++n;
    return n;
}
}

Chapter ReadChapter(const Simulation& city, int chapter)
{
    const auto& vote = city.chronicle.choices;
    Chapter p;
    switch (chapter)
    {
    case 0:
        p.title = "Chuyến phà cuối";
        p.voice = "Bà Sáu Liên   /   Chủ bến phà";
        p.narrative = "“Đêm qua, tôi chở bảy đứa nhỏ qua sông. Đứa nào cũng cầm một tờ giấy xin khất tiền vé.” "
            "Quốc Mẫu vừa lấy 18% tiền thuế. Sáng nay, một thương hội ngỏ ý mua quyền thu phí bến phà.";
        p.options[0] = {"Mở phà miễn phí", "+5 điểm hài lòng  ·  Chi 100 mỗi tháng",
            "Bà Sáu xé cuống vé cuối cùng. Từ ngày mai, học trò hai bờ cùng đến lớp trên một chuyến phà.", 2600};
        p.options[1] = {"Nhượng quyền thu phí", "+260 mỗi tháng  ·  Giảm 2 điểm hài lòng",
            "Thương hội trả tiền thuê bến. Bà Sáu cất bảy tờ giấy khất nợ vào ngăn kéo dưới tay lái.", 0};
        break;
    case 1:
        p.title = "Tiếng còi tan ca";
        p.voice = "Trần Minh Kha   /   Kỹ sư điện";
        p.narrative = vote[0]==1 ?
            "“Phà miễn phí đưa cả thợ máy từ bờ đông sang đây.” Kha trải sơ đồ đường điện lên bàn. "
            "Nhà máy muốn mở ca tối. Cô giáo Mai cũng xin thắp đèn lớp học nghề ngay trong sân trường." :
            "Kha mang đến một bó vé phà. “Thợ bên kia sông muốn làm thêm để bù tiền vé.” "
            "Nhà máy xin mở ca tối. Cô giáo Mai lại muốn dùng điện cho lớp học nghề ngay trong sân trường.";
        p.options[0] = {"Mở lớp học nghề", "Có trường và đủ điện nước thì +6 nghiên cứu/tháng, +2 hài lòng",
            "Buổi học đầu tiên kết thúc muộn. Kha ở lại dạy người thợ trẻ nhất đọc bản vẽ máy phát điện.", 1800};
        p.options[1] = {"Cho phép tăng ca", "Mỗi cấp nhà máy thêm 25 việc làm và dùng thêm 6 điện",
            "Tiếng còi thứ ba vang lên bên bờ sông. Những căn nhà trọ đầu tiên bắt đầu sáng đèn tới khuya.", 0};
        break;
    case 2:
        p.title = "Bốn tháng giữ bến";
        p.voice = "Lê An Bình   /   Đội trưởng tuần sông";
        p.narrative = city.invasion ?
            "Bức điện từ Quốc Mẫu chỉ có một dòng. “Hạ cờ hoặc đón đoàn quân viễn chinh.” "
            "Trên bến, Bình đặt hai cuốn sổ xuống bàn. Một cuốn ghi tên người tình nguyện, cuốn kia là báo giá của xưởng xe." :
            "Ngày Vĩnh An tuyên bố độc lập, Bình mang đến hai cuốn sổ. Một cuốn ghi tên người tình nguyện, "
            "cuốn kia là báo giá của xưởng xe. Hôm nay hội đồng mới có dịp quyết định cách bảo vệ bến sông lâu dài.";
        p.options[0] = {"Lập đội tự vệ", "+25 lực khi chống Quốc Mẫu  ·  Chi 165/tháng trong kháng chiến",
            "Bà Sáu nhận phiên trực đầu tiên. Lực lượng tự vệ giữ bến, quân chính quy được điều sang các tuyến khác.", 0};
        p.options[1] = {"Đặt hàng xưởng xe", "Giảm 15% giá tuyển xe bọc thép và xe tăng",
            "Kha đóng dấu lên hợp đồng. Xưởng xe nhận đơn hàng đầu tiên từ chính thị trấn của mình.", 3600};
        break;
    case 3:
        p.title = "Ba lá thư ngỏ";
        p.voice = "Nguyễn Thanh Mai   /   Đại biểu hội đồng";
        p.narrative = vote[2]==1 ?
            "Đội tự vệ kéo hồi còi báo yên. Đông Khê cần thóc, Lam Sơn cần việc làm, Vân Hải cần trường y. "
            "“Họ đang nhìn cách ta đối xử với người dân hai bờ,” Mai nói. “Ta sẽ đem gì đến bàn đàm phán?”" :
            "Chiếc xe cuối cùng rời bến, mang theo ba bức thư. Đông Khê cần thóc, Lam Sơn cần việc làm, Vân Hải cần trường y. "
            "Mai đề nghị lập phái đoàn. Bình muốn dành số tiền ấy cho những người vẫn còn ở lại biên giới.";
        p.options[0] = {"Cử phái đoàn thường trú", "Giảm 25% phí ký các hiệp ước mới",
            "Mai lên đường cùng một hòm đầy sổ sách. Trên nắp hòm, bà Sáu vẽ hai bờ sông nối bằng một nét mực.", 4500};
        p.options[1] = {"Dùng chung kho hậu cần", "Giảm 15% chi phí duy trì quân đội mỗi tháng",
            "Các đơn vị dùng chung kho ở chân cầu. Số tiền tiết kiệm được ghi vào báo cáo ngân sách hằng tháng.", 0};
        break;
    case 4:
        p.title = "Ai giữ chìa khóa?";
        p.voice = "Hội đồng liên vùng   /   Phiên họp đầu tiên";
        p.narrative = members(city,true)>0 ?
            "Đại biểu vùng bạn đặt chìa khóa kho bạc lên bàn. “Chúng tôi đã ký vì muốn cùng sống trên dòng sông này. "
            "Khi thuế được chuyển về Vĩnh An, con em chúng tôi còn phần nào?”" :
            "Ngoài cổng tòa thị chính, một đoàn người từ vùng vừa tiếp quản xin gặp thị trưởng. "
            "“Nếu mọi đồng thuế đều chảy về đây, ai sẽ dựng lại những mái trường ở quê tôi?”";
        p.options[0] = {"Lập quỹ địa phương", "Giữ lại 15% nguồn thu tại mỗi vùng  ·  +3 hài lòng mỗi vùng",
            "Bản dự toán đầu tiên có chữ ký từ cả hai phía. Những người thợ của bến phà nhận việc sửa trường.", 0};
        p.options[1] = {"Mở tuyến liên vận", "+12% thu vùng khi đủ thực phẩm, điện và nước",
            "Tàu chở gạo nhổ neo lúc rạng đông. Mỗi chuyến còn mang theo thư của những gia đình sống dọc sông.", 5200};
        break;
    case 5:
        p.title = "Ngày khắc tên sông";
        p.voice = "Bà Sáu Liên   /   Lễ lập liên bang";
        p.narrative = "Bà Sáu mang tới bảy tờ giấy cũ. Những đứa trẻ từng xin khất tiền phà nay ngồi hàng ghế đầu. "
            "“Cầu đã nối hai bờ. Khi người ta hỏi liên bang này được dựng lên vì điều gì, ông sẽ trả lời sao?”";
        p.options[0] = {"Hiến chương an cư", "Mỗi cấp nhà ở đón thêm 10 người  ·  Chi 400 mỗi tháng",
            "Bảy tờ giấy được lồng kính bên cửa phòng tiếp dân. Căn hộ đầu tiên trao cho một gia đình làm nghề chở đò.", 6500};
        p.options[1] = {"Hiến chương tự do buôn bán", "+120 mỗi cấp thương mại/tháng khi đủ điện nước, tối đa 12 cấp",
            "Bến phà cũ thành chợ nổi. Cứ đến ngày lập liên bang, bà Sáu lại cho học trò đi một chuyến miễn phí.", 0};
        break;
    default: break;
    }
    return p;
}

int Simulation::nextChapter() const
{
    for (int i=0;i<ChapterCount;++i) if (!chronicle.choices[i]) return i;
    return ChapterCount;
}

std::string Simulation::chapterLock(int chapter) const
{
    if (chapter<0 || chapter>=ChapterCount) return "Chương không hợp lệ.";
    if (status=="lost") return "Chính quyền đã từ chức.";
    if (chronicle.choices[chapter]) return "Quyết định đã được ghi vào biên niên sử.";
    if (chapter!=nextChapter()) return "Hãy quyết định ở chương trước.";
    if (chapter==1 && !independent)
    {
        if (population<1000) return "Đón đủ 1.000 cư dân để mở phiên họp kế tiếp.";
        if (stats().supply<1.) return "Cung cấp đủ điện và nước cho cả thị trấn.";
    }
    if (chapter==2 && !independent) return "Tuyên bố độc lập để mở chương này.";
    if (chapter==3 && (!independent||invasion)) return "Giữ vững độc lập trước cuộc phản công của Quốc Mẫu.";
    if (chapter==4 && !members(*this,false)) return "Kết nạp một vùng bằng hiệp ước hoặc chiến dịch.";
    if (chapter==5 && status!="won") return "Hợp nhất cả ba vùng để soạn hiến chương.";
    return {};
}

std::string Simulation::decide(int chapter, int option)
{
    const auto reason=chapterLock(chapter);
    if (!reason.empty()) return reason;
    if (option<1||option>2) return "Phương án không hợp lệ.";
    const auto page=ReadChapter(*this,chapter);
    const auto& decision=page.options[option-1];
    if (decision.cost>0 && money<decision.cost) return "Ngân khố chưa đủ để thực hiện phương án này.";
    money-=decision.cost;
    chronicle.choices[chapter]=option;
    chronicle.dates[chapter]=month;
    report(page.title+" · "+decision.title+". "+decision.response,"success");
    if (chapter==ChapterCount-1) report(EndingTitle(*this)+". "+EndingText(*this),"success");
    return {};
}

std::string EndingTitle(const Simulation& city)
{
    const int allies=members(city,true);
    return allies==3 ? "Liên bang những lời hứa" : allies==0 ? "Một cờ trên ba miền" : "Hai ngả về chung một bến";
}

std::string EndingText(const Simulation& city)
{
    const int allies=members(city,true);
    std::string text=allies==3 ? "Cả ba vùng tự nguyện ký tên. Ngày thành lập liên bang, ba đoàn thuyền cùng cập bến Vĩnh An." :
        allies==0 ? "Ba chiến dịch đã kết thúc. Trên quảng trường, những gia đình ở cả ba vùng đợi đọc danh sách người trở về." :
        "Có vùng đến bằng hiệp ước, có vùng sau chiến dịch. Trong phiên họp đầu tiên, mỗi vùng được trao một lá phiếu.";
    return text+(city.chronicle.choices[5]==1 ? " Công trường xây nhà ven sông mở cửa vào sáng hôm sau." :
        " Tiếng rao của chợ nổi vang xa đến tận chân cầu.");
}
}

