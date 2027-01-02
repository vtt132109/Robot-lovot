# BƯỚC N3: tự viết khối tìm góc FAST, chỉ dùng số nguyên, để sau này thay bộ ORB của OpenCV.
#
# Cách nhìn một điểm ảnh: lấy 16 điểm trên vòng tròn bán kính 3 quanh nó. Nếu có 9 điểm LIỀN NHAU
# đều sáng hơn nó quá 10 mức, hoặc đều tối hơn nó quá 10 mức, thì nó là góc.
# Sau đó trong mỗi ô 3 x 3 chỉ giữ góc rõ nhất, vì quanh một góc thật thường có vài điểm cùng đạt.
#
# Chạy:  .venv\Scripts\python.exe python\tim_goc.py
# Máy sẽ so với FAST của OpenCV, rồi lưu dữ liệu mẫu vào data/mau/ (không lên GitHub), N là 0 tới 6:
#   gocN.vao.bin   hình 752 x 480, mỗi điểm ảnh 1 byte
#   gocN.ra.bin    đáp án, cùng cỡ với hình: 0 là không phải góc, khác 0 là độ rõ của góc
# Bản SystemC (systemc/tim_goc.cpp) và bản C (c/tim_goc.c) phải ra giống hệt file .ra.bin.

import time   # đo thời gian

import cv2          # OpenCV, ở đây chỉ dùng để đọc hình, để so kết quả, và để gói điểm cho theo_doi.py
import numpy as np  # tính toán trên cả bảng số cùng lúc

from do_khoi import THU_MUC_MAU
from tim_diem import SO_COT, SO_HANG, THU_MUC_HINH

NGUONG = 10         # phải sáng hơn hoặc tối hơn QUÁ 10 mức. Đúng 10 thì chưa tính, giống OpenCV
VIEN = 3            # 3 hàng, 3 cột sát mép không xét, vì vòng tròn sẽ thò ra ngoài hình
MOI_O_GOC = 50      # mỗi ô của lưới 8 x 5 đưa ra nhiều nhất chừng này góc

# 16 điểm của vòng tròn, đi lần lượt theo một chiều. Mỗi cặp là (lệch ngang, lệch dọc) so với tâm.
VONG = [(0, 3), (1, 3), (2, 2), (3, 1), (3, 0), (3, -1), (2, -2), (1, -3),
        (0, -3), (-1, -3), (-2, -2), (-3, -1), (-3, 0), (-3, 1), (-2, 2), (-1, 3)]


def rut_9(lech, chon):
    """Với mỗi đoạn 9 điểm liền nhau trên vòng, lấy số nhỏ nhất (chon là np.minimum) hoặc lớn nhất."""
    # Mẹo để khỏi so từng đoạn 9 số: gộp 2 số liền nhau, rồi 4, rồi 8, cuối cùng thêm số thứ 9.
    # np.roll là xoay vòng danh sách, nên điểm số 15 nối tiếp với điểm số 0.
    hai = chon(lech, np.roll(lech, -1, axis=0))
    bon = chon(hai, np.roll(hai, -2, axis=0))
    tam = chon(bon, np.roll(bon, -4, axis=0))
    return chon(tam, np.roll(lech, -8, axis=0))


def do_ro(hinh):
    """Độ rõ của từng điểm ảnh, chưa bỏ bớt trong ô 3 x 3. Không phải góc thì là 0."""
    cao, rong = hinh.shape
    h = hinh.astype(np.int16)      # số nguyên 16 bit có dấu, vì phép trừ có thể ra số âm
    tam = h[VIEN:-VIEN, VIEN:-VIEN]
    # Dời cả hình theo từng hướng rồi trừ: ra 16 bảng, bảng k là điểm thứ k trên vòng trừ đi tâm.
    lech = np.stack([h[VIEN + dy:cao - VIEN + dy, VIEN + dx:rong - VIEN + dx] - tam for dx, dy in VONG])
    # Số nhỏ nhất trong 9 điểm mà vẫn lớn hơn 10, tức là cả 9 điểm đều sáng hơn quá 10 mức.
    sang = rut_9(lech, np.minimum).max(axis=0)
    # Tối hơn thì ngược lại: số lớn nhất trong 9 điểm mà vẫn nhỏ hơn -10. Đổi dấu để so chung.
    toi = -rut_9(lech, np.maximum).min(axis=0)
    ro = np.maximum(sang, toi)

    ra = np.zeros_like(hinh)       # bảng toàn số 0, cùng cỡ với hình, mỗi số 1 byte
    # Trừ 1 để giống OpenCV: độ rõ là ngưỡng cao nhất mà điểm này vẫn còn là góc.
    ra[VIEN:-VIEN, VIEN:-VIEN] = np.where(ro > NGUONG, ro - 1, 0)
    return ra


def giu_ro_nhat(ro):
    """Chỉ giữ điểm rõ hơn hẳn cả 8 điểm xung quanh. Hai điểm cạnh nhau rõ bằng nhau thì bỏ cả hai."""
    v = np.pad(ro, 1)              # thêm viền số 0, để điểm sát mép cũng có đủ 8 điểm xung quanh
    giu = ro > 0
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:           # bỏ qua chính nó
                giu &= ro > v[1 + dy:v.shape[0] - 1 + dy, 1 + dx:v.shape[1] - 1 + dx]
    return np.where(giu, ro, 0).astype(np.uint8)


