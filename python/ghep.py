# VIỆC 12: ghép camera với IMU để biết mình đang ở đâu (cách MSCKF đã chốt trong plan).
#
# IMU cho biết vị trí rất nhanh nhưng lệch dần (việc 11). Camera thì thấy các điểm trong phòng
# trôi đi (việc 10), điểm đứng yên không lệch dần. Ghép lại: IMU đoán, camera sửa.
#
# Mỗi lần có hình mới:
#   1. IMU đoán xem từ hình trước tới giờ đã đi tới đâu, và đoán đó đáng tin cỡ nào.
#   2. Nhớ lại vị trí lúc chụp. Máy luôn nhớ 11 vị trí gần nhất, gọi là "cửa sổ".
#      Chạy chậm thì hai hình liền nhau gần như giống hệt, nên chỉ nhớ khi các điểm đã trôi đủ xa.
#   3. Điểm nào vừa mất dấu, hoặc đã thấy đủ 11 hình: tính xem nó nằm ở đâu trong phòng.
#   4. Từ chỗ đó, tính ngược lại xem đáng ra phải thấy điểm ở đâu trên từng hình. So với chỗ thấy
#      thật, lệch bao nhiêu thì sửa vị trí, vận tốc và độ lệch sẵn (bias) của IMU bấy nhiêu.
#
# "Đáng tin cỡ nào" nằm trong bảng P: số càng lớn là càng không chắc. Nhờ nó máy biết nên tin IMU
# hay tin camera nhiều hơn. Cách làm này tên là bộ lọc Kalman.
#
# Lúc đầu robot phải đứng yên 4 giây để tự tìm hướng và bias xoay. Không mượn đáp án;
# đáp án chỉ dùng để chấm điểm và vẽ.
#
# Robot có bộ đếm vòng quay bánh xe (encoder) thì đưa thêm tốc độ bánh xe vào them_hinh, máy sẽ biết chắc
# quãng đường hơn nhiều. Không có thì thôi, mọi thứ vẫn chạy như cũ. Thử bằng python/gia_lap_banh_xe.py.
#
# Chạy:  .venv\Scripts\python.exe python\ghep.py
# Thử bài khác thì thêm tên bài:  python\ghep.py V1_02_medium
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import time   # đo thời gian

import cv2          # OpenCV, ở đây chỉ dùng để tìm điểm, sửa méo ống kính và vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from doc_imu import FILE_IMU, doc_imu                              # dùng lại việc 9
from loai_sai import TIEU_CU, sua_meo                              # việc 8
from theo_doi import tao_cac_tang, them_diem, theo_doi_chac        # việc 10
from tim_diem import THU_MUC_HINH, chay_video, tao_bo_tim_diem     # việc 6
from tim_mat import XANH_LA
from vi_tri_imu import FILE_THAT, TRONG_LUC, doc_that, gan_nhat, mot_buoc, ve_phong, xoay_them   # việc 11


# Camera gắn lệch so với IMU thế nào, chép từ mav0/cam0/sensor.yaml. Robot khác thì phải đo lại.
XOAY_CAM = np.array([[0.0148655429818, -0.999880929698, 0.00414029679422],
                     [0.999557249008, 0.0149672133247, 0.025715529948],
                     [-0.0257744366974, 0.00375618835797, 0.999660727178]])
CHO_CAM = np.array([-0.0216401454975, -0.064676986768, 0.00981073058949])   # lệch mấy mét
# Cụm camera + IMU gắn trên xe thế nào: camera nhìn thẳng về phía trước. Có xe thật thì phải đo lại.
# Thân xe: x về phía trước, y sang trái, z lên trời. Camera: x sang phải, y xuống dưới, z về phía trước.
# .T của bảng xoay là xoay ngược lại. Nhân hai bảng: đổi từ IMU sang camera, rồi từ camera sang thân xe.
IMU_SANG_THAN = np.array([[0, 0, 1], [-1, 0, 0], [0, -1, 0]]) @ XOAY_CAM.T

# Độ nhiễu của IMU, chép từ mav0/imu0/sensor.yaml: xoay, gia tốc, rồi tốc độ trôi của hai bias.
NHIEU_IMU = np.repeat([1.6968e-4, 2.0e-3, 1.9393e-5, 3.0e-3], 3)   # repeat 3: cho x, y, z
NHIEU_DIEM = 1.0 / TIEU_CU   # camera thấy điểm lệch khoảng 1 điểm ảnh
NHIEU_DUNG = 0.02            # lúc đứng yên, vận tốc lệch khỏi 0 khoảng 2 cm/giây
NHIEU_BANH_XE = 0.01         # tốc độ bánh xe lệch khoảng 1 cm/giây

