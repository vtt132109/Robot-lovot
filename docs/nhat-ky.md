# Nhật ký dự án

Ghi việc đã làm từng ngày, để cuối tuần lấy ra viết báo cáo cho thầy. Ngày mới nhất ở trên cùng.
Repo công khai: không ghi tên thật người thân, mật khẩu hay địa chỉ mạng vào đây.

## 02/01/2027

**Tóm tắt:** phần tự đi đã ghép được camera với IMU, sai số 9,5 cm trên đoạn bay 58,6 m. Mạng nhận mặt tự train đã chạy được: nhận đúng 91,2%, còn kém SFace (98,5%).

### Đã làm

1. **Loại cặp điểm ghép sai bằng RANSAC** (`python/loai_sai.py`), bước thứ ba của phần tự đi
   - Cặp đúng tăng từ 94,6% lên 98,4%, ngang OpenCV (98,5%), chấm bằng vị trí thật của bộ EuRoC.
   - Thử thêm dữ liệu giả có tới 50% cặp sai, camera đứng yên, chỉ xoay, nhìn tường phẳng: vẫn lọc được.
   - Mất khoảng 14 ms trên laptop, OpenCV 2–4 ms.
2. **Lấy điểm đều hơn** (`python/tim_diem.py`): chia hình thành 40 ô, mỗi ô tối đa 20 điểm
   - Điểm phủ 28,8 trên 40 ô, trước đó 14,1. Sau khi lọc, 99,5% cặp là đúng.
   - Đổi lại tìm điểm lâu hơn: 14,3 ms thay vì 6 ms.
3. **Đọc IMU và vẽ cùng hình camera** (`python/doc_imu.py`)
   - Gia tốc trung bình đổi về hệ thật là 9,78 m/s², đúng bằng trọng lực, nên đọc đúng.
4. **Theo dõi điểm qua nhiều hình bằng KLT** (`python/theo_doi.py`), tự viết
   - Giống OpenCV khi chưa bù sáng. Bù sáng xong thì đúng hơn: 99,6% điểm so với 98,4%, chấm bằng vị trí thật.
   - Mỗi hình có trung bình 138–188 điểm đã theo dõi được từ 11 hình. Ghép ORB nối tiếp chỉ được khoảng 29.
   - Khoảng 94 ms mỗi hình trên laptop, chậm hơn OpenCV nhiều.
5. **Tính vị trí chỉ bằng IMU** (`python/vi_tri_imu.py`), mượn đáp án làm chỗ bắt đầu, chưa ghép camera
   - Lệch 1,1 cm sau 0,5 giây, 4,0 cm sau 1 giây, nhưng 1,4 m sau 5 giây.
   - Không trừ độ lệch sẵn của IMU thì 5 giây lệch tới 21,4 m.
6. **Ghép camera với IMU** (`python/ghep.py`), tự viết theo cách MSCKF. Lúc đầu đứng yên 4 giây để tự tìm hướng, không mượn đáp án
   - Cả bài bay 58,6 m, sai số 9,5 cm (mức đề ra dưới 50 cm).
   - Bịt camera từng đoạn 3 giây, bỏ bớt 85% số điểm, hay cho 20% điểm dò sai thì vẫn ra 7–11 cm.
   - Giờ của camera và IMU lệch nhau 20 ms thì sai số lên 18,8 cm, nên robot thật phải khớp giờ hai cảm biến.
   - Mới thử một bài bay chậm.
7. **Thử nhận mặt khi mặt nhỏ** (giả lập đứng xa camera), 5 người công khai và 300 người lạ
   - Mặt rộng 33 điểm ảnh, khoảng 2 m với camera OV9281: gọi đúng tên 97% với ảnh màu, 94% với ảnh xám.
   - Dưới 28 điểm ảnh thì kém nhanh: ở 22 điểm ảnh, ảnh xám chỉ còn 60%.
   - Đây là ảnh thu nhỏ từ ảnh nét, camera thật sẽ kém hơn.
8. **Train xong mạng nhận mặt của riêng mình, 40 vòng trên server** (VFace10K, 452.454 ảnh, khoảng 2 tiếng 5 phút)
   - Nhận đúng 91,2% khi cho nhầm 1%, SFace 98,5% với cùng cách chấm. Thử gọi tên 5 người: đúng 118/144, không nhầm ai trong 300 người lạ; SFace đúng 140/144, nhầm 1.
   - File mạng 4,0 MB, SFace 38,7 MB.
9. **Thử mạng đó ở dạng số 8 bit** (`python/thu_int8.py`), vì DPU của KV260 chỉ tính số 8 bit
   - Đổi thẳng thì hỏng, còn 4,1%. Thêm hai cách sửa, không cần train lại, thì được 85,3%.
   - Mới giả lập trên laptop, chưa chạy trên DPU thật.
10. **Chuẩn bị bộ ảnh lớn hơn, VFace100K**: tải và tách xong trên server (4.161.743 ảnh, 99.955 người)
    - Chạy 1 vòng để đo giờ: 30,6 phút. Vậy 10 vòng khoảng 5 tiếng. Chưa train thật.
11. **Rà lại cả kế hoạch, so với các bài báo.** Đổi 4 chỗ trong plan: theo dõi điểm bằng KLT thay cho ghép ORB, thử DPU B4096 trước, lên KV260 dùng mạng tự train thay SFace, làm phần rủi ro trước.

