# VIỆC 11: tính vị trí chỉ bằng IMU, rồi chấm với vị trí thật của EuRoC.
#
# IMU không cho biết mình đang ở đâu. Nó chỉ cho biết đang xoay nhanh cỡ nào và bị đẩy mạnh cỡ nào.
# Nhưng biết lúc đầu đứng đâu, quay mặt về đâu, đi nhanh cỡ nào, thì cộng dồn từng chút sẽ ra:
#   tốc độ xoay -> cộng dồn -> đang quay mặt về đâu
#   gia tốc     -> cộng dồn -> đang đi nhanh cỡ nào -> cộng dồn lần nữa -> đang ở đâu
# Sai một chút thì cũng bị cộng dồn, nên càng lâu càng lệch xa. Vì vậy sau này phải ghép với camera.
#
# File này mượn vị trí thật làm chỗ bắt đầu, và mượn luôn độ lệch có sẵn của IMU (bias).
# Robot thật không có hai thứ đó, phải tự tìm ra. Chưa ghép với camera.
#
# Trên hình: bên phải là căn phòng nhìn từ trên xuống. Đường xanh là đường đi thật,
# đường cam là đường tính từ IMU. Cứ 5 giây lại cho đường cam bắt đầu lại từ vị trí thật.
# Chạy:  .venv\Scripts\python.exe python\vi_tri_imu.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import sys    # dừng chương trình và báo lỗi
import time   # đo thời gian

import cv2          # OpenCV, ở đây chỉ dùng để vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from doc_imu import CHU, FILE_IMU, LUOI, MAU_TRUC, NEN, doc_imu   # dùng lại việc 9
from tim_diem import THU_MUC_HINH, chay_video                     # dùng lại việc 6


FILE_THAT = THU_MUC_HINH.parents[1] / "state_groundtruth_estimate0" / "data.csv"
TRONG_LUC = np.array([0, 0, 9.81])   # trục z của căn phòng hướng lên trời
GIAY_CHAY = 5                        # mỗi lần chỉ chạy bằng IMU 5 giây rồi bắt đầu lại
CAC_MOC = (0.5, 1, 2, 5)             # chấm độ lệch sau chừng này giây
SO_LAN_CHAM = 30                     # chấm từ 30 chỗ bắt đầu khác nhau, rải đều cả bài
XANH, CAM = MAU_TRUC["x"], MAU_TRUC["y"]


def gan_nhat(cac_gio, gio):
    """Trong dãy giờ đã xếp sẵn, giờ nào gần gio nhất? Trả về số thứ tự.

    Giờ của IMU và của đáp án lệch nhau vài trăm phần tỉ giây, nên không thể tìm số bằng đúng.
    """
    k = np.clip(np.searchsorted(cac_gio, gio), 1, len(cac_gio) - 1)   # searchsorted: giờ đầu tiên không nhỏ hơn
    return k - 1 if gio - cac_gio[k - 1] < cac_gio[k] - gio else k    # so với giờ đứng ngay trước nó


def bang_xoay(w, x, y, z):
    """Đổi 4 số chỉ hướng (quaternion, cách ghi của file đáp án) thành bảng xoay 3 x 3.

    Bảng xoay nhân với một mũi tên đo theo IMU thì ra mũi tên đó đo theo căn phòng.
    """
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def doc_that(file):
    """Đọc đáp án. Mỗi hàng có vị trí (3 số), hướng (4), vận tốc (3), bias xoay (3), bias gia tốc (3)."""
    if not file.exists():
        sys.exit(f"Không thấy file vị trí thật: {file}")
    gio = np.loadtxt(file, delimiter=",", usecols=0, dtype=np.int64)   # đọc riêng để không mất chữ số
    that = np.loadtxt(file, delimiter=",", usecols=range(1, 17))
    # File chỉ ghi 6 chữ số, nên 4 số chỉ hướng hơi sai cỡ. Chia lại cho đúng độ dài 1.
    that[:, 3:7] /= np.linalg.norm(that[:, 3:7], axis=1, keepdims=True)
    return gio, that