GIAY_DUNG_YEN = 4     # đầu bài phải đứng yên chừng này giây
SO_HINH_NHO = 11      # cửa sổ: nhớ vị trí của 11 hình gần nhất
IT_HINH_NHAT = 4      # điểm phải thấy ở ít nhất 4 hình thì mới dùng
DIEM_MOI_HINH = 12    # mỗi hình xét nhiều nhất 12 điểm đã theo dõi xong, để ARM kịp giờ
TROI_DUNG_YEN = 0.3   # các điểm trôi dưới 0,3 điểm ảnh thì coi như camera chưa nhúc nhích
CHO_DUNG_YEN = 0.5    # chưa nhúc nhích suốt 0,5 giây thì mới chắc là đứng yên, vì chạy chậm thì hai hình liền nhau cũng trôi rất ít
TROI_MOI_NHO = 6      # các điểm trôi 6 điểm ảnh kể từ hình đã nhớ gần nhất thì mới nhớ thêm hình mới
CHO_MOI_NHO = 0.3     # nhưng quá 0,3 giây thì vẫn nhớ, vì để IMU tự đoán lâu quá thì lệch nhiều
CHO_TIN_BANH_XE = 3   # bánh xe nói khác hẳn bộ lọc suốt 3 giây mà camera không bênh bộ lọc thì tin bánh xe

# Bảng P và danh sách sai số xếp theo thứ tự này, mỗi thứ 3 số. Sau đó mỗi vị trí đã nhớ thêm 6 số.
HUONG, TOC, VT, B_XOAY, B_GIA = (slice(i, i + 3) for i in range(0, 15, 3))


def cheo(v):
    """Bảng 3 x 3 sao cho cheo(a) @ b là tích có hướng của a và b (công thức hay gặp khi có xoay)."""
    return np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])