12. **Khối đổi xám + làm mờ thành mạch FPGA** (`hls/xam_mo.cpp`), cho chip của PYNQ-Z1, dùng Vitis HLS 2024.1
    - Giống hệt Python, 0/307.200 điểm lệch, cả ở bản C lẫn khi giả lập mạch.
    - 3,08 ms mỗi ảnh ở 100 MHz, ARM của board mất 14,2 ms. Mạch chiếm khoảng 7% LUT, 1% DSP (ước lượng).
    - Đã nối với ARM bằng Vivado và tạo được file nạp. Kịp 100 MHz; cỡ thật 4.111 LUT (7,7%), 5 BRAM (3,6%), 3 DSP (1,4%).
    - Viết sẵn `pynq/thu_xam_mo.ipynb` để chạy 100 lần trên board và so với ARM. Mới đầu thử trên laptop với mạch giả.
    - **Đã chạy trên board thật:** giống hệt Python 100/100 lần, 3,24 ms mỗi ảnh. ARM mất 14,26 ms (C tự viết) và 20,18 ms (OpenCV). Tính cả dọn cache là 3,70 ms, thêm chép ảnh là 7,41 ms.
    - Lần đầu mạch chỉ chạy ở 62,5 MHz vì Vivado tính sai nhịp gốc của board; đặt lại 100 MHz thì đúng.
13. **Tìm camera** chụp cả hình cùng lúc. Nghiêng về AR0234 màu, USB 3.0, có dây kích chụp để khớp giờ với IMU, khoảng 2,3 triệu trên Alibaba, chưa tính thuế. Phương án rẻ: OV9281 đen trắng, khoảng 830 nghìn. Thầy đã nói camera đen trắng cũng được. Chưa mua.
14. **Thầy chốt camera có dây kích chụp** (AR0234 của Kayeton, khoảng 2,3 triệu). IMU đi cùng: đề xuất module ICM-42688-P loại có chân FSY, khoảng 235.000 đ. Chưa mua.
15. **Theo dõi điểm KLT: từ Python sang SystemC, C rồi FPGA** (`python/klt_nguyen.py`, `systemc/thu_nho.cpp`, `systemc/klt.cpp`, `c/klt.c`, `hls/klt.cpp`)
    - Đổi sang số nguyên và bớt số lần dời ô: sai số cả đường đi 9,3 cm, bản cũ 9,5 cm.
    - Bản SystemC giống hệt Python, 562 điểm, 0 số lệch.
    - Ước lượng trên FPGA 200 MHz: 2,1 đến 2,5 ms mỗi hình, xấu nhất 4,1 ms, mức đề ra 5 ms. Phải xử lý 8 điểm ảnh mỗi nhịp và làm xen kẽ 3 điểm.
    - Bản C (`c/klt.c`) cũng giống hệt Python. Đo cho 200 điểm: laptop 4,0 đến 4,6 ms, ARM của PYNQ-Z1 108 đến 123 ms, OpenCV trên ARM đó 294 đến 401 ms. Dùng cả 2 nhân thì còn 48 đến 62 ms, vẫn không kịp.
    - Bản FPGA chạy thật trên PYNQ-Z1: giống hệt Python 150/150 lần, 4,1 đến 5,5 ms ở 100 MHz, chiếm 45% LUT và 78% DSP.
    - Cho chip KV260: kịp 200 MHz, 21% LUT, 13% DSP, ước 2,1 đến 2,7 ms. Chưa có board để đo.
    - Đã chốt: dò điểm ở FPGA, thu nhỏ hình ở ARM, giữ bản C để đối chiếu.
16. **Biến đổi ảnh khi train** (`python/train_mat.py`, thêm `--bien-doi`): cắt lệch, làm mờ, đổi sáng, che một ô. Mỗi kiểu gặp ở 1/5 số ảnh
    - Rà lại thì thấy một lỗi: làm tối ảnh thì chỗ tối nhất lại sáng lên. Đã sửa.
    - Train thử trên laptop với bộ nhỏ LFW, 50 vòng: không biến đổi 39,2% và 37,6%, có biến đổi **49,9% và 50,0%** (chạy hai cặp). Chưa thử với bộ lớn trên server.
17. **Lệnh thử mạng nhận mặt** (`python/thu_mang.py`): gọi tên 5 người công khai trên 144 ảnh, thêm 300 người lạ, luôn so với SFace
    - Ngưỡng 0,5: SFace đúng 140/144, mạng tự train 40 vòng 118/144. Cộng thêm ảnh lật thì mạng tự train được 124/144. Nhóm người lạ dùng để chấm: cả hai không nhầm ai.
    - Chọn ngưỡng thấp hơn (0,378) thì mạng tự train đúng 142/144, nhưng nhầm 6/150 người lạ. SFace không bị vậy.
    - `python/doi_onnx.py` giờ đặt được tên file ra, để không ghi đè mạng cũ.
18. **Thầy hỏi IMU 9 trục.** Có ICM-20948, thêm 3 trục la bàn. Nhưng OpenVINS, VINS-Mono, S-MSCKF, ORB-SLAM3 và Basalt đều chỉ dùng 6 trục, nên đề xuất ICM-42688-P. **Thầy đã chọn con này.** Đã lập kế hoạch 10 bước, từ mua tới ghép với camera (phần I của `docs/ke-hoach-chi-tiet.md`). Chưa mua.
19. **Tách riêng 6 việc làm được khi chưa có IMU và camera** (phần N của `docs/ke-hoach-chi-tiet.md`): thử mạng mới, thử bài bay nhanh hơn, khối tìm góc FAST, khối đọc IMU giả lập, phần ghép bằng C, nhận lại chỗ cũ.
20. **Thử phần ghép camera + IMU với hai bài bay nhanh hơn** (N2): bài vừa lệch 8,6 cm trên 75,9 m, bài khó 7,7 cm trên 78,9 m. Không phải sửa thuật toán. `python/ghep.py` giờ gõ thêm tên bài là chạy được
    - Bay nhanh thì giờ camera và IMU phải khớp chặt hơn: bài khó lệch 5 ms thì 18 đến 24 cm, 10 ms thì 65 đến 71 cm, 20 ms thì hỏng hẳn. Vì vậy camera có dây kích chụp là cần.
