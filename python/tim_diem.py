# VIỆC 6: đọc hình của bộ EuRoC, tìm các điểm dễ nhận ra và vẽ lên.
#
# Đây là bước đầu của phần tự đi. Điểm dễ nhận ra thường là góc bàn, góc tranh, mép cửa...
# Khi camera di chuyển, các điểm này trôi đi trên hình. Nhìn chúng trôi thế nào
# thì sau này tính được camera đã di chuyển ra sao. File này mới chỉ TÌM điểm, chưa tính vị trí.
#
# Hình nằm ở data/euroc/V1_01_easy/mav0/cam0/data (cam0 là camera bên trái).
# Chạy:  .venv\Scripts\python.exe python\tim_diem.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import sys    # đọc tên bài gõ sau lệnh, dừng chương trình và báo lỗi
import time   # đo thời gian

import cv2    # OpenCV, thư viện xử lý ảnh

from tim_mat import THU_MUC_DU_AN, XANH_LA   # dùng lại 2 thứ đã có ở việc 1


# Gõ thêm tên bài ở cuối lệnh, như V1_02_medium, thì chạy bài đó. Không gõ thì chạy bài dễ.
# sys.argv là những gì gõ sau chữ python: số 0 là tên file này, số 1 là tên bài.
TEN_BAI = sys.argv[1] if len(sys.argv) > 1 else "V1_01_easy"
THU_MUC_HINH = THU_MUC_DU_AN / "data" / "euroc" / TEN_BAI / "mav0" / "cam0" / "data"
SO_DIEM = 500     # lấy tối đa 500 điểm mỗi hình, đúng mức ghi trong plan
SO_UNG_VIEN = 4000   # lúc đầu tìm dư ra chừng này điểm, rồi mới chọn lại
SO_COT, SO_HANG = 8, 5   # chia hình thành 8 x 5 = 40 ô
MOI_O = 20        # mỗi ô giữ nhiều nhất chừng này điểm
MS_MOI_HINH = 50  # camera của EuRoC chụp 20 hình mỗi giây, tức là 50 ms một hình


def tao_bo_tim_diem():
    """Tạo bộ tìm điểm ORB, cách đã chọn trong plan: nhanh và hợp với FPGA."""
    # fastThreshold: điểm phải sáng hoặc tối hơn xung quanh ít nhất 10 mức. Mặc định là 20;
    # hạ xuống 10 để chỗ ít hoa văn cũng có điểm.
    return cv2.ORB_create(SO_UNG_VIEN, fastThreshold=10)


def chon_deu(diem, rong, cao):
    """Chọn lại các điểm cho trải đều khắp hình: mỗi ô chỉ giữ MOI_O điểm rõ nhất.

    Không chia ô thì điểm dồn hết vào chỗ nhiều hoa văn (như bảng ca-rô), chỗ khác gần như trống.
    Điểm càng trải rộng thì sau này tính vị trí camera càng chắc.
    """
    dem = {}   # mỗi ô đã giữ bao nhiêu điểm
    giu = []
    # response là độ rõ của điểm. Xếp từ rõ nhất tới mờ nhất, rồi lần lượt bỏ vào ô.
    for d in sorted(diem, key=lambda d: d.response, reverse=True):
        x, y = d.pt
        o = (int(x * SO_COT / rong), int(y * SO_HANG / cao))   # điểm này nằm ở ô nào
        if dem.get(o, 0) < MOI_O:   # ô chưa có trong bảng đếm thì coi như đang là 0
            dem[o] = dem.get(o, 0) + 1
            giu.append(d)
    return giu[:SO_DIEM]   # vẫn không quá 500 điểm mỗi hình


def tim_diem(bo_tim_diem, hinh):
    """Đầu vào: một hình đen trắng. Đầu ra: danh sách điểm và mô tả của từng điểm.

    Mỗi điểm có vị trí (x, y) trên hình. Mô tả là 32 số (256 bit) tả vùng quanh điểm đó,
    để hình sau nhận ra đúng điểm này. Bước này chưa dùng tới mô tả.
    """
    # None ở đây nghĩa là tìm trên cả hình, không chừa vùng nào.
    diem = bo_tim_diem.detect(hinh, None)
    cao, rong = hinh.shape
    # Chọn điểm xong mới tính mô tả, khỏi mất công cho những điểm bị bỏ.
    diem, mo_ta = bo_tim_diem.compute(hinh, chon_deu(diem, rong, cao))
    return diem, mo_ta


def ve_diem(hinh, diem):
    """Trả về hình màu, mỗi điểm tìm được là một vòng tròn nhỏ màu xanh."""
    # Hình gốc đen trắng, phải đổi sang hình 3 màu thì mới vẽ màu xanh lên được.
    hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
    for d in diem:
        x, y = d.pt   # pt là viết tắt của point: vị trí của điểm, là số lẻ
        cv2.circle(hinh_mau, (round(x), round(y)), 3, XANH_LA, 1)  # bán kính 3, nét dày 1
    return hinh_mau


def chay_video(tieu_de, xu_ly):
    """Chiếu lần lượt các hình EuRoC. File so_diem.py cũng dùng lại hàm này.

    xu_ly là một hàm: nhận vào một hình, trả về hình đã vẽ, dòng chữ cần hiện, và số ms đã tính.
    """
    # glob("*.png") là lấy mọi file đuôi .png. Tên file là giờ chụp (tính bằng nano giây),
    # nên sorted (xếp theo tên) cũng là xếp đúng thứ tự thời gian.
    cac_file = sorted(THU_MUC_HINH.glob("*.png"))
    if not cac_file:
        sys.exit(f"Không thấy hình nào trong: {THU_MUC_HINH}")
    tong_ms = 0

    # enumerate vừa đếm vừa lấy từng file. start=1 là đếm từ 1.
    for so_thu_tu, file in enumerate(cac_file, start=1):
        bat_dau = time.perf_counter()
        hinh = cv2.imread(str(file), cv2.IMREAD_GRAYSCALE)   # đọc hình dạng đen trắng
        if hinh is None:   # file hỏng hoặc giải nén thiếu
            sys.exit(f"Không đọc được hình: {file}")

        hinh_mau, chu, ms = xu_ly(hinh)
        tong_ms += ms
        cv2.putText(hinh_mau, f"{so_thu_tu}/{len(cac_file)}  {chu}  {ms:.1f} ms",
                    (10, 25), cv2.FONT_HERSHEY_SIMPLEX, 0.6, XANH_LA, 2)
        cv2.imshow(tieu_de, hinh_mau)

        # Trừ đi thời gian đã dùng để video chạy gần đúng tốc độ thật. Ít nhất phải chờ 1 ms.
        da_dung = (time.perf_counter() - bat_dau) * 1000
        if cv2.waitKey(max(1, int(MS_MOI_HINH - da_dung))) == ord("q"):
            break

    cv2.destroyAllWindows()
    print(f"Da xem {so_thu_tu} hinh, tinh trung binh {tong_ms / so_thu_tu:.1f} ms moi hinh")


def main():
    bo_tim_diem = tao_bo_tim_diem()

    def xu_ly(hinh):
        bat_dau = time.perf_counter()
        diem, _ = tim_diem(bo_tim_diem, hinh)
        ms = (time.perf_counter() - bat_dau) * 1000    # đổi giây ra mili giây
        return ve_diem(hinh, diem), f"{len(diem)} diem", ms

    chay_video("Tim diem - nhan q de thoat", xu_ly)


# Chỉ chạy main khi mở trực tiếp file này, không chạy khi file khác import nó.
if __name__ == "__main__":
    main()
