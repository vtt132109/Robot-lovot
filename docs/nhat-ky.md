# Nhật ký dự án

Ghi việc đã làm từng ngày, để cuối tuần lấy ra viết báo cáo cho thầy. Ngày mới nhất ở trên cùng.
Repo công khai: không ghi tên thật người thân, mật khẩu hay địa chỉ mạng vào đây.

## 31/12/2026

**Tóm tắt:** chốt plan, chạy được tìm mặt và so mặt bằng Python trên laptop, cài xong board PYNQ-Z1 và cho nó tìm mặt trên hình lấy từ dây HDMI.

### Đã làm

1. **Plan** (`CLAUDE.md`)
   - Đọc và ghi chú 33 bài báo, sửa plan theo đó: chia phần cứng / phần mềm, cỡ DPU, cách làm SLAM.
   - Thêm bước tự train mạng embedding theo yêu cầu của thầy (chưa bắt đầu).
   - Thêm PYNQ-Z1 làm board tạm trong lúc chờ KV260.
2. **Việc 1: tìm mặt qua webcam** (`python/tim_mat.py`)
   - Dùng model YuNet. Đã thử webcam thật, khung hiện đúng quanh mặt.
3. **Việc 2: so hai khuôn mặt** (`python/so_mat.py`)
   - Dùng model SFace, tự viết phép tính độ giống nhau (cosine), ra khớp với OpenCV.
   - Thử 6 ảnh công khai của 3 phi hành gia NASA, ngưỡng 0,363: đúng 15/15 cặp.
   - Cùng người 0,437–0,843; khác người cao nhất 0,329.
4. **Cài board PYNQ-Z1**
   - Đọc mã chip qua cáp USB, đúng là XC7Z020.
   - Ghi PYNQ 3.1.1 vào thẻ nhớ 32 GB, board khởi động được, mở được Jupyter từ laptop.
5. **HDMI OUT** (`pynq/thu_hdmi.ipynb`)
   - Board xuất 4 cột màu và dòng chữ ra TV, 1280×720.
6. **HDMI IN + tìm mặt trên board** (bài mẫu `opencv_face_detect_hdmi` có sẵn của PYNQ)
   - Laptop đưa hình vào HDMI IN, board tìm mặt rồi xuất ra HDMI OUT, 1920×1080.
   - Ảnh thử có 3 người, tìm đúng cả 3 mặt và 6 mắt, khoanh nhầm một khoé miệng thành mắt.
   - Tìm mặt mất khoảng 4 giây mỗi hình 1080p. Phần này chạy trên ARM bằng Haar; FPGA chỉ lo nhận và xuất hình.
   - TV chỉ cỡ 720p nên hình 1080p nhìn xấu. Sửa: nhận 1080p, thu nhỏ rồi mới tìm mặt và xuất 1280×720. Vẫn đủ 3 mặt, 6 mắt, không khoanh nhầm; mỗi hình còn khoảng 1,8 giây (thu nhỏ mất thêm 0,25 giây). Lúc mới đổi TV không lên hình; bật lại cổng ra và kiểm tra lại TV thì có hình.

### Vướng mắc và cách xử lý

- **Board không nhận được hình từ laptop**, báo "No incoming video signal detected".
  - Đã loại trừ: dây (đổi dây vẫn bị), đồng hồ trong FPGA (đúng 200 MHz), tín hiệu laptop phát ra (đúng chuẩn 720p).
  - Nguyên nhân: bộ nhận HDMI trong `base.bit` đặt `kClkRange = 1`, chỉ dành cho tín hiệu từ 120 MHz. Board lại tự khai là màn hình 720p nên laptop phát 74,25 MHz.
  - Cách xử lý: viết `pynq/ep_1080p.py` để ép laptop phát 1080p thật (148,5 MHz).
- **Board bị tắt ngang vài lần** (đụng công tắc, rớt jumper). Kiểm tra lại thì thẻ nhớ vẫn đọc ghi bình thường.

### Học được

- Notebook: `In [*]` là đang chạy, `In [số]` là chạy xong. Ô không in gì vẫn có thể đã chạy đúng.
- Màn hình tự khai với máy tính nó nhận được độ phân giải nào, máy tính dựa vào đó để phát hình.
- "Bắt được nhịp" chưa có nghĩa là đọc được hình.

### Chưa làm

- Việc 3: đăng ký 5 người trong bộ ảnh công khai.
- Việc 4: báo tên hoặc "người lạ".
- Tự train mạng embedding: chưa chọn bộ ảnh, chưa rõ cấu hình server của thầy.

### Ghi chú cho báo cáo

- Model YuNet, SFace, hệ PYNQ và bài mẫu HDMI là đồ có sẵn, không phải tự làm.
- Code và phần dò lỗi có Claude hỗ trợ.
- Ảnh chụp các bước HDMI: `data/chup-hdmi-in/` (chỉ có trên máy).
- Commit trong ngày: `de27b50`, `02c3091`, `0578234`, `9b90209`, `cea4e74`, `5e0a491`, `f3b495c`, `4085536`.