21. **Train xong mạng nhận mặt trên VFace100K** (10 vòng, khoảng 5 tiếng trên server): nhận đúng **93,2%**, mạng cũ 91,2%, SFace 98,5%
    - Đổi sang 8 bit chỉ còn mất khoảng 2 điểm (91,4%), mạng cũ mất 6 điểm.
    - Gọi tên 5 người công khai, ngưỡng 0,5: đúng 130/144, mạng cũ 118/144, không nhầm ai trong 300 người lạ. Cộng thêm ảnh lật thì 133/144.
22. **Khối đọc IMU và phát xung chụp bằng SystemC** (`systemc/doc_imu.h`, `systemc/doc_imu.cpp`), thử với IMU giả lập theo datasheet
    - 1 phút giả lập: đủ 12.000 số đo và 1.200 xung chụp, không mất gì, giờ đúng từng nhịp.
    - Đứt dây, nhầm chip, IMU báo trễ, ARM bận quá lâu: khối đều báo lỗi. Chưa thử với chip thật.
23. **Đang train lại VFace10K, 40 vòng, có biến đổi ảnh** trên server, từ 15:49, khoảng 2 tiếng. Mọi cài đặt khác giống lần được 91,2%.
24. **Khối tìm góc FAST** bằng Python, SystemC và C (`tim_goc`): ba bản giống hệt nhau và giống OpenCV
    - Ước lượng mạch ở 100 MHz: 3,66 ms mỗi hình. Bản C trên ARM của PYNQ-Z1 mất khoảng 1,2 giây, nên khối này phải ở FPGA.
    - Thay ORB bằng FAST: bài dễ sai 11,03 cm (ORB 9,5, mức đề ra 11), bài vừa 8,0 cm (ORB 8,6). Chưa đổi, vẫn dùng ORB.
25. **Phần ghép camera + IMU bằng C** (`c/ghep.c`), gồm cả lọc điểm sai
    - Giống Python trên cả ba bài, 6.771 hình, lệch chưa tới một phần tỉ cm.
    - Mỗi hình: laptop 0,8 ms (Python 19 ms), ARM của PYNQ-Z1 trung bình 29 đến 33 ms, hình nặng nhất 146 ms.
    - Chưa biết KV260 có kịp 20 ms không: trung bình có thể kịp, những hình nặng thì có thể vượt.
26. **Nhận lại chỗ cũ** (`python/cho_cu.py`): robot quay lại chỗ từng đi thì tự sửa vị trí
    - Sai số: bài dễ 10,2 xuống 8,5 cm, bài vừa 8,6 xuống 7,4 cm, bài khó 8,0 xuống 7,7 cm.
    - Cố tình cho vị trí lệch dần thì kéo về được: 21,3 xuống 9,1 cm, 14,1 xuống 8,4 cm, 17,7 xuống 10,4 cm.
    - Không nhận nhầm chỗ nào. Bỏ sót khá nhiều, nhưng sót thì đỡ hại hơn nhầm.
    - Chưa thử hai chỗ giống hệt nhau, và đồ đạc bị dời.
27. **Giả lập robot bánh xe** (`python/gia_lap_banh_xe.py`), vì bộ EuRoC quay từ máy bay nhỏ
    - Không có encoder (bộ đếm vòng quay bánh xe): chạy thẳng 4,5 m lệch 99 cm, chạy vòng tròn đều thì hỏng hẳn.
    - Có encoder: lệch khoảng 3 cm. Vậy **cần hỏi thầy động cơ có encoder không**.
    - Một phần do bộ lọc của mình: xe bắt đầu chạy từ từ thì máy tưởng đang đứng yên. Đã sửa, xem mục 30.
28. **Tra công cụ DPU của KV260:** trên giấy thì biên dịch được mạng trước khi có board, cần tải khoảng 6,4 GB. AMD không còn hỗ trợ nên phải tính tải sẵn. Chưa tải, chưa thử.
29. **Giảm giờ của những hình nặng** ở phần ghép camera + IMU: mỗi hình chỉ xét 12 điểm
    - Hình lâu nhất trên ARM của PYNQ-Z1: 145 ms còn 33 ms. Ước trên KV260 khoảng 16 ms, mức là 20 ms, chưa đo.
    - Đổi lại sai số tăng nhẹ: 9,5 lên 10,2 cm, 8,6 giữ nguyên, 7,7 lên 8,1 cm. Giờ camera và IMU lệch 5 ms thì kém hơn trước.
30. **Sửa lỗi máy tưởng xe chạy chậm là đứng yên**, cả bản Python và C
    - Giả lập chạy thẳng 4,5 m, mọi thứ đo đúng tuyệt đối: lệch 327 cm còn 1,5 cm. Có nhiễu: 20,6 m còn 39 cm.
    - Ba bài EuRoC gần như không đổi.
31. **Mạng nhận mặt train có biến đổi ảnh đã xong:** nhận đúng **94,6%** (lần không biến đổi 91,2%), giả lập 8 bit còn 93,4%
    - Hơn cả mạng train trên bộ lớn gấp 10 (93,2%). SFace vẫn hơn: 98,5%.
    - Từ 18:02 đang train bộ lớn VFace100K 10 vòng có biến đổi ảnh, khoảng 5 tiếng rưỡi.
