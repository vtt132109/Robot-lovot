# BƯỚC K1: dò điểm như theo_doi.py (việc 10), nhưng viết lại cho hợp với FPGA.
#
# Khác bản cũ hai chỗ:
#   1. Phần chạy trên từng điểm ảnh chỉ dùng số nguyên. Số lẻ được nhân lên rồi giữ dạng số nguyên,
#      ví dụ vị trí 10,5 nhân 65536 thành 688128. FPGA tính số nguyên nhanh và ít tốn chỗ hơn.
#   2. Mỗi lần dời, ô ảnh chỉ được đọc MỘT lượt, vừa đọc vừa cộng dồn. Bản cũ phải đọc ô một lượt
#      để tính độ sáng trung bình, rồi thêm một lượt nữa để so với ô mẫu.
# Phần chỉ làm một lần mỗi lượt dời (chia, căn bậc hai) vẫn dùng số lẻ 32 bit.
#
# File này chỉ chứa hàm. Bản SystemC (systemc/klt.h) phải ra giống hệt từng con số ở đây.

import numpy as np
from numpy.lib.stride_tricks import sliding_window_view   # để cắt nhiều ô ảnh cùng lúc

from theo_doi import DO_RO, LE, SO_TANG

O = 21              # ô mẫu rộng 21 x 21 điểm ảnh
# Việc 10 dùng 30 lần và 0,01. Bước K2 thử thấy hai số này bớt được việc mà cả đoạn đường không sai thêm.
SO_LAN_DOI = 10     # mỗi tầng dời ô nhiều nhất 10 lần
DU_NHO = 0.03       # dời ít hơn 0,03 điểm ảnh thì coi như đã tới nơi

BIT_VT = 16         # vị trí được nhân với 2 mũ 16 = 65536
BIT_TRON = 10       # khi trộn 4 điểm ảnh, phần lẻ của vị trí chỉ lấy 10 bit
BIT_SANG = 5        # độ sáng sau khi trộn giữ thêm 5 bit lẻ, tức được nhân 32

F = np.float32      # số lẻ 32 bit. Đặt tên ngắn cho dễ đọc


