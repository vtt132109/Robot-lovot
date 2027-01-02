# BƯỚC N8: robot chạy bằng bánh xe thì bộ lọc của việc 12 sai bao nhiêu, và thêm encoder có đỡ không?
#
# Việc 12 mới thử trên máy bay nhỏ, lúc nào cũng lắc và đổi tốc độ. Robot bánh xe hay chạy thẳng đều,
# khi đó IMU gần như không thấy gì, nên máy khó biết mình đã đi 1 mét hay 1,2 mét.
# Encoder là bộ đếm vòng quay của bánh xe, cho biết ngay đang chạy nhanh cỡ nào.
#
# Chưa có robot nên file này tự bịa ra dữ liệu: một căn phòng, một đường đi, rồi tính xem IMU, camera và
# encoder sẽ đo được gì. Vì tự bịa nên biết chắc đáp án. Bộ lọc lấy nguyên từ ghep.py, kể cả phần sửa theo encoder.
#
# Chạy, mất khoảng 1 đến 2 phút:  .venv\Scripts\python.exe python\gia_lap_banh_xe.py

import os
from multiprocessing import Pool   # chạy nhiều lần thử cùng lúc cho nhanh

os.environ["OPENBLAS_NUM_THREADS"] = "1"   # mỗi lần thử chỉ dùng 1 luồng, khỏi giành nhau. Phải đặt trước numpy

import cv2
import numpy as np

from ghep import CHO_CAM, GIAY_DUNG_YEN, HUONG, IMU_SANG_THAN, NHIEU_IMU, TOC, XOAY_CAM, BoLoc, GhepCameraImu, khop_dap_an, sai_so
from loai_sai import DO_MEO, MAY_ANH                    # ống kính của EuRoC
from vi_tri_imu import TRONG_LUC, xoay_them

BUOC = 1 / 200            # IMU đo 200 lần/giây, mỗi lần cách nhau 0,005 giây
MOI_HINH = 10             # cứ 10 lần đo IMU thì có 1 hình, tức là 20 hình/giây. Thử 30 (7 hình/giây) cũng đáng xem
DUNG_DAU = 5              # đứng yên 5 giây đầu, bộ lọc cần ít nhất 4
CAO_CAM = 0.4             # camera cao 0,4 m so với sàn
NHIEU_ENCODER = 0.02      # mỗi lần đọc encoder lệch khoảng 2%
SO_DIEM = 200             # theo dõi nhiều nhất 200 điểm mỗi hình, như việc 10
SO_LAN = 3                # mỗi kiểu chạy thử 3 lần, mỗi lần nhiễu khác nhau

# Mỗi kiểu chạy: chỗ bắt đầu (x, y), rồi các đoạn (mấy giây, tốc độ m/giây, tốc độ quay radian/giây).
DUONG_DI = {
    "thang deu": ((-2.3, -0.8), [(15, 0.3, 0)]),
    "vong tron deu": ((0, -1.2), [(50, 0.3, 0.25)]),
    # đi 3 m, dừng, quay trái 90 độ tại chỗ, dừng. Làm 4 lần thành hình vuông.
    "di, dung, quay": ((-1.5, -1.5), [(10, 0.3, 0), (2, 0, 0), (3, 0, np.pi / 6), (1, 0, 0)] * 4),
    # nhanh chậm liên tục, dễ cho bộ lọc. Dùng để kiểm tra chính bộ giả lập.
    "nhanh cham": ((0, -1.2), [(1, 0.6, 0.5), (1, 0.1, 0.1)] * 15),
}


