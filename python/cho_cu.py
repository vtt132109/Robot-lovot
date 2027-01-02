# BƯỚC N6: nhận lại chỗ cũ, để kéo vị trí về khi đi lâu bị lệch.
#
# Việc 12 (ghep.py) cộng dồn từng đoạn đường nên càng đi càng lệch một chút. Nhưng nếu robot quay lại
# chỗ đã từng thấy thì có thể so với hình cũ, và biết mình đã lệch bao nhiêu.
#
#   1. Cứ đi được một đoạn thì nhớ một hình, gọi là "mốc": các điểm ORB và mô tả của chúng (việc 6).
#   2. So với mốc ngay trước để tính từng điểm nằm ở đâu trong phòng.
#   3. Mỗi mốc mới thì tìm mốc cũ (cách đây hơn 10 giây) có nhiều mô tả giống nhất.
#   4. Dựa vào chỗ của các điểm ở mốc cũ, tính ngược lại xem bây giờ mình đang đứng đâu. Điểm ghép sai
#      thì bỏ bằng RANSAC. Ít điểm khớp quá thì coi như không nhận ra.
#   5. Nhận ra thì kéo vị trí về phía chỗ vừa tính.
#   6. Nếu chỗ vừa tính cách xa chỗ mình đang tưởng thì chưa tin ngay, vì có thể là hai cánh cửa giống nhau.
#      Đợi tới khi nhận ra thêm một thứ khác, cách thứ đầu ít nhất 1 m, mà cũng chỉ về đúng chỗ đó.
#
# Các mốc lưu được ra file (hàm luu, doc). Bật máy lại thì robot chưa biết mình đứng đâu, nên tự lấy chỗ đang
# đứng làm gốc mới. Khi nhận ra chỗ cũ theo cách 6 thì kéo hết một lần, từ đó lại tính theo bản đồ cũ.
#
# Phần ghép camera + IMU không bị sửa gì. Chỉ cộng thêm một phép xoay và dời lên kết quả của nó.
# Chỉ xoay quanh trục đứng, vì hướng nghiêng đã có trọng lực giữ, không bị lệch dần.
#
# Chạy:  .venv\Scripts\python.exe python\cho_cu.py
# Thử bài khác thì thêm tên bài:  python\cho_cu.py V1_02_medium
# Thêm chữ nho thì đọc các mốc lần trước trong data/cho-da-nho.bin (nếu có), chạy xong thì lưu lại:
#   python\cho_cu.py V1_01_easy nho      rồi      python\cho_cu.py V1_02_medium nho
# Muốn quên hết thì xóa file đó. Chỉ dùng chung một file cho các bài quay trong cùng một phòng.
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import os     # bảo máy ghi hẳn xuống ổ đĩa
import sys    # đọc các chữ gõ thêm sau tên file
import time   # đo thời gian

import cv2          # OpenCV, ở đây dùng để tìm điểm ORB và vẽ
import numpy as np  # tính toán trên cả bảng số cùng lúc

from doc_imu import FILE_IMU, doc_imu
from ghep import CHO_CAM, XOAY_CAM, GhepCameraImu, TheoDoiDiem, khop_dap_an, sai_so, tinh_cho
from loai_sai import TIEU_CU, sua_meo
from so_diem import dem_bit_khac, so_diem
from tim_diem import THU_MUC_DU_AN, THU_MUC_HINH, chay_video, tao_bo_tim_diem, tim_diem
from tim_mat import XANH_LA
from vi_tri_imu import FILE_THAT, doc_that, gan_nhat, ve_phong, xoay_them


