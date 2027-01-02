# MẠNG NHẬN MẶT tự viết: MobileFaceNet (đổi mặt thành 128 số) và ArcFace (cách chấm điểm lúc train).
#
# File này chỉ chứa định nghĩa, không chạy một mình. File train_mat.py sẽ dùng tới.
#
# Mạng nhận ảnh mặt 112 x 112, đi qua nhiều lớp, mỗi lớp làm ảnh nhỏ dần nhưng
# số "kênh" (số đặc điểm được nhìn) nhiều lên. Cuối cùng còn đúng 128 con số.
#   Bài báo MobileFaceNet: https://arxiv.org/abs/1804.07573 (bảng 1)
#   Bài báo ArcFace:       https://arxiv.org/abs/1801.07698

import math

import torch                          # PyTorch: thư viện để train mạng
from torch import nn                  # nn: các loại lớp mạng có sẵn
from torch.nn import functional as F  # F: các phép tính không cần học


def lop_conv(vao, ra, co, buoc=1, le=0, nhom=1, kich_hoat=True):
    """Một lớp tích chập: lia một ô vuông nhỏ (co x co) khắp ảnh để tìm đặc điểm.

    vao, ra: số kênh đi vào và đi ra. buoc=2 thì ảnh nhỏ đi một nửa.
    nhom = số kênh: mỗi kênh tính riêng, nhờ vậy ít phép tính hơn rất nhiều.
    """
    cac_lop = [
        nn.Conv2d(vao, ra, co, buoc, le, groups=nhom, bias=False),
        nn.BatchNorm2d(ra),  # giữ các con số ở mức vừa phải, train mới ổn định
    ]
    if kich_hoat:
        # ReLU: số âm thành 0. Bài báo dùng PReLU, ở đây chọn ReLU vì dễ đưa lên phần cứng,
        # đổi lại kém một chút (LFW 99,15% so với 99,28%).
        cac_lop.append(nn.ReLU(inplace=True))
    return nn.Sequential(*cac_lop)    # Sequential: nối các lớp thành một chuỗi


class KhoiNoTat(nn.Module):
    """Khối cơ bản của mạng: mở rộng số kênh, nhìn từng kênh, rồi thu gọn lại."""

    def __init__(self, vao, ra, buoc, no):
        super().__init__()     # bắt buộc phải có khi tự viết một lớp mạng
        giua = vao * no        # "no" là nở ra gấp mấy lần
        self.chuoi = nn.Sequential(
            lop_conv(vao, giua, 1),
            lop_conv(giua, giua, 3, buoc, 1, nhom=giua),
            lop_conv(giua, ra, 1, kich_hoat=False),
        )
        # Đầu vào và đầu ra cùng cỡ thì cộng thẳng đầu vào vào kết quả (đường tắt).
        # Nhờ đường tắt, mạng nhiều lớp vẫn học được.
        self.co_duong_tat = buoc == 1 and vao == ra

    def forward(self, x):      # forward: dữ liệu đi qua khối này như thế nào
        return x + self.chuoi(x) if self.co_duong_tat else self.chuoi(x)


class MobileFaceNet(nn.Module):
    """Đầu vào: nhiều ảnh mặt 3 x 112 x 112. Đầu ra: mỗi ảnh một dãy 128 số.

    rong: nhân số kênh ở thân mạng lên mấy lần. 1.0 là đúng bài báo; 1.5 thì nhìn được nhiều
    đặc điểm hơn, đổi lại nặng hơn khoảng 2 lần. Các lớp cuối giữ nguyên 512 kênh, vì lớp 7 x 7
    chỉ vừa DPU B4096 tới 640 kênh.
    """

    def __init__(self, rong=1.0):
        super().__init__()
        a, b = int(64 * rong), int(128 * rong)     # số kênh ở nửa đầu và nửa sau của thân mạng
        cac_khoi = [lop_conv(3, a, 3, 2, 1), lop_conv(a, a, 3, 1, 1, nhom=a)]

        # Mỗi dòng: nở mấy lần, số kênh ra, lặp mấy khối, bước của khối đầu tiên.
        vao = a
        for no, ra, lap, buoc in [(2, a, 5, 2), (4, b, 1, 2), (2, b, 6, 1),
                                  (4, b, 1, 2), (2, b, 2, 1)]:
            for i in range(lap):
                cac_khoi.append(KhoiNoTat(vao, ra, buoc if i == 0 else 1, no))
                vao = ra

        cac_khoi += [
            lop_conv(b, 512, 1),
            # Lúc này ảnh chỉ còn 7 x 7. Lớp này gộp cả 49 ô thành 1, mỗi ô một mức quan trọng
            # riêng, vì giữa mặt đáng xem hơn góc ảnh.
            lop_conv(512, 512, 7, nhom=512, kich_hoat=False),
            lop_conv(512, 128, 1, kich_hoat=False),
            nn.Flatten(),      # đổi bảng 128 x 1 x 1 thành dãy 128 số
        ]
        self.chuoi = nn.Sequential(*cac_khoi)

    def forward(self, x):
        return self.chuoi(x)


