# TỰ TRAIN MẠNG NHẬN MẶT (bước 1A-T): dạy MobileFaceNet đổi khuôn mặt thành 128 số.
#
# Dữ liệu: mỗi người một thư mục, bên trong là ảnh mặt màu đã cắt sẵn 112 x 112.
# Chạy thử trên laptop (cắt ảnh trước bằng cat_mat_lfw.py):
#   .venv\Scripts\python.exe python\train_mat.py --train data/lfw-112/train --vong 50
# Đang train mà bị tắt ngang: chạy lại đúng lệnh cũ, thêm --tiep-tuc
# Hai cách thử cho mạng giỏi hơn, mặc định đều tắt:
#   --rong 1.5                                            mạng rộng hơn, vẫn hoàn toàn tự train
#   --thay models/face_recognition_sface_2021dec.onnx     học theo SFace, nên KHÔNG còn là tự train hoàn toàn
#
# Cần có PyTorch, bản cho card NVIDIA (nặng khoảng 1,9 GB):
#   .venv\Scripts\python.exe -m pip install torch==2.9.1 --index-url https://download.pytorch.org/whl/cu130
# Kết quả nằm trong thư mục --ra:
#   diem-luu.pt    mạng đã train và mọi thứ cần để train tiếp, ghi lại sau mỗi vòng
#   nhat-ky.csv    loss và điểm của từng vòng, mở được bằng Excel
#   cai-dat.json   các cài đặt của lần train này
#   thay.npy       chỉ có khi dùng --thay: dãy số của thầy cho từng ảnh train
# Đổi mạng sang kiểu file mà robot đọc được (.onnx): doi_onnx.py

import argparse          # đọc các lựa chọn gõ sau tên file, ví dụ --vong 50
import csv
import json
import os
import random
import sys
import time
from pathlib import Path

import cv2
import numpy as np
import torch
from torch.nn import functional as F
from torch.utils.data import DataLoader, Dataset

from mang_mat import ArcFace, MobileFaceNet


def chuan_hoa(anh):
    """Ảnh của OpenCV (cao, rộng, màu; 0 tới 255) thành bảng số (màu, cao, rộng; khoảng -1 tới 1).

    Lúc robot dùng mạng này cũng phải đổi y như vậy, và cũng theo thứ tự màu xanh dương, xanh lá, đỏ.
    """
    return ((anh.astype(np.float32) - 127.5) / 128).transpose(2, 0, 1)


def bien_doi(anh):
    """Làm ảnh xấu đi một cách ngẫu nhiên, để mạng quen với ảnh ngoài đời: lệch, mờ, tối, bị che.

    Mỗi kiểu chỉ xảy ra với 1/5 số ảnh, nên khoảng 2/5 số ảnh vẫn giữ nguyên.
    Đầu vào và đầu ra: ảnh 112 x 112 x 3, số từ 0 tới 255.
    """
    c = anh.shape[0]                                  # cạnh ảnh, 112
    # 1. Cắt lệch: phóng to hoặc thu nhỏ tối đa 15%, rồi dời tối đa 8 điểm ảnh mỗi chiều.
    if random.random() < 0.2:                         # random.random(): số ngẫu nhiên từ 0 tới 1
        to = random.uniform(0.85, 1.15)
        giua = (1 - to) * c / 2                       # dời thêm chừng này thì tâm ảnh đứng yên
        bang = np.float32([[to, 0, giua + random.uniform(-8, 8)],
                           [0, to, giua + random.uniform(-8, 8)]])
        anh = cv2.warpAffine(anh, bang, (c, c), borderMode=cv2.BORDER_REPLICATE)   # mép trống thì kéo dài màu mép
    # 2. Giả làm mặt ở xa: thu nhỏ còn 20 tới 80 điểm ảnh rồi phóng to lại, nên bị mờ.
    if random.random() < 0.2:
        nho = random.randint(20, 80)
        anh = cv2.resize(cv2.resize(anh, (nho, nho), interpolation=cv2.INTER_AREA), (c, c))
    # 3. Đổi ánh sáng: nhân để đổi độ tương phản, cộng để sáng lên hoặc tối đi. Thỉnh thoảng thành ảnh xám.
    if random.random() < 0.2:
        # addWeighted: ảnh x số thứ nhất + ảnh x 0 + số cuối. Kết quả dưới 0 thành 0, trên 255 thành 255.
        anh = cv2.addWeighted(anh, random.uniform(0.6, 1.4), anh, 0, random.uniform(-30, 30))
        if random.random() < 0.3:                     # camera của robot có thể là loại đen trắng
            anh = cv2.cvtColor(cv2.cvtColor(anh, cv2.COLOR_BGR2GRAY), cv2.COLOR_GRAY2BGR)
    # 4. Che một ô, như tay hay khẩu trang che mặt.
    if random.random() < 0.2:
        cao, rong = random.randint(15, 45), random.randint(15, 45)
        y, x = random.randint(0, c - cao), random.randint(0, c - rong)
        anh = anh.copy()                              # chép ra, để không sửa vào ảnh gốc
        anh[y:y + cao, x:x + rong] = random.randint(0, 255)
    return anh


