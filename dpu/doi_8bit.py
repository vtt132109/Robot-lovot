# Đổi mạng nhận mặt tự train sang 8 bit bằng công cụ của AMD (Vitis AI 2.5), rồi chấm điểm.
#
# Khác với python/thu_int8.py: file đó tự giả lập cách làm tròn, còn ở đây dùng đúng công cụ sẽ tạo ra
# file chạy trên KV260 (.xmodel). File này KHÔNG chạy trong .venv, mà chạy trong Docker của AMD.
# Lệnh chạy cả dây chuyền nằm ở đầu file dpu/chay.sh.
#
# Ba lượt, phải theo đúng thứ tự:
#   calib: cho 200 ảnh train chạy qua để công cụ chọn mức làm tròn cho từng lớp
#   test:  chấm điểm mạng 8 bit trên 300 người chưa thấy, cùng cách chấm với các file khác
#   xuat:  ghi ra file .xmodel để đưa cho trình biên dịch

import sys
from pathlib import Path

GOC = Path(__file__).resolve().parent.parent     # thư mục dự án: lên hai bậc từ file này
sys.path.insert(0, str(GOC / "python"))          # để import được các file trong python/

import torch
from pytorch_nndct.apis import torch_quantizer   # công cụ đổi 8 bit của AMD, chỉ có trong Docker
from torch.utils.data import DataLoader

from mang_mat import dung_mang
from train_mat import BoAnh, cham_diem


THU_MUC_ANH = GOC / "data" / "lfw-112"
SO_ANH_CHINH = 200      # AMD khuyên dùng 100 tới 1000 ảnh


@torch.no_grad()        # chỉ tính, không học
def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("calib", "test", "xuat"):
        sys.exit("Cách dùng: python doi_8bit.py <calib | test | xuat> <file diem-luu.pt> <thư mục ra>")
    luot, file_pt, thu_muc_ra = sys.argv[1:]
    mang = dung_mang(torch.load(file_pt, map_location="cpu")["mang"])

    # Công cụ cho một ảnh giả chạy qua để biết mạng có những lớp nào. Nó chỉ biết hai chế độ: calib và test.
    bo_doi = torch_quantizer("calib" if luot == "calib" else "test", mang, torch.zeros(1, 3, 112, 112),
                             output_dir=thu_muc_ra, device=torch.device("cpu"))
    mang_8bit = bo_doi.quant_model

    if luot == "calib":
        bo_anh = BoAnh(THU_MUC_ANH / "train", lat_anh=False)
        buoc = max(1, len(bo_anh) // SO_ANH_CHINH)      # lấy cách đều để có nhiều người khác nhau
        for i in range(0, SO_ANH_CHINH, 20):            # mỗi lần 20 ảnh
            mang_8bit(torch.stack([bo_anh[j * buoc][0] for j in range(i, i + 20)]))
        bo_doi.export_quant_config()                    # ghi các mức đã chọn vào thư mục ra
    elif luot == "test":
        bo_cham = DataLoader(BoAnh(THU_MUC_ANH / "kiem-tra", lat_anh=False), batch_size=32)
        for ten, m in (("số thực 32 bit", mang), ("8 bit của AMD", mang_8bit)):
            dung, khac = cham_diem(m, bo_cham, "cpu")
            print(f"KET QUA {ten}: nhận đúng {dung:.1%}, khác người giống nhau {khac:.2f}", flush=True)
    else:
        mang_8bit(torch.zeros(1, 3, 112, 112))          # phải chạy đúng một ảnh trước khi ghi ra
        bo_doi.export_xmodel(output_dir=thu_muc_ra, deploy_check=False)


if __name__ == "__main__":
    main()