def xoay_them(goc):
    """Bảng xoay khi quay một góc nhỏ. goc: 3 số, quay quanh x, y, z bao nhiêu radian (công thức Rodrigues)."""
    lon = np.linalg.norm(goc)       # quay tổng cộng bao nhiêu
    if lon < 1e-9:                  # gần như không quay: trả về bảng "giữ nguyên", tránh chia cho 0
        return np.eye(3)
    x, y, z = goc / lon             # quay quanh trục nào
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + np.sin(lon) * k + (1 - np.cos(lon)) * k @ k   # dấu @ là nhân hai bảng số


def mot_buoc(huong, van_toc, vi_tri, xoay, gia_toc, giay):
    """Đi tới lần đo kế tiếp của IMU, cách đây giay giây.

    xoay (radian/giây) và gia_toc đều có 2 hàng: lần đo trước và lần đo này, đã trừ bias.
    """
    huong_moi = huong @ xoay_them((xoay[0] + xoay[1]) / 2 * giay)    # lấy trung bình hai lần đo
    # Đổi gia tốc sang hướng của căn phòng rồi bỏ trọng lực, vì đứng yên IMU vẫn báo 9.81.
    day = (huong @ gia_toc[0] + huong_moi @ gia_toc[1]) / 2 - TRONG_LUC
    # Quãng đường = vận tốc x thời gian + nửa gia tốc x thời gian bình phương.
    vi_tri_moi = vi_tri + van_toc * giay + day * giay ** 2 / 2
    return huong_moi, van_toc + day * giay, vi_tri_moi


class ChayBangImu:
    """Giữ hướng, vận tốc, vị trí hiện tại, và cộng dồn dần theo từng lần đo."""

    def __init__(self, gio_imu, xoay, gia_toc, gio, that, tru_bias=True):
        """gio, that: giờ và một hàng của đáp án, dùng làm chỗ bắt đầu."""
        self.gio_imu = gio_imu
        # Trừ bias ngay từ đầu. Nhân với False là nhân với 0, tức là không trừ.
        self.xoay = np.radians(xoay) - that[10:13] * tru_bias     # radians: đổi độ sang radian
        self.gia_toc = gia_toc - that[13:16] * tru_bias
        self.vi_tri, self.huong, self.van_toc = that[:3], bang_xoay(*that[3:7]), that[7:10]
        self.i = gan_nhat(gio_imu, gio)    # đang ở lần đo thứ mấy

    def toi(self, gio):
        """Cộng dồn mọi lần đo cho tới giờ gio."""
        dich = gan_nhat(self.gio_imu, gio)
        while self.i < dich:
            hai = slice(self.i, self.i + 2)       # lần đo này và lần kế tiếp
            giay = (self.gio_imu[self.i + 1] - self.gio_imu[self.i]) / 1e9   # nano giây ra giây
            self.huong, self.van_toc, self.vi_tri = mot_buoc(
                self.huong, self.van_toc, self.vi_tri, self.xoay[hai], self.gia_toc[hai], giay)
            self.i += 1


def lech(may, that):
    """Lệch so với đáp án: bao nhiêu mét, và hướng lệch bao nhiêu độ."""
    con_lai = may.huong.T @ bang_xoay(*that[3:7])     # phải xoay thêm thế nào mới khớp đáp án
    # Khớp hẳn thì con_lai là bảng "giữ nguyên" (eye). Khác bảng đó càng nhiều thì góc lệch càng lớn.
    khac = np.linalg.norm(con_lai - np.eye(3)) / np.sqrt(8)
    return np.linalg.norm(may.vi_tri - that[:3]), np.degrees(2 * np.arcsin(min(khac, 1)))


def cham(imu, gio_that, that, tru_bias):
    """Chạy từ nhiều chỗ bắt đầu. Đầu ra: bảng [lần chạy][mốc giờ] gồm độ lệch mét và độ."""
    cuoi = np.searchsorted(gio_that, gio_that[-1] - int(max(CAC_MOC) * 1e9))   # chừa đủ 5 giây ở cuối
    ket_qua = []
    for dau in np.linspace(0, cuoi - 1, SO_LAN_CHAM).astype(int):   # linspace: chia đều
        may = ChayBangImu(*imu, gio_that[dau], that[dau], tru_bias)
        mot_lan = []
        for moc in CAC_MOC:
            gio = gio_that[dau] + int(moc * 1e9)
            may.toi(gio)
            mot_lan.append(lech(may, that[gan_nhat(gio_that, gio)]))
        ket_qua.append(mot_lan)
    return np.array(ket_qua)


