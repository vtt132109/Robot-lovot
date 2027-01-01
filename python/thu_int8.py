# Thử mạng tự train ở dạng số nguyên 8 bit (INT8), ngay trên laptop.
#
# Lúc train, mạng dùng số thực 32 bit. Phần tăng tốc trên KV260 (DPU) chỉ tính số nguyên 8 bit,
# tức là mỗi số chỉ có 256 mức, nên phải làm tròn và sẽ kém đi một chút. File này đo kém bao nhiêu.
#
# Cách làm tròn: nhân với một luỹ thừa của 2 (2, 4, 8, ...), làm tròn, giữ trong khoảng -128 tới 127.
# DPU chọn luỹ thừa của 2 vì mạch nhân với nó chỉ cần dịch bit. Mỗi lớp được chọn một mức riêng.
#
# Đổi thẳng thì mạng hỏng hẳn, vì cả lớp dùng chung một mức mà có kênh số rất lớn, kênh số rất nhỏ:
# làm tròn xong thì kênh nhỏ thành 0 hết. Hai cách sửa, không phải train lại:
#   1. Cân bằng kênh: kênh nào nhỏ thì nhân lên, lớp sau chia lại đúng bấy nhiêu. Kết quả không đổi.
#   2. Bù trung bình: làm tròn xong mà trung bình một kênh bị lệch thì cộng bù vào.
# Cả hai lấy từ bài "Data-Free Quantization" (Nagel và cộng sự, 2019).
#
# Đây là bản giả lập: vẫn tính bằng số thực, nhưng làm tròn như số 8 bit. Chưa chạy trên DPU thật.
#
# Chạy:  .venv\Scripts\python.exe python\thu_int8.py data\train\vface10k-40\diem-luu.pt

import copy
import sys

import torch
from torch import nn
from torch.nn.utils.fusion import fuse_conv_bn_eval
from torch.utils.data import DataLoader

from mang_mat import KhoiNoTat, MobileFaceNet
from tim_mat import THU_MUC_DU_AN
from train_mat import BoAnh, cham_diem


THU_MUC_ANH = THU_MUC_DU_AN / "data" / "lfw-112"
SO_ANH_CHINH = 100     # số ảnh dùng để chọn mức làm tròn, lấy từ nhóm train, không lấy nhóm kiểm tra


def lam_tron(x, mu):
    """Đổi x thành số nguyên 8 bit rồi đổi ngược lại. mu: nhân với 2 mũ mấy trước khi làm tròn."""
    return torch.clamp(torch.round(x * 2.0 ** mu), -128, 127) / 2.0 ** mu


