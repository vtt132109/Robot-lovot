# Robot nhận diện người thân + SLAM

Dự án **để học**. Bối cảnh đầy đủ: `docs/cuoc-tro-chuyen.md` (cuộc trò chuyện gốc) và `docs/ghi-chep.jpg` (ảnh vở). Nếu khác nhau thì file này đúng.

**Giai đoạn hiện tại: vọc vạch [Chốt].** Chỉ cần chạy được là được. Chưa so sánh, chưa cần đạt chỉ số nào, chưa làm paper. Việc đo đạc nằm ở mục "Để sau"; đừng tự kéo vào lúc này.

**Bước 1A đã xong cả 4 việc (31/12/2026).** Sang bước 1A-T chỉ khi người dùng bảo.

- Việc 1 (`python/tim_mat.py`): người dùng đã thử webcam thật, nhận ra mặt.
- Việc 2 (`python/so_mat.py`): thử 6 ảnh của 3 người, cùng người 0,437–0,843, khác người cao nhất 0,329. Ít ảnh quá nên chưa đủ để chỉnh ngưỡng. Điểm 0,437 là do một ảnh chụp nghiêng và tối.
- Việc 3 (`python/dang_ky.py`): đăng ký 5 người của bộ LFW, mỗi người 10 ảnh, lưu dãy trung bình vào `data/nguoi-than.npz`.
- Việc 4 (`python/nhan_dien.py`): so với 5 người, dưới ngưỡng thì báo "người lạ". Ngưỡng gọi tên là **0,5** (`NGUONG_GOI_TEN`), vì 0,363 làm vài người lạ bị gọi nhầm. Thử trên ảnh chưa dùng: đúng tên 115/119, không gọi sai tên ai, nhầm 0/300 người lạ. Điểm yếu: **người nhà giống nhau** (chị ruột của một người đã đăng ký được 0,47–0,51, sát ngưỡng), cần nhớ khi dùng cho gia đình thật.
  - Người dùng đã chạy webcam thật: tìm được mặt trên màn hình điện thoại, nhưng ảnh Serena Williams chụp nhiều năm sau ảnh đăng ký chỉ được 0,29 nên ra "người lạ". Thử lại theo hướng dẫn dùng ảnh cùng thời thì người dùng báo đã nhận ra. Người dùng tự đứng trước webcam thì ra đúng "người lạ". Thử tên nên dùng ảnh khoảng 2000–2006. Với gia đình thật: đăng ký bằng ảnh mới, chụp bằng chính camera của robot. Không hạ ngưỡng để chữa lỗi này.
- Việc 5 (`python/tu_nho.py`): bấm `n` để nhớ người trước webcam, máy đợi mặt đủ rõ, lấy 5 mẫu rồi hỏi tên. Lưu 5 dãy số mỗi lần nhớ vào `data/da-nho.npz`, **không lưu ảnh** (đổi mạng thì phải nhớ lại từ đầu). Xóa: `python\tu_nho.py xoa Ten`. Người dùng đã thử webcam thật: máy nhớ rồi gọi đúng tên. Lưu 5 dãy số và lấy dãy giống nhất, ngưỡng 0,5: đúng 164/169, nhầm 0/300 người lạ, ngang với một dãy trung bình (166/169). Chưa làm: tự thêm mẫu cho người quen, giới hạn 20 mẫu mỗi người.
- Việc 6 (`python/tim_diem.py`): bước đầu của phần tự đi. Đọc hình EuRoC `V1_01_easy` (camera trái, 2.912 hình 752×480, 20 hình/giây), tìm tối đa 500 điểm ORB mỗi hình rồi vẽ lên. Thử 728 hình: trung bình 493 điểm, khoảng 6 ms trên laptop. Dùng ORB của OpenCV, chưa tự viết.
- Việc 7 (`python/so_diem.py`, 01/01/2027): ghép cùng một điểm ở hai hình liên tiếp. Tự viết phép đếm bit khác nhau (Hamming), giữ cặp chọn lẫn nhau và khác tối đa 50/256 bit. Chưa tính vị trí.
  - Giống hệt OpenCV (0/63.349 cặp khác, 201 cặp hình). Chấm bằng vị trí thật của EuRoC trên 98 cặp hình mà camera dời ít nhất 2 cm: trung bình 321 cặp điểm, ít nhất 191, **92,5% khớp** (lệch dưới 3 điểm ảnh). Còn khoảng 7,5% ghép sai, để bước RANSAC loại.
  - Thời gian trên laptop: 5,9 ms, OpenCV 0,9 ms.
  - Số đo trên là lúc chưa chia ô. Từ 02/01/2027, `tim_diem.py` tìm dư 4.000 điểm rồi chia hình thành 8×5 ô, mỗi ô giữ tối đa 20 điểm rõ nhất: điểm phủ 28,8/40 ô thay vì 14,1, tỉ lệ ghép đúng 98,3% thay vì khoảng 93–95%. Đổi lại tìm điểm lâu hơn: 14,3 ms thay vì 6 ms.
- Việc 8 (`python/loai_sai.py`, 02/01/2027): bỏ cặp ghép sai bằng RANSAC tự viết (100 lần thử, mỗi lần 8 cặp, lệch tối đa 2 điểm ảnh, có sửa méo ống kính). Chưa tính vị trí.
  - Chấm bằng vị trí thật, 68 cặp hình liên tiếp, chưa chia ô: cặp đúng từ 94,6% lên **98,4%**, giữ lại 97,2% cặp đúng; OpenCV được 98,5%. Hai hình cách nhau 5 khung: 86,3% lên 94,1%, OpenCV 94,0%.
  - Thêm chia ô (48 cặp hình): sau lọc còn 281 cặp, đúng **99,5%**, ít nhất 110.
  - Thử dữ liệu giả có 10–50% cặp sai, camera đứng yên, chỉ xoay, nhìn một bức tường phẳng: phần giữ lại đúng 97,0–99,7%.
  - Khoảng 14 ms trên laptop, OpenCV 2–4 ms. Cả tìm điểm, ghép, lọc: 28,4 ms. Trên ARM sẽ chậm hơn nhiều.
- Việc 9 (`python/doc_imu.py`, 02/01/2027): đọc IMU của EuRoC (29.120 lần đo, 200 lần/giây) rồi vẽ tốc độ xoay và gia tốc dưới hình camera. Đối chiếu với vị trí thật: gia tốc trung bình 9,78 m/s², khớp trọng lực.
  - Cộng dồn tốc độ xoay trong 1 giây lệch trung bình 4,53 độ. Trừ độ lệch có sẵn của IMU (bias, lấy từ file đáp án) thì còn **0,32 độ**. Vậy phần tính vị trí phải tự ước lượng độ lệch này, không bỏ qua được.
- Việc 10 (`python/theo_doi.py`, 02/01/2027): theo dõi điểm bằng KLT tự viết (ô 21×21, hình gốc và 3 hình thu nhỏ), nhiều nhất 200 điểm mỗi hình. Dò tới rồi dò ngược để kiểm tra, sau đó lọc bằng RANSAC của việc 8. Chưa tính vị trí.
  - Chưa bù sáng thì giống OpenCV: 63 cặp hình, 7.764 điểm, một nửa số điểm lệch OpenCV dưới 0,001 điểm ảnh.
  - **Phải bù sáng:** camera EuRoC tự chỉnh sáng, có đoạn 3 hình một lần, làm mất hàng loạt điểm. Đã bù độ sáng và độ tương phản trong từng ô. Ở đoạn khó nhất, số điểm sống từ 11 hình ít nhất là 90, trước đó 7.
  - Chấm bằng vị trí thật, hai hình liên tiếp, trước khi lọc: 99,6% điểm lệch dưới 3 điểm ảnh, OpenCV 98,4%. Qua 10 hình thì sai số dồn lại, còn 73–97% tùy đoạn.
  - 4 đoạn, mỗi đoạn 200 hình: trung bình 138–188 điểm sống từ 11 hình. Mức đề ra là luôn từ 100; đoạn khó có 11% số hình chưa đạt (thấp nhất 90).
  - Chậm: khoảng 94 ms mỗi hình trên laptop, cả tìm điểm và lọc. Riêng phần dò một lượt: 51 ms, OpenCV 2,4 ms. Xoay hình 15 độ giữa hai hình thì dò sai nhiều.
- Việc 11 (`python/vi_tri_imu.py`, 02/01/2027): tính vị trí chỉ bằng IMU, **chưa ghép camera**. Mượn đáp án của EuRoC làm chỗ bắt đầu (vị trí, hướng, vận tốc) và độ lệch sẵn của IMU (bias). Robot thật không có hai thứ này, phải tự ước lượng.
  - Lệch so với vị trí thật, trung vị của 30 lần chạy:

    | Sau | Đã trừ bias | Không trừ bias |
    | --- | --- | --- |
    | 0,5 giây | 1,1 cm, 0,16 độ | 8,4 cm, 2,28 độ |
    | 1 giây | 4,0 cm, 0,31 độ | 39,3 cm, 4,59 độ |
    | 2 giây | 16,4 cm, 0,64 độ | 2,0 m, 9,06 độ |
    | 5 giây | 1,4 m, 1,61 độ | 21,4 m, 22,25 độ |

  - Thử dữ liệu giả có lời giải đúng (đi vòng tròn 10 giây, đứng yên): lệch 0,01 mm và 0.
  - Rất nhẹ: khoảng 0,35 ms cho 10 lần đo giữa hai hình, trên laptop.
