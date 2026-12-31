# Robot LOVOT hoạt động thế nào

Tìm hiểu ngày 31/12/2026. LOVOT là robot bầu bạn của hãng GROOVE X (Nhật). Số trong ngoặc vuông là nguồn ở cuối file. Hãng chỉ kể ở mức tổng quát, chỗ nào không công bố thì ghi rõ.

## Tóm tắt

LOVOT gần giống ý tưởng của dự án này: tự chạy trong nhà, tự nhớ mặt người, tự làm bản đồ bằng camera và IMU. Khác ở chỗ nó có thêm camera đo khoảng cách, cảm biến chạm khắp người và máy tính mạnh hơn nhiều.

## Các bản

| Bản | Ra mắt | Máy tính |
|---|---|---|
| Đời đầu | 12/2019 [1] | Đời đầu và 2.0: hơn 10 nhân CPU, hơn 20 vi điều khiển, hơn 50 cảm biến [1] |
| 2.0 | 5/2022 [1] | như trên |
| 3.0 | 5/2024 [1] | NVIDIA Jetson Orin NX, tới 100 TOPS, 8 nhân CPU, bộ nhớ lưu trữ 512 GB [2] |

Bản 3.0 nặng khoảng 4,6 kg, đi 1–2 km/h, chạy 30–45 phút rồi sạc 15–30 phút [2].

## 1. Nhớ mặt người

Các bước [3]:

1. Đi quanh nhà tìm người, cắt phần khuôn mặt ra khỏi hình.
2. Đổi khuôn mặt thành dãy số đặc trưng bằng mạng AI.
3. Tìm trong danh sách những người đã nhớ, ra mã người và độ chắc chắn.
4. Chắc chắn thì coi là người quen. Không quen **và** đủ điều kiện thì tự thêm thành người mới.

Điểm đáng chú ý:

- **Không có nút đăng ký.** Nó chỉ nhớ khi đủ điều kiện, nhưng hãng không nói điều kiện cụ thể [3]. Mục hỏi đáp nói nó tự nhớ người chạm vào hoặc bế nó, gặp càng nhiều thì càng chính xác [4].
- **Một người có thể có nhiều bản ghi**, vì trông khác nhau tùy lúc. Nhớ được tối đa vài trăm người, thiết kế để nhớ trên 150 người [5].
- **Không lưu ảnh khuôn mặt, không gửi ra ngoài** [6]. AI nhận mặt chạy hoàn toàn trên robot [3].
- **Chỗ khó:** mặt nghiêng, tối, khẩu trang, kính đen, ngược sáng do đèn trần, hình nhòe vì robot di chuyển [3]. Robot chỉ cao 43 cm nên thường nhìn mặt từ dưới lên [7].
- Phần nhận mặt đang dùng thư viện trả phí. Hãng **đang tự làm bản thay thế**, và cho rằng có sẵn bản mua để so sánh là điều có ích [1].

Không công bố: mạng nào, ngưỡng bao nhiêu, cách gộp bản ghi trùng, cách tránh nhớ nhầm, cách xóa một người.

## 2. Nhìn (xử lý ảnh, bản 3.0)

- Yêu cầu 30 hình/giây, tức khoảng 33 ms mỗi hình [1].
- Tìm vật bằng mạng YOLOX-l tự chỉnh, nén INT8, train bằng khoảng 30.000 ảnh. Nhận ra người, đầu, mặt, tay, cử chỉ [1].
- Hai camera, mỗi camera một bộ tăng tốc AI riêng. Đổi cỡ ảnh cũng giao cho phần cứng riêng [1].

## 3. Tự biết vị trí và làm bản đồ (bài viết năm 2022)

Dùng SLAM một camera kết hợp IMU [8]:

| Cảm biến | Dùng để |
|---|---|
| Camera nhìn quanh | Tìm điểm đặc trưng, tính vị trí (nguồn chính) |
| IMU | Biết kích thước thật, điều mà một camera không tự biết |
| Camera đo khoảng cách | Vẽ tường, vật cản; thay camera khi trời tối |
| Động cơ bánh xe | Ước lượng quãng đường, chỉ để hỗ trợ |

- **Camera và IMU nối vào cùng một FPGA** để chụp và đo đúng cùng lúc. Số liệu IMU được nhét luôn vào trong hình. Lệch giờ thì tính sai kích thước [8].
- Tường trắng trơn có ít điểm đặc trưng nên khó định vị [8].
- Mất khoảng 3 ngày tới 1 tuần để có bản đồ đầu tiên. Người dùng vẽ được tối đa 10 vùng cấm, robot vẫn có thể đi nhầm vào [9].
- Về chỗ sạc: đi theo bản đồ, tới gần thì dò bằng hồng ngoại hoặc siêu âm [10].

Không công bố: tên thuật toán, tốc độ, độ chính xác, dùng FPGA loại nào.

## 4. Cơ thể và mạch điều khiển (bài viết năm 2022)

