# Cuộc trò chuyện: robot nhận diện người thân + SLAM

Gồm toàn bộ tin nhắn của bạn và câu trả lời của Claude. Đã lược bỏ lệnh chạy ngầm, kết quả tra cứu thô và thông báo hệ thống. Giờ ghi theo UTC, ngày 31/12/2026.

Kế hoạch mới nhất nằm ở `../CLAUDE.md`. Các kế hoạch cũ hơn trong cuộc trò chuyện (ví dụ bản 16 tuần) đã được thay thế.


---

## Bạn (05:46)

![Ảnh ghi chép](ghi-chep.jpg)

Đọc ảnh này trước


---

## Claude (05:46)

Để tôi phóng to vài chỗ chữ khó đọc cho chắc.

Mình đã đọc xong. Đây là ghi chép về một đề tài **chạy SLAM và AI nhận diện đối tượng trên SoC**. Chỗ nào đánh dấu (?) là mình đoán theo ngữ cảnh.

#### Trang trái

**Application:**
- Hệ thống SLAM: ~~LiDAR~~ → Camera + IMU (chữ viết là "Lada", có dấu X và mũi tên bỏ qua nó)
- Triển khai mô hình nhận diện đối tượng

**Trên SoC: ARM or FPGA**
- Claude – SoC → SLAM như vậy thì cái gì sẽ chạy được trên hardware – software
- Giả sử + có ứng dụng (có đường nối lên dòng SLAM ở trên)

**Ngôn ngữ:**
- C: nhanh
- Python: đi sâu (?) – SLAM thuật toán

**Ứng dụng AI – trên SoC – H/S ware → tối ưu**
- Không clone trên mạng về, không hợp với mình
- Tính feasible (?) của constraint đó (chữ viết là "fessi file")
- Kiếm/kiểm (?) thuật toán chạy trên Python → convert, biên dịch sang C
- Chạy trước – đọc hiểu sau

#### Trang phải

- **Springer Nature Link**: tải journal (viết là "thounal") về máy
- Những cái này là cái gì, làm như thế nào, hiệu suất, định lượng (?), yếu gì, đã làm gì
- Resource, train model

#### Mình hiểu ý chính là
1. **Bài toán:** làm SLAM bằng camera + IMU (visual-inertial), không dùng LiDAR, kèm nhận diện đối tượng.
2. **Nền tảng:** SoC có ARM và/hoặc FPGA. Câu hỏi chính là phần nào chạy bằng phần cứng, phần nào chạy bằng phần mềm.
3. **Quy trình:** chạy thuật toán bằng Python, kiểm tra tính khả thi theo ràng buộc phần cứng, chuyển sang C rồi tối ưu.
4. **Đọc tài liệu:** với mỗi bài báo, ghi lại nó là gì, cách làm, hiệu suất, điểm yếu, tài nguyên sử dụng và cách train model.

#### Cần bạn xác nhận
- "Fessi file" có phải là **feasible** không?
- LiDAR bị gạch nghĩa là **bỏ hẳn**, đúng không?
- Bạn đã có **board cụ thể** chưa (Zynq, Kria, Jetson, Raspberry Pi…)?

Bạn muốn mình làm gì tiếp với ghi chép này: tìm bài báo, phân chia phần cứng/phần mềm cho SLAM, hay lập kế hoạch đề tài?


---

## Bạn (05:46)

K hiểu gì thì hỏi


---

## Claude (05:46)

**Câu hỏi chọn đáp án:**

1. Bạn muốn mình làm gì trước với ghi chép về SLAM + AI trên SoC? (Tìm và tóm tắt bài báo / Phân chia HW/SW / Viết code Python chạy thử / Lập kế hoạch đề tài)
2. Trong vở, chữ "Lada" (mình đọc là LiDAR) có dấu X và mũi tên từ SLAM sang Camera + IMU. Ý bạn là gì? (Bỏ LiDAR / Dùng cả ba / Chưa chốt)
3. Bạn sẽ chạy trên phần cứng nào? (SoC có ARM + FPGA / Chỉ ARM / Chưa có board)
4. Dòng "Tính fessi file của constrain đó" trong vở nghĩa là gì? (Tính khả thi (feasible) / File constraint của FPGA / Không nhớ rõ)


