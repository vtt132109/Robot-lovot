# VIỆC 4: nhìn mặt rồi báo tên, không quen thì báo "người lạ".
#
# Phải chạy dang_ky.py (việc 3) trước. Có 2 cách chạy:
#   python python\nhan_dien.py                  mở webcam, nhấn q để thoát
#   python python\nhan_dien.py data\anh-kiem-tra   đọc mọi ảnh trong thư mục đó

import sys
from pathlib import Path

import cv2
import numpy as np

from dang_ky import FILE_DANG_KY
from so_mat import dien_tich, do_giong, mat_thanh_day_so, tao_bo_doi_so
from tim_mat import THU_MUC_DU_AN, XANH_LA, chay_webcam, tao_bo_tim_mat, tim_mat


# Giống từ mức này trở lên mới gọi tên. Cao hơn ngưỡng 0.363 của việc 2, vì với 0.363
# thì vài người lạ bị gọi nhầm tên. Tăng lên: ít nhầm hơn, nhưng dễ không nhận ra người quen.
NGUONG_GOI_TEN = 0.5

# Những người được nhớ qua webcam (việc 5). Để riêng, vì dang_ky.py ghi đè file của nó.
FILE_DA_NHO = THU_MUC_DU_AN / "data" / "da-nho.npz"

NGUOI_LA = "nguoi la"  # OpenCV không ghi được chữ có dấu lên hình
DO = (0, 0, 255)       # màu đỏ, theo thứ tự (xanh dương, xanh lá, đỏ)
SO_MAT_TOI_DA = 2      # mỗi hình chỉ nhận diện 2 mặt to nhất, theo plan


def doc_file(file):
    """Đọc một file .npz: danh sách tên và danh sách dãy số. Chưa có file thì cả hai rỗng."""
    if not file.exists():
        return [], []
    # "with": đọc xong thì tự đóng file, nhờ vậy lát nữa còn ghi đè lên được.
    with np.load(file) as du_lieu:
        return list(du_lieu["ten"]), list(du_lieu["day_so"])


def doc_dang_ky():
    """Gộp người đăng ký bằng ảnh (việc 3) với người đã nhớ qua webcam (việc 5)."""
    # Một tên có thể xuất hiện nhiều lần, mỗi lần kèm một dãy số khác nhau.
    ten_a, day_a = doc_file(FILE_DANG_KY)
    ten_b, day_b = doc_file(FILE_DA_NHO)
    return ten_a + ten_b, day_a + day_b


def doan_ten(day_so, ten_nguoi, day_so_nguoi):
    """So với mọi người đã đăng ký. Trả về (tên hoặc "nguoi la", điểm cao nhất)."""
    if len(ten_nguoi) == 0:  # chưa biết ai thì ai cũng là người lạ
        return NGUOI_LA, 0.0
    diem = [do_giong(day_so, mau) for mau in day_so_nguoi]
    vi_tri = int(np.argmax(diem))  # argmax: vị trí của số lớn nhất

    # Người giống nhất mà vẫn chưa đủ giống thì là người lạ.
    ten = str(ten_nguoi[vi_tri]) if diem[vi_tri] >= NGUONG_GOI_TEN else NGUOI_LA
    return ten, diem[vi_tri]


def tao_ham_nhan_dien():
    """Chuẩn bị model và danh sách người quen, trả về hàm nhan_dien để dùng."""
    bo_tim_mat = tao_bo_tim_mat()
    bo_doi_so = tao_bo_doi_so()
    ten_nguoi, day_so_nguoi = doc_dang_ky()

    def nhan_dien(anh):
        """Đầu vào: một ảnh. Đầu ra: danh sách (mặt, tên, điểm), mặt to đứng trước."""
        # reverse=True: xếp từ lớn tới nhỏ. [:2] là lấy 2 cái đầu.
        cac_mat = sorted(tim_mat(bo_tim_mat, anh), key=dien_tich, reverse=True)[:SO_MAT_TOI_DA]
        ket_qua = []
        for mat in cac_mat:
            day_so = mat_thanh_day_so(bo_doi_so, anh, mat)
            ten, diem = doan_ten(day_so, ten_nguoi, day_so_nguoi)
            ket_qua.append((mat, ten, diem))
        return ket_qua

    return nhan_dien


def ve_ten(anh, ket_qua):
    """Vẽ khung và ghi tên: người quen màu xanh lá, người lạ màu đỏ."""
    for mat, ten, diem in ket_qua:
        x, y, w, h = [int(so) for so in mat[:4]]
        mau = DO if ten == NGUOI_LA else XANH_LA
        cv2.rectangle(anh, (x, y), (x + w, y + h), mau, 2)
        # max(..., 20): mặt sát mép trên thì chữ vẫn nằm trong hình.
        cv2.putText(anh, f"{ten} {diem:.2f}", (x, max(y - 8, 20)),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.6, mau, 2)


def thu_thu_muc(nhan_dien, thu_muc):
    """Nhận diện mọi ảnh .jpg trong thư mục (kể cả thư mục con), in kết quả."""
    cac_anh = sorted(thu_muc.rglob("*.jpg"))  # rglob: tìm cả trong thư mục con
    if not cac_anh:
        sys.exit(f"Không có ảnh .jpg nào trong {thu_muc}")
    for file_anh in cac_anh:
        anh = cv2.imread(str(file_anh))
        ket_qua = nhan_dien(anh) if anh is not None else []
        if ket_qua:
            _, ten, diem = ket_qua[0]  # mặt to nhất
            print(f"{file_anh.name:<36} -> {ten:<20} {diem:6.3f}")
        else:
            print(f"{file_anh.name:<36} -> không thấy mặt")


def main():
    if not doc_dang_ky()[0]:  # [0] là danh sách tên
        sys.exit("Chưa biết ai. Chạy python\\dang_ky.py hoặc python\\tu_nho.py trước.")
    nhan_dien = tao_ham_nhan_dien()

    # sys.argv là những gì gõ sau chữ python. Số 0 là tên file này, số 1 là thư mục ảnh.
    if len(sys.argv) > 1:
        thu_thu_muc(nhan_dien, Path(sys.argv[1]))
        return

    # lambda là cách viết tắt một hàm chỉ có một dòng.
    chay_webcam("Nhan dien - nhan q de thoat", lambda anh: ve_ten(anh, nhan_dien(anh)))


if __name__ == "__main__":
    main()