class BoAnh(Dataset):
    """Danh sách ảnh trong một thư mục. PyTorch sẽ tự hỏi lấy từng ảnh một."""

    def __init__(self, thu_muc, lat_anh, bien_doi=False):
        self.lat_anh, self.bien_doi = lat_anh, bien_doi
        self.thay = None       # bảng dãy số của thầy, mỗi ảnh một hàng. None là không có thầy
        self.cac_anh = []      # mỗi phần tử: (đường dẫn ảnh, số thứ tự của người)
        cac_nguoi = sorted(d for d in Path(thu_muc).iterdir() if d.is_dir())
        for so, nguoi in enumerate(cac_nguoi):
            self.cac_anh += [(str(f), so) for f in sorted(nguoi.iterdir())
                             if f.suffix.lower() in (".jpg", ".png")]
        self.so_nguoi = len(cac_nguoi)

    def __len__(self):         # len(bo_anh) là số ảnh
        return len(self.cac_anh)

    def __getitem__(self, i):  # bo_anh[i] là ảnh thứ i
        duong_dan, nguoi = self.cac_anh[i]
        anh = cv2.imread(duong_dan)
        if anh is None or anh.shape != (112, 112, 3):
            raise ValueError(f"Ảnh hỏng hoặc không phải 112 x 112: {duong_dan}")
        # Lúc train thì nửa số lần lật trái phải, như soi gương, để mạng thấy nhiều kiểu hơn.
        if self.lat_anh and torch.rand(1).item() < 0.5:
            anh = anh[:, ::-1]
        if self.bien_doi:
            anh = bien_doi(np.ascontiguousarray(anh))   # OpenCV cần các điểm ảnh nằm liền nhau
        if self.thay is not None:
            return torch.from_numpy(chuan_hoa(anh)), nguoi, self.thay[i]
        return torch.from_numpy(chuan_hoa(anh)), nguoi


class AnhChoThay(Dataset):
    """Giống BoAnh, nhưng hỏi ảnh thứ i thì trả về dãy 128 số mà mạng thầy tính cho ảnh đó."""

    def __init__(self, cac_anh, file_thay):
        self.cac_anh, self.file_thay, self.thay = cac_anh, file_thay, None

    def __len__(self):
        return len(self.cac_anh)

    def __getitem__(self, i):
        if self.thay is None:          # mỗi tiến trình tự mở mạng thầy một lần, vì không gửi nó qua lại được
            cv2.setNumThreads(1)       # đã chạy nhiều tiến trình rồi, mỗi cái chỉ dùng 1 luồng
            self.thay = cv2.FaceRecognizerSF.create(self.file_thay, "")
        # [0]: lấy hàng đầu của bảng 1 x 128. copy: chép ra, vì lần hỏi sau sẽ ghi đè lên bảng cũ.
        return self.thay.feature(cv2.imread(self.cac_anh[i][0]))[0].copy()