---

## Bạn (05:47)

1. Lập kế hoạch đề tài
2. Bỏ LiDAR
3. SoC có ARM + FPGA
4. Không nhớ rõ


---

## Claude (05:47)

Đã rõ các ý chính. Mình tra nhanh tài liệu để kế hoạch bám vào số liệu và công cụ thật.

### Kế hoạch đề tài: SLAM (camera + IMU) và nhận diện đối tượng trên SoC ARM + FPGA

Vở không ghi thời hạn nên mình **tạm giả định 16 tuần**. "Fessi file" mình tạm hiểu là *feasible* (tính khả thi). Bạn nên hỏi lại người đã nói câu đó.

#### 1. Phạm vi
- **Bắt buộc:** định vị bằng camera + IMU chạy trên board, có ít nhất một khối tăng tốc trên FPGA.
- **Bắt buộc:** một mô hình nhận diện đối tượng nhỏ chạy trên board.
- **Nếu còn thời gian:** loop closure, chạy đồng thời hai phần, camera thật.

#### 2. Phân chia HW/SW ban đầu

| Khối | Chạy ở | Lý do |
|---|---|---|
| Lọc ảnh, tìm và mô tả đặc trưng | FPGA | Lặp trên từng pixel, dễ song song |
| So khớp hoặc theo dõi đặc trưng | FPGA nếu đủ chỗ | Tính toán đều, nhiều phép so sánh |
| Xử lý IMU | ARM | Dữ liệu ít |
| Ước lượng vị trí (EKF) | ARM | Ma trận đổi kích thước, khó đưa lên FPGA |
| Suy luận CNN | FPGA | Nhiều phép nhân-cộng |
| Lọc kết quả, hiển thị | ARM | Nhiều rẽ nhánh |

Đây mới là giả thuyết, tuần 7–8 sẽ đo rồi mới chốt.

#### 3. Lộ trình

| Tuần | Việc | Kết quả cần có |
|---|---|---|
| 1–2 | Đọc 8–10 bài báo, chốt board | Bảng so sánh bài báo |
| 3–6 | Tự viết thuật toán bằng Python, chạy trên EuRoC | Quỹ đạo và sai số ATE |
| 5–6 | Train model nhỏ, lượng tử hóa INT8 | mAP trước và sau lượng tử hóa |
| 7–8 | Viết lại bằng C/C++, đo từng khối trên ARM, tính khả thi | Bảng thời gian, **chốt HW/SW** |
| 9–12 | Làm khối FPGA bằng HLS, so với bản C | Khối chạy đúng trên board |
| 13–14 | Ghép hệ thống, tối ưu | Demo trên board |
| 15–16 | Đo lần cuối, viết báo cáo | Báo cáo, video, slide |

