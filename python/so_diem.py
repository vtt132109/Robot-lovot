# VIỆC 7: nhận ra cùng một điểm ở hai hình liên tiếp, rồi vẽ xem nó đã trôi đi đâu.
#
# Việc 6 (tim_diem.py) tìm được khoảng 500 điểm trên mỗi hình, mỗi điểm có một mô tả 256 bit.
# File này so mô tả của hình trước với hình này: hai mô tả gần giống nhau thì là cùng một điểm.
# Mới chỉ GHÉP điểm, chưa tính vị trí camera.
#
# Vạch màu xanh nối chỗ cũ tới chỗ mới của điểm. Vạch dài là điểm trôi nhanh.
# Chạy:  .venv\Scripts\python.exe python\so_diem.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import time   # đo thời gian

import cv2          # OpenCV, ở đây dùng để tìm điểm và vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from tim_diem import chay_video, tao_bo_tim_diem, tim_diem   # dùng lại việc 6
from tim_mat import XANH_LA


# Hai mô tả khác nhau tối đa bao nhiêu bit (trong 256) thì còn coi là cùng một điểm.
# Hai mô tả chẳng liên quan gì thường khác nhau khoảng 128 bit, tức một nửa.
KHAC_TOI_DA = 50


def dem_bit_khac(mo_ta_1, mo_ta_2):
    """Đầu vào: N mô tả và M mô tả, mỗi mô tả là 32 số từ 0 tới 255 (256 bit).

    Đầu ra: bảng N hàng, M cột. Ô (i, j) là số bit khác nhau giữa mô tả i và mô tả j.
    Số này gọi là khoảng cách Hamming: 0 là giống hệt, 256 là khác hoàn toàn.
    """
    # view(np.uint64): gom mỗi 8 số nhỏ thành 1 số 64 bit, để tính một lần được 64 bit.
    a = np.ascontiguousarray(mo_ta_1).view(np.uint64)   # N hàng, 4 cột
    b = np.ascontiguousarray(mo_ta_2).view(np.uint64)   # M hàng, 4 cột
    # a[:, None] thêm một chiều để numpy tự ghép mỗi hàng của a với mọi hàng của b.
    # Dấu ^ là phép XOR: hai bit khác nhau thì ra 1, giống nhau thì ra 0.
    khac = a[:, None] ^ b[None, :]
    # bitwise_count đếm số bit 1 trong từng số. Cộng 4 số lại là ra tổng số bit khác nhau.
    return np.bitwise_count(khac).sum(axis=2, dtype=np.int32)


def so_diem(mo_ta_truoc, mo_ta_nay):
    """Trả về bảng 2 cột: [số thứ tự điểm ở hình trước, số thứ tự điểm ở hình này]."""
    # Hình trắng trơn hoặc tối đen thì ORB không thấy điểm nào và mô tả là None.
    if mo_ta_truoc is None or mo_ta_nay is None:
        return np.empty((0, 2), dtype=int)   # bảng rỗng, không có cặp nào

    bang = dem_bit_khac(mo_ta_truoc, mo_ta_nay)
    # argmin là vị trí của số nhỏ nhất, tức là điểm giống nhất.
    giong_nhat_nay = bang.argmin(axis=1)     # mỗi điểm hình trước chọn một điểm hình này
    giong_nhat_truoc = bang.argmin(axis=0)   # mỗi điểm hình này chọn một điểm hình trước

    i = np.arange(len(bang))                 # 0, 1, 2, ... số thứ tự điểm hình trước
    # Chỉ giữ cặp mà hai bên chọn lẫn nhau. Một bên chọn mà bên kia không thì dễ là ghép nhầm.
    chon_lan_nhau = giong_nhat_truoc[giong_nhat_nay] == i
    du_giong = bang[i, giong_nhat_nay] <= KHAC_TOI_DA
    giu = chon_lan_nhau & du_giong           # & là "và": phải đạt cả hai điều kiện
    return np.column_stack([i[giu], giong_nhat_nay[giu]])


def ve_cap(hinh, diem_truoc, diem_nay, cap):
    """Trả về hình màu, mỗi cặp là một vạch từ chỗ cũ tới chỗ mới, chấm tròn ở chỗ mới."""
    hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
    for i, j in cap:
        cu = tuple(map(round, diem_truoc[i].pt))   # làm tròn vị trí (x, y) thành số nguyên
        moi = tuple(map(round, diem_nay[j].pt))
        cv2.line(hinh_mau, cu, moi, XANH_LA, 1)
        cv2.circle(hinh_mau, moi, 2, XANH_LA, -1)  # -1 là tô kín hình tròn
    return hinh_mau


def main():
    bo_tim_diem = tao_bo_tim_diem()
    diem_truoc, mo_ta_truoc = (), None   # hình đầu tiên chưa có hình trước để so

    def xu_ly(hinh):
        # nonlocal: cho phép sửa hai biến ở hàm main bên ngoài, để nhớ sang hình sau.
        nonlocal diem_truoc, mo_ta_truoc
        bat_dau = time.perf_counter()
        diem_nay, mo_ta_nay = tim_diem(bo_tim_diem, hinh)
        cap = so_diem(mo_ta_truoc, mo_ta_nay)
        ms = (time.perf_counter() - bat_dau) * 1000
        hinh_mau = ve_cap(hinh, diem_truoc, diem_nay, cap)
        diem_truoc, mo_ta_truoc = diem_nay, mo_ta_nay   # hình này thành "hình trước" của lượt sau
        return hinh_mau, f"{len(cap)} cap", ms

    chay_video("So diem - nhan q de thoat", xu_ly)


if __name__ == "__main__":
    main()
