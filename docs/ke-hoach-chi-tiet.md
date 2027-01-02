# Kế hoạch chi tiết: train mạng mới, đưa khối đầu tiên lên FPGA, chọn camera, theo dõi điểm, IMU

Viết 02/01/2027. [Đề xuất], Đã xong T1, T2, F1 đến F6, C1, C3, K1 đến K8. Đã xong T3 đến T7 (train từ 10:47 tới 15:41), T8 chờ người dùng đồng ý. Hai phần chạy cùng lúc được: train chạy trên server, FPGA làm trên laptop.

## Lịch chung

Giờ tính từ lúc bắt đầu. Cột thời gian là ước lượng, trừ giờ train đã đo thật.

| Lúc | Trên server | Trên laptop | Người dùng cần làm |
| --- | --- | --- | --- |
| 0:00 | T1, T2: chép code mới, chạy thử 1 vòng nhỏ | | Cho phép bắt đầu |
| 0:10 | T3: bắt đầu train 10 vòng | F1, F2: viết khối, so với Python | |
| 0:25 | đang train | F3: đổi thành mạch, chạy giả lập mạch | |
| 0:45 | đang train | **Dừng**, báo cỡ mạch và thời gian | Xem, rồi cho làm F4 |
| sau đó | đang train | F4: nối mạch, tạo file nạp (khoảng 15 phút) | |
| lúc rảnh | đang train | F5: nạp lên board, đo thật | Cắm và bật board, mở Jupyter |
| 2:15 | T4: xem lại sau vòng 4 | | |
| 5:20 | train xong | T5 đến T7: lấy mạng về, thử, so sánh | |
| 5:45 | | T8, F6: ghi kết quả | Quyết định dùng mạng nào |

Laptop ngủ thì server vẫn train tiếp, chỉ phần trên laptop phải chờ.

## Phần T: train mạng mới trên VFace100K

**Mục đích:** xem học từ 99.955 người thay vì 10.000 người có giúp mạng tự train gần SFace hơn không. Hiện tại 91,2%, SFace 98,5%.

| Cài đặt | Giá trị | Vì sao |
| --- | --- | --- |
| Bộ ảnh | VFace100K, 4.161.743 ảnh | Đã tải và tách sẵn |
| Số vòng | 10 | Mạng xem 41,6 triệu lượt ảnh, gấp 2,3 lần lần trước (18,1 triệu) |
| Cỡ lô, tốc độ học | 512 và 0,1 | Giống lần trước, để chỉ khác bộ ảnh và số vòng |
| Hệ số phóng to | 32 | Cách ổn định nhất trong 7 cách đã thử |
| Giờ train | khoảng 5 tiếng 6 phút | Đã đo: 1 vòng 1.834 giây |

| # | Việc | Xong khi |
| --- | --- | --- |
| T1 | Chép `train_mat.py`, `mang_mat.py` lên server. Bản ở đó còn mặc định hệ số 64, là bản làm mạng bị sập | Hai file giống hệt laptop |
| T2 | Chạy thử 1 vòng trên VFace10K (khoảng 3 phút) | Ra gần đúng số đã có: loss 8,71, nhận đúng 39,3% |
| T3 | Xem card có ai dùng không. Trống thì train 10 vòng, ghi vào `data/train/vface100k-10` | Chạy được, có lưu sau mỗi vòng |
| T4 | Xem lại sau vòng 4 | Nhận đúng còn tăng, khác người giống nhau dưới 0,3 |
| T5 | Lấy mạng về laptop, đổi sang `.onnx` bằng tên khác, không ghi đè mạng cũ | OpenCV và PyTorch ra cùng kết quả |
| T6 | Thử gọi tên 5 người công khai với 144 ảnh. Chia đôi 300 người lạ: 150 người để chọn ngưỡng, 150 người để chấm | Có bảng SFace, mạng cũ, mạng mới |
| T7 | Thử ở dạng 8 bit bằng `thu_int8.py` | Biết mất bao nhiêu điểm |
| T8 | Chọn mạng, ghi vào `CLAUDE.md` và nhật ký | Người dùng đồng ý |

Lệnh train (chạy trên server, trong thư mục của mình):

```
venv/bin/python python/train_mat.py --train data/vface100k --kiem-tra data/lfw-112/kiem-tra --vong 10 --lo 512 --tho 16 --toc-do 0.1 --ra data/train/vface100k-10
```

**Chọn mạng nào:**

| Kết quả | Làm gì |
| --- | --- |
| Hơn 91,2% ít nhất 2 điểm, không nhầm người lạ nhiều hơn, bản 8 bit không kém 85,3% | Đổi sang mạng mới |
| Chênh dưới 2 điểm | Coi như ngang nhau, giữ mạng cũ |
| Kém hơn hoặc bị sập | Giữ mạng cũ. Thử ghép hệ số 32 với `--chan 5` trên VFace10K, 7 vòng, khoảng 22 phút. Chưa train dài thêm |

**Kết quả T3 đến T7 (02/01/2027):** mạng mới là `models/mat_vface100k.onnx`, mạng cũ giữ nguyên.

| | SFace | Mạng cũ (VFace10K, 40 vòng) | Mạng mới (VFace100K, 10 vòng) |
| --- | --- | --- | --- |
| Nhận đúng, cho nhầm 1% | 98,5% | 91,2% | **93,2%** |
| Sau khi đổi sang 8 bit (giả lập) | chưa thử | 85,3% | **91,4%** |
| Gọi đúng tên, ngưỡng 0,5 | 140/144 | 118/144 | **130/144** |
| Gọi đúng tên, ngưỡng 0,5, cộng thêm ảnh lật | 141/144 | 124/144 | **133/144** |
| Nhầm người lạ nhóm B, ngưỡng 0,5 | 0/150 | 0/150 | 0/150 |
| Nhầm người lạ nhóm B, ngưỡng chọn từ nhóm A | 0/150 | 6/150 | 5/150 |

- Đủ cả ba điều kiện để đổi: hơn đúng 2 điểm, không nhầm người lạ nhiều hơn, bản 8 bit không kém 85,3%. **T8: đề xuất đổi sang mạng mới cho KV260**, chờ người dùng đồng ý.
- Từ vòng 8 trở đi gần như không tăng nữa (93,2, 93,3, 93,2%), nên train thêm vòng chưa chắc có ích.
- Ngưỡng nên giữ 0,5. Hạ xuống 0,405 thì đúng 141/144 nhưng nhầm 5/150 người lạ.

**Khi nào dừng:** mạng bị sập, có người cần card, hoặc người dùng bảo. Mỗi vòng đều lưu, nên mất nhiều nhất khoảng 30 phút, rồi chạy lại đúng lệnh cũ thêm `--tiep-tuc`.

Ảnh và dãy số của người thân không lên server.

## Phần F: khối đổi xám + làm mờ trên FPGA của PYNQ-Z1

**Mục đích:** có khối mạch đầu tiên chạy thật, giống hệt bản Python và nhanh hơn ARM.

| Mốc để so, ảnh 640×480 | Thời gian |
| --- | --- |
| ARM của board, C tự viết | 14,2 ms |
| ARM của board, OpenCV | 21,7 ms |
| Giả lập SystemC, 100 MHz | 3,08 ms, xấu nhất khoảng 5,1 ms |
| **Mức cần đạt** | **dưới 5 ms** |

Mạch gồm 6 khối nhỏ chạy cùng lúc, chuyền dữ liệu cho nhau qua hàng đợi:

```
đọc RAM (8 byte một lần) → tách thành từng điểm màu → đổi xám → làm mờ → gom 8 điểm → ghi RAM
```

