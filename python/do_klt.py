# BƯỚC K3: lưu dữ liệu mẫu của phần theo dõi điểm, để bản SystemC và bản C so kết quả.
#
#   .venv\Scripts\python.exe python\do_klt.py
#
# Có 3 cặp hình liền nhau của bộ EuRoC. Kết quả nằm trong data/mau/ (không lên GitHub), N là 0, 1, 2:
#   kltN.truoc0..3.bin, kltN.nay0..3.bin   hình trước và hình này, ở 4 cỡ, mỗi điểm ảnh 1 byte
#   kltN.diem.bin   vị trí các điểm ở hình trước. Mỗi điểm 2 số: x, y
#   kltN.ra.bin     đáp án. Mỗi điểm 6 số: x, y dò tới; x, y dò ngược; dò tới được không; dò ngược được không
#   kltN.lan.bin    mỗi điểm 8 số: số lần dời ô ở từng cỡ hình, 4 số dò tới rồi 4 số dò ngược
# Ba file cuối dùng số nguyên 32 bit, vị trí đã nhân 65536.

import cv2
import numpy as np

from do_khoi import THU_MUC_MAU
from klt_nguyen import BIT_VT, theo_doi_nguyen
from theo_doi import LE, tao_bo_tim_diem, tao_cac_tang, theo_doi_chac, them_diem
from tim_diem import THU_MUC_HINH

CAC_CAP = [("bình thường", 786), ("đổi sáng 22%", 1172), ("trôi nhanh", 675)]   # số thứ tự của hình sau
CHAY_TRUOC = 30   # theo dõi sẵn 30 hình trước đó, để có đủ điểm như lúc chạy thật


def do_duoc(vt, ro, hinh):
    """1 nếu ô đủ rõ và điểm vẫn nằm trong hình, không thì 0."""
    cao, rong = hinh.shape[0] - 2 * LE, hinh.shape[1] - 2 * LE
    trong = ((vt >= 0) & (vt <= np.array([rong - 1, cao - 1]) << BIT_VT)).all(axis=1)
    return (ro & trong).astype(np.int64)


def main():
    cac_file = sorted(THU_MUC_HINH.glob("*.png"))
    bo_tim_diem = tao_bo_tim_diem()
    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)

    for so, (ten, cuoi) in enumerate(CAC_CAP):      # enumerate: vừa lấy số thứ tự, vừa lấy giá trị
        truoc, diem = None, np.empty((0, 2))
        for i in range(cuoi - CHAY_TRUOC, cuoi):
            hinh = cv2.imread(str(cac_file[i]), cv2.IMREAD_GRAYSCALE)
            nay = tao_cac_tang(hinh)
            if len(diem):
                moi, giu = theo_doi_chac(truoc, nay, diem)
                diem = moi[giu]
            diem = np.concatenate([diem, them_diem(bo_tim_diem, hinh, diem)])
            truoc = nay
        nay = tao_cac_tang(cv2.imread(str(cac_file[cuoi]), cv2.IMREAD_GRAYSCALE))

        goc = np.rint(diem * (1 << BIT_VT)).astype(np.int64)
        toi, ro_toi, lan_toi = theo_doi_nguyen(truoc, nay, goc)     # dò tới
        ve, ro_ve, lan_ve = theo_doi_nguyen(nay, truoc, toi)        # dò ngược về
        ra = np.column_stack([toi, ve, do_duoc(toi, ro_toi, nay[0]), do_duoc(ve, ro_ve, truoc[0])])
        lan = np.column_stack([lan_toi, lan_ve])

        for loai, cac_tang in (("truoc", truoc), ("nay", nay)):
            for t, h in enumerate(cac_tang):
                h[LE:-LE, LE:-LE].tofile(THU_MUC_MAU / f"klt{so}.{loai}{t}.bin")    # bỏ viền, chỉ lưu hình thật
        for loai, bang in (("diem", goc), ("ra", ra), ("lan", lan)):
            bang.astype(np.int32).tofile(THU_MUC_MAU / f"klt{so}.{loai}.bin")

        print(f"Cặp {so} ({ten}): {len(goc)} điểm, dò tới được {ra[:, 4].sum()}, "
              f"trôi {np.median(np.linalg.norm((toi - goc) / 65536, axis=1)):.1f} điểm ảnh, "
              f"mỗi điểm dời ô {lan.sum(axis=1).mean():.1f} lần")


if __name__ == "__main__":
    main()
