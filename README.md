# TMQ City • Vĩnh An

Đây là bản chơi thử một người trên Windows, phát triển bằng C++ cho Unreal Engine 5.9. Thành phố, công trình, cầu, phương tiện và địa hình được tạo từ mã nguồn của dự án.

## Lấy dự án từ GitHub

Cài Git LFS và chạy `git lfs install` trước khi clone. Nếu đã clone mà thiếu tài nguyên, chạy `git lfs pull` tại thư mục dự án để tải các tệp Unreal, ảnh và video. Thư mục `Saved` chứa bản lưu riêng trên từng máy.

Unreal tự tạo mã bảo mật Android File Server cho từng máy. Khi commit `Config/DefaultEngine.ini`, giữ giá trị `SecurityToken=[AUTO]` trong Git để tránh chia sẻ mã cá nhân.

## Mở game

Bấm đúp **Choi-TMQ-City.cmd**. Trình chạy tìm Unreal Engine, biên dịch phần thay đổi nếu cần và mở game trong cửa sổ. Đóng cửa sổ game trước khi biên dịch lại. Lần đầu máy có thể cần vài phút để biên dịch shader.

Để sửa dự án, mở PowerShell trong thư mục này và chạy `.\Choi-TMQ-City.cmd -Editor`. Trong Editor, nhấn **Play**. Cảnh được tạo khi bắt đầu chơi nên trước đó bản đồ Entry sẽ trống. Chế độ **Selected Viewport** có thể dùng phím Esc để kết thúc Play. Có thể bấm nút ba gạch để mở trình đơn trong game.

## Xem thành phố

Nhấn **K** để xem [Bến đêm Vĩnh An](Preview/Vinh-An-Ben-Dem.mp4) từ bên kia sông. Du thuyền đi qua bến, xe chạy hai chiều và đèn cao ốc chuyển từ [sóng ánh sáng](Preview/Ben-cang/Song-anh-sang.png) sang [cờ đỏ sao vàng](Preview/Ben-cang/Co-Viet-Nam.png). Đây là cảnh 3D riêng với góc máy cố định để xem trước diện mạo đô thị ven sông. Cảnh không thêm công trình vào bản lưu. Nhấn **K**, **Home** hoặc **Esc** để về bản đồ, hoặc nhấn **N** để xem cao ốc trong chính thành phố của bạn.

Nhấn **V** khi đang chơi để xuống phố. Nhấn tiếp để chuyển giữa đường thương mại, ngã tư, trung tâm hành chính, cầu và đường ven sông. Trong kịch bản Khai hoang, phím V đưa bạn tới con đường đầu tiên. Muốn xem riêng một tòa nhà, chọn nó rồi bấm **Xem cận cảnh** hoặc nhấn **G**. Nếu chưa chọn gì, G tìm tòa thương mại cao nhất hiện có.

Nhấn **F** để xem quốc kỳ trên tháp đồng hồ của tòa thị chính. Gió vẫn thổi khi bạn tạm dừng lịch thành phố. Bạn cũng có thể thấy cờ ở trường học, doanh trại và xưởng quốc phòng. Tại các ngã tư có đèn tín hiệu, xe giảm tốc, dừng trước vạch và chạy tiếp khi đèn chuyển xanh.

Khi mở lại bản lưu tự động, xe, người đi bộ và tàu chạy ngay. Lịch và ngân sách vẫn dừng để bạn có thời gian xem thành phố. Trên bản đồ, nhấn **phím cách** hoặc chọn tốc độ **1x, 2x, 4x** để tiếp tục tính tháng.

Trong chế độ cận cảnh, dùng **W A S D** để di chuyển, kéo chuột phải để xoay, cuộn để thu phóng, **Page Up** và **Page Down** để nâng hạ góc nhìn. Nhấn **P** để chuyển mặt đường sau mưa và đường khô. Xe chạy ở tốc độ bình thường kể cả khi bạn đã tạm dừng bản đồ. **Phím cách** trong góc phố chỉ dừng hoặc tiếp tục chuyển động trên phố. Nhấn **Home** hoặc **G** để trở lại bản đồ với tốc độ và trạng thái lịch như trước khi xuống phố.

