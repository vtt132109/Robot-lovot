# BƯỚC N11: lưu dữ liệu mẫu của phần nhận lại chỗ cũ, để bản C (c/cho_cu.c) so kết quả.
#
# Cần chạy do_ghep.py với cùng tên bài trước, vì file này dùng lại các điểm nó đã theo dõi:
#   .venv\Scripts\python.exe python\do_ghep.py V1_02_medium
#   .venv\Scripts\python.exe python\do_cho_cu.py V1_02_medium
#
# Thêm tên bài thứ hai thì làm như robot tắt máy rồi bật lại: đọc các mốc đã nhớ ở bài thứ hai, rồi chạy bài thứ
# nhất. Phải chạy bài thứ hai một mình trước. Các file kết quả có tên bài là V1_02_medium-sau-V1_01_easy:
#   .venv\Scripts\python.exe python\do_cho_cu.py V1_02_medium V1_01_easy
#
# Không ghi tên bài thì lấy V1_01_easy. Mất khoảng 1 đến 3 phút.
# Kết quả nằm trong data/mau/ (không lên GitHub). Trừ file mota, tất cả là số thực 64 bit viết nối đuôi nhau:
#   cho-cu-<bài>.vao.bin    mỗi hình: giờ, vị trí (3) và hướng (9) của việc 12, số điểm ORB, rồi x y từng điểm.
#                           Số điểm là -1 nếu Python thấy chưa đi được bao nhiêu nên không nhớ hình này
#   cho-cu-<bài>.mota.bin   mô tả của các điểm đó, mỗi điểm 32 byte
#   cho-cu-<bài>.boc.bin    các số RANSAC đã bốc, mỗi lần: có bao nhiêu điểm, rồi 200 x 3 số thứ tự
#   cho-cu-<bài>.ra.bin     đáp án, mỗi hình 15 số: vị trí đã kéo về (3), hướng (9), nhận ra mốc số mấy
#                           (-1 là không), mấy điểm khớp, mốc mới có mấy điểm đã biết chỗ
#   cho-cu-<bài>.nho.bin    các mốc đã nhớ lúc chạy xong, kiểu file xem hàm luu trong cho_cu.py
# Giờ tính bằng nano giây, kể từ lần đo IMU đầu tiên.

import sys   # đọc tên bài gõ thêm sau tên file

import cv2
import numpy as np

import cho_cu
from do_khoi import THU_MUC_MAU
from doc_imu import FILE_IMU, doc_imu
from ghep import GhepCameraImu
from tim_diem import TEN_BAI, THU_MUC_HINH, tim_diem

da_tim = []    # điểm và mô tả vừa tìm được. Để trống nghĩa là cho_cu.py không cần tới hình này


def tim_va_ghi(bo_tim_diem, file):
    """Thay cho tim_diem trong cho_cu.py: lúc cần mới mở hình, rồi chép lại điểm và mô tả."""
    da_tim.append(tim_diem(bo_tim_diem, cv2.imread(str(file), cv2.IMREAD_GRAYSCALE)))
    return da_tim[-1]


class BocVaGhi:
    """Đứng giữa cho_cu.py và máy bốc số ngẫu nhiên: vẫn đưa đúng số đó, nhưng chép lại 3 điểm được bốc."""

    def __init__(self, may_boc):
        self.may_boc, self.da_boc = may_boc, []

    def random(self, co):
        so = self.may_boc.random(co)
        # Cùng cách chọn như trong tinh_cho_dung: 3 số nhỏ nhất của mỗi hàng.
        self.da_boc.extend([[co[1]], np.argsort(so, axis=1)[:, :3].ravel()])
        return so


def cac_vi_tri():
    """Chạy lại việc 12, lần lượt đưa ra (giờ, hướng, vị trí) của từng hình."""
    file = THU_MUC_MAU / f"ghep-{TEN_BAI}.hinh.bin"
    if not file.exists():
        raise SystemExit(f"Thiếu {file.name}. Chạy python\\do_ghep.py {TEN_BAI} trước.")
    gio_imu, xoay, gia_toc = doc_imu(FILE_IMU)
    may, so, i = GhepCameraImu(gio_imu, xoay, gia_toc), np.fromfile(file), 0
    while i < len(so):
        gio, n = int(so[i]) + int(gio_imu[0]), int(so[i + 1])
        diem = so[i + 2:i + 2 + 3 * n].reshape(n, 3)      # mỗi hàng: số hiệu, x, y
        i += 2 + 3 * n
        if may.them_hinh(gio, diem[:, 0].astype(int).tolist(), diem[:, 1:]):
            # yield: đưa ra một kết quả rồi dừng ở đây, lần sau được hỏi thì chạy tiếp
            yield gio, gio - int(gio_imu[0]), may.loc.huong, may.loc.vi_tri


def main():
    cho_cu.tim_diem = tim_va_ghi       # từ giờ cho_cu.py gọi hàm của mình thay cho hàm cũ
    nho, ten = cho_cu.NhanLaiChoCu(), TEN_BAI
    if len(sys.argv) > 2:              # có bài thứ hai: bật máy lại với các mốc đã nhớ
        nho.doc(THU_MUC_MAU / f"cho-cu-{sys.argv[2]}.nho.bin")
        ten = f"{TEN_BAI}-sau-{sys.argv[2]}"
    nho.ngau_nhien = BocVaGhi(nho.ngau_nhien)
    vao, mo_ta, ra = [], [np.empty(0, np.uint8)], []

    for gio, gio_ke, huong, vi_tri in cac_vi_tri():
        da_tim.clear()
        so_moc, so_lan = len(nho.moc), len(nho.nhan_ra)
        # Đưa tên file thay cho hình, vì cho_cu.py chỉ chuyển nó cho tim_diem.
        h, v = nho.them_hinh(gio, THU_MUC_HINH / f"{gio}.png", huong, vi_tri)
        diem = da_tim[0][0] if da_tim else ()
        vao.append(np.r_[gio_ke, vi_tri, huong.ravel(), len(diem) if da_tim else -1])   # r_: nối thành một hàng
        if len(diem):
            vao.append(np.ravel([d.pt for d in diem]))
            mo_ta.append(da_tim[0][1].ravel())
        # nhan_ra[-1] là (số mốc này, số mốc cũ, số điểm khớp, ...)
        cu, khop = nho.nhan_ra[-1][1:3] if len(nho.nhan_ra) > so_lan else (-1, 0)
        biet = np.isfinite(nho.moc[-1]["diem"][:, 0]).sum() if len(nho.moc) > so_moc else 0
        ra.append(np.r_[v, h.ravel(), cu, khop, biet])

    for loai, so in (("vao", vao), ("boc", nho.ngau_nhien.da_boc or [[]]), ("ra", ra)):
        np.concatenate(so).astype(np.float64).tofile(THU_MUC_MAU / f"cho-cu-{ten}.{loai}.bin")
    np.concatenate(mo_ta).tofile(THU_MUC_MAU / f"cho-cu-{ten}.mota.bin")
    if not nho.luu(THU_MUC_MAU / f"cho-cu-{ten}.nho.bin"):
        print("Không tìm ra chỗ cũ nào nên không lưu các mốc")
    print(f"{ten}: {len(ra)} hình, nhớ {len(nho.moc)} mốc, nhận ra chỗ cũ {len(nho.nhan_ra)} lần")


if __name__ == "__main__":
    main()