- **Dữ liệu:** [EuRoC](https://projects.asl.ethz.ch/datasets/euroc-mav/) có camera 20 FPS, IMU 200 Hz và ground truth, nên chưa cần mua cảm biến.
- **"Không clone trên mạng":** mình hiểu là tự viết, mã nguồn mở chỉ dùng để so sánh.
- **Python → C:** phần này chủ yếu phải viết lại, rồi so kết quả từng khối với bản Python.

#### 4. Kiểm tra khả thi (tuần 7–8)
- **Tốc độ:** camera 20 FPS nghĩa là mỗi khung có tối đa **50 ms**.
- **Tài nguyên:** tổng LUT, BRAM và DSP nên dưới khoảng 75–80%.
- **Rủi ro lớn nhất là thiếu chỗ trên FPGA.** Ví dụ [thiết kế mẫu của KV260](https://xilinx.github.io/kria-apps-docs/kv260/2022.1/build/html/docs/smartcamera/docs/hw_arch_accel.html), có bộ AI DPU B3136, đã dùng khoảng 66,5% LUT và 70,5% BRAM. Nếu thiếu, hãy dùng DPU nhỏ hơn hoặc giữ một phần trên ARM.

#### 5. Bài nên đọc trước
Mình mới xem kết quả tìm kiếm, chưa đọc toàn văn.
1. [Survey về SLAM trên phần cứng](https://link.springer.com/article/10.1007/s10462-022-10310-5) (Springer): đọc đầu tiên
2. [Front-end SLAM trên FPGA, 2025](https://link.springer.com/article/10.1007/s11554-025-01650-w) (Springer): FPGA xử lý đặc trưng, CPU tính vị trí
3. [ORB-SLAM trên SoC FPGA](https://arxiv.org/pdf/2207.08405): báo cáo nhanh hơn CPU ARM 8,5 lần
4. [Eudoxus, HPCA 2021](https://www.cs.rochester.edu/u/ygan10/hpca2021.pdf): đồng thiết kế HW/SW, có bản Zynq UltraScale+

Với mỗi bài, ghi theo ý trong vở: là gì, làm thế nào, hiệu suất, điểm yếu, đã làm được gì, tài nguyên, train model.

#### Mình cần hỏi thêm
1. Board của bạn **tên chính xác** là gì?
2. **Thời hạn** là khi nào, và **mấy người** làm?
3. Đây là đồ án môn học, khóa luận hay nghiên cứu để đăng bài?
4. Ứng dụng cụ thể là gì: robot, drone hay xe?

Bạn trả lời xong mình sẽ chỉnh lại lộ trình. Nếu chỉ có một người hoặc dưới 16 tuần, mình khuyên chỉ đưa **một** trong hai phần (SLAM hoặc AI) lên FPGA.


---

## Bạn (05:53)

Đây là dự án để học, trước mắt là học thôi, còn nghiên cứu để sau này, ứng dụng là robot chạy lòng vòng, nhận diện được mặt của người thân người quen và người lạ tầm 4-5 người thân, tương lai là dùng kv260


---

## Claude (05:53)

Rõ rồi: đây là dự án để học, nên kế hoạch 16 tuần kiểu nghiên cứu ở trên không còn hợp. Mình kiểm tra nhanh KV260 có hỗ trợ nhận diện khuôn mặt không rồi viết lại.

Vậy mình bỏ thời hạn 16 tuần và phần nghiên cứu. Kế hoạch mới đi theo chặng, **xong chặng này mới sang chặng sau**, và chưa cần mua KV260 ngay.

#### Robot cần làm được gì
1. Chạy lòng vòng mà không đâm vào đồ vật
2. Thấy mặt người thì báo tên (4–5 người thân) hoặc "người lạ"
3. Biết mình đang ở đâu bằng camera + IMU (SLAM)

Nên học **khuôn mặt trước, SLAM sau**: phần mặt dễ hơn và có kết quả sớm, còn SLAM là phần khó nhất.

#### Lộ trình học

| Chặng | Làm trên | Học gì | Xong khi |
|---|---|---|---|
| 1. Nhận diện mặt | Laptop + webcam | Python, OpenCV | Gọi đúng tên người thân, báo được người lạ |
| 2. Robot chạy | Khung xe + vi điều khiển | Động cơ, encoder, cảm biến khoảng cách | Tự chạy vòng quanh phòng, không đâm |
| 3. SLAM cơ bản | Laptop + dữ liệu EuRoC | Đặc trưng ảnh, IMU, EKF | Vẽ được đường đi, so với đường thật |
| 4. Chuyển sang C/C++ | Laptop | C++, đo thời gian từng khối | Kết quả khớp bản Python, biết khối nào chậm |
| 5. Lên KV260 | KV260 | Linux nhúng, DPU, rồi HLS | Nhận diện mặt chạy trên board, sau đó tự làm một khối FPGA |
| 6. Ghép lại | Robot + KV260 | Tích hợp hệ thống | Robot vừa chạy vừa nhận ra người |

#### Cách nhận ra người thân và người lạ
**Không cần train model riêng cho từng người:**
1. Tìm khuôn mặt trong ảnh.
2. Model có sẵn đổi khuôn mặt thành một dãy số (embedding).
3. So với dãy số đã lưu của từng người thân, mỗi người khoảng 10–20 ảnh ở nhiều góc và ánh sáng.
4. Giống nhất và vượt ngưỡng thì báo tên. Không ai vượt ngưỡng thì là **người lạ**.

- **Công cụ:** OpenCV có sẵn cả hai bước, xem [hướng dẫn chính thức](https://docs.opencv.org/4.x/d0/dd4/tutorial_dnn_face.html). Ngưỡng mẫu là 0,363, bạn cần chỉnh lại bằng ảnh thật.
- **"Không clone":** nên dùng model đã train sẵn, vì ảnh của 4–5 người không đủ để train từ đầu. Phần chương trình còn lại bạn tự viết.
- **Riêng tư:** hãy xin phép người thân, chỉ lưu ảnh trên máy mình và đừng đưa lên GitHub.

#### Về KV260
Hướng này khả thi: [thư viện Vitis AI 2.0](https://docs.amd.com/r/2.0-English/ug1354-xilinx-ai-sdk/Vitis-AI-Library-2.0-Release-Notes) có model tìm mặt và nhận diện mặt hỗ trợ KV260. Nên mua khi tới chặng 5, vì công cụ của AMD đang thay đổi, lúc đó hãy kiểm tra lại phiên bản.

#### Mình cần hỏi
1. Bạn biết **Python và C** tới đâu: mới học, viết được chương trình nhỏ, hay đã thạo?
2. Bạn **đã có khung robot** chưa, hay làm từ đầu?
3. Laptop của bạn có **webcam** không, chạy Windows hay Linux?

Bạn có muốn mình viết luôn chương trình nhận diện mặt cho chặng 1, có chú thích từng bước để bạn chạy trước rồi đọc hiểu sau không?


---

## Bạn (06:04)

Ý là b sẽ làm theo ý t muốn, bây giờ sẽ viết thuật toán bằng python, sau đó chuyển xuống system c xong xuống c, cập nhật kế hoạch đi


---

## Claude (06:04)

Hiểu rồi, mình làm theo đúng thứ tự của bạn: **Python → SystemC → C**, rồi sau này mới lên KV260.

#### Kế hoạch cập nhật

| Bước | Làm gì | Xong khi |
|---|---|---|
| **1. Python** (bây giờ) | Viết thuật toán, chạy đúng trên laptop | Có kết quả đúng và bộ dữ liệu mẫu đầu vào/đầu ra |
| **2. SystemC** | Chia thuật toán thành khối, mô phỏng khối nào chạy phần cứng, khối nào chạy phần mềm | Kết quả khớp Python, ước lượng được thời gian, **chốt HW/SW** |
| **3. C** | Viết lại từng khối: phần mềm cho ARM, phần cứng dạng C/C++ cho HLS | Kết quả khớp hai bước trước |
| **4. KV260** (tương lai) | Đưa lên board, gắn vào robot | Robot chạy và nhận ra người |

Bước 2 cũng là chỗ trả lời hai câu trong vở của bạn: *cái gì chạy trên hardware, cái gì chạy trên software*, và *có khả thi với ràng buộc không*. Bạn biết được điều này trước khi mua board.

#### Bước 1 gồm hai phần, làm lần lượt

**1A. Nhận diện khuôn mặt**
1. Đọc ảnh từ camera
2. Tìm khuôn mặt
3. Đổi khuôn mặt thành dãy số
4. So với 4–5 người thân, báo tên hoặc "người lạ"

**1B. SLAM camera + IMU** (không LiDAR)
1. Tìm điểm đặc trưng trong ảnh
2. Theo dõi các điểm qua từng khung hình
3. Tính chuyển động từ IMU
4. Kết hợp hai nguồn để ra vị trí, rồi vẽ đường đi và bản đồ điểm

Xong 1A thì có thể đưa riêng nó qua SystemC và C để học trọn quy trình một lần, rồi lặp lại với SLAM.

#### Để chuyển sang SystemC và C dễ hơn
- Mỗi khối là một hàm riêng, đầu vào và đầu ra rõ ràng.
- Các khối định đưa lên phần cứng sẽ tự viết phép tính, không chỉ gọi hàm OpenCV.
- Lưu kết quả từng khối để bước sau so sánh.
- Riêng mạng AI nhận diện mặt vẫn dùng model có sẵn. Ở SystemC chỉ mô phỏng nó như một khối có thời gian xử lý, không viết lại cả mạng.

#### Mình cần hỏi trước khi viết code
1. Laptop chạy **Windows hay Linux**, và có **webcam** không?
2. Để code trong repo **Masoi** đang mở, hay bạn muốn tạo **repo mới** cho dự án này?

Bạn trả lời xong là mình bắt đầu viết phần 1A bằng Python.


---

## Bạn (06:08)

Phần kế hoạch như nào, cho t xem, có các ràng buộc gì


---

## Claude (06:08)

Mình tra số liệu chính thức của KV260 trước, để các ràng buộc phần cứng là số thật.

### Kế hoạch: robot chạy lòng vòng, nhận ra người thân và người lạ

**Quy trình:** Python → SystemC → C → KV260 (sau này). Đây là dự án để học nên không đặt thời hạn.

#### 1. Các bước

| Bước | Việc làm | Điều kiện để sang bước sau |
|---|---|---|
| **1A. Python: khuôn mặt** | Tìm mặt → đổi thành dãy số → so với người thân | Đạt các mức ở mục 3 |
| **1B. Python: SLAM** | Tìm điểm đặc trưng → theo dõi → kết hợp IMU → vẽ đường đi | Vẽ được đường đi, đo được sai số |
| **2. SystemC** | Mô phỏng từng khối, thử chia HW/SW | Khớp Python, chốt được cách chia |
| **3. C** | Viết bản cho ARM và bản cho FPGA | Khớp SystemC và Python |
| **4. KV260** | Đưa lên board, gắn vào robot | Robot vừa chạy vừa nhận ra người |

Phần khuôn mặt đi hết bước 1 → 3 trước, rồi lặp lại với SLAM.

#### 2. Ràng buộc cố định

**Do bạn chọn**
- Chỉ dùng camera + IMU, **không LiDAR**
- Không clone dự án trên mạng, tự viết chương trình
- Ngoại lệ mình đề xuất: dùng model AI khuôn mặt đã train sẵn, vì ảnh 4–5 người không đủ để train

**Phần cứng KV260**

| Tài nguyên | Có | Nên dùng tối đa (~75%) |
|---|---|---|
| DSP | [1.248](https://www.amd.com/en/products/system-on-modules/kria/k26.html) | ~936 |
| BRAM | 144 khối | ~108 |
| UltraRAM | 64 khối | ~48 |
| LUT | ~117.000 (theo trí nhớ, chưa xác minh) | ~88.000 |
| RAM | 4 GB | Dùng chung cho mọi thứ |

LUT và BRAM dễ hết trước: thiết kế mẫu của AMD có bộ chạy AI đã dùng khoảng 66,5% LUT và 70,5% BRAM.

**Công cụ**
- [Vitis HLS không nhận SystemC](https://docs.amd.com/r/en-US/ug1399-vitis-hls/Deprecated-and-Unsupported-Features). Vì vậy SystemC chỉ dùng để **mô phỏng**, còn bước C mới tạo ra phần cứng. Thứ tự bạn chọn là hợp lý.
- Khối phần cứng không được cấp phát bộ nhớ động, nên mọi mảng phải có kích thước cố định.
- Số thực cần đổi sang số fixed-point. Kiểu số này cần C++, nên khối FPGA sẽ là file `.cpp` viết theo lối C.

**Riêng tư:** xin phép người thân, ảnh chỉ lưu trên máy, không đưa lên GitHub.

#### 3. Mục tiêu mình đề xuất (bạn sửa được)

| Mục tiêu | Mức |
|---|---|
| Gọi đúng tên người thân | ≥ 95% |
| Nhầm người lạ thành người thân | ≤ 2% |
| Khoảng cách nhận mặt | 0,5–2 m, đủ sáng |
| Tốc độ nhận diện mặt | ≥ 10 lần/giây |
| Tốc độ SLAM | 20 khung/giây, tức ≤ 50 ms mỗi khung |
| Sai lệch giữa Python và C | ≤ 1% |

Các mức này là ước lượng ban đầu, mình sẽ chỉnh sau khi đo ở bước Python.

#### 4. Mình cần bạn chốt
1. Các mức ở mục 3 có ổn không? Nhất là **khoảng cách 0,5–2 m**.
2. Laptop chạy **Windows hay Linux**, có **webcam** không?
3. Code để trong repo **Masoi** hay tạo **repo mới**?


---

## Bạn (06:11)

Phần nào là trên phần cứng, phần nào trên phần mềm, thêm ràng buộc và thêm cào file claude. Md


---

## Claude (06:11)

Mình xem repo trước để không ghi đè gì có sẵn.

Mình đã ghi cách chia phần cứng/phần mềm và các ràng buộc vào `robot/CLAUDE.md`, rồi mở [PR nháp #1](https://github.com/vtt132109/Masoi/pull/1). Mình đang theo dõi PR này. File nằm trong thư mục riêng vì repo Masoi là game Ma Sói, và code game không bị đụng tới.

#### Chia phần cứng / phần mềm

| | Phần cứng (FPGA) | Phần mềm (ARM) |
|---|---|---|
| **Khuôn mặt** | Đổi cỡ và màu ảnh, tìm mặt (CNN), đổi mặt thành dãy số (CNN) | Đọc camera, lọc khung trùng, cắt mặt, so với người thân, đăng ký người mới |
| **SLAM** | Xử lý ảnh, tìm và mô tả đặc trưng, so khớp (nếu còn chỗ) | IMU, loại điểm sai, tính vị trí (EKF), bản đồ |
| **Robot** | – | Quyết định hướng đi |

Động cơ và dừng khẩn cấp nên dùng **vi điều khiển riêng**, để robot vẫn dừng được khi Linux bị treo.

Khối nào lặp trên từng pixel hoặc nhân-cộng nhiều thì lên phần cứng. Khối ít dữ liệu, nhiều rẽ nhánh thì để phần mềm. Đây mới là giả thuyết, sẽ chốt ở bước SystemC.

#### Ràng buộc mới thêm
- **Thời gian:** SLAM tối đa 50 ms mỗi khung, khuôn mặt tối đa 100 ms mỗi lượt, có chia nhỏ cho từng khối.
- **Tài nguyên:** cần bộ chạy AI (DPU) **nhỏ hơn B3136**, vì bản mẫu cỡ đó đã dùng 81% UltraRAM, vượt trần 75%.
- **Kích thước cố định:** tối đa 500 điểm đặc trưng và 5 khuôn mặt mỗi khung, 100 ảnh mẫu.
- **Đồng bộ:** camera và IMU phải dùng chung một đồng hồ.
- **Riêng tư:** repo này **đang công khai**, nên không đưa ảnh hay tên thật của người thân lên.

Trong file, **[Chốt]** là điều bạn đã quyết, **[Đề xuất]** là số mình đưa ra và bạn sửa được. Số LUT của KV260 vẫn chưa xác minh.

#### Còn 2 câu để bắt đầu viết Python
1. Laptop chạy **Windows hay Linux**, có **webcam** không?
2. Giữ code trong repo Masoi, hay tạo **repo riêng tư mới**? Mình khuyên tạo repo mới, vì dự án có dữ liệu khuôn mặt.

PR #1 đang chạy kiểm tra tự động (CI), chưa có kết quả. PR không bị xung đột và chưa có nhận xét nào. Nếu CI báo lỗi, mình sẽ tự xem và sửa.

Để bắt đầu viết phần nhận diện khuôn mặt bằng Python, mình vẫn cần bạn trả lời 2 câu:
1. Laptop chạy **Windows hay Linux**, có **webcam** không?
2. Giữ code trong repo Masoi (đang công khai), hay tạo **repo riêng tư mới**? Mình khuyên tạo repo mới.


---

## Bạn (06:14)

Giờ đưa t toàn bộ cuộc trò chuyện để đem qua local