DI_XA = 0.3           # đi được 0,3 m thì nhớ một mốc
XOAY_NHIEU = 15       # hoặc xoay được 15 độ
CACH_LAU = 10         # mốc cũ phải cách đây ít nhất 10 giây, gần hơn thì chưa kịp lệch
SO_DIEM_TIM = 150     # lúc tìm mốc giống nhất chỉ dùng 150 điểm rõ nhất cho nhanh
SO_UNG_VIEN_MOC = 3   # kiểm tra kỹ 3 mốc giống nhất
SO_LAN_THU = 200      # RANSAC thử 200 lần, mỗi lần 3 điểm
LECH_TOI_DA = 4.0     # điểm phải khớp trong 4 điểm ảnh
IT_DIEM_NHAT = 30     # phải có ít nhất 30 điểm cùng khớp thì mới tin là chỗ cũ
DU_TIN = 60           # 60 điểm khớp thì kéo về một nửa quãng lệch. Ít điểm hơn thì kéo nhẹ hơn
GAN_NHAU = 0.5        # hai chỗ đứng cách nhau dưới 0,5 m
GAN_GOC = 10          # và lệch hướng dưới 10 độ thì coi là một
CACH_NHAU = 1.0       # hai thứ nhận ra phải cách nhau 1 m mới tính là hai thứ. Một cánh cửa thì nhỏ hơn mức này

FILE_NHO = THU_MUC_DU_AN / "data" / "cho-da-nho.bin"   # các mốc đã lưu. Thư mục data không lên GitHub


def xoay_z(goc):
    """Bảng xoay quanh trục đứng."""
    return xoay_them(np.array([0, 0, goc]))


def la_mot_cho(cho_1, cho_2, lech_goc):
    """Hai chỗ đứng có gần như trùng nhau không? So cos để góc 359 độ cũng được coi là gần 0 độ."""
    return np.linalg.norm(cho_1 - cho_2) < GAN_NHAU and np.cos(lech_goc) > np.cos(np.radians(GAN_GOC))


def khop_diem(tia_cam, diem, huong_cam, goc, cho):
    """Thử nhiều cách đứng cùng lúc: cách nào thì thấy điểm nào khớp với chỗ thấy thật?

    goc, cho: mỗi cách một góc xoay và một chỗ đứng. Trả về bảng đúng/sai, mỗi cách một hàng.
    """
    c, s, o = np.cos(goc), np.sin(goc), np.zeros_like(goc)
    xoay = np.stack([c, -s, o, s, c, o, o, o, o + 1], -1).reshape(-1, 3, 3)   # mỗi góc một bảng xoay quanh trục đứng
    p = (diem @ xoay - cho[:, None]) @ huong_cam       # điểm nằm ở đâu theo cách nhìn của camera
    xa = np.maximum(p[:, :, 2], 1e-6)                  # khoảng cách ra phía trước, tránh chia cho 0
    lech = np.linalg.norm(p[:, :, :2] / xa[:, :, None] - tia_cam[:, :2], axis=2) * TIEU_CU
    return (lech < LECH_TOI_DA) & (p[:, :, 2] > 0.1)   # và điểm phải nằm trước camera


def giai(tia, diem):
    """Tìm góc xoay quanh trục đứng và chỗ đứng của camera, từ các tia nhìn và chỗ của các điểm.

    Nhận nhiều bài cùng lúc: tia và diem có cỡ (số bài, số điểm, 3). Tia đo theo hướng mình đang tưởng.
    """
    # Xoay cả căn phòng ngược lại góc đó thì từ camera tới điểm phải đúng dọc theo tia:
    #     tia x (phòng đã xoay - chỗ đứng) = 0, với x là tích có hướng.
    # Ẩn số: cos và sin của góc, và 3 số của chỗ đứng. Coi cos với sin là hai ẩn riêng thì đây là
    # phương trình bậc nhất, giải một phát là xong.
    x, y, z = np.moveaxis(tia, -1, 0)             # moveaxis: tách cột cuối ra thành 3 bảng
    X, Y, Z = np.moveaxis(diem, -1, 0)
    o = np.zeros_like(x)
    # Mỗi điểm cho 3 phương trình, viết thành 3 hàng.
    A = np.stack([np.stack([-z * Y, z * X, o, z, -y], -1),
                  np.stack([z * X, z * Y, -z, o, x], -1),
                  np.stack([x * Y - y * X, -x * X - y * Y, y, -x, o], -1)], -2)
    b = np.stack([-y * Z, x * Z, o], -1)
    A, b = A.reshape(len(tia), -1, 5), b.reshape(len(tia), -1, 1)
    At = A.transpose(0, 2, 1)
    # Cộng thêm một chút xíu để bài nào thiếu dữ kiện cũng không báo lỗi chia cho 0.
    n = np.linalg.solve(At @ A + 1e-9 * np.eye(5), At @ b)[:, :, 0]
    return np.arctan2(n[:, 1], n[:, 0]), n[:, 2:]   # chỗ đứng này còn tính theo phòng đã xoay