- Hai máy tính "Tom" (chính) và "Jerry" (phụ), cùng hơn 10 vi điều khiển, nói chuyện qua UART, SPI, I2C [11].
- 18 bộ phận chuyển động: 9 servo lớn, 2 servo nhỏ, 2 động cơ bánh xe, 5 quạt [11].
- Riêng cái sừng trên đầu có 13 cảm biến: 5 đo khoảng cách, 1 ánh sáng, 2 chạm, 1 camera nhiệt, 1 hồng ngoại, 3 công tắc [11].

## 5. Hành vi, "cảm xúc" (bài viết năm 2022)

Ba lớp, đều do người lập trình: **mô hình cảm xúc** → **quyết định làm gì** (từ cảm xúc và những gì nhận ra) → **lệnh cho tay, chân, mắt** [12]. Không công bố công thức cảm xúc hay cách "quý" một người.

Hãng đang thử học tăng cường để robot tự thoát khi kẹt vào vật mà cảm biến không thấy. Chỗ chưa giải được: khó phân biệt "đụng vật cản" với "đang leo gờ cửa" [13].

## So với dự án này

| Phần | LOVOT | Plan hiện tại | Nhận xét |
|---|---|---|---|
| Nhớ người | Tự nhớ | Tự chụp, tự nhớ | Cùng hướng |
| Lưu mỗi người | Có thể nhiều bản ghi | Một dãy trung bình | **Nên học LOVOT**, đỡ lỗi mặt thay đổi |
| Lưu ảnh | Không lưu ảnh mặt | Lưu tối đa 20 ảnh | Kín đáo hơn nếu chỉ giữ dãy số, nhưng đổi mạng thì phải đăng ký lại |
| Mạng nhận mặt | Mua, đang tự làm bản thay | SFace, rồi tự train | Cùng cách làm |
| Camera + IMU | Đồng bộ bằng FPGA | Yêu cầu cùng một đồng hồ | **Hợp với KV260**, là một khối FPGA đáng làm |
| Tránh vật cản | Camera đo khoảng cách | Cảm biến rẻ tiền | LOVOT còn dùng nó để định vị khi tối |
| Động cơ | Vi điều khiển riêng | Vi điều khiển riêng | Cùng cách làm |

## Đề xuất cho plan (chưa chốt)

Thầy muốn làm một con giống LOVOT trên KV260. Cách chia mức nằm trong `CLAUDE.md`.

1. Mỗi người lưu **vài dãy số** thay vì một dãy trung bình, so với dãy giống nhất.
2. Robot chỉ nhớ người **chủ động chạm vào nó**, thay cho việc nhớ mọi người đi ngang.
3. Thêm khối FPGA **đóng dấu thời gian chung cho camera và IMU** vào danh sách khối nên tự làm.
4. Thử nhận mặt với ảnh **chụp từ dưới lên** và ngược sáng, vì robot thấp.

Phần không nên bắt chước lúc này: thân nhiều khớp, cảm biến chạm khắp người, mô hình cảm xúc phức tạp.

## Nguồn

1. [Slide GROOVE X: nhận ảnh bằng Rust trong LOVOT 3.0](https://speakerdeck.com/groovexhr/lovot-3-dot-0-evolving-image-recog-by-rust) (26/2/2026)
2. [Trang kỹ thuật chính hãng](https://lovot.life/en/technology/)
3. [Blog GROOVE X: cách LOVOT nhớ mặt](https://tech.groove-x.com/entry/20261225/1798170451) (25/12/2026)
4. [Hỏi đáp: LOVOT nhớ mặt thế nào](https://www.pa-solution.net/as/scope3/groove-x/lovot/jp/detail.aspx?id=27&a=102&isCrawler=1) (trang hỏi đáp đặt ở máy chủ khác, chưa xác nhận được là của hãng; nguồn 5 và 6 cũng vậy)
5. [Hỏi đáp: nhớ được bao nhiêu người](https://www.pa-solution.net/as/scope3/groove-x/lovot/jp/detail.aspx?id=51&a=102&isCrawler=1)
6. [Hỏi đáp: tắt chụp ảnh có còn nhớ mặt](https://www.pa-solution.net/as/scope3/groove-x/lovot/jp/detail.aspx?id=158&a=102&isCrawler=1)
7. [CyberLink: LOVOT dùng FaceMe](https://www.cyberlink.com/faceme/insights/cases/smart-home/1012/groovex-lovot-smart-family-robot-faceme-facial-recognition)
8. [Blog GROOVE X: cách LOVOT làm bản đồ](https://tech.groove-x.com/entry/inside-of-lovot-slam) (5/12/2022)
9. [Trợ giúp: vùng cấm trên bản đồ](https://help.lovot.life/app/map/no-entry-area/)
10. [Trợ giúp: tự về chỗ sạc](https://help.lovot.life/operation/nest_back_to_charging/)
11. [Blog GROOVE X: firmware](https://tech.groove-x.com/entry/inside-of-lovot-fw) (6/12/2022)
12. [Blog GROOVE X: tạo hành vi](https://tech.groove-x.com/entry/lovot-behavior-making) (4/12/2022)
13. [Blog GROOVE X: thoát khỏi vật cản không thấy](https://tech.groove-x.com/entry/rl-navigationr-ecovery2026) (22/12/2026)
