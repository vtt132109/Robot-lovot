# Các khối xử lý ảnh TỰ VIẾT, để sau này chuyển sang SystemC rồi đưa lên FPGA.
#
# Chỉ dùng số nguyên với phép cộng, nhân, dịch bit, vì FPGA làm những phép này nhanh và rẻ.
# Chạy file này để so kết quả với OpenCV:  python python\khoi_anh.py
#
# Mẹo đọc: numpy tính cả bảng điểm ảnh một lần. Mỗi công thức dưới đây thật ra là công thức
# cho MỘT điểm ảnh. Khi viết bằng C, ta đặt nó vào trong hai vòng for (từng hàng, từng cột).

import sys

import cv2                 # ở file này OpenCV chỉ dùng để đối chiếu và đọc ảnh
import numpy as np

from tim_mat import THU_MUC_DU_AN


ANH_MAU = THU_MUC_DU_AN / "data" / "anh-thu" / "collins_1.jpg"  # ảnh NASA, công khai


def doi_xam(anh):
    """Ảnh màu (cao, rộng, 3) thành ảnh xám (cao, rộng)."""
    # Điểm ảnh gốc là uint8: số nguyên 8 bit, chỉ chứa được 0 tới 255.
    # Đổi sang int32 (32 bit) trước khi nhân, kẻo bị tràn số.
    so = anh.astype(np.int32)

    # Mắt người nhạy nhất với màu xanh lá nên màu đó được tính nặng nhất:
    # xám = 0,114 x xanh dương + 0,587 x xanh lá + 0,299 x đỏ.
    # Nhân sẵn các hệ số với 32768 (2 mũ 15) để thành số nguyên.
    # [..., 0] là lấy kênh số 0 của mọi điểm ảnh.
    tong = so[..., 0] * 3735 + so[..., 1] * 19235 + so[..., 2] * 9798

    # ">> 15" là dịch phải 15 bit, tức chia cho 32768. Cộng trước một nửa (16384) để làm tròn.
    return ((tong + 16384) >> 15).astype(np.uint8)


def lam_mo(xam):
    """Làm mờ nhẹ ảnh xám bằng ô 3 x 3, để bớt hạt nhiễu."""
    # Mỗi điểm mới là trung bình của 9 điểm quanh nó, điểm giữa nặng nhất:
    #   1 2 1
    #   2 4 2      cộng hết các số này là 16
    #   1 2 1
    # Điểm sát mép thiếu hàng xóm, nên thêm một viền bằng cách soi gương (reflect).
    v = np.pad(xam.astype(np.int32), 1, mode="reflect")

    # Làm theo chiều ngang trước, rồi chiều dọc: 1-2-1 hai lần cũng ra đúng bảng trên.
    # v[:, :-2] là điểm bên trái, v[:, 1:-1] là chính giữa, v[:, 2:] là bên phải.
    ngang = v[:, :-2] + 2 * v[:, 1:-1] + v[:, 2:]
    doc = ngang[:-2] + 2 * ngang[1:-1] + ngang[2:]
    return ((doc + 8) >> 4).astype(np.uint8)  # chia cho 16, có làm tròn


def vi_tri(cu, moi):
    """Mỗi điểm của ảnh mới nằm ở đâu trên ảnh cũ. Trả về điểm trước, điểm sau, phần lẻ."""
    x = np.arange(moi, dtype=np.int64)  # arange(4) là 0, 1, 2, 3
    # Tính vị trí theo tâm điểm ảnh, nhân 2048 (2 mũ 11) để giữ phần lẻ bằng số nguyên.
    vt = ((2 * x + 1) * cu * 2048) // (2 * moi) - 1024
    vt = np.clip(vt, 0, (cu - 1) * 2048)     # clip: không cho ra ngoài ảnh
    truoc = vt >> 11                         # phần nguyên
    le = (vt & 2047).astype(np.int32)        # phần lẻ, từ 0 tới 2047 (& lấy 11 bit cuối)
    return truoc, np.minimum(truoc + 1, cu - 1), le


def doi_co(anh, rong_moi, cao_moi):
    """Phóng to hoặc thu nhỏ ảnh màu: mỗi điểm mới pha từ 4 điểm cũ gần nhất."""
    cao, rong = anh.shape[:2]
    so = anh.astype(np.int32)
    trai, phai, le_x = vi_tri(rong, rong_moi)
    tren, duoi, le_y = vi_tri(cao, cao_moi)

    # Đổi hình dạng bảng để nhân được với ảnh (cao, rộng, 3 màu).
    le_x = le_x[None, :, None]
    le_y = le_y[:, None, None]

    # Pha theo chiều ngang ở hàng trên và hàng dưới. Gần điểm nào thì lấy điểm đó nhiều hơn.
    hang_tren = so[tren][:, trai] * (2048 - le_x) + so[tren][:, phai] * le_x
    hang_duoi = so[duoi][:, trai] * (2048 - le_x) + so[duoi][:, phai] * le_x

    # Pha tiếp theo chiều dọc. Đã nhân 2048 hai lần nên chia lại cho 2 mũ 22.
    # Số lớn nhất là 255 x 2 mũ 22, vẫn vừa trong 32 bit.
    pha = hang_tren * (2048 - le_y) + hang_duoi * le_y
    return ((pha + (1 << 21)) >> 22).astype(np.uint8)


def anh_mau():
    """Ảnh thử cỡ 640 x 480, giống cỡ hình từ webcam."""
    anh = cv2.imread(str(ANH_MAU))
    if anh is None:
        sys.exit(f"Không đọc được ảnh: {ANH_MAU}")
    # Lấy phần trên cùng theo tỉ lệ 4:3 rồi đưa về 640 x 480.
    rong = anh.shape[1]
    return cv2.resize(anh[: rong * 3 // 4], (640, 480), interpolation=cv2.INTER_AREA)


def main():
    """So từng khối với OpenCV, trên ảnh thật và ảnh ngẫu nhiên (trường hợp khó nhất)."""
    may_ngau_nhien = np.random.default_rng(0)  # số 0 để lần nào chạy cũng ra ảnh giống nhau
    cac_anh = {"ảnh thật": anh_mau(),
               "ngẫu nhiên": may_ngau_nhien.integers(0, 256, (480, 640, 3), dtype=np.uint8)}

    dat = True
    for ten_anh, anh in cac_anh.items():
        xam = doi_xam(anh)
        # Mỗi dòng: tên khối, kết quả tự viết, kết quả OpenCV.
        cac_cap = [("đổi xám", xam, cv2.cvtColor(anh, cv2.COLOR_BGR2GRAY)),
                   ("làm mờ", lam_mo(xam), cv2.GaussianBlur(xam, (3, 3), 0))]
        for co in [(320, 240), (300, 300), (800, 600)]:
            cac_cap.append((f"đổi cỡ {co[0]}x{co[1]}", doi_co(anh, *co), cv2.resize(anh, co)))

        for ten, cua_minh, opencv in cac_cap:
            lech = np.abs(cua_minh.astype(int) - opencv.astype(int))
            # Lệch 1 trên thang 0 tới 255 là do cách làm tròn khác nhau, chấp nhận được.
            dat = dat and lech.max() <= 1
            print(f"{ten_anh:<11} {ten:<16} lệch nhiều nhất {lech.max()}, "
                  f"số điểm bị lệch {np.mean(lech > 0) * 100:.2f}%")
    if not dat:
        sys.exit("CHƯA ĐẠT: có điểm lệch hơn 1.")
    print("ĐẠT: mọi khối lệch không quá 1 so với OpenCV.")


if __name__ == "__main__":
    main()