def cat_o(hinh, vt, canh):
    """Cắt N ô canh x canh, tâm ở N vị trí vt (đã nhân 65536). Độ sáng trả về đã nhân 32."""
    cao, rong = hinh.shape
    goc = vt + ((LE - canh // 2) << BIT_VT)         # góc trên bên trái của ô, << 16 là nhân 65536
    goc = np.clip(goc, 0, [((rong - canh - 1) << BIT_VT) - 1, ((cao - canh - 1) << BIT_VT) - 1])
    nguyen = goc >> BIT_VT                          # phần nguyên
    le = (goc >> (BIT_VT - BIT_TRON)) & ((1 << BIT_TRON) - 1)   # 10 bit đầu của phần lẻ, từ 0 tới 1023
    le_x, le_y = le[:, 0, None, None], le[:, 1, None, None]

    o = sliding_window_view(hinh, (canh + 1, canh + 1))[nguyen[:, 1], nguyen[:, 0]].astype(np.int64)
    ngang = (o[:, :, :-1] << BIT_TRON) + (o[:, :, 1:] - o[:, :, :-1]) * le_x       # trộn trái với phải
    ca_hai = (ngang[:, :-1] << BIT_TRON) + (ngang[:, 1:] - ngang[:, :-1]) * le_y   # rồi trộn trên với dưới
    bo = 2 * BIT_TRON - BIT_SANG                    # bỏ bớt 15 bit lẻ, có làm tròn
    return (ca_hai + (1 << (bo - 1))) >> bo


def tong(bang):
    """Cộng hết các số trong từng ô."""
    return bang.sum(axis=(1, 2))


def do_mot_tang(truoc, nay, vt_mau, vt_doan):
    """Dò trên một cỡ hình. Vị trí vào và ra đều đã nhân 65536."""
    n = O * O
    # ---- Chuẩn bị ô mẫu: chỉ làm một lần ----
    o = cat_o(truoc, vt_mau, O + 2)                 # rộng hơn 1 điểm mỗi bên để tính độ dốc
    ngang = o[:, :, 2:] - o[:, :, :-2]
    dx = (3 * ngang[:, :-2] + 10 * ngang[:, 1:-1] + 3 * ngang[:, 2:] + 16) >> 5    # >> 5 là chia 32
    doc = o[:, 2:] - o[:, :-2]
    dy = (3 * doc[:, :, :-2] + 10 * doc[:, :, 1:-1] + 3 * doc[:, :, 2:] + 16) >> 5
    mau = o[:, 1:-1, 1:-1]

    s_m, s_x, s_y = tong(mau), tong(dx), tong(dy)
    # Nhân n để khỏi phải chia khi trừ trung bình: n x tổng(a x b) - tổng(a) x tổng(b).
    sang_m = np.maximum(n * tong(mau * mau) - s_m * s_m, (n * 32) ** 2).astype(F)  # độ tương phản bình phương
    mx = (n * tong(mau * dx) - s_m * s_x).astype(F)
    my = (n * tong(mau * dy) - s_m * s_y).astype(F)
    xx, xy, yy = [tong(a * b).astype(F) for a, b in ((dx, dx), (dx, dy), (dy, dy))]

    hieu = xx - yy
    ro = (xx + yy) - np.sqrt(hieu * hieu + F(4) * (xy * xy)) > F(DO_RO * 2 * n * 1024)
    chia = np.where(ro, (xx * yy - xy * xy) * F(n), F(1))

    # ---- Dời ô cho tới khi khớp ----
    vt = vt_doan.copy()
    con = np.flatnonzero(ro)
    so_lan = np.zeros(len(vt), dtype=int)           # mỗi điểm đã dời mấy lần, để ước lượng thời gian
    for _ in range(SO_LAN_DOI):
        if len(con) == 0:
            break
        o = cat_o(nay, vt[con], O)
        s_o = tong(o)                               # bốn tổng này cộng dồn trong lúc đọc ô
        s_oo, s_ox, s_oy = tong(o * o), tong(o * dx[con]), tong(o * dy[con])

        sang_o = np.maximum(n * s_oo - s_o * s_o, (n * 32) ** 2).astype(F)
        bu = np.sqrt(sang_m[con] / sang_o)          # bù tương phản
        tx = mx[con] - bu * (n * s_ox - s_o * s_x[con]).astype(F)
        ty = my[con] - bu * (n * s_oy - s_o * s_y[con]).astype(F)
        doi_x = (yy[con] * tx - xy[con] * ty) / chia[con]
        doi_y = (xx[con] * ty - xy[con] * tx) / chia[con]
        # rint: làm tròn tới số nguyên gần nhất. clip để ô không nhảy quá 64 điểm ảnh một lần.
        doi = np.rint(np.clip(np.column_stack([doi_x, doi_y]), F(-64), F(64)) * F(1 << BIT_VT)).astype(np.int64)
        vt[con] += doi
        so_lan[con] += 1
        con = con[doi_x * doi_x + doi_y * doi_y > F(DU_NHO ** 2)]
    return vt, ro, so_lan


def theo_doi(cac_tang_truoc, cac_tang_nay, diem):
    """Thay được cho theo_doi của việc 10: cùng đầu vào, cùng đầu ra."""
    goc = np.rint(np.asarray(diem) * (1 << BIT_VT)).astype(np.int64)
    vt, ro, _ = theo_doi_nguyen(cac_tang_truoc, cac_tang_nay, goc)
    cao, rong = np.array(cac_tang_nay[0].shape) - 2 * LE
    trong_hinh = ((vt >= 0) & (vt <= np.array([rong - 1, cao - 1]) << BIT_VT)).all(axis=1)
    return vt / (1 << BIT_VT), ro & trong_hinh


def theo_doi_nguyen(cac_tang_truoc, cac_tang_nay, goc):
    """Dò qua 4 cỡ hình. Vị trí đã nhân 65536. Trả thêm số lần dời ở từng cỡ, xếp từ hình nhỏ tới hình to."""
    doan = goc >> SO_TANG                           # >> 4 là chia 16
    cac_lan = []
    for tang in reversed(range(SO_TANG)):
        doan, ro, so_lan = do_mot_tang(cac_tang_truoc[tang], cac_tang_nay[tang], goc >> tang, doan * 2)
        cac_lan.append(so_lan)
    return doan, ro, np.column_stack(cac_lan)