class BoLoc:
    """Giữ vị trí hiện tại, cửa sổ các vị trí cũ, và bảng P cho biết từng thứ đáng tin cỡ nào."""

    def __init__(self, xoay, gia_toc):
        """xoay (radian/giây), gia_toc: các lần đo IMU lúc đứng yên."""
        self.bias_xoay = xoay.mean(axis=0)      # đứng yên mà vẫn báo xoay, thì đó là bias
        self.bias_gia = np.zeros(3)             # chưa biết, để bộ lọc tự tìm
        self.van_toc, self.vi_tri = np.zeros(3), np.zeros(3)   # lấy chỗ này làm gốc toạ độ
        # Đứng yên thì gia tốc đo được chỉ là trọng lực, nên nó chỉ hướng lên trời.
        len_troi = gia_toc.mean(axis=0)
        len_troi = len_troi / np.linalg.norm(len_troi)
        # Xoay thế nào để hướng đó thành trục z? Trục quay vuông góc với cả hai hướng.
        truc = np.cross(len_troi, [0, 0, 1])
        goc = np.arctan2(np.linalg.norm(truc), len_troi[2])
        self.huong = xoay_them(truc / max(np.linalg.norm(truc), 1e-12) * goc)
        self.cua_so = []                        # mỗi phần tử: (hướng, vị trí) lúc chụp một hình

        # Độ không chắc lúc đầu: nghiêng 0,1 radian; hướng đông tây coi là đúng vì tự mình đặt ra.
        khong_chac = [0.1, 0.1, 1e-3] + [0.02] * 3 + [1e-3] * 3 + [5e-3] * 3 + [0.5] * 3
        self.P = np.diag(np.square(khong_chac))
        # Nghiêng sai và bias gia tốc sai luôn đi cùng nhau, vì cộng lại phải đúng bằng trọng lực.
        # Báo cho bộ lọc biết điều đó, để sau này tìm ra cái này thì sửa luôn cái kia.
        H = np.zeros((3, 15))
        H[:, HUONG], H[:, B_GIA] = -cheo(TRONG_LUC), -self.huong
        self.sua(self.huong @ (self.bias_gia - gia_toc.mean(axis=0)) + TRONG_LUC, H, 0.02)

    def doan(self, xoay, gia_toc, gio):
        """Bước 1: cộng dồn các lần đo IMU giữa hai hình, và tính xem đoán đó kém chắc đi bao nhiêu."""
        doi = np.eye(15)            # sai số lúc đầu biến thành sai số lúc sau thế nào
        for i in range(len(gio) - 1):
            giay = (gio[i + 1] - gio[i]) / 1e9
            R = self.huong
            # A: mỗi loại sai số kéo theo sai số khác nhanh cỡ nào. Ví dụ hướng sai thì vận tốc sai theo.
            A = np.zeros((15, 15))
            A[HUONG, B_XOAY] = -R
            A[TOC, HUONG], A[TOC, B_XOAY], A[TOC, B_GIA] = -cheo(TRONG_LUC), -cheo(self.van_toc) @ R, -R
            A[VT, TOC], A[VT, B_XOAY] = np.eye(3), -cheo(self.vi_tri) @ R
            # G: nhiễu của IMU đi vào từng chỗ thế nào. Nhiễu đi vào y như bias, riêng bias thì tự trôi.
            G = np.zeros((15, 12))
            G[:9, 0:3], G[:9, 3:6] = A[:9, B_XOAY], A[:9, B_GIA]
            G[9:, 6:] = np.eye(6)

            buoc = np.eye(15) + A * giay + A @ A * giay ** 2 / 2
            G = G * NHIEU_IMU
            self.P[:15, :15] = buoc @ self.P[:15, :15] @ buoc.T + G @ G.T * giay
            doi = buoc @ doi
            self.huong, self.van_toc, self.vi_tri = mot_buoc(
                R, self.van_toc, self.vi_tri, xoay[i:i + 2] - self.bias_xoay, gia_toc[i:i + 2] - self.bias_gia, giay)
        # Liên hệ giữa vị trí hiện tại và các vị trí đã nhớ cũng đổi theo.
        self.P[:15, 15:] = doi @ self.P[:15, 15:]
        self.P[15:, :15] = self.P[:15, 15:].T

    def nho_vi_tri(self):
        """Bước 2: chép hướng và vị trí hiện tại vào cửa sổ, chép luôn độ không chắc của chúng."""
        self.cua_so.append((self.huong, self.vi_tri))
        chep = np.r_[0:len(self.P), 0:3, 6:9]       # thêm bản sao của hướng (0-2) và vị trí (6-8)
        self.P = self.P[np.ix_(chep, chep)]         # ix_: lấy đúng các hàng và cột đó

    def quen_vi_tri_cu(self):
        """Bỏ vị trí cũ nhất khỏi cửa sổ."""
        self.cua_so.pop(0)
        giu = np.r_[0:15, 21:len(self.P)]
        self.P = self.P[np.ix_(giu, giu)]

    def sua(self, lech, H, nhieu):
        """Sửa mọi thứ theo độ lệch đo được.

        lech: đo được trừ đi đoán. H: mỗi sai số làm lech đổi bao nhiêu. nhieu: bản thân phép đo lệch cỡ nào.
        """
        if len(lech) > H.shape[1]:      # quá nhiều phương trình: gom lại cho gọn, kết quả không đổi
            Q, H = np.linalg.qr(H)
            lech = Q.T @ lech
        PH = self.P @ H.T
        S = H @ PH + nhieu ** 2 * np.eye(len(lech))     # độ lệch này lớn cỡ nào thì bình thường
        K = np.linalg.solve(S, PH.T).T                  # K: nên tin phép đo bao nhiêu phần
        self.P = self.P - K @ PH.T                      # đo xong thì chắc chắn hơn
        self.P = (self.P + self.P.T) / 2                # giữ cho bảng đối xứng, không bị lệch do làm tròn

        d = K @ lech                                    # phải sửa bao nhiêu
        R = xoay_them(d[HUONG])
        self.huong, self.van_toc, self.vi_tri = R @ self.huong, R @ self.van_toc + d[TOC], R @ self.vi_tri + d[VT]
        self.bias_xoay, self.bias_gia = self.bias_xoay + d[B_XOAY], self.bias_gia + d[B_GIA]
        for i, (huong, vi_tri) in enumerate(self.cua_so):    # sửa luôn các vị trí đã nhớ
            dh, dv = d[15 + 6 * i:18 + 6 * i], d[18 + 6 * i:21 + 6 * i]
            self.cua_so[i] = xoay_them(dh) @ huong, xoay_them(dh) @ vi_tri + dv

    def sua_dung_yen(self):
        """Camera thấy đứng yên thì vận tốc phải bằng 0."""
        H = np.zeros((3, len(self.P)))
        H[:, HUONG], H[:, TOC] = -cheo(self.van_toc), np.eye(3)
        self.sua(-self.van_toc, H, NHIEU_DUNG)

    def sua_banh_xe(self, toc_banh, phai_tin):
        """Sửa theo bánh xe: xe chạy tới với tốc độ toc_banh (m/giây), không trượt ngang, không bay lên.

        Trả về True nếu số đo hợp với điều bộ lọc đang nghĩ. Không hợp thì chắc là bánh trượt: bỏ,
        trừ khi phai_tin là True.
        shortcut: coi IMU nằm ngay giữa trục bánh xe. Gắn cách trục thì lúc xe quay IMU còn bị văng ngang,
        khi có xe thật phải cộng thêm (tốc độ quay) x (khoảng cách đó).
        """
        # Hướng sai một góc thì vận tốc cũng xoay theo đúng góc đó, nên đứng trên xe không thấy gì khác.
        # Vì vậy cột HUONG của H bằng 0, chỉ cột TOC khác 0.
        H = np.zeros((3, len(self.P)))
        H[:, TOC] = IMU_SANG_THAN @ self.huong.T                       # đổi từ căn phòng sang thân xe
        lech = np.array([toc_banh, 0, 0]) - H[:, TOC] @ self.van_toc   # đo được trừ đi đoán
        S = H @ self.P @ H.T + NHIEU_BANH_XE ** 2 * np.eye(3)          # lệch cỡ nào thì bình thường
        hop = lech @ np.linalg.solve(S, lech) < muc_cho_phep(3)        # cùng cách kiểm tra với các điểm
        if hop or phai_tin:
            self.sua(lech, H, NHIEU_BANH_XE)
        return hop

    def sua_theo_diem(self, cac_vet):
        """Bước 3 và 4. cac_vet: mỗi điểm là một cặp (số thứ tự trong cửa sổ, hướng nhìn thấy điểm đó)."""
        cac_lech, cac_H = [], []
        for thu_tu, thay in cac_vet:
            huong = np.array([self.cua_so[i][0] for i in thu_tu])
            vi_tri = np.array([self.cua_so[i][1] for i in thu_tu])
            diem = tinh_cho(huong, vi_tri, thay)
            if diem is None:
                continue
            doan, doc = chieu(huong, vi_tri, diem)
            lech = (thay - doan).ravel()        # ravel: xếp thành một hàng dài

            H = np.zeros((len(lech), len(self.P)))
            for k, i in enumerate(thu_tu):
                H[2 * k:2 * k + 2, 15 + 6 * i:18 + 6 * i] = doc[k] @ cheo(diem)
                H[2 * k:2 * k + 2, 18 + 6 * i:21 + 6 * i] = -doc[k]
            # Chỗ của điểm cũng chỉ là tính ra, có thể sai. Mẹo của MSCKF: chỉ giữ phần thông tin
            # không dính tới sai số đó. Nhờ vậy không phải nhớ từng điểm trong phòng.
            Q = np.linalg.qr(doc.reshape(-1, 3), mode="complete")[0][:, 3:]
            lech, H = Q.T @ lech, Q.T @ H

            # Lệch quá mức bình thường thì là điểm dò sai hoặc vật đang chạy: bỏ.
            S = H @ self.P @ H.T + NHIEU_DIEM ** 2 * np.eye(len(lech))
            if lech @ np.linalg.solve(S, lech) < muc_cho_phep(len(lech)):
                cac_lech.append(lech)
                cac_H.append(H)
        if cac_lech:
            self.sua(np.concatenate(cac_lech), np.vstack(cac_H), NHIEU_DIEM)
        return len(cac_lech)