def dung_mang(cac_so):
    """Dựng lại mạng từ các con số đã lưu (phần "mang" trong diem-luu.pt), tự biết mạng rộng mấy lần."""
    # Lớp đầu tiên của mạng thường có 64 kênh, mạng rộng 1,5 lần có 96 kênh. shape[0] là số kênh.
    mang = MobileFaceNet(cac_so["chuoi.0.0.weight"].shape[0] / 64)
    mang.load_state_dict(cac_so)
    return mang.eval()     # chế độ dùng thật, không phải chế độ học


class ArcFace(nn.Module):
    """Chấm điểm lúc train. Train xong thì bỏ phần này, robot chỉ cần MobileFaceNet.

    Mỗi người trong bộ train có một mũi tên đại diện. Ảnh của ai thì mũi tên của ảnh phải
    chỉ gần về mũi tên của người đó. ArcFace cố tình làm khó: cộng thêm một góc "phạt" cho
    người đúng, nên mạng phải kéo ảnh cùng người lại thật sát nhau.
    """

    def __init__(self, so_nguoi, goc_phat=0.5, phong_to=32.0):
        super().__init__()
        self.dai_dien = nn.Parameter(torch.empty(so_nguoi, 128))  # Parameter: số sẽ được học
        nn.init.xavier_uniform_(self.dai_dien)                    # bắt đầu bằng số ngẫu nhiên
        # Bài báo phóng to 64 lần. Trên VFace10K, 64 làm mạng bị "sập" (mặt ai cũng ra gần cùng một dãy số),
        # 32 thì train đủ 40 vòng không sao.
        self.goc_phat, self.phong_to = goc_phat, phong_to

    @torch.no_grad()               # đặt thẳng giá trị mới, không phải bước học
    def keo_ve_thay(self, day_so, thay, nguoi):
        """Học theo thầy: dời mũi tên đại diện về phía dãy số của một mạng giỏi hơn (thầy).

        Cách AdaDistill, công thức 6 và 8: https://arxiv.org/abs/2407.01332
        Lúc đầu mạng còn kém thì giu gần 0: mũi tên là dãy số của thầy cho chính ảnh đó, dễ học theo.
        Về sau giu gần 1: mũi tên là trung bình dãy số của thầy trên mọi ảnh của người đó.
        """
        thay, cu = F.normalize(thay), F.normalize(self.dai_dien[nguoi])   # mũi tên cũ của từng ảnh trong lô
        giong_thay = (F.normalize(day_so) * thay).sum(1)     # trò giống thầy bao nhiêu (cos)
        # clamp(0, 1): dưới 0 thành 0, trên 1 thành 1. [:, None] đổi dãy n số thành bảng n x 1 để nhân theo hàng.
        giu = (giong_thay * (cu * thay).sum(1)).clamp(0, 1)[:, None]
        # Một người có 2 ảnh trong cùng lô thì chỉ một ảnh được tính, lô sau sẽ bù.
        self.dai_dien[nguoi] = giu * cu + (1 - giu) * thay

    def forward(self, day_so, nguoi):
        # normalize đưa mọi mũi tên về độ dài 1. Nhân hai bảng ra cos của góc giữa chúng.
        cos = F.linear(F.normalize(day_so), F.normalize(self.dai_dien))
        cos_dung = cos.gather(1, nguoi[:, None])           # cos với đúng người đó
        sin_dung = (1 - cos_dung ** 2).clamp(min=1e-7).sqrt()

        # Công thức lượng giác: cos(a + m) = cos a . cos m - sin a . sin m
        m = self.goc_phat
        co_phat = cos_dung * math.cos(m) - sin_dung * math.sin(m)
        # Góc đã quá lớn thì cộng thêm sẽ vòng ngược lại, nên trừ thẳng một số cố định.
        co_phat = torch.where(cos_dung > -math.cos(m), co_phat, cos_dung - m * math.sin(m))

        # Thay điểm của người đúng bằng điểm đã bị phạt, rồi phóng to cho chênh lệch rõ hơn.
        diem = cos.scatter(1, nguoi[:, None], co_phat) * self.phong_to
        return F.cross_entropy(diem, nguoi)   # loss: càng nhỏ là càng đoán đúng người