Nhấn **N** để ngắm [màn trình diễn đèn trên các cao ốc](Preview/Vinh-An-Dem-Anh-Sang.mp4) tại khu thương mại cao nhất đang có. Các tòa thương mại cấp 2 và 3 tự chạy một chu kỳ 12 giây khi trời tối. Tòa cấp 3 có thêm [màn cờ đỏ sao vàng](Preview/Ben-cang/Thap-co.png) vào khoảng giây thứ 5 đến giây thứ 8. Vệt sáng di chuyển qua mặt kính, cột đứng và viền mái. Mỗi tòa bắt nhịp ở thời điểm khác nhau. Hệ thống dùng thời gian hiển thị, nên đèn vẫn chuyển động khi lịch tạm dừng. Trong kịch bản Khai hoang, cần xây và nâng cấp khu thương mại để thấy hiệu ứng này. Nhấn **Home** để về bản đồ.

Xem [tàu hàng qua bờ kè](Preview/Vinh-An-Tau-Song.mp4), [trạm xử lý nước](Preview/Ben-cang/Tram-nuoc.png) và [khu trung tâm ban đêm](Preview/Ben-cang/Trung-tam-dem.png). Các cảnh quay dùng bố cục Vĩnh An ban đầu.

Nhấn **T** để nhìn về tháp đồng hồ từ ngã tư Hải An. Nhấn **L** để lần lượt xem nắng chiều, chạng vạng, ban đêm, bình minh rồi trở lại ban ngày. Phím này cũng dùng được trên bản đồ và ở các góc phố khác. Ánh sáng giữ nguyên cho đến lần bấm tiếp theo trong phiên chơi. Đổi ánh sáng không làm thay đổi lịch, ngân sách hay dữ liệu lưu.

Xem [Vĩnh An từ bình minh đến khi lên đèn](Preview/Vinh-An-Chi-Tiet.mp4) trong 18 giây ở góc tháp đồng hồ. Video tua nhanh thời gian bằng chế độ quay riêng. Có thể so sánh với [video trước khi tinh chỉnh](Preview/Vinh-An-Timelapse.mp4).

Ảnh chụp Full HD trong Unreal gồm [bình minh](Preview/Chi-tiet/Binh-minh.png), [chạng vạng](Preview/Chi-tiet/Thap-dong-ho.png), [ngã tư ban ngày](Preview/Chi-tiet/Nga-tu.png), [ngã tư ban đêm](Preview/Chi-tiet/Nga-tu-dem.png), [phố cà phê](Preview/Chi-tiet/Pho-ca-phe.png), [cao ốc](Preview/Chi-tiet/Cao-oc.png), [trung tâm](Preview/Chi-tiet/Trung-tam.png) và [cầu ven sông](Preview/Chi-tiet/Cau-ven-song.png).

Xem thêm video [quốc kỳ bay trong gió](Preview/Quoc-ky.mp4) và [giao thông ở ngã tư](Preview/Giao-thong.mp4) dựng từ khung hình trong Unreal. Ảnh chụp gồm [đường phố](Preview/Duong-pho.png), [ngã tư](Preview/Nga-tu.png), [đường ven sông](Preview/Duong-ven-song.png), [trung tâm](Preview/Trung-tam.png), [cao ốc](Preview/Kinh-van-phong.png), [cầu và sông](Preview/Ben-song.png) và [giao diện chơi](Preview/Vinh-An.png).

Bộ công cụ trên máy này gồm Unreal Engine 5.9, Visual Studio Build Tools 2022 với MSVC x64 và Windows SDK 10.0.26100. Trình chạy dùng liên kết thư mục trong `%LOCALAPPDATA%\TMQCity` nếu đường dẫn gốc chứa dấu tiếng Việt. Liên kết trỏ đến cùng thư mục dự án. Không xóa nội dung bên trong liên kết.

## Chiến dịch Lời thề bên sông

Từ bản đồ, nhấn **J** hoặc bấm thẻ chương bên trái. Bạn có thể chơi tiếp bản lưu cũ. Một nhiệm kỳ mới sẽ mở ngay [Chuyến phà cuối](Preview/Chien-dich/Chuyen-pha-cuoi.png). Lịch tạm dừng khi đọc. Rê chuột lên từng phương án để xem dự báo mức hài lòng, thu chi và sức chứa. Bấm vào phương án để thông qua ngay hoặc bấm **Quyết định sau**. Quyết định có hiệu lực trong cả nhiệm kỳ.