def muc_cho_phep(n):
    """Tổng bình phương độ lệch của n phép đo, 95% trường hợp bình thường sẽ nhỏ hơn số này (chi bình phương)."""
    return n * (1 - 2 / (9 * n) + 1.645 * np.sqrt(2 / (9 * n))) ** 3


def chieu(huong, vi_tri, diem):
    """Đứng ở từng vị trí thì thấy điểm ở đâu? Trả về chỗ thấy (x, y), và nó đổi thế nào khi điểm dời đi."""
    sang_cam = (huong @ XOAY_CAM).transpose(0, 2, 1)      # xoay từ căn phòng sang camera
    p = np.einsum("nij,nj->ni", sang_cam, diem - vi_tri - huong @ CHO_CAM)   # điểm đo theo camera
    x, y, z = p.T
    z = np.where(np.abs(z) < 1e-6, 1e-6, z)               # z là khoảng cách ra phía trước, tránh bằng 0
    khong = np.zeros_like(z)
    doc = np.stack([np.stack([1 / z, khong, -x / z ** 2], 1), np.stack([khong, 1 / z, -y / z ** 2], 1)], 1)
    return np.column_stack([x / z, y / z]), doc @ sang_cam


def tinh_cho(huong, vi_tri, thay):
    """Bước 3: điểm nằm ở đâu trong phòng? Trả về None nếu không tính chắc được.

    Mỗi hình cho một tia nhìn từ camera tới điểm. Chỗ các tia gần cắt nhau nhất chính là điểm đó.
    """
    tia = np.einsum("nij,nj->ni", huong @ XOAY_CAM, np.column_stack([thay, np.ones(len(thay))]))
    tia /= np.linalg.norm(tia, axis=1, keepdims=True)
    goc = vi_tri + huong @ CHO_CAM                        # chỗ camera đứng
    vuong = np.eye(3) - tia[:, :, None] * tia[:, None]    # chỉ lấy phần khoảng cách vuông góc với tia
    tong = vuong.sum(axis=0)
    # Các tia gần như song song thì không biết điểm xa bao nhiêu. Gặp khi camera chưa dời đi mấy.
    if np.linalg.eigvalsh(tong)[0] / len(tia) < 1e-4:
        return None
    diem = np.linalg.solve(tong, np.einsum("nij,nj->i", vuong, goc))
    for _ in range(4):       # chỉnh lại vài lần cho khớp với chỗ thấy trên hình
        doan, doc = chieu(huong, vi_tri, diem)
        diem = diem + np.linalg.lstsq(doc.reshape(-1, 3), (thay - doan).ravel(), rcond=None)[0]
    doan, _ = chieu(huong, vi_tri, diem)
    truoc_mat = np.einsum("nij,nj->ni", (huong @ XOAY_CAM).transpose(0, 2, 1), diem - goc)[:, 2]
    # Điểm phải nằm trước camera, từ 0,2 tới 30 m, và khớp trong khoảng 3 điểm ảnh.
    if truoc_mat.min() < 0.2 or truoc_mat.max() > 30 or np.sqrt(np.mean((thay - doan) ** 2)) > 3 * NHIEU_DIEM:
        return None
    return diem