32. **Chọn ngưỡng cho mạng mới với 5.744 người lạ:** ngưỡng 0,39 nhầm khoảng 1,4% và gọi đúng 143/144, ngưỡng 0,42 nhầm 0,6% và đúng 139/144
    - Mặt rộng 28 điểm ảnh vẫn gọi đúng 96 đến 97%, mạng cũ 83 đến 89%.
    - Mỗi người nên đăng ký ít nhất 5 ảnh.
33. **Viết phần nhận lại chỗ cũ bằng C** (`c/cho_cu.c`): giống Python trên ba bài, ARM của PYNQ-Z1 mất khoảng 0,4 đến 0,5 giây mỗi mốc, lâu nhất 1,2 giây, nên phải chạy ở luồng riêng
    - Sửa một lỗi ở cả hai bản: đứng yên hơn 10 giây thì mốc kế tiếp bị mất nhiều điểm.
34. **Đổi mạng nhận mặt sang 8 bit và biên dịch cho KV260** bằng công cụ của AMD (`dpu/`): nhận đúng 94,7%, bản số thực 94,6%, cả mạng chạy được trên DPU
    - Chưa chạy trên board thật nên chưa biết nhanh chậm. Mạng tìm mặt (YuNet) chưa thử.
35. **Tìm cách train tốt hơn:** đã viết hai cách, mạng rộng gấp rưỡi và học theo SFace. Mạng rộng xếp hàng chạy trên server sau lần train bộ lớn, học theo SFace thì chờ quyết định vì không còn là tự train hoàn toàn
36. **Bộ lọc nhớ hình thưa ra khi chạy chậm** (`python/ghep.py`, `c/ghep.c`): xe giả lập không encoder chạy thẳng lệch 99 cm còn 7 cm, vòng tròn từ hỏng còn 70 cm
    - Ba bài EuRoC thành 8,9, 8,7 và 9,1 cm (trước 10,2, 8,6, 8,0). ARM của PYNQ-Z1 trung bình 18 đến 25 ms, lâu nhất 34 ms.
    - Quay nhanh mà không có encoder thì vẫn hỏng, nên vẫn cần encoder.
37. **Đưa tốc độ bánh xe (encoder) vào bộ lọc**, cả Python và C: xe giả lập bị trượt bánh 1 giây thì lệch 1,2 cm, trước đó 8,2 cm
    - Chưa có encoder thật nên mới thử trên xe giả lập. Cỡ bánh xe phải đo đúng, sai 5% thì quãng đường sai 5%.
38. **Tắt máy bật lại vẫn nhớ chỗ cũ** (`python/cho_cu.py`, `c/cho_cu.c`): khoảng 7 đến 9 giây là biết mình đang đứng đâu trong bản đồ cũ
    - Thử 24 phòng giả có hai chỗ giống hệt nhau: trước 8 đến 10 phòng bị nhận nhầm, giờ 0.
    - Phòng tường trơn hoặc gạch lặp lại thì hay không tìm ra chỗ.
39. **Cả phần tự đi chạy trong một chương trình C** (`c/tu_di.c`): đọc hình và IMU rồi tự ra vị trí, lệch 8,4 đến 9,6 cm, ngang bản Python
    - Chạy trên PYNQ-Z1 giống hệt laptop, nhưng mỗi hình mất khoảng 520 ms, mức là 50 ms. Tìm góc và dò điểm chiếm gần hết, hai việc này phải ở FPGA.
    - Mô tả điểm tự viết còn yếu ở bài khó: nhận ra chỗ cũ 15 lần, dùng ORB của OpenCV thì 29 lần.

### Vướng mắc và cách xử lý