Bấm **Nhật ký** để đọc 40 sự kiện gần nhất. Sáu chương vẫn lưu riêng quyết định và tháng thông qua, kể cả sau khi các sự kiện cũ đã ra khỏi nhật ký.

| Chương | Điều kiện mở sau chương trước | Bạn quyết định |
| --- | --- | --- |
| 01 · Chuyến phà cuối | Ngay khi nhận nhiệm kỳ | Mở phà miễn phí để dân dễ đi học, hoặc nhượng quyền thu phí để tăng nguồn thu |
| 02 · Tiếng còi tan ca | 1.000 dân và đủ điện, nước, hoặc đã độc lập | [Mở lớp học nghề hay cho nhà máy tăng ca](Preview/Chien-dich/Tieng-coi-tan-ca.png) |
| 03 · Bốn tháng giữ bến | Tuyên bố độc lập | Lập đội tự vệ với 25 điểm phòng thủ trong thời gian kháng chiến, hoặc ký hợp đồng giảm 15% giá xe tăng và xe bọc thép |
| 04 · Ba lá thư ngỏ | Đẩy lùi Quốc Mẫu | Giảm 25% phí ký hiệp ước mới hoặc giảm 15% chi phí duy trì quân đội |
| 05 · Ai giữ chìa khóa? | Có ít nhất một vùng gia nhập | Để lại tiền cho địa phương hoặc mở tuyến liên vận phụ thuộc vào lương thực, điện và nước |
| 06 · Ngày khắc tên sông | Thống nhất ba vùng | Bổ sung chỗ ở hoặc tăng thu thương mại. Hồi kết phụ thuộc vào cách ba vùng gia nhập |

Bấm thẻ lá cờ để mở **Độc lập & liên bang**. Sau kháng chiến, chọn **Hiệp ước** bên cạnh một vùng để xem đề nghị. Mỗi lần chỉ đàm phán với một vùng. Bạn vẫn có thể mở chiến dịch ở vùng khác.

| Đối tác | Mức phí gốc | Số tháng đạt cam kết | Điều kiện duy trì |
| --- | ---: | ---: | --- |
| [Đông Khê](Preview/Chien-dich/Dong-Khe.png) | 7.500 | 3 | Dư ít nhất 150 thực phẩm, hài lòng từ 70% |
| [Cảng Lam Sơn](Preview/Chien-dich/Lam-Son.png) | 15.000 | 4 | Công nghệ 1, ít nhất 1.000 việc làm, đủ điện và nước, thuế tối đa 12% |
| Vân Hải | 30.000 | 6 | Công nghệ 2, ít nhất 2.000 dân, hài lòng từ 80%, nghiên cứu từ 20 điểm mỗi tháng |

Phí được trừ một lần khi ký. Tháng thiếu điều kiện sẽ không được tính. Khi đủ điều kiện, tiến độ tiếp tục từ mốc đã đạt. Nếu xác nhận rút lui, bạn mất phí và tiến độ. Mỗi đồng minh đóng góp 80% mức thu của phương án tiếp quản, trước điều chỉnh chính sách. Cả ba cách thống nhất bằng ngoại giao, quân sự hoặc kết hợp đều cho phép phát triển liên bang sau hồi kết.

## Chơi thử

Vĩnh An bắt đầu với 1.360 cư dân và phải nộp cho Quốc Mẫu 18% tiền thuế. Muốn đi từ khu định cư nhỏ, chọn **☰ → Nhiệm kỳ mới → Khai hoang**. Kịch bản này có 85 dân. Hãy xây nhà máy điện và trạm cấp nước ngay bên đường.