def tinh_cho_dung(tia_cam, diem, huong_cam, ngau_nhien):
    """Bước 4. tia_cam: N hướng nhìn (x, y, 1). diem: N chỗ trong phòng. huong_cam: hướng đang tưởng.

    Trả về (góc phải xoay thêm, chỗ đứng của camera, N giá trị khớp hay không), hoặc None.
    """
    n = len(diem)
    if n < IT_DIEM_NHAT:
        return None
    giua = diem.mean(axis=0)                      # dời gốc về giữa các điểm cho số nhỏ, tính chính xác hơn
    diem = diem - giua
    tia = tia_cam @ huong_cam.T
    chon = np.argsort(ngau_nhien.random((SO_LAN_THU, n)), axis=1)[:, :3]   # mỗi lần bốc 3 điểm khác nhau
    khop = khop_diem(tia_cam, diem, huong_cam, *giai(tia[chon], diem[chon]))
    khop = khop[khop.sum(axis=1).argmax()]        # lấy cách có nhiều điểm khớp nhất
    for _ in range(3):                            # giải lại bằng mọi điểm khớp, vài lần cho chắc
        if khop.sum() < IT_DIEM_NHAT:
            return None
        goc, cho = giai(tia[khop][None], diem[khop][None])
        khop = khop_diem(tia_cam, diem, huong_cam, goc, cho)[0]
    if khop.sum() < IT_DIEM_NHAT:
        return None
    return goc[0], xoay_z(goc[0]) @ cho[0] + giua, khop   # xoay lại để ra chỗ đứng trong phòng thật