def tao_phong(ngau_nhien):
    """Căn phòng 6 x 6 x 2,5 m: điểm rải trên 4 bức tường và trên 3 món đồ. Trả về bảng N x 3."""
    diem = ngau_nhien.uniform([-3, -3, 0], [3, 3, 2.5], (600, 3))   # uniform: số ngẫu nhiên trải đều
    for i in range(4):                                # mỗi bức tường 150 điểm
        diem[i * 150:(i + 1) * 150, i % 2] = 3 if i < 2 else -3      # ép x hoặc y sát vào tường
    do_dac = [ngau_nhien.uniform([x - 0.3, y - 0.3, 0], [x + 0.3, y + 0.3, 0.9], (50, 3))
              for x, y in ((-2.5, 2.4), (2.5, 2.5), (0, 0))]
    # permutation: xáo trộn thứ tự, để lúc lấy 200 điểm đầu thì được đủ mọi chỗ. Dấu *: trải danh sách ra.
    return ngau_nhien.permutation(np.vstack([diem, *do_dac]))


def tao_duong(kieu):
    """Đường đi thật, 200 điểm mỗi giây. Trả về: tốc độ, tốc độ quay, góc quay mặt, vị trí IMU."""
    (x, y), cac_doan = DUONG_DI[kieu]
    doan = np.array([(DUNG_DAU, 0, 0), *cac_doan, (1, 0, 0)], dtype=float)
    lan = np.rint(doan[:, 0] / BUOC).astype(int)      # mỗi đoạn dài mấy lần đo
    lenh = np.repeat(doan[:, 1:], lan, axis=0)        # repeat: lặp lại lệnh cho đủ số lần đo
    # Xe thật không đổi tốc độ tức thì. Lấy trung bình quanh 0,5 giây để tăng giảm từ từ.
    cua = np.hanning(101) / np.hanning(101).sum()
    toc, quay = (np.convolve(c, cua, mode="same") for c in lenh.T)
    goc = cong_don(quay)
    cho = np.column_stack([x + cong_don(toc * np.cos(goc)), y + cong_don(toc * np.sin(goc))])
    # Chiều cao không đổi, và camera (chứ không phải IMU) mới ở đúng 0,4 m.
    return toc, quay, goc, np.column_stack([cho, np.full(len(toc), CAO_CAM - (IMU_SANG_THAN @ CHO_CAM)[2])])


def cong_don(v):
    """Cộng dồn theo thời gian (tốc độ thành quãng đường), lấy trung bình của hai lần đo liền nhau."""
    return np.r_[0, np.cumsum((v[1:] + v[:-1]) / 2 * BUOC)]


def do_imu(toc, quay, ngau_nhien, nhieu):
    """IMU đo được gì trên đường đó. nhieu: 1 là nhiễu bình thường, 0 là không nhiễu."""
    n = len(toc)
    khong = np.zeros(n)
    # Gia tốc theo thân xe: tăng tốc về phía trước, lực khi cua hướng sang trái, và trọng lực.
    gia_toc = np.column_stack([np.gradient(toc, BUOC), toc * quay, khong + TRONG_LUC[2]]) @ IMU_SANG_THAN
    xoay = np.column_stack([khong, khong, quay]) @ IMU_SANG_THAN      # nhân bên phải là đổi từ thân xe sang IMU
    nx, ng, tx, tg = NHIEU_IMU.reshape(4, 3)          # nhiễu xoay, nhiễu gia tốc, độ trôi của hai bias
    for so, nhieu_do, troi, bias in ((xoay, nx, tx, 0.05), (gia_toc, ng, tg, 0.1)):
        so += nhieu * (ngau_nhien.normal(0, bias, 3)                                      # bias lúc bật máy
                       + np.cumsum(ngau_nhien.normal(size=(n, 3)) * troi * np.sqrt(BUOC), axis=0)   # bias trôi dần
                       + ngau_nhien.normal(size=(n, 3)) * nhieu_do / np.sqrt(BUOC))       # nhiễu mỗi lần đo
    return xoay, gia_toc