- Chọn công cụ phía dưới, sau đó bấm ô đất. Nhà ở và công trình phải cách đường không quá hai ô theo hàng hoặc cột. Giữ chuột trái và kéo để nối đường. Chọn cầu trên mặt nước.
- Nhấp phải để bỏ công cụ. Bấm một công trình để xem chi phí, nâng cấp hoặc tháo dỡ. Thu hồi 40% vốn khi tháo dỡ. Tòa thị chính được bảo vệ.
- Bấm vào ngân khố để chỉnh thuế và theo dõi việc làm, lương thực, sức chứa, thu chi. Thiếu dịch vụ và thuế cao có thể khiến người dân rời đi. Ngân sách âm liên tục sáu tháng dẫn đến phá sản.
- Xây doanh trại và huấn luyện bộ binh. Xưởng quốc phòng cung cấp xe thiết giáp và xe tăng. Viện nghiên cứu mở công nghệ mới. Căn cứ không quân cung cấp UAV và tiêm kích.
- Để tuyên bố độc lập, cần 1.500 dân, 60% hài lòng và 100 quân lực. Quốc Mẫu phản công sau bốn tháng với 125 quân lực. Nếu thất thủ, bạn có thể xây dựng lại lực lượng và thử lần nữa.
- Nếu chọn tiến công, phân bổ 10 cụm quân để thắng ít nhất hai trong ba hướng. Trước khi phát lệnh, bạn có thể so sánh mức thu khi chiến thắng và khi ký hiệp ước. Một vùng đang đàm phán chỉ có thể bị tiến công sau khi bạn xác nhận rút lui.

| Thao tác | Điều khiển |
| --- | --- |
| Di chuyển | W A S D, giữ Shift để đi nhanh hoặc kéo chuột giữa |
| Xoay và nghiêng | Kéo chuột phải, Q và E để xoay |
| Thu phóng | Con lăn hoặc nút + và − cạnh bản đồ |
| Về trung tâm | Home hoặc bấm vào vị trí mong muốn trên bản đồ nhỏ |
| Góc phố, cận cảnh, đường ướt hoặc khô | V, G, P |
| Xem quốc kỳ trên tòa thị chính | F |
| Xem trước bến sông về đêm, trở về bản đồ | K |
| Xem màn trình diễn ánh sáng cao ốc ban đêm trong thành phố đang chơi | N |
| Nhìn về tháp đồng hồ từ ngã tư | T |
| Chuyển giữa năm thời điểm trong ngày | L |
| Đường bộ, khu dân cư | R, H |
| Cốt truyện và nhật ký | J |
| Ngân sách, quốc phòng | B, M |
| Tạm dừng, tiếp tục | Phím cách |
| Hủy công cụ | Bấm chuột phải |
| Lưu, tải thủ công | F5, F9 |
| Trợ giúp | F1 |

Mỗi tháng kéo dài 18 giây ở tốc độ 1x. Có hai ô lưu độc lập. Bản thủ công nằm trong `Saved/SaveGames/VinhAn.tmq`, bản tự động nằm trong `Saved/SaveGames/Auto.tmq` và được cập nhật mỗi ba tháng. Bắt đầu nhiệm kỳ mới không ghi đè bản thủ công. Game đọc được bản lưu phiên bản 1 và 2. Lần lưu tiếp theo dùng phiên bản 2, gồm quyết định, ngày biểu quyết, tiến độ đàm phán và tình trạng đồng minh. Bản game cũ chỉ đọc được phiên bản 1.

## Mã nguồn và kiểm thử