class NhanLaiChoCu:
    """Nhận hình và vị trí của việc 12, trả về vị trí đã kéo về."""

    def __init__(self):
        self.goc, self.doi = 0.0, np.zeros(3)     # phép xoay và dời đang cộng thêm
        self.moc = []                             # các mốc đã nhớ
        self.bo_tim_diem = tao_bo_tim_diem()
        self.ngau_nhien = np.random.default_rng(0)
        self.nhan_ra = []                         # mỗi lần nhận ra và tin: (số mốc này, số mốc cũ, số điểm khớp)
        self.so_cu = 0                            # mấy mốc đầu là đọc từ file, của lần bật máy trước
        self.lac = False                          # True: vừa bật máy lại, chưa biết mình đứng đâu trong bản đồ cũ
        self.nghi = None                          # chỗ đang ngờ: (phép xoay, phép dời, giữa các điểm đã khớp)

    def sua(self, huong, vi_tri):
        """Cộng thêm phép xoay và dời hiện tại."""
        R = xoay_z(self.goc)
        return R @ huong, R @ vi_tri + self.doi

    def them_hinh(self, gio, hinh, huong, vi_tri):
        """Trả về hướng và vị trí đã sửa. gio tính bằng nano giây."""
        h, v = self.sua(huong, vi_tri)
        if len(self.moc) > self.so_cu:            # từ lúc bật máy đã nhớ mốc nào chưa?
            cu = self.moc[-1]
            xoay = np.degrees(np.arccos(np.clip((np.trace(cu["huong"].T @ h) - 1) / 2, -1, 1)))
            if np.linalg.norm(v - cu["vi_tri"]) < DI_XA and xoay < XOAY_NHIEU:
                return h, v                       # chưa đi được bao nhiêu thì chưa cần nhớ

        diem, mo_ta = tim_diem(self.bo_tim_diem, hinh)
        if mo_ta is None:                         # hình tối đen hoặc trắng trơn
            return h, v
        nay = {"gio": gio, "mo_ta": mo_ta, "tia": sua_meo(np.array([d.pt for d in diem]))}
        cu = self.tim_moc_cu(nay, h)
        if cu is not None:
            so, goc, cho_cam, khop, giua = cu
            # cho_cam là chỗ của camera. Trừ đi đoạn lệch giữa camera và IMU thì ra chỗ của IMU.
            that = cho_cam - xoay_z(goc) @ h @ CHO_CAM
            keo = self.keo_may_phan(so, goc, that, v, vi_tri, khop.sum(), giua)
            if keo > 0:
                R = xoay_z(keo * goc)
                # Xoay quanh chính chỗ mình đang đứng, rồi dời một phần (hoặc hết) về chỗ vừa tính.
                doi = v + keo * (that - v) - R @ v
                self.goc += keo * goc
                self.doi = R @ self.doi + doi     # @ là nhân bảng số
                if self.lac and so < self.so_cu:  # vừa tìm lại được mình trong bản đồ cũ
                    # Các mốc nhớ từ lúc bật máy đang tính theo gốc mới. Đổi hết sang bản đồ cũ.
                    for m in self.moc[self.so_cu:]:
                        m["huong"], m["vi_tri"] = R @ m["huong"], R @ m["vi_tri"] + doi
                        m["diem"] = m["diem"] @ R.T + doi   # mỗi điểm là một hàng nên nhân với bảng lật (.T)
                    self.lac = False
                self.nhan_ra.append((len(self.moc), so, int(khop.sum()), goc, that))
                h, v = self.sua(huong, vi_tri)
        nay["huong"], nay["vi_tri"] = h, v
        nay["diem"] = np.full((len(diem), 3), np.nan)   # nan: chưa biết điểm nằm ở đâu
        if len(self.moc) > self.so_cu:            # mốc đọc từ file không liền với mốc này nên không ghép
            self.dat_diem(self.moc[-1], nay)
        self.moc.append(nay)
        return h, v

    def keo_may_phan(self, so, goc, that, v, vi_tri, so_khop, giua):
        """Bước 6. Nên kéo về mấy phần quãng lệch? 0 là chưa tin, 1 là kéo hết.

        v: chỗ mình đang tưởng. that: chỗ vừa tính. vi_tri: chỗ của việc 12, chưa sửa.
        """
        lac = self.lac and so < self.so_cu        # đang lạc thì chỗ đang tưởng không dùng để so được
        if not lac and la_mot_cho(that, v, goc):
            if not self.lac:
                self.nghi = None                  # vẫn thấy đúng chỗ mình tưởng, vậy lần ngờ trước là nhầm
            return so_khop / (so_khop + DU_TIN)   # không kéo hết, vì phép đo này cũng có sai số
        if self.nghi is not None:
            goc_nghi, doi_nghi, giua_nghi = self.nghi
            # Nếu lần ngờ trước đúng thì bây giờ mình phải đứng ở đâu? Có trùng với chỗ vừa tính không?
            if la_mot_cho(xoay_z(goc_nghi) @ vi_tri + doi_nghi, that, self.goc + goc - goc_nghi):
                if np.linalg.norm(giua - giua_nghi) < CACH_NHAU:
                    return 0                      # vẫn là thứ lúc nãy, nhìn thêm bao nhiêu lần cũng không chắc hơn
                self.nghi = None
                return 1
        # Nhớ lại để chờ xác nhận. Phép xoay và dời này đổi thẳng từ việc 12 sang bản đồ.
        self.nghi = self.goc + goc, that - xoay_z(self.goc + goc) @ vi_tri, giua
        return 0

    def dat_diem(self, truoc, nay):
        """Bước 2: điểm nào thấy ở cả hai mốc liền nhau thì tính được chỗ của nó trong phòng."""
        huong, vi_tri = np.array([truoc["huong"], nay["huong"]]), np.array([truoc["vi_tri"], nay["vi_tri"]])
        for i, j in so_diem(truoc["mo_ta"], nay["mo_ta"]):
            # tinh_cho của việc 12 tự bỏ điểm ghép sai, vì hai tia nhìn sẽ không cắt nhau.
            cho = tinh_cho(huong, vi_tri, np.array([truoc["tia"][i, :2], nay["tia"][j, :2]]))
            if cho is not None:
                truoc["diem"][i] = nay["diem"][j] = cho

    def tim_moc_cu(self, nay, huong):
        """Bước 3 và 4. Trả về (số thứ tự mốc cũ, góc, chỗ đứng, điểm khớp, giữa các điểm khớp).

        Không nhận ra thì trả về None.
        """
        phieu = []
        # [:-1]: trừ mốc gần nhất. Đứng yên lâu thì nó cũng cũ hơn 10 giây, nhưng dat_diem còn cần đủ điểm của nó.
        for so, m in enumerate(self.moc[:-1]):
            if nay["gio"] - m["gio"] < CACH_LAU * 1e9:
                break                             # từ đây trở đi toàn mốc mới
            if "co_cho" not in m:                 # mốc đã xong: chỉ giữ những điểm biết chỗ
                m["co_cho"] = ~np.isnan(m["diem"][:, 0])
                m["mo_ta"], m["diem"] = m["mo_ta"][m["co_cho"]], m["diem"][m["co_cho"]]
            if len(m["diem"]) >= IT_DIEM_NHAT:
                # Bao nhiêu điểm của hình này tìm được điểm giống nó ở mốc cũ?
                giong = dem_bit_khac(nay["mo_ta"][:SO_DIEM_TIM], m["mo_ta"]).min(axis=1) <= 50
                phieu.append((giong.sum(), so))
        tot = None
        for _, so in sorted(phieu, reverse=True)[:SO_UNG_VIEN_MOC]:
            m = self.moc[so]
            cap = so_diem(m["mo_ta"], nay["mo_ta"])
            kq = tinh_cho_dung(nay["tia"][cap[:, 1]], m["diem"][cap[:, 0]], huong @ XOAY_CAM, self.ngau_nhien)
            if kq is not None and (tot is None or kq[2].sum() > tot[3].sum()):
                # dấu * là bung các phần tử trong kq ra
                tot = (so, *kq, m["diem"][cap[kq[2], 0]].mean(axis=0))
        return tot

    def luu(self, file):
        """Ghi các mốc ra file để lần sau bật máy vẫn dùng. Trả về False nếu không ghi.

        File: số mốc, rồi từng mốc: số điểm n, n mô tả (32 byte), n chỗ trong phòng (3 số thực 64 bit).
        Số mốc và số điểm là số nguyên 32 bit. c/cho_cu.c đọc và ghi đúng kiểu này.
        """
        if self.lac:                              # mốc mới và mốc cũ đang khác gốc, trộn vào là hỏng bản đồ
            return False
        phan = []
        for m in self.moc:
            biet = ~np.isnan(m["diem"][:, 0])     # chỉ giữ những điểm biết chỗ. Dấu ~ là "không phải"
            if biet.sum() >= IT_DIEM_NHAT:        # ít điểm quá thì không bao giờ nhận ra được, khỏi lưu
                phan.append(np.int32(biet.sum()).tobytes() + m["mo_ta"][biet].tobytes() + m["diem"][biet].tobytes())
        # Ghi ra file tạm rồi mới đổi tên. Mất điện giữa chừng thì file cũ vẫn còn nguyên.
        tam = file.with_suffix(".tam")
        with open(tam, "wb") as f:                # wb: ghi từng byte
            f.write(np.int32(len(phan)).tobytes() + b"".join(phan))   # join: nối các đoạn byte lại
            f.flush()
            os.fsync(f.fileno())                  # đợi tới khi dữ liệu nằm hẳn trong ổ đĩa hoặc thẻ nhớ
        tam.replace(file)
        return True

    def doc(self, file):
        """Đọc các mốc đã lưu. Gọi một lần, lúc mới bật máy."""
        moc = []
        with open(file, "rb") as f:               # rb: đọc từng byte. with: xong thì tự đóng file
            for _ in range(np.fromfile(f, np.int32, 1)[0]):
                n = np.fromfile(f, np.int32, 1)[0]
                # File bị cụt thì thiếu số, reshape sẽ báo lỗi chứ không dùng nhầm.
                mo_ta = np.fromfile(f, np.uint8, 32 * n).reshape(n, 32)
                diem = np.fromfile(f, np.float64, 3 * n).reshape(n, 3)
                # inf là vô cùng: mốc này cũ lắm rồi, không phải đợi 10 giây. Đồng hồ hai lần bật máy cũng khác nhau.
                moc.append({"gio": -np.inf, "mo_ta": mo_ta, "diem": diem, "co_cho": True})
        self.moc, self.so_cu, self.lac = moc, len(moc), len(moc) > 0


