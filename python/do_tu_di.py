# BƯỚC P6: đổi một bài EuRoC thành file mà chương trình C của phần tự đi (c/tu_di.c) đọc được.
#
#   .venv\Scripts\python.exe python\do_tu_di.py V1_02_medium
#
# Không ghi tên bài thì lấy V1_01_easy. Chỉ đổi cách ghi, không tính gì cả: hình PNG là hình đã nén, muốn mở nén
# thì C phải có thêm thư viện. Mất dưới nửa phút, mỗi bài hết khoảng 0,6 đến 1,1 GB ổ cứng.
# Kết quả nằm trong data/mau/ (không lên GitHub):
#   tu-di-<bài>.imu.bin    mỗi lần đo 7 số thực 64 bit: giờ, tốc độ xoay x y z (radian/giây), gia tốc x y z
#   tu-di-<bài>.hinh.bin   mỗi hình: 4 số thực 64 bit, rồi 752 x 480 điểm ảnh, mỗi điểm 1 byte.
#                          4 số đó là giờ chụp và vị trí thật x y z. Vị trí thật chỉ để chấm điểm,
#                          lúc chưa có đáp án thì là nan (không phải số)
# Giờ tính bằng nano giây, kể từ lần đo IMU đầu tiên.

import cv2
import numpy as np

from do_khoi import THU_MUC_MAU
from doc_imu import FILE_IMU, doc_imu
from tim_diem import TEN_BAI, THU_MUC_HINH
from vi_tri_imu import FILE_THAT, doc_that, gan_nhat


def main():
    gio_imu, xoay, gia_toc = doc_imu(FILE_IMU)
    gio_that, that = doc_that(FILE_THAT)
    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)
    # column_stack: ghép các cột thành một bảng. tofile: ghi thẳng các số ra file, không kèm gì khác.
    np.column_stack([gio_imu - gio_imu[0], np.radians(xoay), gia_toc]).tofile(THU_MUC_MAU / f"tu-di-{TEN_BAI}.imu.bin")

    cac_file = sorted(THU_MUC_HINH.glob("*.png"))     # tên file là giờ chụp, nên xếp theo tên là đúng thứ tự
    with open(THU_MUC_MAU / f"tu-di-{TEN_BAI}.hinh.bin", "wb") as ra:    # wb: ghi từng byte
        for file in cac_file:
            gio = int(file.stem)
            co_dap_an = gio_that[0] <= gio <= gio_that[-1]
            cho = that[gan_nhat(gio_that, gio), :3] if co_dap_an else np.full(3, np.nan)
            hinh = cv2.imread(str(file), cv2.IMREAD_GRAYSCALE)
            if hinh is None or hinh.shape != (480, 752):
                raise SystemExit(f"Hình hỏng hoặc sai cỡ: {file}")
            ra.write(np.r_[float(gio - gio_imu[0]), cho].tobytes() + hinh.tobytes())   # r_: nối thành một hàng
    print(f"{TEN_BAI}: {len(cac_file)} hình, {len(gio_imu)} lần đo IMU")


if __name__ == "__main__":
    main()
