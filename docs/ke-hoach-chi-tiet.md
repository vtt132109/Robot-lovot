# Kế hoạch chi tiết: train mạng mới, đưa khối đầu tiên lên FPGA, chọn camera, theo dõi điểm

Viết 02/01/2027. [Đề xuất], Đã xong T1, T2, F1 đến F6, C1, C3, K1 đến K8. **Đang train (T3)**, bắt đầu 10:47. Hai phần chạy cùng lúc được: train chạy trên server, FPGA làm trên laptop.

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

**IMU đi cùng [Đề xuất]: module ICM-42688-P, loại 8 chân có chữ INT và FSY.** Giá tra 02/01/2027, chưa gồm phí giao.

| IMU | Giá | Nhiễu đo xoay (càng thấp càng tốt) | Nhiễu gia tốc | Chân nhận xung chụp |
| --- | --- | --- | --- | --- |
| **ICM-42688-P** | khoảng 235.000 đ (Shopee, mẫu ZY-ICM-42688) | 0,0028 độ/s/√Hz | 70 µg/√Hz | Có (FSYNC), đã đọc trong datasheet |
| MPU6050 (GY-521) | 88.000 đ (Hshop) | 0,005 | 400 | Chưa kiểm tra. Hãng đã ngừng sản xuất |
| ICM-20948 | 380.000 đ (IC Đây Rồi) | 0,015 | 230 | Chip có FSYNC, chưa kiểm tra module |
| BMI088 | 393.823 đ (Shopee) | 0,014 | 175 đến 230, hai tài liệu của hãng ghi khác nhau | Chưa thấy tài liệu nói rõ. Chịu rung tốt |

- Thầy hỏi loại 9 trục (02/01/2027): trong bảng chỉ ICM-20948 có, thêm 3 trục la bàn. OpenVINS, VINS-Mono, S-MSCKF, ORB-SLAM3 và Basalt đều chỉ nhận con quay và gia tốc (6 trục). Trong nhà từ trường bị lệch. Vẫn đề xuất ICM-42688-P, chờ thầy chọn.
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

## Không làm trong đợt này

Khối đổi cỡ và FAST trên FPGA; train ở dạng 8 bit; đổi chương trình webcam sang mạng mới.