- Đổi xám và làm mờ giữ nguyên công thức của `c/xam_mo.c`, mỗi nhịp 1 điểm.
- Làm mờ vẫn chỉ nhớ 2 hàng ảnh. Nó chạy 641 × 481 = 308.321 nhịp, tức khoảng 3,08 ms ở 100 MHz.
- Mạch tự đọc và ghi RAM (cổng `m_axi`). ARM chỉ ghi địa chỉ ảnh và ra lệnh bắt đầu.

| # | Việc | File | Xong khi |
| --- | --- | --- | --- |
| F1 | Viết khối cho Vitis HLS | `hls/xam_mo.cpp` | Biên dịch được |
| F2 | Chạy như chương trình C, so với `data/mau`, thêm ảnh ngẫu nhiên, trắng hết, đen hết, kẻ sọc. Cố tình làm sai 1 điểm để chắc bài thử bắt được lỗi | `hls/thu_xam_mo.cpp` | 0/307.200 điểm lệch |
| F3 | Đổi thành mạch cho chip XC7Z020, rồi chạy giả lập chính mạch đó với 1 ảnh | `hls/chay.tcl` | Giống hệt; dưới 5 ms; không quá 75% mỗi loại tài nguyên |
| — | **Dừng cho người dùng xem** | | |
| F4 | Nối mạch với ARM bằng Vivado, tạo file nạp | `hls/noi_mach.tcl`, kết quả trong `build/` | Không báo lỗi thời gian ở 100 MHz |
| F5 | Nạp lên board, gọi từ Python, chạy 100 lần | `pynq/thu_xam_mo.ipynb` | Giống hệt Python; có thời gian thật, tính cả lúc chuyển ảnh |
| F6 | So FPGA với ARM và SystemC, ghi kết quả | `CLAUDE.md`, nhật ký | Có bảng so sánh |

**Kết quả F1 đến F3 (02/01/2027):**

- Giống hệt Python: 0/307.200 điểm lệch, cả khi chạy như chương trình C lẫn khi giả lập mạch. 7 loại ảnh tự tạo cũng đúng hết (chỉ thử ở bản C).
- Giả lập mạch: 308.408 nhịp, tức **3,08 ms** ở 100 MHz. Mức cần đạt là 5 ms.
- Cỡ mạch ước lượng: 3.966 LUT (7%), 3.467 FF (3%), 18 BRAM 18K (6%), 3 DSP (1%). Tốc độ tối đa ước lượng 137 MHz.
- Chạy lại: `.venv\Scripts\python.exe hls\chay.py xam_mo csim csynth cosim`. Vitis HLS lỗi khi đường dẫn có dấu ngoặc, nên file này chép sang thư mục tạm rồi mới chạy.
- Giả lập coi RAM luôn đưa kịp dữ liệu. Trên board RAM phải chia với ARM nên có thể chậm hơn.

**Kết quả F4 (02/01/2027):** đã có file nạp `build/hls/xam_mo.bit` và `xam_mo.hwh`.

- Kịp 100 MHz, mỗi nhịp còn dư 2,6 trong 10 nano giây.
- Cỡ mạch thật, gồm cả phần nối với ARM và RAM: 4.111 LUT (7,7%), 5.807 FF (5,5%), 5 BRAM 36K (3,6%), 3 DSP (1,4%).
- Điện Vivado ước lượng cho cả chip: 1,47 W.
- Làm lại: `.venv\Scripts\python.exe hls\chay.py xam_mo csynth export noi_mach`, khoảng 9 phút.

**Chuẩn bị F5:** `pynq/thu_xam_mo.ipynb`, danh sách 8 file cần chép lên board nằm ở đầu file đó (đã gom sẵn vào `build/len-board/`). Mới chạy thử trên laptop với mạch giả: mạch đúng thì báo 100/100, cố tình làm hỏng 4 kiểu thì đều phát hiện.

**Kết quả F5, F6 (02/01/2027), chạy trên PYNQ-Z1 thật:** giống hệt Python 100/100 lần.

| Đổi xám + làm mờ, 640×480 | ms mỗi ảnh |
| --- | --- |
| ARM, OpenCV | 20,18 |
| ARM, C tự viết | 14,26 |
| **FPGA, riêng mạch** | **3,24** |
| FPGA, thêm lúc dọn cache | 3,70 |
| FPGA, thêm cả lúc chép ảnh bằng numpy | 7,41 |

- Chậm hơn giả lập (3,08 ms) khoảng 5%. Mức cần đạt là 5 ms.
- Chép ảnh vào vùng RAM dùng chung tốn hơn cả chạy mạch. Muốn bỏ thì cho camera ghi thẳng vào vùng đó.
- Lần đầu mạch chỉ chạy 62,5 MHz (5,09 ms): nhịp gốc của board là 1000 MHz mà Vivado tính theo 1600. Đã sửa bằng dòng `Clocks.fclk0_mhz = 100` trong file Jupyter; bài FPGA nào sau này cũng cần dòng này.

| Chỗ dễ vướng | Cách xử lý |
| --- | --- |
| Mỗi nhịp chỉ đọc được 1 byte, thành khoảng 9,2 ms | Đọc 8 byte một lần, như sơ đồ trên |
| Hàng đợi quá ngắn, mạch đứng chờ nhau | Giả lập ở F3 sẽ lộ ra; tăng độ dài hàng đợi |
| Không kịp 100 MHz | Chia phép tính thành nhiều nhịp; cuối cùng mới hạ xuống 75 MHz (khoảng 4,1 ms, vẫn đạt) |
| Board ra ảnh cũ hoặc ảnh rác | Đồng bộ bộ nhớ đệm trước và sau khi chạy (`flush`, `invalidate`) |
| Giả lập đúng mà board sai | Thử ảnh toàn một màu, rồi ảnh kẻ sọc, để biết sai ở đọc hay ghi |

Người dùng làm ở F5: cắm nguồn và dây mạng cho board, bật lên, đăng nhập Jupyter. Xong thì tắt bằng lệnh trước khi gạt công tắc.

## Phần C: chọn camera

Cần: chụp cả hình cùng lúc (global shutter), cắm USB, ít nhất 1280×800, mua lẻ được 1 cái. Giá xem trên Alibaba ngày 02/01/2027, giao tới Việt Nam, **chưa tính thuế nhập khẩu**.