def hoi_thay(bo_train, file_thay, file_luu):
    """Tính dãy số của thầy cho mọi ảnh train, một lần trước khi train, rồi ghi ra file.

    Thầy chỉ xem ảnh gốc còn nét. Trò phải ra dãy số giống vậy dù ảnh đã bị --bien-doi làm xấu đi.
    File có sẵn và đủ số ảnh thì dùng lại, nên có thể chép từ lần train khác có cùng --train và --thay.
    """
    if file_luu.exists() and len(np.load(file_luu)) == len(bo_train):
        print(f"Dùng lại {file_luu}", flush=True)
        return
    bat_dau = time.time()
    # Thầy chạy bằng CPU. os.cpu_count() // 2: nửa số luồng của máy, // là chia lấy phần nguyên.
    nap = DataLoader(AnhChoThay(bo_train.cac_anh, file_thay), 64, num_workers=max(1, os.cpu_count() // 2))
    bang = torch.cat(list(nap)).numpy()                    # nối các lô thành một bảng, đúng thứ tự ảnh
    if not np.isfinite(bang).all():
        sys.exit("Dãy số của thầy bị hỏng")
    np.save(file_luu, bang)
    print(f"Thầy đã xem {len(bang)} ảnh, {time.time() - bat_dau:.0f} giây", flush=True)


@torch.no_grad()               # chỉ chấm điểm, không học, nên đỡ tốn bộ nhớ
def cham_diem(mang, bo_nap, may):
    """So mọi cặp ảnh của những người mạng CHƯA TỪNG thấy.

    Trả về 2 số:
    - tỉ lệ nhận đúng cùng một người, khi chỉ cho phép nhầm 1% số cặp khác người.
    - hai người khác nhau thì giống nhau bao nhiêu, tính trung bình. Phải gần 0.
      Nếu lên gần 1 là mạng bị "sập": mặt ai cũng ra gần như cùng một dãy số.
    """
    mang.eval()                # chuyển sang chế độ dùng thật
    day_so, nguoi = [], []
    for anh, so in bo_nap:
        day_so.append(F.normalize(mang(anh.to(may)).float()).cpu())
        nguoi.append(so)
    day_so, nguoi = torch.cat(day_so), torch.cat(nguoi)

    giong = day_so @ day_so.T  # bảng độ giống của mọi cặp. @ là nhân hai bảng số
    cung_nguoi = nguoi[:, None] == nguoi[None, :]
    nua_tren = torch.triu(torch.ones_like(cung_nguoi), diagonal=1)  # mỗi cặp chỉ tính 1 lần
    cung = giong[cung_nguoi & nua_tren].numpy()
    khac = giong[~cung_nguoi & nua_tren].numpy()
    nguong = np.quantile(khac, 0.99)      # mức mà 99% cặp khác người nằm dưới
    return float((cung > nguong).mean()), float(khac.mean())


def luu_an_toan(du_lieu, file):
    """Ghi ra file tạm rồi mới đổi tên, để mất điện giữa chừng cũng không hỏng bản cũ."""
    tam = file.with_suffix(".tam")
    torch.save(du_lieu, tam)
    os.replace(tam, file)


def doc_lua_chon():
    p = argparse.ArgumentParser(description="Train mạng nhận mặt MobileFaceNet + ArcFace")
    p.add_argument("--train", required=True, help="thư mục ảnh để train")
    p.add_argument("--kiem-tra", default="data/lfw-112/kiem-tra", help="thư mục ảnh để chấm điểm")
    p.add_argument("--ra", default="data/train/thu", help="thư mục ghi kết quả")
    p.add_argument("--vong", type=int, default=20, help="số lần đi hết bộ ảnh")
    p.add_argument("--lo", type=int, default=128, help="số ảnh học cùng lúc, GPU lớn thì tăng")
    # Thử trên laptop, lô 128, đặt 50 vòng, xem ở vòng 25: 0,02 nhận đúng 41%, 0,1 chỉ 23%.
    # Tăng --lo lên mấy lần thì thử tăng --toc-do lên chừng đó lần.
    p.add_argument("--toc-do", type=float, default=0.02, help="mỗi bước sửa mạng nhiều hay ít")
    p.add_argument("--tho", type=int, default=4, help="số tiến trình đọc ảnh")
    p.add_argument("--dung-sau", type=int, default=0, help="dừng sớm sau vòng này để thử, 0 là không dừng")
    p.add_argument("--chan", type=float, default=float("inf"), help="chặn mỗi bước sửa không quá mức này")
    p.add_argument("--bien-doi", action="store_true", help="cắt lệch, làm mờ, đổi sáng, che bớt ảnh train")
    p.add_argument("--rong", type=float, default=1.0, help="nhân số kênh của mạng lên mấy lần, ví dụ 1.5")
    p.add_argument("--thay", default="", help="file .onnx của mạng giỏi hơn để học theo, trống là tự học")
    p.add_argument("--tiep-tuc", action="store_true", help="train tiếp từ lần trước")
    return p.parse_args()


def tinh_goc_phat(da_hoc):
    """Góc phạt của ArcFace khi đã học được da_hoc vòng (số lẻ, ví dụ 1.5 là một vòng rưỡi).

    Vòng đầu không phạt, rồi tăng đều trong 2 vòng tới mức 0,5. Phạt nặng ngay từ đầu thì với bộ
    10.000 người, mạng bị "sập": mọi khuôn mặt đều ra gần như cùng một dãy số.
    """
    return 0.5 * min(1.0, max(0.0, (da_hoc - 1) / 2))


def main():
    chon = doc_lua_chon()
    may = "cuda" if torch.cuda.is_available() else "cpu"   # có GPU thì dùng GPU
    torch.manual_seed(0)       # cố định số ngẫu nhiên, để chạy lại ra gần giống

    ra = Path(chon.ra)
    file_luu = ra / "diem-luu.pt"
    if file_luu.exists() and not chon.tiep_tuc:
        sys.exit(f"{ra} đã có kết quả cũ. Thêm --tiep-tuc để train tiếp, hoặc đổi --ra.")
    if chon.tiep_tuc and not file_luu.exists():
        sys.exit(f"Không có gì để train tiếp trong {ra}")

    bo_train, bo_cham = BoAnh(chon.train, lat_anh=True, bien_doi=chon.bien_doi), BoAnh(chon.kiem_tra, lat_anh=False)
    if chon.thay and not Path(chon.thay).exists():
        sys.exit(f"Không thấy file mạng thầy: {chon.thay}")
    if len(bo_train) < chon.lo:
        sys.exit(f"Chỉ có {len(bo_train)} ảnh, ít hơn một lô {chon.lo} ảnh")
    print(f"Máy: {may} | train {len(bo_train)} ảnh, {bo_train.so_nguoi} người"
          f" | chấm điểm {len(bo_cham)} ảnh, {bo_cham.so_nguoi} người", flush=True)

    # DataLoader gom ảnh thành từng lô. shuffle: xáo trộn. drop_last: bỏ lô cuối bị thiếu.
    nap_train = DataLoader(bo_train, chon.lo, shuffle=True, drop_last=True, num_workers=chon.tho,
                           pin_memory=may == "cuda", persistent_workers=chon.tho > 0)
    nap_cham = DataLoader(bo_cham, 256)

    mang, dau = MobileFaceNet(chon.rong).to(may), ArcFace(bo_train.so_nguoi).to(may)
    # Có thầy thì mũi tên đại diện do keo_ve_thay đặt, không học bằng SGD nữa.
    dau.dai_dien.requires_grad_(not chon.thay)
    # SGD là cách sửa các con số trong mạng theo hướng làm loss giảm.
    # weight_decay giữ các con số không quá lớn.
    bo_sua = torch.optim.SGD([{"params": mang.parameters(), "weight_decay": 4e-5},
                              {"params": dau.parameters(), "weight_decay": 4e-4}],
                             lr=chon.toc_do, momentum=0.9)
    # Đầu buổi sửa mạnh, về cuối sửa nhẹ dần.
    lich = torch.optim.lr_scheduler.CosineAnnealingLR(bo_sua, chon.vong * len(nap_train))
    # Tính bằng số 16 bit cho nhanh và đỡ tốn bộ nhớ GPU. scaler giữ cho số nhỏ không bị mất.
    scaler = torch.amp.GradScaler(may, enabled=may == "cuda")
    cac_phan = {"mang": mang, "dau": dau, "bo_sua": bo_sua, "lich": lich, "scaler": scaler}

    vong_dau = 1
    if chon.tiep_tuc:
        da_luu = torch.load(file_luu, map_location=may)
        # Khác số vòng, số người hay cỡ lô thì lịch sửa mạng bị sai, nên dừng luôn.
        if da_luu["kieu"] != [chon.vong, chon.lo, bo_train.so_nguoi, len(bo_train)]:
            sys.exit("Số vòng, cỡ lô hoặc bộ ảnh khác lần trước, không train tiếp được")
        if da_luu.get("bien_doi", False) != chon.bien_doi:    # file cũ chưa ghi mục này, coi như không biến đổi
            sys.exit("Lần trước và lần này khác nhau ở --bien-doi, không train tiếp được")
        # File cũ chưa ghi hai mục này, coi như mạng thường và không có thầy.
        if (da_luu.get("rong", 1.0), da_luu.get("thay", "")) != (chon.rong, chon.thay):
            sys.exit("Lần trước và lần này khác nhau ở --rong hoặc --thay, không train tiếp được")
        for ten, phan in cac_phan.items():
            phan.load_state_dict(da_luu[ten])
        vong_dau = da_luu["vong"] + 1
        print(f"Train tiếp từ vòng {vong_dau}")
    else:
        ra.mkdir(parents=True, exist_ok=True)
        (ra / "cai-dat.json").write_text(json.dumps(vars(chon), ensure_ascii=False, indent=2),
                                         encoding="utf-8")
        with open(ra / "nhat-ky.csv", "w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(["vong", "loss", "nhan_dung", "giay", "khac_nguoi"])
        print(f"Chưa train: nhận đúng {cham_diem(mang, nap_cham, may)[0]:.1%}", flush=True)
        if chon.thay:
            hoi_thay(bo_train, chon.thay, ra / "thay.npy")
    if chon.thay:
        bo_train.thay = np.load(ra / "thay.npy")      # train tiếp thì dùng lại file đã tính

    for vong in range(vong_dau, chon.vong + 1):
        bat_dau = time.time()
        mang.train()           # chuyển sang chế độ học
        tong_loss = 0.0
        # *thay: gom những gì còn lại thành danh sách. Không có thầy thì danh sách rỗng.
        for lo_thu, (anh, nguoi, *thay) in enumerate(nap_train):
            dau.goc_phat = tinh_goc_phat(vong - 1 + lo_thu / len(nap_train))
            anh, nguoi = anh.to(may, non_blocking=True), nguoi.to(may, non_blocking=True)
            with torch.autocast(may, dtype=torch.float16, enabled=may == "cuda"):
                day_so = mang(anh)
            if thay:                              # danh sách rỗng thì coi như False
                dau.keo_ve_thay(day_so.float(), thay[0].to(may), nguoi)
            loss = dau(day_so.float(), nguoi)     # ArcFace cần chính xác nên tính bằng 32 bit
            if not torch.isfinite(loss):
                sys.exit(f"Loss bị hỏng ở vòng {vong}. Thử giảm --toc-do.")

            bo_sua.zero_grad()                    # xóa hướng sửa của lô trước
            scaler.scale(loss).backward()         # tính xem nên sửa từng con số theo hướng nào
            scaler.unscale_(bo_sua)               # trả bước sửa về cỡ thật rồi mới chặn
            torch.nn.utils.clip_grad_norm_(mang.parameters(), chon.chan)
            scaler.step(bo_sua)                   # sửa mạng
            scaler.update()
            lich.step()
            tong_loss += loss.item()

        diem, khac = cham_diem(mang, nap_cham, may)
        dong = [vong, round(tong_loss / len(nap_train), 4), round(diem, 4),
                round(time.time() - bat_dau, 1), round(khac, 4)]
        with open(ra / "nhat-ky.csv", "a", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(dong)
        luu_an_toan({"vong": vong, "bien_doi": chon.bien_doi, "rong": chon.rong, "thay": chon.thay, "kieu": [chon.vong, chon.lo, bo_train.so_nguoi, len(bo_train)],
                     **{ten: phan.state_dict() for ten, phan in cac_phan.items()}}, file_luu)
        print(f"Vòng {vong}/{chon.vong}: loss {dong[1]:.2f}, nhận đúng {diem:.1%}, "
              f"khác người giống nhau {khac:.2f}, {dong[3]} giây", flush=True)
        if vong >= 4 and khac > 0.9:
            sys.exit("Mạng bị sập: mặt ai cũng ra gần như cùng một dãy số. Dừng cho đỡ phí.")
        if vong == chon.dung_sau:
            sys.exit("Dừng sớm theo --dung-sau")

    print(f"Xong. Mạng nằm trong {file_luu}")


# Dòng này bắt buộc trên Windows: các tiến trình đọc ảnh sẽ mở lại chính file này.
if __name__ == "__main__":
    main()
