# Bước 1A-T, việc 4: đổi mạng tự train sang file .onnx để OpenCV dùng được, thay cho SFace.
#
# Lúc train, mạng nằm trong file của PyTorch (diem-luu.pt). Robot không cài PyTorch, nên phải đổi
# sang .onnx, kiểu file mà OpenCV và nhiều phần mềm khác đều đọc được.
#
# Cài thêm một lần: .venv\Scripts\python.exe -m pip install onnx
# Chạy:  .venv\Scripts\python.exe python\doi_onnx.py data\train\vface10k-40\diem-luu.pt
# Kết quả nằm ở models/mat_tu_train.onnx. Gõ thêm tên khác ở cuối lệnh, như mat_moi.onnx, để không ghi đè. Muốn robot dùng mạng này: sửa FILE_SFACE trong so_mat.py,
# rồi PHẢI đăng ký lại mọi người, vì dãy số của hai mạng khác hẳn nhau, không so với nhau được.

import sys

import cv2
import numpy as np
import torch
from torch import nn

from mang_mat import MobileFaceNet
from tim_mat import THU_MUC_DU_AN
from train_mat import chuan_hoa


FILE_RA = THU_MUC_DU_AN / "models" / "mat_tu_train.onnx"


class MangChoOpenCV(nn.Module):
    """Mạng đã train, kèm luôn phần đổi ảnh, để OpenCV gọi y như gọi SFace."""

    def __init__(self, mang):
        super().__init__()
        self.mang = mang

    def forward(self, anh):
        # OpenCV đưa vào số từ 0 tới 255, màu xếp đỏ, xanh lá, xanh dương.
        # Mạng này lại học với màu xếp ngược lại và số từ -1 tới 1, nên phải đổi trước.
        anh = anh[:, [2, 1, 0]]
        return self.mang((anh - 127.5) / 128)


def doi_sang_onnx(file_pt, file_onnx):
    """Đọc mạng trong file_pt rồi ghi ra file_onnx. Trả về mạng PyTorch để đối chiếu."""
    mang = MobileFaceNet()
    # weights_only: chỉ đọc các con số, không chạy code lạ nằm trong file.
    mang.load_state_dict(torch.load(file_pt, map_location="cpu", weights_only=True)["mang"])
    mang.eval()   # chế độ dùng thật, không phải chế độ học
    # PyTorch ghi lại các phép tính bằng cách cho một ảnh giả chạy qua mạng.
    torch.onnx.export(MangChoOpenCV(mang).eval(), torch.zeros(1, 3, 112, 112), str(file_onnx),
                      input_names=["data"], output_names=["fc1"], dynamo=False)
    return mang


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit("Cách dùng: python doi_onnx.py <đường dẫn tới diem-luu.pt> [tên file .onnx]")
    file_ra = FILE_RA.with_name(sys.argv[2]) if len(sys.argv) == 3 else FILE_RA   # đổi tên, vẫn nằm trong models/
    mang = doi_sang_onnx(sys.argv[1], file_ra)

    # Kiểm tra: cùng một ảnh, OpenCV và PyTorch phải ra cùng một dãy số.
    anh = np.random.default_rng(0).integers(0, 256, (112, 112, 3), dtype=np.uint8)
    bang_opencv = cv2.FaceRecognizerSF.create(str(file_ra), "").feature(anh)[0]
    with torch.no_grad():   # chỉ tính, không học
        bang_pytorch = mang(torch.from_numpy(chuan_hoa(anh))[None])[0].numpy()
    lech = np.abs(bang_opencv - bang_pytorch).max() / np.abs(bang_pytorch).max()
    if lech > 0.001:
        sys.exit(f"Đổi bị SAI: OpenCV và PyTorch lệch nhau {lech:.2%}")
    print(f"Đã ghi {file_ra.name}, {file_ra.stat().st_size / 1e6:.1f} MB. Lệch lớn nhất {lech:.5%}")


if __name__ == "__main__":
    main()