- Việc 12 (`python/ghep.py`, 02/01/2027): **ghép camera với IMU** bằng MSCKF tự viết (cửa sổ 11 hình, dùng điểm của việc 10). Không mượn đáp án: đứng yên 4 giây đầu để tự tìm hướng và bias, đáp án chỉ để chấm.
  - Cả bài `V1_01_easy`, đi 58,6 m: sai số cả đường đi **9,5 cm**, chỗ lệch nhất 20 cm. Mức đề ra là dưới 50 cm.
  - Thử làm khó trên 1.500 hình đầu (bình thường khoảng 6 cm): bịt camera 3 giây cứ mỗi 25 giây thì 11,2 cm; chỉ còn 15% số điểm 7,8 cm; 20% điểm dò sai 6,8 cm; 20% điểm nằm trên vật đang chạy 6,2 cm.
  - **Giờ camera và IMU phải khớp:** lệch 5 ms thì 7,2 cm, lệch 20 ms thì 18,8 cm.
  - Nhớ ít hình hơn thì kém hơn: 6 hình được 11,4 cm, 11 hình được 7,8 cm (2.500 hình đầu).
  - Hướng nghiêng lệch đáp án khoảng 2,5 độ gần như cố định. Nhóm OpenVINS cũng báo [hướng trong đáp án của bài này không chính xác](https://docs.openvins.com/gs-datasets.html), nên chưa chấm được phần hướng.
  - Riêng phần ghép: khoảng 14 ms mỗi hình trên laptop. Cộng theo dõi điểm thì hơn 100 ms, chưa chạy kịp 20 hình/giây.
  - **Thử thêm hai bài bay nhanh hơn (02/01/2027):** `V1_02_medium` 8,6 cm, `V1_03_difficult` 7,7 cm, không đổi thuật toán. Chạy: `python\ghep.py V1_02_medium`. Nhưng bay nhanh thì khớp giờ phải chặt hơn: bài khó lệch 5 ms là 18–24 cm, 10 ms là 65–71 cm, 20 ms thì hỏng. Bảng đầy đủ: N2 trong `docs/ke-hoach-chi-tiet.md`.
  - **Chưa chắc:** mới thử ba bài trong cùng một phòng. Robot bánh xe chạy thẳng đều khó hơn nhiều (mục Chưa chốt, encoder).
- **Nhận lại chỗ cũ** (`python/cho_cu.py`, 02/01/2027): cứ 0,3 m hoặc 15 độ thì nhớ một mốc, gặp lại mốc cũ thì tính chỗ đứng rồi kéo vị trí về. Sai số ba bài: 8,9 → 6,6 cm, 8,7 → 7,1 cm, 9,1 → 9,5 cm (bài khó không được lợi). Không nhận nhầm lần nào, nhưng bỏ sót nhiều. Bản C (`c/cho_cu.c`) giống Python, trên ARM của PYNQ-Z1 mỗi mốc 0,4 đến 0,5 giây, lâu nhất 1,2 giây, nên phải ở luồng riêng. Tắt máy bật lại thì đọc bản đồ cũ (`data/cho-da-nho.bin`), 7 đến 9 giây là biết mình ở đâu. Hai chỗ giống hệt nhau: 24 phòng giả, không nhầm phòng nào; phòng tường trơn thì hay không tìm ra chỗ. Chi tiết: N6, P1, P2 và P7 trong `docs/ke-hoach-chi-tiet.md`.

Cài lại từ đầu: `python -m venv .venv`, rồi `.venv\Scripts\python.exe -m pip install -r requirements.txt`. Tải [`face_detection_yunet_2026may.onnx`](https://github.com/opencv/opencv_zoo/tree/main/models/face_detection_yunet) vào `models/` (OpenCV 5 nên dùng bản này, không dùng bản `2023mar`), cùng [`face_recognition_sface_2021dec.onnx`](https://github.com/opencv/opencv_zoo/tree/main/models/face_recognition_sface). Chạy: `.venv\Scripts\python.exe python\tim_mat.py` (tương tự với `so_mat.py`, `dang_ky.py`, `nhan_dien.py`, `tu_nho.py`).

Ảnh thử việc 2 (NASA, phạm vi công cộng, để trong `data/anh-thu/`), lấy từ Wikimedia Commons, bề ngang 960:

- `collins_1.jpg`: Eileen Collins, early NASA portrait.jpg
- `collins_2.jpg`: Commander Eileen Collins - GPN-2000-001177.jpg
- `jemison_1.jpg`: Mae Jemison - Official portrait of 1987 astronaut candidate.jpg
- `jemison_2.jpg`: Mae Carol Jemison.jpg
- `ride_1.jpg`: Sally Ride (1984).jpg
- `ride_2.jpg`: Ride on the Flight Deck - GPN-2000-001083.jpg

Ảnh việc 3 và 4 lấy từ bộ LFW ([lfw.tgz](https://ndownloader.figshare.com/files/5976018), 181 MB, SHA-256 `055f7d9c632d7370e6fb4afc7468d40f970c34a80d4c6f50ffec63f5a8d536c0`):

- `data/nguoi-than/<tên>/`: ảnh số 0001–0010 của Andre_Agassi, Jennifer_Capriati, Lleyton_Hewitt, Serena_Williams, Tiger_Woods.
- `data/anh-kiem-tra/<tên>/`: ảnh số 0011–0015 của 5 người đó; `data/anh-kiem-tra/nguoi-la/`: 20 người khác, mỗi người ảnh số 0001.

Ghi chú 33 bài báo: `data/papers/TOM-TAT.md` (chỉ có trên máy, không commit). Mã như "S02 tr. 9" bên dưới là bài và trang trong file đó.

**[Chốt, 31/12/2026] Thầy muốn làm một con robot giống LOVOT, chạy trên KV260.** Cách LOVOT hoạt động: `docs/nghien-cuu-lovot.md`. Phạm vi: xem mục "Làm giống LOVOT trên KV260".

Mục tiêu: robot chạy lòng vòng, nhận ra 4–5 người thân, báo "người lạ" với người khác, và tự biết vị trí bằng camera + IMU.

Ký hiệu: **[Chốt]** = người dùng đã quyết định · **[Đề xuất]** = chưa được xác nhận, sửa được.

## Làm giống LOVOT trên KV260

[Chốt] theo người dùng, 31/12/2026:

- Giống về **chức năng**, không cần giống hình dáng.
- Bắt buộc trước mắt: **mức 1 (nhận người)** và **mức 2 (tự đi)**. Mức 3 để sau.
- Cảm biến: bắt đầu với **camera + IMU**. Camera đo khoảng cách để sau, chưa cần.
- Không có hạn. Khung và động cơ sẽ được cấp sau.

| Mức | Chức năng | Làm trên KV260 thế nào [Đề xuất] |
| --- | --- | --- |
| 1 | Tìm mặt, nhận người quen, báo người lạ | DPU chạy mạng, ARM so dãy số. Bản Python đã xong |
| 1 | Tự nhớ người mới, mỗi người vài dãy số | ARM. Chưa có cảm biến chạm thì dùng phím bấm thay |
| 2 | Camera và IMU đo cùng lúc | Khối FPGA tự viết |
| 2 | Tự biết vị trí, làm bản đồ | FPGA tìm và theo dõi điểm, ARM chạy EKF |
| 2 | Đi lại, tránh vật cản, tự về chỗ sạc | Chờ có khung và động cơ; vi điều khiển riêng lái động cơ |
| 3 | Mắt màn hình, tiếng kêu, phản ứng khi được chạm | Để sau |

Thứ tự việc trên laptop trong lúc chờ phần cứng [Đề xuất]:

1. Tự nhớ người mới (Python, webcam): đã xong, `python/tu_nho.py` (việc 5).
2. Tự train mạng embedding (bước 1A-T): đã train xong 40 vòng trên server 02/01/2027, mạng chạy được nhưng còn kém SFace.
3. Đưa phần khuôn mặt qua SystemC rồi C. Phần chuẩn bị đã xong (mục "Để sau"), đã cài SystemC. Phần SystemC đã xong 01/01/2027: đổi xám + làm mờ (`xam_mo.cpp`), đổi cỡ (`doi_co.cpp`), giả lập DPU và ARM (`gia_lap.cpp`), ghép cả dây chuyền (`day_chuyen.cpp`), đều trong `systemc/`. Phần C: đã xong đổi xám + làm mờ (`c/xam_mo.c`) và đổi cỡ (`c/doi_co.c`), đều đã chạy trên laptop và ARM của PYNQ-Z1. Chưa lên FPGA.
4. SLAM camera + IMU bằng Python với bộ dữ liệu EuRoC, không cần robot.

**Thứ tự làm tiếp [Đề xuất, 02/01/2027]:** làm phần rủi ro trước, chưa mài kỹ thêm các khối nhỏ.

1. Chọn cách train không bị sập, rồi train đủ vòng: đã xong 02/01/2027 (bước 1A-T).
2. Đưa khối đổi xám + làm mờ lên FPGA của PYNQ-Z1 bằng HLS, đo tài nguyên và thời gian thật: đã xong 02/01/2027, chạy trên board giống hệt Python, 3,24 ms (ARM 14,3 ms), 7,7% LUT. Từng bước và số đo: phần F của `docs/ke-hoach-chi-tiet.md`.
3. Viết phần theo dõi điểm bằng KLT: đã xong (việc 10), gần đạt mức mỗi hình có ít nhất 100 điểm đã sống từ 11 hình.
4. Tính vị trí chỉ bằng IMU, bắt đầu từ vị trí và độ lệch đúng của EuRoC: đã xong và đạt (việc 11). Mức đề ra là khoảng 2 cm sau 0,5 giây, 7 cm sau 1 giây.
5. Ghép hai phần thành MSCKF: đã xong và đạt (việc 12), sai số 7,7 đến 9,5 cm trên ba bài. Mức đề ra là dưới 0,5 m.
6. Thử mạng ở dạng số nguyên (INT8) bằng Python: đã xong (bước 1A-T). Thử nhận mặt với ảnh mặt thu nhỏ: đã xong (mục Cảm biến).
7. Kế hoạch sau đó: phần P của `docs/ke-hoach-chi-tiet.md`.

- **Chưa biết có kịp giờ không:** tìm điểm, ghép, lọc trên laptop mất 28,4 ms. Nhân 20 như cách ước lượng ARM thì khoảng 570 ms, trong khi mức là 50 ms. Đây là code Python và ước lượng rất thô; phải viết bằng C rồi đo trên ARM mới biết.
- **Giới hạn:** LOVOT 3.0 có máy tính tới 100 TOPS. DPU B4096 ở 275 MHz chỉ khoảng 1,1 TOPS, B1152 khoảng 0,3 TOPS (tự tính: số phép tính mỗi nhịp × tần số), nên phải dùng mạng nhỏ hơn.
- **Rủi ro khi chỉ có camera + IMU:** định vị kém khi tối hoặc nhìn tường trơn, và khó thấy vật cản như kính hay chân ghế mảnh. Vì vậy vẫn cần cảm biến khoảng cách rẻ tiền để tránh va chạm (mục Cảm biến).

### Phương án rẻ hơn, không dùng Jetson [Đề xuất, 01/01/2027]

Chỉ là hướng sau này. **Với thầy vẫn làm trên KV260.** Giá tra lúc 10–12/2026 và đang biến động, xem lại trước khi mua.

| Board | Sức AI lý thuyết | Giá (USD) | Ghi chú |
| --- | --- | --- | --- |
| KV260, DPU B4096 | khoảng 1,2 TOPS (tự tính) | 315–400 (tra 01/01/2027) | Có FPGA để tự làm mạch |
| Orange Pi 5 (RK3588S, 4 GB) | 6 TOPS | khoảng 126 | **Nghiêng về cái này** |
| Raspberry Pi 5 (2 GB) + AI HAT+ | 13 TOPS | 77,5 + 70 | Ít bộ nhớ |

- Chạy thật không chênh nhiều như TOPS: MobileNetV2 đạt khoảng 459 hình/giây trên RK3588 (1 nhân AI, [bảng Rockchip](https://github.com/airockchip/rknn_model_zoo)), 337 trên KV260 (bảng AMD). Hai hãng đo khác cách.
- Hai board sau không có FPGA nên không dùng lại được khối mạch tự viết. Chưa tìm thấy số đo SLAM chạy nhanh bao nhiêu trên RK3588.
- Thân máy: bỏ tay, sừng, cảm biến chạm khắp người, chỉ giữ 2 bánh xe.

## Cách làm việc

- Trả lời bằng tiếng Việt, dễ hiểu. Không hiểu gì thì hỏi, không tự đoán.
- [Chốt] Mỗi tuần người dùng báo cáo với thầy. Cuối mỗi buổi làm việc, ghi việc đã làm trong ngày vào `docs/nhat-ky.md` (làm gì, kết quả đo, vướng mắc, chưa làm gì) để sau này viết báo cáo.
- [Chốt] Thứ tự: **Python → SystemC → C → KV260** (KV260 là tương lai). Không nhảy bước.
- [Chốt] Trong lúc chờ KV260 thì dùng board **PYNQ-Z1** (xem mục "Board tạm: PYNQ-Z1").
- [Chốt] Không clone dự án trên mạng về dùng. Tự viết; mã nguồn mở chỉ để so sánh kết quả.
- [Chốt] Ngoại lệ: dùng model khuôn mặt đã train sẵn (YuNet tìm mặt, SFace tạo embedding) để có hệ chạy được.
- [Chốt] Sau đó **tự train một mạng embedding**, theo yêu cầu của thầy (xem bước 1A-T). Lúc này chỉ cần train được và chạy được; so sánh với SFace để sau.
- "Chạy trước, đọc hiểu sau": code phải chạy được ngay, chú thích gần như từng dòng và giải thích cả cú pháp.
- [Chốt] Làm phần khuôn mặt đi hết Python → SystemC → C, rồi lặp lại với SLAM.

## Bước 1A: khuôn mặt bằng Python [Chốt]

| # | Việc                                                     | Xong khi                                                         |
| - | -------------------------------------------------------- | ---------------------------------------------------------------- |
| 1 | Mở webcam, tìm mặt bằng YuNet                            | Thấy khung quanh mặt                                             |
| 2 | Căn thẳng mặt, tạo embedding bằng SFace                  | Hai ảnh cùng người giống nhau hơn hai ảnh khác người             |
| 3 | Đăng ký 5 người công khai, 5–10 ảnh mỗi người            | Mỗi người có một embedding trung bình                            |
| 4 | So với 5 người, báo tên hoặc "người lạ"                  | Gọi đúng tên với vài ảnh thử, chạy được trên webcam              |

- [Chốt] **5 người trong bộ ảnh công khai đóng vai người thân**, không cần chụp người nhà. Khi đưa lên robot cho người thân thật thì phải đăng ký và chỉnh ngưỡng lại.
- Ngưỡng: bắt đầu từ 0,363, thấy nhầm thì chỉnh tay. Việc 4 đã chỉnh lên 0,5.
- [Đề xuất] Thử webcam: người dùng đứng trước camera phải ra "người lạ"; đưa ảnh của 5 người kia lên màn hình để thử báo tên.

## Bước 1A-T: tự train mạng embedding

[Chốt] Có bước này, train trên server thầy cho mượn, bắt đầu sau khi 1A chạy được. Các chi tiết bên dưới là [Đề xuất].

| # | Việc                                                              | Xong khi                                                  |
| - | ----------------------------------------------------------------- | --------------------------------------------------------- |
| 1 | Chọn bộ ảnh công khai cỡ 490 nghìn ảnh (như CASIA-WebFace)         | Biết rõ nguồn tải và được phép dùng để học                |
| 2 | Tự viết mạng MobileFaceNet, loss ArcFace và vòng lặp train         | Chạy thử được trên một phần nhỏ dữ liệu                   |
| 3 | Train trên server, lưu lại cài đặt của từng lần                    | Loss giảm, lưu được model                                 |
| 4 | Thay SFace bằng mạng tự train, giữ nguyên phần còn lại             | Chạy được, gọi đúng tên với vài ảnh thử                   |

- **Việc 2 đã xong 01/01/2027:** `python/mang_mat.py` (MobileFaceNet bản ReLU, 1,0 triệu tham số, và ArcFace), `python/train_mat.py` (vòng lặp train), `python/cat_mat_lfw.py` (cắt mặt LFW để thử).
  - Chạy thử trên RTX 3050 với 153 người, 4.130 ảnh: 50 vòng hết khoảng 5 phút, loss từ hơn 40 xuống gần 0. Nhận đúng 41% cặp cùng người trên 300 người chưa thấy bao giờ, khi cho phép nhầm 1% cặp khác người. SFace được 98,5% với cùng cách chấm. Mạng thử này quá ít dữ liệu, **không dùng cho robot**.
  - Số vòng và tốc độ học ảnh hưởng nhiều: tốc độ 0,02 mà chỉ 15 vòng thì được 7%. Lên bộ lớn phải thử lại hai mức này.
  - Tắt ngang rồi train tiếp được. Phần đổi sang `.onnx` (việc 4) đã viết: `python/doi_onnx.py`. Phần đọc VFace10K đã viết: `python/tach_vface.py`, tách file `.lmdb` thành mỗi người một thư mục.
  - **Đo trên server 01/01/2027:** VFace10K (452.454 ảnh, 10.000 người), lô 512, 1 vòng hết 175 giây, khoảng 2.590 ảnh/giây, dùng 8,7 GB bộ nhớ card. Vậy 40 vòng khoảng 2 tiếng. Ngày 02/01/2027 train thật hai lần đầu đều hỏng (mạng bị sập), lần ba thì được.
  - **Thử riêng từng cách sửa (02/01/2027):** mỗi lần chỉ đổi một chỗ, cùng lịch 40 vòng, dừng ở vòng 7.

    | Cách sửa | Nhận đúng ở vòng 7 | Khác người giống nhau |
    | --- | --- | --- |
    | Chưa sửa | 23,0% | 0,97 (sập) |
    | Hệ số phóng to của ArcFace 32, không phải 64 | 82,4% | **0,06** |
    | Chặn mỗi bước sửa ở mức 5 | **84,2%** | 0,12 (giữa chừng lên 0,60) |
    | Ghìm các con số trong mạng chặt hơn | 76,9% | 0,55 |
    | Coi phần phạt là số cố định, như code gốc của nhóm ArcFace | 74,6% | 0,09 |
    | Không phạt trong 2 vòng đầu (vòng 8) | 78,9% | 0,11 |
    | Góc phạt 0,45 | 61,9% | 0,85 (gần sập) |
    | 4 lớp cuối tính bằng số 32 bit | 43,5% ở vòng 5 | 0,95 (sập) |

    **Đã đặt hệ số 32 làm mặc định**, vì ổn định nhất từ đầu tới cuối và là cách duy nhất đã train đủ 40 vòng. Cách chặn ở mức 5 ngang ngửa (`--chan 5`), chưa thử ghép hai cách. Mỗi cách chỉ chạy một lần nên chênh 1–2 điểm chưa nói lên gì. Các lựa chọn còn lại đã bỏ khỏi code, xem lại ở commit `3b6d164`.
  - **Đã train đủ 40 vòng với hệ số 32 (02/01/2027):** nhận đúng **91,2%** (cho nhầm 1%, 300 người chưa thấy), SFace 98,5%. Không bị sập. Từ vòng 24 trở đi gần như không tăng nữa. Khoảng 2 tiếng 5 phút.
  - **Việc 4 đã xong:** đổi sang `models/mat_tu_train.onnx` (4,0 MB, SFace 38,7 MB) rồi thử gọi tên 5 người, 144 ảnh, 300 người lạ:

    | Mạng | Ngưỡng | Đúng tên | Gọi sai tên | Nhầm người lạ |
    | --- | --- | --- | --- | --- |
    | SFace | 0,5 | 140/144 | 0 | 1/300 |
    | Tự train | 0,5 | 118/144 | 0 | 0/300 |
    | Tự train | 0,42 | 135/144 | 0 | 4/300 |

    Ngưỡng 0,42 chọn trên chính 300 người lạ này nên số có phần đẹp hơn thật. Ngưỡng dùng thật chưa chốt. `nhan_dien.py` và `tu_nho.py` vẫn dùng SFace.
  - **Lệnh so các mạng (02/01/2027):** `python/thu_mang.py <file .onnx>`, gọi tên 5 người công khai và 300 người lạ, luôn có SFace. Nhóm người lạ A để chọn ngưỡng, nhóm B để chấm.
  - **Biến đổi ảnh khi train:** `train_mat.py --bien-doi`, mặc định tắt. Thử trên bộ nhỏ LFW, 50 vòng, hai cặp: 37,6–39,2% lên 49,9–50,0%. Trên VFace10K, 40 vòng (02/01/2027): 91,2% lên **94,6%**, giả lập 8 bit 85,3% lên **93,4%**, ngưỡng 0,5 gọi đúng tên 132/144, nhầm 0/300 người lạ. File `models/mat_bien_doi.onnx`, tốt nhất trong các mạng tự train. Từ nay train nên bật. Thử 5.744 người lạ: ngưỡng 0,39 nhầm 1,4%, đúng tên 143/144; ngưỡng 0,42 nhầm 0,6%, đúng 139/144. Ngưỡng chưa chốt, bảng ở P3 trong `docs/ke-hoach-chi-tiet.md`.
  - **Thử 8 bit (`python/thu_int8.py`, 02/01/2027):** giả lập cách làm tròn của DPU trên mạng 40 vòng, chưa chạy DPU thật.

    | Dạng của mạng | Nhận đúng (cho nhầm 1%) |
    | --- | --- |
    | Số thực 32 bit | 91,2% |
    | 8 bit, đổi thẳng | 4,1% |
    | 8 bit, cân bằng kênh | 83,6% |
    | 8 bit, cân bằng kênh + bù trung bình | **85,3%** |

    Đổi thẳng bị hỏng vì các kênh trong một lớp to nhỏ chênh nhau hàng nghìn lần mà phải dùng chung một mức làm tròn. Hai cách sửa lấy từ [Data-Free Quantization](https://arxiv.org/abs/1906.04721), không cần train lại. Muốn mất ít hơn 6 điểm phần trăm thì phải train thêm một đoạn ở dạng 8 bit, chưa làm.
- **Đã train 10 vòng trên VFace100K (02/01/2027, khoảng 5 tiếng):** nhận đúng **93,2%** (mạng cũ 91,2%), giả lập 8 bit còn 91,4% (mạng cũ 85,3%), ngưỡng 0,5 gọi đúng tên 130/144 (mạng cũ 118, SFace 140), nhầm 0/300 người lạ. File `models/mat_vface100k.onnx`. Nay đã thua mạng có biến đổi ảnh ở trên. Mạng nào cho KV260 thì chưa chốt. Bảng ở phần T của `docs/ke-hoach-chi-tiet.md`.
- **5 người đóng vai người thân không phải là dữ liệu train.** Train cần bộ lớn có hàng nghìn người; mạng train trên ít người kém hơn hẳn (A7 tr. 6, 8).
- Chỉ tự train phần embedding, vẫn tìm mặt bằng YuNet.
- Cân nhắc bản dùng ReLU cho dễ đưa lên phần cứng: LFW 99,15% so với 99,28% (A5 tr. 7).
- **Server chỉ chứa bộ ảnh công khai, code và model.** Không đưa ảnh hay embedding của người thân lên server.

## Để sau [Chốt là chưa làm bây giờ]

**Trước khi sang SystemC (phần khuôn mặt): đã xong 31/12/2026.**

- `python/khoi_anh.py`: tự viết khối đổi xám, làm mờ 3×3, đổi cỡ, chỉ dùng số nguyên. Chạy file này để so với OpenCV: đổi xám và làm mờ giống hệt, đổi cỡ lệch nhiều nhất 1/255.
- `python/do_khoi.py`: lưu dữ liệu mẫu vào `data/mau/` (`.vao.bin`, `.ra.bin`, `mo-ta.txt`, `thoi-gian.csv`) và đo thời gian. Ảnh mẫu là `collins_1.jpg` (NASA), không dùng mặt người thân. Bản SystemC và C đọc `.vao.bin` rồi so với `.ra.bin`.

| Khối | Dự định chạy ở | Laptop, thường gặp (ms) | Byte vào | Byte ra |
| --- | --- | --- | --- | --- |
| Đổi cỡ 640×480 → 320×240 (tự viết) | HW | 8,2 | 921.600 | 230.400 |
| Đổi xám 640×480 (tự viết) | HW | 3,3 | 921.600 | 307.200 |
| Làm mờ 640×480 (tự viết) | HW | 3,4 | 307.200 | 307.200 |
| Tìm mặt 640×480, gồm cả NMS | HW (DPU) + SW | 6,5 | 921.600 | 60 |
| Căn thẳng mặt | SW | 0,04 | 921.600 | 37.632 |
| Embedding (SFace) | HW (DPU) | 6,0 | 37.632 | 512 |
| So với 5 người | SW | 0,02 | 512 | 20 |

- **Công cụ SystemC** (31/12/2026): Ubuntu 24.04 trong WSL, tên `Lovot`, nằm ở `D:\WSL\Lovot`, có g++ 13.3 và SystemC 2.3.4. Luôn gọi bằng `wsl -d Lovot`.
  - Cài lại: `wsl --install Ubuntu-24.04 --name Lovot --location D:\WSL\Lovot --no-launch`, rồi `wsl -d Lovot -u root -- bash -c "apt-get update && apt-get install -y g++ libsystemc-dev"`.
  - Chạy thử, đứng ở thư mục dự án: `wsl -d Lovot -- bash -c "g++ systemc/vi_du.cpp -o /tmp/vi_du -lsystemc && /tmp/vi_du"`.
- **Khối SystemC đầu tiên: đổi xám + làm mờ** (`systemc/xam_mo.cpp`, 01/01/2027). Giống hệt Python từng điểm (0/307.200 điểm lệch), thử thêm ảnh ngẫu nhiên, trắng hết và kẻ sọc cũng vậy.
  - Chạy: `wsl -d Lovot -- bash -c "g++ -O2 systemc/xam_mo.cpp -o /tmp/xam_mo -lsystemc && /tmp/xam_mo"`. Phải biên dịch lại mỗi lần, vì `/tmp` bị dọn khi WSL tắt.
  - Thời gian giả lập cho ảnh 640×480: 3,08 ms ở 100 MHz, 1,54 ms ở 200 MHz. Hai khối chạy cùng lúc nên gần bằng thời gian của một khối; chạy lần lượt thì khoảng 6,2 ms.
  - Khối làm mờ chỉ nhớ 2 hàng ảnh (1.280 byte), không nhớ cả ảnh (307.200 byte).
  - Giả định mỗi khối xử lý 1 điểm mỗi nhịp và bộ nhớ luôn đưa kịp dữ liệu. Nếu thực tế chậm hơn 65% (mức xấu nhất ở bài D2) thì khoảng 5,1 ms ở 100 MHz.
- **Khối SystemC thứ hai: đổi cỡ** (`systemc/doi_co.cpp`, 01/01/2027). Chạy giống khối trên, thay `xam_mo` bằng `doi_co`. Giống hệt Python; thử 6 cỡ ảnh × 4 loại ảnh đều đúng.
  - Chỉ nhớ 1 hàng ảnh (640 điểm × 3 byte = 1.920 byte). Vị trí các điểm tính sẵn thành bảng, không phải chia lúc chạy.
  - Chỉ thu nhỏ được, không phóng to (code tự báo lỗi khi biên dịch).
  - Thời gian giả lập: 3,07 ms ở 100 MHz, ảnh ra cỡ nào cũng gần như vậy vì phải đọc hết ảnh vào. Nằm trong mức 5 ms, nhưng nếu thực tế chậm hơn 65% thì thành 5,07 ms, vượt nhẹ; nên nhắm 200 MHz (khoảng 1,5 ms).
  - Bộ dò lỗi: dùng `-fsanitize=undefined`. Đừng dùng `-fsanitize=address`, nó báo lỗi giả với SystemC.
- **Khối SystemC thứ ba: giả lập thời gian DPU và ARM** (`systemc/gia_lap.cpp`, 01/01/2027). Chạy giống các khối trên, thay tên bằng `gia_lap`, không cần dữ liệu mẫu. Khối chỉ đợi đúng thời gian ước lượng và xếp hàng từng việc, không tính kết quả thật.

  | Việc (ms) | Mức plan | B512, 300 MHz | B512 xấu nhất | B1152, 275 MHz | B1152 xấu nhất |
  | --- | --- | --- | --- | --- | --- |
  | Tìm mặt (YuNet 640×480) | 30 | 20,4 | **33,6** | 9,9 | 16,3 |
  | Embedding mỗi mặt (SFace) | 20 | 18,9 | **31,2** | 9,2 | 15,1 |

  - ARM 1 nhân, 2 mặt: lọc khung + căn mặt 6,8 ms (xấu nhất **11,2**, mức 10); so với 5 người 0,8 ms (xấu nhất 1,3).
  - "Xấu nhất" là nhân 1,65 (bài D2 tr. 12). Số in đậm là vượt mức.
  - **Nhận xét:** B512 sát mức, không còn dư; B1152 dư nhiều. Chưa giả lập B4096, cỡ sẽ thử trước (mục Tài nguyên).
  - Cách ước lượng DPU: số phép tính (tự đếm từ file ONNX: YuNet 0,516 tỉ, SFace 1,148 tỉ) chia cho tốc độ lý thuyết × hiệu suất. Hiệu suất tự tính từ [bảng AMD đo trên KV260](https://github.com/Xilinx/Vitis-AI/blob/v2.5/model_zoo/README.md) với B4096: MobileNetV1 39,5% (giống SFace), MobileNetV2 16,5% (giống YuNet).
  - Cách ước lượng ARM: số đo laptop × 20. Board dùng Cortex-A53 trong [bảng của OpenCV](https://github.com/opencv/opencv_zoo/blob/main/benchmark/README.md) chậm hơn laptop này khoảng 11–21 lần.
  - Chưa chắc: B512/B1152 có cùng hiệu suất với B4096 không; một mạng tìm mặt khác trong bảng AMD chỉ đạt 8%. Cột SFace coi như chạy hết trên DPU, mà điều này **nhiều khả năng sai** (mục Nhận diện khuôn mặt). Có KV260 thì đo lại và sửa số trong `systemc/gia_lap.h`.
- **Ghép cả dây chuyền khuôn mặt** (`systemc/day_chuyen.cpp`, 01/01/2027). Chạy giống các khối trên, thay tên bằng `day_chuyen`. Thứ tự: đổi cỡ → tìm mặt → lọc khung, căn mặt → embedding tối đa 2 mặt → so với 5 người. Khối đổi cỡ chạy thật từng điểm ảnh, DPU và ARM chỉ giả lập thời gian.

  | Một lượt có 2 mặt (ms, mức 100) | Bình thường | Xấu nhất (× 1,65) |
  | --- | --- | --- |
  | B512, tìm mặt trên ảnh 640×480 | 68,9 | **113,6** |
  | B512, tìm mặt trên ảnh 320×240 | 53,6 | 88,4 |
  | B1152, tìm mặt trên ảnh 640×480 | 38,9 | 64,2 |
  | B1152, tìm mặt trên ảnh 320×240 | 31,5 | 52,0 |

  - **Nhận xét:** 7/8 trường hợp nằm trong 100 ms. B512 chỉ an toàn khi thu nhỏ ảnh trước khi tìm mặt. Chưa thử YuNet ở 320×240 có còn thấy mặt ở xa không, nên chưa chốt.
  - Nặng nhất là embedding: với B512 là 37,8 trong 68,9 ms.
  - **Chưa tính:** đọc camera, Linux, và phần SLAM chạy cùng lúc. Trong bài S04 tr. 10, phần ngoài mạng chiếm 133 trong 206 ms, nên số thật có thể cao hơn nhiều.
  - File `.h` chứa khối dùng chung (`chung.h`, `doi_co.h`, `gia_lap.h`), file `.cpp` là chương trình chạy.
- **Phần tự đi bằng SystemC: thu nhỏ hình và dò điểm KLT** (`systemc/thu_nho.cpp`, `systemc/klt.cpp`, 02/01/2027). Giống hệt bản Python số nguyên (`python/klt_nguyen.py`), 562 điểm, 0 số lệch. Dữ liệu mẫu tạo bằng `python/do_klt.py`.
  - Bản số nguyên chạy cả việc 12 sai 9,3 cm (bản cũ 9,5 cm), dời nhiều nhất 10 lần, dừng ở 0,03 điểm ảnh. `theo_doi.py` vẫn dùng bản cũ.
  - Ước lượng cho 200 điểm ở 200 MHz, 8 điểm ảnh mỗi nhịp, làm xen kẽ 3 điểm: 2,1 đến 2,5 ms, xấu nhất 4,1 ms (mức 5 ms). Một điểm ảnh mỗi nhịp thì khoảng 20 ms, không kịp.
  - Bản C (`c/klt.c`) cũng giống hệt Python. 200 điểm: laptop 4,0 đến 4,6 ms, ARM của PYNQ-Z1 108 đến 123 ms (OpenCV trên ARM đó 294 đến 401 ms). Biên dịch phải có `-ffp-contract=off`, không thì ARM của KV260 có thể ra lệch Python.
  - **Đã chạy trên FPGA của PYNQ-Z1** (`hls/klt.cpp`, `pynq/thu_klt.ipynb`): giống hệt Python 150/150 lần, **4,1 đến 5,5 ms** ở 100 MHz, chiếm 45% LUT, 78% DSP. Bản C dùng 2 nhân ARM: 48 đến 62 ms.
  - Cho chip KV260: kịp 200 MHz, 24.535 LUT (21%), 165 DSP (13%), ước 2,1 đến 2,7 ms. Cộng DPU B4096 thì khoảng 65% LUT, 70% DSP.
  - **[Chốt, 02/01/2027]** Dò điểm ở FPGA, thu nhỏ hình ở ARM (3,7 ms trên PYNQ-Z1), giữ bản C để đối chiếu.
  - Bảng đầy đủ: phần K của `docs/ke-hoach-chi-tiet.md`.
- **Khối tìm góc FAST** (`python/tim_goc.py`, `systemc/tim_goc.cpp`, `c/tim_goc.c`, 02/01/2027). Ba bản giống hệt nhau và giống OpenCV. SystemC ước 3,66 ms ở 100 MHz; bản C trên ARM của PYNQ-Z1 mất trung bình 0,38 giây (trước khi thêm bước loại sớm: 1,2 giây), nên khối này phải ở FPGA. Thay ORB bằng FAST thì việc 12 sai 11,03 cm (ORB 9,5) ở bài dễ, 8,0 cm (ORB 8,6) ở bài vừa. `theo_doi.py` vẫn dùng ORB. Chưa đưa lên FPGA.
- **Phần ghép camera + IMU bằng C** (`c/ghep.c`, 02/01/2027), gồm cả lọc điểm sai. Giống Python trên cả ba bài (lệch chưa tới một phần tỉ cm). Từ N7, mỗi hình chỉ xét 12 điểm (`DIEM_MOI_HINH`, ở cả hai bản): ARM của PYNQ-Z1 trung bình 18 đến 25 ms, lâu nhất 34 ms. Từ P1, chạy chậm thì nhớ hình thưa ra. Sai số ba bài giờ là 8,9, 8,7 và 9,1 cm; các số của việc 12 ở trên đo trước hai chỗ sửa này. Mức trên KV260 là 20 ms, chưa đo được. Chi tiết: N5, N7 và P1 trong `docs/ke-hoach-chi-tiet.md`.
- **Cả phần tự đi trong một chương trình C** (`c/tu_di.c`, 02/01/2027): thu nhỏ, KLT, lọc, FAST, ghép IMU, nhận lại chỗ cũ. Sai số ba bài 9,5, 8,4 và 9,6 cm, ngang Python. Trên ARM của PYNQ-Z1 mỗi hình khoảng 520 ms (FAST 383, KLT 104), nên hai khối đó phải ở FPGA. Chi tiết: P6 trong `docs/ke-hoach-chi-tiet.md`.
- **Khối C đầu tiên: đổi xám + làm mờ** (`c/xam_mo.c`, 01/01/2027). Giống hệt Python từng điểm (0/307.200 điểm lệch), thử thêm 7 loại ảnh khác cũng vậy.
  - Chạy: `wsl -d Lovot -- bash -c "gcc -O2 c/xam_mo.c -o /tmp/xam_mo_c && /tmp/xam_mo_c"`.
  - Thời gian trên laptop: đổi xám 0,22 ms, làm mờ 0,51 ms, cả hai 0,73 ms.
  - Trên ARM của PYNQ-Z1 (1 nhân Cortex-A9), cũng giống hệt Python: 6,92 + 11,90 = **18,8 ms** với `-O2`, 3,66 + 10,5 = **14,2 ms** với `-O3 -mcpu=cortex-a9 -mfpu=neon`. Mức dành cho xử lý ảnh + đặc trưng của SLAM là 10 ms, nên ARM này không kịp. Bản giả lập FPGA là 3,08 ms. Chưa đưa lên FPGA thật.
  - Chạy lại trên board: mở Terminal trong Jupyter, `cd /home/xilinx/jupyter_notebooks/xam_mo_c && ./xam_mo .`
  - Vẫn chỉ nhớ 2 hàng ảnh như bản SystemC, để sau này đưa qua Vitis HLS.
- **Khối C thứ hai: đổi cỡ** (`c/doi_co.c`, 01/01/2027). Chạy giống khối trên, thay `xam_mo` bằng `doi_co`. Giống hệt Python (0/230.400 giá trị lệch); thử 6 cỡ ảnh × 4 loại ảnh đều đúng.
  - Thời gian trên laptop: 1,46 ms. Trên ARM của PYNQ-Z1, cũng giống hệt Python: **36,8 ms** với `-O2`, **21,1 ms** với `-O3 -mcpu=cortex-a9 -mfpu=neon` (mức plan là 5 ms). Bản giả lập FPGA là 3,07 ms.
  - Nhưng OpenCV 4.5.4 đổi cỡ trên chính ARM đó (1 luồng) chỉ mất **3,8 ms**, trong mức 5 ms. Còn đổi xám + làm mờ bằng OpenCV mất 21,7 ms, chậm hơn bản C tự viết. **Nhận xét:** đổi xám + làm mờ đáng đưa lên FPGA trước; đổi cỡ thì ARM có thể đủ, xem lại khi chốt bảng HW/SW. Mới thử một cỡ, thu nhỏ đúng một nửa.
  - Nhớ 1 hàng ảnh và đi qua mọi điểm ảnh như bản SystemC, để hợp với FPGA. Nếu cuối cùng để ở ARM thì nên viết kiểu khác: chỉ đọc đúng 4 điểm cần cho mỗi điểm mới.
  - Phần dùng chung (đọc file, so sánh, đo giờ) nằm ở `c/chung.h`. Chép lên board thì phải chép cả file này.
- Đây là số đo trên **laptop**, chỉ để biết khối nào nặng. ARM trên KV260 sẽ chậm hơn, DPU thì phải đo riêng.
- Ước lượng để bắt đầu mô phỏng: khối FPGA xử lý mỗi nhịp 1 điểm ảnh thì hình 640×480 mất khoảng 3,1 ms ở 100 MHz, 1,5 ms ở 200 MHz, nằm trong mức 5 ms của khối đổi cỡ.
- Số đo khớp với cách chia hiện tại: căn mặt và so sánh rất nhẹ nên để SW; hai mạng CNN nặng nhất nên để DPU.

**Khi thành robot: tự chụp và tự ghi nhớ khuôn mặt**

[Chốt] Robot tự chụp khi nhìn rõ mặt, rồi tự ghi nhớ người đó. Các chi tiết bên dưới là [Đề xuất]:

- **Nhìn rõ** nghĩa là: mặt đủ to, không mờ, đủ sáng, nhìn gần thẳng, và rõ liên tục vài khung hình.
- **Người mới:** gom 5–10 ảnh ở các góc hơi khác nhau, tính embedding trung bình như việc 3. Máy không tự biết tên, nên robot hỏi tên và xin phép; không đồng ý hoặc không trả lời thì xóa ảnh.
- **Người quen:** chỉ thêm ảnh mới khi điểm giống rất cao (cao hơn hẳn ngưỡng gọi tên), để theo kịp thay đổi theo thời gian mà không học nhầm mặt người khác. Luôn giữ lại ảnh đăng ký gốc.
- Tối đa 20 ảnh mỗi người, đầy thì bỏ bớt ảnh cũ do robot tự thêm. Phải có cách xóa một người.
- Ảnh và embedding chỉ nằm trên robot (xem mục Riêng tư).

**Khi cần so sánh hoặc viết báo cáo:**

- So SFace với mạng tự train ở từng giai đoạn: Python, Python INT8, C, KV260. Mỗi giai đoạn đo đúng người thân, nhầm người lạ, tốc độ, kích thước file.
- Để công bằng: cùng bộ ảnh, mỗi mạng có ngưỡng riêng; người trong ảnh kiểm tra (kể cả LFW) không được có trong ảnh train. Mốc của tác giả trên LFW là 99,28% (A5 tr. 7).
- Chia ảnh 3 nhóm và đo theo mục Chất lượng. Chọn người có khoảng 50 ảnh trở lên để đủ chia.
- Giả lập khoảng cách bằng cách thu nhỏ mặt: khoảng 166 / 83 / 55 / 42 điểm ảnh bề ngang ứng với 0,5 / 1 / 1,5 / 2 m (tự tính, giả sử ảnh rộng 640, góc nhìn 60°, mặt rộng 15 cm).

## Chia phần cứng / phần mềm

HW = FPGA (khối HLS hoặc DPU). SW = ARM. Đây là **giả thuyết ban đầu [Đề xuất]**, chỉ chốt sau khi đo bằng Python và mô phỏng SystemC.

### Nhận diện khuôn mặt

| Khối                        | Chạy ở   | Lý do                                        |
| --------------------------- | -------- | -------------------------------------------- |
| Đọc camera                  | SW       | Dùng driver Linux                            |
| Đổi cỡ, đổi màu ảnh         | HW (HLS) | Lặp trên từng pixel, dễ song song            |
| Tìm mặt (CNN)               | HW (DPU) | Rất nhiều phép nhân-cộng                     |
| Lọc khung trùng (NMS)       | SW       | Ít dữ liệu, nhiều rẽ nhánh                   |
| Xoay, cắt thẳng mặt         | SW       | Ảnh nhỏ; chỉ chuyển sang HW nếu đo thấy chậm |
| Khuôn mặt → embedding (CNN) | HW (DPU) | Dùng chung DPU với khối tìm mặt              |
| So với người thân, ngưỡng   | SW       | Chỉ 5 vector trung bình, tính rất nhanh      |
| Đăng ký người mới           | SW       | Hiếm khi chạy                                |

- [Chốt, 02/01/2027] **SFace dùng trên laptop; lên KV260 thì dùng mạng tự train.** Đổi mạng thì phải đăng ký lại mọi người và chỉnh lại ngưỡng.
  - SFace có 27 lớp PReLU, không có trong bảng phép tính DPU hỗ trợ (UG1414), nên phải chạy trên ARM và DPU bị ngắt quãng. Mạng tự train chỉ có tích chập, ReLU và phép cộng.
  - Lớp 7×7 gần cuối của mạng tự train vừa B4096, nhưng theo tính toán thì quá to cho B512 và B1152. Nếu dùng cỡ nhỏ thì cho hai lớp cuối chạy trên ARM (rất nhẹ), không phải train lại. Bước chuẩn hóa ảnh đầu vào cũng chạy trên ARM.
  - YuNet: 6 lớp Sigmoid chạy trên ARM, phần còn lại hợp.
  - Mạng tự train (`mat_bien_doi`) đã đổi sang 8 bit và biên dịch cho B4096 bằng công cụ AMD (02/01/2027, `dpu/chay.sh`): nhận đúng 94,7%, bản số thực 94,6%, cả mạng nằm trong một khối DPU. Chưa chạy trên board. YuNet chưa thử. Chi tiết: P8 trong `docs/ke-hoach-chi-tiet.md`.

### SLAM camera + IMU

| Khối                          | Chạy ở         | Lý do                                  |
| ----------------------------- | -------------- | -------------------------------------- |
| Ảnh xám, làm mờ               | HW (HLS)       | Lặp trên từng pixel                    |
| Thu nhỏ tầng                  | SW [Chốt]      | ARM chỉ mất khoảng 3,7 ms              |
| Tìm góc (FAST)                | HW (HLS)       | Lặp trên từng pixel, song song tốt     |
| Theo dõi điểm (KLT)           | HW [Chốt]      | ARM không kịp 5 ms; đã chạy trên FPGA  |
| Mô tả ORB + so khớp Hamming   | SW             | Chỉ để nhận lại chỗ cũ, hiếm khi chạy  |
| Đọc và tích phân IMU          | SW             | Ít dữ liệu                             |
| Loại điểm sai (RANSAC)        | SW             | Số vòng lặp thay đổi                   |
| Ước lượng vị trí (EKF)        | SW             | Ma trận đổi kích thước, cần chính xác  |
| Bản đồ điểm                   | SW             | Truy cập bộ nhớ không đều              |
| Nhận lại chỗ cũ               | SW             | Hiếm khi chạy, để ở luồng riêng        |

- [Chốt, 02/01/2027] **Theo dõi điểm bằng KLT** (dò xem từng điểm trôi đi đâu ở hình sau), **ORB chỉ để nhận lại chỗ cũ**. MSCKF cần một điểm được thấy qua nhiều hình.
  - Đo trên `V1_01_easy`, 400 hình: ghép ORB nối tiếp (500 điểm) thì mỗi điểm sống trung bình 2,3 hình, mỗi hình chỉ có 29 điểm đã sống từ 11 hình. KLT (200 điểm): 28 hình và 168 điểm.
  - Đổi lại, qua nhiều hình thì KLT hơi kém chính xác: 72% điểm lệch dưới 3 điểm ảnh, ORB 80–81%. Hai dòng này đo bằng KLT của OpenCV. Mới thử một bài bay chậm, chưa thử lúc quay nhanh hay hình nhòe.
  - OpenVINS, S-MSCKF, VINS-Mono, Basalt đều dùng KLT. Việc 7 (ghép ORB) không bỏ, để dành cho bước nhận lại chỗ cũ. RANSAC của việc 8 vẫn dùng cho KLT.
- [Chốt] EKF **kiểu MSCKF**: không đưa điểm mốc vào trạng thái bộ lọc. EKF thường chỉ kham được khoảng 20 điểm mốc vì chi phí tăng theo bình phương (B4 tr. 3).
  - Tra thêm 01/01/2027, với 1 camera + IMU: [OpenVINS](https://github.com/rpng/open_vins) (MSCKF, mã nguồn mở GPL-3.0) sai số trung bình 0,160 m, VINS-Mono 0,187 m, đều tắt nhận lại chỗ cũ, trung bình 8 bài của EuRoC ([bảng II](https://arxiv.org/html/2610.41671v1)). Vậy MSCKF bản mới không thua cách tối ưu; con số 0,414 m trong bài B6 là bản cũ. Chưa tìm thấy số đo OpenVINS trên KV260.
  - Có bài đưa VINS-Mono sửa đổi (1 camera + IMU + đo từ bánh xe) lên [Zynq-7020](https://iopscience.iop.org/article/10.1088/1742-6596/1453/1/012091), cùng dòng chip với PYNQ-Z1: FPGA tìm và theo dõi điểm bằng KLT 20 hình/giây, ARM tính vị trí 7 lần/giây; 28.767 LUT (54%), 69 DSP (31%), 2,742 W (tr. 7). Khối này nhỏ hơn ORB + so khớp của eSLAM (56.954 LUT).
- [Chốt] Có bước **nhận lại chỗ cũ** để sửa sai số tích lũy. Khi bỏ cả bước này lẫn local BA, sai số một phòng tăng từ 4,3 lên 20,2 cm (C7 tr. 9).

### Robot

| Khối                        | Chạy ở              | Lý do                                  |
| --------------------------- | ------------------- | -------------------------------------- |
| Quyết định hướng đi         | SW                  | Logic                                  |
| PWM, encoder, dừng khẩn cấp | Vi điều khiển riêng | Phải dừng được kể cả khi Linux bị treo |

Khối HW đầu tiên nên tự làm: **đổi ảnh xám + làm mờ**, vì nhỏ và dễ so kết quả.

## Ràng buộc

### Cảm biến

- [Chốt] SLAM chỉ dùng camera + IMU, **không LiDAR**.
- [Đề xuất] Cảm biến khoảng cách rẻ tiền chỉ để tránh va chạm, không đưa vào SLAM.
- Camera và IMU phải có dấu thời gian trên **cùng một đồng hồ**, và phải hiệu chuẩn trước khi dùng.
- Lúc chưa có robot: dùng bộ dữ liệu EuRoC (camera 20 Hz, IMU 200 Hz).
- [Chốt, thầy quyết 01/01/2027] Chỉ **1 camera + 1 IMU**, vì số cổng của kit có hạn. Camera **dùng chung** cho nhận mặt và tự đi. Không dùng camera đôi.
- [Đề xuất, 01/01/2027] Vì dùng chung nên camera cần: **global shutter** (chụp cả hình cùng lúc), ít nhất 1280×800. **Không bắt buộc có màu.** **[Chốt, thầy quyết 02/01/2027] Camera có dây kích chụp:** AR0234 của Kayeton, USB 3.0, bảng so sánh ở phần C của `docs/ke-hoach-chi-tiet.md`. Chưa mua. Trước đó xem [OV9281 USB Camera (A), mã 31671](https://www.proe.vn/ov9281-1mp-usb-camera-a), đen trắng, 1.990.000 đ; các số OV9281 bên dưới là của mẫu này. Chưa mua, chờ thầy đồng ý, chưa thử trên board nào.
  - Thử SFace trên 973 ảnh LFW của 300 người: ảnh màu nhận đúng 98,5%, ảnh đổi sang xám 98,3% (cho nhầm 1%); ở ngưỡng 0,5 là 90,2% và 87,8%. Đăng ký bằng ảnh màu mà nhận bằng ảnh xám thì còn 85,8%, nên phải đăng ký bằng chính camera của robot.
  - Điểm yếu: góc chéo 120 độ, cách 2 m thì mặt chỉ rộng khoảng 33 điểm ảnh.
  - **Thử mặt thu nhỏ (02/01/2027):** đăng ký bằng ảnh gốc, 144 ảnh của 5 người công khai và 300 người lạ trong LFW, SFace, ngưỡng 0,5.

    | Mặt rộng (điểm ảnh) | Tìm thấy mặt, màu / xám | Đúng tên, màu / xám | Nhầm người lạ, màu / xám |
    | --- | --- | --- | --- |
    | 55 | 100% / 100% | 98% / 98% | 0 / 0 |
    | 45 | 100% / 100% | 97% / 96% | 1 / 0 |
    | 33 | 100% / 100% | 97% / 94% | 1 / 0 |
    | 28 | 99% / 97% | 93% / 90% | 0 / 0 |
    | 22 | 92% / 70% | 83% / 60% | 0 / 0 |
    | 16 | 40% / 3% | 23% / 1% | 0 / 0 |

  - Vậy với OV9281 đen trắng thì 2 m vẫn nhận được, xa hơn khoảng 2,5 m thì kém nhanh. Không gọi sai tên ai ở mọi cỡ.
  - **Đây là mức đẹp nhất:** ảnh thu nhỏ từ ảnh nét, đủ sáng. Camera thật có nhòe, nhiễu, thiếu sáng nên sẽ kém hơn; phải thử lại bằng camera thật.
  - IMU **[Chốt, thầy chọn 02/01/2027]**: module ICM-42688-P loại 8 chân, có chân INT và FSY, khoảng 235.000 đ. Cùng một xung kích đi vào camera và chân FSY thì IMU tự ghi được lúc chụp. Bảng so sánh ở phần C, các bước làm ở phần I của `docs/ke-hoach-chi-tiet.md`. Chưa mua.
  - Một luồng hình chia hai đường: bản thu nhỏ cho tự đi, bản đủ cỡ để cắt mặt.
  - Tự tính: góc 70 độ, mặt rộng 15 cm, đứng cách 2 m thì mặt rộng khoảng 69 điểm ảnh ở hình rộng 1280, chỉ 34 ở hình rộng 640. Mạng nhận mặt cần ảnh 112×112, nên phải cắt mặt từ hình lớn.
  - Góc càng rộng càng tốt cho tự đi nhưng mặt càng nhỏ.
  - Bản USB khó khớp giờ với IMU; muốn khớp thật thì phải nối camera thẳng vào FPGA.

### Thời gian [Đề xuất]

| SLAM: ≤ 50 ms mỗi khung (20 Hz) | ms  | Khuôn mặt: ≤ 100 ms mỗi lượt (10 Hz) | ms  |
| ------------------------------- | --- | ------------------------------------ | --- |
| Xử lý ảnh + đặc trưng           | 10  | Đổi cỡ ảnh                           | 5   |
| Theo dõi điểm (KLT)             | 5   | Tìm mặt                              | 30  |
| IMU + RANSAC + EKF              | 20  | NMS + cắt mặt                        | 10  |
| Bản đồ                          | 5   | Embedding, tối đa 2 mặt × 20 ms      | 40  |
| Dự phòng                        | 10  | So sánh + dự phòng                   | 15  |

[Chốt] Mỗi lượt chỉ nhận diện 1–2 mặt to nhất. Bước nhận lại chỗ cũ chạy ở luồng riêng, không tính vào 50 ms.

Hai phần chạy đồng thời trên cùng ARM, nên phải đo cả lúc chạy chung.

### Tài nguyên KV260 (chip K26)

| Tài nguyên | Có       | Trần 75% [Đề xuất] |
| ---------- | -------- | ------------------ |
| LUT        | ~117.000 | ~88.000            |
| DSP        | 1.248    | 936                |
| BRAM       | 144      | 108                |
| UltraRAM   | 64       | 48                 |
| DDR4       | 4 GB     | —                  |

- Hai bài báo về KV260 ghi 117.120 LUT (S01 tr. 5, S02 tr. 9). Vẫn nên đối chiếu datasheet DS987 trước khi dùng để quyết định.
- DPU và các khối HLS dùng chung bảng này. [Chốt, 02/01/2027] Có KV260 thì **thử DPU B4096 trước**, vì bản dựng sẵn cho KV260 chỉ có cỡ này ([DPU-PYNQ](https://github.com/Xilinx/DPU-PYNQ): PYNQ 3.0, Vitis AI 2.5). Trước đó nhắm B512–B1152; muốn dùng cỡ nhỏ thì phải tự dựng.
  - Kho DPU-PYNQ đã đóng, và AMD ghi tài liệu Vitis AI (UG1414) là đã lỗi thời. Công cụ biên dịch đã tải 02/01/2027, nằm trong Docker của WSL `Lovot` (N9 và P8 trong `docs/ke-hoach-chi-tiet.md`). Bản PYNQ 3.0 và DPU dựng sẵn cho board thì chưa tải.
  - B4096 dùng **hết UltraRAM**, vượt trần 75%. Cộng khối KLT 28.767 LUT thì khoảng 68% LUT, còn trong trần; cộng khối ORB cỡ eSLAM thì khoảng 92%, không được. Ước cỡ, vì khối KLT đo trên chip khác.

| DPU trên KV260     | LUT    | DSP | BRAM | UltraRAM  | Nguồn     |
| ------------------ | ------ | --- | ---- | --------- | --------- |
| B512               | 27.023 | 118 | 12   | không nêu | A9 tr. 6  |
| B1152, 275 MHz     | 35.955 | 246 | 0    | 32        | S02 tr. 9 |
| B3136              | 46.233 | 566 | 104  | 48        | S02 tr. 9 |
| B4096, 275 MHz     | 51.300 | 710 | 67,5 | 64 (hết)  | S02 tr. 9 |

- B3136 đứng một mình đã chạm trần UltraRAM và gần hết BRAM, không còn chỗ cho khối HLS. DPU to cũng chưa chắc nhanh hơn: B1024 và B4096 cùng khoảng 27,7 FPS vì nghẽn ở CPU (A9 tr. 6).
- Cộng thử với khối ORB + so khớp của eSLAM (56.954 LUT, C6 tr. 5): B1152 thành khoảng 79% LUT, **vượt trần**; B512 khoảng 72%. Đây là ước cỡ, vì các bài dùng chip khác nhau.

### Board tạm: PYNQ-Z1

Chip Zynq XC7Z020: ARM Cortex-A9 2 nhân 650 MHz + FPGA. Số liệu từ tài liệu DS190 và trang sản phẩm Digilent.

| Tài nguyên | PYNQ-Z1   | So với K26      |
| ---------- | --------- | --------------- |
| LUT        | 53.200    | khoảng 45%      |
| DSP        | 220       | khoảng 18%      |
| BRAM       | 140       | gần bằng        |
| UltraRAM   | không có  | —               |
| RAM        | 512 MB    | 1/8             |

- Đã kiểm tra 31/12/2026: cắm USB vào laptop, đọc qua JTAG ra đúng mã chip (FPGA `23727093` = XC7Z020, ARM `4ba00477`). Cùng ngày đã ghi PYNQ 3.1.1 vào thẻ microSD 32 GB, board khởi động được, cấp điện bằng cáp USB. Từ 01/01/2027 dùng thẻ 64 GB (cùng bản PYNQ, chưa có `thu_hdmi.ipynb`), cấp điện bằng cục sạc, mở Jupyter qua mạng; thẻ 32 GB để dự phòng.
- **HDMI OUT đã chạy** (31/12/2026): `pynq/thu_hdmi.ipynb` xuất hình 1280×720, người dùng xác nhận thấy đủ 4 cột màu và dòng chữ.
- **HDMI IN đã chạy** (31/12/2026) với bài mẫu `base/video/opencv_face_detect_hdmi`: laptop đưa hình vào, board tìm đúng 3/3 mặt, xuất ra HDMI OUT, 1920×1080, khoảng 4 giây mỗi hình (Haar chạy trên ARM).
  - **Phải ép laptop phát 1080p thật.** Bộ nhận HDMI trong `base.bit` đặt `kClkRange = 1`, chỉ dành cho tín hiệu từ 120 MHz, nhưng board lại tự khai là màn hình 720p (74,25 MHz). Để mặc định thì ô 2 báo "No incoming video signal detected".
  - Cách làm: chạy ô 1; thêm một ô chạy 3 dòng ghi ở đầu `pynq/ep_1080p.py` để board báo đã cắm màn hình; trên laptop chạy `.venv\Scripts\python.exe pynq\ep_1080p.py`; rồi chạy tiếp ô 2 trở đi. Rút dây hoặc tắt board thì làm lại.
  - Đừng tắt hay đổi tín hiệu HDMI khi ô 2 đang chờ hình (Python trên board từng bị dừng vì vậy). Chạy ô 7 để tắt HDMI trước khi mở bài khác dùng HDMI.
  - TV của người dùng chỉ cỡ 720p, xem hình 1080p bị xấu. Cổng vào phải giữ 1080p, nhưng cổng ra chỉnh riêng được: thu nhỏ hình rồi xuất 1280×720 (bước 5 ở đầu `pynq/ep_1080p.py`). Tìm mặt trên hình đã thu nhỏ mất khoảng 1,8 giây. Người dùng xác nhận TV có hình. Sau khi đổi độ phân giải mà TV đen thì xem lại TV (nguồn vào, dây) trước.
- Cách mở: cắm dây mạng từ board vào cục mạng, xem địa chỉ bằng `ip -br addr` qua cổng nối tiếp (COM, 115200), rồi vào `http://<địa chỉ board>:9090` trên trình duyệt. Tắt board bằng `sudo shutdown now` trước khi gạt công tắc.
- **Không dùng DPU:** AMD đã ngừng hỗ trợ Zynq-7000 từ Vitis AI 1.4. CNN chạy trên ARM (chậm) hoặc trên laptop.
- Khối ORB + so khớp cỡ eSLAM (56.954 LUT) không vừa board này.
- [Đề xuất] Dùng để học, theo thứ tự:
  1. Cài PYNQ lên thẻ nhớ (đã xong), chạy các notebook mẫu (có sẵn mẫu tìm mặt bằng webcam USB).
  2. Ở bước C: đưa khối **đổi ảnh xám + làm mờ** viết bằng HLS lên FPGA, gọi từ Python, so với bản chạy trên ARM.
  3. Thử thêm khối đổi cỡ ảnh, rồi FAST nếu còn chỗ.
- Code HLS viết cho board này dùng lại được trên KV260, nhưng phải tổng hợp lại và đo lại. Số đo tốc độ trên PYNQ-Z1 không đại diện cho KV260.

- Vivado và Vitis HLS 2024.1 đã cài ở `D:\xilinix` (02/01/2027), chạy thử một khối nhỏ được. Khối đổi xám + làm mờ và khối KLT cho FPGA nằm trong `hls/`, chạy bằng `hls/chay.py` kèm tên khối (`xam_mo` hoặc `klt`); chạy trên board bằng `pynq/thu_xam_mo.ipynb` và `pynq/thu_klt.ipynb`. Bài FPGA nào cũng phải đặt `Clocks.fclk0_mhz = 100` sau khi nạp.

### Kích thước tối đa (mảng cố định) [Đề xuất]

- Ảnh SLAM 752×480 xám; ảnh khuôn mặt 640×480 màu.
- Theo dõi 200 điểm mỗi khung bằng KLT. Khi nhận lại chỗ cũ: 500 điểm ORB, mô tả 256 bit. Đây không phải số điểm trong EKF.
- Tìm tối đa 5 mặt mỗi khung, chỉ nhận diện 2 mặt to nhất.
- 5 người × tối đa 20 ảnh đăng ký, gộp thành 5 embedding trung bình.

### Viết code

- **Python:** mỗi khối là một hàm, đầu vào/đầu ra rõ ràng. Khối dự định làm HLS phải tự viết phép tính; hàm OpenCV chỉ để đối chiếu. Lưu dữ liệu mẫu vào/ra của từng khối.
- **SystemC:** chỉ để mô phỏng và chọn cách chia HW/SW. Vitis HLS **không nhận** SystemC. CNN mô phỏng như một khối có độ trễ, không viết lại cả mạng.
- **C cho ARM:** C thường, được dùng số thực.
- **C cho FPGA:** file `.cpp` viết theo lối C, dùng fixed-point `ap_fixed`. Không `malloc`, không đệ quy, không STL; vòng lặp phải có giới hạn.

### Chất lượng [Đề xuất, để sau]

Chưa áp dụng ở giai đoạn vọc vạch. Dùng khi cần so sánh hoặc viết báo cáo.

- Đích: gọi đúng tên người thân ≥ 95%; nhầm người lạ thành người thân ≤ 2%. [Chốt] Chưa bắt buộc cho tới khi có số đo đầu tiên, lúc đó mới chốt mức phải đạt.
- Nhận mặt ở 0,5–2 m, đủ sáng. Không chắc thì báo "người lạ".
- Ngưỡng giống nhau phải chỉnh bằng ảnh thật (0,363 của OpenCV SFace chỉ là điểm bắt đầu).
- [Chốt] Chia ảnh thành 3 nhóm không trùng nhau: **đăng ký**, **chỉnh ngưỡng**, **kiểm tra**. Hai nhóm sau phải có cả người lạ.
- [Chốt] Ảnh người lạ lấy từ bộ công khai (ví dụ LFW). Nhóm kiểm tra cần khoảng 150 người lạ khác nhau trở lên thì mức ≤ 2% mới đáng tin.
- Mặt ở xa là vùng rủi ro (A4 tr. 7), nên báo kết quả riêng cho từng khoảng cách.

### Riêng tư

- Repo này đang **công khai**. Không commit ảnh khuôn mặt, embedding hay tên thật của người thân, kể cả khi đã chuyển sang riêng tư. Để hết trong `data/` (đã có trong `.gitignore`).
- Xin phép từng người trước khi chụp. Dữ liệu chỉ nằm trên máy, không gửi lên dịch vụ ngoài.

## Điều kiện qua bước

1. **Python → SystemC:** chương trình chạy được; có dữ liệu mẫu và thời gian chạy của từng khối. Chưa cần đạt mục Chất lượng.
2. **SystemC → C:** kết quả khớp Python; thời gian và tài nguyên ước lượng nằm trong ràng buộc **và còn dư**, vì mô phỏng thường lạc quan (trong bài D2 tr. 12, độ trễ ở mô phỏng RTL cao hơn ước lượng ban đầu 12–65%). Mức dư cụ thể chốt khi tới bước này. Chốt lại bảng HW/SW.
3. **C → KV260:** [Chốt] các khối tự viết lệch so với Python ≤ 1%; mạng INT8 đo riêng bằng độ chính xác nhận diện, không áp mức 1%. Khối HLS tổng hợp được và không vượt trần.

Nếu không đạt, thử theo thứ tự: giảm kích thước ảnh → giảm số điểm đặc trưng → DPU nhỏ hơn → chuyển khối về SW.

## Chưa chốt

- Server của thầy (mượn lúc nào cũng được): thầy đã cho dùng 01/01/2027, đã vào được. Ubuntu 24.04, GPU TITAN RTX 24 GB, CPU 48 luồng, RAM 46 GB, ổ cứng trống 72 GB (02/01/2027). Đã cài PyTorch 2.9.1 và VFace10K trong thư mục riêng. Tài khoản có sẵn file của người khác: làm trong thư mục riêng, không đụng vào chúng.
- Khi nào có KV260, khung và động cơ (hạn nộp: không có). Nếu tự mua KV260: MLAB (Hà Nội) 11,8 triệu chưa VAT, chưa gồm nguồn, phải hỏi còn hàng; DigiKey đang hết.
- Bộ ảnh để train: đang dùng VFace10K (ảnh máy tạo). Đã tải và tách sẵn VFace100K trên server (4.161.743 ảnh, 99.955 người): 1 vòng hết 30,6 phút, vậy 10 vòng khoảng 5 tiếng, 40 vòng khoảng 20 tiếng. Đã train thật 10 vòng. Kho code ghi MIT, trang chứa ảnh không ghi giấy phép riêng.
- Encoder bánh xe: hỏi thầy động cơ được cấp có không. Với 1 camera + IMU, robot chạy thẳng đều hoặc cua đều thì không biết đúng quãng đường; thêm encoder thì biết được ([VINS on wheels](https://experts.umn.edu/en/publications/vins-on-wheels/)). Encoder không tốn cổng camera.
  - **Đã giả lập (02/01/2027, `python/gia_lap_banh_xe.py`): cần encoder.** Sau khi sửa bộ lọc (N10, P1), không có encoder thì chạy thẳng 4,5 m lệch 7 cm, vòng tròn 15 m lệch 70 cm, quay nhanh hơn thì vẫn hỏng; có encoder thì lệch 1 đến 2 cm. Bộ lọc đã nhận được tốc độ bánh xe, cả Python và C, tự bỏ số đo lúc bánh trượt (P5). Chi tiết: N8, P1 và P5 trong `docs/ke-hoach-chi-tiet.md`.
- Loại vi điều khiển: chọn khi biết khung và động cơ được cấp.
- Mức giảm độ chính xác chấp nhận được khi chuyển mạng sang INT8 (công cụ AMD, mạng có biến đổi ảnh: 94,6% thành 94,7%, gần như không giảm).
- "Fessi file" trong ghi chép gốc: tạm hiểu là _feasible_ (tính khả thi).