def ve_phong(cao, duong_that, duong_tinh, goc, met, ten):
    """Vẽ căn phòng nhìn từ trên xuống, hình vuông cao x cao. ten: chú thích cho đường tính ra. goc: góc dưới trái, met: phòng rộng mấy mét."""
    o = np.full((cao, cao, 3), NEN, dtype=np.uint8)
    # Đổi mét sang điểm ảnh. Trên hình thì y tính từ trên xuống, nên phải lật lại.
    ra_diem = lambda p: np.rint(np.column_stack([p[:, 0] - goc[0], met - (p[:, 1] - goc[1])]) * cao / met).astype(np.int32)
    for m in range(1, int(met) + 1):       # kẻ lưới, mỗi ô 1 mét
        k = round(m * cao / met)
        cv2.line(o, (k, 0), (k, cao), LUOI, 1)
        cv2.line(o, (0, k), (cao, k), LUOI, 1)
    for duong, mau in ((duong_that, XANH), (duong_tinh, CAM)):
        cv2.polylines(o, [ra_diem(duong)], False, mau, 2, cv2.LINE_AA)
        cv2.circle(o, tuple(map(int, ra_diem(duong[-1:])[0])), 5, mau, -1)    # chấm tròn: đang ở đây
    for i, (chu, mau) in enumerate((("that", XANH), (ten, CAM), ("moi o luoi: 1 met", LUOI))):
        cv2.line(o, (10, 20 + i * 20), (30, 20 + i * 20), mau, 3)
        cv2.putText(o, chu, (38, 24 + i * 20), cv2.FONT_HERSHEY_SIMPLEX, 0.45, CHU, 1)
    return o


def main():
    imu = doc_imu(FILE_IMU)              # gồm giờ, tốc độ xoay, gia tốc
    gio_that, that = doc_that(FILE_THAT)

    print(f"Lech o muc thuong gap (trung vi cua {SO_LAN_CHAM} lan chay):")
    for tru_bias, ten in ((True, "da tru bias"), (False, "khong tru bias")):
        giua = np.median(cham(imu, gio_that, that, tru_bias), axis=0)    # median: số đứng giữa
        print(f"  {ten:15}" + "".join(f" | {moc} giay: {m * 100:.1f} cm, {do:.2f} do"
                                       for moc, (m, do) in zip(CAC_MOC, giua)))

    gio_hinh = iter(sorted(int(f.stem) for f in THU_MUC_HINH.glob("*.png")))
    goc = that[:, :2].min(axis=0) - 0.5                      # chừa nửa mét quanh đường đi
    met = (that[:, :2].max(axis=0) + 0.5 - goc).max()
    may, gio_dau, duong = None, 0, []

    def xu_ly(hinh):
        nonlocal may, gio_dau, duong
        gio = next(gio_hinh)
        k = gan_nhat(gio_that, gio)
        trong = np.full((hinh.shape[0], hinh.shape[0], 3), NEN, dtype=np.uint8)
        hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
        if not gio_that[0] <= gio <= gio_that[-1]:    # đầu và cuối bài không có đáp án
            return np.hstack([hinh_mau, trong]), "chua co vi tri that", 0

        bat_dau = time.perf_counter()
        if may is None or gio - gio_dau >= GIAY_CHAY * 1e9:
            may, gio_dau, duong = ChayBangImu(*imu, gio_that[k], that[k]), gio, []
        may.toi(gio)
        ms = (time.perf_counter() - bat_dau) * 1000
        duong.append(may.vi_tri)

        dau = gan_nhat(gio_that, gio_dau)
        phong = ve_phong(hinh.shape[0], that[dau:k + 1, :2], np.array(duong)[:, :2], goc, met, "chi dung IMU")
        met_lech, do_lech = lech(may, that[k])
        chu = f"sau {(gio - gio_dau) / 1e9:.1f} giay lech {met_lech * 100:.0f} cm, {do_lech:.1f} do"
        return np.hstack([hinh_mau, phong]), chu, ms

    chay_video("Vi tri chi bang IMU - nhan q de thoat", xu_ly)


if __name__ == "__main__":
    main()