- `Source/TMQCity/Model` chứa mô phỏng theo tháng, chiến dịch, bố trí lực lượng và định dạng bản lưu. `Chronicle.cpp` định nghĩa sáu chương, các quyết định và hồi kết. `Accords.cpp` xử lý cam kết, phí, tiến độ và gia nhập. `ChronicleArt.cpp` vẽ tranh minh họa theo chương.
- `Tests/ChronicleTests.cpp` kiểm tra lựa chọn và hệ quả, cả ba hồi kết, tạm dừng hiệp ước và tính toàn vẹn bản lưu. `Tests/ValleyTreatyTests.cpp` đi từ cả hai điểm khởi đầu đến thống nhất bằng ngoại giao sau kháng chiến và chơi tiếp một năm bằng các lệnh hợp lệ.
- Chạy UnrealEditor với dự án và `-game -TMQCampaignReview -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -NoScreenMessages` để kiểm tra 21 màn hình từ chương đầu đến khi thông qua hiến chương. Ảnh nằm trong `Saved/Screenshots/WindowsEditor/CampaignReview`. Chế độ này dùng thị trấn ban đầu và không ghi bản lưu.
- `Source/TMQCity/Geometry` tạo địa hình, mô hình, mạng đường và chuyển động của xe và tàu.
- `CityScene.cpp` đưa lưới tam giác vào Unreal. `CityHUD.cpp` và `CityIcons.cpp` vẽ giao diện. `MayorController.cpp` nhận lệnh, quản lý camera, thời gian và lưu game.
- `Content/City` chứa vật liệu và ảnh đã nhập vào Unreal. `M_EveningDistrict` xử lý công trình, địa hình và ánh sáng cửa sổ cả ngày lẫn đêm. `M_DaySky` điều khiển bầu trời. `DayFilm.cpp` đồng bộ hướng nắng, đèn đường, đèn pha, ánh sáng cửa hàng và kim đồng hồ. `M_StreetSurface` sử dụng hướng làn xe, độ nhám, vết nứt, độ mòn sơn và lớp nước đọng riêng. Phím P chuyển trạng thái khô và ướt, chưa mô phỏng mưa rơi. `M_Signals` dùng cùng chu kỳ 20 giây với xe tại các ngã tư có đèn. Các nút giao dùng chung pha tín hiệu.
- `Geometry/Flags.cpp` dựng vải hai mặt, gắn mép cờ vào cột và tạo nếp gấp theo gió bằng toán học. Sao vàng là một phần của lưới vải. Chuyển động chưa tính va chạm với các vật thể xung quanh.
- `M_OfficeGlass` và `M_EveningCoachwork` dùng ảnh phản chiếu toàn cảnh ở trung tâm, cập nhật sau thao tác xây dựng và khi đổi ánh sáng. Xe đang chạy được loại khỏi ảnh phản chiếu này. Tòa văn phòng và cửa hàng có nội thất 3D, nhà ở sử dụng kính phản chiếu với nền rèm. `M_EveningOfficeLights` điều khiển đèn văn phòng.
- `Waterfront.cpp` đặt riêng cảnh bến đêm, 25 xe và du thuyền. Camera phản chiếu 1152 × 648 cung cấp ảnh HDR cho `M_HarbourSurface`. Cảnh này không tham gia mô phỏng giao thông trên bản đồ. Người đi bộ trên bến là mô hình tĩnh.
- `Tools/TowerShow.ush` chứa công thức chuyển màu và nhịp chạy chung cho đèn kiến trúc và vật liệu kính. `Tools/CreateBanks.py` tạo `M_Riparian` cho sỏi bờ sông, đá, kè và vỏ cây. `M_River` nhận vị trí và hướng của năm tàu để tạo bọt ở mũi và đuôi. Vệt sóng được tính theo hướng tức thời của từng tàu, chưa mô phỏng dòng chảy của toàn con sông.
- Bản chơi đã có đủ vật liệu. Khi sửa mã tạo vật liệu, sao lưu `Content/City` trước vì `Tools/RefreshCityArt.py` dựng lại và ghi đè các đồ thị vật liệu của game. Chạy tập lệnh này trong dự án bằng UnrealEditor-Cmd với `-run=pythonscript -script="<đường dẫn đầy đủ tới RefreshCityArt.py>" -unattended -nullrhi -NoSound`. Các ảnh đã nhập phải nằm trong `/Game/City`.
- Nếu dựng từ thư mục nội dung trống, bật Python Script Plugin và Editor Scripting Utilities, đặt `TMQ_SCAN_DIR` trỏ tới `Tools/Scans`, chạy lần lượt `CreateMaterial.py`, `CreateSky.py`, `CreateGlass.py`, `CreateDistrict.py`, `CreateRiver.py`, `CreateWalkers.py`, `CreateStreet.py` và `CreatePaving.py` để tạo tài sản gốc, sau đó chạy `RefreshCityArt.py`.
- `.\Choi-TMQ-City.cmd -Check` kiểm tra đường dẫn. `.\Choi-TMQ-City.cmd -BuildOnly` biên dịch mô-đun Editor.
- Chạy `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\TestCore.ps1` để kiểm tra C++ độc lập bằng MSVC. Các tệp tạo ra nằm trong `Intermediate/Tests`.
- Chạy UnrealEditor với dự án và `-game -TMQLookReview -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -NoScreenMessages` để kiểm tra 14 cảnh gồm năm mức ánh sáng, ngã tư, khu thương mại, cao ốc, cầu, đường khô và bản đồ. Ảnh được lưu tại `Saved/Screenshots/WindowsEditor/LookReview` rồi game tự thoát.
- Các chế độ khác với `-game` gồm `-TMQStreetReview` chụp 12 góc tĩnh, `-TMQFlagFilm` xuất 120 khung hình cờ và `-TMQStreetFilm` xuất 300 khung hình giao thông. Các chế độ này dùng thị trấn ban đầu, ghi vào `Saved/Screenshots/WindowsEditor/StreetReview` và tự thoát. Hai chuỗi video dùng bước thời gian 1/30 giây.
- Dùng `-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -NoScreenMessages` kèm `-TMQHarbourReview` để xuất 12 ảnh kiểm tra vào `Saved/Screenshots/WindowsEditor/HarbourReview`. Thay bằng `-TMQMetroTest` để chụp 5 thời điểm ở bến đêm. `-TMQMetroFilm` và `-TMQTowerFilm` xuất 360 khung hình vào `MetroFilm` và `TowerFilm` tương ứng. `-TMQBoatFilm` xuất 240 hình vào `BoatFilm`. Ghép các tệp `VinhAn%04d.bmp` theo thứ tự từ 0 ở 30 hình/giây.
- Để quay lại cảnh tháp đồng hồ, chạy UnrealEditor với dự án và `-game -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -TMQDayFilm -NoScreenMessages`. Unreal xuất 540 khung hình từ `VinhAn0000.bmp` đến `VinhAn0539.bmp` vào `Saved/Screenshots/WindowsEditor/DayFilm`. Ghép chúng ở 30 hình/giây. Dùng `-TMQDayTest` thay cho `-TMQDayFilm` để kiểm tra 14 thời điểm. Hai chế độ này dùng bố cục Vĩnh An ban đầu và không ghi vào bản lưu của người chơi.
- Tham số riêng `-TMQTrafficCheck` kiểm tra chuyển động thực tế của các xe trong Unreal sau khi mở bản lưu tự động có đường nối liền. Chế độ này kiểm tra cả bản đồ và góc phố, bao gồm thao tác dừng và tiếp tục. Nó chỉ đọc bản lưu, ghi kết quả vào nhật ký Unreal rồi thoát.