def tim_goc(hinh):
    """Cả khối, đúng phần sẽ đưa lên FPGA. Đầu vào: hình xám. Đầu ra: bảng độ rõ, 0 là không phải góc."""
    return giu_ro_nhat(do_ro(hinh))


def chon_theo_o(bang):
    """Chia hình thành 8 x 5 ô, mỗi ô lấy nhiều nhất MOI_O_GOC góc rõ nhất. Trả về x, y, độ rõ.

    Phần này chạy trên ARM. Không chia ô thì điểm dồn hết vào chỗ nhiều hoa văn.
    """
    y, x = np.nonzero(bang)        # vị trí các chỗ khác 0, đi từ trên xuống, từ trái sang
    ro = bang[y, x].astype(int)
    o = (y * SO_HANG // bang.shape[0]) * SO_COT + x * SO_COT // bang.shape[1]   # điểm thuộc ô số mấy
    thu_tu = np.lexsort((-ro, o))  # xếp theo ô trước, cùng ô thì điểm rõ hơn đứng trước
    o = o[thu_tu]
    # searchsorted cho biết ô đó bắt đầu từ chỗ nào trong danh sách, trừ đi thì ra hạng của điểm trong ô.
    hang = np.arange(len(o)) - np.searchsorted(o, o)
    giu = thu_tu[hang < MOI_O_GOC]
    return x[giu], y[giu], ro[giu]


class BoTimGoc:
    """Dùng thay cho bộ ORB trong theo_doi.py: cùng lệnh detect, cùng kiểu kết quả."""

    def detect(self, hinh, _):     # _ là đầu vào không dùng tới, có chỉ để giống lệnh của OpenCV
        return [cv2.KeyPoint(float(x), float(y), 7, -1, float(r)) for x, y, r in zip(*chon_theo_o(tim_goc(hinh)))]


def fast_opencv(hinh, loc):
    """FAST của OpenCV, xếp thành bảng như của mình. loc: có bỏ bớt trong ô 3 x 3 hay không."""
    bo = cv2.FastFeatureDetector_create(NGUONG, loc, cv2.FAST_FEATURE_DETECTOR_TYPE_9_16)
    bang = np.zeros_like(hinh)
    for d in bo.detect(hinh, None):
        # Khi không lọc thì OpenCV không tính độ rõ, nên chỉ đánh dấu bằng số 1.
        bang[int(d.pt[1]), int(d.pt[0])] = d.response if loc else 1
    return bang


def cac_hinh_thu():
    """7 hình để thử: 3 hình thật, rồi hình một màu, kẻ sọc, và hai kiểu ngẫu nhiên."""
    cac_file = sorted(THU_MUC_HINH.glob("*.png"))
    for i in (786, 1172, 675):     # cùng 3 hình với do_klt.py
        yield f"hình thật số {i}", cv2.imread(str(cac_file[i]), cv2.IMREAD_GRAYSCALE)
    co = (480, 752)
    yield "một màu", np.full(co, 128, np.uint8)
    y, x = np.indices(co)          # bảng số hàng và bảng số cột của từng điểm ảnh
    # Sọc chéo ở nửa trên, ca-rô ở nửa dưới. Ca-rô đen trắng cho góc rõ nhất có thể.
    soc = np.where(y < 240, (x + y) // 6 % 2, (x // 9 + y // 9) % 2)
    yield "kẻ sọc", (soc * 255).astype(np.uint8)
    nn = np.random.default_rng(0)  # số 0 là hạt giống: lần nào chạy cũng ra cùng một hình
    yield "ngẫu nhiên", nn.integers(0, 256, co, dtype=np.uint8)
    # Chỉ có vài mức sáng chênh nhau 10 hoặc 11: bắt được lỗi so "lớn hơn" nhầm thành "lớn hơn hoặc bằng".
    yield "ngẫu nhiên ít mức", nn.choice(np.array([100, 110, 111, 121], np.uint8), co)


def main():
    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)
    dat = True
    for so, (ten, hinh) in enumerate(cac_hinh_thu()):   # enumerate: vừa lấy số thứ tự, vừa lấy giá trị
        bat_dau = time.perf_counter()
        ro = do_ro(hinh)
        ra = giu_ro_nhat(ro)
        ms = (time.perf_counter() - bat_dau) * 1000     # đổi giây ra mili giây
        lech_truoc = np.count_nonzero((ro > 0) != fast_opencv(hinh, False))   # so vị trí
        lech_sau = np.count_nonzero(ra != fast_opencv(hinh, True))            # so cả vị trí lẫn độ rõ
        dat &= lech_truoc == 0 and lech_sau == 0
        hinh.tofile(THU_MUC_MAU / f"goc{so}.vao.bin")
        ra.tofile(THU_MUC_MAU / f"goc{so}.ra.bin")
        print(f"Hình {so} ({ten}): {np.count_nonzero(ro)} góc, lọc ô 3x3 còn {np.count_nonzero(ra)}, "
              f"chia ô còn {len(chon_theo_o(ra)[0])}. Lệch OpenCV: {lech_truoc} trước lọc, {lech_sau} sau lọc. {ms:.0f} ms")
    print("ĐẠT: giống hệt OpenCV" if dat else "CHƯA ĐẠT")


if __name__ == "__main__":
    main()