def chup(phong, huong, vi_tri, lech):
    """Camera thấy điểm nào, ở đâu trên hình. lech: lỗi dò điểm, tính bằng điểm ảnh."""
    p = (phong - vi_tri - huong @ CHO_CAM) @ huong @ XOAY_CAM        # đổi từ căn phòng sang camera
    # Chỉ lấy điểm ở trước mặt và trong góc nhìn. Xa góc nhìn thì công thức méo ống kính không còn đúng.
    thay = np.flatnonzero((p[:, 2] > 0.3) & (np.abs(p[:, 0]) < 0.9 * p[:, 2]) & (np.abs(p[:, 1]) < 0.6 * p[:, 2]))
    diem = cv2.projectPoints(p[thay], np.zeros(3), np.zeros(3), MAY_ANH, DO_MEO)[0][:, 0] + lech[thay]
    trong = (diem > 0).all(axis=1) & (diem < [752, 480]).all(axis=1)  # phải nằm trong hình
    return thay[trong][:SO_DIEM], diem[trong][:SO_DIEM]


def kiem_tra_H():
    """Cho hướng và vận tốc sai đi một chút, đúng theo cách BoLoc.sua sửa, xem lech đổi có như bảng H nói không."""
    def hoi(huong, van_toc):
        """Hỏi BoLoc.sua_banh_xe xem với hướng và vận tốc này thì lech và H là bao nhiêu, nhưng chưa sửa gì."""
        loc, ghi = BoLoc(np.zeros((1, 3)), TRONG_LUC[None]), []
        loc.huong, loc.van_toc = huong, van_toc
        loc.sua = lambda lech, H, nhieu: ghi.extend([lech, H])   # thay hàm sửa bằng hàm chỉ chép lại
        loc.sua_banh_xe(0.3, True)
        return ghi

    huong, van_toc, nho = xoay_them(np.array([0.3, -1.1, 0.7])), np.array([0.2, -0.3, 0.1]), 1e-6
    lech, H = hoi(huong, van_toc)
    for d in np.eye(3) * nho:                         # lần lượt sai theo x, y, z
        R = xoay_them(d)
        # assert: sai thì dừng chương trình và báo lỗi. Dấu trừ: đoán tăng bao nhiêu thì lech giảm bấy nhiêu.
        assert np.allclose(hoi(R @ huong, R @ van_toc)[0] - lech, -H[:, HUONG] @ d, atol=1e-12)
        assert np.allclose(hoi(huong, van_toc + d)[0] - lech, -H[:, TOC] @ d, atol=1e-12)