class TheoDoiDiem:
    """Theo dõi điểm như việc 10, thêm số hiệu để biết điểm nào là điểm nào."""

    def __init__(self):
        self.bo_tim_diem = tao_bo_tim_diem()
        self.truoc, self.diem, self.so_hieu, self.so_ke = None, np.empty((0, 2)), np.empty(0, dtype=int), 0

    def them_hinh(self, hinh):
        """Trả về số hiệu và vị trí của các điểm đang thấy."""
        nay = tao_cac_tang(hinh)
        if len(self.diem):
            moi, giu = theo_doi_chac(self.truoc, nay, self.diem)
            self.diem, self.so_hieu = moi[giu], self.so_hieu[giu]
        them = them_diem(self.bo_tim_diem, hinh, self.diem)
        self.diem = np.concatenate([self.diem, them])
        self.so_hieu = np.concatenate([self.so_hieu, self.so_ke + np.arange(len(them))])
        self.so_ke += len(them)
        self.truoc = nay
        return self.so_hieu, self.diem


def troi_giua(cu, so_hieu, diem):
    """Các điểm trôi mấy điểm ảnh so với hình cũ, lấy số đứng giữa. cu: số hiệu điểm -> vị trí ở hình cũ."""
    troi = [np.linalg.norm(p - cu[s]) for s, p in zip(so_hieu, diem) if s in cu]
    return np.median(troi) if troi else np.inf      # inf: vô cực. Không có điểm chung thì coi như trôi rất xa