| Mẫu | Màu | Góc nhìn | Mặt rộng bao nhiêu khi đứng cách 2 m (tự tính) | Giá |
| --- | --- | --- | --- | --- |
| [Waveshare OV9281 (A)](https://www.alibaba.com/product-detail/OV9281-1MP-Mono-USB-Camera-A_1601566232922.html), cùng mẫu bán ở proe.vn giá 1.990.000 đ | Không | 120 độ | khoảng 33 điểm ảnh | 718.368 đ, miễn phí giao |
| [OV9281 ống kính 3 mm](https://www.alibaba.com/product-detail/1MP-OV9281-Mini-USB-HD-Industrial_1601175072724.html), rẻ mà đủ dùng. USB 2.0, trang ghi ống kính có méo | Không | 90 độ | khoảng 57 điểm ảnh | 827.859 đ, miễn phí giao, đã bán 28 |
| [OV9782](https://www.alibaba.com/product-detail/Global-Shutter-USB3-0-COLOR-Image_1600334037089.html) | Có | không ghi | chưa biết | 1.201.730 đ, miễn phí giao. Trang ghi lẫn tên chip khác (IMX214), phải hỏi lại |
| [AR0234 của Haozhou](https://www.alibaba.com/product-detail/2MP-AR0234-90FPS-HDR-Facial-Recognition_1601615757511.html), 1920×1200. Chỉ USB 2.0, cỡ lớn chỉ ghi dạng nén MJPEG | Có hoặc không, tùy chọn | trang ghi hai số: 95 và 105 độ | khoảng 65 đến 78 điểm ảnh | 1.468.781 đ, miễn phí giao, đã bán 70 |
| [AR0234 của Kayeton](https://www.alibaba.com/product-detail/x_1601716889150.html), 1920×1200, USB 3.0 Type-C, **có dây kích chụp từ ngoài, đã chốt mẫu này** | Có | chọn ống kính; 2,8 mm khoảng 92 độ ngang, 3,6 mm khoảng 77 độ (tự tính) | 70 (2,8 mm) hoặc 90 (3,6 mm) điểm ảnh | 2.296.639 đ, miễn phí giao |
| [ELP gắn sẵn IMU](https://www.alibaba.com/product-detail/x_1602018236452.html), 2880×1944, USB 3.0, IMU ICM-42688-P, hình và IMU đóng chung dấu giờ | không ghi | chọn từ 75 đến 125 độ, không méo | chưa tính | 5.374.402 đ |
| [OG02B10](https://www.alibaba.com/product-detail/x_1601115354161.html), 1600×1300, USB 3.0 | Có | không ghi | chưa biết | 1.888.051 đ, phải mua từ 2 cái |
| [AR0234 của Weinan](https://www.alibaba.com/product-detail/AR0234-1-2-6-Inch-Global_1601748352809.html), 1920×1080, USB 3.0 Type-C, mạch tách rời ống kính bằng dây cáp dẹt | Có (theo mã chip, hỏi lại) | 100 độ, trang ghi "or TBD" nên phải hỏi | khoảng 69 điểm ảnh | 1.922.768 đ, miễn phí giao, đã bán 26, chưa có đánh giá |
| [AR0234 của HSTD](https://www.alibaba.com/product-detail/2MP-USB-Camera-Module-1080p-AR0234_1601355961990.html), 2 MP | không ghi | không ghi | chưa biết | 1.068.204 đ, miễn phí giao |
| [OG05B1B](https://www.alibaba.com/product-detail/HS-OG05B1B-5MP-Global-Shutter-Auto_1601626091918.html), 5 MP | Không | 100 độ | khoảng 102 điểm ảnh | 2.456.870 đ, phí giao phải hỏi. Tự lấy nét nên không hợp với phần tự đi |

- Tính mặt rộng với giả định góc ghi trên trang là góc chéo và hình không méo. Theo bảng mặt thu nhỏ trong `CLAUDE.md`, 33 điểm ảnh thì ảnh xám đúng tên 94%, 55 điểm ảnh thì 98%.
- Hình to thì nặng hơn: ở 1920×1200, dây USB 2.0 không chở nổi hình gốc 20 hình/giây, camera phải nén (MJPEG) và ARM phải giải nén. Camera này dùng cho KV260, board có [4 cổng USB 3.0](https://docs.amd.com/r/en-US/ug1089-kv260-starter-kit/Interfaces), nên mẫu USB 3.0 gửi được hình gốc: 1920×1080 dạng YUY2, 20 hình/giây là khoảng 83 MB/giây, USB 2.0 chỉ chở thật được cỡ 40. Phần tự đi dùng bản thu nhỏ, hình to chỉ để cắt mặt.
- Camera tự lấy nét thì tiêu cự thay đổi, làm sai phần tính vị trí. Chọn loại lấy nét cố định.
- Góc hẹp hơn thì mặt to hơn, nhưng mỗi hình thấy ít cảnh hơn, nên phần tự đi có thể khó hơn khi quay nhanh. Chưa thử.

- Dây kích: bên ngoài gửi một xung thì camera mới chụp. Để FPGA phát xung này thì biết đúng lúc chụp, khớp giờ với IMU. Việc 12 cho thấy lệch 20 ms là sai số tăng từ khoảng 6 lên 18,8 cm.
- **[Chốt, thầy quyết 02/01/2027]** Chọn mẫu có dây kích chụp.

**IMU đi cùng [Chốt, thầy chọn 02/01/2027]: module ICM-42688-P, loại 8 chân có chữ INT và FSY.** Các bước làm ở phần I. Giá tra 02/01/2027, chưa gồm phí giao.

| IMU | Giá | Nhiễu đo xoay (càng thấp càng tốt) | Nhiễu gia tốc | Chân nhận xung chụp |
| --- | --- | --- | --- | --- |
| **ICM-42688-P** | khoảng 235.000 đ (Shopee, mẫu ZY-ICM-42688) | 0,0028 độ/s/√Hz | 70 µg/√Hz | Có (FSYNC), đã đọc trong datasheet |
| MPU6050 (GY-521) | 88.000 đ (Hshop) | 0,005 | 400 | Chưa kiểm tra. Hãng đã ngừng sản xuất |
| ICM-20948 | 380.000 đ (IC Đây Rồi) | 0,015 | 230 | Chip có FSYNC, chưa kiểm tra module |
| BMI088 | 393.823 đ (Shopee) | 0,014 | 175 đến 230, hai tài liệu của hãng ghi khác nhau | Chưa thấy tài liệu nói rõ. Chịu rung tốt |

- Thầy hỏi loại 9 trục (02/01/2027): trong bảng chỉ ICM-20948 có, thêm 3 trục la bàn. OpenVINS, VINS-Mono, S-MSCKF, ORB-SLAM3 và Basalt đều chỉ nhận con quay và gia tốc (6 trục). Trong nhà từ trường bị lệch. Thầy đã chọn ICM-42688-P.
- FSYNC ghi lại khoảng thời gian từ lúc xung lên tới lần đo gần nhất (datasheet ICM-42688-P, mục 14.19). Nối một xung vào cả camera lẫn chân này thì khớp được giờ.
- Chip rời trên mạng giá 190.000 đến 760.000 đ, có chỗ đắt hơn cả module, nên module rẻ có thể dùng chip không chuẩn. Nhận hàng thì đọc thanh ghi WHO_AM_I (địa chỉ 0x75), phải ra 0x47, rồi đo nhiễu lúc đứng yên.
- Cần loại có đủ chân CS, SCK, SDI, SDO (SPI), INT và FSY. Dùng điện 3,3 V.

- Camera cắm thẳng (MIPI) cho KV260: chưa tìm thấy mẫu chụp cả hình cùng lúc nào có sẵn driver, nên tạm bỏ.

| # | Việc | Ai làm |
| --- | --- | --- |
| C1 | Tìm và so giá trên Alibaba | Đã xong 02/01/2027 |
| C2 | Hỏi shop: dây kích dùng điện áp bao nhiêu (3,3 V?), ở chế độ kích thì chạy YUY2 20 hình/giây được không, góc nhìn đúng bao nhiêu độ, hình gốc YUY2 1920×1080 chạy mấy hình/giây, cắm cổng USB 2.0 có chạy không, có méo không, chọn bản màu được không, lấy nét cố định không, chạy Linux không, có kèm dây USB không, chỉnh tay độ sáng được không | Người dùng gửi |
| C3 | Chọn mẫu | Đã xong 02/01/2027: thầy chốt mẫu có dây kích |
| C4 | Đặt mua, trả tiền, hỏi phần thuế | Người dùng |
| C5 | Có camera thì thử trên laptop: nhận mặt ở 1, 2, 3 m và theo dõi điểm khi lia camera | Làm chung |

## Phần K: theo dõi điểm (KLT) từ Python sang SystemC rồi C

Lập 02/01/2027. **Đã xong K1 đến K8.** Người dùng chốt: dò điểm ở FPGA, thu nhỏ hình ở ARM. Đi đúng thứ tự đã chốt: Python → SystemC → C → KV260.

**Mục đích:** biết phần theo dõi điểm có kịp 5 ms mỗi hình không, và nên để ở FPGA hay ARM. Đây là phần chậm nhất của tự đi: bản Python dò một lượt mất 51 ms trên laptop, mỗi hình phải dò hai lượt (dò tới, dò ngược).

**Chỉ làm:** thu nhỏ hình, và dò điểm. Không làm trong phần này: tìm điểm mới, RANSAC, MSCKF, nạp lên FPGA.

### Ước lượng trước khi làm

Đo 41 cặp hình EuRoC (02/01/2027): tính cả 4 cỡ hình và 2 chiều dò, mỗi điểm dời ô trung bình 29,4 lần. Dưới 2% số điểm chạm mức 30 lần ở một cỡ hình.

| Mỗi nhịp xử lý | 200 điểm, 100 MHz | 200 điểm, 200 MHz | 200 MHz, xấu nhất (× 1,65) | Bộ nhân (DSP) ước chừng |
| --- | --- | --- | --- | --- |
| 1 điểm ảnh | 40,7 ms | 20,3 ms | 33,6 ms | 7 |
| 4 điểm ảnh | 13,1 ms | 6,5 ms | 10,8 ms | 28 |
| 8 điểm ảnh | 8,0 ms | 4,0 ms | 6,6 ms | 56 |
| 22 điểm ảnh (cả hàng) | 5,1 ms | 2,5 ms | 4,2 ms | 154 |

- Cách tính: mỗi lần dời đọc 22×22 điểm ảnh, mỗi lần bắt đầu một cỡ hình đọc 24×24, cộng 40 nhịp chờ mỗi lần. Chưa tính lúc lấy ô ảnh từ RAM. Số 40 nhịp là đoán.
- **Nhận xét:** kiểu 1 điểm mỗi nhịp như khối đổi xám thì không kịp. Ở 200 MHz, 8 điểm mỗi nhịp thì kịp lúc bình thường nhưng vượt mức khi xấu nhất; cả hàng mỗi nhịp thì an toàn nhưng tốn bộ nhân. K2 giảm được số lần dời thì cả hai đều dễ hơn. K6 kiểm tra lại.
- KV260 chạy DPU B4096 thì còn khoảng 226 DSP trong trần 75%.

### Từng bước

| # | Việc | File | Xong khi |
| --- | --- | --- | --- |
| K1 | Viết bản Python chỉ dùng số nguyên ở phần lặp trên điểm ảnh. Mỗi lần dời chỉ đọc ô ảnh một lượt | `python/klt_nguyen.py` | 95% số điểm lệch bản cũ dưới 0,05 điểm ảnh; việc 12 chạy bằng bản này sai không quá 11 cm (bản cũ 9,5 cm) |
| K2 | Thử bớt việc, mỗi lần một thứ: dời nhiều nhất 10 lần; dừng ở 0,03 điểm ảnh; ô 15×15 | cùng file | Có bảng; chỉ giữ cách nào vẫn đạt mức của K1 |
| K3 | Lưu dữ liệu mẫu: 3 cặp hình (bình thường, đổi sáng, trôi nhanh) kèm điểm và đáp án | `python/do_klt.py`, `data/mau/` | Đọc lại được, đủ cho K4 đến K7 |
| K4 | Khối SystemC thu nhỏ hình | `systemc/thu_nho.cpp` | Giống hệt Python từng điểm ảnh |
| K5 | Khối SystemC dò điểm: một ô ở một cỡ hình trước, rồi đủ 4 cỡ và 2 chiều | `systemc/klt.h`, `systemc/klt.cpp` | Giống hệt bản số nguyên của K1; cố tình sửa sai thì phát hiện được |
| K6 | Đổi số điểm ảnh mỗi nhịp (1, 4, 8, 22) và tốc độ 100, 200 MHz, tính cả lúc lấy ảnh từ RAM và trường hợp xấu nhất (× 1,65) | cùng file | Có bảng thời gian. **DỪNG cho người dùng xem** |
| K7 | Viết bằng C, chạy trên laptop và ARM của PYNQ-Z1 | `c/klt.c` | Giống hệt Python; có thời gian thật trên ARM |
| K8 | Chốt để ở FPGA hay ARM, ghi kết quả | `CLAUDE.md`, nhật ký | Có bảng so sánh Python, SystemC, C |

Người dùng bảo làm hết các cách rồi mới so sánh, nên bản FPGA được làm trước khi chốt K8.

### Kết quả K1 đến K6 (02/01/2027)

**K1, K2:** chạy cả việc 12 trên `V1_01_easy`, đi 58,6 m.

| Bản | Sai số cả đường đi | Số lần dời, hình nặng nhất |
| --- | --- | --- |
| Cũ, số lẻ (việc 10) | 9,5 cm | chưa đếm |
| Số nguyên, 30 lần, dừng ở 0,01 | 9,3 cm | 14.943 |
| Dời nhiều nhất 10 lần | 9,2 cm | 9.012 |
| Dừng ở 0,03 điểm ảnh | 9,5 cm | 12.209 |
| Ô 15×15 | 10,1 cm | 14.101 |
| **10 lần + 0,03 (đã chọn)** | **9,3 cm** | **7.990** |
| 6 lần + 0,03 | 9,4 cm | 6.188 |
| 10 lần + 0,03 + ô 15×15 | 10,3 cm | 7.885 |

- Trên từng cặp hình, bản số nguyên lệch bản cũ rất ít: 4.914 điểm, không điểm nào quá 0,05 điểm ảnh. Bản đã chọn: 99,25% số điểm dưới 0,05.
- Ô 15×15 kém hơn một chút nhưng vẫn đạt, để dành khi thiếu chỗ. Bài này bay chậm nên 6 lần chưa chắc đủ lúc quay nhanh.

**K3 đến K5:** khối thu nhỏ và khối dò điểm giống hệt Python, 0 số lệch trên 3 cặp hình, 562 điểm. Cố tình làm sai 5 chỗ thì cả 5 đều bị phát hiện. Khối thu nhỏ làm 3 hình mất 3,61 ms ở 100 MHz, 1,8 ms ở 200 MHz, chạy được trong lúc hình đang vào.

**K6:** 200 điểm, dò tới và dò ngược, tính cả lúc lấy ảnh từ RAM. 200 MHz.

| Làm xen kẽ | Điểm ảnh mỗi nhịp | Ba cặp hình mẫu | Xấu nhất (× 1,65) |
| --- | --- | --- | --- |
| 1 điểm | 1 | 17,4 đến 20,7 ms | 34,2 ms |
| 1 điểm | 8 | 4,1 đến 5,0 ms | 8,2 ms |
| 1 điểm | 22 | 3,0 đến 3,6 ms | 5,9 ms |
| 2 điểm | 8 | 2,3 đến 2,7 ms | 4,5 ms |
| **3 điểm** | **8** | **2,1 đến 2,5 ms** | **4,1 ms** |
| 3 điểm | 22 | 1,8 đến 1,9 ms | 3,1 ms |

- **Làm xen kẽ** là lúc điểm này chờ phép chia thì mạch đọc ảnh làm cho điểm khác. Nhờ vậy 8 điểm mỗi nhịp nhanh hơn cả 22 điểm mỗi nhịp mà không xen kẽ, và tốn ít bộ nhân hơn.
- Các số đoán: chờ phép chia 70 nhịp, RAM đưa 16 byte mỗi nhịp, xin RAM chờ 60 nhịp. Thử đổi thành 40 và 120 nhịp chia, 8 byte, 150 nhịp RAM: cỡ 3 điểm × 8 xấu nhất vẫn 4,7 ms, còn 2 điểm × 8 có lúc lên 5,8 ms.
- **Nghiêng về:** 200 MHz, 8 điểm ảnh mỗi nhịp, xen kẽ 3 điểm. Khoảng 56 bộ nhân cho phần đọc ảnh, chưa tính phần chia.
- **Còn sát:** hình nặng nhất cả bài phải dời khoảng 40 lần mỗi điểm, ước khoảng 3,3 ms; nhân 1,65 thì 5,4 ms, vượt nhẹ. Lúc đó hạ còn 6 lần dời hoặc 150 điểm.
- Ở 100 MHz thì cỡ này khoảng 4,2 đến 5,0 ms, xấu nhất 8,2 ms.

### Kết quả K7 (02/01/2027)

`c/klt.c` giống hệt Python trên laptop và trên board: 3 cặp hình, 562 điểm, 0 số lệch. Cố tình làm sai 5 chỗ đều bị phát hiện.

Thời gian cho 200 điểm, dò tới và dò ngược, 1 luồng:

| Chạy ở | Dò điểm | Thu nhỏ 3 hình |
| --- | --- | --- |
| Laptop, C | 4,0 đến 4,6 ms | 0,1 ms |
| ARM của PYNQ-Z1, C, `-O2` | 202 đến 230 ms | 8,4 ms |
| ARM của PYNQ-Z1, C, `-O3` có NEON | **108 đến 123 ms** | 3,8 ms |
| ARM của PYNQ-Z1, OpenCV 4.5.4 | 294 đến 401 ms, đã gồm thu nhỏ hình | |
| FPGA 200 MHz, **ước lượng** ở K6 | 2,1 đến 2,5 ms, xấu nhất 4,1 ms | 1,8 ms |

- Bản OpenCV không bù sáng, nên chỉ là mốc cho biết cỡ chừng. Chạy 2 luồng thì 167 đến 210 ms.
- ARM của PYNQ-Z1 chậm hơn mức 5 ms khoảng 22 đến 25 lần.
- ARM của KV260 (ước): bảng của OpenCV cho thấy nó chậm hơn laptop này 11 đến 21 lần, vậy khoảng 44 đến 97 ms. Chia đều cho cả 4 nhân vẫn từ 11 ms trở lên.
- **Nghiêng về FPGA cho phần dò điểm**, đúng dòng thứ hai của bảng bên dưới. Điều kiện còn lại là số thật của mạch: thời gian và số bộ nhân hiện mới là ước lượng.

### So sánh các cách (02/01/2027)

Bản FPGA: `hls/klt.cpp`, 8 điểm ảnh mỗi nhịp, xen kẽ 3 điểm. Chạy thật trên PYNQ-Z1 bằng `pynq/thu_klt.ipynb`: 3 cặp hình, mỗi cặp 50 lần, 150/150 lần giống hệt Python. Cố tình làm sai 5 chỗ trong code khối đều bị phát hiện (thử bằng cách chạy như chương trình C).

Thời gian dò tới và dò ngược. Cặp 0 chỉ có 162 điểm, hai cặp kia 200 điểm. Mức đề ra: 5 ms.

| Cách | Thời gian | Loại số |
| --- | --- | --- |
| ARM PYNQ-Z1, OpenCV, 2 nhân | 167 đến 210 ms | đo thật |
| ARM PYNQ-Z1, C, 1 nhân | 94 đến 122 ms | đo thật |
| ARM PYNQ-Z1, C, 2 nhân | 48 đến 62 ms | đo thật |
| **FPGA PYNQ-Z1, 100 MHz** | **4,1 đến 5,5 ms**, lâu nhất 5,6 ms | đo thật |
| ARM KV260, C, 4 nhân | từ 11 ms trở lên | ước |
| **FPGA KV260, 200 MHz** | **2,1 đến 2,7 ms** | ước: lấy số nhịp đo trên PYNQ-Z1, chia cho 200 MHz |

Mạch chiếm bao nhiêu chỗ:

| | PYNQ-Z1, cả mạch | KV260, riêng khối | KV260, thêm DPU B4096 |
| --- | --- | --- | --- |
| LUT | 23.917 (45%) | 24.535 (21%) | khoảng 65% |
| DSP | 171 (78%) | 165 (13%) | khoảng 70% |
| BRAM | 27,5 (20%) | 22 (15%) | khoảng 62% |
| Tốc độ | kịp 100 MHz, dư 0,49 ns | kịp 200 MHz, dư 0,25 ns | chưa thử |

- **[Chốt, 02/01/2027] Để ở FPGA.** Đây là cách duy nhất vào được mức 5 ms, và ARM rảnh để tính vị trí. Cột cuối chỉ là phép cộng, nhưng vẫn dưới trần 75%.
- **[Chốt] Thu nhỏ hình để ở ARM:** 3,7 ms trên PYNQ-Z1. Sau này có khối FPGA lấy hình thẳng từ camera thì chuyển qua.
- **Giữ bản C** để đối chiếu, và để dùng khi chưa có file nạp cho KV260.
- **Số ước ở K6 khá đúng:** đoán 2,1 đến 2,5 ms ở 200 MHz, số nhịp thật cao hơn khoảng 10%.
- **Hình nặng nhất cả bài** ước khoảng 3,6 ms trên KV260, khoảng 7 ms trên PYNQ-Z1. Muốn dùng trên PYNQ-Z1 thì phải giảm điểm hoặc số lần dời.
- **Chưa biết:** chưa có KV260 để đo, và RAM có bị DPU giành làm chậm lại không.
- Công suất theo Vivado: riêng khối khoảng 0,56 W trên PYNQ-Z1, số ước của công cụ.
- Làm lại: `.venv\Scripts\python.exe hls\chay.py klt csynth export noi_mach`; cho KV260: `hls\chay.py klt kv260 csynth impl`. Đừng chạy hai lệnh cùng lúc, máy hết RAM là hỏng. Bước `cosim` mất hơn 20 phút.

### Chốt thế nào ở K8

| Kết quả | Làm gì |
| --- | --- |
| ARM dưới 5 ms | Để ở ARM, khỏi tốn FPGA. Khó xảy ra |
| ARM quá 5 ms, FPGA kịp 5 ms cả lúc xấu nhất và còn đủ DSP | Đưa lên FPGA |
| FPGA chỉ kịp lúc bình thường | Giảm còn 150 điểm hoặc ô nhỏ hơn rồi tính lại |
| Cả hai không kịp | Hạ xuống 10 hình/giây, thử lại việc 12 xem sai số tăng bao nhiêu |

ARM của PYNQ-Z1 yếu hơn ARM của KV260, nên số đo ở K7 chỉ cho biết cỡ chừng.

### Chỗ dễ vướng

| Chỗ | Cách xử lý |
| --- | --- |
| Đổi sang số nguyên làm lệch dần qua nhiều hình | K1 thử bằng cả việc 12, không chỉ một cặp hình |
| Điểm trôi ra khỏi ô ảnh đã lấy từ RAM | K5 đếm số lần bị; nhiều quá thì lấy ô rộng hơn |
| Phép chia và căn bậc hai | Mỗi lần dời chỉ cần một ít, để riêng ngoài vòng lặp trên điểm ảnh |
| Hình EuRoC không được đưa lên GitHub | Dữ liệu mẫu chỉ nằm trong `data/` |

**Thời gian:** khoảng 1 đến 1,5 giờ nếu thuận lợi, lâu nhất là K1 và K2 vì phải chạy lại việc 12 nhiều lần. K7 cần board đang bật, không cần đăng nhập Jupyter. Nếu train xong giữa chừng thì làm T5 đến T8 trước rồi quay lại.

## Phần I: IMU ICM-42688-P, từ lúc mua tới lúc ghép với camera

Lập 02/01/2027. **[Chốt, thầy chọn 02/01/2027] IMU là ICM-42688-P.** Chưa mua. Các bước bên dưới là [Đề xuất], chưa viết code.

**Mục đích:** có số đo xoay và gia tốc 200 lần/giây, và biết chính xác mỗi hình được chụp lúc nào. Việc 12 cho thấy giờ lệch 5 ms thì sai 7,2 cm, lệch 20 ms thì sai 18,8 cm, nên khớp giờ là phần quan trọng nhất.

### Cách khớp giờ

```
            ┌── xung 20 lần/giây ──> dây kích của camera ──> camera chụp
FPGA ───────┤
(1 đồng hồ) └── cùng xung đó ──────> chân FSY của IMU ──> IMU tự ghi xung tới lúc nào
     ^
     └───── chân INT của IMU báo "có số đo mới", 200 lần/giây
```

- **Cách chính:** FPGA có một đồng hồ đếm. Mỗi lần gửi xung chụp và mỗi lần chân INT báo thì ghi lại số đếm. Hai thứ cùng một đồng hồ nên so được với nhau.
- **Cách kiểm tra lại:** chân FSY. IMU tự đo từ lúc xung lên tới lần đo gần nhất, mịn tới 1 phần triệu giây (datasheet, mục 14.19 và 14.20). Hai cách phải ra gần cùng một số.
- Giờ của hình là lúc gửi xung cộng nửa thời gian mở sáng, vì camera gom ánh sáng suốt khoảng đó. Vì vậy phải chỉnh tay độ sáng, không để tự động.
- Hình đi qua USB tới trễ, nên ghép hình với xung theo thứ tự. Rớt một hình là lệch hết phía sau, nên phải đếm số hình và số xung, và bỏ hình tới trễ bất thường.

### Nối dây

Dùng cổng Pmod, 8 chân tín hiệu. Cần 7 chân. Số chân là gợi ý, chọn theo [tài liệu PYNQ](https://pynq.readthedocs.io/en/latest/pynq_libraries/pmod.html): chân 0, 1, 4, 5 tự kéo xuống 0 khi để trống, chân 2, 3, 6, 7 tự kéo lên 1.

| Chân Pmod | Nối với | Để làm gì |
| --- | --- | --- |
| 0 | SCK của IMU | Nhịp truyền |
| 1 | SDI của IMU | Board gửi lệnh cho IMU |
| 6 | SDO của IMU | IMU gửi số đo về |
| 2 | CS của IMU | Chọn IMU. Kéo lên 1 thì IMU không nghe nhầm lúc board mới bật |
| 3 | INT của IMU | Báo có số đo mới |
| 5 | FSY của IMU | Nhận xung chụp |
| 4 | Dây kích của camera | Ra lệnh chụp |
| 3,3 V và GND | VCC và GND của IMU, GND của camera | Nguồn. **Không cắm vào 5 V** |

- Tài liệu PYNQ ghi cổng Pmod chạy 3,3 V. IMU chịu 1,71 đến 3,6 V, nên nối thẳng được nếu module không có mạch đổi điện riêng.
- **Chưa biết dây kích của camera cần bao nhiêu vôn.** Chưa có câu trả lời của shop thì không nối dây này.
- KV260 chỉ có [1 cổng Pmod](https://docs.amd.com/r/en-US/ug1089-kv260-starter-kit/Interfaces), dùng 7 chân thì còn 1. Động cơ và encoder phải đi đường khác, như một mạch nhỏ cắm USB.

### Cài đặt IMU

| Mục | Chọn | Vì sao |
| --- | --- | --- |
| Cách nối | SPI, bắt đầu 1 MHz | Chip chịu tới 24 MHz, nhưng dây cắm tay dài thì chậm cho chắc |
| Số lần đo | 200 lần/giây | Giống EuRoC, nên `ghep.py` không phải đổi |
| Khoảng đo | 500 độ/giây và 4 g | Robot đi chậm, khoảng nhỏ thì số mịn hơn |
| Lọc | để mặc định, khoảng 100 Hz | Không cần chỉnh lúc đầu |
| Chân số 9 của chip | FSYNC, thanh ghi INTF_CONFIG5 | Mặc định chân này là INT2, không bật thì không nhận xung |

### Từng bước

| # | Việc | Ai làm | Xong khi |
| --- | --- | --- | --- |
| I1 | Hỏi shop rồi mua 1 module (câu hỏi ở dưới), kèm dây cắm cái-đực | Người dùng | Có module, đã hàn chân |
| I2 | Nối với PYNQ-Z1, đọc thanh ghi 0x75 (tên chip). Dùng phần Pmod có sẵn của PYNQ, chưa viết mạch | Làm chung | Đọc ra 0x47, 1.000 lần không sai lần nào |
| I3 | Để yên 5 phút, rồi lật 6 mặt, rồi xoay tay đúng 90 độ | Làm chung | Xem bảng "Đạt" bên dưới |
| I4 | Để yên khoảng 2 giờ, đo nhiễu và độ trôi | Board tự chạy | Có 4 số thay cho `NHIEU_IMU` trong `ghep.py` (đang là số của IMU trong EuRoC) |
| I5 | Viết khối đọc IMU, phát xung và ghi giờ bằng SystemC, thử với IMU giả lập | Đã xong 02/01/2027, kết quả ở N4 | Không mất số đo nào trong 1 phút giả lập; giờ ghi đúng từng nhịp |
| I6 | Đưa khối đó lên FPGA của PYNQ-Z1 | Chỉ làm khi người dùng bảo | Chạy 10 phút, đủ 120.000 số đo; giờ theo FSY và theo INT lệch dưới 0,1 ms |
| I7 | Bắt chặt IMU với camera trên một miếng cứng, nối dây kích | Làm chung, cần có camera | 10 phút đủ 12.000 hình, số hình bằng số xung |
| I8 | Đo méo ống kính, và vị trí camera so với IMU, bằng [Kalibr](https://github.com/ethz-asl/kalibr/wiki/camera-imu-calibration) với tấm in ô vuông | Làm chung | Kalibr tự tính được độ lệch giờ; lệch dưới 2 ms (siết lại sau N2) và lần nào đo cũng gần giống nhau |
| I9 | Cầm đi một vòng trong phòng rồi về đúng chỗ cũ, chạy `ghep.py` | Làm chung | Chỗ về lệch dưới 2% quãng đường (mức tự đề ra) |
| I10 | Chuyển sang KV260 | Khi có board | Giống kết quả I6 và I7. Xem sơ đồ mạch để biết cổng Pmod của KV260 chạy mấy vôn trước khi cắm |

I2 đến I4 chỉ cần IMU, không phải chờ camera. I5 làm được ngay, không cần món nào.

### Đạt ở bước I3

Nhiễu tự tính từ datasheet, với mức lọc 100 Hz.

| Thử | Phải ra |
| --- | --- |
| Để yên, số đo xoay nhảy bao nhiêu | khoảng 0,03 độ/giây. Quá 0,06 thì nghi chip không chuẩn |
| Để yên, số đo gia tốc nhảy bao nhiêu | khoảng 0,007 m/s². Quá 0,014 thì nghi |
| Lật 6 mặt | Trục hướng lên ra khoảng +9,8, hướng xuống khoảng -9,8 m/s² |
| Xoay 90 độ, cộng dồn số đo xoay | 89 đến 91 độ, sau khi trừ độ lệch lúc đứng yên |

### Câu hỏi cho shop

> Shop ơi module ICM-42688-P này có đúng chip ICM-42688-P không, có chân FSY (FSYNC) và INT ra ngoài không ạ? Chân FSY có nối thẳng vào chân 9 của chip không? Module chạy 3,3 V được không, có mạch đổi điện trên đó không? Đã hàn sẵn chân cắm chưa ạ?

### Chỗ dễ vướng

| Chỗ | Cách xử lý |
| --- | --- |
| Đọc ra 0x00 hoặc 0xFF | Xem lại CS, SDI và SDO có cắm ngược không, hạ nhịp xuống 100 kHz |
| Chân FSY không nối vào chip | Vẫn làm được bằng cách chính (đồng hồ FPGA và chân INT), chỉ mất phần kiểm tra lại |
| Động cơ làm IMU rung | Lót cao su dưới cả miếng gắn camera và IMU, không lót riêng IMU |
| IMU lỏng so với camera | Phải đo lại I8 mỗi lần tháo ra |
| Driver có sẵn của Linux | [Có hỗ trợ ICM-42688](https://raw.githubusercontent.com/torvalds/linux/master/drivers/iio/imu/inv_icm42600/inv_icm42600_core.c), nhưng chưa thấy phần FSYNC trong file chính, nên không dựa vào nó để khớp giờ |

## Phần N: việc làm được khi chưa có IMU và camera

Lập 02/01/2027. [Đề xuất], chưa bắt đầu, trừ N1 đang chờ train xong. Chỉ cần laptop, server và dữ liệu đã tải sẵn. Việc nào đo trên ARM thì cần thêm PYNQ-Z1. Xếp phần rủi ro lên trước.

| # | Việc | Ra được gì | Cần thêm |
| --- | --- | --- | --- |
| N1 | Thử mạng VFace100K, rồi train bản có biến đổi ảnh | Biết dùng mạng nào | Server |
| N2 | Thử phần ghép camera + IMU với bài bay nhanh hơn | Biết thuật toán có chịu được khi khó hơn không | |
| N3 | Khối tìm góc FAST: Python → SystemC → C | Khối trước của KLT | PYNQ-Z1 để đo ARM |
| N4 | Khối đọc IMU và phát xung chụp (bước I5) | Có IMU là thử được ngay | |
| N5 | Viết phần ghép camera + IMU bằng C | Biết ARM có kịp 20 ms không | PYNQ-Z1 để đo ARM |
| N6 | Nhận lại chỗ cũ bằng Python | Robot tự sửa sai số khi về chỗ từng đi | |

Phải chờ hàng: I2 đến I4 (cần IMU), I7 đến I9 và C5 (cần camera), I10 (cần KV260). Đưa khối nào lên FPGA cũng chờ người dùng bảo.

### N1: mạng nhận mặt

1. Server train xong thì lấy mạng về, đổi sang `.onnx` bằng tên mới, mạng cũ giữ nguyên.
2. Chạy `thu_mang.py`: gọi tên 5 người công khai, 300 người lạ, so với SFace và mạng cũ.
3. Chạy `thu_int8.py` để biết mất bao nhiêu điểm khi đổi sang số 8 bit.
4. Chọn mạng theo bảng ở phần T.
5. Card trống thì train lại VFace10K 40 vòng có `--bien-doi`, khoảng 2 tiếng, so với 91,2% của lần không biến đổi.

Xong khi: có bảng so các mạng. Biến đổi ảnh hơn ít nhất 2 điểm thì mới dùng cho bộ lớn.

### N2: thử bài bay nhanh hơn

1. Giải nén `V1_02_medium` và `V1_03_difficult` từ file `vicon_room1.zip` đã có, không tải thêm.
2. Cho `ghep.py` chọn được bài, không đổi thuật toán.
3. Chạy cả hai bài, ghi sai số và số điểm theo dõi được.
4. Bài nào lệch nhiều thì tìm đúng đoạn hỏng, xem do mất điểm, do quay nhanh hay do lúc khởi động.

Xong khi: biết sai số từng bài và vì sao hỏng. Mức đề ra: bài vừa dưới 50 cm. Bài khó chỉ để biết giới hạn.

**Kết quả (02/01/2027): đạt, không bài nào hỏng.** Thuật toán giữ nguyên.

| Sai số cả đường đi | V1_01 dễ, 58,6 m | V1_02 vừa, 75,9 m | V1_03 khó, 78,9 m |
| --- | --- | --- | --- |
| Bình thường | 9,5 cm | **8,6 cm** | **7,7 cm** |
| Giờ lệch 5 ms | 7,2 cm* | 10,4 đến 11,0 cm | 17,9 đến 23,7 cm |
| Giờ lệch 10 ms | chưa đo | 17,4 đến 17,6 cm | 65 đến 71 cm |
| Giờ lệch 20 ms | 18,8 cm* | 13 m, hỏng | hỏng hẳn |
| Bịt camera 3 giây, cứ 25 giây một lần | 11,2 cm* | 12,5 cm | 18,1 cm |
| Chỉ còn 30% số điểm | chưa đo | 12,7 cm | 9,8 cm |

- Dấu * là số của việc 12, đo trên 1.500 hình đầu (bình thường khoảng 6 cm), nên không so thẳng với hai cột bên phải.
- Chỗ yếu nhất là lúc quay nhanh: quay khoảng 85 đến 130 độ/giây thì có lúc chỉ còn 1 đến 6 điểm sống từ 11 hình, nhưng vị trí vẫn không lệch thêm nhiều.
- **Càng đi nhanh càng phải khớp giờ chặt.** Vì vậy bước I8 đổi mức từ dưới 5 ms thành dưới 2 ms.
- Cả ba bài cùng một phòng, cùng một máy bay. Chưa thử robot bánh xe, phòng tối hay tường trơn.

### N3: khối tìm góc FAST

Cách làm của FAST: nhìn 16 điểm trên vòng tròn quanh một điểm. Nếu có 9 điểm liền nhau đều sáng hơn, hoặc đều tối hơn, quá 10 mức thì đó là góc (đúng 10 thì chưa tính, giống OpenCV).

1. **Python:** tự viết FAST bằng số nguyên. So với OpenCV xem có ra cùng các điểm không.
2. Chỉ giữ điểm rõ nhất trong ô 3×3 và chia hình thành 40 ô, mỗi ô vài điểm, để điểm trải đều.
3. Thay bộ ORB đang dùng trong `theo_doi.py` bằng FAST này, chạy lại việc 12. Đang dùng ORB là 9,5 cm.
4. **SystemC:** hình đi qua từng điểm một, mạch chỉ nhớ 7 dòng. Ước lượng 752×480 điểm, mỗi nhịp 1 điểm, ở 100 MHz là khoảng 3,6 ms.
5. So SystemC với Python: hình thật, hình một màu, hình kẻ sọc, hình ngẫu nhiên. Cố tình làm sai vài chỗ xem bài thử có bắt được không.
6. **C:** viết lại bằng C, so với Python, đo trên laptop và ARM.

Xong khi: ba bản ra giống hệt nhau, và sai số của việc 12 không quá 11 cm.

**Kết quả (02/01/2027): ba bản giống hệt nhau, nhưng sai số hụt mức đúng 0,03 cm** (`python/tim_goc.py`, `systemc/tim_goc.cpp`, `c/tim_goc.c`).

- Python giống hệt FAST của OpenCV, SystemC và C giống hệt Python, trên 7 hình (3 hình thật, một màu, kẻ sọc, 2 hình ngẫu nhiên). Cố tình làm sai 9 chỗ, bắt được cả 9.

| Sai số việc 12 | Dùng ORB | Dùng FAST |
| --- | --- | --- |
| `V1_01_easy` | 9,5 cm | **11,03 cm** (mức 11) |
| `V1_02_medium` | 8,6 cm | 8,0 cm |

- Một bài kém hơn, một bài tốt hơn, nên chưa thấy FAST thua rõ. `theo_doi.py` **vẫn dùng ORB**. Muốn đổi thì người dùng quyết.

| Thời gian một hình 752×480 | |
| --- | --- |
| SystemC, ước lượng mạch ở 100 MHz / 200 MHz | 3,66 ms / 1,83 ms |
| C trên laptop | khoảng 24 đến 29 ms |
| C trên ARM của PYNQ-Z1 (1 nhân) | **khoảng 1.230 ms** |

- Bản C viết theo kiểu cho FPGA nên chạy trên ARM rất chậm. Khối này phải nằm ở FPGA, đúng như dự định. Chưa đưa lên FPGA.
- Phần chia 8×5 ô mới có bản Python, dự định để ở ARM.

### N4: khối đọc IMU và phát xung chụp

1. Viết IMU giả lập: trả lời qua SPI như chip thật, 200 số đo mỗi giây, lấy số từ file IMU của EuRoC.
2. Viết bộ nói chuyện SPI: gửi địa chỉ, nhận số về. Thử đầu tiên là đọc tên chip, phải ra 0x47.
3. Viết phần khởi động: bật đo, chọn 200 lần/giây, bật chân FSYNC.
4. Viết phần ghi giờ: một đồng hồ đếm, ghi số đếm mỗi khi IMU báo có số mới.
5. Viết phần phát xung chụp 20 lần/giây, ghi số đếm của từng xung.
6. Viết hàng đợi để ARM lấy số đo ra, kèm giờ. ARM lấy chậm thì phải báo mất, không im lặng.
7. Thử lỗi: rút dây (toàn 0 hoặc toàn 1), IMU báo trễ, ARM bận 100 ms.

Xong khi: 1 phút giả lập đủ 12.000 số đo và 1.200 xung, số đo giống hệt file gốc, giờ đúng từng nhịp, mọi lỗi cố tình đều bị phát hiện.

Chỉ là giả lập theo datasheet. Có IMU thật vẫn phải thử lại từ đầu (bước I2).

**Kết quả (02/01/2027): đạt** (`systemc/doc_imu.h` là phần sẽ thành mạch, `systemc/doc_imu.cpp` là IMU giả lập và bài thử). Chạy: `wsl -d Lovot -- bash -c "g++ -O2 systemc/doc_imu.cpp -o /tmp/doc_imu -lsystemc && /tmp/doc_imu"`.

- 1 phút giả lập: đủ 12.000 số đo và 1.200 xung, mất 0, số đo giống hệt file, giờ đúng từng nhịp 10 ns.
- Giờ theo chân INT và theo FSYNC lệch nhau nhiều nhất 0,93 phần triệu giây.
- Đứt dây, nhầm chip, không ghi được cài đặt, IMU báo trễ hay im luôn: đều báo lỗi. ARM bận 100 ms thì không mất gì, bận 300 ms thì báo đúng 30 số đo bị mất (hàng đợi chứa 32 số, tức 160 ms).
- Cố tình làm sai 19 chỗ trong code, bài thử bắt được cả 19.

Phải đo bằng chip thật mới biết:

- Giờ FSYNC có phải nhân thêm 32/30 không. Datasheet (mục 12.7) chỉ nói vậy với giờ trong FIFO. Nếu phải nhân mà quên thì lệch tới khoảng 0,3 ms, không đạt I6.
- Xung chụp dài 100 phần triệu giây là tự chọn, phải xem camera cần bao nhiêu.
- Xung tới gần như cùng lúc với số đo thì có thể bị ghép nhầm sang số đo bên cạnh.
- Lỗi lúc khởi động thì khối dừng hẳn, chưa tự thử lại. Nhiễu rất ngắn trên dây SPI thì không phát hiện được.

### N5: phần ghép camera + IMU bằng C

1. Đo từng phần của `ghep.py` xem phần nào tốn giờ nhất.
2. Viết bằng C: cộng dồn IMU, rồi phần sửa bằng camera, rồi lọc điểm sai (RANSAC).
3. So từng phần với Python, sau đó so cả đường đi.
4. Đo trên ARM của PYNQ-Z1.

Xong khi: cả đường đi lệch bản Python dưới 1 cm, và có thời gian thật trên ARM. Mức cho phép trên KV260 là 20 ms mỗi hình.

**Kết quả (02/01/2027): đạt** (`c/ghep.c`, dữ liệu mẫu tạo bằng `python/do_ghep.py <bài>`). Chạy: `wsl -d Lovot -- bash -c "gcc -O3 c/ghep.c -o /tmp/ghep_c -lm && /tmp/ghep_c V1_02_medium"`.

- So với Python trên cả ba bài, 6.771 hình: vị trí lệch nhiều nhất chưa tới một phần tỉ cm, hình nào cũng dùng đúng số điểm như Python. Chạy trên ARM cũng vậy (hai bài).
- Lọc điểm sai (RANSAC): 134 cặp hình, 23.244 điểm, giữ và bỏ giống hệt Python.
- Cố tình làm sai 20 chỗ, bắt được cả 20. Mức "dưới 1 cm" để lọt 5 lỗi nhỏ, nên bài so dùng mức 0,001 cm.

| Thời gian mỗi hình (ms) | Python, laptop | C, laptop | C, ARM của PYNQ-Z1 (1 nhân) |
| --- | --- | --- | --- |
| Ghép camera + IMU, trung bình | 19 | 0,7 đến 0,8 | **29 đến 33** |
| 99% số hình dưới | chưa đo | 1,5 đến 1,8 | 58 đến 70 |
| Hình lâu nhất | chưa đo | 5 đến 10 | 79 đến 146 |
| Lọc điểm sai | khoảng 14 | 0,1 | 2,5 đến 2,7 |

- Trên ARM: gom phương trình 17 ms, sửa bằng bộ lọc 10 ms, tính chỗ của từng điểm 5 ms, cộng dồn IMU 1 ms.
- **KV260 chưa đo.** ARM của nó chạy 1.333 MHz, board này 650 MHz. Chỉ tính riêng tốc độ đó thì trung bình khoảng 16 ms, trong mức 20, nhưng những hình nặng thì vượt. Hình nặng là hình có nhiều điểm mất dấu cùng lúc; nếu cần thì giới hạn số điểm dùng mỗi hình.
- Đã thử đổi cách gom phương trình sang đi theo hàng: chậm hơn (39 ms so với 35 ms trên cùng 900 hình), nên bỏ.

### N6: nhận lại chỗ cũ

1. Cứ một đoạn lại nhớ một hình, kèm 500 điểm ORB và vị trí lúc đó.
2. Hình mới thì tìm hình cũ giống nhất, lọc lại bằng RANSAC của việc 8.
3. Khớp chắc thì kéo vị trí về, không khớp thì bỏ qua.
4. Chấm bằng đáp án của EuRoC: số lần nhận đúng, nhận nhầm, và sai số trước và sau.

Xong khi: không nhận nhầm chỗ nào, và sai số không tăng. Nhận nhầm tệ hơn không nhận ra, vì nó kéo robot sang chỗ sai.

## Không làm trong đợt này

Khối đổi cỡ và FAST trên FPGA (bản SystemC và C của FAST nằm ở N3); train ở dạng 8 bit; đổi chương trình webcam sang mạng mới.