def main():
    theo_doi, may, nho = TheoDoiDiem(), GhepCameraImu(*doc_imu(FILE_IMU)), NhanLaiChoCu()
    dung_file = "nho" in sys.argv[2:]             # có gõ thêm chữ nho không?
    if dung_file and FILE_NHO.exists():
        nho.doc(FILE_NHO)
    gio_that, that = doc_that(FILE_THAT)
    gio_hinh = iter(sorted(int(f.stem) for f in THU_MUC_HINH.glob("*.png")))
    chua_sua, da_sua, duong_that = [], [], []
    goc = that[:, :2].min(axis=0) - 0.5
    met = (that[:, :2].max(axis=0) + 0.5 - goc).max()

    def xu_ly(hinh):
        gio = next(gio_hinh)
        bat_dau = time.perf_counter()
        so_hieu, diem = theo_doi.them_hinh(hinh)
        da_chay = may.them_hinh(gio, so_hieu.tolist(), diem)
        if da_chay:
            dang_lac = nho.lac
            _, vi_tri = nho.them_hinh(gio, hinh, may.loc.huong, may.loc.vi_tri)
            if dang_lac and not nho.lac:          # vừa đổi sang bản đồ cũ thì vẽ và chấm lại từ đây
                for day in (chua_sua, da_sua, duong_that):
                    day.clear()
            if gio_that[0] <= gio <= gio_that[-1]:
                chua_sua.append(may.loc.vi_tri)
                da_sua.append(vi_tri)
                duong_that.append(that[gan_nhat(gio_that, gio), :3])
        ms = (time.perf_counter() - bat_dau) * 1000

        hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
        for x, y in diem:
            cv2.circle(hinh_mau, (round(x), round(y)), 3, XANH_LA, 1)
        if len(da_sua) < 2:
            return np.hstack([hinh_mau, np.full((hinh.shape[0],) * 2 + (3,), 255, np.uint8)]), "dung yen de tim huong", ms
        tinh, dung = np.array(da_sua), np.array(duong_that)
        phong = ve_phong(hinh.shape[0], dung[:, :2], khop_dap_an(tinh, dung)[:, :2], goc, met, "da keo ve")
        chu = "chua biet dang o dau, " if nho.lac else ""
        return np.hstack([hinh_mau, phong]), f"{chu}{len(nho.moc)} moc, nhan ra cho cu {len(nho.nhan_ra)} lan", ms

    chay_video("Nhan lai cho cu - nhan q de thoat", xu_ly)
    if len(da_sua) >= 2:
        dung = np.array(duong_that)
        print(f"Nho {len(nho.moc)} moc, nhan ra cho cu {len(nho.nhan_ra)} lan")
        print(f"Sai so ca duong di: {sai_so(np.array(chua_sua), dung) * 100:.1f} cm, "
              f"keo ve roi {sai_so(np.array(da_sua), dung) * 100:.1f} cm")
    if dung_file:
        print(f"Da luu vao {FILE_NHO}" if nho.luu(FILE_NHO) else "Chua tim ra cho cu nao nen khong luu, file cu giu nguyen")


if __name__ == "__main__":
    main()