class GhepCameraImu:
    """Nhận từng hình, trả về vị trí. Lo phần sổ sách: điểm nào thấy ở hình nào."""

    def __init__(self, gio_imu, xoay, gia_toc):
        self.gio_imu, self.xoay, self.gia_toc = gio_imu, np.radians(xoay), gia_toc
        self.loc, self.i = None, 0     # bộ lọc, và lần đo IMU đang dùng tới
        self.vet = {}                  # số hiệu điểm -> danh sách (số hiệu hình, hướng nhìn thấy)
        self.cac_hinh = []             # số hiệu các hình đang có trong cửa sổ
        self.dem, self.so_dung = 0, 0
        # Hai hình giữ lại để so xem điểm trôi bao xa. Mỗi hình gồm: chụp lúc nào, số hiệu điểm -> vị trí.
        self.gio_nho, self.da_nho = 0, {}   # để biết có đang đứng yên không
        self.gio_moc, self.moc = 0, {}      # hình gần nhất nằm trong cửa sổ, để biết đã nên nhớ thêm chưa
        self.gio_banh = 0                   # lần gần nhất biết chắc bộ lọc còn đúng: bánh xe hoặc camera nói giống nó

    def them_hinh(self, gio, so_hieu, diem, toc_banh=np.nan):
        """so_hieu, diem: điểm nào đang thấy ở đâu trên hình. Trả về False nếu còn đang đứng yên lúc đầu.

        toc_banh: tốc độ bánh xe lúc chụp (m/giây, lùi thì âm). Không có thì bỏ trống, máy hiểu là nan (không phải số).
        """
        j = gan_nhat(self.gio_imu, gio)
        if self.loc is None:
            self.gio_nho, self.da_nho, self.gio_banh = gio, dict(zip(so_hieu, diem)), gio
            if gio - self.gio_imu[0] >= GIAY_DUNG_YEN * 1e9:
                self.loc, self.i = BoLoc(self.xoay[:j + 1], self.gia_toc[:j + 1]), j
            return self.loc is not None

        doan = slice(self.i, j + 1)
        self.loc.doan(self.xoay[doan], self.gia_toc[doan], self.gio_imu[doan])
        self.i = j
        # Lệch nhau quá lâu thì phải tin bánh xe, không thì lỡ bộ lọc sai là từ đó bỏ hết mọi số đo đúng.
        # Python xem "or" từ trái sang phải: không có số đo (isfinite: là số bình thường) thì khỏi gọi hàm sửa.
        if not np.isfinite(toc_banh) or self.loc.sua_banh_xe(toc_banh, gio - self.gio_banh > CHO_TIN_BANH_XE * 1e9):
            self.gio_banh = gio
        self.so_dung = 0
        gan_dung_yen = troi_giua(self.da_nho, so_hieu, diem) < TROI_DUNG_YEN
        if gan_dung_yen and gio - self.gio_nho < CHO_DUNG_YEN * 1e9:
            return True                # mới trôi một chút: hình này không cho biết gì thêm, mà cũng chưa chắc đứng yên
        self.gio_nho, self.da_nho = gio, dict(zip(so_hieu, diem))    # từ giờ so với hình này
        if gan_dung_yen:
            self.loc.sua_dung_yen()
            self.gio_banh = gio        # camera thấy đứng yên mà bánh vẫn quay thì đúng là bánh trượt: đếm lại từ đầu
            return True

        # Chạy chậm mà nhớ hết thì 11 hình chỉ dài 0,5 giây, các hình gần như chụp cùng một chỗ, không đo được xa gần.
        # Nên chưa trôi đủ xa thì bỏ qua hình này. IMU đã cộng dồn ở trên rồi. Điểm nào mất dấu ở hình bị bỏ qua
        # thì lần nhớ tới mới lấy ra dùng, với những lần thấy đã ghi trong sổ.
        if gio - self.gio_moc < CHO_MOI_NHO * 1e9 and troi_giua(self.moc, so_hieu, diem) < TROI_MOI_NHO:
            return True
        self.gio_moc, self.moc = gio, dict(zip(so_hieu, diem))

        self.loc.nho_vi_tri()
        self.dem += 1
        self.cac_hinh.append(self.dem)
        huong_nhin = sua_meo(np.asarray(diem, dtype=float))[:, :2] if len(diem) else []
        for s, h in zip(so_hieu, huong_nhin):
            self.vet.setdefault(s, []).append((self.dem, h))   # chưa có thì tạo danh sách rỗng trước

        # Lấy ra những điểm vừa mất dấu, và những điểm đã thấy từ hình cũ nhất trong cửa sổ.
        dang_thay = set(so_hieu)
        day = len(self.cac_hinh) == SO_HINH_NHO
        xong = [s for s, v in self.vet.items() if s not in dang_thay or (day and v[0][0] == self.cac_hinh[0])]
        cac_vet = []
        for s in xong:
            v = self.vet.pop(s)        # lấy ra khỏi sổ, vì mỗi lần thấy chỉ được dùng một lần
            if len(v) >= IT_HINH_NHAT:
                cac_vet.append(([self.cac_hinh.index(k) for k, _ in v], np.array([h for _, h in v])))
        # Có hình mất dấu cả trăm điểm, dùng hết thì không kịp giờ. Nên xếp điểm thấy ở nhiều hình lên trước
        # (dấu trừ: xếp từ lớn tới nhỏ; bằng nhau thì giữ thứ tự cũ), lấy 12 điểm đầu, còn lại bỏ luôn.
        cac_vet.sort(key=lambda vet: -len(vet[0]))      # key: xếp theo số này
        cac_vet = cac_vet[:DIEM_MOI_HINH]
        self.so_dung = self.loc.sua_theo_diem(cac_vet)
        if cac_vet and self.so_dung * 2 >= len(cac_vet):    # từ nửa số điểm trở lên hợp với bộ lọc: bộ lọc còn đúng
            self.gio_banh = gio
        if day:
            self.loc.quen_vi_tri_cu()
            self.cac_hinh.pop(0)
        return True


