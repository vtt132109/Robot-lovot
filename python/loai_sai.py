# VIỆC 8: bỏ các cặp điểm ghép sai bằng RANSAC.
#
# Việc 7 (so_diem.py) ghép điểm của hai hình liên tiếp, nhưng khoảng 7,5% cặp bị ghép nhầm.
# Khi camera di chuyển, mỗi điểm chỉ có thể trôi dọc theo MỘT đường thẳng trên hình mới.
# Mọi điểm đứng yên trong phòng đều theo chung quy luật này. Cặp nào lệch khỏi đường là ghép sai.
#
# RANSAC tìm ra quy luật đó dù trong dữ liệu có cặp sai:
#   1. Lấy đại 8 cặp, từ 8 cặp này đoán ra một quy luật.
#   2. Đếm xem có bao nhiêu cặp khác theo đúng quy luật vừa đoán.
#   3. Làm lại nhiều lần, giữ quy luật được nhiều cặp theo nhất.
# Lỡ lấy trúng cặp sai thì quy luật đoán ra sẽ ít cặp theo, nên tự bị loại.
#
# Trên hình: vạch xanh là cặp được giữ, vạch đỏ là cặp bị bỏ. Chưa tính vị trí camera.
# Chạy:  .venv\Scripts\python.exe python\loai_sai.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import time   # đo thời gian

import cv2          # OpenCV, ở đây dùng để tìm điểm, sửa méo ống kính và vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from so_diem import so_diem, ve_cap              # dùng lại việc 7
from tim_diem import chay_video, tao_bo_tim_diem, tim_diem   # dùng lại việc 6


# Thông số camera trái của EuRoC, chép từ file mav0/cam0/sensor.yaml. Camera khác thì phải đo lại.
TIEU_CU = 458.654   # tiêu cự, tính bằng điểm ảnh: số càng lớn là nhìn càng hẹp
MAY_ANH = np.array([[TIEU_CU, 0, 367.215],     # 367 và 248 là chỗ giữa ống kính nằm trên hình
                    [0, 457.296, 248.375],
                    [0, 0, 1]])
DO_MEO = np.array([-0.28340811, 0.07395907, 0.00019359, 1.76187114e-05])   # ống kính làm cong hình

SO_LAN_THU = 100    # thử đoán quy luật bao nhiêu lần
LECH_TOI_DA = 2.0   # lệch khỏi đường tối đa bao nhiêu điểm ảnh thì còn coi là đúng
MAU_DO = (0, 0, 255)  # OpenCV xếp màu theo thứ tự xanh dương, xanh lá, đỏ


def sua_meo(diem):
    """Đầu vào: N điểm (x, y) trên hình. Đầu ra: N hướng nhìn (x, y, 1) tính từ camera.

    Ống kính làm cong đường thẳng, nên phải sửa méo trước thì quy luật "trôi theo đường thẳng" mới đúng.
    """
    huong = cv2.undistortPoints(diem.reshape(-1, 1, 2), MAY_ANH, DO_MEO).reshape(-1, 2)
    return np.column_stack([huong, np.ones(len(huong))])   # thêm một cột toàn số 1


def doan_quy_luat(a, b):
    """Từ 8 cặp hướng nhìn trở lên, đoán ra quy luật E: một bảng 3 x 3.

    Cặp đúng thì b . E . a = 0. Mỗi cặp cho một phương trình với 9 ẩn là 9 số trong E.
    """
    # Mỗi hàng là 9 tích b[i] * a[j], tức là các hệ số đứng trước 9 ẩn.
    he_so = (b[:, :, None] * a[:, None, :]).reshape(-1, 9)
    # svd tìm bộ 9 số làm mọi phương trình gần bằng 0 nhất. Nó nằm ở hàng cuối của kết quả thứ ba.
    return np.linalg.svd(he_so)[2][-1].reshape(3, 3)


def do_lech(quy_luat, a, b):
    """Mỗi cặp lệch khỏi quy luật bao nhiêu điểm ảnh (công thức Sampson)."""
    duong_b = a @ quy_luat.T   # đường thẳng mà điểm phải nằm trên đó ở hình này
    duong_a = b @ quy_luat     # và ở hình trước. Dấu @ là nhân hai bảng số
    tu = np.abs((b * duong_b).sum(axis=1))
    mau = np.sqrt((duong_b[:, :2] ** 2).sum(axis=1) + (duong_a[:, :2] ** 2).sum(axis=1))
    return TIEU_CU * tu / np.maximum(mau, 1e-12)   # maximum để không bao giờ chia cho 0


def loai_sai(vi_tri_truoc, vi_tri_nay):
    """Đầu vào: vị trí N cặp điểm ở hai hình. Đầu ra: N giá trị True (giữ) hoặc False (bỏ)."""
    so_cap = len(vi_tri_truoc)
    giu = np.zeros(so_cap, dtype=bool)   # lúc đầu chưa giữ cặp nào
    if so_cap < 8:                       # không đủ 8 cặp thì không đoán được quy luật
        return giu

    a, b = sua_meo(vi_tri_truoc), sua_meo(vi_tri_nay)
    # Số 0 để lần nào chạy cũng lấy ngẫu nhiên giống nhau, dễ kiểm tra lại.
    ngau_nhien = np.random.default_rng(0)
    for _ in range(SO_LAN_THU):
        chon = ngau_nhien.choice(so_cap, 8, replace=False)   # lấy 8 cặp không trùng nhau
        theo = do_lech(doan_quy_luat(a[chon], b[chon]), a, b) < LECH_TOI_DA
        if theo.sum() > giu.sum():       # True tính là 1, nên sum() là đếm số cặp theo
            giu = theo
    return giu


def main():
    bo_tim_diem = tao_bo_tim_diem()
    diem_truoc, mo_ta_truoc = (), None   # hình đầu tiên chưa có hình trước để so

    def xu_ly(hinh):
        nonlocal diem_truoc, mo_ta_truoc
        bat_dau = time.perf_counter()
        diem_nay, mo_ta_nay = tim_diem(bo_tim_diem, hinh)
        cap = so_diem(mo_ta_truoc, mo_ta_nay)
        # Lấy vị trí của từng cặp. reshape(-1, 2) để bảng rỗng vẫn có đúng 2 cột.
        cu = np.array([diem_truoc[i].pt for i in cap[:, 0]]).reshape(-1, 2)
        moi = np.array([diem_nay[j].pt for j in cap[:, 1]]).reshape(-1, 2)
        giu = loai_sai(cu, moi)
        ms = (time.perf_counter() - bat_dau) * 1000

        hinh_mau = ve_cap(hinh, diem_truoc, diem_nay, cap[giu])
        for p, q in zip(cu[~giu], moi[~giu]):   # dấu ~ là đảo ngược: lấy các cặp bị bỏ
            cv2.line(hinh_mau, tuple(map(round, p)), tuple(map(round, q)), MAU_DO, 1)
        diem_truoc, mo_ta_truoc = diem_nay, mo_ta_nay
        return hinh_mau, f"giu {giu.sum()}, bo {(~giu).sum()}", ms

    chay_video("Loai cap sai - nhan q de thoat", xu_ly)


if __name__ == "__main__":
    main()
