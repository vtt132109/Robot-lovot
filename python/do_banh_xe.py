# BƯỚC P5: lưu một lần chạy giả lập có encoder, để bản C (c/ghep.c) so kết quả với Python.
#
#   .venv\Scripts\python.exe python\do_banh_xe.py
#
# Bài này cố tình khó, để đi qua mọi nhánh của phần bánh xe (giây tính từ đầu bài):
#   giây 10 đến 18: bánh quay dư 0,3 m/giây, kể cả lúc xe đứng yên từ giây 15 đến 17
#   giây 11 đến 15: camera bị che, không thấy điểm nào
# Kết quả nằm trong data/mau/ghep-banh_xe.*.bin, giống do_ghep.py, thêm một file:
#   ghep-banh_xe.banh.bin   mỗi hình 1 số: tốc độ bánh xe (m/giây), nan là không có số đo

import numpy as np

import gia_lap_banh_xe
from do_khoi import THU_MUC_MAU
from ghep import GhepCameraImu

imu, vao, banh, ra = [], [], [], []


class GhepVaGhi(GhepCameraImu):
    """Y như GhepCameraImu, nhưng chép lại mọi số vào và số ra."""

    def __init__(self, gio_imu, xoay, gia_toc):
        super().__init__(gio_imu, xoay, gia_toc)      # super(): gọi hàm cùng tên của lớp gốc
        imu.append(np.column_stack([gio_imu, self.xoay, gia_toc]).ravel())

    def them_hinh(self, gio, so_hieu, diem, toc_banh):
        if 11e9 <= gio < 15e9:                        # camera bị che
            so_hieu, diem = [], diem[:0]
        # Hàm chup xếp theo số hiệu tăng dần sẵn rồi, đúng như bản C cần.
        da_chay = super().them_hinh(gio, so_hieu, diem, toc_banh)
        vao.extend([[gio, len(diem)], np.column_stack([so_hieu, diem]).ravel()])
        banh.append([toc_banh])
        ra.append(np.r_[1, self.so_dung, self.loc.vi_tri, self.loc.huong.ravel()] if da_chay else np.zeros(14))
        return da_chay


def main():
    gia_lap_banh_xe.GhepCameraImu = GhepVaGhi         # từ giờ bộ giả lập dùng lớp của mình
    cm, _ = gia_lap_banh_xe.chay("di, dung, quay", 0, 1, truot=8)
    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)
    # Không có bài thử lọc điểm sai (loc), vì điểm ở đây là tự bịa. Vẫn ghi file rỗng cho bản C đọc.
    for loai, so in (("imu", imu), ("hinh", vao), ("banh", banh), ("ra", ra), ("loc", [[]])):
        np.concatenate(so).astype(np.float64).tofile(THU_MUC_MAU / f"ghep-banh_xe.{loai}.bin")
    print(f"{len(ra)} hình, sai số vị trí {cm:.1f} cm")


if __name__ == "__main__":
    main()
