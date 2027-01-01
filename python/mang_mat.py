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
    """Đầu vào: nhiều ảnh mặt 3 x 112 x 112. Đầu ra: mỗi ảnh một dãy 128 số."""

    def __init__(self, cuoi_32bit=False):
        super().__init__()
        self.cuoi_32bit = cuoi_32bit   # tính 4 lớp cuối bằng số 32 bit, để số lớn không bị tràn
        cac_khoi = [lop_conv(3, 64, 3, 2, 1), lop_conv(64, 64, 3, 1, 1, nhom=64)]

        # Mỗi dòng: nở mấy lần, số kênh ra, lặp mấy khối, bước của khối đầu tiên.
        vao = 64
        for no, ra, lap, buoc in [(2, 64, 5, 2), (4, 128, 1, 2), (2, 128, 6, 1),
                                  (4, 128, 1, 2), (2, 128, 2, 1)]:
            for i in range(lap):
                cac_khoi.append(KhoiNoTat(vao, ra, buoc if i == 0 else 1, no))
                vao = ra

        cac_khoi += [
            lop_conv(128, 512, 1),
            # Lúc này ảnh chỉ còn 7 x 7. Lớp này gộp cả 49 ô thành 1, mỗi ô một mức quan trọng
            # riêng, vì giữa mặt đáng xem hơn góc ảnh.
            lop_conv(512, 512, 7, nhom=512, kich_hoat=False),
            lop_conv(512, 128, 1, kich_hoat=False),
            nn.Flatten(),      # đổi bảng 128 x 1 x 1 thành dãy 128 số
        ]
        self.chuoi = nn.Sequential(*cac_khoi)

    def forward(self, x):
        if not self.cuoi_32bit:
            return self.chuoi(x)
        x = self.chuoi[:-4](x)
        with torch.autocast(x.device.type, enabled=False):   # tắt số 16 bit từ đây
            return self.chuoi[-4:](x.float())


class ArcFace(nn.Module):
    """Chấm điểm lúc train. Train xong thì bỏ phần này, robot chỉ cần MobileFaceNet.

    Mỗi người trong bộ train có một mũi tên đại diện. Ảnh của ai thì mũi tên của ảnh phải
    chỉ gần về mũi tên của người đó. ArcFace cố tình làm khó: cộng thêm một góc "phạt" cho
    người đúng, nên mạng phải kéo ảnh cùng người lại thật sát nhau.
    """

    def __init__(self, so_nguoi, goc_phat=0.5, phong_to=64.0, phat_co_dinh=False):
        super().__init__()
        self.phat_co_dinh = phat_co_dinh
        self.dai_dien = nn.Parameter(torch.empty(so_nguoi, 128))  # Parameter: số sẽ được học
        nn.init.xavier_uniform_(self.dai_dien)                    # bắt đầu bằng số ngẫu nhiên
        self.goc_phat, self.phong_to = goc_phat, phong_to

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

        if self.phat_co_dinh:
            # Số vẫn y như trên, nhưng lúc tính hướng sửa thì coi phần phạt là số cố định (detach).
            # Code gốc của nhóm ArcFace làm vậy. Không có dòng này thì khi các mặt đã hơi giống nhau,
            # loss lại khuyến khích mọi mặt giống nhau thêm, và mạng bị "sập".
            co_phat = cos_dung + (co_phat - cos_dung).detach()

        # Thay điểm của người đúng bằng điểm đã bị phạt, rồi phóng to cho chênh lệch rõ hơn.
        diem = cos.scatter(1, nguoi[:, None], co_phat) * self.phong_to
        return F.cross_entropy(diem, nguoi)   # loss: càng nhỏ là càng đoán đúng người