- **Hai lần đầu train thật 40 vòng trên VFace10K đều bị hỏng** (lần ba thì được, xem dưới). Lần 1: nhận đúng lên 54,2% ở vòng 4 rồi tụt còn 23,0% ở vòng 7, vì mặt ai cũng ra gần cùng một dãy số (khác người giống nhau 0,966). Lần 2, sau khi sửa lớp cuối: loss ra số vô hạn ngay vòng 1.
- Đọc lại tài liệu thì đây là lỗi đã biết của MobileFaceNet khi train thẳng bằng ArcFace:
  - [AirFace](https://arxiv.org/abs/1907.12256): dãy 128 số, train thẳng thì hỏng sau khoảng 1.600 bước, phải train softmax (không phạt) trước.
  - [CurricularFace](https://arxiv.org/abs/2004.00288): trên CASIA-WebFace, góc phạt 0,5 thì hỏng ở khoảng bước 2.400; góc 0,45 thì chạy được, LFW 99,10%.
  - [Code của nhóm ArcFace](https://github.com/deepinsight/insightface/tree/master/recognition/arcface_torch): chặn bước sửa ở mức 5, mấy lớp cuối tính bằng số 32 bit, dãy 512 số.

- **Tìm ra một cách sửa lỗi mạng bị sập.** Cách tính phạt của mình đúng công thức trong bài báo, nhưng khi các mặt đã hơi giống nhau thì nó đẩy chúng giống nhau thêm. Code gốc của nhóm ArcFace coi phần phạt là số cố định lúc tính hướng sửa. Làm theo thì vòng 7 được 74,6% và còn đang lên, bản cũ 23,0%. Một cách khác còn tốt hơn: giảm hệ số phóng to của ArcFace từ 64 xuống 32, vòng 7 được 82,4%. Đã dùng cách này để train đủ 40 vòng và đặt làm mặc định. Thử riêng 7 cách sửa: 5 cách không bị sập trong 7–8 vòng đầu, góc phạt 0,45 gần sập, tính 4 lớp cuối bằng số 32 bit thì vẫn sập. Bảng đầy đủ ở `CLAUDE.md`.
- **KLT mất điểm hàng loạt, có đoạn đúng 3 hình một lần.** Không phải do camera quay nhanh, mà do camera tự chỉnh sáng. Bù độ sáng trong từng ô thì hết: điểm sống lâu ít nhất từ 7 lên 90.

### Học được

- Chỉ dùng IMU thì đúng trong khoảng 1 giây đầu, sau đó lệch rất nhanh vì sai số bị cộng dồn hai lần. Vì vậy phải ghép với camera.
- IMU đoán nhanh nhưng lệch dần, camera thì không lệch dần. Ghép lại: IMU đoán, camera sửa.
- IMU luôn có độ lệch sẵn: chỉ cộng dồn tốc độ xoay thì sau 1 giây đã lệch 4,53 độ. Trừ độ lệch đó đi thì còn 0,32 độ.

## 01/01/2027

**Tóm tắt:** xong phần SystemC của khuôn mặt: đổi xám + làm mờ và đổi cỡ (giống hệt bản Python), giả lập thời gian DPU và ARM, rồi ghép cả dây chuyền. Ước lượng một lượt 2 mặt mất 31,5–68,9 ms, mức cho phép 100 ms.

### Đã làm

1. **Khối đổi xám + làm mờ bằng SystemC** (`systemc/xam_mo.cpp`)
   - 4 khối nối nhau bằng hàng đợi, chạy cùng lúc như dây chuyền: đọc ảnh → đổi xám → làm mờ → nhận kết quả.
   - So với Python: 0/307.200 điểm lệch. Ảnh ngẫu nhiên, trắng hết, kẻ sọc cũng giống hệt.
   - Cố tình sửa sai 1 điểm trong đáp án thì chương trình phát hiện được.
   - Thời gian giả lập: 3,08 ms mỗi ảnh ở 100 MHz, 1,54 ms ở 200 MHz.
2. **Khối đổi cỡ bằng SystemC** (`systemc/doi_co.cpp`)
   - Thu nhỏ 640×480 thành 320×240, mỗi điểm mới pha từ 4 điểm cũ. Chỉ nhớ 1 hàng ảnh (1.920 byte).
   - So với Python: giống hệt. Thử 6 cỡ ảnh, mỗi cỡ 4 loại ảnh, đều đúng; không có lỗi tràn số.
   - Thời gian giả lập: 3,07 ms mỗi ảnh ở 100 MHz (plan cho phép 5 ms).
   - Tách phần hai khối cùng dùng ra `systemc/chung.h`.
3. **Khối giả lập thời gian DPU và ARM** (`systemc/gia_lap.cpp`)
   - Ước lượng từ số đo thật của AMD trên KV260 và của OpenCV trên board ARM cùng loại.
   - DPU B512: tìm mặt 20,4 ms, embedding 18,9 ms mỗi mặt. Vừa đủ mức 30 và 20 ms, nhưng vượt nếu thực tế chậm hơn 65%.
   - DPU B1152: 9,9 ms và 9,2 ms, trường hợp xấu vẫn đạt.
   - ARM với 2 mặt: 7,6 ms.
   - Cố tình làm sai giờ và làm mất việc thì chương trình phát hiện được.
4. **Ghép cả dây chuyền khuôn mặt** (`systemc/day_chuyen.cpp`)
   - Thử 2 cỡ DPU, 2 cỡ ảnh tìm mặt, bình thường và xấu nhất, mỗi loại với 0, 1, 2, 5 mặt.
   - Một lượt 2 mặt: B512 mất 68,9 ms (ảnh 640×480) hoặc 53,6 ms (ảnh 320×240); B1152 mất 38,9 hoặc 31,5 ms.
   - Chỉ có một trường hợp vượt 100 ms: B512, ảnh 640×480, chậm hơn ước lượng 65% (113,6 ms).
5. **Tìm hiểu camera và phương án rẻ hơn, không dùng Jetson** (đã ghi vào plan ở mức đề xuất, chưa chốt)
   - Camera cho phần tự đi nên là loại chụp cả hình cùng lúc (global shutter), ví dụ OV9281 bản USB khoảng 26 USD. Camera nhận mặt thì webcam USB thường là đủ.
   - Board rẻ hơn KV260 (249 USD): Orange Pi 5 dùng chip RK3588S, bản 4 GB khoảng 126 USD (11/2026).
   - Chip RK3588 chạy MobileNetV2 khoảng 459 hình/giây với 1 nhân AI, KV260 với DPU B4096 khoảng 337 hình/giây (số của hai hãng, cách đo khác nhau).
6. **Tìm bộ ảnh được phép dùng để train** (mới tìm hiểu, chưa tải)
   - **VFace** (bản sau của HSFace, cùng nhóm làm): ảnh máy tạo, tốt nhất tìm được tới giờ. VFace10K 0,5 triệu ảnh, 1,6 GB, LFW 99,35%; VFace100K 4 triệu ảnh, 13,3 GB, LFW 99,52%. Kho code ghi MIT, trang chứa ảnh không ghi giấy phép riêng.
   - Bộ lớn ảnh người thật: VGGFace2 đã gỡ link ở trang gốc; Glint360K (17 triệu ảnh) ghi chỉ cho nghiên cứu phi thương mại.
   - HSFace10K: ảnh mặt do máy tạo, 0,5 triệu ảnh, 1,72 GB, trang tải ghi giấy phép MIT, không cần xin. Tác giả báo LFW 98,87%.
   - DigiFace-1M (Microsoft): ảnh 3D do máy tạo, 1,22 triệu ảnh, khoảng 25 GB, chỉ cho nghiên cứu phi thương mại. LFW 95,40%.
   - CASIA-WebFace: ảnh thật, 494.414 ảnh, 4,1 GB, LFW 99,38%. Trang gốc ghi chỉ cho nghiên cứu và giáo dục, phải ký đơn rồi được cấp tài khoản mới tải được. Hiện link file đơn bị lỗi 404 và trang ghi dịch vụ duyệt đơn "pending" (đang chờ), nên chưa xin được ngay.
7. **Nạp thẻ nhớ 64 GB và cho PYNQ-Z1 chạy xa laptop**
   - Ghi PYNQ 3.1.1, rồi đọc lại toàn bộ 8,3 GB: giống hệt file gốc. Ghi 16,6 MB/giây, đọc 18,6 MB/giây.
   - Ghi thử 814 mẫu rải khắp phần còn lại của thẻ, đọc ra đúng hết: thẻ đủ 64 GB thật.
   - Cắm vào board: khởi động được, hệ thống tự mở rộng ra 57 GB, còn trống 49 GB. Thẻ này không dùng được cho KV260 (cần nạp lại bằng Ubuntu cho Kria).
   - Cấp điện bằng cục sạc, nối dây mạng vào cục mạng: laptop dùng Wi-Fi mở được Jupyter, không cần cáp USB nữa. Board có internet.
   - Chưa thử HDMI và webcam khi dùng cục sạc.
8. **Khối C đầu tiên: đổi xám + làm mờ** (`c/xam_mo.c`)
   - Giống hệt Python từng điểm ảnh (0/307.200 điểm lệch). Thử thêm 7 loại ảnh: ngẫu nhiên, trắng, đen, sọc dọc, sọc ngang, ô cờ, chỉ có viền, đều đúng.
   - Thời gian trên laptop: đổi xám 0,22 ms, làm mờ 0,51 ms, cả hai 0,73 ms.
   - Chạy trên ARM của PYNQ-Z1, cũng giống hệt Python: 18,8 ms với `-O2`, 14,2 ms khi bật tối ưu cao hơn. Đây là số đo đầu tiên trên board thật. Bản giả lập FPGA là 3,08 ms.
   - Cố ý sửa sai 1 điểm trong dữ liệu mẫu thì chương trình báo "CHUA DAT". Bộ dò lỗi bộ nhớ không thấy lỗi.
9. **Khối C thứ hai: đổi cỡ** (`c/doi_co.c`), thu nhỏ 640×480 xuống 320×240
   - Giống hệt Python (0/230.400 giá trị lệch). Thử 6 cỡ ảnh × 4 loại ảnh đều đúng.
   - Thời gian trên laptop: 1,46 ms, bản Python là 8,2 ms.
   - Chạy trên ARM của PYNQ-Z1, cũng giống hệt Python: 36,8 ms với `-O2`, 21,1 ms khi bật tối ưu cao hơn. Bản giả lập FPGA là 3,07 ms.
   - Trên cùng ARM đó, OpenCV đổi cỡ chỉ mất 3,8 ms, còn đổi xám + làm mờ mất 21,7 ms.
   - Tách phần đọc file, so sánh, đo giờ ra `c/chung.h` để hai khối dùng chung. Chạy lại khối đổi xám + làm mờ vẫn đúng.
10. **Bắt đầu phần tự đi: đọc hình và tìm điểm** (`python/tim_diem.py`)
   - Tải Vicon Room 1 của bộ EuRoC (5,76 GB, trang chính thức ETH Zurich, chỉ cho dùng phi thương mại), giải nén bài dễ `V1_01_easy`. Dữ liệu để trong `data/`, không đưa lên GitHub.
   - Tìm trung bình 493 điểm mỗi hình, khoảng 6 ms trên laptop. Phần so điểm ở mục 15.
11. **Thầy chốt cảm biến: 1 camera + 1 IMU**, vì số cổng của kit có hạn. Camera dùng chung cho nhận mặt và tự đi.
   - Tìm thuật toán phù hợp: MSCKF (OpenVINS, sai số 0,160 m) và VINS-Mono (0,187 m), đo trên EuRoC. Nghiêng về MSCKF.
   - Có bài đã đưa VINS-Mono sửa đổi lên Zynq-7020, cùng dòng chip với PYNQ-Z1.
   - Camera dùng chung cần chụp cả hình cùng lúc, ít nhất 1280×800. Chưa mua (xem mục 14).
12. **Viết code tự train mạng nhận mặt** (`python/mang_mat.py`, `python/train_mat.py`, `python/cat_mat_lfw.py`)
   - Mạng MobileFaceNet (1,0 triệu tham số), cách chấm điểm ArcFace, tự lưu sau mỗi vòng. Tắt ngang rồi chạy tiếp được.
   - Chạy thử trên laptop (RTX 3050) với 153 người, 4.130 ảnh: 50 vòng hết khoảng 5 phút, loss giảm từ hơn 40 xuống gần 0.
   - Chấm trên 300 người mạng chưa thấy bao giờ: nhận đúng 41% cặp cùng người (cho phép nhầm 1%). SFace có sẵn được 98,5%. Mới là chạy thử code, chưa phải mạng để dùng.
13. **Thầy cho dùng server để train.** Đã vào được: GPU TITAN RTX 24 GB, CPU 48 luồng, ổ cứng trống 109 GB.
   - Đã cài PyTorch 2.9.1, tải VFace10K (1,6 GB) và tách ra đủ 452.454 ảnh, 10.000 người (`python/tach_vface.py`).
   - Chạy thử 1 vòng: 175 giây, khoảng 2.590 ảnh/giây. Ước lượng 40 vòng hết khoảng 2 tiếng. Chưa train thật.
14. **Tìm chỗ mua linh kiện ở Việt Nam** (mới tra giá, chưa mua)
   - Camera: nghiêng về OV9281 USB, đen trắng, 1.990.000 đ ở proe.vn. Thử trên ảnh LFW: ảnh xám nhận đúng 98,3%, ảnh màu 98,5%, nên không bắt buộc có màu.
   - IMU: MPU6050, 88.000 đ ở hshop.vn, để tập trước.
   - KV260: MLAB 11,8 triệu chưa VAT, dientu.vn 15,5 triệu, DigiKey đang hết hàng. Nguồn 12V bán riêng.
15. **So điểm giữa hai hình** (`python/so_diem.py`), bước thứ hai của phần tự đi
   - Tự viết phép đếm bit khác nhau, kết quả giống hệt OpenCV (0/63.349 cặp khác).
   - Chấm bằng vị trí thật của bộ EuRoC: trung bình 321 cặp điểm mỗi hai hình, 92,5% khớp. Mất 5,9 ms trên laptop.
   - Chưa tính vị trí camera. Chưa loại các cặp ghép sai (khoảng 7,5%). Điểm còn dồn vào một chỗ (bảng ca-rô).

### Vướng mắc và cách xử lý

- Mạng của server chậm (khoảng 1 MB/giây, dây mạng chỉ chạy 10 Mb/s) nên tải bị ngắt giữa chừng. Viết cho tải tiếp từ chỗ dở, rồi kiểm tra lại file là đúng.
- Lần ghép đầu, chương trình tự báo "CHUA DAT": khối bộ nhớ báo xong rồi xóa ảnh ngay, khối kia mở ra xem thì ảnh còn 0 byte. Sửa bằng cách gom đủ ảnh mới rồi mới thay ảnh cũ.

### Học được

- Loss gần 0 chưa chắc là mạng giỏi: với 153 người, mạng học thuộc lòng người đã thấy nhưng chỉ nhận đúng 41% với người lạ. Cần nhiều người hơn, không phải train lâu hơn.
- So hai cài đặt thì phải giữ nguyên mọi thứ khác. Lúc đầu so tốc độ học 0,1 (15 vòng) với 0,02 (50 vòng) là chưa công bằng. Chạy lại cùng mức 50 vòng, xem ở vòng 25: 0,02 được 41%, 0,1 được 23%.
- Code viết kiểu dây chuyền cho FPGA có thể rất chậm trên ARM (đổi cỡ: 21,1 ms, OpenCV chỉ 3,8 ms). Muốn biết có nên đưa lên FPGA không thì phải so với cách viết tốt nhất cho ARM.
- 1 camera + 1 IMU khó biết đúng quãng đường khi robot chạy thẳng đều. Thêm encoder bánh xe thì khắc phục được.
- Các khối chạy cùng lúc thì phải cẩn thận thứ tự: báo "xong" rồi mới sửa dữ liệu là bên kia có thể đọc nhầm.
- DPU không chạy hết tốc độ lý thuyết: tính từ bảng của AMD, mạng nhỏ kiểu MobileNet chỉ đạt khoảng 17–40%.
- Chạy kiểu dây chuyền thì 2 khối chỉ mất gần bằng thời gian của 1 khối (3,08 ms thay vì khoảng 6,2 ms).
- Làm mờ 3×3 chỉ cần nhớ 2 hàng ảnh (1.280 byte) thay vì cả ảnh (307.200 byte).

### Chưa làm

- Chưa train thật trên server. Chưa chọn số vòng và tốc độ học cho bộ VFace10K.
- Phần C mới có 2 khối: đổi xám + làm mờ, đổi cỡ. Chưa đưa khối nào lên FPGA.
- Chưa biết động cơ được cấp có encoder không.
- Chưa chốt cỡ DPU: B512 cần thu nhỏ ảnh mới an toàn, B1152 tốn nhiều tài nguyên hơn. Chưa thử tìm mặt ở ảnh 320×240 có còn thấy mặt ở xa không.
- Dây chuyền chưa tính đọc camera, Linux và phần tự đi chạy cùng lúc.
- Các thời gian trên là giả lập với giả định 1 điểm mỗi nhịp, chưa phải số đo trên FPGA.

### Ghi chú cho báo cáo

- Commit trong ngày: `958fe71`, `06cce22`, `801d515`, `d781eee`, `fa9b2d2`.

## 31/12/2026

**Tóm tắt:** chốt plan, viết xong phần khuôn mặt bằng Python trên laptop (tìm mặt, so mặt, đăng ký, gọi tên), cài xong board PYNQ-Z1 và cho nó tìm mặt trên hình lấy từ dây HDMI.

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
7. **Việc 3: đăng ký 5 người** (`python/dang_ky.py`)
   - Lấy 5 vận động viên trong bộ ảnh công khai LFW, mỗi người 10 ảnh, đóng vai người thân.
   - Mỗi ảnh thành 128 con số, lấy trung bình thành một dãy cho mỗi người.
8. **Việc 4: gọi tên hoặc báo "người lạ"** (`python/nhan_dien.py`)
   - Đọc ảnh trong thư mục hoặc webcam. Đã thử với ảnh và webcam thật: đưa ảnh trên điện thoại trước webcam thì máy nhận ra, tự đứng trước webcam thì máy báo đúng "người lạ".
   - Ý tưởng cho robot sau này: tự chụp khi nhìn rõ mặt rồi tự ghi nhớ. Đã ghi vào plan, chưa làm.
   - Ngưỡng 0,363: đúng 25/25 ảnh người quen, nhưng nhầm 2/20 người lạ. Nâng lên 0,5.
   - Thử lại bằng ảnh chưa dùng lần nào, ngưỡng 0,5: đúng tên 115/119 ảnh (4 ảnh còn lại báo "người lạ"), nhầm 0/300 người lạ.
9. **Tìm hiểu robot LOVOT** (`docs/nghien-cuu-lovot.md`)
   - Đọc blog kỹ thuật và trang chính hãng: cách nhớ mặt, làm bản đồ, mạch điều khiển, hành vi.
   - Đáng chú ý: LOVOT nối camera và IMU vào cùng một FPGA để đồng bộ thời gian, hợp với hướng KV260.
   - Thầy muốn làm một con giống LOVOT chạy trên KV260. Đã chốt: giống về chức năng, trước mắt cần phần nhận người và phần tự đi, dùng camera + IMU trước. Không có hạn; khung và động cơ được cấp sau.
10. **Việc 5: tự nhớ người mới** (`python/tu_nho.py`)
    - Bấm phím `n` (thay cho chạm vào robot), máy đợi mặt đủ to, đủ nét, đủ sáng, nhìn thẳng rồi lấy 5 mẫu và hỏi tên.
    - Chỉ lưu dãy số, không lưu ảnh. Có lệnh xóa một người.
    - Đã thử bằng webcam giả lập với ảnh công khai: nhớ và gọi lại đúng tên; hình nhòe, hình tối, người khác chen vào thì không lấy mẫu.
    - Đã thử webcam thật: máy nhớ rồi gọi đúng tên. Lần đầu hình bị đứng vì chờ gõ tên ở cửa sổ lệnh, đã sửa thành gõ tên ngay trên cửa sổ hình.
11. **Chuẩn bị sang SystemC** (`python/khoi_anh.py`, `python/do_khoi.py`)
    - Tự viết khối đổi xám, làm mờ, đổi cỡ bằng số nguyên. So với OpenCV: đổi xám và làm mờ giống hệt, đổi cỡ lệch nhiều nhất 1/255.
    - Lưu đầu vào, đầu ra của 7 khối để sau này so với bản SystemC và C. Đọc lại vẫn ra đúng kết quả.
    - Thời gian trên laptop: đổi cỡ 8,2 ms, tìm mặt 6,5 ms, embedding 6,0 ms, làm mờ 3,4 ms, đổi xám 3,3 ms; căn mặt và so sánh dưới 0,1 ms.
12. **Cài SystemC** (`systemc/vi_du.cpp`)
    - Dùng Ubuntu 24.04 trong WSL, g++ 13.3, SystemC 2.3.4.
    - Chạy được ví dụ 2 khối nối nhau bằng hàng đợi FIFO, đồng hồ giả lập ra đúng 50 ns.

### Vướng mắc và cách xử lý

- **Board không nhận được hình từ laptop**, báo "No incoming video signal detected".
  - Đã loại trừ: dây (đổi dây vẫn bị), đồng hồ trong FPGA (đúng 200 MHz), tín hiệu laptop phát ra (đúng chuẩn 720p).
  - Nguyên nhân: bộ nhận HDMI trong `base.bit` đặt `kClkRange = 1`, chỉ dành cho tín hiệu từ 120 MHz. Board lại tự khai là màn hình 720p nên laptop phát 74,25 MHz.
  - Cách xử lý: viết `pynq/ep_1080p.py` để ép laptop phát 1080p thật (148,5 MHz).
- **Chị em ruột dễ nhầm:** Venus Williams (không đăng ký) giống Serena Williams tới 0,47–0,51, sát ngưỡng 0,5. Người nhà thường giống nhau nên khi dùng cho gia đình thật phải thử kỹ chỗ này. Chưa xử lý.
- **Ảnh chụp cách nhiều năm thì không nhận ra:** đưa ảnh Serena Williams trên điện thoại trước webcam thì ra "nguoi la 0.29". Ảnh đăng ký chụp khoảng đầu những năm 2000. Thử vài ảnh công khai của cô ấy: năm 2006 được 0,54–0,65, năm 2022 chỉ còn 0,27–0,33 (ít ảnh, chỉ để tham khảo). Quay lại màn hình điện thoại cũng làm điểm giảm thêm. Cách xử lý: thử bằng ảnh cùng thời; với gia đình thật thì đăng ký bằng ảnh mới, chụp bằng chính camera của robot.
- **Ubuntu cũ trong WSL không mở được:** file ổ đĩa của nó không còn trên máy. Đã cài một bản riêng tên `Lovot`, không đụng tới bản cũ.
- **Board bị tắt ngang vài lần** (đụng công tắc, rớt jumper). Kiểm tra lại thì thẻ nhớ vẫn đọc ghi bình thường.

### Học được

- Notebook: `In [*]` là đang chạy, `In [số]` là chạy xong. Ô không in gì vẫn có thể đã chạy đúng.
- Màn hình tự khai với máy tính nó nhận được độ phân giải nào, máy tính dựa vào đó để phát hình.
- "Bắt được nhịp" chưa có nghĩa là đọc được hình.

### Chưa làm

- SystemC: đã có dữ liệu mẫu và công cụ, chưa viết khối nào của robot.
- Tự train mạng embedding: chưa chọn bộ ảnh, chưa rõ cấu hình server của thầy.

### Ghi chú cho báo cáo

- Model YuNet, SFace, bộ ảnh LFW, hệ PYNQ và bài mẫu HDMI là đồ có sẵn, không phải tự làm.
- Code và phần dò lỗi có Claude hỗ trợ.
- Ảnh chụp các bước HDMI: `data/chup-hdmi-in/` (chỉ có trên máy).
- Commit trong ngày: `de27b50`, `02c3091`, `0578234`, `9b90209`, `cea4e74`, `5e0a491`, `f3b495c`, `4085536`, `27ca9d5`, `38308f9`, `4e21edd`, `2d25eb9`.