## Nguồn vật liệu

Các ảnh quét và bầu trời HDR sử dụng [giấy phép CC0 của Poly Haven](https://polyhaven.com/license).

- Công trình dùng [Brick Wall 001](https://polyhaven.com/a/brick_wall_001), [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006) và [Roof Tiles](https://polyhaven.com/a/roof_tiles).
- Mặt đường và vỉa hè dùng [Asphalt 02](https://polyhaven.com/a/asphalt_02), [Worn Asphalt](https://polyhaven.com/a/worn_asphalt), [Concrete Pavement](https://polyhaven.com/a/concrete_pavement), [Clean Asphalt](https://polyhaven.com/a/clean_asphalt), [Asphalt 01](https://polyhaven.com/a/asphalt_01) và [Aerial Asphalt 01](https://polyhaven.com/a/aerial_asphalt_01).
- Bờ sông, đá kè và vỏ cây dùng các bản đồ màu và pháp tuyến 2K từ [Coast Sand Rocks 02](https://polyhaven.com/a/coast_sand_rocks_02), [Rocky Terrain 02](https://polyhaven.com/a/rocky_terrain_02) và [Bark Willow 02](https://polyhaven.com/a/bark_willow_02).
- Địa hình sử dụng [Grass Ground](https://polyhaven.com/a/grass_ground) và [Aerial Grass Rock](https://polyhaven.com/a/aerial_grass_rock). Cành lá dùng bản đồ màu và độ trong từ [Tree Small 02](https://polyhaven.com/a/tree_small_02) và [Pine Tree 01](https://polyhaven.com/a/pine_tree_01).
- Ảnh bầu trời là [Kloofendal 48d Partly Cloudy (Pure Sky)](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky).

## Phạm vi bản thử

Đây là nguyên mẫu. Cư dân và tiện ích được mô phỏng bằng chỉ số tổng hợp. Người đi bộ, xe cộ và tàu tạo hoạt động cho bản đồ. Chiến đấu được giải quyết bằng phân bổ quân và so sánh lực lượng. Phần điều khiển riêng từng xe, giao tranh 3D trực tiếp và mô phỏng từng hộ gia đình chưa được triển khai. Các mô hình người, phương tiện, cây xa và một số công trình vẫn được giản lược, nhất là khi nhìn ở khoảng cách rất gần.