def chay(kieu, hat_giong, encoder, nhieu=1, truot=0, troi=False):
    """Một lần thử. Trả về: sai số vị trí (cm) và quãng đường tính ra dài hơn thật bao nhiêu phần trăm.

    encoder: 0 là không có, 1 là có, 1.05 là có nhưng luôn báo dư 5%. nhieu: 0 là mọi thứ đo đúng tuyệt đối.
    truot: bánh xe trượt mấy giây. troi: lỗi dò điểm lệch dần qua từng hình, thay vì mỗi hình lệch một kiểu.
    """
    ngau_nhien = np.random.default_rng(hat_giong)     # cùng hạt giống thì ra cùng dãy số ngẫu nhiên
    phong = tao_phong(ngau_nhien)
    toc, quay, goc, vi_tri = tao_duong(kieu)
    gio = np.rint(np.arange(len(toc)) * BUOC * 1e9).astype(np.int64)     # giây đổi ra nano giây
    xoay, gia_toc = do_imu(toc, quay, ngau_nhien, nhieu)
    may = GhepCameraImu(gio, np.degrees(xoay), gia_toc)

    tinh, that = [], []
    lech = np.zeros((len(phong), 2))                  # lỗi dò của từng điểm, tính bằng điểm ảnh
    for i in range(0, len(toc), MOI_HINH):
        if abs(toc[i]) > 1e-3 or abs(quay[i]) > 1e-3:     # đứng yên thì hình không đổi, lỗi dò cũng giữ nguyên
            moi = ngau_nhien.normal(size=lech.shape) * nhieu
            lech = 0.99 * lech + 0.14 * moi if troi else moi      # hai cách đều lệch khoảng 1 điểm ảnh
        huong = xoay_them(np.array([0, 0, goc[i]])) @ IMU_SANG_THAN
        so_hieu, diem = chup(phong, huong, vi_tri[i], lech)
        do = np.nan                                   # không có encoder
        if encoder and i * BUOC >= GIAY_DUNG_YEN:     # lúc đầu bộ lọc chưa chạy nên chưa cần đo
            do = toc[i] * encoder * (1 + NHIEU_ENCODER * nhieu * ngau_nhien.normal())
            if 10 <= i * BUOC < 10 + truot:           # bánh trượt: quay dư 0,3 m/giây, tức là nhanh gấp đôi xe chạy
                do += 0.3
        if not may.them_hinh(gio[i], so_hieu.tolist(), diem, do):
            continue                                  # còn đang đứng yên lúc đầu
        if i * BUOC >= DUNG_DAU:                      # chỉ chấm từ lúc xe bắt đầu chạy
            tinh.append(may.loc.vi_tri)
            that.append(vi_tri[i])
    tinh, that = np.array(tinh), np.array(that)
    # Sau khi khớp như ghep.py, đường tính ra phải nhân với mấy thì bằng đường thật? 1 là vừa khít.
    a, b = khop_dap_an(tinh, that) - that.mean(axis=0), that - that.mean(axis=0)
    return sai_so(tinh, that) * 100, ((a * b).sum() / (b * b).sum() - 1) * 100


def main():
    kiem_tra_H()
    ba_kieu = ["thang deu", "vong tron deu", "di, dung, quay"]
    # Mỗi dòng của bảng: tên, rồi những gì đưa cho hàm chay (trừ hạt giống).
    cac_dong = [(f"{k}, {ten}", k, e) for k in ba_kieu for e, ten in ((0, "khong encoder"), (1, "co encoder"))]
    cac_dong += [(f"{k}, khong encoder, loi do diem troi dan", k, 0, 1, 0, True) for k in ba_kieu]
    cac_dong += [("di, dung, quay, encoder bao du 5%", ba_kieu[2], 1.05),
                 ("di, dung, quay, banh truot 1 giay", ba_kieu[2], 1, 1, 1)]
    cac_viec = [(kieu, s, *con_lai) for _, kieu, *con_lai in cac_dong for s in range(SO_LAN)]
    with Pool(3) as nhom:                             # 3 chương trình con chạy cùng lúc
        # Không nhiễu mà đường đi dễ thì bộ lọc phải gần như đúng hẳn. Không thì bộ giả lập viết sai.
        thu = nhom.starmap_async(chay, [("nhanh cham", 0, 0, 0), ("nhanh cham", 0, 1, 0)])
        ket_qua = np.array(nhom.starmap(chay, cac_viec, chunksize=1)).reshape(-1, SO_LAN, 2)   # starmap: mỗi cụm là một lần gọi
        for ten, (cm, phan_tram) in zip(("khong encoder", "co encoder"), thu.get()):
            print(f"Kiem tra, khong nhieu, {ten}: sai {cm:.2f} cm, quang duong {phan_tram:+.2f}%")
            assert cm < 2

    print(f"\n{'moi dong ' + str(SO_LAN) + ' lan':55} | sai so vi tri (cm)  | quang duong sai (%)")
    print(f"{'':55} | giua      te nhat   | giua      te nhat")
    for (ten, *_), kq in zip(cac_dong, np.abs(ket_qua)):      # abs: dài hơn hay ngắn hơn đều là sai
        cm, phan_tram = kq.T
        print(f"{ten:55} | {np.median(cm):<9.1f} {cm.max():<9.1f} | {np.median(phan_tram):<9.1f} {phan_tram.max():.1f}")


if __name__ == "__main__":
    main()
