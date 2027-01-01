# Chuẩn bị sang SystemC: chạy từng khối trên một ảnh mẫu, lưu đầu vào, đầu ra và đo thời gian.
#
#   python python\do_khoi.py
#
# Kết quả nằm trong data/mau/ (không lên GitHub, chạy lại là có):
#   <khối>.vao.bin, <khối>.ra.bin   các con số xếp liền nhau, C và SystemC đọc thẳng được
#   mo-ta.txt                       kiểu số và kích thước của từng file
#   thoi-gian.csv                   thời gian và lượng dữ liệu, mở được bằng Excel
#
# Sau này bản SystemC và bản C đọc cùng file .vao.bin, rồi so kết quả với file .ra.bin.

import sys
import time

import numpy as np

from khoi_anh import anh_mau, doi_co, doi_xam, lam_mo
from nhan_dien import FILE_DANG_KY, doc_file
from so_mat import dien_tich, do_giong, tao_bo_doi_so
from tim_mat import THU_MUC_DU_AN, tao_bo_tim_mat, tim_mat


THU_MUC_MAU = THU_MUC_DU_AN / "data" / "mau"
SO_LAN = 50  # đo mỗi khối 50 lần, vì mỗi lần nhanh chậm hơi khác nhau


def do_thoi_gian(ham, vao):
    """Chạy hàm nhiều lần. Trả về kết quả, thời gian thường gặp và thời gian lâu nhất (ms)."""
    ham(vao)  # lần đầu thường chậm vì máy còn chuẩn bị, nên không tính
    cac_lan = []
    for _ in range(SO_LAN):
        luc_dau = time.perf_counter()  # đồng hồ chính xác cao, tính bằng giây
        ra = ham(vao)
        cac_lan.append((time.perf_counter() - luc_dau) * 1000)  # đổi giây ra mili giây
    # median: số đứng giữa khi xếp từ nhỏ tới lớn, ít bị ảnh hưởng bởi một lần chậm bất thường.
    return ra, np.median(cac_lan), max(cac_lan)


def main():
    # Chỉ dùng 5 người công khai, không dùng người thật đã nhớ qua webcam.
    _, day_so_nguoi = doc_file(FILE_DANG_KY)
    if not day_so_nguoi:
        sys.exit("Chưa đăng ký ai. Chạy python\\dang_ky.py trước.")
    bang_nguoi = np.array(day_so_nguoi, dtype=np.float32)

    bo_tim_mat = tao_bo_tim_mat()
    bo_doi_so = tao_bo_doi_so()

    # Chuẩn bị đầu vào thật cho từng khối: đầu ra khối trước là đầu vào khối sau.
    anh = anh_mau()
    cac_mat = tim_mat(bo_tim_mat, anh)
    if len(cac_mat) == 0:
        sys.exit("Không thấy mặt trong ảnh mẫu.")
    mat = max(cac_mat, key=dien_tich)
    mat_thang = bo_doi_so.alignCrop(anh, mat)
    day_so = bo_doi_so.feature(mat_thang)[0]

    # Mỗi dòng: tên khối, hàm, đầu vào, dự định chạy ở đâu (theo CLAUDE.md).
    # lambda là cách viết tắt một hàm chỉ có một dòng.
    cac_khoi = [
        ("doi_co", lambda v: doi_co(v, 320, 240), anh, "HW"),
        ("doi_xam", doi_xam, anh, "HW"),
        ("lam_mo", lam_mo, doi_xam(anh), "HW"),
        ("tim_mat", lambda v: tim_mat(bo_tim_mat, v), anh, "HW (DPU) + SW"),
        ("can_mat", lambda v: bo_doi_so.alignCrop(v, mat), anh, "SW"),
        # .copy(): OpenCV dùng lại vùng nhớ cũ cho lần chạy sau, nên phải chép ra.
        ("doi_so", lambda v: bo_doi_so.feature(v)[0].copy(), mat_thang, "HW (DPU)"),
        ("so_sanh", lambda v: np.array([do_giong(v, m) for m in bang_nguoi], np.float32), day_so, "SW"),
    ]

    THU_MUC_MAU.mkdir(parents=True, exist_ok=True)  # tạo thư mục, có rồi thì thôi
    mo_ta = []
    bang = ["khoi,chay_o,thuong_gap_ms,lau_nhat_ms,byte_vao,byte_ra"]

    def luu(ten, so):
        """Ghi một bảng số ra file .bin và ghi thêm một dòng mô tả."""
        so = np.ascontiguousarray(so)  # xếp các số nằm liền nhau trong bộ nhớ
        so.tofile(THU_MUC_MAU / f"{ten}.bin")
        mo_ta.append(f"{ten}.bin {so.dtype} {' '.join(str(n) for n in so.shape)}")

    print(f"{'khối':<10}{'chạy ở':<16}{'thường gặp':>12}{'lâu nhất':>11}{'byte vào':>11}{'byte ra':>10}")
    for ten, ham, vao, chay_o in cac_khoi:
        ra, thuong, lau = do_thoi_gian(ham, vao)
        luu(f"{ten}.vao", vao)
        luu(f"{ten}.ra", ra)
        print(f"{ten:<10}{chay_o:<16}{thuong:>9.2f} ms{lau:>8.2f} ms{vao.nbytes:>11}{ra.nbytes:>10}")
        bang.append(f"{ten},{chay_o},{thuong:.3f},{lau:.3f},{vao.nbytes},{ra.nbytes}")

    # Hai khối cần thêm dữ liệu phụ ngoài đầu vào chính.
    luu("can_mat.vi_tri_mat", mat)
    luu("so_sanh.bang_nguoi", bang_nguoi)

    (THU_MUC_MAU / "mo-ta.txt").write_text("\n".join(mo_ta) + "\n", encoding="utf-8")
    (THU_MUC_MAU / "thoi-gian.csv").write_text("\n".join(bang) + "\n", encoding="utf-8")
    print(f"\nĐã lưu {len(mo_ta)} file mẫu vào {THU_MUC_MAU}")


if __name__ == "__main__":
    main()
