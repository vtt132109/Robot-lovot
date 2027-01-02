# BƯỚC N5: lưu dữ liệu mẫu của phần ghép camera + IMU, để bản C (c/ghep.c) so kết quả.
#
#   .venv\Scripts\python.exe python\do_ghep.py V1_02_medium
#
# Không ghi tên bài thì lấy V1_01_easy. Chạy cả bài nên mất khoảng 3 đến 6 phút.
# Kết quả nằm trong data/mau/ (không lên GitHub), toàn số thực 64 bit viết nối đuôi nhau:
#   ghep-<bài>.imu.bin    mỗi lần đo 7 số: giờ, tốc độ xoay x y z (radian/giây), gia tốc x y z
#   ghep-<bài>.hinh.bin   mỗi hình: giờ, số điểm, rồi mỗi điểm 3 số: số hiệu, x, y
#   ghep-<bài>.ra.bin     đáp án, mỗi hình 14 số: đã chạy chưa, dùng mấy điểm, vị trí (3), hướng (9)
#   ghep-<bài>.loc.bin    bài thử lọc điểm sai: số cặp, 100 x 8 số thứ tự được bốc, rồi mỗi cặp 5 số:
#                         x y hình trước, x y hình này, giữ (1) hay bỏ (0)
# Giờ tính bằng nano giây, kể từ lần đo IMU đầu tiên.

import cv2
import numpy as np

import theo_doi
from do_khoi import THU_MUC_MAU
from doc_imu import FILE_IMU, doc_imu
from ghep import GhepCameraImu
from loai_sai import SO_LAN_THU, loai_sai
from tim_diem import TEN_BAI, THU_MUC_HINH, tao_bo_tim_diem

MOI_MAY_HINH = 50    # cứ 50 hình thì lưu lại một bài thử lọc điểm sai

bai_loc, so_lan_loc = [], 0


def loc_va_ghi(truoc, nay):
    """Gọi loai_sai của việc 8 như bình thường, thỉnh thoảng chép lại số vào và số ra."""
    global so_lan_loc
    giu = loai_sai(truoc, nay)
    so_lan_loc += 1
    if so_lan_loc % MOI_MAY_HINH == 0 and len(truoc) >= 8:
        # Bốc lại đúng các số mà loai_sai đã bốc. Cùng số 0 ở default_rng thì ra cùng kết quả.
        ngau_nhien = np.random.default_rng(0)
        chon = [ngau_nhien.choice(len(truoc), 8, replace=False) for _ in range(SO_LAN_THU)]
        bai_loc.extend([[len(truoc)], np.ravel(chon), np.column_stack([truoc, nay, giu]).ravel()])
    return giu


def main():
    theo_doi.loai_sai = loc_va_ghi     # từ giờ theo_doi.py gọi hàm của mình thay cho hàm cũ
    gio_imu, xoay, gia_toc = doc_imu(FILE_IMU)
    may = GhepCameraImu(gio_imu, xoay, gia_toc)
    bo_tim_diem = tao_bo_tim_diem()
    truoc, diem, so_hieu, so_ke = None, np.empty((0, 2)), np.empty(0, dtype=int), 0
    vao, ra = [], []

    for file in sorted(THU_MUC_HINH.glob("*.png")):
        # Theo dõi điểm, giống hệt trong ghep.py.
        hinh = cv2.imread(str(file), cv2.IMREAD_GRAYSCALE)
        nay = theo_doi.tao_cac_tang(hinh)
        if len(diem):
            moi, giu = theo_doi.theo_doi_chac(truoc, nay, diem)
            diem, so_hieu = moi[giu], so_hieu[giu]
        them = theo_doi.them_diem(bo_tim_diem, hinh, diem)
        diem = np.concatenate([diem, them])
        so_hieu = np.concatenate([so_hieu, so_ke + np.arange(len(them))])
        so_ke += len(them)
        truoc = nay

        gio = int(file.stem)
        da_chay = may.them_hinh(gio, so_hieu.tolist(), diem)
        vao.extend([[gio - gio_imu[0], len(diem)], np.column_stack([so_hieu, diem]).ravel()])
        if da_chay:
            ra.append(np.r_[1, may.so_dung, may.loc.vi_tri, may.loc.huong.ravel()])   # r_: nối thành một hàng
        else:
            ra.append(np.zeros(14))

    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)
    imu = np.column_stack([gio_imu - gio_imu[0], may.xoay, may.gia_toc])
    for loai, so in (("imu", imu.ravel()), ("hinh", np.concatenate(vao)),
                     ("ra", np.concatenate(ra)), ("loc", np.concatenate(bai_loc))):
        so.astype(np.float64).tofile(THU_MUC_MAU / f"ghep-{TEN_BAI}.{loai}.bin")
    print(f"{TEN_BAI}: {len(ra)} hình, {len(imu)} lần đo IMU, {so_lan_loc // MOI_MAY_HINH} bài thử lọc điểm sai")


if __name__ == "__main__":
    main()
