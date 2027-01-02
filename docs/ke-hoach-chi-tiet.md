# Kế hoạch chi tiết: train mạng mới, đưa khối đầu tiên lên FPGA, chọn camera

Viết 02/01/2027. [Đề xuất], Đã xong T1, T2, F1 đến F4, C1. **Đang train (T3)**, bắt đầu 10:47. F5 đã viết file Jupyter, chờ chạy trên board. Hai phần chạy cùng lúc được: train chạy trên server, FPGA làm trên laptop.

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
- Chạy lại: `.venv\Scripts\python.exe hls\chay.py`. Vitis HLS lỗi khi đường dẫn có dấu ngoặc, nên file này chép sang thư mục tạm rồi mới chạy.
- Giả lập coi RAM luôn đưa kịp dữ liệu. Trên board RAM phải chia với ARM nên có thể chậm hơn.

**Kết quả F4 (02/01/2027):** đã có file nạp `build/hls/xam_mo.bit` và `xam_mo.hwh`, chưa nạp lên board.

- Kịp 100 MHz, mỗi nhịp còn dư 2,6 trong 10 nano giây.
- Cỡ mạch thật, gồm cả phần nối với ARM và RAM: 4.111 LUT (7,7%), 5.807 FF (5,5%), 5 BRAM 36K (3,6%), 3 DSP (1,4%).
- Điện Vivado ước lượng cho cả chip: 1,47 W.
- Làm lại: `.venv\Scripts\python.exe hls\chay.py csynth export noi_mach`, khoảng 9 phút.

**Chuẩn bị F5:** `pynq/thu_xam_mo.ipynb`, danh sách 8 file cần chép lên board nằm ở đầu file đó (đã gom sẵn vào `build/len-board/`). Mới chạy thử trên laptop với mạch giả: mạch đúng thì báo 100/100, cố tình làm hỏng 4 kiểu thì đều phát hiện.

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
| [OV9281 ống kính 3 mm](https://www.alibaba.com/product-detail/1MP-OV9281-Mini-USB-HD-Industrial_1601175072724.html), rẻ mà đủ dùng | Không | 90 độ | khoảng 57 điểm ảnh | 827.859 đ, miễn phí giao, đã bán 28 |
| [OV9782](https://www.alibaba.com/product-detail/Global-Shutter-USB3-0-COLOR-Image_1600334037089.html) | Có | không ghi | chưa biết | 1.201.730 đ, miễn phí giao. Trang ghi lẫn tên chip khác (IMX214), phải hỏi lại |
| [AR0234 của Haozhou](https://www.alibaba.com/product-detail/2MP-AR0234-90FPS-HDR-Facial-Recognition_1601615757511.html), 1920×1200, **nghiêng về mẫu này** | Có hoặc không, tùy chọn | 95 độ (góc chéo) | khoảng 78 điểm ảnh | 1.468.781 đ, miễn phí giao, đã bán 70 |
| [AR0234 của HSTD](https://www.alibaba.com/product-detail/2MP-USB-Camera-Module-1080p-AR0234_1601355961990.html), 2 MP | không ghi | không ghi | chưa biết | 1.068.204 đ, miễn phí giao |
| [OG05B1B](https://www.alibaba.com/product-detail/HS-OG05B1B-5MP-Global-Shutter-Auto_1601626091918.html), 5 MP | Không | 100 độ | khoảng 102 điểm ảnh | 2.456.870 đ, phí giao phải hỏi. Tự lấy nét nên không hợp với phần tự đi |

- Tính mặt rộng với giả định góc ghi trên trang là góc chéo và hình không méo. Theo bảng mặt thu nhỏ trong `CLAUDE.md`, 33 điểm ảnh thì ảnh xám đúng tên 94%, 55 điểm ảnh thì 98%.
- Hình to thì nặng hơn: ở 1920×1200, dây USB 2.0 không chở nổi hình gốc 20 hình/giây, camera phải nén (MJPEG) và ARM phải giải nén. Phần tự đi dùng bản thu nhỏ, hình to chỉ để cắt mặt.
- Camera tự lấy nét thì tiêu cự thay đổi, làm sai phần tính vị trí. Chọn loại lấy nét cố định.
- Góc hẹp hơn thì mặt to hơn, nhưng mỗi hình thấy ít cảnh hơn, nên phần tự đi có thể khó hơn khi quay nhanh. Chưa thử.

| # | Việc | Ai làm |
| --- | --- | --- |
| C1 | Tìm và so giá trên Alibaba | Đã xong 02/01/2027 |
| C2 | Hỏi shop: có méo không, chọn bản màu được không, lấy nét cố định không, chạy Linux không, có kèm dây USB không, chỉnh tay độ sáng được không | Người dùng gửi |
| C3 | Chọn mẫu | Người dùng và thầy |
| C4 | Đặt mua, trả tiền, hỏi phần thuế | Người dùng |
| C5 | Có camera thì thử trên laptop: nhận mặt ở 1, 2, 3 m và theo dõi điểm khi lia camera | Làm chung |

## Không làm trong đợt này

Khối đổi cỡ, FAST và KLT trên FPGA; train ở dạng 8 bit; đổi chương trình webcam sang mạng mới.
