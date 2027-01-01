# VIỆC 9: đọc IMU của EuRoC rồi vẽ ngay dưới hình camera, để thấy IMU đo cái gì.
#
# IMU là con chip nhỏ gắn cùng camera, đo 200 lần mỗi giây (camera chỉ chụp 20 hình mỗi giây):
#   - Tốc độ xoay: đang xoay nhanh cỡ nào, quanh 3 trục x, y, z. Đứng yên thì gần bằng 0.
#   - Gia tốc: đang bị đẩy về hướng nào, mạnh cỡ nào. Đứng yên VẪN có khoảng 9.8, vì có trọng lực.
#     Ở bộ này trục x hướng lên trên, nên đường x nằm quanh 9 chứ không quanh 0.
#
# Nhìn cùng lúc: hình camera xoay nhanh thì các đường ở ô "toc do xoay" phải lệch khỏi 0.
# File này mới chỉ đọc và vẽ, chưa dùng IMU để tính vị trí.
#
# Chạy:  .venv\Scripts\python.exe python\doc_imu.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import sys    # dừng chương trình và báo lỗi
import time   # đo thời gian

import cv2          # OpenCV, ở đây chỉ dùng để vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from tim_diem import THU_MUC_HINH, chay_video   # dùng lại việc 6


FILE_IMU = THU_MUC_HINH.parents[1] / "imu0" / "data.csv"   # parents[1] là lùi lên 2 thư mục
SO_GIAY = 10        # vẽ 10 giây gần nhất
CAO_O = 170         # mỗi ô vẽ cao 170 điểm ảnh
LE_TRAI = 50        # chừa bên trái để ghi số
LE_PHAI = 30        # chừa bên phải để ghi tên x, y, z
NEN, LUOI, CHU = (255, 255, 255), (225, 225, 225), (102, 102, 102)   # màu nền, đường kẻ, chữ
# Màu của x, y, z. OpenCV xếp theo thứ tự xanh dương, xanh lá, đỏ.
MAU_TRUC = {"x": (224, 125, 37), "y": (48, 114, 244), "z": (148, 184, 0)}


def doc_imu(file):
    """Đầu ra: giờ đo (nano giây), tốc độ xoay (độ/giây) và gia tốc (m/s2), mỗi hàng một lần đo."""
    if not file.exists():
        sys.exit(f"Không thấy file IMU: {file}")
    # Giờ đo có 19 chữ số. Đọc thành số lẻ sẽ mất mấy chữ số cuối, nên phải đọc riêng dạng số nguyên.
    gio = np.loadtxt(file, delimiter=",", usecols=0, dtype=np.int64)
    so = np.loadtxt(file, delimiter=",", usecols=range(1, 7))
    # File ghi tốc độ xoay bằng radian/giây. Đổi sang độ cho dễ hình dung: 360 độ là một vòng.
    return gio, np.degrees(so[:, :3]), so[:, 3:]


def ve_o(ten, giay, gia_tri, lon_nhat, rong):
    """Vẽ một ô có 3 đường x, y, z. giay là "cách đây mấy giây": từ -SO_GIAY tới 0."""
    o = np.full((CAO_O, rong, 3), NEN, dtype=np.uint8)
    tren, duoi = 28, CAO_O - 12
    so_ra_y = lambda v: tren + (lon_nhat - v) * (duoi - tren) / (2 * lon_nhat)   # số lớn thì nằm cao

    for v in (-lon_nhat, 0, lon_nhat):   # 3 đường kẻ ngang làm mốc
        y = round(so_ra_y(v))
        cv2.line(o, (LE_TRAI, y), (rong - LE_PHAI, y), LUOI, 1)
        cv2.putText(o, str(v), (8, y + 4), cv2.FONT_HERSHEY_SIMPLEX, 0.4, CHU, 1)
    cv2.putText(o, ten, (LE_TRAI, 17), cv2.FONT_HERSHEY_SIMPLEX, 0.45, CHU, 1)

    x = LE_TRAI + (giay / SO_GIAY + 1) * (rong - LE_PHAI - LE_TRAI)
    for i, (truc, mau) in enumerate(MAU_TRUC.items()):
        # clip: số vượt quá ô thì vẽ sát mép, không tràn ra ngoài.
        y = so_ra_y(np.clip(gia_tri[:, i], -lon_nhat, lon_nhat))
        duong = np.column_stack([x, y]).round().astype(np.int32)
        cv2.polylines(o, [duong], False, mau, 2, cv2.LINE_AA)   # nối các điểm thành một đường
        # Chú thích ở góc phải: vạch màu rồi tới tên trục.
        cv2.line(o, (rong - 150 + i * 45, 13), (rong - 134 + i * 45, 13), mau, 2)
        cv2.putText(o, truc, (rong - 129 + i * 45, 17), cv2.FONT_HERSHEY_SIMPLEX, 0.45, CHU, 1)
    return o


def main():
    gio_imu, xoay, gia_toc = doc_imu(FILE_IMU)
    # Tên file hình cũng là giờ chụp, cùng một đồng hồ với IMU. iter + next là lấy lần lượt từng cái.
    gio_hinh = iter(sorted(int(f.stem) for f in THU_MUC_HINH.glob("*.png")))

    def xu_ly(hinh):
        bat_dau = time.perf_counter()
        gio = next(gio_hinh)
        # searchsorted tìm nhanh chỗ của một giờ trong dãy giờ đã xếp sẵn.
        dau = np.searchsorted(gio_imu, gio - SO_GIAY * 10**9)
        cuoi = np.searchsorted(gio_imu, gio, side="right")
        giay = (gio_imu[dau:cuoi] - gio) / 1e9   # 1e9 là một tỉ: đổi nano giây ra giây

        rong = hinh.shape[1]
        ca_ba = np.vstack([   # vstack là xếp chồng các hình từ trên xuống
            cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR),
            ve_o("Toc do xoay (do/giay), 10 giay gan nhat", giay, xoay[dau:cuoi], 50, rong),
            ve_o("Gia toc (m/s2), da gom trong luc 9.8", giay, gia_toc[dau:cuoi], 15, rong)])
        return ca_ba, "", (time.perf_counter() - bat_dau) * 1000

    chay_video("Camera va IMU - nhan q de thoat", xu_ly)


if __name__ == "__main__":
    main()