def chon_mu(x):
    """Thử các mức, lấy mức làm x sai đi ít nhất.

    mu lớn thì mịn nhưng số lớn bị cắt ở 127. mu nhỏ thì không bị cắt nhưng thô.
    """
    x = x.flatten()[::max(1, x.numel() // 100_000)]    # chỉ xem khoảng 100.000 số cho nhanh
    return min(range(-4, 16), key=lambda mu: float(((lam_tron(x, mu) - x) ** 2).mean()))


def la_khoi_conv(khoi):
    """Khối do lop_conv tạo ra: Conv2d ở vị trí 0, BatchNorm2d ở vị trí 1."""
    return isinstance(khoi, nn.Sequential) and isinstance(khoi[0], nn.Conv2d)


def gop_bn(mang):
    """Gộp lớp BatchNorm vào lớp tích chập ngay trước nó. Kết quả không đổi, DPU cũng làm vậy."""
    for khoi in mang.modules():
        if la_khoi_conv(khoi):
            khoi[0] = fuse_conv_bn_eval(khoi[0], khoi[1])
            khoi[1] = nn.Identity()     # lớp không làm gì, chỉ để giữ chỗ


def can_bang(mang):
    """Cách sửa 1: nhân chia để các kênh trong một lớp có số lớn cỡ nhau. Phải gọi gop_bn trước.

    Làm được vì ReLU không đổi tính chất này: nhân đầu vào với một số dương thì đầu ra cũng nhân lên bấy nhiêu.
    """
    c = mang.chuoi
    # Các cặp lớp liền nhau mà kết quả lớp trước chỉ đi vào lớp sau (không dính đường tắt).
    cap = [(k.chuoi[i][0], k.chuoi[i + 1][0]) for k in c if isinstance(k, KhoiNoTat) for i in (0, 1)]
    cap += [(c[0][0], c[1][0]), (c[-4][0], c[-3][0]), (c[-3][0], c[-2][0])]
    for _ in range(20):      # sửa cặp này làm cặp kia lệch một chút, nên làm nhiều lượt
        for truoc, sau in cap:
            # Lớp "nhóm" tính riêng từng kênh, nên kênh vào và kênh ra là một, trọng số xếp khác lớp thường.
            rieng = sau.groups > 1
            lon_truoc = truoc.weight.abs().amax((1, 2, 3))                     # số lớn nhất của từng kênh
            lon_sau = sau.weight.abs().amax((1, 2, 3) if rieng else (0, 2, 3))
            nhan = torch.sqrt(lon_sau.clamp_min(1e-8) / lon_truoc.clamp_min(1e-8)).clamp(1e-4, 1e4)
            truoc.weight.data *= nhan.view(-1, 1, 1, 1)
            truoc.bias.data *= nhan
            sau.weight.data /= nhan.view(-1, 1, 1, 1) if rieng else nhan.view(1, -1, 1, 1)


def doi_sang_int8(mang, anh_chinh, bu):
    """Làm tròn trọng số, kết quả sau mỗi khối, rồi bias. bu=True thì làm thêm cách sửa 2."""
    goc = copy.deepcopy(mang)      # giữ bản chưa làm tròn để so
    for lop in mang.modules():
        if isinstance(lop, nn.Conv2d):
            lop.weight.data = lam_tron(lop.weight.data, chon_mu(lop.weight.data))

    cac_mu = {}      # mỗi khối làm tròn ở mức nào

    def sau_khoi(khoi, vao, ra):
        # PyTorch gọi hàm này mỗi khi một khối tính xong. Lần đầu thì chọn mức, sau đó dùng lại.
        if khoi not in cac_mu:
            cac_mu[khoi] = chon_mu(ra)
        return lam_tron(ra, cac_mu[khoi])

    for khoi in mang.modules():
        if isinstance(khoi, KhoiNoTat) or la_khoi_conv(khoi):
            khoi.register_forward_hook(sau_khoi)
    # Ảnh vào nằm trong khoảng -1 tới 1, nhân 2 mũ 7 là vừa đủ 8 bit.
    mang.register_forward_pre_hook(lambda _, vao: (lam_tron(vao[0], 7),))
    mang(anh_chinh)          # chạy một lượt để chọn mức cho từng khối

    cac_lop = [(a[0], b[0]) for a, b in zip(goc.modules(), mang.modules()) if la_khoi_conv(a)]
    for lop_goc, lop in cac_lop if bu else []:    # lớp đầu trước, vì sửa lớp trước làm đổi lớp sau
        lop.bias.data += trung_binh_kenh(goc, lop_goc, anh_chinh) - trung_binh_kenh(mang, lop, anh_chinh)
    for _, lop in cac_lop:
        lop.bias.data = lam_tron(lop.bias.data, chon_mu(lop.bias.data))


def trung_binh_kenh(mang, lop, anh):
    """Cho ảnh chạy qua mạng, trả về trung bình từng kênh ngay sau một lớp."""
    giu = []
    moc = lop.register_forward_hook(lambda _, vao, ra: giu.append(ra.mean((0, 2, 3))))
    mang(anh)
    moc.remove()
    return giu[0]


@torch.no_grad()             # chỉ tính, không học
def main():
    if len(sys.argv) != 2:
        sys.exit("Cách dùng: python thu_int8.py <đường dẫn tới diem-luu.pt>")
    mang = MobileFaceNet()
    mang.load_state_dict(torch.load(sys.argv[1], map_location="cpu", weights_only=True)["mang"])
    may = "cuda" if torch.cuda.is_available() else "cpu"    # có card đồ hoạ thì dùng cho nhanh
    mang = mang.to(may).eval()

    bo_kiem_tra = list(DataLoader(BoAnh(THU_MUC_ANH / "kiem-tra", lat_anh=False), batch_size=64))
    bo_chinh = BoAnh(THU_MUC_ANH / "train", lat_anh=False)
    buoc = max(1, len(bo_chinh) // SO_ANH_CHINH)    # lấy cách đều để có nhiều người khác nhau
    anh_chinh = torch.stack([bo_chinh[i * buoc][0] for i in range(min(SO_ANH_CHINH, len(bo_chinh)))]).to(may)
    print(f"Số thực 32 bit:                         nhận đúng {cham_diem(mang, bo_kiem_tra, may)[0]:.1%}")

    # Tự kiểm tra: gộp và cân bằng không được đổi kết quả. Tính bằng số 64 bit (double) để không bị
    # lẫn với sai số làm tròn của số 32 bit, xong thì đổi lại về 32 bit (float).
    mang.double()
    truoc = mang(anh_chinh.double())
    gop_bn(mang)
    da_can = copy.deepcopy(mang)
    can_bang(da_can)
    for m in (mang, da_can):
        lech = float((m(anh_chinh.double()) - truoc).abs().max() / truoc.abs().max())
        assert lech < 1e-6, f"Gộp hoặc cân bằng làm kết quả đổi {lech:.2%}"

    for ten, m, bu in (("đổi thẳng", mang, False), ("cân bằng kênh", da_can, False),
                       ("cân bằng kênh + bù trung bình", copy.deepcopy(da_can), True)):
        m.float()
        doi_sang_int8(m, anh_chinh, bu)
        dung, khac = cham_diem(m, bo_kiem_tra, may)
        print(f"8 bit, {ten + ':':32} nhận đúng {dung:.1%}, khác người giống nhau {khac:.2f}")


if __name__ == "__main__":
    main()