def khop_dap_an(tinh, that):
    """Xoay quanh trục đứng và dời đường đi cho khớp đáp án nhất, vì máy tự chọn gốc và hướng ban đầu.

    Không sửa nghiêng hay phóng to thu nhỏ, nên hai lỗi đó vẫn lộ ra. Trả về đường đi sau khi khớp.
    """
    a, b = tinh - tinh.mean(axis=0), that - that.mean(axis=0)
    goc = np.arctan2((a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum(), (a[:, :2] * b[:, :2]).sum())
    return a @ xoay_them(np.array([0, 0, goc])).T + that.mean(axis=0)


def sai_so(tinh, that):
    """Sai số cả đường đi, tính bằng mét: căn bậc hai của trung bình bình phương độ lệch."""
    return np.sqrt(((khop_dap_an(tinh, that) - that) ** 2).sum(axis=1).mean())


def main():
    may = GhepCameraImu(*doc_imu(FILE_IMU))
    gio_that, that = doc_that(FILE_THAT)
    gio_hinh = iter(sorted(int(f.stem) for f in THU_MUC_HINH.glob("*.png")))
    theo_doi = TheoDoiDiem()
    duong, duong_that = [], []
    goc = that[:, :2].min(axis=0) - 0.5
    met = (that[:, :2].max(axis=0) + 0.5 - goc).max()

    def xu_ly(hinh):
        gio = next(gio_hinh)
        bat_dau = time.perf_counter()
        so_hieu, diem = theo_doi.them_hinh(hinh)
        da_chay = may.them_hinh(gio, so_hieu.tolist(), diem)
        ms = (time.perf_counter() - bat_dau) * 1000

        hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
        for x, y in diem:
            cv2.circle(hinh_mau, (round(x), round(y)), 3, XANH_LA, 1)
        if da_chay and gio_that[0] <= gio <= gio_that[-1]:
            duong.append(may.loc.vi_tri)
            duong_that.append(that[gan_nhat(gio_that, gio), :3])
        if len(duong) < 2:
            return np.hstack([hinh_mau, np.full((hinh.shape[0],) * 2 + (3,), 255, np.uint8)]), "dung yen de tim huong", ms
        tinh, dung = np.array(duong), np.array(duong_that)
        phong = ve_phong(hinh.shape[0], dung[:, :2], khop_dap_an(tinh, dung)[:, :2], goc, met, "camera + IMU")
        return np.hstack([hinh_mau, phong]), f"sai so ca duong di {sai_so(tinh, dung) * 100:.0f} cm", ms

    chay_video("Ghep camera voi IMU - nhan q de thoat", xu_ly)
    if len(duong) >= 2:
        tinh, dung = np.array(duong), np.array(duong_that)
        print(f"Di {np.linalg.norm(np.diff(dung, axis=0), axis=1).sum():.1f} m, sai so ca duong di {sai_so(tinh, dung) * 100:.1f} cm")


if __name__ == "__main__":
    main()
