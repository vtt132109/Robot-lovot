# Cắt mặt từ bộ LFW thành ảnh 112 x 112, để chạy thử code train và để chấm điểm mạng.
#
# Kết quả nằm trong data/lfw-112 (không lên GitHub), mỗi người một thư mục:
#   train/      những người có từ 10 ảnh trở lên, chỉ để CHẠY THỬ code (ít người quá, không đủ train thật)
#   kiem-tra/   300 người khác, mỗi người 2 tới 9 ảnh, để chấm điểm
# Năm người đang đóng vai người thân bị bỏ ra khỏi cả hai phần, để sau này thử cho công bằng.
#
# Chạy:  .venv\Scripts\python.exe python\cat_mat_lfw.py

import sys
import tarfile                          # đọc file nén .tgz
from collections import defaultdict     # từ điển tự tạo danh sách rỗng khi gặp tên mới

import cv2
import numpy as np

from dang_ky import THU_MUC_NGUOI_THAN
from so_mat import dien_tich, tao_bo_doi_so
from tim_mat import THU_MUC_DU_AN, tao_bo_tim_mat, tim_mat


FILE_LFW = THU_MUC_DU_AN / "data" / "lfw-goc" / "lfw.tgz"
THU_MUC_RA = THU_MUC_DU_AN / "data" / "lfw-112"
SO_NGUOI_KIEM_TRA = 300


def main():
    if not FILE_LFW.exists():
        sys.exit(f"Không thấy bộ LFW: {FILE_LFW}")
    nguoi_than = {d.name for d in THU_MUC_NGUOI_THAN.iterdir()}   # {...} là tập hợp tên

    with tarfile.open(FILE_LFW) as goi:
        # Gom ảnh theo người. Đường dẫn trong gói có dạng lfw/Ten_Nguoi/Ten_Nguoi_0001.jpg
        anh_theo_nguoi = defaultdict(list)
        for muc in goi.getmembers():
            if muc.name.endswith(".jpg"):
                anh_theo_nguoi[muc.name.split("/")[1]].append(muc)

        phan = {}            # tên người -> "train" hoặc "kiem-tra"
        so_kiem_tra = 0
        for ten, cac_anh in sorted(anh_theo_nguoi.items()):
            if ten in nguoi_than:
                continue
            if len(cac_anh) >= 10:
                phan[ten] = "train"
            elif len(cac_anh) >= 2 and so_kiem_tra < SO_NGUOI_KIEM_TRA:
                phan[ten] = "kiem-tra"
                so_kiem_tra += 1

        bo_tim_mat, bo_doi_so = tao_bo_tim_mat(), tao_bo_doi_so()
        da_cat = {"train": 0, "kiem-tra": 0}
        khong_thay_mat = 0
        for ten, noi in phan.items():
            thu_muc = THU_MUC_RA / noi / ten
            thu_muc.mkdir(parents=True, exist_ok=True)   # tạo thư mục, có rồi thì thôi
            for muc in anh_theo_nguoi[ten]:
                # Đọc ảnh thẳng từ gói nén, không cần giải nén ra ổ cứng.
                du_lieu = np.frombuffer(goi.extractfile(muc).read(), np.uint8)
                anh = cv2.imdecode(du_lieu, cv2.IMREAD_COLOR)
                cac_mat = tim_mat(bo_tim_mat, anh)
                if len(cac_mat) == 0:
                    khong_thay_mat += 1
                    continue
                # Xoay thẳng và cắt giống hệt lúc robot chạy, để mạng quen đúng kiểu ảnh đó.
                mat = bo_doi_so.alignCrop(anh, max(cac_mat, key=dien_tich))
                cv2.imwrite(str(thu_muc / muc.name.split("/")[-1]), mat,
                            [cv2.IMWRITE_JPEG_QUALITY, 95])
                da_cat[noi] += 1

    print(f"Đã cắt: {da_cat}, không thấy mặt: {khong_thay_mat} ảnh. Nằm ở {THU_MUC_RA}")


if __name__ == "__main__":
    main()
